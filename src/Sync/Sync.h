#pragma once
#include "Core/Config.h"
#include <cstdint>
#include <functional>
#include <string>

// Abgleich zwischen Host und Client. Die Mod ruft Start einmal nach bestandener Versionsprüfung auf.
namespace Sync
{
using DiagnosticSink = std::function<void(std::string)>;
// Entwicklerwerkzeug: liefert die seit dem letzten Aufruf gedrueckten Dev-Knoepfe als Bitmaske (1 << Game::DevAction).
void BindDevSource(std::function<uint32_t()> Source);
// Entwicklerwerkzeug: Stand fuer den Dev-Tab, bei jeder Aenderung. Godmode und Airdrop-Sperre der eigenen Figur wie angefordert,
// Bedrohungsstufe nur beim Host (sonst -1), Last die letzte Aktion mit Ergebnis, Stats die Werte der eigenen Figur.
struct DevStatus
{
    bool Godmode = false;
    bool AirdropPickupOff = false;
    int32_t Threat = -1;
    std::string Last;
    std::string Stats;
};
using DevStatusSink = std::function<void(DevStatus)>;
void BindDevStatusSink(DevStatusSink Sink);
// Hinweistext für den Spieler, leer nimmt ihn weg. Bisher nur: Der Host hält die Weltzeit an (opt-boss-tafel-client).
void BindNoticeSink(std::function<void(std::string)> Sink);
// live-protokoll: liefert die seit dem letzten Aufruf gesetzten Testermarken (F9), die Zahl der Drücke.
void BindMarkSource(std::function<uint32_t()> Source);
void Start(const Core::Config& Config = {}, DiagnosticSink Diagnostics = {});
}
