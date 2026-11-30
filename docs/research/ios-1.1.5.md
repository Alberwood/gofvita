# iOS IPA 1.1.5: development log / histórico de desenvolvimento

(English first, Português abaixo.)

This file is the changelog of the work done on the **1.1.5** IPA, from the first diagnostic (phase 0) to v00.71. The 1.1.6 work starts at v00.72 and continues in [ios-1.1.6.md](ios-1.1.6.md). Phases were lettered until 7w; from the first release the project uses numeric versions (00.68, 00.69, ...). Everything listed here was tested on a real PS Vita unless noted. For the current design see [../en/architecture.md](../en/architecture.md).

## English

### Loading the binary (phases 0-3)
- **0**: diagnostic only. Low addresses (<= 0x60000000) cannot be mapped; 0x90000000 and 0xA0000000 work. The IPA is read correctly.
- **1**: the Mach-O image is loaded at 0x90000000 with 76,040 rebased words; the 28 static initializers are valid.
- **2 (2a-2d)**: shims for libc/C++/ObjC with call tracing; `Engine::Initialize` runs, IPA extracted (189 files).
- **3a**: 1800 frames of `ApplicationManager::OnUpdate` without a crash; the game draws in GL ES 1.1 fixed point.
- **3b**: GL ES calls forwarded to vitaGL; first image on screen (rotated 90 degrees, no input).

### Video and input (phase 4)
- **4a-4l**: screen rotation, touch, on-screen cursor, timing; menu textured, 3D still untextured.
- **4m**: cause of the untextured 3D found: the cursor changed real GL state (texture, depth, cull, arrays) cached by the game. State is restored after drawing the cursor. 3D perfect.
- **4n-4o**: logging of ObjC/file calls and per-touch captures; per-frame heartbeat.
- **4p**: touch X axis mirrored by default. The intro advances, a full first mission plays, auto and manual saves work.

### Physical controls and accelerometer (phase 5)
- **5a**: physical controls (analog sticks, accelerometer), previous log preserved.
- **5b-5c**: the engine receives the accelerometer; the iOS `drawView` filter is replicated (active only when the engine byte is on). Accelerometer works.
- **5d-5q**: many attempts to make "Inverted Controls" act on the accelerometer (option bytes +4 "Inverted Controls" and +5 "Enable Touch" identified; mirroring, swapping `PlayerEgo::up/down` targets, patching the body, writing pitch directly). None changed the Y axis; the iOS game itself ignores the option with the accelerometer (confirmed in an emulator).
- **5r**: all artificial inversion removed; the engine's native accelerometer mode is kept.

### Audio (phase 6a-6k)
- **6a-6d**: sound effects (emulated OpenAL) and MP3 music (AudioQueue/AudioFile with minimp3) in a single `sceAudioOut` mixer; zeroed `malloc`, GL draw guard, single audio handles (fixes a crash in the Hangar).
- **6f-6h**: music resampling changed to a 16-point sinc; noise gone.
- **6i-6k**: no stall on music change; music muted during loading; direct file reads, asynchronous MP3 open, 444 MHz clocks; splash screen, bubble icon, title.

### Languages, configuration and LiveArea (phase 6k-6w)
- **6l-6m**: LiveArea (background and startup images, settings button), `config.txt`, language folder `ux0:data/gof/lang`, settings screen (language, controls).
- **6n**: `pt.lang` generated from the Zeebo translation (675 texts) plus new ones. **6o**: language redirect also applied to `stat`/existence checks (the game reads the size of `gb.lang`). **6p**: UTF-8 decoded to UTF-16 in the emulated NSString (accents).
- **6q-6s**: touch logging; 2D screens stretched, touch limited to y <= 308; Hangar "Back" investigated with the footer rectangle log.
- **6t-6y**: cursor shown by game state (ApplicationManager state, then module vtable identity: shown in all button screens, hidden in logos, loading and flight); touch margin at the footer; settings log separated; **6v** forces "flight" mode when gameplay starts (fixes the turbo button not answering). **6y**: mission 12 fixed: the integer constant 60000 had been rebased by mistake (4 false positives removed from `rebase_addrs.bin`).
- **6w**: logs rotated by date/time (`log_YYYYMMDD_HHMMSS.txt`, 12 kept), README added.
- **6z-6z3**: unreadable text in blocks: after wrong attempts (texture-matrix fix, rebind check) the real cause was texture ids. The ids seen by the game now follow the iOS sequence (lowest free id mapped to the real vitaGL id). Textures and text perfect.

