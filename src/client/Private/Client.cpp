#include "pch.h"
#include "../Public/Client.h"

namespace
{
    constexpr int ServerPort = 7777;

    void ForceIris(uintptr_t IrisBool)
    {
        if (!IrisBool)
            return;

        const auto Size = Memcury::PE::GetNTHeaders()->OptionalHeader.SizeOfImage;
        auto Bytes = reinterpret_cast<uint8_t*>(Memcury::PE::GetModuleBase());

        for (auto i = 0ul; i < Size - 5; ++i)
        {
            if (Bytes[i] != 0x83 && Bytes[i] != 0x39)
                continue;

            if (Memcury::PE::Address(&Bytes[i]).RelativeOffset(2, Bytes[i] == 0x83).GetAs<void*>() != (void*)IrisBool)
                continue;

            Kyro::Write<uint32_t>(uintptr_t(&Bytes[i]) + 2, 0);
        }
    }

    void ApplyCVars()
    {
        if (VersionInfo.EngineVersion >= 5.3)
        {
            auto Iris = Kyro::FindCVar<uint32_t>(L"net.Iris.UseIrisReplication");

            if (Iris)
            {
                *Iris = 1;
                ForceIris((uintptr_t)Iris);
            }
        }

        if (VersionInfo.EngineVersion >= 5.4)
        {
            auto Slide = Kyro::FindCVar<uint32_t>(L"Fort.MME.Sliding");
            auto Mantle = Kyro::FindCVar<uint32_t>(L"Fort.MME.Clambering");

            if (Slide)
                *Slide = 0;

            if (Mantle)
                *Mantle = 0;
        }
    }

    void ApplyConsoleCommands()
    {
        auto World = UWorld::GetWorld();
        if (!World)
            return;

        if (VersionInfo.EngineVersion >= 5.0)
        {
            UKismetSystemLibrary::ExecuteConsoleCommand(World, FString(L"log LogFortUIDirector None"), nullptr);
            UKismetSystemLibrary::ExecuteConsoleCommand(World, FString(L"log LogFortUIManager None"), nullptr);
        }

        if (VersionInfo.EngineVersion >= 5.1)
            UKismetSystemLibrary::ExecuteConsoleCommand(World, FString(L"net.AllowEncryption 0"), nullptr);

        if (VersionInfo.EngineVersion >= 5.3)
        {
            UKismetSystemLibrary::ExecuteConsoleCommand(World, FString(L"log LogIris None"), nullptr);
            UKismetSystemLibrary::ExecuteConsoleCommand(World, FString(L"log LogIrisRpc None"), nullptr);
            UKismetSystemLibrary::ExecuteConsoleCommand(World, FString(L"log LogIrisBridge None"), nullptr);
        }

        if (VersionInfo.EngineVersion >= 5.4)
        {
            UKismetSystemLibrary::ExecuteConsoleCommand(World, FString(L"Fort.MME.TacticalSprint 0"), nullptr);
            UKismetSystemLibrary::ExecuteConsoleCommand(World, FString(L"Fort.MME.Hurdle 0"), nullptr);
            UKismetSystemLibrary::ExecuteConsoleCommand(World, FString(L"Fort.MME.Sliding 0"), nullptr);
        }
    }
}

void Client::Init()
{
    auto Engine = UEngine::GetEngine();

    if (Engine && Engine->GameViewport && !Engine->GameViewport->ViewportConsole)
        Engine->GameViewport->ViewportConsole = UGameplayStatics::SpawnObject(Engine->ConsoleClass, Engine->GameViewport);

    if (VersionInfo.EngineVersion >= 5.0)
    {
        auto RuntimeOptions = DefaultObjImpl("FortRuntimeOptions");

        if (RuntimeOptions)
        {
            auto Offset = RuntimeOptions->GetOffset("bWaitForServerToBeInitializedBeforeTravelingFeatureEnabled");

            if (Offset != -1)
                *(bool*)((uintptr_t)RuntimeOptions + Offset) = false;
        }
    }

    ApplyCVars();
    ApplyConsoleCommands();

    printf("Kyro client ready. Open the console and run: open 127.0.0.1:%d\n", ServerPort);
}
