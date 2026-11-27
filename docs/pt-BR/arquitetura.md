# Arquitetura e fluxo de inicialização

O projeto é um **loader**: executa o binário ARMv6 original do jogo iOS (`Payload/GalaxyOnFire.app/GalaxyOnFire`, IPA 1.1.5) na CPU do Vita e substitui tudo o que o jogo espera do iOS (OpenGL ES, OpenAL, AudioQueue, partes de UIKit/Foundation, entrada, runtime C) por código próprio. O código do jogo não é traduzido: roda como está, carregado em outro endereço.

## Fluxo de boot (`src/main.c`)

1. Aumenta os clocks e mostra a splash (`splash.c`, `data/splash.raw`).
2. Abre o log (`log.c`). A tela de configuração usa log próprio para não sobrescrever o último log do jogo.
3. Lê a IPA (`ipa.c`, `ux0:data/gof/GalaxyOnFire.ipa`) e confere o cabeçalho Mach-O. Binário universal (fat), como na IPA 1.1.6, é detectado: a fatia ARMv6 é extraída e usada (veja `docs/research/ios-1.1.6.md`).
4. Só na primeira execução: extrai a IPA em `ux0:data/gof/app`; o arquivo `.done` marca a conclusão.
5. `config_init()` (`config.c`): lê `config.txt`, copia os `.lang` embutidos e escolhe o idioma. Se o app foi aberto com o parâmetro `-config` (botão Configurações da LiveArea), mostra a tela de configuração (`config_ui.c`) e retorna.
6. Inicia o vitaGL e chama `loader_run()`.

## O loader (`src/loader.c`)

- Mapeia a imagem Mach-O em `0x90000000` (a base original é `0x1000`; a diferença é o `DELTA`). Endereços baixos não existem no Vita.
- **Rebase:** soma `DELTA` a cada palavra de 32 bits listada em `data/rebase_addrs.bin`.
- **Imports:** cada slot de ponteiro que o ligador dinâmico original preencheria aponta para uma substituta, usando `data/import_slots.tsv` e `data/extern_relocs.tsv`. Funções com substituta vão para um trampolim (`shims.c`, `rt_shims.c`, `gl_shims.c`, `audio.c`, `input.c`); as sem substituta vão para um stub de rastreio (`stubs.c`) que registra a chamada e retorna 0.
- Roda os inicializadores estáticos C++ e então conduz o motor do jogo diretamente (`Engine::Initialize`, depois um `ApplicationManager::OnUpdate` por quadro) em vez de passar por `UIApplicationMain`.
- Aplica alguns patches binários e hooks em endereços fixos do binário 1.1.5 (por exemplo o hook do texto árabe e a remoção do texto do OpenFeint e do item "More Games" do menu inicial). **Esses endereços são específicos da IPA 1.1.5**, por isso outras versões ainda não são suportadas.

## Camadas de substituição

| Arquivo | Substitui |
|---|---|
| `objc_rt.c` | A pequena parte de Objective-C/Foundation que o motor usa: `NSString`, `NSFileManager`, `NSFileHandle`, `NSData`, `NSBundle`, `NSArray`. O resto retorna `nil` e é registrado. Redireciona o `gb.lang` do jogo para o idioma escolhido. |
| `gl_shims.c` | OpenGL ES 1.1 (ponto fixo) sobre o vitaGL, mais rastreio de estado (ids de textura seguem a sequência do iOS), filtro do HUD no modo controle físico e capturas de tela. |
| `audio.c` | Efeitos OpenAL, AudioFile (WAV, MP3 via minimp3) e música AudioQueue, misturados em um único fluxo `sceAudioOut` a 48 kHz. |
| `input.c` | Toque, botões físicos e acelerômetro, convertidos nos eventos de toque e aceleração que o jogo espera. |
| `rt_shims.c`, `shims.c` | Partes de libm/libgcc/runtime C++ com a convenção de chamada ARM da Apple e outras chamadas de sistema. |
| `fontmod.c`, `arabic.c` | Fontes por idioma e modelagem do árabe (ver [Idiomas e fontes](idiomas-e-fontes.md)). |
| `probe.c` | Teste inicial de mapeamento de memória, usado no desenvolvimento do loader. |
