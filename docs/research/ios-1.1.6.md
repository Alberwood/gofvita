# iOS IPA 1.1.6: static analysis / análise estática

(English first, Português abaixo.)

## English

Static analysis of the two 1.1.6 IPAs (they contain the same executable; one has an extra `GalaxyOnFire_armv7` file).

- The executable is a **universal (fat) Mach-O** with two slices: armv7 (offset 4096, 2.98 MB) and armv6 (offset 2,990,080, 3.67 MB). The 1.1.5 executable is a thin armv6 file.
- Both slices have the same layout: `__text` 1.9 MB (armv7) / 2.7 MB (armv6) against 1.2 MB in 1.1.5. The code was recompiled (no 1.1.5 function is byte-identical), so every address hardcoded in `loader.c` (about 30: engine entry points, vtables, patches, hooks) must be found again.
- 1.1.6 has no rebase information (non-PIE), but it does have `LC_DYLD_INFO` with bind and lazy-bind data. 1.1.5 used classic symbol tables; the loader's `import_slots.tsv` and `extern_relocs.tsv` therefore have to be generated again, now from the bind opcodes.
- The symbol table is stripped (about 770 symbols against 13,600 in 1.1.5), so function names are not available. `LC_FUNCTION_STARTS` is present and helps to find function boundaries.
- **Imports:** 763 (armv7) / 776 (armv6) unique symbols; 241 are new compared to 1.1.5, almost all of them CoreFoundation/CFNetwork/CommonCrypto/CoreGraphics functions used by the new social-network code (Facebook, HTTP authentication, SHA-1). The stub tracer already returns 0 for functions without a shim, so these are only a problem if the game calls them on the path we use. The armv7 slice does not import the `___*vfp` compiler helpers that the 1.1.5 armv6 build used.
- Data files (`data/*.lang` of the game, textures, sounds) are identical to 1.1.5, except that `gb.lang` has 17 extra strings at the end (social networks and credits).
- **Recommended slice:** armv7 (Thumb-2), the architecture of the Vita CPU, with fewer helper imports.

Work needed: (1) generate the rebase table (heuristic, as in 1.1.5), (2) generate the import tables from the bind data, (3) find the engine entry points and the other hardcoded addresses (`ApplicationManager::OnUpdate`, `Engine::Initialize`, the module vtables, the text/OpenFeint/menu patches), (4) make the loader choose the slice and a per-version table of addresses.

## Português

Análise estática das duas IPAs 1.1.6 (têm o mesmo executável; uma tem um arquivo extra `GalaxyOnFire_armv7`).

- O executável é um **Mach-O universal (fat)** com duas fatias: armv7 (offset 4096, 2,98 MB) e armv6 (offset 2.990.080, 3,67 MB). O da 1.1.5 é um armv6 simples.
- As duas fatias têm o mesmo layout: `__text` de 1,9 MB (armv7) / 2,7 MB (armv6) contra 1,2 MB na 1.1.5. O código foi recompilado (nenhuma função da 1.1.5 é idêntica byte a byte), então todos os endereços fixos do `loader.c` (cerca de 30: entradas do motor, vtables, patches, hooks) precisam ser encontrados de novo.
- A 1.1.6 não tem informação de rebase (não é PIE), mas tem `LC_DYLD_INFO` com dados de bind e lazy bind. A 1.1.5 usava tabelas de símbolos clássicas; `import_slots.tsv` e `extern_relocs.tsv` precisam ser gerados de novo, agora a partir dos opcodes de bind.
- A tabela de símbolos está removida (cerca de 770 símbolos contra 13.600 na 1.1.5), então não há nomes de funções. O `LC_FUNCTION_STARTS` existe e ajuda a achar o início das funções.
- **Imports:** 763 (armv7) / 776 (armv6) símbolos únicos; 241 são novos em relação à 1.1.5, quase todos funções de CoreFoundation/CFNetwork/CommonCrypto/CoreGraphics do novo código de redes sociais (Facebook, autenticação HTTP, SHA-1). O rastreador de stubs já devolve 0 para funções sem shim, então só viram problema se o jogo as chamar no caminho que usamos. A fatia armv7 não importa os auxiliares `___*vfp` do compilador que a armv6 da 1.1.5 usava.
- Os dados (textos do jogo, texturas, sons) são idênticos aos da 1.1.5, exceto o `gb.lang`, que tem 17 textos a mais no fim (redes sociais e créditos).
- **Fatia recomendada:** armv7 (Thumb-2), a arquitetura da CPU do Vita, com menos imports auxiliares.

