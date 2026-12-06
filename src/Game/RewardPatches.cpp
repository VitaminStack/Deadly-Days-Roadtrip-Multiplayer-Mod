// Airdrop-Auswahl für Host und Client ohne Koop-Modus, siehe src/Game/README-AUSWAHL.md#airdrop-auswahl.
//
// Host: Die Kiste läuft wie im Solo-Spiel, öffnet sie der Remote-Spieler, bekommt die Figur des Hosts die Auswahl.
// UInventoryComponent::SetRewardItems (0x59808C0) zeigt die Choices im nativen Panel; die Mod merkt sie sich als
// Sitzung und schickt sie über den Kontrollkanal an den Client. Das Bestätigen des Hosts (InventoryPanel.
// HandleConfirmButton, 0x5A74D50) hält die Mod zurück, bis der Client gewählt hat; so lange bleibt das Spiel pausiert.
// Die Wahl des Clients legt der Host neu in dessen repliziertes Inventar.
//
// Client: Die Mod legt lokale Instanzen derselben Items an und zeigt sie über SetRewardItems im nativen Panel. Das Panel
// bearbeitet das Inventar nur lokal (InventoryEdit.cpp). Nach dem Bestätigen ist die gewählte Instanz keine Belohnung
// mehr; Wahl und Endstand gehen als ein Edit an den Host (inventar-lokal).
#include <windows.h>

#include <intrin.h>

#include <algorithm>
#include <atomic>
#include <format>
#include <map>
#include <memory>
#include <optional>
#include <set>
#include <string>
#include <unordered_map>
#include <utility>

#include "Core/Dispatcher.h"
#include "Core/Hooks.h"
#include "Core/Log.h"
#include "Core/Version.h"
#include "Game/AirdropPolicy.h"
#include "Game/ArmorAdapter.h"
#include "Game/ArmorPolicy.h"
#include "Game/Memory.h"
#include "Game/Objects.h"
#include "Game/InventoryEditRuntime.h"
#include "Game/Offsets.h"
#include "Game/PatchPolicy.h"
#include "Game/PatchRuntime.h"
#include "Game/Reflection.h"
#include "Game/RejoinPolicy.h"
#include "Game/RemotePlayers.h"
#include "Game/RewardAdapter.h"
#include "Game/WorldAdapter.h"

