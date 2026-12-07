@echo off
REM Needs: Visual Studio 2022 (Desktop C++ workload), CMake, Git
cmake -B build -G "Visual Studio 17 2022" -A x64 || exit /b 1
cmake --build build --config Release --parallel || exit /b 1
echo.
echo Done. Output: build\BobPatriarch_artefacts\Release\VST3\Bob Patriarch.vst3
echo The DLL inside is: Bob Patriarch.vst3\Contents\x86_64-win\Bob Patriarch.vst3
pause