Trabalho necessário: (1) gerar a tabela de rebase (heurística, como na 1.1.5), (2) gerar as tabelas de imports a partir dos dados de bind, (3) achar as entradas do motor e os demais endereços fixos (`ApplicationManager::OnUpdate`, `Engine::Initialize`, vtables dos módulos, patches de texto/OpenFeint/menu), (4) fazer o loader escolher a fatia e usar uma tabela de endereços por versão.

## Etapa 1 (v00.72): carga da fatia armv6
- O loader escolhe a fatia armv6 (subtype 6) do Mach-O universal; IMG_HI passa a ser lido do binário (0x366000 no armv6), o split texto/dados e o array de initializers vêm das load commands (`__mod_init_func`, 26 entradas).
- Tabelas geradas por `docs/research/rebase_tool/gen116.py` em `data/ios116/` (rebase_addrs.bin, import_slots.tsv, extern_relocs.tsv).
- Achado: o código armv6 é PIC (pools de literais com offsets relativos ao pc), então **nenhuma palavra do __TEXT precisa de rebase**; só as seções de __DATA (objc_*, cfstring, const, data, nl_symbol_ptr, mod_init_func) — 64 267 palavras. `__TEXT,__const` e `__gcc_except_tab` não têm ponteiros absolutos.
- 321 funções Thumb (endereço ímpar em LC_FUNCTION_STARTS) convivem com código ARM.
- Os patches da 1.1.5 (Open Feint, More Games, gancho árabe) e os endereços do motor ficam desligados na 1.1.6; a execução para depois dos initializers.

## Etapa 2 (v00.73): pontos de entrada do motor (armv6)
Achados lendo os métodos ObjC de `AppView` (nomes preservados nas listas de métodos), cada um chama o motor C++:
| Função (1.1.5 Thumb) | 1.1.5 | 1.1.6 armv6 (ARM) | Como foi achada |
|---|---|---|---|
| Engine::Engine (C1) | 0x8cec | 0xc328 | `-[AppView initGLES]` (0x1a5d0): `operator new(0xb8)` + bl |
| Engine::InitGL | 0x8794 | 0xcb6c | 1º bl com `[engine]`; grava 480x320 em +0xa8 |
| Engine::Initialize(cb) | 0x8764 | 0xcaec | `cmp r1,#0; blx r1` |
| Engine::SetOnDestroyApp | 0x8784 | 0xcb54 | `str r1,[r0,#0xb4]` |
| callback OnCreateApplication | 0x19c98 | 0x2a674 | slot não-lazy 0x3007c8 (PIC) |
| callback OnDestroyApp | 0x1a34c | 0x2a570 | slot 0x3007cc |
| ApplicationManager::OnUpdate(ll) | 0x6ae6 | 0xa5dc | `-[AppView drawView]` (0x1ae18) |
| OnTouchBegin / Move / End | 0x6aa6/0x6a66/0x6a26 | 0xa8c4 / 0xa954 / 0xa9e4 | `touchesBegan/Moved/Ended` |
`engine+0x40` continua sendo o ApplicationManager. Ainda sem mapear na 1.1.6: opções (inverter/toque), módulos (vtables), Status/PlayerEgo (créditos, troca de arma), patches do menu — o loader roda só com toque/cursor.

