#ifndef TOOL_SELF_H
#define TOOL_SELF_H

#include <string>
#include <vector>
#include <Windows.h>

#define ENABLE_GAME_SCREENSHOT 1

struct WindowInfo {
    HWND hwnd;
    std::wstring title;
    DWORD pid;
    std::wstring processName;
};

class ToolSelf {
public:
    static std::vector<WindowInfo> listAllWindows();
    static WindowInfo findWindowByTitle(const std::wstring& title);
    static WindowInfo findWindowByProcess(const std::string& processName);
    static bool activateWindow(HWND hwnd);
    static bool testFindGame();
    static void printAllWindows(const std::vector<WindowInfo>& windows);
    static void printWindowInfo(const WindowInfo& info);
    static std::string wstringToString(const std::wstring& wstr);

#if ENABLE_GAME_SCREENSHOT
    static HWND GetGameWindowByProcess(const std::string& processName);
    static bool CaptureGameScreenshot(HWND hwnd, const std::string& savePath);
#endif
};

#endif // TOOL_SELF_H
