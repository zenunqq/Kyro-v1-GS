#pragma once
#include "pch.h"

uint64 FindGIsClient();
uint64 FindGIsServer();
uint64 FindGetNetMode();
uint64 FindGetWorldContext();
uint64 FindCreateNetDriver();
uint64 FindCreateNetDriverWorldContext();
uint64 FindInitListen();
uint64 FindSetWorld();
uint64 FindTickFlush();
uint64 FindSendRequestNow();
uint64 FindGetMaxTickRate();
uint64 FindEncryptionPatch();
uint64 FindGameSessionPatch();
uint64 FindFinishWorldInitialization();
uint64 FindPickTeam();
uint64 FindStartAircraftPhase();
uint64_t FindServerReplicateActors();
uint64_t FindSendClientAdjustment();
uint64 FindUpdateIrisReplicationViews();
uint64 FindPreSendUpdate();
uint64 FindCreateChannel();
uint64 FindSetChannelActor();
uint64 FindReplicateActor();
int32_t FindIsNetRelevantForVft();
uint64_t FindCallPreReplication();
uint64 FindCloseActorChannel();
uint64 FindStartBecomingDormant();
uint64 FindClientHasInitializedLevelFor();
uint64 FindSetChannelActorForDestroy();
uint64 FindSendDestructionInfo();
uint64_t FindIsNetReady();
uint64 FindFlushDormancy();
uint64_t FindGetPlayerViewPoint();

inline std::vector<uint64_t> NullFuncs = {};
inline std::vector<uint64_t> RetTrueFuncs = {};
void FindNullsAndRetTrues();

template <typename T>
T* FindCVar(const wchar_t* Name)
{
    auto Ref = Memcury::Scanner::FindStringRef(Name);
    if (!Ref.IsValid())
        return nullptr;

    uint8_t* RefPtr = (uint8_t*)Ref.Get();
    uint8_t* Function = nullptr;

    for (int i = 0; i < 2000 && !Function; i++)
    {
        uint8_t* P = RefPtr - i;
        if (P[0] == 0x48 && (P[1] == 0x83 || P[1] == 0x81) && P[2] == 0xEC)
            Function = P;
    }

    if (!Function)
        return nullptr;

    for (int i = 0; i < 2000; i++)
    {
        uint8_t* P = Function + i;
        if (P[0] == 0x4C && P[1] == 0x8D && P[2] == 0x05)
            return Memcury::Scanner(P).RelativeOffset(3).GetAs<T*>();
    }

    return nullptr;
}
