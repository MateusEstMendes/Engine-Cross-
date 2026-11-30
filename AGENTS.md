# Instruções para trabalhar no EngineCross

## Autorizações e entregas

- Peça autorização antes de fazer cada mudança. A autorização vale para o escopo descrito. Se o escopo mudar ou uma nova subfase começar, peça nova autorização.
- Siga o plano aprovado do marco em andamento. Entregue uma subfase por vez e aguarde a revisão e a autorização do usuário antes de avançar.
- Registre cada mudança ou entrega autorizada em um commit. Inclua no commit somente os arquivos da entrega e preserve as alterações preexistentes do usuário.
- Ao entregar uma subfase, informe o hash do commit, como consultar o diff, os pontos de entrada para revisão e os comandos de verificação com seus resultados.

## Código e verificação

- Escreva o código próprio da engine em C++17. Dependências de terceiros podem manter sua linguagem original.
- Use nomes descritivos em inglês e comentários curtos em português. Explique os pontos relevantes de ordem do frame, liberação de recursos, conversão para pixels e captura do mouse quando trabalhar nessas áreas.
- Para mudanças na engine, verifique os presets `mingw-debug` e `mingw-release` e execute as verificações do plano da subfase.
