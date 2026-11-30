# Engine-Cross-
This project i want to make an engine for anyone to make their games easily as possible even if their hardware isnt one of the Best ones

## Build no Windows

Use CMake 3.24 ou superior, Ninja, Git e MinGW-w64 GCC 13.2 no `PATH`.
O CMake baixa as dependências na primeira configuração. O GLAD já está
gerado em `third_party/glad` para OpenGL 2.1 com
`GL_ARB_framebuffer_object` e `GL_EXT_framebuffer_object`.

```powershell
cmake --preset mingw-debug
cmake --build --preset mingw-debug
.\build\mingw-debug\bin\EngineCross.exe

cmake --preset mingw-release
cmake --build --preset mingw-release
.\build\mingw-release\bin\EngineCross.exe
```

Cada preset gera `EngineCross.exe` e `SDL3.dll` no mesmo diretório `bin`.
O executável abre o editor em uma janela OpenGL redimensionável. O painel
Viewport mostra o grid no plano XZ e o cubo iluminado. Arraste a aba para
soltar o painel e use os alvos de acoplamento para encaixá-lo novamente.
O terminal registra o renderizador, as versões de OpenGL e GLSL, a extensão
de framebuffer usada e o tempo até o primeiro frame apresentado.
