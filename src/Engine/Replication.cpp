#include "pch.h"
#include "Replication.h"
#include "../Kyro/Kyro/Public/Offsets.h"
#include "../Kyro/Kyro/Public/Options.h"
#include "../FortniteGame/World/FortGameMode.h"
#include <cmath>
#include <limits>

// A client build never sends actors to anyone by itself, so the server does it from TickFlush.
// Based on Erbium by plooshi (GPL-3.0): https://github.com/plooshi/Erbium

namespace
{
    // The engine's parameter block for Iris
    enum class EReplicationSystemSendPass : unsigned
    {
        Invalid,
        PostTickDispatch,
        TickFlush,
    };

    struct FSendUpdateParams
    {
        EReplicationSystemSendPass SendPass = EReplicationSystemSendPass::TickFlush;
        float DeltaSeconds = 0.f;
    };

    // Engine functions, bound in PostLoadHook. Which ones get used depends on the version
    struct FEngineCalls
    {
        void (*ReplicateGraph)(UObject*, float);
        void (*UpdateIrisViews)(UNetDriver*);
        void (*PreSendUpdate)(UObject*, FSendUpdateParams&);
        void (*SendClientAdjustment)(AFortPlayerControllerAthena*);
        uint64_t CreateChannel; // its signature changed in 20
        void (*SetChannelActor)(UActorChannel*, AActor*, uint8_t);
        int32 (*ReplicateActor)(UActorChannel*);
        void (*CallPreReplication)(AActor*, UNetDriver*);
        void (*CloseActorChannel)(UActorChannel*, uint8_t);
        int32 (*StartBecomingDormant)(UActorChannel*);
        void (*SetChannelActorForDestroy)(UActorChannel*, FActorDestructionInfo*);
        void (*SendDestructionInfo)(UNetDriver*, UNetConnection*, FActorDestructionInfo*);
        int32 (*IsNetReady)(UNetConnection*, bool);
        bool (*ClientHasInitializedLevelFor)(const UNetConnection*, const UObject*);
        void (*FlushDormancy)(UNetConnection*, AActor*);
        void (*GetActorLocation)(AActor*, FFrame&, FVector*);
    };

    FEngineCalls Calls{};

    template <typename T>
    void Bind(T& Function, uint64_t Address)
    {
        Function = reinterpret_cast<T>(Address);
    }

    // Engine members that reflection doesn't list, so they are kept per version
    struct FDriverLayout
    {
        uint32_t NetworkObjects, ReplicationFrame; // both in UNetDriver
    };

    struct FDestroyedLayout
    {
        uint32_t InDriver, InConnection; // destroyed actor map, and each client's pending GUIDs
    };

    FDriverLayout DriverMembers{};
    FDestroyedLayout DestroyedMembers{};
    uint32_t ClientWorldPackageName = 0; // in UNetConnection

    FDriverLayout DriverLayoutForBuild()
    {
        const double Engine = VersionInfo.EngineVersion;
        const double Version = VersionInfo.FortniteVersion;
        const int Season = static_cast<int>(std::floor(Version));

        if (Engine == 4.16)
            return { 0x3f8, 0x288 };
        if (Engine == 4.19)
            return { 0x490, 0x2c8 };
        if (Version >= 2.5 && Version <= 3.1)
            return { Version == 3.1 ? 0x4F8u : 0x4F0u, 0x328 };
        if (Version <= 3.3)
            return { Version == 3.3 ? 0x508u : 0x500u, 0x330 };
        if (Version >= 20.40 && Version <= 22)
            return { 0x6b8, 0x3d8 };
        if (Season == 20)
            return { 0x6c8, 0x3e0 };
        if (Season == 22)
            return { 0x708, 0x428 };
        if (Version >= 23 && Version < 24.30)
            return { Version < 24 ? 0x720u : 0x730u, Version == 24.20 ? 0x438u : 0x440u };
        if (Version >= 24.30 && Version < 28)
            return Version < 25.11 ? FDriverLayout{ 0x738, 0x440 } : FDriverLayout{ 0x750, 0x458 };
        if (Version >= 28)
            return { 0x760, 0x468 };

        return { 0, 0 };
    }

