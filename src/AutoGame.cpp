#include "../inc/AutoGame.h"
#include "../inc/Logger.h"
#include "../inc/ToolSelf.h"
#include <opencv2/opencv.hpp>
#include <vector>
#include <chrono>
#include <psapi.h>
#include <iostream>
#include <cstring>
#include <cstdio>
#include <algorithm>

#define DEBUG_MODE 1

std::string AutoGame::getExeDirectory() {
    char buffer[MAX_PATH];
    GetModuleFileNameA(NULL, buffer, MAX_PATH);
    std::string path(buffer);
    size_t pos = path.find_last_of("\\/");
    if (pos != std::string::npos) {
        std::string dir = path.substr(0, pos) + "\\";
        Logger::Dlog().info("[DEBUG] getExeDirectory 返回: %s", dir.c_str());
        return dir;
    }
    Logger::Dlog().info("[DEBUG] getExeDirectory 返回: ./");
    return "./";
}

AutoGame::AutoGame(const std::wstring& windowTitle, int totalMinutes)
    : m_windowTitle(windowTitle), m_hwnd(nullptr), m_running(false), m_totalMinutes(totalMinutes),
      m_detectAreaCached(false), m_cachedWindowWidth(0), m_cachedWindowHeight(0), m_frameCount(0)
{
    m_basePath = getExeDirectory();
    m_imagePath = m_basePath + "images\\";
}

AutoGame::AutoGame(HWND hwnd, int totalMinutes)
    : m_windowTitle(), m_hwnd(hwnd), m_running(false), m_totalMinutes(totalMinutes),
      m_detectAreaCached(false), m_cachedWindowWidth(0), m_cachedWindowHeight(0), m_frameCount(0)
{
    m_basePath = getExeDirectory();
    m_imagePath = m_basePath + "images\\";
}

AutoGame::~AutoGame() {
    stop();
}

struct FindWindowData {
    std::string processName;
    HWND hwnd;
};

HWND AutoGame::FindWindowByProcessName(const std::string& processName) {
    FindWindowData data;
    data.processName = processName;
    data.hwnd = nullptr;
    
    EnumWindows([](HWND hwnd, LPARAM lParam) -> BOOL {
        FindWindowData* pData = reinterpret_cast<FindWindowData*>(lParam);
        
        if (!IsWindowVisible(hwnd)) return TRUE;
        
        DWORD pid;
        GetWindowThreadProcessId(hwnd, &pid);
        
        HANDLE hProcess = OpenProcess(PROCESS_QUERY_INFORMATION | PROCESS_VM_READ, FALSE, pid);
        if (hProcess) {
            wchar_t exeName[MAX_PATH];
            if (GetModuleBaseNameW(hProcess, NULL, exeName, MAX_PATH) > 0) {
                std::wstring wideProcessName(exeName);
                std::string narrowProcessName(wideProcessName.begin(), wideProcessName.end());
                
                bool match = (narrowProcessName.length() >= pData->processName.length());
                if (match) {
                    for (size_t i = 0; i < pData->processName.length(); i++) {
                        if (tolower(narrowProcessName[i]) != tolower(pData->processName[i])) {
                            match = false;
                            break;
                        }
                    }
                }
                
                if (match) {
                    pData->hwnd = hwnd;
                    CloseHandle(hProcess);
                    return FALSE;
                }
            }
            CloseHandle(hProcess);
        }
        return TRUE;
    }, reinterpret_cast<LPARAM>(&data));
    
    return data.hwnd;
}

HWND AutoGame::FindWindowByTitleFilter(const std::string& filter) {
    HWND hwndFound = nullptr;
    
    struct FindData {
        std::string filter;
        HWND hwnd;
    };
    
    FindData data;
    data.filter = filter;
    data.hwnd = nullptr;
    
    for (char& c : data.filter) {
        c = tolower(c);
    }
    
    EnumWindows([](HWND hwnd, LPARAM lParam) -> BOOL {
        if (!IsWindowVisible(hwnd)) return TRUE;
        
        int length = GetWindowTextLengthW(hwnd);
        if (length == 0) return TRUE;
        
        wchar_t title[512];
        GetWindowTextW(hwnd, title, 512);
        
        std::wstring wideTitle(title);
        std::string narrowTitle(wideTitle.begin(), wideTitle.end());
        
        std::string lowerTitle = narrowTitle;
        for (char& c : lowerTitle) {
            c = tolower(c);
        }
        
        FindData* pData = reinterpret_cast<FindData*>(lParam);
        if (lowerTitle.find(pData->filter) != std::string::npos) {
            pData->hwnd = hwnd;
            return FALSE;
        }
        
        return TRUE;
    }, reinterpret_cast<LPARAM>(&data));
    
    return data.hwnd;
}

