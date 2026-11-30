#pragma once

#include <atomic>
#include <cstdint>
#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <string_view>
#include <thread>
#include <vector>

#include "Net/LobbyMembership.h"
#include "Net/NetSim.h"
#include "Net/SteamSockets.h"
#include "Net/Protocol.h"

// Transport-Tunnel: Der IpNetDriver des Spiels spricht weiter UDP auf 127.0.0.1, der Tunnel leitet jedes Paket
// in einem typisierten Rahmen über Steam Networking weiter. Der UE-Inhalt bleibt unverändert.
// Handshake und Kontrollnachrichten laufen zuverlässig, UE bleibt unzuverlässig. Siehe docs/CONTROL_PROTOCOL.md.
//
//   Client-Spiel -> UDP 127.0.0.1:7778 -> Tunnel -> Steam -> Tunnel -> UDP 127.0.0.1:7777 -> Host-Spiel
//
// Der Tunnel fasst keine Unreal-Objekte an. Ob das Spiel als Listen-Server läuft oder sich mit 127.0.0.1:7778
// verbindet, entscheidet der Aufrufer.
namespace Net
{
// Wer sich beim Host per P2P verbinden darf.
enum class PeerPolicy
{
    // Nur Konten, die die Sitzung über SetLobbyMembers als Mitglieder der eigenen Steam-Lobby meldet.
    Lobby,
    // Jedes von Steam bestätigte Konto. Nur für den Testschalter -ddcoop_transport=host ohne Lobby.
    AnyAccount,
};

struct TransportOptions
{
    // Port des Listen-Servers im Host-Spiel.
    uint16_t GamePort = 7777;
    // Port, mit dem sich das Client-Spiel verbindet: open 127.0.0.1:7778.
    uint16_t ClientPort = 7778;
    // Steam Networking per IP über 127.0.0.1, nur für zwei Instanzen auf einem PC mit einem Konto.
    uint16_t LoopbackPort = 7790;
    // Testmodus: Der Host lauscht zusätzlich auf LoopbackPort. Dort prüft Steam keine Identität, darum nie in normalen
    // Sitzungen. Nur mit -ddcoop_localtest oder dem Testschalter -ddcoop_transport.
    bool AllowLoopback = false;
    PeerPolicy Peers = PeerPolicy::Lobby;
    // Höchstzahl gleichzeitiger Clients beim Host, jeder weitere bekommt Busy. Session::kMaxMembers - 1: Host und drei Clients.
    unsigned MaxClients = 3;
    // Kommt die Verbindung, bevor Steam dem Host den Beitritt zur Lobby meldet, wartet der Host höchstens so lange.
    unsigned AuthorizeWaitMs = 5000;
    // Fehlt ein verbundener Mitspieler so lange in gültigen Lobby-Listen, trennt der Host ihn. Siehe LobbyMembership.h.
    unsigned RevokeAfterMs = 10000;
    // Und mindestens so oft hintereinander in einer gültigen Liste.
    unsigned RevokeMinMisses = 3;
    int VirtualPort = 0;
    // Abstand der Statistikzeilen im Log.
    unsigned StatsIntervalMs = 30000;
    // Abstand, in dem Stats() Zähler, Verbindungen und Ping neu bekommt. Tests verkürzen ihn, statt darauf zu warten.
    unsigned TotalsIntervalMs = 500;
    Protocol::Identity Identity;
    unsigned HandshakeTimeoutMs = 5000;
    // Nur für Tests: verzögert ausgehende Spielpakete und Kontrollnachrichten, verwirft Spielpakete. Das Hello bleibt
    // unverzögert. Aus -ddcoop_netsim, siehe NetSim.h.
    NetSimProfile Sim;
};

enum class TransportState
{
    Stopped,
    // Host wartet auf Clients.
    Listening,
    Connecting,
    Connected,
    // Client: Verbindung abgelehnt oder beendet. Host bleibt bei Listening, wenn ein Client geht.
    Failed,
};

struct TransportStats
{
    TransportState State = TransportState::Stopped;
    bool IsHost = false;
    unsigned Connections = 0;
    int32_t PingMs = -1;
    float Quality = -1.0f;
    int32_t SendRate = -1;
    uint64_t PacketsToSteam = 0;
    uint64_t PacketsFromSteam = 0;
    uint64_t BytesToSteam = 0;
    uint64_t BytesFromSteam = 0;
    // Pakete des Spiels, bevor die Steam-Verbindung stand.
    uint64_t Dropped = 0;
    // Kontrollkanal: höchster Füllstand der beiden Warteschlangen (Grenze 128) und von SendControl wegen voller
    // Warteschlange abgelehnte Nachrichten, seit dem Start.
    uint64_t ControlOutPeak = 0, ControlInPeak = 0, ControlRefused = 0;
    std::string Route;
    // Grund für Failed oder letzte Meldung, ohne IDs und Adressen.
    std::string Message;
};

std::string_view ToString(TransportState State);

// Lesbare Meldung zum Ende einer Verbindung, ohne IDs und Adressen. Reason aus EndReason, WasConnected: Steam hatte die
// Verbindung schon aufgebaut. Unterscheidet bewusstes Verlassen, Ablehnung, Abbruch der Leitung und nie erreichten Host.
std::string EndMessage(bool Host, SteamConnectionState State, int32_t Reason, bool WasConnected);

// Grund der Trennung, wenn die Eingangsschlange der Kontrollnachrichten voll ist: Die Nachricht ist gültig, das Spiel holt
// sie nur nicht ab (client-haenger-nach-niederlage). Getrennt von "Ungueltige oder unerwartete Kontrollnachricht".
std::string ControlQueueFullMessage(size_t Limit);

// Lokales Verbindungstoken, nicht SteamID oder vom Client behaupteter Spielerindex.
// Nach Disconnect/Neustart niemals wiederverwenden. Spielzuordnung liegt beim Host.
struct ControlMessage
{
    uint64_t Peer = 0;
    Protocol::Control Value;
};

class Transport
{
public:
    explicit Transport(std::shared_ptr<SteamSockets> Sockets, TransportOptions Options = {});
    ~Transport();
    Transport(const Transport&) = delete;
    Transport& operator=(const Transport&) = delete;

