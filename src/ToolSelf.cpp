#include "../inc/ToolSelf.h"
#include "../inc/Logger.h"
#include <iostream>
#include <psapi.h>

static BOOL CALLBACK EnumWindowsProc(HWND hwnd, LPARAM lParam) {
    if (!IsWindowVisible(hwnd)) return TRUE;

    int length = GetWindowTextLengthW(hwnd);
    if (length == 0) return TRUE;

    wchar_t title[512];
    GetWindowTextW(hwnd, title, 512);

    std::wstring titleStr(title);
    std::vector<WindowInfo>* windows = reinterpret_cast<std::vector<WindowInfo>*>(lParam);

    DWORD pid;
    GetWindowThreadProcessId(hwnd, &pid);

    std::wstring processName = L"";
    HANDLE hProcess = OpenProcess(PROCESS_QUERY_INFORMATION | PROCESS_VM_READ, FALSE, pid);
    if (hProcess) {
        wchar_t procName[MAX_PATH];
        if (GetModuleBaseNameW(hProcess, NULL, procName, MAX_PATH) > 0) {
            processName = procName;
        }
        CloseHandle(hProcess);
    }

    WindowInfo info;
    info.hwnd = hwnd;
    info.title = titleStr;
    info.pid = pid;
    info.processName = processName;

    windows->push_back(info);

    return TRUE;
}

std::vector<WindowInfo> ToolSelf::listAllWindows() {
    std::vector<WindowInfo> windows;
    EnumWindows(EnumWindowsProc, reinterpret_cast<LPARAM>(&windows));
    return windows;
}

WindowInfo ToolSelf::findWindowByTitle(const std::wstring& title) {
    WindowInfo empty = {NULL, L"", 0, L""};

    auto windows = listAllWindows();

    for (const auto& win : windows) {
        if (win.title.find(title) != std::wstring::npos) {
            return win;
        }
    }

    return empty;
}

WindowInfo ToolSelf::findWindowByProcess(const std::string& processName) {
    WindowInfo empty = {NULL, L"", 0, L""};

    auto windows = listAllWindows();
    std::string targetProc(processName);

    for (char& c : targetProc) {
        c = tolower(c);
    }

    for (const auto& win : windows) {
        if (!win.processName.empty()) {
            std::string procName(win.processName.begin(), win.processName.end());
            for (char& c : procName) {
                c = tolower(c);
            }

            if (procName.find(targetProc) != std::string::npos) {
                return win;
            }
        }
    }

    return empty;
}

bool ToolSelf::activateWindow(HWND hwnd) {
    if (!hwnd) return false;
    return SetForegroundWindow(hwnd) != 0;
}

static std::string WstringToString(const std::wstring& wstr) {
    if (wstr.empty()) return std::string();
    
    int size_needed = WideCharToMultiByte(CP_ACP, 0, &wstr[0], (int)wstr.size(), NULL, 0, NULL, NULL);
    std::string result(size_needed, '\0');
    WideCharToMultiByte(CP_ACP, 0, &wstr[0], (int)wstr.size(), &result[0], size_needed, NULL, NULL);
    return result;
}

void ToolSelf::printAllWindows(const std::vector<WindowInfo>& windows) {
    Logger::Dlog().info("Found %d windows:", windows.size());
    Logger::Dlog().info("ID   | PID      | HWND      | Title");
    Logger::Dlog().info("-----|----------|-----------|---------------------------");

    for (size_t i = 0; i < windows.size(); i++) {
        const auto& win = windows[i];
        std::string narrowTitle = WstringToString(win.title);
        Logger::Dlog().info("[%d]   | %d | 0x%p | %s", 
                           i, win.pid, reinterpret_cast<void*>(win.hwnd), narrowTitle.c_str());
    }
}

void ToolSelf::printWindowInfo(const WindowInfo& info) {
    if (!info.hwnd) {
        Logger::Dlog().error("Window not found!");
        return;
    }

    std::string narrowTitle = WstringToString(info.title);
    Logger::Dlog().info("\nWindow Info:");
    Logger::Dlog().info("  Title: %s", narrowTitle.c_str());
    Logger::Dlog().info("  PID: %d", info.pid);
    Logger::Dlog().info("  HWND: 0x%p", reinterpret_cast<void*>(info.hwnd));
    std::string narrowProc = WstringToString(info.processName);
    Logger::Dlog().info("  Process: %s", narrowProc.c_str());
}

