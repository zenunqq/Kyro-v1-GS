#include "pch.h"
#include "../Public/Offsets.h"

namespace
{
    const std::vector<std::vector<uint8_t>> GlobalBoolOps = {
        { 0x88, 0x05 }, { 0xC6, 0x05 }, { 0x88, 0x1D }, { 0x44, 0x88 }, { 0x40, 0x88 }
    };

    uint64_t FindGlobalBool(const wchar_t* Text, int Skip)
    {
        auto Ref = Memcury::Scanner::FindStringRef(Text).Get();
        if (!Ref)
            return 0;

        uint8_t Prefix = 0;

        for (int Distance = 0; Distance < 0x100; Distance++)
        {
            uint8_t* At = (uint8_t*)(Ref - Distance);

            for (const auto& Op : GlobalBoolOps)
            {
                bool Match = true;
                for (size_t i = 0; i < Op.size(); i++)
                {
                    if (Op[i] != At[i])
                    {
                        Match = false;
                        break;
                    }
                }

                if (!Match)
                    continue;

                bool LongForm = Op[0] == 0x44 || Op[0] == 0x40;
                if (LongForm && (At[2] == 0x74 || At[2] == 0x30))
                    continue;

                if (Prefix == 0)
                    Prefix = Op[0];
                else if (Prefix != Op[0])
                    continue;

                if (Skip-- > 0)
                    continue;

                return Memcury::Scanner(At).RelativeOffset(LongForm ? 3 : 2, Op[0] == 0xC6).Get();
            }
        }

        return 0;
    }

    uint64_t FindKickPlayer()
    {
        if (VersionInfo.EngineVersion == 4.16)
        {
            auto Pattern = Memcury::Scanner::FindPattern("40 53 56 48 81 EC ? ? ? ? 48 8B DA 48 8B F1 E8 ? ? ? ? 48 8B 06 48 8B CE").Get();
            if (Pattern)
                return Pattern;
        }
        else if (std::floor(VersionInfo.FortniteVersion) == 18)
        {
            return Memcury::Scanner::FindPattern("48 8B C4 48 89 58 08 48 89 70 10 48 89 78 18 4C 89 60 20 55 41 56 41 57 48 8B EC 48 83 EC 60 48 83 65 ? ? 4C 8B F2 83 65 E8 00 4C 8B E1 83 65 EC").Get();
        }
        else if (std::floor(VersionInfo.FortniteVersion) == 19)
        {
            auto Pattern = Memcury::Scanner::FindPattern("48 89 5C 24 ? 55 56 57 41 54 41 55 41 56 41 57 48 8D 6C 24 ? 48 81 EC ? ? ? ? 45 33 E4 48 8B FA 41 8B DC").Get();

            if (!Pattern)
                Pattern = Memcury::Scanner::FindPattern("48 89 5C 24 ? 55 56 57 48 8B EC 48 83 EC 60 48 8B FA 48 8B F1 E8").Get();

            return Pattern;
        }
        else if (VersionInfo.EngineVersion >= 5.4)
        {
            auto Pattern = Memcury::Scanner::FindPattern("48 89 5C 24 ? 55 56 57 41 54 41 55 41 56 41 57 48 8D 6C 24 ? 48 81 EC ? ? ? ? 48 8B 05 ? ? ? ? 48 33 C4 48 89 45 ? 45 33 ED 48 8B FA 41 8B DD").Get();

            if (!Pattern)
                Pattern = Memcury::Scanner::FindPattern("48 89 5C 24 ? 55 56 57 41 54 41 55 41 56 41 57 48 8D 6C 24 ? 48 81 EC ? ? ? ? 48 8B 05 ? ? ? ? 48 33 C4 48 89 45 ? 33 DB 48 8B FA 89 5C 24").Get();

            if (!Pattern)
                Pattern = Memcury::Scanner::FindPattern("48 89 5C 24 ? 55 56 57 41 54 41 55 41 56 41 57 48 8D AC 24 ? ? ? ? 48 81 EC ? ? ? ? 48 8B 05 ? ? ? ? 48 33 C4 48 89 85 ? ? ? ? 33 FF 48 8B F2 89 7C 24").Get();

            if (!Pattern)
                Pattern = Memcury::Scanner::FindPattern("48 89 5C 24 ? 55 56 57 41 54 41 55 41 56 41 57 48 8D AC 24 ? ? ? ? 48 81 EC ? ? ? ? 48 8B 05 ? ? ? ? 48 33 C4 48 89 85 ? ? ? ? 45 33 E4 48 8B F2 41 8B FC").Get();

            if (!Pattern)
                Pattern = Memcury::Scanner::FindPattern("48 89 5C 24 ? 55 56 57 41 54 41 55 41 56 41 57 48 8D 6C 24 ? 48 81 EC ? ? ? ? 48 8B 05 ? ? ? ? 48 33 C4 48 89 45 ? 45 33 E4 48 8B FA 41 8B DC").Get();

            if (!Pattern)
                Pattern = Memcury::Scanner::FindPattern("48 89 5C 24 ? 55 56 57 41 54 41 55 41 56 41 57 48 8D AC 24 ? ? ? ? 48 81 EC ? ? ? ? 48 8B 05 ? ? ? ? 48 33 C4 48 89 85 ? ? ? ? 45 33 F6 48 89 4C 24 ? 45 8B FE").Get();

            if (!Pattern)
                Pattern = Memcury::Scanner::FindPattern("48 89 5C 24 ? 55 56 57 41 54 41 55 41 56 41 57 48 8D AC 24 ? ? ? ? 48 81 EC ? ? ? ? 48 8B 05 ? ? ? ? 48 33 C4 48 89 85 ? ? ? ? 45 33 ED 48 89 55 ? 41 8B FD").Get();

            return Pattern;
        }
        else if (VersionInfo.EngineVersion >= 5.0)
        {
            auto Pattern = Memcury::Scanner::FindPattern("48 89 5C ?? ?? 55 56 57 41 54 41 55 41 56 41 57 48 8D 6C ?? ?? 48 81 EC ?? ?? ?? ?? 48 8B 05 ?? ?? ?? ?? 48 33 C4 48 89 45 ?? 45 33 E4 48 8B FA 41 8B DC").Get();

            if (!Pattern)
                Pattern = Memcury::Scanner::FindPattern("48 89 5C ?? ?? 55 56 57 41 54 41 55 41 56 41 57 48 8D 6C ?? ?? 48 81 EC ?? ?? ?? ?? 48 8B 05 ?? ?? ?? ?? 48 33 C4 48 89 45 ?? 45 33 FF 48 8B FA 41 8B DF").Get();

            if (!Pattern)
                Pattern = Memcury::Scanner::FindPattern("48 89 5C ?? ?? 55 56 57 41 54 41 55 41 56 41 57 48 8D 6C ?? ?? 48 81 EC ?? ?? ?? ?? 48 8B 05 ?? ?? ?? ?? 48 33 C4 48 89 45 ?? 45 33 ED 48 8B FA 41 8B DD").Get();

            if (!Pattern)
                Pattern = Memcury::Scanner::FindPattern("48 89 5C 24 ? 55 56 57 41 54 41 55 41 56 41 57 48 8D 6C 24 ? 48 81 EC ? ? ? ? 45 33 ED 48 8B FA 41 8B DD").Get();

            if (!Pattern)
                Pattern = Memcury::Scanner::FindPattern("48 89 5C 24 ? 55 56 57 41 54 41 55 41 56 41 57 48 8D 6C 24 ? 48 81 EC ? ? ? ? 48 8B 05 ? ? ? ? 48 33 C4 48 89 45 ? 33 DB 48 8B FA").Get();

            return Pattern;
        }
        else if (VersionInfo.FortniteVersion >= 7.00 && VersionInfo.FortniteVersion <= 15.50)
        {
            return Memcury::Scanner::FindPattern("48 89 5C 24 08 48 89 74 24 10 57 48 83 EC ? 49 8B F0 48 8B DA 48 85 D2").Get();
        }

        auto Ref = (uint8_t*)Memcury::Scanner::FindStringRef(L"Validation Failure: %s. kicking %s", false, VersionInfo.EngineVersion <= 4.21, VersionInfo.FortniteVersion >= 19).Get();

        if (Ref)
        {
            for (int i = 0; i < 2000; i++)
            {
                if (Ref[-i] == 0x40 && Ref[-i + 1] == 0x53)
                    return (uint64_t)(Ref - i);

                if (Ref[-i] == 0x40 && Ref[-i + 1] == 0x55)
                    return (uint64_t)(Ref - i);
            }
        }

        auto Ref2 = (uint8_t*)Memcury::Scanner::FindStringRef(L"Failed to kick player").Get();

        if (Ref2)
        {
            for (int i = 0; i < 3000; i++)
            {
                if (Ref2[-i] == 0x48 && Ref2[-i + 1] == 0x89 && Ref2[-i + 2] == 0x5C)
                    return (uint64_t)(Ref2 - i);

                if (VersionInfo.FortniteVersion >= 17 && Ref2[-i] == 0x48 && Ref2[-i + 1] == 0x8B && Ref2[-i + 2] == 0xC4)
                    return (uint64_t)(Ref2 - i);
            }
        }

        return Memcury::Scanner::FindPattern("40 53 41 56 48 81 EC ? ? ? ? 48 8B 01 48 8B DA 4C 8B F1 FF 90").Get();
    }
}