## Resultado da v00.73 e correção (v00.74)
- v00.73 (log): Engine::Engine, InitGL, Initialize e SetOnDestroyApp funcionaram; frame 0 e o início do carregamento (main_menu.aei, nebulas.aei) rodaram. Crash no `OnUpdate`: `String(GameText::getText(list, 0x219/0x23f))` recebeu nulo.
- Causa: `GameText::setLanguage` da 1.1.6 lê exatamente **692** textos (1.1.5: 675). Os `.lang` do projeto têm 675 → leitura incompleta → lista descartada → `getText` (0xe7a0: `[list+8]` = contagem, `[list+4]` = array) devolve nulo para tudo. O valor 0x2b4 (=692) aparece em r2 no registro do crash.
- v00.74: em modo 1.1.6, `config_lang_path` completa o `.lang` escolhido com os 17 últimos textos do `gb.lang` original (inglês) num arquivo em `ux0:data/gof/cache/v116_<idioma>.lang`. Tradução dos 17 textos: pendente.

## v00.75: 17 textos novos traduzidos
Os 17 textos do fim do `gb.lang` 1.1.6 (ganhar créditos por vídeo/redes sociais, compra de créditos, mensagens de erro) vêm de `data/tail116_<idioma>.lang` (gerados por `tools/gen_tail116.py`) para pt, pt-pt, pl, ru, zh-cn, zh-tw e ar; de/es/fr/it já vêm completos nos `.lang` da própria IPA. Os `.lang` do projeto continuam com 675 textos (compatíveis com a 1.1.5).

## v00.76: controles físicos e módulos na 1.1.6
Mapeado por leitura de `MGame::OnTouchBegin`, `OnUpdate` do ApplicationManager, `drawView` e `accelerometer:didAccelerate:`:
| Item | 1.1.5 | 1.1.6 armv6 |
|---|---|---|
| ApplicationManager: estado / módulo atual | +0x38 / +0x5c | **+0x94 / +0xb8** (classe base cresceu 0x5c) |
| vptr MGame / MMainMenu / MTitle / MStation | 0x16bf04 / 0x16c020 / 0x16c134 / 0x16c0d8 | 0x35ecc8 / 0x35edf8 / 0x35ef18 / 0x35eeb8 (via typeinfo `5MGame`… → `__ZTV`+8; script `vt.py`) |
| PlayerEgo::switchWeapon / getCurrentSlot | 0x54055 / 0x53c9f | 0x90e3c / 0x90e80 (ARM) |
| MGame: pausa +0x52..0x55, jogador +0x14, HUD +0x1c, slot +0x68 | igual | **igual** |
| Hud: podeTrocar +0xfb, espera +0x134 | igual | **igual** |
| Engine: aceleração crua +0x44/0x4c/0x54, filtrada +0x5c/0x64/0x6c, flag +0x78, byte ativo `*(*(eng+0x40))` | igual | **igual** |
Opções (inverter/toque) eram só registradas em log (sem efeito) e ficam desligadas na 1.1.6; rodapé e diagnósticos de missão também.

## v00.77: correção do limite de vtable
Na v00.76 `game_screen()` rejeitava toda vtable acima de 0x90300000 (limite da 1.1.5); as da 1.1.6 ficam em ~0x9035exxx → retorno "sem vtable" → cursor oculto, HUD físico sem filtro e, com o acelerômetro (analógico sem uso), modo de voo nunca ativado (botões físicos mortos). Limite passou a 0x90400000.