HWND AutoGame::FindWindowByPartialTitle(const std::wstring& partialTitle) {
    struct FindData {
        std::wstring partialTitle;
        HWND hwnd;
    };

    FindData data;
    data.partialTitle = partialTitle;
    data.hwnd = nullptr;

    EnumWindows([](HWND hwnd, LPARAM lParam) -> BOOL {
        if (!IsWindowVisible(hwnd)) return TRUE;

        int length = GetWindowTextLengthW(hwnd);
        if (length == 0) return TRUE;

        wchar_t title[512];
        GetWindowTextW(hwnd, title, 512);

        std::wstring wideTitle(title);

        FindData* pData = reinterpret_cast<FindData*>(lParam);
        if (wideTitle.find(pData->partialTitle) != std::wstring::npos) {
            pData->hwnd = hwnd;
            return FALSE;
        }

        return TRUE;
    }, reinterpret_cast<LPARAM>(&data));

    return data.hwnd;
}

HWND AutoGame::FindWeChatMiniProgramWindow() {
    HWND hwndFound = nullptr;
    
    HWND wechatHwnd = FindWindowW(L"WeChatMainWndForPC", nullptr);
    if (wechatHwnd) {
        EnumChildWindows(wechatHwnd, [](HWND hwnd, LPARAM lParam) -> BOOL {
            if (!IsWindowVisible(hwnd)) return TRUE;
            
            wchar_t className[256];
            GetClassNameW(hwnd, className, 256);
            
            std::wstring classStr(className);
            
            if (classStr.find(L"Chrome_WidgetWin") != std::wstring::npos ||
                classStr.find(L"CEF") != std::wstring::npos ||
                classStr.find(L"Render") != std::wstring::npos) {
                
                wchar_t title[256];
                int len = GetWindowTextLengthW(hwnd);
                if (len > 0) {
                    GetWindowTextW(hwnd, title, 256);
                    *reinterpret_cast<HWND*>(lParam) = hwnd;
                    return FALSE;
                }
            }
            
            return TRUE;
        }, reinterpret_cast<LPARAM>(&hwndFound));
    }
    
    if (!hwndFound) {
        EnumWindows([](HWND hwnd, LPARAM lParam) -> BOOL {
            if (!IsWindowVisible(hwnd)) return TRUE;
            
            wchar_t className[256];
            GetClassNameW(hwnd, className, 256);
            std::wstring classStr(className);
            
            if ((classStr.find(L"Chrome_WidgetWin") != std::wstring::npos ||
                 classStr.find(L"CEF") != std::wstring::npos) &&
                !classStr.find(L"NativeWindow") == std::wstring::npos) {
                
                DWORD pid;
                GetWindowThreadProcessId(hwnd, &pid);
                
                HANDLE hProcess = OpenProcess(PROCESS_QUERY_INFORMATION | PROCESS_VM_READ, FALSE, pid);
                if (hProcess) {
                    wchar_t processName[MAX_PATH];
                    if (GetModuleBaseNameW(hProcess, NULL, processName, MAX_PATH) > 0) {
                        std::wstring procName(processName);
                        if (procName.find(L"WeChat") != std::wstring::npos) {
                            *reinterpret_cast<HWND*>(lParam) = hwnd;
                            CloseHandle(hProcess);
                            return FALSE;
                        }
                    }
                    CloseHandle(hProcess);
                }
            }
            
            return TRUE;
        }, reinterpret_cast<LPARAM>(&hwndFound));
    }
    
    if (!hwndFound) {
        EnumWindows([](HWND hwnd, LPARAM lParam) -> BOOL {
            if (!IsWindowVisible(hwnd)) return TRUE;
            
            wchar_t title[256];
            int len = GetWindowTextLengthW(hwnd);
            if (len == 0) return TRUE;
            
            GetWindowTextW(hwnd, title, 256);
            std::wstring titleStr(title);
            
            if (titleStr.find(L"微信") != std::wstring::npos) {
                *reinterpret_cast<HWND*>(lParam) = hwnd;
                return FALSE;
            }
            
            return TRUE;
        }, reinterpret_cast<LPARAM>(&hwndFound));
    }
    
    return hwndFound;
}

