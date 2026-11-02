---
name: Interlagos Racing — Protótipo das telas
description: Interface de seleção inspirada no paddock de Interlagos para uma área de jogo de 320 × 240 pixels.
colors:
  asphalt: "#0a0b0e"
  coal: "#101217"
  panel: "#16171e"
  panel-strong: "#0c0e12"
  ink: "#f8f7f1"
  signal-red: "#b71225"
  signal-red-hot: "#e12a3b"
  timing-yellow: "#f5dc35"
typography:
  display:
    fontFamily: "Barlow Condensed, Arial Narrow, sans-serif"
    fontSize: "44px"
    fontWeight: 900
    lineHeight: 0.82
    letterSpacing: "-0.025em"
  headline:
    fontFamily: "Barlow Condensed, Arial Narrow, sans-serif"
    fontSize: "23px"
    fontWeight: 900
    lineHeight: 1
    letterSpacing: "-0.015em"
  title:
    fontFamily: "Barlow Condensed, Arial Narrow, sans-serif"
    fontSize: "24px"
    fontWeight: 900
    lineHeight: 0.92
  body:
    fontFamily: "Barlow Condensed, Arial Narrow, sans-serif"
    fontSize: "11px"
    fontWeight: 600
    lineHeight: 1.13
  label:
    fontFamily: "Barlow Condensed, Arial Narrow, sans-serif"
    fontSize: "10px"
    fontWeight: 600
    lineHeight: 1
    letterSpacing: "0.08em"
spacing:
  tight: "4px"
  compact: "8px"
  stage-gutter: "12px"
components:
  home-action-selected:
    backgroundColor: "{colors.signal-red}"
    textColor: "#fff"
    padding: "0 8px"
    height: "19px"
  menu-row-selected:
    backgroundColor: "{colors.signal-red}"
    textColor: "#fff"
    padding: "3px 7px"
    height: "24px"
  confirm-action:
    backgroundColor: "{colors.timing-yellow}"
    textColor: "#0d0e11"
    padding: "0 8px"
    height: "26px"
  control-key:
    backgroundColor: "{colors.timing-yellow}"
    textColor: "#0b0c0e"
    height: "13px"
  mode-detail:
    backgroundColor: "#13161ce8"
    textColor: "{colors.ink}"
    padding: "10px 10px 8px"
---

# Design System: Interlagos Racing — Protótipo das telas

## Overview

**Creative North Star: "Paddock de Interlagos"**

O protótipo traduz asfalto e marcações de largada em material de fundo, sinalização de box em escolhas curtas e cronometragem em pequenos indicadores. O palco de 320 × 240 pixels concentra a linguagem do jogo; a moldura do navegador apenas identifica a saída, permite saltar entre telas e explica os controles.

A composição é compacta e direta. Títulos condensados ocupam o espaço de uma placa; listas, contadores e instruções mantêm posições previsíveis. O mapa de Interlagos e a geometria extraída de CSEL.NYA são os objetos visuais específicos do projeto. A prévia do carro usa cores e iluminação ilustrativas no navegador, sem representar a renderização final do Saturn.

**Key Characteristics:**

- Área nativa fixa de 320 × 240 pixels, ampliada proporcionalmente dentro de uma moldura 4:3.
- Grafite quase preto, branco quente, vermelho de seleção e amarelo de comando ou dado.
- Um foco principal por tela e controles persistentes no rodapé do palco.
- Identidade própria construída com tipografia, linhas e um glifo “IR”, sem logos de patrocinadores.

## Colors

A paleta separa estrutura escura, leitura clara, seleção vermelha e orientação amarela. Os valores normativos estão no frontmatter e correspondem aos tokens ou valores recorrentes do CSS.

### Primary

- **Vermelho de box** (`signal-red`): seleção de linha, ação inicial, selo de circuito e painel principal da confirmação.
- **Vermelho de largada** (`signal-red-hot`): palavra “RACING”, traço de identidade e mudança das luzes de partida; destaca momentos curtos, sem competir com a seleção.

### Secondary

- **Amarelo de cronometragem** (`timing-yellow`): teclas A e setas, contadores, dados de detalhe, estado da navegação externa e ação de confirmação.

### Neutral

- **Asfalto escuro** (`asphalt`): fundo da página e faixas mais profundas da moldura e do rodapé.
- **Grafite de palco** (`coal`): base da área de exibição e superfícies escuras de referência.
- **Grafite de painel** (`panel`): cor declarada no CSS e registrada no README como referência da direção visual; as superfícies atuais usam variações próximas, algumas translúcidas.
- **Painel profundo** (`panel-strong`): fundo de reserva do palco enquanto uma tela é renderizada.
- **Branco de leitura** (`ink`): títulos e controles sobre fundos escuros.

**The Signal Rule.** Vermelho indica a escolha atual; amarelo informa o comando, o progresso ou o dado a observar. O foco de uma tela deve ser reconhecível sem depender apenas da cor: forma, posição e texto também o identificam.

## Typography

**Display Font:** Barlow Condensed Black, com Arial Narrow e sans-serif de reserva.
**Body Font:** Barlow Condensed SemiBold, com a mesma reserva.
**Label/Mono Font:** Barlow Condensed; o protótipo não usa uma família monoespaçada.

**Character:** Letras estreitas e pesadas lembram placas de paddock e deixam espaço para escolhas legíveis no raster pequeno. Caixa alta e espaçamento entre letras organizam marcações; texto explicativo usa peso menor e linhas curtas.

