#include "pch.h"
#include "../Public/Offsets.h"
#include "../../../FortniteGame/Player/Player.h"
#include <cmath>

// Finds the game's functions on every build.
// Based on Erbium by plooshi (GPL-3.0): https://github.com/plooshi/Erbium

using Memcury::Scanner;

namespace
{
    // A few bytes worth stopping on
    struct FBytes
    {
        uint8_t Data[3];
        uint8_t Length;

        bool At(uint64_t Address) const
        {
            return std::equal(Data, Data + Length, reinterpret_cast<const uint8_t*>(Address));
        }
    };

    // Ways a function usually starts
    constexpr FBytes StoreRbx{ { 0x48, 0x89, 0x5C }, 3 };   // mov [rsp+?], rbx
    constexpr FBytes StoreRcx{ { 0x48, 0x89, 0x4C }, 3 };   // mov [rsp+?], rcx
    constexpr FBytes StoreR8{ { 0x4C, 0x89, 0x44 }, 3 };    // mov [rsp+?], r8
    constexpr FBytes RaxFromRsp{ { 0x48, 0x8B, 0xC4 }, 3 }; // mov rax, rsp
    constexpr FBytes R11FromRsp{ { 0x4C, 0x8B, 0xDC }, 3 }; // mov r11, rsp
    constexpr FBytes PushRbx{ { 0x40, 0x53 }, 2 };
    constexpr FBytes PushRbp{ { 0x40, 0x55 }, 2 };

    // Single instructions
    constexpr FBytes OpSubRsp8{ { 0x48, 0x83, 0xEC }, 3 };
    constexpr FBytes OpSubRsp32{ { 0x48, 0x81, 0xEC }, 3 };
    constexpr FBytes OpLeaR8{ { 0x4C, 0x8D, 0x05 }, 3 };
    constexpr FBytes OpJe{ { 0x0F, 0x84 }, 2 };
    constexpr FBytes OpJg{ { 0x7F }, 1 };
    constexpr FBytes OpJmp{ { 0xE9 }, 1 };
    constexpr FBytes OpRet{ { 0xC3 }, 1 };

    int Season()
    {
        return static_cast<int>(std::floor(VersionInfo.FortniteVersion));
    }

    // First signature that matches, in the order given
    uint64_t FirstMatch(std::initializer_list<const char*> Signatures, bool bWarn = true)
    {
        for (const char* Signature : Signatures)
            if (const uint64_t Address = Scanner::FindPattern(Signature, bWarn).Get())
                return Address;

        return 0;
    }

    // The code using a log message. Newer builds need it searched for inside functions
    Scanner LogString(const wchar_t* Text, bool bWarn = false)
    {
        return Scanner::FindStringRef(Text, bWarn, 0, VersionInfo.FortniteVersion >= 19);
    }

    // Walks back from From (From included) to the closest of Marks, looking at Reach bytes.
    // Skip passes over that many hits first. Returns 0 if nothing is there
    uint64_t StepBackTo(uint64_t From, int Reach, std::initializer_list<FBytes> Marks, int Skip = 0)
    {
        if (!From)
            return 0;

        for (uint64_t Address = From; Address > From - Reach; Address--)
        {
            for (const FBytes& Mark : Marks)
            {
                if (!Mark.At(Address))
                    continue;

                if (Skip-- > 0)
                    break;

                return Address;
            }
        }

        return 0;
    }

    // Same idea, going forwards
    uint64_t StepForwardTo(uint64_t From, int Reach, const FBytes& Mark)
    {
        if (!From)
            return 0;

        for (uint64_t Address = From; Address < From + Reach; Address++)
            if (Mark.At(Address))
                return Address;

        return 0;
    }

    // Finds the stack allocation above Address, then the start of the function that owns it
    uint64_t FunctionAround(uint64_t Address)
    {
        const uint64_t Frame = StepBackTo(Address, 2000, { OpSubRsp8, OpSubRsp32 });
        return StepBackTo(Frame, 2000, { RaxFromRsp, StoreRbx, R11FromRsp, PushRbp });
    }

    // Where the Which-th call after From goes
    uint64_t CallTarget(uint64_t From, int Reach, int Which)
    {
        if (!From)
            return 0;

        for (int Offset = 0; Offset < Reach; Offset++)
        {
            if (*reinterpret_cast<const uint8_t*>(From + Offset) != 0xE8)
                continue;

            if (--Which == 0)
                return Scanner(From + Offset).RelativeOffset(1).Get();

            Offset += 4; // step over the call's operand
        }

        return 0;
    }

    // Which vtable slot holds Function, or -1
    int SlotOf(void** Vft, uint64_t Function, int Count)
    {
        for (int Slot = 0; Slot < Count; Slot++)
            if (Vft[Slot] == reinterpret_cast<void*>(Function))
                return Slot;

        return -1;
    }

    // One way of writing a byte into a global
    struct FByteStore
    {
        uint8_t First, Second;
        uint8_t OperandAt; // where the rip-relative offset sits
        uint8_t Trailing;  // bytes left after it
    };

    constexpr FByteStore ByteStores[] = {
        { 0x88, 0x05, 2, 0 }, { 0xC6, 0x05, 2, 1 }, { 0x88, 0x1D, 2, 0 }, { 0x44, 0x88, 3, 0 }, { 0x40, 0x88, 3, 0 },
    };

    // Walks back from a string's user and returns the global written by the store after
    // skipping Skip of them. Only stores starting with the same byte as the first one count
    uint64_t FindStoredGlobal(const wchar_t* Text, int Skip)
    {
        const uint64_t User = Scanner::FindStringRef(Text).Get();
        if (!User)
            return 0;

        uint8_t Family = 0;

        for (uint64_t Address = User; Address > User - 0x100; Address--)
        {
            const uint8_t* Code = reinterpret_cast<const uint8_t*>(Address);

            for (const FByteStore& Store : ByteStores)
            {
                if (Code[0] != Store.First || Code[1] != Store.Second)
                    continue;

                if (Store.OperandAt == 3 && (Code[2] == 0x74 || Code[2] == 0x30))
                    continue;

                if (!Family)
                    Family = Store.First;

                if (Family != Store.First || Skip-- > 0)
                    continue;

                return Scanner(Address).RelativeOffset(Store.OperandAt, Store.Trailing).Get();
            }
        }

        return 0;
    }

    // Both bools are set next to this command line switch. Some builds lose its first letter
    uint64_t FindCommandletGlobal(int Skip)
    {
        const uint64_t Global = FindStoredGlobal(L"AllowCommandletRendering", Skip);
        return Global ? Global : FindStoredGlobal(L"llowCommandletRendering", Skip);
    }

    uint64_t KickPlayerFromStrings()
    {
        const int UseRef = VersionInfo.EngineVersion <= 4.21 ? 1 : 0;
        const uint64_t Refusal =
            Scanner::FindStringRef(L"Validation Failure: %s. kicking %s", false, UseRef, VersionInfo.FortniteVersion >= 19).Get();

        if (const uint64_t Start = StepBackTo(Refusal, 2000, { PushRbx, PushRbp }))
            return Start;

        const uint64_t Failure = Scanner::FindStringRef(L"Failed to kick player").Get();
        const uint64_t Start = VersionInfo.FortniteVersion >= 17 ? StepBackTo(Failure, 3000, { StoreRbx, RaxFromRsp })
                                                                 : StepBackTo(Failure, 3000, { StoreRbx });
        if (Start)
            return Start;

        return FirstMatch({ "40 53 41 56 48 81 EC ? ? ? ? 48 8B 01 48 8B DA 4C 8B F1 FF 90" });
    }

