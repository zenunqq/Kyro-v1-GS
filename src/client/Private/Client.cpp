#include "pch.h"
#include "../Public/Client.h"

// What the client needs changed before it can join the server.
// Based on Erbium by plooshi (GPL-3.0): https://github.com/plooshi/Erbium

namespace
{
    constexpr int ServerPort = 7777;

    // Some code compares against the Iris cvar before we get a chance to set it. This
    // repoints each compare at the bytes right after itself, which are never zero.
    void ForceIrisReads(const uint32_t* Value)
    {
        const auto Image = reinterpret_cast<uint8_t*>(Memcury::PE::GetModuleBase());
        const size_t Size = Memcury::PE::GetNTHeaders()->OptionalHeader.SizeOfImage;

        for (size_t Offset = 0; Offset + 5 < Size; ++Offset)
        {
            uint8_t* Code = Image + Offset;
            const bool bAgainstNumber = Code[0] == 0x83;   // cmp dword [rip+x], imm8
            if (!bAgainstNumber && Code[0] != 0x39)        // cmp [rip+x], reg
                continue;

            const int Length = bAgainstNumber ? 7 : 6;
            if (Code + Length + *reinterpret_cast<int32_t*>(Code + 2) != reinterpret_cast<const uint8_t*>(Value))
                continue;

            Kyro::Write<uint32_t>(reinterpret_cast<uintptr_t>(Code + 2), 0);
        }
    }

    void ApplyCVars()
    {
        if (VersionInfo.EngineVersion >= 5.3)
        {
            if (auto Iris = Kyro::FindCVar<uint32_t>(L"net.Iris.UseIrisReplication"))
            {
                *Iris = 1;
                ForceIrisReads(Iris);
            }
        }

        if (VersionInfo.EngineVersion >= 5.4)
        {
            for (auto Movement : { L"Fort.MME.Sliding", L"Fort.MME.Clambering" })
                if (auto Enabled = Kyro::FindCVar<uint32_t>(Movement))
                    *Enabled = 0;
        }
    }

    void ApplyConsoleCommands()
    {
        auto World = UWorld::GetWorld();
        if (!World)
            return;

        struct FCommand
        {
            double MinEngine;
            const wchar_t* Text;
        };

        static const FCommand Commands[] = {
            { 5.0, L"log LogFortUIDirector None" },
            { 5.0, L"log LogFortUIManager None" },
            { 5.1, L"net.AllowEncryption 0" },
            { 5.3, L"log LogIris None" },
            { 5.3, L"log LogIrisRpc None" },
            { 5.3, L"log LogIrisBridge None" },
            { 5.4, L"Fort.MME.TacticalSprint 0" },
            { 5.4, L"Fort.MME.Hurdle 0" },
            { 5.4, L"Fort.MME.Sliding 0" },
        };

        for (const auto& Command : Commands)
            if (VersionInfo.EngineVersion >= Command.MinEngine)
                UKismetSystemLibrary::ExecuteConsoleCommand(World, FString(Command.Text), nullptr);
    }

    // Shipping builds come without the console, so make one
    void AddConsole()
    {
        auto Engine = UEngine::GetEngine();
        if (!Engine || !Engine->GameViewport || Engine->GameViewport->ViewportConsole)
            return;

        Engine->GameViewport->ViewportConsole = UGameplayStatics::SpawnObject(Engine->ConsoleClass, Engine->GameViewport);
    }

    // Newer builds hold back travel until matchmaking says the server is ready
    void SkipServerReadyWait()
    {
        if (VersionInfo.EngineVersion < 5.0)
            return;

        auto Options = DefaultObjImpl("FortRuntimeOptions");
        if (!Options)
            return;

        const auto Offset = Options->GetOffset("bWaitForServerToBeInitializedBeforeTravelingFeatureEnabled");
        if (Offset != -1)
            *reinterpret_cast<bool*>(reinterpret_cast<uintptr_t>(Options) + Offset) = false;
    }
}

void Client::Init()
{
    AddConsole();
    SkipServerReadyWait();
    ApplyCVars();
    ApplyConsoleCommands();

    printf("Kyro client ready. Open the console and run: open 127.0.0.1:%d\n", ServerPort);
}
