#pragma once
#include "pch.h"

// Each Find returns the address of what it is named after, or 0 if this build's wasn't found

// Engine
uint64_t FindGIsClient();
uint64_t FindGIsServer();
uint64_t FindGetNetMode();
uint64_t FindGetWorldContext();
uint64_t FindCreateNetDriver();
uint64_t FindCreateNetDriverWorldContext();
uint64_t FindInitListen();
uint64_t FindSetWorld();
uint64_t FindTickFlush();
uint64_t FindSendRequestNow();
uint64_t FindGetMaxTickRate();
uint64_t FindEncryptionPatch();

// Match
uint64_t FindGameSessionPatch();
uint64_t FindFinishWorldInitialization();
uint64_t FindPickTeam();
uint64_t FindStartAircraftPhase();
uint64_t FindGetPlayerViewPoint();

// Replication
uint64_t FindServerReplicateActors();
uint64_t FindSendClientAdjustment();
uint64_t FindUpdateIrisReplicationViews();
uint64_t FindPreSendUpdate();
uint64_t FindCreateChannel();
uint64_t FindSetChannelActor();
uint64_t FindReplicateActor();
int32_t FindIsNetRelevantForVft(); // a vtable index rather than an address
uint64_t FindCallPreReplication();
uint64_t FindCloseActorChannel();
uint64_t FindStartBecomingDormant();
uint64_t FindClientHasInitializedLevelFor();
uint64_t FindSetChannelActorForDestroy();
uint64_t FindSendDestructionInfo();
uint64_t FindIsNetReady();
uint64_t FindFlushDormancy();

// Functions to patch out, filled by FindNullsAndRetTrues
inline std::vector<uint64_t> NullFuncs = {};
inline std::vector<uint64_t> RetTrueFuncs = {};
void FindNullsAndRetTrues();

// Where a console variable keeps its value
uint64_t FindCVarAddress(const wchar_t* Name);

template <typename T>
T* FindCVar(const wchar_t* Name)
{
    return reinterpret_cast<T*>(FindCVarAddress(Name));
}
