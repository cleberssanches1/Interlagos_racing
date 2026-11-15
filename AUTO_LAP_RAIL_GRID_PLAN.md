# Plano: grid de dez NPCs no Auto Lap em trilhos

1. Conservar o NPC existente e acrescentar nove estados individuais, compartilhando uma única rota para cada linha lateral do PATH (0 e 2).
2. Formar cinco filas a partir do segmento 3, com um carro em cada linha por segmento. Resolver o ponto de início pelo mapeamento de segmento do PATH e tratar a volta; rejeitar uma rota sem dados suficientes em vez de iniciar na origem.
3. Avançar cada NPC por seu próprio estado e sua própria linha, sem consulta de solo por quadro. Distribuir as avaliações de velocidade ao longo dos quadros.
4. Desenhar somente carros visíveis dentro da janela de 20 segmentos, escolhendo LOD em relação ao carro em foco. Reutilizar os três renderizadores e respeitar o orçamento de polígonos do VDP1.
5. Preservar o modo Auto Lap físico e o foco existente da câmera. Verificar o limite atual de colisões e destacar qualquer funcionalidade que não cubra todos os novos pares.
6. Testar a distribuição das dez vagas, estado individual, transição da volta, seleção de LOD, cabeçalhos e compilação SH-2. Verificar no emulador inicialização, grid, movimento e memória/FPS.

As linhas 0 e 2 são usadas por solicitação explícita; há registro anterior de pontos da linha 2 fora do asfalto, portanto a nova distribuição precisa ser conferida no jogo.

## Implementação e auditoria

- O NPC original ocupa a primeira vaga da linha 0; os nove adicionais têm estados independentes e compartilham as duas rotas. As cinco filas são destinadas aos segmentos 3, 4, 5, 6 e 7.
- Uma leitura offline de `PATH.NYA` e dos centros de `TRKRDRL.BIN` reproduziu o mapeamento usado na rota central: os segmentos 3, 4 e 6 possuem vértices mapeados; 5 e 7 ficam entre vértices e suas vagas são estimadas por interpolação. A posição real nos limites de cada segmento precisa ser confirmada no emulador.
- Os carros são simulados mesmo fora da tela. O desenho respeita a distância de 20 segmentos, a seleção de LOD e o orçamento de polígonos; por isso, ativos e desenhados podem diferir. O HUD mostra `GRID ativos` e `visiveis`.
- A câmera continua alternando entre o carro principal e o NPC original. O contato previamente implementado cobre apenas esse par; os nove novos não possuem colisão entre si nem com o jogador nesta etapa.
- Os testes host de distribuição/interpolação e movimento passaram; validadores passivos e compilação SH-2 passaram. A inicialização do grid, a linha 2, a posição de cada fila e o desempenho não foram comprovados em emulador.
