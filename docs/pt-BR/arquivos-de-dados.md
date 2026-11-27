# Arquivos em `data/` e `sce_sys/`

Todos os arquivos de `data/` vão empacotados no VPK (`app0:data/...`).

## Tabelas do loader (derivadas do executável 1.1.5; `data/ios116/` tem as equivalentes da 1.1.6)

| Arquivo | O que é |
|---|---|
| `rebase_addrs.bin` | Lista de endereços de 32 bits (originais, little-endian) de palavras que guardam ponteiros para a imagem e precisam de `DELTA` somado após o carregamento. Gerada analisando o binário 1.1.5; alguns falsos positivos (constantes inteiras parecidas com endereços) foram removidos à mão. |
| `import_slots.tsv` | Slots de ponteiro preenchidos pelo ligador dinâmico: endereço, seção, nome do símbolo. `(local/abs)` marca slots que não são imports. |
| `extern_relocs.tsv` | Relocações externas (por exemplo referências a classes Objective-C): endereço, seção, símbolo, addend. |

Dados errados aqui costumam derrubar o jogo bem cedo ou corromper uma funcionalidade isolada; cada conjunto só vale para a sua versão da IPA (`data/` para a 1.1.5, `data/ios116/` para a 1.1.6, que não tem informação de rebase e só precisa rebasear as palavras de dados).

## Arquivos de idioma

| Arquivo | O que é |
|---|---|
| `pt.lang`, `pt-pt.lang`, `pl.lang`, `ru.lang`, `zh-cn.lang`, `zh-tw.lang`, `ar.lang` | Substitutos do `gb.lang` do jogo, com as mesmas 675 entradas na mesma ordem do arquivo do iOS 1.1.5. Inglês, alemão, espanhol, francês e italiano vêm da própria IPA. Formato em [Idiomas e fontes](idiomas-e-fontes.md). |
| `tail116_<idioma>.lang` | Os 17 textos que a 1.1.6 acrescentou ao `gb.lang` (índices 675..691, créditos e links sociais), traduzidos para pt, pt-pt, pl, ru, zh-cn, zh-tw e ar; gerados por `tools/gen_tail116.py`. |
| `glyphs_pl.bin` | Glifos latinos acentuados usados por português e português europeu (método antigo de "slots livres"). |
| `glyphs_plx.bin`, `glyphs_ru.bin` | Glifos que faltam na fonte do iOS para polonês e russo. |
| `glyphs_zhs.bin`, `glyphs_zht.bin` | Glifos chineses (simplificado e tradicional), células 20x20. |
| `glyphs_ar.bin` | Formas das letras árabes (isolada, inicial, medial, final) e pontuação árabe. |

## Outros

| Arquivo | O que é |
|---|---|
| `splash.raw` | A imagem de abertura: 960x544, RGBA, bruta. Mostrada assim que o app inicia. |
| `sce_sys/icon0.png`, `pic0.png` | Ícone da bolha e imagem de fundo do app instalado. |
| `sce_sys/livearea/contents/` | LiveArea: `template.xml`, fundo (`bg0.png`), botão de iniciar (`startup.png`) e um botão `conf_<idioma>.png` de Configurações por idioma do console (o `target` `psla:-config` abre a tela de configuração). |

Veja o `NOTICE.md` para saber quais desses arquivos não são cobertos pela licença MIT.
