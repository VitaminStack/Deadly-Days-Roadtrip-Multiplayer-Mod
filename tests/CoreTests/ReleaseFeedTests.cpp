#include <windows.h>
#include <bcrypt.h>

#include <array>
#include <format>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>

#include <doctest.h>

#include "Core/ReleaseFeed.h"

using namespace Core::ReleaseFeed;

namespace
{
constexpr int64_t Now = 1'800'000'000;
constexpr uint32_t Build = 26786272;
const std::string Hash(64, 'a');
const Local Self{34, 1, Build};

// Wegwerf-Schlüsselpaar je Testlauf, kein Schlüssel im Repo.
struct Signer
{
    BCRYPT_KEY_HANDLE Key = nullptr;
    std::vector<uint8_t> Public;

    Signer()
    {
        REQUIRE(BCRYPT_SUCCESS(BCryptGenerateKeyPair(BCRYPT_ECDSA_P256_ALG_HANDLE, &Key, 256, 0)));
        REQUIRE(BCRYPT_SUCCESS(BCryptFinalizeKeyPair(Key, 0)));
        std::array<uint8_t, sizeof(BCRYPT_ECCKEY_BLOB) + 64> Blob{};
        ULONG Size = 0;
        REQUIRE(BCRYPT_SUCCESS(BCryptExportKey(Key, nullptr, BCRYPT_ECCPUBLIC_BLOB, Blob.data(), static_cast<ULONG>(Blob.size()), &Size, 0)));
        Public.assign(Blob.begin() + sizeof(BCRYPT_ECCKEY_BLOB), Blob.end());
    }
    ~Signer() { BCryptDestroyKey(Key); }

    std::string Sign(const std::string& Body) const
    {
        std::array<uint8_t, 32> Digest{};
        REQUIRE(BCRYPT_SUCCESS(BCryptHash(BCRYPT_SHA256_ALG_HANDLE, nullptr, 0, reinterpret_cast<PUCHAR>(const_cast<char*>(Body.data())),
                                          static_cast<ULONG>(Body.size()), Digest.data(), static_cast<ULONG>(Digest.size()))));
        std::array<uint8_t, 64> Signature{};
        ULONG Size = 0;
        REQUIRE(BCRYPT_SUCCESS(BCryptSignHash(Key, nullptr, Digest.data(), static_cast<ULONG>(Digest.size()), Signature.data(),
                                              static_cast<ULONG>(Signature.size()), &Size, 0)));
        std::string Text = Body + "signature ";
        for (const uint8_t Byte : Signature)
            Text += std::format("{:02x}", Byte);
        return Text + "\n";
    }
};

std::string FeedBody(uint64_t Sequence, int64_t Expires, const std::string& Entries)
{
    return std::format("ddcoop-releasefeed 1\nsequence {}\nexpires {}\n{}", Sequence, Expires, Entries);
}

std::string ReleaseLine(uint32_t Mod, const std::string& Builds)
{
    return std::format("release {} 1 {} {}\n", Mod, Builds, Hash);
}

std::optional<std::string_view> View(const std::string& Text)
{
    return std::string_view(Text);
}
}

TEST_CASE("Release-Feed: passendes Release für den geprüften Build wird angeboten")
{
    const Signer Key;
    const auto Feed = Key.Sign(FeedBody(1, Now + 3600, ReleaseLine(33, std::to_string(Build)) + ReleaseLine(35, "1," + std::to_string(Build)) +
                                                      ReleaseLine(36, std::to_string(Build))));
    const auto Value = Evaluate(Self, View(Feed), std::nullopt, Key.Public, Now);
    CHECK(Value.State == Status::Available);
    REQUIRE(Value.Offer);
    CHECK(Value.Offer->Mod == 36);
    CHECK(Value.Offer->Protocol == 1);
    CHECK(Value.Offer->Sha256 == Hash);
    CHECK_FALSE(Value.Revoked);
    CHECK(Value.Store);
    CHECK(Value.Reason.empty());
    CHECK(Describe(Value) == "update v36");
}