bool ToolSelf::testFindGame() {
    Logger::Dlog().info("\n=== Window Tool Test Mode ===");
    Logger::Dlog().info("Scanning for windows...\n");

    auto windows = listAllWindows();

    std::vector<WindowInfo> filtered;
    for (const auto& win : windows) {
        if (win.title.find(L"Settings") != std::wstring::npos ||
            win.title.find(L"Task Manager") != std::wstring::npos ||
            win.title.find(L"Windows") != std::wstring::npos ||
            win.title.find(L"NVIDIA") != std::wstring::npos ||
            win.title.find(L"Visual Studio") != std::wstring::npos) {
            continue;
        }
        filtered.push_back(win);
    }

    printAllWindows(filtered);

    Logger::Dlog().info("\n=== Searching for game window ===");
    WindowInfo gameWindow = findWindowByTitle(L"Game");

    if (gameWindow.hwnd) {
        Logger::Dlog().info("\nFound target window!");
        printWindowInfo(gameWindow);

        Logger::Dlog().info("\nTrying to activate window...");
        if (activateWindow(gameWindow.hwnd)) {
            Logger::Dlog().info("SUCCESS: Window activated!");
            return true;
        } else {
            Logger::Dlog().error("FAILED: Could not activate window");
        }
    } else {
        Logger::Dlog().warning("\nGame window not found!");
        Logger::Dlog().info("Tips:");
        Logger::Dlog().info("  - Make sure the game is running");
        Logger::Dlog().info("  - Try running as administrator");
    }

    return false;
}

std::string ToolSelf::wstringToString(const std::wstring& wstr) {
    if (wstr.empty()) {
        return std::string();
    }
    int size_needed = WideCharToMultiByte(CP_ACP, 0, &wstr[0], (int)wstr.size(), NULL, 0, NULL, NULL);
    std::string result(size_needed, '\0');
    WideCharToMultiByte(CP_ACP, 0, &wstr[0], (int)wstr.size(), &result[0], size_needed, NULL, NULL);
    return result;
}

#if ENABLE_GAME_SCREENSHOT

struct GameWindowFinder {
    std::string processName;
    HWND hwnd;
};

HWND ToolSelf::GetGameWindowByProcess(const std::string& processName) {
    GameWindowFinder finder;
    finder.processName = processName;
    finder.hwnd = nullptr;

    for (char& c : finder.processName) {
        c = tolower(c);
    }

    EnumWindows([](HWND hwnd, LPARAM lParam) -> BOOL {
        if (!IsWindowVisible(hwnd)) return TRUE;

        DWORD pid;
        GetWindowThreadProcessId(hwnd, &pid);

        HANDLE hProcess = OpenProcess(PROCESS_QUERY_INFORMATION | PROCESS_VM_READ, FALSE, pid);
        if (hProcess) {
            wchar_t exeName[MAX_PATH];
            if (GetModuleBaseNameW(hProcess, NULL, exeName, MAX_PATH) > 0) {
                std::wstring wideProcName(exeName);
                std::string narrowProcName(wideProcName.begin(), wideProcName.end());

                for (char& c : narrowProcName) {
                    c = tolower(c);
                }

                if (narrowProcName == reinterpret_cast<GameWindowFinder*>(lParam)->processName) {
                    reinterpret_cast<GameWindowFinder*>(lParam)->hwnd = hwnd;
                    CloseHandle(hProcess);
                    return FALSE;
                }
            }
            CloseHandle(hProcess);
        }
        return TRUE;
    }, reinterpret_cast<LPARAM>(&finder));

    return finder.hwnd;
}

