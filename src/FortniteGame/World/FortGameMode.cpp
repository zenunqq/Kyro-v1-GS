#include "pch.h"
#include "FortGameMode.h"
#include "../../Kyro/Kyro/Public/Options.h"
#include "../../Kyro/Kyro/Public/Misc.h"
#include <map>

// Parts of this file are based on Erbium by plooshi (GPL-3.0): https://github.com/plooshi/Erbium

static std::map<AFortPlayerControllerAthena*, double> JoinTimes;

namespace
{
    constexpr uint8_t SimulatedProxy = 1;
    constexpr uint8_t AutonomousProxy = 2;

    // Keeps an actor awake and sent to everyone
    void ReplicateToAll(AActor* Actor, uint8_t FallbackRole)
    {
        Actor->bReplicates = true;
        Actor->bAlwaysRelevant = true;
        if (Actor->RemoteRole == 0)
            Actor->RemoteRole = FallbackRole;
        Actor->NetDormancy = 0; // DORM_Awake
    }

    // Puts the game's own exec function back while this is in scope
    class FUnhooked
    {
        UFunction* Function;
        void* Hook;

    public:
        FUnhooked(FFrame& Stack, void* Original) : Function(Stack.GetCurrentNativeFunction()), Hook(Function->ExecFunction)
        {
            Function->ExecFunction = Original;
        }

        ~FUnhooked()
        {
            Function->ExecFunction = Hook;
        }
    };

    // Newer builds make net drivers through the world context
    UNetDriver* CreateGameNetDriver(UWorld* World, FName Name)
    {
        auto Engine = UEngine::GetEngine();

        if (VersionInfo.FortniteVersion < 16.00)
        {
            auto Create = (UNetDriver* (*)(UEngine*, UWorld*, FName))FindCreateNetDriver();
            return Create(Engine, World, Name);
        }

        auto GetContext = (void* (*)(UEngine*, UWorld*))FindGetWorldContext();
        auto Create = (UNetDriver* (*)(UEngine*, void*, FName, int))FindCreateNetDriverWorldContext();
        return Create(Engine, GetContext(Engine, World), Name, 0);
    }

    bool ListenOnPort(UNetDriver* Driver, UWorld* World, int Port)
    {
        auto SetWorld = (void (*)(UNetDriver*, UWorld*))FindSetWorld();
        auto InitListen = (bool (*)(UNetDriver*, UWorld*, FURL*, bool, FString&))FindInitListen();

        auto Url = (FURL*)calloc(1, FURL::Size());
        Url->Port = Port;

        SetWorld(Driver, World);

        FString Error;
        const bool bListening = InitListen(Driver, World, Url, false, Error);

        // Set the world again now that the driver is up
        if (bListening)
            SetWorld(Driver, World);
        else
            printf("Failed to listen\n");

        free(Url);
        return bListening;
    }
}

bool StartListen(AFortGameMode* GameMode)
{
    auto World = UWorld::GetWorld();
    auto DriverName = FName(L"GameNetDriver");

    if (GameMode->GameState)
        ReplicateToAll(GameMode->GameState, SimulatedProxy);

    if (GameMode->HasbEnableReplicationGraph())
        GameMode->bEnableReplicationGraph = true;

    UNetDriver* Driver = CreateGameNetDriver(World, DriverName);
    World->NetDriver = Driver;
    if (!Driver)
        return false;

    Driver->World = World;
    Driver->NetDriverName = DriverName;

    if (VersionInfo.FortniteVersion >= 20)
        Driver->NetServerMaxTickRate = 30;

    // A flag after ReplicationDriver switches this driver over to Iris
    if (VersionInfo.EngineVersion >= 5.3 && Config::UseIris)
        *reinterpret_cast<bool*>(reinterpret_cast<__int64>(&Driver->ReplicationDriver) + 0x11) = true;

    for (int i = 0; i < World->LevelCollections.Num(); i++)
    {
        auto& Collection = World->LevelCollections.Get(i, FLevelCollection::Size());
        Collection.NetDriver = Driver;
    }

    return ListenOnPort(Driver, World, Config::ServerPort);
}

