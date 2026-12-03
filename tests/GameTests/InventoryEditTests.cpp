#include <doctest.h>

#include "Game/InventoryEditPlan.h"

using namespace Game::InventoryEdit;

namespace
{
ItemState Placed(uint16_t Source, std::vector<Tile> Tiles, int32_t Turns = 0)
{
    ItemState Item;
    Item.Source = Source;
    Item.DataHash = 100 + Source;
    Item.InBackpack = true;
    Item.Turns = Turns;
    Item.Pivot = Tiles.front();
    Item.Tiles = Sorted(std::move(Tiles));
    return Item;
}

ItemState Stored(uint16_t Source)
{
    ItemState Item;
    Item.Source = Source;
    Item.DataHash = 100 + Source;
    return Item;
}

ItemState Gone(ItemState Item, uint8_t Context = 3)
{
    Item.Present = false;
    Item.InBackpack = false;
    Item.Tiles.clear();
    Item.RemoveContext = Context;
    return Item;
}
}

TEST_CASE("Inventar-Edit enthält nur geänderte Items, die Wahl und neue Felder")
{
    const std::vector<ItemState> Base{Placed(0, {{0, 0}, {1, 0}}), Stored(1), Placed(2, {{0, 1}})};
    ItemState Choice = Placed(0, {{3, -1}});
    Choice.Source = ChoiceSource;
    const std::vector<ItemState> Final{Placed(0, {{0, 0}, {1, 0}}), Gone(Base[1]), Placed(2, {{1, 1}}, 1), Choice};
    const Edit Value = Diff(Base, Final, {{0, 0}, {1, 0}, {0, 1}, {1, 1}}, {{1, 1}, {0, 0}, {1, 0}, {0, 1}, {3, -1}, {2, 0}});
    REQUIRE(Value.Items.size() == 3);
    CHECK(Value.Items[0].Source == 1);
    CHECK_FALSE(Value.Items[0].Present);
    CHECK(Value.Items[1].Source == 2);
    CHECK(Value.Items[2].Source == ChoiceSource);
    CHECK(Value.NewSlots == std::vector<Tile>{{2, 0}, {3, -1}});
}

TEST_CASE("Gleiche Lage ignoriert Drehung und Pivot außerhalb des Rucksacks")
{
    ItemState A = Stored(1), B = Stored(1);
    B.Turns = 3;
    B.Pivot = {4, 4};
    CHECK(SamePlacement(A, B));
    CHECK(SameState(A, B));
    B.Trash = true;
    CHECK_FALSE(SameState(A, B));
    CHECK_FALSE(SamePlacement(Placed(0, {{0, 0}}), Placed(0, {{0, 0}}, 1)));
    CHECK(SameState(Gone(Placed(0, {{0, 0}})), Gone(Stored(0), 0)));
}

TEST_CASE("Inventar-Edit prüft Form, Grenzen und doppelte Felder")
{
    Edit Value;
    Value.Items = {Placed(0, {{0, 0}}), Placed(1, {{1, 0}})};
    CHECK(WellFormed(Value));
    Value.Items[1].Tiles.push_back({0, 0});
    CHECK_FALSE(WellFormed(Value));
    Value.Items = {Placed(0, {{0, 0}}), Placed(0, {{1, 0}})};
    CHECK_FALSE(WellFormed(Value)); // dieselbe Quelle zweimal
    Value.Items = {Stored(0)};
    Value.Items[0].Tiles = {{0, 0}};
    CHECK_FALSE(WellFormed(Value)); // Felder ohne Rucksack
    ItemState Choice = Stored(0);
    Choice.Source = ChoiceSource;
    Value.Items = {Choice};
    CHECK_FALSE(WellFormed(Value)); // Belohnung ohne Wahl
    Value.Choice = uint8_t{1};
    CHECK_FALSE(WellFormed(Value)); // Wahl ohne Sitzung
    Value.Session = 4;
    CHECK(WellFormed(Value));
    Value.NewSlots.resize(MaxNewSlots + 1);
    CHECK_FALSE(WellFormed(Value));
}

TEST_CASE("Host nimmt einen Edit nur an, wenn die Zielfelder frei sind oder neu entstehen")
{
    Edit Value;
    Value.Items = {Placed(0, {{0, 0}, {1, 0}})};
    CHECK(Fits(Value, {{0, 0}, {1, 0}}, {}));
    CHECK_FALSE(Fits(Value, {{0, 0}}, {}));
    Value.NewSlots = {{1, 0}};
    CHECK(Fits(Value, {{0, 0}}, {}));
    CHECK_FALSE(Fits(Value, {{0, 0}, {1, 0}}, {{1, 0}})); // von einem Item außerhalb des Edits belegt
    Value.Items = {Gone(Placed(0, {{0, 0}}))};
    CHECK(Fits(Value, {}, {{0, 0}}));
}

TEST_CASE("Plan nimmt erst alles aus dem Rucksack, dann Felder, dann neue Ablage")
{
    // Tausch zweier Items, ein Rucksack verbraucht, neue Felder.
    const std::vector<ItemState> Current{Placed(0, {{0, 0}}), Placed(1, {{1, 0}}), Stored(2)};
    const std::vector<ItemState> Target{Placed(0, {{1, 0}}), Placed(1, {{0, 0}}), Gone(Stored(2))};
    const auto Steps = Plan(Current, Target, true, false);
    const std::vector<Step> Expected{{StepKind::Unplace, 0}, {StepKind::Unplace, 1}, {StepKind::Remove, 2}, {StepKind::CreateSlots, 0},
                                     {StepKind::Place, 0},   {StepKind::Place, 1}};
    CHECK(Steps == Expected);
}

TEST_CASE("Plan ohne Änderung ist leer, Lager und Papierkorb ohne Rucksackschritte")
{
    const std::vector<ItemState> Same{Placed(0, {{0, 0}}), Stored(1)};
    CHECK(Plan(Same, Same, false, false).empty());
    ItemState Trashed = Stored(1);
    Trashed.Trash = true;
    const std::vector<ItemState> Target{Stored(0), Trashed};
    const std::vector<Step> Expected{{StepKind::Unplace, 0}, {StepKind::Trash, 1}};
    CHECK(Plan(Same, Target, false, false) == Expected);
}

TEST_CASE("Zurückrollen legt verbrauchte Items zurück und entfernt lokale Felder und Belohnungen")
{
    // Aktuell beim Client: Rucksack verbraucht, Wahl liegt auf einem neuen Feld. Ziel: Ausgangsstand.
    ItemState Choice = Placed(0, {{3, -1}});
    Choice.Source = ChoiceSource;
    ItemState ChoiceGone = Gone(Choice);
    const std::vector<ItemState> Current{Gone(Stored(0)), Choice};
    const std::vector<ItemState> Target{Stored(0), ChoiceGone};
    const std::vector<Step> Expected{{StepKind::Unplace, 1}, {StepKind::Remove, 1}, {StepKind::Add, 0}, {StepKind::DestroySlots, 0}};
    CHECK(Plan(Current, Target, false, true) == Expected);
}

TEST_CASE("Vorgemerkter Rucksackeffekt kommt in den Edit, ändert aber keinen Plan ohne neue Ablage")
{
    const std::vector<ItemState> Base{Placed(0, {{0, 0}})};
    ItemState Effect = Base[0];
    Effect.AddEffect = true;
    CHECK(Diff(Base, {Effect}, {{0, 0}}, {{0, 0}}).Items.size() == 1);
    CHECK(Plan(Base, {Effect}, false, false).empty());
    const std::vector<Step> Expected{{StepKind::Place, 0}};
    CHECK(Plan({Stored(0)}, {Effect}, false, false) == Expected);
}

TEST_CASE("Namensprüfsumme ist stabil und nie null")
{
    static_assert(NameHash("DA_Revolver") == NameHash("DA_Revolver"));
    CHECK(NameHash("DA_Revolver") != NameHash("DA_Pistol"));
    CHECK(NameHash("") != 0);
}