## v00.78: menu inicial da 1.1.6
- Selo "Galaxy on Fire 2 Supernova Out Now!": as regiões do atlas `main_menu.aei` continuam 156x114 (205/206); só a arte mudou. O filtro por tamanho da 1.1.5 vale; foi religado (`g_main_menu` agora também na 1.1.6).
- Texto "Open Feint": `MenuWindow::draw` (0x6e9b0), `bl DrawString` em 0x6eed0 → NOP.
- "More Games": tabela de botões por menu em 0x2e27c4 (menu 0 = 5 → 4). O rótulo do 5º botão ainda não foi localizado.
- Número do menu atual (`MenuWindow+0x24`) é lido e registrado em `[menu]`; o bloqueio de toque da área do ícone segue desligado na 1.1.6 até confirmar o layout de MMainMenu.

## v00.79: rótulo "More Games" e bloqueio de toque
- Teste da v00.78: selo/OpenFeint (ícone e texto) sumiram em todas as telas; o botão sumiu, mas o texto "Mais jogos" continuou. O rótulo (getText 576) é desenhado em 0x6f1d0..0x6f23c; `b 0x6f7a8` (0x6f23c) → `DrawString` compartilhado em 0x71564, seguido de `ldr r8,[sp,#0x54]; b 0x72024`. Patch: `b 0x71568` (pula só o DrawString).
- O log da v00.78 mostrou `[menu] tela atual do menu = 0 (inicial)` / 9 / 1 → o layout de MMainMenu (+0x14 MenuWindow, +0x24 menu atual) é o mesmo da 1.1.5; o bloqueio de toque das áreas do OpenFeint/selo foi ligado na 1.1.6 (o clique nas áreas ainda respondia com som).

## v00.80: bloqueio de toque por desenho escondido
- Teste da v00.79: no menu aberto ao voltar do Hangar (e em submenus), tocar onde ficavam o selo/ícone ainda dava som. O bloqueio só valia no menu 0 (`MenuWindow+0x24 == 0`); os toques no canto do selo chegaram ao jogo com o menu = 2.
- Agora o filtro de `gl_shims.c` guarda a caixa de cada selo/ícone escondido (±4 px) e `gl_menu_blocked()` ignora o toque nessa caixa durante 20 quadros. Vale para as duas versões; onde o desenho não existe (ex.: Voltar no canto do ícone nos submenus) nada é bloqueado.

## v00.83: fonte própria (zh/ar) na 1.1.6
Endereços no armv6 (ARM), achados pelo destrutor de PaintCanvas (0x11fe8…: apaga os arrays em +0x194/+0x1a0), por `FindResource`-like em 0x13388 e comparando com a 1.1.5:
| Função / campo | 1.1.5 (Thumb) | 1.1.6 (ARM) |
|---|---|---|
| `PaintCanvas::SetResourceList(cv, arr, n)` | 0xcb26 | 0x123d0 |
| `PaintCanvas::TextureCreate(cv, id, &saida)` (3 args; o de 5 args é 0x13388) | 0xc9c8 | 0x13428 |
| `PaintCanvas::DrawString` | 0xd0fc | 0x12454 |
| `ImageFontDrawString` | 0xa7cc | 0xf69c |
| recursos: contagem/dados | +0x190/+0x194 | **igual** |
| fontes: contagem/vetor; `font+8` textura; `font+0x10` espaçamento | +0x19c/+0x1a0; +8; +0x10 | **igual** |
| recurso: id (u16 +0), tipo (+4, 2 = textura), handle (+8, -1 = não criada), dados (+0xc → {caminho}) | | **igual** |
- `main_menu.aei` da 1.1.6 tem o mesmo formato (1024x1024, mesmos 160 códigos; 224 retângulos contra 209): `fontmod` roda sem mudança (teste no host: zh-cn 1342 glifos, ar 300, ru 222, pl 173).
- Gancho do árabe em ARM: as 8 primeiras bytes de 0xf69c (`f0 40 2d e9 0c 70 8d e2`) vão para um trampolim + `ldr pc,[pc,#-4]`.
- Textos novos (tail116): `ё` e `赞评阅订/讚訂閱評` não existem nos glifos extraídos do Symbian → trocados por `е` e por palavras com glifos existentes.
- `[fonte] canvas @… recursos … fontes …` é registrado; se os campos não forem plausíveis a fonte própria fica desligada. Não compilado nem testado.

