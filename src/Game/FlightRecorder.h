#pragma once

#include <cstdint>
#include <filesystem>

// dev-flugschreiber: zeichnet in Live-Sitzungen laufend Takt, Serverzeit, Kamera und Figuren auf, dazu Marken (F9) und Ping.
// Nur im Dev-Build (tools/Build-Mod.ps1 -Configuration Dev, DDCOOP_DIAGNOSTICS). Sonst sind alle Aufrufe leer und der Code
// fehlt in der DLL; tools/verify_release_package.py lehnt ein Paket mit Flugschreiber ab. Format in docs/TESTING.md
// (Abschnitt Flugschreiber), Regeln in Game/FlightRecorderPolicy.h. Alle Aufrufe nur auf dem Game Thread.
namespace Game::FlightRecorder
{
#if defined(DDCOOP_DIAGNOSTICS)
inline constexpr bool Enabled = true;

// Legt <Directory>/ddcoop-<pid>.rec.csv an und hängt den eigenen Tick an. Vor GameThread::Start aufrufen.
void Start(const std::filesystem::path& Directory);
// Aus dem Kamera-Hook, einmal je Aufruf: Host gibt true, Pawns ist die Liste der Kamera, Listed die Zahl der Spieler in der
// PlayerArray (Client) oder Count (Host). Listed unter 0: Der Client fand keinen GameState.
void OnCameraPlayers(uintptr_t Camera, bool Host, const uintptr_t* Pawns, int32_t Count, int32_t Listed);
// Der Tester hat F9 gedrückt, Number ist die laufende Nummer aus dem Sitzungslog (MARKE n).
void Mark(uint64_t Number);
// Ping der Verbindung in ms, -1 ohne Verbindung. Aufgezeichnet nur bei Änderung.
void SetPing(int32_t Ms);
#else
inline constexpr bool Enabled = false;

inline void Start(const std::filesystem::path&) {}
inline void OnCameraPlayers(uintptr_t, bool, const uintptr_t*, int32_t, int32_t) {}
inline void Mark(uint64_t) {}
inline void SetPing(int32_t) {}
#endif
}
