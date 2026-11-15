# Plano: LODs dos carros por distância em segmentos

1. Carregar `F1LOD1.NYA` como modelo principal, preservando sua montagem de rodas. Carregar LOD2 e LOD3 uma vez, com renderizadores compartilhados entre instâncias; reservar suas texturas antes de rebasear a área dinâmica da pista.
2. Calcular a menor distância circular entre segmentos do carro em foco e do carro desenhado: LOD1 para 0–2, LOD2 para 3–6 e LOD3 a partir de 7. Tratar a linha de chegada e segmento desconhecido; conservar o descarte existente acima de 20 segmentos e fora da tela.
3. Usar LOD1 para o veículo focado. Se o foco for o NPC, aplicar a mesma seleção ao outro carro visível. Não alterar simulação, colisão ou câmera.
4. Se um LOD distante não carregar, usar LOD1 como substituto seguro; validar arquivos, limites, testes host e compilação SH-2. Verificar emulador, texturas, memória VDP1/Work RAM e transições visuais.

Os arquivos inspecionados têm 5 meshes cada: LOD1 inclui 38 texturas, LOD2 16 e LOD3 nenhuma. O arquivo CAR1.meshtex corresponde ao F1LOD1.meshtex; o LOD2 tem outra ordem de meshes, portanto não reutilizar a animação de rodas do LOD1 nele.

## Resultado da implementação

- LOD1 configurado como carro principal; LOD2 e LOD3 são carregados no início e reutilizados para desenho. A falta de um LOD ou de texturas carregadas resulta em fallback para um LOD disponível.
- Seleção atual por menor distância circular: 0–2, 3–6 e 7–20; o recorte existente limita carros fora da câmera ou além de 20 segmentos.
- Testes host de fronteiras, volta, foco da câmera e catálogo passaram; validadores passivos e compilação SH-2 passaram. A ISO contém os três nomes de arquivo.
- Falta validar em emulador o carregamento, a aparência e o custo de memória VDP1/Work RAM. Os LODs distantes não possuem animação independente das rodas.