## v00.84: correção da fonte própria
- Teste da v00.83: a checagem de segurança desligava a fonte própria (`canvas @81a90070: 407 recursos, 0 fontes`). As fontes só são criadas depois de `Engine::Initialize`; `fontx_apply` as encontra a cada quadro. A checagem agora exige só recursos plausíveis. O canvas (`*(am)`) e a lista de recursos estão corretos (407 recursos).

## v00.85: fluxo de créditos (compra / "Ganhar créditos")
- Os 17 textos novos (índices 675..691 do `.lang`: 681 "Ganhar créditos", 685 dica "toque no botão do canto inferior direito para comprar créditos", 687 "Deseja comprar créditos?", 688 "Cancelar", 689 "Aguarde"…) são pedidos por `GameText::getText` (0xe7a0, folha: `r0` = GameText, `r1` = índice). Usos achados por `mov r1,#169; orr r1,r1,#512`: helper de janela 0x45b30 (10 chamadores em vários módulos), 0x78184 (chamado por 0x8805c, dentro do MStation), vtable do MMap (0x7edd8 / 0x7f7b8, textos 687/688) e 0x869fc (MStation: dica 685, ligada ao byte `opções+5` = Enable Touch). Os `mov rX,#676/680/684/688` em 0x2bd20..0x2f000 são ids de recurso (BuildResourceList), não textos.
- O quadro "Créditos" do canto inferior direito do Hangar (vtable MStation 0x35eeb8) é o botão de compra: toques nele são ignorados (`[creditos]` no log). O texto 685 foi reescrito nos `.lang` traduzidos (sem mencionar compra); em inglês/de/es/fr/it continua o original.
- Com Depuração ligada, `[texto] getText(N) chamado de 0x…` registra quem pede cada texto novo, para achar outras entradas do fluxo. Não compilado nem testado.

## v00.86: fluxo de compra no Hangar (loja)
- Log da v00.85: tocar no quadro "Créditos" do Hangar não fez nada (`[creditos] … ignorado`). Comprando sem saldo na loja (aba LOJA): `getText(687)` chamado de 0x79060 (função 0x78184, máquina de estados da compra, chamada pelo MStation em 0x8805c) mostra "Créditos insuficientes. Deseja comprar créditos? [Aceitar] [Cancelar Venda]"; Aceitar chama o helper 0x45b30 (janela "Ganhar créditos", em 0x78334) e mostra 6 linhas "indisponível no momento" (`getText(683)`, 0x45f28) + Voltar; `addAction:` sem implementação (log `[objc?]`). O fluxo é inofensivo; o texto 687 passou a "Ganhe créditos completando missões." (sem pergunta de compra) nos idiomas traduzidos.
- No MMap (0x802e8/0x803c4) 687/688 são pedidos ao construir o módulo (diálogo escondido), sem efeito visível.

## v00.87: loja sem saldo como na 1.1.5
- 1.1.5 (`MHangar::OnTouchEnd` 0x478a2): `ChoiceWindow::set(getText(117))` e `[this+0x28]=1` (um botão). 1.1.6 (0x78184, bloco 0x78fdc..0x79198): mensagem = texto 117 + separador + texto 687, botões Aceitar (73) / Cancelar Venda (579, `0x1e970`) e `[this+0x84]=1` (compra pendente → janela "Ganhar créditos", helper 0x45b30). Patch (bytes conferidos): 0x79098 `add r1,sp,#224` → `#216`; 0x790f4 → `b 0x7918c`; 0x79194 (`strb r0,[r11,#0x84]`) → nop. Os mesmos blocos existem no MMap (0x7f0f4..0x7f1cc e 0x802e0): ainda não alterados.

