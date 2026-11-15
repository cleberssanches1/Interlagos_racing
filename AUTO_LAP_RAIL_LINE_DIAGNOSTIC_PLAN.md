# Plano: orientação e identidade dos trilhos no Auto Lap

1. Identificar a linha selecionada e os índices atual e seguinte de cada carro, mantendo a rota e o estado próprios de cada um.
2. Mostrar o rumo geométrico do trecho, yaw publicado e yaw de renderização, além do carro sob foco, para localizar a primeira divergência na curva do vídeo 11.
3. Compilar uma imagem de diagnóstico com a flag existente, testar a compilação normal e preservar o caminho de movimento atual até existir evidência da etapa responsável pela rotação visual.
4. No emulador, repetir a curva com foco em cada carro e registrar as leituras antes, durante e após o desvio. Se os valores forem coerentes, auditar a matriz e o eixo frontal do modelo; caso contrário, corrigir a primeira etapa divergente.
5. Validar que a linha central e a lateral nunca compartilham o índice ou os pontos de forma acidental, inclusive no fechamento da volta e ao trocar o foco da câmera.

O vídeo mostra o carro transversal, mas não comprova troca de trilho nem identifica a etapa responsável. Não é necessário reconstruir os segmentos.