TEST_CASE("Release-Feed: unpassende Releases werden nicht angeboten")
{
    const Signer Key;
    // Nur für einen anderen Build, und ältere oder gleiche Versionen für den eigenen.
    const auto Feed = Key.Sign(FeedBody(1, Now + 3600, ReleaseLine(35, std::to_string(Build + 1)) + ReleaseLine(34, std::to_string(Build)) +
                                                      ReleaseLine(30, std::to_string(Build))));
    const auto Value = Evaluate(Self, View(Feed), std::nullopt, Key.Public, Now);
    CHECK(Value.State == Status::Current);
    CHECK_FALSE(Value.Offer);
    CHECK_FALSE(Value.Revoked);
    CHECK(Describe(Value).empty());
}

TEST_CASE("Release-Feed: Rücknahmen betreffen nur ausdrücklich genannte Versionen")
{
    const Signer Key;
    SUBCASE("laufende Version zurückgenommen, neuere angeboten")
    {
        const auto Feed = Key.Sign(FeedBody(1, Now + 3600, "revoke 34\n" + ReleaseLine(35, std::to_string(Build))));
        const auto Value = Evaluate(Self, View(Feed), std::nullopt, Key.Public, Now);
        CHECK(Value.Revoked);
        REQUIRE(Value.Offer);
        CHECK(Describe(Value) == "withdrawn, update v35");
    }
    SUBCASE("zurückgenommenes Release wird nicht angeboten")
    {
        const auto Feed = Key.Sign(FeedBody(1, Now + 3600, ReleaseLine(35, std::to_string(Build)) + "revoke 35\n"));
        const auto Value = Evaluate(Self, View(Feed), std::nullopt, Key.Public, Now);
        CHECK(Value.State == Status::Current);
        CHECK_FALSE(Value.Offer);
        CHECK_FALSE(Value.Revoked);
    }
    SUBCASE("bloß ältere kompatible Version bleibt ungesperrt")
    {
        const auto Feed = Key.Sign(FeedBody(1, Now + 3600, "revoke 33\n" + ReleaseLine(35, std::to_string(Build))));
        const auto Value = Evaluate(Self, View(Feed), std::nullopt, Key.Public, Now);
        CHECK_FALSE(Value.Revoked);
        CHECK(Value.State == Status::Available);
    }
}

TEST_CASE("Release-Feed: ungültige Signaturen bewirken keine Freigabe")
{
    const Signer Key;
    const Signer Other;
    const auto Good = Key.Sign(FeedBody(1, Now + 3600, ReleaseLine(35, std::to_string(Build))));
    auto Tampered = Good;
    Tampered[Tampered.find("release 35") + 8] = '9';
    auto BadSignature = Good;
    BadSignature[BadSignature.size() - 2] = BadSignature[BadSignature.size() - 2] == '0' ? '1' : '0';
    const std::string Unsigned = FeedBody(1, Now + 3600, ReleaseLine(35, std::to_string(Build)));
    for (const auto& [Text, Public] : std::vector<std::pair<std::string, std::vector<uint8_t>>>{
             {Tampered, Key.Public}, {BadSignature, Key.Public}, {Good, Other.Public}, {Good, {}}, {Unsigned, Key.Public},
             {"", Key.Public}, {"garbage", Key.Public}})
    {
        const auto Value = Evaluate(Self, View(Text), std::nullopt, Public, Now);
        CHECK(Value.State == Status::Unknown);
        CHECK_FALSE(Value.Offer);
        CHECK_FALSE(Value.Store);
        CHECK_FALSE(Value.Reason.empty());
    }
}

