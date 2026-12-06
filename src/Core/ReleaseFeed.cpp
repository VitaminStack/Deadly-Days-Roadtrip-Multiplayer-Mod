#include "Core/ReleaseFeed.h"

#include <windows.h>
#include <bcrypt.h>
#include <winhttp.h>

#include <algorithm>
#include <array>
#include <cctype>
#include <charconv>
#include <cstring>
#include <ctime>
#include <exception>
#include <format>
#include <fstream>
#include <iterator>
#include <thread>

#include "Core/Log.h"

#pragma comment(lib, "bcrypt.lib")
#pragma comment(lib, "winhttp.lib")

namespace Core::ReleaseFeed
{
namespace
{
// Schlüsselverwaltung und Hosting sind noch nicht entschieden. Solange beides leer ist, prüft die Mod nichts und
// fragt nichts im Netz ab. Eintragen: öffentlicher Schlüssel als 128 Hex-Zeichen (X||Y), Adresse nur https.
constexpr std::string_view PinnedKeyHex = "";
constexpr std::wstring_view FeedUrl = L"";

constexpr size_t MaxFeedBytes = 16 * 1024;
constexpr std::string_view Header = "ddcoop-releasefeed 1";
constexpr std::string_view SignaturePrefix = "signature ";

std::optional<std::vector<uint8_t>> FromHex(std::string_view Text)
{
    if (Text.size() % 2)
        return std::nullopt;
    std::vector<uint8_t> Out(Text.size() / 2);
    for (size_t Index = 0; Index < Out.size(); ++Index)
    {
        const char* Begin = Text.data() + Index * 2;
        if (!std::isxdigit(static_cast<unsigned char>(Begin[0])) || !std::isxdigit(static_cast<unsigned char>(Begin[1])))
            return std::nullopt;
        const auto Parsed = std::from_chars(Begin, Begin + 2, Out[Index], 16);
        if (Parsed.ec != std::errc{} || Parsed.ptr != Begin + 2)
            return std::nullopt;
    }
    return Out;
}

bool IsLowerHex(std::string_view Text, size_t Size)
{
    return Text.size() == Size && std::ranges::all_of(Text, [](char C) { return (C >= '0' && C <= '9') || (C >= 'a' && C <= 'f'); });
}

template <typename T>
std::optional<T> Number(std::string_view Text)
{
    T Value{};
    if (Text.empty() || Text.size() > 20 || Text.front() == '+' || Text.front() == '-')
        return std::nullopt;
    const auto Parsed = std::from_chars(Text.data(), Text.data() + Text.size(), Value);
    if (Parsed.ec != std::errc{} || Parsed.ptr != Text.data() + Text.size())
        return std::nullopt;
    return Value;
}

std::vector<std::string_view> Split(std::string_view Text, char Separator)
{
    std::vector<std::string_view> Out;
    size_t Start = 0;
    while (true)
    {
        const size_t End = Text.find(Separator, Start);
        Out.push_back(Text.substr(Start, End == std::string_view::npos ? std::string_view::npos : End - Start));
        if (End == std::string_view::npos)
            return Out;
        Start = End + 1;
    }
}

bool VerifySignature(std::string_view Signed, std::span<const uint8_t> Signature, PublicKey Key)
{
    if (Key.size() != 64 || Signature.size() != 64)
        return false;
    std::array<uint8_t, 32> Digest{};
    if (!BCRYPT_SUCCESS(BCryptHash(BCRYPT_SHA256_ALG_HANDLE, nullptr, 0, reinterpret_cast<PUCHAR>(const_cast<char*>(Signed.data())),
                                   static_cast<ULONG>(Signed.size()), Digest.data(), static_cast<ULONG>(Digest.size()))))
        return false;
    std::array<uint8_t, sizeof(BCRYPT_ECCKEY_BLOB) + 64> Blob{};
    const BCRYPT_ECCKEY_BLOB Head{BCRYPT_ECDSA_PUBLIC_P256_MAGIC, 32};
    std::memcpy(Blob.data(), &Head, sizeof(Head));
    std::memcpy(Blob.data() + sizeof(Head), Key.data(), Key.size());
    BCRYPT_KEY_HANDLE Handle = nullptr;
    if (!BCRYPT_SUCCESS(BCryptImportKeyPair(BCRYPT_ECDSA_P256_ALG_HANDLE, nullptr, BCRYPT_ECCPUBLIC_BLOB, &Handle, Blob.data(),
                                            static_cast<ULONG>(Blob.size()), 0)))
        return false;
    const NTSTATUS Status = BCryptVerifySignature(Handle, nullptr, Digest.data(), static_cast<ULONG>(Digest.size()),
                                                  const_cast<PUCHAR>(Signature.data()), static_cast<ULONG>(Signature.size()), 0);
    BCryptDestroyKey(Handle);
    return BCRYPT_SUCCESS(Status);
}

std::optional<Feed> Parse(std::string_view Body)
{
    // Body endet mit '\n' vor der Signaturzeile; jede Zeile ist genau ein Eintrag, Unbekanntes lehnt den Feed ab.
    if (Body.empty() || Body.back() != '\n')
        return std::nullopt;
    const auto Lines = Split(Body.substr(0, Body.size() - 1), '\n');
    if (Lines.size() < 3 || Lines[0] != Header)
        return std::nullopt;
    Feed Out;
    const auto Field = [](std::string_view Line, std::string_view Name) -> std::optional<std::string_view>
    {
        if (!Line.starts_with(Name) || Line.size() <= Name.size() || Line[Name.size()] != ' ')
            return std::nullopt;
        return Line.substr(Name.size() + 1);
    };
    const auto Sequence = Field(Lines[1], "sequence");
    const auto Expires = Field(Lines[2], "expires");
    if (!Sequence || !Expires)
        return std::nullopt;
    const auto SequenceValue = Number<uint64_t>(*Sequence);
    const auto ExpiresValue = Number<int64_t>(*Expires);
    if (!SequenceValue || !ExpiresValue)
        return std::nullopt;
    Out.Sequence = *SequenceValue;
    Out.Expires = *ExpiresValue;
    for (size_t Index = 3; Index < Lines.size(); ++Index)
    {
        if (const auto Value = Field(Lines[Index], "release"))
        {
            // release <mod> <protocol> <build>[,<build>...] <sha256>
            const auto Parts = Split(*Value, ' ');
            if (Parts.size() != 4 || !IsLowerHex(Parts[3], 64))
                return std::nullopt;
            Release Entry;
            const auto Mod = Number<uint32_t>(Parts[0]);
            const auto Protocol = Number<uint32_t>(Parts[1]);
            if (!Mod || !Protocol)
                return std::nullopt;
            Entry.Mod = *Mod;
            Entry.Protocol = *Protocol;
            for (const auto Build : Split(Parts[2], ','))
            {
                const auto BuildValue = Number<uint32_t>(Build);
                if (!BuildValue)
                    return std::nullopt;
                Entry.Builds.push_back(*BuildValue);
            }
            Entry.Sha256 = std::string(Parts[3]);
            Out.Releases.push_back(std::move(Entry));
        }
        else if (const auto Revoked = Field(Lines[Index], "revoke"))
        {
            const auto Mod = Number<uint32_t>(*Revoked);
            if (!Mod)
                return std::nullopt;
            Out.Revoked.push_back(*Mod);
        }
        else
            return std::nullopt;
    }
    return Out;
}

std::optional<std::string> ReadCache(const std::filesystem::path& File)
{
    std::ifstream In(File, std::ios::binary);
    if (!In)
        return std::nullopt;
    std::string Text(MaxFeedBytes + 1, '\0');
    In.read(Text.data(), static_cast<std::streamsize>(Text.size()));
    Text.resize(static_cast<size_t>(In.gcount()));
    return Text;
}

bool WriteCache(const std::filesystem::path& File, std::string_view Text)
{
    auto Temp = File;
    Temp += L".tmp";
    std::ofstream Out(Temp, std::ios::binary | std::ios::trunc);
    Out.write(Text.data(), static_cast<std::streamsize>(Text.size()));
    Out.close();
    if (Out && MoveFileExW(Temp.c_str(), File.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH))
        return true;
    DeleteFileW(Temp.c_str());
    return false;
}

// Ein GET, nur https, feste Zeitgrenzen. Nichts bei jedem Fehler, auch bei mehr als MaxFeedBytes.
std::optional<std::string> Fetch(std::wstring_view Url)
{
    URL_COMPONENTS Parts{sizeof(Parts)};
    Parts.dwHostNameLength = static_cast<DWORD>(-1);
    Parts.dwUrlPathLength = static_cast<DWORD>(-1);
    const std::wstring UrlText(Url);
    if (!WinHttpCrackUrl(UrlText.c_str(), 0, 0, &Parts) || Parts.nScheme != INTERNET_SCHEME_HTTPS)
        return std::nullopt;
    const std::wstring Host(Parts.lpszHostName, Parts.dwHostNameLength);
    const std::wstring Path(Parts.lpszUrlPath, Parts.dwUrlPathLength);

    struct Handle
    {
        HINTERNET Value = nullptr;
        ~Handle() { if (Value) WinHttpCloseHandle(Value); }
    };
    const Handle Session{WinHttpOpen(L"DDCoop", WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY, WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0)};
    if (!Session.Value || !WinHttpSetTimeouts(Session.Value, 5000, 5000, 5000, 5000))
        return std::nullopt;
    const Handle Connection{WinHttpConnect(Session.Value, Host.c_str(), Parts.nPort, 0)};
    const Handle Request{Connection.Value ? WinHttpOpenRequest(Connection.Value, L"GET", Path.c_str(), nullptr, WINHTTP_NO_REFERER,
                                                                WINHTTP_DEFAULT_ACCEPT_TYPES, WINHTTP_FLAG_SECURE) : nullptr};
    DWORD Redirects = WINHTTP_OPTION_REDIRECT_POLICY_DISALLOW_HTTPS_TO_HTTP;
    if (!Request.Value || !WinHttpSetOption(Request.Value, WINHTTP_OPTION_REDIRECT_POLICY, &Redirects, sizeof(Redirects)) ||
        !WinHttpSendRequest(Request.Value, WINHTTP_NO_ADDITIONAL_HEADERS, 0, WINHTTP_NO_REQUEST_DATA, 0, 0, 0) ||
        !WinHttpReceiveResponse(Request.Value, nullptr))
        return std::nullopt;
    DWORD Code = 0, CodeSize = sizeof(Code);
    if (!WinHttpQueryHeaders(Request.Value, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER, WINHTTP_HEADER_NAME_BY_INDEX, &Code,
                             &CodeSize, WINHTTP_NO_HEADER_INDEX) || Code != 200)
        return std::nullopt;
    std::string Body;
    char Buffer[4096];
    DWORD Read = 0;
    while (WinHttpReadData(Request.Value, Buffer, sizeof(Buffer), &Read))
    {
        if (!Read)
            return Body;
        Body.append(Buffer, Read);
        if (Body.size() > MaxFeedBytes)
            return std::nullopt;
    }
    return std::nullopt;
}
}

std::optional<Feed> Verify(std::string_view Text, PublicKey Key)
{
    if (Text.size() > MaxFeedBytes || Text.find('\r') != std::string_view::npos || Text.find('\0') != std::string_view::npos)
        return std::nullopt;
    // Die Signaturzeile ist die letzte; danach darf höchstens ein Zeilenende folgen.
    const size_t At = Text.rfind(SignaturePrefix);
    if (At == std::string_view::npos || (At != 0 && Text[At - 1] != '\n'))
        return std::nullopt;
    std::string_view SignatureHex = Text.substr(At + SignaturePrefix.size());
    if (SignatureHex.ends_with('\n'))
        SignatureHex.remove_suffix(1);
    const auto Signature = FromHex(SignatureHex);
    const std::string_view Body = Text.substr(0, At);
    if (!Signature || !VerifySignature(Body, *Signature, Key))
        return std::nullopt;
    return Parse(Body);
}

Result Evaluate(const Local& Self, std::optional<std::string_view> Fetched, std::optional<std::string_view> Cached, PublicKey Key,
                int64_t Now)
{
    Result Out;
    const auto Old = Cached ? Verify(*Cached, Key) : std::nullopt;
    std::optional<Feed> Fresh;
    if (!Fetched)
        Out.Reason = "keine Antwort";
    else if (auto Candidate = Verify(*Fetched, Key); !Candidate)
        Out.Reason = "Signatur oder Format ungültig";
    else if (Candidate->Expires <= Now)
        Out.Reason = "abgelaufen";
    else if (Old && Candidate->Sequence < Old->Sequence)
        Out.Reason = "älter als der gespeicherte Feed";
    else if (Old && Candidate->Sequence == Old->Sequence &&
             Fetched->substr(0, Fetched->rfind(SignaturePrefix)) != Cached->substr(0, Cached->rfind(SignaturePrefix)))
        Out.Reason = "abweichender Inhalt bei gleicher Sequenz";
    else
    {
        Out.Store = !Old || Candidate->Sequence > Old->Sequence;
        Fresh = std::move(Candidate);
    }

    // Eine bekannte gültige Rücknahme bleibt, bis ein neuerer gültiger Feed sie aufhebt; Ablauf vergisst sie nicht.
    const Feed* Basis = Fresh ? &*Fresh : Old ? &*Old : nullptr;
    const auto IsRevoked = [Basis](uint32_t Mod) { return Basis && std::ranges::find(Basis->Revoked, Mod) != Basis->Revoked.end(); };
    Out.Revoked = IsRevoked(Self.Mod);
    if (!Fresh)
        return Out;

    for (const auto& Entry : Fresh->Releases)
    {
        // Angeboten wird nur, was ausdrücklich für den geprüften Build freigegeben ist. Eine ältere Version bleibt unberührt.
        if (Entry.Mod <= Self.Mod || IsRevoked(Entry.Mod) || std::ranges::find(Entry.Builds, Self.Build) == Entry.Builds.end())
            continue;
        if (!Out.Offer || Entry.Mod > Out.Offer->Mod)
            Out.Offer = Entry;
    }
    Out.State = Out.Offer ? Status::Available : Status::Current;
    return Out;
}

Result ApplyResponse(const Local& Self, const std::filesystem::path& Cache, std::optional<std::string_view> Fetched, PublicKey Key,
                     int64_t Now)
{
    // Zwei lokale Spielinstanzen teilen den Cache. Zwischen Lesen und Ersetzen darf keine andere Instanz schreiben.
    auto LockPath = Cache;
    LockPath += L".lock";
    struct CacheLock
    {
        HANDLE Value;
        ~CacheLock() { if (Value != INVALID_HANDLE_VALUE) CloseHandle(Value); }
    };
    const CacheLock Lock{Fetched ? CreateFileW(LockPath.c_str(), GENERIC_WRITE, 0, nullptr, OPEN_ALWAYS, FILE_FLAG_DELETE_ON_CLOSE, nullptr)
                                 : INVALID_HANDLE_VALUE};
    const auto Cached = ReadCache(Cache);
    const auto CachedView = Cached ? std::optional<std::string_view>(*Cached) : std::nullopt;
    if (!Fetched)
        return Evaluate(Self, std::nullopt, CachedView, Key, Now);
    if (Lock.Value == INVALID_HANDLE_VALUE)
    {
        auto Value = Evaluate(Self, std::nullopt, CachedView, Key, Now);
        Value.Reason = "Cache konnte nicht gesperrt werden";
        return Value;
    }

    auto Value = Evaluate(Self, Fetched, CachedView, Key, Now);
    if (Value.Store && !WriteCache(Cache, *Fetched))
    {
        auto Previous = Evaluate(Self, std::nullopt, CachedView, Key, Now);
        Previous.Revoked |= Value.Revoked;
        Previous.Reason = "Cache konnte nicht gespeichert werden";
        return Previous;
    }
    return Value;
}

std::string Describe(const Result& Value)
{
    std::string Text;
    // Kurz, weil die Statuszeile im F8-Fenster einzeilig ist.
    if (Value.Revoked)
        Text = "withdrawn";
    if (Value.State == Status::Unknown)
        Text += Text.empty() ? "update unknown" : ", update unknown";
    else if (Value.Offer)
        Text += std::format("{}update v{}", Text.empty() ? "" : ", ", Value.Offer->Mod);
    return Text;
}

void Start(const Local& Self, std::filesystem::path Cache, std::function<void(std::string)> Notice)
{
    const auto Key = FromHex(PinnedKeyHex);
    if (!Key || Key->size() != 64 || FeedUrl.empty())
    {
        Log::Info("Release-Feed: kein Schlüssel oder keine Adresse eingetragen, Update-Status unbekannt");
        if (Notice)
            Notice(Describe(Result{}));
        return;
    }
    std::thread([Self, Cache = std::move(Cache), Notice = std::move(Notice), Key = *Key]
    {
        try
        {
            const auto Fetched = Fetch(FeedUrl);
            const auto Value = ApplyResponse(Self, Cache, Fetched ? std::optional<std::string_view>(*Fetched) : std::nullopt, Key,
                                             static_cast<int64_t>(std::time(nullptr)));
            if (Value.State == Status::Unknown)
                Log::Info("Release-Feed: Update-Status unbekannt ({})", Value.Reason);
            else if (Value.Offer)
                Log::Info("Release-Feed: Mod-Version {} angeboten, Protokoll {}, Paket-SHA256 {}", Value.Offer->Mod, Value.Offer->Protocol,
                          Value.Offer->Sha256);
            else
                Log::Info("Release-Feed: kein passendes neueres Release");
            if (Value.Revoked)
                Log::Warn("Release-Feed: Mod-Version {} ist zurückgenommen", Self.Mod);
            if (auto Text = Describe(Value); !Text.empty() && Notice)
                Notice(std::move(Text));
        }
        catch (const std::exception& Failure)
        {
            Log::Error("Release-Feed: Prüfung abgebrochen: {}", Failure.what());
        }
        catch (...)
        {
            Log::Error("Release-Feed: Prüfung abgebrochen");
        }
    }).detach();
}
}
