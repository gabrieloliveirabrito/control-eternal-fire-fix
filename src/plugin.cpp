#include <windows.h>
#include <cstdio>

#include <SDK/Core/Logger.h>
#include <SDK/Core/PluginRuntime.h>
#include <SDK/Graphics/NativeTextOverlay.h>
#include <SDK/Graphics/TextOverlay.h>
#include <SDK/Game/Player/PlayerAvatar.h>
#include <SDK/Input/Input.h>

#include "Debug/SpawnerDebug.h"

namespace
{
    Logger logger("Plugin Thread");

    bool InitializePlugin()
    {
        // Overlay DirectX (Direct2D/DirectWrite, DX11 and DX12 via D3D11On12).
        // Coordinates and font size are in pixels.
        TextOverlay::SetVisible(false);
        TextOverlay::SetPosition(140.0f, 140.0f);
        TextOverlay::SetFontSize(24.0f);
        TextOverlay::SetColor(1.0f, 1.0f, 1.0f, 1.0f);

        // Native overlay (game renderer SDF font).
        // Coordinates normalized: x/y in 0..1 of the viewport.
        // Normalized size: 0.02 = 2% of height (same value used by game UI).
        NativeTextOverlay::SetVisible(false);
        NativeTextOverlay::SetPosition(0.02f, 0.01f);
        NativeTextOverlay::SetFontSize(0.02f);
        NativeTextOverlay::SetColor(1.0f, 1.0f, 1.0f, 1.0f);

        return true;
    }

    void UpdatePlugin()
    {
        static bool f9WasDown = false;
        static SIMDTransform transform{};
        static char posString[200] = "Falha ao encontrar a Jesse";

        const bool f9IsDown = Keyboard::IsKeyPressed(Key::F9);
        if (f9IsDown && !f9WasDown)
        {
            OutputDebugStringA("[EternalFireFix] F9 detected\n");

            logger.Info("F9 pressed! Tick: %lu", GetTickCount());

            SpawnerDebug::Dump();
            Logger::Flush();
        }
        f9WasDown = f9IsDown;

        if (PlayerAvatar::GetLocalTransform(transform))
        {
            snprintf(posString, sizeof(posString), "X: %f | Y: %f | Z: %f", transform.px, transform.py, transform.pz);
            TextOverlay::SetText(posString);
            NativeTextOverlay::SetText(posString);

            TextOverlay::SetVisible(true);
            NativeTextOverlay::SetVisible(true);
            return;
        }
        else
        {
            TextOverlay::SetVisible(false);
            NativeTextOverlay::SetVisible(false);
        }

        if (Keyboard::IsKeyPressed(Key::F8))
        {
            if (!PlayerAvatar::SetPosition(
                    transform.px + 2,
                    transform.py + 1,
                    transform.pz))
            {
                logger.Warn("Failed to teleport Jesse");
            }
        }
    }
}

PLUGIN_REGISTER("Eternal Fire Fix", InitializePlugin, UpdatePlugin, nullptr);
