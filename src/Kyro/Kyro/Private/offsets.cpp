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
