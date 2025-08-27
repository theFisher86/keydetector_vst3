@echo off
setlocal

:: Ensure script is run as administrator for installers
net session >nul 2>&1
if %errorLevel% NEQ 0 (
    echo Please run this script as Administrator.
    pause
    exit /b 1
)

echo === Installing prerequisites ===

:: Install Visual Studio 2022 Build Tools with C++ workload
echo Installing Visual Studio 2022 Build Tools (C++ workload)...
choco install visualstudio2022buildtools --package-parameters "--add Microsoft.VisualStudio.Workload.VCTools --includeRecommended --quiet --wait" -y

:: Install CMake
echo Installing CMake...
choco install cmake -y

:: Install Git if missing
git --version >nul 2>&1
if %errorLevel% NEQ 0 (
    echo Installing Git...
    choco install git -y
)

:: Clone JUCE into current directory if missing
if not exist JUCE (
    echo Cloning JUCE...
    git clone --depth=1 https://github.com/juce-framework/JUCE.git
) else (
    echo JUCE already present.
)

echo === Setup complete! ===
echo You may need to restart your shell for PATH changes to take effect.
pause
endlocal