namespace Game::Patches
{
namespace
{
constexpr uintptr_t SetRewardItems = 0x59808C0;
constexpr uintptr_t PanelConfirm = 0x5A74D50;
constexpr uintptr_t PanelSetupInventory = 0x5A941D0;
constexpr uintptr_t PanelShowRewards = 0x5A96860;
// InventoryPanel::ForceUpdateFromComponent, nativ (Exec-Thunk 0x570E5B0, sechs direkte Aufrufer). Ruft SetupInventory und liest
// danach selbst das Inventar des Panels (airdrop-auswahl-absturz).
constexpr uintptr_t PanelForceUpdate = 0x5A70050;
// Init des Inventar-Panels, nativ, ohne UFunction (Aufrufer: SetupInventory und der Aufbau des Widgets). Holt das Inventar über
// den PlayerState des lokalen Controllers, setzt am Ende das Flag PanelInitialized, auch ohne Inventar; der Abbau des Widgets
// löscht es wieder (airdrop-auswahl-absturz).
constexpr uintptr_t PanelInit = 0x5A92AD0;
constexpr uintptr_t PanelInitialized = 0x35D;
// UInventoryComponent::CreateItemInstance, nativ. Die UFunction ist BlueprintAuthorityOnly, ProcessEvent überspringt
// sie beim Client.
constexpr uintptr_t CreateItemInstance = 0x595FB80;
constexpr uintptr_t MemoryFree = 0x12F85E0;
// rucksack-platte-client: Bild-Einträge des Rucksacks (PlacedBagWrappers), wie im nativen Aufbau nach CreateDefaultBackpack.
constexpr uintptr_t BuildBagWrapper = 0x5973280;    // InventoryComponent: FPlacedBagData für ein Feld, Bild SingleBagTexture
constexpr uintptr_t CopyBagWrapper = 0x59528C0;     // FPlacedBagData in den Platz des Arrays kopieren
constexpr uintptr_t BagArrayResizeGrow = 0x1272700; // TArray::ResizeGrow, liefert den Index des neuen Elements
constexpr uintptr_t BagsBroadcast = 0x24E95F0;      // Broadcast des nativen Delegates nach neuen Einträgen
constexpr uintptr_t InventorySingleBag = 0x140, InventoryDefaultBackpack = 0x148, InventoryBagWrappers = 0x150, InventoryBagsChanged = 0x210;
constexpr uintptr_t BagWrapperSize = 0x48, BagWrapperSlots = 0x8, BagWrapperReady = 0x44;
// Generator der Airdrop-Choices, nativ (airdrop-auswahl-je-spieler): (Ergebnis, GameMode, Stufe, Reroll, BagTag, SeedModifier,
// ForPlayer, Anzahl, 0). Der Seed hängt unter anderem an Stufe, Reroll und SeedModifier; gleiche Werte geben dieselben Items. Legt die
// Instanzen an, öffnet aber keine Auswahl: Das tun die Aufrufer danach mit SetRewardItems (OpenAirdropWithLevelupChoices 0x5A4A230 und
// zwei weitere in InventoryComponent, vermutlich Reroll).
constexpr uintptr_t GenerateChoices = 0x5A3B5E0;
// UInventoryComponent::UpgradeItems, Exec-Thunk 0x571F300. Rufen InventoryPanel.UpgradeDroppedItem (0x5AA1000) und
// UpgradeItemToNextLevelAndReEquip (0x59876F0) direkt (werkbank-client).
constexpr uintptr_t UpgradeItems = 0x59878D0;
// UInventoryComponent::HandleItemSold, hinter dem Exec-Thunk. Ruft ItemRepresentation.ConfirmSell (0x5AABAC0) nach der lokalen
// Gutschrift (AbstractCurrency::AddAmount) direkt; nimmt das Item über die Inventar-RPCs heraus (lager-handel-client).
constexpr uintptr_t HandleItemSold = 0x596E480;
// UShopPanelItem::TryBuyItem, hinter dem Exec-Thunk 0x579BC90 (opt-haendler-client). Prüft den Preis über einen Funktor des
// Panels, zieht ihn lokal ab und legt die lokale Instanz des Shops mit AddToInventory ins Inventar des Käufers.
constexpr uintptr_t TryBuyItem = 0x58CFD10;
// UShopPanelItem, aus dem Code von TryBuyItem dieses Builds: ManuallyCallClearAndAdd, CostDisplay, ItemInstance;
// UCostDisplay: der verlangte Preis (GetActualCost).
constexpr uintptr_t ShopItemManualAdd = 0x848, ShopItemCostDisplay = 0x850, ShopItemInstance = 0x868;
constexpr uintptr_t CostDisplayActual = 0x384;
// UCopyShopPanel::FinalizeCopyItem, hinter dem Exec-Thunk 0x568D800 (opt-kopierladen). Legt mit CreateItemInstanceCopy eine Kopie von
// ItemToCopy an, ruft AddToInventory an ItemInventory und zieht den Preis lokal ab (AbstractCurrency::AddAmount). Ab +0xBB liest es den
// Preis, den SetPriceForItem gesetzt hat; das Feld ist nicht reflektiert.
constexpr uintptr_t FinalizeCopyItem = 0x58B4250;
constexpr uintptr_t CopyShopPrice = 0x398;
// ADDMissionGameState.ScrapWallet, UAbstractCurrency.CurrencyAmount
constexpr uintptr_t GameStateScrapWallet = 0x3C0;
constexpr uintptr_t CurrencyAmount = 0x100;
// URarity.NextUpgradableRarity
constexpr uintptr_t RarityNext = 0x58;

// UInventoryItemInstance, UInventoryItemData, URarity, UInventoryComponent
constexpr uintptr_t ItemData = 0xE0;
constexpr uintptr_t ItemBroken = 0x110;
constexpr uintptr_t ItemRarity = 0x118;
constexpr uintptr_t ItemInBackpack = 0x180;
constexpr uintptr_t ItemInStash = 0x181;
constexpr uintptr_t ItemIsReward = 0x182;
constexpr uintptr_t DataName = 0x40;
constexpr uintptr_t RarityName = 0x28;
constexpr uintptr_t InventoryPlayerState = 0x228;
constexpr uintptr_t InventoryItems = 0x120;
// UGameInstance.LocalPlayers, UPlayer.PlayerController, AController.PlayerState, AController.Pawn
constexpr uintptr_t GameInstanceLocalPlayers = 0x38;
constexpr uintptr_t PlayerController = 0x30;
constexpr uintptr_t ControllerPlayerState = 0x2B0;
constexpr uintptr_t ControllerPawn = 0x2E8;
// BP_DD_Character_C.RewardQueue, URewardQueueComponent: Byte +0x108 = Kiste offen (OpenNextReward setzt/löscht)
constexpr uintptr_t CharacterRewardQueue = 0x980;
constexpr uintptr_t QueueBusy = 0x108;
constexpr uintptr_t QueueCurrent = 0x10C; // CurrentRewardObject, FWeakObjectPtr
constexpr uint32_t GarbageOrUnreachableFlags = 0x30;

struct ItemArray
{
    uintptr_t* Data;
    int32_t Count, Max;
};
using SetRewardsFn = void(__fastcall*)(uintptr_t, ItemArray*, int32_t);
using GenerateChoicesFn = ItemArray*(__fastcall*)(ItemArray*, uintptr_t, int32_t, int32_t, uintptr_t, int32_t, uintptr_t, int32_t, uintptr_t);
using ConfirmFn = void(__fastcall*)(uintptr_t);
using CreateFn = uintptr_t(__fastcall*)(uintptr_t, uintptr_t, bool, uintptr_t);
using FreeFn = void(__fastcall*)(void*);
// UInventoryComponent::UpgradeItems(this, const TArray& Inputs, Data, Rarity, FlagAsNew, Position), nativ
using UpgradeFn = uintptr_t(__fastcall*)(uintptr_t, ItemArray*, uintptr_t, uintptr_t, bool, int32_t);
// UInventoryComponent::HandleItemSold(this, Item), nativ
using SoldFn = void(__fastcall*)(uintptr_t, uintptr_t);
SetRewardsFn OriginalSetRewards = nullptr;
SetRewardsFn OriginalPanelShowRewards = nullptr;
GenerateChoicesFn OriginalGenerateChoices = nullptr;
ConfirmFn OriginalConfirm = nullptr;
ConfirmFn OriginalSetupInventory = nullptr;
ConfirmFn OriginalForceUpdate = nullptr;
ConfirmFn OriginalPanelInit = nullptr;
UpgradeFn OriginalUpgrade = nullptr;
SoldFn OriginalSold = nullptr;
ConfirmFn OriginalTryBuy = nullptr; // UShopPanelItem::TryBuyItem(this)
ConfirmFn OriginalFinalizeCopy = nullptr; // UCopyShopPanel::FinalizeCopyItem(this)

// Host: mindestens ein Client mit der Mod verbunden. Für ProcessEvent-Filter; die Peers selbst stehen in RemotePeers.
std::atomic<bool> RemoteReady = false;
// Host: verbundene Client-Peers des Kontrollkanals (SetRemotePeers), nur Game Thread.
std::vector<uint64_t> RemotePeers;
// Host, wiedereintritt-airdrop-pause: je Client-Peer die Auswahl, die beim Verbinden offen war (SessionAtConnect). Liegt außerhalb
// von Host, weil EndHostSession Host zurücksetzt; nur Game Thread.
std::map<uint64_t, uint64_t> JoinedInSession;

// Host: Stand eines Clients in der Auswahl.
struct ClientSeat
{
    std::optional<uint32_t> Pick;
    bool Ready = false; // Bestätigen gedrückt (bestaetigen-alle), für ReadyRevision
    uint64_t ReadyRevision = 0;
    // airdrop-auswahl-je-spieler: eigene Choices des Clients, beim ersten Bedarf gewürfelt. Leer: die des Hosts.
    bool Rolled = false;
    std::vector<Game::Rewards::ChoiceItem> Choices;
    std::vector<std::pair<uintptr_t, uintptr_t>> Data;
};

// Host: Stand eines Clients am Rundenende aus 0x306.
struct RoundEndSeat
{
    uint64_t In = 0, Ready = 0; // Rundenende, in dessen Lager er ist, und das, für das er bereit ist
};

// Host, airdrop-auswahl-je-spieler: Argumente eines nativen Wurfs und seine Items.
struct RollArgs
{
    bool Valid = false;
    uintptr_t GameMode = 0, BagTag = 0, ForPlayer = 0, Extra = 0;
    int32_t Level = 0, Reroll = 0, Seed = 0, Count = 0;
    std::vector<uintptr_t> Items;
};
// Letzter Wurf des Generators beim Host. SetRewardsHook übernimmt ihn nur, wenn genau seine Items als Auswahl kommen.
RollArgs LastRoll;

// Host: aktuelle Auswahl.
struct
{
    uint64_t Session = 0; // Zähler, 0 vor der ersten Auswahl
    bool Active = false;
    uintptr_t Inventory = 0;
    std::vector<uintptr_t> Items;
    std::vector<Game::Rewards::ChoiceItem> Choices;
    std::vector<std::pair<uintptr_t, uintptr_t>> Data; // ItemData, Rarity je Choice
    int32_t Level = 0;
    RollArgs Roll; // Wurf dieser Sitzung; ungültig bei Kisten mit festen Choices, dann wählen alle Clients aus denen des Hosts
    std::map<uint64_t, ClientSeat> Clients; // je Client-Peer
    uintptr_t HeldPanel = 0;
    Game::Objects::Ref HeldRef; // HeldPanel im Objekt-Array, dazu die Welt beim Zurückhalten
    uintptr_t HeldWorld = 0;
    int ReplayCount = 0;        // Versuche, das zurückgehaltene Bestätigen nachzuholen
    ULONGLONG NextReplay = 0;
} Host;
// Client: Anzeige der Host-Choices im nativen Panel, nur lokale Instanzen. Ihre Inventar-RPCs laufen während der
// Bearbeitung lokal (InventoryEdit::RouteClientRpc); beim Host kämen sie als Null-Zeiger an (Absturz in AddToBackpack).
struct
{
    uint64_t Session = 0, Revision = 0;
    uintptr_t Inventory = 0;
    std::vector<uintptr_t> Items;
    uintptr_t Panel = 0; // Panel, in dem der Client Bestätigen gedrückt hat
    Game::Objects::Ref PanelRef;
    uintptr_t PanelWorld = 0;
    bool Ready = false;  // Bestätigen gedrückt, wartet auf alle (bestaetigen-alle)
} Shown;
// Lager am Rundenende (bestaetigen-rundenende), beide Rollen. Id kommt je Takt aus den Kartenpatches.
struct
{
    uint64_t Id = 0;
    uint64_t Done = 0;        // Bestätigen für dieses Rundenende ist nativ gelaufen
    uintptr_t HeldPanel = 0;  // zurückgehaltenes Bestätigen
    Game::Objects::Ref HeldRef; // dasselbe Panel im Objekt-Array, dazu die Welt beim Zurückhalten
    uintptr_t HeldWorld = 0;
    std::map<uint64_t, RoundEndSeat> Clients; // Host: je Client-Peer
    uint64_t HostStatusId = 0; // Client: Rundenende im frischen Stand des Hosts, 0 ohne
} End;

// Host: Peers, die vor dem Angebot noch ihr gemerktes Inventar zurückbekommen, mit Ende der Sperre (TickRejoin).
std::map<uint64_t, ULONGLONG> OfferHeld;

// Host: Clients, die an der Auswahl teilnehmen: verbunden und einer Figur zugeordnet (Game/RemotePlayers.h). Ohne Figur (lädt noch,
// Reise) kann ein Client nichts wählen; auf ihn wartet niemand. Auch nicht auf einen, der erst während dieser Auswahl verbunden hat
// (SeatInChoice): Ein Wiedereinsteiger in der Pause bekommt oft keinen GameState, der Host verklemmte sonst.
std::vector<uint64_t> SeatedClients()
{
    std::vector<uint64_t> Result;
    for (const uint64_t Peer : RemotePeers)
    {
        const auto It = JoinedInSession.find(Peer);
        if (::Game::SeatInChoice(::Game::PeerController(Peer) != 0, It == JoinedInSession.end() ? 0 : It->second, Host.Session))
            Result.push_back(Peer);
    }
    return Result;
}

bool Picked(uint64_t Peer)
{
    const auto It = Host.Clients.find(Peer);
    return It != Host.Clients.end() && It->second.Pick.has_value();
}

// Host: Clients der Auswahl, deren Wahl noch fehlt.
size_t MissingPicks()
{
    const auto Seated = SeatedClients();
    return static_cast<size_t>(std::count_if(Seated.begin(), Seated.end(), [](uint64_t Peer) { return !Picked(Peer); }));
}

// Host, bestaetigen-alle: gewählt oder für diese Revision bereit.
bool Settled(uint64_t Peer, uint64_t Expected)
{
    const auto It = Host.Clients.find(Peer);
    return It != Host.Clients.end() && (It->second.Pick || (It->second.Ready && It->second.ReadyRevision == Expected));
}

// Host, bestaetigen-rundenende: Ein verbundener Client im Lager dieses Rundenendes, der noch nicht bereit ist, hält das Bestätigen
// des Hosts. Except nimmt einen Client aus (sein eigener Stand für 0x307).
bool RoundEndHeld(uint64_t Except = 0)
{
    return std::any_of(RemotePeers.begin(), RemotePeers.end(), [Except](uint64_t Peer) {
        const auto It = End.Clients.find(Peer);
        return Peer != Except && It != End.Clients.end() && HostHoldsRoundEndConfirm(End.Id, End.Done, true, It->second.In, It->second.Ready);
    });
}
// Client: gesendeter Edit bis zur Antwort des Hosts.
std::optional<Game::InventoryEdit::Edit> ClientPending;
// Client, werkbank-client: Die erste Aufwertung im Lager hat eine lokale Bearbeitung begonnen, sie endet mit dem Bestätigen.
// lager-handel-client: ebenso der erste Verkauf oder die erste Reparatur.
uint64_t LagerEdit = 0; // Id des Rundenendes, 0 ohne
// Client, lager-edit-stabil: Schrott-Ansicht einer laufenden Bearbeitung (ApplyScrap). LastHost ist der Stand des Hosts, den das Konto
// gerade zeigt, Latest der zuletzt empfangene; -1 ohne.
struct
{
    bool Active = false;
    bool Blocked = false; // Bestätigen in dieser Bearbeitung schon einmal an der Vorprüfung gescheitert
    Game::InventoryEdit::ScrapView View;
    int64_t LastHost = -1, Latest = -1;
} Scrap;
uintptr_t ScrapWallet();
std::optional<int32_t> ScrapAmount(uintptr_t Wallet);
void AddScrap(uintptr_t Wallet, int32_t Delta);
void EndScrapView(bool Accepted);

// Client, lager-edit-stabil: Vorprüfung vor dem Bestätigen. Rechnet Züge seit dem letzten Takt ein (etwa ein Verkauf gerade eben) und
// sagt, ob der Schrott nach dem Stand des Hosts reicht. Ohne Ansicht (kein Stand des Hosts empfangen) entscheidet wie bisher der Host.
// Nur zum Test einer Ablehnung: DDCOOP_TEST_SKIP_SCRAP_CHECK=1 lässt die erste fehlgeschlagene Vorprüfung der Sitzung aus.
bool ScrapCoversHost()
{
    static bool SkipOnce = []
    {
        char Value[4]{};
        return GetEnvironmentVariableA("DDCOOP_TEST_SKIP_SCRAP_CHECK", Value, sizeof(Value)) == 1 && Value[0] == '1';
    }();
    if (!Scrap.Active)
        return true;
    const uintptr_t Wallet = ScrapWallet();
    if (const std::optional<int32_t> Have = ScrapAmount(Wallet))
    {
        const int64_t Show = Game::InventoryEdit::Rebase(Scrap.View, *Have, Scrap.View.Host);
        if (Show != *Have)
            AddScrap(Wallet, static_cast<int32_t>(Show - *Have));
    }
    if (!Game::InventoryEdit::ScrapCovers(Scrap.View) && SkipOnce)
    {
        SkipOnce = false;
        Core::Log::Warn("Lager: Testschalter DDCOOP_TEST_SKIP_SCRAP_CHECK, Vorprüfung einmal ausgelassen (es fehlen {})", Scrap.View.Missing);
        return true;
    }
    return Game::InventoryEdit::ScrapCovers(Scrap.View);
}

// lager-edit-stabil: Schrott-Ansicht am Ende eines Edits schließen. Übernommen bucht der Host dieselben Züge, das Konto zeigt schon
// ungefähr seinen neuen Stand. Abgelehnt oder abgebrochen gilt sofort wieder der zuletzt empfangene Stand des Hosts; so rechnet eine
// gleich danach beginnende Bearbeitung nicht mit der verworfenen Vorschau.
void EndScrapView(bool Accepted)
{
    Scrap.Active = false;
    const uintptr_t Wallet = ScrapWallet();
    const std::optional<int32_t> Have = ScrapAmount(Wallet);
    if (!Have)
        return;
    if (Accepted || Scrap.Latest < 0)
    {
        Scrap.LastHost = *Have;
        return;
    }
    if (*Have != Scrap.Latest)
        AddScrap(Wallet, static_cast<int32_t>(Scrap.Latest - *Have));
    Scrap.LastHost = Scrap.Latest;
}
// Client, opt-werkbank-station: Bearbeitung an einer Station außerhalb von Lager und Airdrop-Auswahl, etwa das Inventar-Panel
// im Händler-Event. Sie beginnt mit der ersten Aufwertung, dem ersten Verkauf oder der ersten Reparatur und endet, sobald
// kein Panel der Station mehr offen ist; dann geht der Edit an den Host. Panels sind die Inventar-Panels zum eigenen Inventar.
struct
{
    bool Active = false;
    uintptr_t World = 0, Inventory = 0;
    std::vector<Game::Objects::Ref> Panels;
    ULONGLONG NextPoll = 0, NextScan = 0;
    bool Closed = false; // ein Inventar-Panel zum eigenen Inventar hat sein Schließen gemeldet
} Station;
constexpr uintptr_t ItemPivotTile = 0x28;
constexpr uint32_t FuncNet = 0x40;
constexpr uintptr_t FunctionFlags = 0xB0;
// UInventoryPanel.IsDragging (SDK und HandleConfirmButton).
constexpr uintptr_t PanelIsDragging = 0x788;
// UDefaultFocusableButton.ParentPanel; der Bestätigen-Knopf des Inventar-Panels heißt im Widget-Baum MainButton.
constexpr uintptr_t ButtonParentPanel = 0x3A8;

bool Alive(uintptr_t Object)
{
    return Object && !(Memory::Read<uint32_t>(Object + Offsets::UObject::Flags).value_or(GarbageOrUnreachableFlags) & GarbageOrUnreachableFlags);
}

uintptr_t Pointer(uintptr_t Address)
{
    return Memory::ReadPointer(Address).value_or(0);
}

uint64_t Revision(const std::vector<uintptr_t>& Items)
{
    uint64_t Hash = 1469598103934665603ull;
    for (const uintptr_t Item : Items)
        Hash = (Hash ^ Item) * 1099511628211ull;
    return Hash ? Hash : 1;
}

// Nur einmal suchen, auch wenn nicht gefunden (1 = fehlt): läuft in jedem ProcessEvent.
uintptr_t Function_(uintptr_t& Cache, const char* Name)
{
    if (!Cache)
        if (!(Cache = Objects::FindObject(Name, "InventoryComponent")))
            Cache = 1;
    return Cache;
}

uintptr_t Function(uintptr_t& Cache, const char* Name, const char* Outer)
{
    if (!Cache)
        Cache = Objects::FindObject(Name, Outer);
    return Cache;
}

// FText über KismetTextLibrary.Conv_TextToString. Das FString-Ergebnis gibt FMemory::Free frei.
std::string TextAt(uintptr_t Address)
{
    static uintptr_t Library = 0, Convert = 0;
    if (!Library)
        Library = Objects::FindNamed("Default__KismetTextLibrary");
    if (!Library || !Function(Convert, "Conv_TextToString", "KismetTextLibrary"))
        return {};
    struct
    {
        uint8_t Text[0x10];
        wchar_t* Data;
        int32_t Count, Max;
    } Params{};
    static_assert(sizeof(Params) == 0x20);
    if (!Memory::ReadBytes(Address, Params.Text, sizeof(Params.Text)))
        return {};
    Objects::ProcessEvent(Library, Convert, &Params);
    std::string Result;
    if (Params.Data && Params.Count > 1 && Params.Count < 256)
    {
        const int Size = WideCharToMultiByte(CP_UTF8, 0, Params.Data, Params.Count - 1, nullptr, 0, nullptr, nullptr);
        Result.resize(static_cast<size_t>(std::max(Size, 0)));
        WideCharToMultiByte(CP_UTF8, 0, Params.Data, Params.Count - 1, Result.data(), Size, nullptr, nullptr);
    }
    if (Params.Data)
        reinterpret_cast<FreeFn>(At(MemoryFree))(Params.Data);
    return Result;
}

std::string ItemName(uintptr_t Data, uintptr_t Rarity)
{
    std::string Name = Data ? TextAt(Data + DataName) : std::string{};
    if (Name.empty())
        Name = Data ? Memory::NameOf(Data) : "?";
    if (Rarity)
        if (const std::string Text = TextAt(Rarity + RarityName); !Text.empty())
            Name += " (" + Text + ")";
    return Name;
}

uintptr_t InventoryOf(uintptr_t PlayerState)
{
    if (!PlayerState)
        return 0;
    const int32_t Total = Objects::Count();
    for (int32_t i = 0; i < Total; ++i)
    {
        const uintptr_t Object = Objects::At(i);
        if (Object && (Pointer(Object + InventoryPlayerState) == PlayerState || Pointer(Object + Offsets::UObject::Outer) == PlayerState) &&
            Alive(Object) && Objects::IsA(Object, "InventoryComponent"))
            return Object;
    }
    return 0;
}

uintptr_t InventoryOfController(uintptr_t Controller)
{
    return InventoryOf(Controller ? Pointer(Controller + ControllerPlayerState) : 0);
}

uintptr_t LocalController()
{
    const uintptr_t World = CurrentWorld();
    const uintptr_t Instance = World ? Pointer(World + Offsets::UWorld::OwningGameInstance) : 0;
    const uintptr_t Players = Instance ? Pointer(Instance + GameInstanceLocalPlayers) : 0;
    const uintptr_t Local = Players ? Pointer(Players) : 0;
    return Local ? Pointer(Local + PlayerController) : 0;
}

bool InInventory(uintptr_t Inventory, uintptr_t Item)
{
    static uintptr_t Fn = 0;
    if (!Inventory || !Function(Fn, "IsInInventory", "InventoryComponent"))
        return false;
    struct
    {
        uintptr_t Item;
        bool Result;
    } Params{Item, false};
    Objects::ProcessEvent(Inventory, Fn, &Params);
    return Params.Result;
}

bool IsReward(uintptr_t Item)
{
    return Alive(Item) && Memory::Read<uint8_t>(Item + ItemIsReward).value_or(0);
}

// Datenobjekte der Choices über ihre Objektnamen, ein Durchlauf über das Objekt-Array.
std::vector<std::pair<uintptr_t, uintptr_t>> ResolveChoices(const std::vector<Game::Rewards::ChoiceItem>& Choices)
{
    std::vector<std::pair<uintptr_t, uintptr_t>> Result(Choices.size());
    size_t Missing = 0;
    for (const auto& Choice : Choices)
        Missing += 1 + !Choice.Rarity.empty();
    const int32_t Total = Objects::Count();
    for (int32_t i = 0; i < Total && Missing; ++i)
    {
        const uintptr_t Object = Objects::At(i);
        if (!Object)
            continue;
        const std::string Name = Memory::NameOf(Object);
        for (size_t c = 0; c < Choices.size(); ++c)
        {
            if (!Result[c].first && Name == Choices[c].Data && Objects::IsA(Object, "InventoryItemData"))
            {
                Result[c].first = Object;
                --Missing;
            }
            if (!Result[c].second && !Choices[c].Rarity.empty() && Name == Choices[c].Rarity && Objects::IsA(Object, "Rarity"))
            {
                Result[c].second = Object;
                --Missing;
            }
        }
    }
    return Result;
}

// Bestätigen-Knopf eines Inventar-Panels: DefaultFocusableButton mit diesem ParentPanel, Name MainButton. Nur beim Klick
// gesucht, ein Durchlauf über das Objekt-Array. Fehlt er, stehen die Knöpfe des Panels einmal im Log.
uintptr_t ConfirmButtonOf(uintptr_t Panel)
{
    static uintptr_t CachedPanel = 0, CachedButton = 0;
    if (Panel == CachedPanel && Alive(CachedButton) && Pointer(CachedButton + ButtonParentPanel) == Panel)
        return CachedButton;
    CachedPanel = Panel;
    CachedButton = 0;
    std::string Others;
    const int32_t Total = Objects::Count();
    for (int32_t i = 0; i < Total; ++i)
    {
        const uintptr_t Object = Objects::At(i);
        if (!Object || Pointer(Object + ButtonParentPanel) != Panel || !Alive(Object) || !Objects::IsA(Object, "DefaultFocusableButton"))
            continue;
        const std::string Name = Memory::NameOf(Object);
        // Im Spieltest 06.11.2026 hatte das Panel genau einen MainButton; ConfirmButton gehört zum Rezept-Panel.
        if (Name == "MainButton")
        {
            Core::Log::Info("Bestätigen: Knopf {} im Panel gefunden ({})", Name, Memory::NameOf(Pointer(Object + Offsets::UObject::Outer)));
            return CachedButton = Object;
        }
        Others += Others.empty() ? Name : ", " + Name;
    }
    static bool Logged = false;
    if (!std::exchange(Logged, true))
        Core::Log::Warn("Bestätigen: Knopf MainButton im Panel nicht gefunden, Knöpfe: {}", Others.empty() ? "keine" : Others);
    return 0;
}

Objects::Ref Tinted; // gelb gefärbter Knopf

// lager-bestaetigen-absturz: Ein zurückgehaltenes Panel ist nur nutzbar, solange es im Objekt-Array lebt und die Welt dieselbe
// ist. Alive allein liest Flags am alten Speicher; nach der Reise des Hosts bestand ein freigegebenes Panel diese Prüfung,
// HandleConfirmButton folgte dann seinen Feldern bis zu einem leeren Funktionszeiger.
bool HeldPanelUsable(const Objects::Ref& Held, uintptr_t HeldWorld)
{
    return MayReplayHeldConfirm(Objects::IsLive(Held), HeldWorld, CurrentWorld()) && Objects::IsA(Held.Object, "InventoryPanel");
}

// Knopf gelb (bereit) oder wieder normal, über UUserWidget.SetColorAndOpacity. Die Farbe ist rein lokal.
void SetReadyTint(uintptr_t Panel, bool Ready)
{
    static uintptr_t SetColor = 0;
    const uintptr_t Button = Ready ? ConfirmButtonOf(Panel) : Tinted.Object;
    if (!(Ready ? Alive(Button) : Objects::IsLive(Tinted)) || !Function(SetColor, "SetColorAndOpacity", "UserWidget"))
    {
        if (!Ready)
            Tinted = {};
        return;
    }
    struct
    {
        float R, G, B, A;
    } Color = Ready ? decltype(Color){1.0f, 0.82f, 0.1f, 1.0f} : decltype(Color){1.0f, 1.0f, 1.0f, 1.0f};
    Objects::ProcessEvent(Button, SetColor, &Color);
    Tinted = Ready ? Objects::RefTo(Button) : Objects::Ref{};
}

void ClearReadyTint()
{
    if (Tinted.Object)
        SetReadyTint(0, false);
}

// Host, airdrop-auswahl-je-spieler: eigene Choices des Clients Peer mit dem nativen Generator würfeln, einmal je Sitzung. Alle
// Argumente wie beim Wurf des Hosts, nur ein eigener SeedModifier (ClientRewardSeed). ForPlayer bleibt der des Hosts: Der Generator
// liest daraus das Inventar und ruft bei Reroll 0 eine virtuelle Funktion an einem Feld des PlayerState; am PlayerState eines Clients
// ist das ungeprüft. Ohne Wurf der Sitzung (Kiste mit festen Choices) oder ohne Ergebnis bleibt der Client bei den Choices des Hosts.
ClientSeat& SeatFor(uint64_t Peer)
{
    ClientSeat& Seat = Host.Clients[Peer];
    const RollArgs& Roll = Host.Roll;
    if (Seat.Rolled || !Host.Active || !Roll.Valid || !Alive(Roll.GameMode) || (Roll.ForPlayer && !Alive(Roll.ForPlayer)))
        return Seat;
    // Ohne Figur (lädt noch) kann der Client nicht wählen; gewürfelt wird, sobald er zugeordnet ist.
    if (!::Game::PeerController(Peer))
        return Seat;
    Seat.Rolled = true;
    const int32_t Seed = ClientRewardSeed(Roll.Seed, Peer);
    ItemArray Out{};
    OriginalGenerateChoices(&Out, Roll.GameMode, Roll.Level, Roll.Reroll, Roll.BagTag, Seed, Roll.ForPlayer, Roll.Count, Roll.Extra);
    std::string Names;
    for (int32_t i = 0; Out.Data && i < Out.Count && i < 8; ++i)
    {
        const uintptr_t Item = Out.Data[i];
        const uintptr_t Data = Item ? Pointer(Item + ItemData) : 0, Rarity = Item ? Pointer(Item + ItemRarity) : 0;
        if (!Data)
            continue;
        Seat.Data.emplace_back(Data, Rarity);
        Seat.Choices.push_back({ItemName(Data, Rarity), Memory::NameOf(Data), Rarity ? Memory::NameOf(Rarity) : std::string{},
                                Memory::Read<uint8_t>(Item + ItemBroken).value_or(0) != 0});
        Names += (Names.empty() ? "" : ", ") + Seat.Choices.back().Name;
    }
    if (Out.Data)
        reinterpret_cast<FreeFn>(At(MemoryFree))(Out.Data);
    if (Seat.Data.empty())
        Core::Log::Warn("Airdrop-Auswahl: eigener Wurf für Client ohne Ergebnis, er wählt aus den Choices des Hosts (Sitzung {})", Host.Session);
    else
        Core::Log::Info("Airdrop-Auswahl: eigene Choices für Client (Sitzung {}, SeedModifier {} statt {}): {}", Host.Session, Seed, Roll.Seed,
                        Names);
    return Seat;
}

const std::vector<Game::Rewards::ChoiceItem>& ChoicesFor(uint64_t Peer)
{
    const ClientSeat& Seat = SeatFor(Peer);
    return Seat.Data.empty() ? Host.Choices : Seat.Choices;
}

const std::vector<std::pair<uintptr_t, uintptr_t>>& DataFor(uint64_t Peer)
{
    const ClientSeat& Seat = SeatFor(Peer);
    return Seat.Data.empty() ? Host.Data : Seat.Data;
}

// Revision der Choices, die der Client Peer sieht: die des Hosts, bei eigenem Wurf zusätzlich über dessen Daten.
uint64_t RevisionFor(uint64_t Peer)
{
    const ClientSeat& Seat = SeatFor(Peer);
    std::vector<uintptr_t> Parts = Host.Items;
    for (const auto& [Data, Rarity] : Seat.Data)
    {
        Parts.push_back(Data);
        Parts.push_back(Rarity);
    }
    return Revision(Parts);
}

// Host: Argumente und Items jedes nativen Wurfs merken. Die Clients würfeln erst beim ersten Sitzungsbild (SeatFor).
ItemArray* __fastcall GenerateChoicesHook(ItemArray* Out, uintptr_t GameMode, int32_t Level, int32_t Reroll, uintptr_t BagTag, int32_t Seed,
                                          uintptr_t ForPlayer, int32_t Count, uintptr_t Extra)
{
    ItemArray* Result = OriginalGenerateChoices(Out, GameMode, Level, Reroll, BagTag, Seed, ForPlayer, Count, Extra);
    if (CurrentRole() != NetRole::Host)
        return Result;
    LastRoll = {true, GameMode, BagTag, ForPlayer, Extra, Level, Reroll, Seed, Count, {}};
    for (int32_t i = 0; Out && Out->Data && i < Out->Count && i < 8; ++i)
        LastRoll.Items.push_back(Out->Data[i]);
    return Result;
}

void EndHostSession(const char* Why)
{
    if (!Host.Active)
        return;
    ClearReadyTint();
    if (const size_t Missing = MissingPicks(); Missing && RemoteReady.load())
        Core::Log::Warn("Airdrop-Auswahl: Sitzung {} endet ohne Wahl von {} Client(s) ({})", Host.Session, Missing, Why);
    else
        Core::Log::Info("Airdrop-Auswahl: Sitzung {} beendet ({})", Host.Session, Why);
    const uint64_t Last = Host.Session;
    Host = {};
    Host.Session = Last;
}

void __fastcall SetRewardsHook(uintptr_t Inventory, ItemArray* Items, int32_t Level)
{
    if (CurrentRole() == NetRole::Host && Items && Items->Data && Items->Count > 0 && Items->Count <= 8)
    {
        EndHostSession("neue Auswahl");
        Host.Active = true;
        ++Host.Session;
        Host.Inventory = Inventory;
        Host.Level = Level;
        for (int32_t i = 0; i < Items->Count; ++i)
        {
            const uintptr_t Item = Items->Data[i];
            const uintptr_t Data = Item ? Pointer(Item + ItemData) : 0, Rarity = Item ? Pointer(Item + ItemRarity) : 0;
            Host.Items.push_back(Item);
            Host.Data.emplace_back(Data, Rarity);
            Host.Choices.push_back({ItemName(Data, Rarity), Data ? Memory::NameOf(Data) : std::string{}, Rarity ? Memory::NameOf(Rarity) : std::string{},
                                    Item && Memory::Read<uint8_t>(Item + ItemBroken).value_or(0) != 0});
        }
        // Nur der Wurf, dessen Items genau diese Auswahl sind; Kisten mit festen Choices kommen ohne Wurf.
        if (LastRoll.Valid && LastRoll.Items == Host.Items)
            Host.Roll = std::move(LastRoll);
        LastRoll = {};
        Core::Log::Info("Airdrop-Auswahl: Sitzung {} mit {} Choices, Stufe {}, eigene Choices je Client {}", Host.Session, Host.Items.size(), Level,
                        Host.Roll.Valid);
    }
    OriginalSetRewards(Inventory, Items, Level);
}

bool ClientConfirm(uintptr_t Panel)
{
    if (Shown.Items.empty() || !Game::InventoryEdit::ClientEditing())
        return false;
    // HandleConfirmButton selbst ignoriert Bestätigen während eines Drags. Dann auch keinen Edit abschließen.
    if (Memory::Read<uint8_t>(Panel + PanelIsDragging).value_or(1))
        return true;
    OriginalConfirm(Panel); // entfernt die übrigen Choices, lokal
    // Gewählt ist die Instanz, die keine Belohnung mehr ist, bevorzugt die im Inventar (ein Rucksack kann schon verbraucht sein),
    // sonst eine, die als Eingabe einer Aufwertung verbraucht ist (airdrop-belohnung-aufwertung).
    std::vector<Game::InventoryEdit::ShownChoice> State;
    for (const uintptr_t Item : Shown.Items)
    {
        const bool Live = Alive(Item);
        State.push_back({Live, Live && IsReward(Item), Live && InInventory(Shown.Inventory, Item), Game::InventoryEdit::ClientConsumedInput(Item)});
    }
    const std::optional<uint32_t> Pick = Game::InventoryEdit::PickChoice(State);
    const bool Open = std::any_of(Shown.Items.begin(), Shown.Items.end(),
                                  [](uintptr_t Item) { return IsReward(Item) && InInventory(Shown.Inventory, Item); });
    if (!Pick && Open)
    {
        Core::Log::Info("Airdrop-Auswahl: Bestätigen ohne Wahl, Panel bleibt offen");
        return true;
    }
    // Je Instanz lebt/Belohnung/im Inventar/verbraucht, damit das Log belegt, welche Bedingung die Wahl trägt.
    std::string Flags;
    for (const auto& Next : State)
        Flags += std::string(Flags.empty() ? "" : " ") + (Next.Alive ? 'L' : '-') + (Next.Reward ? 'B' : '-') + (Next.InInventory ? 'I' : '-') +
                 (Next.Consumed ? 'V' : '-');
    Core::Log::Info("Airdrop-Auswahl: Client bestätigt im Panel, Wahl={}{} [{}]", Pick ? std::to_string(*Pick) : std::string("keine"),
                    Pick && State[*Pick].Consumed ? " (als Eingabe einer Aufwertung verbraucht)" : "", Flags);
    ClientPending = Game::InventoryEdit::FinishClient(Shown.Session, Shown.Revision,
                                                      Pick ? std::optional<uint8_t>(static_cast<uint8_t>(*Pick)) : std::nullopt,
                                                      Pick ? Shown.Items[*Pick] : 0);
    Shown.Items.clear();
    return true;
}

// bestaetigen-rundenende: Bestätigen im Lager am Rundenende zurückhalten (Knopf gelb), bis beide bereit sind. Falsch, wenn das
// native Bestätigen laufen soll; dann gilt das Rundenende als bestätigt. Im Drag bleibt es nativ, dort ist es ohne Wirkung.
bool HoldRoundEndConfirm(uintptr_t Panel)
{
    const NetRole Role = CurrentRole();
    if (!End.Id || End.Done == End.Id || Role == NetRole::Standalone || Memory::Read<uint8_t>(Panel + PanelIsDragging).value_or(1))
        return false;
    if (End.HeldPanel == Panel)
        return true; // schon bereit, weitere Klicks ändern nichts
    // Ein offener Edit des Clients (Aufwertung im Lager) hält sein Bestätigen bis zur Antwort des Hosts zurück.
    const bool Hold = Role == NetRole::Host ? RoundEndHeld()
                                            : ClientHoldsRoundEndConfirm(End.Id, End.Done, End.HostStatusId) || ClientPending.has_value();
    if (!Hold)
    {
        End.Done = End.Id;
        // Beim Host heißt nicht zurückgehalten auch: Client nicht verbunden oder nicht im Lager. Dann nicht „alle bereit“.
        const bool Alone = Role == NetRole::Host && std::none_of(RemotePeers.begin(), RemotePeers.end(), [](uint64_t Peer) {
                               const auto It = End.Clients.find(Peer);
                               return It != End.Clients.end() && It->second.In == End.Id;
                           });
        Core::Log::Info("Lager: {} bestätigt, {}", Role == NetRole::Host ? "Host" : "Client", Alone ? "ohne Client im Lager" : "alle bereit");
        return false;
    }
    End.HeldPanel = Panel;
    End.HeldRef = Objects::RefTo(Panel);
    End.HeldWorld = CurrentWorld();
    SetReadyTint(Panel, true);
    Core::Log::Info("Lager: {} bereit, wartet auf {}", Role == NetRole::Host ? "Host" : "Client", Role == NetRole::Host ? "die Clients" : "den Host");
    return true;
}

// Zurückgehaltenes Bestätigen im Lager nativ nachholen. Einmal: Bleibt es ohne Wirkung, bestätigt der Spieler erneut, dann
// läuft es direkt nativ. Ist das Panel weg oder die Welt gewechselt (Host schon weitergereist), nur die Farbe vergessen.
void ReleaseRoundEndConfirm(const char* Why)
{
    const uintptr_t Panel = End.HeldPanel;
    if (!Panel)
        return;
    if (End.HeldRef.Object != Panel || !HeldPanelUsable(End.HeldRef, End.HeldWorld))
    {
        const bool WorldChanged = End.HeldWorld != CurrentWorld();
        End.HeldPanel = 0;
        End.HeldRef = {};
        Tinted = {};
        Core::Log::Warn("Lager: {}, zurückgehaltenes Bestätigen verworfen ({})", WorldChanged ? "Welt gewechselt" : "Panel weg", Why);
        return;
    }
    if (Memory::Read<uint8_t>(Panel + PanelIsDragging).value_or(1))
        return; // nach dem Drag erneut
    End.HeldPanel = 0;
    End.HeldRef = {};
    End.Done = End.Id;
    SetReadyTint(Panel, false);
    Core::Log::Info("Lager: Bestätigen nachgeholt ({})", Why);
    OriginalConfirm(Panel);
}

// bestaetigen-alle: Bestätigen schließt das Panel nicht sofort, sondern markiert den Spieler als bereit (Knopf gelb). Weitere
// Klicks ändern nichts; ein Zurücknehmen hob im Spieltest das Bereit wieder auf, wenn der andere gerade bestätigte. Erst wenn
// Host und Client bereit sind, löst der Client sein natives Bestätigen aus und schickt den Edit; danach holt der Host sein
// Bestätigen nach (Tick).
void __fastcall ConfirmHook(uintptr_t Panel)
{
    if (CurrentRole() == NetRole::Client && !Shown.Items.empty() && !ClientPending && Game::InventoryEdit::ClientEditing())
    {
        if (Shown.Ready || Memory::Read<uint8_t>(Panel + PanelIsDragging).value_or(1))
            return; // schon bereit; im Drag nativ auch ohne Wirkung
        Shown.Ready = true;
        Shown.Panel = Panel;
        Shown.PanelRef = Objects::RefTo(Panel);
        Shown.PanelWorld = CurrentWorld();
        SetReadyTint(Panel, true);
        Core::Log::Info("Bestätigen: Client bereit, wartet auf alle (Sitzung {})", Shown.Session);
        return;
    }
    if (CurrentRole() == NetRole::Client && ClientConfirm(Panel))
        return;
    if (CurrentRole() == NetRole::Host && Host.Active && MissingPicks() && RemoteReady.load())
    {
        if (Host.HeldPanel == Panel || Memory::Read<uint8_t>(Panel + PanelIsDragging).value_or(1))
            return;
        Core::Log::Info("Bestätigen: Host bereit, wartet auf {} Client(s)", MissingPicks());
        Host.HeldPanel = Panel;
        Host.HeldRef = Objects::RefTo(Panel);
        Host.HeldWorld = CurrentWorld();
        SetReadyTint(Panel, true);
        return;
    }
    // werkbank-client, lager-handel-client: Hat der Client im Lager aufgewertet, verkauft oder repariert, geht die lokale Bearbeitung
    // beim Bestätigen als Edit an den Host.
    // Bis zur Antwort bleibt das Bestätigen zurückgehalten (HoldRoundEndConfirm, ClientRoundEnd).
    if (CurrentRole() == NetRole::Client && LagerEdit && LagerEdit == End.Id && Game::InventoryEdit::ClientEditing() && !ClientPending)
    {
        if (Memory::Read<uint8_t>(Panel + PanelIsDragging).value_or(1))
            return;
        // lager-edit-stabil: Vorprüfung gegen den Stand des Hosts. Reicht der gemeinsame Schrott nach seinen Ausgaben nicht mehr, bleibt
        // die Bearbeitung beim ersten Mal offen und der Client nicht bereit; die Anzeige steht dann auf 0. Er verkauft etwas und bestätigt
        // erneut. Reicht es dann immer noch nicht, nimmt das zweite Bestätigen die Bearbeitung zurück (OnLagerConfirm). Zum Test einer
        // Ablehnung siehe ScrapCoversHost.
        switch (Game::InventoryEdit::OnLagerConfirm(ScrapCoversHost(), Scrap.Blocked))
        {
        case Game::InventoryEdit::ShortConfirm::Block:
            Scrap.Blocked = true;
            Core::Log::Warn("Lager: Schrott reicht nach dem Stand des Hosts ({}) nicht, es fehlen {}; nicht bestätigt, Bearbeitung bleibt offen. "
                            "Erneutes Bestätigen ohne genug Schrott nimmt die Bearbeitung zurück",
                            Scrap.View.Host, Scrap.View.Missing);
            return;
        case Game::InventoryEdit::ShortConfirm::Revert:
            Core::Log::Warn("Lager: Schrott reicht weiter nicht (es fehlen {}), Bearbeitung zurückgenommen; Ausgangsstand neu bestätigen oder neu bearbeiten",
                            Scrap.View.Missing);
            LagerEdit = 0;
            EndScrapView(false);
            Game::InventoryEdit::RevertClient("Schrott reicht nach dem Stand des Hosts nicht");
            return;
        case Game::InventoryEdit::ShortConfirm::Send:
            break;
        }
        LagerEdit = 0;
        ClientPending = Game::InventoryEdit::FinishClient(0, 0, std::nullopt, 0);
        Core::Log::Info("Lager: Client bestätigt nach lokaler Bearbeitung, Edit {}", ClientPending ? std::to_string(ClientPending->Id) : std::string("ohne Änderung"));
        // lager-edit-ablehnung: Nahm der Client die Bearbeitung selbst zurück (Edit ungültig), bestätigt er nicht: Sonst wäre er mit
        // still zurückgesetztem Lager bereit, wie vorher nach einer Ablehnung durch den Host.
        if (!ClientPending && Game::InventoryEdit::ClientFinishReverted())
        {
            Core::Log::Warn("Lager: Bearbeitung war ungültig und ist zurückgenommen, nicht bestätigt; neu bearbeiten und erneut bestätigen");
            return;
        }
    }
    if (HoldRoundEndConfirm(Panel))
        return;
    OriginalConfirm(Panel);
}

// opt-werkbank-station: Offen-Zustand der Panels beim Client aus UAbstractPanel.OnOpenStateChanged(bool) und
// OnOpenStateChangedAndFinished(bool), die über ProcessEvent kommen. Im Spiel geprüft (13.11.2026): Das Feld AnimationContainer der
// Basisklasse ist bei Inventar- und Händler-Panel leer. Das Inventar-Panel meldet sein Öffnen nur über ...AndFinished(true) und sein
// Schließen über OnOpenStateChanged(false). Das Händler-Panel meldet sein Öffnen, aber nie sein Schließen: Man verlässt den Händler
// über das Inventar-Panel, dessen Schließen (Bestätigen) darum auch die Stations-Bearbeitung beendet.
struct PanelState
{
    Objects::Ref Panel;
    bool Open = false;
};
std::unordered_map<uintptr_t, PanelState> PanelStates;

void NotePanelState(uintptr_t Object, uintptr_t Function, void* Params)
{
    static uintptr_t Changed = 0, Finished = 0;
    if (!Changed && !(Changed = Objects::FindObject("OnOpenStateChanged", "AbstractPanel")))
        Changed = 1;
    if (!Finished && !(Finished = Objects::FindObject("OnOpenStateChangedAndFinished", "AbstractPanel")))
        Finished = 1;
    if ((Function != Changed && Function != Finished) || !Params || !Object)
        return;
    if (PanelStates.size() > 64)
        std::erase_if(PanelStates, [](const auto& Entry) { return !Objects::IsLive(Entry.second.Panel); });
    const bool Open = Memory::Read<uint8_t>(reinterpret_cast<uintptr_t>(Params)).value_or(0) != 0;
    PanelStates[Object] = {Objects::RefTo(Object), Open};
    constexpr uintptr_t PanelInventory = 0x370;
    if (!Open && Station.Active && Objects::IsA(Object, "InventoryPanel") && Pointer(Object + PanelInventory) == Station.Inventory)
        Station.Closed = true;
}

// Ist das Panel offen? Zuerst das gemeldete Ereignis, sonst UAbstractPanel.AnimationContainer und UPanelAnimationContainer.IsOpen
// über die Reflexion. Ohne beides gilt das Panel als geschlossen, dann beginnt keine Stations-Bearbeitung.
bool PanelOpen(uintptr_t Panel)
{
    if (const auto It = PanelStates.find(Panel); It != PanelStates.end() && It->second.Panel.Object == Panel && Objects::IsLive(It->second.Panel))
        return It->second.Open;
    constexpr Reflection::FieldSpec ContainerSpec{"/Script/DDSurvivors", "AbstractPanel", "AnimationContainer", "ObjectProperty", 8};
    constexpr Reflection::FieldSpec OpenSpec{"/Script/DDSurvivors", "PanelAnimationContainer", "IsOpen", "BoolProperty", 1};
    const auto ContainerField = Reflection::Property(ContainerSpec);
    const auto OpenField = Reflection::Property(OpenSpec);
    if (!ContainerField || !OpenField || !Alive(Panel))
        return false;
    const uintptr_t Container = Pointer(Panel + ContainerField->Offset);
    return Alive(Container) && (Memory::Read<uint8_t>(Container + OpenField->Offset).value_or(0) & OpenField->BoolMask) != 0;
}

// Panels einer Station: jedes lebende Inventar-Panel zum eigenen Inventar. Ein Durchlauf über das Objekt-Array, darum nur beim
// Beginn und danach alle zwei Sekunden.
std::vector<Objects::Ref> StationPanels(uintptr_t Inventory)
{
    constexpr uintptr_t PanelInventory = 0x370;
    std::vector<Objects::Ref> Result;
    const int32_t Total = Objects::Count();
    for (int32_t i = 0; i < Total; ++i)
    {
        const uintptr_t Object = Objects::At(i);
        if (!Object || Pointer(Object + PanelInventory) != Inventory || !Alive(Object) || !Objects::IsA(Object, "InventoryPanel"))
            continue;
        Result.push_back(Objects::RefTo(Object));
    }
    return Result;
}

bool AnyStationPanelOpen(const std::vector<Objects::Ref>& Panels)
{
    return std::any_of(Panels.begin(), Panels.end(), [](const Objects::Ref& Panel) { return Objects::IsLive(Panel) && PanelOpen(Panel.Object); });
}

// Client: Im Lager beginnt die erste Aufwertung (werkbank-client), der erste Verkauf oder die erste Reparatur (lager-handel-client)
// eine lokale Bearbeitung, die bis zum Bestätigen läuft. Vorher bleibt das Lager bei den nativen RPCs (rundenende-client).
// opt-werkbank-station: Ohne Rundenende beginnt dasselbe eine Stations-Bearbeitung, wenn ein Inventar-Panel offen ist.
// opt-haendler-client: Ein Kauf (Shop) kommt aus dem offenen Händler-Panel und braucht kein offenes Inventar-Panel.
// Solange der Client nach einem übernommenen Edit noch lokale Instanzen hält, beginnt keine neue Bearbeitung (ClientSettling).
// lager-edit-stabil: Reopen bei Aufwertung, Verkauf und Reparatur, siehe ClientReopensLager.
void BeginPanelEdit(uintptr_t Inventory, const char* What, bool Shop = false, bool Quiet = false, bool Reopen = false)
{
    if (Game::InventoryEdit::ClientEditing() || ClientPending || !Shown.Items.empty() || !Inventory ||
        Inventory != InventoryOfController(LocalController()))
        return;
    if (Game::InventoryEdit::ClientSettling())
    {
        if (!Quiet)
            Core::Log::Info("Inventar lokal: {} wartet, der Stand des Hosts zum letzten Edit ist noch nicht repliziert", What);
        return;
    }
    if (End.Id)
    {
        if (End.Done == End.Id)
            return;
        if (End.HeldPanel)
        {
            if (!ClientReopensLager(End.Id, End.Done, true, ClientPending.has_value(), Reopen))
                return;
            SetReadyTint(End.HeldPanel, false);
            End.HeldPanel = 0;
            End.HeldRef = {};
            Core::Log::Warn("Lager: {} nach dem Bereit, Bereit zurückgenommen; neue Bearbeitung, erneut bestätigen", What);
        }
        Game::InventoryEdit::BeginClient(Inventory, {}, LocalController());
        LagerEdit = End.Id;
        Core::Log::Info("Lager: {} beim Client, Lager wird lokal bearbeitet bis zum Bestätigen", What);
        return;
    }
    std::vector<Objects::Ref> Panels = StationPanels(Inventory);
    if (!Shop && !AnyStationPanelOpen(Panels))
    {
        if (!Quiet)
            Core::Log::Warn("Station: {} beim Client ohne offenes Panel ({} Panels zum Inventar), keine Bearbeitung", What, Panels.size());
        return;
    }
    Game::InventoryEdit::BeginClient(Inventory, {}, LocalController());
    Station = {};
    Station.Active = true;
    Station.World = CurrentWorld();
    Station.Inventory = Inventory;
    Station.Panels = std::move(Panels);
    Station.NextScan = GetTickCount64() + 2000;
    Core::Log::Info("Station: {} beim Client, Inventar wird lokal bearbeitet, bis das Panel schließt ({} Panels)", What, Station.Panels.size());
}

// Stations-Bearbeitung abschließen: Der Endstand geht als Edit an den Host.
void FinishStation(const char* Why)
{
    if (!Station.Active)
        return;
    Station = {};
    if (!Game::InventoryEdit::ClientEditing() || ClientPending)
        return;
    ClientPending = Game::InventoryEdit::FinishClient(0, 0, std::nullopt, 0);
    Core::Log::Info("Station: Bearbeitung beendet ({}), Edit {}", Why, ClientPending ? std::to_string(ClientPending->Id) : std::string("ohne Änderung"));
}

// Stations-Bearbeitung verwerfen, etwa nach einem Kartenwechsel. Lebt das Inventar nicht mehr, gibt es nichts wiederherzustellen.
void DropStation(const char* Why)
{
    if (!Station.Active)
        return;
    const bool InventoryAlive = Alive(Station.Inventory) && Objects::IsA(Station.Inventory, "InventoryComponent");
    Station = {};
    if (!Game::InventoryEdit::ClientEditing() || ClientPending)
        return;
    Core::Log::Warn("Station: Bearbeitung verworfen ({})", Why);
    if (InventoryAlive)
        Game::InventoryEdit::RevertClient(Why);
    else
        Game::InventoryEdit::ForgetClient();
}

// Client, je Takt: Die Stations-Bearbeitung endet, sobald kein Panel der Station mehr offen ist, nicht mitten in einem Drag.
void TickStation()
{
    if (!Station.Active)
        return;
    if (Station.World != CurrentWorld())
    {
        DropStation("Welt gewechselt");
        return;
    }
    if (!Game::InventoryEdit::ClientEditing())
    {
        Station = {}; // anderswo beendet (Ablehnung, Verbindung weg)
        return;
    }
    const ULONGLONG Now = GetTickCount64();
    if (Now < Station.NextPoll)
        return;
    Station.NextPoll = Now + 150;
    if (Now >= Station.NextScan)
    {
        Station.NextScan = Now + 2000;
        Station.Panels = StationPanels(Station.Inventory);
    }
    if (!Station.Closed && AnyStationPanelOpen(Station.Panels))
        return;
    for (const Objects::Ref& Panel : Station.Panels)
        if (Objects::IsLive(Panel) && Memory::Read<uint8_t>(Panel.Object + PanelIsDragging).value_or(0))
            return;
    FinishStation(Station.Closed ? "Inventar-Panel geschlossen" : "kein Panel mehr offen");
}

// lager-handel-client: HandleItemSold beim Client. ItemRepresentation.ConfirmSell schreibt den Preis lokal gut und ruft es
// direkt; es nimmt das Item über die Inventar-RPCs heraus (RemoveFromInventory mit SoldForScrap). Ohne Eingriff entfernte der
// Host das Item, ohne Schrott zu buchen. Jetzt läuft es nur in einer lokalen Bearbeitung: Der Edit meldet den Verkauf, der Host
// prüft und bucht. Die lokale Gutschrift ist nur Vorschau, danach gilt wieder der Schrott des Hosts (ApplyScrap).
void __fastcall SoldHook(uintptr_t Inventory, uintptr_t Item)
{
    if (CurrentRole() == NetRole::Client)
    {
        BeginPanelEdit(Inventory, "Verkauf", false, false, true);
        if (!Game::InventoryEdit::ClientEditingInventory(Inventory))
        {
            // Außerhalb einer Bearbeitung (etwa ohne Rundenende) verkauft der Client nicht: Der Host buchte keinen Schrott.
            Core::Log::Warn("Verkauf beim Client außerhalb einer Bearbeitung verworfen ({}, Aufrufer {:#x})", Memory::NameOf(Pointer(Item + ItemData)),
                            reinterpret_cast<uintptr_t>(_ReturnAddress()) - reinterpret_cast<uintptr_t>(GetModuleHandleW(nullptr)));
            return;
        }
        Core::Log::Info("Verkauf beim Client lokal: {}", Memory::NameOf(Pointer(Item + ItemData)));
    }
    OriginalSold(Inventory, Item);
}

// werkbank-client: UpgradeItems beim Client. Ablegen auf ein gleiches Item und die Werkbank rufen es direkt, es legt die
// Ausgabe lokal an (CreateItemInstance) und schickt das Entfernen der Eingaben sonst als Server-RPC: Der Host verlor die
// Eingaben, die Ausgabe kannte er nicht. Jetzt läuft es nur innerhalb einer lokalen Bearbeitung; der Edit meldet die
// Aufwertung, der Host führt sie selbst aus. Im Lager beginnt die erste Aufwertung eine Bearbeitung bis zum Bestätigen.
uintptr_t __fastcall UpgradeHook(uintptr_t Inventory, ItemArray* Inputs, uintptr_t Data, uintptr_t Rarity, bool FlagAsNew, int32_t Position)
{
    if (CurrentRole() != NetRole::Client)
        return OriginalUpgrade(Inventory, Inputs, Data, Rarity, FlagAsNew, Position);
    std::vector<uintptr_t> In;
    for (int32_t i = 0; Inputs && Inputs->Data && i < Inputs->Count && i < 16; ++i)
        In.push_back(Inputs->Data[i]);
    const uintptr_t Caller = reinterpret_cast<uintptr_t>(_ReturnAddress()) - reinterpret_cast<uintptr_t>(GetModuleHandleW(nullptr));
    BeginPanelEdit(Inventory, "Aufwertung", false, false, true);
    if (!Game::InventoryEdit::ClientEditingInventory(Inventory))
    {
        Core::Log::Warn("Aufwertung beim Client außerhalb einer Bearbeitung ({} Eingaben, Aufrufer {:#x}), läuft nativ", In.size(), Caller);
        return OriginalUpgrade(Inventory, Inputs, Data, Rarity, FlagAsNew, Position);
    }
    const uintptr_t Output = OriginalUpgrade(Inventory, Inputs, Data, Rarity, FlagAsNew, Position);
    Core::Log::Info("Aufwertung beim Client lokal (Aufrufer {:#x}), Ausgabe {}", Caller, Output != 0);
    Game::InventoryEdit::RecordUpgrade(In, Output, Data, Rarity);
    return Output;
}

// opt-haendler-client: TryBuyItem beim Client. Nativ zahlt das Panel lokal und schickt AddToInventory mit der lokalen Instanz des
// Shops: Beim Host kam ein Nullzeiger an, kein Item, kein Schrott gebucht. Jetzt läuft der Kauf nur in einer lokalen Bearbeitung
// (Station oder Lager): Das Item liegt lokal im Inventar, der Edit meldet Daten, Seltenheit und Preis, der Host legt das Item an
// und bucht. Der lokale Abzug ist nur Vorschau. Ohne offenes Inventar-Panel geht der Kauf sofort als eigener Edit an den Host: Das
// Händler-Panel meldet sein Schließen nie, und eine lange offene Bearbeitung hielte die übrigen Server-RPCs des Clients zurück.
// Automaten (ManuallyCallClearAndAdd) legen das Item erst später ab und bleiben nativ.
void __fastcall TryBuyHook(uintptr_t ShopItem)
{
    if (CurrentRole() != NetRole::Client)
        return OriginalTryBuy(ShopItem);
    const uintptr_t Item = Pointer(ShopItem + ShopItemInstance);
    if (!Alive(Item))
        return OriginalTryBuy(ShopItem); // nativ ohne Wirkung
    const uintptr_t Parent = Pointer(ShopItem + ButtonParentPanel);
    // Nur der Händler (WI_MerchantPanel_C). Der dubiose Händler hat einen eigenen Ablauf und ist nicht geprüft, er bleibt nativ.
    const bool IsShop = Alive(Parent) && Objects::IsA(Parent, "WI_MerchantPanel_C");
    if (Memory::Read<uint8_t>(ShopItem + ShopItemManualAdd).value_or(1) || !IsShop)
    {
        static unsigned Logged = 0;
        if (++Logged <= 5)
            Core::Log::Warn("Kauf beim Client in {} nicht abgedeckt (Automat, dubioser Händler oder unbekanntes Panel), läuft nativ",
                            Alive(Parent) ? Memory::NameOf(Pointer(Parent + Offsets::UObject::Class)) : std::string("?"));
        return OriginalTryBuy(ShopItem);
    }
    const uintptr_t Inventory = InventoryOfController(LocalController());
    BeginPanelEdit(Inventory, "Kauf", true);
    if (!Game::InventoryEdit::ClientEditingInventory(Inventory))
    {
        // Etwa solange ein Edit unbeantwortet ist: Der Host buchte nichts, das Item gäbe es nur beim Client.
        Core::Log::Warn("Kauf beim Client außerhalb einer Bearbeitung verworfen ({})", Memory::NameOf(Pointer(Item + ItemData)));
        return;
    }
    const uintptr_t Display = Pointer(ShopItem + ShopItemCostDisplay);
    const int32_t Cost = Alive(Display) ? Memory::Read<int32_t>(Display + CostDisplayActual).value_or(-1) : 0;
    const uintptr_t Data = Pointer(Item + ItemData), Rarity = Pointer(Item + ItemRarity);
    const auto Has = [&]
    {
        const std::vector<uintptr_t> Items = Game::InventoryEdit::ItemsOf(Inventory);
        return std::find(Items.begin(), Items.end(), Item) != Items.end();
    };
    const bool Had = Has();
    OriginalTryBuy(ShopItem);
    if (!Had && Has())
        Game::InventoryEdit::RecordPurchase(Item, Data, Rarity, Cost);
    else
        Core::Log::Info("Kauf beim Client nicht zustande gekommen ({}, Preis {})", Memory::NameOf(Data), Cost);
    if (Station.Active && !AnyStationPanelOpen(Station.Panels))
        FinishStation("Kauf");
}

// opt-kopierladen: Panel nach einer verweigerten Kopie wie beim nativen Fehlschlag von FinalizeCopyItem: Anzeige leeren
// (SetDisplayItem(nullptr)) und den Knopf „Item auswählen“ wieder freigeben, den HandleCopyItem gesperrt hat.
void ResetCopyPanel(uintptr_t Panel)
{
    constexpr Reflection::FieldSpec SelectSpec{"/Script/DDSurvivors", "CopyShopPanel", "SelectItemButton", "ObjectProperty", 8};
    static uintptr_t SetDisplay = 0, SetEnabled = 0;
    if (Function(SetDisplay, "SetDisplayItem", "CopyShopPanel"))
    {
        uintptr_t Params = 0;
        Objects::ProcessEvent(Panel, SetDisplay, &Params);
    }
    const auto Field = Reflection::Property(SelectSpec);
    const uintptr_t Select = Field ? Pointer(Panel + Field->Offset) : 0;
    if (Alive(Select) && Function(SetEnabled, "SetIsEnabled", "Widget"))
    {
        uint8_t Params[8]{1};
        Objects::ProcessEvent(Select, SetEnabled, Params);
    }
}

// opt-kopierladen: FinalizeCopyItem beim Client. Nativ legt es die Kopie lokal an und schickt AddToInventory mit dieser Instanz als
// Server-RPC: Beim Host kam ein Nullzeiger an, keine Kopie, kein Schrott gebucht (Live-Test 24.11.2026). Jetzt läuft die Kopie für das
// eigene Inventar nur in einer lokalen Bearbeitung (wie ein Kauf ohne offenes Inventar-Panel): Die Kopie liegt lokal im Inventar, der
// Edit meldet Original und Preis, der Host kopiert seine eigene Instanz und bucht. Der lokale Abzug ist nur Vorschau. Kommt keine
// Bearbeitung zustande, kopiert der Client nicht (ClientCopyStep).
void __fastcall FinalizeCopyHook(uintptr_t Panel)
{
    if (CurrentRole() != NetRole::Client)
        return OriginalFinalizeCopy(Panel);
    constexpr Reflection::FieldSpec ItemSpec{"/Script/DDSurvivors", "CopyShopPanel", "ItemToCopy", "ObjectProperty", 8};
    constexpr Reflection::FieldSpec InventorySpec{"/Script/DDSurvivors", "CopyShopPanel", "ItemInventory", "ObjectProperty", 8};
    const auto ItemField = Reflection::Property(ItemSpec);
    const auto InventoryField = Reflection::Property(InventorySpec);
    const uintptr_t Original = ItemField ? Pointer(Panel + ItemField->Offset) : 0;
    const uintptr_t Inventory = InventoryField ? Pointer(Panel + InventoryField->Offset) : 0;
    const int32_t Cost = Memory::Read<int32_t>(Panel + CopyShopPrice).value_or(-1);
    const bool Own = Alive(Original) && Inventory && Inventory == InventoryOfController(LocalController());
    if (Own)
        BeginPanelEdit(Inventory, "Kopie", true);
    switch (ClientCopyStep(true, Own, Game::InventoryEdit::ClientEditingInventory(Inventory), Game::InventoryEdit::ClientBaseItem(Original)))
    {
    case ClientCopy::Native:
        return OriginalFinalizeCopy(Panel);
    case ClientCopy::Refuse:
        Core::Log::Warn("Kopie beim Client verworfen ({}, Preis {}): keine Bearbeitung möglich oder Original erst in der Bearbeitung entstanden",
                        Alive(Original) ? Memory::NameOf(Pointer(Original + ItemData)) : std::string("?"), Cost);
        ResetCopyPanel(Panel);
        return;
    case ClientCopy::Record:
        break;
    }
    const std::vector<uintptr_t> Before = Game::InventoryEdit::ItemsOf(Inventory);
    OriginalFinalizeCopy(Panel);
    uintptr_t Made = 0;
    for (const uintptr_t Item : Game::InventoryEdit::ItemsOf(Inventory))
        if (!Made && std::find(Before.begin(), Before.end(), Item) == Before.end())
            Made = Item;
    if (Made)
        Game::InventoryEdit::RecordCopy(Made, Original, Cost);
    else
        Core::Log::Info("Kopie beim Client nicht zustande gekommen ({}, Preis {})", Memory::NameOf(Pointer(Original + ItemData)), Cost);
    if (Station.Active && !AnyStationPanelOpen(Station.Panels))
        FinishStation("Kopie");
}

// rucksack-platte-client: Die Rucksack-Platte zeichnet das Panel aus PlacedBagWrappers, je Feld ein Eintrag mit Bild. Die Einträge legt
// nur CreateDefaultBackpack auf dem Server an, sie replizieren nicht: Beim Client fehlte die Platte, das Panel zeigte nur die Felder
// (gemessen 03.12.2026: Host 8 Einträge, Client 0 bei 8 Feldern). Der Client trägt für jedes eigene Feld ohne Eintrag einen nach, wie der
// native Aufbau: Eintrag bauen, anhängen, Delegate auslösen. Notify nur, wenn das Panel schon steht.
// shortcut: Felder aus einem Rucksack, den der Host angelegt hat, bekommen das Einzelfeld-Bild statt des Rucksackbilds; Rucksackbild
// erst, wenn jemand die Zuordnung Feld zu Rucksack-Item braucht.
bool BagWrappersChecked = false;
bool CheckBagWrappers()
{
    // Prologe; BuildBagWrapper liest SingleBagTexture (+0x140) ungeprüft, darum der Test unten vor jedem Aufruf.
    BagWrappersChecked =
        Code::Expect(At(BuildBagWrapper), {0x4C, 0x89, 0x44, 0x24, 0x18, 0x48, 0x89, 0x54, 0x24, 0x10, 0x53, 0x55, 0x56, 0x57}, "PlacedBagData bauen") &&
        Code::Expect(At(BuildBagWrapper, 0x2F), {0x48, 0x8B, 0x81, 0x40, 0x01, 0x00, 0x00}, "PlacedBagData bauen, SingleBagTexture") &&
        Code::Expect(At(CopyBagWrapper), {0x48, 0x89, 0x5C, 0x24, 0x18, 0x48, 0x89, 0x6C, 0x24, 0x20, 0x48, 0x89, 0x4C, 0x24, 0x08}, "PlacedBagData kopieren") &&
        Code::Expect(At(BagArrayResizeGrow), {0x48, 0x89, 0x6C, 0x24, 0x18, 0x48, 0x89, 0x74, 0x24, 0x20, 0x57}, "TArray::ResizeGrow") &&
        Code::Expect(At(BagsBroadcast), {0x4C, 0x8B, 0xDC, 0x53, 0x55, 0x56, 0x57, 0x41, 0x56}, "Broadcast") &&
        Code::Expect(At(MemoryFree), {0x48, 0x85, 0xC9, 0x74, 0x2E}, "FMemory::Free");
    return BagWrappersChecked;
}

void FillBagWrappers(uintptr_t Inventory, bool Notify)
{
    if (!BagWrappersChecked || !Alive(Inventory) || Memory::Read<uint8_t>(Inventory + InventoryDefaultBackpack).value_or(1) != 0 ||
        !Alive(Pointer(Inventory + InventorySingleBag)))
        return; // Server-Stand vorhanden oder ohne Bild würde der native Bau Null lesen
    struct WrapperArray
    {
        uint8_t* Data;
        int32_t Num, Max;
    };
    auto* Wrappers = reinterpret_cast<WrapperArray*>(Inventory + InventoryBagWrappers);
    if (Wrappers->Num < 0 || Wrappers->Num > 1024 || (Wrappers->Num && !Wrappers->Data))
        return;
    std::vector<Game::InventoryEdit::Tile> Slots, Covered;
    for (const auto& Slot : Game::InventoryEdit::SlotsOf(Inventory))
        Slots.push_back(Slot.At);
    for (int32_t i = 0; i < Wrappers->Num; ++i)
    {
        const uintptr_t Unlocked = reinterpret_cast<uintptr_t>(Wrappers->Data) + i * BagWrapperSize + BagWrapperSlots;
        const uintptr_t Data = Pointer(Unlocked);
        const int32_t Count = Memory::Read<int32_t>(Unlocked + 8).value_or(0);
        for (int32_t k = 0; Data && k < Count && k < 64; ++k)
            Covered.emplace_back(Memory::Read<int32_t>(Data + 8 * k).value_or(0), Memory::Read<int32_t>(Data + 8 * k + 4).value_or(0));
    }
    const std::vector<Game::InventoryEdit::Tile> Missing = Game::InventoryEdit::MissingBagTiles(Slots, Covered);
    if (Missing.empty())
        return;
    using BuildFn = void*(__fastcall*)(uintptr_t, void*, uint64_t);
    using CopyFn = void*(__fastcall*)(void*, const void*);
    using ResizeGrowFn = int32_t(__fastcall*)(uint32_t, WrapperArray*, int32_t*);
    using BroadcastFn = void(__fastcall*)(uintptr_t, void*);
    using FreeFn = void(__fastcall*)(void*);
    for (const auto& [X, Y] : Missing)
    {
        alignas(16) uint8_t Wrapper[BagWrapperSize]{};
        reinterpret_cast<BuildFn>(At(BuildBagWrapper))(Inventory, Wrapper, static_cast<uint32_t>(X) | static_cast<uint64_t>(static_cast<uint32_t>(Y)) << 32);
        Wrapper[BagWrapperReady] = 1;
        const int32_t Index = Wrappers->Num == Wrappers->Max ? reinterpret_cast<ResizeGrowFn>(At(BagArrayResizeGrow))(0x848, Wrappers, &Wrappers->Max)
                                                             : Wrappers->Num;
        Wrappers->Num = Index + 1;
        reinterpret_cast<CopyFn>(At(CopyBagWrapper))(Wrappers->Data + Index * BagWrapperSize, Wrapper);
        reinterpret_cast<FreeFn>(At(MemoryFree))(*reinterpret_cast<void**>(Wrapper + BagWrapperSlots));
    }
    if (Notify)
    {
        // Wie der native Aufbau: Parameter ist die Liste der Felder.
        struct
        {
            Game::InventoryEdit::Tile* Data;
            int32_t Num, Max;
        } Tiles{Slots.data(), static_cast<int32_t>(Slots.size()), static_cast<int32_t>(Slots.size())};
        void* Params = &Tiles;
        reinterpret_cast<BroadcastFn>(At(BagsBroadcast))(Inventory + InventoryBagsChanged, &Params);
    }
    Core::Log::Info("Rucksack-Platte: {} Bild-Einträge beim Client nachgetragen, jetzt {} bei {} Feldern{}", Missing.size(), Wrappers->Num,
                    Slots.size(), Notify ? ", Panel benachrichtigt" : "");
}

// CachedBackpackLocalPosition (+0x150) ist NICHT repliziert. Die echte Instanz
// aus dem Host-Inventar kommt daher mit (0, 0), obwohl ZeroPivotTile und Slots
// korrekt replizieren. SetupInventory zeichnet sonst Revolver und Pistole
// übereinander. Den nativen UI-Snap nutzen, nicht Inventar oder Pixelraster erfinden.
// Nur zum Test (airdrop-rucksack-absturz): DDCOOP_TEST_SNAP_RESERVE=1 hängt beim ersten Ausrichten nach SetupInventory die Anzeige
// des ersten Rucksack-Items in die Reserve des Panels (VerticalBox), wie im Live-Test vom 02.12.; der Schutz muss sie auslassen.
// Ein Spike-Befehl reicht dafür nicht, SetupInventory hängt Rucksack-Items vorher immer zurück in den Canvas.
void InjectForeignSlot(uintptr_t Panel, uintptr_t Representation)
{
    static bool Pending = []
    {
        char Value[4]{};
        return GetEnvironmentVariableA("DDCOOP_TEST_SNAP_RESERVE", Value, sizeof(Value)) == 1 && Value[0] == '1';
    }();
    if (!Pending)
        return;
    Pending = false;
    constexpr Reflection::FieldSpec ReserveSpec{"/Script/DDSurvivors", "InventoryPanel", "ReserveContainer", "ObjectProperty", 8};
    static uintptr_t AddChild = 0;
    const auto Reserve = Reflection::Property(ReserveSpec);
    const uintptr_t Box = Reserve ? Pointer(Panel + Reserve->Offset) : 0;
    if (!Alive(Box) || !Function(AddChild, "AddChildToVerticalBox", "VerticalBox"))
        return;
    struct
    {
        uintptr_t Content, Result;
    } Params{Representation, 0};
    Objects::ProcessEvent(Box, AddChild, &Params);
    Core::Log::Warn("Testschalter DDCOOP_TEST_SNAP_RESERVE: Anzeige {:#x} in die Reserve gehängt (Slot {:#x})", Representation, Params.Result);
}

void RestoreBackpackVisuals(uintptr_t Panel)
{
    if (CurrentRole() != NetRole::Client || !Alive(Panel) || Memory::Read<uint8_t>(Panel + PanelIsDragging).value_or(1))
        return;
    constexpr uintptr_t PanelInventory = 0x370;
    const uintptr_t Inventory = Pointer(Panel + PanelInventory);
    const uintptr_t Controller = LocalController();
    if (!Alive(Inventory) || !Controller || Pointer(Inventory + InventoryPlayerState) != Pointer(Controller + ControllerPlayerState))
        return;
    static uintptr_t GetContainer = 0, GetRepresentation = 0, Snap = 0;
    if (!Function(GetContainer, "GetBackpackContainer", "InventoryPanel") ||
        !Function(GetRepresentation, "TryGetItemRepresentation", "InventoryPanel") ||
        !Function(Snap, "SnapRepresentationToTile", "InventoryPanel"))
        return;
    // airdrop-rucksack-absturz: Der Snap castet den Slot der Anzeige auf CanvasPanelSlot und schreibt ungeprüft hinein. Ohne
    // auflösbare Felder lieber gar nicht ausrichten.
    constexpr Reflection::FieldSpec WidgetSlotSpec{"/Script/UMG", "Widget", "Slot", "ObjectProperty", 8};
    constexpr Reflection::FieldSpec SlotParentSpec{"/Script/UMG", "PanelSlot", "Parent", "ObjectProperty", 8};
    const auto WidgetSlot = Reflection::Property(WidgetSlotSpec);
    const auto SlotParent = Reflection::Property(SlotParentSpec);
    if (!WidgetSlot || !SlotParent)
        return;
    uintptr_t Container = 0;
    Objects::ProcessEvent(Panel, GetContainer, &Container);
    if (!Alive(Container))
        return;
    const uintptr_t Data = Pointer(Inventory + InventoryItems);
    const int32_t Count = Memory::Read<int32_t>(Inventory + InventoryItems + 8).value_or(-1);
    if (!Data || Count <= 0 || Count > 4096)
        return;
    // opt-rucksack-ueberlappung: Der Snap erwartet die obere linke Ecke der belegten Felder, nicht den Pivot (SnapTile).
    const std::vector<Game::InventoryEdit::SlotInfo> Slots = Game::InventoryEdit::SlotsOf(Inventory);
    unsigned Restored = 0, Moved = 0, Outside = 0;
    for (int32_t i = 0; i < Count; ++i)
    {
        const uintptr_t Item = Pointer(Data + 8 * i);
        if (!Alive(Item) || IsReward(Item) || !Memory::Read<uint8_t>(Item + ItemInBackpack).value_or(0))
            continue;
        std::vector<Game::InventoryEdit::Tile> Tiles;
        for (const auto& Slot : Slots)
            if (Slot.Occupier == Item)
                Tiles.push_back(Slot.At);
        struct
        {
            uintptr_t Item, Representation;
            bool Found;
            uint8_t Pad[7];
        } Lookup{Item, 0, false, {}};
        static_assert(sizeof(Lookup) == 0x18);
        Objects::ProcessEvent(Panel, GetRepresentation, &Lookup);
        if (!Lookup.Found || !Alive(Lookup.Representation))
            continue;
        InjectForeignSlot(Panel, Lookup.Representation);
        // airdrop-rucksack-absturz (Live-Test 02.12.): Nach dem Ablegen eines Rucksacks löste NotifySlots SetupInventory aus; danach
        // hing die Anzeige eines Rucksack-Items (die eben aufgewertete Ballonpumpe) in einem Slot einer anderen Klasse, der Snap las bei 0x80.
        const uintptr_t Slot = Pointer(Lookup.Representation + WidgetSlot->Offset);
        const uintptr_t Parent = Alive(Slot) ? Pointer(Slot + SlotParent->Offset) : 0;
        if (!Game::Patches::SnapsIntoContainer(Parent, Container))
        {
            ++Outside;
            static unsigned OutsideLines = 0;
            if (OutsideLines < 50)
            {
                ++OutsideLines;
                Core::Log::Info("Rucksack-Anzeige: {} nicht ausgerichtet, Anzeige hängt in {} ({}), nicht im Rucksack-Container; "
                                "Rucksack {}, Lager {}",
                                Memory::NameOf(Pointer(Item + ItemData)), Parent ? Memory::NameOf(Parent) : std::string("-"),
                                Parent ? Memory::NameOf(Pointer(Parent + 0x10)) : std::string("kein Slot"),
                                Memory::Read<uint8_t>(Item + ItemInBackpack).value_or(0), Memory::Read<uint8_t>(Item + ItemInStash).value_or(0));
            }
            continue;
        }
        struct
        {
            uintptr_t Representation;
            int32_t X, Y;
            uintptr_t Container;
        } Params{Lookup.Representation, 0, 0, Container};
        static_assert(sizeof(Params) == 0x18);
        if (!Memory::ReadBytes(Item + ItemPivotTile, &Params.X, 8))
            continue;
        const Game::InventoryEdit::Tile Corner = Game::InventoryEdit::SnapTile({Params.X, Params.Y}, Tiles);
        Moved += Corner != Game::InventoryEdit::Tile{Params.X, Params.Y};
        Params.X = Corner.first;
        Params.Y = Corner.second;
        Objects::ProcessEvent(Panel, Snap, &Params);
        ++Restored;
        // opt-rucksack-ueberlappung: je Item eine Zeile für die Auswertung eines Live-Tests, begrenzt. Position ist der
        // Pixelpositions-Cache nach dem Snap (CachedBackpackLocalPosition, zwei double).
        static unsigned Lines = 0;
        if (Lines < 300)
        {
            ++Lines;
            const int32_t PivotX = Memory::Read<int32_t>(Item + ItemPivotTile).value_or(0), PivotY = Memory::Read<int32_t>(Item + ItemPivotTile + 4).value_or(0);
            Core::Log::Info("Rucksack-Anzeige: {} Drehung {} Pivot ({}, {}) Ecke ({}, {}) {} Felder, Position ({:.0f}, {:.0f})",
                            Memory::NameOf(Pointer(Item + ItemData)), Memory::Read<int32_t>(Item + 0xD8).value_or(0), PivotX, PivotY, Corner.first,
                            Corner.second, Tiles.size(), Memory::Read<double>(Item + 0x150).value_or(0), Memory::Read<double>(Item + 0x158).value_or(0));
        }
    }
    if (Restored || Outside)
        Core::Log::Info("Airdrop-Auswahl: {} Rucksack-Anzeige(n) aus replizierten Feldern positioniert, {} davon mit Ecke abseits des Pivots, "
                        "{} außerhalb des Rucksack-Containers ausgelassen",
                        Restored, Moved, Outside);
}

// airdrop-dodge-absturz: SetupInventory liest das Inventar des Panels (+0x370) ohne Prüfung, und keiner der acht nativen Aufrufer
// prüft es vorher, darunter Ereignis-Handler. Dodgte der Client in einen Airdrop, kam der Aufruf manchmal ohne Inventar und
// stürzte ab. Ohne Inventar gibt es nichts aufzubauen; der nächste Aufruf mit Inventar holt es nach. Der Aufrufer steht im Log.
// airdrop-auswahl-absturz: ForceUpdateFromComponent ruft SetupInventory und reicht danach selbst das Inventar an
// InventoryComponent::GetItems (0x59660C0) weiter, das [Inventar+0x108] liest; ohne Inventar der Absturz beim Lesen von 0x108.
// Darum entfällt auch dieser Aufruf ganz. Das Log nennt Panel, Klasse, Zustand und Aufrufer, einmal je Panel, und meldet, wenn
// dasselbe Panel später mit Inventar aufgebaut wird.
Game::Patches::PanelsWithoutInventory SkippedPanels;

uintptr_t PanelInventoryOf(uintptr_t Panel)
{
    constexpr uintptr_t PanelInventory = 0x370;
    return Panel ? Memory::Read<uintptr_t>(Panel + PanelInventory).value_or(0) : 0;
}

bool PanelReady(uintptr_t Panel, const char* What, uintptr_t Caller)
{
    if (Game::Patches::PanelMayRebuild(Panel, PanelInventoryOf(Panel)))
    {
        if (SkippedPanels.Rebuilt(Panel))
            Core::Log::Info("Inventar: {} baut Panel {:#x} jetzt mit Inventar auf ({} Panel(s) warten noch)", What, Panel,
                            SkippedPanels.Waiting());
        return true;
    }
    if (SkippedPanels.Skip(Panel))
        Core::Log::Warn("Inventar: {} ohne Inventar ausgelassen, Panel {:#x} {} ({}, {}), Aufrufer {:#x}, bisher {} ausgelassen", What,
                        Panel, Panel ? Memory::NameOf(Panel) : std::string("-"), Panel && Objects::IsA(Panel, "InventoryPanel") ? "InventoryPanel" : "andere Klasse",
                        Panel && PanelOpen(Panel) ? "offen" : "geschlossen",
                        Caller - reinterpret_cast<uintptr_t>(GetModuleHandleW(nullptr)), SkippedPanels.Skipped());
    return false;
}

void __fastcall SetupInventoryHook(uintptr_t Panel)
{
    if (!PanelReady(Panel, "SetupInventory", reinterpret_cast<uintptr_t>(_ReturnAddress())))
        return;
    // rucksack-platte-client: Einträge vor dem Aufbau, damit das Panel die Platte gleich zeichnet.
    if (CurrentRole() == NetRole::Client)
        if (const uintptr_t Own = InventoryOfController(LocalController()); Own && Own == PanelInventoryOf(Panel))
            FillBagWrappers(Own, false);
    OriginalSetupInventory(Panel);
    RestoreBackpackVisuals(Panel);
}

void __fastcall ForceUpdateHook(uintptr_t Panel)
{
    if (!PanelReady(Panel, "ForceUpdateFromComponent", reinterpret_cast<uintptr_t>(_ReturnAddress())))
        return;
    OriginalForceUpdate(Panel);
}

// airdrop-auswahl-absturz, Ursache: Beim Client lief die Init des Inventar-Panels nach der Reise, bevor PlayerState und Inventar
// repliziert waren (Live-Test 30.11.: PlayerState des Controllers null, danach Inventar, Panel-Felder dauerhaft leer). Die Init
// läuft je Widget nur einmal, das Panel blieb ohne Inventar, und SetRewardItems las es beim Öffnen der Auswahl ungeprüft. Darum
// wartet die Init beim Client, bis das Inventar auflösbar ist; TickHeldPanelInits holt sie dann einmal nach.
std::vector<Objects::Ref> HeldInits;
ULONGLONG NextInitCheck = 0;

bool LocalInventoryResolvable()
{
    const uintptr_t Controller = LocalController();
    const uintptr_t State = Controller ? Pointer(Controller + ControllerPlayerState) : 0;
    return State && InventoryOf(State);
}

void __fastcall PanelInitHook(uintptr_t Panel)
{
    const NetRole Role = CurrentRole();
    const bool Done = !Panel || Memory::Read<uint8_t>(Panel + PanelInitialized).value_or(1) != 0;
    if (Done || !Game::Patches::PanelInitWaits(Role, Role != NetRole::Client || LocalInventoryResolvable()))
    {
        OriginalPanelInit(Panel);
        return;
    }
    if (std::none_of(HeldInits.begin(), HeldInits.end(), [Panel](const Objects::Ref& Held) { return Held.Object == Panel; }))
    {
        HeldInits.push_back(Objects::RefTo(Panel));
        const uintptr_t Controller = LocalController();
        Core::Log::Info("Inventar-Panel: Init von {:#x} wartet auf das Inventar des Clients (PlayerState {})", Panel,
                        Controller && Pointer(Controller + ControllerPlayerState) ? "da" : "fehlt");
    }
}

void TickHeldPanelInits()
{
    if (HeldInits.empty())
        return;
    if (CurrentRole() != NetRole::Client)
    {
        HeldInits.clear();
        return;
    }
    const ULONGLONG Now = GetTickCount64();
    if (Now < NextInitCheck)
        return;
    NextInitCheck = Now + 250;
    std::erase_if(HeldInits, [](const Objects::Ref& Held) { return !Objects::IsLive(Held); });
    if (HeldInits.empty() || !LocalInventoryResolvable())
        return;
    for (const Objects::Ref& Held : std::exchange(HeldInits, {}))
    {
        if (!Objects::IsLive(Held))
            continue;
        // Wie der Aufbau des Widgets: Init, dann SetupInventory (das der Client-Refresh ohne Inventar ausgelassen hat).
        OriginalPanelInit(Held.Object);
        if (const uintptr_t Inventory = PanelInventoryOf(Held.Object))
        {
            SetupInventoryHook(Held.Object);
            Core::Log::Info("Inventar-Panel: Init von {:#x} nachgeholt, Inventar {:#x}", Held.Object, Inventory);
        }
        else
            Core::Log::Warn("Inventar-Panel: Init von {:#x} nachgeholt, Inventar fehlt weiter", Held.Object);
    }
}

// panel-inventar-absturz: Die native Methode öffnet die Auswahl und liest das Panel-Inventar selbst.
// Ihr TArray-Argument ist eine vom Aufrufer erzeugte Kopie, deren Speicher die Methode normalerweise freigibt.
struct HeldPanelReward
{
    Objects::Ref Panel;
    uintptr_t World;
    NetRole Role;
    int32_t Level, Capacity;
    std::unique_ptr<uintptr_t, FreeFn> Data;
    std::vector<Objects::Ref> Items;
};
std::map<uintptr_t, HeldPanelReward> HeldPanelRewards;

void __fastcall PanelShowRewardsHook(uintptr_t Panel, ItemArray* Items, int32_t Level)
{
    const bool OnGameThread = Core::GameThread().IsDrainThread();
    const bool Replaced = OnGameThread && HeldPanelRewards.erase(Panel) != 0;
    if (Alive(PanelInventoryOf(Panel)))
    {
        OriginalPanelShowRewards(Panel, Items, Level);
        return;
    }

    const auto Array = Memory::Read<ItemArray>(reinterpret_cast<uintptr_t>(Items));
    if (!Array)
        return;
    std::unique_ptr<uintptr_t, FreeFn> Data(Array->Data, reinterpret_cast<FreeFn>(At(MemoryFree)));
    if (!OnGameThread || Array->Count < 0 || Array->Count > Array->Max || (Array->Count && !Data))
        return;
    const auto PanelRef = Objects::RefTo(Panel);
    const uintptr_t World = CurrentWorld();
    if (!PanelRef.Object || !World)
        return;

    HeldPanelReward Held{PanelRef, World, CurrentRole(), Level, Array->Max, std::move(Data), {}};
    for (int32_t i = 0; i < Array->Count; ++i)
    {
        const auto Item = Objects::RefTo(Pointer(reinterpret_cast<uintptr_t>(Array->Data + i)));
        if (!Item.Object)
            return;
        Held.Items.push_back(Item);
    }
    HeldPanelRewards.emplace(Panel, std::move(Held));
    if (!Replaced)
        Core::Log::Info("Inventar-Panel: Auswahl von {:#x} wartet auf Inventar (Stufe {})", Panel, Level);
}

void TickHeldPanelRewards()
{
    if (HeldPanelRewards.empty())
        return;
    const uintptr_t World = CurrentWorld();
    const NetRole Role = CurrentRole();
    for (auto It = HeldPanelRewards.begin(); It != HeldPanelRewards.end();)
    {
        auto& Held = It->second;
        const bool PanelLive = Held.Role == Role && Objects::IsLive(Held.Panel);
        const bool ItemsLive = std::all_of(Held.Items.begin(), Held.Items.end(), Objects::IsLive);
        const bool InventoryReady = PanelLive && Held.World == World && Alive(PanelInventoryOf(Held.Panel.Object));
        switch (HeldPanelRewardStep(PanelLive, ItemsLive, Held.World, World, InventoryReady))
        {
        case PanelRewardStep::Discard:
            It = HeldPanelRewards.erase(It);
            break;
        case PanelRewardStep::Wait:
            ++It;
            break;
        case PanelRewardStep::Replay:
        {
            const uintptr_t Panel = Held.Panel.Object;
            const int32_t Level = Held.Level;
            ItemArray Items{Held.Data.release(), static_cast<int32_t>(Held.Items.size()), Held.Capacity};
            // Vor dem nativen Aufruf entfernen: Er kann Widget-Ereignisse auslösen.
            HeldPanelRewards.erase(It);
            Core::Log::Info("Inventar-Panel: Auswahl von {:#x} nachgeholt (Stufe {})", Panel, Level);
            OriginalPanelShowRewards(Panel, &Items, Level);
            return;
        }
        }
    }
}

bool CheckSetRewards()
{
    return Code::Expect(At(SetRewardItems), {0x48, 0x89, 0x5C, 0x24, 0x18, 0x48, 0x89, 0x54, 0x24, 0x10}, "InventoryComponent.SetRewardItems");
}
bool CheckConfirm()
{
    if (!Code::Expect(At(CreateItemInstance), {0x48, 0x89, 0x5C, 0x24, 0x08, 0x55, 0x56, 0x57, 0x48, 0x81, 0xEC}, "InventoryComponent::CreateItemInstance"))
        return false;
    // Dazu der native Drag-Test (cmp byte ptr [rdi+IsDragging],0), damit PanelIsDragging zum Build passt.
    static_assert(PanelIsDragging == 0x788, "Drag-Test unten anpassen");
    return Code::Expect(At(PanelConfirm), {0x48, 0x89, 0x5C, 0x24, 0x18, 0x55, 0x56, 0x57, 0x48, 0x83, 0xEC, 0x40, 0x48, 0x8B, 0xF9},
                        "InventoryPanel.HandleConfirmButton") &&
           Code::Expect(At(PanelConfirm, 0x4A), {0x80, 0xBF, 0x88, 0x07, 0x00, 0x00, 0x00},
                        "InventoryPanel.HandleConfirmButton, IsDragging") &&
           Code::Expect(At(MemoryFree), {0x48, 0x85, 0xC9, 0x74, 0x2E}, "FMemory::Free");
}
bool CheckGenerateChoices()
{
    return Code::Expect(At(GenerateChoices), {0x48, 0x8B, 0xC4, 0x48, 0x89, 0x58, 0x20, 0x55, 0x56, 0x57, 0x41, 0x54}, "Generator der Airdrop-Choices") &&
           Code::Expect(At(MemoryFree), {0x48, 0x85, 0xC9, 0x74, 0x2E}, "FMemory::Free");
}
bool ApplyGenerateChoices(Code::Writer&)
{
    return Core::Hooks::Install(reinterpret_cast<void*>(At(GenerateChoices)), reinterpret_cast<void*>(&GenerateChoicesHook),
                                reinterpret_cast<void**>(&OriginalGenerateChoices));
}
bool ApplySetRewards(Code::Writer&)
{
    return Core::Hooks::Install(reinterpret_cast<void*>(At(SetRewardItems)), reinterpret_cast<void*>(&SetRewardsHook),
                                reinterpret_cast<void**>(&OriginalSetRewards));
}
bool ApplyConfirm(Code::Writer&)
{
    return Core::Hooks::Install(reinterpret_cast<void*>(At(PanelConfirm)), reinterpret_cast<void*>(&ConfirmHook),
                                reinterpret_cast<void**>(&OriginalConfirm));
}
bool CheckSetupInventory()
{
    return Code::Expect(At(PanelSetupInventory), {0x48, 0x89, 0x5C, 0x24, 0x10, 0x48, 0x89, 0x74, 0x24, 0x18}, "InventoryPanel.SetupInventory") &&
           CheckBagWrappers();
}
bool ApplySetupInventory(Code::Writer&)
{
    return Core::Hooks::Install(reinterpret_cast<void*>(At(PanelSetupInventory)), reinterpret_cast<void*>(&SetupInventoryHook),
                                reinterpret_cast<void**>(&OriginalSetupInventory));
}
bool CheckForceUpdate()
{
    // Prolog bis mov rdi,rcx; call SetupInventory; mov rdx,[rdi+370h]: belegt zugleich den Lesezugriff hinter dem Aufruf.
    return Code::Expect(At(PanelForceUpdate), {0x48, 0x89, 0x5C, 0x24, 0x08, 0x48, 0x89, 0x74, 0x24, 0x10, 0x48, 0x89, 0x7C, 0x24, 0x18},
                        "InventoryPanel::ForceUpdateFromComponent") &&
           Code::Expect(At(PanelForceUpdate, 0x24), {0x48, 0x8B, 0xF9, 0xE8}, "InventoryPanel::ForceUpdateFromComponent, Aufruf") &&
           Code::Expect(At(PanelForceUpdate, 0x2C), {0x48, 0x8B, 0x97, 0x70, 0x03, 0x00, 0x00},
                        "InventoryPanel::ForceUpdateFromComponent, Inventar");
}
bool CheckPanelInit()
{
    // Prolog bis zum Test des Flags: belegt zugleich PanelInitialized.
    static_assert(PanelInitialized == 0x35D, "Flag-Test unten anpassen");
    return Code::Expect(At(PanelInit), {0x40, 0x55, 0x53, 0x56, 0x57, 0x41, 0x54, 0x41, 0x55, 0x41, 0x56, 0x41, 0x57, 0x48, 0x8B, 0xEC},
                        "InventoryPanel Init") &&
           Code::Expect(At(PanelInit, 0x1E), {0x44, 0x38, 0xB9, 0x5D, 0x03, 0x00, 0x00}, "InventoryPanel Init, Flag");
}
bool ApplyPanelInit(Code::Writer&)
{
    return Core::Hooks::Install(reinterpret_cast<void*>(At(PanelInit)), reinterpret_cast<void*>(&PanelInitHook),
                                reinterpret_cast<void**>(&OriginalPanelInit));
}
bool ApplyForceUpdate(Code::Writer&)
{
    return Core::Hooks::Install(reinterpret_cast<void*>(At(PanelForceUpdate)), reinterpret_cast<void*>(&ForceUpdateHook),
                                reinterpret_cast<void**>(&OriginalForceUpdate));
}
bool CheckPanelShowRewards()
{
    return Code::Expect(At(PanelShowRewards), {0x44, 0x89, 0x44, 0x24, 0x18, 0x48, 0x89, 0x54, 0x24, 0x10, 0x55, 0x53, 0x56, 0x57, 0x41, 0x54},
                        "InventoryPanel: Auswahl") &&
           Code::Expect(At(PanelShowRewards, 0x583), {0x48, 0x8B, 0x8F, 0x70, 0x03, 0x00, 0x00, 0xE8}, "InventoryPanel: Auswahl liest Inventar") &&
           Code::Expect(At(PanelShowRewards, 0xD0C), {0x49, 0x8B, 0x4D, 0x00, 0x48, 0x85, 0xC9, 0x74, 0x06}, "InventoryPanel: Auswahl hat eigenes Array") &&
           ExpectBranch(At(PanelShowRewards, 0xD15), CallRel32, MemoryFree, "InventoryPanel: Auswahl gibt Array frei") &&
           Code::Expect(At(MemoryFree), {0x48, 0x85, 0xC9, 0x74, 0x2E}, "FMemory::Free");
}
bool ApplyPanelShowRewards(Code::Writer&)
{
    return Core::Hooks::Install(reinterpret_cast<void*>(At(PanelShowRewards)), reinterpret_cast<void*>(&PanelShowRewardsHook),
                                reinterpret_cast<void**>(&OriginalPanelShowRewards));
}
bool CheckUpgrade()
{
    return Code::Expect(At(UpgradeItems), {0x48, 0x89, 0x5C, 0x24, 0x08, 0x4C, 0x89, 0x4C, 0x24, 0x20, 0x55, 0x56, 0x57}, "InventoryComponent::UpgradeItems");
}
bool ApplyUpgrade(Code::Writer&)
{
    return Core::Hooks::Install(reinterpret_cast<void*>(At(UpgradeItems)), reinterpret_cast<void*>(&UpgradeHook),
                                reinterpret_cast<void**>(&OriginalUpgrade));
}
bool CheckSold()
{
    // Beide Builds gleich: Prolog, dann xor r8d,r8d; mov rbx,rdx; mov rdi,rcx vor RemoveFromBackpack.
    return Code::Expect(At(HandleItemSold), {0x48, 0x89, 0x5C, 0x24, 0x08, 0x57, 0x48, 0x83, 0xEC, 0x20, 0x45, 0x33, 0xC0, 0x48, 0x8B, 0xDA},
                        "InventoryComponent::HandleItemSold");
}
bool ApplySold(Code::Writer&)
{
    return Core::Hooks::Install(reinterpret_cast<void*>(At(HandleItemSold)), reinterpret_cast<void*>(&SoldHook),
                                reinterpret_cast<void**>(&OriginalSold));
}
bool CheckTryBuy()
{
    static_assert(ShopItemInstance == 0x868, "Prüfbytes unten anpassen");
    // Seit Patch 1.0.2 lädt die Funktion die Instanz nach rax (mov rax,[rcx+ItemInstance]) und kehrt auch ohne deren ItemData (+0xE0)
    // oder ohne dessen Feld +0xE8 sofort zurück. Der Hook hängt am Anfang und liest dieselben Felder des ShopPanelItem.
    // Prolog, dann mov rax,[rcx+ItemInstance]: belegt zugleich den Offset der Instanz.
    return Code::Expect(At(TryBuyItem), {0x40, 0x57, 0x48, 0x83, 0xEC, 0x40, 0x48, 0x8B, 0x81, 0x68, 0x08, 0x00, 0x00, 0x48, 0x8B, 0xF9},
                        "ShopPanelItem::TryBuyItem");
}
bool ApplyTryBuy(Code::Writer&)
{
    return Core::Hooks::Install(reinterpret_cast<void*>(At(TryBuyItem)), reinterpret_cast<void*>(&TryBuyHook),
                                reinterpret_cast<void**>(&OriginalTryBuy));
}
bool CheckFinalizeCopy()
{
    static_assert(CopyShopPrice == 0x398, "Prüfbytes unten anpassen");
    // Prolog, dann mov rdx,[rcx+0x388] (ItemToCopy, reflektiert); ab +0xBB mov edx,[rdi+CopyShopPrice] und neg edx vor AddAmount:
    // belegt den nicht reflektierten Preis.
    return Code::Expect(At(FinalizeCopyItem), {0x48, 0x89, 0x74, 0x24, 0x18, 0x57, 0x48, 0x83, 0xEC, 0x30, 0x48, 0x8B, 0x91, 0x88, 0x03, 0x00, 0x00},
                        "CopyShopPanel::FinalizeCopyItem") &&
           Code::Expect(At(FinalizeCopyItem, 0xBB), {0x8B, 0x97, 0x98, 0x03, 0x00, 0x00, 0x48, 0x8B, 0xC8, 0xF7, 0xDA},
                        "CopyShopPanel::FinalizeCopyItem Preis");
}
bool ApplyFinalizeCopy(Code::Writer&)
{
    return Core::Hooks::Install(reinterpret_cast<void*>(At(FinalizeCopyItem)), reinterpret_cast<void*>(&FinalizeCopyHook),
                                reinterpret_cast<void**>(&OriginalFinalizeCopy));
}
// Je Patch die benutzten Adressen der Signaturtabelle, erzeugt von tools/patch_signatures.py sites.
constexpr uintptr_t SetRewardsSites[] = {MemoryFree, SetRewardItems};
constexpr uintptr_t GenerateChoicesSites[] = {MemoryFree, GenerateChoices};
constexpr uintptr_t UpgradeSites[] = {UpgradeItems};
constexpr uintptr_t SoldSites[] = {HandleItemSold};
constexpr uintptr_t TryBuySites[] = {TryBuyItem};
constexpr uintptr_t FinalizeCopySites[] = {FinalizeCopyItem};
constexpr uintptr_t ConfirmSites[] = {MemoryFree, CreateItemInstance, PanelConfirm};
constexpr uintptr_t SetupInventorySites[] = {PanelSetupInventory, BuildBagWrapper, CopyBagWrapper, BagArrayResizeGrow, BagsBroadcast, MemoryFree};
constexpr uintptr_t ForceUpdateSites[] = {PanelForceUpdate};
constexpr uintptr_t PanelInitSites[] = {PanelInit};
constexpr uintptr_t PanelShowRewardsSites[] = {MemoryFree, PanelShowRewards};
const Patch List[] = {
    {"Airdrop-Auswahl: Choices des Hosts mitlesen", CheckSetRewards, ApplySetRewards, SetRewardsSites},
    {"Airdrop-Auswahl: eigene Choices je Client würfeln", CheckGenerateChoices, ApplyGenerateChoices, GenerateChoicesSites},
    {"Aufwerten beim Client nur in lokaler Bearbeitung, Host übernimmt", CheckUpgrade, ApplyUpgrade, UpgradeSites},
    {"Verkaufen beim Client nur in lokaler Bearbeitung, Host bucht", CheckSold, ApplySold, SoldSites},
    {"Kaufen beim Händler nur in lokaler Bearbeitung, Host legt an und bucht", CheckTryBuy, ApplyTryBuy, TryBuySites},
    {"Kopieren im Kopierladen nur in lokaler Bearbeitung, Host kopiert und bucht", CheckFinalizeCopy, ApplyFinalizeCopy, FinalizeCopySites},
    {"Airdrop-Auswahl: Bestätigen bis zur Wahl des Partners halten", CheckConfirm, ApplyConfirm, ConfirmSites},
    {"Airdrop-Auswahl: Rucksack-Anzeige aus replizierten Feldern aufbauen", CheckSetupInventory, ApplySetupInventory, SetupInventorySites},
    {"Inventar-Panel: Aktualisieren ohne Inventar auslassen", CheckForceUpdate, ApplyForceUpdate, ForceUpdateSites},
    {"Inventar-Panel: Init beim Client erst mit Inventar", CheckPanelInit, ApplyPanelInit, PanelInitSites},
    {"Inventar-Panel: Auswahl erst mit Inventar öffnen", CheckPanelShowRewards, ApplyPanelShowRewards, PanelShowRewardsSites},
};
}

std::span<const Patch> RewardPatches()
{
    return List;
}

// rundenende-1-0-2: Rewards::Tick benutzt TryBuyItem nicht (nur Check, Apply und TryBuyHook). Auf 26669225 fehlte diese Adresse zeitweise;
// ohne Tick hielt ConfirmHook das Bestätigen des Hosts zurück, und niemand holte es nach: Doppelklick bei jeder Airdrop-Auswahl,
// am Rundenende blieb das Lager des Hosts offen (Live-Test 16.11.2026).
// Die Auswahlmethode wird im Tick nur benutzt, wenn ihr Hook zuvor einen Aufruf zurückgehalten hat.
std::span<const uintptr_t> RewardTickOptionalSites()
{
    static constexpr uintptr_t Sites[] = {TryBuyItem, PanelShowRewards};
    return Sites;
}

// Aus RewardChest.OpenAirdropChoices beim Host: Öffnet die Figur des Remote-Spielers die Kiste, bekommt die Figur des
// Hosts die native Auswahl, der Client seine über den Kontrollkanal.
// Host: Inventar-RPCs eines Clients mit einer Instanz, die es beim Host nicht gibt, kommen mit Null an. Die nativen
// Implementierungen lesen sie ungeprüft (Absturz in AddToBackpack). Solche Aufrufe verwirft die Mod.
bool NullItemRpc(uintptr_t Function, void* Params)
{
    static uintptr_t Cache[6]{};
    static const char* const Names[6]{"AddToBackpack",       "AddToInventory",           "RemoveFromInventory",
                                      "OccupyBackpackSlots", "ForceEquipItemInBackpack", "ApplyAddToBackpackEffect"};
    for (size_t i = 0; i < 6; ++i)
        if (Function && Function == Function_(Cache[i], Names[i]))
        {
            if (Params && !Memory::Read<uintptr_t>(reinterpret_cast<uintptr_t>(Params)).value_or(1))
            {
                Core::Log::Warn("Airdrop-Auswahl: {} ohne Item vom Client verworfen", Names[i]);
                return true;
            }
            return false;
        }
    return false;
}

// lager-handel-client, Host: RepairItem am Inventar des Clients kommt nur noch aus dem Edit (HostApplyingEdit). Ein direkter
// Aufruf vom Client reparierte ohne Schrott, denn der Client hatte nur lokal abgezogen; er wird verworfen. Das eigene Inventar
// des Hosts bleibt unberührt.
bool HostApplyingEdit = false;
bool ClientTradeRpc(uintptr_t Object, uintptr_t Function)
{
    static uintptr_t Repair = 0;
    if (!Function || Function != Function_(Repair, "RepairItem") || HostApplyingEdit)
        return false;
    const auto Remotes = ::Game::RemoteControllers();
    if (std::none_of(Remotes.begin(), Remotes.end(), [Object](uintptr_t Remote) { return Object == InventoryOfController(Remote); }))
        return false;
    Core::Log::Warn("Reparatur: RepairItem direkt vom Client verworfen, Reparaturen kommen im Edit");
    return true;
}

// opt-station-zug, Client: Mission ohne MetaBase. Die Station (Händler-Event) ist eine Missionskarte mit DDMissionGameState.
bool InMissionWorld()
{
    const uintptr_t World = CurrentWorld();
    const uintptr_t State = World ? Pointer(World + Offsets::UWorld::GameState) : 0;
    if (!Alive(State) || !Objects::IsA(State, "DDMissionGameState"))
        return false;
    // Name der Welt wie in der Logzeile "Welt: …": MetaBase, DDDynamic_Map, MainMenu.
    return Memory::NameOf(World).find("MetaBase") == std::string::npos;
}

// opt-station-zug, Client: Ein Inventar-RPC außerhalb jeder Bearbeitung. Trifft er das eigene Inventar, beginnt er im Lager oder an
// einer Station eine lokale Bearbeitung; RouteClientRpc führt ihn danach lokal aus. Das eigene Inventar und die Panels zu suchen
// läuft über das Objekt-Array: Das Inventar wird gemerkt, ein gescheiterter Versuch an einer Station erst nach 250 ms wiederholt.
void BeginMoveEdit(uintptr_t Object, uintptr_t Function)
{
    static Objects::Ref OwnInventory;
    static uintptr_t OwnController = 0;
    static ULONGLONG NextStationTry = 0;
    static std::vector<uintptr_t> Reported;
    const ClientMove Move = ClientMoveBegins(!Game::InventoryEdit::ClientIdle(), ClientPending.has_value(), !Shown.Items.empty(), End.Id, End.Done,
                                             End.HeldPanel != 0, End.Id || InMissionWorld());
    if (Move == ClientMove::Native)
        return;
    const uintptr_t Controller = LocalController();
    if (!Controller)
        return;
    if (Controller != OwnController || !Objects::IsLive(OwnInventory))
    {
        OwnController = Controller;
        OwnInventory = Objects::RefTo(InventoryOfController(Controller));
    }
    if (Objects::IsLive(OwnInventory) && Pointer(OwnInventory.Object + InventoryPlayerState) != Pointer(Controller + ControllerPlayerState))
        OwnInventory = Objects::RefTo(InventoryOfController(Controller));
    const uintptr_t Own = Objects::IsLive(OwnInventory) ? OwnInventory.Object : 0;
    if (!Own || !Game::InventoryEdit::ChangesInventory(Object, Function, Own))
        return;
    const ULONGLONG Now = GetTickCount64();
    if (Move == ClientMove::BeginLager)
        BeginPanelEdit(Own, "Zug im Rucksack");
    else if (Now >= NextStationTry)
    {
        BeginPanelEdit(Own, "Zug im Rucksack", false, true);
        if (!Game::InventoryEdit::ClientEditing())
            NextStationTry = Now + 250;
    }
    if (Game::InventoryEdit::ClientEditing() || std::find(Reported.begin(), Reported.end(), Function) != Reported.end())
        return;
    if (Reported.size() < 64)
        Reported.push_back(Function);
    Core::Log::Warn("Inventar lokal: {} des Clients außerhalb einer Bearbeitung geht nativ an den Host ({})", Memory::NameOf(Function),
                    Move == ClientMove::BeginLager ? "Lager" : "Mission ohne offenes Inventar-Panel oder Stand des letzten Edits noch nicht repliziert");
}

bool FilterRewardEvent(uintptr_t Object, uintptr_t Function, void* Params)
{
    if (CurrentRole() == NetRole::Host)
        return RemoteReady.load(std::memory_order_relaxed) && (NullItemRpc(Function, Params) || ClientTradeRpc(Object, Function));
    NotePanelState(Object, Function, Params);
    // lager-handel-client: ItemRepresentation.ConfirmRepair zieht den Preis lokal ab und schickt dann RepairItem. Im Lager beginnt
    // die erste Reparatur eine lokale Bearbeitung, RouteClientRpc führt sie dann lokal aus und der Edit meldet sie.
    static uintptr_t Repair = 0;
    if (Function && Function == Function_(Repair, "RepairItem") && !Game::InventoryEdit::ClientEditing())
        BeginPanelEdit(Object, "Reparatur", false, false, true);
    // opt-rucksack-ueberlappung: Auch der erste Zug im Lager (Ablegen, Verschieben, Herausnehmen) beginnt die lokale Bearbeitung.
    // Als native RPCs kamen beim Host nur Feldbelegung und IsInBackpack an, Pivot und Drehung blieben (0, 0) und 0, und der Client
    // bekam im Lager nichts zurück: Sein eigener Stand zeigte die Items weiter im Lager.
    // Erst die Funktion einordnen: Das eigene Inventar zu suchen läuft über das ganze Objekt-Array.
    // opt-station-zug: Dasselbe ohne Rundenende, an einer Station mit offenem Inventar-Panel (ClientMoveBegins). Was danach noch
    // nativ zum Host geht (kein offenes Panel, Stand des letzten Edits noch nicht repliziert), steht je Funktion einmal im Log.
    // Nur bei ruhender Sitzung: Während des Zurückrollens laufen verschachtelte Inventar-RPCs hier durch, sie dürfen nichts beginnen.
    if (Game::InventoryEdit::ClientIdle() && !ClientPending && Shown.Items.empty() && Game::InventoryEdit::MayChangeInventory(Function))
        BeginMoveEdit(Object, Function);
    if (Function && Function == Repair && !Game::InventoryEdit::ClientEditingInventory(Object))
    {
        // Außerhalb einer Bearbeitung reparierte der Host ohne Schrott. Der Client behält das Item kaputt.
        Core::Log::Warn("Reparatur beim Client außerhalb einer Bearbeitung verworfen");
        return true;
    }
    return Game::InventoryEdit::RouteClientRpc(Object, Function, Params);
}

void TraceInventoryEvent(uintptr_t Object, uintptr_t Function, void* Params)
{
    static const bool Enabled = []
    {
        char Value[4]{};
        return GetEnvironmentVariableA("DDCOOP_TRACE_INVENTORY", Value, sizeof(Value)) == 1 && Value[0] == '1';
    }();
    if (!Enabled || !Function)
        return;
    // Je Funktion einmal entscheiden: Besitzerklasse der UFunction gehört zum Inventar.
    static std::unordered_map<uintptr_t, std::string> Names;
    auto It = Names.find(Function);
    if (It == Names.end())
    {
        const std::string Owner = Memory::NameOf(Pointer(Function + Offsets::UObject::Outer));
        const std::string Name = Memory::NameOf(Function);
        // waffe-client-auswahl: Effekte der Items und Ausrüsten der Waffen gehören dazu.
        const bool Wanted = Owner == "InventoryComponent" || Owner == "InventoryItemInstance" || Owner == "BackpackSlot" ||
                            Owner == "InventoryPanel" || Owner == "RewardQueueComponent" || Owner == "CoopInventoryCoordinatorComponent" ||
                            Owner == "CharacterEffectManager" || (Owner == "DDCharacter" && Name.find("EquippedWeapon") != std::string::npos) ||
                            Owner.starts_with("WP_Inventory") || Owner.starts_with("WP_Backpack") || Owner.starts_with("WP_Item") ||
                            // opt-werkbank-station, opt-haendler-client: Händler, Rezepte, Öffnen und Schließen der Panels, Währung.
                            Owner == "ShopPanel" || Owner == "ShopPanelItem" || Owner == "AbstractPanel" || Owner == "TransactionPanel" ||
                            Owner == "RecipePanel" || Owner == "RecipeButton" || Owner == "PanelAnimationContainer" || Owner == "AbstractCurrency" ||
                            Owner == "TimescaleManager" || Owner == "CostDisplay" || Owner.starts_with("WI_Merchant") ||
                            Owner.starts_with("WP_Recipe") || Owner.starts_with("BP_MetaBase_POI") || Owner == "MetaBasePoi" ||
                            // client-items-wirkung: Vergabe, Einrichtung und Aktivierung der Item-Fähigkeiten.
                            Owner == "DDGameplayAbility" || Owner == "DDGameplayAbilityWithState" ||
                            (Owner.starts_with("GA_") && !Name.starts_with("ExecuteUbergraph"));
        // Animation und Abfragen je Bild nicht, sie verdrängen die eigentlichen Vorgänge.
        const bool Noise = Name.starts_with("ApplyEasing") || Name.starts_with("OnYoyo") || Name.starts_with("OnLoop") ||
                           Name == "GetAnimationContainer" || Name.ends_with("Tick") || Name.starts_with("Get") || Name.starts_with("Is") ||
                           Name.starts_with("Can") || Name.starts_with("Has");
        It = Names.emplace(Function, Wanted && !Noise ? Owner + "." + Name : std::string{}).first;
    }
    if (It->second.empty())
        return;
    static unsigned Lines = 0;
    if (++Lines > 20000)
        return;
    const uint32_t Flags = Memory::Read<uint32_t>(Function + FunctionFlags).value_or(0);
    const uintptr_t First = Params ? Memory::Read<uintptr_t>(reinterpret_cast<uintptr_t>(Params)).value_or(0) : 0;
    const std::string FirstName = First > 0x10000 && Memory::Read<uint32_t>(First + Offsets::UObject::Flags) ? Memory::NameOf(First) : std::string{};
    // Zusatz: Style von RemoveFromBackpack (+0x8), Item und AllowRetainEffect aus FItemEffectContext (+0x8, +0x30).
    std::string Extra;
    const uintptr_t At = reinterpret_cast<uintptr_t>(Params);
    if (Params && It->second == "InventoryComponent.RemoveFromBackpack")
        Extra = ", Style " + std::to_string(Memory::Read<uint8_t>(At + 8).value_or(0xFF));
    else if (Params && It->second.starts_with("CharacterEffectManager."))
    {
        const uintptr_t Item = Memory::Read<uintptr_t>(At + 8).value_or(0);
        Extra = ", Item " + (Item ? Memory::NameOf(Pointer(Item + 0xE0)) : std::string("-"));
        if (It->second == "CharacterEffectManager.RemoveItemFromBackpack")
            Extra += ", AllowRetain " + std::to_string(Memory::Read<uint8_t>(At + 0x30).value_or(0xFF));
    }
    Core::Log::Info("InvTrace {} {}{} an {:#x} ({}), erster Parameter {:#x} {}{}", CurrentRole() == NetRole::Client ? "C" : "H", It->second,
                    Flags & FuncNet ? " [Net]" : "", Object, Memory::NameOf(Object), First, FirstName, Extra);
}

uintptr_t RewardCharacter(uintptr_t Character)
{
    if (CurrentRole() != NetRole::Host || !RemoteReady.load() || !Character)
        return Character;
    const uintptr_t HostController = LocalController();
    const uintptr_t HostPawn = HostController ? Pointer(HostController + ControllerPawn) : 0;
    const auto Remotes = ::Game::RemoteControllers();
    if (!HostPawn || Character == HostPawn ||
        std::none_of(Remotes.begin(), Remotes.end(), [Character](uintptr_t Remote) { return Pointer(Remote + ControllerPawn) == Character; }))
        return Character;
    Core::Log::Info("Airdrop-Auswahl: Kiste vom Remote-Spieler geöffnet, Auswahl über die Figur des Hosts");
    return HostPawn;
}

namespace
{
// lager-handel-client: Schrottkonto der Mission (ADDMissionGameState.ScrapWallet, dasselbe holt der native Getter am
// Inventar), 0 außerhalb einer Mission.
uintptr_t ScrapWallet()
{
    const uintptr_t World = CurrentWorld();
    const uintptr_t State = World ? Pointer(World + Offsets::UWorld::GameState) : 0;
    if (!Alive(State) || !Objects::IsA(State, "DDMissionGameState"))
        return 0;
    const uintptr_t Wallet = Pointer(State + GameStateScrapWallet);
    return Alive(Wallet) && Objects::IsA(Wallet, "ScrapWalletComponent") ? Wallet : 0;
}

std::optional<int32_t> ScrapAmount(uintptr_t Wallet)
{
    return Wallet ? Memory::Read<int32_t>(Wallet + CurrencyAmount) : std::nullopt;
}

// Natives AbstractCurrency.AddAmount: begrenzt auf 0 bis INT32_MAX und löst OnCurrencyChanged aus (Anzeige), sonst nichts.
void AddScrap(uintptr_t Wallet, int32_t Delta)
{
    static uintptr_t Fn = 0;
    if (!Delta || !Alive(Wallet) || !Function(Fn, "AddAmount", "AbstractCurrency"))
        return;
    int32_t Params = Delta;
    Objects::ProcessEvent(Wallet, Fn, &Params);
}

// Native Preise, beim Host mit seiner Seltenheit des Items. -1, wenn die Funktion fehlt.
int32_t SellPrice(uintptr_t Item)
{
    static uintptr_t Fn = 0;
    if (!Alive(Item) || !Function(Fn, "GetDynamicSellPrice", "InventoryItemInstance"))
        return -1;
    int32_t Params = -1;
    Objects::ProcessEvent(Item, Fn, &Params);
    return Params;
}

int32_t RepairPrice(uintptr_t Item)
{
    static uintptr_t Fn = 0;
    if (!Alive(Item) || !Function(Fn, "GetDynamicRepairPrice", "InventoryItemInstance"))
        return -1;
    struct
    {
        uintptr_t World;
        int32_t ReturnValue;
        uint8_t Pad[4];
    } Params{CurrentWorld(), -1, {}};
    static_assert(sizeof(Params) == 0x10);
    Objects::ProcessEvent(Item, Fn, &Params);
    return Params.ReturnValue;
}

// opt-haendler-client: Verkaufspreis eines Items dieser Art beim Host (UInventoryItemData.GetBaseSellPrice), -1 ohne Funktion.
// Daraus die Untergrenze für den Kaufpreis, den der Client meldet (PurchaseFloor in InventoryEditPlan.h).
int32_t BaseSellPrice(uintptr_t Data, uintptr_t Rarity)
{
    static uintptr_t Fn = 0;
    if (!Alive(Data) || !Function(Fn, "GetBaseSellPrice", "InventoryItemData"))
        return -1;
    struct
    {
        uintptr_t Rarity;
        int32_t ReturnValue;
        uint8_t Pad[4];
    } Params{Rarity, -1, {}};
    static_assert(sizeof(Params) == 0x10);
    Objects::ProcessEvent(Data, Fn, &Params);
    return Params.ReturnValue;
}

bool IsBroken(uintptr_t Item)
{
    return Memory::Read<uint8_t>(Item + ItemBroken).value_or(0) != 0;
}

// Ein Verkauf oder eine Reparatur aus einem Edit, mit dem Preis beim Prüfen (vor dem Entfernen).
struct Trade
{
    uintptr_t Item = 0;
    int32_t Price = 0;
    bool Consumed = false; // Eingabe einer Aufwertung desselben Edits, vor ihr repariert
    bool Done = false;     // Consumed: RepairItem lief vor der Aufwertung
};
}
}

