#include "pch.h"
#include "../Public/Client.h"
#include <thread>

namespace
{
    void Main()
    {
        SDK::Init();
        Client::Init();
    }
}

BOOL APIENTRY DllMain(HMODULE Module, DWORD Reason, LPVOID Reserved)
{
    if (Reason == DLL_PROCESS_ATTACH)
    {
        DisableThreadLibraryCalls(Module);
        std::thread(Main).detach();
    }

    return TRUE;
}
