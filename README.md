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

Na cena, segure o botão direito para olhar com o mouse e voar com `WASD`.
A roda ajusta a velocidade. A captura é liberada ao soltar o botão direito
ou quando a janela perde o foco.

O editor usa VSync no modo normal. Para medir a Release, execute
`.\build\mingw-release\bin\EngineCross.exe --benchmark`. O editor abre
maximizado, desliga o VSync e mede a viewport na resolução do framebuffer
após 5 segundos de aquecimento. Ele encerra ao completar 30 segundos de
amostragem e informa a resolução efetiva, o FPS médio e o p95 do tempo de frame.

## Esqueletos e animação

Em **Arquivo → Abrir GLB…**, digite o caminho do arquivo. Também é possível
arrastá-lo para a janela. Abra `tests/fixtures/ribbon.glb`, escolha um clipe
no painel **Animação** e clique em **Reproduzir**. Selecione um osso pela
lista **Hierarquia** ou diretamente na **Viewport**.

Em **Arquivo → Braço com espada**, selecione **Antebraço**, altere a rotação
local em **Rig nativo** e clique em **Aplicar**. Para montar seu próprio rig,
use **Arquivo → Novo rig vazio**, adicione ossos e anexe uma peça ao osso
selecionado.

O subset GLB aceito, os comandos de teste e as medições locais estão no
[Marco 1.2](docs/marco-1.2.md#aceite).
