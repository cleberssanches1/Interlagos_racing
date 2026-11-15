# Correcao do direcionamento no Auto Lap em Trilhos

## O que os videos mostram

Em `2_volta_no_auto_lap_2.mp4`, o carro mantinha a traseira voltada para a
camera em parte do percurso, mas a frente parecia contrariar as curvas.
Em `3_volta_no_auto_lap_2.mp4`, apos inverter o yaw enviado ao renderizador,
a carroceria passou a ficar transversal ou invertida durante quase todo o
trecho. O erro ficou maior mesmo com o PATH e a camera seguindo a pista.

## Causa e acao

A inversao do yaw do desenho foi baseada em um teste offline que aplicou a
matriz da SGL com uma convencao de vetor inadequada para este renderer.
O resultado do video refuta essa hipotese. O yaw do PATH deve chegar ao
CarSystem e ao MeshRenderer com o sinal original. Restaurar esse caminho
para o carro principal e para o NPC, sem mexer no movimento ou na camera.

O esterco visual das rodas e independente do comando fisico. O codigo
original usava sinal negativo porque a fisica vira para yaw crescente com
comando negativo. Em trilhos nao ha integracao dessa fisica; o giro local
das rodas deve acompanhar a variacao de yaw visual. Manter o sinal positivo
somente no modo em trilhos, inclusive no NPC que reutiliza o renderer.

Na curva do video anterior, a posicao `CAM` tambem fica lateralmente atrasada
em relacao a tangente local do PATH. A camera suavizava seu heading em 28%
por quadro e podia mirar pela direcao do deslocamento em vez do yaw visual
do carro. Em trilhos, a pose e o yaw ja sao publicados juntos: sincronizar
o heading da camera integralmente e usar o mesmo rumo para mirar. Isso evita
uma vista lateral artificial durante a curva. Outros modos mantem o filtro.

## Verificacao

Executar o teste do integrador para curvas nos dois sentidos, compilar SH-2
e gerar ISO. Uma volta no emulador deve confirmar que a carroceria continua
alinhada com a pista e que as rodas dianteiras apontam para a curva.

## Resultado desta revisao

O yaw visual original foi restaurado para os dois carros. O heading da camera
usa o yaw publicado pelo trilho sem atraso somente neste modo. O esterco
visual positivo das rodas permanece isolado no integrador do modo em trilhos.
Os testes de movimento, foco de camera e resposta a parede passaram; o
codigo SH-2 compilou e a ISO/CUE foi gerada. A verificacao visual em runtime
continua pendente.
