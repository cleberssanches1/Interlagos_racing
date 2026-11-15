# Plano: frente do carro apontada ao proximo vertice do PATH

## Evidencia e diagnostico

- No video `C:\vídeos\4_volta_no_auto_lap_2.mp4`, o carro continua avancando,
  a pista e o fundo permanecem renderizados e o FPS fica perto de 29-30.
  O problema visivel e a orientacao do carro nas curvas, nao uma falha da
  esteira ou de carga de textura.
- `AutoLapRailMotion::Sample` posiciona o carro por interpolacao linear entre
  `centers[i]` e `centers[i+1]`, mas calcula o yaw misturando a tangente do
  trecho anterior, a do trecho atual e a do seguinte. Portanto a frente pode
  apontar para fora do vetor ate o proximo vertice enquanto a posicao ainda
  percorre o trecho atual.
- A linha central do `PATH.NYA` tem 321 pontos, sem trechos XZ de tamanho
  zero. O desvio maximo teorico do yaw atual em relacao a tangente ativa e
  cerca de 15,4 graus; a maior mudanca entre tangentes consecutivas e cerca
  de 30,8 graus. Esses numeros foram medidos no arquivo atual.
- A inversao global do yaw ja foi refutada pelo video anterior. Preservar o
  sinal de yaw usado no renderer e o offset visual do modelo.
- `CAR1.NYA` tem cinco meshes, enquanto a calibracao de frente tenta usar o
  mesh de indice 5; o arquivo de anchors alternativo nao esta em `cd/data`.
  Assim, o offset visual cai no valor padrao. O eixo frontal real do modelo
  precisa de uma verificacao unica antes de atribuir qualquer erro residual
  ao PATH.

## Implementacao proposta

1. Criar uma telemetria curta, habilitavel por flag de build e desligada por
   padrao: indice do ponto, fracao do trecho, yaw do trecho ativo, yaw da
   pose, yaw enviado ao renderer e erro angular. Usar o mesmo diagnostico
   para o carro principal e para o NPC, sem alocacao por quadro.
2. Em `AutoLapRailMotion::Sample`, manter XYZ como esta e definir o yaw da
   carroceria como `route.yawDeg[i]`. Esse angulo ja e calculado uma vez a
   partir de `centers[i] -> centers[i+1]` depois da eventual inversao da
   ordem do percurso. Como o carro esta sobre esse mesmo segmento, esse
   angulo equivale a mirar do carro para o proximo vertice, sem `atan2`
   adicional a cada quadro.
3. Na transicao de vertice, avancar `index` e `distanceRaw` antes de gerar a
   pose, como `Step` ja faz. Se um PATH futuro contiver pontos XZ duplicados,
   pular o trecho nulo de forma limitada. Se nove trechos consecutivos forem
   nulos, rejeitar a pose, pois nao existe proximo vetor utilizavel. Testar
   tambem o fechamento ultimo -> primeiro ponto da volta.
4. Aplicar a mesma regra aos dois carros, pois `Step` atende tanto a rota
   central quanto a rota do NPC. Manter camera, movimento, esteira, fisica
   do outro modo Autolap e offset visual sem alteracoes nessa etapa.
   Verificar em uma reta conhecida se o nariz do modelo coincide com esse
   yaw; caso exista um erro constante, corrigir somente o offset visual
   calculado no carregamento do carro, nunca o sinal por quadro.
5. Separar o esterco visual das rodas do salto do yaw no vertice: calcular a
   intencao de curva pela diferenca entre `yaw[i]` e `yaw[i+1]`, limitada e
   filtrada no estado de cada carro. Isso permite antecipar a curva sem
   girar a carroceria antes de chegar ao proximo ponto.

## Validacao e criterio de aceite

- Teste host com uma reta, curvas para ambos os lados, passagem 359/0 graus,
  trecho nulo e fechamento da volta. Para cada pose nao degenerada, o yaw da
  carroceria deve diferir no maximo 1 grau da direcao `posicao -> proximo
  vertice`.
- Auditoria offline da linha central e da linha do NPC do `PATH.NYA` atual.
  As mudancas de ate 30,8 graus ao cruzar um vertice sao esperadas com a
  regra exata; se o salto visual for inaceitavel, a proxima decisao sera
  densificar apenas esses trechos do PATH ou adotar um alvo a distancia fixa
  adiante, com limite explicito de erro angular.
- Compilar SH-2, gerar ISO e revisar no emulador o S do Senna e o fechamento
  da volta. Confirmar carro principal e NPC apontando para o proximo ponto,
  sem giro no sentido oposto e sem regressao na camera/esteira. Essa mudanca
  de runtime nao exige executar `build_all`.

## Execucao em 12/11/2026

- `Sample` usa o yaw ja calculado para o segmento ativo; a mesma rotina atende
  o carro principal e o NPC. `Step` avanca sobre pontos XZ repetidos e calcula
  o esterco das rodas com antecipacao limitada e filtro de 8 unidades/quadro.
- `AUTO_LAP_RAIL_HEADING_DIAG=1` no `make` exibe `RP` e `RN` nas linhas 27/28
  com indice, progresso, yaw do trecho, da pose e da renderizacao e erro
  para o proximo vertice. O valor padrao e zero.
- Teste host passou para reta, curvas nos dois sentidos, volta, trecho nulo,
  estados independentes e diferenca angular 359/1. Auditoria do `PATH.NYA`
  atual: linhas central e NPC, nas duas ordens, sem trechos XZ nulos e com
  erro angular maximo de 0 grau nas amostras do trecho.
- Compilacao SH-2 passou com a telemetria ligada e desligada. O build normal
  gerou `BuildDrop/Interlagos_racing.cue` e `.bin`. A revisao visual no
  emulador ainda depende da execucao do jogo.
