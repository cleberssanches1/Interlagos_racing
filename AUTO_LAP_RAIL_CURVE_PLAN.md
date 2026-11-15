# Plano de implementacao: curvas continuas no Autolap em trilhos

## Diagnostico

- O Autolap fisico usa um alvo adiante no PATH, esterco e limite de velocidade
  angular da fisica (2,25 graus/quadro). O modo em trilhos avanca a posicao em
  segmentos retos e troca o yaw pelo angulo inteiro do segmento ao cruzar o
  vertice. Na linha central atual, a troca pode atingir 30,84 graus/quadro.
- A camera em trilhos acompanha esse yaw imediatamente. No video
  `5_volta_no_auto_lap_2.mp4`, a pista sai do enquadramento na curva entre
  cerca de 15 e 21 segundos, embora o carro continue percorrendo o circuito.
- O sinal do esterco visual do modo em trilhos esta invertido em relacao ao
  usado pelo controlador fisico e pelo rig das rodas.

## Implementacao

1. Arredondar cada vertice do PATH apenas no modo em trilhos com uma curva
   quadratica curta. Limitar cada lado da curva a `min(96 unidades,
   comprimento anterior/3, comprimento seguinte/3)`. Manter a progressao do
   indice e a esteira nos segmentos originais. Curva anterior e seguinte
   devem gerar exatamente a mesma posicao e yaw na troca de indice.
2. Calcular posicao XYZ e yaw pela mesma curva. Interpolar os yaws ja
   calculados na carga pelo menor arco angular; nao chamar `atan2` no quadro
   normal. Manter trecho reto quando a curva nao estiver ativa ou houver
   vertice degenerado.
3. Corrigir o sinal do esterco visual e usar a curva ativa para orientar as
   rodas. Continuar filtrando o comando de esterco por carro.
4. No modo em trilhos, limitar a velocidade planejada tambem pela curvatura
   local do PATH, mesmo quando uma faixa de velocidade da pista existir. Usar
   o planejamento de frenagem ja existente. Preservar o comportamento e as
   chamadas do Autolap fisico.
5. Ajustar a telemetria opcional para comparar o yaw da pose com a tangente
   da curva, pois mirar diretamente o proximo vertice deixara de ser a regra.

## Limites e validacao

- Auditoria offline do PATH atual: com o limite acima, a maior distancia
  lateral da curva arredondada a polilinha original e cerca de 8,4 unidades
  na linha central e 6,1 unidades na linha do NPC. A interpolacao angular
  difere da tangente geometrica em cerca de 2,1 graus no pior caso medido.
- Testar no host a continuidade na troca de vertice e no fechamento da volta,
  curvas para os dois lados, direcao das rodas, rota com ponto repetido e
  compatibilidade com a politica de velocidade do modo fisico.
- Compilar SH-2 com a telemetria ligada e desligada e gerar a imagem normal.
  O aceite visual depende de repetir a curva do video no emulador. Esta e uma
  alteracao de runtime: nao executar `build_all`.

## Revisao apos o video 6

- No trecho de 10 a 18 segundos, a traseira do carro fica praticamente fixa
  na tela enquanto pista e arquibancada giram em torno dela. Isso distingue
  a rotacao da camera de um giro isolado da malha do carro.
- `CameraSystem::UpdateHeadingFromCarMotion` copiava imediatamente o yaw do
  trilho para `smoothedHeadingForwardWorld_` quando `railHeadingLock_` estava
  ativo. Esse atalho nao existe no Autolap fisico, que usa o filtro normal.
- Desligar o travamento de rumo na entrada da camera para o modo em trilhos.
  A posicao e o yaw da curva permanecem coerentes; a camera volta a usar o
  acompanhamento gradual, sem alterar o modo fisico.

## Estado da execucao

- Curva curta de posicao XYZ e yaw implementada para jogador e NPC; esterco
  visual corrigido e velocidade do modo em trilhos limitada pela curvatura.
- Apos o video 6, a camera do modo em trilhos passou a usar o mesmo filtro de
  rumo do modo fisico. O video mostra a traseira do carro estavel enquanto o
  mundo gira, coerente com o travamento de camera que foi removido.
- Teste host de movimento e velocidade passou. Compilacao SH-2 passou e a
  imagem normal foi gerada em `BuildDrop/Interlagos_racing.cue` em 12/11/2026.
  O resultado visual dessa ultima mudanca ainda precisa ser visto no emulador.

## Substituido pela regra do proximo vertice

O usuario esclareceu que a camera estava correta. A curva arredondada girava
a carroceria em direcao ao segmento posterior antes do proximo vertice.
Esta proposta foi substituida por `AUTO_LAP_RAIL_VERTEX_BOUND_PLAN.md`:
posicao reta no trecho ativo, yaw limitado ao rumo de seu proximo vertice e
camera novamente vinculada ao carro.
