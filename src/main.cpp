#include "../inc/AutoGame.h"
#include "../inc/Logger.h"
#include "../inc/ToolSelf.h"
#include <iostream>
#include <csignal>

AutoGame* g_game = nullptr;

BOOL WINAPI ConsoleCtrlHandler(DWORD dwCtrlType) {
    if (dwCtrlType == CTRL_C_EVENT) {
        printf("[INFO] Ctrl+C detected, cleaning up...\n");
        if (g_game) {
            g_game->stop();
        }
        return TRUE;
    }
    return FALSE;
}

int main(int argc, char* argv[]) {
    Logger& logger = Logger::Dlog();
    logger.init("logs");
    logger.info("Program started");

    SetProcessDPIAware();

    // Test mode: screenshot only
    bool testMode = false;
    for (int i = 1; i < argc; i++) {
        if (std::string(argv[i]) == "-test") {
            testMode = true;
            break;
        }
    }

    if (testMode) {
        HWND gameHwnd = ToolSelf::GetGameWindowByProcess("ssr-xcent.exe");
        if (gameHwnd) {
            Logger::Dlog().info("Found game window: 0x%p", reinterpret_cast<void*>(gameHwnd));
            ToolSelf::CaptureGameScreenshot(gameHwnd, "game_screenshot.bmp");
            Logger::Dlog().info("Screenshot saved to game_screenshot.bmp");
        } else {
            Logger::Dlog().warning("Game window not found for process: ssr-xcent.exe");
        }
        std::cout << "\nPress Enter to exit..." << std::endl;
        std::cin.get();
        return 0;
    }

    const std::string processName = "ssr-xcent.exe";
    const int durationMinutes = 30;

    Logger::Dlog().info("Target process: %s", processName.c_str());
    Logger::Dlog().info("Duration: %d minutes", durationMinutes);

    HWND targetHwnd = AutoGame::FindWindowByProcessName(processName);
    if (!targetHwnd) {
        Logger::Dlog().error("Cannot find window for process: %s", processName.c_str());
        Logger::Dlog().error("Game window not found. Make sure ssr-xcent.exe is running.");
        return 1;
    }

    AutoGame* game = new AutoGame(targetHwnd, durationMinutes);
    g_game = game;

    SetConsoleCtrlHandler(ConsoleCtrlHandler, TRUE);

    if (!game->init()) {
        logger.error("Failed to initialize game");
        delete game;
        return 3;
    }

    game->run();
    
    delete game;
    return 0;
}