namespace
{
    const UFortPlaylistAthena* GetPlaylist(AFortGameStateAthena* GameState)
    {
        if (GameState)
        {
            if (GameState->HasCurrentPlaylistInfo())
                return GameState->CurrentPlaylistInfo.BasePlaylist;

            if (GameState->HasCurrentPlaylistData())
                return GameState->CurrentPlaylistData;
        }

        return nullptr;
    }

    const UFortPlaylistAthena* LoadPlaylist()
    {
        if (auto Configured = FindObject<UFortPlaylistAthena>(Config::DefaultPlaylist))
            return Configured;

        return FindObject<UFortPlaylistAthena>(L"/Game/Athena/Playlists/Playlist_DefaultSolo.Playlist_DefaultSolo");
    }

    // The game state keeps the playlist in one of two places, depending on the build
    void GiveToGameState(AFortGameStateAthena* GameState, const UFortPlaylistAthena* Playlist)
    {
        if (GameState->HasCurrentPlaylistInfo())
        {
            auto& Current = GameState->CurrentPlaylistInfo;
            Current.BasePlaylist = Playlist;
            Current.PlaylistReplicationKey++;
            Current.MarkArrayDirty();
            GameState->OnRep_CurrentPlaylistInfo();
        }
        else if (GameState->HasCurrentPlaylistData())
        {
            GameState->CurrentPlaylistData = Playlist;
            GameState->OnRep_CurrentPlaylistData();
        }

        if (GameState->HasbPlaylistDataIsLoaded())
            GameState->bPlaylistDataIsLoaded = true;
    }

    void SetupPlaylist(AFortGameMode* GameMode, AFortGameStateAthena* GameState)
    {
        const UFortPlaylistAthena* Playlist = LoadPlaylist();
        if (!Playlist || !GameState)
            return;

        GiveToGameState(GameState, Playlist);

        GameMode->CurrentPlaylistId = Playlist->PlaylistId;
        if (GameMode->HasCurrentPlaylistName())
            GameMode->CurrentPlaylistName = Playlist->PlaylistName;

        auto Session = GameMode->GameSession;
        if (Session && Session->HasMaxPlayers())
            Session->MaxPlayers = Playlist->MaxPlayers;
    }

    bool OriginalReadyToStartMatch(AFortGameMode* GameMode, FFrame& Stack)
    {
        FUnhooked Unhooked(Stack, (void*)AFortGameMode::ReadyToStartMatch_Original);
        return GameMode->ReadyToStartMatch();
    }

    // Runs once, on the first ReadyToStartMatch: start listening and set up the match
    void PrepareServer(AFortGameMode* GameMode)
    {
        StartListen(GameMode);

        if (GameMode->HasWarmupRequiredPlayerCount())
            GameMode->WarmupRequiredPlayerCount = 1;

        if (GameMode->GameState)
            SetupPlaylist(GameMode, GameMode->GameState);

        if (GameMode->GameState)
        {
            auto World = UWorld::GetWorld();
            if (World && World->NetDriver)
                ((AActor*)GameMode->GameState)->NetDriverName = ((UNetDriver*)World->NetDriver)->NetDriverName;

            auto GS = GameMode->GameState;
            printf("GameState=%p bReplicates=%d bAlwaysRelevant=%d bNetStartup=%d RemoteRole=%d NetDormancy=%d bReplicatedHasBegunPlay=%d NetDriverName=%ls WorldNetDriver=%p MatchState=%ls\n", (void*)GS, (int)GS->bReplicates, (int)GS->bAlwaysRelevant, (int)GS->bNetStartup, (int)GS->RemoteRole, (int)GS->NetDormancy, (int)GS->bReplicatedHasBegunPlay, ((AActor*)GS)->NetDriverName.ToWString().c_str(), (void*)UWorld::GetWorld()->NetDriver, GameMode->MatchState.ToWString().c_str());

            ReplicateToAll(GS, SimulatedProxy);
            if (GS->HasbPlaylistDataIsLoaded())
                GS->bPlaylistDataIsLoaded = true;
            if (GS->HasbReplicatedHasBegunPlay())
                GS->bReplicatedHasBegunPlay = true;
            GS->ForceNetUpdate();
        }

        if (auto PawnClass = (UClass*)FindObject<UClass>(L"/Game/Athena/PlayerPawn_Athena.PlayerPawn_Athena_C"))
            GameMode->DefaultPawnClass = PawnClass;
    }