bool AutoGame::init() {
    // 如果 m_hwnd 已经通过构造函数设置，直接使用
    if (m_hwnd) {
        Logger::Dlog().info("Using provided window handle: 0x%p", reinterpret_cast<void*>(m_hwnd));
    } else {
        // 否则通过窗口标题查找
        m_hwnd = FindWindowW(nullptr, m_windowTitle.c_str());
        
        if (!m_hwnd) {
            auto allWindows = ToolSelf::listAllWindows();
            
            for (const auto& win : allWindows) {
                if (!win.title.empty() && !m_windowTitle.empty() && 
                    win.title[0] == m_windowTitle[0]) {
                    m_hwnd = win.hwnd;
                    break;
                }
            }
        }
        
        if (!m_hwnd) {
            Logger::Dlog().error("Cannot find window: %s", ToolSelf::wstringToString(m_windowTitle).c_str());
            return false;
        }
    }

    // 验证窗口是否有效
    if (!IsWindow(m_hwnd)) {
        Logger::Dlog().error("Invalid window handle");
        return false;
    }

    typedef HRESULT(WINAPI* DwmGetWindowAttributeFunc)(HWND, DWORD, PVOID, DWORD);
    DwmGetWindowAttributeFunc DwmGetWindowAttributePtr = 
        (DwmGetWindowAttributeFunc)GetProcAddress(GetModuleHandle(L"dwmapi.dll"), "DwmGetWindowAttribute");
    
    if (DwmGetWindowAttributePtr) {
        DwmGetWindowAttributePtr(m_hwnd, 9, &m_windowRect, sizeof(RECT));
    } else {
        GetWindowRect(m_hwnd, &m_windowRect);
    }

    Logger::Dlog().info("Window handle: 0x%p", reinterpret_cast<void*>(m_hwnd));
    Logger::Dlog().info("Window rect:");
    Logger::Dlog().info("  Top-Left: (%d, %d)", m_windowRect.left, m_windowRect.top);
    Logger::Dlog().info("  Top-Right: (%d, %d)", m_windowRect.right, m_windowRect.top);
    Logger::Dlog().info("  Bottom-Left: (%d, %d)", m_windowRect.left, m_windowRect.bottom);
    Logger::Dlog().info("  Bottom-Right: (%d, %d)", m_windowRect.right, m_windowRect.bottom);
    Logger::Dlog().info("  Size: %dx%d", (m_windowRect.right - m_windowRect.left), (m_windowRect.bottom - m_windowRect.top));
    Logger::Dlog().info("---------**--Get Game Window Success, Script Starting soon --**--------");

    // 立即激活窗口
    setForegroundWindow();

    return true;
}

bool AutoGame::setForegroundWindow() {
    if (!m_hwnd) return false;

    // If window is minimized, restore it first
    if (IsIconic(m_hwnd)) {
        ShowWindow(m_hwnd, SW_RESTORE);
        Sleep(100);
    }

    // Force window to foreground using multiple methods
    // Method 1: Attach to foreground window thread
    HWND foregroundHwnd = GetForegroundWindow();
    DWORD foregroundThread = GetWindowThreadProcessId(foregroundHwnd, NULL);
    DWORD currentThread = GetCurrentThreadId();

    if (foregroundThread != currentThread) {
        AttachThreadInput(currentThread, foregroundThread, TRUE);
        SetForegroundWindow(m_hwnd);
        BringWindowToTop(m_hwnd);
        ShowWindow(m_hwnd, SW_SHOW);
        AttachThreadInput(currentThread, foregroundThread, FALSE);
    } else {
        SetForegroundWindow(m_hwnd);
        BringWindowToTop(m_hwnd);
        ShowWindow(m_hwnd, SW_SHOW);
    }

    // Method 2: Simulate Alt key to bypass Windows restriction
    INPUT inputs[2] = {};
    inputs[0].type = INPUT_KEYBOARD;
    inputs[0].ki.wVk = VK_MENU;
    inputs[0].ki.dwFlags = 0;
    inputs[1].type = INPUT_KEYBOARD;
    inputs[1].ki.wVk = VK_MENU;
    inputs[1].ki.dwFlags = KEYEVENTF_KEYUP;
    SendInput(2, inputs, sizeof(INPUT));

    SetForegroundWindow(m_hwnd);
    BringWindowToTop(m_hwnd);
    SetFocus(m_hwnd);
    SetActiveWindow(m_hwnd);

    Sleep(200);

    Logger::Dlog().info("Window activated: 0x%p", reinterpret_cast<void*>(m_hwnd));
    return true;
}

