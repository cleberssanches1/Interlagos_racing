# Protótipo das telas — Interlagos Racing

Abra `index.html` no navegador. O protótipo é independente de servidor, de build da ISO e do runtime do Saturn.

As telas reproduzem uma área nativa de 320 × 240 pixels, ampliada conforme a janela. Use as setas e `Enter`/`A` para avançar; `Escape`/`B` volta. Também é possível clicar nos itens e usar a navegação externa para saltar entre telas. As opções são simuladas somente neste HTML; ainda não alteram o jogo.

O fluxo inclui início, modos, circuitos, carros, opções e confirmação. O sistema visual e seus tokens estão em `DESIGN.md` e `.impeccable/design.json` nesta mesma pasta. Para capturar as telas e verificar navegação/overflow com Chrome ou Edge, execute `node prototipo_telas/smoke-test.mjs` na raiz; as capturas são geradas em `../.impeccable/review/`.

## Assets e manutenção

- `assets/grid-asphalt.jpg`: derivado de `../output/F08564_grid_largada_fonte.png`.
- `assets/interlagos-map.png`: conversão de `../cd/data/mpint.tga`, mantendo a transparência.
- `assets/csel-mesh.js`: geometria simplificada para o navegador, extraída de `../cd/data/CSEL.NYA`; a prévia não usa as texturas nem a iluminação do jogo.
- `assets/BarlowCondensed-*.ttf`: fonte Barlow Condensed, do projeto Google Fonts, sob a licença em `assets/OFL.txt`.

Depois de atualizar `CSEL.NYA`, execute `node prototipo_telas/export-csel-preview.mjs` na raiz do projeto para regenerar apenas a geometria da prévia HTML. Não é necessário `build_all` para editar estas telas.

## Direção visual

“Paddock de Interlagos”: asfalto e marcações do grid como material, placas de box como hierarquia, cronometragem como linguagem de dados. Cores: grafite `#16171e`, branco `#f8f7f1`, vermelho `#b71225`, amarelo `#f5dc35`. Um único foco por tela; instruções de controle sempre no mesmo lugar. O carro e o mapa são os dois elementos visuais dominantes.
