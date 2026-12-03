#include "Game/CodeCave.h"

#include <windows.h>

#include <cstring>
#include <limits>
#include <vector>

#include "Core/Log.h"
#include "Game/Memory.h"

namespace Game::Code
{
std::optional<int32_t> Rel32(uintptr_t Next, uintptr_t Target)
{
    const auto Delta = static_cast<int64_t>(Target - Next);
    if (Delta < std::numeric_limits<int32_t>::min() || Delta > std::numeric_limits<int32_t>::max())
        return std::nullopt;
    return static_cast<int32_t>(Delta);
}

Writer::Writer(uint8_t* Buffer, size_t Size) : Out(Buffer), End(Buffer ? Buffer + Size : nullptr), Broken(!Buffer)
{
}

namespace
{
// Erste freie, ausgerichtete Stelle für Size Bytes in Window, über die Liste der Speicherbereiche (VirtualQuery). Belegte und
// reservierte Bereiche werden übersprungen, statt jede Adresse einzeln zu versuchen.
void* AllocateIn(const CaveWindow& Window, size_t Size)
{
    uintptr_t At = Window.Low;
    while (At < Window.High)
    {
        MEMORY_BASIC_INFORMATION Info{};
        if (!VirtualQuery(reinterpret_cast<void*>(At), &Info, sizeof(Info)))
            return nullptr;
        const uintptr_t RegionStart = reinterpret_cast<uintptr_t>(Info.BaseAddress);
        const uintptr_t RegionEnd = RegionStart + Info.RegionSize;
        if (Info.State == MEM_FREE)
        {
            const uintptr_t Start = (At + CaveGranularity - 1) & ~(CaveGranularity - 1);
            if (Start < Window.High && Start + Size <= RegionEnd)
                if (void* Page = VirtualAlloc(reinterpret_cast<void*>(Start), Size, MEM_RESERVE | MEM_COMMIT, PAGE_EXECUTE_READWRITE))
                    return Page;
        }
        if (RegionEnd <= At)
            return nullptr;
        At = RegionEnd;
    }
    return nullptr;
}
}

bool Writer::AllocateNear(uintptr_t Anchor, uintptr_t ImageSize, size_t Size)
{
    // Unter der Exe von oben nach unten wäre am nächsten, VirtualQuery läuft aber aufwärts; jede Stelle im Fenster reicht.
    for (const CaveWindow& Window : {CaveWindowBelow(Anchor, ImageSize, Size), CaveWindowAbove(Anchor, ImageSize, Size)})
    {
        void* Page = Window.Low < Window.High ? AllocateIn(Window, Size) : nullptr;
        if (!Page)
            continue;
        Out = static_cast<uint8_t*>(Page);
        End = Out + Size;
        Broken = false;
        return true;
    }
    return false;
}

bool Writer::Reserve(size_t Size)
{
    if (Broken || !Out || static_cast<size_t>(End - Out) < Size)
        Broken = true;
    return !Broken;
}

void Writer::Emit(std::initializer_list<uint8_t> Bytes)
{
    if (!Reserve(Bytes.size()))
        return;
    for (const uint8_t Byte : Bytes)
        *Out++ = Byte;
}

void Writer::EmitRel(uintptr_t Target)
{
    if (!Reserve(4))
        return;
    const auto Value = Rel32(reinterpret_cast<uintptr_t>(Out) + 4, Target);
    if (!Value)
    {
        Broken = true;
        return;
    }
    std::memcpy(Out, &*Value, 4);
    Out += 4;
}

uint8_t* Writer::EmitAbsoluteJump(uintptr_t Target)
{
    if (!Reserve(12))
        return nullptr;
    uint8_t* Start = Out;
    *Out++ = 0x48; // mov rax,imm64
    *Out++ = 0xB8;
    std::memcpy(Out, &Target, 8);
    Out += 8;
    *Out++ = 0xFF; // jmp rax
    *Out++ = 0xE0;
    return Start;
}

uint8_t* EmitStackArgsObserver(Writer& Code, StackArgsObserver Observer, uintptr_t Original)
{
    uint8_t* Start = Code.Here();
    Code.Emit({0x51, 0x52, 0x41, 0x50, 0x41, 0x51});             // push rcx, rdx, r8, r9
    Code.Emit({0x48, 0x83, 0xEC, 0x28});                         // sub rsp,28h: Schattenraum, rsp wieder auf 16 Byte
    Code.Emit({0x48, 0x8B, 0x4C, 0x24, 0x70});                   // mov rcx,[rsp+70h]: Argument 5 (beim Eintritt rsp+28h)
    Code.Emit({0x48, 0x8B, 0x54, 0x24, 0x78});                   // mov rdx,[rsp+78h]: Argument 6
    Code.Emit({0x4C, 0x8B, 0x84, 0x24, 0x80, 0x00, 0x00, 0x00}); // mov r8,[rsp+80h]: Argument 7
    Code.Emit({0x48, 0xB8});                                     // mov rax,Observer
    const auto Address = reinterpret_cast<uintptr_t>(Observer);
    Code.Emit({static_cast<uint8_t>(Address), static_cast<uint8_t>(Address >> 8), static_cast<uint8_t>(Address >> 16),
               static_cast<uint8_t>(Address >> 24), static_cast<uint8_t>(Address >> 32), static_cast<uint8_t>(Address >> 40),
               static_cast<uint8_t>(Address >> 48), static_cast<uint8_t>(Address >> 56)});
    Code.Emit({0xFF, 0xD0});                                     // call rax
    Code.Emit({0x48, 0x83, 0xC4, 0x28});                         // add rsp,28h
    Code.Emit({0x41, 0x59, 0x41, 0x58, 0x5A, 0x59});             // pop r9, r8, rdx, rcx
    Code.EmitAbsoluteJump(Original);
    return Code.Failed() ? nullptr : Start;
}

bool Expect(uintptr_t Site, std::initializer_list<uint8_t> Bytes, std::string_view Where)
{
    std::vector<uint8_t> Actual(Bytes.size());
    if (Memory::ReadBytes(Site, Actual.data(), Actual.size()) && std::memcmp(Actual.data(), Bytes.begin(), Bytes.size()) == 0)
        return true;
    Core::Log::Error("Patches: unerwartete Bytes {}", Where);
    return false;
}

bool ExpectVirtual(uintptr_t Entry, uintptr_t Expected, std::string_view Where)
{
    if (Memory::Read<uintptr_t>(Entry) == Expected)
        return true;
    Core::Log::Error("Patches: unerwartete virtuelle Funktion {}", Where);
    return false;
}

bool WriteCode(uintptr_t Site, const void* Bytes, size_t Size)
{
    DWORD Old = 0;
    if (!VirtualProtect(reinterpret_cast<void*>(Site), Size, PAGE_EXECUTE_READWRITE, &Old))
        return false;
    std::memcpy(reinterpret_cast<void*>(Site), Bytes, Size);
    DWORD Ignored = 0;
    VirtualProtect(reinterpret_cast<void*>(Site), Size, Old, &Ignored);
    FlushInstructionCache(GetCurrentProcess(), reinterpret_cast<void*>(Site), Size);
    return true;
}

bool WriteJump(uintptr_t From, const void* To)
{
    const auto Value = Rel32(From + 5, reinterpret_cast<uintptr_t>(To));
    if (!To || !Value)
        return false;
    uint8_t Jump[5] = {0xE9};
    std::memcpy(Jump + 1, &*Value, 4);
    return WriteCode(From, Jump, sizeof(Jump));
}

bool WriteVirtual(uintptr_t Entry, uintptr_t Replacement, uintptr_t* Old)
{
    DWORD Protection = 0;
    if (!VirtualProtect(reinterpret_cast<void*>(Entry), sizeof(uintptr_t), PAGE_READWRITE, &Protection))
        return false;
    if (Old)
        *Old = *reinterpret_cast<uintptr_t*>(Entry);
    *reinterpret_cast<uintptr_t*>(Entry) = Replacement;
    DWORD Ignored = 0;
    VirtualProtect(reinterpret_cast<void*>(Entry), sizeof(uintptr_t), Protection, &Ignored);
    return true;
}
}