uint64_t FindGIsClient()
{
    static uint64_t Address = FindGlobalBool(L"AllowCommandletRendering", 2);
    if (!Address)
        Address = FindGlobalBool(L"llowCommandletRendering", 2);
    return Address;
}

uint64_t FindGIsServer()
{
    static uint64_t Address = FindGlobalBool(L"AllowCommandletRendering", 1);
    if (!Address)
        Address = FindGlobalBool(L"llowCommandletRendering", 1);
    return Address;
}

uint64_t FindGetNetMode()
{
    static uint64_t Address = 0;
    if (Address)
        return Address;

    if (floor(VersionInfo.FortniteVersion) == 18)
        return Address = Memcury::Scanner::FindPattern("48 83 EC 28 48 83 79 ? ? 75 20 48 8B 91 ? ? ? ? 48 85 D2 74 1E 48 8B 02 48 8B CA FF 90").Get();

    uint8_t* Ref = (uint8_t*)Memcury::Scanner::FindStringRef(L"PREPHYSBONES").Get();
    uint8_t* Start = nullptr;

    for (uint8_t* P = Ref; P > Ref - 1000; --P)
    {
        if (P[0] == 0x40 && P[1] == 0x55)
        {
            Start = P;
            break;
        }
    }

    if (!Start)
        return 0;

    for (uint8_t* P = Start; P < Start + 400; ++P)
    {
        if (P[0] == 0xE8 && P[-1] != 0x8B && P[-1] != 0xE7 && P[-1] != 0x24)
            return Address = Memcury::Scanner(P).RelativeOffset(1).Get();
    }

    return 0;
}

uint64_t FindInitListen()
{
    static uint64_t Address = 0;
    if (Address)
        return Address;

    const double Engine = VersionInfo.EngineVersion;
    const double Version = VersionInfo.FortniteVersion;

    if (Engine >= 5.0)
    {
        Address = Memcury::Scanner::FindPattern("4D 8B C8 4C 8B C2 33 D2 FF 90 ? ? ? ? 84 C0 75 ? 80 3D").ScanFor({ 0x4C, 0x8B, 0xDC }, false).Get();

        if (!Address)
        {
            const char* Fallbacks[] = {
                "4C 8B DC 49 89 5B ? 49 89 73 ? 57 48 83 EC ? 48 8B BC 24",
                "4C 8B DC 49 89 5B 08 49 89 73 10 57 48 83 EC 40 48 8B 7C 24 ? 49 8B F0 48 8B 01 48 8B D9 49 89 7B E0 45"
            };

            for (auto Pattern : Fallbacks)
            {
                Address = Memcury::Scanner::FindPattern(Pattern).Get();
                if (Address)
                    break;
            }
        }
    }
    else if (Engine >= 4.27)
    {
        Address = Memcury::Scanner::FindPattern("4C 8B DC 49 89 5B 08 49 89 73 10 57 48 83 EC 50 48 8B BC 24 ? ? ? ? 49 8B F0 48 8B 01 48 8B").Get();
    }
    else if (Version == 1.91)
    {
        Address = ImageBase + 0x3A5D200;
    }
    else
    {
        uint8_t* Ref = (uint8_t*)Memcury::Scanner::FindStringRef(L"%s IpNetDriver listening on port %i").Get();
        int Seen = 0;

        for (uint8_t* P = Ref; P > Ref - 2000; --P)
        {
            if (P[0] == 0x48 && P[1] == 0x89 && P[2] == 0x5C)
            {
                if (Seen++ == 0)
                    continue;

                Address = (uint64_t)P;
                break;
            }
        }
    }

    return Address;
}

