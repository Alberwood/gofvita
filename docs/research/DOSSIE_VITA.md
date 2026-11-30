# Dossiê: análise do binário iOS da IPA 1.1.5 e decisões de projeto

(Português. Este dossiê reúne a análise do executável da IPA 1.1.5 que fundamenta o loader. A IPA 1.1.6 está em [ios-1.1.6.md](ios-1.1.6.md); o histórico de desenvolvimento em [ios-1.1.5.md](ios-1.1.5.md) e [ios-1.1.6.md](ios-1.1.6.md). Para o desenho atual veja [../pt-BR/arquitetura.md](../pt-BR/arquitetura.md).)

Legenda: **[V]** verificado (por script no binário ou em execução no Vita) · **[E]** estimativa ou escolha de projeto.

## 1. Binário

- [V] Mach-O 32-bit ARMv6, executável, 3.720.320 B, **sem criptografia** (`cryptid=0`). Entry 0x3fb4. Código Thumb.
- [V] Endereço de carga original 0x1000 (`__PAGEZERO` antes). Segmentos: `__TEXT` 0x1000 (1,4 MB), `__DATA` 0x16b000 (244 KB), `__LINKEDIT` 0x1a8000.
- [V] **Sem informação de rebase.** 4.242 relocações externas (isa de CFString, ObjC, cxxabi).
- [V] 56.425 símbolos: o motor C++ (`AbyssEngine`) não está stripado (~2.236 funções `__ZN`), o que torna o mapeamento direto.
- [V] O binário embute o SDK OpenFeint (OF*, GameCenter, rede, MapKit); o motor só depende dele em poucos pontos.

## 2. Dependências (imports usados pelo motor)

- [V] OpenGL ES 1.1 de função fixa: 46 funções (inclui variantes de ponto fixo `*x`). 36 usadas pelo motor; 10 `*OES` de framebuffer só no shell (AppView), que o loader substitui. O vitaGL não tem as `*OES`, o que é irrelevante; as 36 restantes existem no vitaGL e as variantes `*x` funcionam na prática.
- [V] OpenAL: 22 funções (efeitos). Música via AudioQueue/AudioFile (17 funções). O Vita não tem OpenAL nativo: o projeto emula as duas APIs sobre um mixer único em `sceAudioOut` (`audio.c`).
- [V] libc (~24 funções), auxiliares de ponto flutuante do libgcc (~33, `___*vfp`), C++ (new/delete, `cxa_atexit`), exceções **SjLj** (`__Unwind_SjLj_*`, `__gxx_personality_sj0`) e o runtime ObjC (`objc_msgSend` etc.).
- Lista completa em `imports.tsv` (a coluna de biblioteca está errada; categorize pelo nome).

## 3. Ponto de entrada e shell

- [V] `-[AppView initGLES]` cria `AbyssEngine::Engine` (`Initialize`, `SetOnDestroyApp`, `InitGL`). `drawView` chama `ApplicationManager::OnUpdate(long long)`. Suspend/Resume pelo AppController; `applicationWillTerminate` chama `RecordHandler::saveOptions` e `Engine::Release`.
- [V] Toques chegam em `ApplicationManager::OnTouchBegin/Move/End(int x, int y, void*)`. O acelerômetro é lido no AppView (x, y, z) e gravado em campos do Engine.
- [V] Arquivos: `FileInterfaceIPhone::{OpenRead,OpenWrite,FileExist,FileDelete,FileEnumInit,FileGetNextEnum,GetAppRootDir,Read,Write,...}` usam NSString/NSFileManager/NSFileHandle/NSData. Esses objetos são emulados em `objc_rt.c`/`shims.c` sobre stdio.
- [V] Idioma: `GameText::setLanguage` usa `NSBundle.preferredLocalizations`; o loader redireciona a leitura para o `.lang` escolhido (inclusive `stat`/existência, pois o jogo lê o tamanho de `gb.lang`).
- [V] Só ~182 funções C++ chamam `objc_msgSend` (605 sites), quase todas do OpenFeint; essas viram no-op.
- [E] Decisão: o loader **não** carrega o runtime ObjC; emula só os objetos que o motor realmente toca (NSString, NSData, NSFileManager, NSFileHandle, AudioQueue/AudioFile, OpenAL).

## 4. Controles

- [V] HUD: botões 54×54 px (área de toque ±0x1b) em coordenadas do Hud; tela em paisagem 480×320 (o X do toque é espelhado: `480 - x`); 5 toques simultâneos; o direcional virtual é a diferença entre o ponto tocado e o centro (`getAnalogX/Y`).
- [V] `OnKeyPress/OnKeyRelease` existem em todos os módulos, mas são **stubs vazios** no iOS; não há entrada de teclado pronta. `ConfigReader::readAVK_KEYFunction` é herança do BREW (Zeebo) e não é usado como entrada no iOS.
- [V] Opções do jogo: bytes na estrutura do `RecordHandler`, +4 "Inverted Controls" e +5 "Enable Touch". "Inverted Controls" só atua no modo touch; com o acelerômetro o próprio jogo iOS a ignora (confirmado em emulador), então o loader mantém o modo nativo do acelerômetro.
- [E] Mapeamento no Vita (implementado em `input.c`): analógico esquerdo gera toque sintético no direcional virtual (limitado ao círculo e afastado do Turbo); ✕/○/□/△ = tiro/turbo/míssil/trocar arma; D-Pad move um cursor de menu que injeta toque; Start = pausa; acelerômetro do Vita = acelerômetro do jogo. Na versão Zeebo o D-Pad só serve a menus e hangar, o analógico esquerdo pilota, o botão 1 acessa e o 2 volta; ZL/ZR/analógico direito não têm função.
- No modo de controle físico, o HUD de toque é escondido por filtro nas chamadas GL (por tamanho de sprite), deixando turbo e míssil como indicadores.

