<h1 align="center">Galaxy on Fire 3D · PS Vita IPA Loader</h1>

<p align="center">
  <a href="#recursos">Recursos</a> •
  <a href="#instalação">Instalação</a> •
  <a href="#versão-do-jogo">Versão do jogo</a> •
  <a href="#configurações">Configurações</a> •
  <a href="#controles">Controles</a> •
  <a href="#arquivos-e-pastas">Arquivos</a> •
  <a href="#compilação">Compilação</a> •
  <a href="#créditos">Créditos</a>
</p>

> 🇺🇸 English version: [README.md](README.md)

Este projeto é um carregador (loader) que executa o **binário iOS do
Galaxy on Fire 3D** (IPA, versões **1.1.5** e **1.1.6**) diretamente no PS Vita. Ele oferece
camadas de compatibilidade para Objective-C, OpenGL ES 1.1, áudio e entrada,
de modo que o executável original ARMv6 roda sem ser reescrito.

**Este VPK não contém o jogo.** Você precisa fornecer o seu próprio arquivo IPA,
obtido legalmente.

Aviso legal
----------------

Galaxy on Fire e ABYSS são marcas registradas da FISHLABS Entertainment GmbH.
Este projeto não é afiliado, aprovado nem patrocinado pela Fishlabs e não
distribui nenhum arquivo do jogo. Os autores não promovem nem toleram a pirataria.

Recursos
----------------

- Executa o executável iOS original (IPA 1.1.5 ou 1.1.6) no Vita.
- Suporte a tela sensível ao toque, botões físicos e analógico.
- Tradução para português (baseada na versão Zeebo), além de todos os idiomas originais.
- Tela de configuração na LiveArea (idioma e modo de controle).
- Modo de controle "Físico": os controles de voo na tela ficam escondidos e
  permanecem apenas os indicadores de turbo e míssil (e o painel da arma).
- Capturas de tela (R + △) e um modo de depuração opcional que grava logs para relato de problemas.

Instalação
----------------

### 1. Instale as dependências

| Dependência | Para que serve | Onde obter |
|---|---|---|
| **HENkaku / Enso** com homebrew não seguro ativado | Executa homebrew no Vita / PS TV | https://enso.henkaku.xyz/ |
| **taiHEN** | Framework de plugins (vem com o HENkaku) | https://github.com/yifanlu/taiHEN |
| **kubridge** (`kubridge.skprx`) | Mapeia a memória do jogo nos endereços exigidos pelo binário | https://github.com/bythos14/kubridge/releases |
| **libshacccg.suprx** | Compilador de shaders usado pelo vitaGL; deve ficar em `ur0:data/` | https://github.com/Rinnegatamante/ShaRKBR33D/releases |
| **VitaShell** | Instala o VPK e copia arquivos | https://github.com/TheOfficialFloW/VitaShell/releases |

Não é necessário mais nada: nenhum outro plugin, nenhuma ferramenta de overclock
(o jogo ajusta os clocks sozinho) e nenhum arquivo modificado. Instale o kubridge
copiando `kubridge.skprx` para `ur0:tai/` e adicionando-o ao `config.txt` na
seção `*KERNEL`:

```
*KERNEL
ur0:tai/kubridge.skprx
```

Reinicie o console depois. Se o `libshacccg.suprx` não estiver em `ur0:data/`,
execute o ShaRKBR33D uma vez para instalá-lo.

Você também precisa de espaço livre em `ux0:` (pelo menos 150 MB) para o IPA e
os arquivos extraídos dele.

### 2. Instale o jogo

1. Instale o VPK (`Galaxy on Fire.vpk`) com o VitaShell.
2. Copie o IPA para o Vita **com exatamente este nome**:

   ```
   ux0:data/gof/GalaxyOnFire.ipa
   ```

3. Abra "Galaxy on Fire" na LiveArea.

