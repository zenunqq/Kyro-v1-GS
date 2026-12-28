#include "pch.h"
#include "../Public/Misc.h"
#include "../Public/Offsets.h"
#include "../Public/Options.h"

static float (*MaxTickRate_Original)(UEngine*, float, bool) = nullptr;
static void* (*SendRequest_Original)(void*, void*, int) = nullptr;

// The patches below are adapted from Erbium by plooshi (GPL-3.0):
// https://github.com/plooshi/Erbium/blob/80b0e11/Erbium/Erbium/Private/Misc.cpp
namespace
{
void PatchAllNetModes(uintptr_t AttemptDeriveFromURL)
{
    Memcury::PE::Address add{ nullptr };

    const auto sizeOfImage = Memcury::PE::GetNTHeaders()->OptionalHeader.SizeOfImage;
    const auto scanBytes = reinterpret_cast<std::uint8_t*>(Memcury::PE::GetModuleBase());

    for (auto i = 0ul; i < sizeOfImage - 5; ++i)
    {
        if (scanBytes[i] == 0xE8 || scanBytes[i] == 0xE9)
        {
            if (Memcury::PE::Address(&scanBytes[i]).RelativeOffset(1).GetAs<void*>() == (void*)AttemptDeriveFromURL)
            {
                add = Memcury::PE::Address(&scanBytes[i]);

                // scan for the read of World->NetDriver

                for (auto j = 0; j > -0x100000; j--) // so we find everything. no func is actually 1mb
                {
                    if ((scanBytes[i + j] & 0xF8) == 0x48 && ((scanBytes[i + j + 1] & 0xFC) == 0x80 || (scanBytes[i + j + 1] & 0xF8) == 0x38) && (scanBytes[i + j + 2] & 0xF0) != 0xC0 &&
                        (scanBytes[i + j + 2] & 0xF0) != 0xE0 && scanBytes[i + j + 2] != 0x65 && scanBytes[i + j + 2] != 0xBB && scanBytes[i + j + 3] == 0x38 &&
                        ((scanBytes[i + j + 1] & 0xFC) != 0x80 || scanBytes[i + j + 4] == 0x0))
                    {
                        // now, scan for if (NetDriver) return NM_Client;

                        bool found = false;
                        for (auto k = 4; k < 0x104; k++)
                        {
                            if (scanBytes[i + j + k] == 0x75)
                            {
                                auto Scuffness = __int64(&scanBytes[i + j + k + 5]);

                                if (*(uint32_t*)Scuffness != 0xF0 && (scanBytes[i + j + k + 4] != 0xC || scanBytes[i + j + k + 5] != 0xB) && scanBytes[i + j + k + 4] != 0x09)
                                    continue;

                                Hooking::Patch<uint16_t>(__int64(&scanBytes[i + j + k]), 0x9090);
                                if ((scanBytes[i + j + 1] & 0xF8) == 0x38)
                                    Hooking::Patch<uint32_t>(__int64(&scanBytes[i + j]), 0x90909090);
                                else if ((scanBytes[i + j + 1] & 0xFC) == 0x80)
                                {
                                    DWORD og;
                                    VirtualProtect(&scanBytes[i + j], 5, PAGE_EXECUTE_READWRITE, &og);
                                    *(uint32*)(&scanBytes[i + j]) = 0x90909090;
                                    *(uint8*)(&scanBytes[i + j + 4]) = 0x90;
                                    VirtualProtect(&scanBytes[i + j], 5, og, &og);
                                }
                                FlushInstructionCache(GetCurrentProcess(), &scanBytes[i + j], 5);
                                FlushInstructionCache(GetCurrentProcess(), &scanBytes[i + j + k], 2);
                                found = true;
                                break;
                            }
                            else if (scanBytes[i + j + k] == 0x74)
                            {
                                auto Scuffness = __int64(&scanBytes[i + j + k]);
                                Scuffness = (Scuffness + 2) + *(int8_t*)(Scuffness + 1);

                                if (*(uint32_t*)(Scuffness + 3) != 0xF0 && (*(uint8_t*)(Scuffness + 2) != 0xC || *(uint8_t*)(Scuffness + 3) != 0xB) && *(uint8_t*)(Scuffness + 2) != 0x09)
                                    continue;

                                Hooking::Patch<uint8_t>(__int64(&scanBytes[i + j + k]), 0xeb);
                                if ((scanBytes[i + j + 1] & 0xF8) == 0x38)
                                    Hooking::Patch<uint32_t>(__int64(&scanBytes[i + j]), 0x90909090);
                                else if ((scanBytes[i + j + 1] & 0xFC) == 0x80)
                                {
                                    DWORD og;
                                    VirtualProtect(&scanBytes[i + j], 5, PAGE_EXECUTE_READWRITE, &og);
                                    *(uint32*)(&scanBytes[i + j]) = 0x90909090;
                                    *(uint8*)(&scanBytes[i + j + 4]) = 0x90;
                                    VirtualProtect(&scanBytes[i + j], 5, og, &og);
                                }
                                FlushInstructionCache(GetCurrentProcess(), &scanBytes[i + j], 5);
                                FlushInstructionCache(GetCurrentProcess(), &scanBytes[i + j + k], 1);
                                found = true;
                                break;
                            }
                            else if (scanBytes[i + j + k] == 0x0F && scanBytes[i + j + k + 1] == 0x85)
                            {
                                auto Scuffness = __int64(&scanBytes[i + j + k + 9]);

                                if (*(uint32_t*)Scuffness != 0xF0 && (scanBytes[i + j + k + 8] != 0xC || scanBytes[i + j + k + 9] != 0xB) && scanBytes[i + j + k + 8] != 0x09)
                                    continue;

                                DWORD og;
                                VirtualProtect(&scanBytes[i + j + k], 6, PAGE_EXECUTE_READWRITE, &og);
                                *(uint32*)(&scanBytes[i + j + k]) = 0x90909090;
                                *(uint16*)(&scanBytes[i + j + k + 4]) = 0x9090;
                                VirtualProtect(&scanBytes[i + j + k], 6, og, &og);
                                if ((scanBytes[i + j + 1] & 0xF8) == 0x38)
                                    Hooking::Patch<uint32_t>(__int64(&scanBytes[i + j]), 0x90909090);
                                else if ((scanBytes[i + j + 1] & 0xFC) == 0x80)
                                {
                                    DWORD og;
                                    VirtualProtect(&scanBytes[i + j], 5, PAGE_EXECUTE_READWRITE, &og);
                                    *(uint32*)(&scanBytes[i + j]) = 0x90909090;
                                    *(uint8*)(&scanBytes[i + j + 4]) = 0x90;
                                    VirtualProtect(&scanBytes[i + j], 5, og, &og);
                                }
                                FlushInstructionCache(GetCurrentProcess(), &scanBytes[i + j], 5);
                                FlushInstructionCache(GetCurrentProcess(), &scanBytes[i + j + k], 6);
                                found = true;
                                break;
                            }
                            else if (scanBytes[i + j + k] == 0x0F && scanBytes[i + j + k + 1] == 0x84)
                            {
                                auto Scuffness = __int64(&scanBytes[i + j + k]);
                                Scuffness = (Scuffness + 6) + *(int32_t*)(Scuffness + 2);

                                if (*(uint32_t*)(Scuffness + 3) != 0xF0 && (*(uint8_t*)(Scuffness + 2) != 0xC || *(uint8_t*)(Scuffness + 3) != 0xB) && *(uint8_t*)(Scuffness + 2) != 0x09)
                                    continue;

                                Hooking::Patch<uint16_t>(__int64(&scanBytes[i + j + k]), 0xe990);
                                if ((scanBytes[i + j + 1] & 0xF8) == 0x38)
                                    Hooking::Patch<uint32_t>(__int64(&scanBytes[i + j]), 0x90909090);
                                else if ((scanBytes[i + j + 1] & 0xFC) == 0x80)
                                {
                                    DWORD og;
                                    VirtualProtect(&scanBytes[i + j], 5, PAGE_EXECUTE_READWRITE, &og);
                                    *(uint32*)(&scanBytes[i + j]) = 0x90909090;
                                    *(uint8*)(&scanBytes[i + j + 4]) = 0x90;
                                    VirtualProtect(&scanBytes[i + j], 5, og, &og);
                                }
                                FlushInstructionCache(GetCurrentProcess(), &scanBytes[i + j], 5);
                                FlushInstructionCache(GetCurrentProcess(), &scanBytes[i + j + k], 2);
                                found = true;
                                break;
                            }
                        }
                        if (found)
                            break;
                    }
                }
            }
        }
    }
}

void HookNetModeFromURL()
{
    static const char* Patterns[] = {
        "48 89 5C 24 ? 55 56 57 41 54 41 55 41 56 41 57 48 81 EC ? ? ? ? 4C 8B C1",
        "48 89 5C 24 ? 55 56 57 41 54 41 55 41 56 41 57 48 81 EC ? ? ? ? 48 8B D1",
        "48 89 5C 24 ? 55 56 57 41 54 41 55 41 56 41 57 48 81 EC ? ? ? ? 4C 8B D1",
        "48 89 5C 24 ? 48 89 6C 24 ? 48 89 74 24 ? 57 41 54 41 55 41 56 41 57 48 81 EC ? ? ? ? 4C 8B D1",
    };

    uintptr_t AttemptDeriveFromURL = 0;
    for (auto Pattern : Patterns)
        if ((AttemptDeriveFromURL = Memcury::Scanner::FindPattern(Pattern).Get()))
            break;

    if (!AttemptDeriveFromURL)
    {
        printf("Net mode function not found\n");
        return;
    }

    Hooking::Hook(AttemptDeriveFromURL, (void*)&Misc::NetMode);
    PatchAllNetModes(AttemptDeriveFromURL);
}

uint32_t CheckCheckpointHeartBeat()
{
    return -1;
}

bool RetFalse()
{
    return false;
}

__int64 (*CrashSomethingOG)(__int64 a1, __int64 a2);
__int64 CrashSomething(__int64 a1, __int64 a2)
{
    if (!a1)
        return 0;

    return CrashSomethingOG(a1, a2);
}

void PatchNewerVersions()
{
    const double Version = VersionInfo.FortniteVersion;

    if (Version >= 17)
    {
        auto Address = Memcury::Scanner::FindPattern("48 89 5C 24 10 48 89 6C 24 20 56 57 41 54 41 56 41 57 48 81 EC ? ? ? ? 65 48 8B 04 25 ? ? ? ? 4C 8B F9").Get();

        if (!Address)
            Address = Memcury::Scanner::FindPattern("48 89 5C 24 ? 48 89 6C 24 ? 48 89 74 24 ? 57 41 54 41 55 41 56 41 57 48 81 EC ? ? ? ? 65 48 8B 04 25 ? ? ? ? 4C 8B E9").Get();

        if (!Address)
            Address = Memcury::Scanner::FindPattern("48 89 5C 24 ? 48 89 6C 24 ? 56 57 41 54 41 55 41 56 48 81 EC ? ? ? ? 65 48 8B 04 25").Get();

        Hooking::Hook(Address, (void*)&CheckCheckpointHeartBeat);
    }

    if (Version >= 25 && Version < 28)
        Hooking::Hook(Memcury::Scanner::FindPattern("48 89 5C ? ? 57 48 83 EC ? 48 8B D1 48 85 C9 74 ?").Get(), (void*)&RetFalse);

    if (Version >= 23)
    {
        auto Pattern = Memcury::Scanner::FindPattern("48 8B 01 FF 90 ? ? ? ? 48 8B 8B ? ? ? ? 48 85 C9 74 ? 48 8B 01 FF 90 ? ? ? ? 48 8D 8B");
        auto PatchPoint = Pattern.ScanFor(VersionInfo.EngineVersion < 5.5 ? std::vector<uint8_t>{ 0x48, 0x89, 0x5C } : std::vector<uint8_t>{ 0x40, 0x53 }, false).ScanFor({ 0x83, 0xF8, 0x02 }).Get();

        if (PatchPoint && *(uint8_t*)PatchPoint == 0x83)
            Hooking::Patch<uint8_t>(PatchPoint + 2, 0x1);
    }

    if (Version >= 24.30)
    {
        auto Address = VersionInfo.EngineVersion == 5.3 ? Memcury::Scanner::FindPattern("40 53 48 83 EC ? 48 8B DA 49 8B D0 E8 ? ? ? ? 48 85 C0 0F 85 ? ? ? ? 48 39 83").Get()
                                                       : Memcury::Scanner::FindPattern("48 89 5C 24 ? 48 89 6C 24 ? 48 89 74 24 ? 57 41 56 41 57 48 83 EC ? 4C 8D B1 ? ? ? ? 33 DB 49 8D 7E").Get();

        if (!Address)
            Address = Memcury::Scanner::FindPattern("40 53 48 83 EC ? 48 8B DA 48 8B D1 48 81 C1 ? ? ? ? E8 ? ? ? ? 48 85 C0 74 ? 4C 8B 0B 45 33 C0").Get();

        Hooking::Hook(Address, (void*)&CrashSomething, CrashSomethingOG);
    }
}
}