    // The map is ready once every hook is in and there is somewhere to spawn
    bool MarkWorldReady(AFortGameMode* GameMode, AFortGameStateAthena* GameState)
    {
        if (!Misc::bHookedAll)
            return false;

        static auto PlayerStartClass = FindClass("PlayerStart");
        TArray<AActor*> Starts;
        Utils::FindAll(PlayerStartClass, Starts);
        const bool bHasStarts = Starts.Num() > 0;
        Starts.Free();

        if (!bHasStarts)
            return false;

        GameMode->bWorldIsReady = true;

        if (GameState)
        {
            if (GameState->HasbReplicatedHasBegunPlay())
                GameState->bReplicatedHasBegunPlay = true;
            if (GameState->HasbInSpawningStartup())
                GameState->bInSpawningStartup = false;
            if (GameState->HasVolumeManager() && GameState->VolumeManager && GameState->VolumeManager->HasbInSpawningStartup())
                GameState->VolumeManager->bInSpawningStartup = false;
        }

        printf("World is ready\n");
        return true;
    }

    int CountReadyPlayers()
    {
        TArray<AFortPlayerControllerAthena*> Controllers;
        Utils::FindAll(Controllers);

        int Ready = 0;
        for (auto& Controller : Controllers)
        {
            if (!Controller || !Controller->bReadyToStartMatch)
                continue;

            auto PlayerState = Controller->PlayerState;
            if (PlayerState && !PlayerState->bIsSpectator)
                Ready++;
        }

        Controllers.Free();
        return Ready;
    }

    // The volume manager's flag wins over the game state's when there is one
    bool IsSpawningStartup(AFortGameStateAthena* GameState)
    {
        if (!GameState)
            return false;

        if (GameState->HasVolumeManager())
        {
            auto Volumes = GameState->VolumeManager;
            if (Volumes && Volumes->HasbInSpawningStartup())
                return Volumes->bInSpawningStartup;
        }

        return GameState->HasbInSpawningStartup() && GameState->bInSpawningStartup;
    }

    bool EnoughPlayersReady(AFortGameMode* GameMode, AFortGameStateAthena* GameState)
    {
        static const FName WaitingToStart = FName(L"WaitingToStart");

        const int Ready = CountReadyPlayers();
        const int Needed = GameMode->HasWarmupRequiredPlayerCount() ? GameMode->WarmupRequiredPlayerCount : 1;
        const bool bStart = GameMode->HasbWorldIsReady() && GameMode->bWorldIsReady && GameMode->MatchState == WaitingToStart &&
                            !IsSpawningStartup(GameState) && Ready >= Needed;

        if (bStart)
            printf("Starting match, %d player(s) ready\n", Ready);

        return bStart;
    }

    // Keeps pushing the warmup countdown back while the match can't start yet
    void HoldWarmup(AFortGameMode* GameMode, AFortGameStateAthena* GameState)
    {
        if (!GameState->HasWarmupCountdownEndTime())
            return;

        float Duration = 60.f;
        float Now = (float)UGameplayStatics::GetTimeSeconds(UWorld::GetWorld());

        GameState->WarmupCountdownStartTime = Now;
        GameState->WarmupCountdownEndTime = Now + Duration;

        if (GameMode->HasWarmupCountdownDuration())
            GameMode->WarmupCountdownDuration = Duration;

        if (GameMode->HasWarmupEarlyCountdownDuration())
            GameMode->WarmupEarlyCountdownDuration = Duration;
    }