    uint64_t FindKickPlayer()
    {
        const double Engine = VersionInfo.EngineVersion;
        const double Version = VersionInfo.FortniteVersion;

        if (Engine == 4.16)
        {
            if (const uint64_t Address = FirstMatch({ "40 53 56 48 81 EC ? ? ? ? 48 8B DA 48 8B F1 E8 ? ? ? ? 48 8B 06 48 8B CE" }))
                return Address;

            return KickPlayerFromStrings();
        }

        if (Season() == 18)
            return FirstMatch({ "48 8B C4 48 89 58 08 48 89 70 10 48 89 78 18 4C 89 60 20 55 41 56 41 57 48 8B EC 48 83 EC 60 48 83 65 ? ? 4C 8B F2 83 65 E8 00 4C 8B E1 83 65 EC" });

        if (Season() == 19)
            return FirstMatch({
                "48 89 5C 24 ? 55 56 57 41 54 41 55 41 56 41 57 48 8D 6C 24 ? 48 81 EC ? ? ? ? 45 33 E4 48 8B FA 41 8B DC",
                "48 89 5C 24 ? 55 56 57 48 8B EC 48 83 EC 60 48 8B FA 48 8B F1 E8",
            });

        if (Engine >= 5.4)
            return FirstMatch({
                "48 89 5C 24 ? 55 56 57 41 54 41 55 41 56 41 57 48 8D 6C 24 ? 48 81 EC ? ? ? ? 48 8B 05 ? ? ? ? 48 33 C4 48 89 45 ? 45 33 ED 48 8B FA 41 8B DD",
                "48 89 5C 24 ? 55 56 57 41 54 41 55 41 56 41 57 48 8D 6C 24 ? 48 81 EC ? ? ? ? 48 8B 05 ? ? ? ? 48 33 C4 48 89 45 ? 33 DB 48 8B FA 89 5C 24",
                "48 89 5C 24 ? 55 56 57 41 54 41 55 41 56 41 57 48 8D AC 24 ? ? ? ? 48 81 EC ? ? ? ? 48 8B 05 ? ? ? ? 48 33 C4 48 89 85 ? ? ? ? 33 FF 48 8B F2 89 7C 24",
                "48 89 5C 24 ? 55 56 57 41 54 41 55 41 56 41 57 48 8D AC 24 ? ? ? ? 48 81 EC ? ? ? ? 48 8B 05 ? ? ? ? 48 33 C4 48 89 85 ? ? ? ? 45 33 E4 48 8B F2 41 8B FC",
                "48 89 5C 24 ? 55 56 57 41 54 41 55 41 56 41 57 48 8D 6C 24 ? 48 81 EC ? ? ? ? 48 8B 05 ? ? ? ? 48 33 C4 48 89 45 ? 45 33 E4 48 8B FA 41 8B DC",
                "48 89 5C 24 ? 55 56 57 41 54 41 55 41 56 41 57 48 8D AC 24 ? ? ? ? 48 81 EC ? ? ? ? 48 8B 05 ? ? ? ? 48 33 C4 48 89 85 ? ? ? ? 45 33 F6 48 89 4C 24 ? 45 8B FE",
                "48 89 5C 24 ? 55 56 57 41 54 41 55 41 56 41 57 48 8D AC 24 ? ? ? ? 48 81 EC ? ? ? ? 48 8B 05 ? ? ? ? 48 33 C4 48 89 85 ? ? ? ? 45 33 ED 48 89 55 ? 41 8B FD",
            });

        if (Engine >= 5.0)
            return FirstMatch({
                "48 89 5C ?? ?? 55 56 57 41 54 41 55 41 56 41 57 48 8D 6C ?? ?? 48 81 EC ?? ?? ?? ?? 48 8B 05 ?? ?? ?? ?? 48 33 C4 48 89 45 ?? 45 33 E4 48 8B FA 41 8B DC",
                "48 89 5C ?? ?? 55 56 57 41 54 41 55 41 56 41 57 48 8D 6C ?? ?? 48 81 EC ?? ?? ?? ?? 48 8B 05 ?? ?? ?? ?? 48 33 C4 48 89 45 ?? 45 33 FF 48 8B FA 41 8B DF",
                "48 89 5C ?? ?? 55 56 57 41 54 41 55 41 56 41 57 48 8D 6C ?? ?? 48 81 EC ?? ?? ?? ?? 48 8B 05 ?? ?? ?? ?? 48 33 C4 48 89 45 ?? 45 33 ED 48 8B FA 41 8B DD",
                "48 89 5C 24 ? 55 56 57 41 54 41 55 41 56 41 57 48 8D 6C 24 ? 48 81 EC ? ? ? ? 45 33 ED 48 8B FA 41 8B DD",
                "48 89 5C 24 ? 55 56 57 41 54 41 55 41 56 41 57 48 8D 6C 24 ? 48 81 EC ? ? ? ? 48 8B 05 ? ? ? ? 48 33 C4 48 89 45 ? 33 DB 48 8B FA",
            });

        if (Version >= 7.00 && Version <= 15.50)
            return FirstMatch({ "48 89 5C 24 08 48 89 74 24 10 57 48 83 EC ? 49 8B F0 48 8B DA 48 85 D2" });

        return KickPlayerFromStrings();
    }

    // Some functions below only need to do nothing on a server. These are tied to the build
    void AddBuildNulls()
    {
        const double Engine = VersionInfo.EngineVersion;
        const double Version = VersionInfo.FortniteVersion;
        constexpr const wchar_t* WidgetInit = L"Widget Class %s - Running Initialize On Archetype, %s.";

        if (Engine == 4.16)
        {
            NullFuncs.push_back(FirstMatch({ "48 89 54 24 ? 48 89 4C 24 ? 55 53 57 48 8D 6C 24 ? 48 81 EC ? ? ? ? 8B 41 08 C1 E8 05" }));
        }
        else if (Engine == 4.20)
        {
            NullFuncs.push_back(Scanner::FindStringRef(WidgetInit).ScanFor({ 0x48, 0x89, 0x54 }, false).Get());

            if (Version > 3.2)
                NullFuncs.push_back(FirstMatch({ "48 8B C4 57 48 81 EC ? ? ? ? 4C 8B 82 ? ? ? ? 48 8B F9 0F 29 70 E8 0F 29 78 D8" }));
        }
        else if (Engine == 4.21)
        {
            NullFuncs.push_back(FirstMatch({ "48 8B C4 48 89 58 08 48 89 70 10 57 48 81 EC ? ? ? ? 48 8B BA ? ? ? ? 48 8B DA 0F 29" }));

            auto Widget = Scanner::FindStringRef(WidgetInit);
            const std::vector<uint8_t> Start = Version < 6.3 ? std::vector<uint8_t>{ 0x40, 0x55 } : std::vector<uint8_t>{ 0x48, 0x89, 0x5C };
            NullFuncs.push_back(Widget.ScanFor(Start, false).Get());

            NullFuncs.push_back(FirstMatch({ "48 89 5C 24 ? 48 89 74 24 ? 48 89 7C 24 ? 41 56 48 83 EC 30 41 0F B6 F0 48 8D 15 ? ? ? ? 48 8B F9 41 B8" }));
        }
        else if (Engine >= 4.22 && Version <= 12.00)
        {
            if (Engine == 4.24)
                NullFuncs.push_back(FirstMatch({ "40 53 57 48 83 EC ? 48 8B 01 48 8B F9 FF 90 ? ? ? ? 48 8B C8" }));

            NullFuncs.push_back(FirstMatch({ "48 89 5C 24 ? 57 48 83 EC 30 48 8B 41 28 48 8B DA 48 8B F9 48 85 C0 74 34 48 8B 4B 08 48 8D" }));
        }
        else if (Engine == 4.25)
        {
            if (Version == 12.61)
                NullFuncs.push_back(FirstMatch({ "48 89 5C 24 ? 55 57 41 54 41 56 41 57 48 8D 6C 24 ? 48 81 EC ? ? ? ? 48 8B 05 ? ? ? ? 48 33 C4 48 89 45 20 4C 8B A5" }));
        }
        else if (Version == 14.60)
        {
            NullFuncs.push_back(FirstMatch({ "40 55 57 41 57 48 8D 6C 24 ? 48 81 EC ? ? ? ? 80 3D ? ? ? ? ? 0F B6 FA 44 8B F9 74 3B 80 3D ? ? ? ? ? 0F" }));
        }
        else if (Season() == 17)
        {
            NullFuncs.push_back(FirstMatch({ "48 8B C4 48 89 70 08 48 89 78 10 55 41 54 41 55 41 56 41 57 48 8D 68 A1 48 81 EC ? ? ? ? 45 33 ED" }));
        }
        else if (Season() == 19)
        {
            NullFuncs.push_back(FirstMatch({
                "48 89 5C 24 ? 48 89 74 24 ? 48 89 7C 24 ? 55 41 55 41 56 48 8B EC 48 83 EC 50 83 65 28 00 40 B6 05 40 38 35 ? ? ? ? 4C",
                "48 89 5C 24 ? 48 89 74 24 ? 55 57 41 56 48 8B EC 48 83 EC ? 83 65 ? ? 40 B6",
            }));
        }
        else if (Version >= 20.00 && Engine == 5.0)
        {
            for (const char* Signature : {
                     "48 8B C4 48 89 58 08 4C 89 40 18 48 89 50 10 55 56 57 41 54 41 55 41 56 41 57 48 8D 68 98 48 81 EC ? ? ? ? 49 8B 48 20 45 33",
                     "48 89 5C 24 ? 57 48 83 EC 20 48 8B 41 20 48 8B FA 48 8B D9 BA ? ? ? ? 83 78 08 03 0F 8D",
                     "4C 89 44 24 ? 53 55 56 57 41 54 41 55 41 56 41 57 48 83 EC 68 48 8D 05 ? ? ? ? 0F",
                     "48 89 5C 24 ? 48 89 6C 24 ? 48 89 74 24 ? 57 48 83 EC 30 48 8B F9 48 8B CA E8",
                     "48 89 5C 24 ? 48 89 6C 24 ? 48 89 74 24 ? 57 41 ? 41 ? 48 83 EC 60 45 33 F6 4C 8D ? ? ? ? ? 48 8B DA",
                 })
                NullFuncs.push_back(FirstMatch({ Signature }));
        }
        else if (Version >= 17.00 && Engine == 5.2)
        {
            NullFuncs.push_back(FirstMatch({ "48 8B C4 48 89 58 ? 55 56 57 41 54 41 55 41 56 41 57 48 81 EC ? ? ? ? 0F 29 70 ? 48 8D 6C 24 ? 48 83 E5 ? 48 8B 05 ? ? ? ? 48 33 C4 48 89 85 ? ? ? ? 4C 8B F2" }));
        }
        else if (Version >= 17.00 && Engine == 5.3)
        {
            NullFuncs.push_back(FirstMatch({ "48 8B C4 48 89 58 ? 48 89 70 ? 55 57 41 54 41 56 41 57 48 81 EC" }));
        }
        else if (Version >= 17.00 && Engine >= 5.4)
        {
            NullFuncs.push_back(FirstMatch({ "48 8B C4 48 89 58 ? 48 89 70 ? 55 57 41 54 41 56 41 57 48 8D A8 ? ? ? ? 48 81 EC ? ? ? ? 0F 29 70 ? 48 8B 05 ? ? ? ? 48 33 C4 48 89 85 ? ? ? ? 45 33 FF" }));
        }
    }

