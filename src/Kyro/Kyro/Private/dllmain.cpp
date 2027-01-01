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

// Startup: patch the game, install the hooks, then open the map.
// Based on Erbium by plooshi (GPL-3.0): https://github.com/plooshi/Erbium

namespace
{
    void RunHooks(const std::vector<void (*)()>& List)
    {
        for (auto Fn : List)
            Fn();
    }

    void RunCommand(const wchar_t* Command)
    {
        UKismetSystemLibrary::ExecuteConsoleCommand(UWorld::GetWorld(), FString(Command), nullptr);
    }

    void TurnOnIris()
    {
        for (auto Command : { L"log LogIris None", L"log LogIrisRpc None", L"log LogIrisBridge None" })
            RunCommand(Command);

        if (auto Enabled = FindCVar<uint32_t>(L"net.Iris.UseIrisReplication"))
            *Enabled = 1;
        else
            printf("net.Iris.UseIrisReplication not found\n");
    }

    // Iris never sends the inventory actor while its class still has a filter, so clear it
    void UnfilterInventory()
    {
        const FName Inventory(L"/Script/FortniteGame.FortInventory");
        auto& Filters = UObjectReplicationBridgeConfig::GetDefaultObj()->FilterConfigs;

        for (int i = 0; i < Filters.Num(); ++i)
        {
            auto& Entry = Filters.Get(i, FObjectReplicationBridgeFilterConfig::Size());
            if (Entry.ClassName != Inventory)
                continue;

            Entry.DynamicFilterName = FName(0);
            return;
        }
    }

    // The server has to use the same network settings the client DLL uses
    void ApplyNetSettings()
    {
        if (VersionInfo.EngineVersion >= 5.1)
            RunCommand(L"net.AllowEncryption 0");

        if (VersionInfo.EngineVersion < 5.3 || !Config::UseIris)
            return;

        TurnOnIris();

        if (VersionInfo.FortniteVersion >= 29)
            UnfilterInventory();
    }

    void ApplyPatches()
    {
        FindNullsAndRetTrues();

        // 0xC3 is `ret`, so these functions stop doing anything
        for (auto Address : NullFuncs)
            if (Address)
                Hooking::Fill(Address, 0xC3);

        for (auto Address : RetTrueFuncs)
            if (Address)
                Hooking::FillTrue(Address);

        if (auto SessionPatch = FindGameSessionPatch())
            Hooking::Patch<uint8_t>(SessionPatch, 0x85);
    }

    // These two globals decide which side of the engine this process acts as
    void BecomeServer()
    {
        *reinterpret_cast<bool*>(FindGIsClient()) = false;

        // Setting the server flag on 4.20 and older crashes while the map loads
        if (VersionInfo.EngineVersion > 4.20)
            *reinterpret_cast<bool*>(FindGIsServer()) = true;
    }

    void AllowUnencryptedJoins()
    {
        if (auto Patch = FindEncryptionPatch())
            Hooking::Patch<uint8_t>(Patch, 0x74);
        else
            printf("Encryption patch not found: this version is not supported.\n");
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

    BecomeServer();
    srand(static_cast<uint32_t>(time(nullptr)));

    // A dedicated server has no local player
    auto World = UWorld::GetWorld();
    World->OwningGameInstance->LocalPlayers.Remove(0);

    RunHooks(PostLoadList);
    Misc::bHookedAll = true;

    UKismetSystemLibrary::ExecuteConsoleCommand(World, FString(PickTerrain()), nullptr);
    AllowUnencryptedJoins();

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
