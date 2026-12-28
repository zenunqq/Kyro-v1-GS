#pragma once
#include "../../Kyro/Kyro/Public/pch.h"
#include "../../Kyro/Kyro/Public/Utils.h"
#include "../../Kyro/Kyro/Public/Offsets.h"

struct FUniqueNetIdRepl
{
    USCRIPTSTRUCT_COMMON_MEMBERS(FUniqueNetIdRepl);
};

class AFortInventory : public AActor
{
public:
    UCLASS_COMMON_MEMBERS(AFortInventory);

    DEFINE_PROP(InventoryType, uint8_t);
};

class AFortPlayerStateAthena : public AActor
{
public:
    UCLASS_COMMON_MEMBERS(AFortPlayerStateAthena);

    DEFINE_PROP(TeamIndex, uint8_t);
    DEFINE_PROP(SquadId, uint8_t);
    DEFINE_PROP(WorldPlayerId, int16);
    DEFINE_PROP(Kills, int32);
    DEFINE_PROP(Place, int32);
    DEFINE_PROP(UniqueId, FUniqueNetIdRepl);
    DEFINE_PROP(UniqueID, FUniqueNetIdRepl);
    DEFINE_BITFIELD_PROP(bIsSpectator);
    DEFINE_BITFIELD_PROP(bHasFinishedLoading);
    DEFINE_BITFIELD_PROP(bHasStartedPlaying);
    DEFINE_FUNC(OnRep_SquadId, void);
    DEFINE_FUNC(OnRep_bHasStartedPlaying, void);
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
    DEFINE_PROP(StateName, FName);
    DEFINE_PROP(WorldInventory, AFortInventory*);
    DEFINE_PROP(WorldInventoryClass, UClass*);
    DEFINE_BITFIELD_PROP(bReadyToStartMatch);
    DEFINE_BITFIELD_PROP(bHasServerFinishedLoading);
    DEFINE_BITFIELD_PROP(bHasClientFinishedLoading);
    DEFINE_FUNC(OnRep_bHasServerFinishedLoading, void);

    DEFINE_FUNC(SetControlRotation, void);
    DEFINE_FUNC(GetViewTarget, AActor*);
    DEFINE_FUNC(UnPossess, void);

    static inline void (*AcknowledgePossession_Original)(UObject*, FFrame&) = nullptr;
    static void AcknowledgePossession(UObject*, FFrame&);

    KYRO_UHOOK(AttemptAircraftJump);
    KYRO_HOOK(void, GetPlayerViewPoint, AFortPlayerControllerAthena*, FVector&, FRotator&);

    KYRO_POSTLOAD_HOOKS;
};
