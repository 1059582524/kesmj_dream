@echo off
echo ========================================
echo Yihuan Auto Fishing - Build Release
echo ========================================
echo.

REM Set paths
set PROJECT_ROOT=c:\Users\10595\VS_projects_c++\yihuan
set RELEASE_DIR=%PROJECT_ROOT%\x64\Release
set PUBLISH_DIR=%PROJECT_ROOT%\publish
set OPENCV_BIN=C:\opencv\build\x64\vc16\bin

REM Create publish directory
echo [1/5] Creating publish directory...
if exist "%PUBLISH_DIR%" rmdir /s /q "%PUBLISH_DIR%"
mkdir "%PUBLISH_DIR%"
mkdir "%PUBLISH_DIR%\images"
echo Done.
echo.

REM Copy executable
echo [2/5] Copying executable...
if exist "%RELEASE_DIR%\yihuan.exe" (
    copy "%RELEASE_DIR%\yihuan.exe" "%PUBLISH_DIR%\" >nul
    echo Done: yihuan.exe
) else (
    echo ERROR: yihuan.exe not found! Please build Release version first.
    pause
    exit /b 1
)
echo.

REM Copy images folder
echo [3/5] Copying images folder...
if exist "%PROJECT_ROOT%\images" (
    xcopy "%PROJECT_ROOT%\images\*" "%PUBLISH_DIR%\images\" /y >nul
    echo Done: images folder
) else (
    echo ERROR: images folder not found!
    pause
    exit /b 1
)
echo.

REM Copy OpenCV DLL
echo [4/5] Copying OpenCV DLL...
if exist "%OPENCV_BIN%\opencv_world4120.dll" (
    copy "%OPENCV_BIN%\opencv_world4120.dll" "%PUBLISH_DIR%\" >nul
    echo Done: opencv_world4120.dll
) else (
    echo WARNING: opencv_world4120.dll not found! Please copy manually.
)
echo.

REM Copy VC++ runtime
echo [5/5] Copying VC++ runtime...
if exist "C:\Windows\System32\msvcp140.dll" (
    copy "C:\Windows\System32\msvcp140.dll" "%PUBLISH_DIR%\" >nul
    echo Done: msvcp140.dll
) else (
    echo WARNING: msvcp140.dll not found
)

if exist "C:\Windows\System32\vcruntime140.dll" (
    copy "C:\Windows\System32\vcruntime140.dll" "%PUBLISH_DIR%\" >nul
    echo Done: vcruntime140.dll
) else (
    echo WARNING: vcruntime140.dll not found
)

if exist "C:\Windows\System32\vcruntime140_1.dll" (
    copy "C:\Windows\System32\vcruntime140_1.dll" "%PUBLISH_DIR%\" >nul
    echo Done: vcruntime140_1.dll
) else (
    echo WARNING: vcruntime140_1.dll not found
)
echo.

REM Create readme
echo Creating readme.txt...
(
echo Yihuan Auto Fishing Program - README
echo.
echo Requirements:
echo - Windows 10/11 (64-bit)
echo - VC++ runtime library
echo.
echo Usage:
echo 1. Run yihuan.exe
echo 2. Follow the instructions
echo 3. Make sure images folder is complete
echo.
echo Files:
echo - yihuan.exe: Main program
echo - images/: Template images for game interface recognition
echo - *.dll: Required libraries
echo.
echo Notes:
echo - Run as administrator recommended
echo - Check DLL files if program fails to start
) > "%PUBLISH_DIR%\readme.txt"
echo Done: readme.txt
echo.

REM Done
echo ========================================
echo Build complete!
echo Publish directory: %PUBLISH_DIR%
echo ========================================
echo.
echo Next steps:
echo 1. Check files in %PUBLISH_DIR%
echo 2. Test yihuan.exe
echo 3. Zip the folder and distribute
echo.
pause