namespace
{
// Zwei gleiche Pistolen werden zu einer aufgewertet, die Ausgabe liegt auf dem Feld der zweiten.
Edit MergeEdit()
{
    Edit Value;
    Value.Items = {Gone(Placed(0, {{0, 0}})), Gone(Stored(1))};
    Upgrade Next;
    Next.Inputs = {1, 0};
    Next.Data = "ItemData_Pistol";
    Next.Rarity = "Rarity_Uncommon";
    Next.Output = Placed(0, {{0, 0}});
    Next.Output.Source = UpgradeSource(0);
    Next.Output.DataHash = NameHash(Next.Data);
    Value.Upgrades = {Next};
    return Value;
}
}

TEST_CASE("Aufwertung im Edit: Eingaben entfernt, Ausgabe mit eigener Quelle und Feldern")
{
    Edit Value = MergeEdit();
    CHECK(WellFormed(Value));
    CHECK(ConsumedSources(Value) == std::set<uint16_t>{0, 1});
    CHECK(Fits(Value, {{0, 0}}, {}));
    CHECK_FALSE(Fits(Value, {{0, 0}}, {{0, 0}})); // Feld der Ausgabe von einem fremden Item belegt

    auto Present = Value;
    Present.Items[0] = Placed(0, {{1, 0}});
    CHECK_FALSE(WellFormed(Present)); // Eingabe noch vorhanden
    CHECK(std::string(Malformed(Present)) == "Aufwertung: Eingabe noch vorhanden");
    CHECK(Malformed(Value) == nullptr);
    // opt-airdrop-edit-ungueltig: Belohnung aufgewertet und danach erneut aus der Anzeige aufgenommen.
    Edit Again;
    Again.Session = 14;
    Again.Choice = uint8_t{2};
    Again.Items = {Gone(Placed(0, {{0, 0}})), Placed(ChoiceSource, {{1, 0}})};
    Again.Upgrades = Value.Upgrades;
    Again.Upgrades[0].Inputs = {ChoiceSource, 0};
    CHECK(std::string(Malformed(Again)) == "Aufwertung: Eingabe noch vorhanden");
    Again.Items[1] = Gone(Stored(ChoiceSource)); // nach dem Entfernen beim Client
    CHECK(WellFormed(Again));
    auto Missing = Value;
    Missing.Items.pop_back();
    CHECK_FALSE(WellFormed(Missing)); // Eingabe fehlt im Edit
    auto Twice = Value;
    Twice.Upgrades[0].Inputs = {0, 0};
    CHECK_FALSE(WellFormed(Twice));
    auto WrongSource = Value;
    WrongSource.Upgrades[0].Output.Source = UpgradeSource(1);
    CHECK_FALSE(WellFormed(WrongSource));
    auto WrongHash = Value;
    WrongHash.Upgrades[0].Data = "ItemData_Revolver";
    CHECK_FALSE(WellFormed(WrongHash));
    auto Overlap = Value;
    Overlap.Items.push_back(Placed(2, {{0, 0}}));
    CHECK_FALSE(WellFormed(Overlap)); // Ausgabe und Item auf demselben Feld
    auto ItemWithUpgradeSource = Value;
    ItemWithUpgradeSource.Items.push_back(Stored(UpgradeSource(0)));
    CHECK_FALSE(WellFormed(ItemWithUpgradeSource));
    auto TooMany = Value;
    TooMany.Upgrades[0].Inputs = {0, 1, 2, 3, 4};
    CHECK_FALSE(WellFormed(TooMany));
}

TEST_CASE("Aufwertungen lassen sich verketten, die frühere Ausgabe muss dann verbraucht sein")
{
    Edit Value = MergeEdit();
    Value.Upgrades[0].Output = Gone(Value.Upgrades[0].Output);
    Value.Items.push_back(Gone(Stored(2)));
    Upgrade Second = Value.Upgrades[0];
    Second.Inputs = {UpgradeSource(0), 2};
    Second.Rarity = "Rarity_Rare";
    Second.Output = Placed(0, {{0, 0}});
    Second.Output.Source = UpgradeSource(1);
    Second.Output.DataHash = NameHash(Second.Data);
    Value.Upgrades.push_back(Second);
    CHECK(WellFormed(Value));
    CHECK(ConsumedSources(Value) == std::set<uint16_t>{0, 1, 2, UpgradeSource(0)});

    auto Kept = Value;
    Kept.Upgrades[0].Output = Placed(0, {{1, 1}});
    Kept.Upgrades[0].Output.Source = UpgradeSource(0);
    Kept.Upgrades[0].Output.DataHash = NameHash(Kept.Upgrades[0].Data);
    CHECK_FALSE(WellFormed(Kept)); // Ausgabe 0 noch vorhanden, aber als Eingabe verbraucht
    auto Forward = Value;
    Forward.Upgrades[0].Inputs = {UpgradeSource(1), 1};
    CHECK_FALSE(WellFormed(Forward)); // Eingabe aus einer späteren Aufwertung
}

TEST_CASE("Aufwertung mit der Belohnung als Eingabe braucht die Wahl")
{
    Edit Value;
    ItemState Choice = Gone(Stored(0));
    Choice.Source = ChoiceSource;
    Value.Items = {Gone(Placed(0, {{0, 0}})), Choice};
    Value.Choice = uint8_t{1};
    Value.Session = 3;
    Upgrade Next;
    Next.Inputs = {0, ChoiceSource};
    Next.Data = "ItemData_Pistol";
    Next.Output = Placed(0, {{0, 0}});
    Next.Output.Source = UpgradeSource(0);
    Next.Output.DataHash = NameHash(Next.Data);
    Value.Upgrades = {Next};
    CHECK(WellFormed(Value));
    Value.Choice.reset();
    Value.Items.pop_back();
    CHECK_FALSE(WellFormed(Value));
}

TEST_CASE("Ablegen auf ein gleiches Item: gleiche Daten, Ausgabe in der nächsten Seltenheit")
{
    const ItemKind Common{1, 10}, Other{2, 10};
    CHECK(IsMerge({Common, Common}, {11, 11}, {1, 11}));
    CHECK(IsMerge({Common, {1, 11}}, {11, 12}, {1, 12}));
    CHECK_FALSE(IsMerge({Common, Common}, {11, 11}, {1, 12})); // übersprungene Seltenheit
    CHECK_FALSE(IsMerge({Common, Common}, {11, 11}, {2, 11})); // andere Daten
    CHECK_FALSE(IsMerge({Common, Other}, {11, 11}, {1, 11}));
    CHECK_FALSE(IsMerge({Common, Common}, {0, 0}, {1, 0}));     // keine nächste Seltenheit
    CHECK_FALSE(IsMerge({Common, Common, Common}, {11, 11, 11}, {1, 11}));
}

TEST_CASE("Rezept der Werkbank: Zutaten in beliebiger Reihenfolge, Seltenheit nur wenn vorgegeben")
{
    const std::vector<Recipe> Recipes{{{50, 0}, {{1, 0}, {2, 0}}}, {{60, 77}, {{3, 10}}}};
    CHECK(IsRecipe(Recipes, {{2, 10}, {1, 10}}, {50, 10}));
    CHECK_FALSE(IsRecipe(Recipes, {{2, 10}, {1, 10}}, {50, 99})); // Seltenheit keiner Zutat
    CHECK_FALSE(IsRecipe(Recipes, {{2, 10}, {2, 10}}, {50, 10})); // Zutat fehlt
    CHECK_FALSE(IsRecipe(Recipes, {{1, 10}}, {50, 10}));          // zu wenige
    CHECK(IsRecipe(Recipes, {{3, 10}}, {60, 77}));
    CHECK_FALSE(IsRecipe(Recipes, {{3, 11}}, {60, 77}));          // Zutat in falscher Seltenheit
    CHECK_FALSE(IsRecipe(Recipes, {{3, 10}}, {60, 10}));          // Ausgabe ohne vorgegebene Seltenheit
    CHECK_FALSE(IsRecipe({}, {{3, 10}}, {60, 77}));
}

