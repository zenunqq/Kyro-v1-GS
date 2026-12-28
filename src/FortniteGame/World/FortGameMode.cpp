#include "pch.h"
#include "FortGameMode.h"
#include "../../Kyro/Kyro/Public/Options.h"
#include "../../Kyro/Kyro/Public/Misc.h"
#include <map>

static std::map<AFortPlayerControllerAthena*, double> JoinTimes;

bool StartListen(AFortGameMode* GameMode)
{
    auto World = UWorld::GetWorld();
    auto Engine = UEngine::GetEngine();
    auto DriverName = FName(L"GameNetDriver");

    if (GameMode->GameState)
    {
        GameMode->GameState->bReplicates = true;
        GameMode->GameState->bAlwaysRelevant = true;
        if (GameMode->GameState->RemoteRole == 0)
            GameMode->GameState->RemoteRole = 3;
        GameMode->GameState->bNetStartup = true;
        GameMode->GameState->NetDormancy = 0;
    }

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

    int Port = Config::ServerPort;
    Url->Port = Port;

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
    const UFortPlaylistAthena* GetPlaylist(AFortGameStateAthena* GameState)
    {
        if (!GameState)
            return nullptr;

        if (GameState->HasCurrentPlaylistInfo())
            return GameState->CurrentPlaylistInfo.BasePlaylist;

        if (GameState->HasCurrentPlaylistData())
            return GameState->CurrentPlaylistData;

        return nullptr;
    }

    void SetupPlaylist(AFortGameMode* GameMode, AFortGameStateAthena* GameState)
    {
        auto Playlist = FindObject<UFortPlaylistAthena>(Config::DefaultPlaylist);

        if (!Playlist)
            Playlist = FindObject<UFortPlaylistAthena>(L"/Game/Athena/Playlists/Playlist_DefaultSolo.Playlist_DefaultSolo");

        if (!Playlist || !GameState)
            return;

        if (GameState->HasCurrentPlaylistInfo())
        {
            auto& Info = GameState->CurrentPlaylistInfo;
            Info.BasePlaylist = Playlist;
            Info.PlaylistReplicationKey++;
            Info.MarkArrayDirty();
            GameState->OnRep_CurrentPlaylistInfo();
        }
        else if (GameState->HasCurrentPlaylistData())
        {
            GameState->CurrentPlaylistData = Playlist;
            GameState->OnRep_CurrentPlaylistData();
        }

        if (GameState->HasbPlaylistDataIsLoaded())
            GameState->bPlaylistDataIsLoaded = true;

        GameMode->CurrentPlaylistId = Playlist->PlaylistId;

        if (GameMode->HasCurrentPlaylistName())
            GameMode->CurrentPlaylistName = Playlist->PlaylistName;

        if (GameMode->GameSession && GameMode->GameSession->HasMaxPlayers())
            GameMode->GameSession->MaxPlayers = Playlist->MaxPlayers;
    }

    bool CallReadyToStartMatch(AFortGameMode* Self, FFrame& Stack)
    {
        auto Native = Stack.GetCurrentNativeFunction();
        auto Saved = Native->ExecFunction;

        Native->ExecFunction = (void*)AFortGameMode::ReadyToStartMatch_Original;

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
    auto Defaults = GetDefaultObj();

    Hooking::HookExec(Defaults->GetFunction("SpawnDefaultPawnFor"), (void*)&SpawnDefaultPawnFor_Detour, SpawnDefaultPawnFor_Original);
    Hooking::HookExec(Defaults->GetFunction("HandleStartingNewPlayer"), (void*)&HandleStartingNewPlayer_Detour, HandleStartingNewPlayer_Original);
    Hooking::Hook(FindPickTeam(), (void*)&PickTeam_Hook, PickTeam_Original);

    if (VersionInfo.FortniteVersion < 25.20)
        Hooking::Hook(FindStartAircraftPhase(), (void*)&StartAircraftPhase_Hook, StartAircraftPhase_Original);

    Hooking::HookExec(AFortGameModeAthena::GetDefaultObj()->GetFunction("OnAircraftExitedDropZone"), (void*)&AFortGameModeAthena::OnAircraftExitedDropZone_Detour, AFortGameModeAthena::OnAircraftExitedDropZone_Original);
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

        if (Self->GameState)
            SetupPlaylist(Self, Self->GameState);

        if (Self->GameState)
        {
            auto World = UWorld::GetWorld();
            if (World && World->NetDriver)
                ((AActor*)Self->GameState)->NetDriverName = ((UNetDriver*)World->NetDriver)->NetDriverName;

            auto GS = Self->GameState;
            printf("GameState=%p bReplicates=%d bAlwaysRelevant=%d bNetStartup=%d RemoteRole=%d NetDormancy=%d bReplicatedHasBegunPlay=%d NetDriverName=%ls WorldNetDriver=%p MatchState=%ls\n", (void*)GS, (int)GS->bReplicates, (int)GS->bAlwaysRelevant, (int)GS->bNetStartup, (int)GS->RemoteRole, (int)GS->NetDormancy, (int)GS->bReplicatedHasBegunPlay, ((AActor*)GS)->NetDriverName.ToWString().c_str(), (void*)UWorld::GetWorld()->NetDriver, Self->MatchState.ToWString().c_str());
            GS->bReplicates = true;
            GS->bAlwaysRelevant = true;
            if (GS->RemoteRole == 0)
                GS->RemoteRole = 3; // ROLE_SimulatedProxy
            GS->bNetStartup = true;
            GS->NetDormancy = 0; // DORM_Awake
            if (GS->HasbPlaylistDataIsLoaded())
                GS->bPlaylistDataIsLoaded = true;
            if (GS->HasbReplicatedHasBegunPlay())
                GS->bReplicatedHasBegunPlay = true;
            GS->ForceNetUpdate();
        }

        if (auto PawnClass = (UClass*)FindObject<UClass>(L"/Game/Athena/PlayerPawn_Athena.PlayerPawn_Athena_C"))
            Self->DefaultPawnClass = PawnClass;

        *Ret = false;
        return;
    }

    auto GameState = Self->GameState;
    auto World = UWorld::GetWorld();

    if (!Self->HasbWorldIsReady() || !Self->bWorldIsReady)
    {
        static auto PlayerStartClass = FindClass("PlayerStart");
        TArray<AActor*> Starts;
        Utils::FindAll(PlayerStartClass, Starts);
        const int StartsNum = Starts.Num();
        Starts.Free();

        if (StartsNum == 0 || !Misc::bHookedAll)
        {
            *Ret = false;
            return;
        }

        Self->bWorldIsReady = true;
        if (GameState && GameState->HasbReplicatedHasBegunPlay())
            GameState->bReplicatedHasBegunPlay = true;
        if (GameState && GameState->HasbInSpawningStartup())
            GameState->bInSpawningStartup = false;
        if (GameState && GameState->HasVolumeManager() && GameState->VolumeManager && GameState->VolumeManager->HasbInSpawningStartup())
            GameState->VolumeManager->bInSpawningStartup = false;
        printf("World is ready\n");
    }

    if (Self->bWorldIsReady && Self->GameState)
    {
        auto NowWorld = UWorld::GetWorld();
        double Now = NowWorld ? UGameplayStatics::GetTimeSeconds(NowWorld) : 0.0;
        bool bAnyHeld = false;
        for (auto It = JoinTimes.begin(); It != JoinTimes.end(); )
        {
            auto PC = It->first;
            if (!PC)
            {
                It = JoinTimes.erase(It);
                continue;
            }
            if (PC->HasbHasServerFinishedLoading() && !PC->bHasServerFinishedLoading)
            {
                if (Now - It->second >= 2.0)
                {
                    PC->bHasServerFinishedLoading = true;
                    printf("Set bHasServerFinishedLoading for %p\n", (void*)PC);
                    if (auto Fn = PC->GetFunction("OnRep_bHasServerFinishedLoading"))
                        PC->ProcessEvent(Fn, nullptr);
                    PC->ForceNetUpdate();
                }
                else
                {
                    bAnyHeld = true;
                }
            }
            ++It;
        }
        if (bAnyHeld)
            Self->GameState->ForceNetUpdate();
    }

    if (VersionInfo.EngineVersion >= 4.24 && Self->IsA(AFortGameModeAthena::StaticClass()))
    {
        int ReadyPlayers = 0;
        TArray<AFortPlayerControllerAthena*> PlayerList;
        Utils::FindAll(PlayerList);

        for (auto& PlayerController : PlayerList)
        {
            if (!PlayerController)
                continue;

            auto PlayerState = PlayerController->PlayerState;
            if (PlayerState && !PlayerState->bIsSpectator && PlayerController->bReadyToStartMatch)
                ReadyPlayers++;
        }

        PlayerList.Free();

        auto VolumeManager = GameState && GameState->HasVolumeManager() ? GameState->VolumeManager : nullptr;
        bool bInSpawningStartup = VolumeManager && VolumeManager->HasbInSpawningStartup() ? VolumeManager->bInSpawningStartup
                                                                                       : (GameState && GameState->HasbInSpawningStartup() ? GameState->bInSpawningStartup : false);

        static FName WaitingToStart = FName(L"WaitingToStart");
        *Ret = Self->HasbWorldIsReady() && Self->bWorldIsReady &&
               Self->MatchState == WaitingToStart && !bInSpawningStartup && ReadyPlayers >= (Self->HasWarmupRequiredPlayerCount() ? Self->WarmupRequiredPlayerCount : 1);
    }
    else
        *Ret = CallReadyToStartMatch(Self, Stack);

    if (VersionInfo.FortniteVersion >= 11.00 && !*Ret && GameState)
    {
        float Time = (float)UGameplayStatics::GetTimeSeconds(World);
        float WarmupDuration = 60.f;

        if (GameState->HasWarmupCountdownEndTime())
        {
            GameState->WarmupCountdownStartTime = Time;
            GameState->WarmupCountdownEndTime = Time + WarmupDuration;

            if (Self->HasWarmupCountdownDuration())
                Self->WarmupCountdownDuration = WarmupDuration;

            if (Self->HasWarmupEarlyCountdownDuration())
                Self->WarmupEarlyCountdownDuration = WarmupDuration;
        }
    }
}