void* AutoGame::captureScreen()
{
    if (IsIconic(m_hwnd)) {
        if (m_frameCount % 100 == 0) {
            Logger::Dlog().warning("Window is MINIMIZED, skip capture!");
        }
        return nullptr;
    }

    RECT windowRect;
    typedef HRESULT(WINAPI* DwmGetWindowAttributeFunc)(HWND, DWORD, PVOID, DWORD);
    DwmGetWindowAttributeFunc DwmGetWindowAttributePtr = 
        (DwmGetWindowAttributeFunc)GetProcAddress(GetModuleHandle(L"dwmapi.dll"), "DwmGetWindowAttribute");
    
    if (DwmGetWindowAttributePtr) {
        DwmGetWindowAttributePtr(m_hwnd, 9, &windowRect, sizeof(RECT));
    } else {
        GetWindowRect(m_hwnd, &windowRect);
    }
    
    int x = windowRect.left;
    int y = windowRect.top;
    int width = windowRect.right - windowRect.left;
    int height = windowRect.bottom - windowRect.top;

    if (width <= 0 || height <= 0)
        return nullptr;

    bool needReallocate = (width != m_cachedWindowWidth || height != m_cachedWindowHeight);
    if (needReallocate) {
        m_cachedWindowWidth = width;
        m_cachedWindowHeight = height;
        m_preallocatedScreen.create(height, width, CV_8UC3);
        int stride = (width * 3 + 3) & ~3;
        m_dibBuffer.resize(stride * height);
        m_detectAreaCached = false;
        Logger::Dlog().info("Buffer reallocated: %dx%d", width, height);
    }

    HDC hdcWindow = GetDC(m_hwnd);
    HDC hdcMem = CreateCompatibleDC(hdcWindow);
    HBITMAP hBitmap = CreateCompatibleBitmap(hdcWindow, width, height);
    HBITMAP hOldBitmap = (HBITMAP)SelectObject(hdcMem, hBitmap);

    BOOL result = PrintWindow(m_hwnd, hdcMem, PW_RENDERFULLCONTENT);
    
    if (!result) {
        HDC hdcScreen = GetDC(GetDesktopWindow());
        result = BitBlt(hdcMem, 0, 0, width, height, hdcScreen, x, y, SRCCOPY);
        ReleaseDC(GetDesktopWindow(), hdcScreen);
    }

    BITMAPINFOHEADER bi = {};
    bi.biSize = sizeof(BITMAPINFOHEADER);
    bi.biWidth = width;
    bi.biHeight = -height;
    bi.biPlanes = 1;
    bi.biBitCount = 24;
    bi.biCompression = BI_RGB;

    int stride = (width * 3 + 3) & ~3;
    GetDIBits(hdcMem, hBitmap, 0, height, m_dibBuffer.data(), (BITMAPINFO*)&bi, DIB_RGB_COLORS);

    for (int row = 0; row < height; row++) {
        memcpy(m_preallocatedScreen.data + row * width * 3, m_dibBuffer.data() + row * stride, width * 3);
    }

    if (m_frameCount == 0) {
        std::string filename = m_basePath + "images/first_screenshot.png";
        cv::imwrite(filename, m_preallocatedScreen);
        Logger::Dlog().info("Saved screenshot to: %s", filename.c_str());
    }

    SelectObject(hdcMem, hOldBitmap);
    DeleteObject(hBitmap);
    DeleteDC(hdcMem);
    ReleaseDC(m_hwnd, hdcWindow);

    m_frameCount++;

    return &m_preallocatedScreen;
}