    AFortPlayerPawnAthena* SpawnPawnAt(AFortGameMode* GameMode, AFortPlayerControllerAthena* Controller, AActor* Spot)
    {
        auto PawnClass = GameMode->GetDefaultPawnClassForController(Controller);
        return (AFortPlayerPawnAthena*)UWorld::SpawnActor(PawnClass, Spot->GetTransform(), Controller, 3);
    }

    // Squad ids count up from the first playable team
    void AssignSquad(AFortPlayerStateAthena* PlayerState)
    {
        if (!PlayerState->HasSquadId())
            return;

        PlayerState->SquadId = PlayerState->TeamIndex - 3;
        PlayerState->OnRep_SquadId();
    }

    // Adds the player to the game state's list of match members
    void AddToMemberList(AFortGameStateAthena* GameState, AFortPlayerStateAthena* PlayerState)
    {
        if (!GameState || !GameState->HasGameMemberInfoArray())
            return;

        auto Entry = (FGameMemberInfo*)calloc(1, FGameMemberInfo::Size());
        Entry->ReplicationID = -1;
        Entry->ReplicationKey = -1;
        Entry->MostRecentArrayReplicationKey = -1;
        Entry->SquadId = PlayerState->SquadId;
        Entry->TeamIndex = PlayerState->TeamIndex;

        // FUniqueNetIdRepl has no members here, so "=" would copy nothing
        if (PlayerState->HasUniqueID())
            memcpy(&Entry->MemberUniqueId, &PlayerState->UniqueID, FUniqueNetIdRepl::Size());
        else if (PlayerState->HasUniqueId())
            memcpy(&Entry->MemberUniqueId, &PlayerState->UniqueId, FUniqueNetIdRepl::Size());

        auto& List = GameState->GameMemberInfoArray;
        auto& Added = List.Members.Add(*Entry, FGameMemberInfo::Size());
        List.MarkItemDirty(Added);

        free(Entry);
    }

    void SetupPlayerState(AFortGameStateAthena* GameState, AFortPlayerStateAthena* PlayerState)
    {
        static int16 NextWorldPlayerId = 0;

        AssignSquad(PlayerState);
        AddToMemberList(GameState, PlayerState);
        PlayerState->WorldPlayerId = NextWorldPlayerId++;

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
            if (auto Notify = PlayerState->GetFunction("OnRep_bHasStartedPlaying"))
                PlayerState->ProcessEvent(Notify, nullptr);
        }

        ReplicateToAll(PlayerState, SimulatedProxy);
        PlayerState->ForceNetUpdate();
    }

    void GiveInventory(AFortPlayerControllerAthena* Controller)
    {
        if (!Controller->HasWorldInventory() || Controller->WorldInventory)
            return;

        const UClass* InventoryClass = nullptr;
        if (Controller->HasWorldInventoryClass())
            InventoryClass = Controller->WorldInventoryClass;
        if (!InventoryClass)
            InventoryClass = FindClass("FortInventory");
        if (!InventoryClass)
            return;

        auto Inventory = (AFortInventory*)UWorld::SpawnActor(InventoryClass, FVector{}, FRotator{}, Controller);
        if (!Inventory)
            return;

        Controller->WorldInventory = Inventory;
        if (Inventory->HasInventoryType())
            Inventory->InventoryType = 0; // the world inventory
    }
}