namespace Game::Rewards
{
using namespace Game::Patches;

void SetRemotePeers(std::span<const uint64_t> Peers)
{
    const bool Ready = !Peers.empty();
    if (RemoteReady.exchange(Ready) != Ready)
        Core::Log::Info("Airdrop-Auswahl: Client mit Mod {}", Ready ? "verbunden, Airdrop-Auswahl für alle" : "fehlt, Auswahl nur beim Host");
    if (Peers.size() != RemotePeers.size() && Ready)
        Core::Log::Info("Airdrop-Auswahl: {} Client(s) mit Mod verbunden", Peers.size());
    for (const uint64_t Peer : Peers)
        if (!JoinedInSession.contains(Peer))
        {
            const uint64_t Session = ::Game::SessionAtConnect(Host.Active, Host.Session);
            JoinedInSession[Peer] = Session;
            if (Session)
                Core::Log::Info("Airdrop-Auswahl: Client verbindet während Sitzung {}, Host wartet nicht auf seine Wahl", Session);
        }
    RemotePeers.assign(Peers.begin(), Peers.end());
    const auto Gone = [](const auto& Entry) { return std::find(RemotePeers.begin(), RemotePeers.end(), Entry.first) == RemotePeers.end(); };
    if (std::any_of(End.Clients.begin(), End.Clients.end(), [&](const auto& Entry) { return Gone(Entry) && Entry.second.In; }))
        Core::Log::Info("Lager: getrennter Client gilt nicht mehr als im Lager");
    std::erase_if(Host.Clients, Gone);
    std::erase_if(End.Clients, Gone);
    std::erase_if(JoinedInSession, Gone);
}

std::optional<Offer> ReadOffer(uint64_t Peer)
{
    if (CurrentRole() != NetRole::Host || !Host.Active)
        return std::nullopt;
    if (const auto Held = OfferHeld.find(Peer); Held != OfferHeld.end() && GetTickCount64() < Held->second)
        return std::nullopt;
    Offer Result;
    Result.Session = Host.Session;
    Result.Revision = RevisionFor(Peer);
    Result.Level = Host.Level;
    Result.Choices = ChoicesFor(Peer);
    Result.ClientClaimed = Picked(Peer);
    Result.HostClaimed = false;
    // Ein Wiedereinsteiger hält den Host nicht auf. Sind die anderen Teilnehmer bereit, darf er in der
    // noch offenen Auswahl bestätigen, auch wenn der Host keinen zurückgehaltenen Klick hat.
    const auto Seated = SeatedClients();
    const auto Joined = JoinedInSession.find(Peer);
    const bool JoinedDuringChoice = Joined != JoinedInSession.end() && Joined->second == Host.Session;
    const bool OtherClientsSettled = std::all_of(Seated.begin(), Seated.end(), [&](uint64_t Other) {
        return Other == Peer || Settled(Other, RevisionFor(Other));
    });
    Result.HostWaiting = ::Game::ReleaseAirdropConfirm(Host.HeldPanel != 0, JoinedDuringChoice, OtherClientsSettled);
    const auto It = Host.Clients.find(Peer);
    Result.ClientReady = It != Host.Clients.end() && It->second.Ready && It->second.ReadyRevision == Result.Revision;
    return Result;
}

void SetClientReady(uint64_t Peer, uint64_t Session, uint64_t Expected, bool Ready)
{
    if (CurrentRole() != NetRole::Host || !Host.Active || Session != Host.Session || Picked(Peer))
        return;
    ClientSeat& Seat = Host.Clients[Peer];
    if (Seat.Ready != Ready || Seat.ReadyRevision != Expected)
        Core::Log::Info("Bestätigen: Client {} (Sitzung {}, Host bereit={})", Ready ? "bereit" : "nicht mehr bereit", Session, Host.HeldPanel != 0);
    Seat.Ready = Ready;
    Seat.ReadyRevision = Expected;
}

// Host: Wahl eines Clients in sein Inventar legen (CreateAndAddItem), das Item repliziert. 0, wenn sie nicht passt. Jeder Client
// wählt aus seinen eigenen Choices (ChoicesFor), jede Wahl wird neu angelegt.
uintptr_t ClaimForClient(uint64_t Peer, uintptr_t Inventory, uint64_t SessionId, uint64_t Expected, uint32_t Index)
{
    if (CurrentRole() != NetRole::Host || !Host.Active || SessionId != Host.Session || Picked(Peer) || RevisionFor(Peer) != Expected ||
        Index >= DataFor(Peer).size() || !DataFor(Peer)[Index].first)
        return 0;
    const auto& Data = DataFor(Peer);
    const auto& Choices = ChoicesFor(Peer);
    static uintptr_t Create = 0;
    if (!Inventory || !Function(Create, "CreateAndAddItem", "InventoryComponent"))
        return 0;
    struct
    {
        uintptr_t Data, Rarity;
        bool Broken, FlagAsNew, SystemAdd;
        uint8_t Pad;
        int32_t Position;
        bool AllowP2Reserve;
        uint8_t Pad2[7];
        uintptr_t Result;
    } Add{Data[Index].first, Data[Index].second, Choices[Index].Broken, true, true, 0, -1, false, {}, 0};
    static_assert(sizeof(Add) == 0x28);
    Objects::ProcessEvent(Inventory, Create, &Add);
    Core::Log::Info("Airdrop-Auswahl: Client wählt {} ({}), ins Inventar des Clients gelegt={}", Index, Choices[Index].Name, Add.Result != 0);
    if (Add.Result)
        Host.Clients[Peer].Pick = Index;
    return Add.Result;
}

// opt-haendler-client, Host: gekauftes Item ins Inventar des Clients legen (CreateAndAddItem), es repliziert wie jede Vergabe.
uintptr_t CreateForClient(uintptr_t Inventory, uintptr_t Data, uintptr_t Rarity)
{
    static uintptr_t Create = 0;
    if (!Inventory || !Data || !Function(Create, "CreateAndAddItem", "InventoryComponent"))
        return 0;
    struct
    {
        uintptr_t Data, Rarity;
        bool Broken, FlagAsNew, SystemAdd;
        uint8_t Pad;
        int32_t Position;
        bool AllowP2Reserve;
        uint8_t Pad2[7];
        uintptr_t Result;
    } Add{Data, Rarity, false, true, true, 0, -1, false, {}, 0};
    static_assert(sizeof(Add) == 0x28);
    Objects::ProcessEvent(Inventory, Create, &Add);
    return Add.Result;
}

// opt-kopierladen, Host: Kopie eines Items des Clients wie FinalizeCopyItem: InventoryEffectHelperLibrary.CreateItemInstanceCopy
// (Daten, Seltenheit und Zustand des Originals, als neu markiert), dann AddToInventory ins Inventar des Clients; die Kopie repliziert wie
// jede Vergabe.
uintptr_t CopyForClient(uintptr_t Controller, uintptr_t Inventory, uintptr_t Original)
{
    static uintptr_t Copy = 0, Add = 0, Library = 0;
    if (!Library)
        Library = Objects::FindObject("Default__InventoryEffectHelperLibrary", "");
    if (!Inventory || !Alive(Original) || !Library || !Function(Copy, "CreateItemInstanceCopy", "InventoryEffectHelperLibrary") ||
        !Function(Add, "AddToInventory", "InventoryComponent"))
        return 0;
    struct
    {
        uintptr_t Controller, Item;
        bool FlagAsNew;
        uint8_t Pad[7];
        uintptr_t Result;
    } Made{Controller, Original, true, {}, 0};
    static_assert(sizeof(Made) == 0x20);
    Objects::ProcessEvent(Library, Copy, &Made);
    if (!Made.Result)
        return 0;
    struct
    {
        uintptr_t Item;
        bool SystemAdd;
        uint8_t Pad[3];
        int32_t Position;
        bool AllowP2Reserve;
        uint8_t Pad2[7];
    } Params{Made.Result, false, {}, -1, false, {}};
    static_assert(sizeof(Params) == 0x18);
    Objects::ProcessEvent(Inventory, Add, &Params);
    const std::vector<uintptr_t> Items = Game::InventoryEdit::ItemsOf(Inventory);
    return std::find(Items.begin(), Items.end(), Made.Result) != Items.end() ? Made.Result : 0;
}

// lager-rezepte-client: Rang einer Seltenheit (URarity.RarityValue), mit dem die Werkbank des Spiels Zutat und Vorgabe vergleicht.
// Negativ, wenn die Seltenheit fehlt oder das Feld nicht auflösbar ist; IsIngredient verlangt dann genau die Seltenheit des Rezepts.
float RarityLevelOf(uintptr_t Rarity)
{
    static const Reflection::FieldSpec Spec{"/Script/DDSurvivors", "Rarity", "RarityValue", "FloatProperty", 4};
    const auto Field = Alive(Rarity) ? Reflection::Property(Spec) : std::nullopt;
    return Field ? Memory::Read<float>(Rarity + Field->Offset).value_or(-1.0f) : -1.0f;
}

// werkbank-client, Host: Art eines Items aus seinen Datenobjekten.
Game::InventoryEdit::ItemKind KindOf(uintptr_t Data, uintptr_t Rarity)
{
    using Game::InventoryEdit::NameHash;
    return {Data ? NameHash(Memory::NameOf(Data)) : 0u, Rarity ? NameHash(Memory::NameOf(Rarity)) : 0u, RarityLevelOf(Rarity), false};
}

uint32_t NextRarityOf(uintptr_t Rarity)
{
    const uintptr_t Next = Alive(Rarity) ? Pointer(Rarity + RarityNext) : 0;
    return Next ? Game::InventoryEdit::NameHash(Memory::NameOf(Next)) : 0u;
}

// lager-rezepte-client: Daten, Seltenheit und Zustand einer Instanz fürs Log, etwa „ItemData_Grenade Rarity_2_Rare, heil, Rucksack“.
std::string DescribeItem(uintptr_t Item)
{
    if (!Alive(Item))
        return "Instanz fehlt";
    const uintptr_t Data = Pointer(Item + ItemData), Rarity = Pointer(Item + ItemRarity);
    return std::format("{} {}, {}{}", Data ? Memory::NameOf(Data) : std::string("?"), Rarity ? Memory::NameOf(Rarity) : std::string("ohne Seltenheit"),
                       IsBroken(Item) ? "kaputt" : "heil", Memory::Read<uint8_t>(Item + ItemInBackpack).value_or(0) ? ", Rucksack" : "");
}

// Ein Rezept der Werkbank mit seinem Text fürs Log: Ausgabe, Vorgabe und je Zutat Daten und verlangte Seltenheit.
struct NamedRecipe
{
    Game::InventoryEdit::Recipe Rule;
    std::string Text;
};

// Rezepte der Werkbank aus jeder DataTable mit RowStruct RecipeTableRow (FRecipeTableRow: OutputItem +0x18,
// OutputRarityOverride +0x20, RequiredItems +0x28 als TArray von {Item, RequiredRarityOverride}). Nur lesend. RowMap ist
// eine TMap<FName, uint8*> bei +0x30: Elemente (0x18 Byte, Wert bei +8) ab +0x30, Anzahl +0x38, Belegungsbits inline ab
// +0x40 oder über den Zeiger bei +0x50, freie Plätze +0x64.
std::vector<NamedRecipe> RecipesOfWorkbench()
{
    using namespace Game::InventoryEdit;
    constexpr uintptr_t RowStruct = 0x28, Rows = 0x30, RowsCount = 0x38, Flags = 0x40, FlagsHeap = 0x50, FreeCount = 0x64;
    const auto Name = [](uintptr_t Object) { return Object ? Memory::NameOf(Object) : std::string("beliebig"); };
    std::vector<NamedRecipe> Result;
    const int32_t Total = Objects::Count();
    for (int32_t i = 0; i < Total; ++i)
    {
        const uintptr_t Table = Objects::At(i);
        if (!Table || Memory::NameOf(Pointer(Table + Offsets::UObject::Class)) != "DataTable" || !Alive(Table) ||
            Memory::NameOf(Pointer(Table + RowStruct)) != "RecipeTableRow")
            continue;
        const uintptr_t Data = Pointer(Table + Rows);
        const int32_t Count = Memory::Read<int32_t>(Table + RowsCount).value_or(0);
        const bool Holes = Memory::Read<int32_t>(Table + FreeCount).value_or(1) != 0;
        const uintptr_t Bits = Pointer(Table + FlagsHeap) ? Pointer(Table + FlagsHeap) : Table + Flags;
        for (int32_t r = 0; Data && r < Count && r < 1024; ++r)
        {
            if (Holes && !((Memory::Read<uint32_t>(Bits + 4 * (r / 32)).value_or(0) >> (r % 32)) & 1))
                continue;
            const uintptr_t Row = Pointer(Data + 0x18 * r + 8);
            if (!Row)
                continue;
            Recipe Next;
            Next.Output = KindOf(Pointer(Row + 0x18), Pointer(Row + 0x20));
            std::string Text = std::format("Ausgabe {} ({}) aus", Name(Pointer(Row + 0x18)),
                                           Pointer(Row + 0x20) ? Memory::NameOf(Pointer(Row + 0x20)) : std::string("ohne Vorgabe"));
            const uintptr_t Required = Pointer(Row + 0x28);
            const int32_t Needed = Memory::Read<int32_t>(Row + 0x30).value_or(0);
            for (int32_t n = 0; Required && n < Needed && n <= static_cast<int32_t>(MaxUpgradeInputs); ++n)
            {
                Next.Required.push_back(KindOf(Pointer(Required + 0x10 * n), Pointer(Required + 0x10 * n + 8)));
                Text += std::format(" {} ({})", Name(Pointer(Required + 0x10 * n)), Name(Pointer(Required + 0x10 * n + 8)));
            }
            if (Next.Output.Data && !Next.Required.empty() && Next.Required.size() <= MaxUpgradeInputs)
                Result.push_back({std::move(Next), std::move(Text)});
        }
    }
    return Result;
}

// Natives InventoryEffectHelperLibrary.CanItemsBeUpgradedTogether, beim Host für zwei Instanzen im Clientinventar.
bool CanUpgradeTogether(uintptr_t First, uintptr_t Second, uintptr_t Context)
{
    static uintptr_t Library = 0, Fn = 0;
    if (!Library)
        Library = Objects::FindNamed("Default__InventoryEffectHelperLibrary");
    if (!Library || !Function(Fn, "CanItemsBeUpgradedTogether", "InventoryEffectHelperLibrary"))
        return false;
    struct
    {
        uintptr_t First, Second, Context;
        bool Result;
        uint8_t Pad[7];
    } Params{First, Second, Context, false, {}};
    static_assert(sizeof(Params) == 0x20);
    Objects::ProcessEvent(Library, Fn, &Params);
    return Params.Result;
}

// Host: Aufwertungen eines Edits prüfen, bevor sich etwas ändert. Live hält je Source die Instanz beim Host (0, solange sie
// noch nicht existiert: Wahl, frühere Ausgabe), Kinds deren Art. Objects bekommt je Aufwertung Daten und Seltenheit.
// lager-rezepte-client: Texts nennt je Source ohne Instanz Daten und Seltenheit; bei einer Ablehnung steht jede Eingabe mit Daten,
// Seltenheit und Kaputt-Zustand der aufgelösten Instanz im Log, bei einem Rezept auch die verlangten Zutaten.
bool CheckUpgrades(const Game::InventoryEdit::Edit& Value, std::unordered_map<uint16_t, uintptr_t> Live,
                   std::unordered_map<uint16_t, std::pair<Game::InventoryEdit::ItemKind, uint32_t>> Kinds,
                   std::unordered_map<uint16_t, std::string> Texts, uintptr_t Inventory, std::vector<std::pair<uintptr_t, uintptr_t>>& Objects_)
{
    using namespace Game::InventoryEdit;
    std::optional<std::vector<NamedRecipe>> Recipes;
    const auto LogInputs = [&](size_t K)
    {
        const Upgrade& Next = Value.Upgrades[K];
        for (size_t i = 0; i < Next.Inputs.size(); ++i)
        {
            const uint16_t Source = Next.Inputs[i];
            const uintptr_t Item = Live.contains(Source) ? Live[Source] : 0;
            Core::Log::Warn("Inventar lokal:   Aufwertung {} Eingabe {}: Quelle {} = {}", K + 1, i + 1, Source,
                            Item ? DescribeItem(Item) : Texts.contains(Source) ? Texts[Source] : std::string("unbekannt"));
        }
    };
    for (size_t K = 0; K < Value.Upgrades.size(); ++K)
    {
        const Upgrade& Next = Value.Upgrades[K];
        const auto Found = ResolveChoices({Game::Rewards::ChoiceItem{{}, Next.Data, Next.Rarity, false}});
        if (!Found[0].first || (!Next.Rarity.empty() && !Found[0].second))
        {
            Core::Log::Warn("Inventar lokal: Aufwertung {} nennt unbekannte Daten {} {}", K + 1, Next.Data, Next.Rarity);
            return false;
        }
        std::vector<ItemKind> In;
        std::vector<uint32_t> NextOf;
        std::vector<uintptr_t> Instances;
        for (const uint16_t Source : Next.Inputs)
        {
            const auto It = Kinds.find(Source);
            if (It == Kinds.end())
            {
                Core::Log::Warn("Inventar lokal: Eingabe {} der Aufwertung {} unbekannt", Source, K + 1);
                LogInputs(K);
                return false;
            }
            In.push_back(It->second.first);
            NextOf.push_back(It->second.second);
            Instances.push_back(Live.contains(Source) ? Live[Source] : 0);
        }
        const ItemKind Out = KindOf(Found[0].first, Found[0].second);
        bool Merge = IsMerge(In, NextOf, Out);
        if (Merge && Instances[0] && Instances[1] && !CanUpgradeTogether(Instances[0], Instances[1], Inventory))
        {
            Core::Log::Warn("Inventar lokal: Aufwertung {}: die Eingaben lassen sich nativ nicht zusammen aufwerten", K + 1);
            LogInputs(K);
            Merge = false;
        }
        if (!Merge)
        {
            if (!Recipes)
                Recipes = RecipesOfWorkbench();
            std::vector<Recipe> Rules;
            for (const NamedRecipe& Candidate : *Recipes)
                Rules.push_back(Candidate.Rule);
            if (!IsRecipe(Rules, In, Out))
            {
                // lager-rezepte-client: jede Eingabe und die Rezepte zu dieser Ausgabe mit ihren Zutaten, damit die Ursache im Log steht.
                Core::Log::Warn("Inventar lokal: Aufwertung {} zu {} {} mit {} Eingaben passt weder zum Ablegen noch zu einem der {} Rezepte", K + 1,
                                Next.Data, Next.Rarity.empty() ? "ohne Seltenheit" : Next.Rarity, In.size(), Recipes->size());
                LogInputs(K);
                size_t Same = 0;
                for (const NamedRecipe& Candidate : *Recipes)
                    if (Candidate.Rule.Output.Data == Out.Data)
                    {
                        Core::Log::Warn("Inventar lokal:   Rezept zu dieser Ausgabe: {}", Candidate.Text);
                        ++Same;
                    }
                if (!Same)
                    Core::Log::Warn("Inventar lokal:   kein Rezept zu dieser Ausgabe");
                return false;
            }
        }
        Core::Log::Info("Inventar lokal: Aufwertung {} geprüft ({}), {} Eingaben zu {} {}", K + 1, Merge ? "Ablegen" : "Rezept", In.size(), Next.Data,
                        Next.Rarity);
        Kinds[UpgradeSource(K)] = {Out, NextRarityOf(Found[0].second)};
        Texts[UpgradeSource(K)] = std::format("Ausgabe der Aufwertung {}: {} {}", K + 1, Next.Data, Next.Rarity.empty() ? "ohne Seltenheit" : Next.Rarity);
        Objects_.push_back(Found[0]);
    }
    return true;
}

// Host: natives UInventoryComponent.UpgradeItems am Clientinventar. Die Ausgabe repliziert wie jede Vergabe.
uintptr_t UpgradeForClient(uintptr_t Inventory, std::vector<uintptr_t> Inputs, uintptr_t Data, uintptr_t Rarity)
{
    static uintptr_t Fn = 0;
    if (!Function(Fn, "UpgradeItems", "InventoryComponent"))
        return 0;
    struct
    {
        ItemArray Inputs;
        uintptr_t Data, Rarity;
        bool FlagAsNew;
        uint8_t Pad[3];
        int32_t Position;
        uintptr_t Result;
    } Params{{Inputs.data(), static_cast<int32_t>(Inputs.size()), static_cast<int32_t>(Inputs.size())}, Data, Rarity, true, {}, -1, 0};
    static_assert(sizeof(Params) == 0x30);
    Objects::ProcessEvent(Inventory, Fn, &Params);
    return Params.Result;
}

Game::InventoryEdit::Verdict ApplyClientEdit(uint64_t Peer, const Game::InventoryEdit::Edit& Value)
{
    using namespace Game::InventoryEdit;
    if (CurrentRole() != NetRole::Host)
        return Rejected(EditReason::NoInventory);
    if (!WellFormed(Value))
    {
        Core::Log::Warn("Inventar lokal: Edit {} ungültig, abgelehnt", Value.Id);
        return Rejected(EditReason::Malformed);
    }
    const uintptr_t HostController = LocalController();
    const uintptr_t Inventory = InventoryOfController(::Game::PeerController(Peer));
    if (!Inventory)
    {
        Core::Log::Warn("Inventar lokal: Inventar des Clients nicht gefunden, Edit {} abgelehnt", Value.Id);
        return Rejected(EditReason::NoInventory);
    }
    if (Value.Choice && (!Host.Active || Value.Session != Host.Session || Picked(Peer) || RevisionFor(Peer) != Value.Revision ||
                         *Value.Choice >= DataFor(Peer).size()))
    {
        Core::Log::Warn("Inventar lokal: Edit {} mit Wahl {} passt nicht zur Sitzung {}, abgelehnt", Value.Id, *Value.Choice, Host.Session);
        return Rejected(EditReason::Session);
    }
    // Items des Edits den Instanzen des Hosts zuordnen: über Platz, Daten, Seltenheit und Kaputt-Zustand zu Beginn (ResolveSources).
    const std::vector<uintptr_t> Items = ItemsOf(Inventory);
    std::vector<HostItem> Seen;
    for (const uintptr_t Item : Items)
    {
        const uintptr_t Rarity = Pointer(Item + ItemRarity);
        Seen.push_back({DataHashOf(Item), Rarity ? NameHash(Memory::NameOf(Rarity)) : 0u, IsBroken(Item)});
    }
    const std::vector<ResolvedSource> Sources = ResolveSources(Value.Items, Seen);
    std::vector<uintptr_t> Resolved(Value.Items.size());
    size_t ChoiceAt = Value.Items.size();
    for (size_t i = 0; i < Value.Items.size(); ++i)
    {
        const ItemState& Item = Value.Items[i];
        if (Item.Source == ChoiceSource)
        {
            ChoiceAt = i;
            continue;
        }
        if (Sources[i].At == NoItem)
        {
            Core::Log::Warn("Inventar lokal: Item {} des Edits {} nicht im Inventar des Clients, abgelehnt", Item.Source, Value.Id);
            return Rejected(EditReason::ItemMissing);
        }
        Resolved[i] = Items[Sources[i].At];
        // lager-rezepte-client: je Quelle die Instanz, auf die der Host sie auflöst, mit Platz, Daten, Seltenheit und Zustand. Im Live-Test
        // am 01.12.2026 fehlte genau das, um zwei Ablehnungen zu erklären. Eine Zuordnung, die vom Bild des Clients abweicht, ist eine Warnung.
        const char* Note = Sources[i].At == Item.Source ? "" : " (anderer Platz als beim Client)";
        if (Sources[i].Exact)
            Core::Log::Info("Inventar lokal:   Quelle {} -> Platz {}{}: {}", Item.Source, Sources[i].At, Note, DescribeItem(Resolved[i]));
        else
            Core::Log::Warn("Inventar lokal:   Quelle {} -> Platz {}{}: {}; der Client meldet zu Beginn {} und {}, nur die Daten stimmen", Item.Source,
                            Sources[i].At, Note, DescribeItem(Resolved[i]), Item.BaseRarity ? "eine andere Seltenheit oder" : "Seltenheit unbekannt,",
                            Item.BaseBroken ? "kaputt" : "heil");
    }
    const std::vector<SlotInfo> Slots = SlotsOf(Inventory);
    std::vector<Tile> Existing, Others;
    for (const SlotInfo& Slot : Slots)
    {
        Existing.push_back(Slot.At);
        if (Slot.Occupier && std::find(Resolved.begin(), Resolved.end(), Slot.Occupier) == Resolved.end())
            Others.push_back(Slot.At);
    }
    if (!Fits(Value, Existing, Others))
    {
        Core::Log::Warn("Inventar lokal: Edit {} passt nicht in den Rucksack des Clients, abgelehnt", Value.Id);
        return Rejected(EditReason::NoFit);
    }
    // lager-handel-client: Verkäufe und Reparaturen prüfen, bevor sich etwas ändert. Preise rechnet der Host selbst.
    std::vector<Trade> Sells, Repairs;
    std::set<uint16_t> Unrepaired; // beim Host kaputt, vom Client nicht als repariert gemeldet
    std::set<uint16_t> Mended;     // vom Client als repariert gemeldet und beim Host kaputt
    const std::set<uint16_t> Consumed = ConsumedSources(Value);
    for (size_t i = 0; i < Value.Items.size(); ++i)
    {
        const ItemState& Want = Value.Items[i];
        if (i == ChoiceAt)
        {
            if (Want.Present && Value.Choice && *Value.Choice < ChoicesFor(Peer).size() && Want.Broken != ChoicesFor(Peer)[*Value.Choice].Broken)
            {
                Core::Log::Warn("Inventar lokal: Wahl des Edits {} mit anderem Zustand (kaputt {}), abgelehnt", Value.Id, Want.Broken);
                return Rejected(EditReason::ChoiceState);
            }
            continue;
        }
        const bool Broken = IsBroken(Resolved[i]);
        if (Want.Present && Want.Broken && !Broken)
        {
            Core::Log::Warn("Inventar lokal: Item {} des Edits {} soll kaputt werden, abgelehnt", Want.Source, Value.Id);
            return Rejected(EditReason::Breaks);
        }
        // inventar-client-abweichung: Auch eine im selben Edit reparierte und dann aufgewertete Eingabe ist eine Reparatur.
        // lager-rezepte-client: nur, wenn der Client sie meldet (ClaimsRepair). Ist das Item beim Host kaputt und meldet der Client es
        // als von Anfang an heil, bleibt es kaputt und kostet nichts (Unrepaired); vorher reparierte der Host es auf eigene Rechnung.
        const bool Input = Consumed.contains(Want.Source);
        if (ClaimsRepair(Want, Input) && Broken)
        {
            Repairs.push_back({Resolved[i], RepairPrice(Resolved[i]), Input});
            Mended.insert(Want.Source);
            Core::Log::Info("Handel: Reparatur für Quelle {} ({}), Preis {}", Want.Source, DescribeItem(Resolved[i]), Repairs.back().Price);
        }
        else if ((Want.Present || Input) && !Want.Broken && Broken)
        {
            Unrepaired.insert(Want.Source);
            Core::Log::Warn("Handel: Quelle {} ({}) ist beim Host kaputt, der Client meldet sie als von Anfang an heil; sie bleibt kaputt, "
                            "keine Reparatur gebucht",
                            Want.Source, DescribeItem(Resolved[i]));
        }
        else if (ClaimsRepair(Want, Input))
            Core::Log::Info("Handel: Quelle {} ({}) meldet der Client als repariert, beim Host war sie schon heil; nichts gebucht", Want.Source,
                            DescribeItem(Resolved[i]));
        if (IsSold(Want))
        {
            if (IsReward(Resolved[i]))
            {
                Core::Log::Warn("Inventar lokal: Item {} des Edits {} ist eine Belohnung und nicht verkaufbar, abgelehnt", Want.Source, Value.Id);
                return Rejected(EditReason::RewardSold);
            }
            Sells.push_back({Resolved[i], SellPrice(Resolved[i])});
        }
    }
    // opt-haendler-client: Käufe prüfen, bevor sich etwas ändert. Daten und Seltenheit müssen beim Host existieren; den Preis nennt
    // das Panel des Clients, der Host verlangt mindestens die Untergrenze zum eigenen Verkaufspreis und genug Schrott.
    std::vector<std::pair<uintptr_t, uintptr_t>> Wares;
    if (!Value.Purchases.empty())
    {
        std::vector<Game::Rewards::ChoiceItem> Names;
        for (const Purchase& Next : Value.Purchases)
            Names.push_back({{}, Next.Data, Next.Rarity, false});
        Wares = ResolveChoices(Names);
        for (size_t K = 0; K < Value.Purchases.size(); ++K)
        {
            const Purchase& Next = Value.Purchases[K];
            if (!Wares[K].first || (!Next.Rarity.empty() && !Wares[K].second))
            {
                Core::Log::Warn("Inventar lokal: Kauf {} des Edits {} nennt unbekannte Daten {} {}, abgelehnt", K + 1, Value.Id, Next.Data, Next.Rarity);
                return Rejected(EditReason::PurchaseUnknown);
            }
            const int32_t Sell = BaseSellPrice(Wares[K].first, Wares[K].second);
            if (Sell < 0 || Next.Cost < PurchaseFloor(Sell))
            {
                Core::Log::Warn("Inventar lokal: Kauf {} des Edits {} ({} {}) für {} liegt unter der Untergrenze {} (Verkaufspreis {} beim Host), abgelehnt",
                                K + 1, Value.Id, Next.Data, Next.Rarity, Next.Cost, Sell < 0 ? -1 : PurchaseFloor(Sell), Sell);
                return Rejected(EditReason::PurchasePrice);
            }
            Core::Log::Info("Handel: Kauf {} geprüft, {} {} für {} (Verkaufspreis beim Host {}, Untergrenze {})", K + 1, Next.Data, Next.Rarity,
                            Next.Cost, Sell, PurchaseFloor(Sell));
        }
    }
    // opt-kopierladen: Originale der Kopien im Inventar des Clients, über Quelle und Prüfsumme wie die Items des Edits. Den Preis rechnet
    // das Panel des Clients; ohne Panel lässt er sich beim Host nicht nachrechnen, geprüft wird nur der Schrott.
    std::vector<uintptr_t> Originals;
    for (size_t K = 0; K < Value.Copies.size(); ++K)
    {
        const Copy& Next = Value.Copies[K];
        uintptr_t Found = 0;
        for (size_t i = 0; i < Value.Items.size() && !Found; ++i)
            if (i != ChoiceAt && Value.Items[i].Source == Next.Original)
                Found = Resolved[i];
        if (!Found && Next.Original < Items.size() && DataHashOf(Items[Next.Original]) == Next.Output.DataHash)
            Found = Items[Next.Original];
        for (const uintptr_t Candidate : Items)
            if (!Found && DataHashOf(Candidate) == Next.Output.DataHash)
                Found = Candidate;
        if (!Found)
        {
            Core::Log::Warn("Inventar lokal: Original {} der Kopie {} des Edits {} nicht im Inventar des Clients, abgelehnt", Next.Original, K + 1, Value.Id);
            return Rejected(EditReason::CopyOriginal);
        }
        Originals.push_back(Found);
        Core::Log::Info("Handel: Kopie {} geprüft, {} für {}", K + 1, Memory::NameOf(Pointer(Found + ItemData)), Next.Cost);
    }
    // aufwertung-verkauf: Verkaufte Ausgaben, Käufe und Kopien gibt es beim Prüfen noch nicht. Ihr Erlös geht geschätzt in die Prüfung ein
    // (Verkaufspreis der Art beim Host, bei Kopien der des Originals), sonst lehnte der Host ab, wenn der Client mit dem Erlös repariert
    // oder gekauft hat. Gebucht wird später der Preis der angelegten Instanz. Ohne Preis zählt die Schätzung 0.
    const std::vector<uint16_t> SoldNew = SoldCreated(Value);
    std::vector<int32_t> Estimates;
    if (!SoldNew.empty())
    {
        std::vector<Game::Rewards::ChoiceItem> Names;
        for (const Upgrade& Next : Value.Upgrades)
            if (IsSold(Next.Output))
                Names.push_back({{}, Next.Data, Next.Rarity, false});
        const auto SoldKinds = Names.empty() ? std::vector<std::pair<uintptr_t, uintptr_t>>{} : ResolveChoices(Names);
        size_t Upgraded = 0;
        for (const uint16_t Source : SoldNew)
        {
            int32_t Price = -1;
            if (IsPurchaseSource(Source))
                Price = BaseSellPrice(Wares[Source - PurchaseSourceBase].first, Wares[Source - PurchaseSourceBase].second);
            else if (IsCopySource(Source))
                Price = SellPrice(Originals[Source - CopySourceBase]);
            else if (Upgraded < SoldKinds.size())
            {
                Price = BaseSellPrice(SoldKinds[Upgraded].first, SoldKinds[Upgraded].second);
                ++Upgraded;
            }
            Estimates.push_back(std::clamp(Price, 0, MaxPrice));
            Core::Log::Info("Handel: Verkauf des im Edit {} entstandenen Items {:#x} geschätzt für {}", Value.Id, Source, Estimates.back());
        }
    }
    const bool Trades = !Sells.empty() || !Repairs.empty() || !Value.Purchases.empty() || !Value.Copies.empty() || !Estimates.empty();
    const uintptr_t Wallet = Trades ? ScrapWallet() : 0;
    if (Trades)
    {
        const std::optional<int32_t> Have = ScrapAmount(Wallet);
        std::vector<int32_t> SellPrices = Estimates, RepairPrices, BuyPrices;
        for (const Purchase& Next : Value.Purchases)
            BuyPrices.push_back(Next.Cost);
        for (const Copy& Next : Value.Copies)
            BuyPrices.push_back(Next.Cost);
        for (const Trade& Next : Sells)
            SellPrices.push_back(Next.Price);
        for (const Trade& Next : Repairs)
            RepairPrices.push_back(Next.Price);
        const auto After = Have ? TradeBalance(*Have, SellPrices, RepairPrices, BuyPrices) : std::nullopt;
        if (!After)
        {
            Core::Log::Warn("Inventar lokal: Edit {} mit {} Verkäufen, {} Reparaturen und {} Käufen oder Kopien abgelehnt, Schrott {} reicht nicht oder Preis ungültig",
                            Value.Id, Sells.size(), Repairs.size(), BuyPrices.size(), Have ? std::to_string(*Have) : std::string("ohne Konto"));
            return Rejected(EditReason::Scrap);
        }
        Core::Log::Info("Handel: Edit {} geprüft, {} Verkäufe, {} Reparaturen, {} Käufe und Kopien, Schrott {} wird {}", Value.Id, Sells.size(), Repairs.size(),
                        BuyPrices.size(), *Have, *After);
    }
    // werkbank-client: Aufwertungen vollständig prüfen, bevor sich etwas ändert.
    std::unordered_map<uint16_t, uintptr_t> Live;
    std::unordered_map<uint16_t, std::pair<ItemKind, uint32_t>> Kinds;
    for (size_t i = 0; i < Value.Items.size(); ++i)
        if (i != ChoiceAt)
        {
            const uintptr_t Rarity = Pointer(Resolved[i] + ItemRarity);
            Live[Value.Items[i].Source] = Resolved[i];
            ItemKind Kind = KindOf(Pointer(Resolved[i] + ItemData), Rarity);
            // Als Zutat eines Rezepts zählt kaputt nur, wenn der Client das Item nicht in diesem Edit repariert hat.
            Kind.Broken = IsBroken(Resolved[i]) && !Mended.contains(Value.Items[i].Source);
            Kinds[Value.Items[i].Source] = {Kind, NextRarityOf(Rarity)};
        }
    std::unordered_map<uint16_t, std::string> Texts; // Quellen ohne Instanz, fürs Log einer abgelehnten Aufwertung
    const auto NameOrNone = [](uintptr_t Object) { return Object ? Memory::NameOf(Object) : std::string("ohne Seltenheit"); };
    if (Value.Choice)
    {
        const auto& [Data, Rarity] = DataFor(Peer)[*Value.Choice];
        Kinds[ChoiceSource] = {KindOf(Data, Rarity), NextRarityOf(Rarity)};
        Texts[ChoiceSource] = std::format("Belohnung {}: {} {}", *Value.Choice, Memory::NameOf(Data), NameOrNone(Rarity));
    }
    for (size_t K = 0; K < Wares.size(); ++K)
    {
        Kinds[PurchaseSource(K)] = {KindOf(Wares[K].first, Wares[K].second), NextRarityOf(Wares[K].second)};
        Texts[PurchaseSource(K)] = std::format("Kauf {}: {} {}", K + 1, Memory::NameOf(Wares[K].first), NameOrNone(Wares[K].second));
    }
    for (size_t K = 0; K < Originals.size(); ++K)
    {
        const uintptr_t Rarity = Pointer(Originals[K] + ItemRarity);
        Kinds[CopySource(K)] = {KindOf(Pointer(Originals[K] + ItemData), Rarity), NextRarityOf(Rarity)};
        Texts[CopySource(K)] = std::format("Kopie {} von {}", K + 1, DescribeItem(Originals[K]));
    }
    std::vector<std::pair<uintptr_t, uintptr_t>> Outputs;
    // Die native Prüfung sieht reparierte Eingaben nur repariert: Kaputt-Flag für die Prüfung kurz löschen, danach zurück.
    const auto SetBroken = [&](uint8_t Flag)
    {
        for (const Trade& Next : Repairs)
            if (Next.Consumed)
                Memory::WriteBytes(Next.Item + ItemBroken, &Flag, sizeof(Flag));
    };
    SetBroken(0);
    const bool UpgradesOk = Value.Upgrades.empty() || CheckUpgrades(Value, Live, Kinds, Texts, Inventory, Outputs);
    SetBroken(1);
    if (!UpgradesOk)
    {
        Core::Log::Warn("Inventar lokal: Edit {} mit {} Aufwertungen abgelehnt", Value.Id, Value.Upgrades.size());
        return Rejected(EditReason::Upgrade);
    }
    if (ChoiceAt < Value.Items.size())
    {
        Resolved[ChoiceAt] = ClaimForClient(Peer, Inventory, Value.Session, Value.Revision, *Value.Choice);
        if (!Resolved[ChoiceAt])
        {
            Core::Log::Warn("Inventar lokal: Wahl {} des Edits {} nicht angelegt, abgelehnt", *Value.Choice, Value.Id);
            return Rejected(EditReason::ChoiceCreate);
        }
        if (DataHashOf(Resolved[ChoiceAt]) != Value.Items[ChoiceAt].DataHash)
            Core::Log::Warn("Inventar lokal: Wahl {} hat beim Client ein anderes Item", *Value.Choice);
    }
    if (ChoiceAt < Value.Items.size())
        Live[ChoiceSource] = Resolved[ChoiceAt];
    bool Ok = true;
    // opt-haendler-client: gekaufte Items anlegen, vor den Aufwertungen, die sie verbrauchen können.
    std::vector<uintptr_t> Bought;
    for (size_t K = 0; K < Wares.size(); ++K)
    {
        Bought.push_back(CreateForClient(Inventory, Wares[K].first, Wares[K].second));
        Core::Log::Info("Handel: Kauf {} des Edits {} beim Host, {} angelegt={}", K + 1, Value.Id, Value.Purchases[K].Data, Bought.back() != 0);
        if (Bought.back())
            Live[PurchaseSource(K)] = Bought.back();
        else
            Ok = false;
    }
    // opt-kopierladen: Kopien aus den Instanzen des Hosts, vor Reparaturen, Aufwertungen und Verkäufen, die das Original ändern können.
    std::vector<uintptr_t> Copied;
    for (size_t K = 0; K < Originals.size(); ++K)
    {
        Copied.push_back(CopyForClient(::Game::PeerController(Peer), Inventory, Originals[K]));
        Core::Log::Info("Handel: Kopie {} des Edits {} beim Host, {} angelegt={}", K + 1, Value.Id, Memory::NameOf(Pointer(Originals[K] + ItemData)),
                        Copied.back() != 0);
        if (Copied.back())
        {
            Live[CopySource(K)] = Copied.back();
            if (IsBroken(Copied.back()) != Value.Copies[K].Output.Broken)
                Core::Log::Warn("Handel: Kopie {} ist beim Host {}, beim Client {}", K + 1, IsBroken(Copied.back()) ? "kaputt" : "heil",
                                Value.Copies[K].Output.Broken ? "kaputt" : "heil");
        }
        else
            Ok = false;
    }
    // Aufwertungen in ihrer Reihenfolge nativ ausführen. UpgradeItems nimmt die Eingaben selbst aus dem Inventar.
    // Reparierte Eingaben vor den Aufwertungen nativ reparieren; gebucht wird wie jede Reparatur unten.
    HostApplyingEdit = true;
    for (Trade& Next : Repairs)
        if (Next.Consumed && Alive(Next.Item))
        {
            static uintptr_t Repair = 0;
            if (const uintptr_t Fn = Function_(Repair, "RepairItem"))
            {
                uintptr_t Params = Next.Item;
                Objects::ProcessEvent(Inventory, Fn, &Params);
            }
            Next.Done = !IsBroken(Next.Item);
        }
    HostApplyingEdit = false;
    // opt-schuss-animation: Eingaben, die beim Host noch im Rucksack liegen, vor der Aufwertung nativ herausnehmen. Im nativen
    // Panel hat das Ziehen das schon getan; der Client zieht aber nur lokal. UpgradeItems löscht die Instanz, ohne ihre Wirkung zu
    // beenden: Die Waffe blieb in WeaponLookup und an den Händen der Client-Figur, die Ausgabe bekam keine Darstellung.
    {
        std::vector<uintptr_t> Worn;
        std::vector<ItemState> Before, After;
        const std::vector<SlotInfo> Placed = SlotsOf(Inventory);
        for (const auto& Next : Value.Upgrades)
            for (const uint16_t Source : Next.Inputs)
            {
                const uintptr_t Item = Live.contains(Source) ? Live[Source] : 0;
                if (!Alive(Item) || !Memory::Read<uint8_t>(Item + ItemInBackpack).value_or(0) || std::find(Worn.begin(), Worn.end(), Item) != Worn.end())
                    continue;
                Worn.push_back(Item);
                Before.push_back(ReadItem(Item, Placed, Source));
                After.push_back(Before.back());
                After.back().InBackpack = false;
                After.back().Tiles.clear();
            }
        if (!Worn.empty())
        {
            HostApplyingEdit = true;
            const bool Taken = Apply(Inventory, Worn, Before, After, {}, {}, false);
            HostApplyingEdit = false;
            Core::Log::Info("Inventar lokal: {} Eingabe(n) der Aufwertungen des Edits {} vorher aus dem Rucksack genommen, vollständig={}", Worn.size(),
                            Value.Id, Taken);
        }
    }
    std::vector<uintptr_t> Made;
    for (size_t K = 0; K < Value.Upgrades.size() && Ok; ++K)
    {
        std::vector<uintptr_t> Inputs;
        for (const uint16_t Source : Value.Upgrades[K].Inputs)
            Inputs.push_back(Live.contains(Source) ? Live[Source] : 0);
        const bool Present = std::all_of(Inputs.begin(), Inputs.end(), [&](uintptr_t Item) { return Alive(Item) && InInventory(Inventory, Item); });
        const uintptr_t Output = Present ? UpgradeForClient(Inventory, Inputs, Outputs[K].first, Outputs[K].second) : 0;
        // lager-rezepte-client: mit der Seltenheit, die das Spiel der Ausgabe gab; ohne Vorgabe entscheidet es selbst.
        const uintptr_t Rarity = Output ? Pointer(Output + ItemRarity) : 0;
        Core::Log::Info("Inventar lokal: Aufwertung {} des Edits {} beim Host, Ausgabe {} {}", K + 1, Value.Id, Output != 0,
                        Rarity ? Memory::NameOf(Rarity) : std::string("ohne Seltenheit"));
        if (!Output)
        {
            Core::Log::Warn("Inventar lokal: Aufwertung {} nicht ausgeführt, Rest des Edits wird nur teilweise übernommen", K + 1);
            Ok = false;
            break;
        }
        Made.push_back(Output);
        Live[UpgradeSource(K)] = Output;
    }
    std::vector<Tile> Create;
    for (const Tile& At : Value.NewSlots)
        if (std::find(Existing.begin(), Existing.end(), At) == Existing.end())
            Create.push_back(At);
    // Verbrauchte Eingaben fehlen schon, die Ausgaben bekommen ihren Endstand wie jedes andere Item.
    std::vector<uintptr_t> Targets;
    std::vector<ItemState> Goal;
    for (size_t i = 0; i < Resolved.size(); ++i)
        if (!Consumed.contains(Value.Items[i].Source))
        {
            Targets.push_back(Resolved[i]);
            Goal.push_back(Value.Items[i]);
            // lager-rezepte-client: ohne gemeldete Reparatur bleibt ein beim Host kaputtes Item kaputt, sonst reparierte der Plan es doch.
            if (Unrepaired.contains(Value.Items[i].Source))
                Goal.back().Broken = true;
        }
    for (size_t K = 0; K < Made.size(); ++K)
        if (!Consumed.contains(UpgradeSource(K)))
        {
            Targets.push_back(Made[K]);
            Goal.push_back(Value.Upgrades[K].Output);
        }
    for (size_t K = 0; K < Bought.size(); ++K)
        if (Bought[K] && !Consumed.contains(PurchaseSource(K)))
        {
            Targets.push_back(Bought[K]);
            Goal.push_back(Value.Purchases[K].Output);
        }
    for (size_t K = 0; K < Copied.size(); ++K)
        if (Copied[K] && !Consumed.contains(CopySource(K)))
        {
            Targets.push_back(Copied[K]);
            Goal.push_back(Value.Copies[K].Output);
            Goal.back().Broken = IsBroken(Copied[K]); // den Zustand gibt die Kopie des Hosts vor, eine Reparatur gibt es hier nicht
        }
    // aufwertung-verkauf: Verkaufte Ausgaben, Käufe und Kopien stehen mit ihrem Endstand (verkauft) in Goal; Apply entfernt sie mit
    // SoldForScrap. Gutgeschrieben wird unten wie jeder Verkauf, mit dem Preis der Instanz vor dem Entfernen. Fehlt eine Instanz, ist Ok
    // schon falsch (Kauf, Kopie oder Aufwertung misslang) und es gibt nichts gutzuschreiben.
    for (size_t i = 0; i < SoldNew.size(); ++i)
        if (const uintptr_t Item = Live.contains(SoldNew[i]) ? Live[SoldNew[i]] : 0; Alive(Item))
        {
            Sells.push_back({Item, std::max(SellPrice(Item), 0)});
            Core::Log::Info("Handel: im Edit {} entstandenes Item {:#x} ({}) wird verkauft für {}, geschätzt {}", Value.Id, SoldNew[i],
                            Memory::NameOf(Pointer(Item + ItemData)), Sells.back().Price, Estimates[i]);
        }
    const std::vector<SlotInfo> Now = SlotsOf(Inventory);
    std::vector<ItemState> Current;
    for (size_t i = 0; i < Targets.size(); ++i)
        Current.push_back(ReadItem(Targets[i], Now, Goal[i].Source));
    HostApplyingEdit = true; // RepairItem aus dem Plan nicht als direkten Aufruf des Clients verwerfen
    Ok = Apply(Inventory, Targets, Current, Goal, Create, {}, false) && Ok;
    HostApplyingEdit = false;
    // lager-handel-client: Schrott genau einmal und nur für tatsächlich Erledigtes buchen.
    if (Trades)
    {
        const std::vector<uintptr_t> After = ItemsOf(Inventory);
        int64_t Delta = 0;
        unsigned Sold = 0, Repaired = 0, Purchased = 0, Duplicated = 0;
        for (size_t K = 0; K < Bought.size(); ++K)
            if (Bought[K])
            {
                Delta -= Value.Purchases[K].Cost;
                ++Purchased;
            }
        for (size_t K = 0; K < Copied.size(); ++K)
            if (Copied[K])
            {
                Delta -= Value.Copies[K].Cost;
                ++Duplicated;
            }
        for (const Trade& Next : Sells)
            if (std::find(After.begin(), After.end(), Next.Item) == After.end())
            {
                Delta += Next.Price;
                ++Sold;
            }
        for (const Trade& Next : Repairs)
            if (Next.Consumed ? Next.Done : Alive(Next.Item) && !IsBroken(Next.Item))
            {
                Delta -= Next.Price;
                ++Repaired;
            }
        const int32_t Before = ScrapAmount(Wallet).value_or(0);
        AddScrap(Wallet, static_cast<int32_t>(Delta));
        Core::Log::Info("Handel: Edit {} gebucht, {} von {} verkauft, {} von {} repariert, {} von {} gekauft, {} von {} kopiert, Schrott {} zu {}",
                        Value.Id, Sold, Sells.size(), Repaired, Repairs.size(), Purchased, Bought.size(), Duplicated, Copied.size(), Before,
                        ScrapAmount(Wallet).value_or(0));
        Ok = Ok && Sold == Sells.size() && Repaired == Repairs.size() && Purchased == Bought.size() && Duplicated == Copied.size();
    }
    // waffe-client-auswahl: das native Ablegen frischt danach die Wirkungen beider Figuren auf. Ohne das bleibt eine
    // neue Waffe bis zum nächsten Levelaufstieg wirkungslos und eine entfernte wirkt weiter.
    RefreshEffects(Inventory);
    if (const uintptr_t HostInventory = InventoryOfController(HostController); HostInventory && HostInventory != Inventory)
        RefreshEffects(HostInventory);
    Core::Log::Info("Inventar lokal: Edit {} übernommen, {} Items, {} neue Felder, {} Aufwertungen, {} Käufe, {} Kopien, vollständig={}", Value.Id,
                    Targets.size(), Create.size(), Made.size(), Bought.size(), Copied.size(), Ok);
    return Applied(Ok);
}

// Kisten laufen über die RewardQueue der öffnenden Figur. Das Panel bestätigt nur in der Queue des Hosts
// (InventoryPanel.HandleConfirmButton ruft OpenNextReward der eigenen Queue). Die Queue von P2 bliebe nach einer
// vom Client geöffneten Kiste belegt (+0x108 gesetzt, CurrentRewardObject zerstört), und RegisterReward gibt keine
// weitere Kiste mehr frei. OpenNextReward ändert nichts, solange die aktuelle Kiste lebt und nicht fertig ist.
// opt-airdrop-uebertrag: Über einen Kartenwechsel hängt keine Queue, beide Figuren und ihre Queues entstehen neu (gemessen
// 13.11.2026). Jede Änderung des Zustands beider Queues steht einmal im Log (Figur, belegt, aktuelle Kiste), damit ein Live-Test
// zeigt, ob eine Queue innerhalb einer Karte hängen bleibt. Als Absicherung schaltet die Mod auch die Queue des Hosts weiter,
// aber nur, wenn sie belegt ist und ihre aktuelle Kiste nicht mehr lebt; dann kann sie niemand mehr bestätigen.
void AdvanceQueues()
{
    static ULONGLONG Next = 0;
    const ULONGLONG Now = GetTickCount64();
    if (Now < Next)
        return;
    Next = Now + 1000;
    std::vector<uintptr_t> Controllers{LocalController()};
    for (const uintptr_t Remote : ::Game::RemoteControllers())
        Controllers.push_back(Remote);
    struct Seen
    {
        uintptr_t World = 0, Pawn = 0, Queue = 0;
        int Busy = -1, Current = -1;
    };
    static Seen Last[::Game::MaxPlayers];
    static uintptr_t Open = 0;
    const uintptr_t World = CurrentWorld();
    for (size_t i = 0; i < Controllers.size() && i < std::size(Last); ++i)
    {
        const std::string Who = i ? "Remote-Spieler " + std::to_string(i) : std::string("Host");
        const uintptr_t Pawn = Controllers[i] ? Pointer(Controllers[i] + ControllerPawn) : 0;
        const uintptr_t Queue = Alive(Pawn) && Objects::IsA(Pawn, "DDCharacter") ? Pointer(Pawn + CharacterRewardQueue) : 0;
        if (!Alive(Queue) || !Objects::IsA(Queue, "RewardQueueComponent"))
            continue;
        const int Busy = Memory::Read<uint8_t>(Queue + QueueBusy).value_or(0) != 0;
        // CurrentRewardObject, schwacher Zeiger: Platz und Serial im Objekt-Array. 0 = keine, 1 = lebt, 2 = zerstört.
        const int32_t Index = Memory::Read<int32_t>(Queue + QueueCurrent).value_or(-1);
        const uint32_t Serial = Memory::Read<uint32_t>(Queue + QueueCurrent + 4).value_or(0);
        const int Current = Index <= 0 && !Serial ? 0 : Objects::IsLive({Objects::At(Index), Index, Serial}) ? 1 : 2;
        Seen& Was = Last[i];
        if (Was.World != World || Was.Pawn != Pawn || Was.Queue != Queue || Was.Busy != Busy || Was.Current != Current)
        {
            static unsigned Lines = 0;
            if (++Lines <= 400)
                Core::Log::Info("Reward-Queue {}: {}{}belegt {}, aktuelle Kiste {}", Who, Was.World != World ? "neue Welt, " : "",
                                !Was.Pawn ? "" : Was.Pawn != Pawn ? "neue Figur, " : Was.World != World ? "dieselbe Figur, " : "", Busy != 0,
                                Current == 0 ? "keine" : Current == 1 ? "lebt" : "zerstört");
            Was = {World, Pawn, Queue, Busy, Current};
        }
        if (!Busy || (i == 0 && Current != 2) ||!Function(Open, "OpenNextReward", "RewardQueueComponent"))
            continue;
        struct
        {
            bool Opened;
            uint8_t Pad[7];
        } Params{};
        Objects::ProcessEvent(Queue, Open, &Params);
        const bool Freed = !Memory::Read<uint8_t>(Queue + QueueBusy).value_or(1);
        if (Freed || Params.Opened)
            Core::Log::Info("Airdrop-Auswahl: RewardQueue des {} weitergeschaltet, nächste Kiste {}", i ? "Remote-Spielers" : "Hosts",
                            Params.Opened ? "freigegeben" : "keine");
    }
}

void Tick()
{
    TickHeldPanelInits();
    TickHeldPanelRewards();
    if (CurrentRole() == NetRole::Client)
    {
        TickStation();
        // rucksack-platte-client: Felder, die nach dem Panel-Aufbau ankommen (Replikation, Wiedereintritt), bekommen ihre Einträge hier.
        static ULONGLONG NextBagCheck = 0;
        if (const ULONGLONG Now = GetTickCount64(); Now >= NextBagCheck && !Game::InventoryEdit::ClientEditing())
        {
            NextBagCheck = Now + 500;
            FillBagWrappers(InventoryOfController(LocalController()), true);
        }
    }
    else if (Station.Active)
        Station = {};
    // Nach dem Trennen bleibt der Kontrollkanal im Mod-Loopback verbunden, das Angebot des Hosts gilt weiter. Ohne das Ende hier
    // verwirft der Client beim Wiederbeitritt die Server-RPCs der neuen Figur, und ShowForClient hält die Auswahl für schon offen.
    if (!ClientPending && Game::InventoryEdit::ClientOutlivedWorld())
    {
        Game::InventoryEdit::RevertClient("Welt gewechselt");
        Game::Rewards::CloseForClient();
    }
    if (CurrentRole() != NetRole::Host)
        return;
    // Lager am Rundenende: nachholen, sobald jeder Client bereit, nicht mehr im Lager oder nicht mehr verbunden ist.
    if (End.HeldPanel && !RoundEndHeld())
        ReleaseRoundEndConfirm("alle Clients bereit oder nicht mehr im Lager");
    if (!Host.Active)
    {
        AdvanceQueues();
        return;
    }
    if (!Alive(Host.Inventory))
    {
        EndHostSession("Inventar weg");
        return;
    }
    // Zurückgehaltenes Bestätigen nachholen, sobald jeder Client gewählt hat oder nicht mehr verbunden ist.
    // HandleConfirmButton ignoriert den Aufruf während eines Drags (+0x790) oder ohne Koop-Autorität. Dann wäre der
    // Klick verloren und der Host müsste erneut bestätigen. Deshalb nicht im Drag nachholen und, solange die Sitzung
    // offen bleibt, alle 500 ms erneut, höchstens zehnmal.
    const auto SessionOpen = [] { return std::any_of(Host.Items.begin(), Host.Items.end(), [](uintptr_t Item) { return IsReward(Item) && InInventory(Host.Inventory, Item); }); };
    if (Host.HeldPanel && (!MissingPicks() || !RemoteReady.load()))
    {
        const uintptr_t Panel = Host.HeldPanel;
        const ULONGLONG Now = GetTickCount64();
        if (Host.HeldRef.Object != Panel || !HeldPanelUsable(Host.HeldRef, Host.HeldWorld) || Host.ReplayCount >= 10)
        {
            if (Host.ReplayCount >= 10)
                Core::Log::Warn("Airdrop-Auswahl: Bestätigen des Hosts nach 10 Versuchen nicht übernommen, Host muss selbst bestätigen");
            Host.HeldPanel = 0;
        }
        else if (Now >= Host.NextReplay && !Memory::Read<uint8_t>(Panel + PanelIsDragging).value_or(1))
        {
            ++Host.ReplayCount;
            Host.NextReplay = Now + 500;
            Core::Log::Info("Airdrop-Auswahl: Bestätigen des Hosts nachgeholt (Versuch {})", Host.ReplayCount);
            OriginalConfirm(Panel);
            if (!SessionOpen())
                Host.HeldPanel = 0;
        }
    }
    // Ende: keine Choice mehr als Belohnung im Inventar des Hosts, das Panel hat bestätigt.
    if (!SessionOpen())
        EndHostSession("Host hat bestätigt");
}

bool ShowForClient(uint64_t SessionId, uint64_t Expected, int32_t Level, const std::vector<ChoiceItem>& Items)
{
    if (CurrentRole() != NetRole::Client)
        return false;
    if (Shown.Session == SessionId && Shown.Revision == Expected && !Shown.Items.empty())
        return true;
    // opt-werkbank-station: Eine offene Stations-Bearbeitung geht zuerst an den Host, die Auswahl folgt nach seiner Antwort.
    FinishStation("Auswahl des Hosts");
    // opt-haendler-client: auch nicht, solange nach einem übernommenen Edit noch lokale Instanzen im Inventar liegen.
    if (ClientPending || Game::InventoryEdit::ClientSettling())
        return false;
    // airdrop-auswahl-absturz: SetRewardItems öffnet das Panel und liest dessen Inventar ungeprüft. Wartet die Init noch, später.
    if (!HeldInits.empty())
        return false;
    CloseForClient();
    static uintptr_t SetRewards = 0;
    const uintptr_t Inventory = InventoryOfController(LocalController());
    if (!Inventory || Items.empty() || !Function(SetRewards, "SetRewardItems", "InventoryComponent"))
    {
        Core::Log::Warn("Airdrop-Auswahl: Panel beim Client nicht möglich (Inventar {})", Inventory != 0);
        return false;
    }
    const auto Resolved = ResolveChoices(Items);
    std::vector<uintptr_t> Instances;
    for (size_t i = 0; i < Items.size(); ++i)
    {
        const uintptr_t Instance =
            Resolved[i].first ? reinterpret_cast<CreateFn>(At(CreateItemInstance))(Inventory, Resolved[i].first, false, Resolved[i].second) : 0;
        if (!Instance)
        {
            Core::Log::Warn("Airdrop-Auswahl: Choice {} ({}) beim Client nicht anlegbar, Daten={}@{:#x} Seltenheit={}@{:#x}", i, Items[i].Name, Items[i].Data,
                            Resolved[i].first, Items[i].Rarity, Resolved[i].second);
            return false;
        }
        const uint8_t Broken = Items[i].Broken;
        Memory::WriteBytes(Instance + ItemBroken, &Broken, 1);
        Instances.push_back(Instance);
    }
    Game::InventoryEdit::BeginClient(Inventory, Instances, LocalController());
    ItemArray Array{Instances.data(), static_cast<int32_t>(Instances.size()), static_cast<int32_t>(Instances.size())};
    struct
    {
        ItemArray Items;
        int32_t Level;
        uint8_t Pad[4];
    } Params{Array, Level, {}};
    static_assert(sizeof(Params) == 0x18);
    Objects::ProcessEvent(Inventory, SetRewards, &Params);
    Shown = {SessionId, Expected, Inventory, Instances};
    Core::Log::Info("Airdrop-Auswahl: Panel beim Client mit {} Choices geöffnet (Sitzung {})", Instances.size(), SessionId);
    return true;
}

void CloseForClient()
{
    ClearReadyTint();
    if (!Shown.Items.empty())
    {
        std::erase_if(HeldPanelRewards, [](const auto& Entry)
        {
            return std::ranges::equal(Entry.second.Items, Shown.Items, {}, &Objects::Ref::Object);
        });
        Core::Log::Info("Airdrop-Auswahl: Panel beim Client geschlossen, Sitzung {}", Shown.Session);
    }
    // Eine Bearbeitung aus dem Lager (Aufwertung, werkbank-client) gehört nicht zur Auswahl und endet mit dem Lager.
    if (Game::InventoryEdit::ClientEditing() && !LagerEdit && !Station.Active)
        Game::InventoryEdit::RevertClient("Auswahl geschlossen");
    Shown = {};
}

std::optional<ReadyState> ClientReadyState()
{
    if (CurrentRole() != NetRole::Client || Shown.Items.empty() || ClientPending)
        return std::nullopt;
    return ReadyState{Shown.Session, Shown.Revision, Shown.Ready};
}

void FinishClientIfAllReady(bool AllReady)
{
    if (CurrentRole() != NetRole::Client || !AllReady || !Shown.Ready || ClientPending || Shown.Items.empty())
        return;
    const uintptr_t Panel = Shown.Panel;
    if (Shown.PanelRef.Object != Panel || !HeldPanelUsable(Shown.PanelRef, Shown.PanelWorld))
    {
        Core::Log::Warn("Bestätigen: Panel des Clients weg, Bereit zurückgenommen");
        Shown.Ready = false;
        Tinted = {};
        return;
    }
    if (Memory::Read<uint8_t>(Panel + PanelIsDragging).value_or(1))
        return; // nach dem Drag erneut
    Core::Log::Info("Bestätigen: alle bereit, Client bestätigt (Sitzung {})", Shown.Session);
    SetReadyTint(Panel, false);
    ClientConfirm(Panel);
    if (!ClientPending && !Shown.Items.empty())
    {
        Shown.Ready = false; // ohne Wahl bleibt das Panel offen
        Core::Log::Info("Bestätigen: Client ohne Wahl, Bereit zurückgenommen");
    }
}

std::optional<Game::InventoryEdit::Edit> PendingClientEdit()
{
    return ClientPending;
}

void ResolveClientEdit(uint64_t Id, const Game::InventoryEdit::Verdict& Verdict)
{
    if (!ClientPending || ClientPending->Id != Id)
        return;
    ClientPending.reset();
    EndScrapView(Verdict.Accepted);
    const char* Why = Game::InventoryEdit::ReasonText(static_cast<uint8_t>(Verdict.Reason));
    if (Verdict.Accepted)
    {
        if (!Verdict.Complete)
            Core::Log::Warn("Inventar lokal: Host hat Edit {} nur teilweise übernommen ({}); der eigene Stand kann abweichen, bis der Host repliziert", Id,
                            Why);
        Game::InventoryEdit::ForgetClient();
        return;
    }
    Core::Log::Warn("Inventar lokal: Host hat Edit {} abgelehnt: {}", Id, Why);
    Game::InventoryEdit::RevertClient("vom Host abgelehnt");
    // lager-edit-ablehnung: Im Lager hielt das Bestätigen bis zur Antwort. Nach einer Ablehnung blieb der Client vorher bereit
    // (Knopf gelb): Der Host konnte ohne ihn weiterreisen, und weil BeginPanelEdit bei gehaltenem Bestätigen nichts beginnt,
    // liefen weitere Aufwertungen nur nativ beim Client und Verkäufe wurden verworfen (Live-Test 10.11.2026). Jetzt ist der
    // Client wieder nicht bereit, der nächste Zug beginnt eine neue Bearbeitung, und er bestätigt erneut.
    if (CurrentRole() == NetRole::Client && End.Id && End.Done != End.Id && End.HeldPanel)
    {
        SetReadyTint(End.HeldPanel, false);
        End.HeldPanel = 0;
        End.HeldRef = {};
        Core::Log::Info("Lager: Edit abgelehnt, Bereit zurückgenommen; das Lager lässt sich neu bearbeiten und erneut bestätigen");
    }
}

void AbortClientEdit()
{
    if (!ClientPending)
        return;
    ClientPending.reset();
    EndScrapView(false);
    Game::InventoryEdit::RevertClient("Verbindung zum Host weg");
}

void SetRoundEnd(uint64_t Id)
{
    if (Id == End.Id)
        return;
    // opt-werkbank-station: Beginnt ein Rundenende, geht eine offene Stations-Bearbeitung vorher an den Host.
    if (Id)
        FinishStation("Rundenende");
    if (End.HeldPanel)
        SetReadyTint(End.HeldPanel, false); // prüft den gemerkten Knopf selbst
    if (Id)
        Core::Log::Info("Lager: neues Rundenende, Bestätigen wartet auf alle");
    else
        Core::Log::Info("Lager: Rundenende vorbei");
    End = {};
    End.Id = Id;
    if (LagerEdit && LagerEdit != Id)
    {
        LagerEdit = 0;
        if (Game::InventoryEdit::ClientEditing() && !ClientPending)
            Game::InventoryEdit::RevertClient("Lager ohne Bestätigen verlassen");
    }
}

void SetRoundEndClient(uint64_t Peer, uint64_t Id, bool Ready)
{
    if (CurrentRole() != NetRole::Host || std::find(RemotePeers.begin(), RemotePeers.end(), Peer) == RemotePeers.end())
        return;
    RoundEndSeat& Seat = End.Clients[Peer];
    if (!Id && Seat.In)
        Core::Log::Info("Lager: Client meldet sich nicht mehr aus dem Lager");
    else if (Id && (Seat.In != Id || (Ready && Seat.Ready != Id)))
        Core::Log::Info("Lager: Client {} (eigenes Rundenende {})", Ready ? "bereit" : "im Lager", Id == End.Id ? "passt" : "passt nicht");
    Seat.In = Id;
    if (Ready)
        Seat.Ready = Id;
}

RoundEndState HostRoundEnd(uint64_t Peer)
{
    if (CurrentRole() != NetRole::Host || !End.Id)
        return {};
    // Für diesen Client ist der Host erst bereit, wenn auch kein anderer Client im Lager mehr wartet; sonst bestätigte er vor ihnen.
    const auto It = End.Clients.find(Peer);
    return {End.Id, End.Done == End.Id || (End.HeldPanel != 0 && !RoundEndHeld(Peer)), It != End.Clients.end() && It->second.Ready == End.Id};
}

std::optional<RoundEndOwn> ClientRoundEnd()
{
    if (CurrentRole() != NetRole::Client || !End.Id)
        return std::nullopt;
    // Bereit erst, wenn ein Edit aus dem Lager beantwortet ist; sonst reiste der Host vor der Übernahme weiter.
    return RoundEndOwn{End.Id, (End.HeldPanel != 0 || End.Done == End.Id) && !ClientPending};
}

void SetHostRoundEndStatus(std::optional<RoundEndState> Status)
{
    if (CurrentRole() != NetRole::Client)
        return;
    End.HostStatusId = Status ? Status->Id : 0;
    if (End.HeldPanel && !ClientPending && ClientMayReleaseRoundEnd(End.Id, End.HostStatusId, Status && Status->HostReady, Status && Status->ClientReady))
        ReleaseRoundEndConfirm(End.HostStatusId == End.Id ? "alle bereit" : "kein passender Stand vom Host");
}

namespace
{
// Inventar zu einem Controller, gemerkt, solange es lebt und zum PlayerState passt.
uintptr_t CachedInventory(uintptr_t& Cache, uintptr_t Controller)
{
    const uintptr_t State = Controller ? Pointer(Controller + ControllerPlayerState) : 0;
    if (!State)
        return 0;
    // Gleiche Bedingung wie InventoryOf, sonst sucht jeder Aufruf erneut im ganzen Objekt-Array (host-lagspike).
    if (!Alive(Cache) || (Pointer(Cache + InventoryPlayerState) != State && Pointer(Cache + Offsets::UObject::Outer) != State))
        Cache = InventoryOf(State);
    return Cache;
}
}

bool ClientMayOpenChoice()
{
    // Gleich nach dem Trennen steht noch die alte Auswahl in Shown. Ohne Client-Rolle kein Versuch, sonst sperrt der Fehlschlag das
    // Öffnen für 5 s.
    static uintptr_t Cache = 0, Waiting = 0;
    static uint64_t Since = 0;
    if (CurrentRole() == NetRole::Client && !Shown.Items.empty())
        return true;
    const uintptr_t Inventory = CurrentRole() == NetRole::Client ? CachedInventory(Cache, LocalController()) : 0;
    if (!Inventory)
    {
        Waiting = 0; // das nächste Inventar kann auf derselben Adresse liegen
        return false;
    }
    if (Inventory != Waiting)
    {
        Waiting = Inventory;
        Since = GetTickCount64();
    }
    return Game::InventoryEdit::MayOpenChoice(Game::InventoryEdit::SlotsOf(Inventory).size(), GetTickCount64() - Since);
}

std::vector<RarityEntry> ClientRarities(uint64_t Peer)
{
    static std::map<uint64_t, uintptr_t> Cache;
    std::erase_if(Cache, [](const auto& Entry) { return std::find(RemotePeers.begin(), RemotePeers.end(), Entry.first) == RemotePeers.end(); });
    const uintptr_t Controller = CurrentRole() == NetRole::Host ? ::Game::PeerController(Peer) : 0;
    const uintptr_t Inventory = Controller ? CachedInventory(Cache[Peer], Controller) : 0;
    std::vector<RarityEntry> Result;
    const std::vector<uintptr_t> Items = Inventory ? Game::InventoryEdit::ItemsOf(Inventory) : std::vector<uintptr_t>{};
    for (size_t i = 0; i < Items.size() && i < 96; ++i)
    {
        const uintptr_t Rarity = Pointer(Items[i] + ItemRarity);
        Result.push_back({static_cast<uint16_t>(i), Game::InventoryEdit::DataHashOf(Items[i]), Rarity ? Memory::NameOf(Rarity) : std::string{}});
    }
    return Result;
}

void ApplyRarities(const std::vector<RarityEntry>& Entries)
{
    static uintptr_t Cache = 0;
    static std::unordered_map<std::string, uintptr_t> Known;
    if (CurrentRole() != NetRole::Client || Entries.empty() || Game::InventoryEdit::ClientEditing() || ClientPending)
        return;
    const uintptr_t Inventory = CachedInventory(Cache, LocalController());
    const std::vector<uintptr_t> Items = Inventory ? Game::InventoryEdit::ItemsOf(Inventory) : std::vector<uintptr_t>{};
    // Unbekannte Namen in einem Durchlauf über das Objekt-Array auflösen; nur URarity-Objekte.
    std::vector<Game::Rewards::ChoiceItem> Missing;
    for (const RarityEntry& Entry : Entries)
        if (!Entry.Rarity.empty() && (!Known.contains(Entry.Rarity) || !Alive(Known[Entry.Rarity])) &&
            std::none_of(Missing.begin(), Missing.end(), [&](const auto& Item) { return Item.Rarity == Entry.Rarity; }))
            Missing.push_back({{}, {}, Entry.Rarity, false});
    if (!Missing.empty())
    {
        const auto Found = ResolveChoices(Missing);
        for (size_t i = 0; i < Missing.size(); ++i)
            Known[Missing[i].Rarity] = Found[i].second;
    }
    unsigned Set = 0;
    for (const RarityEntry& Entry : Entries)
    {
        if (Entry.Index >= Items.size() || !Alive(Items[Entry.Index]) || Game::InventoryEdit::DataHashOf(Items[Entry.Index]) != Entry.DataHash)
            continue;
        const uintptr_t Want = Entry.Rarity.empty() ? 0 : Known[Entry.Rarity];
        if ((!Want && !Entry.Rarity.empty()) || Pointer(Items[Entry.Index] + ItemRarity) == Want)
            continue;
        Set += Memory::WriteBytes(Items[Entry.Index] + ItemRarity, &Want, sizeof(Want));
    }
    if (Set)
        Core::Log::Info("Seltenheiten: {} Items des Clients vom Host übernommen", Set);
}
}