    uint32_t ClientWorldPackageNameForBuild()
    {
        const double Version = VersionInfo.FortniteVersion;

        if (Version <= 1.72 && Version != 1.1 && Version != 1.11)
            return 0x336A8;
        if (Version == 1.8 || Version == 1.81 || Version == 1.82 || Version == 1.9)
            return 0x33788;
        if (Version == 1.10)
            return 0x337A8;
        if (Version == 1.11)
            return 0x337B8;
        if (Version >= 2.2 && Version <= 2.4)
            return 0xA17A8;
        if (Version == 2.42 || Version == 2.5)
            return 0x17F8;
        if (Version == 3.1)
            return 0x1818;
        if (Version == 3.2)
            return 0x1820;
        if (Version == 3.3)
            return 0x1828;
        if (Version > 23.20 && Version < 24)
            return 0x17D0;
        if (Version >= 23 && Version <= 23.20)
            return 0x1780;
        if (Version >= 22.10 && Version < 23)
            return 0x1730;
        if (Version == 22)
            return 0x1740;
        if (Version >= 28)
            return 0x1828;
        if (Version >= 25.30)
            return 0x1820;
        if (VersionInfo.EngineVersion == 5.2)
            return 0x1818;
        if (Version >= 24)
            return 0x1820;
        if (Version >= 21.20)
            return 0x1708;
        if (Version >= 20.20)
            return 0x16b8;
        if (Version >= 20)
            return 0x1698;

        return 0;
    }

    FDestroyedLayout DestroyedLayoutForBuild()
    {
        const double Version = VersionInfo.FortniteVersion;

        if (Version >= 25.10)
        {
            if (Version >= 28)
                return { 0x328, 0x14b8 };

            return { 0x318, Version < 25.30 ? 0x14a8u : 0x14b0u };
        }
        if (Version >= 23)
        {
            const bool bEarly24 = std::floor(Version) == 24 && Version < 24.30;
            return { bEarly24 ? 0x2f8u : 0x300u, VersionInfo.EngineVersion == 5.2 ? 0x14a8u : 0x14b0u };
        }
        if (Version >= 22)
            return { 0x2e8, Version >= 22.10 ? 0x14b0u : 0x14c0u };
        if (Version >= 20.40)
            return { 0x2e8, 0x1488 };
        if (Version >= 20)
            return { 0x2f0, Version >= 20.20 ? 0x1488u : 0x1468u };

        return { 0, 0 };
    }

    bool IsStartupActor(AActor* Actor)
    {
        return Actor->HasbNetStartup() ? Actor->bNetStartup : false;
    }

    // Gone, on its way out, or not something clients get
    bool NeverNeedsSending(AActor* Actor)
    {
        const auto ItemFlags = TUObjectArray::GetItemByIndex(Actor->Index)->Flags;

        return Actor->bActorIsBeingDestroyed || (ItemFlags & ((1 << 29) | (1 << 21))) || Actor->RemoteRole == 0 ||
               (IsStartupActor(Actor) && Actor->NetDormancy == 4);
    }

    UActorChannel* ChannelFor(UNetConnection* Connection, AActor* Actor)
    {
        for (auto& Channel : Connection->OpenChannels)
            if (Channel->Class == UActorChannel::StaticClass() && Channel->Actor == Actor)
                return Channel;

        return nullptr;
    }

    // Whether the client has loaded the actor's level. Its own controller always counts
    bool ClientCanSee(const UNetDriver* Driver, const AActor* Actor, UNetConnection* Connection)
    {
        if (Actor == Connection->PlayerController)
            return true;

        if (!Driver->WorldPackage)
            return false;

        if (ClientWorldPackageName)
        {
            const FName& Loaded = *reinterpret_cast<FName*>(__int64(Connection) + ClientWorldPackageName);
            if (Loaded != Driver->WorldPackage->Name)
                return false;
        }

        return !Calls.ClientHasInitializedLevelFor || Calls.ClientHasInitializedLevelFor(Connection, Actor);
    }

    bool IsRelevantToAny(const AActor* Actor, const std::vector<FNetViewer*>& Viewers)
    {
        const int Slot = FindIsNetRelevantForVft();
        if (!Slot)
            return true;

        using FIsNetRelevantFor = bool (*)(const AActor*, const AActor*, const AActor*, const FVector&);
        const auto IsNetRelevantFor = reinterpret_cast<FIsNetRelevantFor>(Actor->Vft[Slot]);

        for (FNetViewer* Viewer : Viewers)
            if (Viewer && IsNetRelevantFor(Actor, Viewer->InViewer, Viewer->ViewTarget, Viewer->ViewLocation))
                return true;

        return false;
    }