TEST_CASE("Release-Feed: signiertes, aber unbekanntes Format wird abgelehnt")
{
    const Signer Key;
    const auto Line = std::to_string(Build);
    for (const auto& Text : {
             Key.Sign(FeedBody(1, Now + 3600, ReleaseLine(35, Line) + "install now\n")),
             Key.Sign(std::format("ddcoop-releasefeed 2\nsequence 1\nexpires {}\n", Now + 3600)),
             Key.Sign(std::format("ddcoop-releasefeed 1\nexpires {}\nsequence 1\n", Now + 3600)),
             Key.Sign(FeedBody(1, Now + 3600, std::format("release 35 1 {} {}\n", Line, std::string(64, 'A')))),
             Key.Sign(FeedBody(1, Now + 3600, std::format("release 35 1 {},x {}\n", Line, Hash))),
             Key.Sign(FeedBody(1, Now + 3600, std::format("release -35 1 {} {}\n", Line, Hash))),
             Key.Sign(FeedBody(1, Now + 3600, std::format("release 35 1 {} {}\r\n", Line, Hash))),
             Key.Sign(FeedBody(1, Now + 3600, std::format("release 35 1 {} {}", Line, Hash))),
             Key.Sign(FeedBody(1, Now + 3600, std::string(17 * 1024, '#')))})
        CHECK_FALSE(Verify(Text, Key.Public));
    CHECK(Verify(Key.Sign(FeedBody(1, Now + 3600, ReleaseLine(35, Line))), Key.Public));
}

TEST_CASE("Release-Feed: veraltete und zurückgespielte Antworten gelten nicht")
{
    const Signer Key;
    const auto Line = std::to_string(Build);
    SUBCASE("abgelaufen")
    {
        const auto Feed = Key.Sign(FeedBody(1, Now, ReleaseLine(35, Line)));
        const auto Value = Evaluate(Self, View(Feed), std::nullopt, Key.Public, Now);
        CHECK(Value.State == Status::Unknown);
        CHECK_FALSE(Value.Offer);
        CHECK_FALSE(Value.Store);
    }
    SUBCASE("ältere Sequenz als gespeichert, Rücknahme aus dem Cache bleibt")
    {
        const auto Cached = Key.Sign(FeedBody(5, Now + 3600, "revoke 34\n"));
        const auto Older = Key.Sign(FeedBody(4, Now + 3600, ReleaseLine(35, Line)));
        const auto Value = Evaluate(Self, View(Older), View(Cached), Key.Public, Now);
        CHECK(Value.State == Status::Unknown);
        CHECK_FALSE(Value.Offer);
        CHECK_FALSE(Value.Store);
        CHECK(Value.Revoked);
    }
    SUBCASE("gleiche Sequenz und gleicher Inhalt gelten auch mit einer neuen Signatur")
    {
        const auto Body = FeedBody(5, Now + 3600, ReleaseLine(35, Line));
        const auto Cached = Key.Sign(Body);
        auto Fetched = Key.Sign(Body);
        Fetched.pop_back(); // Das optionale Zeilenende nach der Signatur gehört nicht zum Inhalt.
        const auto Value = Evaluate(Self, View(Fetched), View(Cached), Key.Public, Now);
        CHECK(Value.State == Status::Available);
        CHECK_FALSE(Value.Store);
    }
    SUBCASE("gleiche Sequenz mit anderem Inhalt behält nur die Rücknahme aus dem Cache")
    {
        const auto Cached = Key.Sign(FeedBody(5, Now - 10, "revoke 34\n"));
        const auto Fetched = Key.Sign(FeedBody(5, Now + 3600, ReleaseLine(35, Line)));
        const auto Value = Evaluate(Self, View(Fetched), View(Cached), Key.Public, Now);
        CHECK(Value.State == Status::Unknown);
        CHECK_FALSE(Value.Offer);
        CHECK_FALSE(Value.Store);
        CHECK(Value.Revoked);
    }
    SUBCASE("neuere Sequenz ersetzt den Cache und hebt eine Rücknahme auf")
    {
        const auto Cached = Key.Sign(FeedBody(5, Now + 3600, "revoke 34\n"));
        const auto Newer = Key.Sign(FeedBody(6, Now + 3600, ""));
        const auto Value = Evaluate(Self, View(Newer), View(Cached), Key.Public, Now);
        CHECK(Value.State == Status::Current);
        CHECK(Value.Store);
        CHECK_FALSE(Value.Revoked);
    }
}