TEST_CASE("lager-rezepte-client: Werkbank ohne Seltenheit, wie die Minigun im Live-Test am 28.11.2026")
{
    // AK47, SMG und Magazine zur Minigun, Rezept ohne Vorgabe. Die Werkbank ruft UpgradeItems ohne Seltenheit, die Ausgabe kam
    // als {Minigun, 0}; der Host lehnte jede solche Bearbeitung ab.
    const std::vector<Recipe> Recipes{{{70, 0}, {{1, 0}, {2, 0}, {3, 0}}}, {{60, 77}, {{3, 0}}}};
    CHECK(IsRecipe(Recipes, {{1, 12}, {2, 11}, {3, 10}}, {70, 0}));
    CHECK(IsRecipe(Recipes, {{3, 10}, {1, 12}, {2, 11}}, {70, 0}));
    CHECK_FALSE(IsRecipe(Recipes, {{1, 12}, {2, 11}}, {70, 0}));        // Zutat fehlt
    CHECK_FALSE(IsRecipe(Recipes, {{1, 12}, {2, 11}, {1, 10}}, {70, 0})); // falsche Zutat
    CHECK_FALSE(IsRecipe(Recipes, {{3, 10}}, {60, 0}));                    // vorgegebene Seltenheit fehlt
    CHECK_FALSE(IsRecipe(Recipes, {{3, 10}}, {80, 0}));                    // kein Rezept zu dieser Ausgabe
}

namespace
{
// Kette aus Count Aufwertungen über Count + 1 Ausgangs-Items: die erste legt Item 0 auf Item 1, jede weitere ihre Vorgängerin auf das
// nächste Item. Nur die letzte Ausgabe bleibt, im Rucksack.
Edit Chain(size_t Count)
{
    Edit Value;
    Value.Id = 1;
    for (uint16_t i = 0; i <= Count; ++i)
        Value.Items.push_back(Gone(Stored(i)));
    for (size_t K = 0; K < Count; ++K)
    {
        Upgrade Next;
        Next.Inputs = {K == 0 ? uint16_t{0} : UpgradeSource(K - 1), static_cast<uint16_t>(K + 1)};
        Next.Data = "ItemData_Knife";
        Next.Rarity = "Rarity_1_Uncommon";
        Next.Output = Gone(Stored(UpgradeSource(K)));
        if (K + 1 == Count)
            Next.Output = Placed(UpgradeSource(K), {{0, 0}});
        Next.Output.DataHash = NameHash(Next.Data);
        Value.Upgrades.push_back(std::move(Next));
    }
    return Value;
}
}

TEST_CASE("lager-rezepte-client: mehr als 8 Aufwertungen in einem Edit, Grenze erst über allen Quellen")
{
    // Live-Test am 28.11.2026: Bei 9 Aufwertungen verwarf der Client die ganze Bearbeitung („Grenze überschritten“).
    CHECK(Malformed(Chain(9)) == nullptr);
    CHECK(Malformed(Chain(MaxItems - 1)) == nullptr); // jedes Ausgangs-Item verbraucht
    static_assert(MaxUpgrades == MaxItems + MaxPurchases + MaxCopies);
    Edit TooMany = Chain(9);
    TooMany.Upgrades.resize(MaxUpgrades + 1, TooMany.Upgrades.back());
    CHECK(std::string(Malformed(TooMany)) == "Grenze überschritten");
}

TEST_CASE("lager-handel-client: Reparatur steht im Edit, Plan repariert vor dem Ablegen")
{
    ItemState Broken = Stored(0);
    Broken.Broken = true;
    ItemState Repaired = Placed(0, {{0, 0}});
    CHECK(IsRepair(Broken, Repaired));
    CHECK_FALSE(IsRepair(Repaired, Broken));
    CHECK_FALSE(IsRepair(Broken, Gone(Repaired, SoldForScrap)));
    CHECK_FALSE(SameState(Broken, Stored(0))); // nur der Zustand geändert

    const Edit Value = Diff({Broken, Stored(1)}, {Stored(0), Stored(1)}, {}, {});
    REQUIRE(Value.Items.size() == 1);
    CHECK(Value.Items[0].Source == 0);
    CHECK_FALSE(Value.Items[0].Broken);

    const auto Steps = Plan({Broken}, {Repaired}, false, false);
    REQUIRE(Steps.size() == 2);
    CHECK(Steps[0] == Step{StepKind::Repair, 0});
    CHECK(Steps[1] == Step{StepKind::Place, 0});

    // Zurückrollen beim Client: erst aus dem Rucksack, dann wieder kaputt.
    const auto Back = Plan({Repaired}, {Broken}, false, false);
    REQUIRE(Back.size() == 2);
    CHECK(Back[0] == Step{StepKind::Unplace, 0});
    CHECK(Back[1] == Step{StepKind::Break, 0});
}

TEST_CASE("lager-handel-client: Verkauf nicht für die Wahl und nicht für eine verbrauchte Eingabe")
{
    Edit Sold;
    Sold.Items = {Gone(Placed(0, {{0, 0}}), SoldForScrap)};
    CHECK(WellFormed(Sold));
    CHECK(IsSold(Sold.Items[0]));
    CHECK_FALSE(IsSold(Gone(Stored(0)))); // UsedAsIngredient
    const auto Steps = Plan({Placed(0, {{0, 0}})}, Sold.Items, false, false);
    REQUIRE(Steps.size() == 2);
    CHECK(Steps[0] == Step{StepKind::Unplace, 0});
    CHECK(Steps[1] == Step{StepKind::Remove, 0});

    auto PresentWithContext = Sold;
    PresentWithContext.Items[0] = Stored(0);
    PresentWithContext.Items[0].RemoveContext = SoldForScrap;
    CHECK_FALSE(WellFormed(PresentWithContext));
    auto UnknownContext = Sold;
    UnknownContext.Items[0].RemoveContext = 4;
    CHECK_FALSE(WellFormed(UnknownContext));

    Edit SoldChoice;
    SoldChoice.Items = {Gone(Stored(ChoiceSource), SoldForScrap)};
    SoldChoice.Choice = uint8_t{0};
    SoldChoice.Session = 1;
    CHECK_FALSE(WellFormed(SoldChoice));

    Edit SoldInput = MergeEdit();
    SoldInput.Items[1].RemoveContext = SoldForScrap; // verkauft und zugleich aufgewertet
    CHECK_FALSE(WellFormed(SoldInput));
}

