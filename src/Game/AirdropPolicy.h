#pragma once
#include <cstdint>

namespace Game
{
// Auch ein lokal erzeugter Client-Actor kann Role=Authority tragen. Das ist keine Host-Berechtigung.
constexpr bool AirdropMayRunGameplay(bool IsAirdrop, uint8_t ActorRole, bool IsNetworkClient)
{
    return !IsAirdrop || (ActorRole == 3 && !IsNetworkClient);
}

// client-truhe-fehlt: Kartenkisten (`ACrate` ohne `ARewardChest`, etwa `BP_MAIN_lootbox2_C`) erzeugt nur der Host über
// `BP_MapCratesSpawner_C`, und sie replizieren von sich aus nicht. Der Host schaltet ihre Replikation ein, dann kommt jede Kiste
// am selben Ort beim Client an. Öffnen und Inhalt bleiben beim Host; Airdrops laufen über PrepareAirdropReplication.
constexpr bool MapCrateNeedsReplication(bool IsCrate, bool IsRewardChest, uint8_t ActorRole, bool IsHost, bool Replicates)
{
    return IsHost && IsCrate && !IsRewardChest && ActorRole == 3 && !Replicates;
}

// Der Öffnungszustand `bIsOpened` repliziert nicht. Der Client öffnet seine replizierte Kopie (Rolle Simulated oder Autonomous)
// nur nach dem Host und nie über `OpenCrate`, so entsteht beim Client kein Inhalt. Hat er sie vorher geschlossen gesehen, spielt
// er Deckel-Animation (`OnPlayCrateOpenImpl`, ruft `SpawnLoot` nur mit Autorität) und Ton; sonst nur `SetIsOpened` ohne Animation.
enum class MapCrateOpen : uint8_t
{
    None,
    Snap, // schon offen angetroffen: SetIsOpened
    Play  // live geöffnet: Animation, Ton, Zustand
};
constexpr MapCrateOpen MapCrateOpenAction(bool& SeenClosed, bool HostOpened, bool LocalOpened, uint8_t ActorRole)
{
    if (ActorRole != 1 && ActorRole != 2)
        return MapCrateOpen::None;
    if (!HostOpened)
    {
        SeenClosed = SeenClosed || !LocalOpened;
        return MapCrateOpen::None;
    }
    if (LocalOpened)
        return MapCrateOpen::None;
    return SeenClosed ? MapCrateOpen::Play : MapCrateOpen::Snap;
}

// Beim Host läuft die Deckel-Timeline, bis ihre Spur SpawnLootProgressThreshold erreicht. Dann ruft der Blueprint mit Autorität
// SpawnLoot (Inhalt und Ausstoß NS_LtBox_Open) und SetIsOpened, das die Timeline ans Ende setzt. Der Client macht an derselben
// Stelle den Ausstoß und SetIsOpened, ohne Inhalt; steht seine Timeline schon, holt er es einmal nach.
constexpr bool MapCrateBurstDue(float LidTrack, double Threshold, bool TimelinePlaying)
{
    return LidTrack >= Threshold || !TimelinePlaying;
}

// Seltenheitsschimmer der Kopie: Niagara-Parameter RarityColor ihres Effekts. Nur an geschlossenen Kisten (offen ist der
// Effekt beim Host weg) und nur einmal je Seltenheit.
constexpr bool MapCrateApplyRarity(uint32_t HostRarity, uint32_t AppliedRarity, bool HostOpened)
{
    return HostRarity && HostRarity != AppliedRarity && !HostOpened;
}

// wiedereintritt-airdrop-pause: Sitzung der Airdrop-Auswahl, die offen war, als ein Client-Peer verband; 0 ohne offene Auswahl.
// Der Peer am Kontrollkanal ist ein Zähler je Verbindung, ein Wiedereintritt ist also immer ein neuer Peer.
constexpr uint64_t SessionAtConnect(bool SessionActive, uint64_t Session)
{
    return SessionActive ? Session : 0;
}

// Ein Client sitzt in der Auswahl, wenn er eine Figur hat und nicht erst während genau dieser Auswahl verbunden hat. Wer in der
// Pause einer offenen Auswahl wieder eintritt, bekommt oft keinen GameState und kann nicht wählen; wartete der Host auf ihn,
// endete die Pause nie. Seine Wahl zählt trotzdem, wenn er vor dem Host wählt.
constexpr bool SeatInChoice(bool HasController, uint64_t JoinedInSession, uint64_t OpenSession)
{
    return HasController && (JoinedInSession == 0 || JoinedInSession != OpenSession);
}

constexpr bool ReleaseAirdropConfirm(bool HostHeld, bool JoinedDuringChoice, bool OtherClientsSettled)
{
    return OtherClientsSettled && (HostHeld || JoinedDuringChoice);
}

// opt-airdrop-sound: Landesound der Kiste beim Client. Der Blueprint des Hosts spielt `PlaceAirdrop` 2,5 s nach dem Erscheinen
// der Kiste (gemessen, 2,0 s bevor sie bereit ist), aus einer verzögerten Fortsetzung nach StartFallDown, die beim Client nie
// läuft. Der Client leitet den Zeitpunkt aus dem ab, was er schon bekommt: der Position der Fallanimation des Hosts.
inline constexpr float AirdropLandSeconds = 2.5f;

struct AirdropLanding
{
    bool Seen = false;   // Kiste schon einmal beobachtet
    bool Played = false; // Landesound gespielt oder nicht mehr fällig
};

// Wahr genau einmal je Kiste: wenn die Fallanimation die Landung erreicht. Eine Kiste, die bei der ersten Beobachtung schon
// gelandet oder bereit ist (Beitritt, Reise, spät repliziert), bleibt stumm. Kommt keine Animationsposition an, spielt der
// Sound ersatzweise, sobald die Kiste bereit wird.
constexpr bool AirdropLandingSound(AirdropLanding& State, bool Ready, bool HasAnimation, float Position)
{
    const bool Landed = Ready || (HasAnimation && Position >= AirdropLandSeconds);
    if (!State.Seen)
    {
        State.Seen = true;
        State.Played = Landed;
        return false;
    }
    if (State.Played || !Landed)
        return false;
    State.Played = true;
    return true;
}
}
