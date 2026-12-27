#include "pch.h"
#include "../Public/Misc.h"
#include "../Public/Offsets.h"
#include "../Public/Options.h"

static float (*MaxTickRate_Original)(UEngine*, float, bool) = nullptr;
static void* (*SendRequest_Original)(void*, void*, int) = nullptr;

int Misc::NetMode()
{
    return 1;
}

float Misc::MaxTickRate(UEngine* Engine, float DeltaSeconds, bool bSmooth)
{
    return static_cast<float>(Config::TickRate);
}

void* Misc::SendRequest(void* Self, void* Request, int)
{
    if (VersionInfo.EngineVersion < 4.23)
    {
        const __int64 FlagOffset = VersionInfo.FortniteVersion >= 4.2 ? 0x28 : 0x60;
        *reinterpret_cast<int*>(reinterpret_cast<__int64>(Request) + FlagOffset) = 3;
    }

    return SendRequest_Original(Self, Request, 3);
}

void Misc::Hook()
{
    Hooking::Hook(FindGetNetMode(), (void*)&Misc::NetMode);
    Hooking::Hook(FindSendRequestNow(), (void*)&Misc::SendRequest, SendRequest_Original);
    Hooking::Hook(FindGetMaxTickRate(), (void*)&Misc::MaxTickRate, MaxTickRate_Original);
}