    // For owner-only actors: which of these players owns it, if any
    UNetConnection* OwningConnection(const AActor* Actor, const std::vector<FNetViewer*>& Viewers, bool& bOutMissingViewTarget)
    {
        bOutMissingViewTarget = false;

        const int Slot = FindIsNetRelevantForVft();
        if (!Slot)
            return Viewers[0]->Connection;

        // Both virtuals sit a fixed distance after IsNetRelevantFor
        using FIsRelevancyOwnerFor = bool (*)(const AActor*, const AActor*, const AActor*, const AActor*);
        using FGetNetOwner = const AActor* (*)(const AActor*);
        const auto IsRelevancyOwnerFor = reinterpret_cast<FIsRelevancyOwnerFor>(Actor->Vft[Slot + 2]);
        const auto GetNetOwner = reinterpret_cast<FGetNetOwner>(Actor->Vft[Slot + (VersionInfo.EngineVersion >= 4.19 ? 6 : 5)]);

        const AActor* Owner = GetNetOwner(Actor);

        for (FNetViewer* Viewer : Viewers)
        {
            UNetConnection* Connection = Viewer->Connection;
            auto Controller = Connection->PlayerController;

            if (!Connection->ViewTarget)
                bOutMissingViewTarget = true;

            if (Owner == Controller || (Controller && Owner == Controller->Pawn) ||
                (Connection->ViewTarget && IsRelevancyOwnerFor(Connection->ViewTarget, Actor, Owner, Connection->OwningActor)))
                return Connection;
        }

        return nullptr;
    }

    // Something to send to one connection this tick. Lowest priority value goes first
    struct FQueuedActor
    {
        FNetworkObjectInfo* Info;
        UActorChannel* Channel;
        float Priority;
        bool bRelevant;
        bool bClientCanSee;

        bool operator<(const FQueuedActor& Other) const
        {
            return Priority < Other.Priority;
        }
    };

    struct FConnectionWork
    {
        UNetConnection* Connection;
        std::vector<FNetViewer*> Viewers; // the player, then any split screen players
        std::vector<FQueuedActor> Queue;
    };

    // Points every connection at what it is looking at and lists the ones that can be sent to
    std::vector<FConnectionWork> CollectConnections(UNetDriver* Driver)
    {
        std::vector<FConnectionWork> Work;

        for (auto& Connection : Driver->ClientConnections)
        {
            AActor* Owner = Connection->OwningActor;
            if (!Owner)
            {
                Connection->ViewTarget = nullptr;
                for (auto& Child : Connection->Children)
                    Child->ViewTarget = nullptr;
                continue;
            }

            AActor* Target = nullptr;
            if (auto Controller = Connection->PlayerController)
                Target = Controller->GetViewTarget();
            Connection->ViewTarget = Target ? Target : Owner;

            FConnectionWork& Entry = Work.emplace_back();
            Entry.Connection = Connection;
            Entry.Viewers.push_back(FNetViewer::Make(Connection));

            for (auto& Child : Connection->Children)
            {
                if (auto Controller = Child->PlayerController)
                {
                    Child->ViewTarget = Controller->GetViewTarget();
                    Entry.Viewers.push_back(FNetViewer::Make(Child));
                }
                else
                    Child->ViewTarget = nullptr;
            }
        }

        return Work;
    }

    // Too far from everyone on this connection to be worth sending
    bool OutOfRange(AActor* Actor, const std::vector<FNetViewer*>& Viewers, FFrame& Stack)
    {
        FVector Location;
        Calls.GetActorLocation(Actor, Stack, &Location);

        for (FNetViewer* Viewer : Viewers)
            if (!((Location - Viewer->ViewLocation).SizeSquared() > Actor->NetCullDistanceSquared))
                return false;

        return true;
    }

