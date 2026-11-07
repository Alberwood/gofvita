==============================================================
 Galaxy on Fire 3D  -  PS Vita
 Carregador (loader) do binario iOS, versao do jogo: 1.1.5
==============================================================

Este VPK NAO contem o jogo. Ele executa o proprio binario do
Galaxy on Fire 3D para iOS (IPA) dentro do Vita, com camadas de
compatibilidade (Objective-C, OpenGL ES 1.1, audio, entrada).
Voce precisa fornecer o seu proprio arquivo IPA.

--------------------------------------------------------------
1. REQUISITOS
--------------------------------------------------------------
 - PS Vita / PS TV com homebrew habilitado (HENkaku/Enso) e
   "homebrew nao seguro" ativado.
 - Plugin kubridge (kubridge.skprx) instalado e carregado no
   taiHEN (config.txt, secao *KERNEL). Ele e necessario para
   mapear a memoria do jogo nos enderecos exigidos pelo binario.
 - Espaco livre em ux0: o suficiente para o IPA e para os
   arquivos extraidos dele (reserve pelo menos 150 MB).
 - O arquivo IPA da versao 1.1.5 do Galaxy on Fire 3D (iOS).

--------------------------------------------------------------
2. INSTALACAO
--------------------------------------------------------------
 1) Instale o arquivo GoFVita00.vpk com o VitaShell.
 2) Copie o IPA para o Vita, com EXATAMENTE este nome:

        ux0:data/gof/GalaxyOnFire.ipa

 3) Abra "Galaxy on Fire" na LiveArea.

Na PRIMEIRA execucao o jogo extrai os dados do IPA para
ux0:data/gof/app (marca de conclusao: ".done"). Isso leva
alguns segundos a mais; as proximas aberturas sao rapidas.
Se a extracao for interrompida, apague a pasta
ux0:data/gof/app e abra o jogo de novo.

--------------------------------------------------------------
3. VERSAO DO JOGO (IPA)
--------------------------------------------------------------
 - 1.1.5 : versao em que o loader foi desenvolvido e testado.
 - 1.1.6 : AINDA NAO TESTADA. O loader usa enderecos e ajustes
   especificos do binario 1.1.5; outra versao pode falhar ao
   iniciar ou se comportar de forma estranha. Os testes com a
   1.1.6 estao previstos para versoes futuras do projeto.
 - O IPA deve ser o original, descriptografado (sem FairPlay) e
   para iPhone/iPod (ARMv6/ARMv7), nome interno
   Payload/GalaxyOnFire.app/.

--------------------------------------------------------------
4. CONFIGURACOES (LiveArea)
--------------------------------------------------------------
Na LiveArea, o botao "Configuracoes" abre a tela de
configuracao do jogo:

 - Idioma   : Ingles, Alemao, Espanhol, Frances, Italiano e
              Portugues (traducao baseada na versao Zeebo).
 - Controles: Toque ou Fisico.
                 * Toque : botoes na tela (como no iOS).
                 * Fisico: em voo esconde direcional, tiro,
                   trocar arma e extra; turbo e missil ficam
                   no canto inferior esquerdo como indicadores
                   (os botoes fisicos funcionam nos dois casos).

Navegacao: direcional cima/baixo escolhe a opcao; esquerda/
direita ou X muda o valor; START salva e sai; O sai sem salvar.
Depois de sair, abra o jogo normalmente pela LiveArea.
As escolhas ficam em ux0:data/gof/config.txt.

Novos idiomas: coloque um arquivo "<nome>.lang" na pasta
ux0:data/gof/lang (mesmo formato do gb.lang original: textos
UTF-8, cada um precedido de 2 bytes de tamanho, 675 textos).

--------------------------------------------------------------
5. CONTROLES
--------------------------------------------------------------
Menus / Hangar / Pausa:
   Direcional ....... move o cursor
   X ................ toca onde esta o cursor
   Tela sensivel ao toque (frontal) funciona sempre.

