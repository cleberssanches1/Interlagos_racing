# Prioridade dos NPCs e minimapa

1. Ordenar os NPCs ativos pela distância no plano da pista em relação ao carro acompanhado pela câmera, incluindo o primeiro NPC e os demais carros do grid. Empates usam o identificador estável; o carro em foco tem prioridade.
2. Preservar testes de visibilidade, LOD e orçamento, usando a nova ordem somente na submissão dos NPCs. Não alterar simulação, colisão ou posição dos veículos.
3. Aumentar o compositor VDP2 de três para onze marcadores e enviar a posição por segmento do jogador e de todos os dez NPCs ativos, independentemente de estarem visíveis na câmera.
4. Reservar células VDP2 para os marcadores adicionais, verificar limites do atlas e disponibilidade de memória e manter a composição da pista sob marcadores sobrepostos.
5. Testar a ordenação e a composição, compilar todos os módulos SH-2 e validar no emulador o consumo de VDP2, a prioridade ao trocar de câmera, o FPS e o mapa durante uma volta.

O minimapa usa a mesma coordenada para carros no mesmo segmento; marcadores podem ficar sobrepostos. O contador de polígonos é uma estimativa de submissão; o ordenamento não garante desenho quando os limites de SGL/VDP1 são atingidos.