    uint64_t FindChangeGameSessionId()
    {
        const double Engine = VersionInfo.EngineVersion;

        if (VersionInfo.FortniteVersion == 2.5)
            return FirstMatch({ "40 55 56 41 56 48 8B EC 48 81 EC ? ? ? ? 48 8B 01 4C 8B F2" });

        if (Engine == 5.0)
            return FirstMatch({
                "48 89 5C 24 ? 55 56 57 41 54 41 55 41 56 41 57 48 8B EC 48 83 EC 50 4C 8B FA 48 8B F1 E8",
                "48 89 5C 24 ? 48 89 74 24 ? 55 57 41 54 41 55 41 56 48 8B EC 48 83 EC ? 4C 8B F2",
            });

        if (Engine == 5.1 || Engine == 5.2)
            return FirstMatch({
                "48 89 5C 24 ? 48 89 74 24 ? 48 89 7C 24 ? 55 41 54 41 55 41 56 41 57 48 8B EC 48 83 EC ? 4C 8B E2 4C 8B F1 E8 ? ? ? ? 48 8B 0D",
                "48 89 5C ? ? 55 56 57 41 54 41 55 41 56 41 57 48 8B EC 48 83 EC ? 4C 8B E2 48 8B F1",
            });

        if (Engine >= 5.3)
            return FirstMatch({
                "48 89 5C 24 ? 55 56 57 41 54 41 55 41 56 41 57 48 8D AC 24 ? ? ? ? 48 81 EC ? ? ? ? 48 8B 05 ? ? ? ? 48 33 C4 48 89 85 ? ? ? ? 4C 8B FA 48 8B F1 E8 ? ? ? ? 48 8B 0D",
                "48 89 5C 24 ? 55 56 57 41 54 41 55 41 56 41 57 48 8D AC 24 ? ? ? ? 48 81 EC ? ? ? ? 48 8B 05 ? ? ? ? 48 33 C4 48 89 85 ? ? ? ? 48 8B F2 4C 8B F1 E8 ? ? ? ? 48 8B 0D",
            });

        if (Engine == 4.27)
            return FirstMatch({
                "48 89 5C 24 ? 48 89 74 24 ? 48 89 7C 24 ? 55 41 54 41 55 41 56 41 57 48 8B EC 48 83 EC 70 4C 8B FA 4C",
                "48 89 5C 24 ? 48 89 74 24 ? 48 89 7C 24 ? 55 41 54 41 55 41 56 41 57 48 8B EC 48 83 EC ? 4C 8B FA 4C 8B F1 E8 ? ? ? ? 48 8B 0D",
            });

        const std::vector<uint8_t> Start = Engine >= 4.27 ? std::vector<uint8_t>{ 0x48, 0x89, 0x5C } : std::vector<uint8_t>{ 0x40, 0x55 };
        return LogString(L"Changing GameSessionId from '%s' to '%s'", true).ScanFor(Start, false, 0, 1, 2000).Get();
    }

    // The two ways the game can ask to quit
    void AddExitNulls()
    {
        const uint64_t Exit = FirstMatch({
            "40 53 48 83 EC ? 80 3D ? ? ? ? ? 0F B6 D9 72 ? 48 8D 05 ? ? ? ? 89 5C 24 ? 41 B9 ? ? ? ? 48 89 44 24 ? 4C 8D 05 ? ? ? ? 33 D2 33 C9 E8 ? ? ? ? 48 8D 0D",
            "88 4C 24 ? 53 48 83 EC ? 80 3D ? ? ? ? ? 8A D9",
            "40 53 48 83 EC ? 41 B9 ? ? ? ? 0F B6 D9",
            "40 53 48 83 EC ? 80 3D ? ? ? ? ? 0F B6 D9",
            "48 89 5C 24 ? 48 89 74 24 ? 57 48 83 EC ? 33 DB 0F B6 F9",
        });

        if (Exit)
            NullFuncs.push_back(Exit);

        const uint64_t ExitWithStatus = FirstMatch({
            "48 89 5C 24 ? 57 48 83 EC 40 41 B9 ? ? ? ? 0F B6 F9 44 38 0D ? ? ? ? 0F B6 DA 72 24 89 5C 24 30 48 8D 05 ? ? ? ? 89 7C 24 28 4C 8D 05 ? ? ? ? 33 D2 48 89 44 24 ? 33 C9 E8 ? ? ? ?",
            "4C 8B DC 49 89 5B 08 49 89 6B 10 49 89 73 18 49 89 7B 20 41 56 48 83 EC 30 80 3D ? ? ? ? ? 49 8B",
            "48 8B C4 48 89 58 18 88 50 10 88 48 08 57 48 83 EC 30",
        });

        if (ExitWithStatus)
            NullFuncs.push_back(ExitWithStatus);
    }

    uint64_t FindCanActivateAbility()
    {
        const bool bInFunction = VersionInfo.EngineVersion >= 5.0;

        uint64_t User = Scanner::FindStringRef(L"CanActivateAbility %s failed, blueprint refused", true, 0, bInFunction).Get();
        if (!User)
            User = Scanner::FindStringRef(L"CanActivateAbility %s failed, called with invalid Handle", true, 0, bInFunction).Get();

        return StepBackTo(User, 0x2000, { StoreRbx, RaxFromRsp });
    }

