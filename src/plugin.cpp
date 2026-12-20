#include <SDK/Core/Logger.h>
#include "Debug/SpawnerDebug.h"

static volatile LONG g_running = 1;

DWORD WINAPI PluginThread(LPVOID)
{
    static Logger logger("Plugin Thread");

    logger.Log("Plugin Inicializado");

    bool f9WasDown = false;

    while (InterlockedCompareExchange(&g_running, 1, 1))
    {
        const bool f9IsDown =
            (GetAsyncKeyState(VK_F9) & 0x8000) != 0;

        if (f9IsDown && !f9WasDown)
        {
            logger.Log("F9 pressionado. Ticks: %lu", GetTickCount());

            SpawnerDebug::Dump();

            Logger::Flush();
        }

        f9WasDown = f9IsDown;
        Sleep(20);
    }

    return 0;
}

BOOL APIENTRY DllMain(
    HMODULE module,
    DWORD reason,
    LPVOID)
{
    if (reason == DLL_PROCESS_ATTACH)
    {
        DisableThreadLibraryCalls(module);

        if (Logger::Init("Eternal Fire Fix") != 0)
            return FALSE;

        HANDLE thread = CreateThread(
            nullptr,
            0,
            PluginThread,
            nullptr,
            0,
            nullptr
        );

        if (thread)
            CloseHandle(thread);
        else
            return FALSE;
    }
    else if (reason == DLL_PROCESS_DETACH)
    {
        InterlockedExchange(&g_running, 0);
    }

    return TRUE;
}