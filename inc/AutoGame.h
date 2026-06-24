#ifndef AUTOGAME_H
#define AUTOGAME_H

#include <string>
#include <Windows.h>
#include <opencv2/opencv.hpp>
#include <thread>
#include <mutex>
#include <chrono>

#define DEFAULT_TEMPLATE_THRESHOLD 0.80

class AutoGame {
public:
    AutoGame(const std::wstring& windowTitle, int totalMinutes);
    AutoGame(HWND hwnd, int totalMinutes);
    ~AutoGame();

    bool init();
    void run();
    void stop();

    static HWND FindWindowByProcessName(const std::string& processName);
    static HWND FindWeChatMiniProgramWindow();
    static HWND FindWindowByTitleFilter(const std::string& filter);
    static HWND FindWindowByPartialTitle(const std::wstring& partialTitle);

private:
    bool findButton(const std::string& filename, int& outX, int& outY, double threshold = 0.7);
    void* captureScreen();
    void* readTemplate(const std::string& imagePath);
    void clickAt(int x, int y);
    bool setForegroundWindow();

    void pressKey(char key, bool press);
    void clickLeftMouse();
    void doubleClickAt(int x, int y);
    void pressFKey();

private:
    std::wstring m_windowTitle;
    HWND m_hwnd;
    bool m_running;
    RECT m_windowRect;
    std::string m_basePath;
    std::string m_imagePath;
    int m_totalMinutes;

    std::mutex m_dataMutex;

    bool m_detectAreaCached;
    int m_cachedWindowWidth;
    int m_cachedWindowHeight;
    cv::Mat m_preallocatedScreen;
    std::vector<unsigned char> m_dibBuffer;
    int m_frameCount;

    std::string getExeDirectory();
};

#endif // AUTOGAME_H