    void AddRetTrues()
    {
        const double Engine = VersionInfo.EngineVersion;
        const double Version = VersionInfo.FortniteVersion;
        constexpr const char* SharedCheck =
            "48 8B C4 48 89 58 08 48 89 70 10 48 89 78 18 4C 89 60 20 55 41 56 41 57 48 8B EC 48 83 EC 60 49 8B D9 45 8A";

        if (Version == 1.10 || Version == 1.11 || (Version >= 2.2 && Version <= 2.4))
        {
            RetTrueFuncs.push_back(FirstMatch({ "48 89 5C 24 ? 48 89 6C 24 ? 57 41 56 41 57 48 81 EC ? ? ? ? 48 8B 01 49 8B E9 45 0F B6 F8" }));
        }
        else if (Engine >= 4.26)
        {
            if (Season() == 17)
                RetTrueFuncs.push_back(FirstMatch({
                    "48 8B C4 48 89 58 08 48 89 70 10 48 89 78 18 4C 89 60 20 55 41 56 41 57 48 8B EC 48 83 EC 60 4D 8B F9 41 8A F0 4C 8B F2 48 8B F9 45 32 E4",
                    SharedCheck,
                }));
            else
                RetTrueFuncs.push_back(FirstMatch({ SharedCheck }));
        }

        RetTrueFuncs.push_back(FindKickPlayer());

        if (Engine == 4.21 || Engine == 4.22)
        {
            RetTrueFuncs.push_back(FirstMatch({ "4C 89 4C 24 20 55 56 57 41 56 48 8D 6C 24 D1" }));
        }
        else if (Engine >= 4.21)
        {
            if (const uint64_t Activate = FindCanActivateAbility())
                RetTrueFuncs.push_back(Activate);
        }

        const uint64_t StreamingUser =
            LogString(L"AFortPlayerControllerAthena::HasStreamingLevelsCompletedLoadingUnLoading(): %s still not visible").Get();
        if (const uint64_t Streaming = StepBackTo(StreamingUser, 1000, { StoreRbx, RaxFromRsp }))
            RetTrueFuncs.push_back(Streaming);

        if (Engine < 5.0)
        {
            // A startup check older builds fail without a real client. The match is its call site
            const uint64_t CallSite = FirstMatch({
                "8B ? E8 ? ? ? ? 84 C0 75 ? 80 3D ? ? ? ? 03 0F 82 ? ? ? ? ? 8B ? 18 ? 8D 54",
                "8B ? E8 ? ? ? ? 84 C0 0F 85 ? ? ? ? 80 3D ? ? ? ? 03 0F 82 ? ? ? ? ? 8B ? 18 ? 8D 54",
                "8B ? E8 ? ? ? ? 84 C0 75 ? 80 3D ? ? ? ? 03 72 ? ? 8B ? 18 ? 8D 54",
            });

            if (CallSite)
                RetTrueFuncs.push_back(Scanner(CallSite).RelativeOffset(3).Get());
        }
    }

    // FortReplicationGraph's vtable slot for ServerReplicateActors, 0 if the build has no graph
    uint32_t ReplicationGraphSlot()
    {
        const double Version = VersionInfo.FortniteVersion;

        if (Version < 3.4 || Version >= 20)
            return 0;
        if (Version >= 19)
            return Version >= 19.2 ? 0x65 : 0x66;
        if (Version >= 14)
            return Version <= 15.2 ? 0x5E : 0x5F;
        if (Version >= 12)
            return 0x5D;
        if (Version >= 11)
        {
            if (Version <= 11.10)
                return 0x57;
            return Version == 11.30 || Version == 11.31 ? 0x59 : 0x5A;
        }
        if (Version >= 7)
            return Version >= 7.40 && Version <= 8.40 && Version != 8.30 ? 0x57 : 0x56;
        if (Version >= 6)
            return 0x56;

        return Version >= 5 ? 0x54 : 0x53;
    }

    // NetDriver's vtable slot for SetWorld, for builds after 13.20 and before 25
    uint32_t SetWorldSlot()
    {
        const double Version = VersionInfo.FortniteVersion;

        if (Version >= 24)
            return 0x7D;
        if (Version >= 22)
            return 0x7B;
        if (Version >= 21)
            return 0x7C;
        if (Version >= 20)
            return 0x7B;
        if (Version >= 19)
            return 0x7A;
        if (Version >= 18)
            return 0x73;
        if (Version >= 15.3)
            return 0x72;
        if (Version >= 14)
            return Version <= 15.2 ? 0x71 : 0;

        return 0x70;
    }
}

uint64_t FindGIsClient()
{
    static const uint64_t Address = FindCommandletGlobal(2);
    return Address;
}

uint64_t FindGIsServer()
{
    static const uint64_t Address = FindCommandletGlobal(1);
    return Address;
}

uint64_t FindGetNetMode()
{
    static const uint64_t Address = []() -> uint64_t
    {
        if (Season() == 18)
            return FirstMatch({ "48 83 EC 28 48 83 79 ? ? 75 20 48 8B 91 ? ? ? ? 48 85 D2 74 1E 48 8B 02 48 8B CA FF 90" });

        const uint64_t User = Scanner::FindStringRef(L"PREPHYSBONES").Get();
        const uint64_t Caller = StepBackTo(User, 1000, { PushRbp });
        if (!Caller)
            return 0;

        // The first plain call in that function goes to GetNetMode
        for (uint64_t At = Caller; At < Caller + 400; At++)
        {
            const uint8_t* Code = reinterpret_cast<const uint8_t*>(At);
            if (Code[0] != 0xE8)
                continue;

            const uint8_t Before = Code[-1];
            if (Before != 0x8B && Before != 0xE7 && Before != 0x24)
                return Scanner(At).RelativeOffset(1).Get();
        }

        return 0;
    }();
    return Address;
}

uint64_t FindInitListen()
{
    static const uint64_t Address = []() -> uint64_t
    {
        const double Engine = VersionInfo.EngineVersion;

        if (Engine >= 5.0)
        {
            const uint64_t FromCaller =
                Scanner::FindPattern("4D 8B C8 4C 8B C2 33 D2 FF 90 ? ? ? ? 84 C0 75 ? 80 3D").ScanFor({ 0x4C, 0x8B, 0xDC }, false).Get();
            if (FromCaller)
                return FromCaller;

            return FirstMatch({
                "4C 8B DC 49 89 5B ? 49 89 73 ? 57 48 83 EC ? 48 8B BC 24",
                "4C 8B DC 49 89 5B 08 49 89 73 10 57 48 83 EC 40 48 8B 7C 24 ? 49 8B F0 48 8B 01 48 8B D9 49 89 7B E0 45",
            });
        }

        if (Engine >= 4.27)
            return FirstMatch({ "4C 8B DC 49 89 5B 08 49 89 73 10 57 48 83 EC 50 48 8B BC 24 ? ? ? ? 49 8B F0 48 8B 01 48 8B" });

        if (VersionInfo.FortniteVersion == 1.91)
            return ImageBase + 0x3A5D200;

        // The second store above the log line starts the function
        const uint64_t User = Scanner::FindStringRef(L"%s IpNetDriver listening on port %i").Get();
        return StepBackTo(User, 2000, { StoreRbx }, 1);
    }();
    return Address;
}

uint64_t FindGetWorldContext()
{
    static const uint64_t Address = FirstMatch({
        "48 8B 81 ? ? ? ? 48 63 89 ? ? ? ? 4C 8D 04 C8 49 3B C0 74 ? 48 8B 08 48 39 91 80 02 00 00 75 ? 48 8B C1 C3",
        "48 8B 81 ? ? ? ? 48 63 89 ? ? ? ? 4C 8D 04 C8 49 3B C0 74 ? 48 8B 08 48 39 91 B8 02 00 00 75 ? 48 8B C1 C3",
        "48 8B 81 ? ? ? ? 48 63 89 ? ? ? ? 4C 8D 04 C8 49 3B C0 74 ? 48 8B 08 48 39 91 70 02 00 00 75 ? 48 8B C1 C3",
        "48 8B 81 ? ? ? ? 48 63 89 ? ? ? ? 4C 8D 04 C8 49 3B C0 74 ? 48 8B 08 48 39 91 ? ? ? ? 75 ? 48 8B C1 C3",
        "48 8B 81 ? ? ? ? 48 63 89 ? ? ? ? 4C 8D 04 C8 49 3B C0 74 ? 48 8B 08 48 39 91 B8 02 00 00 74 ? 48 83 C0 08 EB ??",
        "48 8B 81 ? ? ? ? 48 63 89 ? ? ? ? 4C 8D 04 C8 49 3B C0 74 ? 48 8B 08 48 39 91 ? ? ? ? 74 ? 48 83 C0 08 EB ??",
        "40 53 48 83 EC ?? F6 41 08 10 48 8B D9 75 ?? 48 8B 41 20",
    });
    return Address;
}

