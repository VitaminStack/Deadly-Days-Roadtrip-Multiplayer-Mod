#pragma once

#include <algorithm>
#include <cstdint>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

// Lokale Inventarbearbeitung des Clients (inventar-lokal), reine Logik ohne Spielzugriff.
//
// Der Client bearbeitet sein Inventar im nativen Panel nur lokal. Beim Bestätigen beschreibt ein Edit den Endstand jedes
// geänderten Items und die neuen Rucksackfelder. Der Host übernimmt ihn mit denselben nativen Funktionen; lehnt er ab,
// stellt der Client mit demselben Plan den Ausgangsstand wieder her.
namespace Game::InventoryEdit
{
using Tile = std::pair<int32_t, int32_t>;

// Server-RPCs anderer Klassen, die auch während der Bearbeitung zum Host gehen: Bewegung und Verbindungsaufbau, ohne Items.
// Auf ServerShortTimeout repliziert der Host bei angehaltener Weltzeit alle Actors einmal an den neuen Client.
constexpr bool AlwaysToHost(std::string_view Name)
{
    return Name.starts_with("ServerMove") || Name == "ServerUpdateCamera" || Name.starts_with("ServerUpdateLevelVisibility") ||
           Name == "ServerNotifyLoadedWorld" || Name == "ServerAcknowledgePossession" || Name == "ServerShortTimeout";
}

// Eine Bearbeitung endet mit der Welt, in der sie begann: Inventar und Items gibt es danach nicht mehr.
constexpr bool OutlivedWorld(bool Idle, uintptr_t EditWorld, uintptr_t World)
{
    return !Idle && EditWorld != World;
}

// Die Auswahl erst öffnen, wenn der eigene Rucksack da ist: Sein RPC (CreateDefaultBackpack) ginge sonst in der Bearbeitung verloren,
// und der Spieler wählte ohne Felder. Bleibt der Rucksack aus, öffnet sie trotzdem.
inline constexpr uint64_t BackpackWaitMs = 5000;
constexpr bool MayOpenChoice(size_t Slots, uint64_t WaitedMs)
{
    return Slots > 0 || WaitedMs >= BackpackWaitMs;
}

// rucksack-platte-client: Felder ohne Bild-Eintrag (PlacedBagWrappers), jedes Feld einmal. Die Einträge legt nativ nur der Server an
// (CreateDefaultBackpack), sie replizieren nicht; der Client trägt sie für seine eigenen Felder nach.
inline std::vector<Tile> MissingBagTiles(const std::vector<Tile>& Slots, const std::vector<Tile>& Covered)
{
    std::vector<Tile> Missing;
    for (const Tile& At : Slots)
        if (std::find(Covered.begin(), Covered.end(), At) == Covered.end() && std::find(Missing.begin(), Missing.end(), At) == Missing.end())
            Missing.push_back(At);
    return Missing;
}

inline constexpr uint16_t ChoiceSource = 0xFFFF; // Source der gewählten Belohnung, kein Ausgangs-Item
inline constexpr size_t MaxItems = 96, MaxItemTiles = 32, MaxNewSlots = 64;
// werkbank-client: Ausgabe der k-ten Aufwertung hat Source UpgradeSourceBase + k. Ausgangs-Items liegen darunter.
inline constexpr uint16_t UpgradeSourceBase = 0xFF00;
inline constexpr size_t MaxUpgradeInputs = 4, MaxObjectName = 120;
// ERemoveItemContext: GeneralRemove 0, ReturnedToRewards 1, SoldForScrap 2, UsedAsIngredient 3 (lager-handel-client).
inline constexpr uint8_t SoldForScrap = 2, MaxRemoveContext = 3;

// opt-haendler-client: Das k-te gekaufte Item hat Source PurchaseSourceBase + k, unter den Ausgaben der Aufwertungen.
inline constexpr uint16_t PurchaseSourceBase = 0xFE00;
inline constexpr size_t MaxPurchases = 16;
inline constexpr int32_t MaxPrice = 1000000;

// Untergrenze für den gemeldeten Kaufpreis aus dem Verkaufspreis des Hosts. Im Spiel gemessen (13.11.2026): Der volle Preis liegt
// beim 1,9- bis 2,3-Fachen des Verkaufspreises, Rabatte des Händlers reichen bis 75 % (Luftpumpe für 12 bei Verkaufspreis 12). Ein
// Viertel des Verkaufspreises lässt jeden echten Rabatt zu und weist nur offensichtlich falsche Preise ab.
constexpr int32_t PurchaseFloor(int32_t SellPrice)
{
    return SellPrice > 0 ? SellPrice / 4 : 0;
}

constexpr uint16_t UpgradeSource(size_t K)
{
    return static_cast<uint16_t>(UpgradeSourceBase + K);
}

constexpr uint16_t PurchaseSource(size_t K)
{
    return static_cast<uint16_t>(PurchaseSourceBase + K);
}

constexpr bool IsPurchaseSource(uint16_t Source)
{
    return Source >= PurchaseSourceBase && Source < UpgradeSourceBase;
}

// opt-kopierladen: Die k-te Kopie im Kopierladen hat Source CopySourceBase + k, unter den Käufen. Items des Ausgangsbilds liegen darunter.
inline constexpr uint16_t CopySourceBase = 0xFD00;
inline constexpr size_t MaxCopies = 8;

// lager-rezepte-client: Höchstzahl der Aufwertungen eines Edits. Bis Mod-Version 24 waren es 8; im Live-Test am 28.11.2026 verwarf der
// Client damit eine Bearbeitung mit 9 Aufwertungen ganz. Ablegen braucht zwei Eingaben, jedes Rezept des Spiels zwei oder drei
// (DT_RecipeTable, 20 Zeilen); jede Aufwertung des Spiels verbraucht also netto mindestens ein Item aus Ausgangsbild, Wahl, Käufen oder
// Kopien. Mehr als deren Summe kommt nicht vor, die Grenze greift also nie vor den anderen.
inline constexpr size_t MaxUpgrades = MaxItems + MaxPurchases + MaxCopies;

constexpr uint16_t CopySource(size_t K)
{
    return static_cast<uint16_t>(CopySourceBase + K);
}

constexpr bool IsCopySource(uint16_t Source)
{
    return Source >= CopySourceBase && Source < PurchaseSourceBase;
}

// Zustand eines Items. Source ist der Index im Ausgangsstand (MyItems in replizierter Reihenfolge), DataHash die
// Prüfsumme des Objektnamens seiner UInventoryItemData. Tiles sind die belegten Rucksackfelder, sortiert.
struct ItemState
{
    uint16_t Source = 0;
    uint32_t DataHash = 0;
    bool Present = true;
    uint8_t RemoveContext = 0; // ERemoveItemContext, wenn nicht mehr vorhanden
    bool InBackpack = false, Trash = false;
    int32_t Turns = 0;
    Tile Pivot{};
    std::vector<Tile> Tiles;
    bool AddEffect = false; // Panel hat ApplyAddToBackpackEffect gerufen, der Host löst ihn nach dem Ablegen aus
    bool Broken = false; // UInventoryItemInstance.Broken; kaputt zu heil heißt repariert (lager-handel-client)
    // lager-rezepte-client, seit Mod-Version 31: Zustand zu Beginn der Bearbeitung, wie der Client ihn sah. BaseRarity ist die Prüfsumme
    // des Objektnamens der Seltenheit (0 = unbekannt), BaseBroken der Kaputt-Zustand. Der Host findet damit unter mehreren Instanzen
    // gleicher Daten die gemeinte (ResolveSources) und bucht eine Reparatur nur, wenn der Client sie meldet (ClaimsRepair).
    uint32_t BaseRarity = 0;
    bool BaseBroken = false;
    bool operator==(const ItemState&) const = default;
};

// Eine Aufwertung (UInventoryComponent::UpgradeItems): Ablegen auf ein gleiches Item oder ein Rezept der Werkbank. Inputs
// sind Sources: Ausgangs-Items, die Belohnung (ChoiceSource) oder die Ausgabe einer früheren Aufwertung. Jede Eingabe steht
// als nicht mehr vorhanden im Edit. Data und Rarity sind die Objektnamen der Ausgabe, Output ihr Endstand.
struct Upgrade
{
    std::vector<uint16_t> Inputs;
    std::string Data, Rarity;
    ItemState Output;
    bool operator==(const Upgrade&) const = default;
};

// Ein Kauf beim Händler (UShopPanelItem::TryBuyItem): Data und Rarity sind die Objektnamen des gekauften Items, Cost der Preis,
// den das Panel des Clients verlangt hat, Output der Endstand des Items. Der Host legt das Item selbst an und bucht den Preis.
struct Purchase
{
    std::string Data, Rarity;
    int32_t Cost = 0;
    ItemState Output;
    bool operator==(const Purchase&) const = default;
};

// Eine Kopie im Kopierladen (UCopyShopPanel::FinalizeCopyItem): Original ist die Source eines Items des Ausgangsbilds, Cost der Preis,
// den das Panel des Clients verlangt hat, Output der Endstand der Kopie mit der Prüfsumme der Daten des Originals. Der Host kopiert seine
// eigene Instanz des Originals (Daten, Seltenheit, Zustand) und bucht den Preis.
struct Copy
{
    uint16_t Original = 0;
    int32_t Cost = 0;
    ItemState Output;
    bool operator==(const Copy&) const = default;
};

struct Edit
{
    uint64_t Id = 0;
    uint64_t Session = 0, Revision = 0; // Airdrop-Sitzung, 0 ohne Belohnung
    std::optional<uint8_t> Choice;      // gewählte Belohnung
    std::vector<ItemState> Items;       // nur geänderte Items, die Belohnung mit Source ChoiceSource
    std::vector<Tile> NewSlots;
    std::vector<Upgrade> Upgrades;      // in der Reihenfolge, in der sie liefen
    std::vector<Purchase> Purchases;    // Käufe beim Händler (opt-haendler-client)
    std::vector<Copy> Copies;           // Kopien im Kopierladen (opt-kopierladen)
    bool operator==(const Edit&) const = default;
};

// lager-edit-ablehnung: Warum der Host einen Edit ablehnt oder nur teilweise übernimmt. Die Zahl geht in der Antwort 0x304 an den
// Client, damit der Grund auch in seinem Log steht; vorher stand er nur im Log des Hosts.
enum class EditReason : uint8_t
{
    None,
    Malformed,       // Edit in sich ungültig
    NoInventory,     // Inventar des Clients beim Host nicht gefunden
    Session,         // Wahl passt nicht zur Airdrop-Sitzung
    ItemMissing,     // ein Item des Edits gibt es beim Host nicht
    NoFit,           // Zielfelder fehlen oder sind belegt
    ChoiceState,     // gewählte Belohnung mit anderem Zustand
    Breaks,          // ein heiles Item soll kaputt werden
    RewardSold,      // Belohnung verkauft
    PurchaseUnknown, // Kauf nennt unbekannte Daten
    PurchasePrice,   // Kaufpreis unter der Untergrenze
    Scrap,           // Schrott reicht nicht oder Preis ungültig
    Upgrade,         // eine Aufwertung besteht die Prüfung nicht
    ChoiceCreate,    // gewählte Belohnung ließ sich nicht anlegen
    Incomplete,      // übernommen, aber nicht jeder Schritt gelang
    CopyOriginal,    // Original einer Kopie gibt es beim Host nicht (opt-kopierladen, seit Mod-Version 18)
    Count,
};

constexpr const char* ReasonText(uint8_t Reason)
{
    constexpr const char* Texts[] = {"kein Grund",
                                     "Edit ungültig",
                                     "Inventar des Clients beim Host nicht gefunden",
                                     "Wahl passt nicht zur Airdrop-Sitzung",
                                     "ein Item des Edits gibt es beim Host nicht",
                                     "Zielfelder fehlen oder sind belegt",
                                     "gewählte Belohnung hat beim Host einen anderen Zustand",
                                     "ein heiles Item soll kaputt werden",
                                     "eine Belohnung lässt sich nicht verkaufen",
                                     "Kauf nennt unbekannte Daten",
                                     "Kaufpreis unter der Untergrenze",
                                     "Schrott reicht nicht oder Preis ungültig",
                                     "eine Aufwertung besteht die Prüfung des Hosts nicht",
                                     "gewählte Belohnung ließ sich nicht anlegen",
                                     "nicht jeder Schritt gelang",
                                     "Original einer Kopie gibt es beim Host nicht"};
    static_assert(sizeof(Texts) / sizeof(Texts[0]) == static_cast<size_t>(EditReason::Count));
    return Reason < static_cast<uint8_t>(EditReason::Count) ? Texts[Reason] : "unbekannter Grund";
}

// Urteil des Hosts über einen Edit. Abgelehnt heißt: nichts geändert. Übernommen und nicht vollständig heißt: Der Host hat
// geändert, aber nicht jeder Schritt gelang; der Client rollt dann nicht zurück, sein Stand kann vom Host abweichen.
struct Verdict
{
    bool Accepted = false;
    bool Complete = true;
    EditReason Reason = EditReason::None;
    bool operator==(const Verdict&) const = default;
};

constexpr Verdict Rejected(EditReason Reason)
{
    return {false, true, Reason};
}

constexpr Verdict Applied(bool Complete)
{
    return {true, Complete, Complete ? EditReason::None : EditReason::Incomplete};
}

// FNV-1a, gleich bei Host und Client.
constexpr uint32_t NameHash(std::string_view Name)
{
    uint32_t Hash = 2166136261u;
    for (const char C : Name)
        Hash = (Hash ^ static_cast<uint8_t>(C)) * 16777619u;
    return Hash ? Hash : 1;
}

// Gleiche Lage: beide außerhalb des Rucksacks, oder beide drin mit gleicher Drehung, gleichem Pivot und gleichen Feldern.
inline bool SamePlacement(const ItemState& A, const ItemState& B)
{
    if (A.InBackpack != B.InBackpack)
        return false;
    return !A.InBackpack || (A.Turns == B.Turns && A.Pivot == B.Pivot && A.Tiles == B.Tiles);
}

// Der Zustand zu Beginn (BaseRarity, BaseBroken) zählt hier nicht, er beschreibt nur, welches Item gemeint ist.
inline bool SameState(const ItemState& A, const ItemState& B)
{
    if (A.Present != B.Present)
        return false;
    return !A.Present || (SamePlacement(A, B) && A.Trash == B.Trash && A.AddEffect == B.AddEffect && A.Broken == B.Broken);
}

// lager-handel-client: verkauft = im Edit nicht mehr vorhanden mit RemoveContext SoldForScrap.
inline bool IsSold(const ItemState& Item)
{
    return !Item.Present && Item.RemoveContext == SoldForScrap;
}

// Repariert: vorher kaputt, im Ziel vorhanden und heil. Heil zu kaputt gibt es im Spiel nicht, der Host lehnt es ab.
inline bool IsRepair(const ItemState& Before, const ItemState& After)
{
    return Before.Present && Before.Broken && After.Present && !After.Broken;
}

// lager-rezepte-client, Host: Meldet der Client für dieses Item eine Reparatur? Zu Beginn kaputt, im Edit heil, und vorhanden oder Eingabe
// einer Aufwertung (Input). Bis Mod-Version 29 schloss der Host aus „bei mir kaputt, im Edit heil“ auf eine Reparatur. Löste er die Quelle
// auf eine andere Instanz gleicher Daten auf, reparierte er ein Item, das der Client nie angefasst hatte, und zog den Preis vom gemeinsamen
// Schrott ab (nachgestellt am 01.12.2026: heiler Revolver in den Rucksack gelegt, Host reparierte den kaputten zweiten für 18 Schrott).
constexpr bool ClaimsRepair(const ItemState& Want, bool Input)
{
    return Want.BaseBroken && !Want.Broken && (Want.Present || Input);
}

// Host: Schrott nach Verkäufen und Reparaturen eines Edits. Erst alle Verkäufe gutschreiben, dann jede Reparatur abziehen; so
// ist die Reihenfolge des Clients egal, denn er konnte nur mit genug Schrott reparieren. Leer, wenn ein Preis ungültig ist oder
// der Schrott für eine Reparatur nicht reicht.
// opt-haendler-client: Käufe zählen wie Reparaturen, sie kosten nach den Verkäufen. opt-kopierladen: Kopien ebenso, sie stehen bei den Käufen.
inline std::optional<int64_t> TradeBalance(int64_t Wallet, const std::vector<int32_t>& SellPrices, const std::vector<int32_t>& RepairPrices,
                                           const std::vector<int32_t>& BuyPrices = {})
{
    if (Wallet < 0)
        return std::nullopt;
    for (const int32_t Price : SellPrices)
    {
        if (Price < 0 || Price > MaxPrice)
            return std::nullopt;
        Wallet += Price;
    }
    for (const std::vector<int32_t>* Costs : {&BuyPrices, &RepairPrices})
        for (const int32_t Price : *Costs)
        {
            if (Price < 0 || Price > MaxPrice || Wallet < Price)
                return std::nullopt;
            Wallet -= Price;
        }
    return Wallet;
}

// lager-edit-stabil, Client: Schrott während einer lokalen Bearbeitung. Der Schrott ist gemeinsam und gehört dem Host; im Live-Test am
// 14.11.2026 gab der Host während der Lager-Bearbeitung des Clients aus (88 zu 50), der Client rechnete weiter mit 88 und der Host lehnte
// den Edit ab. Jetzt folgt die Anzeige auch während der Bearbeitung dem Host: Host-Stand plus eigene vorläufige Erlöse minus Kosten.
// Das Konto des Spiels klemmt bei 0 (AddAmount), darum merkt sich die Ansicht einen Fehlbetrag selbst. Host ist der zuletzt
// eingerechnete Stand des Hosts, Missing der Teil, der unter 0 läge.
struct ScrapView
{
    int64_t Host = 0;
    int64_t Missing = 0;
    bool operator==(const ScrapView&) const = default;
};

// Neuer Kontostand für die Anzeige, wenn der Host NewHost meldet und das Konto des Clients gerade Wallet zeigt. Die Änderung von Wallet
// seit dem letzten Aufruf sind die eigenen Züge (Verkauf, Reparatur, Kauf), die Änderung des Hosts kommt dazu.
constexpr int64_t Rebase(ScrapView& View, int64_t Wallet, int64_t NewHost)
{
    const int64_t Balance = Wallet - View.Missing + (NewHost - View.Host);
    View.Host = NewHost;
    View.Missing = Balance < 0 ? -Balance : 0;
    return Balance < 0 ? 0 : Balance;
}

// Vorprüfung vor dem Bestätigen. Der Host rechnet erst alle Verkäufe, dann Reparaturen und Käufe (TradeBalance); das geht genau dann
// auf, wenn der Stand des Hosts plus Erlöse minus Kosten nicht unter 0 fällt, also ohne Fehlbetrag. Die Preise rechnet der Host
// selbst; weichen sie ab (FreeRepairChance würfelt nur der Client), bleibt die Ablehnung der Rückfall.
constexpr bool ScrapCovers(const ScrapView& View)
{
    return View.Missing == 0;
}

// Was das Bestätigen im Lager nach der Vorprüfung tut. Reicht der Schrott, geht der Edit an den Host. Reicht er nicht, bleibt die
// Bearbeitung beim ersten Mal offen; Reparaturen lassen sich im Panel nicht zurücknehmen, und ohne Verkaufbares käme der Spieler nie
// weiter (der Host wartet auf ihn). Darum nimmt ein zweites Bestätigen ohne genug Schrott die Bearbeitung lokal zurück, wie eine
// Ablehnung des Hosts, nur ohne Rundreise; danach bestätigt der Spieler den Ausgangsstand oder bearbeitet neu.
enum class ShortConfirm : uint8_t
{
    Send,
    Block,
    Revert,
};

constexpr ShortConfirm OnLagerConfirm(bool Covers, bool BlockedBefore)
{
    return Covers ? ShortConfirm::Send : BlockedBefore ? ShortConfirm::Revert : ShortConfirm::Block;
}

inline std::vector<Tile> Sorted(std::vector<Tile> Tiles)
{
    std::sort(Tiles.begin(), Tiles.end());
    Tiles.erase(std::unique(Tiles.begin(), Tiles.end()), Tiles.end());
    return Tiles;
}

// opt-rucksack-ueberlappung: Feld, an dem die Anzeige eines Rucksack-Items ausgerichtet wird. Das native
// InventoryPanel.SnapRepresentationToTile rechnet Feld * 66 px als obere linke Ecke des Widgets und gleicht nur bei Drehung 1 und 3
// die vertauschte Breite und Höhe aus (Disassembly 0x5A9AB50). Daraus abgeleitet: Es erwartet die obere linke Ecke der belegten Fläche, nicht
// ZeroPivotTile: Bei gedrehten Items liegt der Pivot auf einem anderen Feld, die Anzeige stand dann versetzt.
inline Tile SnapTile(Tile Pivot, const std::vector<Tile>& Tiles)
{
    if (Tiles.empty())
        return Pivot;
    Tile Corner = Tiles.front();
    for (const Tile& At : Tiles)
    {
        Corner.first = std::min(Corner.first, At.first);
        Corner.second = std::min(Corner.second, At.second);
    }
    return Corner;
}

// Client: Edit aus Ausgangs- und Endstand. Base[i] hat Source i, Final enthält je Ausgangs-Item genau einen Eintrag
// (Present false, wenn weg) und höchstens eine Belohnung.
inline Edit Diff(const std::vector<ItemState>& Base, const std::vector<ItemState>& Final, const std::vector<Tile>& BaseSlots,
                 const std::vector<Tile>& FinalSlots)
{
    Edit Result;
    for (const ItemState& Item : Final)
    {
        if (Item.Source == ChoiceSource)
            Result.Items.push_back(Item);
        else if (Item.Source < Base.size() && !SameState(Base[Item.Source], Item))
            Result.Items.push_back(Item);
    }
    const std::vector<Tile> Before = Sorted(BaseSlots);
    for (const Tile& Slot : Sorted(FinalSlots))
        if (!std::binary_search(Before.begin(), Before.end(), Slot))
            Result.NewSlots.push_back(Slot);
    return Result;
}

// Prüft einen Edit ohne Spielzustand: Grenzen, eindeutige Quellen, Belohnung nur mit Wahl, keine doppelt belegten Felder.
// Aufwertungen: Jede Eingabe ist ein im Edit entferntes, nicht verkauftes Item, die Belohnung oder eine frühere, wieder verbrauchte
// Ausgabe und wird nur einmal verbraucht. Käufe: Jedes gekaufte Item hat seine eigene Quelle und ist heil. Was im Edit entsteht
// (Ausgabe, Kauf, Kopie), ist danach vorhanden, Eingabe einer späteren Aufwertung oder verkauft (aufwertung-verkauf, seit
// Mod-Version 32; das Spiel lässt ein eben aufgewertetes, gekauftes oder kopiertes Item sofort verkaufen). Liefert den Grund der
// ersten Verletzung fürs Log, nullptr bei einem gültigen Edit.
inline const char* Malformed(const Edit& Value)
{
    if (Value.Items.size() > MaxItems || Value.NewSlots.size() > MaxNewSlots || Value.Choice.value_or(uint8_t{0}) >= 8 ||
        Value.Upgrades.size() > MaxUpgrades || Value.Purchases.size() > MaxPurchases || Value.Copies.size() > MaxCopies)
        return "Grenze überschritten";
    std::set<uint16_t> Sources;
    std::set<Tile> Used;
    size_t Choices = 0;
    const auto Placement = [&](const ItemState& Item) -> const char*
    {
        if (Item.Tiles.size() > MaxItemTiles)
            return "zu viele Felder";
        if (!Item.Present || !Item.InBackpack)
            return Item.Tiles.empty() ? nullptr : "Felder ohne Rucksack";
        if (Item.Tiles.empty())
            return "im Rucksack ohne Felder";
        for (const Tile& At : Item.Tiles)
            if (!Used.insert(At).second)
                return "Feld doppelt belegt";
        return nullptr;
    };
    for (const ItemState& Item : Value.Items)
    {
        if (Item.Source >= CopySourceBase && Item.Source != ChoiceSource)
            return "Item mit Quelle einer Aufwertung, eines Kaufs oder einer Kopie";
        if (!Sources.insert(Item.Source).second)
            return "Quelle doppelt";
        if (const char* Why = Placement(Item))
            return Why;
        if (Item.RemoveContext > MaxRemoveContext || (Item.Present && Item.RemoveContext != 0))
            return "Entfernen-Kontext ungültig";
        if (IsSold(Item) && Item.Source == ChoiceSource)
            return "Belohnung verkauft";
        Choices += Item.Source == ChoiceSource;
    }
    if (Choices != (Value.Choice ? 1u : 0u))
        return "Belohnung und Wahl passen nicht";
    if (Choices != 0 && Value.Session == 0)
        return "Wahl ohne Sitzung";
    for (size_t K = 0; K < Value.Purchases.size(); ++K)
    {
        const Purchase& Next = Value.Purchases[K];
        if (Next.Data.empty() || Next.Data.size() > MaxObjectName || Next.Rarity.size() > MaxObjectName || Next.Cost < 0 || Next.Cost > MaxPrice)
            return "Kauf: Name oder Preis ungültig";
        if (Next.Output.Source != PurchaseSource(K) || Next.Output.DataHash != NameHash(Next.Data))
            return "Kauf: Item passt nicht";
        if (Next.Output.Broken)
            return "Kauf: Item kaputt";
        if (Next.Output.RemoveContext > MaxRemoveContext || (Next.Output.Present && Next.Output.RemoveContext != 0))
            return "Kauf: Entfernen-Kontext ungültig";
        if (const char* Why = Placement(Next.Output))
            return Why;
    }
    // opt-kopierladen: Das Original ist ein Item des Ausgangsbilds. Die Kopie darf kaputt sein, die native Kopie übernimmt den Zustand.
    for (size_t K = 0; K < Value.Copies.size(); ++K)
    {
        const Copy& Next = Value.Copies[K];
        if (Next.Original >= CopySourceBase || Next.Cost < 0 || Next.Cost > MaxPrice)
            return "Kopie: Original oder Preis ungültig";
        if (Next.Output.Source != CopySource(K) || !Next.Output.DataHash)
            return "Kopie: Item passt nicht";
        const auto Same = std::find_if(Value.Items.begin(), Value.Items.end(), [&](const ItemState& Item) { return Item.Source == Next.Original; });
        if (Same != Value.Items.end() && Same->DataHash != Next.Output.DataHash)
            return "Kopie: Daten weichen vom Original ab";
        if (Next.Output.RemoveContext > MaxRemoveContext || (Next.Output.Present && Next.Output.RemoveContext != 0))
            return "Kopie: Entfernen-Kontext ungültig";
        if (const char* Why = Placement(Next.Output))
            return Why;
    }
    std::set<uint16_t> Consumed;
    for (size_t K = 0; K < Value.Upgrades.size(); ++K)
    {
        const Upgrade& Next = Value.Upgrades[K];
        if (Next.Inputs.empty() || Next.Inputs.size() > MaxUpgradeInputs || Next.Data.empty() || Next.Data.size() > MaxObjectName ||
            Next.Rarity.size() > MaxObjectName)
            return "Aufwertung: Eingaben oder Namen ungültig";
        if (Next.Output.Source != UpgradeSource(K) || Next.Output.DataHash != NameHash(Next.Data))
            return "Aufwertung: Ausgabe passt nicht";
        if (const char* Why = Placement(Next.Output))
            return Why;
        // aufwertung-verkauf: Der Kontext geht beim Host in RemoveFromInventory, seit die Ausgabe verkauft sein darf.
        if (Next.Output.RemoveContext > MaxRemoveContext || (Next.Output.Present && Next.Output.RemoveContext != 0))
            return "Aufwertung: Entfernen-Kontext der Ausgabe ungültig";
        for (const uint16_t Input : Next.Inputs)
        {
            if (!Consumed.insert(Input).second)
                return "Aufwertung: Eingabe doppelt verbraucht";
            if (IsPurchaseSource(Input))
            {
                const size_t From = Input - PurchaseSourceBase;
                if (From >= Value.Purchases.size())
                    return "Aufwertung: Eingabe aus unbekanntem Kauf";
                if (Value.Purchases[From].Output.Present)
                    return "Aufwertung: gekauftes Item noch vorhanden";
                if (IsSold(Value.Purchases[From].Output))
                    return "Aufwertung: Eingabe verkauft";
                continue;
            }
            if (IsCopySource(Input))
            {
                const size_t From = Input - CopySourceBase;
                if (From >= Value.Copies.size())
                    return "Aufwertung: Eingabe aus unbekannter Kopie";
                if (Value.Copies[From].Output.Present)
                    return "Aufwertung: kopiertes Item noch vorhanden";
                if (IsSold(Value.Copies[From].Output))
                    return "Aufwertung: Eingabe verkauft";
                continue;
            }
            if (Input >= UpgradeSourceBase && Input != ChoiceSource)
            {
                const size_t From = Input - UpgradeSourceBase;
                if (From >= K)
                    return "Aufwertung: Eingabe aus späterer Aufwertung";
                if (Value.Upgrades[From].Output.Present)
                    return "Aufwertung: verbrauchte Ausgabe noch vorhanden";
                if (IsSold(Value.Upgrades[From].Output))
                    return "Aufwertung: Eingabe verkauft";
                continue;
            }
            const auto It = std::find_if(Value.Items.begin(), Value.Items.end(), [&](const ItemState& Item) { return Item.Source == Input; });
            if (It == Value.Items.end())
                return "Aufwertung: Eingabe fehlt im Edit";
            if (It->Present)
                return "Aufwertung: Eingabe noch vorhanden";
            if (IsSold(*It)) // verkauft und aufgewertet zugleich geht nicht
                return "Aufwertung: Eingabe verkauft";
        }
    }
    // Ein gekauftes oder kopiertes Item verschwindet nur als Eingabe einer Aufwertung oder verkauft.
    for (size_t K = 0; K < Value.Purchases.size(); ++K)
        if (!Value.Purchases[K].Output.Present && !Consumed.contains(PurchaseSource(K)) && !IsSold(Value.Purchases[K].Output))
            return "Kauf: Item verschwunden ohne Aufwertung oder Verkauf";
    for (size_t K = 0; K < Value.Copies.size(); ++K)
        if (!Value.Copies[K].Output.Present && !Consumed.contains(CopySource(K)) && !IsSold(Value.Copies[K].Output))
            return "Kopie: Item verschwunden ohne Aufwertung oder Verkauf";
    return nullptr;
}

inline bool WellFormed(const Edit& Value)
{
    return Malformed(Value) == nullptr;
}

// aufwertung-verkauf, Host: Quellen der im Edit entstandenen Items, die der Client im selben Edit verkauft hat, in der Reihenfolge
// Ausgaben, Käufe, Kopien. Der Host legt sie erst an und verkauft sie dann; den Preis liest er von seiner neuen Instanz. Im Live-Test am
// 02.12.2026 verwarf der Client eine Bearbeitung mit drei Aufwertungen ganz, weil er danach eine Ausgabe verkauft hatte.
inline std::vector<uint16_t> SoldCreated(const Edit& Value)
{
    std::vector<uint16_t> Result;
    for (size_t K = 0; K < Value.Upgrades.size(); ++K)
        if (IsSold(Value.Upgrades[K].Output))
            Result.push_back(UpgradeSource(K));
    for (size_t K = 0; K < Value.Purchases.size(); ++K)
        if (IsSold(Value.Purchases[K].Output))
            Result.push_back(PurchaseSource(K));
    for (size_t K = 0; K < Value.Copies.size(); ++K)
        if (IsSold(Value.Copies[K].Output))
            Result.push_back(CopySource(K));
    return Result;
}

// Sources, die eine Aufwertung verbraucht. Der Host entfernt sie nicht selbst, das macht UpgradeItems.
inline std::set<uint16_t> ConsumedSources(const Edit& Value)
{
    std::set<uint16_t> Result;
    for (const Upgrade& Next : Value.Upgrades)
        Result.insert(Next.Inputs.begin(), Next.Inputs.end());
    return Result;
}

// Art eines Items für die Regeln: Prüfsummen der Objektnamen von ItemData und Rarity, 0 = keine. Level ist der Rang der Seltenheit
// (URarity.RarityValue, negativ = unbekannt; die niedrigste Seltenheit des Spiels kann den Rang 0 haben), Broken der Kaputt-Zustand;
// beide zählen nur für die Zutaten eines Rezepts (IsRecipe).
struct ItemKind
{
    uint32_t Data = 0, Rarity = 0;
    float Level = -1;
    bool Broken = false;
    bool operator==(const ItemKind&) const = default;
};

// Ablegen auf ein gleiches Item (InventoryPanel.UpgradeDroppedItem): zwei Eingaben mit denselben Daten, die Ausgabe hat
// dieselben Daten und die nächste Seltenheit (URarity.NextUpgradableRarity) einer Eingabe. Next[i] gehört zu Inputs[i].
inline bool IsMerge(const std::vector<ItemKind>& Inputs, const std::vector<uint32_t>& Next, ItemKind Output)
{
    if (Inputs.size() != 2 || Next.size() != 2 || !Inputs[0].Data || Inputs[0].Data != Inputs[1].Data || Output.Data != Inputs[0].Data ||
        !Output.Rarity)
        return false;
    return Output.Rarity == Next[0] || Output.Rarity == Next[1];
}

// Ein Rezept der Werkbank (FRecipeTableRow): Ausgabe und benötigte Items. Rarity 0 heißt ohne Vorgabe.
struct Recipe
{
    ItemKind Output;
    std::vector<ItemKind> Required;
};

// Passt eine Eingabe als Zutat? Wie die Werkbank des Spiels (lager-rezepte-client, Live-Test 01.12.2026: Dynamit verlangt Feuerwerk und
// Granate in Selten, der Client fertigte es mit einem Feuerwerk in Episch, der Host verlangte genau Selten und lehnte ab): gleiche Daten,
// nicht kaputt, und ist eine Seltenheit vorgegeben, dann genau sie oder eine mit höherem Rang. Das Spiel vergleicht dafür
// URarity.RarityValue von Item und Vorgabe und nimmt jede Zutat für sich, auch mit verschiedenem Abstand zur Vorgabe. Ohne bekannten
// Rang (Level negativ) bleibt es bei genau der Seltenheit.
constexpr bool IsIngredient(const ItemKind& Need, const ItemKind& Have)
{
    if (!Need.Data || Need.Data != Have.Data || Have.Broken)
        return false;
    return !Need.Rarity || Need.Rarity == Have.Rarity || (Need.Level >= 0 && Have.Level > Need.Level);
}

// Passt die Aufwertung zu einem Rezept? Jede benötigte Zutat braucht eine eigene Eingabe, die als Zutat passt (IsIngredient).
// Gibt das Rezept eine Seltenheit vor, muss die Ausgabe sie haben. Ohne Vorgabe ruft die Werkbank
// UpgradeItems ohne Seltenheit (lager-rezepte-client, Minigun im Live-Test am 28.11.2026): Die Ausgabe hat dann Seltenheit 0, und der Host
// ruft UpgradeItems ebenso ohne Seltenheit, das Spiel entscheidet bei beiden gleich. Eine genannte Seltenheit muss die einer Eingabe sein.
inline bool IsRecipe(const std::vector<Recipe>& Recipes, const std::vector<ItemKind>& Inputs, ItemKind Output)
{
    if (Inputs.empty() || Inputs.size() > MaxUpgradeInputs || !Output.Data)
        return false;
    for (const Recipe& Candidate : Recipes)
    {
        if (Candidate.Output.Data != Output.Data || Candidate.Required.size() != Inputs.size())
            continue;
        if (Candidate.Output.Rarity ? Candidate.Output.Rarity != Output.Rarity
                                    : Output.Rarity &&
                                          std::none_of(Inputs.begin(), Inputs.end(), [&](const ItemKind& In) { return In.Rarity == Output.Rarity; }))
            continue;
        std::vector<size_t> Order(Inputs.size());
        for (size_t i = 0; i < Order.size(); ++i)
            Order[i] = i;
        do
        {
            bool All = true;
            for (size_t i = 0; i < Order.size() && All; ++i)
                All = IsIngredient(Candidate.Required[i], Inputs[Order[i]]);
            if (All)
                return true;
        } while (std::next_permutation(Order.begin(), Order.end()));
    }
    return false;
}

// lager-rezepte-client, Host: eine Instanz im Inventar des Clients, wie der Host sie sieht (Prüfsummen wie ItemKind).
struct HostItem
{
    uint32_t Data = 0, Rarity = 0;
    bool Broken = false;
    bool operator==(const HostItem&) const = default;
};

// Ergebnis für ein Item des Edits: Platz der Instanz in MyItems des Hosts und ob Platz, Daten, Seltenheit und Kaputt-Zustand so stimmen,
// wie der Client sie meldet. NoItem: keine Instanz mit diesen Daten frei.
inline constexpr size_t NoItem = static_cast<size_t>(-1);
struct ResolvedSource
{
    size_t At = NoItem;
    bool Exact = false; // Daten, Seltenheit und Kaputt-Zustand stimmen
    bool operator==(const ResolvedSource&) const = default;
};

// Host: Ordnet jedem Item des Edits eine eigene Instanz zu. Die Quelle ist der Platz in MyItems, wie der Client ihn sieht. Bis Mod-Version 29
// nahm der Host die Instanz an diesem Platz, sobald nur die Daten stimmten, sonst die erste freie mit gleichen Daten. Weicht die
// Reihenfolge beim Client ab (nach einer Ablehnung, siehe RestoredOrder), traf das eine andere Instanz gleicher Daten: Im Live-Test am
// 01.12.2026 legte der Client zwei Rollerblades in Ungewöhnlich zusammen, der Host nahm eins in Ungewöhnlich und eins in Selten und lehnte
// ab („lassen sich nativ nicht zusammen aufwerten“). Jetzt in vier Durchgängen über alle Items, damit ein Ersatz keinem Item die Instanz an
// seinem eigenen Platz wegnimmt: 1. am Platz, alles stimmt; 2. irgendwo frei, alles stimmt; 3. am Platz, nur die Daten stimmen;
// 4. irgendwo frei, nur die Daten stimmen. Eine unbekannte Seltenheit (BaseRarity 0) passt zu jeder. Die Wahl (ChoiceSource) bleibt ohne
// Instanz, sie entsteht erst.
inline std::vector<ResolvedSource> ResolveSources(const std::vector<ItemState>& Wanted, const std::vector<HostItem>& Have)
{
    std::vector<ResolvedSource> Result(Wanted.size());
    std::vector<bool> Taken(Have.size());
    const auto Fits = [&](const ItemState& Want, size_t At, bool Exact)
    {
        if (At >= Have.size() || Taken[At] || !Want.DataHash || Have[At].Data != Want.DataHash)
            return false;
        return !Exact || ((!Want.BaseRarity || Want.BaseRarity == Have[At].Rarity) && Want.BaseBroken == Have[At].Broken);
    };
    for (int Pass = 0; Pass < 4; ++Pass)
        for (size_t i = 0; i < Wanted.size(); ++i)
        {
            const ItemState& Want = Wanted[i];
            if (Want.Source == ChoiceSource || Result[i].At != NoItem)
                continue;
            const bool Exact = Pass < 2;
            size_t Found = NoItem;
            if (Pass % 2 == 0)
                Found = Fits(Want, Want.Source, Exact) ? Want.Source : NoItem;
            else
                for (size_t At = 0; At < Have.size() && Found == NoItem; ++At)
                    if (Fits(Want, At, Exact))
                        Found = At;
            if (Found != NoItem)
            {
                Taken[Found] = true;
                Result[i] = {Found, Exact};
            }
        }
    return Result;
}

// Host: Passt der Edit in den Rucksack? Slots sind die vorhandenen Felder, Others die Felder, die Items außerhalb des
// Edits belegen. Jedes Zielfeld muss existieren oder neu sein und darf nicht von einem anderen Item belegt sein.
inline bool Fits(const Edit& Value, const std::vector<Tile>& Slots, const std::vector<Tile>& Others)
{
    const std::set<Tile> Existing(Slots.begin(), Slots.end()), Taken(Others.begin(), Others.end());
    const std::set<Tile> Fresh(Value.NewSlots.begin(), Value.NewSlots.end());
    const auto Ok = [&](const ItemState& Item)
    {
        if (Item.Present && Item.InBackpack)
            for (const Tile& At : Item.Tiles)
                if ((!Existing.contains(At) && !Fresh.contains(At)) || Taken.contains(At))
                    return false;
        return true;
    };
    return std::all_of(Value.Items.begin(), Value.Items.end(), Ok) &&
           std::all_of(Value.Upgrades.begin(), Value.Upgrades.end(), [&](const Upgrade& Next) { return Ok(Next.Output); }) &&
           std::all_of(Value.Purchases.begin(), Value.Purchases.end(), [&](const Purchase& Next) { return Ok(Next.Output); }) &&
           std::all_of(Value.Copies.begin(), Value.Copies.end(), [&](const Copy& Next) { return Ok(Next.Output); });
}

enum class StepKind : uint8_t
{
    Repair,       // RepairItem, vor dem Ablegen (lager-handel-client)
    Unplace,      // UnoccupyBackpackSlots und RemoveFromBackpack
    Remove,       // RemoveFromInventory
    Add,          // AddToInventory (nur beim Zurückrollen eines verbrauchten Items)
    DestroySlots, // lokal angelegte Felder wieder entfernen (Zurückrollen)
    CreateSlots,  // Server_CreateSlotsFromBagItem
    Place,        // SetTurns, SetZeroPivotTile, AddToBackpack, OccupyBackpackSlots
    Trash,        // UpdateIsTrash
    Break,        // nur beim Zurückrollen: lokal reparierten Zustand wieder kaputt setzen
};

struct Step
{
    StepKind Kind;
    size_t Item = 0; // Index in Current/Target, bei Feldschritten ohne Bedeutung
    bool operator==(const Step&) const = default;
};

// Reihenfolge der nativen Aufrufe, um von Current nach Target zu kommen (gleich lange Listen, je Item ein Paar). Erst alle
// Items aus dem Rucksack nehmen, dann entfernen und Felder anlegen, zuletzt neu ablegen: so blockieren getauschte Items
// einander nicht.
inline std::vector<Step> Plan(const std::vector<ItemState>& Current, const std::vector<ItemState>& Target, bool CreateSlots,
                              bool DestroySlots)
{
    std::vector<Step> Steps;
    for (size_t i = 0; i < Current.size() && i < Target.size(); ++i)
        if (IsRepair(Current[i], Target[i]))
            Steps.push_back({StepKind::Repair, i});
    std::vector<bool> Unplaced(Current.size());
    for (size_t i = 0; i < Current.size() && i < Target.size(); ++i)
        if (Current[i].Present && Current[i].InBackpack && (!Target[i].Present || !SamePlacement(Current[i], Target[i])))
        {
            Steps.push_back({StepKind::Unplace, i});
            Unplaced[i] = true;
        }
    for (size_t i = 0; i < Current.size() && i < Target.size(); ++i)
        if (Current[i].Present && !Target[i].Present)
            Steps.push_back({StepKind::Remove, i});
    for (size_t i = 0; i < Current.size() && i < Target.size(); ++i)
        if (!Current[i].Present && Target[i].Present)
            Steps.push_back({StepKind::Add, i});
    if (DestroySlots)
        Steps.push_back({StepKind::DestroySlots, 0});
    if (CreateSlots)
        Steps.push_back({StepKind::CreateSlots, 0});
    for (size_t i = 0; i < Current.size() && i < Target.size(); ++i)
        if (Target[i].Present && Target[i].InBackpack && (Unplaced[i] || !Current[i].Present || !Current[i].InBackpack))
            Steps.push_back({StepKind::Place, i});
    for (size_t i = 0; i < Current.size() && i < Target.size(); ++i)
        if (Target[i].Present && Target[i].Trash != (Current[i].Present && Current[i].Trash))
            Steps.push_back({StepKind::Trash, i});
    // lager-edit-stabil: auch ein Item, das erst der Schritt Add zurückbringt (lokal repariert, dann als Eingabe einer Aufwertung
    // verbraucht). Vorher fehlte Break dafür, erst ein zweiter Durchgang setzte es wieder kaputt (Live-Test 14.11.2026, Pistole).
    for (size_t i = 0; i < Current.size() && i < Target.size(); ++i)
        if (Target[i].Present && Target[i].Broken && !Current[i].Broken)
            Steps.push_back({StepKind::Break, i});
    return Steps;
}

// Client, airdrop-belohnung-aufwertung: Zustand einer Anzeige-Instanz der Airdrop-Auswahl nach dem nativen Bestätigen.
struct ShownChoice
{
    bool Alive = false, Reward = false, InInventory = false;
    bool Consumed = false; // Eingabe einer lokal aufgezeichneten Aufwertung
};

// Client: gewählte Belohnung. Bevorzugt die Instanz, die keine Belohnung mehr ist und im Inventar liegt, dann eine ohne Inventar
// (ein Rucksack kann schon verbraucht sein). Live-Test 14.11.2026: Eine auf ein gleiches Item gelegte Belohnung ist Eingabe der
// Aufwertung und wurde nicht als Wahl erkannt („Wahl=keine“), die Bearbeitung wurde zurückgenommen. Vermutung: Seit #244 liegt sie
// sofort nicht mehr im Inventar und bleibt in der Anzeige Belohnung. Auch sie gilt jetzt als gewählt.
inline std::optional<uint32_t> PickChoice(const std::vector<ShownChoice>& Shown)
{
    for (int Pass = 0; Pass < 2; ++Pass)
        for (uint32_t i = 0; i < Shown.size(); ++i)
            if (Shown[i].Alive && !Shown[i].Reward && (Pass == 1 || Shown[i].InInventory))
                return i;
    for (uint32_t i = 0; i < Shown.size(); ++i)
        if (Shown[i].Consumed)
            return i;
    return std::nullopt;
}

// lager-edit-stabil: Rohe Lage eines Items, auch außerhalb des Rucksacks. Das Panel setzt Pivot und Drehung beim Ziehen lokal; nimmt ein
// Edit oder das Zurückrollen das Item aus dem Rucksack, bleiben sie beim Client neu, beim Host alt. ItemState und Plan sehen sie dort
// nicht (SamePlacement), der Desync-Melder zählt sie aber mit: Nach der Ablehnung am 14.11.2026 meldete er dauerhaft „ABWEICHUNG
// Inventar“, obwohl das Zurückrollen vollständig war (Feuerzeug, Ratte, Revolver lagen kurz im Rucksack und wieder im Lager).
struct Loose
{
    Tile Pivot{};
    int32_t Turns = 0;
    bool InBackpack = false;
    bool Present = true;
    bool operator==(const Loose&) const = default;
};

// Muss das Item auf seine Ausgangslage zurück? Nur vorhanden und außerhalb des Rucksacks; im Rucksack gilt die Lage aus dem Edit oder
// dem Plan, und genau die setzt auch der Host.
constexpr bool NeedsLooseRestore(const Loose& Start, const Loose& Now)
{
    return Now.Present && !Now.InBackpack && (Now.Pivot != Start.Pivot || Now.Turns != Start.Turns);
}

// lager-rezepte-client: Reihenfolge von MyItems nach dem Zurückrollen. Eine Bearbeitung nimmt verbrauchte, verkaufte und als Rucksack
// eingelöste Items lokal aus MyItems, das Zurückrollen legt sie mit AddToInventory wieder hinein, aber an anderer Stelle. Der Host hat
// sein Array nie geändert und repliziert es darum nicht neu. Die Quelle eines Items im Edit ist sein Platz in MyItems: Nach einer
// Ablehnung zeigten die Quellen des nächsten Edits beim Host auf andere Items (Live-Test 01.12.2026: dieselben Items erst als Quellen
// 3, 4, 7 …, nach der Rücknahme als 0 bis 16). Liefert die Items aus Now in der Reihenfolge von Base; was in Base fehlt, folgt dahinter
// in seiner Reihenfolge aus Now. Was in Now fehlt, lässt die Funktion aus.
template <typename Item>
std::vector<Item> RestoredOrder(const std::vector<Item>& Base, const std::vector<Item>& Now)
{
    std::vector<Item> Result;
    Result.reserve(Now.size());
    for (const Item& Next : Base)
        if (std::find(Now.begin(), Now.end(), Next) != Now.end() && std::find(Result.begin(), Result.end(), Next) == Result.end())
            Result.push_back(Next);
    for (const Item& Next : Now)
        if (std::find(Base.begin(), Base.end(), Next) == Base.end())
            Result.push_back(Next);
    return Result;
}
}