void* AutoGame::readTemplate(const std::string& imagePath) {
    std::wstring wPath(imagePath.begin(), imagePath.end());
    
    WIN32_FIND_DATAW findData;
    HANDLE hFind = FindFirstFileW(wPath.c_str(), &findData);
    bool fileExists = (hFind != INVALID_HANDLE_VALUE);
    if (hFind != INVALID_HANDLE_VALUE) {
        FindClose(hFind);
    }
    
    if (!fileExists) {
        Logger::Dlog().error("File NOT found: %s", imagePath.c_str());
        return nullptr;
    }
    
    HANDLE hFile = CreateFileW(wPath.c_str(), GENERIC_READ, 0, nullptr, OPEN_EXISTING, 0, nullptr);
    if (hFile == INVALID_HANDLE_VALUE) {
        Logger::Dlog().error("Failed to open file: %s", imagePath.c_str());
        return nullptr;
    }
    
    DWORD fileSize = GetFileSize(hFile, nullptr);
    std::vector<uchar> buffer(fileSize);
    
    DWORD bytesRead = 0;
    ReadFile(hFile, buffer.data(), fileSize, &bytesRead, nullptr);
    CloseHandle(hFile);
    
    if (bytesRead != fileSize) {
        Logger::Dlog().error("Failed to read full file: %s", imagePath.c_str());
        return nullptr;
    }
    
    cv::Mat* templateImg = new cv::Mat(cv::imdecode(buffer, cv::IMREAD_UNCHANGED));
    
    if (templateImg->empty()) {
        Logger::Dlog().error("Failed to decode template: %s", imagePath.c_str());
        delete templateImg;
        return nullptr;
    }
    
    if (templateImg->channels() == 1) {
        cv::cvtColor(*templateImg, *templateImg, cv::COLOR_GRAY2BGR);
    } else if (templateImg->channels() == 4) {
        cv::cvtColor(*templateImg, *templateImg, cv::COLOR_BGRA2BGR);
    }
    
#if DEBUG_MODE
    // Logger::Dlog().info("Template loaded successfully, size: %dx%d, channels: %d", templateImg->cols, templateImg->rows, templateImg->channels());
#endif
    
    return templateImg;
}

bool AutoGame::findButton(const std::string& filename, int& outX, int& outY, double threshold)
{
    std::string fullPath = m_imagePath + filename;

    cv::Mat* screenPtr = static_cast<cv::Mat*>(captureScreen());
    if (!screenPtr || screenPtr->empty()) {
        Logger::Dlog().error("Screen capture failed");
        return false;
    }
    cv::Mat& screen = *screenPtr;

    cv::Scalar mean = cv::mean(screen);
    // Logger::Dlog().info("Screen mean (B,G,R): %f, %f, %f", mean[0], mean[1], mean[2]);

    cv::Mat* templatePtr = static_cast<cv::Mat*>(readTemplate(fullPath));
    if (!templatePtr || templatePtr->empty()) {
        return false;
    }
    cv::Mat& templateImg = *templatePtr;

    cv::Mat result;
    cv::matchTemplate(screen, templateImg, result, cv::TM_CCOEFF_NORMED);

    double minVal, maxVal;
    cv::Point minLoc, maxLoc;
    cv::minMaxLoc(result, &minVal, &maxVal, &minLoc, &maxLoc);

    /* Always print match confidence
    Logger::Dlog().info("Template: %s | Match confidence: %.4f | Threshold: %.2f | Result: %s",
                       filename.c_str(), maxVal, threshold, (maxVal >= threshold ? "FOUND" : "NOT FOUND"));
    */

    if (maxVal >= threshold) {
        outX = maxLoc.x + templateImg.cols / 2;
        outY = maxLoc.y + templateImg.rows / 2;

        Logger::Dlog().info("Found button: %s at (%d, %d) conf: %.3f", filename.c_str(), outX, outY, maxVal);
        delete templatePtr;
        return true;
    }

    delete templatePtr;
    Logger::Dlog().warning("Button not found: %s (max conf: %.3f, threshold: %.3f)", filename.c_str(), maxVal, threshold);
    return false;
}

