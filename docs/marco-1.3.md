# Fase 1 · Marco 1.3 — Pose Mode, IK de dois ossos e espelhamento

## Objetivo

Posar rigs nativos e importados na viewport em FK ou IK. Selecionar ossos por clique ou pela hierarquia, manipular a pose com gizmos e poder copiar, espelhar, desfazer e refazer as edições.

A implementação parte do [Marco 1.2](marco-1.2.md). Gizmos, IK e utilitários editam a pose atual pelo mesmo histórico. Cada gesto ou comando corresponde a uma única ação de Undo.

## Subfases

| Subfase | Entrega | Verificação |
| --- | --- | --- |
| **1.3.1 — Pose Mode e histórico** | Editar a pose atual preservando a pose de repouso. Ao entrar no modo a partir de um clipe, pausar na pose exibida. Fazer o skinning reagir a qualquer edição da pose. Adicionar `Ctrl+Z` para desfazer, `Ctrl+Y` para refazer e `Esc` para cancelar o gesto ativo. | Malha, ossos e acessórios acompanham a edição no mesmo frame. Um arraste gera uma ação ao soltar o mouse. Cancelar restaura a pose anterior. Trocar de documento limpa o histórico. |
| **1.3.2 — Gizmos FK** | Reusar a seleção por clique e pela hierarquia. Ligar `Q` a **Selecionar**, `W` a **Mover**, `E` a **Rotacionar** e `R` a **Escalar**. Usar ImGuizmo no retângulo da imagem da viewport e converter o resultado para o espaço local do osso, relativo ao pai. | Selecionar pelas duas entradas e testar os eixos com um pai rotacionado. Conferir viewport flutuante, redimensionamento e escala de tela. O gizmo tem prioridade sobre a seleção por clique, e o botão direito continua reservado à câmera. |
| **1.3.3 — IK analítico de dois ossos** | Configurar cadeias raiz → articulação → extremidade. Usar `W` para mover o alvo da mão ou do pé e o *pole target* do cotovelo ou joelho. Preservar o comprimento dos segmentos e manter a pose resolvida ao voltar para FK. | Testar o braço com espada e uma perna. A extremidade atinge alvos alcançáveis, chega ao limite para alvos fora do alcance e dobra na direção do *pole*. Testar extensão total, alvo coincidente com a raiz e *pole* alinhado. Desfazer um arraste restaura a cadeia inteira. |
| **1.3.4 — Utilitários de pose** | Adicionar **Reset Pose**, **Copiar Pose**, **Colar Pose** e **Espelhar** com as opções L → R, R → L ou troca dos lados. Copiar em memória dentro do mesmo rig. Registrar pares por ID, com sugestão por nomes e confirmação no editor. Espelhar em relação à pose de repouso no plano `YZ` do rig. | Testar pares com eixos locais diferentes, ossos sem par e duas trocas consecutivas. Cada comando altera todos os ossos envolvidos em uma única ação de Undo/Redo. |
| **1.3.5 — Integração e aceite** | Executar os fluxos completos com um `.glb` e um rig nativo. Rodar os testes nos presets `mingw-debug` e `mingw-release` e medir o editor durante uma sessão de pose na Intel HD Graphics. | Posar um braço em FK, mover a mão em IK com a espada anexada, dobrar uma perna pelo *pole*, espelhar e desfazer/refazer cada operação. Registrar FPS médio e p95 do tempo de frame. |

## Escopo técnico proposto

- `W` e `E` oferecem os modos **Local** e **Global**. Para `R`, usar escala por eixo em **Local** e escala uniforme em **Global**. O `SCALE` padrão do ImGuizmo 1.10 opera em eixos locais. Escalar por eixo global um osso rotacionado pode introduzir cisalhamento na transformação local. [ImGuizmo 1.10](https://github.com/CedricGuillemet/ImGuizmo/blob/1.10/src/ImGuizmo.cpp)
- O IK atua nas cadeias configuradas e grava o resultado na pose atual. A espada acompanha a mão pelo vínculo rígido do Marco 1.2.
- Keyframes, timeline e salvamento ficam para o Marco 1.4.

## Desempenho e aceite

- Compilar e rodar o CTest com `mingw-debug` e `mingw-release`.
- Medir uma sessão de edição de pose na Intel HD Graphics e registrar a resolução efetiva da viewport, o FPS médio e o p95 do tempo de frame. A meta proposta é **mais de 60 FPS médios**.
- O marco está concluído quando for possível posicionar membros em FK com `W/E/R` ou em IK nas cadeias configuradas e espelhar, desfazer e refazer as poses de forma consistente.

## Revisão por subfase

Começar pela **1.3.1 — Pose Mode e histórico** após a aprovação do plano. Entregar cada subfase em seu próprio commit, com o diff, os pontos de entrada para revisão e os comandos de verificação com seus resultados.