TEST_CASE("aufwertung-verkauf: Ausgabe einer Aufwertung im selben Edit verkauft")
{
    // Live-Test am 02.12.2026: drei Aufwertungen (Pistole, SMG, Pistole), danach eine Ausgabe verkauft. Der Client verwarf die ganze
    // Bearbeitung („Aufwertung: Ausgabe verkauft“). Das Spiel erlaubt den Verkauf, der Edit trägt ihn jetzt.
    Edit Value;
    Value.Id = 1;
    for (uint16_t i = 0; i < 6; ++i)
        Value.Items.push_back(Gone(Stored(i)));
    const auto Add = [&](std::vector<uint16_t> Inputs, const char* Data, const char* Rarity, ItemState Output)
    {
        Upgrade Next;
        Next.Inputs = std::move(Inputs);
        Next.Data = Data;
        Next.Rarity = Rarity;
        Next.Output = std::move(Output);
        Next.Output.Source = UpgradeSource(Value.Upgrades.size());
        Next.Output.DataHash = NameHash(Data);
        Value.Upgrades.push_back(std::move(Next));
    };
    Add({0, 1}, "ItemData_Pistol", "Rarity_1_Uncommon", Placed(0, {{0, 0}}));
    Add({2, 3}, "ItemData_SMG", "Rarity_2_Rare", Gone(Stored(0), SoldForScrap));
    Add({4, 5}, "ItemData_Pistol", "Rarity_1_Uncommon", Placed(0, {{1, 0}}));
    CHECK(Malformed(Value) == nullptr);
    CHECK(SoldCreated(Value) == std::vector<uint16_t>{UpgradeSource(1)});
    CHECK(ConsumedSources(Value) == std::set<uint16_t>{0, 1, 2, 3, 4, 5});
    CHECK(Fits(Value, {{0, 0}, {1, 0}}, {}));

    // Host: Die Ausgabe ist nach UpgradeItems vorhanden, der Plan nimmt sie heraus und entfernt sie (mit SoldForScrap).
    const ItemState Made = Placed(UpgradeSource(1), {{2, 0}});
    const auto Steps = Plan({Made}, {Value.Upgrades[1].Output}, false, false);
    REQUIRE(Steps.size() == 2);
    CHECK(Steps[0] == Step{StepKind::Unplace, 0});
    CHECK(Steps[1] == Step{StepKind::Remove, 0});

    // Verkauft und zugleich Eingabe einer späteren Aufwertung geht nicht.
    auto SoldThenUsed = Value;
    SoldThenUsed.Upgrades[2].Inputs = {4, UpgradeSource(1)};
    SoldThenUsed.Items[5] = Stored(5);
    CHECK(std::string(Malformed(SoldThenUsed)) == "Aufwertung: Eingabe verkauft");
    // Der Entfernen-Kontext der Ausgabe wird jetzt geprüft wie bei jedem Item.
    auto UnknownContext = Value;
    UnknownContext.Upgrades[1].Output.RemoveContext = MaxRemoveContext + 1;
    CHECK(std::string(Malformed(UnknownContext)) == "Aufwertung: Entfernen-Kontext der Ausgabe ungültig");
    auto PresentWithContext = Value;
    PresentWithContext.Upgrades[0].Output.RemoveContext = SoldForScrap;
    CHECK(std::string(Malformed(PresentWithContext)) == "Aufwertung: Entfernen-Kontext der Ausgabe ungültig");
}

TEST_CASE("lager-handel-client: Schrott erst aus Verkäufen, dann für Reparaturen")
{
    CHECK(TradeBalance(10, {}, {}) == 10);
    CHECK(TradeBalance(10, {5, 7}, {}) == 22);
    CHECK(TradeBalance(10, {}, {10}) == 0);
    CHECK_FALSE(TradeBalance(10, {}, {11}));
    CHECK(TradeBalance(0, {8}, {8}) == 0);       // Verkauf bezahlt die Reparatur, Reihenfolge egal
    CHECK(TradeBalance(3, {4}, {5, 2}) == 0);
    CHECK_FALSE(TradeBalance(3, {4}, {5, 3}));
    CHECK_FALSE(TradeBalance(10, {-1}, {}));     // ungültiger Preis
    CHECK_FALSE(TradeBalance(10, {}, {-1}));
    CHECK_FALSE(TradeBalance(10, {2000000}, {})); // unplausibel hoch
    CHECK_FALSE(TradeBalance(-1, {}, {}));
}

namespace
{
Purchase Bought(size_t K, const std::string& Data, int32_t Cost, std::vector<Tile> Tiles = {})
{
    Purchase Next;
    Next.Data = Data;
    Next.Rarity = "Rarity_0_Common";
    Next.Cost = Cost;
    Next.Output = Tiles.empty() ? Stored(PurchaseSource(K)) : Placed(PurchaseSource(K), std::move(Tiles));
    Next.Output.DataHash = NameHash(Data);
    return Next;
}
}

TEST_CASE("opt-haendler-client: Kauf im Edit mit eigener Quelle, im Lager oder im Rucksack")
{
    Edit Value;
    Value.Id = 1;
    Value.Purchases = {Bought(0, "ItemData_Pistol", 30), Bought(1, "ItemData_Knife", 12, {{0, 0}})};
    CHECK(WellFormed(Value));
    CHECK(IsPurchaseSource(PurchaseSource(0)));
    CHECK_FALSE(IsPurchaseSource(UpgradeSource(0)));
    CHECK_FALSE(IsPurchaseSource(ChoiceSource));
    CHECK(Fits(Value, {{0, 0}}, {}));
    CHECK_FALSE(Fits(Value, {{0, 0}}, {{0, 0}})); // Feld von einem fremden Item belegt
    CHECK_FALSE(Fits(Value, {}, {}));             // Feld gibt es nicht

    auto WrongSource = Value;
    WrongSource.Purchases[1].Output.Source = PurchaseSource(0);
    CHECK_FALSE(WellFormed(WrongSource));
    auto WrongHash = Value;
    WrongHash.Purchases[0].Data = "ItemData_Revolver";
    CHECK_FALSE(WellFormed(WrongHash));
    auto Negative = Value;
    Negative.Purchases[0].Cost = -1;
    CHECK_FALSE(WellFormed(Negative));
    auto TooDear = Value;
    TooDear.Purchases[0].Cost = MaxPrice + 1;
    CHECK_FALSE(WellFormed(TooDear));
    auto Broken = Value;
    Broken.Purchases[0].Output.Broken = true;
    CHECK_FALSE(WellFormed(Broken));
    auto Vanished = Value;
    Vanished.Purchases[0].Output = Gone(Vanished.Purchases[0].Output, 0);
    CHECK_FALSE(WellFormed(Vanished)); // gekauft und weg, ohne Aufwertung oder Verkauf
    // aufwertung-verkauf: gekauft und im selben Edit wieder verkauft, wie es das Spiel erlaubt.
    auto Sold = Value;
    Sold.Purchases[0].Output = Gone(Sold.Purchases[0].Output, SoldForScrap);
    CHECK(WellFormed(Sold));
    CHECK(SoldCreated(Sold) == std::vector<uint16_t>{PurchaseSource(0)});
    auto Overlap = Value;
    Overlap.Items.push_back(Placed(0, {{0, 0}}));
    CHECK_FALSE(WellFormed(Overlap));
    auto ItemWithPurchaseSource = Value;
    ItemWithPurchaseSource.Items.push_back(Stored(PurchaseSource(0)));
    CHECK_FALSE(WellFormed(ItemWithPurchaseSource));
    auto TooMany = Value;
    TooMany.Purchases.clear();
    for (size_t K = 0; K <= MaxPurchases; ++K)
        TooMany.Purchases.push_back(Bought(K, "ItemData_Pistol", 1));
    CHECK_FALSE(WellFormed(TooMany));
}

TEST_CASE("opt-haendler-client: gekauftes Item als Eingabe einer Aufwertung")
{
    Edit Value;
    Value.Id = 1;
    ItemState Old = Stored(0);
    Old.DataHash = NameHash("ItemData_Pistol");
    Value.Items = {Gone(Old)};
    Value.Purchases = {Bought(0, "ItemData_Pistol", 30)};
    Value.Purchases[0].Output = Gone(Value.Purchases[0].Output);
    Upgrade Next;
    Next.Inputs = {0, PurchaseSource(0)};
    Next.Data = "ItemData_Pistol";
    Next.Rarity = "Rarity_1_Uncommon";
    Next.Output = Placed(UpgradeSource(0), {{0, 0}});
    Next.Output.DataHash = NameHash(Next.Data);
    Value.Upgrades = {Next};
    CHECK(WellFormed(Value));
    CHECK(ConsumedSources(Value) == std::set<uint16_t>{0, PurchaseSource(0)});

    auto StillThere = Value;
    StillThere.Purchases[0].Output = Stored(PurchaseSource(0));
    StillThere.Purchases[0].Output.DataHash = NameHash("ItemData_Pistol");
    CHECK_FALSE(WellFormed(StillThere)); // verbraucht und zugleich vorhanden
    auto Unknown = Value;
    Unknown.Upgrades[0].Inputs = {0, PurchaseSource(1)};
    CHECK_FALSE(WellFormed(Unknown));
    auto SoldAndUsed = Value;
    SoldAndUsed.Purchases[0].Output.RemoveContext = SoldForScrap;
    CHECK(std::string(Malformed(SoldAndUsed)) == "Aufwertung: Eingabe verkauft");
}

