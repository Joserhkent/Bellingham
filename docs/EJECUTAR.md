# Ejecutar grafiK en Windows, Linux y macOS

Requisitos: GPU con OpenGL 3.3 y CPU x86-64 con AVX2 (2013 o posterior) para el ejecutable repartible.

## Windows, sin compilar (recomendado)
1. Descomprima `grafiK-windows.zip` completo.
2. Abra `grafiK.exe`. Si SmartScreen avisa (el ejecutable no está firmado): *Más información → Ejecutar de todas formas*.

El zip se genera en Linux con `tools/empaquetar_windows.sh` (requiere Docker).

## Windows, compilando
Instale [CMake](https://cmake.org) y Visual Studio 2022 con «Desarrollo para el escritorio con C++» y abra `run.bat`.
La primera vez descarga las bibliotecas (necesita Internet) y tarda varios minutos.

## Linux
```bash
sudo apt install -y git cmake build-essential pkg-config libglfw3-dev libglm-dev libassimp-dev libimgui-dev \
  libstb-dev nlohmann-json3-dev libcurl4-openssl-dev libespeak-ng-dev espeak-ng libgl-dev
./run.sh
```
Las bibliotecas que falten se descargan y compilan solas; para compilar GLFW y libcurl hacen falta
`xorg-dev libwayland-dev libxkbcommon-dev libssl-dev`.

## macOS
`xcode-select --install`, CMake y `./run.sh` (no probado en un equipo real).

## Copiar el proyecto a otra persona
Copie todo menos `build*/`, `logs/`, `results/`, `data/` (privado) y, si no va a hacer commits, `.git/`.
`models/whisper/` se puede copiar o descargar (`tools/descargar_modelos.sh` / `.bat`). Use `git submodule update --init` si clona.

`external/espeak-ng-data` son los datos de eSpeak NG 1.52.0 (GPL-3.0) en español e inglés, los que usa la voz
cuando la biblioteca se compila con el proyecto.