### HUD and 2D (phase 7a-7j)
- **7a-7d**: 2D screens no longer stretched (black side bars, always black after `glClear`); physical-controls HUD by GL filter: direction pad and weapon-switch button hidden; turbo and missile moved to the lower-left corner; own rounded weapon panel; READMEs in English and Portuguese; settings in the LiveArea.
- **7e-7i**: Debug option (`debug=0/1`; no log or dumps when off); VPK/app named by the project; OpenFeint icon, text and "Out Now" seal hidden by exact sprite size (no area filter on text); "Open Feint" text removed with a checked patch (2 NOPs at 0x3f5e8, `MenuWindow::draw`); touch blocked only on the start screen; LiveArea settings button per language; screenshots in `ux0:data/gof/screenshots`.
- **7g-7j**: debug cheat L+R+SELECT adds 50,000 credits (Debug on); physical weapon switch calls `PlayerEgo::switchWeapon` directly (works).

### Languages and fonts (phase 7j-7w)
- **7j-7k**: pt-PT and Polish added; the iOS font has only 160 Latin glyphs, so ru/pl/pt-PT use glyphs written into free atlas slots (`fontmod.c`, cache in `ux0:data/gof/cache`).
- **7l-7p**: own font texture `fontx.aei` (resource 0x7F0) for Chinese and Arabic; Arabic letter joining and visual order via a hook on `ImageFontDrawString` (0xa7cc); width hooks tried and removed (crash); `toupper` fixed for c > 255; native glyph sizes.
- **7m-7o**: font module active only under `ux0:data/gof/app/`; HUD filter only hides sprites >= 55 px; own font texture is no longer deleted by the game; the build retries link padding (`GOF_PAD`).
- **7q-7v**: new translations from English for ru, pl, zh-cn, zh-tw and ar (no text longer than pt-BR; width/line model in the tools); real Traditional Chinese glyphs; new ru/pl glyphs in iOS style; zh glyphs 12 px; ship/weapon/equipment names translated. **7s**: outdated `.lang` files in `ux0:data/gof/lang` are now updated (with `.bak`).
- **7w**: language names with glyphs; the loader detects a universal binary (1.1.6) and stops with a clear log.

### First releases (v00.68-v00.71)
- **v00.68**: versioning by phase abandoned; first GitHub release; MIT license for the code, `NOTICE.md`.
- **v00.69**: "More Games" removed from the start menu (button count 5 to 4 at 0x15ace0, `bl` at 0x3f8b0 becomes `b.w` 0x423dc), tested ok.
- **v00.70**: touch block of the OpenFeint icon restricted to menu 0 (`MenuWindow+0x24 == 0`), fixing "Back" in Options; `[bg]` menu-draw diagnostic.
- **v00.71**: 8 px slack (no move events) for menu/Hangar touches fixed "Back" in the Hangar; `[rodape]` log; first static analysis of 1.1.6.

## Português

Este arquivo é o histórico (changelog) do trabalho na IPA **1.1.5**, do primeiro diagnóstico (fase 0) até a v00.71. O trabalho da 1.1.6 começa na v00.72 e continua em [ios-1.1.6.md](ios-1.1.6.md). As fases tinham letras até a 7w; a partir da primeira release o projeto usa versões numéricas (00.68, 00.69, ...). Tudo aqui foi testado num PS Vita real, salvo indicação. Para o desenho atual veja [../pt-BR/arquitetura.md](../pt-BR/arquitetura.md).