bool ToolSelf::CaptureGameScreenshot(HWND hwnd, const std::string& savePath) {
    if (!hwnd) {
        Logger::Dlog().error("CaptureGameScreenshot: Invalid window handle");
        return false;
    }

    if (IsIconic(hwnd)) {
        Logger::Dlog().warning("CaptureGameScreenshot: Window is minimized");
        return false;
    }

    RECT windowRect;
    typedef HRESULT(WINAPI* DwmGetWindowAttributeFunc)(HWND, DWORD, PVOID, DWORD);
    DwmGetWindowAttributeFunc DwmGetWindowAttributePtr =
        (DwmGetWindowAttributeFunc)GetProcAddress(GetModuleHandle(L"dwmapi.dll"), "DwmGetWindowAttribute");

    if (DwmGetWindowAttributePtr) {
        DwmGetWindowAttributePtr(hwnd, 9, &windowRect, sizeof(RECT));
    } else {
        GetWindowRect(hwnd, &windowRect);
    }

    int width = windowRect.right - windowRect.left;
    int height = windowRect.bottom - windowRect.top;

    if (width <= 0 || height <= 0) {
        Logger::Dlog().error("CaptureGameScreenshot: Invalid window size (%dx%d)", width, height);
        return false;
    }

    HDC hdcWindow = GetDC(hwnd);
    HDC hdcMem = CreateCompatibleDC(hdcWindow);
    HBITMAP hBitmap = CreateCompatibleBitmap(hdcWindow, width, height);
    HBITMAP hOldBitmap = (HBITMAP)SelectObject(hdcMem, hBitmap);

    BOOL result = PrintWindow(hwnd, hdcMem, PW_RENDERFULLCONTENT);

    if (!result) {
        HDC hdcScreen = GetDC(GetDesktopWindow());
        result = BitBlt(hdcMem, 0, 0, width, height, hdcScreen, windowRect.left, windowRect.top, SRCCOPY);
        ReleaseDC(GetDesktopWindow(), hdcScreen);
    }

    if (!result) {
        Logger::Dlog().error("CaptureGameScreenshot: Failed to capture screen");
        SelectObject(hdcMem, hOldBitmap);
        DeleteObject(hBitmap);
        DeleteDC(hdcMem);
        ReleaseDC(hwnd, hdcWindow);
        return false;
    }

    BITMAPINFOHEADER bi = {};
    bi.biSize = sizeof(BITMAPINFOHEADER);
    bi.biWidth = width;
    bi.biHeight = -height;
    bi.biPlanes = 1;
    bi.biBitCount = 24;
    bi.biCompression = BI_RGB;

    int stride = (width * 3 + 3) & ~3;
    std::vector<unsigned char> dibBuffer(stride * height);

    GetDIBits(hdcMem, hBitmap, 0, height, dibBuffer.data(), (BITMAPINFO*)&bi, DIB_RGB_COLORS);

    BITMAPFILEHEADER bf = {};
    bf.bfType = 0x4D42;
    bf.bfSize = sizeof(BITMAPFILEHEADER) + sizeof(BITMAPINFOHEADER) + dibBuffer.size();
    bf.bfOffBits = sizeof(BITMAPFILEHEADER) + sizeof(BITMAPINFOHEADER);

    std::wstring wideSavePath(savePath.begin(), savePath.end());
    HANDLE hFile = CreateFileW(wideSavePath.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);

    if (hFile == INVALID_HANDLE_VALUE) {
        Logger::Dlog().error("CaptureGameScreenshot: Failed to create file %s", savePath.c_str());
        SelectObject(hdcMem, hOldBitmap);
        DeleteObject(hBitmap);
        DeleteDC(hdcMem);
        ReleaseDC(hwnd, hdcWindow);
        return false;
    }

    DWORD bytesWritten = 0;
    WriteFile(hFile, &bf, sizeof(BITMAPFILEHEADER), &bytesWritten, nullptr);
    WriteFile(hFile, &bi, sizeof(BITMAPINFOHEADER), &bytesWritten, nullptr);
    WriteFile(hFile, dibBuffer.data(), static_cast<DWORD>(dibBuffer.size()), &bytesWritten, nullptr);

    CloseHandle(hFile);

    SelectObject(hdcMem, hOldBitmap);
    DeleteObject(hBitmap);
    DeleteDC(hdcMem);
    ReleaseDC(hwnd, hdcWindow);

    Logger::Dlog().info("CaptureGameScreenshot: Saved screenshot to %s (%dx%d)", savePath.c_str(), width, height);
    return true;
}

#endif