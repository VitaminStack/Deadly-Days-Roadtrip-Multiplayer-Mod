// Testhilfen: CheatManager fuer die DD_-Befehle des Spiels und Laden einzelner Assets, etwa fuer einen SDK-Dump mit Bossen.
#include "Spike.h"

#include <algorithm>
#include <cmath>
#include <vector>
#include "TestGodmodePolicy.h"

namespace Spike
{
namespace
{
constexpr uintptr_t kControllerCheatManager = 0x410;
bool TestGodmodeEnabled = false; // Explicit opt-in; Spike only, never a production mod setting.
struct ProtectedPawn
{
    uintptr_t Pawn;
    uintptr_t AbilitySystem;
    int32_t Name;
    int32_t Index;
};
std::vector<ProtectedPawn> GodmodeOwned;
}

// Uses the game's loose-tag API, not healing or fabricated replicated health. A private +1 contribution can be
// removed without clearing invincibility granted by gameplay effects. Never dereference a cached old-world pawn.
void TickTestGodmode()
{
    if (!TestGodmodeEnabled && GodmodeOwned.empty())
        return;
    const uint64_t Tag = Read<uint64_t>(Base + Rva(0xAC70218));
    if (!Tag || NameFromIndex(static_cast<int32_t>(Tag)) != "State.Invincible")
        return;
    const uintptr_t World = Read<uintptr_t>(Base + kGWorld);
    const uintptr_t State = World ? Read<uintptr_t>(World + kWorldGameState) : 0;
    const uintptr_t Players = State ? Read<uintptr_t>(State + kGameStatePlayerArray) : 0;
    const int32_t Count = State ? Read<int32_t>(State + kGameStatePlayerArray + 8) : 0;
    if (!Players || Count <= 0 || Count > 16)
        return;
    std::vector<ProtectedPawn> Roster;
    // Do not forget ownership while the roster is partially replicated; the same pawn may return next tick.
    for (int32_t i = 0; i < Count; ++i)
    {
        const uintptr_t Player = Read<uintptr_t>(Players + i * 8);
        const uintptr_t Pawn = Player ? Read<uintptr_t>(Player + 0x320) : 0;
        if (!Pawn || (Read<uint32_t>(Pawn + 8) & 0x10))
            return;
        bool IsCharacter = false;
        for (uintptr_t Class = Read<uintptr_t>(Pawn + 0x10); Class; Class = Read<uintptr_t>(Class + 0x40))
            if (NameOf(Class) == "DDCharacter") { IsCharacter = true; break; }
        if (!IsCharacter)
            return;
        const uintptr_t Asc = Read<uintptr_t>(Pawn + 0x6E0);
        if (!Asc)
            return;
        bool Duplicate = false;
        for (const auto& Existing : Roster)
            Duplicate |= Existing.AbilitySystem == Asc;
        if (!Duplicate)
            Roster.push_back({Pawn, Asc, Read<int32_t>(Pawn + 0x18), Read<int32_t>(Pawn + 0x0C)});
    }
    std::vector<ProtectedPawn> Current;
    for (const auto& Entry : Roster)
    {
        const uintptr_t Pawn = Entry.Pawn;
        const uintptr_t Asc = Entry.AbilitySystem;
        bool Owned = false;
        for (const auto& Old : GodmodeOwned)
            Owned |= Old.Pawn == Pawn && Old.AbilitySystem == Asc && Old.Name == Entry.Name && Old.Index == Entry.Index;
        using HasTagFn = bool(__fastcall*)(uintptr_t, uint64_t);
        const uintptr_t Interface = Asc + 0x148;
        const bool HasTag = Read<HasTagFn*>(Interface)[3](Interface, Tag);
        using UpdateTagFn = void(__fastcall*)(uintptr_t, const uint64_t*, int32_t, uint8_t);
        const auto Update = reinterpret_cast<UpdateTagFn>(Base + Rva(0x4B7E230));
        const int Delta = TestGodmodePolicy::Delta(TestGodmodeEnabled, Owned, HasTag);
        if (Delta > 0)
        {
            Update(Asc, &Tag, 1, 0);
            Owned = true;
            Log("Test-Godmode: State.Invincible gesetzt fuer " + NameOf(Pawn));
        }
        else if (!TestGodmodeEnabled && Owned)
        {
            if (Delta < 0)
                Update(Asc, &Tag, -1, 0);
            Owned = false;
            Log("Test-Godmode: eigener Tag-Beitrag entfernt fuer " + NameOf(Pawn));
        }
        if (Owned)
            Current.push_back(Entry);
    }
    GodmodeOwned = std::move(Current);
}

void SetTestGodmode(bool Enabled)
{
    TestGodmodeEnabled = Enabled;
    Log(Enabled ? "Test-Godmode: EIN, bleibt ueber Reisen aktiv" : "Test-Godmode: AUS");
    TickTestGodmode();
}

// Im Shipping-Build bleibt APlayerController::CheatManager leer, die Konsole verwirft dann alle DD_-Befehle.
// GameplayStatics.SpawnObject legt den Manager mit dem Controller als Outer an, wie es die Engine selbst taete.
void EnableCheats()
{
    const uintptr_t Statics = FindObject("Default__GameplayStatics", nullptr);
    const uintptr_t SpawnObject = FindObject("SpawnObject", "GameplayStatics");
    const uintptr_t CheatClass = FindObject("DDCheatManager", nullptr);
    if (!Statics || !SpawnObject || !CheatClass)
    {
        Log("Cheats: Klassen nicht gefunden");
        return;
    }
    const uintptr_t Chunks = Read<uintptr_t>(Base + kGObjects);
    const int32_t Count = Read<int32_t>(Base + kGObjects + 8);
    int Enabled = 0;
    for (int32_t i = 0; i < Count; ++i)
    {
        const uintptr_t Chunk = Read<uintptr_t>(Chunks + 8 * (i >> 16));
        const uintptr_t Object = Chunk ? Read<uintptr_t>(Chunk + (i & 0xFFFF) * 0x18 + 8) : 0;
        if (!Object || (Read<uint32_t>(Object + 8) & 0x10) != 0)
            continue;
        bool IsController = false;
        for (uintptr_t Class = Read<uintptr_t>(Object + 0x10); Class && !IsController; Class = Read<uintptr_t>(Class + 0x40))
            IsController = NameOf(Class) == "PlayerController";
        // Das Feld erst lesen, wenn das Objekt sicher ein Controller ist, kleinere Objekte enden davor.
        if (!IsController || Read<uintptr_t>(Object + kControllerCheatManager))
            continue;
        struct { uintptr_t ObjectClass; uintptr_t Outer; uintptr_t ReturnValue; } Params{CheatClass, Object, 0};
        Read<ProcessEventFn*>(Statics)[kProcessEventIndex](Statics, SpawnObject, &Params);
        if (!Params.ReturnValue)
            continue;
        *reinterpret_cast<uintptr_t*>(Object + kControllerCheatManager) = Params.ReturnValue;
        ++Enabled;
    }
    Log("Cheats: CheatManager fuer " + std::to_string(Enabled) + " Controller angelegt");
}

// Testhilfe (werkbank-client): Host legt jedem Spielerinventar ein Item an, "!give ItemData_Pistol [Rarity] [broken]". Natives
// CreateAndAddItem, das Item repliziert wie jede Vergabe. Nur beim Host sinnvoll, beim Client entstuende eine lokale Instanz.
void GiveItemCommand(const std::wstring& Args)
{
    const std::string Text(Args.begin(), Args.end());
    // lager-handel-client: "broken" an beliebiger Stelle nach den Daten legt das Item kaputt an.
    std::vector<std::string> Words;
    for (size_t At = 0; At < Text.size();)
    {
        const size_t Space = Text.find(' ', At);
        const std::string Word = Text.substr(At, Space == std::string::npos ? std::string::npos : Space - At);
        if (!Word.empty())
            Words.push_back(Word);
        At = Space == std::string::npos ? Text.size() : Space + 1;
    }
    const bool Broken = std::find(Words.begin(), Words.end(), "broken") != Words.end();
    Words.erase(std::remove(Words.begin(), Words.end(), "broken"), Words.end());
    const std::string DataName = Words.empty() ? std::string{} : Words[0], RarityName = Words.size() > 1 ? Words[1] : std::string{};
    const uintptr_t Data = FindObject(DataName.c_str(), nullptr);
    const uintptr_t Rarity = RarityName.empty() ? 0 : FindObject(RarityName.c_str(), nullptr);
    const uintptr_t Create = FindObject("CreateAndAddItem", "InventoryComponent");
    const uintptr_t World = Read<uintptr_t>(Base + kGWorld);
    if (!Data || !Create || !World || !Read<uintptr_t>(World + kWorldGameMode) || (!RarityName.empty() && !Rarity))
    {
        Log("Give: " + DataName + " nicht moeglich (Daten, Seltenheit oder kein Host)");
        return;
    }
    const uintptr_t Chunks = Read<uintptr_t>(Base + kGObjects);
    const int32_t Count = Read<int32_t>(Base + kGObjects + 8);
    int Given = 0;
    for (int32_t i = 0; i < Count; ++i)
    {
        const uintptr_t Chunk = Read<uintptr_t>(Chunks + 8 * (i >> 16));
        const uintptr_t Object = Chunk ? Read<uintptr_t>(Chunk + (i & 0xFFFF) * 0x18 + 8) : 0;
        if (!Object || (Read<uint32_t>(Object + 8) & 0x30) != 0 || NameOf(Read<uintptr_t>(Object + 0x10)) != "InventoryComponent")
            continue;
        const uintptr_t Owner = Read<uintptr_t>(Object + 0x20);
        if (!Owner || NameOf(Read<uintptr_t>(Owner + 0x10)).find("PlayerState") == std::string::npos)
            continue;
        struct
        {
            uintptr_t Data, Rarity;
            bool Broken, FlagAsNew, SystemAdd;
            uint8_t Pad;
            int32_t Position;
            bool AllowP2Reserve;
            uint8_t Pad2[7];
            uintptr_t Result;
        } Params{Data, Rarity, Broken, true, true, 0, -1, false, {}, 0};
        static_assert(sizeof(Params) == 0x28);
        Read<ProcessEventFn*>(Object)[kProcessEventIndex](Object, Create, &Params);
        Given += Params.Result != 0;
    }
    Log("Give: " + DataName + (RarityName.empty() ? "" : " " + RarityName) + (Broken ? " kaputt" : "") + " an " + std::to_string(Given) + " Inventare");
}

// Testhilfe (client-items-wirkung): Host legt bei jedem Spieler das erste Item dieser Daten aus dem Lager in den Rucksack,
// "!equip ItemData_Grenade". Derselbe native Ablauf, mit dem die Mod einen Client-Edit uebernimmt: SetTurns,
// SetZeroPivotTile, AddToBackpack, OccupyBackpackSlots, danach RefreshItemEffects. Ohne Drehung, erstes freies Feld, auf das die
// Form passt; ohne Platz legt er die Form als neue Felder unter dem Rucksack an. Ersetzt das Ziehen im Panel (echte Eingaben). Offsets: Item.Data +0xE0, Item.IsInBackpack +0x180,
// Data.ItemShape +0xE8, Shape.Tiles +0x28, Slot.Coordinates +0x28, Slot.Occupier +0x30, Inventar.Slots +0x100, MyItems +0x120.
void EquipItemCommand(const std::wstring& Args)
{
    const std::string DataName(Args.begin(), Args.end());
    const uintptr_t SetTurns = FindObject("SetTurns", "InventoryItemInstance"), SetPivot = FindObject("SetZeroPivotTile", "InventoryItemInstance");
    const uintptr_t AddToBackpack = FindObject("AddToBackpack", "InventoryComponent"), Occupy = FindObject("OccupyBackpackSlots", "InventoryComponent");
    const uintptr_t GetManager = FindObject("GetEffectManager", "InventoryComponent"), Refresh = FindObject("RefreshItemEffects", "InventoryComponent");
    const uintptr_t CreateSlots = FindObject("Server_CreateSlotsFromBagItem", "InventoryComponent");
    const uintptr_t World = Read<uintptr_t>(Base + kGWorld);
    if (!SetTurns || !SetPivot || !AddToBackpack || !Occupy || !GetManager || !Refresh || !World || !Read<uintptr_t>(World + kWorldGameMode))
    {
        Log("Equip: " + DataName + " nicht moeglich (Funktionen oder kein Host)");
        return;
    }
    struct Array
    {
        uintptr_t Data;
        int32_t Count, Max;
    };
    const uintptr_t Chunks = Read<uintptr_t>(Base + kGObjects);
    const int32_t Count = Read<int32_t>(Base + kGObjects + 8);
    int Equipped = 0, Inventories = 0;
    for (int32_t i = 0; i < Count; ++i)
    {
        const uintptr_t Chunk = Read<uintptr_t>(Chunks + 8 * (i >> 16));
        const uintptr_t Inventory = Chunk ? Read<uintptr_t>(Chunk + (i & 0xFFFF) * 0x18 + 8) : 0;
        if (!Inventory || (Read<uint32_t>(Inventory + 8) & 0x30) != 0 || NameOf(Read<uintptr_t>(Inventory + 0x10)) != "InventoryComponent")
            continue;
        const uintptr_t Owner = Read<uintptr_t>(Inventory + 0x20);
        if (!Owner || NameOf(Read<uintptr_t>(Owner + 0x10)).find("PlayerState") == std::string::npos)
            continue;
        ++Inventories;
        const Array Items = Read<Array>(Inventory + 0x120), Slots = Read<Array>(Inventory + 0x100);
        uintptr_t Item = 0;
        for (int32_t k = 0; k < Items.Count && !Item; ++k)
        {
            const uintptr_t Candidate = Read<uintptr_t>(Items.Data + 8 * k);
            if (Candidate && NameOf(Read<uintptr_t>(Candidate + 0xE0)) == DataName && !Read<uint8_t>(Candidate + 0x180))
                Item = Candidate;
        }
        if (!Item)
            continue;
        const uintptr_t Shape = Read<uintptr_t>(Read<uintptr_t>(Item + 0xE0) + 0xE8);
        const Array Tiles = Shape ? Read<Array>(Shape + 0x28) : Array{};
        const auto FreeSlot = [&](int32_t X, int32_t Y) -> uintptr_t
        {
            for (int32_t k = 0; k < Slots.Count; ++k)
            {
                const uintptr_t Slot = Read<uintptr_t>(Slots.Data + 8 * k);
                if (Slot && Read<int32_t>(Slot + 0x28) == X && Read<int32_t>(Slot + 0x2C) == Y)
                    return Read<uintptr_t>(Slot + 0x30) ? 0 : Slot;
            }
            return 0;
        };
        std::vector<uintptr_t> Target;
        int32_t Pivot[2]{};
        for (int32_t k = 0; k < Slots.Count && Target.empty() && Tiles.Count > 0 && Tiles.Count <= 16; ++k)
        {
            const uintptr_t Start = Read<uintptr_t>(Slots.Data + 8 * k);
            if (!Start)
                continue;
            // Pivot so waehlen, dass das erste Feld der Form auf diesem Slot liegt.
            Pivot[0] = Read<int32_t>(Start + 0x28) - Read<int32_t>(Tiles.Data);
            Pivot[1] = Read<int32_t>(Start + 0x2C) - Read<int32_t>(Tiles.Data + 4);
            for (int32_t t = 0; t < Tiles.Count; ++t)
            {
                const uintptr_t Slot = FreeSlot(Pivot[0] + Read<int32_t>(Tiles.Data + 8 * t), Pivot[1] + Read<int32_t>(Tiles.Data + 8 * t + 4));
                if (!Slot)
                {
                    Target.clear();
                    break;
                }
                Target.push_back(Slot);
            }
        }
        if (Target.empty() && CreateSlots && Tiles.Count > 0 && Tiles.Count <= 16)
        {
            // Kein Platz: die Form als neue Felder unter dem Rucksack anlegen, wie es ein Taschen-Item tut.
            int32_t Bottom = 0, Top = 0;
            for (int32_t k = 0; k < Slots.Count; ++k)
                if (const uintptr_t Slot = Read<uintptr_t>(Slots.Data + 8 * k))
                    Bottom = (std::max)(Bottom, Read<int32_t>(Slot + 0x2C));
            for (int32_t t = 0; t < Tiles.Count; ++t)
                Top = (std::min)(Top, Read<int32_t>(Tiles.Data + 8 * t + 4));
            Pivot[0] = 0;
            Pivot[1] = Bottom + 1 - Top;
            std::vector<int32_t> Coordinates;
            for (int32_t t = 0; t < Tiles.Count; ++t)
            {
                Coordinates.push_back(Pivot[0] + Read<int32_t>(Tiles.Data + 8 * t));
                Coordinates.push_back(Pivot[1] + Read<int32_t>(Tiles.Data + 8 * t + 4));
            }
            Array Create{reinterpret_cast<uintptr_t>(Coordinates.data()), Tiles.Count, Tiles.Count};
            Read<ProcessEventFn*>(Inventory)[kProcessEventIndex](Inventory, CreateSlots, &Create);
            const Array Grown = Read<Array>(Inventory + 0x100);
            for (int32_t t = 0; t < Tiles.Count; ++t)
                for (int32_t k = 0; k < Grown.Count; ++k)
                {
                    const uintptr_t Slot = Read<uintptr_t>(Grown.Data + 8 * k);
                    if (Slot && Read<int32_t>(Slot + 0x28) == Coordinates[2 * t] && Read<int32_t>(Slot + 0x2C) == Coordinates[2 * t + 1] &&
                        !Read<uintptr_t>(Slot + 0x30))
                        Target.push_back(Slot);
                }
            if (static_cast<int32_t>(Target.size()) != Tiles.Count)
                Target.clear();
        }
        if (Target.empty())
        {
            Log("Equip: kein freier Platz fuer " + DataName + " (" + std::to_string(Tiles.Count) + " Felder)");
            continue;
        }
        struct
        {
            int32_t Turns;
            bool Instant;
            uint8_t Pad[3];
        } Turns{0, true, {}};
        Read<ProcessEventFn*>(Item)[kProcessEventIndex](Item, SetTurns, &Turns);
        Read<ProcessEventFn*>(Item)[kProcessEventIndex](Item, SetPivot, Pivot);
        uintptr_t Add = Item;
        Read<ProcessEventFn*>(Inventory)[kProcessEventIndex](Inventory, AddToBackpack, &Add);
        struct
        {
            uintptr_t Item;
            Array Slots;
        } Place{Item, {reinterpret_cast<uintptr_t>(Target.data()), static_cast<int32_t>(Target.size()), static_cast<int32_t>(Target.size())}};
        Read<ProcessEventFn*>(Inventory)[kProcessEventIndex](Inventory, Occupy, &Place);
        uintptr_t Manager = 0;
        Read<ProcessEventFn*>(Inventory)[kProcessEventIndex](Inventory, GetManager, &Manager);
        struct
        {
            bool IncludeBackpackEffects;
            uint8_t Pad[7];
            uintptr_t Manager;
        } Effects{false, {}, Manager};
        if (Manager)
            Read<ProcessEventFn*>(Inventory)[kProcessEventIndex](Inventory, Refresh, &Effects);
        ++Equipped;
    }
    Log("Equip: " + DataName + " bei " + std::to_string(Equipped) + " von " + std::to_string(Inventories) + " Inventaren in den Rucksack gelegt");
}

// Testhilfe (opt-haendler-client): Host aendert den Schrott der Mission, "!scrap 200" oder "!scrap -50". Natives
// AbstractCurrency.AddAmount am ScrapWallet des Missions-GameState (+0x3C0), die Mod schickt den Stand an den Client.
void ScrapCommand(const std::wstring& Args)
{
    const int32_t Delta = _wtoi(Args.c_str());
    const uintptr_t World = Read<uintptr_t>(Base + kGWorld);
    const uintptr_t State = World ? Read<uintptr_t>(World + kWorldGameState) : 0;
    const uintptr_t Add = FindObject("AddAmount", "AbstractCurrency");
    if (!State || !Add || !Read<uintptr_t>(World + kWorldGameMode))
    {
        Log("Scrap: nicht moeglich (kein Host oder kein GameState)");
        return;
    }
    const uintptr_t Wallet = Read<uintptr_t>(State + 0x3C0);
    if (!Wallet || NameOf(Read<uintptr_t>(Wallet + 0x10)) != "ScrapWalletComponent")
    {
        Log("Scrap: Konto nicht gefunden");
        return;
    }
    int32_t Params = Delta;
    Read<ProcessEventFn*>(Wallet)[kProcessEventIndex](Wallet, Add, &Params);
    Log("Scrap: " + std::to_string(Delta) + ", Stand " + std::to_string(Read<int32_t>(Wallet + 0x100)));
}

// Testhilfe (opt-haendler-client, opt-werkbank-station): Haendler und Station ohne Maus und Tastatur bedienen, in der Instanz, die
// den Befehl bekommt (meist der Client). Alles ueber ProcessEvent, also dieselben Funktionen, die Knopf und Panel rufen.
//   !shop poi          POIs der Karte (BP_MetaBase_POI_C und Unterklassen) mit Ort
//   !shop go <n>       eigene Figur auf POI n stellen (K2_TeleportTo), das Betreten oeffnet das Panel
//   !shop away         eigene Figur 3000 Einheiten wegstellen, das Verlassen schliesst das Panel
//   !shop to <x> <y>   eigene Figur auf Weltkoordinaten stellen, etwa in die Startzone einer Boss-Arena (opt-endboss-leiste)
//   !shop powerup ...  Power-up an eine Figur legen oder ihren Slot aktivieren (nur Host, opt-powerups-client), siehe PowerUpCommand
//   !shop trigger      TriggerBossfight(1 s) am vorhandenen BossfightSpawnPoint, wie das Betreten der Startzone (nur Host)
//   !shop list         Angebote aller Haendler-Panels mit Preis, dazu das eigene Inventar
//   !shop buy <n>      UShopPanelItem.TryBuyItem am Angebot n
//   !shop panels       Inventar-Panels zum eigenen Inventar mit Offen-Zustand
//   !shop confirm <n>  HandleConfirmButton an Panel n (Bestaetigen)
//   !shop click <Name>  OnButtonClicked an jedem sichtbaren Knopf mit diesem Namen, etwa ContinueButton
//   !shop call <Klasse> <Funktion>   parameterlose UFunction an jeder Instanz, etwa ein Knopf-Ereignis
//   !shop callat <n> <Klasse> <Funktion>   dasselbe nur an der n-ten Instanz, etwa OnChoose an einem Routenknoten
//   !shop upgrade      zwei gleiche Items des eigenen Inventars ueber UInventoryComponent.UpgradeItems zur naechsten Seltenheit
//   !shop recipes      alle Rezepttabellen mit Zeilen; "!shop craft <ItemData>" fuehrt das Rezept mit dieser Ausgabe aus (lager-rezepte-client)
//   !shop bench <n> <ItemData>   Werkbank des Spiels am Inventar-Panel n: Rezept anzeigen, automatisch fuellen, fertigen
//   !shop repair      erstes kaputtes Item des eigenen Inventars wie der Reparieren-Knopf (Preis lokal abziehen, RepairItem)
//   !shop sell <n>    n-tes Item aus "!shop list" wie der Verkaufen-Knopf, negativ von hinten, ohne Zahl das letzte (aufwertung-verkauf)
//   !shop place <ItemData>   eigenes Item mit den Aufrufen des Panels in den Rucksack legen, "take" nimmt es heraus
//   !shop choose <n>   n-te Belohnung der offenen Auswahl annehmen
//   !shop copy <ItemData>   im offenen Kopierladen-Panel ein eigenes Item auswaehlen und kopieren (zweimal senden, siehe unten)
//   !shop hands       freie Haende der eigenen Figur (GetFreeHands), ExtraHands, OccupiedHands
namespace
{
bool IsClass(uintptr_t Object, const char* ClassName)
{
    uintptr_t Class = Object ? Read<uintptr_t>(Object + 0x10) : 0;
    for (int Depth = 0; Class && Depth < 40; ++Depth, Class = Read<uintptr_t>(Class + 0x40))
        if (NameOf(Class) == ClassName)
            return true;
    return false;
}

// Lebende Instanzen (kein Klassen-Defaultobjekt) einer Klasse oder Unterklasse.
// Skip: Objektflags, die eine Instanz ausschliessen; Assets wie DataTables nur ohne Klassen-Defaultobjekt (0x10) filtern.
std::vector<uintptr_t> InstancesOf(const char* ClassName, uint32_t Skip = 0x70)
{
    std::vector<uintptr_t> Result;
    const uintptr_t Chunks = Read<uintptr_t>(Base + kGObjects);
    const int32_t Count = Read<int32_t>(Base + kGObjects + 8);
    for (int32_t i = 0; i < Count; ++i)
    {
        const uintptr_t Chunk = Read<uintptr_t>(Chunks + 8 * (i >> 16));
        const uintptr_t Object = Chunk ? Read<uintptr_t>(Chunk + (i & 0xFFFF) * 0x18 + 8) : 0;
        if (Object && (Read<uint32_t>(Object + 8) & Skip) == 0 && IsClass(Object, ClassName))
            Result.push_back(Object);
    }
    return Result;
}

void Call(uintptr_t Object, uintptr_t Function, void* Params)
{
    Read<ProcessEventFn*>(Object)[kProcessEventIndex](Object, Function, Params);
}

// Eigener Controller: UWorld.OwningGameInstance (+0x228), LocalPlayers (+0x38), UPlayer.PlayerController (+0x30).
uintptr_t LocalController()
{
    const uintptr_t World = Read<uintptr_t>(Base + kGWorld);
    const uintptr_t Instance = World ? Read<uintptr_t>(World + 0x228) : 0;
    const uintptr_t Players = Instance ? Read<uintptr_t>(Instance + 0x38) : 0;
    const uintptr_t Local = Players ? Read<uintptr_t>(Players) : 0;
    return Local ? Read<uintptr_t>(Local + 0x30) : 0;
}

struct Vec
{
    double X, Y, Z;
};

Vec LocationOf(uintptr_t Actor)
{
    const uintptr_t Get = FindObject("K2_GetActorLocation", "Actor");
    Vec Result{};
    if (Actor && Get)
        Call(Actor, Get, &Result);
    return Result;
}

bool Teleport(uintptr_t Actor, Vec To)
{
    const uintptr_t Fn = FindObject("K2_TeleportTo", "Actor");
    if (!Actor || !Fn)
        return false;
    // FVector DestLocation, FRotator DestRotation, bool ReturnValue; grosszuegig und genullt.
    uint8_t Params[0x80]{};
    memcpy(Params, &To, sizeof(To));
    Call(Actor, Fn, Params);
    return true;
}

// Eigenes Inventar: UInventoryComponent, dessen Outer der PlayerState des eigenen Controllers (+0x2B0) ist.
uintptr_t LocalInventory()
{
    const uintptr_t Controller = LocalController();
    const uintptr_t State = Controller ? Read<uintptr_t>(Controller + 0x2B0) : 0;
    if (!State)
        return 0;
    for (const uintptr_t Object : InstancesOf("InventoryComponent"))
        if (Read<uintptr_t>(Object + 0x20) == State)
            return Object;
    return 0;
}

std::vector<uintptr_t> ItemsOf(uintptr_t Inventory)
{
    std::vector<uintptr_t> Items;
    const uintptr_t Data = Inventory ? Read<uintptr_t>(Inventory + 0x120) : 0;
    const int32_t Count = Data ? Read<int32_t>(Inventory + 0x128) : 0;
    for (int32_t i = 0; i < Count && i < 512; ++i)
        if (const uintptr_t Item = Read<uintptr_t>(Data + 8 * i))
            Items.push_back(Item);
    return Items;
}

std::string ItemText(uintptr_t Item)
{
    const uintptr_t Data = Read<uintptr_t>(Item + 0xE0), Rarity = Read<uintptr_t>(Item + 0x118);
    return (Data ? NameOf(Data) : std::string("?")) + " " + (Rarity ? NameOf(Rarity) : std::string("-")) + (Read<uint8_t>(Item + 0x110) ? " kaputt" : "") +
           (Read<uint8_t>(Item + 0x180) ? " Rucksack" : "");
}
}

void PowerUpCommand(const std::wstring& Args);

void ShopCommand(const std::wstring& Args)
{
    const std::string Text(Args.begin(), Args.end());
    const size_t Space = Text.find(' ');
    const std::string Action = Text.substr(0, Space);
    const int Index = Space == std::string::npos ? -1 : atoi(Text.c_str() + Space + 1);
    const uintptr_t Controller = LocalController();
    const uintptr_t Pawn = Controller ? Read<uintptr_t>(Controller + 0x2E8) : 0;
    if (Action == "powerup")
        return PowerUpCommand(Space == std::string::npos ? std::wstring() : Args.substr(Space + 1));
    if (Action == "poi" || Action == "go")
    {
        const std::vector<uintptr_t> Pois = InstancesOf("MetaBasePoi");
        for (size_t i = 0; i < Pois.size(); ++i)
        {
            const Vec At = LocationOf(Pois[i]);
            if (Action == "poi")
                Log("Shop: POI " + std::to_string(i) + " " + NameOf(Read<uintptr_t>(Pois[i] + 0x10)) + " " + NameOf(Pois[i]) + " bei " +
                    std::to_string(static_cast<int>(At.X)) + " " + std::to_string(static_cast<int>(At.Y)) + " " + std::to_string(static_cast<int>(At.Z)));
        }
        if (Action == "poi")
        {
            const Vec Own = LocationOf(Pawn);
            Log("Shop: " + std::to_string(Pois.size()) + " POIs, eigene Figur bei " + std::to_string(static_cast<int>(Own.X)) + " " +
                std::to_string(static_cast<int>(Own.Y)) + " " + std::to_string(static_cast<int>(Own.Z)));
            return;
        }
        if (Index < 0 || Index >= static_cast<int>(Pois.size()) || !Pawn)
        {
            Log("Shop: POI oder eigene Figur fehlt");
            return;
        }
        Vec To = LocationOf(Pois[Index]);
        To.Z = LocationOf(Pawn).Z;
        Log(std::string("Shop: Figur auf POI ") + std::to_string(Index) + (Teleport(Pawn, To) ? " gestellt" : " nicht gestellt"));
    }
    else if (Action == "to")
    {
        Vec To = LocationOf(Pawn);
        const char* Rest = Space == std::string::npos ? "" : Text.c_str() + Space + 1;
        char* End = nullptr;
        To.X = strtod(Rest, &End);
        char* AfterY = nullptr;
        To.Y = End ? strtod(End, &AfterY) : To.Y;
        // Optional die Hoehe ("!shop to <x> <y> <z>"), etwa um eine gefallene Figur zurueckzuholen (opt-dash-aufprall).
        if (AfterY && *AfterY)
        {
            char* AfterZ = nullptr;
            const double Z = strtod(AfterY, &AfterZ);
            if (AfterZ != AfterY)
                To.Z = Z;
        }
        Log(std::string("Shop: Figur ") + (Pawn && Teleport(Pawn, To) ? "auf " : "nicht auf ") + std::to_string(static_cast<int>(To.X)) + " " +
            std::to_string(static_cast<int>(To.Y)) + " gestellt");
    }
    else if (Action == "dash")
    {
        // Testhilfe (opt-dash-aufprall): "!shop dash <x> <y>" startet einen Dodge der eigenen Figur ohne Eingabegeraet. Schreibt
        // die Laufrichtung, die GA_Dash ueber DDPlayerController.GetLastNormalizedMovementInput liest (+0x910, FVector2D), und
        // ruft im selben Aufruf AbilitySystemComponent.TryActivateAbilityByClass(GA_Dash_C) an der Figur (+0x6E0). Beim Client
        // laeuft so die native Vorhersage samt Meldung an den Host wie bei der Leertaste.
        const char* Rest = Space == std::string::npos ? "" : Text.c_str() + Space + 1;
        char* End = nullptr;
        double Input[2]{strtod(Rest, &End), 0};
        Input[1] = End ? strtod(End, nullptr) : 0;
        const double Length = sqrt(Input[0] * Input[0] + Input[1] * Input[1]);
        if (Length > 0)
            Input[0] /= Length, Input[1] /= Length;
        const uintptr_t Asc = Pawn ? Read<uintptr_t>(Pawn + 0x6E0) : 0;
        const uintptr_t Try = FindObject("TryActivateAbilityByClass", "AbilitySystemComponent");
        const uintptr_t DashClass = FindObject("GA_Dash_C", nullptr);
        if (!Controller || !Asc || !Try || !DashClass)
        {
            Log("Shop: Dodge nicht moeglich (Controller, AbilitySystem, Funktion oder GA_Dash_C fehlt)");
            return;
        }
        memcpy(reinterpret_cast<void*>(Controller + 0x910), Input, sizeof(Input));
        struct
        {
            uintptr_t AbilityClass;
            bool AllowRemoteActivation;
            bool ReturnValue;
            uint8_t Pad[6];
        } Params{DashClass, true, false, {}};
        Call(Asc, Try, &Params);
        const Vec Own = LocationOf(Pawn);
        Log(std::string("Shop: Dodge ") + (Params.ReturnValue ? "gestartet" : "abgelehnt") + " Richtung (" + std::to_string(Input[0]) +
            "," + std::to_string(Input[1]) + ") ab " + std::to_string(static_cast<int>(Own.X)) + " " + std::to_string(static_cast<int>(Own.Y)));
    }
    else if (Action == "trigger")
    {
        const uintptr_t Trigger = FindObject("TriggerBossfight", "BossfightSpawnPoint");
        const std::vector<uintptr_t> Points = InstancesOf("BossfightSpawnPoint");
        for (const uintptr_t Point : Points)
        {
            float Delay = 1.0f;
            if (Trigger)
                Read<ProcessEventFn*>(Point)[kProcessEventIndex](Point, Trigger, &Delay);
        }
        Log("Shop: TriggerBossfight an " + std::to_string(Trigger ? Points.size() : 0) + " Spawnpunkt(en)");
    }
    else if (Action == "reaper")
    {
        // "!shop reaper [Sekunden]" (karte-nach-labyrinth-absturz), nur beim Host sinnvoll: stellt den nativen Zeitgeber des
        // AReaperSpawner neu, wie der im Shipping-Build gesperrte Konsolenbefehl SetSpawnReaperAfterMinutes. Der Sensenmann kommt
        // danach ueber den normalen Weg des Spiels. Nur Build 26786272: Funktion 0x58CC8B0, ShouldSpawn +0x528, Timer +0x538.
        const float Minutes = (Index > 0 ? static_cast<float>(Index) : 3.f) / 60.f;
        using SetTimerFn = void(__fastcall*)(uintptr_t, float, bool);
        int Set = 0;
        for (const uintptr_t Spawner : InstancesOf("ReaperSpawner"))
        {
            if (!Read<uintptr_t>(Spawner + 0x538))
                continue; // Vorlage ohne laufenden Zeitgeber
            *reinterpret_cast<uint8_t*>(Spawner + 0x528) = 1;
            reinterpret_cast<SetTimerFn>(Base + 0x58CC8B0)(Spawner, Minutes, false);
            ++Set;
        }
        Log("Shop: Sensenmann-Zeitgeber an " + std::to_string(Set) + " Spawnern auf " + std::to_string(Minutes * 60.f) + " s gestellt");
    }
    else if (Action == "away")
    {
        Vec To = LocationOf(Pawn);
        To.X += 3000;
        Log(std::string("Shop: Figur ") + (Teleport(Pawn, To) ? "weggestellt" : "nicht weggestellt"));
    }
    else if (Action == "list" || Action == "buy")
    {
        // UShopPanelItem: CostDisplay +0x850 (Preis +0x384), ItemInstance +0x868, aus dem Code von TryBuyItem.
        std::vector<uintptr_t> Offers;
        for (const uintptr_t Offer : InstancesOf("ShopPanelItem"))
            if (Read<uintptr_t>(Offer + 0x868))
                Offers.push_back(Offer);
        if (Action == "list")
        {
            for (size_t i = 0; i < Offers.size(); ++i)
            {
                const uintptr_t Display = Read<uintptr_t>(Offers[i] + 0x850);
                Log("Shop: Angebot " + std::to_string(i) + " " + ItemText(Read<uintptr_t>(Offers[i] + 0x868)) + " fuer " +
                    std::to_string(Display ? Read<int32_t>(Display + 0x384) : -1) + " in " + NameOf(Read<uintptr_t>(Read<uintptr_t>(Offers[i] + 0x3A8) + 0x10)));
            }
            const std::vector<uintptr_t> Items = ItemsOf(LocalInventory());
            for (size_t i = 0; i < Items.size(); ++i)
                Log("Shop: Inventar " + std::to_string(i) + " " + ItemText(Items[i]));
            Log("Shop: " + std::to_string(Offers.size()) + " Angebote, " + std::to_string(Items.size()) + " Items im eigenen Inventar");
            return;
        }
        const uintptr_t Buy = FindObject("TryBuyItem", "ShopPanelItem");
        if (Index < 0 || Index >= static_cast<int>(Offers.size()) || !Buy)
        {
            Log("Shop: Angebot oder TryBuyItem fehlt");
            return;
        }
        const std::string Name = ItemText(Read<uintptr_t>(Offers[Index] + 0x868));
        Call(Offers[Index], Buy, nullptr);
        Log("Shop: TryBuyItem an Angebot " + std::to_string(Index) + " (" + Name + ") gerufen");
    }
    else if (Action == "upgrade")
    {
        const uintptr_t Inventory = LocalInventory();
        const uintptr_t Upgrade = FindObject("UpgradeItems", "InventoryComponent");
        const std::vector<uintptr_t> Items = ItemsOf(Inventory);
        // lager-rezepte-client: "!shop upgrade <a> <b>" legt genau die Items an den Plaetzen a und b der Liste aus "!shop list" zusammen.
        int First = -1, Second = -1;
        const bool Chosen = Space != std::string::npos && sscanf_s(Text.c_str() + Space + 1, "%d %d", &First, &Second) == 2;
        for (size_t a = 0; Upgrade && a < Items.size(); ++a)
            for (size_t b = a + 1; b < Items.size(); ++b)
            {
                if (Chosen && (static_cast<int>(a) != (std::min)(First, Second) || static_cast<int>(b) != (std::max)(First, Second)))
                    continue;
                const uintptr_t Data = Read<uintptr_t>(Items[a] + 0xE0), Rarity = Read<uintptr_t>(Items[a] + 0x118);
                const uintptr_t Next = Rarity ? Read<uintptr_t>(Rarity + 0x58) : 0; // URarity.NextUpgradableRarity
                if (!Data || !Next || Data != Read<uintptr_t>(Items[b] + 0xE0) || Rarity != Read<uintptr_t>(Items[b] + 0x118))
                    continue;
                uintptr_t Inputs[2]{Items[a], Items[b]};
                struct
                {
                    uintptr_t* Data;
                    int32_t Count, Max;
                    uintptr_t Output, Rarity;
                    bool FlagAsNew;
                    uint8_t Pad[3];
                    int32_t Position;
                    uintptr_t Result;
                } Params{Inputs, 2, 2, Data, Next, true, {}, -1, 0};
                static_assert(sizeof(Params) == 0x30);
                Call(Inventory, Upgrade, &Params);
                Log("Shop: UpgradeItems mit zweimal " + NameOf(Data) + " zu " + NameOf(Next) + ", Ausgabe " + (Params.Result ? "ja" : "nein"));
                return;
            }
        Log("Shop: keine zwei gleichen aufwertbaren Items im eigenen Inventar");
    }
    else if (Action == "recipes" || Action == "craft" || Action == "bench")
    {
        // Testhilfe (lager-rezepte-client): "!shop recipes" listet jede DataTable, deren RowStruct "Recipe" im Namen traegt, mit
        // allen Zeilen (Ausgabe, OutputRarityOverride, Zutaten mit Seltenheit). "!shop craft <ItemData>" fuehrt das Rezept mit dieser
        // Ausgabe am eigenen Inventar aus wie die Werkbank im Live-Test am 28.11.2026: UpgradeItems mit den passenden eigenen Items, der
        // Ausgabe und OutputRarityOverride als Seltenheit (null ohne Vorgabe, so stand es im Log des Clients). FRecipeTableRow:
        // OutputItem +0x18, OutputRarityOverride +0x20, RequiredItems +0x28 als TArray von {Item, RequiredRarityOverride} (0x10).
        // UDataTable: RowStruct +0x28, RowMap +0x30 (Elemente 0x18 Byte, Wert bei +8), Anzahl +0x38, Belegungsbits +0x40 oder +0x50.
        // lager-rezepte-client: "!shop craft <ItemData> <a> <b> [<c>]" nimmt als Zutaten genau die Items an diesen Plaetzen der Liste aus
        // "!shop list", ohne sie gegen das Rezept zu pruefen. So laesst sich eine im selben Edit aufgewertete Zutat oder eine andere
        // Seltenheit erzwingen. Das Panel der Werkbank prueft selbst; dieser Aufruf zeigt nur, was UpgradeItems und der Host annehmen.
        std::string Wanted = Space == std::string::npos ? std::string{} : Text.substr(Space + 1);
        std::vector<int> Forced;
        if (const size_t NameEnd = Wanted.find(' '); NameEnd != std::string::npos)
        {
            int Places[3]{-1, -1, -1};
            const int Count = sscanf_s(Wanted.c_str() + NameEnd + 1, "%d %d %d", &Places[0], &Places[1], &Places[2]);
            Forced.assign(Places, Places + (std::max)(Count, 0));
            Wanted.resize(NameEnd);
        }
        // "!shop bench <n> <ItemData>" bedient die Werkbank des Spiels selbst am Inventar-Panel n (aus "!shop panels"), ohne Eingaben:
        // RecipePanel.DisplayRecipe mit der Zeile des Rezepts, InventoryPanel.FillRecipePanelWithIngredients (der Knopf "automatisch
        // fuellen") und InventoryPanel.ConfirmAllStagedIngredients (Fertigen). Anders als "craft" waehlt und prueft hier das Spiel die
        // Zutaten; so zeigt sich, was die Werkbank annimmt, etwa eine hoehere Seltenheit als im Rezept.
        int BenchPanel = -1;
        if (Action == "bench")
        {
            char Name[128]{};
            const std::string Raw = Space == std::string::npos ? std::string{} : Text.substr(Space + 1);
            if (sscanf_s(Raw.c_str(), "%d %127s", &BenchPanel, Name, static_cast<unsigned>(sizeof(Name))) != 2)
            {
                Log("Shop: bench braucht <Panel> <ItemData>");
                return;
            }
            Wanted = Name;
            Forced.clear();
        }
        struct Row
        {
            std::string Table;
            uintptr_t Output = 0, Rarity = 0;
            std::vector<std::pair<uintptr_t, uintptr_t>> Required;
            uintptr_t Entry = 0;
        };
        std::vector<Row> Rows;
        for (const uintptr_t Table : InstancesOf("DataTable", 0x10))
        {
            const std::string Struct = NameOf(Read<uintptr_t>(Table + 0x28));
            if (Struct.find("Recipe") == std::string::npos)
                continue;
            const uintptr_t Data = Read<uintptr_t>(Table + 0x30);
            const int32_t Count = Read<int32_t>(Table + 0x38);
            const bool Holes = Read<int32_t>(Table + 0x64) != 0;
            const uintptr_t Bits = Read<uintptr_t>(Table + 0x50) ? Read<uintptr_t>(Table + 0x50) : Table + 0x40;
            int32_t Used = 0;
            for (int32_t r = 0; Data && r < Count && r < 1024; ++r)
            {
                if (Holes && !((Read<uint32_t>(Bits + 4 * (r / 32)) >> (r % 32)) & 1))
                    continue;
                const uintptr_t Entry = Read<uintptr_t>(Data + 0x18 * r + 8);
                if (!Entry)
                    continue;
                Row Next{NameOf(Table), Read<uintptr_t>(Entry + 0x18), Read<uintptr_t>(Entry + 0x20), {}, Entry};
                const uintptr_t Required = Read<uintptr_t>(Entry + 0x28);
                const int32_t Needed = Read<int32_t>(Entry + 0x30);
                for (int32_t n = 0; Required && n < Needed && n < 16; ++n)
                    Next.Required.push_back({Read<uintptr_t>(Required + 0x10 * n), Read<uintptr_t>(Required + 0x10 * n + 8)});
                ++Used;
                Rows.push_back(std::move(Next));
            }
            Log("Shop: Tabelle " + NameOf(Table) + " (" + Struct + "), " + std::to_string(Count) + " Plaetze, " + std::to_string(Used) + " Zeilen");
        }
        const auto Name = [](uintptr_t Object) { return Object ? NameOf(Object) : std::string("-"); };
        if (Action == "recipes")
        {
            for (size_t i = 0; i < Rows.size(); ++i)
            {
                std::string Line = "Shop: Rezept " + std::to_string(i) + " " + Name(Rows[i].Output) + " " + Name(Rows[i].Rarity) + " aus";
                for (const auto& [Item, Rarity] : Rows[i].Required)
                    Line += " " + Name(Item) + "/" + Name(Rarity);
                Log(Line + " (" + Rows[i].Table + ")");
            }
            Log("Shop: " + std::to_string(Rows.size()) + " Rezepte");
            return;
        }
        const uintptr_t Upgrade = FindObject("UpgradeItems", "InventoryComponent");
        const uintptr_t Inventory = LocalInventory();
        const std::vector<uintptr_t> Items = ItemsOf(Inventory);
        if (Action == "bench")
        {
            std::vector<uintptr_t> Panels;
            for (const uintptr_t Panel : InstancesOf("InventoryPanel"))
                if (Read<uintptr_t>(Panel + 0x370) == Inventory)
                    Panels.push_back(Panel);
            const uintptr_t GetPanel = FindObject("GetRecipePanel", "InventoryPanel"), Display = FindObject("DisplayRecipe", "RecipePanel");
            const uintptr_t Fill = FindObject("FillRecipePanelWithIngredients", "InventoryPanel");
            const uintptr_t Confirm = FindObject("ConfirmAllStagedIngredients", "InventoryPanel");
            const Row* Recipe = nullptr;
            for (const Row& Next : Rows)
                if (!Recipe && Next.Output && NameOf(Next.Output) == Wanted)
                    Recipe = &Next;
            if (BenchPanel < 0 || BenchPanel >= static_cast<int>(Panels.size()) || !GetPanel || !Display || !Fill || !Confirm || !Recipe)
            {
                Log("Shop: bench: Panel, Rezept oder Funktion fehlt");
                return;
            }
            uintptr_t RecipePanel = 0;
            Call(Panels[BenchPanel], GetPanel, &RecipePanel);
            if (!RecipePanel)
            {
                Log("Shop: bench: Panel hat kein Rezept-Panel");
                return;
            }
            // FRecipeTableRow als Wert (0x40 Byte): Kopie der Tabellenzeile, das Spiel kopiert sie in das Panel.
            uint8_t Entry[0x40];
            for (size_t i = 0; i < sizeof(Entry); i += 8)
                *reinterpret_cast<uintptr_t*>(Entry + i) = Read<uintptr_t>(Recipe->Entry + i);
            Call(RecipePanel, Display, Entry);
            Call(Panels[BenchPanel], Fill, nullptr);
            Call(Panels[BenchPanel], Confirm, nullptr);
            const std::vector<uintptr_t> After = ItemsOf(Inventory);
            std::string Made = "nichts";
            for (const uintptr_t Item : After)
                if (std::find(Items.begin(), Items.end(), Item) == Items.end())
                    Made = ItemText(Item);
            Log("Shop: Werkbank des Spiels fuer " + Wanted + " an Panel " + std::to_string(BenchPanel) + ", " + std::to_string(Items.size()) + " Items vorher, " +
                std::to_string(After.size()) + " danach, neu: " + Made);
            return;
        }
        for (const Row& Recipe : Rows)
        {
            if (!Recipe.Output || NameOf(Recipe.Output) != Wanted)
                continue;
            std::vector<uintptr_t> Inputs;
            for (const int Place : Forced)
                if (Place >= 0 && Place < static_cast<int>(Items.size()))
                    Inputs.push_back(Items[Place]);
            for (const auto& [Item, Rarity] : Forced.empty() ? Recipe.Required : decltype(Recipe.Required){})
                for (const uintptr_t Own : Items)
                    if (Read<uintptr_t>(Own + 0xE0) == Item && (!Rarity || Read<uintptr_t>(Own + 0x118) == Rarity) &&
                        std::find(Inputs.begin(), Inputs.end(), Own) == Inputs.end())
                    {
                        Inputs.push_back(Own);
                        break;
                    }
            if (Inputs.size() != Recipe.Required.size() || !Upgrade)
            {
                Log("Shop: Rezept " + Wanted + ": " + std::to_string(Inputs.size()) + " von " + std::to_string(Recipe.Required.size()) +
                    " Zutaten im eigenen Inventar");
                continue;
            }
            std::string Used;
            for (const uintptr_t Input : Inputs)
                Used += " " + ItemText(Input);
            struct
            {
                uintptr_t* Data;
                int32_t Count, Max;
                uintptr_t Output, Rarity;
                bool FlagAsNew;
                uint8_t Pad[3];
                int32_t Position;
                uintptr_t Result;
            } Params{Inputs.data(), static_cast<int32_t>(Inputs.size()), static_cast<int32_t>(Inputs.size()), Recipe.Output, Recipe.Rarity, true, {}, -1, 0};
            static_assert(sizeof(Params) == 0x30);
            Call(Inventory, Upgrade, &Params);
            Log("Shop: UpgradeItems fuer Rezept " + Wanted + " mit Seltenheit " + Name(Recipe.Rarity) + " aus" + Used + ", Ausgabe " +
                (Params.Result ? ItemText(Params.Result) : std::string("nein")));
            return;
        }
        Log("Shop: kein ausfuehrbares Rezept mit Ausgabe " + Wanted);
    }
    else if (Action == "pivot")
    {
        // Testhilfe (lager-edit-stabil): "!shop pivot <x> <y>" ruft SetZeroPivotTile am ersten eigenen Item ausserhalb des Rucksacks, wie das
        // Panel beim Ziehen. Waehrend einer Bearbeitung laeuft der Aufruf in der Mod lokal.
        const uintptr_t Inventory = LocalInventory();
        const uintptr_t SetPivot = FindObject("SetZeroPivotTile", "InventoryItemInstance");
        int32_t Pivot[2]{0, 0};
        if (Space != std::string::npos)
            sscanf_s(Text.c_str() + Space + 1, "%d %d", &Pivot[0], &Pivot[1]);
        for (const uintptr_t Item : SetPivot ? ItemsOf(Inventory) : std::vector<uintptr_t>{})
        {
            if (Read<uint8_t>(Item + 0x180)) // UInventoryItemInstance.IsInBackpack
                continue;
            const int32_t OldX = Read<int32_t>(Item + 0x28), OldY = Read<int32_t>(Item + 0x2C);
            Call(Item, SetPivot, Pivot);
            Log("Shop: Pivot von " + NameOf(Read<uintptr_t>(Item + 0xE0)) + " (" + std::to_string(OldX) + ", " + std::to_string(OldY) + ") zu (" +
                std::to_string(Read<int32_t>(Item + 0x28)) + ", " + std::to_string(Read<int32_t>(Item + 0x2C)) + ")");
            return;
        }
        Log("Shop: kein Item ausserhalb des Rucksacks");
    }
    else if (Action == "repair")
    {
        // Testhilfe (lager-edit-stabil): wie ItemRepresentation.ConfirmRepair. Erstes kaputtes Item des eigenen Inventars, Preis aus
        // GetDynamicRepairPrice, bei zu wenig Schrott nichts (nativ blinkt der Knopf rot), sonst AddAmount(-Preis) lokal und RepairItem.
        const uintptr_t Inventory = LocalInventory();
        const uintptr_t World = Read<uintptr_t>(Base + kGWorld);
        const uintptr_t State = World ? Read<uintptr_t>(World + kWorldGameState) : 0;
        const uintptr_t Wallet = State ? Read<uintptr_t>(State + 0x3C0) : 0;
        const uintptr_t Price = FindObject("GetDynamicRepairPrice", "InventoryItemInstance"), Repair = FindObject("RepairItem", "InventoryComponent");
        const uintptr_t Add = FindObject("AddAmount", "AbstractCurrency");
        if (!Inventory || !Wallet || !Price || !Repair || !Add)
        {
            Log("Shop: Reparatur nicht moeglich (Inventar, Konto oder Funktion fehlt)");
            return;
        }
        // lager-rezepte-client: "!shop repair <n>" repariert genau das Item am Platz n der Liste aus "!shop list".
        const std::vector<uintptr_t> Own = ItemsOf(Inventory);
        for (size_t At = 0; At < Own.size(); ++At)
        {
            const uintptr_t Item = Own[At];
            if (!Read<uint8_t>(Item + 0x110) || (Index >= 0 && Space != std::string::npos && static_cast<int>(At) != Index)) // UInventoryItemInstance.Broken
                continue;
            struct
            {
                uintptr_t World;
                int32_t ReturnValue;
                uint8_t Pad[4];
            } Cost{World, -1, {}};
            Call(Item, Price, &Cost);
            const int32_t Have = Read<int32_t>(Wallet + 0x100);
            if (Cost.ReturnValue < 0 || Have < Cost.ReturnValue)
            {
                Log("Shop: Reparatur von " + NameOf(Read<uintptr_t>(Item + 0xE0)) + " fuer " + std::to_string(Cost.ReturnValue) + " bei Schrott " +
                    std::to_string(Have) + " nicht moeglich");
                return;
            }
            int32_t Delta = -Cost.ReturnValue;
            Call(Wallet, Add, &Delta);
            uintptr_t Params = Item;
            Call(Inventory, Repair, &Params);
            Log("Shop: " + NameOf(Read<uintptr_t>(Item + 0xE0)) + " repariert fuer " + std::to_string(Cost.ReturnValue) + ", Schrott " +
                std::to_string(Read<int32_t>(Wallet + 0x100)));
            return;
        }
        Log("Shop: kein kaputtes Item im eigenen Inventar");
    }
    else if (Action == "sell")
    {
        // Testhilfe (aufwertung-verkauf): wie ItemRepresentation.ConfirmSell. "!shop sell <n>" verkauft das n-te Item der Liste aus
        // "!shop list", negativ von hinten (-1 = zuletzt hinzugekommen, etwa die Ausgabe einer Aufwertung). Preis aus GetDynamicSellPrice,
        // AddAmount(+Preis) lokal, dann UInventoryComponent::HandleItemSold (nur Build 26786272: 0x596E480); beim Client faengt die Mod es ab.
        const uintptr_t Inventory = LocalInventory();
        const uintptr_t World = Read<uintptr_t>(Base + kGWorld);
        const uintptr_t State = World ? Read<uintptr_t>(World + kWorldGameState) : 0;
        const uintptr_t Wallet = State ? Read<uintptr_t>(State + 0x3C0) : 0;
        const uintptr_t Price = FindObject("GetDynamicSellPrice", "InventoryItemInstance"), Add = FindObject("AddAmount", "AbstractCurrency");
        const std::vector<uintptr_t> Items = ItemsOf(Inventory);
        const int Count = static_cast<int>(Items.size());
        const int At = Index < 0 ? Count + Index : Index;
        if (!Inventory || !Wallet || !Price || !Add || At < 0 || At >= Count)
        {
            Log("Shop: Verkauf nicht moeglich (Inventar, Konto, Funktion oder Platz fehlt)");
            return;
        }
        const uintptr_t Item = Items[At];
        const std::string Name = ItemText(Item);
        int32_t Sell = -1;
        Call(Item, Price, &Sell);
        if (Sell > 0)
            Call(Wallet, Add, &Sell);
        reinterpret_cast<void(__fastcall*)(uintptr_t, uintptr_t)>(Base + 0x596E480)(Inventory, Item);
        Log("Shop: " + Name + " (Platz " + std::to_string(At) + ") verkauft fuer " + std::to_string(Sell) + ", Schrott " +
            std::to_string(Read<int32_t>(Wallet + 0x100)));
    }
    else if (Action == "panels" || Action == "confirm")
    {
        // Inventar-Panels zum eigenen Inventar (UInventoryPanel.Inventory +0x370). "confirm <n>" ruft HandleConfirmButton nur an
        // diesem einen Panel: An einer unbenutzten Instanz stuerzt die Funktion ab (im Test gesehen).
        const uintptr_t Inventory = LocalInventory();
        std::vector<uintptr_t> Panels;
        for (const uintptr_t Panel : InstancesOf("InventoryPanel"))
            if (Read<uintptr_t>(Panel + 0x370) == Inventory)
                Panels.push_back(Panel);
        if (Action == "panels")
        {
            for (size_t i = 0; i < Panels.size(); ++i)
            {
                char Address[32];
                sprintf_s(Address, "%llx", static_cast<unsigned long long>(Panels[i]));
                const uintptr_t Container = Read<uintptr_t>(Panels[i] + 0x330);
                // aufwertung-verkauf: die ganze Outer-Kette (UObject.Outer +0x20), damit das Panel im Lager (WI_BusScreen_C) oder beim
                // Haendler (WI_MerchantPanel_C) ohne Speicherlesen von aussen zu erkennen ist.
                std::string Chain;
                for (uintptr_t Outer = Read<uintptr_t>(Panels[i] + 0x20), Depth = 0; Outer && Depth < 6; Outer = Read<uintptr_t>(Outer + 0x20), ++Depth)
                    Chain += (Chain.empty() ? "" : " < ") + NameOf(Outer);
                Log("Shop: Panel " + std::to_string(i) + " " + Address + " " + Chain + ", Container " +
                    (Container ? (Read<uint8_t>(Container + 0x328) ? "offen" : "zu") : "fehlt") + ", Drag " +
                    std::to_string(Read<uint8_t>(Panels[i] + 0x788)));
            }
            Log("Shop: " + std::to_string(Panels.size()) + " Inventar-Panels zum eigenen Inventar");
            // Haendler-Panels: sichtbar (UWidget.IsVisible), im Viewport, Rabattgrenzen (UShopPanel.DiscountChance +0x3D8,
            // MinDiscountIfDiscounted +0x3DC, MaxDiscountIfDiscounted +0x3E0, Offsets aus dem SDK von 26187885, darum nur Diagnose).
            const uintptr_t Visible = FindObject("IsVisible", "Widget"), InViewport = FindObject("IsInViewport", "UserWidget");
            for (const uintptr_t Shop : InstancesOf("ShopPanel"))
            {
                uint8_t Shown[8]{}, Viewport[8]{};
                if (Visible)
                    Call(Shop, Visible, Shown);
                if (InViewport)
                    Call(Shop, InViewport, Viewport);
                Log("Shop: " + NameOf(Read<uintptr_t>(Shop + 0x10)) + " sichtbar " + std::to_string(Shown[0]) + ", im Viewport " +
                    std::to_string(Viewport[0]) + ", Rabatt Chance " + std::to_string(Read<float>(Shop + 0x3D8)) + " von " +
                    std::to_string(Read<float>(Shop + 0x3DC)) + " bis " + std::to_string(Read<float>(Shop + 0x3E0)));
            }
            return;
        }
        const uintptr_t Confirm = FindObject("HandleConfirmButton", "InventoryPanel");
        if (Index < 0 || Index >= static_cast<int>(Panels.size()) || !Confirm)
        {
            Log("Shop: Panel oder HandleConfirmButton fehlt");
            return;
        }
        Call(Panels[Index], Confirm, nullptr);
        Log("Shop: HandleConfirmButton an Panel " + std::to_string(Index) + " gerufen");
    }
    else if (Action == "click")
    {
        // "!shop click <Name>": UDefaultFocusableButton.OnButtonClicked an jedem sichtbaren Knopf mit diesem Objektnamen, etwa
        // ContinueButton in der Rundenuebersicht. Sichtbar ueber UWidget.IsVisible.
        const std::string Name = Space == std::string::npos ? std::string{} : Text.substr(Space + 1);
        const uintptr_t Clicked = FindObject("OnButtonClicked", "DefaultFocusableButton"), Visible = FindObject("IsVisible", "Widget");
        int Pressed = 0;
        for (const uintptr_t Button : InstancesOf("DefaultFocusableButton"))
        {
            if (!Clicked || !Visible || NameOf(Button) != Name)
                continue;
            uint8_t Shown[8]{};
            Call(Button, Visible, Shown);
            if (!Shown[0])
                continue;
            uint8_t Params[0x40]{};
            Call(Button, Clicked, Params);
            ++Pressed;
        }
        Log("Shop: Knopf " + Name + " an " + std::to_string(Pressed) + " sichtbaren Instanzen gedrueckt");
    }
    else if (Action == "press")
    {
        // "!shop press <n>": das eigene Klick-Ereignis des Angebots n (WI_MerchantPanel_BuyableItem_C), also der Weg des Knopfs im
        // Spiel samt allem, was sein Blueprint davor und danach tut.
        std::vector<uintptr_t> Offers;
        for (const uintptr_t Offer : InstancesOf("ShopPanelItem"))
            if (Read<uintptr_t>(Offer + 0x868))
                Offers.push_back(Offer);
        if (Index < 0 || Index >= static_cast<int>(Offers.size()))
        {
            Log("Shop: Angebot fehlt");
            return;
        }
        static const char* const Events[] = {
            "BndEvt__WI_MerchantPanel_BuyableItem_ButtonComponent_K2Node_ComponentBoundEvent_0_OnButtonClickedEvent__DelegateSignature",
            "OnClickResponse_Event"};
        uintptr_t Function = 0;
        const char* Used = "";
        for (const char* Event : Events)
            for (uintptr_t Class = Read<uintptr_t>(Offers[Index] + 0x10); Class && !Function; Class = Read<uintptr_t>(Class + 0x40))
                if ((Function = FindObject(Event, NameOf(Class).c_str())) != 0)
                    Used = Event;
        if (!Function)
        {
            Log("Shop: Klick-Ereignis des Angebots nicht gefunden");
            return;
        }
        const std::string Name = ItemText(Read<uintptr_t>(Offers[Index] + 0x868));
        uint8_t Params[0x100]{};
        Call(Offers[Index], Function, Params);
        Log("Shop: " + std::string(Used).substr(0, 40) + " an Angebot " + std::to_string(Index) + " (" + Name + ") gerufen");
    }
    else if (Action == "call")
    {
        // "!shop call <Klasse> <Funktion>": parameterlose UFunction an jeder lebenden Instanz der Klasse, etwa der Zurueck-Knopf des
        // Haendler-Panels. Die Funktion wird in der Klasse der Instanz und ihren Oberklassen gesucht.
        const size_t Second = Space == std::string::npos ? std::string::npos : Text.find(' ', Space + 1);
        if (Second == std::string::npos)
        {
            Log("Shop: call braucht Klasse und Funktion");
            return;
        }
        const std::string ClassName = Text.substr(Space + 1, Second - Space - 1), FunctionName = Text.substr(Second + 1);
        int Called = 0;
        for (const uintptr_t Object : InstancesOf(ClassName.c_str()))
        {
            uintptr_t Function = 0;
            for (uintptr_t Class = Read<uintptr_t>(Object + 0x10); Class && !Function; Class = Read<uintptr_t>(Class + 0x40))
                Function = FindObject(FunctionName.c_str(), NameOf(Class).c_str());
            if (!Function)
                continue;
            uint8_t Params[0x100]{};
            Call(Object, Function, Params);
            ++Called;
        }
        Log("Shop: " + ClassName + "." + FunctionName + " an " + std::to_string(Called) + " Instanzen gerufen");
    }
    else if (Action == "callat")
    {
        // "!shop callat <n> <Klasse> <Funktion>": wie call, aber nur an der n-ten lebenden Instanz (Reihenfolge von GObjects), etwa
        // OnChoose an einem Knoten der Routenkarte (labyrinth-event-client).
        const size_t Second = Space == std::string::npos ? std::string::npos : Text.find(' ', Space + 1);
        const size_t Third = Second == std::string::npos ? std::string::npos : Text.find(' ', Second + 1);
        if (Third == std::string::npos)
        {
            Log("Shop: callat braucht Index, Klasse und Funktion");
            return;
        }
        const std::string ClassName = Text.substr(Second + 1, Third - Second - 1), FunctionName = Text.substr(Third + 1);
        const std::vector<uintptr_t> Objects = InstancesOf(ClassName.c_str());
        if (Index < 0 || Index >= static_cast<int>(Objects.size()))
        {
            Log("Shop: callat Index " + std::to_string(Index) + " ausserhalb von " + std::to_string(Objects.size()));
            return;
        }
        uintptr_t Function = 0;
        for (uintptr_t Class = Read<uintptr_t>(Objects[Index] + 0x10); Class && !Function; Class = Read<uintptr_t>(Class + 0x40))
            Function = FindObject(FunctionName.c_str(), NameOf(Class).c_str());
        if (!Function)
        {
            Log("Shop: " + FunctionName + " an " + ClassName + " nicht gefunden");
            return;
        }
        uint8_t Params[0x100]{};
        Call(Objects[Index], Function, Params);
        Log("Shop: " + ClassName + "." + FunctionName + " an Instanz " + std::to_string(Index) + " gerufen");
    }
    else if (Action == "copy")
    {
        // Testhilfe (opt-kopierladen): "!shop copy <ItemData>" bedient das offene Kopierladen-Panel (WI_CopyShopPanel_C) ueber die
        // Ereignisse von Knopf und Klick. Wartet das Panel noch nicht auf eine Auswahl, drueckt es "Item auswaehlen" (Befehl danach
        // wiederholen), sonst TriggerClickEvent am Bild des ersten eigenen Items mit diesen Daten und dann "Item kopieren". UCopyShopPanel:
        // InventoryPanel +0x368, ItemToCopy +0x388, Preis +0x398 (aus dem Code von SetPriceForItem), WaitingForItemSelection +0x3A8;
        // UItemRepresentation: ItemInstance +0xA38,
        // InventoryComponent +0xA50, ParentInventoryPanel +0xB40. Vorher die Figur auf den POI stellen ("!shop go 0" oder "!shop to") und den
        // Dialog weiterschalten ("!shop call WBP_DialogOverlayWidget_C StopCurrentSpeech").
        const std::string DataName = Space == std::string::npos ? std::string{} : Text.substr(Space + 1);
        const std::vector<uintptr_t> Panels = InstancesOf("CopyShopPanel");
        const uintptr_t Inventory = LocalInventory();
        if (Panels.empty() || !Inventory)
        {
            Log("Shop: kein Kopierladen-Panel oder kein eigenes Inventar");
            return;
        }
        const uintptr_t Panel = Panels.front();
        const auto Event = [&](const char* Name)
        {
            uintptr_t Function = 0;
            for (uintptr_t Class = Read<uintptr_t>(Panel + 0x10); Class && !Function; Class = Read<uintptr_t>(Class + 0x40))
                Function = FindObject(Name, NameOf(Class).c_str());
            uint8_t Params[0x40]{};
            if (Function)
                Call(Panel, Function, Params);
            return Function != 0;
        };
        uintptr_t Picked = 0;
        for (const uintptr_t Rep : InstancesOf("ItemRepresentation"))
        {
            const uintptr_t Item = Read<uintptr_t>(Rep + 0xA38);
            if (!Picked && Item && Read<uintptr_t>(Rep + 0xA50) == Inventory && Read<uintptr_t>(Rep + 0xB40) == Read<uintptr_t>(Panel + 0x368) &&
                NameOf(Read<uintptr_t>(Item + 0xE0)) == DataName)
                Picked = Rep;
        }
        if (!Picked || !Read<uint8_t>(Panel + 0x3A8))
        {
            const bool Opened = Event("BndEvt__WI_CopyShopPanel_SelectItemButton_K2Node_ComponentBoundEvent_0_OnClickResponse__DelegateSignature");
            Log(std::string("Shop: ") + DataName + (Picked ? "" : " nicht im Auswahl-Panel,") + " Auswahl " +
                (Opened ? "geoeffnet, Befehl wiederholen" : "nicht gefunden"));
            return;
        }
        const uintptr_t Click = FindObject("TriggerClickEvent", "ItemRepresentation");
        if (Click)
            Call(Picked, Click, nullptr);
        const uintptr_t Chosen = Read<uintptr_t>(Panel + 0x388);
        Log("Shop: Kopie von " + (Chosen ? ItemText(Chosen) : std::string("nichts")) + " fuer " + std::to_string(Read<int32_t>(Panel + 0x398)));
        if (!Chosen)
            return;
        Log(std::string("Shop: Item kopieren ") +
            (Event("BndEvt__WI_CopyShopPanel_CopyItemButton_K2Node_ComponentBoundEvent_2_OnClickResponse__DelegateSignature") ? "gedrueckt" : "nicht gefunden"));
    }
    else if (Action == "influence")
    {
        // Testhilfe (opt-waffen-hover): "!shop influence <ItemData>" macht ohne Maus, was das Ueberfahren eines Rucksack-Items im Panel
        // tut. Erst InventoryEffectHelperLibrary.GetItemsThatEffectItem(Item, eigenes Inventar), die Liste, aus der das Panel hervorhebt,
        // dann an jedem Inventar-Panel zum eigenen Inventar TryGetItemRepresentation und ShowItemsThatInfluenceItem(Rep, true, false),
        // die native Hover-Funktion. Ohne Namen nimmt es alles zurueck (RemoveSelectedPreview(true, true)).
        const std::string DataName = Space == std::string::npos ? std::string{} : Text.substr(Space + 1);
        const uintptr_t Inventory = LocalInventory();
        std::vector<uintptr_t> Panels;
        for (const uintptr_t Panel : InstancesOf("InventoryPanel"))
            if (Read<uintptr_t>(Panel + 0x370) == Inventory)
                Panels.push_back(Panel);
        if (DataName.empty())
        {
            if (const uintptr_t Remove = FindObject("RemoveSelectedPreview", "InventoryPanel"))
                for (const uintptr_t Panel : Panels)
                {
                    uint8_t Both[2]{1, 1};
                    Call(Panel, Remove, Both);
                }
            Log("Shop: Hervorhebung an " + std::to_string(Panels.size()) + " Panels zurueckgenommen");
            return;
        }
        uintptr_t Item = 0;
        for (const uintptr_t Candidate : ItemsOf(Inventory))
            if (!Item && NameOf(Read<uintptr_t>(Candidate + 0xE0)) == DataName && Read<uint8_t>(Candidate + 0x180))
                Item = Candidate;
        const uintptr_t Effecting = FindObject("GetItemsThatEffectItem", "InventoryEffectHelperLibrary");
        const uintptr_t Library = FindObject("Default__InventoryEffectHelperLibrary", nullptr);
        const uintptr_t TryGet = FindObject("TryGetItemRepresentation", "InventoryPanel");
        const uintptr_t Show = FindObject("ShowItemsThatInfluenceItem", "InventoryPanel");
        if (!Item || !Effecting || !Library || !TryGet || !Show)
        {
            Log("Shop: " + DataName + " nicht im eigenen Rucksack oder Funktion fehlt");
            return;
        }
        struct
        {
            uintptr_t Item, Inventory, Data;
            int32_t Count, Max;
        } List{Item, Inventory, 0, 0, 0};
        Call(Library, Effecting, &List);
        std::string Names;
        for (int32_t i = 0; i < List.Count && i < 32; ++i)
            Names += (Names.empty() ? "" : ", ") + ItemText(Read<uintptr_t>(List.Data + 8 * i));
        Log("Shop: GetItemsThatEffectItem(" + DataName + ") " + std::to_string(List.Count) + ": " + Names);
        for (size_t i = 0; i < Panels.size(); ++i)
        {
            struct
            {
                uintptr_t Item, Representation;
                uint8_t ReturnValue, Pad[7];
            } Found{Item, 0, 0, {}};
            Call(Panels[i], TryGet, &Found);
            if (!Found.ReturnValue || !Found.Representation)
            {
                Log("Shop: Panel " + std::to_string(i) + " ohne Darstellung fuer " + DataName);
                continue;
            }
            struct
            {
                uintptr_t Representation;
                uint8_t HideIrrelevant, Additive, ReturnValue, Pad[5];
            } Hover{Found.Representation, 1, 0, 0, {}};
            Call(Panels[i], Show, &Hover);
            Log("Shop: Panel " + std::to_string(i) + " ShowItemsThatInfluenceItem(" + DataName + ") " + std::to_string(Hover.ReturnValue));
        }
    }
    else if (Action == "hands")
    {
        // Testhilfe (client-roboterarm): "!shop hands" liest fuer die eigene Figur, was das Panel fuer die Haende sieht:
        // InventoryEffectHelperLibrary.GetFreeHands, dazu ExtraHands und OccupiedHands (UDDCharacterAttributeSet +0x100/+0x110,
        // aktueller Wert +0xC) des eigenen PlayerState. Schreibt nichts.
        const uintptr_t Free = FindObject("GetFreeHands", "InventoryEffectHelperLibrary");
        const uintptr_t Library = FindObject("Default__InventoryEffectHelperLibrary", nullptr);
        const uintptr_t State = Controller ? Read<uintptr_t>(Controller + 0x2B0) : 0;
        uintptr_t Set = 0;
        for (const uintptr_t Object : InstancesOf("DDCharacterAttributeSet", 0x30))
            if (State && Read<uintptr_t>(Object + 0x20) == State)
                Set = Object;
        struct
        {
            uintptr_t Character;
            int32_t ReturnValue;
            uint8_t Pad[4];
        } Params{Pawn, -1, {}};
        if (Free && Library && Pawn)
            Call(Library, Free, &Params);
        Log("Shop: Haende frei " + std::to_string(Params.ReturnValue) + ", ExtraHands " + (Set ? std::to_string(Read<float>(Set + 0x10C)) : std::string("?")) +
            ", OccupiedHands " + (Set ? std::to_string(Read<float>(Set + 0x11C)) : std::string("?")));
        // opt-haende-vorschau-items: je Inventar der Welt (Outer = PlayerState) und je Rucksack-Item mit Haenden:
        // GetHandsRequiredForItem (normal, IgnoreModifier, IgnoreHandRequirementBuff), GetUnmodifiedHandsRequiredForItemRef und der Abzug
        // des HandReductionTileSubsystem fuer die Felder des Items, dazu Abzug je belegtem Feld != 0. Ruft nur lesende Funktionen.
        const uintptr_t Required = FindObject("GetHandsRequiredForItem", "InventoryEffectHelperLibrary");
        const uintptr_t Unmodified = FindObject("GetUnmodifiedHandsRequiredForItemRef", "InventoryEffectHelperLibrary");
        const uintptr_t ForTiles = FindObject("GetReductionForTiles", "HandReductionTileSubsystem");
        const std::vector<uintptr_t> Subsystems = InstancesOf("HandReductionTileSubsystem");
        Log("Shop: HandReductionTileSubsystem " + std::to_string(Subsystems.size()) + " Instanz(en)");
        struct Array
        {
            uintptr_t Data;
            int32_t Count, Max;
        };
        struct Coord
        {
            int32_t X, Y;
        };
        for (const uintptr_t Inventory : InstancesOf("InventoryComponent"))
        {
            const uintptr_t Owner = Read<uintptr_t>(Inventory + 0x20);
            if (!Read<int32_t>(Inventory + 0x108) && !Read<int32_t>(Inventory + 0x128))
                continue;
            // Figur: DDCharacter, dessen PlayerState (APawn +0x2C8) der Outer des Inventars ist.
            uintptr_t Character = 0;
            for (const uintptr_t Object : InstancesOf("DDCharacter", 0x30))
                if (Owner && Read<uintptr_t>(Object + 0x2C8) == Owner)
                    Character = Object;
            uintptr_t OwnerSet = 0;
            for (const uintptr_t Object : InstancesOf("DDCharacterAttributeSet", 0x30))
                if (Owner && Read<uintptr_t>(Object + 0x20) == Owner)
                    OwnerSet = Object;
            const Array Slots = Read<Array>(Inventory + 0x100);
            Log("Shop: Inventar " + std::to_string(Inventory) + (Inventory == LocalInventory() ? " (eigenes)" : "") + ", Figur " + std::to_string(Character) +
                ", ExtraHands " + (OwnerSet ? std::to_string(Read<float>(OwnerSet + 0x10C)) : std::string("?")) + ", OccupiedHands " +
                (OwnerSet ? std::to_string(Read<float>(OwnerSet + 0x11C)) : std::string("?")) + ", Felder " + std::to_string(Slots.Count));
            const auto Reduction = [&](std::vector<Coord> Tiles)
            {
                int32_t Total = -1;
                for (const uintptr_t Subsystem : Subsystems)
                {
                    struct
                    {
                        uintptr_t Inventory;
                        Array Tiles;
                        int32_t ReturnValue;
                        uint8_t Pad[4];
                    } In{Inventory, {reinterpret_cast<uintptr_t>(Tiles.data()), static_cast<int32_t>(Tiles.size()), static_cast<int32_t>(Tiles.size())}, 0, {}};
                    if (ForTiles)
                        Call(Subsystem, ForTiles, &In);
                    Total = (std::max)(Total, In.ReturnValue);
                }
                return Total;
            };
            std::string Reduced, Free;
            for (int32_t s = 0; s < Slots.Count && s < 512; ++s)
                if (const uintptr_t Slot = Read<uintptr_t>(Slots.Data + 8 * s))
                {
                    const Coord At{Read<int32_t>(Slot + 0x28), Read<int32_t>(Slot + 0x2C)};
                    const std::string Name = " (" + std::to_string(At.X) + "," + std::to_string(At.Y) + ")";
                    if (const int32_t Amount = Reduction({At}); Amount != 0)
                        Reduced += Name + "=" + std::to_string(Amount);
                    if (!Read<uintptr_t>(Slot + 0x30))
                        Free += Name;
                }
            Log("Shop:   Abzug je Feld:" + (Reduced.empty() ? std::string(" keiner") : Reduced) + "; frei:" + Free);
            // Selektorfelder je Rucksack-Item (InventoryEffectHelperLibrary.GetSelectorTilePositions), die goldenen Felder des Panels.
            const uintptr_t Selector = FindObject("GetSelectorTilePositions", "InventoryEffectHelperLibrary");
            for (const uintptr_t Item : ItemsOf(Inventory))
            {
                if (!Selector || !Read<uint8_t>(Item + 0x180))
                    continue;
                struct
                {
                    uintptr_t Item, Inventory;
                    Array ReturnValue;
                } In{Item, Inventory, {}};
                Call(Library, Selector, &In);
                std::string Text;
                for (int32_t t = 0; t < In.ReturnValue.Count && t < 32; ++t)
                    Text += " (" + std::to_string(Read<int32_t>(In.ReturnValue.Data + 8 * t)) + "," + std::to_string(Read<int32_t>(In.ReturnValue.Data + 8 * t + 4)) + ")";
                if (!Text.empty())
                    Log("Shop:   Selektor " + ItemText(Item) + ":" + Text);
            }
            // Buff "Hände ignorieren": BuffType (+0x40, FGameplayTag) am Klassen-Defaultobjekt der Plasmahand-Wirkung, Summe je Item
            // ueber InventoryItemInstance.GetBuffValueSum.
            const uintptr_t BuffDefault = FindObject("Default__BP_Effect_BuffOtherItems_IgnoreHandRequirements_C", nullptr);
            const uintptr_t BuffSum = FindObject("GetBuffValueSum", "InventoryItemInstance");
            const uint64_t BuffTag = BuffDefault ? Read<uint64_t>(BuffDefault + 0x40) : 0;
            for (const uintptr_t Item : ItemsOf(Inventory))
            {
                struct
                {
                    uintptr_t Data;
                    int32_t ReturnValue;
                    uint8_t Pad[4];
                } Base{Read<uintptr_t>(Item + 0xE0), 0, {}};
                if (Unmodified && Base.Data)
                    Call(Library, Unmodified, &Base);
                if (!Read<uint8_t>(Item + 0x180))
                {
                    // Form (ItemData +0xE8, Tiles +0x28) der Items ausserhalb des Rucksacks, fuer "!shop place <ItemData> <x> <y> [Drehung]".
                    const uintptr_t Shape = Read<uintptr_t>(Read<uintptr_t>(Item + 0xE0) + 0xE8);
                    const Array Form = Shape ? Read<Array>(Shape + 0x28) : Array{};
                    std::string Text;
                    for (int32_t t = 0; t < Form.Count && t < 16; ++t)
                        Text += " (" + std::to_string(Read<int32_t>(Form.Data + 8 * t)) + "," + std::to_string(Read<int32_t>(Form.Data + 8 * t + 4)) + ")";
                    Log("Shop:   ausserhalb " + ItemText(Item) + ", ungeaendert " + std::to_string(Base.ReturnValue) + " Haende, Form" + Text);
                    continue;
                }
                if (Base.ReturnValue <= 0)
                    continue;
                struct
                {
                    uint64_t Tag;
                    float ReturnValue;
                    uint8_t Pad[4];
                } Buff{BuffTag, 0, {}};
                if (BuffSum && BuffTag)
                    Call(Item, BuffSum, &Buff);
                Log("Shop:   " + ItemText(Item) + " Buff Haende ignorieren " + std::to_string(Buff.ReturnValue));
                const auto Hands = [&](bool IgnoreModifier, bool IgnoreBuff)
                {
                    struct
                    {
                        uintptr_t Character, Item, Inventory;
                        Array AdditionalSlots;
                        bool IgnoreModifier, IgnoreBuff;
                        uint8_t Pad[2];
                        int32_t ReturnValue;
                    } In{Character, Item, Inventory, {}, IgnoreModifier, IgnoreBuff, {}, -1};
                    static_assert(sizeof(In) == 0x30);
                    if (Required && Library)
                        Call(Library, Required, &In);
                    return In.ReturnValue;
                };
                std::vector<Coord> Tiles;
                for (int32_t s = 0; s < Slots.Count && s < 512; ++s)
                    if (const uintptr_t Slot = Read<uintptr_t>(Slots.Data + 8 * s); Slot && Read<uintptr_t>(Slot + 0x30) == Item)
                        Tiles.push_back({Read<int32_t>(Slot + 0x28), Read<int32_t>(Slot + 0x2C)});
                Log("Shop:   " + ItemText(Item) + " Pivot (" + std::to_string(Read<int32_t>(Item + 0x28)) + "," + std::to_string(Read<int32_t>(Item + 0x2C)) +
                    ") Felder " + std::to_string(Tiles.size()) + ": Haende " + std::to_string(Hands(false, false)) + ", ohne Modifikator " +
                    std::to_string(Hands(true, false)) + ", ohne Buff " + std::to_string(Hands(false, true)) + ", ungeaendert " + std::to_string(Base.ReturnValue) +
                    ", Abzug Felder " + std::to_string(Reduction(Tiles)));
            }
        }
    }
    else if (Action == "choose")
    {
        // Testhilfe (client-roboterarm): "!shop choose <n>" nimmt die n-te Belohnung der offenen Auswahl an, wie das Ablegen im
        // Lager des Panels: UpdateIsReward(false) am n-ten eigenen Item mit IsReward (+0x182). Danach gilt "!shop confirm".
        const uintptr_t Update = FindObject("UpdateIsReward", "InventoryItemInstance");
        int At = 0;
        for (const uintptr_t Item : Update ? ItemsOf(LocalInventory()) : std::vector<uintptr_t>{})
        {
            if (!Read<uint8_t>(Item + 0x182) || At++ != Index)
                continue;
            uint8_t Params[8]{};
            Call(Item, Update, Params);
            Log("Shop: Belohnung " + std::to_string(Index) + " gewaehlt, " + ItemText(Item));
            return;
        }
        Log("Shop: Belohnung " + std::to_string(Index) + " nicht gefunden");
    }
    else if (Action == "place" || Action == "take")
    {
        // Testhilfe (client-roboterarm): "!shop place <ItemData>" legt das erste eigene Item dieser Daten ausserhalb des Rucksacks
        // mit den Aufrufen des Panels in den Rucksack (SetZeroPivotTile, AddToBackpack samt ApplyAddToBackpackEffect,
        // OccupyBackpackSlots), ohne Drehung auf das erste freie passende Feld. "!shop take <ItemData>" nimmt es wieder heraus
        // (UnoccupyBackpackSlots, RemoveFromBackpack mit ForceRemoveAllEffects). Beim Client laufen die Aufrufe wie die des Panels
        // durch die Mod: in einer Bearbeitung lokal, sonst als RPC zum Host. Die Haende-Pruefung des Panels entfaellt dabei.
        // opt-haende-vorschau-items: "!shop place <ItemData> <x> <y> [Drehung]" legt mit Pivot (x, y) statt auf das erste freie Feld,
        // mit Drehung n die Form n-mal um 90 Grad gedreht ((x, y) -> (-y, x), SetTurns(n)).
        std::string DataName = Space == std::string::npos ? std::string{} : Text.substr(Space + 1);
        int32_t Fixed[2]{}, Turns = 0;
        bool HasFixed = false;
        if (const size_t NameEnd = DataName.find(' '); NameEnd != std::string::npos)
        {
            HasFixed = sscanf_s(DataName.c_str() + NameEnd + 1, "%d %d %d", &Fixed[0], &Fixed[1], &Turns) >= 2;
            DataName.resize(NameEnd);
        }
        const uintptr_t Inventory = LocalInventory();
        const bool Place = Action == "place";
        uintptr_t Item = 0;
        for (const uintptr_t Candidate : ItemsOf(Inventory))
            if (!Item && NameOf(Read<uintptr_t>(Candidate + 0xE0)) == DataName && (Read<uint8_t>(Candidate + 0x180) != 0) != Place)
                Item = Candidate;
        const uintptr_t SetPivot = FindObject("SetZeroPivotTile", "InventoryItemInstance"), Add = FindObject("AddToBackpack", "InventoryComponent");
        const uintptr_t Occupy = FindObject("OccupyBackpackSlots", "InventoryComponent");
        const uintptr_t Unoccupy = FindObject("UnoccupyBackpackSlots", "InventoryComponent"), Remove = FindObject("RemoveFromBackpack", "InventoryComponent");
        if (!Item || !SetPivot || !Add || !Occupy || !Unoccupy || !Remove)
        {
            Log("Shop: " + DataName + (Place ? " nicht ausserhalb" : " nicht innerhalb") + " des eigenen Rucksacks oder Funktion fehlt");
            return;
        }
        if (!Place)
        {
            uintptr_t Subject = Item;
            Call(Inventory, Unoccupy, &Subject);
            struct
            {
                uintptr_t Item;
                uint8_t Style, Pad[7];
            } Out{Item, 0, {}};
            Call(Inventory, Remove, &Out);
            Log("Shop: " + DataName + " aus dem Rucksack genommen");
            return;
        }
        struct Array
        {
            uintptr_t Data;
            int32_t Count, Max;
        };
        const Array Slots = Read<Array>(Inventory + 0x100);
        const uintptr_t Shape = Read<uintptr_t>(Read<uintptr_t>(Item + 0xE0) + 0xE8);
        const Array Tiles = Shape ? Read<Array>(Shape + 0x28) : Array{};
        std::vector<std::pair<int32_t, int32_t>> Offsets;
        for (int32_t t = 0; t < Tiles.Count && t < 16; ++t)
        {
            int32_t X = Read<int32_t>(Tiles.Data + 8 * t), Y = Read<int32_t>(Tiles.Data + 8 * t + 4);
            for (int32_t r = 0; r < (Turns % 4 + 4) % 4; ++r)
                std::tie(X, Y) = std::make_pair(-Y, X);
            Offsets.emplace_back(X, Y);
        }
        std::vector<uintptr_t> Target;
        int32_t Pivot[2]{};
        for (int32_t k = 0; k < Slots.Count && Target.empty() && !Offsets.empty() && Tiles.Count <= 16 && (!HasFixed || k == 0); ++k)
        {
            const uintptr_t Start = Read<uintptr_t>(Slots.Data + 8 * k);
            if (!Start)
                continue;
            Pivot[0] = HasFixed ? Fixed[0] : Read<int32_t>(Start + 0x28) - Offsets[0].first;
            Pivot[1] = HasFixed ? Fixed[1] : Read<int32_t>(Start + 0x2C) - Offsets[0].second;
            for (size_t t = 0; t < Offsets.size(); ++t)
            {
                uintptr_t Found = 0;
                for (int32_t s = 0; s < Slots.Count && !Found; ++s)
                    if (const uintptr_t Slot = Read<uintptr_t>(Slots.Data + 8 * s);
                        Slot && Read<int32_t>(Slot + 0x28) == Pivot[0] + Offsets[t].first &&
                        Read<int32_t>(Slot + 0x2C) == Pivot[1] + Offsets[t].second && !Read<uintptr_t>(Slot + 0x30))
                        Found = Slot;
                if (!Found)
                {
                    Target.clear();
                    break;
                }
                Target.push_back(Found);
            }
        }
        if (Target.empty())
        {
            Log("Shop: kein freier Platz fuer " + DataName);
            return;
        }
        Call(Item, SetPivot, Pivot);
        uintptr_t Subject = Item;
        Call(Inventory, Add, &Subject); // ruft ApplyAddToBackpackEffect selbst
        struct
        {
            uintptr_t Item;
            Array Slots;
        } In{Item, {reinterpret_cast<uintptr_t>(Target.data()), static_cast<int32_t>(Target.size()), static_cast<int32_t>(Target.size())}};
        Call(Inventory, Occupy, &In);
        Log("Shop: " + DataName + " wie im Panel in den Rucksack gelegt, Pivot (" + std::to_string(Pivot[0]) + ", " + std::to_string(Pivot[1]) + ")");
    }
    else
        Log("Shop: unbekannt, siehe Kommentar in Cheats.cpp");
}

// Testhilfe (gegner-alle): Host spawnt einen Boss ueber EnemySpawner::SpawnSpecificEnemy, "!boss SpikeBoss [Abstand]".
// Namen der EnemyType-Assets: SpikeBoss, FrankensteinBoss, BlobBallBoss, BallerinaBoss, LazyBoss, HQBoss. Das Asset muss geladen sein,
// sonst vorher "!load <Pfad>". Spawn Abstand (Standard 600) vor der ersten Spielerfigur. Nur beim Host, die Replikation macht das Spiel.
void BossCommand(const std::wstring& Args)
{
    const std::string Text(Args.begin(), Args.end());
    const size_t Space = Text.find(' ');
    const std::string TypeName = Text.substr(0, Space);
    const double Distance = Space == std::string::npos ? 600.0 : atof(Text.c_str() + Space + 1);
    const uintptr_t World = Read<uintptr_t>(Base + kGWorld);
    uintptr_t Type = FindObject(TypeName.c_str(), TypeName.c_str());
    // opt-gegner-indikatoren: auch normale Gegnertypen nach "!load", der Outer eines Assets ist sein Paketpfad.
    if (!Type)
        Type = FindObject(TypeName.c_str(), ("/Game/DDSurvivors/Blueprints/Enemies/Definitions/" + TypeName).c_str());
    if (!Type)
    {
        // Nicht geladen: Pfad aus DA_BossSpawnLookup lesen (BossSpawnInfos +0x28, je 0x68, BossID +0x00, weicher Verweis auf den
        // EnemyType ab +0x20: Paketname, Assetname) und laden. Alle Eintraege landen im Log.
        const uintptr_t Lookup = FindObject("DA_BossSpawnLookup", nullptr);
        const uintptr_t Entries = Lookup ? Read<uintptr_t>(Lookup + 0x28) : 0;
        const int32_t EntryCount = Lookup ? Read<int32_t>(Lookup + 0x30) : 0;
        Log("Boss: Lookup " + std::string(Lookup ? "gefunden" : "fehlt") + ", Eintraege " + std::to_string(EntryCount));
        for (int32_t e = 0; Entries && e < EntryCount && e < 16 && !Type; ++e)
        {
            const uintptr_t Entry = Entries + e * 0x68;
            const std::string Id = NameFromIndex(Read<int32_t>(Entry)), Package = NameFromIndex(Read<int32_t>(Entry + 0x18)),
                              Asset = NameFromIndex(Read<int32_t>(Entry + 0x20));
            Log("Boss: Lookup " + Id + " -> " + Package + "." + Asset);
            if (Asset == TypeName || Id == TypeName)
                Type = LoadObjectByPath(Package + "." + Asset);
        }
    }
    const uintptr_t Spawn = FindObject("SpawnSpecificEnemy", "EnemySpawner");
    const uintptr_t GetLocation = FindObject("K2_GetActorLocation", "Actor");
    if (!World || !Read<uintptr_t>(World + kWorldGameMode) || !Type || !Spawn || !GetLocation)
    {
        Log("Boss: Host " + std::to_string(World && Read<uintptr_t>(World + kWorldGameMode) != 0) + ", Typ " + std::to_string(Type != 0) +
            ", SpawnSpecificEnemy " + std::to_string(Spawn != 0) + ", K2_GetActorLocation " + std::to_string(GetLocation != 0));
        Log("Boss: " + TypeName + " nicht moeglich (kein Host, Typ nicht geladen oder Funktion fehlt)");
        return;
    }
    const uintptr_t Chunks = Read<uintptr_t>(Base + kGObjects);
    const int32_t Count = Read<int32_t>(Base + kGObjects + 8);
    uintptr_t Spawner = 0, Character = 0;
    for (int32_t i = 0; i < Count && !(Spawner && Character); ++i)
    {
        const uintptr_t Chunk = Read<uintptr_t>(Chunks + 8 * (i >> 16));
        const uintptr_t Object = Chunk ? Read<uintptr_t>(Chunk + (i & 0xFFFF) * 0x18 + 8) : 0;
        if (!Object || (Read<uint32_t>(Object + 8) & 0x30) != 0)
            continue;
        for (uintptr_t Class = Read<uintptr_t>(Object + 0x10); Class; Class = Read<uintptr_t>(Class + 0x40))
        {
            const std::string Name = NameOf(Class);
            if (!Spawner && Name == "EnemySpawner")
                Spawner = Object;
            if (!Character && Name == "DDCharacter")
                Character = Object;
        }
    }
    if (!Spawner || !Character)
    {
        Log("Boss: kein EnemySpawner oder keine Spielerfigur");
        return;
    }
    struct { double X, Y, Z; } Location{};
    Read<ProcessEventFn*>(Character)[kProcessEventIndex](Character, GetLocation, &Location);
    struct
    {
        uintptr_t EnemyType, Instigator;
        double Rotation[4];      // FTransform ab 0x10: FQuat
        double Translation[3];   // 0x30, danach 8 Byte Fuellung
        double Pad0;
        double Scale[3];         // 0x50
        double Pad1;             // FTransform endet bei 0x70, Gesamt 0x60
        int32_t ThreatLevel, BaseThreatLevel;
        bool ApplySpawnerEffects, ClampToExtends;
        uint8_t Pad2[6];
        uintptr_t Bounds, Result;
    } Params{};
    static_assert(sizeof(Params) == 0x90);
    Params.EnemyType = Type;
    Params.Rotation[3] = 1.0;
    Params.Translation[0] = Location.X + Distance;
    Params.Translation[1] = Location.Y;
    Params.Translation[2] = Location.Z;
    Params.Scale[0] = Params.Scale[1] = Params.Scale[2] = 1.0;
    Params.ThreatLevel = Params.BaseThreatLevel = -1;
    Params.ApplySpawnerEffects = true;
    Params.ClampToExtends = false;
    Read<ProcessEventFn*>(Spawner)[kProcessEventIndex](Spawner, Spawn, &Params);
    Log("Boss: " + TypeName + (Params.Result ? " gespawnt (" + NameOf(Read<uintptr_t>(Params.Result + 0x10)) + ")" : " nicht entstanden"));
}

// Testhilfe (gegner-alle): Host fuegt dem Boss ueber GameplayStatics::ApplyDamage Schaden zu, "!bossdmg 30000". Der Weg ist der des
// Spiels (OnTakeAnyDamage -> DamageToGASTranslator), Phasenwechsel und Tod laufen wie im Kampf. Nur beim Host.
void BossDamageCommand(const std::wstring& Args)
{
    const float Amount = static_cast<float>(_wtof(Args.c_str()));
    const uintptr_t World = Read<uintptr_t>(Base + kGWorld);
    const uintptr_t Statics = FindObject("Default__GameplayStatics", nullptr);
    const uintptr_t Apply = FindObject("ApplyDamage", "GameplayStatics");
    if (!World || !Read<uintptr_t>(World + kWorldGameMode) || !Statics || !Apply || Amount <= 0)
    {
        Log("BossDmg: nicht moeglich (kein Host, Funktion fehlt oder Schaden <= 0)");
        return;
    }
    const uintptr_t Chunks = Read<uintptr_t>(Base + kGObjects);
    const int32_t Count = Read<int32_t>(Base + kGObjects + 8);
    uintptr_t Boss = 0, Controller = 0;
    for (int32_t i = 0; i < Count && !(Boss && Controller); ++i)
    {
        const uintptr_t Chunk = Read<uintptr_t>(Chunks + 8 * (i >> 16));
        const uintptr_t Object = Chunk ? Read<uintptr_t>(Chunk + (i & 0xFFFF) * 0x18 + 8) : 0;
        if (!Object || (Read<uint32_t>(Object + 8) & 0x30) != 0)
            continue;
        for (uintptr_t Class = Read<uintptr_t>(Object + 0x10); Class; Class = Read<uintptr_t>(Class + 0x40))
        {
            const std::string Name = NameOf(Class);
            // Zerstoerte Bosse bleiben im Objekt-Array stehen; ohne die Pruefung traf der Schaden einen toten Boss (0x5D, Bit 0x02).
            if (!Boss && Name == "BP_BossEnemy_C" && (Read<uint8_t>(Object + 0x5D) & 0x02) == 0)
                Boss = Object;
            if (!Controller && Name == "DDPlayerController")
                Controller = Object;
        }
    }
    if (!Boss)
    {
        Log("BossDmg: kein Boss");
        return;
    }
    struct { uintptr_t Actor; float Damage; uint32_t Pad; uintptr_t Instigator, Causer, DamageType; float Result; uint32_t Pad2; } Params{Boss, Amount, 0, Controller, Boss, 0, 0, 0};
    static_assert(sizeof(Params) == 0x30);
    Read<ProcessEventFn*>(Statics)[kProcessEventIndex](Statics, Apply, &Params);
    Log("BossDmg: " + std::to_string(static_cast<int>(Amount)) + " Schaden, angewendet " + std::to_string(static_cast<int>(Params.Result)));
}

// Testhilfe (gegner-alle): Host setzt einen BossfightSpawnPoint in die Welt und startet den Bosskampf wie das Spiel (Intro, Objective,
// Lebensleiste, Phasen), "!bossfight SpikeBoss [Abstand]". Klasse /Game/DDSurvivors/Blueprints/Enemies/Bosses/BP_<Name>SpawnPoint.
// Nur beim Host, die Replikation macht das Spiel.
void BossFightCommand(const std::wstring& Args)
{
    const std::string Text(Args.begin(), Args.end());
    const size_t Space = Text.find(' ');
    const std::string TypeName = Text.substr(0, Space);
    const double Distance = Space == std::string::npos ? 800.0 : atof(Text.c_str() + Space + 1);
    const uintptr_t World = Read<uintptr_t>(Base + kGWorld);
    const uintptr_t Statics = FindObject("Default__GameplayStatics", nullptr);
    const uintptr_t Begin = FindObject("BeginDeferredActorSpawnFromClass", "GameplayStatics");
    const uintptr_t Finish = FindObject("FinishSpawningActor", "GameplayStatics");
    const uintptr_t GetLocation = FindObject("K2_GetActorLocation", "Actor");
    const uintptr_t Trigger = FindObject("TriggerBossfight", "BossfightSpawnPoint");
    const std::string ClassName = "BP_" + TypeName + "SpawnPoint_C";
    uintptr_t Class = FindObject(ClassName.c_str(), nullptr);
    if (!Class)
        Class = LoadObjectByPath("/Game/DDSurvivors/Blueprints/Enemies/Bosses/BP_" + TypeName + "SpawnPoint.BP_" + TypeName + "SpawnPoint_C");
    const bool IsHost = World && Read<uintptr_t>(World + kWorldGameMode) != 0;
    if (!World || !Statics || !Begin || !Finish || !GetLocation || !Trigger || !Class)
    {
        Log("BossFight: " + TypeName + " nicht moeglich (Klasse " +
            std::to_string(Class != 0) + ", Begin " + std::to_string(Begin != 0) + ", Finish " + std::to_string(Finish != 0) + ", Trigger " +
            std::to_string(Trigger != 0) + ")");
        return;
    }
    const uintptr_t Chunks = Read<uintptr_t>(Base + kGObjects);
    const int32_t Count = Read<int32_t>(Base + kGObjects + 8);
    uintptr_t Character = 0;
    for (int32_t i = 0; i < Count && !Character; ++i)
    {
        const uintptr_t Chunk = Read<uintptr_t>(Chunks + 8 * (i >> 16));
        const uintptr_t Object = Chunk ? Read<uintptr_t>(Chunk + (i & 0xFFFF) * 0x18 + 8) : 0;
        if (!Object || (Read<uint32_t>(Object + 8) & 0x30) != 0)
            continue;
        for (uintptr_t C = Read<uintptr_t>(Object + 0x10); C; C = Read<uintptr_t>(C + 0x40))
            if (NameOf(C) == "DDCharacter")
            {
                Character = Object;
                break;
            }
    }
    if (!Character)
    {
        Log("BossFight: keine Spielerfigur");
        return;
    }
    struct { double X, Y, Z; } Location{};
    Read<ProcessEventFn*>(Character)[kProcessEventIndex](Character, GetLocation, &Location);
    struct Transform
    {
        double Rotation[4];
        double Translation[3];
        double Pad0;
        double Scale[3];
        double Pad1;
    };
    static_assert(sizeof(Transform) == 0x60);
    Transform Where{};
    Where.Rotation[3] = 1.0;
    Where.Translation[0] = Location.X + Distance;
    Where.Translation[1] = Location.Y;
    Where.Translation[2] = Location.Z;
    Where.Scale[0] = Where.Scale[1] = Where.Scale[2] = 1.0;
    struct
    {
        uintptr_t WorldContext, ActorClass;
        Transform Spawn;
        uint8_t Collision, Pad[7];
        uintptr_t Owner;
        uint8_t ScaleMethod, Pad2[7];
        uintptr_t Result;
    } BeginParams{World, Class, Where, 1, {}, 0, 0, {}, 0};
    static_assert(sizeof(BeginParams) == 0x90);
    Read<ProcessEventFn*>(Statics)[kProcessEventIndex](Statics, Begin, &BeginParams);
    if (!BeginParams.Result)
    {
        Log("BossFight: SpawnPoint nicht entstanden");
        return;
    }
    struct
    {
        uintptr_t Actor, Pad;
        Transform Spawn;
        uint8_t ScaleMethod, Pad2[7];
        uintptr_t Result;
    } FinishParams{BeginParams.Result, 0, Where, 0, {}, 0};
    static_assert(sizeof(FinishParams) == 0x80);
    Read<ProcessEventFn*>(Statics)[kProcessEventIndex](Statics, Finish, &FinishParams);
    // Beim Client nur der Spawnpunkt wie im Level, Boss und Kampfstart kommen vom Host.
    if (!IsHost)
    {
        Log("BossFight: " + TypeName + " Spawnpunkt beim Client gesetzt");
        return;
    }
    if (!Read<uintptr_t>(BeginParams.Result + 0x498))
        if (const uintptr_t SpawnBoss = FindObject("SpawnBoss", "BossfightSpawnPoint"))
            Read<ProcessEventFn*>(BeginParams.Result)[kProcessEventIndex](BeginParams.Result, SpawnBoss, nullptr);
    float Delay = 1.0f;
    Read<ProcessEventFn*>(BeginParams.Result)[kProcessEventIndex](BeginParams.Result, Trigger, &Delay);
    {
        const uintptr_t ObjectiveClass = Read<uintptr_t>(BeginParams.Result + 0x530);
        Log("BossFight: BossObjectiveClass " + (ObjectiveClass ? NameOf(ObjectiveClass) : std::string("keine")));
    }
    Log("BossFight: " + TypeName + " Spawnpunkt gesetzt, Kampf angestossen (SpawnedBoss " +
        (Read<uintptr_t>(BeginParams.Result + 0x498) ? NameOf(Read<uintptr_t>(Read<uintptr_t>(BeginParams.Result + 0x498) + 0x10)) : std::string("keiner")) + ")");
}

// Client: speist ein lokales DDBossObjective aus den replizierten Boss-HP (CommonAttributeSet des Bosses). Der Host fuettert es
// ueber BossComponent::OnDamageReceivedEvent, dieses Ereignis gibt es beim Client nicht. Aufruf einmal je Sekunde.
// Rueckgabe: true, wenn ein Wert gesetzt wurde.
bool SyncBossBar()
{
    static const uintptr_t SetProgress = FindObject("SetCurrentProgressCounter", "DDObjective");
    if (!SetProgress)
        return false;
    const uintptr_t Chunks = Read<uintptr_t>(Base + kGObjects);
    const int32_t Count = Read<int32_t>(Base + kGObjects + 8);
    uintptr_t Boss = 0, Objective = 0;
    for (int32_t i = 0; i < Count && !(Boss && Objective); ++i)
    {
        const uintptr_t Chunk = Read<uintptr_t>(Chunks + 8 * (i >> 16));
        const uintptr_t Object = Chunk ? Read<uintptr_t>(Chunk + (i & 0xFFFF) * 0x18 + 8) : 0;
        if (!Object || (Read<uint32_t>(Object + 8) & 0x30) != 0)
            continue;
        for (uintptr_t C = Read<uintptr_t>(Object + 0x10); C; C = Read<uintptr_t>(C + 0x40))
        {
            const std::string Name = NameOf(C);
            if (!Boss && Name == "BP_BossEnemy_C" && (Read<uint8_t>(Object + 0x5D) & 0x02) == 0)
                Boss = Object;
            if (!Objective && Name == "DDBossObjective")
                Objective = Object;
        }
    }
    if (!Boss || !Objective)
        return false;
    // Die Gesundheit des Bosses: das CommonAttributeSet mit dem grossen Maximum (der Boss besitzt mehrere Saetze).
    float Health = -1, MaxHealth = 0;
    for (int32_t i = 0; i < Count; ++i)
    {
        const uintptr_t Chunk = Read<uintptr_t>(Chunks + 8 * (i >> 16));
        const uintptr_t Object = Chunk ? Read<uintptr_t>(Chunk + (i & 0xFFFF) * 0x18 + 8) : 0;
        if (!Object || (Read<uint32_t>(Object + 8) & 0x30) != 0 || Read<uintptr_t>(Object + 0x20) != Boss ||
            NameOf(Read<uintptr_t>(Object + 0x10)) != "CommonAttributeSet")
            continue;
        const float Max = Read<float>(Object + 0x30 + 0xC);
        if (Max > MaxHealth)
        {
            MaxHealth = Max;
            Health = Read<float>(Object + 0xA0 + 0xC);
        }
    }
    if (Health < 0 || MaxHealth <= 1)
        return false;
    // Nur bei Aenderung setzen: Jeder Aufruf sendet OnProgressChanged an die Anzeige.
    static uintptr_t LastObjective = 0;
    static int64_t LastHealth = -1, LastMax = -1;
    // Nie auf 0 setzen: Das schliesst das Objective ab (HandleObjectiveCompleted), dem Client-Subsystem fehlt dafuer das aktuelle
    // Objective, und das Spiel stuerzt ab. Die Anzeige verschwindet, wenn der Boss weg ist (TickBossBar).
    if (Health < 1)
        return false;
    const int64_t NewHealth = static_cast<int64_t>(Health), NewMax = static_cast<int64_t>(MaxHealth);
    if (Objective == LastObjective && NewHealth == LastHealth && NewMax == LastMax)
        return true;
    constexpr uintptr_t kObjectiveMaxHealth = 0xD0;
    *reinterpret_cast<int64_t*>(Objective + kObjectiveMaxHealth) = NewMax;
    struct { int64_t Progress; } Params{NewHealth};
    Log("BossBar: setze " + std::to_string(NewHealth) + " / " + std::to_string(NewMax));
    Read<ProcessEventFn*>(Objective)[kProcessEventIndex](Objective, SetProgress, &Params);
    LastObjective = Objective;
    LastHealth = NewHealth;
    LastMax = NewMax;
    return true;
}

// Client, einmal je Sekunde: legt die Boss-Leiste an, sobald ein lebender Boss repliziert ist, haelt sie aktuell und nimmt sie
// weg, wenn der Boss weg ist. Beim Host gibt es das Objective ueber den Spawnpunkt, hier nur Client-Anzeige aus replizierten Werten.
void TickBossBar()
{
    static bool Shown = false;
    static const uintptr_t Removed = FindObject("OnObjectiveRemoved", "DDObjectiveWidget");
    // FindInstance vergleicht nur den genauen Klassennamen, das Objective ist aber eine Blueprint-Unterklasse von DDBossObjective.
    uintptr_t Objective = 0;
    {
        const uintptr_t Chunks = Read<uintptr_t>(Base + kGObjects);
        const int32_t Count = Read<int32_t>(Base + kGObjects + 8);
        for (int32_t i = 0; i < Count && !Objective; ++i)
        {
            const uintptr_t Chunk = Read<uintptr_t>(Chunks + 8 * (i >> 16));
            const uintptr_t Object = Chunk ? Read<uintptr_t>(Chunk + (i & 0xFFFF) * 0x18 + 8) : 0;
            if (!Object || (Read<uint32_t>(Object + 8) & 0x30) != 0)
                continue;
            for (uintptr_t C = Read<uintptr_t>(Object + 0x10); C; C = Read<uintptr_t>(C + 0x40))
                if (NameOf(C) == "DDBossObjective")
                {
                    Objective = Object;
                    break;
                }
        }
    }
    if (!Objective)
    {
        Shown = false;
        // Anlegen nur, wenn wirklich ein lebender Boss da ist (BossBarCommand prueft das und meldet sonst nur einmal im Log).
        static bool Reported = false;
        const uintptr_t Chunks = Read<uintptr_t>(Base + kGObjects);
        const int32_t Count = Read<int32_t>(Base + kGObjects + 8);
        bool Live = false;
        for (int32_t i = 0; i < Count && !Live; ++i)
        {
            const uintptr_t Chunk = Read<uintptr_t>(Chunks + 8 * (i >> 16));
            const uintptr_t Object = Chunk ? Read<uintptr_t>(Chunk + (i & 0xFFFF) * 0x18 + 8) : 0;
            if (!Object || (Read<uint32_t>(Object + 8) & 0x30) != 0)
                continue;
            for (uintptr_t C = Read<uintptr_t>(Object + 0x10); C; C = Read<uintptr_t>(C + 0x40))
                if (NameOf(C) == "BP_BossEnemy_C")
                {
                    Live = (Read<uint8_t>(Object + 0x5D) & 0x02) == 0;
                    break;
                }
        }
        if (Live)
        {
            if (!Reported)
                Log("BossBar: Boss repliziert, lege lokale Leiste an");
            Reported = true;
            BossBarCommand(L"late");
        }
        else
            Reported = false;
        return;
    }
    // Das Objective braucht nach dem Anlegen einen Moment, bevor Werte gesetzt werden duerfen.
    static uintptr_t Settling = 0;
    static int SettleTicks = 0;
    if (Objective != Settling)
    {
        Settling = Objective;
        SettleTicks = 0;
    }
    if (SettleTicks < 3)
    {
        ++SettleTicks;
        return;
    }
    if (SyncBossBar())
    {
        Shown = true;
        return;
    }
    // Boss weg oder tot: Anzeige beenden und das Objective fallen lassen (es wird dabei vom Spiel selbst nicht entfernt).
    if (Shown && Removed)
    {
        const uintptr_t Chunks = Read<uintptr_t>(Base + kGObjects);
        const int32_t Count = Read<int32_t>(Base + kGObjects + 8);
        for (int32_t i = 0; i < Count; ++i)
        {
            const uintptr_t Chunk = Read<uintptr_t>(Chunks + 8 * (i >> 16));
            const uintptr_t Object = Chunk ? Read<uintptr_t>(Chunk + (i & 0xFFFF) * 0x18 + 8) : 0;
            if (!Object || (Read<uint32_t>(Object + 8) & 0x30) != 0)
                continue;
            for (uintptr_t C = Read<uintptr_t>(Object + 0x10); C; C = Read<uintptr_t>(C + 0x40))
                if (NameOf(C) == "DDObjectiveWidget")
                {
                    // Nur die Anzeige mit Subsystem (die zweite Instanz hat keins und stuerzt bei OnObjectiveRemoved ab).
                    if (Read<uintptr_t>(Object + 0x378))
                    {
                        struct { uintptr_t Objective; } P{Objective};
                        Read<ProcessEventFn*>(Object)[kProcessEventIndex](Object, Removed, &P);
                    }
                    break;
                }
        }
        Log("BossBar: Boss weg, Leiste entfernt");
        Shown = false;
    }
}

// Versuch (gegner-alle): Client legt die Boss-Leiste lokal an, "!bossbar [Klasse]". Das Objective ist ein lokales Objekt der
// GameInstance (DDObjectiveSubsystem), der Host legt es ueber den Spawnpunkt an, beim Client gibt es keins. Hier: CreateAndStartObjective
// mit der Objective-Klasse, dann AddBossEnemy mit dem replizierten Boss.
void BossBarCommand(const std::wstring& Args)
{
    // Standard: die Klasse, die der Host ueber den Spawnpunkt nutzt (BP mit Phasenmarken und Leistenwidget).
    // "!bossbar late": Objective ohne AutoStart anlegen, Boss anmelden, dann StartTracking (Reihenfolge ausprobieren).
    if (Args == L"sync")
    {
        Log(SyncBossBar() ? "BossBar: Werte gesetzt" : "BossBar: kein Boss oder keine Leiste");
        return;
    }
    const bool Late = Args == L"late";
    const std::string ClassName = Args.empty() || Late ? std::string("DD_BaseBossObjective_C") : std::string(Args.begin(), Args.end());
    const uintptr_t Subsystem = FindInstance("DDObjectiveSubsystem");
    const uintptr_t Create = FindObject("CreateAndStartObjective", "DDObjectiveSubsystem");
    const uintptr_t AddBoss = FindObject("AddBossEnemy", "DDBossObjective");
    uintptr_t ObjectiveClass = FindObject(ClassName.c_str(), nullptr);
    if (!ObjectiveClass && ClassName == "DD_BaseBossObjective_C")
        ObjectiveClass = LoadObjectByPath("/Game/DDSurvivors/Blueprints/Objectives/DD_BaseBossObjective.DD_BaseBossObjective_C");
    uintptr_t Boss = 0;
    const uintptr_t Chunks = Read<uintptr_t>(Base + kGObjects);
    const int32_t Count = Read<int32_t>(Base + kGObjects + 8);
    for (int32_t i = 0; i < Count && !Boss; ++i)
    {
        const uintptr_t Chunk = Read<uintptr_t>(Chunks + 8 * (i >> 16));
        const uintptr_t Object = Chunk ? Read<uintptr_t>(Chunk + (i & 0xFFFF) * 0x18 + 8) : 0;
        if (!Object || (Read<uint32_t>(Object + 8) & 0x30) != 0)
            continue;
        for (uintptr_t C = Read<uintptr_t>(Object + 0x10); C; C = Read<uintptr_t>(C + 0x40))
            // Das Flag liegt in AActor, erst lesen, wenn die Klasse sicher ein Boss ist.
            if (NameOf(C) == "BP_BossEnemy_C" && (Read<uint8_t>(Object + 0x5D) & 0x02) == 0)
            {
                Boss = Object;
                break;
            }
    }
    if (!Subsystem || !Create || !AddBoss || !ObjectiveClass || !Boss)
    {
        Log("BossBar: nicht moeglich (Subsystem " + std::to_string(Subsystem != 0) + ", Create " + std::to_string(Create != 0) + ", AddBoss " +
            std::to_string(AddBoss != 0) + ", Klasse " + std::to_string(ObjectiveClass != 0) + ", Boss " + std::to_string(Boss != 0) + ")");
        return;
    }
    struct { uintptr_t Class; bool AutoStart; uint8_t Pad[7]; uintptr_t Result; } Create_{ObjectiveClass, !Late, {}, 0};
    Read<ProcessEventFn*>(Subsystem)[kProcessEventIndex](Subsystem, Create, &Create_);
    if (!Create_.Result)
    {
        Log("BossBar: Objective nicht entstanden");
        return;
    }
    struct { uintptr_t Boss; bool Result; uint8_t Pad[7]; } Add{Boss, false, {}};
    Read<ProcessEventFn*>(Create_.Result)[kProcessEventIndex](Create_.Result, AddBoss, &Add);
    // Die Phasenmarken der Anzeige entstehen beim Start und rechnen mit MaxHealth. Mit 0 fehlen sie, beim Ueberschreiten stuerzt der Client ab.
    if (Late)
    {
        float Max = 0;
        const uintptr_t C2 = Read<uintptr_t>(Base + kGObjects);
        const int32_t N2 = Read<int32_t>(Base + kGObjects + 8);
        for (int32_t i = 0; i < N2; ++i)
        {
            const uintptr_t Chunk = Read<uintptr_t>(C2 + 8 * (i >> 16));
            const uintptr_t Object = Chunk ? Read<uintptr_t>(Chunk + (i & 0xFFFF) * 0x18 + 8) : 0;
            if (!Object || (Read<uint32_t>(Object + 8) & 0x30) != 0 || Read<uintptr_t>(Object + 0x20) != Boss ||
                NameOf(Read<uintptr_t>(Object + 0x10)) != "CommonAttributeSet")
                continue;
            if (Read<float>(Object + 0x30 + 0xC) > Max)
                Max = Read<float>(Object + 0x30 + 0xC);
        }
        if (Max > 1)
            *reinterpret_cast<int64_t*>(Create_.Result + 0xD0) = static_cast<int64_t>(Max);
        Log("BossBar: MaxHealth vor dem Start " + std::to_string(static_cast<int>(Max)));
    }
    if (Late)
        if (const uintptr_t Start = FindObject("StartTracking", "DDObjective"))
        {
            struct { uintptr_t World; } StartParams{Read<uintptr_t>(Base + kGWorld)};
            Read<ProcessEventFn*>(Create_.Result)[kProcessEventIndex](Create_.Result, Start, &StartParams);
        }
    // Ohne AutoStart meldet das Subsystem den Start nicht. Die Anzeige (DDObjectiveWidget) kennt das Objective erst nach OnObjectiveStarted.
    if (Late)
    {
        const uintptr_t Started = FindObject("OnObjectiveStarted", "DDObjectiveWidget");
        int Notified = 0;
        for (int32_t i = 0; Started && i < Count; ++i)
        {
            const uintptr_t Chunk = Read<uintptr_t>(Chunks + 8 * (i >> 16));
            const uintptr_t Object = Chunk ? Read<uintptr_t>(Chunk + (i & 0xFFFF) * 0x18 + 8) : 0;
            if (!Object || (Read<uint32_t>(Object + 8) & 0x30) != 0)
                continue;
            for (uintptr_t C = Read<uintptr_t>(Object + 0x10); C; C = Read<uintptr_t>(C + 0x40))
                if (NameOf(C) == "DDObjectiveWidget")
                {
                    if (Read<uintptr_t>(Object + 0x378))
                    {
                        struct { uintptr_t Objective; } P{Create_.Result};
                        Read<ProcessEventFn*>(Object)[kProcessEventIndex](Object, Started, &P);
                        ++Notified;
                    }
                    break;
                }
        }
        Log("BossBar: " + std::to_string(Notified) + " Anzeige(n) benachrichtigt");
    }
    Log("BossBar: Objective " + NameOf(Create_.Result) + " angelegt, AddBossEnemy " + std::to_string(Add.Result) + ", TrackedBosses " +
        std::to_string(Read<int32_t>(Create_.Result + 0xA8)) + (Late ? " (late)" : ""));
}

// Laedt ein Asset ueber seinen Pfad, etwa "/Game/.../BP_X.BP_X_C". Dumper-7 erfasst danach auch diese Klasse.
// Testhilfe (opt-powerups-client): Host legt ein Power-up an die Figur eines Spielers, "!shop powerup BP_PowerUpHealth_C [Index]
// [Abstand]". Index zaehlt im PlayerArray des GameState (Standard 0), Abstand in Einheiten neben der Figur (Standard 120), der
// Attraktor der Figur sammelt es dann ein wie ein Power-up aus der Kiste. Statt des Klassennamens geht auch ein voller Pfad
// (/Game/....BP_X_C), dann laedt der Befehl die Klasse. Nur beim Host, die Replikation macht das Spiel.
void PowerUpCommand(const std::wstring& Args)
{
    const std::string Text(Args.begin(), Args.end());
    // "!shop powerup use <Index> [Slot]": ActivePowerupInventory.ActivateSlot an der Figur des Spielers, wie die Taste des Spielers.
    if (Text.rfind("use ", 0) == 0 || Text.rfind("try ", 0) == 0 || Text.rfind("key ", 0) == 0)
    {
        const int Index = atoi(Text.c_str() + 4);
        const char* SlotText = strchr(Text.c_str() + 4, ' ');
        int32_t Slot = SlotText ? atoi(SlotText + 1) : 0;
        const uintptr_t World = Read<uintptr_t>(Base + kGWorld);
        const uintptr_t State = World ? Read<uintptr_t>(World + kWorldGameState) : 0;
        const uintptr_t Players = State ? Read<uintptr_t>(State + kGameStatePlayerArray) : 0;
        const int32_t Count = State ? Read<int32_t>(State + kGameStatePlayerArray + 8) : 0;
        const uintptr_t Player = Players && Index >= 0 && Index < Count && Count <= 16 ? Read<uintptr_t>(Players + Index * 8) : 0;
        const uintptr_t Inventory = Player ? Read<uintptr_t>(Player + 0x388) : 0; // ADDPlayerState -> UActivePowerupInventory
        const uintptr_t Activate = FindObject("ActivateSlot", "ActivePowerupInventory");
        if (!Inventory || !Activate || NameOf(Read<uintptr_t>(Inventory + 0x10)) != "ActivePowerupInventory")
        {
            Log("PowerUp: kein Power-up-Inventar fuer Spieler " + std::to_string(Index));
            return;
        }
        // "!shop powerup try <Index> [Slot]": UPowerupSlot.TryActivateSlot(false) direkt am Slot, wie die Sofortwirkung des Spiels.
        if (Text.rfind("try ", 0) == 0)
        {
            const uintptr_t Slots = Read<uintptr_t>(Inventory + 0x138); // UActivePowerupInventory.PowerupSlots
            const int32_t SlotCount = Read<int32_t>(Inventory + 0x140);
            const uintptr_t Try = FindObject("TryActivateSlot", "PowerupSlot");
            const uintptr_t Target = Slots && Slot >= 0 && Slot < SlotCount ? Read<uintptr_t>(Slots + Slot * 8) : 0;
            if (!Target || !Try)
            {
                Log("PowerUp: Slot " + std::to_string(Slot) + " von Spieler " + std::to_string(Index) + " fehlt");
                return;
            }
            struct { bool FailIfUsingGamepad; } TryParams{false};
            Read<ProcessEventFn*>(Target)[kProcessEventIndex](Target, Try, &TryParams);
            Log("PowerUp: TryActivateSlot an Slot " + std::to_string(Slot) + " von Spieler " + std::to_string(Index));
            return;
        }
        // "!shop powerup key <Index> [Slot]": die InputAction des Slots im Enhanced Input dieses Prozesses ausloesen (client-powerup-taste).
        // Wirkt nur, wenn die Taste gebunden ist. Keine echte Taste, kein Fokus.
        if (Text.rfind("key ", 0) == 0)
        {
            const uintptr_t Actions = Read<uintptr_t>(Inventory + 0x158); // UActivePowerupInventory, InputAction je Slot
            const int32_t ActionCount = Read<int32_t>(Inventory + 0x160);
            const uintptr_t Action = Actions && Slot >= 0 && Slot < ActionCount ? Read<uintptr_t>(Actions + Slot * 8) : 0;
            const uintptr_t Subsystem = FindInstance("EnhancedInputLocalPlayerSubsystem");
            const uintptr_t Inject = FindObject("InjectInputForAction", "EnhancedInputSubsystemInterface");
            if (!Action || !Subsystem || !Inject)
            {
                Log("PowerUp: Taste nicht ausloesbar (Action " + std::to_string(Action != 0) + " von " + std::to_string(ActionCount) +
                    ", Subsystem " + std::to_string(Subsystem != 0) + ", Funktion " + std::to_string(Inject != 0) + ")");
                return;
            }
            struct
            {
                uintptr_t Action;
                double Value[3];
                uint8_t ValueType; // 0 = Boolean
                uint8_t Pad[7];
                uintptr_t Modifiers[2], Triggers[2]; // leere TArrays
            } KeyParams{Action, {1.0, 0.0, 0.0}, 0, {}, {}, {}};
            Read<ProcessEventFn*>(Subsystem)[kProcessEventIndex](Subsystem, Inject, &KeyParams);
            Log("PowerUp: Taste von Slot " + std::to_string(Slot) + " ausgeloest (" + NameOf(Action) + "), gebunden " +
                std::to_string(Read<uintptr_t>(Inventory + 0x178) != 0));
            return;
        }
        Read<ProcessEventFn*>(Inventory)[kProcessEventIndex](Inventory, Activate, &Slot);
        Log("PowerUp: Slot " + std::to_string(Slot) + " von Spieler " + std::to_string(Index) + " aktiviert");
        return;
    }
    const size_t Space = Text.find(' ');
    const std::string ClassName = Text.substr(0, Space);
    int Index = 0;
    double Distance = 120.0;
    if (Space != std::string::npos)
    {
        const char* Rest = Text.c_str() + Space + 1;
        Index = atoi(Rest);
        if (const char* Next = strchr(Rest, ' '))
            Distance = atof(Next + 1);
    }
    const uintptr_t World = Read<uintptr_t>(Base + kGWorld);
    const uintptr_t Statics = FindObject("Default__GameplayStatics", nullptr);
    const uintptr_t Begin = FindObject("BeginDeferredActorSpawnFromClass", "GameplayStatics");
    const uintptr_t Finish = FindObject("FinishSpawningActor", "GameplayStatics");
    const uintptr_t GetLocation = FindObject("K2_GetActorLocation", "Actor");
    uintptr_t Class = ClassName.rfind("/", 0) == 0 ? LoadObjectByPath(ClassName) : FindObject(ClassName.c_str(), nullptr);
    const uintptr_t State = World ? Read<uintptr_t>(World + kWorldGameState) : 0;
    const uintptr_t Players = State ? Read<uintptr_t>(State + kGameStatePlayerArray) : 0;
    const int32_t Count = State ? Read<int32_t>(State + kGameStatePlayerArray + 8) : 0;
    if (!World || !Read<uintptr_t>(World + kWorldGameMode) || !Statics || !Begin || !Finish || !GetLocation || !Class)
    {
        Log("PowerUp: " + ClassName + " nicht moeglich (Host " + std::to_string(World && Read<uintptr_t>(World + kWorldGameMode)) +
            ", Klasse " + std::to_string(Class != 0) + ")");
        return;
    }
    const uintptr_t Player = Players && Index >= 0 && Index < Count && Count <= 16 ? Read<uintptr_t>(Players + Index * 8) : 0;
    const uintptr_t Pawn = Player ? Read<uintptr_t>(Player + 0x320) : 0;
    if (!Pawn)
    {
        Log("PowerUp: keine Figur fuer Spieler " + std::to_string(Index) + " von " + std::to_string(Count));
        return;
    }
    struct { double X, Y, Z; } Location{};
    Read<ProcessEventFn*>(Pawn)[kProcessEventIndex](Pawn, GetLocation, &Location);
    struct Transform
    {
        double Rotation[4];
        double Translation[3];
        double Pad0;
        double Scale[3];
        double Pad1;
    };
    static_assert(sizeof(Transform) == 0x60);
    Transform Where{};
    Where.Rotation[3] = 1.0;
    Where.Translation[0] = Location.X + Distance;
    Where.Translation[1] = Location.Y;
    Where.Translation[2] = Location.Z;
    Where.Scale[0] = Where.Scale[1] = Where.Scale[2] = 1.0;
    struct
    {
        uintptr_t WorldContext, ActorClass;
        Transform Spawn;
        uint8_t Collision, Pad[7];
        uintptr_t Owner;
        uint8_t ScaleMethod, Pad2[7];
        uintptr_t Result;
    } BeginParams{World, Class, Where, 1, {}, 0, 0, {}, 0};
    static_assert(sizeof(BeginParams) == 0x90);
    Read<ProcessEventFn*>(Statics)[kProcessEventIndex](Statics, Begin, &BeginParams);
    if (!BeginParams.Result)
    {
        Log("PowerUp: " + ClassName + " nicht entstanden");
        return;
    }
    struct
    {
        uintptr_t Actor, Pad;
        Transform Spawn;
        uint8_t ScaleMethod, Pad2[7];
        uintptr_t Result;
    } FinishParams{BeginParams.Result, 0, Where, 0, {}, 0};
    static_assert(sizeof(FinishParams) == 0x80);
    Read<ProcessEventFn*>(Statics)[kProcessEventIndex](Statics, Finish, &FinishParams);
    char Line[160];
    sprintf_s(Line, "PowerUp: %s an Spieler %d gelegt (Figur %s, %.0f %.0f %.0f)", NameOf(Class).c_str(), Index,
              NameOf(Pawn).c_str(), Where.Translation[0], Where.Translation[1], Where.Translation[2]);
    Log(Line);
}

void LoadAssetCommand(const std::wstring& Path)
{
    const std::string Narrow(Path.begin(), Path.end());
    const uintptr_t Object = LoadObjectByPath(Narrow);
    Log(std::string("Laden: ") + (Object ? NameOf(Object) + " (" + NameOf(Read<uintptr_t>(Object + 0x10)) + ")" : "fehlgeschlagen") + " " + Narrow);
}
// Tutorial-Hinweise pausieren die ganze Welt ueber den PauserPlayerState, auch beim Client. Ein Hinweis, der beim
// Kartenwechsel offen bleibt, haelt jede weitere Runde an: Niemand steigt am Bus aus, die Uhr steht bei 00:00.
// Das Spiel hat dafuer einen eigenen Schalter, der Tick setzt ihn in jeder Instanz, sobald das Subsystem existiert.
namespace
{
constexpr uintptr_t kTutorialSkipFlag = 0xB8; // UTutorialStateSubsystem::SkipTutorialFlag
uintptr_t TutorialSubsystem = 0;
int32_t TutorialSubsystemIndex = -1;

uintptr_t FindTutorialSubsystem()
{
    const uintptr_t Chunks = Read<uintptr_t>(Base + kGObjects);
    // Das Subsystem lebt mit der GameInstance. Solange der Platz im Objekt-Array dasselbe Objekt haelt, gilt der Treffer.
    if (TutorialSubsystem && TutorialSubsystemIndex >= 0)
    {
        const uintptr_t Chunk = Read<uintptr_t>(Chunks + 8 * (TutorialSubsystemIndex >> 16));
        if (Chunk && Read<uintptr_t>(Chunk + (TutorialSubsystemIndex & 0xFFFF) * 0x18 + 8) == TutorialSubsystem)
            return TutorialSubsystem;
    }
    TutorialSubsystem = 0;
    const int32_t Count = Read<int32_t>(Base + kGObjects + 8);
    for (int32_t i = 0; i < Count; ++i)
    {
        const uintptr_t Chunk = Read<uintptr_t>(Chunks + 8 * (i >> 16));
        const uintptr_t Object = Chunk ? Read<uintptr_t>(Chunk + (i & 0xFFFF) * 0x18 + 8) : 0;
        if (!Object || (Read<uint32_t>(Object + 8) & 0x10) != 0)
            continue;
        for (uintptr_t Class = Read<uintptr_t>(Object + 0x10); Class; Class = Read<uintptr_t>(Class + 0x40))
            if (NameOf(Class) == "TutorialStateSubsystem")
            {
                TutorialSubsystem = Object;
                TutorialSubsystemIndex = i;
                return Object;
            }
    }
    return 0;
}
}

void SkipTutorials(bool Report)
{
    const uintptr_t Tutorials = FindTutorialSubsystem();
    if (!Tutorials)
    {
        if (Report)
            Log("Tutorial: Subsystem nicht gefunden");
        return;
    }
    // Einmal festhalten, ob der Schalter einen Neustart ueberlebt, also im Spielstand liegt.
    static bool FirstCheck = true;
    if (FirstCheck)
    {
        FirstCheck = false;
        Log(Read<bool>(Tutorials + kTutorialSkipFlag) ? "Tutorial: Schalter beim Start schon gesetzt" : "Tutorial: Schalter beim Start aus");
    }
    if (Read<bool>(Tutorials + kTutorialSkipFlag))
    {
        if (Report)
            Log("Tutorial: Hinweise sind abgeschaltet");
        return;
    }
    static const uintptr_t Function = FindObject("SetForceSkipTutorials", "TutorialStateSubsystem");
    if (!Function)
    {
        Log("Tutorial: SetForceSkipTutorials nicht gefunden");
        return;
    }
    struct { bool bSkip; } Params{true};
    Read<ProcessEventFn*>(Tutorials)[kProcessEventIndex](Tutorials, Function, &Params);
    Log(Read<bool>(Tutorials + kTutorialSkipFlag) ? "Tutorial: Hinweise abgeschaltet" : "Tutorial: Schalter nicht gesetzt");
}
}