## v00.88: correção da loja e Viajar sem saldo
- Teste da v00.87: loja sem saldo mostrou "Créditos insuficientes" com botão Aceitar e o jogo fechou ao tocar nele (`DATA ABORT FAR=0x24`, pc 0x9ec2c ← 0x786f8, item nulo em `[this+0x14]`). Causa: o 2º argumento de `ChoiceWindow::set(String, bool)` (`0x1e6d8`) ficou 1; a 1.1.5 usa `set(String)` = `set(String, false)` (0x13302 → 0x1312e com r2=0). Com 1 o Aceitar vira confirmação de compra (mesmo diálogo "Comprar Nave / Cancelar Venda"). v00.88: `mov r2,#0` em 0x7909c.
- Mapa, "Viajar" sem saldo (screenshot: "Créditos insuficientes. Ganhe créditos… [Aceitar][Cancelar]" → "Ganhar créditos"): `getText(687)` de 0x7f118 e `(688)` de 0x7f1f4, em MMap 0x7edd8; mesmo padrão (mensagem em [sp+64], `1e6d8` em 0x7f158, legendas `1e970` em 0x7f21c, marcas +0x21d e +0x35). Patch: 0x7f150 (→ [sp+56]), 0x7f154 (r2=0), 0x7f1ac (→ b 0x7f240), 0x7f248 (+0x21d → nop). `getText(687)` de 0x802e8 ocorre ao entrar no mapa (não investigado).

## v00.89: Aceitar das Missões e dica de créditos
- Teste da v00.88: avisos de falta de saldo corretos (loja e mapa). O Aceitar da aba Missões não respondia: o bloqueio de toque por área de tela (x 515..812, y 408..470, v00.85) cobria o botão Aceitar, que fica no mesmo canto. Removido.
- Em vez disso o clique do quadro "Créditos" é desligado no código: `MStation::OnTouchEnd` (0x87fd4) testa a área em 0x882b8 (`0x44bf0`) e `bne 0x8833c` (0x882c0, não acertou) vira `b`. A dica 685 (carregar save antigo mostrava "Créditos insuficientes. Ganhe créditos jogando as missões."): `bne 0x87444` em 0x87394 vira `b`. Não compilado nem testado.

## v00.90: demais pontos do quadro "Créditos"
- Teste da v00.89: aceitar missão, quadro Créditos da Info da estação (0x882c0), dica 685 e save antigo ok. Restavam: quadro Créditos nas abas Nave/Carga/Loja, na Info do destino (mapa) e o toque à direita de "Cancelar Venda" (a área do quadro fica sob o diálogo). `0x44bf0(obj, 480-x, y, tipo)` é o teste de retângulo genérico de botão (campos +0x144..+0x150); os pontos que abrem 0x45b30 com (1,1): 0x26c08 (auxiliar 0x26b28, chamado de 0x77ebc/0x780d0/0x78df0), 0x79cfc (0x78184), 0x7f718 (MMap 0x7edd8), 0x88334 (MStation).
- Patches: 0x26bf0 `bne 0x26c10` → `b`; 0x79cd0 `bne 0x79d04` → `b`; 0x7eeb4 `bne 0x7f700` → nop (nesse ponto o salto é o caso "acertou"). Ainda abrem 0x45b30 (não alterados): 0x41334 (modo 0), 0x47798 (modo 2), 0x479ec (modo 1), 0x47c9c (modo 7). Não compilado nem testado.

## v00.91