uint64_t FindCreateNetDriver()
{
    static const uint64_t Address = []() -> uint64_t
    {
        const uint64_t Inside = FirstMatch({
            "49 8B D8 48 8B F9 E8 ?? ?? ?? ?? 48 8B D0 4C 8B C3 48 8B CF 48 8B 5C 24 ?? 48 83 C4 ?? 5F E9 ?? ?? ?? ??",
            "E8 ?? ?? ?? ?? 4C 8B 44 24 ?? 48 8B D0 48 8B CB E8 ?? ?? ?? ?? 48 83 C4 ?? 5B C3",
            "33 D2 E8 ?? ?? ?? ?? 48 8B D0 4C 8B C3 48 8B CF E8 ?? ?? ?? ?? 48 8B 5C 24 ?? 48 83 C4 ?? 5F C3",
        });

        const uint64_t Start = StepBackTo(Inside, 0x200, { StoreRbx, StoreR8 });
        return Start ? Start : Inside;
    }();
    return Address;
}

uint64_t FindCreateNetDriverWorldContext()
{
    static const uint64_t Address = []() -> uint64_t
    {
        const double Version = VersionInfo.FortniteVersion;

        if (Season() == 19)
            return Scanner::FindPattern("41 56 48 83 EC ? 48 63 81 ? ? ? ? 48 8D ? ? ? ? ? 48 8B B9 ? ? ? ? 4C 8B F2")
                .ScanFor({ 0xC3 }, false)
                .ScanFor({ 0x48 })
                .Get();

        if (Version >= 20)
        {
            const uint64_t Neighbour = FirstMatch({
                "41 56 41 57 48 83 EC ? 48 63 81 ? ? ? ? 48 8D ? ? ? ? ? 48 8B B9",
                "41 56 41 57 48 8B EC 48 83 EC ? 48 63 81 ? ? ? ? 48 8D ? ? ? ? ? 48 8B B1",
                "41 56 41 57 48 8B EC 48 83 EC ? 48 63 81 ? ? ? ? 48 8D ? ? ? ? ? 4C 8B B1",
                "41 56 41 57 48 8D AC 24 ? ? ? ? 48 81 EC ? ? ? ? 48 8B 05 ? ? ? ? 48 33 C4 48 89 85 ? ? ? ? 48 63 81 ? ? ? ? 4C 8D 3D",
                "41 56 41 57 48 83 EC ? 4C 8B EA 4C 8B E1 48 81 C1",
                "41 56 41 57 48 83 EC ? 48 63 81 ? ? ? ? 4C 8D 35",
            });
            if (!Neighbour)
                return 0;

            // The wanted function starts after wherever the one above the match ends
            const uint64_t End = Version >= 25 ? StepBackTo(Neighbour, 2048, { OpRet, OpJmp }) : StepBackTo(Neighbour, 2048, { OpRet });
            return Scanner(End ? End : Neighbour).ScanFor({ 0x48 }).Get();
        }

        const uint64_t CallSite = FirstMatch({
            "C7 44 24 ? 00 20 00 00 33 D2 48 8B C8 E8 ? ? ? ? 48 ?? 4C",
            "C7 44 24 ? 00 20 00 00 48 8B C8 E8 ? ? ? ? 48 ?? 4C",
        });
        if (!CallSite)
            return 0;

        return Scanner(CallSite).ScanFor({ 0x48, 0x83, 0xEC }, false).ScanFor({ 0xC3 }, false).ScanFor({ 0x48 }).Get();
    }();
    return Address;
}

uint64_t FindSetWorld()
{
    static const uint64_t Address = []() -> uint64_t
    {
        const double Version = VersionInfo.FortniteVersion;

        if (Version <= 13.20)
            return Scanner::FindStringRef(L"AOnlineBeaconHost::InitHost failed")
                .ScanFor({ 0x48, 0x8B, 0xD0, 0xE8 }, false)
                .RelativeOffset(4)
                .Get();

        if (Version >= 25)
            return FirstMatch({
                "48 8B C4 48 89 58 ? 48 89 70 ? 48 89 78 ? 4C 89 70 ? 41 57 48 83 EC ? 48 8B FA 4C 8D B1 ? ? ? ? 48 8B 91",
                "48 89 5C 24 ? 48 89 6C 24 ? 48 89 74 24 ? 57 41 56 41 57 48 83 EC ? 4C 8D B9 ? ? ? ? 48 8B FA",
            });

        if (Version >= 19)
            if (const uint64_t Match = FirstMatch({ "48 89 5C 24 ? 57 48 83 EC ? 48 8B FA 48 8B D9 48 8B 91 ? ? ? ? 48 85 D2 75" }))
                return Match;

        return reinterpret_cast<uint64_t>(DefaultObjImpl("NetDriver")->Vft[SetWorldSlot()]);
    }();
    return Address;
}

uint64_t FindTickFlush()
{
    static const uint64_t Address = []() -> uint64_t
    {
        const double Engine = VersionInfo.EngineVersion;
        constexpr const char* Ue419 =
            "4C 8B DC 55 49 8D AB ? ? ? ? 48 81 EC ? ? ? ? 45 0F 29 43 ? 45 0F 29 4B ? 48 8B 05 ? ? ? ? 48";

        if (Engine == 4.19)
            return FirstMatch({ Ue419 });

        if (Engine >= 4.27 && Engine < 5.0)
            return FirstMatch({
                "48 8B C4 48 89 58 18 55 56 57 41 54 41 55 41 56 41 57 48 8D A8 ? ? ? ? 48 81 EC ? ? ? ? 0F 29 70 B8 0F 29 78 A8 48 8B 05 ? ? ? ? 48 33 C4 48 89 85 ? ? ? ? 8A",
                "48 8B C4 48 89 58 18 55 56 57 41 54 41 55 41 56 41 57 48 8D A8 ? ? ? ? 48 81 EC ? ? ? ? 0F 29 70 B8 0F 29 78 A8 48 8B 05 ? ? ? ? 48 33 C4 48 89 85 ? ? ? ? 44 0F",
                "48 8B C4 48 89 58 18 55 56 57 41 54 41 55 41 56 41 57 48 8D A8 ? ? ? ? 48 81 EC ? ? ? ? 0F 29 70 B8 0F 29 78 A8 48 8B 05 ? ? ? ? 48 33 C4 48 89 85 ? ? ? ? 48 8B F9 48 89 4D 38 48 8D 4D 40",
            });

        if (Engine == 4.16)
            if (const uint64_t Match = FirstMatch({ "4C 8B DC 55 53 56 57 49 8D AB ? ? ? ? 48 81 EC ? ? ? ? 41 0F 29 7B" }))
                return Match;

        if (const uint64_t User = Scanner::FindStringRef(L"STAT_NetTickFlush", false).Get())
            return StepBackTo(User, 1000, { RaxFromRsp, R11FromRsp, StoreRbx, PushRbp });

        return Engine == 4.20 ? FirstMatch({ Ue419 }) : 0;
    }();
    return Address;
}

uint64_t FindSendRequestNow()
{
    static const uint64_t Address = []() -> uint64_t
    {
        uint64_t User = LogString(L"MCP-Profile: Dispatching request to %s", true).Get();
        if (!User)
            User = LogString(L"MCP-Profile: Dispatching request to %s - ContextCredentials: %s", true).Get();

        return StepBackTo(User, 1000, { StoreRbx, RaxFromRsp });
    }();
    return Address;
}

