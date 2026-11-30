# Fase 1 · Marco 1.2 — Esqueletos, importação `.glb` e rig de blocos

## Objetivo

Abrir um `.glb` animado e ver a malha deformar na viewport. Criar também um braço com espada dentro do editor, usando ossos hierárquicos e peças rígidas anexadas. Nos dois fluxos, a hierarquia fica visível e o mesmo osso pode ser selecionado pela lista ou pela viewport.

A implementação parte da [viewport do Marco 1.1](marco-1.1.md) e usa C++17, SDL3, OpenGL 2.1 e GLSL 1.20. Os rigs importados e nativos compartilham o modelo de esqueleto e pose que receberá os controles do Marco 1.3.

## Subfases

| Subfase | Entrega | Verificação |
| --- | --- | --- |
| **1.2.1 — Esqueleto e pose** | Criar o modelo C++ com IDs estáveis, hierarquia de nós, transformações locais e globais, pose de repouso e pose atual. Preservar nós intermediários que influenciam os ossos. | Uma cadeia raiz → braço → antebraço → mão propaga transformações na ordem correta. Um nó intermediário afeta seus descendentes. O modelo rejeita ciclos. |
| **1.2.2 — Importação `.glb`** | Fixar `cgltf v1.15` via `FetchContent`. Abrir `.glb` por caminho no editor ou arrastando o arquivo para a janela. Ler a cena padrão, malhas trianguladas, `nodes`, `skins`, matrizes inversas de bind e pesos. Preparar e validar o novo documento antes de substituir o atual. | Carregar uma malha de teste e conferir a pose inicial, a hierarquia e os vínculos entre vértices e ossos. Um arquivo inválido ou incompatível produz um diagnóstico e preserva o documento aberto. |
| **1.2.3 — Reprodução de clipes** | Importar canais de translação, rotação e escala. Implementar `STEP`, `LINEAR` e `CUBICSPLINE` conforme glTF. Adicionar seleção de clipe, reprodução, pausa, retorno ao início e repetição. | Conferir poses esperadas no início, no meio e no fim dos clipes. A troca de clipe recompõe a pose de repouso antes de aplicar os novos canais. |
| **1.2.4 — Skinning na CPU com SSE2** | Calcular as matrizes dos ossos uma vez por pose. Deformar posições e normais em buffers contíguos reutilizados e atualizar o VBO da malha. Usar uma implementação escalar como referência para verificar o caminho SSE2. | Uma malha ligada a dois ossos dobra nos pontos esperados. As saídas escalar e SSE2 coincidem dentro da tolerância numérica. Um acessório rígido acompanha a mão sem deformar. |
| **1.2.5 — Hierarquia e seleção de ossos** | Criar o painel dockável **Hierarquia** e desenhar os ossos como octaedros em wireframe. Desenhar a sobreposição depois da malha, limpando apenas a profundidade. Usar a projeção da cena para selecionar por clique, respeitando os limites da viewport e a captura da câmera. | Selecionar na lista destaca o osso na cena e vice-versa. Ossos atrás da malha continuam selecionáveis. Conferir ossos sobrepostos, painel flutuante e viewport redimensionada. |
| **1.2.6 — Gerador e editor de rig nativo** | Criar rigs do zero ou a partir do preset **Braço com espada**. Adicionar, renomear e trocar o pai de ossos, editar transformações locais numericamente e anexar blocos, lâminas e cápsulas. A troca de pai preserva a transformação local do osso. | Montar a cadeia braço → antebraço → mão, anexar a espada e mover numericamente o antebraço. A mão e a espada acompanham a transformação. Uma tentativa de criar ciclo é rejeitada. |
| **1.2.7 — Integração e aceite** | Revisar os dois fluxos completos, documentar o subset aceito do `.glb` e repetir os builds e medições no hardware local. | Abrir um `.glb` animado, montar o rig nativo e repetir o benchmark com o editor maximizado. Conferir que trocar de documento libera os recursos anteriores. |

## Escopo técnico proposto

- Importar `.glb` autocontido, com malhas trianguladas, skins e até quatro influências por vértice. Preservar a ordem de `skin.joints` para manter o vínculo com os pesos e as matrizes inversas de bind. Usar a cor base do material com a iluminação atual. O importador informa quando um recurso incompatível impede a abertura. [cgltf v1.15](https://github.com/jkuhlmann/cgltf/tree/v1.15) · [Especificação glTF 2.0](https://registry.khronos.org/glTF/specs/2.0/glTF-2.0.html#skins)
- Texturas, morph targets, compressão Draco/Meshopt e `.gltf` com arquivos externos ficam fora deste marco.
- Gizmos `W/E/R`, IK, espelhamento e undo/redo entram no Marco 1.3. Criação de keyframes, timeline, edição de curvas e salvamento `.rig.json` / `.anim.json` entram no Marco 1.4.

## Desempenho e aceite

- Compilar com os presets `mingw-debug` e `mingw-release`. Preservar o benchmark do Marco 1.1 como referência.
- Medir um `.glb` low-poly de aproximadamente até 2.500 vértices com o clipe em reprodução na Intel HD Graphics. Usar o editor maximizado, a viewport na resolução efetiva do framebuffer, VSync desligado, 5 segundos de aquecimento e 30 segundos de amostragem.
- A meta proposta para esse cenário é **mais de 60 FPS médios**, sujeita à aprovação. Registrar resolução efetiva, FPS, p95 do tempo de frame e tempo de skinning. Usar a mesma malha e pose na comparação entre as implementações escalar e SSE2.

## Revisão por subfase

Começar pela **1.2.1 — Esqueleto e pose** após a autorização. Em cada subfase, entregar um commit, o diff, os pontos de entrada para leitura e os comandos de verificação com seus resultados. Aguardar revisão e autorização antes de avançar.
