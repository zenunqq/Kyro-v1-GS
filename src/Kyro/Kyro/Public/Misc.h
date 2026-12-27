#pragma once
#include "pch.h"
#include "Utils.h"

class Misc
{
public:
    static inline bool bHookedAll = false;

    static int NetMode();
    static float MaxTickRate(UEngine* Engine, float DeltaSeconds, bool bSmooth);
    static void* SendRequest(void* Self, void* Request, int Flag);

    KYRO_HOOKS;
};
