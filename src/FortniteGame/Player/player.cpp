#include "pch.h"
#include "Player.h"
#include "../World/FortGameMode.h"

void AFortPlayerControllerAthena::PostLoadHook()
{
    auto Defaults = GetDefaultObj();

    Hooking::HookExec(Defaults->GetFunction("ServerAcknowledgePossession"), (void*)&AcknowledgePossession, AcknowledgePossession_Original);
    Hooking::HookExec(Defaults->GetFunction("ServerAttemptAircraftJump"), (void*)&AttemptAircraftJump, AttemptAircraftJump_Prev);
    Hooking::Hook(FindGetPlayerViewPoint(), (void*)&GetPlayerViewPoint, GetPlayerViewPoint_Prev);
}

void AFortPlayerControllerAthena::AcknowledgePossession(UObject* Context, FFrame& Stack)
{
    auto Native = Stack.GetCurrentNativeFunction();
    if (!Native)
        return;

    const int Slot = (int)Native->GetVTableIndex();
    if (Slot < 0)
    {
        AcknowledgePossession_Original(Context, Stack);
        return;
    }

    AActor* NewPawn = nullptr;
    Stack.StepCompiledIn(&NewPawn);
    Stack.IncrementCode();

    auto Controller = (AFortPlayerControllerAthena*)Context;
    if (!NewPawn)
        return;

    auto BasePossess = (void (*)(AFortPlayerControllerAthena*, AActor*))DefaultObjImpl("FortPlayerController")->Vft[Slot];

    BasePossess(Controller, NewPawn);
}

void AFortPlayerControllerAthena::AttemptAircraftJump(UObject* Context, FFrame& Stack)
{
    FRotator Rotation{};
    Stack.StepCompiledIn(&Rotation);
    Stack.IncrementCode();

    auto World = UWorld::GetWorld();
    auto GameMode = World ? (AFortGameMode*)World->AuthorityGameMode : nullptr;
    if (!GameMode)
        return;

    AFortPlayerControllerAthena* PlayerController = nullptr;
    static auto AircraftComponentClass = FindClass("FortControllerComponent_Aircraft");
    if (AircraftComponentClass && Context->IsA(AircraftComponentClass))
        PlayerController = (AFortPlayerControllerAthena*)((UActorComponent*)Context)->GetOwner();
    else
        PlayerController = (AFortPlayerControllerAthena*)Context;

    if (!PlayerController)
        return;

    PlayerController->StateName = FName(L"Inactive");

    if (PlayerController->Pawn)
        PlayerController->UnPossess(PlayerController->Pawn);

    GameMode->RestartPlayer(PlayerController);
    PlayerController->SetControlRotation(Rotation);
}

// The server has no real camera, so use whatever the player is looking through
void AFortPlayerControllerAthena::GetPlayerViewPoint(AFortPlayerControllerAthena* PlayerController, FVector& Loc, FRotator& Rot)
{
    if (auto ViewTarget = PlayerController->GetViewTarget())
    {
        ViewTarget->GetActorEyesViewPoint(&Loc, &Rot);
        return;
    }

    GetPlayerViewPoint_Prev(PlayerController, Loc, Rot);
}