namespace Game::Rewards
{
std::optional<int32_t> HostScrap()
{
    using namespace Game::Patches;
    if (CurrentRole() != NetRole::Host)
        return std::nullopt;
    return ScrapAmount(ScrapWallet());
}

std::optional<int32_t> LocalScrap()
{
    using namespace Game::Patches;
    return ScrapAmount(ScrapWallet());
}

void ApplyScrap(int32_t Amount)
{
    using namespace Game::Patches;
    if (CurrentRole() != NetRole::Client || Amount < 0)
        return;
    Scrap.Latest = Amount;
    if (ClientPending)
        return;
    const uintptr_t Wallet = ScrapWallet();
    const std::optional<int32_t> Have = ScrapAmount(Wallet);
    if (!Have)
        return;
    if (Game::InventoryEdit::ClientEditing())
    {
        // lager-edit-stabil: Während der Bearbeitung zeigt das Konto Stand des Hosts plus eigene Vorschau (ScrapView). Beginn der Ansicht
        // ist der zuletzt übernommene Stand des Hosts; die Züge seit dem Beginn der Bearbeitung stecken im Unterschied dazu.
        if (!Scrap.Active)
        {
            Scrap.View = {Scrap.LastHost >= 0 ? Scrap.LastHost : Amount, 0};
            Scrap.Active = true;
            Scrap.Blocked = false;
        }
        const int64_t OldHost = Scrap.View.Host, OldMissing = Scrap.View.Missing;
        const int64_t Show = Game::InventoryEdit::Rebase(Scrap.View, *Have, Amount);
        if (Show != *Have)
            AddScrap(Wallet, static_cast<int32_t>(Show - *Have));
        if (Scrap.View.Host != OldHost || Scrap.View.Missing != OldMissing)
            Core::Log::Info("Schrott: Host {} während der Bearbeitung, Anzeige {} (eigene Vorschau {:+}){}", Amount, ScrapAmount(Wallet).value_or(-1),
                            Show - Scrap.View.Missing - Amount,
                            Scrap.View.Missing ? ", es fehlen " + std::to_string(Scrap.View.Missing) : std::string{});
        return;
    }
    Scrap.Active = false;
    Scrap.LastHost = Amount;
    if (*Have == Amount)
        return;
    AddScrap(Wallet, Amount - *Have);
    Core::Log::Info("Schrott: Stand des Hosts übernommen, {} statt {}", ScrapAmount(Wallet).value_or(-1), *Have);
}
}

