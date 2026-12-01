# Idiomas e fontes

## O formato `.lang`

Um `.lang` é uma sequência de strings, cada uma gravada como um tamanho em bytes de 16 bits big-endian seguido desses bytes em UTF-8. O jogo lê a entrada *n* por posição, então todo arquivo de idioma precisa ter o mesmo número de entradas, na mesma ordem, do `gb.lang` do iOS (675 na IPA 1.1.5). Quebras de linha dentro de uma string são caracteres `\n` reais.

Na inicialização, `config.c` copia os idiomas embutidos para `ux0:data/gof/lang/` (se já houver um arquivo diferente, o antigo é mantido como `<nome>.lang.bak`) e também expõe os idiomas encontrados na IPA. O idioma escolhido é entregue ao jogo no lugar do `gb.lang` por `objc_rt.c`. Qualquer `.lang` colocado nessa pasta aparece na tela de configuração.

## Por que as fontes exigem trabalho extra

O jogo iOS tem **uma** fonte latina (`main_menu.aei`: 160 glifos, 14 px, atlas 1024x1024). Não há cirílico, chinês, árabe nem a maioria das letras acentuadas. O `fontmod.c` acrescenta os glifos que faltam quando o idioma selecionado precisa:

- **Português e português europeu:** glifos acentuados de `glyphs_pl.bin` entram em slots livres do atlas original.
- **Polonês e russo:** `glyphs_plx.bin` e `glyphs_ru.bin` têm apenas os glifos que a fonte do iOS não tem, desenhados no mesmo estilo do original (14 px, traço de 1 pixel, sem anti-aliasing, para combinar com as letras latinas). Um atlas separado, `fontx.aei`, é montado em tempo de execução e registrado como recurso de textura.
- **Chinês e árabe:** os glifos são bitmaps 20x20 (chinês) ou de 18 px de altura (árabe). O `fontx.aei` é montado do mesmo modo; os glifos são reduzidos a 80% para o texto caber nas caixas do jogo.

## Formato dos glifos (`glyphs_*.bin`)

Little-endian. Contagem de glifos em 16 bits e, para cada glifo: ponto de código Unicode de 16 bits, um byte de largura, um byte de altura e `largura x altura` bytes de alfa (0-255).

## Árabe

O texto árabe fica em ordem lógica no `ar.lang`. Na hora de desenhar, `arabic.c` e `arabic_tab.h` escolhem a forma de cada letra (isolada/inicial/medial/final) e reordenam a linha visualmente, mantendo palavras latinas e números na ordem de leitura. Um hook no `ImageFontDrawString` do jogo faz isso. O texto é alinhado à esquerda (alinhamento à direita não foi implementado).

## Regras de tradução usadas

Os arquivos de polonês, russo, chinês e árabe foram escritos a partir do texto em inglês. Nenhuma string pode ser mais larga nem precisar de mais linhas que a versão em português do Brasil, para caber nas caixas de diálogo do jogo. Nomes de personagens e lugares (Maxwell, Vossk, Terran...) ficam em letras latinas, e números e marcadores do texto em inglês são mantidos.

Os títulos de aba são o caso mais apertado: quando o título é mais largo que a aba o jogo não desenha nada (aba em branco). Medido como a soma das larguras dos glifos do texto em maiúsculas, títulos até 136 (português "MODO DE JOGO") aparecem e 148 ("MODOS DE JOGO") não apareceu, por isso o título de Modos de Jogo (texto 552) é "Modo de Jogo" em pt-BR. Mantenha todos os títulos de aba (textos 65, 95, 116, 552 e semelhantes) em até cerca de 136 ao adicionar um idioma.

## Ferramentas de tradução (`tools/`, `tr/`)

- `tr/<idioma>.tsv` é uma planilha editável com todos os textos de um idioma: `índice<TAB>texto`, com `\n`, `\t` e `\\` escapados. Os índices 0-674 são o arquivo `.lang` (mesma ordem do `gb.lang` em inglês) e 675-691 são os 17 textos que só a IPA 1.1.6 usa (`tail116_<idioma>.lang`).
- `tools/lang_tsv.py export|build|check <idioma>` converte entre os dois formatos (execute na raiz do projeto). `build` grava `data/<idioma>.lang` e `data/tail116_<idioma>.lang`; `check` confirma que o TSV reproduz byte a byte os arquivos de `data/`.
- `tools/make_glyphs.py` desenha os glifos que a fonte do iOS não tem, para os caracteres usados por um idioma, em um `glyphs_<nome>.bin` (precisa de Pillow, de uma fonte TTF/OTF com esses caracteres e do `main_menu.aei` da IPA, que só é lido para saber quais códigos já existem). Exemplo para russo, no mesmo estilo da fonte original:

