#include <stdio.h>

#include <SDK/Core/Logger.h>
#include "Debug/SpawnerDebug.h"

static volatile LONG g_running = 1;

DWORD WINAPI PluginThread(LPVOID)
{
    OutputDebugStringA("[EternalFireFix] PluginThread iniciada\n");

    const int result = Logger::Init("Eternal Fire Fix");

    char message[1024]{};
    snprintf(
        message,
        sizeof(message),
        "[EternalFireFix] Logger::Init retornou: %d\n",
        result);
    OutputDebugStringA(message);

    if (result != 0)
    {
        return 1;
    }

    Logger logger("Plugin Thread");
    logger.Log("Plugin iniciado!");

    bool f9WasDown = false;

    while (InterlockedCompareExchange(&g_running, 1, 1))
    {
        const bool f9IsDown =
            (GetAsyncKeyState(VK_F9) & 0x8000) != 0;

        if (f9IsDown && !f9WasDown)
        {
            OutputDebugStringA("[EternalFireFix] F9 detectado\n");

            logger.Log("F9 pressionado! Tick: %lu", GetTickCount());

            SpawnerDebug::Dump();

            Logger::Flush();
        }

        f9WasDown = f9IsDown;
        Sleep(20);
    }

    Logger::Flush();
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

        HANDLE thread = CreateThread(
            nullptr,
            0,
            PluginThread,
            nullptr,
            0,
            nullptr);

        if (!thread)
            return FALSE;

        CloseHandle(thread);
    }

    if (reason == DLL_PROCESS_DETACH)
    {
        InterlockedExchange(&g_running, 0);
    }

    return TRUE;
}