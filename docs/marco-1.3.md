# Fase 1 · Marco 1.3 — Pose Mode, IK de dois ossos e espelhamento

## Objetivo

Posar rigs nativos e importados na viewport em FK ou IK. Selecionar ossos por clique ou pela hierarquia, manipular a pose com gizmos ou puxar a mão e o pé diretamente na viewport. Poder copiar, espelhar, desfazer e refazer as edições.

A implementação parte do [Marco 1.2](marco-1.2.md). Gizmos, IK e utilitários editam a pose atual pelo mesmo histórico. Cada gesto ou comando corresponde a uma única ação de Undo.

## Subfases

| Subfase | Entrega | Verificação |
| --- | --- | --- |
| **1.3.1 — Pose Mode e histórico** | Editar a pose atual preservando a pose de repouso. Ao entrar no modo a partir de um clipe, pausar na pose exibida. Fazer o skinning reagir a qualquer edição da pose. Adicionar `Ctrl+Z` para desfazer, `Ctrl+Y` para refazer e `Esc` para cancelar o gesto ativo. | Malha, ossos e acessórios acompanham a edição no mesmo frame. Um arraste gera uma ação ao soltar o mouse. Cancelar restaura a pose anterior. Trocar de documento limpa o histórico. |
| **1.3.2 — Gizmos FK** | Reusar a seleção por clique e pela hierarquia. Ligar `Q` a **Selecionar**, `W` a **Mover**, `E` a **Rotacionar** e `R` a **Escalar**. Usar ImGuizmo no retângulo da imagem da viewport e converter o resultado para o espaço local do osso, relativo ao pai. | Selecionar pelas duas entradas e testar os eixos com um pai rotacionado. Conferir viewport flutuante, redimensionamento e escala de tela. O gizmo tem prioridade sobre a seleção por clique, e o botão direito continua reservado à câmera. |
| **1.3.3 — IK analítico de dois ossos** | Configurar cadeias raiz → articulação → extremidade e alternar explicitamente entre FK e IK. Em IK, usar `W` para puxar a mão ou o pé diretamente na viewport ou mover o alvo por eixo. Mover o *pole target* separadamente para orientar a dobra. | Puxar a mão do braço com espada e o pé de uma perna, mantendo a raiz e os comprimentos. Configurar e testar uma cadeia em um `.glb`. Verificar alcance, casos degenerados, troca para FK e histórico da cadeia inteira. |
| **1.3.4 — Utilitários de pose** | Adicionar **Reset Pose**, **Copiar Pose**, **Colar Pose** e **Espelhar** com as opções L → R, R → L ou troca dos lados. Copiar em memória dentro do mesmo rig. Registrar pares por ID, com sugestão por nomes e confirmação no editor. Espelhar em relação à pose de repouso no plano `YZ` do rig. | Testar pares com eixos locais diferentes, ossos sem par e duas trocas consecutivas. Cada comando altera todos os ossos envolvidos em uma única ação de Undo/Redo. |
| **1.3.5 — Integração e aceite** | Executar os fluxos completos com um `.glb` e um rig nativo. Rodar os testes nos presets `mingw-debug` e `mingw-release` e medir o editor durante uma sessão de pose na Intel HD Graphics. | Posar um braço em FK, mover a mão em IK com a espada anexada, dobrar uma perna pelo *pole*, espelhar e desfazer/refazer cada operação. Registrar FPS médio e p95 do tempo de frame. |

## Interação e aceite da 1.3.3