TEST_CASE("opt-haendler-client: Käufe kosten nach den Verkäufen, zusammen mit Reparaturen")
{
    CHECK(TradeBalance(30, {}, {}, {30}) == 0);
    CHECK_FALSE(TradeBalance(29, {}, {}, {30}));
    CHECK(TradeBalance(10, {25}, {}, {30}) == 5);   // Verkauf bezahlt den Kauf
    CHECK(TradeBalance(40, {}, {10}, {30}) == 0);
    CHECK_FALSE(TradeBalance(39, {}, {10}, {30}));
    CHECK_FALSE(TradeBalance(100, {}, {}, {-1}));
    CHECK_FALSE(TradeBalance(2000000, {}, {}, {MaxPrice + 1}));
}

namespace
{
// opt-kopierladen: k-te Kopie des Ausgangs-Items Original, im Lager oder auf Tiles.
Copy Copied(size_t K, uint16_t Original, int32_t Cost, std::vector<Tile> Tiles = {})
{
    Copy Next;
    Next.Original = Original;
    Next.Cost = Cost;
    Next.Output = Tiles.empty() ? Stored(CopySource(K)) : Placed(CopySource(K), std::move(Tiles));
    Next.Output.DataHash = 100 + Original; // Daten des Originals
    return Next;
}
}

TEST_CASE("opt-kopierladen: Kopie im Edit mit eigener Quelle, kaputt erlaubt, Original aus dem Ausgangsbild")
{
    Edit Value;
    Value.Id = 1;
    Value.Copies = {Copied(0, 2, 11)};
    CHECK(WellFormed(Value));
    CHECK(IsCopySource(CopySource(0)));
    CHECK_FALSE(IsCopySource(PurchaseSource(0)));
    CHECK_FALSE(IsCopySource(UpgradeSource(0)));
    CHECK_FALSE(IsCopySource(ChoiceSource));
    CHECK_FALSE(IsPurchaseSource(CopySource(0)));
    CHECK(Fits(Value, {}, {}));

    // Die native Kopie übernimmt den Zustand des Originals: eine kaputte Kopie ist gültig, anders als ein Kauf.
    auto Broken = Value;
    Broken.Copies[0].Output.Broken = true;
    CHECK(WellFormed(Broken));
    // Im Rucksack: Felder zählen wie bei jedem Item.
    auto Worn = Value;
    Worn.Copies[0] = Copied(0, 2, 11, {{0, 0}});
    CHECK(WellFormed(Worn));
    CHECK(Fits(Worn, {{0, 0}}, {}));
    CHECK_FALSE(Fits(Worn, {{0, 0}}, {{0, 0}}));
    auto Overlap = Worn;
    Overlap.Items.push_back(Placed(0, {{0, 0}}));
    CHECK_FALSE(WellFormed(Overlap));
    // Das Original steht im Edit mit anderen Daten: ungültig. Mit denselben Daten (etwa verschoben) gültig.
    auto Moved = Value;
    Moved.Items.push_back(Placed(2, {{1, 0}}));
    CHECK(WellFormed(Moved));
    auto OtherData = Moved;
    OtherData.Items.back().DataHash = 999;
    CHECK_FALSE(WellFormed(OtherData));

    auto WrongSource = Value;
    WrongSource.Copies[0].Output.Source = CopySource(1);
    CHECK_FALSE(WellFormed(WrongSource));
    auto NoHash = Value;
    NoHash.Copies[0].Output.DataHash = 0;
    CHECK_FALSE(WellFormed(NoHash));
    for (const uint16_t Original : {CopySource(0), PurchaseSource(0), UpgradeSource(0), ChoiceSource})
    {
        auto NotBase = Value;
        NotBase.Copies[0].Original = Original;
        CHECK_FALSE(WellFormed(NotBase)); // nur ein Item des Ausgangsbilds lässt sich kopieren
    }
    auto Negative = Value;
    Negative.Copies[0].Cost = -1;
    CHECK_FALSE(WellFormed(Negative));
    auto TooDear = Value;
    TooDear.Copies[0].Cost = MaxPrice + 1;
    CHECK_FALSE(WellFormed(TooDear));
    auto Vanished = Value;
    Vanished.Copies[0].Output = Gone(Vanished.Copies[0].Output, 0);
    CHECK_FALSE(WellFormed(Vanished)); // kopiert und weg, ohne Aufwertung oder Verkauf
    // aufwertung-verkauf: kopiert und im selben Edit verkauft.
    auto Sold = Value;
    Sold.Copies[0].Output = Gone(Sold.Copies[0].Output, SoldForScrap);
    CHECK(WellFormed(Sold));
    CHECK(SoldCreated(Sold) == std::vector<uint16_t>{CopySource(0)});
    auto ItemWithCopySource = Value;
    ItemWithCopySource.Items.push_back(Stored(CopySource(0)));
    CHECK_FALSE(WellFormed(ItemWithCopySource));
    auto TooMany = Value;
    TooMany.Copies.clear();
    for (size_t K = 0; K <= MaxCopies; ++K)
        TooMany.Copies.push_back(Copied(K, 2, 1));
    CHECK_FALSE(WellFormed(TooMany));
}

TEST_CASE("opt-kopierladen: Original und Kopie zusammen aufgewertet")
{
    Edit Value;
    Value.Id = 1;
    Value.Items = {Gone(Stored(2))};
    Value.Copies = {Copied(0, 2, 11)};
    Value.Copies[0].Output = Gone(Value.Copies[0].Output);
    Upgrade Next;
    Next.Inputs = {2, CopySource(0)};
    Next.Data = "ItemData_SMG";
    Next.Rarity = "Rarity_2_Rare";
    Next.Output = Placed(UpgradeSource(0), {{0, 0}});
    Next.Output.DataHash = NameHash(Next.Data);
    Value.Upgrades = {Next};
    CHECK(WellFormed(Value));
    CHECK(ConsumedSources(Value) == std::set<uint16_t>{2, CopySource(0)});

    auto StillThere = Value;
    StillThere.Copies[0] = Copied(0, 2, 11);
    CHECK_FALSE(WellFormed(StillThere)); // verbraucht und zugleich vorhanden
    auto Unknown = Value;
    Unknown.Upgrades[0].Inputs = {2, CopySource(1)};
    CHECK_FALSE(WellFormed(Unknown));
    auto SoldAndUsed = Value;
    SoldAndUsed.Copies[0].Output.RemoveContext = SoldForScrap;
    CHECK(std::string(Malformed(SoldAndUsed)) == "Aufwertung: Eingabe verkauft");
}

TEST_CASE("opt-haendler-client: Untergrenze des Kaufpreises lässt Rabatte bis 75 % zu")
{
    CHECK(PurchaseFloor(12) == 3);
    CHECK(PurchaseFloor(24) == 6);
    CHECK(PurchaseFloor(3) == 0);
    CHECK(PurchaseFloor(0) == 0);
    CHECK(PurchaseFloor(-5) == 0);
    // Luftpumpe im Test: voller Preis 23 bis 24, Verkaufspreis 12, mit 75 % Rabatt etwa 6.
    CHECK(6 >= PurchaseFloor(12));
}

TEST_CASE("opt-rucksack-ueberlappung: Anzeige richtet sich an der oberen linken Ecke der belegten Felder aus")
{
    // Ungedreht liegt der Pivot auf der Ecke.
    CHECK(SnapTile({1, 2}, {{1, 2}, {2, 2}}) == Tile{1, 2});
    // Um 180 Grad gedreht liegt der Pivot am anderen Ende, die Ecke bleibt links.
    CHECK(SnapTile({2, 2}, {{1, 2}, {2, 2}}) == Tile{1, 2});
    // Um 90 Grad gedreht, Pivot unten.
    CHECK(SnapTile({0, 1}, {{0, 0}, {0, 1}}) == Tile{0, 0});
    // Nach links und oben erweiterter Rucksack: negative Felder, Winkel ohne Feld in der Ecke.
    CHECK(SnapTile({-3, 0}, {{-3, 0}, {-4, 0}, {-3, -1}}) == Tile{-4, -1});
    // Ohne Feldbelegung bleibt es beim Pivot.
    CHECK(SnapTile({5, 6}, {}) == Tile{5, 6});
}