uint64_t FindGetWorldContext()
{
    static uint64_t Address = 0;
    if (Address)
        return Address;

    const char* Patterns[] = {
        "48 8B 81 ? ? ? ? 48 63 89 ? ? ? ? 4C 8D 04 C8 49 3B C0 74 ? 48 8B 08 48 39 91 80 02 00 00 75 ? 48 8B C1 C3",
        "48 8B 81 ? ? ? ? 48 63 89 ? ? ? ? 4C 8D 04 C8 49 3B C0 74 ? 48 8B 08 48 39 91 B8 02 00 00 75 ? 48 8B C1 C3",
        "48 8B 81 ? ? ? ? 48 63 89 ? ? ? ? 4C 8D 04 C8 49 3B C0 74 ? 48 8B 08 48 39 91 70 02 00 00 75 ? 48 8B C1 C3",
        "48 8B 81 ? ? ? ? 48 63 89 ? ? ? ? 4C 8D 04 C8 49 3B C0 74 ? 48 8B 08 48 39 91 ? ? ? ? 75 ? 48 8B C1 C3",
        "48 8B 81 ? ? ? ? 48 63 89 ? ? ? ? 4C 8D 04 C8 49 3B C0 74 ? 48 8B 08 48 39 91 B8 02 00 00 74 ? 48 83 C0 08 EB ??",
        "48 8B 81 ? ? ? ? 48 63 89 ? ? ? ? 4C 8D 04 C8 49 3B C0 74 ? 48 8B 08 48 39 91 ? ? ? ? 74 ? 48 83 C0 08 EB ??",
        "40 53 48 83 EC ?? F6 41 08 10 48 8B D9 75 ?? 48 8B 41 20"
    };

    for (const char* Pattern : Patterns)
    {
        Address = Memcury::Scanner::FindPattern(Pattern).Get();
        if (Address)
            break;
    }

    return Address;
}

uint64_t FindCreateNetDriver()
{
    static uint64_t Address = 0;
    if (Address)
        return Address;

    Address = Memcury::Scanner::FindPattern("49 8B D8 48 8B F9 E8 ?? ?? ?? ?? 48 8B D0 4C 8B C3 48 8B CF 48 8B 5C 24 ?? 48 83 C4 ?? 5F E9 ?? ?? ?? ??").Get();

    if (!Address)
        Address = Memcury::Scanner::FindPattern("E8 ?? ?? ?? ?? 4C 8B 44 24 ?? 48 8B D0 48 8B CB E8 ?? ?? ?? ?? 48 83 C4 ?? 5B C3").Get();

    if (!Address)
        Address = Memcury::Scanner::FindPattern("33 D2 E8 ?? ?? ?? ?? 48 8B D0 4C 8B C3 48 8B CF E8 ?? ?? ?? ?? 48 8B 5C 24 ?? 48 83 C4 ?? 5F C3").Get();

    if (Address)
    {
        for (int i = 0; i < 0x200; i++)
        {
            uint8_t* P = (uint8_t*)(Address - i);

            if (P[0] == 0x48 && P[1] == 0x89 && P[2] == 0x5C)
            {
                Address = (uint64_t)P;
                break;
            }

            if (P[0] == 0x4C && P[1] == 0x89 && P[2] == 0x44)
            {
                Address = (uint64_t)P;
                break;
            }
        }
    }

    return Address;
}

uint64_t FindCreateNetDriverWorldContext()
{
    static uint64_t Address = 0;
    if (Address)
        return Address;

    if (std::floor(VersionInfo.FortniteVersion) == 19)
        return Address = Memcury::Scanner::FindPattern("41 56 48 83 EC ? 48 63 81 ? ? ? ? 48 8D ? ? ? ? ? 48 8B B9 ? ? ? ? 4C 8B F2").ScanFor({ 0xC3 }, false).ScanFor({ 0x48 }).Get();

    if (VersionInfo.FortniteVersion >= 20)
    {
        auto Find = Memcury::Scanner::FindPattern("41 56 41 57 48 83 EC ? 48 63 81 ? ? ? ? 48 8D ? ? ? ? ? 48 8B B9");

        if (!Find.Get())
            Find = Memcury::Scanner::FindPattern("41 56 41 57 48 8B EC 48 83 EC ? 48 63 81 ? ? ? ? 48 8D ? ? ? ? ? 48 8B B1");

        if (!Find.Get())
            Find = Memcury::Scanner::FindPattern("41 56 41 57 48 8B EC 48 83 EC ? 48 63 81 ? ? ? ? 48 8D ? ? ? ? ? 4C 8B B1");

        if (!Find.Get())
            Find = Memcury::Scanner::FindPattern("41 56 41 57 48 8D AC 24 ? ? ? ? 48 81 EC ? ? ? ? 48 8B 05 ? ? ? ? 48 33 C4 48 89 85 ? ? ? ? 48 63 81 ? ? ? ? 4C 8D 3D");

        if (!Find.Get())
            Find = Memcury::Scanner::FindPattern("41 56 41 57 48 83 EC ? 4C 8B EA 4C 8B E1 48 81 C1");

        if (!Find.Get())
            Find = Memcury::Scanner::FindPattern("41 56 41 57 48 83 EC ? 48 63 81 ? ? ? ? 4C 8D 35");

        uint64_t Start = Find.Get();
        if (Start)
        {
            for (int i = 0; i < 2048; i++)
            {
                uint8_t* P = (uint8_t*)(Start - i);

                if (*P == 0xC3)
                {
                    Start = (uint64_t)P;
                    break;
                }

                if (VersionInfo.FortniteVersion >= 25 && *P == 0xE9)
                {
                    Start = (uint64_t)P;
                    break;
                }
            }

            Address = Memcury::Scanner(Start).ScanFor({ 0x48 }).Get();
        }

        return Address;
    }

    auto Find = Memcury::Scanner::FindPattern("C7 44 24 ? 00 20 00 00 33 D2 48 8B C8 E8 ? ? ? ? 48 ?? 4C");

    if (!Find.Get())
        Find = Memcury::Scanner::FindPattern("C7 44 24 ? 00 20 00 00 48 8B C8 E8 ? ? ? ? 48 ?? 4C");

    if (!Find.Get())
        return 0;

    return Address = Find.ScanFor({ 0x48, 0x83, 0xEC }, false).ScanFor({ 0xC3 }, false).ScanFor({ 0x48 }).Get();
}

uint64_t FindSetWorld()
{
    static uint64_t Address = 0;
    if (Address)
        return Address;

    Address = VersionInfo.FortniteVersion <= 13.20 ? Memcury::Scanner::FindStringRef(L"AOnlineBeaconHost::InitHost failed").ScanFor({ 0x48, 0x8B, 0xD0, 0xE8 }, false).RelativeOffset(4).Get() : 0;

    if (VersionInfo.FortniteVersion >= 25)
    {
        Address = Memcury::Scanner::FindPattern("48 8B C4 48 89 58 ? 48 89 70 ? 48 89 78 ? 4C 89 70 ? 41 57 48 83 EC ? 48 8B FA 4C 8D B1 ? ? ? ? 48 8B 91").Get();

        if (!Address)
            Address = Memcury::Scanner::FindPattern("48 89 5C 24 ? 48 89 6C 24 ? 48 89 74 24 ? 57 41 56 41 57 48 83 EC ? 4C 8D B9 ? ? ? ? 48 8B FA").Get();
    }
    else
    {
        if (VersionInfo.FortniteVersion >= 19)
            Address = Memcury::Scanner::FindPattern("48 89 5C 24 ? 57 48 83 EC ? 48 8B FA 48 8B D9 48 8B 91 ? ? ? ? 48 85 D2 75").Get();

        if (!Address && VersionInfo.FortniteVersion > 13.20)
        {
            uint32 Slot = 0;
            const int Season = (int)floor(VersionInfo.FortniteVersion);

            switch (Season)
            {
            case 13:
                Slot = 0x70;
                break;
            case 18:
                Slot = 0x73;
                break;
            case 19:
                Slot = 0x7a;
                break;
            case 20:
            case 22:
            case 23:
                Slot = 0x7b;
                break;
            case 21:
                Slot = 0x7c;
                break;
            case 24:
                Slot = 0x7d;
                break;
            default:
                if (VersionInfo.FortniteVersion >= 14 && VersionInfo.FortniteVersion <= 15.2)
                    Slot = 0x71;
                else if (VersionInfo.FortniteVersion >= 15.3 && VersionInfo.FortniteVersion < 18)
                    Slot = 0x72;
                break;
            }

            Address = (uint64_t)DefaultObjImpl("NetDriver")->Vft[Slot];
        }
    }

    return Address;
}

