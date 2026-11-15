# Auto Lap em Trilhos — plano de implementação

## Objetivo

Criar uma opção de menu independente do Auto Lap físico. Nesta opção, o carro
principal e o NPC existente avançam pelas linhas central e lateral do PATH.NYA.
Nenhum dos dois executa a física de rodas ou consulta a TCOL para obter altura.

## Etapas

1. Acrescentar o modo ao catálogo e transportar a escolha até o loop sem mudar
   a opção Auto Lap atual.
2. Criar um integrador pequeno, determinístico e testável: progresso local,
   velocidade, interpolação XYZ, yaw e ID de segmento. Usar os pontos PATH
   já residentes, sem alocação durante o quadro.
3. Na inicialização do novo modo, exigir PATH válido e reter a linha lateral
   por transferência do buffer já lido. Falha de dados interrompe o piloto
   automático com diagnóstico, em vez de iniciar fora da pista.
4. Atualizar os dois carros pelo integrador; publicar o carro principal para
   câmera, esteira, áudio e velocímetro. Reutilizar o renderizador existente
   para o NPC, com descarte visual por enquadramento/segmento.
5. Validar menu, integrador, build SH-2 e teste no emulador: partida, S do
   Senna, volta completa, troca de câmera e retorno ao Auto Lap físico.

## Limites desta primeira versão

Dois carros, nas linhas 1 e 0 existentes. A expansão para 20 requer estado por
carro e trilhas compartilhadas; não deve copiar 321 pontos para cada carro.
Disputa, mudança de linha e colisão em coordenadas de trilho ficam para etapa
posterior. O modo físico permanece disponível para comparação.
