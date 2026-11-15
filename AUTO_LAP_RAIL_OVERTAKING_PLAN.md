# Ultrapassagem no autolap em trilhos

1. Manter um estado de faixa por NPC, compartilhando os dois trilhos carregados, e conservar a regra de redução de velocidade ao aproximar-se de outro carro.
2. Quando um NPC mais rápido encontrar tráfego, verificar se a outra faixa está livre, inclusive em relação ao jogador e a todos os NPCs. Permitir apenas uma mudança de faixa de cada vez para evitar reservas conflitantes.
3. Antes da manobra, amostrar o corredor previsto na malha de asfalto TCOL. Se não houver confirmação de solo, altura compatível ou espaço livre, não iniciar a mudança e continuar seguindo o carro da frente.
4. Interpolar suavemente posição e altura entre pontos correspondentes dos trilhos, ajustar a direção pelo movimento e transferir o progresso para o novo trilho ao concluir. Evitar alocação por quadro.
5. Testar as políticas de faixa, transferência de progresso, tráfego e fechamento da volta; compilar para SH-2. Validar em emulador trechos de curva, linha 2, tráfego, FPS e memória.

As consultas de solo são feitas apenas antes de uma manobra candidata, não como física de cada carro em todos os quadros. Amostragem finita não certifica todo o corredor nem detecta todas as paredes; a execução no jogo é necessária para ajustar os limites. O contato físico atual continua limitado ao jogador e ao primeiro NPC.