### Carga do binário (fases 0-3)
- **0**: só diagnóstico. Endereços baixos (<= 0x60000000) não mapeiam; 0x90000000 e 0xA0000000 funcionam. A IPA é lida corretamente.
- **1**: imagem Mach-O carregada em 0x90000000 com 76.040 palavras rebaseadas; os 28 initializers são válidos.
- **2 (2a-2d)**: shims de libc/C++/ObjC com rastreio de chamadas; `Engine::Initialize` roda, IPA extraída (189 arquivos).
- **3a**: 1800 quadros de `ApplicationManager::OnUpdate` sem crash; o jogo desenha em GL ES 1.1 ponto fixo.
- **3b**: chamadas GL ES encaminhadas ao vitaGL; primeira imagem na tela (girada 90°, sem entrada).

### Vídeo e entrada (fase 4)
- **4a-4l**: rotação, toque, cursor, tempo; menu com textura, 3D ainda sem textura.
- **4m**: causa do 3D sem textura: o cursor alterava o estado GL real (textura, profundidade, cull, arrays) que o jogo guarda em cache. O estado é restaurado após o cursor. 3D perfeito.
- **4n-4o**: log de chamadas ObjC/arquivos e capturas por toque; batimento por quadro.
- **4p**: eixo X do toque espelhado por padrão. A introdução avança, a 1ª missão completa joga, salvamento automático e manual ok.

### Controles físicos e acelerômetro (fase 5)
- **5a**: controles físicos (analógicos, acelerômetro), log anterior preservado.
- **5b-5c**: o motor recebe o acelerômetro; o filtro do `drawView` do iOS é replicado (ativo só com o byte do motor ligado). Acelerômetro funciona.
- **5d-5q**: várias tentativas de fazer "Inverted Controls" atuar no acelerômetro (bytes +4 "Inverted Controls" e +5 "Enable Touch" identificados; espelhar, trocar alvos de `PlayerEgo::up/down`, desviar o corpo, gravar a arfagem). Nenhuma inverteu o eixo Y; o próprio jogo iOS ignora a opção com acelerômetro (confirmado em emulador).
- **5r**: toda inversão artificial removida; mantido o modo nativo do acelerômetro.

### Áudio (fase 6a-6k)
- **6a-6d**: efeitos (OpenAL emulado) e música MP3 (AudioQueue/AudioFile com minimp3) num mixer único `sceAudioOut`; `malloc` zerado, guarda de desenho GL, alças de áudio únicas (corrige fechamento no Hangar).
- **6f-6h**: reamostragem da música trocada por sinc de 16 pontos; ruído eliminado.
- **6i-6k**: sem travada na troca de música; música muda durante o carregamento; leitura direta de arquivos, abertura MP3 assíncrona, clocks 444 MHz; splash, ícone da bolha, título.

### Idiomas, configuração e LiveArea (fase 6k-6w)
- **6l-6m**: LiveArea (fundo, imagem de início, botão de configurações), `config.txt`, pasta de idiomas `ux0:data/gof/lang`, tela de configurações (idioma, controles).
- **6n**: `pt.lang` gerado da tradução do Zeebo (675 textos) mais novos. **6o**: redirecionamento do idioma também em `stat`/existência (o jogo lê o tamanho de `gb.lang`). **6p**: UTF-8 decodificado para UTF-16 no NSString emulado (acentos).
- **6q-6s**: log de toques; telas 2D esticadas, toque limitado a y <= 308; "Voltar" do Hangar investigado com o log do retângulo do rodapé.
- **6t-6y**: cursor por estado do jogo (estado do ApplicationManager, depois identidade da vtable do módulo: aparece em toda tela com botões, oculto em logos, carregamento e voo); folga de toque no rodapé; log das configurações separado; **6v** força o modo "voo" ao entrar no gameplay (corrige o turbo sem resposta). **6y**: missão 12 corrigida: a constante inteira 60000 tinha sido rebaseada por engano (4 falsos positivos removidos de `rebase_addrs.bin`).
- **6w**: logs rotacionados por data/hora (`log_AAAAMMDD_HHMMSS.txt`, 12 mantidos), README.
- **6z-6z3**: texto ilegível em blocos: depois de tentativas erradas (correção da matriz de textura, religar textura), a causa real eram os ids de textura. Os ids vistos pelo jogo seguem a sequência do iOS (menor id livre mapeado ao id real do vitaGL). Texturas e texto perfeitos.

