# GoF Vita – Fase 0 (diagnóstico)
Este VPK **não roda o jogo**. Ele testa o que o Vita aceita e grava `ux0:data/gof/log.txt`.

1. Crie um repositório seu no GitHub, suba esta pasta e abra a aba Actions → build-vpk → baixe o artefato `GoFVita00`.
2. Instale o VPK (VitaShell). Requer o plugin **kubridge** (o mesmo do gof2-vita) ativo no taiHEN `config.txt`, em `*KERNEL`.
3. Copie seu `GalaxyOnFire.ipa` para `ux0:data/gof/`.
4. Abra o app "GoF Vita - Fase 0" (fecha sozinho) e me envie `ux0:data/gof/log.txt`.

Se o app fechar imediatamente sem criar o log, o kubridge não está carregado.