    // Decides what happens between one actor and one connection. Returns true if anyone wants it
    bool ConsiderActor(UNetDriver* Driver, FNetworkObjectInfo* Info, FConnectionWork& Work, FFrame& Stack)
    {
        AActor* Actor = Info->Actor;
        UNetConnection* Connection = Work.Connection;
        UActorChannel* Channel = ChannelFor(Connection, Actor);
        const bool bClientCanSee = ClientCanSee(Driver, Actor, Connection);

        if (!Channel && (!bClientCanSee || !IsRelevantToAny(Actor, Work.Viewers)))
            return false;

        bool bDistanceCulls = !Actor->bAlwaysRelevant && !Actor->bTearOff;

        if (Actor->bOnlyRelevantToOwner)
        {
            bDistanceCulls = false;

            bool bMissingViewTarget = false;
            if (!OwningConnection(Actor, Work.Viewers, bMissingViewTarget))
            {
                // Not theirs any more. Close the channel once it has been stale long enough
                if (!bMissingViewTarget && Channel && Driver->GetTime() - Channel->GetRelevantTime() >= Driver->RelevantTimeout &&
                    Calls.CloseActorChannel)
                    Calls.CloseActorChannel(Channel, 3);

                return false;
            }
        }
        else if (VersionInfo.FortniteVersion >= 20) // dormancy misbehaves on older builds
        {
            if (Info->DormantConnections.Contains(Connection))
                return false;

            if (Actor->GetNetDormancy() > 1 && Channel && !Channel->IsPendingDormancy() && !Channel->IsDormant() && Calls.StartBecomingDormant)
                Calls.StartBecomingDormant(Channel);
        }

        const bool bRelevant = bClientCanSee && !Actor->bTearOff && (!Channel || Driver->GetTime() - Channel->GetRelevantTime() > 1.0) &&
                               IsRelevantToAny(Actor, Work.Viewers);
        const bool bStillFresh = bRelevant || (Channel && Driver->GetTime() - Channel->GetRelevantTime() < Driver->RelevantTimeout);

        if (!bStillFresh)
        {
            if (Channel && (Actor->bTearOff || !bClientCanSee || !IsStartupActor(Actor)) && Calls.CloseActorChannel)
                Calls.CloseActorChannel(Channel, Actor->bTearOff ? 4 : 3);

            return false;
        }

        if (Channel && !Channel->Actor)
            return false;

        bool bIsViewer = false, bIsViewed = false;
        for (FNetViewer* Viewer : Work.Viewers)
        {
            bIsViewer |= Actor == Viewer->InViewer;
            bIsViewed |= Actor == Viewer->ViewTarget;
        }

        // Still wanted, just not queued for this connection
        if (bDistanceCulls && bIsViewer && Actor->RootComponent && OutOfRange(Actor, Work.Viewers, Stack))
            return true;

        float Priority = Actor->NetDormancy > 1 ? -1.5f : 0.f;

        // The player's own controller and whatever they're looking at go first
        if (bIsViewer || bIsViewed)
            Priority = -(std::numeric_limits<float>::max)();

        Work.Queue.push_back({ Info, Channel, Priority, bRelevant, bClientCanSee });
        return true;
    }

    UActorChannel* OpenChannelByName(UNetConnection* Connection)
    {
        static FName ActorName = FName(L"Actor");

        using FCreateByName = UActorChannel* (*)(UNetConnection*, FName*, uint8_t, int);
        return reinterpret_cast<FCreateByName>(Calls.CreateChannel)(Connection, &ActorName, 2, -1);
    }

    UActorChannel* OpenChannel(UNetConnection* Connection)
    {
        if (VersionInfo.FortniteVersion >= 20)
            return OpenChannelByName(Connection);

        using FCreateByType = UActorChannel* (*)(UNetConnection*, int, bool, int32_t);
        return reinterpret_cast<FCreateByType>(Calls.CreateChannel)(Connection, 2, true, -1);
    }

    // Tells a client about actors destroyed before it ever saw them. GUIDs are 64 bit from 5.3
    template <typename TGuid>
    void SendDestroyedActors(UNetDriver* Driver, UNetConnection* Connection)
    {
        auto& Destructions = *reinterpret_cast<TMap<TGuid, FActorDestructionInfo*>*>(__int64(Driver) + DestroyedMembers.InDriver);
        auto& Pending = *reinterpret_cast<TSet<TGuid>*>(__int64(Connection) + DestroyedMembers.InConnection);

        for (auto& Guid : Pending)
        {
            auto Found = Destructions.Search([&](TGuid& Key, FActorDestructionInfo*&) { return Key == Guid; });
            if (!Found)
                continue;

            FActorDestructionInfo* Info = *Found;

            if (Calls.SetChannelActorForDestroy)
            {
                if (UActorChannel* Channel = OpenChannelByName(Connection))
                    Calls.SetChannelActorForDestroy(Channel, Info);
            }
            else if (Calls.SendDestructionInfo)
                Calls.SendDestructionInfo(Driver, Connection, Info);
        }

        Pending.Reset();
    }