// wiedereintritt-inventar, Host: Inventar eines Clients über Trennung und Wiederbeitritt behalten (RejoinPolicy.h). Das Bild liest
// der Host aus dem replizierten Inventar des Clients; zurück kommt es mit denselben nativen Funktionen wie ein Edit des Clients
// (CreateAndAddItem, InventoryEdit::Apply, RefreshEffects) und repliziert wie jede Vergabe. Keine Nachricht, kein Stand beim Client.
namespace Game::Rewards
{
namespace
{
using namespace Game::Patches;

Game::Rejoin::Ledger RejoinLedger;
ULONGLONG RejoinNextRead = 0;
std::map<uint64_t, uintptr_t> RejoinCache; // je Konto

uint64_t ObjectIdentity(uintptr_t Object)
{
    // Platz im Objekt-Array und Adresse; die Serial vergibt die Engine erst bei Bedarf, sie würde dasselbe Objekt später anders nennen.
    const Game::Objects::Ref Held = Game::Objects::RefTo(Object);
    if (!Held.Object)
        return 0;
    return ((static_cast<uint64_t>(static_cast<uint32_t>(Held.Index)) << 32) ^ Held.Object) | 1;
}

// UActorComponent.OwnerPrivate: der PlayerState, dem das Inventar gehört.
constexpr uintptr_t InventoryOwnerOffset = 0xA8;
std::optional<Game::Rejoin::Snapshot> ReadSnapshot(uintptr_t Inventory)
{
    if (!Alive(Inventory))
        return std::nullopt;
    Game::Rejoin::Snapshot Result;
    const std::vector<Game::InventoryEdit::SlotInfo> Slots = Game::InventoryEdit::SlotsOf(Inventory);
    for (const auto& Slot : Slots)
        Result.Slots.push_back(Slot.At);
    std::sort(Result.Slots.begin(), Result.Slots.end());
    for (const uintptr_t Item : Game::InventoryEdit::ItemsOf(Inventory))
    {
        // Belohnungen einer offenen Auswahl gehören nicht zum Inventar.
        if (!Alive(Item) || Memory::Read<uint8_t>(Item + ItemIsReward).value_or(0))
            continue;
        const uintptr_t Data = Pointer(Item + ItemData), Rarity = Pointer(Item + ItemRarity);
        if (!Data)
            return std::nullopt;
        const Game::InventoryEdit::ItemState State = Game::InventoryEdit::ReadItem(Item, Slots, 0);
        Game::Rejoin::SavedItem Saved;
        Saved.Data = Memory::NameOf(Data);
        Saved.Rarity = Rarity ? Memory::NameOf(Rarity) : std::string{};
        Saved.Broken = State.Broken;
        Saved.InBackpack = State.InBackpack;
        Saved.Trash = State.Trash;
        Saved.Turns = State.Turns;
        Saved.Pivot = State.Pivot;
        Saved.Tiles = State.Tiles;
        Result.Items.push_back(std::move(Saved));
    }
    if (const auto Armor = Game::PlayerArmor::Read(Pointer(Inventory + InventoryOwnerOffset)))
        Result.Armor = Armor->Armor;
    return Result;
}

// CreateAndAddItem wie ClaimForClient, aber mit dem gemerkten Zustand (kaputt) und ohne Neu-Markierung.
uintptr_t CreateSaved(uintptr_t Inventory, uintptr_t Data, uintptr_t Rarity, bool Broken)
{
    static uintptr_t Create = 0;
    if (!Inventory || !Data || !Function(Create, "CreateAndAddItem", "InventoryComponent"))
        return 0;
    struct
    {
        uintptr_t Data, Rarity;
        bool Broken, FlagAsNew, SystemAdd;
        uint8_t Pad;
        int32_t Position;
        bool AllowP2Reserve;
        uint8_t Pad2[7];
        uintptr_t Result;
    } Add{Data, Rarity, Broken, false, true, 0, -1, false, {}, 0};
    static_assert(sizeof(Add) == 0x28);
    Objects::ProcessEvent(Inventory, Create, &Add);
    return Add.Result;
}

// Für das Log: je Item Daten und Seltenheit ohne Präfix, R im Rucksack, K kaputt.
std::string Describe(const Game::Rejoin::Snapshot& Saved)
{
    std::string Text;
    for (const auto& Item : Saved.Items)
    {
        std::string Data = Item.Data.starts_with("ItemData_") ? Item.Data.substr(9) : Item.Data;
        std::string Rarity = Item.Rarity.starts_with("Rarity_") ? Item.Rarity.substr(7) : Item.Rarity;
        Text += (Text.empty() ? "" : ", ") + Data + "/" + Rarity + (Item.InBackpack ? " R" : "") + (Item.Broken ? " K" : "");
    }
    return Text;
}

Game::InventoryEdit::ItemState Gone(Game::InventoryEdit::ItemState State)
{
    State.Present = false;
    State.InBackpack = State.Trash = false;
    State.Tiles.clear();
    State.RemoveContext = 0; // GeneralRemove
    return State;
}

// Ersetzt das Inventar durch das gemerkte Bild. Erst alle gemerkten Items anlegen; gelingt das nicht, kommen die neuen wieder heraus
// und das Startinventar bleibt. Dann ein Plan wie bei einem Edit: alte Items heraus, Felder angleichen, gemerkte Items ablegen.
bool RestoreSnapshot(uintptr_t Inventory, const Game::Rejoin::Snapshot& Saved)
{
    using Game::InventoryEdit::ItemState;
    using Game::InventoryEdit::Tile;
    std::vector<Game::Rewards::ChoiceItem> Names;
    for (const auto& Item : Saved.Items)
        Names.push_back({{}, Item.Data, Item.Rarity, false});
    const auto Resolved = ResolveChoices(Names);
    for (size_t i = 0; i < Saved.Items.size(); ++i)
        if (!Resolved[i].first || (!Saved.Items[i].Rarity.empty() && !Resolved[i].second))
        {
            Core::Log::Warn("Wiedereintritt: gemerktes Item {} {} beim Host unbekannt, Startinventar bleibt", Saved.Items[i].Data, Saved.Items[i].Rarity);
            return false;
        }
    const std::vector<uintptr_t> Old = Game::InventoryEdit::ItemsOf(Inventory);
    std::vector<uintptr_t> Created;
    for (size_t i = 0; i < Saved.Items.size(); ++i)
    {
        const uintptr_t Item = CreateSaved(Inventory, Resolved[i].first, Resolved[i].second, Saved.Items[i].Broken);
        if (!Item)
            break;
        Created.push_back(Item);
    }
    const std::vector<Game::InventoryEdit::SlotInfo> Slots = Game::InventoryEdit::SlotsOf(Inventory);
    std::vector<uintptr_t> Items;
    std::vector<ItemState> Current, Target;
    auto Add = [&](uintptr_t Item)
    {
        Items.push_back(Item);
        Current.push_back(Game::InventoryEdit::ReadItem(Item, Slots, static_cast<uint16_t>(Items.size() - 1)));
        Current.back().Present = true;
    };
    if (Created.size() != Saved.Items.size())
    {
        Core::Log::Warn("Wiedereintritt: nur {} von {} gemerkten Items angelegt, Startinventar bleibt", Created.size(), Saved.Items.size());
        for (const uintptr_t Item : Created)
        {
            Add(Item);
            Target.push_back(Gone(Current.back()));
        }
        Game::InventoryEdit::Apply(Inventory, Items, Current, Target, {}, {}, false);
        return false;
    }
    for (const uintptr_t Item : Old)
        if (Alive(Item))
        {
            Add(Item);
            Target.push_back(Gone(Current.back()));
        }
    for (size_t i = 0; i < Created.size(); ++i)
    {
        const auto& Want = Saved.Items[i];
        Add(Created[i]);
        ItemState Goal = Current.back();
        Goal.Broken = Want.Broken;
        Goal.Trash = Want.Trash;
        Goal.InBackpack = Want.InBackpack;
        if (Want.InBackpack)
        {
            Goal.Turns = Want.Turns;
            Goal.Pivot = Want.Pivot;
            Goal.Tiles = Want.Tiles;
        }
        else
        {
            // Außerhalb des Rucksacks zählen Pivot und Drehung nicht (opt-desync-pivot), es bleibt der Stand von CreateAndAddItem.
            Goal.Tiles.clear();
            if (Current.back().InBackpack)
                Goal.Turns = 0, Goal.Pivot = Tile{};
        }
        Target.push_back(std::move(Goal));
    }
    std::vector<Tile> Have;
    for (const auto& Slot : Slots)
        Have.push_back(Slot.At);
    const auto [Create, DestroyTiles] = Game::Rejoin::SlotChanges(Have, Saved.Slots);
    std::vector<uintptr_t> Destroy;
    for (const auto& Slot : Slots)
        if (std::find(DestroyTiles.begin(), DestroyTiles.end(), Slot.At) != DestroyTiles.end())
            Destroy.push_back(Slot.Slot);
    const bool Ok = Game::InventoryEdit::Apply(Inventory, Items, Current, Target, Create, Destroy, false);
    Game::InventoryEdit::RefreshEffects(Inventory);
    // Unvollständig heißt: Die gemerkten Items liegen schon im Inventar, nur ein Schritt (etwa ein Feld) fehlt. Ein zweiter Versuch legte
    // sie doppelt an; der erreichte Stand gilt, die Abweichung steht davor im Log.
    if (Ok)
        Core::Log::Info("Wiedereintritt: Inventar des Clients wiederhergestellt, {} Items und {} Felder statt {} und {} ({} Felder neu, {} "
                        "abgebaut): {}",
                        Saved.Items.size(), Saved.Slots.size(), Old.size(), Have.size(), Create.size(), Destroy.size(), Describe(Saved));
    else
        Core::Log::Warn("Wiedereintritt: Inventar des Clients nur teilweise wiederhergestellt, {} Items und {} Felder gemerkt: {}", Saved.Items.size(),
                        Saved.Slots.size(), Describe(Saved));
    return true;
}

// Nur zum Test, DDCOOP_TEST_REJOIN_SEED=2: Anzug aus der Startausrüstung von CD_Astronaut (EquippedItemDatas) in den Rucksack des
// Clients, wie ihn ein echter Run-Start legt. FEquippedItemStartDefinition (0x30): ItemData +0, Rarity +0x18, CenterPosition +0x20, Turns +0x28.
void SeedSuitForTest(uintptr_t Inventory)
{
    constexpr size_t EntrySize = 0x30;
    const auto Equipped = Game::Reflection::Property({"/Script/DDSurvivors", "PlayerCharacterDefinition", "EquippedItemDatas", "ArrayProperty", 16});
    const auto Shape = Game::Reflection::Property({"/Script/DDSurvivors", "InventoryItemData", "ItemShape", "ObjectProperty", 8});
    const auto Tiles = Game::Reflection::Property({"/Script/DDSurvivors", "ItemShapeDefinition", "Tiles", "ArrayProperty", 16});
    uintptr_t Definition = Objects::FindNamed("CD_Astronaut");
    if (Definition && !Objects::IsA(Definition, "PlayerCharacterDefinition"))
        Definition = 0;
    if (!Equipped || !Shape || !Tiles || !Definition)
    {
        Core::Log::Warn("Wiedereintritt: Testschalter, Anzug nicht gefunden (Definition {}, Felder {})", Definition != 0, Equipped && Shape && Tiles);
        return;
    }
    const uintptr_t Entries = Pointer(Definition + Equipped->Offset);
    const int32_t Count = Memory::Read<int32_t>(Definition + Equipped->Offset + 8).value_or(0);
    for (int32_t i = 0; i < Count && i < 16; ++i)
    {
        const uintptr_t Entry = Entries + i * EntrySize;
        const uintptr_t Data = Pointer(Entry);
        if (!Data || Memory::NameOf(Data).find("SpaceSuite") == std::string::npos)
            continue;
        const int32_t Turns = Memory::Read<int32_t>(Entry + 0x28).value_or(0);
        const Game::InventoryEdit::Tile Center{Memory::Read<int32_t>(Entry + 0x20).value_or(0), Memory::Read<int32_t>(Entry + 0x24).value_or(0)};
        const uintptr_t ShapeObject = Pointer(Data + Shape->Offset);
        const uintptr_t TileData = ShapeObject ? Pointer(ShapeObject + Tiles->Offset) : 0;
        const int32_t TileCount = ShapeObject ? Memory::Read<int32_t>(ShapeObject + Tiles->Offset + 8).value_or(0) : 0;
        if (Turns || !TileData || TileCount <= 0 || TileCount > 32)
        {
            Core::Log::Warn("Wiedereintritt: Testschalter, Anzug mit Drehung {} und {} Feldern nicht gelegt", Turns, TileCount);
            return;
        }
        std::vector<Game::InventoryEdit::Tile> Want;
        for (int32_t t = 0; t < TileCount; ++t)
            Want.push_back({Center.first + Memory::Read<int32_t>(TileData + 8 * t).value_or(0),
                            Center.second + Memory::Read<int32_t>(TileData + 8 * t + 4).value_or(0)});
        Want = Game::InventoryEdit::Sorted(std::move(Want));
        const uintptr_t Item = CreateSaved(Inventory, Data, Pointer(Entry + 0x18), false);
        if (!Item)
            return;
        std::vector<Game::InventoryEdit::Tile> Have;
        for (const auto& Slot : Game::InventoryEdit::SlotsOf(Inventory))
            Have.push_back(Slot.At);
        const auto Create = Game::Rejoin::SlotChanges(Have, Want).first;
        const auto Slots = Game::InventoryEdit::SlotsOf(Inventory);
        Game::InventoryEdit::ItemState Current = Game::InventoryEdit::ReadItem(Item, Slots, 0), Target = Current;
        Target.InBackpack = true;
        Target.Turns = 0;
        Target.Pivot = Center;
        Target.Tiles = Want;
        const bool Ok = Game::InventoryEdit::Apply(Inventory, {Item}, {Current}, {Target}, Create, {}, false);
        Game::InventoryEdit::RefreshEffects(Inventory);
        Core::Log::Warn("Wiedereintritt: Testschalter, Anzug {} in den Rucksack des Clients gelegt={} ({} Felder, {} neu)", Memory::NameOf(Data), Ok,
                        Want.size(), Create.size());
        return;
    }
    Core::Log::Warn("Wiedereintritt: Testschalter, CD_Astronaut hat keinen Anzug in der Startausrüstung");
}

// Nur zum Test auf einem PC: DDCOOP_TEST_REJOIN_SEED=1 gibt dem Client einmal je Prozess zwei Items ins Lager und zwei Rucksackfelder,
// damit sein Inventar vom Startinventar abweicht, dazu Schrott ins gemeinsame Konto. Ohne echte Eingaben ginge das sonst nur über eine
// Airdrop-Auswahl. =2 legt zusätzlich den Anzug des Astronauten in den Rucksack (SeedSuitForTest).
void SeedForTest(uintptr_t Inventory)
{
    static const char Mode = []
    {
        char Value[4]{};
        return GetEnvironmentVariableA("DDCOOP_TEST_REJOIN_SEED", Value, sizeof(Value)) == 1 ? Value[0] : '\0';
    }();
    const bool Enabled = Mode == '1' || Mode == '2';
    static bool Done = false;
    static ULONGLONG Since = 0;
    if (!Enabled || Done || !Alive(Inventory))
        return;
    const ULONGLONG Now = GetTickCount64();
    if (!Since)
        Since = Now;
    if (Now - Since < 15000)
        return;
    Done = true;
    const std::vector<uintptr_t> Items = Game::InventoryEdit::ItemsOf(Inventory);
    const std::vector<Game::InventoryEdit::SlotInfo> Slots = Game::InventoryEdit::SlotsOf(Inventory);
    if (Items.empty() || Slots.empty())
        return;
    // Ein Item in der nächsthöheren Seltenheit, eines kaputt, dazu Schrott im gemeinsamen Konto.
    const uintptr_t Rarity = Pointer(Items[0] + ItemRarity);
    const uintptr_t Better = Rarity ? Pointer(Rarity + RarityNext) : 0;
    unsigned Added = 0;
    Added += CreateSaved(Inventory, Pointer(Items[0] + ItemData), Better ? Better : Rarity, false) != 0;
    Added += CreateSaved(Inventory, Pointer(Items[0] + ItemData), Rarity, true) != 0;
    AddScrap(ScrapWallet(), 230);
    int32_t MaxX = Slots[0].At.first;
    for (const auto& Slot : Slots)
        MaxX = std::max(MaxX, Slot.At.first);
    const std::vector<Game::InventoryEdit::Tile> Create{{MaxX + 1, Slots[0].At.second}, {MaxX + 2, Slots[0].At.second}};
    Game::InventoryEdit::Apply(Inventory, {}, {}, {}, Create, {}, false);
    Core::Log::Warn("Wiedereintritt: Testschalter DDCOOP_TEST_REJOIN_SEED, Client bekommt {} Items ins Lager und 2 Felder, Konto 230 Schrott dazu", Added);
    if (Mode == '2')
        SeedSuitForTest(Inventory);
}
}

// Konto -> (Rüstung beim Trennen, Zeit der Rückgabe des Inventars), bis das Maximum wieder da ist.
std::map<uint64_t, std::pair<float, uint64_t>> PendingArmor;

void TickRejoin(std::span<const RemoteAccount> Clients)
{
    using namespace Game::Patches;
    // Beim Laden einer Karte ist die Rolle kurz unbekannt (allein); dann nur warten. Als Client gibt es nichts zurückzugeben.
    if (CurrentRole() == NetRole::Client)
        ForgetRejoin("nicht Host");
    if (CurrentRole() != NetRole::Host)
        return;
    const ULONGLONG Now = GetTickCount64();
    if (Now < RejoinNextRead)
        return;
    RejoinNextRead = Now + 500;
    // Zurück in MetaBase oder Hauptmenü ist der Run für diesen Client vorbei, auch ohne Sieg oder Niederlage (Run abgebrochen).
    if (const auto World = Game::ReadWorld(); World && (World->Map == "MetaBase" || World->Map == "MainMenu"))
    {
        ForgetRejoin("Host außerhalb der Mission");
        return;
    }
    // Schlüssel ist das Steam-Konto hinter dem Peer, der Peer selbst ist je Verbindung neu.
    std::vector<uint64_t> Accounts;
    for (const RemoteAccount& Client : Clients)
        if (Client.Account)
            Accounts.push_back(Client.Account);
    const auto Absent = [&Accounts](uint64_t Account) { return std::find(Accounts.begin(), Accounts.end(), Account) == Accounts.end(); };
    RejoinLedger.Connected(Accounts);
    static std::vector<uint64_t> LastAccounts;
    for (const uint64_t Account : LastAccounts)
        if (Absent(Account) && RejoinLedger.HasLeft(Account))
            if (const auto Kept = RejoinLedger.Saved(Account))
                Core::Log::Info("Wiedereintritt: Client getrennt, Host merkt sich sein Inventar ({} Items, {} Felder): {}", Kept->Items.size(),
                                Kept->Slots.size(), Describe(*Kept));
    LastAccounts = Accounts;
    std::erase_if(RejoinCache, [&Absent](const auto& Entry) { return Absent(Entry.first); });
    const bool Wallet = ScrapWallet() != 0;
    // Jede Reise legt eine neue Welt an. Ein neues Inventar in derselben Welt ist ein Wiederbeitritt, auch ohne Lücke im Kontrollkanal.
    const uint64_t World = CurrentWorld() ? ObjectIdentity(CurrentWorld()) : 0;
    static std::map<uint64_t, uint64_t> LastIdentity;
    static std::map<uint64_t, ULONGLONG> ReturningSince; // je Peer, seit er einen Controller hat
    std::erase_if(OfferHeld, [Now](const auto& Entry) { return Now >= Entry.second; });
    std::erase_if(ReturningSince, [&Clients](const auto& Entry)
                  { return std::none_of(Clients.begin(), Clients.end(), [&Entry](const RemoteAccount& Client) { return Client.Peer == Entry.first; }); });
    for (const RemoteAccount& Client : Clients)
    {
        if (!Client.Account)
            continue;
        const uint64_t Account = Client.Account;
        const uintptr_t Controller = Wallet ? ::Game::PeerController(Client.Peer) : 0;
        const uintptr_t Inventory = Controller ? CachedInventory(RejoinCache[Account], Controller) : 0;
        const uint64_t Identity = Inventory ? ObjectIdentity(Inventory) : 0;
        const std::optional<Game::Rejoin::Snapshot> Snapshot = Identity ? ReadSnapshot(Inventory) : std::nullopt;
        const bool HadLeft = RejoinLedger.HasLeft(Account);
        const bool Hold = Game::Rejoin::HoldOffer(RejoinLedger.Returning(Account, Identity),
                                                  Controller ? ReturningSince.try_emplace(Client.Peer, Now).first->second : Now, Now);
        // Die Sperre gilt 2 s über die Rückgabe hinaus, damit das Inventar vor dem Angebot beim Client ankommt.
        if (Hold)
            OfferHeld[Client.Peer] = Now + 2000;
        const bool Busy = (Host.Active && !Hold) || End.Id != 0;
        if (Identity && Identity != LastIdentity[Account])
            Core::Log::Info("Wiedereintritt: Inventar des Clients gefunden ({} Items), Konto {}, beschäftigt={}", Snapshot ? Snapshot->Items.size() : 0,
                            !RejoinLedger.Saved(Account) ? "neu" : HadLeft ? "bekannt, war getrennt" : "bekannt", Busy);
        if (Identity)
            LastIdentity[Account] = Identity;
        const auto Restore = RejoinLedger.Tick(Account, Identity, Snapshot, Busy, Now, World);
        if (!HadLeft && RejoinLedger.HasLeft(Account))
        {
            // Der Peer blieb derselbe (disconnect und open über die Mod), die Sperre der Auswahl zählt ab jetzt.
            ReturningSince[Client.Peer] = Now;
            Core::Log::Info("Wiedereintritt: neues Inventar in derselben Mission ohne Trennung am Kontrollkanal, Client gilt als wieder beigetreten");
        }
        if (HadLeft && !RejoinLedger.HasLeft(Account) && !Restore)
            Core::Log::Info("Wiedereintritt: Client wieder verbunden, Inventar unverändert da");
        if (Restore)
        {
            const bool Ok = Alive(Inventory) && Identity == Restore->Inventory && RestoreSnapshot(Inventory, Restore->Saved);
            RejoinLedger.Done(Account, Ok);
            if (Ok && Restore->Saved.Armor > 0)
                PendingArmor[Account] = {Restore->Saved.Armor, Now};
        }
        else if (Identity)
            SeedForTest(Inventory);
        // Rüstung wie beim Trennen: erst wenn das Maximum aus dem zurückgegebenen Inventar da ist, sonst begrenzt das Spiel auf 0.
        if (const auto Pending = PendingArmor.find(Account); Pending != PendingArmor.end() && Inventory)
        {
            const uintptr_t PlayerState = Pointer(Inventory + InventoryOwnerOffset);
            const auto Values = Game::PlayerArmor::Read(PlayerState);
            const bool Late = Now - Pending->second.second > 3000;
            if (Values && (Values->Maximum >= Pending->second.first || Late))
            {
                const int Missing = Game::ArmorToGive(Pending->second.first, Values->Armor, Values->Maximum);
                const bool Given = Missing > 0 && Game::PlayerArmor::Set(PlayerState, Values->Armor + static_cast<float>(Missing));
                if (Missing > 0)
                    Core::Log::Info("Wiedereintritt: Rüstung des Clients war {} beim Trennen, jetzt {} von {}, {} Punkte {}", Pending->second.first,
                                    Values->Armor, Values->Maximum, Missing, Given ? "zurückgegeben" : "nicht zurückgegeben (Schreibweg fehlt)");
                PendingArmor.erase(Pending);
            }
            else if (!Values || Late)
                PendingArmor.erase(Pending);
        }
    }
    std::erase_if(PendingArmor, [&Absent](const auto& Entry) { return Absent(Entry.first); });
}

void ForgetRejoin(const char* Why)
{
    if (RejoinLedger.Forget())
        Core::Log::Info("Wiedereintritt: gemerkte Inventare verworfen ({})", Why);
}
}