uint64_t FindTickFlush()
{
    static uint64_t Address = 0;
    if (Address)
        return Address;

    if (VersionInfo.EngineVersion == 4.16)
        Address = Memcury::Scanner::FindPattern("4C 8B DC 55 53 56 57 49 8D AB ? ? ? ? 48 81 EC ? ? ? ? 41 0F 29 7B").Get();

    if (VersionInfo.EngineVersion == 4.19)
    {
        Address = Memcury::Scanner::FindPattern("4C 8B DC 55 49 8D AB ? ? ? ? 48 81 EC ? ? ? ? 45 0F 29 43 ? 45 0F 29 4B ? 48 8B 05 ? ? ? ? 48").Get();
    }
    else if (VersionInfo.EngineVersion >= 4.27 && VersionInfo.EngineVersion < 5.0)
    {
        Address = Memcury::Scanner::FindPattern("48 8B C4 48 89 58 18 55 56 57 41 54 41 55 41 56 41 57 48 8D A8 ? ? ? ? 48 81 EC ? ? ? ? 0F 29 70 B8 0F 29 78 A8 48 8B 05 ? ? ? ? 48 33 C4 48 89 85 ? ? ? ? 8A").Get();

        if (!Address)
            Address = Memcury::Scanner::FindPattern("48 8B C4 48 89 58 18 55 56 57 41 54 41 55 41 56 41 57 48 8D A8 ? ? ? ? 48 81 EC ? ? ? ? 0F 29 70 B8 0F 29 78 A8 48 8B 05 ? ? ? ? 48 33 C4 48 89 85 ? ? ? ? 44 0F").Get();

        if (!Address)
            Address = Memcury::Scanner::FindPattern("48 8B C4 48 89 58 18 55 56 57 41 54 41 55 41 56 41 57 48 8D A8 ? ? ? ? 48 81 EC ? ? ? ? 0F 29 70 B8 0F 29 78 A8 48 8B 05 ? ? ? ? 48 33 C4 48 89 85 ? ? ? ? 48 8B F9 48 89 4D 38 48 8D 4D 40").Get();
    }
    else if (!Address)
    {
        uint8_t* Ref = (uint8_t*)Memcury::Scanner::FindStringRef(L"STAT_NetTickFlush", false).Get();

        if (!Ref && VersionInfo.EngineVersion == 4.20)
        {
            Address = Memcury::Scanner::FindPattern("4C 8B DC 55 49 8D AB ? ? ? ? 48 81 EC ? ? ? ? 45 0F 29 43 ? 45 0F 29 4B ? 48 8B 05 ? ? ? ? 48").Get();
        }
        else
        {
            for (int i = 0; i < 1000; i++)
            {
                uint8_t* P = Ref - i;

                if (P[0] == 0x48 && P[1] == 0x8B && P[2] == 0xC4)
                {
                    Address = (uint64_t)P;
                    break;
                }

                if (P[0] == 0x4C && P[1] == 0x8B && P[2] == 0xDC)
                {
                    Address = (uint64_t)P;
                    break;
                }

                if (P[0] == 0x48 && P[1] == 0x89 && P[2] == 0x5C)
                {
                    Address = (uint64_t)P;
                    break;
                }

                if (P[0] == 0x40 && P[1] == 0x55)
                {
                    Address = (uint64_t)P;
                    break;
                }
            }
        }
    }

    return Address;
}

uint64_t FindSendRequestNow()
{
    static uint64_t Address = 0;
    if (Address)
        return Address;

    uint8_t* Ref = (uint8_t*)Memcury::Scanner::FindStringRef(L"MCP-Profile: Dispatching request to %s", true, 0, VersionInfo.FortniteVersion >= 19).Get();

    if (!Ref)
        Ref = (uint8_t*)Memcury::Scanner::FindStringRef(L"MCP-Profile: Dispatching request to %s - ContextCredentials: %s", true, 0, VersionInfo.FortniteVersion >= 19).Get();

    if (!Ref)
        return 0;

    for (int i = 0; i < 1000; i++)
    {
        uint8_t* P = Ref - i;

        if (P[0] == 0x48 && P[1] == 0x89 && P[2] == 0x5C)
        {
            Address = (uint64_t)P;
            break;
        }

        if (P[0] == 0x48 && P[1] == 0x8B && P[2] == 0xC4)
        {
            Address = (uint64_t)P;
            break;
        }
    }

    return Address;
}

uint64_t FindGetMaxTickRate()
{
    static uint64_t Address = 0;
    if (Address)
        return Address;

    if (VersionInfo.EngineVersion >= 5.0)
    {
        Address = Memcury::Scanner::FindPattern("48 8B C4 48 89 58 ? 48 89 68 ? 48 89 70 ? 57 41 55 41 56 48 83 EC ? 0F 29 70 ? 48 8B D9 0F 29").Get();

        if (!Address)
            Address = Memcury::Scanner::FindPattern("40 53 48 83 EC 50 0F 29 74 24 ? 48 8B D9 0F 29 7C 24 ? 0F 28 F9 44 0F 29").Get();

        if (!Address)
            Address = Memcury::Scanner::FindPattern("48 8B C4 48 89 58 ? 48 89 68 ? 48 89 70 ? 57 41 54 41 56 48 83 EC ? 0F 29 70 ? 48 8B D9").Get();

        return Address;
    }

    if (VersionInfo.EngineVersion >= 4.27)
        return Address = Memcury::Scanner::FindPattern("40 53 48 83 EC 60 0F 29 74 24 ? 48 8B D9 0F 29 7C 24 ? 0F 28").Get();

    uint8_t* Ref = (uint8_t*)Memcury::Scanner::FindStringRef(L"Hitching by request!").Get();

    if (!Ref)
        return 0;

    for (int i = 0; i < 400; i++)
    {
        if (Ref[-i] == 0x40 && Ref[-i + 1] == 0x53)
        {
            Address = (uint64_t)(Ref - i);
            break;
        }

        if (Ref[-i] == 0x48 && Ref[-i + 1] == 0x89 && Ref[-i + 2] == 0x5C)
        {
            Address = (uint64_t)(Ref - i);
            break;
        }
    }

    return Address;
}