    void SendMoveAdjustment(UNetConnection* Connection)
    {
        if (Calls.SendClientAdjustment && Connection && Connection->PlayerController)
            Calls.SendClientAdjustment(Connection->PlayerController);
    }

    // IsNetReady is only asked like this before 22
    bool IsSaturated(UNetConnection* Connection)
    {
        return Calls.IsNetReady && VersionInfo.FortniteVersion < 22 && !Calls.IsNetReady(Connection, false);
    }

    void SendQueuedActor(UNetDriver* Driver, UNetConnection* Connection, const FQueuedActor& Queued, UActorChannel*& Channel)
    {
        AActor* Actor = Queued.Info->Actor;

        if (!Channel)
        {
            Channel = OpenChannel(Connection);
            if (!Channel)
                return;

            Calls.SetChannelActor(Channel, Actor, 0);
        }

        if (Queued.bRelevant)
            Channel->GetRelevantTime() = Driver->GetTime() + 0.5 * (static_cast<float>(rand()) / 32767.f);

        // Really UChannel::IsNetReady, which we don't have
        if (VersionInfo.FortniteVersion >= 22 || (Calls.IsNetReady && Calls.IsNetReady(Connection, false)))
            Calls.ReplicateActor(Channel);
        else
            Actor->ForceNetUpdate();
    }

    void FlushQueue(UNetDriver* Driver, FConnectionWork& Work)
    {
        UNetConnection* Connection = Work.Connection;
        if (!Connection->ViewTarget)
            return;

        std::sort(Work.Queue.begin(), Work.Queue.end());

        if (IsSaturated(Connection))
            return;

        if (DestroyedMembers.InConnection)
        {
            if (VersionInfo.EngineVersion >= 5.3)
                SendDestroyedActors<uint64>(Driver, Connection);
            else
                SendDestroyedActors<uint32>(Driver, Connection);
        }

        for (FNetViewer* Viewer : Work.Viewers)
            SendMoveAdjustment(Viewer->Connection);

        for (const FQueuedActor& Queued : Work.Queue)
        {
            UActorChannel* Channel = Queued.Channel;
            if (Channel && !Channel->Actor)
                continue;

            AActor* Actor = Queued.Info->Actor;
            SendQueuedActor(Driver, Connection, Queued, Channel);

            if (!Channel)
                continue;

            // Out of bandwidth: the rest waits for a later tick
            if (IsSaturated(Connection))
                break;

            if (Actor->bTearOff && (!Queued.bClientCanSee || !IsStartupActor(Actor)) && Calls.CloseActorChannel)
                Calls.CloseActorChannel(Channel, 4);
        }
    }

    // The replacement for UNetDriver::ServerReplicateActors on builds with no graph and no Iris
    void ReplicateActors(UNetDriver* Driver)
    {
        if (!DriverMembers.ReplicationFrame)
            return;

        ++*reinterpret_cast<int*>(__int64(Driver) + DriverMembers.ReplicationFrame);

        std::vector<FConnectionWork> Connections = CollectConnections(Driver);
        if (Connections.empty())
            return;

        auto& Objects = *reinterpret_cast<TEngineSharedPtr<FNetworkObjectList>*>(__int64(Driver) + DriverMembers.NetworkObjects)->Object;

        FFrame Stack;

        for (auto& Info : Objects.ActiveNetworkObjects)
        {
            AActor* Actor = Info->Actor;
            if (!Actor || Actor->NetDriverName != Driver->NetDriverName)
                continue;

            if (NeverNeedsSending(Actor))
            {
                Info->NextUpdateTime = 1.0e25; // effectively never
                continue;
            }

            if (!Actor->bReplicates)
                continue;

            bool bWanted = false;
            for (FConnectionWork& Work : Connections)
                bWanted |= ConsiderActor(Driver, Info.Get(), Work, Stack);

            if (bWanted)
                Calls.CallPreReplication(Actor, Driver);
        }

        for (FConnectionWork& Work : Connections)
        {
            FlushQueue(Driver, Work);

            for (FNetViewer* Viewer : Work.Viewers)
                free(Viewer);
        }
    }

