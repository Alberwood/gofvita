> **Aviso / Notice:** análise histórica da Fase 1 (escrita antes do loader existir). Várias hipóteses abaixo foram superadas (por exemplo, o loader hoje roda o código ARM do jogo com shims de ObjC/GL/áudio, em vez de interceptar o C++). Para o estado atual veja [../README.md](../README.md). / Historical Phase 1 analysis (Portuguese), written before the loader existed; several assumptions were superseded, see the current docs.

# Dossiê – Port do Galaxy on Fire (iOS) para PS Vita

Legenda: **[V]** verificado por script no binário/código · **[E]** estimativa · **[?]** não verificado, precisa de teste.

## 1. Binário iOS
- [V] Mach-O 32-bit ARMv6, executável, 3.720.320 B, **sem criptografia** (cryptid=0). Entry 0x3fb4.
- [V] Carregado em endereço fixo **0x1000** (__PAGEZERO antes). Segmentos: __TEXT 0x1000 (1,4 MB), __DATA 0x16b000 (244 KB), __LINKEDIT 0x1a8000.
- [V] **Sem info de rebase**. 4.242 relocações externas (isa de CFString, ObjC, cxxabi).
- [V] (CORRIGIDO na Fase 1) A contagem anterior de literal pools estava errada (bug de offset de 0x1000 na minha leitura). Valores corretos: **76.040 palavras a rebasear** (ver seção 11).
- [V] 56.425 símbolos (engine C++ não está stripada: ~2.236 funções `__ZN`). Isso facilita muito o mapeamento.
- [V] O binário embute o SDK OpenFeint (OF*, GameCenter, rede, MapKit); a engine só depende dele em poucos pontos.

## 2. Dependências (imports usados pela engine)
- [V] OpenGL ES 1.1 fixed-function, 46 funções (inclui variantes fixed-point `*x`). 36 usadas pela engine, 10 `*OES` de framebuffer só no shell (AppView).
- [V] vitaGL **não** tem as `*OES` de framebuffer (irrelevante: o shell é substituído). As demais 36 têm definição no vitaGL (checagem por nome; **[?]** se as variantes `*x` funcionam de fato).
- [V] OpenAL: 22 funções (efeitos). Música via AudioQueue/AudioFile (17 funções). **[?]** Vita não tem OpenAL nativo: precisa de shim próprio (sceAudioOut) ou porte do openal-soft/OpenSLES fork usado no gof2-vita.
- [V] libc ~24, libgcc VFP (~33 helpers), C++ (new/delete, cxa_atexit), exceções **SjLj** (`__Unwind_SjLj_*`, `__gxx_personality_sj0`), ObjC runtime (objc_msgSend etc.).
- Lista completa: `imports.tsv` (coluna de biblioteca está errada; categorize por nome).

## 3. Ponto de entrada e shell (a parte que seria substituída)
- [V] `AppView initGLES` cria `AbyssEngine::Engine` (Initialize, SetOnDestroyApp, InitGL). `drawView` chama `ApplicationManager::OnUpdate(long long)`. Suspend/Resume pelo AppController. `applicationWillTerminate` chama `RecordHandler::saveOptions` e `Engine::Release`.
- [V] Toques → `ApplicationManager::OnTouchBegin/Move/End(int x,int y,void*)`; acelerômetro lido no AppView (x,y,z) e gravado em campos do objeto.
- [V] Arquivos: `FileInterfaceIPhone::{OpenRead,OpenWrite,FileExist,FileDelete,FileEnumInit,FileGetNextEnum,GetAppRootDir,Read,Write,...}` usam NSString/NSFileManager/NSFileHandle/NSData. **Ponto de hook principal: reimplementar em C com stdio** (≈20 funções).
- [V] Idioma: `GameText::setLanguage` usa NSBundle.preferredLocalizations. Hook: forçar o idioma/arquivo .lang.
- [V] Só ~182 funções C++ chamam objc_msgSend (605 sites), quase todas OpenFeint. Hook/stub dessas = no-op.
- [?] Suporte ao ObjC runtime: a ideia é **não** carregar runtime ObjC; interceptar o C++ antes de chegar a ele. Se alguma função da engine ainda tocar em objetos ObjC, será vista nos testes.

