# Ultrapassagem e câmera para o grid em trilhos

## Estado atual

- O jogador, o primeiro NPC e os nove NPCs adicionais avançam em trilhos; apenas os dois primeiros participam da resposta de contato atualmente implementada.
- Os nove NPCs adicionais compartilham as linhas 0 e 2, mas ainda não mudam de linha nem evitam outros carros.
- `cameraNpcFocus_` e o protocolo de transferência da esteira representam somente o jogador e o primeiro NPC. A escolha do foco, a posição e a janela de segmentos precisam migrar juntas para um identificador de veículo.
- O descarte dos NPCs adicionais usa projeção na tela e distância circular de até 20 segmentos; o jogador e o NPC focado têm caminhos específicos de desenho.
- Há registro de trechos da linha 2 fora do asfalto. A simples presença da linha no PATH não comprova que uma manobra é segura.

## Implementação proposta

1. Criar identificadores estáveis para jogador e NPCs, com poses, velocidade, linha, índice, progresso e disponibilidade consultáveis de forma uniforme. Manter os trilhos compartilhados e os estados individuais.
2. Produzir, fora do runtime, uma tabela por linha e trecho que indique se uma mudança é utilizável, considerando malha de asfalto, largura do carro, altura, sentido e continuidade. Identificar explicitamente trechos inseguros da linha 2 e validar as transições 0↔2; não consultar faces por carro a cada quadro.
3. Avaliar carros próximos por altura, posição longitudinal e lateral e velocidade relativa. Ao encontrar um mais lento à frente, verificar espaço antes, ao lado e após o carro na linha alternativa. Se houver espaço e trecho validado, iniciar mudança suave, sem teleporte; se não houver, reduzir a velocidade para manter distância.
4. Durante a mudança, acompanhar progresso correspondente na linha de destino, limitar aceleração lateral e sincronizar posição, altura e direção. Depois de completar a passagem, escolher continuar na nova linha ou voltar quando estiver segura. Impedir mudanças simultâneas para a mesma vaga com reservas de curta duração e regras de prioridade.
5. Estender o contato a pares de veículos candidatos, sem depender de visibilidade; fazer broad phase por segmentos e distância, e resolver cada par apenas uma vez. Não garantir evitar colisões até que a resposta seja validada para os onze carros.
6. Substituir o foco booleano por índice de veículo atual e índice solicitado. X percorre jogador e NPCs ativos e volta ao jogador. Preservar a transferência existente: janela residente troca imediatamente; destino distante usa relocação e cobertura, sempre ancorando a esteira, câmera e LOD no mesmo veículo selecionado.
7. Aplicar o mesmo teste de distância circular e interseção com a câmera a todos os carros não focados. O focado é desenhado em LOD1; os demais seguem os limiares de 3/7 segmentos e o limite de 20. Manter margem para o orçamento VDP1 e informar carros ativos, descartados e efetivamente desenhados.
8. Testar ultrapassagem livre, pista ocupada, linhas inseguras, direção oposta, carros em alturas distintas, duas manobras concorrentes, fim da volta, foco distante e retorno ao jogador. Medir CPU, Low/High Work RAM e VDP1 com todos os NPCs antes de validar no emulador.

## Estado da implementação

- Implementada a seleção cíclica do jogador e dos NPCs ativos, com índice de destino para a transferência da esteira e seleção de LOD/descarte em relação ao foco. A transição de janela e a câmera ainda precisam de teste no emulador.
- Implementada uma primeira regra conservadora de redução de velocidade para NPCs com veículo mais lento à frente no mesmo corredor; a detecção usa posição e altura, é escalonada entre quadros e não depende da câmera. A regra não substitui colisão entre todos os pares.
- Criado `tools/audit_rail_lane_safety.py` para confrontar pontos das linhas 0 e 2 com o asfalto de `TCOL.BIN`. Na versão atual encontrou 1 de 321 pontos por linha sem confirmação nas três amostras laterais. Esse teste não valida o caminho completo entre pontos nem o corredor de mudança de linha.
- Ainda não foi implementada a ultrapassagem por troca de linha: faltam validação contínua do corredor, integração da transição de linha e tratamento de reservas/conflitos. Também faltam colisões para todos os pares e medições de desempenho com todos os carros. Não confundir a regra de desaceleração com a ultrapassagem solicitada.