    // Nimmt Verbindungen per P2P und über 127.0.0.1 an, je Client ein eigener UDP-Socket zum Spiel.
    bool StartHost();
    // Verbindet per P2P zum Konto des Hosts.
    bool StartClient(uint64_t HostSteamId);
    // Verbindet über 127.0.0.1 zum Host auf demselben PC.
    bool StartLoopbackClient();
    // Beendet Verbindungen und Thread, gibt die UDP-Ports frei. Darf mehrfach aufgerufen werden.
    void Stop();

    TransportStats Stats() const;
    bool Running() const { return Active; }
    std::vector<uint64_t> ControlPeers() const;
    // Host, wiedereintritt-inventar: SteamID des Kontos hinter einem Peer, LoopbackAccount für eine Verbindung über 127.0.0.1,
    // 0 für einen unbekannten Peer. Bleibt über
    // Trennung und Neustart gleich, anders als der Peer selbst. Nur zum Wiedererkennen beim Host, nie ins Log.
    uint64_t PeerAccount(uint64_t Peer) const;
    // Erstes Testkonto einer Verbindung über 127.0.0.1 (lokaler Testmodus, ohne Steam-Identität), weitere gleichzeitige Verbindungen
    // zählen hoch. Keine gültige SteamID eines Einzelkontos.
    static constexpr uint64_t LoopbackAccount = 1;
    // Host: lokaler UDP-Port, von dem der Tunnel die Spielpakete dieses Peers an den Listen-Server schickt, 0 für einen unbekannten
    // Peer. Das Spiel sieht ihn als Gegenadresse der Verbindung; so findet Sync den Controller des Peers. Siehe docs/MEHR_SPIELER.md.
    uint16_t PeerGamePort(uint64_t Peer) const;
    // Host: SteamIDs der aktuellen Lobby-Mitglieder, vom Game Thread. Erst danach nimmt der Host P2P-Verbindungen an,
    // und nur von diesen Konten. ClearLobbyMembers heißt: keine Lobby, alle P2P-Verbindungen werden abgelehnt.
    // Jeder Aufruf ist eine neue Liste; nur neue Listen bringen die Frist eines fehlenden Mitspielers voran.
    void SetLobbyMembers(std::vector<uint64_t> SteamIds);
    // Host, lobby-rauswurf: Die Liste von Steam ist gerade unbrauchbar (leer, ohne eigenes Konto, unvollständig). Neue
    // Verbindungen warten und werden abgelehnt, verbundene Mitspieler behalten ihren Platz, ihre Frist steht.
    void SetLobbyListUnusable(LobbyListState State);
    void ClearLobbyMembers();
    // Nur bereits gepruefte Verbindung; false bei Disconnect, vollem Puffer oder falschem Format.
    bool SendControl(uint64_t Peer, const Protocol::Control& Value);
    // Auf dem Game Thread abholen; der Netzwerkthread fasst keine Spielobjekte an.
    std::vector<ControlMessage> TakeControlMessages();
    // Nur Nachrichten dieses Typs, in Empfangsreihenfolge; alle anderen bleiben für TakeControlMessages liegen.
    std::vector<ControlMessage> TakeControlMessages(uint16_t Type);

private:
    struct Link;
    enum class Mode
    {
        Host,
        ClientP2P,
        ClientLoopback,
    };