## 4. Controles (resultado do estudo)
- [V] Hud: botões 54×54 px (hit box ±0x1b) em coordenadas do Hud; tela em paisagem 480×320 (coordenada X é espelhada: `480 - x`); 5 slots de toque simultâneo; analógico virtual = diferença entre o ponto tocado e o centro (`getAnalogX/Y` = (a-b)/constante).
- [V] `OnKeyPress/OnKeyRelease` existem em todos os módulos mas são **stubs vazios** no iOS. Nada de teclado pronto.
- [V] `ConfigReader::readAVK_KEYFunction` é herança BREW (Zeebo), não usado como entrada no iOS.
- [E] Plano de mapeamento no Vita: analógico esquerdo → toque sintético no analógico virtual (ou acelerômetro sintético); ✕/○/□/△ = botões 1–4 do Zeebo (✕ tiro/confirma, ○ turbo/voltar, □ míssil, △ trocar arma); D-Pad → cursor de menu que injeta toque no item; Start = pausa. L/R e analógico direito livres. Opções de toque/acelerômetro/inversão/sensibilidade são da própria engine.
- [?] Coordenadas exatas de cada botão de menu/HUD (precisam ser lidas em tempo de execução ou extraídas das tabelas de layout).
- Zeebo (informado pelo usuário): D-Pad só em menus; analógico esquerdo pilota; botão 1 = acessa, 2 = volta; ZL/ZR/analógico direito sem função.

## 5. Texto / idioma português
- [V] iOS: 675 strings; Zeebo: 654. Por índice **não** casam (textos reescritos).
- [V] Por comparação de texto: 603 idênticas (PT do Zeebo reaproveitável), 46 quase iguais (revisadas), **26 novas**. Arquivo: `strings_ios_vs_zeebo.tsv` (coluna `pt_draft` com rascunhos para as opções de toque/acelerômetro e mensagens novas; descrições longas de naves/armas precisam de tradução manual).
- [V] 49 strings do Zeebo não existem no iOS.
- Formato do .lang: sequência de strings UTF-8 com prefixo de 2 bytes big-endian. Gerar um `pt.lang` novo é simples; **[?]** o jogo escolhe idioma por lista fixa (gb/de/fr/es/it) → hook em `GameText::setLanguage` para apontar para `pt.lang`.
- [?] Fonte/glifos: acentos do PT precisam existir na fonte do iOS (checar).

## 6. Plataforma Vita
- Referência: gof2-vita (MIT): so-loader do TheFloW, kubridge, vitaGL, FalsoJNI, OpenSLES fork. Carrega .so Android (ELF) em 0xA0000000. 
- [V] kubridge expõe `kuKernelAllocMemBlock` (com endereço virtual fixo via `opt.field_C` + attr HAS_VBASE) e `kuKernelMemReserve/Commit/Protect`, e `kuKernelCpuUnrestrictedMemcpy` para patch de código.
- **[?] RISCO 1:** se o Vita aceita mapear em 0x1000 (faixa baixa). Não verificado. Plano B: rebase da engine (~635 ponteiros não-ObjC + tabelas) → viável em ferramenta offline.
- **[?] RISCO 2:** exceções SjLj (as funções chamam `__Unwind_SjLj_Register/Unregister`). Implementar essas rotinas (simples, lista encadeada de frames) ou usar libgcc SjLj.
- **[?] RISCO 3:** ABI Apple ARM vs vitasdk: o binário é Thumb/ARMv6 com VFP; o Vita é ARMv7 Cortex-A9 (compatível a nível de instrução). Diferenças a checar: alinhamento de double, layout de structs passadas ao shim, softfp vs hardfp (gof2-vita usa softfp).
- **[?] RISCO 4:** JIT/permissões RWX para patch de código.
- [?] Desempenho: engine foi feita para iPhone 3G; Vita é bem mais forte. [E] não deve ser problema.
- Sem hardware e sem emulador de Vita nesta sessão: **todo teste final depende do usuário**.