### HUD e 2D (fase 7a-7j)
- **7a-7d**: telas 2D sem esticar (laterais pretas, sempre pretas após `glClear`); HUD do modo físico por filtro no GL: direcional e botão de trocar arma escondidos; turbo e míssil no canto inferior esquerdo; painel de arma arredondado próprio; READMEs em inglês e português; configurações na LiveArea.
- **7e-7i**: opção Depuração (`debug=0/1`; sem log nem dumps desligada); VPK/app com o nome do projeto; ícone OpenFeint, texto e selo "Out Now" escondidos por tamanho exato do sprite (sem filtro por área no texto); texto "Open Feint" removido por patch conferido (2 NOPs em 0x3f5e8, `MenuWindow::draw`); bloqueio de toque só na tela inicial; botão de configurações da LiveArea por idioma; capturas em `ux0:data/gof/screenshots`.
- **7g-7j**: cheat de depuração L+R+SELECT soma 50.000 créditos (Depuração ligada); troca de arma física chama `PlayerEgo::switchWeapon` direto (funciona).

### Idiomas e fontes (fase 7j-7w)
- **7j-7k**: pt-PT e polonês adicionados; a fonte iOS tem só 160 glifos latinos, então ru/pl/pt-PT usam glifos gravados em slots livres do atlas (`fontmod.c`, cache em `ux0:data/gof/cache`).
- **7l-7p**: textura de fonte própria `fontx.aei` (recurso 0x7F0) para chinês e árabe; ligação de letras e ordem visual do árabe por gancho em `ImageFontDrawString` (0xa7cc); ganchos de largura testados e removidos (crash); `toupper` corrigido para c > 255; tamanhos nativos dos glifos.
- **7m-7o**: módulo de fonte só em `ux0:data/gof/app/`; filtro do HUD só esconde sprites >= 55 px; a textura da fonte própria não é mais apagada pelo jogo; a build tenta preenchimentos de link (`GOF_PAD`).
- **7q-7v**: traduções novas do inglês para ru, pl, zh-cn, zh-tw e ar (nenhum texto maior que o pt-BR; modelo de largura/linhas nas ferramentas); chinês tradicional de verdade; glifos novos ru/pl no estilo iOS; glifos zh 12 px; nomes de naves/armas/equipamentos traduzidos. **7s**: `.lang` antigos em `ux0:data/gof/lang` agora são atualizados (com `.bak`).
- **7w**: nomes de idioma com glifos; o loader detecta binário universal (1.1.6) e encerra com log claro.

### Primeiras releases (v00.68-v00.71)
- **v00.68**: versionamento por fase abandonado; primeira release no GitHub; licença MIT para o código, `NOTICE.md`.
- **v00.69**: "More Games" removido do menu inicial (contagem de botões 5 para 4 em 0x15ace0, `bl` em 0x3f8b0 vira `b.w` 0x423dc), testado ok.
- **v00.70**: bloqueio de toque do ícone OpenFeint restrito ao menu 0 (`MenuWindow+0x24 == 0`), corrigindo "Voltar" em Opções; diagnóstico `[bg]` dos desenhos do menu.
- **v00.71**: folga de 8 px (sem eventos de movimento) nos toques de menu/Hangar corrigiu o "Voltar" do Hangar; log `[rodape]`; primeira análise estática da 1.1.6.