TEST_CASE("lager-edit-ablehnung: Urteil des Hosts mit Grund, jeder Grund hat einen Text")
{
    CHECK(Rejected(EditReason::NoFit) == Verdict{false, true, EditReason::NoFit});
    CHECK(Applied(true) == Verdict{true, true, EditReason::None});
    CHECK(Applied(false) == Verdict{true, false, EditReason::Incomplete});
    for (uint8_t Reason = 0; Reason < static_cast<uint8_t>(EditReason::Count); ++Reason)
        CHECK(std::string(ReasonText(Reason)) != "unbekannter Grund");
    CHECK(std::string(ReasonText(static_cast<uint8_t>(EditReason::Count))) == "unbekannter Grund");
    CHECK(std::string(ReasonText(static_cast<uint8_t>(EditReason::Scrap))) == "Schrott reicht nicht oder Preis ungültig");
}

TEST_CASE("Airdrop: eine als Aufwertungseingabe verbrauchte Belohnung gilt als gewählt")
{
    // airdrop-belohnung-aufwertung, Live-Test 14.11.2026: Belohnung auf eine gleiche Pistole im Rucksack gelegt. Die Anzeige behält
    // die Instanz als Belohnung, im Inventar liegt sie nicht mehr. Früher hieß das „Wahl=keine“ und die Bearbeitung wurde zurückgenommen.
    ShownChoice Other{true, true, false, false}, Used{true, true, false, true};
    CHECK(PickChoice({Other, Used, Other}) == uint32_t{1});
    ShownChoice Deleted; // Instanz schon gelöscht, aber als Eingabe aufgezeichnet
    Deleted.Consumed = true;
    CHECK(PickChoice({Other, Deleted}) == uint32_t{1});
    CHECK_FALSE(PickChoice({Other, Other}).has_value());
    // Eine normal gewählte Belohnung hat Vorrang, im Inventar vor einer ohne Inventar.
    ShownChoice Taken{true, false, true, false}, Placed_{true, false, false, false};
    CHECK(PickChoice({Used, Placed_, Taken}) == uint32_t{2});
    CHECK(PickChoice({Used, Placed_}) == uint32_t{1});
}

TEST_CASE("Airdrop: Belohnung als Aufwertungseingabe ergibt einen gültigen Edit, mit und ohne Drehung")
{
    for (const int32_t Turns : {0, 1})
    {
        CAPTURE(Turns);
        // Ausgangsstand: Pistole (Quelle 0) im Rucksack, gedreht oder nicht.
        const std::vector<Tile> Tiles = Turns ? std::vector<Tile>{{0, 0}, {0, 1}} : std::vector<Tile>{{0, 0}, {1, 0}};
        const std::vector<ItemState> Base{Placed(0, Tiles, Turns), Stored(1)};
        // Endstand: Pistole und Belohnung verbraucht. Die Belohnung trägt noch ihre letzte Drehung, aber keine Felder mehr.
        ItemState Choice = Gone(Placed(0, Tiles, Turns), 0);
        Choice.Source = ChoiceSource;
        const std::vector<ItemState> Final{Gone(Base[0]), Base[1], Choice};
        Edit Value = Diff(Base, Final, Tiles, Tiles);
        Value.Session = 7;
        Value.Choice = uint8_t{1};
        REQUIRE(Value.Items.size() == 2);
        CHECK(Value.Items[1].Source == ChoiceSource);
        Upgrade Next;
        Next.Inputs = {ChoiceSource, 0};
        Next.Data = "ItemData_Pistol";
        Next.Rarity = "Rarity_1_Uncommon";
        Next.Output = Placed(0, Tiles, Turns);
        Next.Output.Source = UpgradeSource(0);
        Next.Output.DataHash = NameHash(Next.Data);
        Value.Upgrades = {Next};
        CHECK(Malformed(Value) == nullptr);
        CHECK(ConsumedSources(Value) == std::set<uint16_t>{0, ChoiceSource});

        // Klon-Schutz aus #244 bleibt: Liegt die verbrauchte Belohnung noch im Rucksack, ist der Edit ungültig.
        auto Clone = Value;
        Clone.Items[1] = Placed(ChoiceSource, {{3, 3}});
        CHECK(std::string(Malformed(Clone)) == "Aufwertung: Eingabe noch vorhanden");
        // Ohne Wahl fehlt die Belohnung als Quelle.
        auto NoPick = Value;
        NoPick.Choice.reset();
        CHECK_FALSE(WellFormed(NoPick));
    }
}

TEST_CASE("lager-edit-stabil: Schrott-Anzeige folgt dem Host auch während der Bearbeitung")
{
    // Live-Test 14.11.2026: Beginn bei 88, der Client verkauft für 12 und repariert für 30 (Anzeige 70), der Host gibt 38 aus.
    ScrapView View{88, 0};
    CHECK(Rebase(View, 70, 88) == 70); // ohne neuen Stand des Hosts bleibt die eigene Vorschau
    CHECK(Rebase(View, 70, 50) == 32); // Host 50, eigene Vorschau -18
    CHECK(View == ScrapView{50, 0});
    CHECK(ScrapCovers(View));
    // Der Host gibt weiter aus: Die Vorschau fiele unter 0, das Konto des Spiels klemmt bei 0, der Fehlbetrag bleibt gemerkt.
    CHECK(Rebase(View, 32, 10) == 0);
    CHECK(View == ScrapView{10, 8});
    CHECK(!ScrapCovers(View));
    // Ein Verkauf für 5 deckt den Fehlbetrag nicht, ein zweiter für 6 schon.
    CHECK(Rebase(View, 5, 10) == 0);
    CHECK(View.Missing == 3);
    CHECK(Rebase(View, 6, 10) == 3);
    CHECK(View == ScrapView{10, 0});
    // Bekommt der Host Schrott dazu, steigt die Anzeige um denselben Betrag.
    CHECK(Rebase(View, 3, 30) == 23);
}

TEST_CASE("lager-edit-stabil: Vorprüfung deckt sich mit der Rechnung des Hosts")
{
    // Host 50, Client verkauft für 12 und 8 und repariert für 30, 25 und 10: Der Host lehnt ab (50 + 20 - 65 = 5 reicht, 50 + 20 - 75 nicht).
    ScrapView View{88, 0};
    const int64_t Preview = 88 + 12 + 8 - 30 - 25 - 10; // 43
    CHECK(Rebase(View, Preview, 50) == 5);
    CHECK(ScrapCovers(View));
    CHECK(TradeBalance(50, {12, 8}, {30, 25, 10}) == 5);
    ScrapView Short{88, 0};
    CHECK(Rebase(Short, Preview - 10, 50) == 0); // noch eine Reparatur für 10
    CHECK(!ScrapCovers(Short));
    CHECK(!TradeBalance(50, {12, 8}, {30, 25, 10, 10}));
}

TEST_CASE("lager-edit-stabil: Zurückrollen setzt eine reparierte, dann verbrauchte Eingabe in einem Durchgang wieder kaputt")
{
    // Live-Test 14.11.2026: Pistole lokal repariert und als Eingabe einer Aufwertung verbraucht. Ziel ist der Ausgangsstand: vorhanden, kaputt.
    ItemState Start = Stored(0);
    Start.Broken = true;
    ItemState Consumed = Gone(Stored(0)); // nicht mehr im Inventar, das Item ist lokal heil
    const auto Steps = Plan({Consumed}, {Start}, false, false);
    const std::vector<Step> Expected{{StepKind::Add, 0}, {StepKind::Break, 0}};
    CHECK(Steps == Expected);
    // Schon kaputt: kein zweites Break.
    ItemState StillBroken = Consumed;
    StillBroken.Broken = true;
    CHECK(Plan({StillBroken}, {Start}, false, false) == std::vector<Step>{{StepKind::Add, 0}});
}

