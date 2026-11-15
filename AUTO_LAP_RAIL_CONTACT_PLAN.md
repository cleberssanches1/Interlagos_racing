# Plano: contato e retorno ao trilho no Auto Lap em trilhos

## Diagnóstico do código atual

- `ResolveAutoLapCarContact` exige `AutoLapPhysicsEnabled()`, que é falso no modo em trilhos. Portanto esse modo não executa a colisão entre carros.
- `TickRailAutoLap` amostra diretamente a posição de cada rota a cada quadro. Um empurrão aplicado apenas à posição publicada desapareceria no quadro seguinte.
- A política `AutoLapCarContactPolicy::ResolveSwept` já calcula contato varrido, separação e impulso aproximado entre um par. Seu uso atual está ligado aos estados e consultas de solo do Auto Lap físico e não pode ser ligado ao modo em trilhos apenas removendo a guarda.
- Hoje há um NPC (`kNpcRailCount = 1`), dois estados de trilho individuais e rotinas com acesso explícito ao slot zero. A renderização e o foco da câmera consomem as posições publicadas.

## Implementação proposta

1. Introduzir para cada carro um estado fixo de contato e recuperação, separado do estado de progresso do PATH: deslocamento e velocidade do impacto no plano XZ, cooldown, rota atribuída e estado de retorno. Sem alocação por quadro.
2. Em cada tick, calcular primeiro as poses pretendidas de todos os carros; detectar contatos por par usando as poses anteriores e pretendidas, com teste vertical e verificação varrida para evitar atravessamento em alta velocidade. A detecção não deve depender de visibilidade na câmera.
3. Adaptar a política de dois discos existente para uma interface neutra entre dois carros, preservando o uso do modo físico. Resolver cada par uma vez, aplicar afastamento limitado e impulso proporcional à velocidade relativa, com cooldown para evitar impulsos repetidos. Manter a regra existente de impacto traseiro: o atingido não recebe redução de velocidade pelo impacto; o atacante perde velocidade.
4. Persistir o deslocamento e o impulso de cada carro sobre sua pose de referência no PATH. Integrar e amortecer o impulso de forma limitada por quadro, com limite de afastamento; não sobrescrever a posição com a pose exata do trilho no quadro seguinte.
5. Ao recuperar, procurar localmente o ponto projetado mais próximo em trechos vizinhos das linhas elegíveis do próprio circuito, respeitando altura, sentido, progresso e continuidade. Usar sua linha atual como preferência e mudar de linha somente quando a alternativa for válida, conectada e mais próxima com margem. Evitar escolher um trecho distante que se aproxime visualmente em um cruzamento ou retorno da pista. Se não houver alternativa válida, seguir a linha atual e limitar o desvio; não fazer busca global por quadro.
6. Retornar suavemente por deslocamento lateral e orientar o carro pelo alvo da rota selecionada. Transferir o progresso e o índice de modo consistente antes de trocar a rota; preservar altura da linha e manter o índice de segmento/câmera/minimapa sincronizado com a posição publicada. Tratar passagem 319→0 e posições distantes da esteira sem consultar malha de solo por NPC a cada quadro.
7. Publicar uma única pose final por carro para renderização, câmera, esteira e minimapa. A esteira acompanha somente o carro em foco. Não modificar o caminho do Auto Lap físico.
8. Escalar de um par para uma lista fixa de carros e pares candidatos. Para ~20 carros, começar com uma etapa barata por proximidade em XZ e altura, e medir pares, testes varridos e tempo de CPU. Se necessário, usar agrupamento espacial ou por progresso, sem descartar carros apenas por estarem fora da câmera.

## Validação

- Testes host: contato frontal, lateral e traseiro; varredura de alta velocidade; separação sem reaplicar impulso contínuo; repouso, amortecimento e recuperação; troca de linha válida e rejeição de linha de altura/sentido incorreto; fechamento da volta; múltiplos pares simultâneos e independência de estado.
- Testar duas linhas paralelas sem falso contato e colisões repetidas sem sobreposição permanente ou parada indefinida.
- Compilar SH-2 e validar uso de RAM e tempo com 2, 10 e 20 carros simulados; registrar quantos são desenhados separadamente dos simulados.
- No emulador: colisão com ambos os focos de câmera, carros fora da tela, troca de foco acima de 20 segmentos, curvas, bordas e várias voltas. Confirmar que não há regressão na esteira e que o Auto Lap físico mantém seu comportamento.

## Decisão de implementação

Entregar primeiro a mecânica com os dois carros existentes e os limites medidos. Generalizar para 20 somente depois de validar tempo, memória, dados das linhas e disponibilidade de modelos LOD. O teto de afastamento e a escolha da linha precisam ser calibrados contra a largura real das linhas do PATH e os limites da pista.

## Estado da implementação

- Implementado para o carro principal e um NPC: contato varrido, separação, impulso limitado, estado independente de deslocamento e retorno gradual à linha atribuída. A câmera e o desenho usam as posições publicadas após o contato.
- Teste host de contato e amortecimento e compilação SH-2 passaram. A imagem precisa de teste de colisão no emulador.
- Ainda falta escolher e transferir o carro para o trilho válido mais próximo. A implementação atual retorna à linha original. Também faltam a generalização para vários pares e as medições com 10 e 20 carros; não se deve considerar essas partes concluídas.
