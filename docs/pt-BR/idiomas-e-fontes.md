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

## Adicionando um idioma

1. Escreva um `.lang` com 675 entradas, na ordem do arquivo em inglês.
2. Se usar caracteres que a fonte do iOS não tem, adicione um `glyphs_<nome>.bin` e ensine o `fontmod.c` a usá-lo para esse código de idioma.
3. Inclua o código em `config_ui.c` (`lang_name` e a tabela de textos) para o nome e a tela de configuração aparecerem corretamente.
4. Inclua o arquivo em `vita_create_vpk` no `CMakeLists.txt`.
