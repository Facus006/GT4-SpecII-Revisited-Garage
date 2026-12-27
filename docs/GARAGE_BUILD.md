# Cómo se compiló el gt4r.exe de Windows

Es la compilación **normal, no la variante VR** (`GT3R_XR=OFF`). Es una compilación cruzada desde Linux con MinGW-w64.
No se probó compilar esta versión modificada con Visual Studio; el proyecto original lo admite (`docs/BUILDING.md`).

## Entorno usado

| Cosa | Versión |
|---|---|
| Sistema | Ubuntu 24.04.5 LTS x86_64 |
| Compilador | x86_64-w64-mingw32-g++ (GCC) 13, variante **posix** (paquete 13.2.0-6ubuntu1+26.1) |
| MinGW-w64 | 11.0.1-3build1 |
| CMake | 3.28.3 |
| Ninja | 1.11.1 |
| Git | 2.43.0 |
| ccache | 4.9.1 (opcional, solo acelera) |

```bash
sudo apt-get install git cmake ninja-build ccache mingw-w64 g++-mingw-w64-x86-64-posix
sudo update-alternatives --set x86_64-w64-mingw32-gcc /usr/bin/x86_64-w64-mingw32-gcc-posix
sudo update-alternatives --set x86_64-w64-mingw32-g++ /usr/bin/x86_64-w64-mingw32-g++-posix
```

## Comandos

Desde la carpeta del repositorio, clonado con `--recursive` (el toolchain va con ruta absoluta):

```bash
cmake -S . -B ../build-win -G Ninja \
  -DCMAKE_TOOLCHAIN_FILE="$PWD/engine/gt3r/cmake/mingw-w64.cmake" \
  -DCMAKE_BUILD_TYPE=Release \
  -DGT3R_FETCH_SDL=ON \
  -DGT4R_BUILD_TESTS=OFF \
  -DCMAKE_EXE_LINKER_FLAGS="-static -static-libgcc -static-libstdc++" \
  -DCMAKE_C_COMPILER_LAUNCHER=ccache -DCMAKE_CXX_COMPILER_LAUNCHER=ccache

ninja -C ../build-win gt4r

# el exe que se entregó es este mismo, sin símbolos y con otro nombre
x86_64-w64-mingw32-strip -o gt4r_gtauto.exe ../build-win/gt4r.exe
```

La carpeta de compilación original se llamaba distinto; las opciones son las de su `CMakeCache.txt`.
El resto quedó por defecto: `GT3R_XR=OFF`, `GT3R_SDL_SHARED=OFF`, `GT3R_GLES=ON`, `GT3R_ANGLE_DIR` vacío, `BUILD_LTO=OFF`.

Si agregás un `.cpp` nuevo, volvé a correr el `cmake` de arriba para que lo tome.

## Dependencias

CMake las baja y compila solo la primera vez (necesita internet y acceso a GitHub):

| Biblioteca | Versión | Commit usado |
|---|---|---|
| SDL3 | release-3.4.22, con los parches de `engine/gt3r/cmake/patches` | 4efb4a0d95e8187a77f2574d197e6843e483c5bf |
| zlib | v1.3.1 | 51b7f2abdade71cd9bb0e7a373ef2610ec6f9daf |
| zstd | v1.5.7 | f8745da6ff1ad1e7bab384bd1f9d742439278e99 |
| libchdr | v0.3.0 | 93d8c239ff0d4e8d7722985992649fce12d2463b |
| Speex | Speex-1.2.1 | 5dceaaf3e23ee7fd17c80cb5f02a838fd6c18e01 |

## DLL al lado del exe

- **libEGL.dll** y **libGLESv2.dll** (ANGLE): las usa el modo OpenGL ES, para placas sin Vulkan. No las genera esta compilación:
  son las que vienen con el paquete oficial v1.1.1. Alcanza con dejar el exe en esa misma carpeta.
- **SDL3.dll** y **openxr_loader.dll**: no hacen falta para este exe (SDL va adentro y no es la variante VR). Las usa el
  `gt4r.exe` oficial de esa carpeta, así que no las borres si lo seguís usando.
- Todo lo demás que importa el exe es de Windows.

En Windows, cloná con `git config --global core.autocrlf false`: CMake aplica los parches de `patches/engine` al configurar, y con otros fines de línea fallan.

## Pruebas

```bash
cmake -S . -B ../build-linux -G Ninja -DCMAKE_BUILD_TYPE=Release   # compilación nativa de Linux
ninja -C ../build-linux gt4r_tests && ../build-linux/gt4r_tests    # sin disco
```

Con `GT4R_DISC=/ruta/al/disco.iso` corren también las que leen el disco. Resultado de esta versión sin disco: 526 corridas, 0 fallas.