    void (*SetNetDormancyOG)(AActor* Actor, int NewDormancy);
    void (*FlushNetDormancyOG)(AActor* Actor);

    void FlushForEveryone(UNetDriver* Driver, AActor* Actor)
    {
        for (auto& Connection : Driver->ClientConnections)
            Calls.FlushDormancy(Connection, Actor);
    }

    void SetNetDormancy(AActor* Actor, int NewDormancy)
    {
        auto Driver = static_cast<UNetDriver*>(UWorld::GetWorld()->NetDriver);

        SetNetDormancyOG(Actor, NewDormancy);

        if (Driver && NewDormancy <= 1)
            FlushForEveryone(Driver, Actor);
    }

    void FlushNetDormancy(AActor* Actor)
    {
        auto Driver = static_cast<UNetDriver*>(UWorld::GetWorld()->NetDriver);

        FlushNetDormancyOG(Actor);

        if (Driver && Actor->NetDormancy > 1)
            FlushForEveryone(Driver, Actor);
    }

    void OnClientTick(UNetDriver* Driver)
    {
        static bool bLogged = false;
        if (!bLogged)
        {
            bLogged = true;
            printf("Client connected, replicating\n");
        }

        for (auto Connection : Driver->ClientConnections)
            if (Connection && Connection->PlayerController)
                AFortGameMode::FinishLoading(Connection->PlayerController);
    }

    bool BindIris()
    {
        Bind(Calls.SendClientAdjustment, FindSendClientAdjustment());
        Bind(Calls.UpdateIrisViews, FindUpdateIrisReplicationViews());
        Bind(Calls.PreSendUpdate, FindPreSendUpdate());

        return Calls.UpdateIrisViews && Calls.PreSendUpdate;
    }

    // Everything is looked up here, before anything gets hooked
    bool BindActorReplication()
    {
        Calls.CreateChannel = FindCreateChannel();
        Bind(Calls.SetChannelActor, FindSetChannelActor());
        Bind(Calls.ReplicateActor, FindReplicateActor());
        Bind(Calls.CallPreReplication, FindCallPreReplication());

        if (!Calls.CreateChannel || !Calls.SetChannelActor || !Calls.ReplicateActor || !Calls.CallPreReplication)
            return false;

        Bind(Calls.SendClientAdjustment, FindSendClientAdjustment());
        FindIsNetRelevantForVft();
        Bind(Calls.CloseActorChannel, FindCloseActorChannel());
        Bind(Calls.StartBecomingDormant, FindStartBecomingDormant());
        Bind(Calls.ClientHasInitializedLevelFor, FindClientHasInitializedLevelFor());
        Bind(Calls.SetChannelActorForDestroy, FindSetChannelActorForDestroy());
        Bind(Calls.SendDestructionInfo, FindSendDestructionInfo());
        Bind(Calls.IsNetReady, FindIsNetReady());
        Calls.GetActorLocation =
            (void (*)(AActor*, FFrame&, FVector*))AActor::GetDefaultObj()->GetFunction("K2_GetActorLocation")->GetNativeFunc();

        if (VersionInfo.FortniteVersion < 3.4)
            Bind(Calls.FlushDormancy, FindFlushDormancy());

        return true;
    }
}

FNetViewer* FNetViewer::Make(UNetConnection* Connection)
{
    auto Viewer = static_cast<FNetViewer*>(calloc(1, FNetViewer::Size()));
    auto Controller = Connection->PlayerController;

    Viewer->Connection = Connection;
    Viewer->InViewer = Controller ? static_cast<AActor*>(Controller) : Connection->OwningActor;
    Viewer->ViewTarget = Connection->ViewTarget;

    // With no controller the location and direction stay zero
    if (!Controller)
        return Viewer;

    FRotator Rotation{};
    if (auto Target = Controller->GetViewTarget())
        Target->GetActorEyesViewPoint(&Viewer->ViewLocation, &Rotation);

    constexpr double ToRadians = 0.017453292519943295;
    const double Pitch = FRotator::UnwindDegrees(Rotation.Pitch) * ToRadians;
    const double Yaw = FRotator::UnwindDegrees(Rotation.Yaw) * ToRadians;
    Viewer->ViewDir = FVector(cos(Pitch) * cos(Yaw), cos(Pitch) * sin(Yaw), sin(Pitch));

    return Viewer;
}