TEST_CASE("lager-edit-stabil: Lage außerhalb des Rucksacks geht beim Zurückrollen auf den Ausgangsstand")
{
    const Loose Start{{4, -2}, 1, false, true};
    // Im Lager gezogen und gedreht: zurück.
    CHECK(NeedsLooseRestore(Start, Loose{{-1, -1}, 1, false, true}));
    CHECK(NeedsLooseRestore(Start, Loose{{4, -2}, 3, false, true}));
    // Unverändert: nichts.
    CHECK_FALSE(NeedsLooseRestore(Start, Start));
    // Im Rucksack gilt die Lage aus dem Plan, nicht verändern.
    CHECK_FALSE(NeedsLooseRestore(Start, Loose{{0, 0}, 0, true, true}));
    // Nicht vorhanden (verkauft, verbraucht): nichts.
    CHECK_FALSE(NeedsLooseRestore(Start, Loose{{0, 0}, 0, false, false}));
    // Erst im Rucksack, beim Zurückrollen herausgenommen (Feuerzeug, Ratte, Revolver am 14.11.): Pivot vom Ziehen bleibt sonst stehen.
    const Loose WasPlaced{{-1, 0}, 2, false, true};
    CHECK(NeedsLooseRestore(Loose{{0, 0}, 0, false, true}, WasPlaced));
}

TEST_CASE("lager-edit-stabil: Bestätigen bei Fehlbetrag hält erst an, beim zweiten Mal nimmt es zurück")
{
    CHECK(OnLagerConfirm(true, false) == ShortConfirm::Send);
    CHECK(OnLagerConfirm(true, true) == ShortConfirm::Send); // inzwischen verkauft oder der Host hat Schrott bekommen
    CHECK(OnLagerConfirm(false, false) == ShortConfirm::Block);
    // Reparaturen lassen sich nicht zurücknehmen: Ohne Ausweg wartete der Host für immer auf den Client.
    CHECK(OnLagerConfirm(false, true) == ShortConfirm::Revert);
}

TEST_CASE("lager-edit-stabil: Beim Host ist Current immer vorhanden, Break bleibt dort aus")
{
    // Gewählte kaputte Belohnung: Host liest sie kaputt, Ziel kaputt, kein Break (das gäbe beim Host Ok = false).
    ItemState Reward = Stored(0);
    Reward.Broken = true;
    ItemState Goal = Placed(0, {{1, 1}});
    Goal.Broken = true;
    for (const Step& Next : Plan({Reward}, {Goal}, false, false))
        CHECK(Next.Kind != StepKind::Break);
}

TEST_CASE("lager-rezepte-client: Zutat mit höherer Seltenheit als im Rezept, wie das Dynamit im Live-Test am 01.12.2026")
{
    // DT_RecipeTable: Dynamit aus Feuerwerk und Granate, beide in Selten, ohne Vorgabe für die Ausgabe. Rang wie URarity.RarityValue.
    const uint32_t Firework = 1, Grenade = 2, Dynamite = 3, Uncommon = 11, Rare = 12, Epic = 13;
    const std::vector<Recipe> Recipes{{{Dynamite, 0}, {{Firework, Rare, 2.0f}, {Grenade, Rare, 2.0f}}}};
    const ItemKind RareGrenade{Grenade, Rare, 2.0f};
    // Genau die Vorgabe: ging schon immer.
    CHECK(IsRecipe(Recipes, {{Firework, Rare, 2.0f}, RareGrenade}, {Dynamite, 0}));
    // Live-Test: Feuerwerk in Episch, Granate in Selten. Die Werkbank des Spiels nimmt es, der Host lehnte ab.
    CHECK(IsRecipe(Recipes, {{Firework, Epic, 3.0f}, RareGrenade}, {Dynamite, 0}));
    CHECK(IsRecipe(Recipes, {RareGrenade, {Firework, Epic, 3.0f}}, {Dynamite, 0}));
    // Beide höher, mit verschiedenem Abstand zur Vorgabe: Das Spiel prüft jede Zutat für sich.
    CHECK(IsRecipe(Recipes, {{Firework, Epic, 3.0f}, {Grenade, 14, 4.0f}}, {Dynamite, 0}));
    // Unter der Vorgabe: nimmt auch das Spiel nicht.
    CHECK_FALSE(IsRecipe(Recipes, {{Firework, Uncommon, 1.0f}, RareGrenade}, {Dynamite, 0}));
    // Kaputte Zutat: nimmt das Spiel nicht, auch nicht in der richtigen Seltenheit.
    ItemKind Broken{Firework, Rare, 2.0f};
    Broken.Broken = true;
    CHECK_FALSE(IsRecipe(Recipes, {Broken, RareGrenade}, {Dynamite, 0}));
    CHECK_FALSE(IsIngredient(Recipes[0].Required[0], Broken));
    // Andere Daten bleiben falsch, egal wie selten.
    CHECK_FALSE(IsRecipe(Recipes, {{Grenade, Epic, 3.0f}, RareGrenade}, {Dynamite, 0}));
    // Ohne bekannten Rang (Feld nicht auflösbar) gilt weiter genau die Seltenheit des Rezepts.
    const std::vector<Recipe> NoLevels{{{Dynamite, 0}, {{Firework, Rare}, {Grenade, Rare}}}};
    CHECK(IsRecipe(NoLevels, {{Firework, Rare}, {Grenade, Rare}}, {Dynamite, 0}));
    CHECK_FALSE(IsRecipe(NoLevels, {{Firework, Epic}, {Grenade, Rare}}, {Dynamite, 0}));
    // Die niedrigste Seltenheit hat im Spiel den Rang 0 (gelesen am 01.12.2026: Gewöhnlich 0 bis Ultimativ 6): UZI verlangt eine Pistole in
    // Gewöhnlich, eine in Ungewöhnlich passt auch. Rang 0 ist also ein bekannter Rang.
    CHECK(IsIngredient({Firework, 10, 0.0f}, {Firework, Uncommon, 1.0f}));
    CHECK_FALSE(IsIngredient({Firework, Uncommon, 1.0f}, {Firework, 10, 0.0f}));
    // Zutat ohne Vorgabe im Rezept: jede Seltenheit, aber nicht kaputt.
    CHECK(IsIngredient({Firework, 0}, {Firework, Uncommon, 1.0f}));
    CHECK_FALSE(IsIngredient({Firework, 0}, Broken));
}