1. **Configurar a cadeia.** Registrar os três ossos por ID e validar os vínculos de pai e filho. O preset **Braço com espada** já abre com ombro, cotovelo e mão configurados. No editor, escolher os três ossos pela hierarquia para configurar cadeias em rigs nativos ou importados.
2. **Resolver a cadeia.** Manter a raiz parada e preservar os comprimentos dos dois segmentos. Usar a dobra da pose atual como referência ao iniciar o gesto. A extremidade acompanha o alvo dentro do alcance e para no limite quando o alvo fica fora dele. O *pole target* define a direção da dobra. Testar extensão total, alvo coincidente com a raiz e *pole* alinhado.
3. **Manipular na viewport.** Em **Modo Pose → IK**, `W` permite arrastar uma extremidade configurada no plano da câmera ou mover seu alvo pelo gizmo de eixo. Exibir o *pole target* da cadeia selecionada e permitir seu arraste separado. O botão direito continua reservado à câmera. Ao voltar para FK, manter a pose resolvida.
4. **Aplicar e verificar a pose.** Atualizar a cadeia inteira antes de desenhar a malha, os ossos e os acessórios. Cada soltura registra uma única ação. `Esc` restaura a pose anterior e `Ctrl+Z` e `Ctrl+Y` operam sobre a cadeia inteira. Rodar os testes em `mingw-debug` e `mingw-release`.

O primeiro aceite na viewport é puxar a mão para perto do ombro e ver o cotovelo dobrar com a espada anexada. Ao puxar além do alcance, o braço para estendido. Um único `Ctrl+Z` restaura a pose de todo o braço. Repetir o fluxo na perna e em um `.glb` com uma cadeia configurada.

A referência para pegar e arrastar membros é o [Ragdoll para Blender](https://github.com/ragdolldynamics/ragdoll-blender). Este marco implementa o gesto com IK analítico. Contatos, gravidade e articulação de corpo inteiro ficam para uma etapa própria.

### Usar a entrega 1.3.3

1. Abra **Arquivo → Braço com espada** e selecione **Modo Pose**, **IK** e **W Mover**. Arraste o círculo azul da mão na imagem. Com a cadeia selecionada, arraste um eixo do gizmo para mover o alvo em **Local** ou **Global**.
2. Arraste o losango laranja para mudar a dobra. O pole fica na posição escolhida enquanto os pivôs da cadeia correspondem à pose do gesto. Soltar confirma uma ação para a cadeia e seu pole. **Esc** cancela, **Ctrl+Z** desfaz e **Ctrl+Y** refaz. **FK** retoma os gizmos de osso na pose resolvida.
3. Em outro rig, use **Configurar cadeia IK** e clique na raiz, na articulação filha e na extremidade filha pela **Hierarquia**. Um nó intermediário importado pode ser usado como articulação. As cadeias ficam em memória no documento aberto.

No preset **Braço com espada**, a mão e o cotovelo são juntas conectadas. Em **FK**, use **W** no osso **Braço** para mover o conjunto e **E** para girar as juntas. Para puxar a mão, use **IK → W**.

O solver mede os segmentos na pose atual ao iniciar cada gesto. A decomposição TRS com Gram–Schmidt elimina o cisalhamento da raiz e da articulação locais e conserva suas escalas. Sob escala não uniforme, o solver pode ajustar a magnitude dos deslocamentos locais da articulação e da extremidade para manter o alvo e os comprimentos no espaço do rig. Segmentos de comprimento zero e bases singulares ficam indisponíveis para arraste.

### Usar a entrega 1.3.4

No painel **Pose**, abra **Utilitários** para usar **Reset Pose**, **Copiar Pose**, **Colar Pose** ou **Espelhar**. A cópia guarda a pose inteira em memória enquanto o documento está aberto. Reset, colagem e espelhamento usam uma ação de histórico por comando que altera a pose.

Em **Pares de espelhamento**, registre os IDs escolhendo os ossos esquerdo e direito, ou confirme uma sugestão por nome. São reconhecidos prefixos e sufixos como `L_`, `Right-` e `.R`. Os pares ficam em memória no documento aberto. Escolha **L → R**, **R → L** ou **Trocar lados**. A operação reflete o movimento relativo ao repouso no plano `YZ` do rig. Ossos sem par mantêm sua pose local e acompanham eventuais mudanças nos pais.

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
