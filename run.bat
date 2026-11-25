@echo off
rem Compila y ejecuta grafiK en Windows (requiere CMake y Visual Studio 2022 con C++).
cd /d "%~dp0"
if exist grafiK.exe (
    grafiK.exe %*
    goto fin
)
if not exist models\whisper\ggml-small-q5_1.bin if not exist models\whisper\ggml-base-q5_1.bin call tools\descargar_modelos.bat
cmake -S . -B build-win || goto error
cmake --build build-win --config Release --parallel --target grafiK || goto error
if exist build-win\Release\grafiK.exe (build-win\Release\grafiK.exe %*) else (build-win\grafiK.exe %*)
goto fin
:error
echo.
echo No se pudo compilar. Revise los mensajes anteriores.
:fin
pause