TEST_CASE("lager-rezepte-client: Quellen nach vertauschter Reihenfolge, wie die Rollerblades im Live-Test am 01.12.2026")
{
    const uint32_t Blades = 1, Grenade = 2, Firework = 3, Uncommon = 11, Rare = 12, Epic = 13;
    // Host: Rollerblades Selten, Ungewöhnlich, Ungewöhnlich, dann Granate und Feuerwerk. Beim Client liegen nach einer Rücknahme Feuerwerk
    // und Granate vorn, die Rollerblades zwei Plätze weiter hinten.
    const std::vector<HostItem> Have{{Blades, Rare, false}, {Blades, Uncommon, false}, {Blades, Uncommon, false}, {Grenade, Rare, false},
                                     {Firework, Epic, false}};
    const auto Want = [](uint16_t Source, uint32_t Data, uint32_t Rarity, bool Broken = false)
    {
        ItemState Item;
        Item.Source = Source;
        Item.DataHash = Data;
        Item.Present = false;
        Item.BaseRarity = Rarity;
        Item.BaseBroken = Broken;
        return Item;
    };
    // Der Client legt die zwei Ungewöhnlichen an seinen Plätzen 3 und 4 zusammen. Bis Mod-Version 29 nahm der Host die erste und zweite freie
    // Instanz gleicher Daten, also Selten und Ungewöhnlich, und lehnte ab.
    const auto Merge = ResolveSources({Want(3, Blades, Uncommon), Want(4, Blades, Uncommon)}, Have);
    CHECK(Merge == std::vector<ResolvedSource>{{1, true}, {2, true}});
    // Stimmt die Reihenfolge, bleibt jeder an seinem Platz, auch wenn ein Zwilling davor frei wäre.
    const auto InPlace = ResolveSources({Want(2, Blades, Uncommon), Want(0, Blades, Rare)}, Have);
    CHECK(InPlace == std::vector<ResolvedSource>{{2, true}, {0, true}});
    // Ein Ersatz nimmt keinem späteren Item die Instanz an dessen eigenem Platz weg: Quelle 7 gibt es beim Host nicht, Quelle 1 schon.
    const auto NoSteal = ResolveSources({Want(7, Blades, Uncommon), Want(1, Blades, Uncommon)}, Have);
    CHECK(NoSteal == std::vector<ResolvedSource>{{2, true}, {1, true}});
    // Unbekannte Seltenheit beim Client (0) passt zu jeder, der Platz entscheidet.
    CHECK(ResolveSources({Want(0, Blades, 0)}, Have) == std::vector<ResolvedSource>{{0, true}});
    // Kein Zwilling in der gemeldeten Seltenheit: wie bisher der Platz mit gleichen Daten, aber nicht mehr als genau gekennzeichnet.
    CHECK(ResolveSources({Want(1, Blades, Epic)}, Have) == std::vector<ResolvedSource>{{1, false}});
    // Platz mit anderen Daten und keine genaue Instanz: die erste freie mit gleichen Daten.
    CHECK(ResolveSources({Want(4, Blades, Epic)}, Have) == std::vector<ResolvedSource>{{0, false}});
    // Mehr Items einer Art gemeldet, als der Host hat: das dritte bleibt ohne Instanz, der Host lehnt den Edit ab.
    const auto TooMany = ResolveSources({Want(0, Grenade, Rare), Want(3, Grenade, Rare)}, Have);
    CHECK(TooMany[1].At == 3);
    CHECK(TooMany[0].At == NoItem);
    // Die Wahl hat keine Instanz, sie entsteht erst.
    CHECK(ResolveSources({Want(ChoiceSource, Blades, 0)}, Have)[0].At == NoItem);
}

TEST_CASE("lager-rezepte-client: kaputter Zwilling, Reparatur nur auf Meldung des Clients")
{
    // Nachgestellt am 01.12.2026: Revolver heil und Revolver kaputt beim Client vertauscht. Der Client legt den heilen in den Rucksack;
    // der Host nahm den kaputten an diesem Platz, reparierte ihn und zog 18 Schrott ab.
    const uint32_t Revolver = 1, Uncommon = 11;
    const std::vector<HostItem> Have{{Revolver, Uncommon, false}, {Revolver, Uncommon, true}};
    ItemState Placed = Stored(1);
    Placed.DataHash = Revolver;
    Placed.InBackpack = true;
    Placed.Tiles = {{0, 0}};
    Placed.BaseRarity = Uncommon;
    Placed.BaseBroken = false; // beim Client war er nie kaputt
    // Der Host nimmt jetzt den heilen Revolver, obwohl am genannten Platz der kaputte liegt.
    CHECK(ResolveSources({Placed}, Have) == std::vector<ResolvedSource>{{0, true}});
    CHECK_FALSE(ClaimsRepair(Placed, false));
    // Gemeldete Reparatur: zu Beginn kaputt, im Edit heil und vorhanden.
    ItemState Repaired = Placed;
    Repaired.BaseBroken = true;
    CHECK(ResolveSources({Repaired}, Have) == std::vector<ResolvedSource>{{1, true}});
    CHECK(ClaimsRepair(Repaired, false));
    // Repariert und als Eingabe einer Aufwertung verbraucht: zählt auch.
    ItemState Consumed = Gone(Repaired);
    CHECK(ClaimsRepair(Consumed, true));
    // Repariert und verkauft oder weggeworfen: keine Reparatur beim Host, wie bisher.
    CHECK_FALSE(ClaimsRepair(Consumed, false));
    // Kaputt geblieben: keine Reparatur.
    ItemState StillBroken = Repaired;
    StillBroken.Broken = true;
    CHECK_FALSE(ClaimsRepair(StillBroken, false));
}

TEST_CASE("lager-rezepte-client: Reihenfolge von MyItems nach dem Zurückrollen")
{
    // Ausgangsreihenfolge 1 bis 6. Die Bearbeitung nahm 2 und 5 heraus, das Zurückrollen legte sie vorn wieder an.
    const std::vector<int> Base{1, 2, 3, 4, 5, 6};
    CHECK(RestoredOrder(Base, std::vector<int>{5, 2, 1, 3, 4, 6}) == Base);
    // Unverändert bleibt unverändert.
    CHECK(RestoredOrder(Base, Base) == Base);
    // Ein Item, das es zu Beginn nicht gab (vom Host während der Bearbeitung repliziert), bleibt und folgt hinten.
    CHECK(RestoredOrder(Base, std::vector<int>{9, 5, 2, 1, 3, 4, 6}) == std::vector<int>{1, 2, 3, 4, 5, 6, 9});
    // Ein Item, das fehlt (nicht wiederhergestellt), wird nicht erfunden; Zahl und Inhalt bleiben wie in Now.
    CHECK(RestoredOrder(Base, std::vector<int>{2, 1, 3, 4, 6}) == std::vector<int>{1, 2, 3, 4, 6});
}

TEST_CASE("MissingBagTiles: nur Felder ohne Bild-Eintrag, jedes einmal")
{
    CHECK(MissingBagTiles({{0, 0}, {1, 0}, {0, 1}}, {}) == std::vector<Tile>{{0, 0}, {1, 0}, {0, 1}});
    CHECK(MissingBagTiles({{0, 0}, {1, 0}, {0, 1}}, {{1, 0}}) == std::vector<Tile>{{0, 0}, {0, 1}});
    CHECK(MissingBagTiles({{0, 0}, {0, 0}}, {}) == std::vector<Tile>{{0, 0}});
    CHECK(MissingBagTiles({{0, 0}}, {{0, 0}}).empty());
    CHECK(MissingBagTiles({}, {{0, 0}}).empty());
}

TEST_CASE("loopback-wiederbeitritt-offene-auswahl: der Verbindungsaufbau geht auch während der Bearbeitung zum Host")
{
    CHECK(AlwaysToHost("ServerShortTimeout"));
    CHECK(AlwaysToHost("ServerNotifyLoadedWorld"));
    CHECK(AlwaysToHost("ServerAcknowledgePossession"));
    CHECK(AlwaysToHost("ServerMovePacked"));
    CHECK_FALSE(AlwaysToHost("ProxySetAutoFire"));
    CHECK_FALSE(AlwaysToHost("RefreshAllItemsEffects"));
}

TEST_CASE("loopback-wiederbeitritt-offene-auswahl: eine Bearbeitung endet mit ihrer Welt")
{
    constexpr uintptr_t Mission = 0x1000, Menu = 0x2000;
    CHECK_FALSE(OutlivedWorld(false, Mission, Mission));
    CHECK(OutlivedWorld(false, Mission, Menu));
    CHECK(OutlivedWorld(false, Mission, 0));
    CHECK_FALSE(OutlivedWorld(true, Mission, Menu));
}

TEST_CASE("loopback-wiederbeitritt-offene-auswahl: die Auswahl wartet auf den eigenen Rucksack, aber nicht endlos")
{
    CHECK_FALSE(MayOpenChoice(0, 0));
    CHECK_FALSE(MayOpenChoice(0, BackpackWaitMs - 1));
    CHECK(MayOpenChoice(0, BackpackWaitMs));
    CHECK(MayOpenChoice(8, 0));
}
