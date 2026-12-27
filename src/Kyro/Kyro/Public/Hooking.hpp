#pragma once
#include <MinHook.h>
#include <type_traits>

namespace Hooking
{
    inline void* DefaultOrig = nullptr;

    bool Init();

    template <class Target, class Orig = void*>
    void Hook(Target Address, void* Detour, Orig& Original = DefaultOrig)
    {
        if (!Address)
            return;

        LPVOID* Out = nullptr;
        if constexpr (!std::is_same_v<Orig, void*>)
            Out = (LPVOID*)&Original;

        if (MH_CreateHook((LPVOID)Address, Detour, Out) != MH_OK)
            return;

        MH_EnableHook((LPVOID)Address);
    }

    template <typename Class, typename Orig = void*>
    void HookVirtual(uint32_t Slot, void* Detour, Orig& Original = DefaultOrig)
    {
        auto Table = Class::GetDefaultObj()->Vft;

        if constexpr (!std::is_same_v<Orig, void*>)
            Original = (Orig)Table[Slot];

        DWORD Old;
        VirtualProtect(&Table[Slot], sizeof(void*), PAGE_EXECUTE_READWRITE, &Old);
        Table[Slot] = Detour;
        VirtualProtect(&Table[Slot], sizeof(void*), Old, &Old);
    }

    template <typename Orig = void*>
    void HookExec(UFunction* Function, void* Detour, Orig& Original = DefaultOrig)
    {
        if (!Function)
            return;

        if constexpr (!std::is_same_v<Orig, void*>)
            Original = (Orig)Function->ExecFunction;

        Function->ExecFunction = (void (*)(void*, void*, void*))Detour;
    }

    template <typename T>
    void Patch(uintptr_t Address, T Value)
    {
        DWORD Old;
        VirtualProtect((LPVOID)Address, sizeof(T), PAGE_EXECUTE_READWRITE, &Old);
        *(T*)Address = Value;
        VirtualProtect((LPVOID)Address, sizeof(T), Old, &Old);
    }

    void Fill(uintptr_t Address, uint8_t Byte);
    void FillTrue(uintptr_t Address);
}
