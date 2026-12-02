# Visibilidade da pista no Formula 1 (PS1) e na esteira do Interlagos

Como o Formula 1 de 1996 (NTSC-U, SCUS-94353, circuito Brasil) escolhe o que entra na tela, e como usar a mesma ideia no `Interlagos_racing` sem carregar a volta inteira.

A leitura do `GAME.EXE` é desmontagem estática (Capstone). Os endereços são VAs do executável de PS1. Não é execução observada no emulador.

## Duas malhas dentro do mesmo OBJ

`extracted\files\INGAME\BRAZIL\extraido\WORLD\BRAZIL.obj` junta o que o jogo guarda separado em `BRAZIL.WWF`.

| Grupo no OBJ | Quantidade no Brasil | Papel |
|---|---|---|
| `track_000` … `track_432` | 433 seções | Asfalto. Cada seção é um registro de 48 bytes em `TRACKDAT`. |
| `cell_CC_RR_II` | 530 objetos | Cenário. Grade de 8 colunas por 12 linhas, 64 células ocupadas. |

O jogo não desenha esse arquivo inteiro. Em cada quadro ele liga um subconjunto das 433 seções e dos 530 objetos.

## 1. A seção do carro escolhe o conjunto

O carro do jogador ocupa um registro de 1008 bytes. O índice desse carro está no halfword `0x800DB10C`. No registro, a word em `+0x17C` aponta para a seção de `TRACKDAT` em que o carro está.

O índice da seção é essa distância dividida por 48. `0x8001D108` faz essa conta e chama `0x8007DC58`. Se o índice é o mesmo do quadro anterior, a função volta na hora e reusa o mapa já expandido. Quando o índice muda, o conjunto visível é trocado.

A câmera não entra nessa escolha. `CAMERAS.DAT` é a lista de câmeras de TV e de replay (`NORMAL CAMERA`, `TV CAMERA`). O mapa de visibilidade segue a seção do carro.

## 2. O arquivo BRAZIL.REJ

`extracted\files\INGAME\BRAZIL\extraido\RESOURCE\BRAZIL.REJ` tem 31456 bytes e 433 registros, um por seção de asfalto.

- Os primeiros 434 halfwords são a tabela de offsets. O último offset é o fim do arquivo.
- Cada registro é uma corrida comprimida: um byte `N` grava `N` zeros, os dois bytes seguintes são copiados como estão, e `0xFF` termina.
- `0x8007DC58` expande isso para cerca de 120 a 122 bytes no buffer `0x800CF92C`.
- Se a expansão passar de 512 bytes, o jogo escreve `rejectmap too big!`.
- Depois da expansão, o bit 0 do primeiro byte é forçado para 0.

Os zeros do fim não são gravados. Por isso o tamanho expandido varia um pouco de uma seção para outra.

## 3. Cada bit é um pedaço da pista

O bit `i` está em `byte[i >> 3]`, deslocado `(i & 7)` vezes, mascarado com 1.

- Bits `0` … `432`: as 433 seções de asfalto, na ordem de `TRACKDAT`.
- Bits a partir de `433`: os objetos de cenário, na ordem da cadeia de `MAPBLOCK`. O índice inicial é a contagem de seções mais o halfword em `+0x0A` do pai. Cada objeto seguinte consome o próximo bit. O elo da cadeia é o tamanho em `+0x12`.

Bit 1 esconde. O desenho recebe `a1 = -1` e `0x8006DFC0` / `0x8006DC9C` voltam sem emitir polígonos. Bit 0 deixa o pedaço elegível. Em todos os 433 registros o bit da própria seção do carro está em 0, então o asfalto debaixo do carro não entra na lista de escondidos. No Brasil a média é cerca de 59 seções e 43 objetos escondidos por registro.

`433 + 530 = 963` bits. Cabem em 121 bytes. Isso fecha com o tamanho expandido do REJ.

Antes desse teste, `0x8006D7BC` pendura cada seção numa âncora. O centro da seção precisa cair num quadrado em volta da âncora. O raio é o halfword `+6` da âncora, deslocado 8 bits. Se nenhuma âncora pega, o mesmo teste usa um quadrado quatro vezes maior (deslocamento de 10 bits). Seção sem âncora gera o texto `unassigned section!`. No fim da amarração o jogo imprime `TRACKSECTIONS IN:%d,ASSIGNED %d`. O desenho percorre a lista ligada em `+0x1C` e ainda exige o bit do REJ.

## 4. O que a câmera faz depois

O pedaço com bit 0 ainda passa pela câmera. No asfalto, `0x8006DFC0` compara o centro da seção com o ponto de visão em `0x800DD874` e descarta o eixo que sai de `±0x7D00` (32000 unidades). No cenário, `0x800760B8` usa o ponto em `0x800DD860` e descarta a diferença maior que `0x6D60` (28000). A mesma seção do carro com a câmera virada para o outro lado muda quem passa nessa caixa. O registro do REJ não muda.

Faces de costas caem no `NCLIP` (`0x80076F74`). Não há z-buffer. Os polígonos que sobram entram numa ordering table. `Mesh polys` e `World polys` são os contadores desses dois caminhos.

`MEDIUM.DAT` e `FARSTUFF.DAT` são outros bancos, carregados pelo nome na entrada da pista. No Brasil, `FARSTUFF.DAT`, `PRIORITY.DAT` e `BRAZIL.CLR` estão vazios. Eles não substituem o REJ.

