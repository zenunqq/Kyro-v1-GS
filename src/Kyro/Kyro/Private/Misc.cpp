#include "pch.h"
#include "../Public/Misc.h"
#include "../Public/Offsets.h"
#include "../Public/Options.h"

// Engine-level hooks and byte patches.
// Based on Erbium by plooshi (GPL-3.0): https://github.com/plooshi/Erbium

static float (*MaxTickRate_Original)(UEngine*, float, bool) = nullptr;
static void* (*SendRequest_Original)(void*, void*, int) = nullptr;
static int64_t (*NullGuard_Original)(int64_t, int64_t) = nullptr;

namespace
{
    // Some builds inline the net mode check into its callers. Each copy compares the
    // world's net driver with null and branches on it, so we find that compare and
    // force it down the "no net driver" side.

    struct FBranch
    {
        uint8_t* Jump;
        int Length;
        bool bJumpsWhenNull;
        uint8_t* NullSide;
    };

    bool ReadBranch(uint8_t* At, FBranch& Out)
    {
        const bool bNear = At[0] == 0x0F;

        if (At[0] == 0x75)
            Out = { At, 2, false, At + 2 };
        else if (At[0] == 0x74)
            Out = { At, 2, true, At + 2 + static_cast<int8_t>(At[1]) };
        else if (bNear && At[1] == 0x85)
            Out = { At, 6, false, At + 6 };
        else if (bNear && At[1] == 0x84)
            Out = { At, 6, true, At + 6 + *reinterpret_cast<int32_t*>(At + 2) };
        else
            return false;

        return true;
    }

    // Tells the net mode branch apart from other null checks on the same member
    bool IsNetModeSide(const uint8_t* Code)
    {
        return *reinterpret_cast<const uint32_t*>(Code + 3) == 0xF0
            || (Code[2] == 0x0C && Code[3] == 0x0B)
            || Code[2] == 0x09;
    }

    // REX.W cmp of a member at offset 0x38 (the net driver) against zero or a register
    bool IsNetDriverCompare(const uint8_t* Code)
    {
        if ((Code[0] & 0xF8) != 0x48)
            return false;

        const bool bImmediate = (Code[1] & 0xFC) == 0x80;
        if (!bImmediate && (Code[1] & 0xF8) != 0x38)
            return false;

        const uint8_t Operand = Code[2];
        if ((Operand & 0xF0) == 0xC0 || (Operand & 0xF0) == 0xE0 || Operand == 0x65 || Operand == 0xBB)
            return false;

        return Code[3] == 0x38 && (!bImmediate || Code[4] == 0);
    }

    void WriteNops(uint8_t* At, int Count)
    {
        for (int i = 0; i < Count; ++i)
            Hooking::Patch<uint8_t>(reinterpret_cast<uintptr_t>(At + i), 0x90);

        FlushInstructionCache(GetCurrentProcess(), At, Count);
    }

    void AlwaysTakeNullSide(const FBranch& Branch)
    {
        const auto Address = reinterpret_cast<uintptr_t>(Branch.Jump);

        if (!Branch.bJumpsWhenNull)
        {
            WriteNops(Branch.Jump, Branch.Length);
            return;
        }

        if (Branch.Length == 2)
            Hooking::Patch<uint8_t>(Address, 0xEB); // je -> jmp
        else
            Hooking::Patch<uint16_t>(Address, 0xE990); // near je -> nop + jmp

        FlushInstructionCache(GetCurrentProcess(), Branch.Jump, Branch.Length);
    }

    // Looks for the branch that belongs to this compare, and patches both if it is there
    bool TryPatchCompare(uint8_t* Compare)
    {
        for (int Distance = 4; Distance < 0x104; ++Distance)
        {
            FBranch Branch;
            if (!ReadBranch(Compare + Distance, Branch) || !IsNetModeSide(Branch.NullSide))
                continue;

            AlwaysTakeNullSide(Branch);
            WriteNops(Compare, (Compare[1] & 0xFC) == 0x80 ? 5 : 4);
            return true;
        }

        return false;
    }

