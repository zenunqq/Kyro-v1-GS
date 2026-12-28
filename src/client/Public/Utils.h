#pragma once
#include <cstdint>

namespace Kyro
{
    inline void Patch(uintptr_t Address, const void* Bytes, size_t Size)
    {
        DWORD Old;
        VirtualProtect((LPVOID)Address, Size, PAGE_EXECUTE_READWRITE, &Old);
        memcpy((LPVOID)Address, Bytes, Size);
        VirtualProtect((LPVOID)Address, Size, Old, &Old);
    }

    template <typename T>
    void Write(uintptr_t Address, T Value)
    {
        Patch(Address, &Value, sizeof(T));
    }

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
}
