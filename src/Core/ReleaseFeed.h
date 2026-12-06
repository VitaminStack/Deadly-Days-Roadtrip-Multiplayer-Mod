#pragma once

#include <cstdint>
#include <filesystem>
#include <functional>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

// Signierter Release-Feed: bietet ein passendes Mod-Update an und warnt vor zurückgenommenen Versionen. Installiert nichts
// und erweitert nie die unterstützten Builds aus Core/Version.cpp. Format und Regeln: src/Core/README.md.
namespace Core::ReleaseFeed
{
struct Release
{
    uint32_t Mod = 0;
    uint32_t Protocol = 0;
    std::vector<uint32_t> Builds;
    std::string Sha256; // Paket-Hash, 64 Hex-Zeichen klein
};

struct Feed
{
    uint64_t Sequence = 0;
    int64_t Expires = 0; // Unix-Sekunden UTC
    std::vector<Release> Releases;
    std::vector<uint32_t> Revoked; // zurückgenommene Mod-Versionen
};

struct Local
{
    uint32_t Mod = 0;
    uint32_t Protocol = 0;
    uint32_t Build = 0;
};

enum class Status { Unknown, Current, Available };

struct Result
{
    Status State = Status::Unknown;
    std::optional<Release> Offer;
    bool Revoked = false;   // die laufende Mod-Version ist zurückgenommen, auch aus dem gespeicherten Feed
    bool Store = false;     // Fetched ist gültig und neuer als Cached: an Stelle von Cached speichern
    std::string Reason;     // warum Fetched nicht gilt, leer wenn doch
};

// Öffentlicher Schlüssel ECDSA P-256 als X||Y, 64 Bytes.
using PublicKey = std::span<const uint8_t>;

// Prüft die Signatur über alle Bytes vor der Zeile "signature " und liest den Rest streng. Ungültig ergibt nichts.
std::optional<Feed> Verify(std::string_view Text, PublicKey Key);

// Entscheidet aus Antwort (nichts bei Netzausfall) und zuletzt gespeichertem Feed. Ungültige, abgelaufene oder
// zurückgespielte Antworten geben Status Unknown und kein Angebot; Rücknahmen aus Cached gelten dann weiter.
Result Evaluate(const Local& Self, std::optional<std::string_view> Fetched, std::optional<std::string_view> Cached, PublicKey Key,
                int64_t Now);

// Wertet eine bereits abgerufene Antwort aus und aktualisiert den lokalen Cache vor einer Freigabe.
Result ApplyResponse(const Local& Self, const std::filesystem::path& Cache, std::optional<std::string_view> Fetched, PublicKey Key,
                     int64_t Now);

// Kurzer Text für die Statuszeile der Mod, leer wenn es nichts zu melden gibt.
std::string Describe(const Result& Value);

// Prüft einmal im Hintergrund. Ohne Schlüssel und Feed-Adresse meldet Notice sofort den unbekannten Status.
// Cache ist die Datei mit dem zuletzt gültigen Feed, Notice bekommt Describe, falls nicht leer.
void Start(const Local& Self, std::filesystem::path Cache, std::function<void(std::string)> Notice);
}