    void PatchCheckBefore(uint8_t* Call, const uint8_t* ImageStart)
    {
        // No function is close to 1MB, so this always reaches the start of the caller
        for (uint8_t* At = Call; At > ImageStart && Call - At < 0x100000; --At)
            if (IsNetDriverCompare(At) && TryPatchCompare(At))
                return;
    }

    void PatchInlinedNetModeChecks(uintptr_t NetModeFromURL)
    {
        const auto Image = reinterpret_cast<uint8_t*>(Memcury::PE::GetModuleBase());
        const size_t Size = Memcury::PE::GetNTHeaders()->OptionalHeader.SizeOfImage;

        for (size_t Offset = 0; Offset + 5 < Size; ++Offset)
        {
            uint8_t* Code = Image + Offset;
            if (Code[0] != 0xE8 && Code[0] != 0xE9)
                continue;

            const auto Target = reinterpret_cast<uintptr_t>(Code) + 5 + *reinterpret_cast<int32_t*>(Code + 1);
            if (Target == NetModeFromURL)
                PatchCheckBefore(Code, Image);
        }
    }

    uintptr_t FirstPattern(std::initializer_list<const char*> Patterns)
    {
        for (auto Pattern : Patterns)
            if (auto Address = Memcury::Scanner::FindPattern(Pattern).Get())
                return Address;

        return 0;
    }

    void HookNetModeFromURL()
    {
        const auto NetModeFromURL = FirstPattern({
            "48 89 5C 24 ? 55 56 57 41 54 41 55 41 56 41 57 48 81 EC ? ? ? ? 4C 8B C1",
            "48 89 5C 24 ? 55 56 57 41 54 41 55 41 56 41 57 48 81 EC ? ? ? ? 48 8B D1",
            "48 89 5C 24 ? 55 56 57 41 54 41 55 41 56 41 57 48 81 EC ? ? ? ? 4C 8B D1",
            "48 89 5C 24 ? 48 89 6C 24 ? 48 89 74 24 ? 57 41 54 41 55 41 56 41 57 48 81 EC ? ? ? ? 4C 8B D1",
        });

        if (!NetModeFromURL)
        {
            printf("Net mode function not found\n");
            return;
        }

        Hooking::Hook(NetModeFromURL, (void*)&Misc::NetMode);
        PatchInlinedNetModeChecks(NetModeFromURL);
    }

    // Stands in for the checkpoint watchdog, which then never sees a timeout
    uint32_t NoHeartBeat()
    {
        return -1;
    }

    void DisableHeartBeat()
    {
        const auto Address = FirstPattern({
            "48 89 5C 24 10 48 89 6C 24 20 56 57 41 54 41 56 41 57 48 81 EC ? ? ? ? 65 48 8B 04 25 ? ? ? ? 4C 8B F9",
            "48 89 5C 24 ? 48 89 6C 24 ? 48 89 74 24 ? 57 41 54 41 55 41 56 41 57 48 81 EC ? ? ? ? 65 48 8B 04 25 ? ? ? ? 4C 8B E9",
            "48 89 5C 24 ? 48 89 6C 24 ? 56 57 41 54 41 55 41 56 48 81 EC ? ? ? ? 65 48 8B 04 25",
        });

        Hooking::Hook(Address, (void*)&NoHeartBeat);
    }

    bool AlwaysFalse()
    {
        return false;
    }

