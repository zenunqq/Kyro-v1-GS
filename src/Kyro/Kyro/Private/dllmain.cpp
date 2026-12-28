#include "pch.h"
#include "../Public/Hooking.hpp"
#include "../Public/Misc.h"
#include "../Public/Offsets.h"
#include "../Public/Options.h"
#include "../../../Engine/Replication.h"
#include "../../../FortniteGame/World/FortGameMode.h"
#include "../../../FortniteGame/Player/Player.h"
#include <thread>

#pragma comment(lib, "Ws2_32.lib")

namespace
{
    void RunHooks(const std::vector<void (*)()>& List)
    {
        for (auto Fn : List)
            Fn();
    }

    void ApplyPatches()
    {
        FindNullsAndRetTrues();

        for (auto Address : NullFuncs)
            if (Address)
                Hooking::Fill(Address, 0xC3);

        for (auto Address : RetTrueFuncs)
            if (Address)
                Hooking::FillTrue(Address);

        auto SessionPatch = FindGameSessionPatch();
        if (SessionPatch)
            Hooking::Patch<uint8_t>(SessionPatch, 0x85);
    }

    void RunCommand(const wchar_t* Command)
    {
        UKismetSystemLibrary::ExecuteConsoleCommand(UWorld::GetWorld(), FString(Command), nullptr);
    }

    // The server has to use the same network settings the client DLL uses
    void ApplyNetSettings()
    {
        if (VersionInfo.EngineVersion >= 5.1)
            RunCommand(L"net.AllowEncryption 0");

        if (VersionInfo.EngineVersion >= 5.3 && Config::UseIris)
        {
            RunCommand(L"log LogIris None");
            RunCommand(L"log LogIrisRpc None");
            RunCommand(L"log LogIrisBridge None");

            if (auto UseIris = FindCVar<uint32_t>(L"net.Iris.UseIrisReplication"))
                *UseIris = true;
            else
                printf("net.Iris.UseIrisReplication not found\n");

            if (VersionInfo.FortniteVersion >= 29)
            {
                // Without this, Iris filters out the inventory actor
                auto BridgeConfig = UObjectReplicationBridgeConfig::GetDefaultObj();
                auto FortInventoryName = FName(L"/Script/FortniteGame.FortInventory");

                for (int i = 0; i < BridgeConfig->FilterConfigs.Num(); i++)
                {
                    auto& FilterConfig = BridgeConfig->FilterConfigs.Get(i, FObjectReplicationBridgeFilterConfig::Size());

                    if (FilterConfig.ClassName == FortInventoryName)
                    {
                        FilterConfig.DynamicFilterName = FName(0);
                        break;
                    }
                }
            }
        }
    }

    const wchar_t* PickTerrain()
    {
        const double Version = VersionInfo.FortniteVersion;

        if (Version >= 28.00)
            return L"open Helios_Terrain";
        if (Version >= 27.00)
            return L"open Athena_Terrain";
        if (Version >= 23.00)
            return L"open Asteria_Terrain";
        if (Version >= 19.00)
            return L"open Artemis_Terrain";
        if (Version >= 11.00)
            return L"open Apollo_Terrain";
        return L"open Athena_Terrain";
    }
}

void Main()
{
    AllocConsole();
    FILE* Stream = nullptr;
    freopen_s(&Stream, "CONOUT$", "w", stdout);
    freopen_s(&Stream, "CONOUT$", "w", stderr);

    if (!Hooking::Init())
        return;

    printf("Initializing SDK...\n");
    SDK::Init();

    ApplyNetSettings();

    printf("Finding & hooking...\n");
    ApplyPatches();

    RunHooks(HookList);

    *reinterpret_cast<bool*>(FindGIsClient()) = false;
    if (VersionInfo.EngineVersion > 4.20)
        *reinterpret_cast<bool*>(FindGIsServer()) = true;

    srand(static_cast<uint32_t>(time(nullptr)));

    auto World = UWorld::GetWorld();
    World->OwningGameInstance->LocalPlayers.Remove(0);

    RunHooks(PostLoadList);
    Misc::bHookedAll = true;

    UKismetSystemLibrary::ExecuteConsoleCommand(World, FString(PickTerrain()), nullptr);

    auto EncryptionFix = FindEncryptionPatch();
    if (EncryptionFix)
        Hooking::Patch<uint8_t>(EncryptionFix, 0x74);
    else
        printf("Encryption patch not found: this version is not supported.\n");
    printf("Server ready on port %d\n", Config::ServerPort);
}

BOOL APIENTRY DllMain(HMODULE Module, DWORD Reason, LPVOID Reserved)
{
    if (Reason == DLL_PROCESS_ATTACH)
    {
        DisableThreadLibraryCalls(Module);
        std::thread(Main).detach();
    }

    return TRUE;
}