Na primeira execução o jogo extrai os dados do IPA para `ux0:data/gof/app`
(o arquivo `.done` marca a conclusão). Isso leva alguns segundos a mais; as
próximas aberturas são rápidas. Se a extração for interrompida, apague a pasta
`app` e abra o jogo de novo.

Versão do jogo
----------------

- **1.1.5**: primeira versão com a qual o loader foi desenvolvido (código Thumb).
- **1.1.6**: suporte completo (as 13 missões jogadas, menus, Hangar, mapa,
  idiomas e controles testados). A IPA traz um binário universal; o loader usa a
  parte ARMv6. As telas de "ganhar/comprar créditos" da 1.1.6 (que dependem de
  serviços online) foram neutralizadas, e o jogo se comporta como a 1.1.5: sem
  créditos suficientes aparece apenas a mensagem "Créditos insuficientes".
- O loader detecta a versão sozinho. Ao trocar de IPA, apague
  `ux0:data/gof/app/.done` (ou a pasta `app`) para que a nova IPA seja extraída.
- O IPA deve ser o original, descriptografado (sem FairPlay), para iPhone/iPod,
  com o nome interno `Payload/GalaxyOnFire.app/`.

Configurações
----------------

O botão de configurações da LiveArea (exibido no idioma do console: português, inglês, alemão, espanhol, francês, italiano, polonês, russo, chinês (simplificado ou tradicional) ou árabe; outros idiomas mostram inglês) abre a tela de configuração do jogo:

- **Idioma:** inglês, alemão, espanhol, francês, italiano, português (Brasil), português (Portugal), polonês, russo, chinês (simplificado e tradicional) e árabe. Polonês, russo, chinês (simplificado e tradicional) e árabe são traduções novas, escritas a partir do texto em inglês (as traduções feitas por fãs que existem em uma versão modificada do Symbian tinham muitos erros); o português europeu vem do arquivo oficial do Symbian. As letras que a fonte do iOS não tem (cirílico, polonesas, chinesas, árabes) são desenhadas no estilo da fonte do menu e entram em uma textura de fonte (`fontx.aei`) gerada na execução em `ux0:data/gof/cache`. No árabe o loader liga as letras e escreve da direita para a esquerda (o texto continua alinhado à esquerda). A tela de configurações é traduzida para o idioma selecionado. O Vita não tem árabe como idioma do sistema, então o botão da LiveArea não tem versão em árabe.
- **Controles:** Toque ou Físico.
  - *Toque*: botões na tela, como no iOS.
  - *Físico*: em voo, esconde direcional, tiro, troca de arma e botão extra.
    Turbo e míssil ficam na tela como indicadores de disponibilidade (os botões
    físicos funcionam nos dois modos).
- **Depuração:** Desligada ou Ligada. Ligada, cada execução grava um log (e
  imagens de diagnóstico) em `ux0:data/gof/logs/`. Com a Depuração ligada, **L + R + SELECT** também soma 50.000 créditos (ajuda para testes). Deixe desligada para jogar normalmente.

Use cima/baixo para escolher a opção, esquerda/direita ou ✕ para mudar o valor,
START para salvar e sair, ○ para sair sem salvar. As escolhas ficam em
`ux0:data/gof/config.txt`.

Os idiomas que acompanham o VPK (pt, pt-pt, pl, ru, zh-cn, zh-tw, ar) são atualizados a partir do VPK quando diferem; a cópia anterior fica como `<nome>.lang.bak`. Use outro nome de arquivo para suas edições.

Novos idiomas: coloque um arquivo `<nome>.lang` em `ux0:data/gof/lang` (mesmo
formato do `gb.lang` original: textos UTF-8, cada um precedido de 2 bytes de
tamanho, 675 textos).

Controles
----------------

Menus / Hangar / Pausa:

| Entrada | Ação |
|---|---|
| Direcional | Move o cursor |
| ✕ | Toca onde está o cursor |
| Tela sensível ao toque (frontal) | Funciona sempre |

Em voo:

