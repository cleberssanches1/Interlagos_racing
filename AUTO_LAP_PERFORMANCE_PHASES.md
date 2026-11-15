# Plano de desempenho do autolap em trilhos

1. **Medição e testes A/B:** medir tempo de simulação dos NPCs, cálculo de velocidade, tráfego, ultrapassagem, minimapa e submissão de NPCs. Comparar 0 e 19 NPCs, minimapa ligado/desligado e NPCs simulados com desenho ligado/desligado, sempre no mesmo trecho e câmera.
2. **Minimapa:** usar os resultados para avaliar recomposição apenas das células alteradas e atualização escalonada dos marcadores, preservando a linha do circuito.
3. **PATH e velocidades:** investigar dados pré-calculados por trecho, respeitando distâncias de frenagem e preservando a direção e a velocidade existentes.
4. **Tráfego e ultrapassagem:** reduzir candidatos por segmento/trilho e avaliar um mapa pré-validado com vínculo aos dados da pista, sem eliminar a verificação dinâmica de ocupação.
5. **Renderização:** medir e reduzir faces/vértices dos LODs, rever orçamento com prioridade aos carros visíveis próximos e investigar descartes reais da SGL.
6. **Slave SH-2:** somente após medir, avaliar pacotes fixos e uma prova de conceito de preparação em paralelo, sem transferir chamadas de desenho/SGL.

Comparar gravações no mesmo trecho, câmera e condição de NPCs. Os tempos são do Master, têm sobrecusto de instrumentação e incluem esperas internas. `POLY1`/`POLY10` contam faces submetidas, não aceitação real da SGL. Validar o comportamento em emulador e hardware; não há previsão garantida de ganho de FPS antes das medições.

## Fase 1: leitura das telemetrias

Ative `AUTO_LAP_RAIL_PROFILE=1` no makefile. No modo autolap em trilhos:

- `RT`: simulação completa em trilhos (jogador e NPCs); `N`: trecho de simulação dos NPCs. `V`, `T` e `U`: partes de N usadas para velocidade, tráfego e ultrapassagem. Os tempos são médias por quadro, em milissegundos aproximados, atualizadas a cada segundo; não some as parcelas com N ou RT.
- `MAP`: atualização do minimapa; `DRAW`: seleção, descarte, ordenação e submissão dos NPCs pelo processador, sem medir diretamente o tempo de desenho da VDP1. `A`: NPCs ativos; `D`: NPCs submetidos no quadro da amostra; `B`: NPCs não desenhados por orçamento de faces.
- `L`: quantidade submetida por LOD; `F`: faces contadas pelos renderizadores; `V`: soma dos vértices dos modelos submetidos, uma estimativa; `C`: descartes por distância ou enquadramento. Contagens são do quadro da atualização e não garantem aceitação pela SGL.

Os tempos usam o temporizador FRT de 16 bits; intervalos superiores a uma volta do contador podem ser subestimados. A instrumentação também custa processamento. Para comparar, grave no mesmo trecho, com a câmera no carro principal e o mesmo número de carros:

1. Referência: `AUTO_LAP_RAIL_NPC_COUNT=19 AUTO_LAP_RAIL_NPC_RENDER=1 MINIMAP_HUD=1`.
2. Custo visual dos NPCs: mesmas opções, com `AUTO_LAP_RAIL_NPC_RENDER=0`. Os NPCs continuam simulados e no minimapa.
3. Custo do minimapa: referência com `MINIMAP_HUD=0`.
4. Base sem NPCs: referência com `AUTO_LAP_RAIL_NPC_COUNT=0`.

Altere as opções no makefile ou informe-as a `make -B build` e gere uma nova imagem para cada cenário. Os testes são comparativos: mudança no FPS pode incluir efeitos de sincronização e VDP1/VDP2, além do tempo do Master.

## Fase 2 implementada: atualização incremental do minimapa

O compositor marca as células cobertas pelas posições antiga e nova dos marcadores alterados e recompõe apenas essas células. Sobreposições são recompostas com todos os marcadores presentes, a partir da arte original da pista. A seleção de banco VDP2 é feita por célula local do marcador, permitindo que células não alteradas permaneçam no banco anterior. A melhoria de `MAP` e de FPS deve ser medida no mesmo trecho e condições do vídeo 21; a correção visual também precisa ser confirmada no emulador ou no hardware.

## Vídeo 22: continuação da otimização do minimapa

As amostras do vídeo 22 indicam MAP na faixa aproximada de 6 a 8 ms, ante 14 a 15 ms nas amostras do vídeo 21. As posições e o estado dos carros não são idênticos, portanto essa comparação indica tendência, não um benchmark controlado. DRAW aparece em aproximadamente 6 a 8 ms e o trecho N da simulação NPC em aproximadamente 2,5 ms. A segunda otimização do minimapa evita calcular orientação para diamantes de NPC e percorre somente os pixels da figura em vez de examinar o quadrado completo. Validar no Saturn/emulador o visual e medir novamente MAP e FPS.

## Renderização: descarte conservador com saída antecipada

A verificação do volume dos carros mantém o limite por segmentos e projeta cantos até que a visibilidade fique determinada. Uma caixa que pode estar fora da tela ainda percorre os oito cantos; cruzamento do plano da câmera continua aceito. A ordem de prioridade, orçamento e LOD não mudaram. O custo `DRAW` reúne culling e submissão; comparar a mesma região, câmera, quantidade de NPCs e visibilidade da VDP no emulador antes de atribuir qualquer ganho à mudança.

## Detalhamento de DRAW

Com `AUTO_LAP_RAIL_PROFILE=1`, a linha `DRAW V... S... O...` mostra médias aproximadas por quadro, atualizadas a cada segundo:

- `V`: verificações de distância e visibilidade dos NPCs, incluindo as projeções de seus volumes na câmera.
- `S`: tempo gasto nas chamadas `MeshRenderer::Render` dos NPCs no processador; não mede o tempo de desenho da VDP1.
- `O`: montagem e ordenação da lista de NPCs por prioridade e distância.

Os valores integram o `DRAW` da linha anterior; não devem ser somados a ele. O restante inclui seleção de LOD, orçamento, atualizações de contadores e a instrumentação. O desenho do carro principal, a preparação anterior das poses dos NPCs, a sincronização e o tempo da VDP1 ficam fora desses três valores. A instrumentação tem custo próprio, e o FRT de 16 bits pode subestimar intervalos superiores ao seu período. A linha usa a posição 10, que pode se sobrepor a telemetrias alternativas caso `MASTER_FRAME_PHASE_TELEMETRY=1`.

## Decomposição da renderização dos modelos

Com `AUTO_LAP_RAIL_PROFILE=1`, a linha `S T... P... M.../.../...` mostra `T`, tempo médio por quadro dos blocos de transformações e operações explícitas de matriz dos NPCs; `P`, tempo médio dentro de `DrawMesh`, incluindo a preparação local e a chamada de malha à SGL. Ambos são parcelas de `S`, medidos no Master e não são o tempo de rasterização da VDP1. O restante de S inclui laços, contadores e instrumentação; o custo de leituras FRT por malha afeta as medições. `M` apresenta as malhas efetivamente encaminhadas por LOD1/LOD2/LOD3 no quadro da atualização, não médias nem garantia de aceitação pela SGL. A linha usa a posição 17 e pode se sobrepor a telemetrias alternativas.