## 7. Legal
- Proposta: o instalador/loader usa o IPA e arquivos Zeebo **do próprio usuário**; nada do jogo é redistribuído. O `pt.lang` é derivado de texto do Zeebo → não distribuir; gerar no dispositivo a partir dos arquivos do usuário.

## 8. Estimativa
- [E] 2–4 meses de trabalho para algo jogável, concentrados em: loader + relocação (RISCO 1), shims (arquivos, GL, áudio, entrada), SjLj, testes em hardware.

## 9. Decisões em aberto (para o usuário)
1. Controles padrão do Vita (mapeamento acima serve?). Pilotagem: analógico virtual sintético ou acelerômetro sintético?
2. Português: usar o PT do Zeebo + minhas traduções das 26 linhas novas?
3. Manter o OpenFeint? (proposta: remover/stubar).
4. Quem testa no hardware (preciso de logs do Vita a cada iteração).
5. Ordem de trabalho: prova de conceito do loader (só abrir e mostrar a tela de título) antes de qualquer outra coisa.

## 10. Arquivos de dados
`macho_structure.json`, `imports.tsv`, `reloc_stats.json`, `strings_ios_vs_zeebo.tsv`, `gb_lang.tsv` (Zeebo EN), `pt_lang.tsv` (Zeebo PT), `ios_gb.tsv` (iOS EN).

## 11. Resultado da Fase 0 (rodou no seu Vita) e Fase 1 (ferramenta de rebase)
- [V, no hardware] Alocação em endereço fixo: falha em 0x1000…0x60000000 (erro 0x80024804); funciona em 0x90000000 e 0xA0000000. Cabeçalho do Mach-O lido do IPA: ok. => **o rebase é obrigatório**.
- [V, estático] Lista de fixups em `rebase_addrs.bin` (uint32 contagem + endereços ordenados): **76.040** palavras de 32 bits que recebem `+delta`.
  - Dados ObjC/CFString: 37.282. Outros dados (__const, __data, tabelas): 1.973. Literal pools no código/stubs: 36.785 (≈29,9 mil apontam para ObjC; ≈6,9 mil para o resto).
  - Critério: valor igual a início exato de símbolo/string/registro CFString, ou slot dentro de seção estruturada ObjC; landing pads SjLj (740) detectados por estarem na mesma função. Excluídos por serem inteiros: constantes GL (0x1700…), tabelas do zlib/malha, call-sites de exceção (627 palavras), 4 constantes que coincidem com símbolo de código (0xea60, 0xc3500) e 631 palavras de tabelas de inteiros em __TEXT,__const.
  - [V] Teste de vazamento: 0 palavras “fortes” (símbolo/string exatos) fora da lista, nas seções de dados.
- [?] **NÃO validado por execução**: não há emulador aqui. Casos de incerteza residual: inteiros que coincidem com endereço alinhado de dados ObjC (nenhum suspeito achado na análise por arredondamento, mas não é prova); tabelas de salto absolutas (só 6 `.long` no código, sem tabelas grandes).
- Fora do rebase: 4.242 relocações externas (`extern_relocs.tsv`: 1.779 CFString isa, 87 `__cxa_pure_virtual`, 58 vtables cxxabi, resto ObjC) e 642 slots de import (`import_slots.tsv`: 363 lazy + 279 non-lazy) que o loader preenche com nossos shims.
- ARM-mode no binário: só `start`, `dyld_stub_binding_helper`, 6 thunks OF* e helpers libgcc (`___switch8/16/32`, save/restore VFP) → sem pools a corrigir.
