# Plano: descarte visual dos carros no Auto Lap

## Objetivo

Economizar transformacao de faces e comandos VDP1 quando um carro fora do foco da camera nao pode aparecer. A fisica, a colisao, o PATH, o minimapa e a transferencia de foco continuam ativos.

## Etapas

1. Usar o segmento do carro acompanhado pela camera como referencia. Comparar os IDs em um circuito circular de `SegmentCount()` segmentos; desenhar o outro carro somente ate 20 segmentos de distancia, inclusive. Se o ID estiver temporariamente invalido, deixar a decisao para o teste de camera.
2. Com a matriz da camera atual, projetar os oito cantos de uma caixa que contem o carro. O `CAR1.NYA` tem raio aproximado de 59 unidades; usar 96 unidades por eixo para incluir rodas e atitude. Se a caixa cruzar o plano proximo, manter o desenho. `slCheckOnScreen` sozinho pode rejeitar um carro que ainda cruza a borda da tela.
3. Pular o envio do modelo do carro que nao esta no foco quando qualquer teste o excluir. Nunca descartar o carro acompanhado pela camera. Zerar a contagem de faces do NPC descartado sem alterar sua simulacao.
4. Validar o calculo circular na passagem pela linha de chegada, o limite 20/21, IDs invalidos e a troca de foco. Compilar o alvo SH-2. Confirmar em emulador que ambos os carros reaparecem ao entrar na camera ou ao trocar o foco.

## Proximos LODs do carro

Os dois modelos futuros entram depois deste descarte: selecionar LOD pela distancia projetada somente para carros aprovados pelos testes acima. O limite de 20 segmentos nao depende da quantidade de faces nem da resolucao das texturas. Medir `CAR`, comandos VDP1 e FPS antes e depois para escolher os limiares dos LODs.