void AFortGameMode::SpawnDefaultPawnFor_Detour(UObject* Context, FFrame& Stack, AActor** Ret)
{
    AFortPlayerControllerAthena* NewPlayer = nullptr;
    AActor* StartSpot = nullptr;

    Stack.StepCompiledIn(&NewPlayer);
    Stack.StepCompiledIn(&StartSpot);
    Stack.IncrementCode();

    *Ret = nullptr;

    auto GameMode = (AFortGameMode*)Context;
    if (!NewPlayer || !StartSpot)
        return;

    AFortPlayerPawnAthena* Pawn = (AFortPlayerPawnAthena*)UWorld::SpawnActor(GameMode->GetDefaultPawnClassForController(NewPlayer), StartSpot->GetTransform(), NewPlayer, 3);

    while (!Pawn)
    {
        auto PlayerStart = GameMode->ChoosePlayerStart(NewPlayer);
        if (!PlayerStart)
            break;

        Pawn = (AFortPlayerPawnAthena*)UWorld::SpawnActor(GameMode->GetDefaultPawnClassForController(NewPlayer), PlayerStart->GetTransform(), NewPlayer, 3);
    }

    *Ret = Pawn;
}

void AFortGameMode::HandleStartingNewPlayer_Detour(UObject* Context, FFrame& Stack)
{
    AFortPlayerControllerAthena* NewPlayer = nullptr;

    Stack.StepCompiledIn(&NewPlayer);
    Stack.IncrementCode();

    auto GameMode = (AFortGameMode*)Context;
    if (!NewPlayer)
        return;

    static int16 WorldPlayerId = 0;
    auto PlayerState = NewPlayer->PlayerState;
    auto GameState = GameMode->GameState;

    if (PlayerState)
    {
        if (PlayerState->HasSquadId())
        {
            PlayerState->SquadId = PlayerState->TeamIndex - 3;
            PlayerState->OnRep_SquadId();
        }

        if (GameState && GameState->HasGameMemberInfoArray())
        {
            auto Member = (FGameMemberInfo*)malloc(FGameMemberInfo::Size());
            memset((PBYTE)Member, 0, FGameMemberInfo::Size());

            Member->MostRecentArrayReplicationKey = -1;
            Member->ReplicationID = -1;
            Member->ReplicationKey = -1;
            Member->TeamIndex = PlayerState->TeamIndex;
            Member->SquadId = PlayerState->SquadId;

            if (PlayerState->HasUniqueID())
                Member->MemberUniqueId = PlayerState->UniqueID;
            else if (PlayerState->HasUniqueId())
                Member->MemberUniqueId = PlayerState->UniqueId;

            auto& NewMember = GameState->GameMemberInfoArray.Members.Add(*Member, FGameMemberInfo::Size());
            GameState->GameMemberInfoArray.MarkItemDirty(NewMember);

            free(Member);
        }

        PlayerState->WorldPlayerId = WorldPlayerId++;

        if (PlayerState->HasbHasFinishedLoading())
        {
            PlayerState->bHasFinishedLoading = true;
            printf("Set bHasFinishedLoading for %p\n", (void*)PlayerState);
        }
        else
            printf("bHasFinishedLoading property not found\n");
        if (PlayerState->HasbHasStartedPlaying())
        {
            PlayerState->bHasStartedPlaying = true;
            if (auto Fn = PlayerState->GetFunction("OnRep_bHasStartedPlaying"))
                PlayerState->ProcessEvent(Fn, nullptr);
        }

        PlayerState->bReplicates = true;
        PlayerState->bAlwaysRelevant = true;
        if (PlayerState->RemoteRole == 0)
            PlayerState->RemoteRole = 3;
        PlayerState->NetDormancy = 0;
        PlayerState->ForceNetUpdate();
    }

    auto WorldForTime = UWorld::GetWorld();
    if (WorldForTime)
        JoinTimes[NewPlayer] = UGameplayStatics::GetTimeSeconds(WorldForTime);

    if (!NewPlayer->HasbHasServerFinishedLoading())
        printf("bHasServerFinishedLoading property not found\n");
    if (NewPlayer->HasbHasClientFinishedLoading())
        NewPlayer->bHasClientFinishedLoading = true;

    NewPlayer->bReplicates = true;
    NewPlayer->bAlwaysRelevant = true;
    if (NewPlayer->RemoteRole == 0)
        NewPlayer->RemoteRole = 3;
    NewPlayer->NetDormancy = 0;
    NewPlayer->ForceNetUpdate();

    if (NewPlayer->HasWorldInventory() && !NewPlayer->WorldInventory)
    {
        const UClass* InventoryClass = NewPlayer->HasWorldInventoryClass() && NewPlayer->WorldInventoryClass ? NewPlayer->WorldInventoryClass : FindClass("FortInventory");

        if (InventoryClass)
        {
            auto Inventory = (AFortInventory*)UWorld::SpawnActor(InventoryClass, FVector{}, FRotator{}, NewPlayer);

            if (Inventory)
            {
                NewPlayer->WorldInventory = Inventory;

                if (Inventory->HasInventoryType())
                    Inventory->InventoryType = 0;
            }
        }
    }

    if (NewPlayer->HasbReadyToStartMatch())
        NewPlayer->bReadyToStartMatch = true;

    auto Native = Stack.GetCurrentNativeFunction();
    Native->ExecFunction = (void*)HandleStartingNewPlayer_Original;
    GameMode->HandleStartingNewPlayer(NewPlayer);
    Native->ExecFunction = (void*)&HandleStartingNewPlayer_Detour;
}