uint64_t FindPickTeam()
{
    static uint64_t Address = 0;
    if (Address)
        return Address;

    if (VersionInfo.EngineVersion == 4.26)
    {
        Address = Memcury::Scanner::FindPattern("88 54 24 10 53 56 41 54 41 55 41 56 48 83 EC 60 4C 8B A1", false).Get();

        if (!Address)
            Address = Memcury::Scanner::FindPattern("88 54 24 10 53 55 56 41 55 41 ? 48 83 EC 70 48", false).Get();

        if (Address)
            return Address;
    }
    else if (VersionInfo.FortniteVersion == 7.20 || VersionInfo.FortniteVersion == 7.30)
    {
        return Address = Memcury::Scanner::FindPattern("89 54 24 10 53 56 41 54 41 55 41 56 48 81 EC").Get();
    }

    auto Ref = Memcury::Scanner::FindStringRef(L"PickTeam for [%s] used beacon value [%d]", true, 0, VersionInfo.FortniteVersion >= 19);

    if (!Ref.Get())
        Ref = Memcury::Scanner::FindStringRef(L"PickTeam for [%s] used beacon value [%s]", true, 0, VersionInfo.FortniteVersion >= 19);

    const std::vector<uint8_t> Pattern = VersionInfo.FortniteVersion <= 4.1 ? std::vector<uint8_t>{ 0x48, 0x89, 0x6C }
                                         : VersionInfo.FortniteVersion >= 16 ? std::vector<uint8_t>{ 0x48, 0x89, 0x5C }
                                                                             : std::vector<uint8_t>{ 0x40, 0x55 };

    return Address = Ref.ScanFor(Pattern, false).Get();
}

uint64_t FindStartAircraftPhase()
{
    static uint64_t Address = 0;
    if (Address)
        return Address;

    if (VersionInfo.EngineVersion < 4.27)
    {
        uint8_t* Ref = (uint8_t*)Memcury::Scanner::FindStringRef(L"STARTAIRCRAFT").Get();
        if (!Ref)
            return 0;

        int Calls = 0;

        for (int i = 0; i < 150; i++)
        {
            if (Ref[i] == 0xE8)
            {
                if (++Calls == 2)
                    return Address = Memcury::Scanner(Ref + i).RelativeOffset(1).Get();

                i += 4;
            }
        }
    }
    else
    {
        uint8_t* Ref = (uint8_t*)Memcury::Scanner::FindStringRef(L"STAT_StartAircraftPhase").Get();
        if (!Ref)
            return 0;

        for (int i = 0; i < 1000; i++)
        {
            if (Ref[-i] == 0x48 && Ref[-i + 1] == 0x8B && Ref[-i + 2] == 0xC4)
                return Address = (uint64_t)(Ref - i);
        }
    }

    return 0;
}

uint64_t FindFinishWorldInitialization()
{
    static uint64_t Address = 0;
    if (Address)
        return Address;

    auto Ref = Memcury::Scanner::FindStringRef(L"Can't find a FortAthenaMapInfo placed in map.  Skipping warmup and aircraft phases.", false, 0, VersionInfo.FortniteVersion >= 19, false);

    if (!Ref.IsValid())
    {
        auto MeshRef = Memcury::Scanner::FindStringRef(L"bEnableMeshNetwork");

        if (!MeshRef.IsValid())
            return Address = Memcury::Scanner::FindPattern("48 89 5C 24 ? 48 89 74 24 ? 55 57 41 56 48 8D 6C 24 ? 48 81 EC ? ? ? ? 48 8B 05 ? ? ? ? 48 33 C4 48 89 45 ? 48 8B F9 E8 ? ? ? ? 48 8B CF 4C 8B F0").Get();

        uint64_t Part = 0;

        for (int i = 0; i < 2000; i++)
        {
            uint8_t* P = (uint8_t*)(MeshRef.Get() - i);

            if (P[0] == 0x48 && P[1] == 0x83 && P[2] == 0xEC)
            {
                Part = (uint64_t)P;
                break;
            }

            if (P[0] == 0x48 && P[1] == 0x81 && P[2] == 0xEC)
            {
                Part = (uint64_t)P;
                break;
            }
        }

        uint64_t Func = 0;

        for (int i = 0; i < 2000; i++)
        {
            uint8_t* P = (uint8_t*)(Part - i);

            if (P[0] == 0x48 && P[1] == 0x8B && P[2] == 0xC4)
            {
                Func = (uint64_t)P;
                break;
            }

            if (P[0] == 0x48 && P[1] == 0x89 && P[2] == 0x5C)
            {
                Func = (uint64_t)P;
                break;
            }

            if (P[0] == 0x4C && P[1] == 0x8B && P[2] == 0xDC)
            {
                Func = (uint64_t)P;
                break;
            }

            if (P[0] == 0x40 && P[1] == 0x55)
            {
                Func = (uint64_t)P;
                break;
            }
        }

        Ref = Memcury::Scanner::FindPointerRef((void*)Func);
    }

    if (!Ref.Get())
        return 0;

    uint64_t Part = 0;

    for (int i = 0; i < 2000; i++)
    {
        uint8_t* P = (uint8_t*)(Ref.Get() - i);

        if (P[0] == 0x48 && P[1] == 0x83 && P[2] == 0xEC)
        {
            Part = (uint64_t)P;
            break;
        }

        if (P[0] == 0x48 && P[1] == 0x81 && P[2] == 0xEC)
        {
            Part = (uint64_t)P;
            break;
        }
    }

    for (int i = 0; i < 2000; i++)
    {
        uint8_t* P = (uint8_t*)(Part - i);

        if (P[0] == 0x48 && P[1] == 0x8B && P[2] == 0xC4)
            return Address = (uint64_t)P;

        if (P[0] == 0x48 && P[1] == 0x89 && P[2] == 0x5C)
            return Address = (uint64_t)P;

        if (P[0] == 0x4C && P[1] == 0x8B && P[2] == 0xDC)
            return Address = (uint64_t)P;

        if (P[0] == 0x40 && P[1] == 0x55)
            return Address = (uint64_t)P;
    }

    return 0;
}

