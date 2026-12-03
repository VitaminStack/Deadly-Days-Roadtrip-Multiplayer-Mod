#pragma once

#include <cstddef>
#include <cstdint>
#include <initializer_list>
#include <optional>
#include <string_view>

// Werkzeuge für Code-Patches mitten in Spielfunktionen. Ganze Funktionen hängt Core::Hooks ein, hier geht es um
// Sprünge an einzelne Befehle und kleine Code-Höhlen, die von dort zurück ins Spiel springen.
namespace Game::Code
{
// rel32 eines Sprungs oder Aufrufs, dessen nächster Befehl bei Next beginnt. nullopt, wenn Target zu weit weg liegt.
std::optional<int32_t> Rel32(uintptr_t Next, uintptr_t Target);

// Adressbereich [Low, High), in dem eine Code-Höhle der Größe Size beginnen darf. Leer, wenn Low >= High.
struct CaveWindow
{
    uintptr_t Low = 0;
    uintptr_t High = 0;
    constexpr bool operator==(const CaveWindow&) const = default;
};

// Höchster Abstand zwischen Höhle und Exe, knapp unter der rel32-Weite, damit auch Befehle am Rand noch passen.
inline constexpr uintptr_t CaveReach = 0x7FF00000;
inline constexpr uintptr_t CaveGranularity = 0x10000;

// metabase-beitritt-absturz: Die Höhle muss jede Stelle der Exe [Base, Base + ImageSize) per rel32 erreichen. Zwei Fenster: unter
// der Exe (Ende der Höhle höchstens bei Base) und über ihr (ab Base + ImageSize). Früher nur ein Teil des unteren Fensters; war der
// belegt, blieben alle Patches aus und der Host stürzte beim Beitritt des Clients ab.
constexpr CaveWindow CaveWindowBelow(uintptr_t Base, uintptr_t ImageSize, size_t Size)
{
    const uintptr_t Far = Base + ImageSize;
    const uintptr_t Low = Far > CaveReach + CaveGranularity ? (Far - CaveReach + CaveGranularity - 1) & ~(CaveGranularity - 1) : CaveGranularity;
    const uintptr_t High = Base > Size ? Base - Size + 1 : 0;
    return {Low, High > Low ? High : Low};
}

constexpr CaveWindow CaveWindowAbove(uintptr_t Base, uintptr_t ImageSize, size_t Size)
{
    const uintptr_t Low = (Base + ImageSize + CaveGranularity - 1) & ~(CaveGranularity - 1);
    const uintptr_t High = Base + CaveReach - Size + 1;
    return {Low, High > Low ? High : Low};
}

// Schreibt Code nacheinander in einen Puffer. Ein voller Puffer oder ein unerreichbares Ziel setzt Failed, danach
// schreibt der Writer nichts mehr. Sprünge ins Spiel brauchen rel32, der Puffer muss also nahe an der Exe liegen.
class Writer
{
public:
    Writer() = default;
    // Für Tests: fremder, schon ausführbarer Puffer.
    Writer(uint8_t* Buffer, size_t Size);

    // Holt eine ausführbare Seite in rel32-Weite der Exe [Anchor, Anchor + ImageSize), zuerst darunter, sonst darüber
    // (CaveWindowBelow, CaveWindowAbove). Falsch, wenn in beiden Fenstern nichts frei ist.
    bool AllocateNear(uintptr_t Anchor, uintptr_t ImageSize, size_t Size = 0x2000);

    uint8_t* Here() const { return Out; }
    bool Failed() const { return Broken; }

    void Emit(std::initializer_list<uint8_t> Bytes);
    void EmitRel(uintptr_t Target);
    // mov rax,Target; jmp rax. Liefert den Anfang, damit eine Stelle dorthin springen kann.
    uint8_t* EmitAbsoluteJump(uintptr_t Target);

private:
    bool Reserve(size_t Size);

    uint8_t* Out = nullptr;
    uint8_t* End = nullptr;
    bool Broken = false;
};

// Höhle für einen umgeleiteten call rel32: ruft erst Observer mit den Stack-Argumenten 5 bis 7 des Aufrufs, dann springt sie mit
// unveränderten Registern und Stack ins Original, das an die Aufrufstelle zurückkehrt. Nur für Aufrufe ohne Gleitkomma-Argumente,
// xmm0 bis xmm3 bewahrt sie nicht. Liefert den Anfang, nullptr wenn der Writer voll ist.
using StackArgsObserver = void (*)(uintptr_t Fifth, uintptr_t Sixth, uintptr_t Seventh);
uint8_t* EmitStackArgsObserver(Writer& Code, StackArgsObserver Observer, uintptr_t Original);

// Vergleicht die Bytes an Site und protokolliert eine Abweichung mit Where. Ein Lesefehler zählt als Abweichung.
bool Expect(uintptr_t Site, std::initializer_list<uint8_t> Bytes, std::string_view Where);

// Wahr, wenn der vtable-Eintrag Entry auf Expected zeigt. Protokolliert sonst.
bool ExpectVirtual(uintptr_t Entry, uintptr_t Expected, std::string_view Where);

// Überschreibt Code im Spiel (Seitenschutz auf Zeit aufheben, Befehlscache leeren).
bool WriteCode(uintptr_t Site, const void* Bytes, size_t Size);

// jmp rel32 von From nach To, 5 Byte.
bool WriteJump(uintptr_t From, const void* To);

// Setzt einen vtable-Eintrag. Old bekommt den bisherigen Wert.
bool WriteVirtual(uintptr_t Entry, uintptr_t Replacement, uintptr_t* Old = nullptr);
}