    bool Begin(Mode Role, uint64_t Remote);
    bool Open(Mode Role, uint64_t Remote);
    void Run();
    void HandleChanges();
    void Pump(Link& Entry);
    void Close(uint32_t Connection, int32_t Reason);
    void Publish(TransportState State, std::string Message);
    void UpdateTotals();
    void Reject(Link& Entry, const std::string& Reason);
    bool ReceiveFrame(Link& Entry, std::span<const uint8_t> Bytes);
    void AttachSim(Link& Entry);
    void FlushSim(Link& Entry, uint64_t NowMs);
    void SendGame(Link& Entry, std::span<const uint8_t> Bytes);
    enum class Admission
    {
        Accept,
        Wait,
        Refuse,
    };
    Admission Admit(uint64_t SteamId, std::string& Why) const;
    void HandleIncoming(const SteamStatusChange& Change);
    void AcceptIncoming(SteamConnection Connection, uint64_t SteamId);
    void Refuse(SteamConnection Connection, int32_t Reason, const std::string& Why);
    void CheckPending();
    void CheckMembership();

    std::shared_ptr<SteamSockets> Sockets;
    TransportOptions Options;
    std::atomic<bool> Active = false;
    std::thread Worker;
    Mode Role = Mode::Host;
    SteamListenSocket ListenP2P = 0;
    SteamListenSocket ListenLoopback = 0;
    uint64_t OwnSteamId = 0;
    // Host: eingehende P2P-Verbindungen, deren Konto Steam noch nicht als Lobby-Mitglied meldet. Belegen keinen Platz.
    struct PendingPeer
    {
        SteamConnection Connection = 0;
        uint64_t SteamId = 0;
        uint64_t Since = 0;
    };
    std::vector<PendingPeer> PendingPeers;
    mutable std::mutex AuthLock;
    bool LobbyKnown = false;
    std::vector<uint64_t> LobbyMembers;
    // Nummer, Zustand und Zeit der letzten Liste, unter AuthLock.
    uint64_t LobbySequence = 0;
    LobbyListState LobbyState = LobbyListState::Empty;
    uint64_t LobbyAtMs = 0;
    std::unique_ptr<std::vector<Link>> Links;
    uint64_t ClosedPacketsTo = 0, ClosedPacketsFrom = 0, ClosedBytesTo = 0, ClosedBytesFrom = 0, ClosedDropped = 0;

    mutable std::mutex StatsLock;
    TransportStats Current;
    mutable std::mutex ControlLock;
    std::vector<uint64_t> Peers;
    struct PeerInfo
    {
        uint64_t Peer = 0, Account = 0;
        uint16_t GamePort = 0;
        bool Loopback = false;
    };
    std::vector<PeerInfo> PeerAccounts; // unter ControlLock wie Peers
    struct PendingControl { uint64_t Peer; std::vector<uint8_t> Bytes; };
    std::vector<PendingControl> Outgoing;
    std::vector<ControlMessage> Incoming;
    std::atomic<uint64_t> ControlOutPeak = 0, ControlInPeak = 0, ControlRefused = 0;
};

// Testschalter aus der Kommandozeile des Spiels: -ddcoop_transport=host, =loopback oder =<SteamID64 des Hosts>.
struct TransportRequest
{
    enum class Kind
    {
        Host,
        Loopback,
        Client,
    };
    Kind Role = Kind::Host;
    uint64_t HostSteamId = 0;
};

std::optional<TransportRequest> ParseTransportRequest(std::wstring_view CommandLine);
// Testschalter -ddcoop_clientport=<Port>: UDP-Port, an dem das Client-Spiel den Tunnel erreicht, statt TransportOptions::ClientPort.
// Nur für mehrere Client-Instanzen auf einem PC; nullopt ohne Schalter oder mit ungültigem Wert (0, über 65535, keine Zahl).
std::optional<uint16_t> ParseClientPort(std::wstring_view CommandLine);
}