| Entrada | Ação |
|---|---|
| Analógico esquerdo | Pilotar (direcional virtual) |
| Acelerômetro | Pilotar, se "Enable Touch" estiver desligado nas opções do jogo |
| ✕ | Atirar |
| □ | Míssil |
| ○ | Turbo |
| △ | Trocar arma |
| R | Botão extra |
| START | Pausa |
| Direcional | Volta ao modo cursor (menus) |

Atalhos: **R + △** captura a tela (`ux0:data/gof/screenshots/shot_AAAAMMDD_HHMMSS.bmp`);
**L + R + START** sai do jogo.

A opção "Inverted Controls" do jogo só afeta o modo toque, como no iOS.

Arquivos e pastas
----------------

Tudo fica em `ux0:data/gof/`:

| Caminho | Conteúdo |
|---|---|
| `GalaxyOnFire.ipa` | Seu IPA (você fornece) |
| `app/` | Dados extraídos do IPA (automático) |
| `save/` | Saves e opções do jogo |
| `lang/` | Arquivos de idioma (`.lang`) |
| `cache/` | Fonte do menu gerada para o idioma escolhido (automático) |
| `config.txt` | Idioma e controles escolhidos |
| `screenshots/` | Capturas de tela (R + △), com data e hora no nome |
| `logs/` | Com a Depuração ligada: logs de execução e arquivos de diagnóstico |

Para recomeçar do zero, apague `app` (reextrai o IPA) e/ou `save` (apaga o
progresso; faça uma cópia antes).

Desempenho
----------------

O jogo ajusta o Vita para 444 MHz (CPU) / 222 MHz (GPU e barramento) ao abrir,
o que acelera bastante o carregamento. A bateria dura menos do que em outros jogos.

Logs e relato de problemas
----------------

Ligue a **Depuração** na tela de configurações (botão "Configurações" da LiveArea)
antes de reproduzir o problema. Cada execução passa a gravar um log novo, com data e hora no nome:

```
ux0:data/gof/logs/log_AAAAMMDD_HHMMSS.txt         (jogo)
ux0:data/gof/logs/log_config_AAAAMMDD_HHMMSS.txt  (configurações)
```

Os 12 mais recentes de cada tipo são mantidos. Ao relatar um problema, envie o
log da execução em que ele ocorreu e descreva o que estava fazendo
(ex.: "missão 12, no início").

Compilação
----------------

O VPK é compilado pelo GitHub Actions: faça um fork do repositório, abra a aba
**Actions**, execute o workflow **build-vpk** e baixe o VPK nos artefatos. O
workflow usa a imagem `vitasdk/vitasdk` e compila zlib, os stubs do kubridge,
SceShaccCgExt, vitaShaRK, math-neon e o
[vitaGL](https://github.com/Rinnegatamante/vitaGL) antes de compilar o loader.

Créditos
----------------

- Galaxy on Fire 3D: Fishlabs Entertainment GmbH.
- [vitaSDK](https://vitasdk.org/), [vitaGL](https://github.com/Rinnegatamante/vitaGL),
  [taiHEN](https://github.com/yifanlu/taiHEN),
  [kubridge](https://github.com/bythos14/kubridge),
  [minimp3](https://github.com/lieff/minimp3) (decodificação de música).
- Estrutura do loader inspirada no trabalho de
  [TheFloW](https://github.com/TheOfficialFloW/gtasa_vita) e no
  [port de Galaxy on Fire 2 para o Vita](https://github.com/v-atamanenko/gof2-vita).
- Tradução para português baseada na versão Zeebo do jogo.

## Licença

O código-fonte é distribuído sob a [Licença MIT](LICENSE). O jogo, seus textos, fontes e artes pertencem aos seus detentores e não são cobertos por ela; os componentes de terceiros mantêm suas próprias licenças. Veja [NOTICE.md](NOTICE.md). Este projeto não é afiliado à FISHLABS Entertainment GmbH.

## Documentação

Veja [`docs/`](docs/README.md) para arquitetura, arquivos de dados, idiomas/fontes e detalhes de build.
