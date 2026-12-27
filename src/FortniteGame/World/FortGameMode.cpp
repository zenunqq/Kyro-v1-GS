#include "FortGameMode.h"
#include "../../Kyro/Kyro/Public/Options.h"

bool StartListen(AFortGameMode* GameMode)
{
    auto World = UWorld::GetWorld();
    auto Engine = UEngine::GetEngine();
    auto DriverName = FName(L"GameNetDriver");

    if (GameMode->HasbEnableReplicationGraph())
        GameMode->bEnableReplicationGraph = true;

    UNetDriver* Driver = nullptr;

    if (VersionInfo.FortniteVersion >= 16.00)
    {
        auto GetWorldContext = (void* (*)(UEngine*, UWorld*))FindGetWorldContext();
        auto Create = (UNetDriver* (*)(UEngine*, void*, FName, int))FindCreateNetDriverWorldContext();
        Driver = Create(Engine, GetWorldContext(Engine, World), DriverName, 0);
    }
    else
    {
        auto Create = (UNetDriver* (*)(UEngine*, UWorld*, FName))FindCreateNetDriver();
        Driver = Create(Engine, World, DriverName);
    }

    World->NetDriver = Driver;
    if (!Driver)
        return false;

    if (VersionInfo.FortniteVersion >= 20)
        Driver->NetServerMaxTickRate = 30;

    Driver->NetDriverName = DriverName;
    Driver->World = World;

    if (VersionInfo.EngineVersion >= 5.3 && Config::UseIris)
        *(bool*)(reinterpret_cast<__int64>(&Driver->ReplicationDriver) + 0x11) = true;

    for (int i = 0; i < World->LevelCollections.Num(); i++)
        World->LevelCollections.Get(i, FLevelCollection::Size()).NetDriver = Driver;

    FURL* Url = (FURL*)malloc(FURL::Size());
    memset(Url, 0, FURL::Size());
    Url->Port = Config::ServerPort;

    auto SetWorld = (void (*)(UNetDriver*, UWorld*))FindSetWorld();
    auto Listen = (bool (*)(UNetDriver*, UWorld*, FURL*, bool, FString&))FindInitListen();

    SetWorld(Driver, World);

    FString Error;
    bool bListening = Listen(Driver, World, Url, false, Error);

    if (bListening)
        SetWorld(Driver, World);
    else
        printf("Failed to listen\n");

    free(Url);
    return bListening;
}

namespace
{
    bool CallReadyToStartMatch(AFortGameMode* Self, FFrame& Stack)
    {
        auto Native = Stack.GetCurrentNativeFunction();
        auto Saved = Native->ExecFunction;

        Native->ExecFunction = (void (*)(void*, void*))Saved;
        Native->ExecFunction = (void (*)(void*, void*, void*))AFortGameMode::ReadyToStartMatch_Original;

        bool Result = Self->ReadyToStartMatch();

        Native->ExecFunction = Saved;
        return Result;
    }
}

void AFortGameMode::Hook()
{
    Hooking::HookExec(GetDefaultObj()->GetFunction("ReadyToStartMatch"), (void*)&ReadyToStartMatch_Detour, ReadyToStartMatch_Original);
}

void AFortGameMode::PostLoadHook()
{
}

void AFortGameMode::ReadyToStartMatch_Detour(UObject* Context, FFrame& Stack, bool* Ret)
{
    Stack.IncrementCode();

    static auto FrontendClass = FindClass("FortGameModeFrontend");
    if (FrontendClass && Context->IsA(FrontendClass))
    {
        *Ret = CallReadyToStartMatch((AFortGameMode*)Context, Stack);
        return;
    }

    auto Self = (AFortGameMode*)Context;

    static bool bSetupDone = false;
    bool bNeedSetup = Self->HasWarmupRequiredPlayerCount() ? Self->WarmupRequiredPlayerCount != 1 : !bSetupDone;

    if (bNeedSetup)
    {
        bSetupDone = true;

        StartListen(Self);

        if (Self->HasWarmupRequiredPlayerCount())
            Self->WarmupRequiredPlayerCount = 1;

        *Ret = false;
        return;
    }

    *Ret = CallReadyToStartMatch(Self, Stack);
}