- Cancelar Venda (Hangar > Loja): the credits widget hit-test (`0x44bf0`, called at 0x77d74 and 0x77f64) consumed begin/move touches before `ChoiceWindow::touch` (0x1ec38). `bne` at 0x77d7c (`1a00005d`) and 0x77f6c (`1a00007f`) replaced with nop (bytes checked, `[patch]` logged). Untested.
- Globals::init (ARM, ~0x3fb88..): Status = 64-byte object, ctor 0xa2178 (initial credits 0x1388 at +0), stored to global 0x36446c; RecordHandler = 24-byte object (ctor 0x99a0c), global 0x364498. Order matches 1.1.5 (Galaxy, Status, AERandom, Layout, Generator, RecordHandler).
- Options on 1.1.6 now read from `*(0x90364498)` (+4 invert, +5 touch) assuming the 1.1.5 RecordHandler layout; credits cheat (Debug, L+R+SELECT) adds 50000 directly at Status+0 with range checks. Untested; the assumptions are the global addresses and the layouts.

## Status: full support (v00.92)

All 13 campaign missions were played through on 1.1.6 (v00.91) without problems, including menus, Hangar, galaxy map, all languages with own fonts, physical/accelerometer controls, options and the Debug credits cheat. Remaining unmapped on 1.1.6 (diagnostic only, not needed for play): the footer rectangle snap and the `[missao]`/`[minas]` diagnostics.

v00.92 changes:
- Virtual stick fed by the Vita analog stick is clamped to the virtual circle (radius 38) and kept at least 44 px from the Turbo button centre (124,290). The analog gate is square (diagonal up to 1.41), which put the synthetic touch ~21 px from Turbo and triggered it once in mission 2 (hypothesis; the log has no per-touch record for synthetic touches).
- pt (Brazil) tutorial texts 188/192/534 said "SHOP"/"CARGO"/"No Shop pode comprar-se"; now "aba Loja"/"aba Carga"/"Na Loja você pode comprar". pt-pt left as the official text.

## v00.93

- 2D seams on 1.1.6: the HUD frame strip that is one 480x62 quad on 1.1.5 comes as four 120x62 quads on 1.1.6 (`[menu]` log lines). On the Vita the 2D layer is scaled ~1.7x, so bilinear filtering at the tile edges samples the neighbouring atlas texels and leaves a ~2 px darker vertical line at game x=120/240/360 (screen x=276/480/684 in a 960x544 screenshot; measured in v00.84 screenshots, 35 % darker, none in the 1.1.5 screenshot). Fix: for 2D 6-index quads 112..128 px wide with GL_SHORT texcoords the U coordinates of the two vertical edges are moved half a texel inwards (`seam_begin`/`seam_end` in `gl_shims.c`, 1.1.6 only, `[seam]` in the log). Hypothesis, untested.
- Credits (About) screen: text 24 contains the team list ("Credits: -Studio Director- ...") in every .lang, followed by a version string (MenuWindow::initialize 0x42814 builds text24 + literal + Engine+0x7c and wraps it with Globals::getLineArray into a SelectionList). The screen shows only the first block and the scrollbar thumb at the top: the rest needs scrolling (ObjectList::up/down 0x50fc6/0x50faa change offset +0x4c, only when flag +0x90 is set). Why nothing scrolls on the Vita is still open.

## v00.94

- About screen: "Version: " + `Engine+0x7c` (MenuWindow::initialize: 0x42814 on 1.1.5, 0x6853c on 1.1.6: getText(24) + String("Version: ") + GetEngine()+0x7c). The original sets that String in `-[AppView initGLES]` from `CFBundleVersion`; the loader calls the engine directly, so the field stayed empty. The loader now builds it with `AbyssEngine::String::String(const char*)` (0x6292 Thumb on 1.1.5, 0x74a0 on 1.1.6) right after `Engine::InitGL` (log `[versao]`). Text is "1.1.5"/"1.1.6" according to the detected binary.
- Loading bar seam (both versions, photo from the user): a dark vertical line where two pieces of the bar frame meet (~game x=282). Debug builds now log distinct 2D quads >= 40 px as `[2d] q= tex= centro= tam= u= v=` to identify the pieces; the half-texel inset is not applied to them yet.

## v00.95

