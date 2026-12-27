#pragma once
#include "pch.h"
#include "Offsets.h"
#include "Hooking.hpp"

inline std::vector<void (*)()> HookList;
inline std::vector<void (*)()> PostLoadList;

class Utils
{
public:
    template <typename T = AActor>
    static void FindAll(TArray<T*>& Out)
    {
        UGameplayStatics::GetAllActorsOfClass(UWorld::GetWorld(), T::StaticClass(), reinterpret_cast<TArray<AActor*>*>(&Out));
    }

    template <typename T = AActor>
    static void FindAll(const UClass* Class, TArray<T*>& Out)
    {
        UGameplayStatics::GetAllActorsOfClass(UWorld::GetWorld(), Class, reinterpret_cast<TArray<AActor*>*>(&Out));
    }
};

#define KYRO_HOOK(_Ret, _Name, ...) \
    static inline _Ret (*_Name##_Prev)(__VA_ARGS__); \
    static _Ret _Name(__VA_ARGS__);

#define KYRO_UHOOK(_Name) \
    static inline void (*_Name##_Prev)(UObject*, FFrame&); \
    static void _Name(UObject*, FFrame&);

#define KYRO_UHOOK_RESULT(_Ret, _Name) \
    static inline void (*_Name##_Prev)(UObject*, FFrame&, _Ret*); \
    static void _Name(UObject*, FFrame&, _Ret*);

#define KYRO_HOOKS \
    static void Hook(); \
    static inline const int _hookReg = (HookList.push_back(&Hook), 0);

#define KYRO_POSTLOAD_HOOKS \
    static void PostLoadHook(); \
    static inline const int _postLoadReg = (PostLoadList.push_back(&PostLoadHook), 0);
