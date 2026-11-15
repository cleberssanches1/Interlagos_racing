# Plano revisado: rumo limitado ao proximo vertice do PATH

## Motivo da revisao

O video `6_volta_no_auto_lap_2.mp4` e a observacao do usuario confirmam que
o acompanhamento da camera e o esperado. A curva quadratica introduzida no
modo em trilhos antecipava o yaw do segmento posterior antes de o carro
alcancar o proximo vertice. Isso violava a regra desejada: a frente do carro
nao pode ultrapassar a direcao do proximo vertice ativo.

## Acao

1. Restaurar a camera vinculada ao carro no modo em trilhos.
2. Remover o arredondamento da posicao e do yaw. A pose percorre o trecho reto
   `centers[index] -> centers[index+1]`, inclusive na transicao de volta.
3. Usar o yaw pre-calculado desse mesmo trecho como unico alvo da carroceria.
   Avancar pelo menor arco em ate 6 graus por quadro, sem ultrapassar o alvo.
4. Manter a antecipacao visual das rodas e o limite de velocidade por
   curvatura somente para o modo em trilhos. O Autolap fisico fica intacto.
5. Exibir na telemetria opcional o erro entre a frente do carro e a direcao
   geometrica do proximo vertice, para verificar convergencia no emulador.

## Verificacao

- Teste host: alinhamento do alvo com o proximo vertice, curvas em ambos os
  sentidos, limite de 6 graus/quadro, ausencia de ultrapassagem, passagem
  por 0/360, fechamento da volta, ponto duplicado e estados independentes.
- Compilar SH-2 e gerar `BuildDrop/Interlagos_racing.cue`. Repetir no emulador
  a curva mostrada no video. Nenhum `build_all` e necessario.