uint64_t FindEncryptionPatch()
{
    static uint64_t Address = 0;
    if (Address)
        return Address;

    struct FCandidate
    {
        const char* Bytes;
        bool bWarn;
    };

    const FCandidate Candidates[] = {
        { "83 BD ? ? ? ? 01 7F 18 49 8D 4D D8 48 8B D6 E8 ? ? ? ? 48", false },
        { "83 BD ? ? ? ? ? 7F 18 49 8D 4D D8 48 8B D7 E8", true },
        { "83 7D 88 01 7F 0D 48 8B CE E8", false },
        { "83 7C 24 ?? 01 7F 0D 48 8B CF E8", false },
        { "83 7C 24 ? ? 7F 0D 49 8B CE", true },
        { "83 7C 24 ? ? 7F 0D 48 8B CE", true },
        { "83 7D ? ? 7F 14 48 8D 8B", true }
    };

    uint8_t* Point = nullptr;
    for (const auto& Candidate : Candidates)
    {
        Point = (uint8_t*)Memcury::Scanner::FindPattern(Candidate.Bytes, Candidate.bWarn).Get();
        if (Point)
            break;
    }

    if (!Point)
        return 0;

    for (int i = 0; i < 9; i++)
    {
        if (Point[i] == 0x7F)
            return Address = (uint64_t)(Point + i);
    }

    return 0;
}

uint64_t FindGameSessionPatch()
{
    static uint64_t Address = 0;
    if (Address)
        return Address;

    uint8_t* Ref = (uint8_t*)Memcury::Scanner::FindStringRef(L"Gamephase Step: %s", false).Get();
    uint8_t* Function = nullptr;

    if (Ref)
    {
        for (int i = 0; i < 3000 && !Function; i++)
        {
            uint8_t* P = Ref - i;

            if (P[0] == 0x40 && P[1] == 0x55)
                Function = P;
            else if (P[0] == 0x48 && P[1] == 0x89 && P[2] == 0x5C)
                Function = P;
            else if (P[0] == 0x48 && P[1] == 0x8B && P[2] == 0xC4)
                Function = P;
        }
    }
    else
    {
        Function = (uint8_t*)Memcury::Scanner::FindPattern("48 89 5C 24 ? 57 48 83 EC 20 E8 ? ? ? ? 48 8B D8 48 85 C0 0F 84 ? ? ? ? E8").Get();
    }

    if (!Function)
        return 0;

    for (int i = 0; i < 500; i++)
    {
        if (Function[i] == 0x0F && Function[i + 1] == 0x84)
            return Address = (uint64_t)(Function + i + 1);
    }

    return 0;
}

