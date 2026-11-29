# Fase 1 · Marco 1.1 — Fundação e viewport 3D

## Primeira entrega

Salvar este plano em `docs/marco-1.1.md` e conferir que o Git reconhece o arquivo para versionamento. Em seguida, implementar **apenas a subfase 1.1.1** e apresentar o diff e os resultados da compilação para sua revisão. A escrita e a implementação ficam pendentes enquanto o modo Planejamento estiver ativo.

## Subfases

| Subfase | Entrega e ponto de revisão |
|---|---|
| **1.1.1 — Build** | Criar o executável `EngineCross` em C++17 e os presets `mingw-debug` e `mingw-release` para Ninja e MinGW GCC 13.2. Fixar SDL3 `3.4.20`, GLM `1.0.3`, Dear ImGui `v1.92.8-docking` e ImGuizmo `1.10` via `FetchContent`. Incluir o código gerado pelo GLAD `2.0.8` para OpenGL 2.1 com extensões de framebuffer ARB e EXT. Compilar nos dois presets e conferir a DLL da SDL3 ao lado do executável. |
| **1.1.2 — Janela e loop** | Abrir uma janela SDL3 redimensionável e verificar o contexto OpenGL, o GLSL e as extensões no driver real. Manter explícita a sequência eventos → atualização → desenho → apresentação. Usar relógio monotônico e aguardar eventos durante a minimização. Revisar abertura, restauração, encerramento e liberação dos recursos gráficos. |
| **1.1.3 — Cena 3D** | Desenhar um grid no plano XZ e um cubo com teste de profundidade, luz ambiente e luz direcional em GLSL 1.20. Usar buffers de vértices e índices e uma câmera fixa para revisar projeção, iluminação e profundidade. |
| **1.1.4 — Docking** | Exibir a cena em um painel dockável do ImGui, usando uma textura com profundidade e framebuffer ARB ou EXT. Redimensionar a textura quando mudar a área útil em pixels. Validar a integração com `ImGuizmo::BeginFrame()` e revisar o painel dockado e flutuante. Se houver falha de suporte a framebuffer, levar o diagnóstico à revisão. |
| **1.1.5 — Câmera e desempenho** | Usar botão direito na viewport para olhar com o mouse, `WASD` para voar e a roda para ajustar a velocidade. Normalizar diagonais e liberar a captura ao soltar o botão ou perder o foco. Usar VSync no modo normal e adicionar `--benchmark` para a medição em Release. |

## Revisão e aceite

- Encerrar cada subfase com o diff, os pontos de entrada para leitura e os comandos de verificação com seus resultados. **Aguardar sua revisão antes de avançar.** Depois que o Marco 1.1 estiver aprovado, detalhar o Marco 1.2 a partir do código revisado.
- Usar nomes descritivos em inglês e comentários curtos em português. Explicar a sequência do frame, quem libera cada recurso e os pontos menos óbvios, como a conversão de coordenadas para pixels e o controle da captura do mouse.
- Confirmar o build em Debug e Release, a viewport dockável e a câmera fluida. Usar como referência de abertura rápida uma mediana abaixo de 1 segundo até o primeiro frame completo, em três execuções locais de Release.
- Exigir **FPS médio acima de 60 na Intel HD Graphics, com o editor maximizado e a viewport em resolução nativa**. Medir com VSync desligado, 5 segundos de aquecimento e 30 segundos de amostragem. Registrar resolução efetiva, FPS médio, percentil 95 do tempo de frame e estado do VSync.