Em voo:
   Analogico esquerdo ... pilotar (direcional virtual)
   Acelerometro ......... pilotar, se "Enable Touch" estiver
                          desligado nas opcoes do jogo (calibre
                          pelo menu do jogo, como no iOS)
   X ..... atirar            Quadrado .. missil
   O ..... turbo             Triangulo . trocar arma
   R ..... botao extra       START ..... pausa
   Direcional cima/baixo/esq/dir volta ao modo cursor (menus).
   Mexer o analogico ou entrar em voo volta ao modo de voo.

Atalhos:
   R + Triangulo ...... captura de tela (ux0:data/gof/logs/shot_NN.bmp)
   L + R + START ...... sair do jogo

A opcao "Inverted Controls" do jogo so afeta o modo toque, igual
ao iOS; no acelerometro ela nao tem efeito (comportamento do
original).

--------------------------------------------------------------
6. ARQUIVOS E PASTAS (todos em ux0:data/gof/)
--------------------------------------------------------------
   GalaxyOnFire.ipa  seu IPA (voce fornece)
   app/              dados extraidos do IPA (automatico)
   save/             saves e opcoes do jogo
   lang/             arquivos de idioma (.lang)
   config.txt        idioma e controles escolhidos
   logs/             logs de execucao e arquivos de diagnostico
                     (capturas de tela .bmp, tex_NN.bmp; ver abaixo)
   noaudio.txt       (opcional) se existir, desliga o audio
                     (somente para diagnostico)

Para recomecar do zero: apague "app" (reextrai o IPA) e/ou
"save" (apaga o progresso). Faca copia do "save" antes.

--------------------------------------------------------------
7. DESEMPENHO
--------------------------------------------------------------
O jogo ajusta o Vita para 444 MHz (CPU) / 222 MHz (GPU e barramento)
ao abrir, o que acelera bastante o carregamento. A bateria
dura menos do que em outros jogos.

--------------------------------------------------------------
8. LOGS E RELATO DE PROBLEMAS
--------------------------------------------------------------
Cada execucao grava um log novo, com data e hora no nome:

   ux0:data/gof/logs/log_AAAAMMDD_HHMMSS.txt         (jogo)
   ux0:data/gof/logs/log_config_AAAAMMDD_HHMMSS.txt  (configuracoes)

Os 12 mais recentes de cada tipo sao mantidos; os mais antigos
sao apagados automaticamente. Os arquivos .bmp de diagnostico
(capturas de tela, texturas) ficam na mesma pasta logs/. Ao relatar um problema, envie o
log da execucao em que ele ocorreu (veja a data/hora no nome)
e descreva o que estava fazendo (ex.: "missao 12, no inicio").

--------------------------------------------------------------
9. PROBLEMAS CONHECIDOS
--------------------------------------------------------------
 - Modo "Fisico": posicao/tamanho dos indicadores em ajuste (7b); o log traz linhas [hud].
 - Icones do OpenFeint e o aviso "Galaxy on Fire 2 Out Now!"
   ainda aparecem no menu inicial.
 - Missao 12: corrigida na 6y (constante inteira rebaseada por
   engano); aguardando confirmacao em teste.
 - Em casos raros o botao "Voltar" do Hangar (tela Info) pode
   precisar de um segundo toque.
 - Mapa galactico: texto ilegivel (blocos) apos abrir a tela de
   quadrantes/estacoes e paradas de alguns segundos ao abrir o
   mapa; a 6z3 mapeia os ids de textura como no iOS (causa provavel); diagnosticos [bind], [tex+].
 - Versao 1.1.6 do jogo nao testada.

--------------------------------------------------------------
10. CREDITOS
--------------------------------------------------------------
 - Galaxy on Fire 3D: Fishlabs Entertainment GmbH. Este projeto
   nao e afiliado a Fishlabs e nao distribui nenhum arquivo do
   jogo; e preciso possuir uma copia legitima.
 - Tecnicas e bibliotecas: vitaSDK, vitaGL, taiHEN/kubridge,
   minimp3 (decodificacao de musica).
 - Traducao em portugues baseada na versao Zeebo do jogo.
