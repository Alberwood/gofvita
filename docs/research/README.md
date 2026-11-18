# Research notes / Notas de pesquisa

Historical material from the first analysis of the iOS 1.1.5 binary. / Material histórico da primeira análise do binário iOS 1.1.5.

- `DOSSIE_VITA.md` (Portuguese): findings about the Mach-O, imports, engine entry points, controls. Partly superseded; see the warning at the top.
- `rebase_tool/`: the Python scripts used to find which words of the image are pointers (the executable has no rebase info). They are kept as reference, for example for the 1.1.6 work; they expect intermediate JSON files (`rebase/data_result.json`, `rebase/text_result.json`) and a helper image loader that are not included, so they do not run as they are. / Scripts usados para descobrir quais palavras da imagem são ponteiros (o executável não tem info de rebase). Ficam como referência; dependem de JSONs intermediários e de um carregador de imagem auxiliar que não estão incluídos, então não rodam como estão.
- `ios-1.1.6.md`: static analysis of the 1.1.6 executable and what is needed to support it. / Análise estática do executável 1.1.6 e o que falta para suportá-lo.
- `macho_structure.json`, `reloc_stats.json`, `rebase_stats.json`, `imports.tsv`: structure and statistics of the binary. In `imports.tsv` the library column is wrong; categorize by name.

The game's own texts (string tables) are deliberately not included. / Os textos do jogo (tabelas de strings) não são incluídos de propósito.