void FindNullsAndRetTrues()
{
    if (VersionInfo.EngineVersion == 4.16)
    {
        NullFuncs.push_back(Memcury::Scanner::FindPattern("48 89 54 24 ? 48 89 4C 24 ? 55 53 57 48 8D 6C 24 ? 48 81 EC ? ? ? ? 8B 41 08 C1 E8 05").Get());
    }
    else if (VersionInfo.EngineVersion == 4.20)
    {
        NullFuncs.push_back(Memcury::Scanner::FindStringRef(L"Widget Class %s - Running Initialize On Archetype, %s.").ScanFor(std::vector<uint8_t>{ 0x48, 0x89, 0x54 }, false).Get());

        if (VersionInfo.FortniteVersion > 3.2)
            NullFuncs.push_back(Memcury::Scanner::FindPattern("48 8B C4 57 48 81 EC ? ? ? ? 4C 8B 82 ? ? ? ? 48 8B F9 0F 29 70 E8 0F 29 78 D8").Get());
    }
    else if (VersionInfo.EngineVersion == 4.21)
    {
        NullFuncs.push_back(Memcury::Scanner::FindPattern("48 8B C4 48 89 58 08 48 89 70 10 57 48 81 EC ? ? ? ? 48 8B BA ? ? ? ? 48 8B DA 0F 29").Get());
        NullFuncs.push_back(Memcury::Scanner::FindStringRef(L"Widget Class %s - Running Initialize On Archetype, %s.")
                                .ScanFor(VersionInfo.FortniteVersion < 6.3 ? std::vector<uint8_t>{ 0x40, 0x55 } : std::vector<uint8_t>{ 0x48, 0x89, 0x5C }, false)
                                .Get());
        NullFuncs.push_back(Memcury::Scanner::FindPattern("48 89 5C 24 ? 48 89 74 24 ? 48 89 7C 24 ? 41 56 48 83 EC 30 41 0F B6 F0 48 8D 15 ? ? ? ? 48 8B F9 41 B8").Get());
    }
    else if (VersionInfo.EngineVersion >= 4.22 && VersionInfo.FortniteVersion <= 12.00)
    {
        if (VersionInfo.EngineVersion == 4.24)
            NullFuncs.push_back(Memcury::Scanner::FindPattern("40 53 57 48 83 EC ? 48 8B 01 48 8B F9 FF 90 ? ? ? ? 48 8B C8").Get());

        NullFuncs.push_back(Memcury::Scanner::FindPattern("48 89 5C 24 ? 57 48 83 EC 30 48 8B 41 28 48 8B DA 48 8B F9 48 85 C0 74 34 48 8B 4B 08 48 8D").Get());
    }
    else if (VersionInfo.EngineVersion == 4.25)
    {
        if (VersionInfo.FortniteVersion == 12.61)
            NullFuncs.push_back(Memcury::Scanner::FindPattern("48 89 5C 24 ? 55 57 41 54 41 56 41 57 48 8D 6C 24 ? 48 81 EC ? ? ? ? 48 8B 05 ? ? ? ? 48 33 C4 48 89 45 20 4C 8B A5").Get());
    }
    else if (VersionInfo.FortniteVersion == 14.60)
    {
        NullFuncs.push_back(Memcury::Scanner::FindPattern("40 55 57 41 57 48 8D 6C 24 ? 48 81 EC ? ? ? ? 80 3D ? ? ? ? ? 0F B6 FA 44 8B F9 74 3B 80 3D ? ? ? ? ? 0F").Get());
    }
    else if (VersionInfo.FortniteVersion >= 17.00)
    {
        if (std::floor(VersionInfo.FortniteVersion) == 17)
        {
            NullFuncs.push_back(Memcury::Scanner::FindPattern("48 8B C4 48 89 70 08 48 89 78 10 55 41 54 41 55 41 56 41 57 48 8D 68 A1 48 81 EC ? ? ? ? 45 33 ED").Get());
        }
        else if (VersionInfo.FortniteVersion >= 19.00 && VersionInfo.FortniteVersion < 20.00)
        {
            auto Pattern = Memcury::Scanner::FindPattern("48 89 5C 24 ? 48 89 74 24 ? 48 89 7C 24 ? 55 41 55 41 56 48 8B EC 48 83 EC 50 83 65 28 00 40 B6 05 40 38 35 ? ? ? ? 4C").Get();

            if (!Pattern)
                Pattern = Memcury::Scanner::FindPattern("48 89 5C 24 ? 48 89 74 24 ? 55 57 41 56 48 8B EC 48 83 EC ? 83 65 ? ? 40 B6").Get();

            NullFuncs.push_back(Pattern);
        }
        else if (VersionInfo.FortniteVersion >= 20.00 && VersionInfo.EngineVersion == 5.0)
        {
            NullFuncs.push_back(Memcury::Scanner::FindPattern("48 8B C4 48 89 58 08 4C 89 40 18 48 89 50 10 55 56 57 41 54 41 55 41 56 41 57 48 8D 68 98 48 81 EC ? ? ? ? 49 8B 48 20 45 33").Get());
            NullFuncs.push_back(Memcury::Scanner::FindPattern("48 89 5C 24 ? 57 48 83 EC 20 48 8B 41 20 48 8B FA 48 8B D9 BA ? ? ? ? 83 78 08 03 0F 8D").Get());
            NullFuncs.push_back(Memcury::Scanner::FindPattern("4C 89 44 24 ? 53 55 56 57 41 54 41 55 41 56 41 57 48 83 EC 68 48 8D 05 ? ? ? ? 0F").Get());
            NullFuncs.push_back(Memcury::Scanner::FindPattern("48 89 5C 24 ? 48 89 6C 24 ? 48 89 74 24 ? 57 48 83 EC 30 48 8B F9 48 8B CA E8").Get());
            NullFuncs.push_back(Memcury::Scanner::FindPattern("48 89 5C 24 ? 48 89 6C 24 ? 48 89 74 24 ? 57 41 ? 41 ? 48 83 EC 60 45 33 F6 4C 8D ? ? ? ? ? 48 8B DA").Get());
        }
        else if (VersionInfo.EngineVersion == 5.2)
        {
            NullFuncs.push_back(Memcury::Scanner::FindPattern("48 8B C4 48 89 58 ? 55 56 57 41 54 41 55 41 56 41 57 48 81 EC ? ? ? ? 0F 29 70 ? 48 8D 6C 24 ? 48 83 E5 ? 48 8B 05 ? ? ? ? 48 33 C4 48 89 85 ? ? ? ? 4C 8B F2").Get());
        }
        else if (VersionInfo.EngineVersion == 5.3)
        {
            NullFuncs.push_back(Memcury::Scanner::FindPattern("48 8B C4 48 89 58 ? 48 89 70 ? 55 57 41 54 41 56 41 57 48 81 EC").Get());
        }
        else if (VersionInfo.EngineVersion >= 5.4)
        {
            NullFuncs.push_back(Memcury::Scanner::FindPattern("48 8B C4 48 89 58 ? 48 89 70 ? 55 57 41 54 41 56 41 57 48 8D A8 ? ? ? ? 48 81 EC ? ? ? ? 0F 29 70 ? 48 8B 05 ? ? ? ? 48 33 C4 48 89 85 ? ? ? ? 45 33 FF").Get());
        }
    }

    if (VersionInfo.FortniteVersion == 2.5)
    {
        NullFuncs.push_back(Memcury::Scanner::FindPattern("40 55 56 41 56 48 8B EC 48 81 EC ? ? ? ? 48 8B 01 4C 8B F2").Get());
    }
    else if (VersionInfo.EngineVersion == 5.0)
    {
        auto Pattern = Memcury::Scanner::FindPattern("48 89 5C 24 ? 55 56 57 41 54 41 55 41 56 41 57 48 8B EC 48 83 EC 50 4C 8B FA 48 8B F1 E8").Get();

        if (!Pattern)
            Pattern = Memcury::Scanner::FindPattern("48 89 5C 24 ? 48 89 74 24 ? 55 57 41 54 41 55 41 56 48 8B EC 48 83 EC ? 4C 8B F2").Get();

        NullFuncs.push_back(Pattern);
    }
    else if (VersionInfo.EngineVersion == 5.1 || VersionInfo.EngineVersion == 5.2)
    {
        auto Pattern = Memcury::Scanner::FindPattern("48 89 5C 24 ? 48 89 74 24 ? 48 89 7C 24 ? 55 41 54 41 55 41 56 41 57 48 8B EC 48 83 EC ? 4C 8B E2 4C 8B F1 E8 ? ? ? ? 48 8B 0D").Get();

        if (!Pattern)
            Pattern = Memcury::Scanner::FindPattern("48 89 5C ? ? 55 56 57 41 54 41 55 41 56 41 57 48 8B EC 48 83 EC ? 4C 8B E2 48 8B F1").Get();

        NullFuncs.push_back(Pattern);
    }
    else if (VersionInfo.EngineVersion >= 5.3)
    {
        auto Pattern = Memcury::Scanner::FindPattern("48 89 5C 24 ? 55 56 57 41 54 41 55 41 56 41 57 48 8D AC 24 ? ? ? ? 48 81 EC ? ? ? ? 48 8B 05 ? ? ? ? 48 33 C4 48 89 85 ? ? ? ? 4C 8B FA 48 8B F1 E8 ? ? ? ? 48 8B 0D").Get();

        if (!Pattern)
            Pattern = Memcury::Scanner::FindPattern("48 89 5C 24 ? 55 56 57 41 54 41 55 41 56 41 57 48 8D AC 24 ? ? ? ? 48 81 EC ? ? ? ? 48 8B 05 ? ? ? ? 48 33 C4 48 89 85 ? ? ? ? 48 8B F2 4C 8B F1 E8 ? ? ? ? 48 8B 0D").Get();

        NullFuncs.push_back(Pattern);
    }
    else if (VersionInfo.EngineVersion == 4.27)
    {
        auto Pattern = Memcury::Scanner::FindPattern("48 89 5C 24 ? 48 89 74 24 ? 48 89 7C 24 ? 55 41 54 41 55 41 56 41 57 48 8B EC 48 83 EC 70 4C 8B FA 4C").Get();

        if (!Pattern)
            Pattern = Memcury::Scanner::FindPattern("48 89 5C 24 ? 48 89 74 24 ? 48 89 7C 24 ? 55 41 54 41 55 41 56 41 57 48 8B EC 48 83 EC ? 4C 8B FA 4C 8B F1 E8 ? ? ? ? 48 8B 0D").Get();

        NullFuncs.push_back(Pattern);
    }
    else
    {
        auto Ref = Memcury::Scanner::FindStringRef(L"Changing GameSessionId from '%s' to '%s'", true, 0, VersionInfo.FortniteVersion >= 19);
        NullFuncs.push_back(Ref.ScanFor(VersionInfo.EngineVersion >= 4.27 ? std::vector<uint8>{ 0x48, 0x89, 0x5C } : std::vector<uint8>{ 0x40, 0x55 }, false, 0, 1, 2000).Get());
    }

    if (VersionInfo.FortniteVersion == 1.10 || VersionInfo.FortniteVersion == 1.11 || (VersionInfo.FortniteVersion >= 2.2 && VersionInfo.FortniteVersion <= 2.4))
    {
        RetTrueFuncs.push_back(Memcury::Scanner::FindPattern("48 89 5C 24 ? 48 89 6C 24 ? 57 41 56 41 57 48 81 EC ? ? ? ? 48 8B 01 49 8B E9 45 0F B6 F8").Get());
    }
    else if (VersionInfo.EngineVersion >= 4.26)
    {
        if (std::floor(VersionInfo.FortniteVersion) == 17)
        {
            auto Pattern = Memcury::Scanner::FindPattern("48 8B C4 48 89 58 08 48 89 70 10 48 89 78 18 4C 89 60 20 55 41 56 41 57 48 8B EC 48 83 EC 60 4D 8B F9 41 8A F0 4C 8B F2 48 8B F9 45 32 E4").Get();

            if (Pattern)
                RetTrueFuncs.push_back(Pattern);
            else
                RetTrueFuncs.push_back(Memcury::Scanner::FindPattern("48 8B C4 48 89 58 08 48 89 70 10 48 89 78 18 4C 89 60 20 55 41 56 41 57 48 8B EC 48 83 EC 60 49 8B D9 45 8A").Get());
        }
        else
        {
            RetTrueFuncs.push_back(Memcury::Scanner::FindPattern("48 8B C4 48 89 58 08 48 89 70 10 48 89 78 18 4C 89 60 20 55 41 56 41 57 48 8B EC 48 83 EC 60 49 8B D9 45 8A").Get());
        }
    }

    RetTrueFuncs.push_back(FindKickPlayer());

    if (VersionInfo.FortniteVersion >= 16.00)
    {
        auto RequestExit = Memcury::Scanner::FindPattern("40 53 48 83 EC ? 80 3D ? ? ? ? ? 0F B6 D9 72 ? 48 8D 05 ? ? ? ? 89 5C 24 ? 41 B9 ? ? ? ? 48 89 44 24 ? 4C 8D 05 ? ? ? ? 33 D2 33 C9 E8 ? ? ? ? 48 8D 0D").Get();

        if (!RequestExit)
            RequestExit = Memcury::Scanner::FindPattern("88 4C 24 ? 53 48 83 EC ? 80 3D ? ? ? ? ? 8A D9").Get();
        if (!RequestExit)
            RequestExit = Memcury::Scanner::FindPattern("40 53 48 83 EC ? 41 B9 ? ? ? ? 0F B6 D9").Get();
        if (!RequestExit)
            RequestExit = Memcury::Scanner::FindPattern("40 53 48 83 EC ? 80 3D ? ? ? ? ? 0F B6 D9").Get();
        if (!RequestExit)
            RequestExit = Memcury::Scanner::FindPattern("48 89 5C 24 ? 48 89 74 24 ? 57 48 83 EC ? 33 DB 0F B6 F9").Get();

        if (RequestExit)
            NullFuncs.push_back(RequestExit);

        auto RequestExitWithStatus = Memcury::Scanner::FindPattern("48 89 5C 24 ? 57 48 83 EC 40 41 B9 ? ? ? ? 0F B6 F9 44 38 0D ? ? ? ? 0F B6 DA 72 24 89 5C 24 30 48 8D 05 ? ? ? ? 89 7C 24 28 4C 8D 05 ? ? ? ? 33 D2 48 89 44 24 ? 33 C9 E8 ? ? ? ?").Get();

        if (!RequestExitWithStatus)
            RequestExitWithStatus = Memcury::Scanner::FindPattern("4C 8B DC 49 89 5B 08 49 89 6B 10 49 89 73 18 49 89 7B 20 41 56 48 83 EC 30 80 3D ? ? ? ? ? 49 8B").Get();
        if (!RequestExitWithStatus)
            RequestExitWithStatus = Memcury::Scanner::FindPattern("48 8B C4 48 89 58 18 88 50 10 88 48 08 57 48 83 EC 30").Get();

        if (RequestExitWithStatus)
            NullFuncs.push_back(RequestExitWithStatus);
    }

    if (VersionInfo.EngineVersion >= 4.21)
    {
        if (VersionInfo.EngineVersion == 4.21 || VersionInfo.EngineVersion == 4.22)
        {
            RetTrueFuncs.push_back(Memcury::Scanner::FindPattern("4C 89 4C 24 20 55 56 57 41 56 48 8D 6C 24 D1").Get());
        }
        else
        {
            uint8_t* Ref = (uint8_t*)Memcury::Scanner::FindStringRef(L"CanActivateAbility %s failed, blueprint refused", true, 0, VersionInfo.EngineVersion >= 5.0).Get();

            if (!Ref)
                Ref = (uint8_t*)Memcury::Scanner::FindStringRef(L"CanActivateAbility %s failed, called with invalid Handle", true, 0, VersionInfo.EngineVersion >= 5.0).Get();

            if (Ref)
            {
                for (int i = 0; i < 0x2000; i++)
                {
                    uint8_t* P = Ref - i;

                    if (P[0] == 0x48 && P[1] == 0x89 && P[2] == 0x5C)
                    {
                        RetTrueFuncs.push_back((uint64_t)P);
                        break;
                    }

                    if (P[0] == 0x48 && P[1] == 0x8B && P[2] == 0xC4)
                    {
                        RetTrueFuncs.push_back((uint64_t)P);
                        break;
                    }
                }
            }
        }
    }

    uint8_t* Ref = (uint8_t*)Memcury::Scanner::FindStringRef(L"AFortPlayerControllerAthena::HasStreamingLevelsCompletedLoadingUnLoading(): %s still not visible", false, 0, VersionInfo.FortniteVersion >= 19).Get();

    if (Ref)
    {
        for (int i = 0; i < 1000; i++)
        {
            uint8_t* P = Ref - i;

            if (P[0] == 0x48 && P[1] == 0x89 && P[2] == 0x5C)
            {
                RetTrueFuncs.push_back((uint64_t)P);
                break;
            }

            if (P[0] == 0x48 && P[1] == 0x8B && P[2] == 0xC4)
            {
                RetTrueFuncs.push_back((uint64_t)P);
                break;
            }
        }
    }

    if (VersionInfo.FortniteVersion >= 23)
        NullFuncs.push_back(Memcury::Scanner::FindStringRef(L"STAT_FortCurieVoxelFirePropagationManager_IgniteGrassInBounds").ScanFor({ 0x48, 0x8B, 0xC4 }, false).Get());

    if (VersionInfo.EngineVersion < 5.0)
    {
        auto Scan = Memcury::Scanner::FindPattern("8B ? E8 ? ? ? ? 84 C0 75 ? 80 3D ? ? ? ? 03 0F 82 ? ? ? ? ? 8B ? 18 ? 8D 54");

        if (!Scan.IsValid())
            Scan = Memcury::Scanner::FindPattern("8B ? E8 ? ? ? ? 84 C0 0F 85 ? ? ? ? 80 3D ? ? ? ? 03 0F 82 ? ? ? ? ? 8B ? 18 ? 8D 54");

        if (!Scan.IsValid())
            Scan = Memcury::Scanner::FindPattern("8B ? E8 ? ? ? ? 84 C0 75 ? 80 3D ? ? ? ? 03 72 ? ? 8B ? 18 ? 8D 54");

        if (Scan.IsValid())
            RetTrueFuncs.push_back(Scan.RelativeOffset(3).Get());
    }
}