void AutoGame::clickAt(int x, int y)
{
    SetForegroundWindow(m_hwnd);
    SetActiveWindow(m_hwnd);
    BringWindowToTop(m_hwnd);
    Sleep(50);

    RECT windowRect;
    typedef HRESULT(WINAPI* DwmGetWindowAttributeFunc)(HWND, DWORD, PVOID, DWORD);
    DwmGetWindowAttributeFunc DwmGetWindowAttributePtr = 
        (DwmGetWindowAttributeFunc)GetProcAddress(GetModuleHandle(L"dwmapi.dll"), "DwmGetWindowAttribute");
    
    if (DwmGetWindowAttributePtr) {
        DwmGetWindowAttributePtr(m_hwnd, 9, &windowRect, sizeof(RECT));
    } else {
        GetWindowRect(m_hwnd, &windowRect);
    }

    int screenX = windowRect.left + x;
    int screenY = windowRect.top + y;

#if DEBUG_MODE
    Logger::Dlog().info("Clicking at window-relative (%d, %d) = screen (%d, %d)", x, y, screenX, screenY);
#endif

    int screenWidth = GetSystemMetrics(SM_CXSCREEN);
    int screenHeight = GetSystemMetrics(SM_CYSCREEN);

    INPUT inputs[3] = {};

    inputs[0].type = INPUT_MOUSE;
    inputs[0].mi.dwFlags = MOUSEEVENTF_MOVE | MOUSEEVENTF_ABSOLUTE;
    inputs[0].mi.dx = (screenX * 65535) / (screenWidth - 1);
    inputs[0].mi.dy = (screenY * 65535) / (screenHeight - 1);

    inputs[1].type = INPUT_MOUSE;
    inputs[1].mi.dwFlags = MOUSEEVENTF_LEFTDOWN;

    inputs[2].type = INPUT_MOUSE;
    inputs[2].mi.dwFlags = MOUSEEVENTF_LEFTUP;

    SendInput(3, inputs, sizeof(INPUT));
    Sleep(50);

#if DEBUG_MODE
    // Logger::Dlog().info("Click completed!");
#endif
}

void AutoGame::pressFKey() {
    pressKey('F', true);
    Sleep(50);
    pressKey('F', false);
#if DEBUG_MODE
    Logger::Dlog().info("F key pressed!");
#endif
}

void AutoGame::pressKey(char key, bool press) {
    INPUT input = {};
    input.type = INPUT_KEYBOARD;
    input.ki.wVk = VkKeyScanA(key) & 0xFF;
    input.ki.dwFlags = press ? 0 : KEYEVENTF_KEYUP;
    SendInput(1, &input, sizeof(INPUT));
}

void AutoGame::clickLeftMouse() {
    INPUT input = {};
    input.type = INPUT_MOUSE;
    input.mi.dwFlags = MOUSEEVENTF_LEFTDOWN | MOUSEEVENTF_LEFTUP;
    SendInput(1, &input, sizeof(INPUT));
    Sleep(100);
#if DEBUG_MODE
    Logger::Dlog().info("Left click performed!");
#endif
}

void AutoGame::doubleClickAt(int x, int y)
{
    SetForegroundWindow(m_hwnd);
    SetActiveWindow(m_hwnd);
    BringWindowToTop(m_hwnd);
    Sleep(200);

    RECT windowRect;
    typedef HRESULT(WINAPI* DwmGetWindowAttributeFunc)(HWND, DWORD, PVOID, DWORD);
    DwmGetWindowAttributeFunc DwmGetWindowAttributePtr = 
        (DwmGetWindowAttributeFunc)GetProcAddress(GetModuleHandle(L"dwmapi.dll"), "DwmGetWindowAttribute");
    
    if (DwmGetWindowAttributePtr) {
        DwmGetWindowAttributePtr(m_hwnd, 9, &windowRect, sizeof(RECT));
    } else {
        GetWindowRect(m_hwnd, &windowRect);
    }

    int screenX = windowRect.left + x;
    int screenY = windowRect.top + y;

#if DEBUG_MODE
    Logger::Dlog().info("Double clicking at window-relative (%d, %d) = screen (%d, %d)", x, y, screenX, screenY);
#endif

    int screenWidth = GetSystemMetrics(SM_CXSCREEN);
    int screenHeight = GetSystemMetrics(SM_CYSCREEN);

    // First click
    INPUT inputs1[3] = {};
    inputs1[0].type = INPUT_MOUSE;
    inputs1[0].mi.dwFlags = MOUSEEVENTF_MOVE | MOUSEEVENTF_ABSOLUTE;
    inputs1[0].mi.dx = (screenX * 65535) / (screenWidth - 1);
    inputs1[0].mi.dy = (screenY * 65535) / (screenHeight - 1);
    inputs1[1].type = INPUT_MOUSE;
    inputs1[1].mi.dwFlags = MOUSEEVENTF_LEFTDOWN;
    inputs1[2].type = INPUT_MOUSE;
    inputs1[2].mi.dwFlags = MOUSEEVENTF_LEFTUP;
    SendInput(3, inputs1, sizeof(INPUT));
    Sleep(10);

    // Second click
    INPUT inputs2[3] = {};
    inputs2[0].type = INPUT_MOUSE;
    inputs2[0].mi.dwFlags = MOUSEEVENTF_MOVE | MOUSEEVENTF_ABSOLUTE;
    inputs2[0].mi.dx = (screenX * 65535) / (screenWidth - 1);
    inputs2[0].mi.dy = (screenY * 65535) / (screenHeight - 1);
    inputs2[1].type = INPUT_MOUSE;
    inputs2[1].mi.dwFlags = MOUSEEVENTF_LEFTDOWN;
    inputs2[2].type = INPUT_MOUSE;
    inputs2[2].mi.dwFlags = MOUSEEVENTF_LEFTUP;
    SendInput(3, inputs2, sizeof(INPUT));
    Sleep(200);

#if DEBUG_MODE
    Logger::Dlog().info("Double click completed!");
#endif
}