uint64_t FindGetMaxTickRate()
{
    static const uint64_t Address = []() -> uint64_t
    {
        const double Engine = VersionInfo.EngineVersion;

        if (Engine >= 5.0)
            return FirstMatch({
                "48 8B C4 48 89 58 ? 48 89 68 ? 48 89 70 ? 57 41 55 41 56 48 83 EC ? 0F 29 70 ? 48 8B D9 0F 29",
                "40 53 48 83 EC 50 0F 29 74 24 ? 48 8B D9 0F 29 7C 24 ? 0F 28 F9 44 0F 29",
                "48 8B C4 48 89 58 ? 48 89 68 ? 48 89 70 ? 57 41 54 41 56 48 83 EC ? 0F 29 70 ? 48 8B D9",
            });

        if (Engine >= 4.27)
            return FirstMatch({ "40 53 48 83 EC 60 0F 29 74 24 ? 48 8B D9 0F 29 7C 24 ? 0F 28" });

        const uint64_t User = Scanner::FindStringRef(L"Hitching by request!").Get();
        return StepBackTo(User, 400, { PushRbx, StoreRbx });
    }();
    return Address;
}

uint64_t FindPickTeam()
{
    static const uint64_t Address = []() -> uint64_t
    {
        const double Version = VersionInfo.FortniteVersion;

        if (VersionInfo.EngineVersion == 4.26)
        {
            const uint64_t Match = FirstMatch({ "88 54 24 10 53 56 41 54 41 55 41 56 48 83 EC 60 4C 8B A1",
                                                "88 54 24 10 53 55 56 41 55 41 ? 48 83 EC 70 48" },
                                              false);
            if (Match)
                return Match;
        }
        else if (Version == 7.20 || Version == 7.30)
        {
            return FirstMatch({ "89 54 24 10 53 56 41 54 41 55 41 56 48 81 EC" });
        }

        auto User = LogString(L"PickTeam for [%s] used beacon value [%d]", true);
        if (!User.Get())
            User = LogString(L"PickTeam for [%s] used beacon value [%s]", true);

        const std::vector<uint8_t> Start = Version <= 4.1  ? std::vector<uint8_t>{ 0x48, 0x89, 0x6C }
                                           : Version >= 16 ? std::vector<uint8_t>{ 0x48, 0x89, 0x5C }
                                                           : std::vector<uint8_t>{ 0x40, 0x55 };
        return User.ScanFor(Start, false).Get();
    }();
    return Address;
}

uint64_t FindStartAircraftPhase()
{
    static const uint64_t Address = []() -> uint64_t
    {
        if (VersionInfo.EngineVersion < 4.27)
            return CallTarget(Scanner::FindStringRef(L"STARTAIRCRAFT").Get(), 150, 2);

        return StepBackTo(Scanner::FindStringRef(L"STAT_StartAircraftPhase").Get(), 1000, { RaxFromRsp });
    }();
    return Address;
}

uint64_t FindFinishWorldInitialization()
{
    static const uint64_t Address = []() -> uint64_t
    {
        auto User = LogString(L"Can't find a FortAthenaMapInfo placed in map.  Skipping warmup and aircraft phases.");

        if (!User.IsValid())
        {
            auto Mesh = Scanner::FindStringRef(L"bEnableMeshNetwork");
            if (!Mesh.IsValid())
                return FirstMatch({ "48 89 5C 24 ? 48 89 74 24 ? 55 57 41 56 48 8D 6C 24 ? 48 81 EC ? ? ? ? 48 8B 05 ? ? ? ? 48 33 C4 48 89 45 ? 48 8B F9 E8 ? ? ? ? 48 8B CF 4C 8B F0" });

            // Go through whoever points at the function that mentions the mesh setting
            User = Scanner::FindPointerRef(reinterpret_cast<void*>(FunctionAround(Mesh.Get())));
        }

        return FunctionAround(User.Get());
    }();
    return Address;
}

uint64_t FindEncryptionPatch()
{
    static const uint64_t Address = []() -> uint64_t
    {
        struct FSignature
        {
            const char* Text;
            bool bWarn;
        };

        constexpr FSignature Signatures[] = {
            { "83 BD ? ? ? ? 01 7F 18 49 8D 4D D8 48 8B D6 E8 ? ? ? ? 48", false },
            { "83 BD ? ? ? ? ? 7F 18 49 8D 4D D8 48 8B D7 E8", true },
            { "83 7D 88 01 7F 0D 48 8B CE E8", false },
            { "83 7C 24 ?? 01 7F 0D 48 8B CF E8", false },
            { "83 7C 24 ? ? 7F 0D 49 8B CE", true },
            { "83 7C 24 ? ? 7F 0D 48 8B CE", true },
            { "83 7D ? ? 7F 14 48 8D 8B", true },
        };

        // The patch goes on the jg a few bytes into the match
        for (const FSignature& Signature : Signatures)
            if (const uint64_t Match = Scanner::FindPattern(Signature.Text, Signature.bWarn).Get())
                return StepForwardTo(Match, 9, OpJg);

        return 0;
    }();
    return Address;
}

uint64_t FindGameSessionPatch()
{
    static const uint64_t Address = []() -> uint64_t
    {
        const uint64_t User = Scanner::FindStringRef(L"Gamephase Step: %s", false).Get();
        const uint64_t Function =
            User ? StepBackTo(User, 3000, { PushRbp, StoreRbx, RaxFromRsp })
                 : FirstMatch({ "48 89 5C 24 ? 57 48 83 EC 20 E8 ? ? ? ? 48 8B D8 48 85 C0 0F 84 ? ? ? ? E8" });

        // Patch the second byte of its first je
        const uint64_t Branch = StepForwardTo(Function, 500, OpJe);
        return Branch ? Branch + 1 : 0;
    }();
    return Address;
}

void FindNullsAndRetTrues()
{
    const double Version = VersionInfo.FortniteVersion;

    AddBuildNulls();
    NullFuncs.push_back(FindChangeGameSessionId());

    if (Version >= 16.00)
        AddExitNulls();

    if (Version >= 23)
        NullFuncs.push_back(Scanner::FindStringRef(L"STAT_FortCurieVoxelFirePropagationManager_IgniteGrassInBounds")
                                .ScanFor({ 0x48, 0x8B, 0xC4 }, false)
                                .Get());

    AddRetTrues();
}

// Everything from here down is what replication needs

uint64_t FindServerReplicateActors()
{
    static const uint64_t Address = []() -> uint64_t
    {
        const uint32_t Slot = ReplicationGraphSlot();
        return Slot ? reinterpret_cast<uint64_t>(DefaultObjImpl("FortReplicationGraph")->Vft[Slot]) : 0;
    }();
    return Address;
}

uint64_t FindSendClientAdjustment()
{
    static const uint64_t Address = []() -> uint64_t
    {
        const double Version = VersionInfo.FortniteVersion;

        if (VersionInfo.EngineVersion >= 5.4)
            return FirstMatch({
                "48 89 5C 24 ? 48 89 74 24 ? 57 48 83 EC ? 48 8B F9 E8 ? ? ? ? 48 8B D8 48 85 C0 74 ? 80 78",
                "48 89 5C 24 ? 48 89 74 24 ? 57 48 83 EC ? 8B 91 ? ? ? ? 48 8B D9 83 FA",
            });

        if (Version >= 25.00)
            return FirstMatch({
                "48 89 5C 24 ? 48 89 74 24 ? 57 48 83 EC ? 48 8B D9 E8 ? ? ? ? 80 B8 ? ? ? ? ? 75 ? 8B 93",
                "48 89 5C 24 ? 48 89 74 24 ? 57 48 83 EC ? 83 3D ? ? ? ? ? 48 8B D9 75",
            });

        if (Version >= 23.00)
            return FirstMatch({
                "48 89 5C 24 ? 48 89 74 24 ? 57 48 83 EC ? 83 3D ? ? ? ? ? 48 8B D9 75",
                "48 8B C4 48 89 58 ? 48 89 68 ? 48 89 70 ? 48 89 78 ? 41 56 48 83 EC ? 83 3D ? ? ? ? ? 48 8B F1",
            });

        if (Version >= 20.00)
            return FirstMatch({ "48 89 5C 24 ? 48 89 6C 24 ? 48 89 74 24 ? 57 48 83 EC ? 8B 91 ? ? ? ? 48 8B D9 83 FA" });

        return FirstMatch({ "40 53 48 83 EC 20 48 8B 99 ? ? ? ? 48 39 99 ? ? ? ? 74 0A 48 83 B9" }, false);
    }();
    return Address;
}

