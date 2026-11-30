#include "Sync/DesyncState.h"
#include "Sync/ControlDispatch.h"

#include <algorithm>
#include <chrono>
#include <format>
#include <map>
#include <random>
#include "Core/Config.h"
#include "Core/Log.h"
#include "Game/DesyncAdapter.h"
#include "Net/Net.h"
#include "Sync/Sync.h"

namespace Sync
{
namespace
{
using namespace Desync;
bool Enabled = true;
DiagnosticSink PublishDiagnostics;
uint8_t Ignored = DefaultIgnored;
uint64_t NowMs()
{
    return static_cast<uint64_t>(std::chrono::duration_cast<std::chrono::milliseconds>(
        std::chrono::steady_clock::now().time_since_epoch()).count());
}
uint64_t NewRun()
{
    std::random_device Random;
    const auto Run = (uint64_t(Random()) << 32) | Random();
    return Run ? Run : 1;
}
std::string Fields(uint8_t Mask)
{
    std::string Text;
    for (unsigned i = 0; i < Count; ++i)
        if (Mask & Bit(i)) { if (!Text.empty()) Text += ", "; Text += Game::Desync::Names[i]; }
    return Text.empty() ? "-" : Text;
}
// Host: Stand je Client, denn jeder Client probt mit eigenem Lauf und eigener Folge.
struct RemoteProbe
{
    uint64_t RemoteRun = 0, RemoteNonce = 0, RemoteSequence = 0, LastReply = 0;
    Monitor HostMonitor;
    Comparison View;
    uint8_t LastAlerts = 0;
};

struct Runtime
{
    const uint64_t Run = NewRun();
    uint64_t World = 0, State = 0, Guid = 0, Peer = 0, Nonce = 0, Sequence = 0, ReplyRevision = 0;
    int32_t Day = -1;
    Game::NetRole Role = Game::NetRole::Standalone;
    uint64_t RemoteRun = 0, RemoteNonce = 0, RemoteSequence = 0;
    uint64_t NextCapture = 0, NextProbe = 0, LastReply = 0, NextHeartbeat = 0;
    std::optional<Game::DesyncCapture> Capture;
    Stability LocalStability;
    uint8_t Stable = 0;
    // opt-desync-bearbeitung, nur Client: wegen eigener Bearbeitung zurueckgehaltene Felder. RawStable ist die Stabilitaet ohne
    // diese Sperre; HeldMonitor zaehlt damit weiter, was ohne Sperre ein Alarm waere, nur fuer das Log.
    uint8_t Held = 0, RawStable = 0, SentHeld = 0, SentRawStable = 0, HeldAlerts = 0;
    Monitor HeldMonitor;
    Monitor HostMonitor;
    ReplyGate Gate;
    Packet Sent;
    Comparison View;
    std::string LastText;
    uint8_t LastAlerts = 0;
    std::map<uint64_t, RemoteProbe> Remotes; // nur Host

    // Host: Anzeige aus allen Clients. OK nur, wenn jeder Client frisch und gleich ist; jede Abweichung zählt.
    void Combine()
    {
        View = {};
        LastReply = 0;
        bool First = true;
        for (const auto& [RemotePeer, Remote] : Remotes)
        {
            View.Comparable = First ? Remote.View.Comparable : static_cast<uint8_t>(View.Comparable & Remote.View.Comparable);
            View.Different |= Remote.View.Different;
            View.Alerts |= Remote.View.Alerts;
            LastReply = First ? Remote.LastReply : std::min(LastReply, Remote.LastReply);
            First = false;
        }
    }

