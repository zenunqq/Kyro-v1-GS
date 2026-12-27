#include "pch.h"
#include "Player.h"

void AFortPlayerControllerAthena::PostLoadHook()
{
    auto Defaults = GetDefaultObj();

    Hooking::HookExec(Defaults->GetFunction("ServerAcknowledgePossession"), (void*)&AcknowledgePossession, AcknowledgePossession_Original);
    Hooking::HookExec(Defaults->GetFunction("ServerAttemptAircraftJump"), (void*)&AttemptAircraftJump, AttemptAircraftJump_Prev);
}

void AFortPlayerControllerAthena::AcknowledgePossession(UObject* Context, FFrame& Stack)
{
    AActor* NewPawn = nullptr;
    Stack.StepCompiledIn(&NewPawn);
    Stack.IncrementCode();

    auto Controller = (AFortPlayerControllerAthena*)Context;
    if (!NewPawn)
        return;

    const int Slot = Stack.GetCurrentNativeFunction()->GetVTableIndex();
    auto BasePossess = (void (*)(AFortPlayerControllerAthena*, AActor*))DefaultObjImpl("FortPlayerController")->Vft[Slot];

    BasePossess(Controller, NewPawn);
}

void AFortPlayerControllerAthena::AttemptAircraftJump(UObject* Context, FFrame& Stack)
{
    AttemptAircraftJump_Prev(Context, Stack);
}