// Builds with neither a ReplicationGraph nor Iris
void UNetDriver::TickFlush(UNetDriver* Driver, float DeltaSeconds)
{
    if (Driver->ClientConnections.Num() > 0)
    {
        OnClientTick(Driver);
        ReplicateActors(Driver);
    }

    TickFlush_Prev(Driver, DeltaSeconds);
}

// 3.4 to 19.x
void UNetDriver::TickFlushRepGraph(UNetDriver* Driver, float DeltaSeconds)
{
    if (Driver->ClientConnections.Num() > 0)
    {
        if (Driver->ReplicationDriver)
        {
            OnClientTick(Driver);
            Calls.ReplicateGraph(Driver->ReplicationDriver, DeltaSeconds);
        }
        else
        {
            static bool bWarned = false;
            if (!bWarned)
            {
                bWarned = true;
                printf("A client connected but the net driver has no ReplicationGraph\n");
            }
        }
    }

    TickFlush_Prev(Driver, DeltaSeconds);
}

// UE 5.3 and newer with Iris
void UNetDriver::TickFlushIris(UNetDriver* Driver, float DeltaSeconds)
{
    if (Driver->ClientConnections.Num() > 0)
    {
        OnClientTick(Driver);

        // The replication system is stored right after the replication driver
        if (auto ReplicationSystem = *reinterpret_cast<UObject**>(__int64(&Driver->ReplicationDriver) + 8))
        {
            Calls.UpdateIrisViews(Driver);

            for (auto& Connection : Driver->ClientConnections)
            {
                if (!Connection || !Connection->ViewTarget)
                    continue;

                SendMoveAdjustment(Connection);
                for (auto& Child : Connection->Children)
                    SendMoveAdjustment(Child);
            }

            FSendUpdateParams Params;
            Params.DeltaSeconds = DeltaSeconds;
            Calls.PreSendUpdate(ReplicationSystem, Params);
        }
    }

    TickFlush_Prev(Driver, DeltaSeconds);
}

void UNetDriver::PostLoadHook()
{
    DriverMembers = DriverLayoutForBuild();
    DestroyedMembers = DestroyedLayoutForBuild();
    ClientWorldPackageName = ClientWorldPackageNameForBuild();

    const uint64_t TickFlushAddress = FindTickFlush();
    if (!TickFlushAddress)
    {
        printf("TickFlush not found: players cannot load in on this version\n");
        return;
    }

    Bind(Calls.ReplicateGraph, FindServerReplicateActors());

    if (Calls.ReplicateGraph)
    {
        printf("Replication: ReplicationGraph\n");
        Hooking::Hook(TickFlushAddress, (void*)&UNetDriver::TickFlushRepGraph, TickFlush_Prev);
    }
    else if (VersionInfo.EngineVersion >= 5.3 && Config::UseIris)
    {
        printf("Replication: Iris\n");
        if (!BindIris())
        {
            printf("Iris functions not found: players cannot load in on this version\n");
            return;
        }
        Hooking::Hook(TickFlushAddress, (void*)&UNetDriver::TickFlushIris, TickFlush_Prev);
    }
    else
    {
        printf("Replication: ServerReplicateActors\n");
        if (!BindActorReplication())
        {
            printf("Replication functions not found: players cannot load in on this version\n");
            return;
        }
        Hooking::Hook(TickFlushAddress, (void*)&UNetDriver::TickFlush, TickFlush_Prev);
    }

    // Older builds need dormancy changes flushed by hand
    if (VersionInfo.FortniteVersion < 3.4 && Calls.FlushDormancy)
    {
        auto Actor = AActor::GetDefaultObj();
        Hooking::Hook(__int64(Actor->GetFunction("FlushNetDormancy")->GetImpl()), (void*)&FlushNetDormancy, FlushNetDormancyOG);
        Hooking::Hook(__int64(Actor->GetFunction("SetNetDormancy")->GetImpl()), (void*)&SetNetDormancy, SetNetDormancyOG);
    }
}
