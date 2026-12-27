#pragma once
#include "../../Kyro/Kyro/Public/pch.h"
#include "../../Kyro/Kyro/Public/Utils.h"
#include "../../Kyro/Kyro/Public/Offsets.h"
#include "../../Engine/Replication.h"

class UFortPlaylistAthena : public UObject
{
public:
    UCLASS_COMMON_MEMBERS(UFortPlaylistAthena);

    DEFINE_PROP(PlaylistId, int32);
    DEFINE_PROP(PlaylistName, FName);
    DEFINE_PROP(MaxPlayers, int32);
    DEFINE_PROP(MaxSquadSize, int32);
};

class AFortGameStateAthena : public AActor
{
public:
    UCLASS_COMMON_MEMBERS(AFortGameStateAthena);

    DEFINE_PROP(CurrentPlaylistData, const UFortPlaylistAthena*);
    DEFINE_FUNC(OnRep_CurrentPlaylistData, void);
};

class AFortGameMode : public AActor
{
public:
    UCLASS_COMMON_MEMBERS(AFortGameMode);

    DEFINE_PROP(WarmupRequiredPlayerCount, int32);
    DEFINE_PROP(GameSession, UObject*);
    DEFINE_PROP(GameState, AFortGameStateAthena*);
    DEFINE_PROP(CurrentPlaylistId, int32);
    DEFINE_PROP(CurrentPlaylistName, FName);
    DEFINE_PROP(bEnableReplicationGraph, bool);
    DEFINE_PROP(DefaultPawnClass, const UClass*);
    DEFINE_PROP(PlayerControllerClass, const UClass*);

    DEFINE_FUNC(ReadyToStartMatch, bool);

    static inline void (*ReadyToStartMatch_Original)(UObject*, FFrame&, bool*) = nullptr;
    static void ReadyToStartMatch_Detour(UObject*, FFrame&, bool*);

    KYRO_HOOKS;
    KYRO_POSTLOAD_HOOKS;
};

class AFortGameModeAthena : public AFortGameMode
{
public:
    UCLASS_COMMON_MEMBERS(AFortGameModeAthena);
};
