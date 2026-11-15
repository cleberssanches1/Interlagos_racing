# Plano: rumo do Auto Lap em trilhos

## Evidências

- Em `10_volta_no_auto_lap_2.mp4`, perto de 19 s, o carro aparece de lado enquanto a pista continua em curva. A gravação não contém o diagnóstico `R P ...`, então a origem exata do desvio visual ainda precisa de confirmação no emulador.
- A linha central de `cd/data/PATH.NYA` tem 321 pontos. A maior mudança entre rumos consecutivos é 30,84 graus; não há inversão de 180 graus no caminho. O `Atan2` de SaturnMath difere em no máximo 1 grau do cálculo independente nos 321 trechos, em teste host.
- O modo em trilhos hoje copia `route.yawDeg[index]` para o corpo e para a câmera. Esse valor é calculado na carga, mas não é conferido com a geometria ativa durante o movimento. O render também soma um deslocamento visual de yaw que pode persistir de uma calibração anterior.

## Referências

- O PathFollow3D do Godot separa o avanço ao longo da rota da orientação e permite restringir a rotação ao eixo Y; distingue ainda o eixo frontal do modelo: https://docs.godotengine.org/en/stable/classes/class_pathfollow3d.html
- O desenvolvedor Xform descreve sua IA de corrida com vértices da pista, escolha de alvo e velocidade aconselhada pela curvatura: https://xformgamedevelopment.blogspot.com/2012/05/computer-controlled-cars.html
- O relatório original de *pure pursuit* da CMU escolhe um ponto adiante no caminho e calcula a direção/curvatura para segui-lo: https://publications.ri.cmu.edu/storage/publications/pub_files/pub3/coulter_r_craig_1992_1/coulter_r_craig_1992_1.pdf. Para o nosso modo cinemático, o alvo será o próximo vértice do trecho ativo, como solicitado.

## Ação

1. Fazer o movimento em trilhos obter a direção final do vetor `centers[index] -> centers[index+1]` ativo, por um único cálculo por transição de vértice para carro principal e NPC, sem usar antecipação do ponto posterior. Assim, a pose publicada ao render e à câmera fica ligada ao mesmo trecho que fornece a posição.
2. Zerar o deslocamento visual de yaw ao iniciar esse modo para que o modelo use a mesma direção publicada à câmera. Manter a calibração dos demais modos intacta.
3. Acrescentar teste host com yaw pré-calculado deliberadamente incorreto, curvas em ambos os sentidos e passagem por 0/360. Conferir que o rumo final é o do próximo vértice e não o valor divergente.
4. Compilar o binário SH-2 e gerar a ISO. Usar `AUTO_LAP_RAIL_HEADING_DIAG=1` numa captura futura se ainda houver desvio visual; suas linhas mostram yaw alvo, yaw do corpo e yaw do render.

Alterações restritas ao Auto Lap em trilhos; não há necessidade de regenerar os segmentos.

## Execução e verificação

- O integrador passou a guardar o índice do trecho usado para calcular o rumo. O `Atan2` só é chamado quando entra em outro trecho; cada quadro reutiliza o último rumo geométrico. A mesma rotina atende o carro principal e o NPC.
- O início do modo calcula o rumo geométrico antes de publicar a primeira pose e zera o deslocamento visual de yaw do carro.
- O teste host passou, inclusive com yaw pré-calculado invertido, transição de vértice, passagem por 0/360, ponto duplicado e verificação de que não há novo cálculo angular dentro do mesmo trecho.
- `make -B src/main.o` e `make build` passaram. ISO/CUE gerados em `BuildDrop/` em 13/11/2026 às 13:02.
- A captura original não traz a linha de diagnóstico do rumo. A confirmação visual no emulador continua necessária; se o desvio reaparecer, `make AUTO_LAP_RAIL_HEADING_DIAG=1` distinguirá rumo do trecho, pose e render.
