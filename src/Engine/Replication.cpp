#include "pch.h"
#include "Replication.h"
#include "../Kyro/Kyro/Public/Offsets.h"

void UNetDriver::TickFlush(UNetDriver* Driver, float DeltaSeconds)
{
    TickFlush_Prev(Driver, DeltaSeconds);
}

void UNetDriver::PostLoadHook()
{
    Hooking::Hook(FindTickFlush(), (void*)&UNetDriver::TickFlush, TickFlush_Prev);
}
