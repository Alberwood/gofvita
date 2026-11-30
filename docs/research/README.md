# Research notes / Notas de pesquisa

Analysis of the iOS binaries (1.1.5 and 1.1.6) and development history. / Análise dos binários iOS (1.1.5 e 1.1.6) e histórico de desenvolvimento.

- `DOSSIE_VITA.md` (Portuguese): analysis of the 1.1.5 executable (Mach-O, imports, entry points, controls, texts, Vita platform, rebase) and the design principles that follow from it. / Análise do executável 1.1.5 (Mach-O, imports, pontos de entrada, controles, textos, plataforma Vita, rebase) e os princípios de projeto que decorrem dela.
- `rebase_tool/`: the Python scripts used to find which words of the image are pointers (the executable has no rebase info). They are kept as reference, for example for the 1.1.6 work; they expect intermediate JSON files (`rebase/data_result.json`, `rebase/text_result.json`) and a helper image loader that are not included, so they do not run as they are. / Scripts usados para descobrir quais palavras da imagem são ponteiros (o executável não tem info de rebase). Ficam como referência; dependem de JSONs intermediários e de um carregador de imagem auxiliar que não estão incluídos, então não rodam como estão.
- `ios-1.1.5.md`: development log (changelog) of the 1.1.5 work, from phase 0 to v00.71. / Histórico (changelog) do trabalho na 1.1.5, da fase 0 à v00.71.
- `ios-1.1.6.md`: static analysis of the 1.1.6 executable and static analysis of the 1.1.6 executable and development log from v00.72 on.
- `macho_structure.json`, `reloc_stats.json`, `rebase_stats.json`, `imports.tsv`: structure and statistics of the binary. In `imports.tsv` the library column is wrong; categorize by name.

The game's own texts (string tables) are deliberately not included. / Os textos do jogo (tabelas de strings) não são incluídos de propósito.
