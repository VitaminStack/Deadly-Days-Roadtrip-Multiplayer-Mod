// winsock2.h muss vor windows.h stehen.
#include <winsock2.h>
#include <ws2tcpip.h>

#include "Net/Transport.h"

#include <cwchar>
#include <algorithm>
#include <format>
#include <string>
#include <vector>

#include "Core/Log.h"
#include "Core/Version.h"

#pragma comment(lib, "ws2_32.lib")

namespace Net
{
struct Transport::Link
{
    SteamConnection Connection = 0;
    SOCKET Udp = INVALID_SOCKET;
    sockaddr_in GameAddress{};
    bool HasGameAddress = false;
    bool Connected = false;
    bool Ready = false;
    bool Rejected = false;
    uint64_t Peer = 0;
    // Von Steam bestätigtes Konto der Gegenseite beim Host, 0 über 127.0.0.1.
    uint64_t SteamId = 0;
    // Bewertung der Lobby-Listen für dieses Konto, siehe LobbyMembership.h.
    MemberWatch Membership;
    MemberVerdict LastVerdict = MemberVerdict::Present;
    // Letzter Empfang von Steam, GetTickCount64.
    uint64_t LastReceiveMs = 0;
    ULONGLONG HandshakeStarted = 0;
    uint64_t PacketsToSteam = 0, BytesToSteam = 0, PacketsFromSteam = 0, BytesFromSteam = 0, Dropped = 0;
    // Nur mit TransportOptions::Sim, ausgehende Richtung.
    std::shared_ptr<NetSimQueue> Sim;
};

namespace
{
std::atomic<uint64_t> NextPeer = 1;
constexpr size_t MaxControlQueue = 128;
// Mehr wartende Fremdverbindungen nimmt der Host nicht an, damit Versuche in Serie nichts aufstauen.
constexpr size_t MaxPendingPeers = 4;
sockaddr_in LoopbackUdp(uint16_t Port)
{
    sockaddr_in Address{};
    Address.sin_family = AF_INET;
    Address.sin_port = htons(Port);
    Address.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    return Address;
}

// Lokaler Port eines gebundenen UDP-Sockets, 0 bei Fehler.
uint16_t LocalPort(SOCKET Socket)
{
    sockaddr_in Address{};
    int Size = sizeof(Address);
    if (Socket == INVALID_SOCKET || getsockname(Socket, reinterpret_cast<sockaddr*>(&Address), &Size) != 0)
        return 0;
    return ntohs(Address.sin_port);
}

SOCKET OpenUdp(uint16_t Port)
{
    const SOCKET Socket = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
    const sockaddr_in Address = LoopbackUdp(Port);
    if (Socket == INVALID_SOCKET || bind(Socket, reinterpret_cast<const sockaddr*>(&Address), sizeof(Address)) != 0)
    {
        Core::Log::Error("Transport: UDP-Port {} nicht verfügbar, Fehler {}", Port, WSAGetLastError());
        if (Socket != INVALID_SOCKET)
            closesocket(Socket);
        return INVALID_SOCKET;
    }
    u_long NonBlocking = 1;
    ioctlsocket(Socket, FIONBIO, &NonBlocking);
    return Socket;
}

bool IsEnd(SteamConnectionState State)
{
    return State == SteamConnectionState::ClosedByPeer || State == SteamConnectionState::ProblemDetectedLocally;
}
}

namespace
{
// Diagnose: "0x101 x3, 0x900 x60" fuer die wartenden Kontrollnachrichten, sortiert nach Typ.
std::string ControlTypeCounts(const std::vector<ControlMessage>& Waiting)
{
    std::vector<std::pair<uint16_t, int>> Counts;
    for (const auto& Item : Waiting)
    {
        auto Found = std::find_if(Counts.begin(), Counts.end(), [&](const auto& Pair) { return Pair.first == Item.Value.Type; });
        if (Found == Counts.end())
            Counts.push_back({Item.Value.Type, 1});
        else
            ++Found->second;
    }
    std::sort(Counts.begin(), Counts.end());
    std::string Out;
    for (const auto& [Type, Count] : Counts)
        Out += std::format("{}0x{:X} x{}", Out.empty() ? "" : ", ", Type, Count);
    return Out;
}
}

std::string ControlQueueFullMessage(size_t Limit)
{
    return "Control messages are piling up (" + std::to_string(Limit) +
           " waiting), the game does not pick them up. The game thread is probably stuck, see lines \"Spielthread\" in the log";
}

std::string EndMessage(bool Host, SteamConnectionState State, int32_t Reason, bool WasConnected)
{
    if (State == SteamConnectionState::ClosedByPeer)
    {
        switch (Reason)
        {
        case EndReason::HostLeft:
            return "The host left the session";
        case EndReason::ClientLeft:
            return "Your teammate left the session";
        case EndReason::Rejected:
            return Host ? "Your teammate refused the connection"
                        : "The host refused the connection (different mod version or game build)";
        case EndReason::Busy:
            return "The host's session is full";
        case EndReason::NotAuthorized:
            return Host ? "Your teammate is no longer in the lobby"
                        : "The host refused the connection: not a member of its lobby";
        default:
            return Host ? "Your teammate ended the connection" : "The host ended the connection";
        }
    }
    // Steam hat selbst aufgegeben, meist nach seinem Zeitlimit ohne Antwort der Gegenseite.
    if (Host)
        return "Connection to your teammate lost";
    return WasConnected ? "Connection to the host lost" : "Host not reachable";
}

std::string_view ToString(TransportState State)
{
    switch (State)
    {
    case TransportState::Stopped:
        return "aus";
    case TransportState::Listening:
        return "wartet auf Clients";
    case TransportState::Connecting:
        return "verbindet";
    case TransportState::Connected:
        return "verbunden";
    case TransportState::Failed:
        return "fehlgeschlagen";
    }
    return "unbekannt";
}

Transport::Transport(std::shared_ptr<SteamSockets> SocketsIn, TransportOptions OptionsIn)
    : Sockets(std::move(SocketsIn)), Options(OptionsIn), Links(std::make_unique<std::vector<Link>>())
{
}

Transport::~Transport()
{
    Stop();
}

bool Transport::StartHost()
{
    return Begin(Mode::Host, 0);
}

bool Transport::StartClient(uint64_t HostSteamId)
{
    if (!HostSteamId)
    {
        Publish(TransportState::Failed, "No SteamID for the host");
        return false;
    }
    return Begin(Mode::ClientP2P, HostSteamId);
}

bool Transport::StartLoopbackClient()
{
    return Begin(Mode::ClientLoopback, 0);
}

bool Transport::Begin(Mode RoleIn, uint64_t Remote)
{
    if (Active || !Sockets)
    {
        Core::Log::Warn("Transport: läuft schon oder ohne Steam");
        return false;
    }
    WSADATA Data;
    WSAStartup(MAKEWORD(2, 2), &Data);
    Role = RoleIn;
    Options.Identity.Host = Role == Mode::Host;
    // Beide Seiten müssen denselben Spiel-Build haben; ohne erkannten Build (Tests) bleibt der Standard.
    if (const uint32_t Build = Core::ActiveBuild())
        Options.Identity.Build = Build;
    {
        std::lock_guard Guard(StatsLock);
        Current = {};
        Current.IsHost = Role == Mode::Host;
        ControlOutPeak = ControlInPeak = ControlRefused = 0;
    }
    if (!Open(Role, Remote))
    {
        for (Link& Entry : *Links)
        {
            Sockets->Close(Entry.Connection, EndReason::Generic);
            if (Entry.Udp != INVALID_SOCKET)
                closesocket(Entry.Udp);
        }
        Links->clear();
        if (ListenP2P)
            Sockets->CloseListen(ListenP2P);
        if (ListenLoopback)
            Sockets->CloseListen(ListenLoopback);
        ListenP2P = ListenLoopback = 0;
        WSACleanup();
        return false;
    }
    if (Options.Sim.Enabled())
        Core::Log::Warn("Netzsimulation aktiv, nur für Tests: {}", Describe(Options.Sim));
    Active = true;
    Worker = std::thread(&Transport::Run, this);
    return true;
}

bool Transport::Open(Mode RoleIn, uint64_t Remote)
{
    Sockets->InitRelayNetworkAccess();
    if (RoleIn == Mode::Host)
    {
        OwnSteamId = Sockets->OwnSteamId();
        ListenP2P = Sockets->ListenP2P(Options.VirtualPort);
        // 127.0.0.1 ohne Steam-Authentifizierung nur im ausdrücklichen Testmodus.
        ListenLoopback = Options.AllowLoopback ? Sockets->ListenLoopback(Options.LoopbackPort) : 0;
        if (!ListenP2P && !ListenLoopback)
        {
            Publish(TransportState::Failed, "Steam does not accept connections");
            return false;
        }
        Core::Log::Info("Transport: Host wartet auf Clients (P2P {}, nur {}, 127.0.0.1:{} {}), leitet an UDP {}",
                        ListenP2P ? "bereit" : "abgelehnt",
                        Options.Peers == PeerPolicy::Lobby ? "Lobby-Mitglieder" : "bestätigte Steam-Konten (Testschalter)",
                        Options.LoopbackPort,
                        !Options.AllowLoopback ? "aus" : ListenLoopback ? "bereit (Testmodus)" : "abgelehnt",
                        Options.GamePort);
        Publish(TransportState::Listening, "Waiting for clients");
        return true;
    }

    const SOCKET Udp = OpenUdp(Options.ClientPort);
    if (Udp == INVALID_SOCKET)
    {
        Publish(TransportState::Failed, "UDP-Port " + std::to_string(Options.ClientPort) + " is in use");
        return false;
    }
    const SteamConnection Connection = RoleIn == Mode::ClientP2P ? Sockets->ConnectP2P(Remote, Options.VirtualPort)
                                                                 : Sockets->ConnectLoopback(Options.LoopbackPort);
    // Steam lehnt etwa P2P zum eigenen Konto mit Handle 0 ab.
    if (!Connection)
    {
        closesocket(Udp);
        Publish(TransportState::Failed, "Steam refused the connection");
        return false;
    }
    Link Entry;
    Entry.Connection = Connection;
    Entry.Udp = Udp;
    AttachSim(Entry);
    Links->push_back(Entry);
    Core::Log::Info("Transport: Client verbindet über {}, Spiel auf UDP {}", RoleIn == Mode::ClientP2P ? "P2P" : "127.0.0.1",
                    Options.ClientPort);
    Publish(TransportState::Connecting, "Connecting to the host");
    return true;
}

void Transport::Stop()
{
    if (!Active.exchange(false))
        return;
    if (Worker.joinable())
        Worker.join();
    // Die Gegenseite erfährt so, dass jemand bewusst gegangen ist, und nicht nur die Leitung fehlt.
    const int32_t Reason = Role == Mode::Host ? EndReason::HostLeft : EndReason::ClientLeft;
    for (Link& Entry : *Links)
    {
        Sockets->Close(Entry.Connection, Reason);
        if (Entry.Udp != INVALID_SOCKET)
            closesocket(Entry.Udp);
    }
    Links->clear();
    for (const PendingPeer& Waiting : PendingPeers)
        Sockets->Close(Waiting.Connection, Reason);
    PendingPeers.clear();
    ClearLobbyMembers();
    {
        std::lock_guard Guard(ControlLock);
        Peers.clear();
        PeerAccounts.clear();
        Incoming.clear();
        Outgoing.clear();
    }
    if (ListenP2P)
        Sockets->CloseListen(ListenP2P);
    if (ListenLoopback)
        Sockets->CloseListen(ListenLoopback);
    ListenP2P = ListenLoopback = 0;
    WSACleanup();
    Publish(TransportState::Stopped, "Stopped");
    Core::Log::Info("Transport: beendet");
}

TransportStats Transport::Stats() const
{
    std::lock_guard Guard(StatsLock);
    return Current;
}

std::vector<uint64_t> Transport::ControlPeers() const
{
    std::lock_guard Guard(ControlLock);
    return Peers;
}

uint64_t Transport::PeerAccount(uint64_t Peer) const
{
    std::lock_guard Guard(ControlLock);
    for (const PeerInfo& Known : PeerAccounts)
        if (Known.Peer == Peer)
            return Known.Account;
    return 0;
}

uint16_t Transport::PeerGamePort(uint64_t Peer) const
{
    std::lock_guard Guard(ControlLock);
    for (const PeerInfo& Known : PeerAccounts)
        if (Known.Peer == Peer)
            return Known.GamePort;
    return 0;
}

bool Transport::SendControl(uint64_t Peer, const Protocol::Control& Value)
{
    auto Bytes = Protocol::EncodeControl(Value);
    if (Bytes.empty())
        return false;
    std::lock_guard Guard(ControlLock);
    if (!Active || std::find(Peers.begin(), Peers.end(), Peer) == Peers.end())
        return false;
    if (Outgoing.size() >= MaxControlQueue)
    {
        ++ControlRefused;
        return false;
    }
    Outgoing.push_back({Peer, std::move(Bytes)});
    if (Outgoing.size() > ControlOutPeak)
        ControlOutPeak = Outgoing.size();
    return true;
}

void Transport::SetLobbyMembers(std::vector<uint64_t> SteamIds)
{
    std::lock_guard Guard(AuthLock);
    LobbyKnown = true;
    LobbyMembers = std::move(SteamIds);
    LobbyState = LobbyListState::Valid;
    ++LobbySequence;
    LobbyAtMs = GetTickCount64();
}

void Transport::SetLobbyListUnusable(LobbyListState State)
{
    std::lock_guard Guard(AuthLock);
    LobbyKnown = true;
    LobbyMembers.clear();
    LobbyState = State == LobbyListState::Valid ? LobbyListState::Empty : State;
    ++LobbySequence;
    LobbyAtMs = GetTickCount64();
}

void Transport::ClearLobbyMembers()
{
    std::lock_guard Guard(AuthLock);
    LobbyKnown = false;
    LobbyMembers.clear();
    LobbyState = LobbyListState::Empty;
    ++LobbySequence;
    LobbyAtMs = 0;
}

// Zugriffskontrolle vor Accept. Der Versions-Handshake danach prüft nur die Kompatibilität, nie die Berechtigung.
Transport::Admission Transport::Admit(uint64_t SteamId, std::string& Why) const
{
    if (!SteamId)
    {
        Why = "ohne von Steam bestätigte Identität";
        return Admission::Refuse;
    }
    if (SteamId == OwnSteamId)
    {
        Why = "vom eigenen Konto";
        return Admission::Refuse;
    }
    if (Options.Peers == PeerPolicy::AnyAccount)
        return Admission::Accept;
    std::lock_guard Guard(AuthLock);
    if (!LobbyKnown)
    {
        Why = "ohne offene Lobby";
        return Admission::Refuse;
    }
    if (std::find(LobbyMembers.begin(), LobbyMembers.end(), SteamId) != LobbyMembers.end())
        return Admission::Accept;
    Why = LobbyState == LobbyListState::Valid ? "von einem Konto außerhalb der Lobby"
                                              : "während die Lobby-Liste unbrauchbar ist";
    return Admission::Wait;
}

void Transport::Refuse(SteamConnection Connection, int32_t Reason, const std::string& Why)
{
    // Keine SteamID und keine Adresse ins Log, nur der Grund.
    Core::Log::Warn("Transport: eingehende Verbindung abgelehnt, {}", Why);
    Sockets->Close(Connection, Reason);
}

void Transport::AcceptIncoming(SteamConnection Connection, uint64_t SteamId)
{
    if (Links->size() >= Options.MaxClients)
    {
        Refuse(Connection, EndReason::Busy, "die Sitzung ist voll");
        return; // Kein frei behaupteter Spielerindex.
    }
    if (!Sockets->Accept(Connection))
    {
        Refuse(Connection, EndReason::Generic, "Steam hat das Annehmen abgelehnt");
        return;
    }
    Link NewLink;
    NewLink.Connection = Connection;
    NewLink.SteamId = SteamId;
    NewLink.Udp = OpenUdp(0);
    if (NewLink.Udp == INVALID_SOCKET)
    {
        Sockets->Close(Connection, EndReason::Generic);
        return;
    }
    NewLink.GameAddress = LoopbackUdp(Options.GamePort);
    NewLink.HasGameAddress = true;
    AttachSim(NewLink);
    Links->push_back(NewLink);
    Core::Log::Info("Transport: eingehende Verbindung {} angenommen, {} Client(s)",
                    SteamId ? "eines berechtigten Kontos" : "über 127.0.0.1 (Testmodus)", Links->size());
}

void Transport::HandleIncoming(const SteamStatusChange& Change)
{
    if (ListenLoopback && Change.ListenSocket == ListenLoopback)
    {
        // Nur offen, wenn AllowLoopback gesetzt ist. Steam prüft dort keine Identität.
        AcceptIncoming(Change.Connection, 0);
        return;
    }
    if (!ListenP2P || Change.ListenSocket != ListenP2P)
    {
        Refuse(Change.Connection, EndReason::NotAuthorized, "an unbekanntem Listen-Socket");
        return;
    }
    std::string Why;
    switch (Admit(Change.RemoteSteamId, Why))
    {
    case Admission::Accept:
        AcceptIncoming(Change.Connection, Change.RemoteSteamId);
        return;
    case Admission::Refuse:
        Refuse(Change.Connection, EndReason::NotAuthorized, Why);
        return;
    case Admission::Wait:
        break;
    }
    // Steam meldet dem Host den Beitritt zur Lobby eventuell erst nach dem Verbindungsversuch. Kurz warten, nie freigeben.
    const bool Again = std::any_of(PendingPeers.begin(), PendingPeers.end(),
                                   [&](const PendingPeer& Waiting) { return Waiting.SteamId == Change.RemoteSteamId; });
    if (Again || PendingPeers.size() >= MaxPendingPeers)
    {
        Refuse(Change.Connection, EndReason::NotAuthorized, Again ? "Konto wartet schon" : "zu viele wartende Verbindungen");
        return;
    }
    PendingPeers.push_back({Change.Connection, Change.RemoteSteamId, GetTickCount64()});
    Core::Log::Info("Transport: Verbindung {}, warte bis zu {} ms auf die Lobby", Why, Options.AuthorizeWaitMs);
}

void Transport::CheckPending()
{
    const uint64_t Now = GetTickCount64();
    std::vector<PendingPeer> Waiting;
    Waiting.swap(PendingPeers);
    for (const PendingPeer& Entry : Waiting)
    {
        std::string Why;
        const Admission Verdict = Admit(Entry.SteamId, Why);
        if (Verdict == Admission::Accept)
            AcceptIncoming(Entry.Connection, Entry.SteamId);
        else if (Verdict == Admission::Refuse || Now - Entry.Since >= Options.AuthorizeWaitMs)
            Refuse(Entry.Connection, EndReason::NotAuthorized, Why);
        else
            PendingPeers.push_back(Entry);
    }
}

// Verlässt ein verbundenes Konto die Lobby, verliert es die Berechtigung. Getrennt wird erst, wenn das Konto lange genug und
// mehrmals hintereinander in gültigen Listen fehlt; leere oder veraltete Listen und ein stehender Game Thread trennen
// niemanden (lobby-rauswurf, LobbyMembership.h). Logzeilen nur bei Änderungen, ohne IDs.
void Transport::CheckMembership()
{
    if (Options.Peers != PeerPolicy::Lobby)
        return;
    const uint64_t Now = GetTickCount64();
    uint64_t Sequence = 0, AtMs = 0;
    LobbyListState State = LobbyListState::Empty;
    std::vector<uint64_t> Members;
    {
        std::lock_guard Guard(AuthLock);
        if (!LobbyKnown)
            return;
        Sequence = LobbySequence;
        State = LobbyState;
        AtMs = LobbyAtMs;
        Members = LobbyMembers;
    }
    const size_t Count = Members.size();
    const MembershipRules Rules{Options.RevokeAfterMs, Options.RevokeMinMisses};
    std::vector<uint32_t> Revoked;
    for (Link& Entry : *Links)
    {
        if (!Entry.SteamId || Entry.Rejected)
            continue;
        const bool Contains = std::find(Members.begin(), Members.end(), Entry.SteamId) != Members.end();
        const uint64_t MissedBefore = Entry.Membership.MissingMs;
        const MemberVerdict Verdict = Judge(Entry.Membership, Rules, Sequence, State, Contains, Now);
        const MemberVerdict Last = Entry.LastVerdict;
        Entry.LastVerdict = Verdict;
        if (Verdict == Last)
            continue;
        const uint64_t Received = Entry.LastReceiveMs ? Now - Entry.LastReceiveMs : 0;
        switch (Verdict)
        {
        case MemberVerdict::Present:
            Core::Log::Info("Transport: Mitspieler wieder in der Lobby-Liste ({} Mitglieder), hat {} ms angerechnet gefehlt",
                            Count, MissedBefore);
            break;
        case MemberVerdict::Missing:
            if (Last == MemberVerdict::Present)
                Core::Log::Warn("Transport: Mitspieler fehlt in der gültigen Lobby-Liste ({} Mitglieder), trennt nach {} ms, "
                                "letzter Empfang vor {} ms",
                                Count, Options.RevokeAfterMs, Received);
            else
                Core::Log::Info("Transport: Lobby-Liste wieder gültig ({} Mitglieder), Mitspieler fehlt weiter, {} ms angerechnet",
                                Count, Entry.Membership.MissingMs);
            break;
        case MemberVerdict::Paused:
            Core::Log::Warn("Transport: Lobby-Liste unbrauchbar ({}), Frist für den Mitspieler steht bei {} ms, letzter "
                            "Empfang vor {} ms",
                            ToString(State), Entry.Membership.MissingMs, Received);
            break;
        case MemberVerdict::Revoke:
            Core::Log::Warn("Transport: Mitspieler fehlt seit {} ms in {} gültigen Lobby-Listen hintereinander (zuletzt {} "
                            "Mitglieder, Liste vor {} ms, letzter Empfang vor {} ms), trenne mit Grund {}",
                            Entry.Membership.MissingMs, Entry.Membership.Misses, Count, AtMs ? Now - AtMs : 0, Received,
                            EndReason::NotAuthorized);
            Revoked.push_back(Entry.Connection);
            break;
        }
    }
    for (const uint32_t Connection : Revoked)
    {
        Core::Log::Warn("Transport: Mitspieler ist nicht mehr in der Lobby, Verbindung getrennt");
        Close(Connection, EndReason::NotAuthorized);
        bool AnyConnected = false;
        for (const Link& Other : *Links)
            AnyConnected |= Other.Ready;
        Publish(AnyConnected ? TransportState::Connected : TransportState::Listening,
                AnyConnected ? "Connected"
                             : EndMessage(true, SteamConnectionState::ClosedByPeer, EndReason::NotAuthorized, true));
    }
}

std::vector<ControlMessage> Transport::TakeControlMessages()
{
    std::lock_guard Guard(ControlLock);
    std::vector<ControlMessage> Result;
    Result.swap(Incoming);
    return Result;
}

std::vector<ControlMessage> Transport::TakeControlMessages(uint16_t Type)
{
    std::lock_guard Guard(ControlLock);
    std::vector<ControlMessage> Result;
    const auto Split = std::stable_partition(Incoming.begin(), Incoming.end(),
                                             [Type](const ControlMessage& Message) { return Message.Value.Type != Type; });
    Result.assign(std::make_move_iterator(Split), std::make_move_iterator(Incoming.end()));
    Incoming.erase(Split, Incoming.end());
    return Result;
}

void Transport::Publish(TransportState State, std::string Message)
{
    std::lock_guard Guard(StatsLock);
    Current.State = State;
    Current.Message = std::move(Message);
}

void Transport::Close(uint32_t Connection, int32_t Reason)
{
    for (auto It = Links->begin(); It != Links->end(); ++It)
        if (It->Connection == Connection)
        {
            {
                std::lock_guard Guard(ControlLock);
                const uint64_t Peer = It->Peer;
                std::erase(Peers, Peer);
                std::erase_if(PeerAccounts, [Peer](const PeerInfo& Item) { return Item.Peer == Peer; });
                std::erase_if(Incoming, [Peer](const auto& Item) { return Item.Peer == Peer; });
                std::erase_if(Outgoing, [Peer](const auto& Item) { return Item.Peer == Peer; });
            }
            Sockets->Close(Connection, Reason);
            if (It->Udp != INVALID_SOCKET)
                closesocket(It->Udp);
            ClosedPacketsTo += It->PacketsToSteam;
            ClosedPacketsFrom += It->PacketsFromSteam;
            ClosedBytesTo += It->BytesToSteam;
            ClosedBytesFrom += It->BytesFromSteam;
            ClosedDropped += It->Dropped;
            Links->erase(It);
            return;
        }
}

void Transport::HandleChanges()
{
    for (const SteamStatusChange& Change : Sockets->TakeStatusChanges())
    {
        Link* Entry = nullptr;
        for (Link& Candidate : *Links)
            if (Candidate.Connection == Change.Connection)
                Entry = &Candidate;

        const auto Pending = std::find_if(PendingPeers.begin(), PendingPeers.end(),
                                          [&](const PendingPeer& Waiting) { return Waiting.Connection == Change.Connection; });
        if (Change.State == SteamConnectionState::Connecting && Change.ListenSocket && Role == Mode::Host && !Entry &&
            Pending == PendingPeers.end())
        {
            HandleIncoming(Change);
        }
        else if (IsEnd(Change.State) && Pending != PendingPeers.end())
        {
            // Die Gegenseite hat aufgegeben, bevor die Lobby sie bestätigt hat. Handle bei Steam freigeben.
            Sockets->Close(Change.Connection, EndReason::Generic);
            PendingPeers.erase(Pending);
        }
        else if (Change.State == SteamConnectionState::Connected && Entry)
        {
            Entry->Connected = true;
            Entry->HandshakeStarted = GetTickCount64();
            Entry->Peer = NextPeer.fetch_add(1);
            if (!Sockets->SendReliable(Entry->Connection, Protocol::Hello(Options.Identity)))
                Reject(*Entry, "Handshake could not be sent");
            const std::string Detail = Sockets->DetailedStatus(Change.Connection);
            const std::string Route = RouteSummary(Detail);
            {
                std::lock_guard Guard(StatsLock);
                Current.Route = Route;
            }
            Core::Log::Info("Transport: verbunden, Route {}", Route);
            // Erst nach geprueftem Hello als verbunden veroeffentlichen.
        }
        else if (IsEnd(Change.State) && Entry)
        {
            Core::Log::Warn("Transport: Verbindung beendet, Grund {} {}", Change.EndReason, MaskAddresses(Change.EndDebug));
            const std::string Message = EndMessage(Role == Mode::Host, Change.State, Change.EndReason, Entry->Connected);
            Close(Change.Connection, EndReason::Generic);
            Core::Log::Info("Transport: {}", Message);
            if (Role != Mode::Host)
                Publish(TransportState::Failed, Message);
            else
            {
                bool AnyConnected = false;
                for (const Link& Other : *Links)
                    AnyConnected |= Other.Ready;
                Publish(AnyConnected ? TransportState::Connected : TransportState::Listening,
                        AnyConnected ? "Connected" : Message);
            }
        }
    }
}

void Transport::Pump(Link& Entry)
{
    char Buffer[4096];
    // Spiel -> Steam
    for (;;)
    {
        sockaddr_in From{};
        int FromSize = sizeof(From);
        const int Size = recvfrom(Entry.Udp, Buffer, sizeof(Buffer), 0, reinterpret_cast<sockaddr*>(&From), &FromSize);
        if (Size <= 0)
            break;
        // Beim Client lernt der Tunnel die Adresse des Spiels aus dem ersten Paket, sie kann sich ändern.
        if (Role != Mode::Host)
        {
            Entry.GameAddress = From;
            Entry.HasGameAddress = true;
        }
        if (!Entry.Ready || Entry.Rejected)
        {
            ++Entry.Dropped;
            continue;
        }
        const auto Bytes = Protocol::Encode(Protocol::Kind::Game,
            {reinterpret_cast<const uint8_t*>(Buffer), static_cast<size_t>(Size)});
        // Mit Netzsimulation geht das Paket erst in FlushSim an Steam, oder gar nicht.
        if (Entry.Sim)
            Entry.Sim->Push(GetTickCount64(), Bytes, false);
        else
            SendGame(Entry, Bytes);
    }
    // Steam -> Spiel
    if (!Entry.Connected || Entry.Rejected)
        return; // Accept kann vor dem folgenden Connected-Callback schon Nachrichten bereitstellen.
    Sockets->Receive(Entry.Connection, 64, [this, &Entry](std::span<const uint8_t> Message) {
        Entry.LastReceiveMs = GetTickCount64();
        if (!Entry.Rejected && !ReceiveFrame(Entry, Message))
            Reject(Entry, Protocol::Explain(Message, Options.Identity));
    });
}

void Transport::AttachSim(Link& Entry)
{
    if (Options.Sim.Enabled())
        Entry.Sim = std::make_shared<NetSimQueue>(Options.Sim, static_cast<uint32_t>(GetTickCount64()) ^ Entry.Connection);
}

void Transport::SendGame(Link& Entry, std::span<const uint8_t> Bytes)
{
    if (!Sockets->Send(Entry.Connection, Bytes))
    {
        ++Entry.Dropped;
        return;
    }
    ++Entry.PacketsToSteam;
    // Ohne den Rahmen des Tunnels, wie bisher.
    if (const auto Frame = Protocol::Decode(Bytes))
        Entry.BytesToSteam += Frame->Payload.size();
}

void Transport::FlushSim(Link& Entry, uint64_t NowMs)
{
    if (!Entry.Sim)
        return;
    Entry.Sim->PopReady(NowMs, [this, &Entry](std::span<const uint8_t> Bytes, bool Reliable) {
        if (Entry.Rejected)
            return;
        if (!Reliable)
            SendGame(Entry, Bytes);
        else if (!Sockets->SendReliable(Entry.Connection, Bytes))
            Reject(Entry, "Control message could not be sent");
    });
}

void Transport::Reject(Link& Entry, const std::string& Reason)
{
    Entry.Rejected = true;
    Core::Log::Warn("Protokoll: {}", Reason);
    if (Role != Mode::Host)
    {
        Publish(TransportState::Failed, Reason);
        return;
    }
    // Andere verbundene Clients bleiben verbunden, der Host meldet nur ohne sie wieder Listening.
    const bool AnyConnected = std::any_of(Links->begin(), Links->end(), [](const Link& Other) { return Other.Ready && !Other.Rejected; });
    Publish(AnyConnected ? TransportState::Connected : TransportState::Listening, AnyConnected ? "Connected" : Reason);
}

bool Transport::ReceiveFrame(Link& Entry, std::span<const uint8_t> Bytes)
{
    const auto Frame = Protocol::Decode(Bytes);
    if (!Frame)
        return false;
    if (Frame->Type == Protocol::Kind::Hello)
    {
        if (!Entry.Connected || Entry.Ready || !Protocol::Matches(Frame->Payload, Options.Identity))
            return false;
        Entry.Ready = true;
        {
            std::lock_guard Guard(ControlLock);
            Peers.push_back(Entry.Peer);
            // Verbindungen über 127.0.0.1 (nur lokaler Testmodus) haben keine Steam-Identität. Jede bekommt das kleinste freie
            // Testkonto ab LoopbackAccount: Ein einzelner Testclient behält es über Trennung und Neubeitritt, mehrere bleiben getrennt.
            uint64_t Account = Entry.SteamId;
            if (!Account)
                for (Account = LoopbackAccount; std::any_of(PeerAccounts.begin(), PeerAccounts.end(),
                                                            [Account](const PeerInfo& Item) { return Item.Loopback && Item.Account == Account; });)
                    ++Account;
            PeerAccounts.push_back({Entry.Peer, Account, LocalPort(Entry.Udp), Entry.SteamId == 0});
        }
        Core::Log::Info("Protokoll: Build, Mod-Version und Gegenrolle bestaetigt");
        Publish(TransportState::Connected, "Connected");
        return true;
    }
    if (!Entry.Ready)
    {
        // Unreliable-Spielpakete duerfen das reliable Hello ueberholen, aber nie zum Spiel gelangen.
        ++Entry.Dropped;
        return Frame->Type == Protocol::Kind::Game;
    }
    if (Frame->Type == Protocol::Kind::Control)
    {
        auto Value = Protocol::DecodeControl(Frame->Payload);
        if (!Value)
            return false;
        std::string Waiting; // Diagnose: wartende Nachrichten je Typ, bei 64, 96 und voller Schlange
        {
            std::lock_guard Guard(ControlLock);
            const bool Full = Incoming.size() >= MaxControlQueue;
            if (!Full)
                Incoming.push_back({Entry.Peer, std::move(*Value)});
            if (Full || ((Incoming.size() == 64 || Incoming.size() == 96) && Incoming.size() > ControlInPeak))
                Waiting = ControlTypeCounts(Incoming);
            if (!Full)
            {
                if (Incoming.size() > ControlInPeak)
                    ControlInPeak = Incoming.size();
                if (!Waiting.empty())
                    Core::Log::Warn("Protokoll: {} Kontrollnachrichten warten auf Abholung: {}", Incoming.size(), Waiting);
                return true;
            }
        }
        Core::Log::Warn("Protokoll: Eingangsschlange voll, wartend je Typ: {}", Waiting);
        // Nicht still einen verlaesslichen Zustand verlieren. Eine volle Schlange heisst: Das Spiel holt nicht ab, die Nachricht
        // selbst ist in Ordnung (client-haenger-nach-niederlage). Reject ausserhalb von ControlLock.
        Reject(Entry, ControlQueueFullMessage(MaxControlQueue));
        return true;
    }
    if (Frame->Payload.empty() || Frame->Payload.size() > 4096)
        return false;
    if (Entry.HasGameAddress)
        sendto(Entry.Udp, reinterpret_cast<const char*>(Frame->Payload.data()), static_cast<int>(Frame->Payload.size()), 0,
               reinterpret_cast<const sockaddr*>(&Entry.GameAddress), sizeof(Entry.GameAddress));
    ++Entry.PacketsFromSteam;
    Entry.BytesFromSteam += Frame->Payload.size();
    return true;
}

void Transport::UpdateTotals()
{
    TransportStats Totals;
    Totals.PacketsToSteam = ClosedPacketsTo;
    Totals.PacketsFromSteam = ClosedPacketsFrom;
    Totals.BytesToSteam = ClosedBytesTo;
    Totals.BytesFromSteam = ClosedBytesFrom;
    Totals.Dropped = ClosedDropped;
    SteamQuality Best;
    unsigned Connected = 0;
    for (const Link& Entry : *Links)
    {
        Totals.PacketsToSteam += Entry.PacketsToSteam;
        Totals.PacketsFromSteam += Entry.PacketsFromSteam;
        Totals.BytesToSteam += Entry.BytesToSteam;
        Totals.BytesFromSteam += Entry.BytesFromSteam;
        Totals.Dropped += Entry.Dropped;
        if (Entry.Ready && !Entry.Rejected)
        {
            ++Connected;
            const SteamQuality Quality = Sockets->Quality(Entry.Connection);
            if (Quality.PingMs > Best.PingMs)
                Best = Quality;
        }
    }
    std::lock_guard Guard(StatsLock);
    Current.Connections = Connected;
    Current.PingMs = Best.PingMs;
    Current.Quality = Best.Quality;
    Current.SendRate = Best.SendRate;
    Current.PacketsToSteam = Totals.PacketsToSteam;
    Current.PacketsFromSteam = Totals.PacketsFromSteam;
    Current.BytesToSteam = Totals.BytesToSteam;
    Current.BytesFromSteam = Totals.BytesFromSteam;
    Current.Dropped = Totals.Dropped;
    Current.ControlOutPeak = ControlOutPeak;
    Current.ControlInPeak = ControlInPeak;
    Current.ControlRefused = ControlRefused;
}

void Transport::Run()
{
    ULONGLONG NextTotals = GetTickCount64() + Options.TotalsIntervalMs;
    ULONGLONG NextLog = GetTickCount64() + Options.StatsIntervalMs;
    while (Active)
    {
        Sockets->RunCallbacks();
        HandleChanges();
        if (Role == Mode::Host)
        {
            CheckPending();
            CheckMembership();
        }

        fd_set Readable;
        FD_ZERO(&Readable);
        for (const Link& Entry : *Links)
            if (Entry.Udp != INVALID_SOCKET && Readable.fd_count < FD_SETSIZE)
                FD_SET(Entry.Udp, &Readable);
        timeval Wait{0, 1000};
        if (Readable.fd_count)
            select(0, &Readable, nullptr, nullptr, &Wait);
        else
            Sleep(1);
        for (Link& Entry : *Links)
            if (Entry.Udp != INVALID_SOCKET)
            {
                Pump(Entry);
                if (Entry.Connected && !Entry.Ready && !Entry.Rejected &&
                    GetTickCount64() - Entry.HandshakeStarted >= Options.HandshakeTimeoutMs)
                    Reject(Entry, "Timeout during the version handshake");
            }

        std::vector<PendingControl> Pending;
        {
            std::lock_guard Guard(ControlLock);
            Pending.swap(Outgoing);
        }
        const uint64_t SimNow = GetTickCount64();
        for (const auto& Item : Pending)
            for (Link& Entry : *Links)
            {
                if (Entry.Peer != Item.Peer || !Entry.Ready || Entry.Rejected)
                    continue;
                if (Entry.Sim)
                    Entry.Sim->Push(SimNow, Item.Bytes, true);
                else if (!Sockets->SendReliable(Entry.Connection, Item.Bytes))
                    Reject(Entry, "Control message could not be sent");
            }
        for (Link& Entry : *Links)
            FlushSim(Entry, SimNow);
        std::vector<uint32_t> Rejected;
        for (const Link& Entry : *Links)
            if (Entry.Rejected)
                Rejected.push_back(Entry.Connection);
        for (const uint32_t Connection : Rejected)
            Close(Connection, EndReason::Rejected);

        const ULONGLONG Now = GetTickCount64();
        if (Now >= NextTotals)
        {
            NextTotals = Now + Options.TotalsIntervalMs;
            UpdateTotals();
        }
        if (Now >= NextLog)
        {
            NextLog = Now + Options.StatsIntervalMs;
            const TransportStats Snapshot = Stats();
            if (Snapshot.Connections)
                Core::Log::Info("Transport: {} Client(s), Ping {} ms, Qualität {:.2f}, zu Steam {} Pakete/{} B, von Steam {} "
                                "Pakete/{} B, verworfen {}, Kontrollkanal höchstens {} wartend zum Senden, {} zum Abholen, "
                                "{} abgelehnt, Steam-Senderate {} B/s",
                                Snapshot.Connections, Snapshot.PingMs, Snapshot.Quality, Snapshot.PacketsToSteam,
                                Snapshot.BytesToSteam, Snapshot.PacketsFromSteam, Snapshot.BytesFromSteam, Snapshot.Dropped,
                                Snapshot.ControlOutPeak, Snapshot.ControlInPeak, Snapshot.ControlRefused, Snapshot.SendRate);
            // Gemessene Werte der Simulation seit der letzten Zeile, ausgehende Richtung dieser Instanz.
            for (Link& Entry : *Links)
                if (Entry.Sim && Entry.Ready)
                    Core::Log::Info("Netzsimulation: {}, Steam-Ping {} ms", Describe(Entry.Sim->TakeStats()),
                                    Snapshot.PingMs);
        }
    }
}

std::optional<TransportRequest> ParseTransportRequest(std::wstring_view CommandLine)
{
    constexpr std::wstring_view Key = L"-ddcoop_transport=";
    const size_t At = CommandLine.find(Key);
    if (At == std::wstring_view::npos)
        return std::nullopt;
    std::wstring_view Value = CommandLine.substr(At + Key.size());
    Value = Value.substr(0, Value.find_first_of(L" \t\""));
    TransportRequest Request;
    if (Value == L"host")
        Request.Role = TransportRequest::Kind::Host;
    else if (Value == L"loopback")
        Request.Role = TransportRequest::Kind::Loopback;
    else
    {
        if (Value.empty() || Value.size() > 20 || Value.find_first_not_of(L"0123456789") != std::wstring_view::npos)
            return std::nullopt;
        Request.Role = TransportRequest::Kind::Client;
        Request.HostSteamId = std::wcstoull(std::wstring(Value).c_str(), nullptr, 10);
        if (!Request.HostSteamId)
            return std::nullopt;
    }
    return Request;
}

std::optional<uint16_t> ParseClientPort(std::wstring_view CommandLine)
{
    constexpr std::wstring_view Key = L"-ddcoop_clientport=";
    const size_t At = CommandLine.find(Key);
    if (At == std::wstring_view::npos)
        return std::nullopt;
    std::wstring_view Value = CommandLine.substr(At + Key.size());
    Value = Value.substr(0, Value.find_first_of(L" \t\""));
    if (Value.empty() || Value.size() > 5 || Value.find_first_not_of(L"0123456789") != std::wstring_view::npos)
        return std::nullopt;
    const unsigned long Port = std::wcstoul(std::wstring(Value).c_str(), nullptr, 10);
    if (!Port || Port > 65535)
        return std::nullopt;
    return static_cast<uint16_t>(Port);
}
}
