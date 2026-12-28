#pragma once
#include "../../Kyro/Kyro/Public/pch.h"
#include "../../Kyro/Kyro/Public/Utils.h"
#include "../../Kyro/Kyro/Public/Offsets.h"
#include "../../Engine/Replication.h"
#include "../Player/Player.h"

class UFortPlaylistAthena : public UObject
{
public:
    UCLASS_COMMON_MEMBERS(UFortPlaylistAthena);

    DEFINE_PROP(PlaylistId, int32);
    DEFINE_PROP(PlaylistName, FName);
    DEFINE_PROP(MaxPlayers, int32);
    DEFINE_PROP(MaxSquadSize, int32);
};

struct FPlaylistPropertyArray : public FFastArraySerializer
{
public:
    USCRIPTSTRUCT_COMMON_MEMBERS(FPlaylistPropertyArray);

    DEFINE_STRUCT_PROP(PlaylistReplicationKey, int32);
    DEFINE_STRUCT_PROP(BasePlaylist, const UFortPlaylistAthena*);
    DEFINE_STRUCT_PROP(OverridePlaylist, const UFortPlaylistAthena*);
};

class AFortGameSession : public AActor
{
public:
    UCLASS_COMMON_MEMBERS(AFortGameSession);

    DEFINE_PROP(MaxPlayers, int32);
};

class AFortVolumeManager : public AActor
{
public:
    UCLASS_COMMON_MEMBERS(AFortVolumeManager);

    DEFINE_BITFIELD_PROP(bInSpawningStartup);
};

struct FGameMemberInfo : public FFastArraySerializerItem
{
public:
    USCRIPTSTRUCT_COMMON_MEMBERS(FGameMemberInfo);

    DEFINE_STRUCT_PROP(TeamIndex, uint8_t);
    DEFINE_STRUCT_PROP(SquadId, uint8_t);
    DEFINE_STRUCT_PROP(MemberUniqueId, FUniqueNetIdRepl);
};

struct FGameMemberInfoArray : public FFastArraySerializer
{
public:
    USCRIPTSTRUCT_COMMON_MEMBERS(FGameMemberInfoArray);

    DEFINE_STRUCT_PROP(Members, TArray<FGameMemberInfo>);
};

class AFortGameStateAthena : public AActor
{
public:
    UCLASS_COMMON_MEMBERS(AFortGameStateAthena);

    DEFINE_PROP(CurrentPlaylistInfo, FPlaylistPropertyArray);
    DEFINE_PROP(CurrentPlaylistData, const UFortPlaylistAthena*);
    DEFINE_PROP(GameMemberInfoArray, FGameMemberInfoArray);
    DEFINE_PROP(WarmupCountdownStartTime, float);
    DEFINE_PROP(WarmupCountdownEndTime, float);
    DEFINE_PROP(bPlaylistDataIsLoaded, bool);
    DEFINE_PROP(bReplicatedHasBegunPlay, bool);
    DEFINE_PROP(VolumeManager, AFortVolumeManager*);
    DEFINE_BITFIELD_PROP(bInSpawningStartup);
    DEFINE_FUNC(OnRep_CurrentPlaylistInfo, void);
    DEFINE_FUNC(OnRep_CurrentPlaylistData, void);
};

class AFortGameMode : public AActor
{
public:
    static inline uint8_t CurrentTeam = 3;
    static inline uint8_t PlayersOnCurTeam = 0;

    UCLASS_COMMON_MEMBERS(AFortGameMode);

    DEFINE_PROP(WarmupRequiredPlayerCount, int32);
    DEFINE_PROP(GameSession, AFortGameSession*);
    DEFINE_PROP(GameState, AFortGameStateAthena*);
    DEFINE_PROP(CurrentPlaylistId, int32);
    DEFINE_PROP(CurrentPlaylistName, FName);
    DEFINE_PROP(bEnableReplicationGraph, bool);
    DEFINE_PROP(DefaultPawnClass, UClass*);
    DEFINE_PROP(PlayerControllerClass, UClass*);
    DEFINE_BITFIELD_PROP(bWorldIsReady);
    DEFINE_PROP(MatchState, FName);
    DEFINE_PROP(WarmupCountdownDuration, float);
    DEFINE_PROP(WarmupEarlyCountdownDuration, float);

    DEFINE_FUNC(ReadyToStartMatch, bool);
    DEFINE_FUNC(ChoosePlayerStart, AActor*);
    DEFINE_FUNC(GetDefaultPawnClassForController, const UClass*);
    DEFINE_FUNC(HandleStartingNewPlayer, void);
    DEFINE_FUNC(RestartPlayer, void);

    using SpawnDefaultPawnFor_t = void (*)(UObject*, FFrame&, AActor**);
    using HandleStartingNewPlayer_t = void (*)(UObject*, FFrame&);
    using PickTeam_t = uint8_t (*)(AFortGameMode*, uint8_t, AFortPlayerControllerAthena*);
    using StartAircraftPhase_t = bool (*)(AFortGameMode*, char);

    // Called every server tick for each connected player
    static void FinishLoading(AFortPlayerControllerAthena*);

    static inline void (*ReadyToStartMatch_Original)(UObject*, FFrame&, bool*) = nullptr;
    static void ReadyToStartMatch_Detour(UObject*, FFrame&, bool*);

    static inline SpawnDefaultPawnFor_t SpawnDefaultPawnFor_Original = nullptr;
    static void SpawnDefaultPawnFor_Detour(UObject*, FFrame&, AActor**);

    static inline HandleStartingNewPlayer_t HandleStartingNewPlayer_Original = nullptr;
    static void HandleStartingNewPlayer_Detour(UObject*, FFrame&);

    static inline PickTeam_t PickTeam_Original = nullptr;
    static uint8_t PickTeam_Hook(AFortGameMode*, uint8_t, AFortPlayerControllerAthena*);

    static inline StartAircraftPhase_t StartAircraftPhase_Original = nullptr;
    static bool StartAircraftPhase_Hook(AFortGameMode*, char);

    KYRO_HOOKS;
    KYRO_POSTLOAD_HOOKS;
};

class AFortGameModeAthena : public AFortGameMode
{
public:
    UCLASS_COMMON_MEMBERS(AFortGameModeAthena);

    DEFINE_FUNC(OnAircraftExitedDropZone, void);

    static inline void (*OnAircraftExitedDropZone_Original)(UObject*, FFrame&) = nullptr;
    static void OnAircraftExitedDropZone_Detour(UObject*, FFrame&);
};