int Misc::NetMode()
{
    return 1;
}

float Misc::MaxTickRate(UEngine* Engine, float DeltaSeconds, bool bSmooth)
{
    return static_cast<float>(Config::TickRate);
}

void* Misc::SendRequest(void* Self, void* Request, int)
{
    if (VersionInfo.EngineVersion < 4.23)
    {
        const __int64 FlagOffset = VersionInfo.FortniteVersion >= 4.2 ? 0x28 : 0x60;
        *reinterpret_cast<int*>(reinterpret_cast<__int64>(Request) + FlagOffset) = 3;
    }

    return SendRequest_Original(Self, Request, 3);
}

void Misc::Hook()
{
    const double Version = VersionInfo.FortniteVersion;

    // Newer builds work out the net mode in a second, mostly inlined place
    const bool bNetModeFromURLOnly = Version == 23.00 || (Version >= 24.30 && Version != 28.30 && Version != 29.40) || Version >= 30;

    if (bNetModeFromURLOnly || Version >= 28)
        HookNetModeFromURL();

    if (!bNetModeFromURLOnly)
        Hooking::Hook(FindGetNetMode(), (void*)&Misc::NetMode);

    Hooking::Hook(FindSendRequestNow(), (void*)&Misc::SendRequest, SendRequest_Original);
    Hooking::Hook(FindGetMaxTickRate(), (void*)&Misc::MaxTickRate, MaxTickRate_Original);

    PatchNewerVersions();
}