    // Turns a `cmp eax, NM_ListenServer` into `cmp eax, NM_DedicatedServer`,
    // so the code behind it treats this server the way it would a listen server
    void AllowDedicatedServer()
    {
        const auto NextFunction = VersionInfo.EngineVersion < 5.5 ? std::vector<uint8_t>{ 0x48, 0x89, 0x5C } : std::vector<uint8_t>{ 0x40, 0x53 };

        const auto Compare = Memcury::Scanner::FindPattern("48 8B 01 FF 90 ? ? ? ? 48 8B 8B ? ? ? ? 48 85 C9 74 ? 48 8B 01 FF 90 ? ? ? ? 48 8D 8B")
                                 .ScanFor(NextFunction, false)
                                 .ScanFor({ 0x83, 0xF8, 0x02 })
                                 .Get();

        if (Compare && *reinterpret_cast<uint8_t*>(Compare) == 0x83)
            Hooking::Patch<uint8_t>(Compare + 2, 0x1);
    }

    // Skips a call that would crash because its first argument is null
    int64_t NullGuard(int64_t Object, int64_t Argument)
    {
        return Object ? NullGuard_Original(Object, Argument) : 0;
    }

    void GuardNullCall()
    {
        uintptr_t Address = VersionInfo.EngineVersion == 5.3
            ? FirstPattern({ "40 53 48 83 EC ? 48 8B DA 49 8B D0 E8 ? ? ? ? 48 85 C0 0F 85 ? ? ? ? 48 39 83" })
            : FirstPattern({ "48 89 5C 24 ? 48 89 6C 24 ? 48 89 74 24 ? 57 41 56 41 57 48 83 EC ? 4C 8D B1 ? ? ? ? 33 DB 49 8D 7E" });

        if (!Address)
            Address = FirstPattern({ "40 53 48 83 EC ? 48 8B DA 48 8B D1 48 81 C1 ? ? ? ? E8 ? ? ? ? 48 85 C0 74 ? 4C 8B 0B 45 33 C0" });

        Hooking::Hook(Address, (void*)&NullGuard, NullGuard_Original);
    }

    void ApplyVersionFixes()
    {
        const double Version = VersionInfo.FortniteVersion;

        if (Version >= 17)
            DisableHeartBeat();

        if (Version >= 25 && Version < 28)
            Hooking::Hook(FirstPattern({ "48 89 5C ? ? 57 48 83 EC ? 48 8B D1 48 85 C9 74 ?" }), (void*)&AlwaysFalse);

        if (Version >= 23)
            AllowDedicatedServer();

        if (Version >= 24.30)
            GuardNullCall();
    }
}

int Misc::NetMode()
{
    return 1; // NM_DedicatedServer
}

float Misc::MaxTickRate(UEngine* Engine, float DeltaSeconds, bool bSmooth)
{
    return static_cast<float>(Config::TickRate);
}

void* Misc::SendRequest(void* Self, void* Request, int)
{
    constexpr int PublicCredentials = 3; // every request is sent with these

    if (VersionInfo.EngineVersion < 4.23)
    {
        // Older builds also keep a copy of it inside the request
        const int Offset = VersionInfo.FortniteVersion >= 4.2 ? 0x28 : 0x60;
        *reinterpret_cast<int*>(static_cast<uint8_t*>(Request) + Offset) = PublicCredentials;
    }

    return SendRequest_Original(Self, Request, PublicCredentials);
}

void Misc::Hook()
{
    const double Version = VersionInfo.FortniteVersion;

    // On these builds hooking the URL version replaces the usual GetNetMode hook
    const bool bNetModeFromURLOnly = Version == 23.00 || (Version >= 24.30 && Version != 28.30 && Version != 29.40) || Version >= 30;

    if (bNetModeFromURLOnly || Version >= 28)
        HookNetModeFromURL();

    if (!bNetModeFromURLOnly)
        Hooking::Hook(FindGetNetMode(), (void*)&Misc::NetMode);

    Hooking::Hook(FindSendRequestNow(), (void*)&Misc::SendRequest, SendRequest_Original);
    Hooking::Hook(FindGetMaxTickRate(), (void*)&Misc::MaxTickRate, MaxTickRate_Original);

    ApplyVersionFixes();
}
