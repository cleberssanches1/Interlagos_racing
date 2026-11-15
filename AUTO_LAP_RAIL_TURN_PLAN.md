# Plano: curvas no Auto Lap em Trilhos

## Diagnóstico

O integrador já interpola XYZ, mas usa o yaw inteiro do ponto atual durante
todo o trecho. Na curva, ele troca esse yaw de uma vez no ponto seguinte (há
mudanças de até cerca de 31 graus no PATH atual). O quadro sintético também
deixa `steering` em zero. O NPC reutiliza a malha do carro principal e, sem
ajuste próprio, herda a transformação visual das rodas dele.

## Ação

1. Interpolar o yaw pelo caminho angular mais curto. Usar a média dos vetores
   de entrada/saída em cada ponto, de modo que os dois trechos concordem na
   mesma orientação exatamente na junção. Preservar a posição XYZ e a altura
   calculadas pelo PATH, sem consulta TCOL por carro.
2. Derivar o esterço visual da variação de yaw por quadro. Passar o comando
   para o quadro sintético do carro principal e para as rodas dianteiras do
   NPC antes de desenhá-lo com o renderizador compartilhado.
3. Testar continuidade no ponto e na emenda da volta, sinal de esterço e
   curvas nas duas direções. Compilar o alvo SH-2 e revisar o vídeo no emulador.

## Limites

A linha do PATH continua formada por segmentos retos em XZ. Esta correção
remove o salto da orientação e liga as rodas à curva. Se ainda houver corte
visível de caminho em curvas muito fechadas, a etapa seguinte será suavizar a
posição da trilha e validar o corredor da pista fora do runtime.

## Resultado da implementação

- Yaw contínuo nos pontos e na emenda da volta; o cálculo usa o caminho
  angular mais curto, inclusive na passagem 359→0 grau.
- Esterço e variação de yaw publicados no quadro do carro principal.
- Esterço visual independente aplicado às rodas dianteiras do NPC antes do
  seu draw, preservando o estado de rodas do carro principal.
- Teste host do integrador, compilação SH-2, ISO e validação de headers:
  concluídos. A inspeção visual no emulador ainda depende de uma nova volta.
