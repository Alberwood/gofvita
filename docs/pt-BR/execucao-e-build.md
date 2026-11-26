# Arquivos de execução, controles e build

## Arquivos no Vita

| Caminho | Conteúdo |
|---|---|
| `ux0:data/gof/GalaxyOnFire.ipa` | Sua IPA (você fornece). |
| `ux0:data/gof/app/` | Arquivos extraídos da IPA na primeira execução (`.done` marca a conclusão). |
| `ux0:data/gof/config.txt` | Configurações: `lang=<código>`, `ctrl=touch\|physical`, `debug=0\|1`. Gravado pela tela de configuração. |
| `ux0:data/gof/lang/` | Arquivos de idioma (`.lang`). |
| `ux0:data/gof/cache/` | Fontes geradas a partir do idioma selecionado. |
| `ux0:data/gof/logs/` | Com **Debug** ligado: logs `log_AAAAMMDD_HHMMSS.txt` (os 12 últimos são mantidos) e imagens de depuração. |
| `ux0:data/gof/screenshots/` | Capturas de tela (`shot_AAAAMMDD_HHMMSS.bmp`). |
| Saves do jogo | Na pasta própria do jogo dentro de `ux0:data/gof/app/`, como no original. |

Com Debug **desligado**, nenhum log ou arquivo de depuração é gravado.

## Controles

O **modo toque** usa os controles na tela do jogo. O **modo físico** os esconde (ficam só os indicadores de turbo e míssil):

| Entrada | Ação |
|---|---|
| Analógico esquerdo | Direção (d-pad virtual) |
| X | Atirar |
| Círculo | Turbo |
| Quadrado | Míssil |
| Triângulo | Trocar arma |
| R | Botão extra |
| Start | Pausa |
| D-pad | Move o cursor do menu; X toca no cursor. A tela de toque também funciona. |
| Acelerômetro | Entregue ao jogo, que o usa como na versão iOS |
| R + Triângulo | Captura de tela |
| L + R + Start | Sair |
| L + R + Select (Debug ligado) | +50.000 créditos (auxílio de teste) |
| L + Select | Alterna a correção de eixo do acelerômetro (padrão: corrigido) |

## Compilação

O VPK é gerado por `.github/workflows/build.yml` (GitHub Actions) no contêiner `vitasdk/vitasdk`: instala zlib e dependências do `vdpm`, compila os stubs do kubridge, o vitaGL e suas dependências (vitaShaRK, math-neon, SceShaccCgExt), baixa o minimp3 e então compila com CMake. O vitaGL é compilado a partir de um commit fixo (`VITAGL_REF` no workflow, hoje `788c61d`), porque a branch principal dele esteve quebrada (um commit que não compila e outro que compila mas não linka). Se esse commit não compilar ou a biblioteca instalada tiver símbolos internos sem definição, o workflow recua commit a commit (até 40) e registra o usado (`vitaGL commit usado`). A etapa de link é repetida com diferentes valores de `GOF_PAD`, porque o `vita-elf-create` às vezes não tem espaço livre após o segmento 0 (depende do tamanho do código).

- Execute pela aba **Actions** (*Run workflow*) ou enviando uma tag. Tags começando com `build` só compilam; tags começando com `v` (por exemplo `v00.68`) também publicam um Release com `Galaxy on Fire.vpk`.
- A versão exibida na tela de configuração e no log é `VITA_VERSION` no `CMakeLists.txt`; o app instalado e o VPK se chamam "Galaxy on Fire".
- Para lançar uma nova versão: altere `VITA_VERSION`, faça commit, espere o build verde e envie a tag `v<versão>`.
