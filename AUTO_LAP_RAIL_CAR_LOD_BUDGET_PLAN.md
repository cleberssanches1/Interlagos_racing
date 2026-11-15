# Autolap em trilhos: LOD dos carros e limite de faces

1. Preservar o carro acompanhado pela câmera em LOD1, inclusive após trocar o foco.
2. Para os outros carros, escolher LOD2 de zero a quatro segmentos e LOD3 a partir de cinco, considerando o fechamento do circuito. Quando o segmento for desconhecido, usar LOD2.
3. Manter os testes existentes de visibilidade e distância; para os carros adicionais, tentar LOD3 quando o LOD escolhido exceder o orçamento de faces, antes de omitir o desenho.
4. Validar os limites e a volta do circuito em teste de política, compilar para SH-2 e verificar no emulador a troca de foco, o orçamento e a estabilidade visual.

O limite de polígonos continua existindo: mesmo com LOD3, carros podem ser omitidos se a pista e os demais objetos esgotarem o orçamento. As métricas de faces da malha são estimativas conservadoras; a seleção não reduz a geometria da pista nem altera física ou colisão. Caso um modelo LOD não esteja disponível, o carregamento mantém os fallbacks existentes.