    void Publish(std::string Text, uint64_t Now)
    {
        if (PublishDiagnostics) PublishDiagnostics(Text);
        if (Text != LastText || Now >= NextHeartbeat)
        {
            if (View.Alerts) Core::Log::Warn("{}", Text);
            else Core::Log::Info("{}", Text);
            LastText = Text;
            NextHeartbeat = Now + 30000;
        }
    }
    void Describe(uint8_t Exclusions, uint64_t Now)
    {
        const auto Required = static_cast<uint8_t>(All & ~Exclusions);
        std::string Text;
        if (!LastReply || Now - LastReply > FreshMs)
        {
            View = {};
            HostMonitor = {};
            Text = "Desync: waiting for a fresh measurement from the other side";
        }
        else if (View.Alerts) Text = "Desync: MISMATCH " + Fields(View.Alerts);
        else if (Required && View.Comparable == Required && !View.Different) Text = "Desync: OK " + Fields(Required);
        else Text = "Desync: comparing; pending " + Fields(static_cast<uint8_t>((Required & ~View.Comparable) | View.Different));
        Text += "\nExcluded: " + Fields(Exclusions);
        if (Held) Text += "\nEditing open, not counted: " + Fields(Held);
        Publish(std::move(Text), Now);
    }
};
}

void ConfigureDesync(const Core::Config& Config, DiagnosticSink Diagnostics)
{
    PublishDiagnostics = std::move(Diagnostics);
    Enabled = Config.GetBool("desync_enabled", true);
    const char* Keys[Count] = {"desync_ignore_day", "desync_ignore_phase", "desync_ignore_players",
                             "desync_ignore_health", "desync_ignore_enemies", "desync_ignore_inventory"};
    Ignored = 0;
    for (unsigned i = 0; i < Count; ++i)
        if (Config.GetBool(Keys[i], (DefaultIgnored & Bit(i)) != 0)) Ignored |= Bit(i);
    Core::Log::Info("Desync: {} (diagnostisch, keine Zustandskorrektur); ausgenommen: {}",
                    Enabled ? "aktiv" : "aus", Fields(Ignored));
    if (!Enabled && PublishDiagnostics) PublishDiagnostics("Desync: disabled (ddcoop.ini)");
}

void TickDesync(std::span<const Net::ControlMessage> Messages)
{
    if (!Enabled) return;
    static Runtime R;
    static uint8_t HostExclusions = Ignored;
    const auto Now = NowMs();
    const auto Transport = Net::CurrentTransport();
    const auto Context = Game::ReadProgressContext();
    const auto Peers = Transport ? Transport->ControlPeers() : std::vector<uint64_t>{};
    const bool IsHost = Transport && Transport->Stats().IsHost;
    // Client: der eine Peer des Hosts. Host: jeder Client für sich, siehe Remotes.
    const uint64_t Peer = !IsHost && Peers.size() == 1 ? Peers[0] : 0;
    const bool Active = Context && (Peer || (IsHost && !Peers.empty())) && Transport &&
        ((Context->Role == Game::NetRole::Host && Transport->Stats().IsHost) ||
         (Context->Role == Game::NetRole::Client && !Transport->Stats().IsHost));
    const uint64_t World = Active ? Context->LocalWorld : 0, State = Active ? Context->LocalState : 0;
    const uint64_t Guid = Active ? Context->StateGuid : 0;
    const auto Role = Active ? Context->Role : Game::NetRole::Standalone;
    const int32_t Day = Active ? Context->Day : -1;
    if (R.World != World || R.State != State || R.Guid != Guid || R.Peer != Peer || R.Day != Day || R.Role != Role)
    {
        R.World = World; R.State = State; R.Guid = Guid; R.Peer = Peer; R.Day = Day; R.Role = Role;
        ++R.Nonce;
        R.Capture.reset(); R.LocalStability = {}; R.Stable = 0; R.HostMonitor = {};
        R.RemoteRun = R.RemoteNonce = R.RemoteSequence = R.NextCapture = R.NextProbe = R.LastReply = 0;
        R.View = {}; R.LastAlerts = 0;
        R.Held = R.RawStable = R.SentHeld = R.SentRawStable = R.HeldAlerts = 0; R.HeldMonitor = {};
        R.Remotes.clear();
        HostExclusions = Ignored;
        R.Gate.Bind(Peer, R.Run, R.Nonce, Active ? Context->StateGuid : 0);
    }
    if (!Active)
    {
        R.Publish("Desync: waiting for control channel/mission world", Now);
        return;
    }
    if (Now >= R.NextCapture)
    {
        R.NextCapture = Now + 1000;
        R.Capture = Game::ReadDesyncCapture();
        if (R.Capture && (R.Capture->Context.LocalWorld != World || R.Capture->Context.LocalState != State ||
            R.Capture->Context.StateGuid != Guid || R.Capture->Context.Day != Day)) R.Capture.reset();
        const auto Image = R.Capture ? R.Capture->Image : Sample{};
        R.RawStable = R.LocalStability.Update(Image, Now);
        // Waehrend einer eigenen Bearbeitung meldet der Client Inventar und Gegner nicht als stabil. Der Host vergleicht sie dann
        // nicht und verwirft seine Bestaetigungen; nach der Bearbeitung zaehlt er wieder von vorn. Keine neue Nachricht.
        R.Held = R.Capture ? R.Capture->Held : 0;
        R.Stable = StableWhileEditing(R.RawStable, R.Held);
        R.HostMonitor.Invalidate(R.Stable);
        R.View.Comparable &= R.Stable; R.View.Different &= R.Stable; R.View.Alerts &= R.Stable;
        for (auto& [RemotePeer, Remote] : R.Remotes)
        {
            Remote.HostMonitor.Invalidate(R.Stable);
            Remote.View.Comparable &= R.Stable; Remote.View.Different &= R.Stable; Remote.View.Alerts &= R.Stable;
        }
    }
    // Host: Stand getrennter Clients verwerfen, die übrigen behalten ihren.
    std::erase_if(R.Remotes, [&Peers](const auto& Entry) { return std::find(Peers.begin(), Peers.end(), Entry.first) == Peers.end(); });
    if (!R.Capture)
    {
        R.View = {}; R.LastReply = 0;
        R.Publish("Desync: local measurement incomplete; no proof of equality", Now);
        return;
    }
    for (const auto& Message : Messages)
    {
        const auto& E = Message.Value;
        const bool Known = Role == Game::NetRole::Host ? std::find(Peers.begin(), Peers.end(), Message.Peer) != Peers.end() : Message.Peer == Peer;
        if (!Known || (E.Type != Probe && E.Type != Result)) continue;
        const auto P = Decode(E.Payload);
        if (!P || P->StateGuid != Context->StateGuid) continue;
        if (Role == Game::NetRole::Host)
        {
            auto& Remote = R.Remotes[Message.Peer];
            if (E.Type != Probe || P->Ignored || P->Alerts || E.Run != P->ClientRun || E.Epoch != P->Nonce || E.Revision != P->Sequence ||
                (Remote.RemoteRun && Remote.RemoteRun != P->ClientRun) || P->Nonce < Remote.RemoteNonce ||
                (P->Nonce == Remote.RemoteNonce && P->Sequence <= Remote.RemoteSequence)) continue;
            // Proben nicht schneller als alle zwei Sekunden werten; Duplikate/Spam bestaetigen keinen Alarm.
            if (Remote.LastReply && Now - Remote.LastReply < IntervalMs - 250) continue;
            if (P->Nonce != Remote.RemoteNonce || P->Sequence != Remote.RemoteSequence + 1 ||
                (Remote.LastReply && Now - Remote.LastReply > FreshMs)) Remote.HostMonitor = {};
            Remote.RemoteRun = P->ClientRun; Remote.RemoteNonce = P->Nonce; Remote.RemoteSequence = P->Sequence;
            Packet Reply{P->ClientRun, P->Nonce, P->Sequence, Context->StateGuid, R.Capture->Image, R.Stable, Ignored};
            Remote.View = Remote.HostMonitor.Compare(Reply, *P, Ignored);
            Reply.Alerts = Remote.View.Alerts;
            const auto Payload = Encode(Reply);
            if (!Payload.empty()) Transport->SendControl(Message.Peer, {R.Run, R.Nonce, ++R.ReplyRevision, Result, Payload});
            Remote.LastReply = Now;
            if (Remote.View.Alerts != Remote.LastAlerts)
            {
                for (unsigned i = 0; i < Count; ++i)
                    if (Remote.View.Alerts & Bit(i))
                        Core::Log::Warn("Desync: {} host={:016x} client={:016x} (Peer {:x})", Game::Desync::Names[i], Reply.Image.Values[i],
                                        P->Image.Values[i], Message.Peer);
                Remote.LastAlerts = Remote.View.Alerts;
            }
        }
        else if (E.Type == Result && R.Gate.Accept(Peer, E, *P, Now))
        {
            HostExclusions = P->Ignored; // Ausnahme-Policy des Hosts ist auf beiden Seiten sichtbar.
            R.View = {};
            R.View.Comparable = P->Stable & R.Sent.Stable & R.Stable & static_cast<uint8_t>(~HostExclusions) & All;
            for (unsigned i = 0; i < Count; ++i)
            {
                if (R.Capture->Image.Values[i] != R.Sent.Image.Values[i]) R.View.Comparable &= static_cast<uint8_t>(~Bit(i));
                if ((R.View.Comparable & Bit(i)) && P->Image.Values[i] != R.Sent.Image.Values[i]) R.View.Different |= Bit(i);
            }
            R.View.Alerts = P->Alerts & R.View.Different;
            R.LastReply = Now;
            // Was die Sperre verdeckt, bleibt im Log: ein bleibender Unterschied der Gegnerzahl, den die Bearbeitung nicht erklaert.
            auto Raw = R.Sent;
            Raw.Stable = R.SentRawStable;
            const auto Hidden = R.HeldMonitor.Compare(*P, Raw, HeldIgnored(HostExclusions, R.SentHeld)).Alerts;
            for (unsigned i = 0; i < Count; ++i)
                if (Hidden & ~R.HeldAlerts & Bit(i))
                    Core::Log::Info("Desync: {} in offener Bearbeitung nicht gemeldet, host={:016x} client={:016x}",
                                    Game::Desync::Names[i], P->Image.Values[i], Raw.Image.Values[i]);
            R.HeldAlerts = Hidden;
        }
    }
    if (Role == Game::NetRole::Client && Now >= R.NextProbe && !R.Gate.Waiting(Now))
    {
        R.NextProbe = Now + IntervalMs;
        Packet P{R.Run, R.Nonce, ++R.Sequence, Context->StateGuid, R.Capture->Image, R.Stable};
        if (Transport->SendControl(Peer, {R.Run, R.Nonce, R.Sequence, Probe, Encode(P)}))
        {
            R.Sent = P;
            R.SentHeld = R.Held; R.SentRawStable = R.RawStable;
            R.Gate.Sent(R.Sequence, Now);
        }
    }
    if (Role == Game::NetRole::Host)
        R.Combine();
    R.Describe(Role == Game::NetRole::Host ? Ignored : HostExclusions, Now);
}
}