uint64_t FindUpdateIrisReplicationViews()
{
    static const uint64_t Address = FirstMatch({
        "48 8B C4 48 89 58 ? 48 89 70 ? 48 89 78 ? 55 41 54 41 55 41 56 41 57 48 8D A8 ? ? ? ? 48 81 EC ? ? ? ? 48 8B 05 ? ? ? ? 48 33 C4 48 89 85 ? ? ? ? 4C 8B F1 E8 ? ? ? ? BB",
        "48 8B C4 48 89 58 ? 48 89 70 ? 48 89 78 ? 55 41 54 41 55 41 56 41 57 48 8D A8 ? ? ? ? 48 81 EC ? ? ? ? 48 8B 05 ? ? ? ? 48 33 C4 48 89 85 ? ? ? ? 0F 10 0D",
        "48 8B C4 48 89 58 ? 48 89 70 ? 48 89 78 ? 55 41 54 41 55 41 56 41 57 48 8D A8 ? ? ? ? 48 81 EC ? ? ? ? 0F 29 70 ? 0F 29 78 ? 48 8B 05 ? ? ? ? 48 33 C4 48 89 85 ? ? ? ? 45 33 FF",
    });
    return Address;
}

uint64_t FindPreSendUpdate()
{
    static const uint64_t Address = []() -> uint64_t
    {
        auto User = Scanner::FindStringRef("ReplicationSystem_PreSendUpdate");
        if (User.IsValid())
            return User.ScanFor({ 0x48, 0x89, 0x5C }, false).Get();

        return FirstMatch({
            "48 89 5C 24 ? 48 89 74 24 ? 57 48 83 EC ? 8B 02 48 8B F9 4C 8B 41",
            "48 89 5C 24 ? 48 89 74 24 ? 48 89 7C 24 ? 55 48 8B EC 48 83 EC ? 8B 02 48 8B F9",
            "48 89 5C 24 ? 48 89 74 24 ? 57 48 83 EC ? 48 8B 71 ? 0F 57 C0",
            "4C 8B DC 49 89 4B ? 55",
        });
    }();
    return Address;
}

uint64_t FindCreateChannel()
{
    static const uint64_t Address = []() -> uint64_t
    {
        const double Version = VersionInfo.FortniteVersion;

        if (Version <= 3.3)
            return FirstMatch({ "40 56 57 41 54 41 55 41 57 48 83 EC 60 48 8B 01 41 8B F9 45 0F B6 E0" });

        if (Version >= 20)
        {
            const uint64_t User = Scanner::FindStringRef(L"STAT_NetConnection_CreateChannelByName").Get();
            return StepBackTo(User, 2000, { StoreRbx, PushRbp });
        }

        return 0;
    }();
    return Address;
}

uint64_t FindSetChannelActor()
{
    static const uint64_t Address = []() -> uint64_t
    {
        const double Engine = VersionInfo.EngineVersion;
        const double Version = VersionInfo.FortniteVersion;

        if (Engine == 4.16)
            return FirstMatch({ "4C 8B DC 55 53 57 41 54 49 8D AB ? ? ? ? 48 81 EC ? ? ? ? 45 33" });

        if (Version == 3.3)
            return FirstMatch({ "48 8B C4 55 53 48 8D A8 ? ? ? ? 48 81 EC ? ? ? ? 48 89 70 10 48 8B D9 48 89 78 18 48 8D 35" });

        if (Engine >= 4.19 && Version < 3.3)
        {
            if (const uint64_t Match = FirstMatch({ "48 8B C4 55 53 57 41 54 48 8D A8 ? ? ? ? 48 81 EC ? ? ? ? 45 33 E4 48 89 70" }, false))
                return Match;

            return FirstMatch({ "48 8B C4 55 53 48 8D A8 ? ? ? ? 48 81 EC ? ? ? ? 48 89 70 E8 48 8B D9" });
        }

        if (Season() == 20)
            return FirstMatch({ "40 55 53 56 57 41 54 41 56 41 57 48 8D AC 24 ? ? ? ? 48 81 EC ? ? ? ? 45 33 E4 48 8D 3D ? ? ? ? 44 89 A5" });

        if (Version >= 27)
            return FirstMatch({ "48 89 5C 24 ? 48 89 74 24 ? 55 57 41 54 41 56 41 57 48 8D AC 24 ? ? ? ? 48 81 EC ? ? ? ? 45 33 FF 48 8D 35" });

        if (Version >= 21)
            return FirstMatch({
                "48 89 5C 24 ? 55 56 57 41 54 41 55 41 56 41 57 48 8D AC 24 ? ? ? ? 48 81 EC ? ? ? ? 33 FF 4C 8D 35 ? ? ? ? 89 BD",
                "48 89 5C 24 ? 55 56 57 41 56 41 57 48 8D AC 24 ? ? ? ? 48 81 EC ? ? ? ? 45 33 F6",
                "48 8B C4 48 89 58 10 48 89 70 18 48 89 78 20 55 41 54 41 55 41 56 41 57 48 8D A8 ? ? ? ? 48 81 EC ? ? ? ? 45 33 ED 48 8D 35 ? ? ? ? 44 89 AD ? ? ? ? 48 8B D9 48 8B 41 28 45 8B E0 48 8B FA 45 8B",
                "48 89 5C 24 ? 55 56 57 41 54 41 55 41 56 41 57 48 8D AC 24 ? ? ? ? 48 81 EC ? ? ? ? 33 F6 4C 8D 3D",
                "40 55 53 56 57 41 55 41 56 41 57 48 8D AC ? ? ? ? ? 48 81 EC ? ? ? ? 45 33 F6 48 8D 3D",
                "48 89 5C 24 ? 48 89 74 24 ? 55 57 41 54 41 56 41 57 48 8D AC 24 ? ? ? ? 48 81 EC ? ? ? ? 45 33 FF",
            });

        return 0;
    }();
    return Address;
}

uint64_t FindReplicateActor()
{
    static const uint64_t Address = []() -> uint64_t
    {
        const double Engine = VersionInfo.EngineVersion;
        const double Version = VersionInfo.FortniteVersion;

        if (Engine == 4.16)
            return FirstMatch({ "40 55 53 57 41 56 48 8D AC 24 ? ? ? ? 48 81 EC ? ? ? ? 48 8D 59 68 4C 8B F1 48 8B" });

        if (Version == 3.3)
            return FirstMatch({ "48 8B C4 55 53 48 8D A8 ? ? ? ? 48 81 EC ? ? ? ? 0F 29 70 A8 0F 29 78 98 48 89 70 E8 4C" });

        if (Engine >= 4.19 && Version <= 3.2)
        {
            if (const uint64_t Match = FirstMatch({ "40 55 56 57 41 54 41 55 48 8D AC 24 ? ? ? ? 48 81 EC ? ? ? ? 4C" }, false))
                return Match;

            return FirstMatch({ "40 55 56 41 54 41 55 41 56 48 8D AC 24 ? ? ? ? 48 81 EC ? ? ? ? 4C 8B E9 48 8B 49 68 48" });
        }

        if (Version >= 20)
            return StepBackTo(Scanner::FindStringRef(L"STAT_NetReplicateActorTime").Get(), 2000, { PushRbp, RaxFromRsp });

        return 0;
    }();
    return Address;
}

int32_t FindIsNetRelevantForVft()
{
    static const int32_t Index = []() -> int32_t
    {
        const uint64_t User = LogString(L"Actor %s / %s has no root component in AActor::IsNetRelevantFor. (Make bAlwaysRelevant=true?)").Get();
        const uint64_t Function = StepBackTo(User, 2048, { RaxFromRsp, StoreRbx, PushRbp });
        if (!Function)
            return 0;

        const int Slot = SlotOf(AActor::GetDefaultObj()->Vft, Function, 500);
        return Slot > 0 ? Slot : 0;
    }();
    return Index;
}