### Hierarchy

- **Display** (`typography.display`): título “INTERLAGOS RACING” da abertura.
- **Headline** (`typography.headline`): nome da etapa no topo das telas internas; a variante de título longo reduz para 20 px.
- **Title** (`typography.title`): item escolhido no painel de detalhe; nomes de carro e circuito têm tamanhos próprios próximos desta escala.
- **Body** (`typography.body`): descrição curta e subtítulo no palco.
- **Label** (`typography.label`): índices, contadores, metadados e indicações de controle, quase sempre em caixa alta.

**The Short Read Rule.** No palco de 320 × 240, explicações devem caber em poucas linhas; a informação longa fica fora da área do jogo, na moldura do protótipo.

## Layout

O palco mede 320 × 240 pixels e é escalado por `app.js` para caber no quadro 4:3, sem reorganizar seu conteúdo interno. Nas telas internas, marca, regra horizontal, título e rodapé formam uma estrutura recorrente. A margem lateral do palco é de 12 px (`spacing.stage-gutter`); listas e painéis usam espaçamentos compactos (`spacing.tight` e `spacing.compact`). O rodapé ocupa 25 px e conserva as ações de voltar e avançar nos mesmos lugares.

A moldura externa limita o conteúdo a 1100 px, com visor de até 1000 px. Até 760 px de largura, cabeçalho e notas passam a fluir em coluna e a navegação externa quebra linha. O palco mantém a razão 4:3 e diminui por escala; texto e controles externos permanecem no fluxo responsivo do navegador.

**The Fixed Stage Rule.** Componha telas novas dentro das coordenadas nativas do palco; ajuste a moldura para outros dispositivos, sem introduzir uma segunda grade interna baseada na largura do navegador.

## Elevation & Depth

O sistema é principalmente plano: superfícies de grafite e bordas finas separam informações. Sombras aparecem em três papéis já implementados: a moldura se eleva do fundo (`0 18px 34px #0008`), o mapa do circuito ganha um deslocamento seco (`7px 7px 0 #08090b77`) e o aviso temporário se destaca (`0 8px 18px #0009`). A textura do grid de largada fica sob camadas escuras para sustentar contraste.

**The Flat Control Rule.** Linhas selecionáveis e teclas de comando são chapadas; reserve sombra para objetos de exibição ou sobreposição.

## Shapes

Retângulos de cantos retos, linhas horizontais e pequenos cortes inclinados definem a linguagem. A marca externa usa duas peças oblíquas; o mapa da abertura gira levemente (7°), e a plataforma da prévia do carro usa inclinação. Não há uma escala de raios para botões ou painéis. Bordas finas delimitam visor, mapa e cartões de detalhe, enquanto a seleção depende de preenchimento inteiro.

## Components

### Navegação externa

Abas de texto sem caixa, com sublinhado amarelo no item atual (`aria-current="page"`). O hover clareia a letra e adiciona uma superfície grafite. Os botões quebram linha na largura estreita.

### Ações de abertura e linhas de menu

Botões de canto reto e texto em caixa alta. A ação escolhida na abertura usa vermelho integral; linhas internas selecionadas seguem a mesma linguagem e exibem número de ordem. O modo indisponível permanece visível, desabilitado e marcado como “EM DESENV.”. Hover e foco por teclado são distintos: o foco usa contorno amarelo de 2 px com afastamento de 3 px.

### Painel de detalhe

Cartão escuro com borda fina e respiro compacto. Eyeline amarela, título grande, descrição curta e métrica no pé formam a hierarquia da seleção de modo. O painel acompanha a linha selecionada; o dado principal mantém o amarelo.

### Mapa e prévia do carro

O mapa do circuito usa fundo claro e borda branca para preservar a leitura do arquivo real. A abertura mostra o mesmo mapa em uma placa inclinada. A prévia do carro apresenta a geometria CSEL em `canvas`, sobre plataforma escura, com legendas que explicitam seu caráter ilustrativo.

### Opções, resumo e confirmação

Linhas de opção apresentam rótulo à esquerda e valor à direita; a linha ativa recebe preenchimento vermelho. O resumo de sessão usa uma faixa vermelha principal e quatro células de grafite. A ação final é uma barra amarela de largura total do conteúdo e leva a um aviso de protótipo, pois esta página não inicia uma sessão no jogo.

### Barra de controles

Rodapé escuro persistente com pequenos blocos amarelos para escolher ou avançar e bloco vermelho para voltar. Texto acompanha cada tecla, e a posição dos comandos se repete entre telas. A animação das luzes de abertura e a rotação automática do carro respeitam `prefers-reduced-motion`.

## Do's and Don'ts

### Do:

- **Do** usar o palco fixo de 320 × 240 e manter o rodapé de comandos no mesmo lugar.
- **Do** reservar vermelho para seleção e amarelo para ação, dado e estado de navegação.
- **Do** identificar assets reais e prévias ilustrativas com rótulos honestos.
- **Do** manter rótulos curtos e um foco principal por tela.

### Don't:

- **Don't** inserir logos de patrocinadores na identidade do protótipo.
- **Don't** tratar opções demonstrativas ou a confirmação como integração funcional com a ISO.
- **Don't** substituir o mapa de Interlagos ou a geometria CSEL por imagens genéricas ao estender estas telas.
- **Don't** introduzir cantos arredondados ou sombras em cada controle; a linguagem atual é reta e plana.