void AFortGameMode::FinishLoading(AFortPlayerControllerAthena* PC)
{
    auto It = JoinTimes.find(PC);
    if (It == JoinTimes.end())
        return;

    if (UGameplayStatics::GetTimeSeconds(UWorld::GetWorld()) - It->second < 2.0)
        return;

    JoinTimes.erase(It);

    if (PC->HasbHasServerFinishedLoading() && !PC->bHasServerFinishedLoading)
    {
        PC->bHasServerFinishedLoading = true;
        PC->OnRep_bHasServerFinishedLoading();
        PC->ForceNetUpdate();
        printf("Set bHasServerFinishedLoading for %p\n", (void*)PC);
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

    auto GameMode = (AFortGameMode*)Context;

    // The lobby keeps its normal behaviour
    static auto FrontendClass = FindClass("FortGameModeFrontend");
    if (FrontendClass && Context->IsA(FrontendClass))
    {
        *Ret = OriginalReadyToStartMatch(GameMode, Stack);
        return;
    }

    static bool bPrepared = false;
    if (GameMode->HasWarmupRequiredPlayerCount() ? GameMode->WarmupRequiredPlayerCount != 1 : !bPrepared)
    {
        bPrepared = true;
        PrepareServer(GameMode);
        *Ret = false;
        return;
    }

    AFortGameStateAthena* GameState = GameMode->GameState;

    if ((!GameMode->HasbWorldIsReady() || !GameMode->bWorldIsReady) && !MarkWorldReady(GameMode, GameState))
    {
        *Ret = false;
        return;
    }

    if (VersionInfo.EngineVersion >= 4.24 && GameMode->IsA(AFortGameModeAthena::StaticClass()))
        *Ret = EnoughPlayersReady(GameMode, GameState);
    else
        *Ret = OriginalReadyToStartMatch(GameMode, Stack);

    if (!*Ret && GameState && VersionInfo.FortniteVersion >= 11.00)
        HoldWarmup(GameMode, GameState);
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

    AFortPlayerPawnAthena* Pawn = SpawnPawnAt(GameMode, NewPlayer, StartSpot);

    // Try other player starts, but never loop forever: that freezes the server
    for (int Attempt = 0; !Pawn && Attempt < 20; Attempt++)
    {
        AActor* OtherSpot = GameMode->ChoosePlayerStart(NewPlayer);
        if (!OtherSpot)
            break;

        Pawn = SpawnPawnAt(GameMode, NewPlayer, OtherSpot);
    }

    printf(Pawn ? "Spawned a pawn\n" : "Could not spawn a pawn\n");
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

    printf("Player joining\n");

    if (auto PlayerState = NewPlayer->PlayerState)
        SetupPlayerState(GameMode->GameState, PlayerState);

    if (auto World = UWorld::GetWorld())
        JoinTimes[NewPlayer] = UGameplayStatics::GetTimeSeconds(World);

    if (!NewPlayer->HasbHasServerFinishedLoading())
        printf("bHasServerFinishedLoading property not found\n");
    if (NewPlayer->HasbHasClientFinishedLoading())
        NewPlayer->bHasClientFinishedLoading = true;

    ReplicateToAll(NewPlayer, AutonomousProxy);
    NewPlayer->ForceNetUpdate();

    GiveInventory(NewPlayer);

    FUnhooked Unhooked(Stack, (void*)HandleStartingNewPlayer_Original);
    GameMode->HandleStartingNewPlayer(NewPlayer);
}

uint8_t AFortGameMode::PickTeam_Hook(AFortGameMode* GameMode, uint8_t PreferredTeam, AFortPlayerControllerAthena* Controller)
{
    if (!GameMode->HasWarmupRequiredPlayerCount())
        return 0;

    // Fill one squad, then move on to the next team
    const UFortPlaylistAthena* Playlist = GetPlaylist(GameMode->GameState);
    int32 SquadSize = Playlist ? Playlist->MaxSquadSize : 1;
    if (SquadSize < 1)
        SquadSize = 1;

    const uint8_t Team = CurrentTeam;
    if (++PlayersOnCurTeam >= SquadSize)
    {
        PlayersOnCurTeam = 0;
        CurrentTeam++;
    }

    printf("Picked team %d\n", Team);
    return Team;
}

bool AFortGameMode::StartAircraftPhase_Hook(AFortGameMode* GameMode, char Phase)
{
    const bool bStarted = StartAircraftPhase_Original(GameMode, Phase);

    printf("Aircraft phase started\n");
    return bStarted;
}

void AFortGameModeAthena::OnAircraftExitedDropZone_Detour(UObject* Context, FFrame& Stack)
{
    AActor* Aircraft = nullptr;

    Stack.StepCompiledIn(&Aircraft);
    Stack.IncrementCode();

    FUnhooked Unhooked(Stack, (void*)OnAircraftExitedDropZone_Original);
    ((AFortGameModeAthena*)Context)->OnAircraftExitedDropZone(Aircraft);
}