uint64_t FindCallPreReplication()
{
    static const uint64_t Address = []() -> uint64_t
    {
        const double Engine = VersionInfo.EngineVersion;
        const double Version = VersionInfo.FortniteVersion;

        if (Engine == 4.16)
            return FirstMatch({ "48 85 D2 0F 84 ? ? ? ? 48 8B C4 55 57 41 57 48 8D 68 A1 48 81 EC" });

        if (Engine == 4.19)
            return FirstMatch({ "48 85 D2 0F 84 ? ? ? ? 48 8B C4 55 57 41 54 48 8D 68 A1 48 81 EC ? ? ? ? 48 89 58 08 4C" });

        if (Version >= 2.5 && Version <= 3.3)
            return FirstMatch({ "48 85 D2 0F 84 ? ? ? ? 56 41 56 48 83 EC 38 4C 8B F2" });

        if (Season() == 20)
            return FirstMatch({
                "48 85 D2 0F 84 ? ? ? ? 48 89 5C 24 ? 48 89 6C 24 ? 48 89 74 24 ? 57 41 56 41 57 48 83 EC 40 F6 41 58 30 48 8B EA 48 8B D9 40 B6 01",
                "48 85 D2 0F 84 ? ? ? ? 48 89 5C 24 ? 48 89 6C 24 ? 48 89 74 24 ? 57 41 56 41 57 48 83 EC 40 F6 41 58 30 48 8B EA 48 8B D9 75",
            });

        if (Version <= 22.20)
            return FirstMatch({
                "48 85 D2 0F 84 ? ? ? ? 48 89 5C 24 ? 48 89 6C 24 ? 48 89 74 24 ? 57 41 56 41 57 48 83 EC 40 F6 41 58 30 4C 8B F2",
                "48 85 D2 0F 84 ? ? ? ? 48 89 5C 24 ? 48 89 6C 24 ? 48 89 74 24 ? 57 41 56 41 57 48 83 EC ? F6 41",
                "48 85 D2 0F 84 ? ? ? ? 48 89 5C 24 ? 48 89 74 24 ? 48 89 7C 24 ? 55 41 54 41 55 41 56 41 57 48 8B EC 48 83 EC ? F6 41",
            });

        if (Version <= 22.30)
            return FirstMatch({ "48 85 D2 0F 84 ? ? ? ? 48 8B C4 48 89 58 ? 48 89 70 ? 48 89 78 ? 4C 89 60 ? 55 41 56 41 57 48 8B EC 48 83 EC ? F6 41 ? ? 4C 8B FA 48 8B" });

        if (Version >= 22.40)
            return FirstMatch({ "48 85 D2 0F 84 ? ? ? ? 48 89 5C 24 ? 48 89 74 24 ? 48 89 7C 24 ? 55 41 56 41 57 48 8B EC 48 83 EC ? F6 41" });

        return 0;
    }();
    return Address;
}

uint64_t FindCloseActorChannel()
{
    static const uint64_t Address = []() -> uint64_t
    {
        uint64_t User = LogString(L"UActorChannel::Close: ChIndex: %d, Actor: %s").Get();
        if (!User)
            User = LogString(L"UActorChannel::Close: ChIndex: %d, Actor: %s, Reason: %s").Get();

        return StepBackTo(User, 2000, { StoreRbx, RaxFromRsp, PushRbp });
    }();
    return Address;
}

uint64_t FindStartBecomingDormant()
{
    static const uint64_t Address =
        StepBackTo(LogString(L"StartBecomingDormant: %s").Get(), 2000, { StoreRbx, RaxFromRsp });
    return Address;
}

uint64_t FindClientHasInitializedLevelFor()
{
    static const uint64_t Address = []() -> uint64_t
    {
        const uint64_t Match = FirstMatch({ "48 89 5C 24 ? 48 89 74 24 ? 57 48 83 EC 20 48 8B 5A 20 48 8B F1 4C 8B C3 48 8D",
                                            "48 89 5C 24 ? 48 89 74 24 ? 57 48 83 EC 20 48 8B 5A 20 48 8B F1 4C 8B C3" },
                                          false);
        if (Match)
            return Match;

        return FirstMatch({
            "48 89 5C 24 ? 48 89 74 24 ? 57 48 83 EC 20 48 8B F9 48 85 D2 74 35 48",
            "48 89 5C 24 ? 57 48 83 EC 20 48 8B DA 48 8B F9 E8 ? ? ? ? 48 8B D0 48 8B CB E8 ? ? ? ? 48 8B C8",
            "40 53 48 83 EC ? 48 8B D9 48 8B CA E8 ? ? ? ? 48 8B C8 E8 ? ? ? ? 4C 8D 9B",
            "48 89 5C 24 ? 57 48 83 EC 20 8B 81 ? ? ? ? 48 8B F9 48 8B 5A ? 3B 81",
        });
    }();
    return Address;
}

uint64_t FindSetChannelActorForDestroy()
{
    static const uint64_t Address = []() -> uint64_t
    {
        const uint64_t User = Scanner::FindStringRef(L"SetChannelActorForDestroy: Channel %d. NetGUID <%s> Path: %s. Bits: %d", false, 0,
                                                     VersionInfo.FortniteVersion >= 19, true)
                                  .Get();

        return StepBackTo(User, 2000, { PushRbp });
    }();
    return Address;
}

uint64_t FindSendDestructionInfo()
{
    static const uint64_t Address = []() -> uint64_t
    {
        const uint64_t User = Scanner::FindStringRef(L"STAT_NetSendDestructionInfo").Get();
        const uint64_t Start = StepBackTo(User, 2000, { RaxFromRsp, StoreRcx });

        // An rbx store just before the rcx one means the function began there
        if (Start && StoreRcx.At(Start) && StoreRbx.At(Start - 5))
            return Start - 5;

        return Start;
    }();
    return Address;
}

uint64_t FindIsNetReady()
{
    static const uint64_t Address = []() -> uint64_t
    {
        const uint64_t Body = FirstMatch({ "84 D2 74 ? 8B 81 ? ? ? ? F7 D8" });

        if (VersionInfo.FortniteVersion >= 20)
            if (const uint64_t Start = StepBackTo(Body, 0x30, { OpSubRsp8 }))
                return Start;

        return Body;
    }();
    return Address;
}

uint64_t FindFlushDormancy()
{
    static const uint64_t Address =
        StepBackTo(LogString(L"FlushDormancy: %s. Connection: %s").Get(), 2000, { PushRbp, R11FromRsp });
    return Address;
}

uint64_t FindGetPlayerViewPoint()
{
    // GetPlayerViewPoint sits one vtable slot before the function that logs this
    const uint64_t User = LogString(L"%s failed to spawn a pawn", true).Get();
    const uint64_t Neighbour = StepBackTo(User, 1000, { PushRbx, StoreRbx });
    if (!Neighbour)
        return 0;

    void** Vft = AFortPlayerControllerAthena::GetDefaultObj()->Vft;
    const int Slot = SlotOf(Vft, Neighbour, 0x1000);
    if (Slot <= 0)
        return 0;

    const uint64_t Entry = reinterpret_cast<uint64_t>(Vft[Slot - 1]);

    // Newer builds keep a jmp to the real function in the table
    if (VersionInfo.FortniteVersion >= 20 && *reinterpret_cast<const uint8_t*>(Entry) == 0xE9)
        return Scanner(Entry).RelativeOffset(1).Get();

    return Entry;
}

uint64_t FindCVarAddress(const wchar_t* Name)
{
    // The variable is loaded into r8 by the function that registers the command
    const uint64_t Frame = StepBackTo(Scanner::FindStringRef(Name).Get(), 2000, { OpSubRsp8, OpSubRsp32 });
    const uint64_t Load = StepForwardTo(Frame, 2000, OpLeaR8);
    return Load ? Scanner(Load).RelativeOffset(3).Get() : 0;
}
