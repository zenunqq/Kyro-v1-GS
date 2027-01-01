#pragma once
#include <cstdint>

// The CVar search is based on Erbium by plooshi (GPL-3.0): https://github.com/plooshi/Erbium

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

    // Walks up to 2000 bytes from From, one Step at a time, until Matches is happy
    template <typename Predicate>
    uint8_t* Seek(uint8_t* From, int Step, Predicate Matches)
    {
        for (int i = 0; i < 2000; ++i)
        {
            uint8_t* At = From + i * Step;
            if (Matches(At))
                return At;
        }

        return nullptr;
    }

    // A console variable is registered by a function that mentions its name and hands
    // over the address of the value in r8
    template <typename T>
    T* FindCVar(const wchar_t* Name)
    {
        auto NameUse = Memcury::Scanner::FindStringRef(Name);
        if (!NameUse.IsValid())
            return nullptr;

        // Back to the `sub rsp` at the top of that function
        uint8_t* Top = Seek(reinterpret_cast<uint8_t*>(NameUse.Get()), -1, [](const uint8_t* At) {
            return At[0] == 0x48 && (At[1] == 0x83 || At[1] == 0x81) && At[2] == 0xEC;
        });
        if (!Top)
            return nullptr;

        // Then forward to the first `lea r8, [rip+x]`
        uint8_t* LoadsValue = Seek(Top, 1, [](const uint8_t* At) {
            return At[0] == 0x4C && At[1] == 0x8D && At[2] == 0x05;
        });
        if (!LoadsValue)
            return nullptr;

        return Memcury::Scanner(LoadsValue).RelativeOffset(3).GetAs<T*>();
    }
}