- v00.94 log (1.1.6): `[seam]` fired only for the four 120x62 bottom quads (`DrawElements`, 6 indices, `tex=1`, centres y=289); the seams on the top strip (screen y 0..~90 at x=276/480/684) stayed. The top strip was not in the `[2d]` list at all, so it is either mirrored (modelview scale -1, rejected by the old `mv[5]=+1` test) or drawn with `glDrawArrays`. The loading screen quads (the bar frame) were not listed either; the only large loading draws logged were the moving 62x62 flare (`main_texture` atlas, u=513..575 v=64..126), so the bar frame is also probably `glDrawArrays` or non-6-index.
- `seam_begin` now accepts mirrored matrices (|scale| = 1), `glDrawArrays` (6 vertices as triangles, or 4 as strip) as well as `glDrawElements`, and the debug `[2d]` log records mode, count, matrix scale and UV box for both paths.

## v00.96

- v00.95 confirmed on 1.1.6: the 2D frame seams are gone on both the top and the bottom strip (top strip = mirrored copy of the 120x62 quads, centres y=93, matrix scale -1).
- Loading bar: from the `[2d]` log (identical on 1.1.5 and 1.1.6) the bar frame is two abutting `glDrawElements` quads on `tex=2` (512x512): 200x62 centred at x=185 (u=12..412, v=766..890) and 89x62 centred at x=330 (u=12..190, v=630..754); they meet at game x=285, where the photographed dark line and step are. The progress segments are 85x50 quads on the same texture. The half-texel U inset now also applies to the two bar pieces (both versions).

## v00.97

- Loading bar line confirmed fixed on 1.1.5 and 1.1.6 (v00.96).
- Font tone: the native iOS glyphs in `main_menu.aei` are white (RGB 255) but their stroke alpha peaks at 218 (about 85%), while our glyphs for pt-PT/pl/ru (and most of zh-tw) were written with full-stroke alpha 255, so they looked whiter than the native Latin letters. `fontmod` now scales a glyph's alpha to the native peak (x218/255) when at least half of its visible pixels are 255. Native-style antialiased sets (zh-cn, ar: mostly 218/195/122/51) are left untouched.

## v00.98

- v00.97 test: fonts OK; the loading-bar line returned on 1.1.6. Cause: the `[2d]` log shows the same bar pieces (200x62 u=12..412, 89x62 u=12..190) on `tex=3` instead of `tex=2` — game texture ids change between sessions (ids are reused), and the v00.96 rule matched `cur_tex == 2`. The rule now matches by texture size (512x512) and atlas area (u min 12, u max 412 or 190), independent of the id.

## v00.99

- v00.98 validated on both versions (loading screens perfect). No code change in this version: it adds `tr/*.tsv`, `tools/lang_tsv.py`, `tools/make_glyphs.py` and the "Adding a language" / "Known open points" sections of `docs/*/languages-and-fonts.md` (the four unpatched callers of the credit window routine 0x45b30 are documented there).
- (workflow, same v00.99) new step `2d` prints `DEP <name> <commit> <url>` for kubridge, SceShaccCgExt, vitaShaRK, math-neon, minimp3 and vitaGL (also in the run summary), so that the commits of a successful build can be pinned afterwards.

## v01.00 (was v00.100)

- CI dependencies pinned to the commits of the v00.99 build that passed: kubridge 417ddde, SceShaccCgExt d3c83ef, vitaShaRK df24065, math-neon 0faab81, minimp3 48e3a08 (vitaGL was already pinned to 788c61d). They are fetched by hash (`pin` function in `build.yml`); step 2d still prints them. To update one, replace its hash.
- The first attempt used the version "00.100", which the VitaSDK `vita_create_vpk` rejects ("Invalid version '00.100' change to format ##.##"): the version must be two digits, a dot and two digits. The next number after 00.99 is therefore **01.00** (tag `v01.00`). The pinned dependencies all fetched and built correctly in that run.