uint8_t AFortGameMode::PickTeam_Hook(AFortGameMode* GameMode, uint8_t PreferredTeam, AFortPlayerControllerAthena* Controller)
{
    if (!GameMode->HasWarmupRequiredPlayerCount())
        return 0;

    uint8_t Team = CurrentTeam;
    auto GameState = GameMode->GameState;
    const UFortPlaylistAthena* Playlist = GetPlaylist(GameState);
    int32 SquadSize = Playlist ? Playlist->MaxSquadSize : 0;

    if (SquadSize <= 0)
        SquadSize = 1;

    if (++PlayersOnCurTeam >= SquadSize)
    {
        CurrentTeam++;
        PlayersOnCurTeam = 0;
    }

    printf("Picked team %d\n", Team);
    return Team;
}

bool AFortGameMode::StartAircraftPhase_Hook(AFortGameMode* GameMode, char Phase)
{
    bool Result = StartAircraftPhase_Original(GameMode, Phase);

    printf("Aircraft phase started\n");
    return Result;
}

void AFortGameModeAthena::OnAircraftExitedDropZone_Detour(UObject* Context, FFrame& Stack)
{
    AActor* Aircraft = nullptr;

    Stack.StepCompiledIn(&Aircraft);
    Stack.IncrementCode();

    auto GameMode = (AFortGameModeAthena*)Context;
    auto Native = Stack.GetCurrentNativeFunction();

    Native->ExecFunction = (void*)OnAircraftExitedDropZone_Original;
    GameMode->OnAircraftExitedDropZone(Aircraft);
    Native->ExecFunction = (void*)&OnAircraftExitedDropZone_Detour;
}