## 5. Textos e idiomas

- [V] iOS: 675 textos; Zeebo: 654. Por índice **não** casam (textos reescritos). Por comparação de conteúdo: 603 idênticos, 46 quase iguais e **26 novos** no iOS (opções de toque/acelerômetro e mensagens novas); 49 textos do Zeebo não existem no iOS.
- Formato do `.lang`: sequência de textos UTF-8, cada um com prefixo de 2 bytes big-endian. A IPA traz `gb`, `de`, `fr`, `es`, `it`; os demais idiomas do projeto (pt, pt-PT, pl, ru, zh-cn, zh-tw, ar) são `.lang` próprios, escolhidos pela tela de configuração.
- [V] A fonte do iOS (`main_menu.aei`) tem 1 fonte, 160 glifos latinos e atlas 1024×1024 cheio. Os glifos extras entram em slots livres do atlas (pt-PT, ru, pl) ou numa textura de fonte própria (`fontx.aei`, para zh/ar). Detalhes em [../en/languages-and-fonts.md](../en/languages-and-fonts.md).
- [V] A 1.1.6 tem 692 textos (os 675 + 17 no fim); ver [ios-1.1.6.md](ios-1.1.6.md).

## 6. Plataforma Vita

- Referência técnica: gof2-vita (MIT): so-loader do TheFloW, kubridge, vitaGL, FalsoJNI, fork OpenSLES.
- [V] kubridge expõe `kuKernelAllocMemBlock` (endereço virtual fixo via `opt.field_C` + atributo HAS_VBASE), `kuKernelMemReserve/Commit/Protect` e `kuKernelCpuUnrestrictedMemcpy` para patch de código.
- [V] **Endereço de carga:** a alocação em endereço fixo falha de 0x1000 a 0x60000000 (erro 0x80024804) e funciona em 0x90000000 e 0xA0000000. A imagem é carregada em 0x90000000 e o **rebase é obrigatório** (seção 7).
- [V] **Exceções SjLj:** `__Unwind_SjLj_Register/Unregister` são emuladas com lista encadeada de contextos (`rt_shims.c`); o `Resume` ainda não é suportado e aborta com log.
- [V] **ABI:** o código ARMv6/VFP do iPhone roda no Cortex-A9 do Vita; os auxiliares `___*vfp` e o runtime C++ são fornecidos como shims (convenção softfp, como no gof2-vita).
- [V] **Permissões de código:** os patches binários usam `kuKernelCpuUnrestrictedMemcpy` e conferem os bytes esperados antes de gravar (`[patch]` no log).
- [V] Desempenho: o motor foi feito para o iPhone 3G; o Vita roda com folga (clocks a 444 MHz).

## 7. Rebase da imagem

Resultado da análise estática (ferramentas em `rebase_tool/`) e da execução no Vita:

- Lista de fixups em `rebase_addrs.bin` (`uint32` com a contagem + endereços ordenados): **76.040** palavras de 32 bits que recebem `+delta`.
  - Dados ObjC/CFString: 37.282. Outros dados (`__const`, `__data`, tabelas): 1.973. Literal pools no código/stubs: 36.785 (≈29,9 mil apontam para ObjC; ≈6,9 mil para o restante).
  - Critério: valor igual ao início exato de um símbolo/string/registro CFString, ou slot dentro de seção estruturada ObjC; landing pads SjLj (740) identificados por estarem na mesma função. Excluídos por serem inteiros: constantes GL (0x1700…), tabelas do zlib/malha, call-sites de exceção (627 palavras), constantes que coincidem com símbolos de código (0xea60, 0xc3500) e 631 palavras de tabelas de inteiros em `__TEXT,__const`.
  - Teste de vazamento: 0 palavras "fortes" (símbolo/string exatos) fora da lista, nas seções de dados.
- Os falsos positivos só apareceram em execução: a constante inteira 60000 (0xea60) rebaseada por engano quebrava a missão 12; por isso a lista final não tem 4 palavras que coincidiam com símbolos de código.
- Fora do rebase: 4.242 relocações externas (`extern_relocs.tsv`: 1.779 isa de CFString, 87 `__cxa_pure_virtual`, 58 vtables cxxabi, o resto ObjC) e 642 slots de import (`import_slots.tsv`: 363 lazy + 279 non-lazy), preenchidos pelo loader com os shims.
- Modo ARM no binário: só `start`, `dyld_stub_binding_helper`, 6 thunks OF* e auxiliares do libgcc (`___switch8/16/32`, save/restore VFP), sem pools a corrigir.
- Na 1.1.6 (armv6) o código é PIC: só as seções `__DATA` são rebaseadas (64.267 palavras); ver [ios-1.1.6.md](ios-1.1.6.md).

## 8. Princípios de projeto

- O projeto não inclui a IPA nem recursos do jogo: a IPA é fornecida por quem instala e o loader a lê no dispositivo. Os textos originais do jogo (tabelas de strings) não são incluídos nas notas de pesquisa. Licenças e avisos em `NOTICE.md`.
- O OpenFeint, o selo de divulgação do GoF2 e o item "More Games" são removidos (filtro de desenho, bloqueio de toque e patches de código conferidos byte a byte).
- Todo patch binário confere os bytes esperados e registra `[patch]`; logs e imagens de depuração só existem com a opção Depuração ligada.

## 9. Arquivos de dados desta pasta

`macho_structure.json`, `reloc_stats.json`, `rebase_stats.json` e `imports.tsv` (estrutura e estatísticas do binário 1.1.5), `rebase_tool/` (scripts do rebase; ver `README.md`).