## 5. O que a esteira do Interlagos faz hoje

No `Interlagos_racing` a pista já é fatiada. O Blender `INTERLAGOS_LOD_1.blend` exporta `pista_seg.001` … `pista_seg.290` para `seg_XXX.obj`, e `build_all_nya_geo_mat.ps1 -RebuildSegmentsMap` monta os segmentos que o Saturn desenha.

A esteira não deixa os 290 residentes. `segmentRenderers_` é um pool fixo. `ResolveWindowStartFromCarSegment`, em `src/track_streaming_policy.hpp`, posiciona a janela a partir de `observedCarSegmentId_`. Há uma reserva de até 4 segmentos atrás do carro (`kTurnaroundReserveSegments`) para a inversão de sentido. O rank na janela escolhe o LOD: perto do carro a malha é densa, longe ela é baixa. A câmera define o sentido da janela. O desenho só ordena o que já está nos slots.

Essa janela é contínua ao longo da volta: alguns segmentos atrás e o resto à frente. No Formula 1 o conjunto da seção pode ser esparso.

## 6. Como usar os objetos do Formula 1 nesse motor

O `BRAZIL.obj` não deve entrar como um único segmento, nem os 963 pedaços devem ficar residentes. A esteira continua sendo o pool. O que muda é a regra de quem ocupa os slots.

### Exportação

1. Cada `track_NNN` vira um segmento de asfalto. O id de jogo é a ordem da volta. No PS1 o id 0 existe; no Interlagos os ids de `seg_XXX` começam em 1, então `track_000` corresponde ao segmento 1 se a ferramenta exigir isso.
2. Cada objeto `cell_*`, na ordem em que `wwf_to_obj.py` grava o OBJ, vira um chunk de cenário. O bit dele é `433 + ordem`.
3. As texturas continuam as TGA já geradas em `TEXTURES_TGA`, com o mesmo material `slot_NNN`.
4. O REJ do Brasil já é a tabela pronta. Não é preciso inventar visibilidade para esse circuito. Para Interlagos, com 290 segmentos e sem `BRAZIL.REJ`, a tabela equivalente tem de ser gerada por fora.

São 433 seções de asfalto, não 290. O pool da esteira não cresce por causa disso. Só muda quantos ids existem na volta.

### Em cada quadro

1. A física informa o segmento sob o carro, como já faz em `observedCarSegmentId_`.
2. Se o segmento mudou, expande o registro correspondente do mapa (o REJ, ou a tabela nova). Guarda o resultado. Repetir a expansão no mesmo segmento não muda nada.
3. Asfalto: tira da janela os ids que o registro esconde. O que sobra ainda precisa cair na caixa da câmera (`±32000` nas unidades do PS1). A reserva de 4 segmentos atrás do carro permanece. Os ranks perto do carro continuam em `lod_0`, porque a altura das rodas depende dessa malha.
4. Cenário: os objetos que o registro não esconde, e cujo centro cabe na caixa da câmera, entram num pool separado. Eles não ocupam slot de asfalto.
5. Id escondido pelo registro não é construído.

A caixa da câmera continua necessária. O registro do REJ só depende da seção do carro. A caixa é o que muda quando a câmera gira.

### Gerar a tabela para Interlagos

Para os 290 `seg_XXX`, um registro por segmento, no mesmo formato do REJ ou numa tabela de ids já expandida:

- Marcar os segmentos de asfalto cujo volume corta um cone à frente da câmera de chase colocada naquele segmento, mais a reserva atrás.
- Marcar os objetos de cenário cujo centro cai na mesma região.
- Os bits em 1 são os pedaços escondidos naquela seção do carro. O resto fica elegível e a caixa da câmera faz o corte fino.

Isso é uma aproximação do REJ original. O arquivo do Brasil não precisa dessa etapa: os 433 registros já dizem o conjunto.

### O que permanece do motor atual

- `ResolveWindowStartFromCarSegment` e a reserva de inversão.
- Slide de um slot por vez. Trocar a janela inteira quando o carro muda de seção apaga a pista, como o rebuild completo já mostrou.
- LOD por rank, textura 64 perto e 32 longe.
- Fundo no VDP2, fora da esteira.
- Probes de altura só nos segmentos densos sob o carro.

## Referência rápida

| Peça | Onde |
|---|---|
| Malha única exportada | `...\BRAZIL\extraido\WORLD\BRAZIL.obj` |
| Mapa de bits | `...\BRAZIL\extraido\RESOURCE\BRAZIL.REJ` |
| Expansão do mapa | `GAME.EXE` `0x8007DC58` |
| Escolha pela seção do carro | `GAME.EXE` `0x8001D108` |
| Amarração seção–âncora | `GAME.EXE` `0x8006D7BC` |
| Teste do bit e desenho | `GAME.EXE` `0x8006D5EC` (asfalto `0x8006DFC0`, cenário `0x8006DC9C`) |
| Corte pela distância | `GAME.EXE` `0x800760B8`, limite `0x6D60` |
| Esteira | `Projects\Interlagos_racing\src\track_system.cxx` |
| Janela a partir do carro | `src\track_streaming_policy.hpp`, `ResolveWindowStartFromCarSegment` |
