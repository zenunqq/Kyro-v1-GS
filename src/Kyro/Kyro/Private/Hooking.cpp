#include "pch.h"

bool Hooking::Init()
{
    return MH_Initialize() == MH_OK;
}

void Hooking::Fill(uintptr_t Address, uint8_t Byte)
{
    Patch<uint8_t>(Address, Byte);
}

void Hooking::FillTrue(uintptr_t Address)
{
    Patch<uint32_t>(Address, 0xC0FFC031);
    Patch<uint8_t>(Address + 4, 0xC3);
}
