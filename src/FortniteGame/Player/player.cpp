#include "pch.h"
#include "Player.h"
#include "../World/FortGameMode.h"

// Parts of this file are based on Erbium by plooshi (GPL-3.0): https://github.com/plooshi/Erbium

void AFortPlayerControllerAthena::PostLoadHook()
{
    auto Defaults = GetDefaultObj();

    Hooking::HookExec(Defaults->GetFunction("ServerAcknowledgePossession"), (void*)&AcknowledgePossession, AcknowledgePossession_Original);
    Hooking::HookExec(Defaults->GetFunction("ServerAttemptAircraftJump"), (void*)&AttemptAircraftJump, AttemptAircraftJump_Prev);
    Hooking::Hook(FindGetPlayerViewPoint(), (void*)&GetPlayerViewPoint, GetPlayerViewPoint_Prev);
}

// Runs the base controller's version of the function, not Athena's override
void AFortPlayerControllerAthena::AcknowledgePossession(UObject* Context, FFrame& Stack)
{
    auto Function = Stack.GetCurrentNativeFunction();
    if (!Function)
        return;

    const int Slot = (int)Function->GetVTableIndex();
    if (Slot < 0)
        return AcknowledgePossession_Original(Context, Stack);

    AActor* Possessed = nullptr;
    Stack.StepCompiledIn(&Possessed);
    Stack.IncrementCode();

    if (!Possessed)
        return;

    using FAcknowledge = void (*)(AFortPlayerControllerAthena*, AActor*);
    auto Base = DefaultObjImpl("FortPlayerController");
    ((FAcknowledge)Base->Vft[Slot])((AFortPlayerControllerAthena*)Context, Possessed);
}

namespace
{
    // The jump request comes from the controller itself or, on newer builds, from a component on it
    AFortPlayerControllerAthena* JumpingController(UObject* Context)
    {
        static auto ComponentClass = FindClass("FortControllerComponent_Aircraft");

        if (ComponentClass && Context->IsA(ComponentClass))
            return (AFortPlayerControllerAthena*)((UActorComponent*)Context)->GetOwner();

        return (AFortPlayerControllerAthena*)Context;
    }
}

// Leaving the bus: drop whatever they have and spawn them again where the bus is
void AFortPlayerControllerAthena::AttemptAircraftJump(UObject* Context, FFrame& Stack)
{
    FRotator Facing{};
    Stack.StepCompiledIn(&Facing);
    Stack.IncrementCode();

    auto World = UWorld::GetWorld();
    auto GameMode = World ? (AFortGameMode*)World->AuthorityGameMode : nullptr;
    auto Controller = GameMode ? JumpingController(Context) : nullptr;
    if (!Controller)
        return;

    Controller->StateName = FName(L"Inactive");
    if (auto OldPawn = Controller->Pawn)
        Controller->UnPossess(OldPawn);

    GameMode->RestartPlayer(Controller);
    Controller->SetControlRotation(Facing);
}

// A server has no camera, so relevancy is judged from the eyes of the view target
void AFortPlayerControllerAthena::GetPlayerViewPoint(AFortPlayerControllerAthena* PlayerController, FVector& Loc, FRotator& Rot)
{
    AActor* Watching = PlayerController->GetViewTarget();
    if (!Watching)
        return GetPlayerViewPoint_Prev(PlayerController, Loc, Rot);

    Watching->GetActorEyesViewPoint(&Loc, &Rot);
}
