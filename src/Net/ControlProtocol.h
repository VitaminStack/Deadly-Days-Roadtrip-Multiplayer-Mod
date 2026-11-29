#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

// Testkanal der Mod: Textprotokoll der lokalen Pipe, nur mit Schalter -ddcoop_control. Eine Zeile Anfrage, eine Zeile
// JSON-Antwort. Reine Text-Ebene ohne Windows und Spiel, damit sie ohne Spiel testbar ist. Siehe src/Mod/Control.cpp.
//
//   state                 Zustand als JSON (Welt, Rolle, Spieler, Sitzung, Overlay)
//   day                   Tag, Uhr, Tank und Missionsziele als JSON, nur Diagnose (tagesablauf)
//   lobby create          Lobby erstellen (wie der Knopf im Overlay)
//   lobby join <id>       Lobby beitreten
//   lobby invite          Freunde einladen
//   lobby leave           Sitzung verlassen
//   lobby mode own|shared Koop-Modus für die nächste Lobby (wie die Auswahl im Overlay), nur ohne Sitzung und außerhalb eines Runs
//   console <text>        Konsolenbefehl des Spiels
//   travel <Karte>        Reise über den Ladeablauf des Spiels, sonst servertravel <Karte>?listen, nur Host
//   run state             Spielablauf: Fortsetzen/Bestätigen sichtbar, Routenkarte mit Knoten, POIs der MetaBase
//   run start             Startring der MetaBase auslösen (öffnet die Routenkarte), ohne die Figur zu bewegen
//   run node <n>          Routenknoten n aus run state wählen
//   run continue          Rundenübersicht: Fortsetzen
//   run confirm           Lager: Bestätigen
//   ui buttons            sichtbare Spielknöpfe mit Lage im Fensterinhalt
//   ui press <x> <y>      Spielknopf an diesem Punkt (Pixel im Fensterinhalt) drücken, ohne Maus und Fokus
namespace Net::Control
{
enum class CommandKind
{
    State,
    Day,
    LobbyCreate,
    LobbyJoin,
    LobbyInvite,
    LobbyLeave,
    LobbyMode,
    Console,
    Travel,
    RunState,
    RunStart,
    RunNode,
    RunContinue,
    RunConfirm,
    UiButtons,
    UiPress,
};

struct Command
{
    CommandKind Kind = CommandKind::State;
    uint64_t Lobby = 0;
    // Konsolentext, Kartenname oder Koop-Modus (own, shared).
    std::string Text;
    // run node: X ist der Index. ui press: Punkt im Fensterinhalt.
    int32_t X = 0;
    int32_t Y = 0;
};

// Längste erlaubte Anfragezeile in Bytes, ohne Zeilenende.
inline constexpr size_t kMaxLine = 512;

// Zerlegt eine Zeile. Bei Fehler nullopt und Error mit einer kurzen Begründung.
std::optional<Command> ParseCommand(std::string_view Line, std::string* Error = nullptr);

// Kartenname für travel: Buchstaben, Ziffern, Unterstrich, Schrägstrich, Punkt. Kein "..", kein "?" und kein Leerzeichen,
// damit der Befehl keine weiteren Optionen oder Konsolenbefehle einschleust.
bool IsValidMapName(std::string_view Name);

// Konsolenbefehl für travel, etwa "servertravel /Game/Maps/DDDynamic_Map?listen". Nur noch Rückfall, siehe TravelLevelPath.
std::string TravelConsoleCommand(std::string_view Map);

// Objektpfad für die Reise über den Ladeablauf des Spiels: "/Game/Maps/DDDynamic_Map" wird "/Game/Maps/DDDynamic_Map.DDDynamic_Map",
// ein Pfad mit Punkt bleibt, wie er ist.
std::string TravelLevelPath(std::string_view Map);

// JSON-Werte. Text wird maskiert (Anführungszeichen, Backslash, Steuerzeichen).
std::string JsonString(std::string_view Text);
std::string OkReply(std::string_view Fields = {});
std::string ErrorReply(std::string_view Message);
}
