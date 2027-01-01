#pragma once
#include "../Kyro/Kyro/Public/pch.h"
#include "../Kyro/Kyro/Public/Utils.h"
#include "../FortniteGame/Player/Player.h"
#include <cmath>

// Engine types that replication reads. Layouts and names follow the game.
// Based on Erbium by plooshi (GPL-3.0): https://github.com/plooshi/Erbium

struct FURL
{
    USCRIPTSTRUCT_COMMON_MEMBERS(FURL);

    DEFINE_STRUCT_PROP(Port, int32);
};

// Iris picks a filter for each actor class from these
struct FObjectReplicationBridgeFilterConfig
{
    USCRIPTSTRUCT_COMMON_MEMBERS(FObjectReplicationBridgeFilterConfig);

    DEFINE_STRUCT_PROP(ClassName, FName);
    DEFINE_STRUCT_PROP(DynamicFilterName, FName);
};

class UObjectReplicationBridgeConfig : public UObject
{
public:
    UCLASS_COMMON_MEMBERS(UObjectReplicationBridgeConfig);

    DEFINE_PROP(FilterConfigs, TArray<FObjectReplicationBridgeFilterConfig>);
};

// The link between one actor and one connection
class UActorChannel : public UObject
{
public:
    UCLASS_COMMON_MEMBERS(UActorChannel);

    DEFINE_PROP(Actor, AActor*);

    // Not reflected: it sits a little after Actor
    double& GetRelevantTime()
    {
        static const auto Offset = GetOffset("Actor") + (VersionInfo.EngineVersion >= 5.3 ? 20 : 16);
        return *reinterpret_cast<double*>(__int64(this) + Offset);
    }

    bool IsDormant()
    {
        return DormancyFlags() & (1 << 2);
    }

    bool IsPendingDormancy()
    {
        return DormancyFlags() & (1 << 7);
    }

private:
    uint8_t DormancyFlags()
    {
        static const auto Offset = GetOffset("Connection") + 8;
        return *reinterpret_cast<uint8_t*>(__int64(this) + Offset);
    }
};

class UNetConnection : public UObject
{
public:
    UCLASS_COMMON_MEMBERS(UNetConnection);

    DEFINE_PROP(OwningActor, AActor*);
    DEFINE_PROP(PlayerController, AFortPlayerControllerAthena*);
    DEFINE_PROP(ViewTarget, AActor*);
    DEFINE_PROP(OpenChannels, TArray<UActorChannel*>);
    DEFINE_PROP(Children, TArray<UNetConnection*>); // split screen
};

// What the driver remembers about each networked actor
struct FNetworkObjectInfo
{
    AActor* Actor;
    TWeakObjectPtr<AActor> WeakActor;
    double NextUpdateTime;
    double LastNetReplicateTime;
    float OptimalNetUpdateDelta;
    float LastNetUpdateTime;
    uint32 bPendingNetUpdate : 1;
    uint32 bForceRelevantNextUpdate : 1;
    TSet<TWeakObjectPtr<UNetConnection>> DormantConnections;
    TSet<TWeakObjectPtr<UNetConnection>> RecentlyDormantConnections;
};

// The engine's shared pointer. We only ever read through it
template <class T>
struct TEngineSharedPtr
{
    T* Object;
    void* ReferenceController;

    T* Get() const
    {
        return Object;
    }

    T* operator->() const
    {
        return Object;
    }
};

struct FNetworkObjectList
{
    using FSet = TSet<TEngineSharedPtr<FNetworkObjectInfo>>;

    FSet AllNetworkObjects;
    FSet ActiveNetworkObjects;
    FSet ObjectsDormantOnAllConnections;
    TMap<TWeakObjectPtr<UNetConnection>, int32> NumDormantObjectsPerConnection;
};

// An actor that was destroyed and that clients still have to hear about
struct FActorDestructionInfo
{
    TWeakObjectPtr<class ULevel> Level;
    TWeakObjectPtr<class UObject> ObjOuter;
    struct SDK::FVector DestroyedPosition;
    uint32 NetGUID;
    class FString PathName;
    class SDK::FName StreamingLevelName;
    uint8_t Reason;
    bool bIgnoreDistanceCulling;
};

// A point of view that relevancy is checked from, one for each player on a connection
struct FNetViewer
{
    USCRIPTSTRUCT_COMMON_MEMBERS(FNetViewer);

    DEFINE_STRUCT_PROP(Connection, UNetConnection*);
    DEFINE_STRUCT_PROP(InViewer, AActor*);
    DEFINE_STRUCT_PROP(ViewTarget, AActor*);
    DEFINE_STRUCT_PROP(ViewLocation, FVector);
    DEFINE_STRUCT_PROP(ViewDir, FVector);

    // Allocated at the size the game uses. free() it once the tick is over
    static FNetViewer* Make(UNetConnection* Connection);
};

class UNetDriver : public UObject
{
public:
    UCLASS_COMMON_MEMBERS(UNetDriver);

    DEFINE_PROP(NetDriverName, FName);
    DEFINE_PROP(World, UWorld*);
    DEFINE_PROP(WorldPackage, UObject*);
    DEFINE_PROP(ReplicationDriver, UObject*);
    DEFINE_PROP(ClientConnections, TArray<UNetConnection*>);
    DEFINE_PROP(NetServerMaxTickRate, int32);
    DEFINE_PROP(RelevantTimeout, float);

    // Seconds on the driver's clock. Builds that don't expose Time keep it, as a double, just before bNoTimeouts
    double GetTime()
    {
        static const auto TimeOffset = GetOffset("Time");
        if (TimeOffset != -1)
            return *reinterpret_cast<float*>(__int64(this) + TimeOffset);

        static const auto HiddenOffset = GetOffset("bNoTimeouts") - 9;
        return *reinterpret_cast<double*>(__int64(this) + HiddenOffset);
    }

    // One of these three is hooked over TickFlush, depending on the version
    KYRO_HOOK(void, TickFlush, UNetDriver*, float);
    static void TickFlushRepGraph(UNetDriver*, float);
    static void TickFlushIris(UNetDriver*, float);

    KYRO_POSTLOAD_HOOKS;
};