TEST_CASE("Release-Feed: Netzausfall lässt den Status unbekannt und vergisst keine Rücknahme")
{
    const Signer Key;
    SUBCASE("ohne Cache")
    {
        const auto Value = Evaluate(Self, std::nullopt, std::nullopt, Key.Public, Now);
        CHECK(Value.State == Status::Unknown);
        CHECK_FALSE(Value.Offer);
        CHECK_FALSE(Value.Revoked);
        CHECK(Describe(Value) == "update unknown");
    }
    SUBCASE("abgelaufener Cache mit Rücknahme und Angebot")
    {
        const auto Cached = Key.Sign(FeedBody(5, Now - 10, "revoke 34\n" + ReleaseLine(35, std::to_string(Build))));
        const auto Value = Evaluate(Self, std::nullopt, View(Cached), Key.Public, Now);
        CHECK(Value.State == Status::Unknown);
        CHECK_FALSE(Value.Offer);
        CHECK(Value.Revoked);
        CHECK_FALSE(Value.Store);
        CHECK(Describe(Value) == "withdrawn, update unknown");
    }
    SUBCASE("manipulierter Cache zählt nicht")
    {
        auto Cached = Key.Sign(FeedBody(5, Now + 3600, "revoke 34\n"));
        Cached[Cached.find("revoke 34") + 8] = '3';
        const auto Value = Evaluate(Self, std::nullopt, View(Cached), Key.Public, Now);
        CHECK_FALSE(Value.Revoked);
    }
}

TEST_CASE("Release-Feed: Cache hält Rücknahmen und die Sequenzgrenze über mehrere Prüfungen")
{
    const Signer Key;
    const auto File = std::filesystem::temp_directory_path() / std::format("ddcoop-feed-{}.txt", GetCurrentProcessId());
    struct RemoveCache
    {
        std::filesystem::path File;
        ~RemoveCache()
        {
            std::error_code Ignored;
            std::filesystem::remove(File, Ignored);
        }
    };
    const RemoveCache Cleanup{File};
    REQUIRE_FALSE(std::filesystem::exists(File));

    const auto Fetched = Key.Sign(FeedBody(5, Now + 60, "revoke 34\n" + ReleaseLine(35, std::to_string(Build))));
    const auto First = ApplyResponse(Self, File, View(Fetched), Key.Public, Now);
    REQUIRE(First.Store);
    REQUIRE(First.Offer);
    CHECK(First.Offer->Mod == 35);
    CHECK(First.Revoked);
    {
        std::ifstream In(File, std::ios::binary);
        REQUIRE(In);
        CHECK(std::string(std::istreambuf_iterator<char>(In), {}) == Fetched);
    }

    const auto Forged = Key.Sign(FeedBody(5, Now + 3600, ReleaseLine(36, std::to_string(Build))));
    const auto Conflict = ApplyResponse(Self, File, View(Forged), Key.Public, Now + 60);
    CHECK(Conflict.State == Status::Unknown);
    CHECK_FALSE(Conflict.Offer);
    CHECK(Conflict.Revoked);

    const auto Offline = ApplyResponse(Self, File, std::nullopt, Key.Public, Now + 60);
    CHECK(Offline.State == Status::Unknown);
    CHECK_FALSE(Offline.Offer);
    CHECK(Offline.Revoked);

    const auto Newer = Key.Sign(FeedBody(6, Now + 3600, ""));
    {
        auto Lock = File;
        Lock += L".lock";
        const HANDLE Held = CreateFileW(Lock.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_NEW, FILE_FLAG_DELETE_ON_CLOSE, nullptr);
        REQUIRE(Held != INVALID_HANDLE_VALUE);
        const auto Contended = ApplyResponse(Self, File, View(Newer), Key.Public, Now + 60);
        CloseHandle(Held);
        CHECK(Contended.State == Status::Unknown);
        CHECK_FALSE(Contended.Store);
        CHECK(Contended.Revoked);
    }
    const auto Updated = ApplyResponse(Self, File, View(Newer), Key.Public, Now + 60);
    CHECK(Updated.State == Status::Current);
    CHECK_FALSE(Updated.Revoked);
    CHECK(Updated.Store);
    CHECK_FALSE(ApplyResponse(Self, File, std::nullopt, Key.Public, Now + 60).Revoked);
}
