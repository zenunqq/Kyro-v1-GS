#pragma once
#include "../../Kyro/Kyro/Public/pch.h"
#include "../../Kyro/Kyro/Public/Utils.h"
#include "../../Kyro/Kyro/Public/Offsets.h"

class AFortPlayerStateAthena : public AActor
{
public:
    UCLASS_COMMON_MEMBERS(AFortPlayerStateAthena);

    DEFINE_PROP(TeamIndex, uint8_t);
    DEFINE_PROP(SquadId, uint8_t);
    DEFINE_PROP(WorldPlayerId, int16);
    DEFINE_PROP(Kills, int32);
    DEFINE_PROP(Place, int32);
};

class AFortPlayerPawnAthena : public AActor
{
public:
    UCLASS_COMMON_MEMBERS(AFortPlayerPawnAthena);
};

class AFortPlayerControllerAthena : public AActor
{
public:
    UCLASS_COMMON_MEMBERS(AFortPlayerControllerAthena);

    DEFINE_PROP(Pawn, AFortPlayerPawnAthena*);
    DEFINE_PROP(MyFortPawn, AFortPlayerPawnAthena*);
    DEFINE_PROP(PlayerState, AFortPlayerStateAthena*);
    DEFINE_PROP(AcknowledgedPawn, AActor*);

    static inline void (*AcknowledgePossession_Original)(UObject*, FFrame&) = nullptr;
    static void AcknowledgePossession(UObject*, FFrame&);

    KYRO_UHOOK(AttemptAircraftJump);

    KYRO_POSTLOAD_HOOKS;
};
