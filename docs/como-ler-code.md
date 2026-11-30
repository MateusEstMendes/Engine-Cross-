## Livro do EngineCross

| Capítulo | Arquivos, na ordem | Pergunta para guiar a leitura |
|---|---|---|
| 1. A engine acorda | main.cpp | Como SDL, janela e OpenGL são inicializados? O que acontece entre um evento e a apresentação do frame? |
| 2. O editor abre uma janela para a cena | editor.cpp → fly_camera.cpp → viewport_target.cpp | Como o mouse controla a câmera? Como a cena vira uma textura exibida no painel Viewport? |
| 3. O primeiro desenho | scene.cpp | Como o grid e o cubo passam de vértices e índices para pixels? Na primeira leitura, acompanhe o caminho sem documento aberto. |
| 4. Um esqueleto ganha pose | skeleton.hpp → skeleton.cpp → tests/skeleton_tests.cpp | Qual é a diferença entre transformação local, transformação global e pose de repouso? Por que o pai precisa ser avaliado antes do filho? |
| 5. Um arquivo vira um documento | rig_document.hpp → glb_import.cpp → Scene::replaceDocument | Como o GLB vira nós, malhas, skins e clipes? Em que momento o documento novo substitui o anterior? |
| 6. O tempo vira movimento | animation.hpp → animation.cpp → checkAnimation em tests/glb_tests.cpp | Como o tempo escolhe dois keyframes? Como o valor interpolado muda a pose local? Aqui entra o bool rotation que você perguntou. |
| 7. A pose deforma a malha | skinning.cpp → Scene::updateGeometry → Scene::draw | Como a pose global do osso chega ao vértice? Leia o caminho escalar primeiro e depois compare com o SSE2. |
| 8. Um clique encontra um osso | bone_overlay.cpp → trechos de seleção em editor.cpp → Scene::selectBone | Como um ponto 3D vira um ponto na imagem? Como a lista e a viewport selecionam o mesmo ID? |
| 9. Um rig nasce dentro do editor | native_rig.cpp → native_editor.cpp → tests/native_rig_tests.cpp | Como uma edição no antebraço chega à mão e à espada? O que acontece se você tentar criar um ciclo? |
| 10. Como tudo é montado e verificado | CMakeLists.txt → CMakePresets.json → tests/editor_integration.cpp → benchmark.cpp | Quais arquivos formam cada alvo? O que os testes exercitam e o que o benchmark mede? |