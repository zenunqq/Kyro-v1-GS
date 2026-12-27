#pragma once
#include "../Kyro/Kyro/Public/pch.h"
#include "../Kyro/Kyro/Public/Utils.h"

struct FURL
{
public:
    USCRIPTSTRUCT_COMMON_MEMBERS(FURL);
    DEFINE_STRUCT_PROP(Port, int32);
};

class UNetConnection : public UObject
{
public:
    UCLASS_COMMON_MEMBERS(UNetConnection);
};

class UNetDriver : public UObject
{
public:
    UCLASS_COMMON_MEMBERS(UNetDriver);

    DEFINE_PROP(NetDriverName, FName);
    DEFINE_PROP(World, UWorld*);
    DEFINE_PROP(ReplicationDriver, UObject*);
    DEFINE_PROP(ClientConnections, TArray<UNetConnection*>);
    DEFINE_PROP(NetServerMaxTickRate, int32);

    KYRO_HOOK(void, TickFlush, UNetDriver*, float);

    KYRO_POSTLOAD_HOOKS;
};