```
python3 tools/make_glyphs.py --aei main_menu.aei --font LiberationSans-Regular.ttf \
    --lang data/ru.lang --lang data/tail116_ru.lang --out data/glyphs_ru.bin --size 12
```

  Use `--aa` para glifos suavizados e `--ttc-index` para escolher a face dentro de um `.ttc`. Célula do glifo: 14 px de altura, linha de base na linha 11 (maiúsculas de 9 px ocupam as linhas 2-10), 3 px de margem à esquerda. O script avisa quando a fonte escolhida não tem algum caractere.
- `tools/gen_tail116.py` guarda os 17 textos extras da IPA 1.1.6 em todos os idiomas.

## Adicionando um idioma

Exemplo: japonês (`ja`), que precisa de glifos próprios.

1. **Textos.** Copie `tr/pt.tsv` (ou `tr/zh-cn.tsv`) para `tr/ja.tsv` e traduza a segunda coluna das 692 linhas. Cada texto não pode ser mais largo nem ter mais linhas que o do português do Brasil; mantenha nomes como Maxwell e Vossk e os números/marcadores; depois rode `python3 tools/lang_tsv.py build ja`. (Para partir de um `.lang` existente, rode `export` antes.)
2. **Glifos** (só se o idioma usar caracteres que a fonte do iOS não tem): rode `tools/make_glyphs.py` com uma fonte adequada, para japonês uma fonte CJK como Noto Sans CJK JP com `--size 12`, gerando `data/glyphs_ja.bin`.
3. **`fontmod.c`, final do arquivo** (`fontmod_redirect`): inclua `!strcmp(g_cfg.lang, "ja") ? "app0:data/glyphs_ja.bin"` na cadeia que define `ag` (arquivo usado pelos idiomas com atlas de fonte próprio). O último argumento de `fontmod_build_atlas` é um flag (1 = aliases do árabe, 2 = glifos substituem os originais de mesmo código, 0 = glifos só são acrescentados); idiomas CJK usam 0. Se os glifos forem maiores que as caixas de 14 px do jogo, acrescente um caso em `lang_pct` (percentual aplicado ao tamanho do glifo; o chinês usa 80%).
4. **`config.c`**: inclua o código na lista `extra[]` e aumente o limite do laço (`for (int i = 0; i < 7; ...)`) para o VPK copiar o arquivo para `ux0:data/gof/lang/`.
5. **`config_ui.c`**: inclua o nome do idioma em `lang_name` (os glifos precisam existir, pois a tela de configuração os desenha a partir de `glyphs_*.bin` no chinês e no árabe; para um novo idioma CJK, acrescente o arquivo ao carregador no início desse arquivo) e uma linha na tabela de textos da configuração.
6. **`CMakeLists.txt`**: inclua `FILE data/ja.lang`, `FILE data/tail116_ja.lang` e `FILE data/glyphs_ja.bin` em `vita_create_vpk`.
7. **LiveArea (opcional)**: inclua a imagem do botão de configurações do idioma, como nos outros.
8. Compile, escolha o idioma na tela de configurações e confira o log (as linhas `[fonte]` informam glifos gravados ou ausentes). Apague `ux0:data/gof/cache` depois de mudar glifos.

## Pontos em aberto conhecidos

- Janelas de compra de créditos: na IPA 1.1.6 todos os lugares que abriam a janela de "obter créditos" foram corrigidos (abas do Hangar, informações do destino, loja sem saldo, viagem sem saldo, quadro Créditos). A rotina `0x45b30` ainda tem quatro chamadores que **não** foram corrigidos porque nenhuma tela que chegue a eles foi encontrada: `0x41334`, `0x47798`, `0x479ec` e `0x47c9c`. Se alguém voltar a ver essa janela, esses são os lugares a neutralizar (mesmo método do `loader.c`: conferir os bytes esperados, trocar o desvio por NOP e registrar `[patch]`).
- Diagnósticos: o retângulo do rodapé e os logs de missão (`[missao]`, `[minas]`) estão desligados na 1.1.6, e o log de desenhos `[2d]` (análise da barra de loading e das emendas das molduras) só existe com Depuração ligada na tela de configurações. Com a Depuração desligada nenhum log ou imagem é gravado.