void AutoGame::run()
{
    if (!init()) return;

    m_running = true;

    auto programStartTime = std::chrono::steady_clock::now();
    auto endTime = programStartTime + std::chrono::minutes(m_totalMinutes);
    
    auto nowTime = std::chrono::system_clock::now();
    std::time_t nowTimeT = std::chrono::system_clock::to_time_t(nowTime);
    char timeBuf[64];
    ctime_s(timeBuf, sizeof(timeBuf), &nowTimeT);
    timeBuf[strlen(timeBuf) - 1] = '\0';

    Logger::Dlog().info("==========================================");
    Logger::Dlog().info("kesmj_dream Auto Farm Script v1.0");
    Logger::Dlog().info("==========================================");
    Logger::Dlog().info("Start time: %s", timeBuf);
    Logger::Dlog().info("Total runtime: %d minutes", m_totalMinutes);
    Logger::Dlog().info("Press Ctrl+C to stop");
    Logger::Dlog().info("");

    setForegroundWindow();

    Logger::Dlog().info("[DEBUG] Image path: %s", m_imagePath.c_str());
        Logger::Dlog().info("[DEBUG] Available images:");
        Logger::Dlog().info("  - enter1.png");
        Logger::Dlog().info("  - enter2.png");
        Logger::Dlog().info("  - exit1.png");
        Logger::Dlog().info("  - exit2.png");
        Logger::Dlog().info("  - exit3.png");
        Logger::Dlog().info("  - target1.png");
        Logger::Dlog().info("  - target2.png");

        while (m_running) {
            auto now = std::chrono::steady_clock::now();
            if (now >= endTime) {
                break;
            }

            static auto lastPrintTime = programStartTime;
            auto elapsed = std::chrono::duration_cast<std::chrono::seconds>(now - programStartTime).count();
            auto lastElapsed = std::chrono::duration_cast<std::chrono::seconds>(now - lastPrintTime).count();
            if (lastElapsed >= 300) {
                auto remaining = std::chrono::duration_cast<std::chrono::minutes>(endTime - now).count();
                Logger::Dlog().info("[INFO] Run: %ld min, Left: %ld min", elapsed / 60, remaining);
                lastPrintTime = now;
            }


            Logger::Dlog().info("[Step 1] Enter dungeon...");

            // enter1.png: 失败后3秒重试，重试失败则退出
            int enterX, enterY;
            if (!findButton("enter1.png", enterX, enterY)) {
                Logger::Dlog().warning("[Step 1] enter1.png not found, retry in 3s...");
                Sleep(3000);
                if (!findButton("enter1.png", enterX, enterY)) {
                    Logger::Dlog().error("[Step 1] enter1.png still not found, exiting...");
                    m_running = false;
                    break;
                }
            }
            clickAt(enterX, enterY);
            Sleep(1000);

            // enter2.png: 失败后3秒重试，重试失败则退出
            if (!findButton("enter2.png", enterX, enterY)) {
                Logger::Dlog().warning("[Step 1] enter2.png not found, retry in 3s...");
                Sleep(3000);
                if (!findButton("enter2.png", enterX, enterY)) {
                    Logger::Dlog().error("[Step 1] enter2.png still not found, exiting...");
                    m_running = false;
                    break;
                }
            }
            clickAt(enterX, enterY);
            Logger::Dlog().info("[Step 1] Clicked enter2.png");

            Sleep(10000);

            Logger::Dlog().info("[Step 2] Searching initial card...");
            int targetX, targetY;
            bool foundTarget = false;
            for (int retry = 0; retry < 2; retry++) {
                if (findButton("target1.png", targetX, targetY)) {
                    Logger::Dlog().info("[Step 2] Found target1 at (%d, %d), double click", targetX, targetY);
                    clickAt(targetX, targetY);
                    Sleep(200);
                    clickAt(targetX, targetY);
                    foundTarget = true;
                    break;
                }
                Sleep(1000);
            }

            if (foundTarget) {
                Logger::Dlog().info("[Step 3] Searching target2...");
                int target2X, target2Y;
                bool foundTarget2 = false;
                for (int retry = 0; retry < 4; retry++) {
                    if (findButton("target2.png", target2X, target2Y)) {
                        Logger::Dlog().info("[Step 3] Found target2 at (%d, %d)! Program exiting...", target2X, target2Y);
                        clickAt(target2X, target2Y);
                        m_running = false;
                        break;
                    }
                    Sleep(1000);
                }
                if (foundTarget2) {
                    break;
                }
            }

            if (!m_running) {
                break;
            }

            Logger::Dlog().info("[Step 4] Not found, exiting...");

            // exit1.png: 失败后3秒重试，重试失败则退出
            int exitX, exitY;
            if (!findButton("exit1.png", exitX, exitY)) {
                Logger::Dlog().warning("[Step 4] exit1.png not found, retry in 3s...");
                Sleep(3000);
                if (!findButton("exit1.png", exitX, exitY)) {
                    Logger::Dlog().error("[Step 4] exit1.png still not found, exiting...");
                    m_running = false;
                    break;
                }
            }
            clickAt(exitX, exitY);
            Sleep(200);

            // exit2.png: 失败后3秒重试，重试失败则退出
            if (!findButton("exit2.png", exitX, exitY)) {
                Logger::Dlog().warning("[Step 4] exit2.png not found, retry in 3s...");
                Sleep(3000);
                if (!findButton("exit2.png", exitX, exitY)) {
                    Logger::Dlog().error("[Step 4] exit2.png still not found, exiting...");
                    m_running = false;
                    break;
                }
            }
            clickAt(exitX, exitY);
            Sleep(200);

            // exit3.png: 失败后3秒重试，重试失败则退出
            if (!findButton("exit3.png", exitX, exitY)) {
                Logger::Dlog().warning("[Step 4] exit3.png not found, retry in 3s...");
                Sleep(3000);
                if (!findButton("exit3.png", exitX, exitY)) {
                    Logger::Dlog().error("[Step 4] exit3.png still not found, exiting...");
                    m_running = false;
                    break;
                }
            }
            clickAt(exitX, exitY);
            Logger::Dlog().info("[Step 4] Clicked exit3.png");

            Sleep(4000);
        }

    auto programEndTime = std::chrono::steady_clock::now();
    auto totalElapsed = std::chrono::duration_cast<std::chrono::seconds>(programEndTime - programStartTime).count();
    auto endTimeInfo = std::chrono::system_clock::now();
    std::time_t endTimeT = std::chrono::system_clock::to_time_t(endTimeInfo);
    char endTimeBuf[64];
    ctime_s(endTimeBuf, sizeof(endTimeBuf), &endTimeT);
    endTimeBuf[strlen(endTimeBuf) - 1] = '\0';

    Logger::Dlog().info("");
    Logger::Dlog().info("==========================================");
    Logger::Dlog().info("Program Ended");
    Logger::Dlog().info("==========================================");
    Logger::Dlog().info("End time: %s", endTimeBuf);
    Logger::Dlog().info("Total runtime: %ld hours %ld minutes", totalElapsed / 3600, (totalElapsed % 3600) / 60);
    Logger::Dlog().info("==========================================");
}

void AutoGame::stop() {
    m_running = false;
}