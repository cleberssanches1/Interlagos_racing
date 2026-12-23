"""Demarca faces consecutivas da pista em segmentos quase iguais.

Uso no Blender:
1. Selecione o objeto da pista e entre em Edit Mode.
2. Selecione somente a faixa de faces que percorre o centro da pista.
3. Se a pista for fechada, deixe ativa por ultimo a face onde SEG_000 deve comecar.
4. Abra este arquivo no Text Editor do Blender e pressione Run Script.

O script nao corta a malha. Ele grava:
- atributo de face inteiro ``track_segment_id``;
- atributo de aresta inteiro ``track_segment_boundary``;
- opcionalmente, UV seams nas arestas divisorias para ficarem visiveis.

Para 763 faces e TARGET_SEGMENTS=190, o resultado tem 187 grupos de quatro
faces e tres grupos de cinco faces, distribuidos ao longo do circuito.
"""

from collections import Counter, deque

import bmesh
import bpy


# -----------------------------------------------------------------------------
# Configuracao
# -----------------------------------------------------------------------------

TARGET_SEGMENTS = 190
FACE_LAYER_NAME = "track_segment_id"
EDGE_LAYER_NAME = "track_segment_boundary"
ORIGINAL_SEAM_LAYER_NAME = "track_segment_original_seam"

# As divisorias ficam vermelhas quando a visualizacao de Seams esta habilitada.
# Desative se essas seams puderem interferir no seu unwrap de UV.
MARK_BOUNDARIES_AS_SEAMS = True

# Em uma pista fechada, a face ativa define o inicio. Esta opcao troca o sentido.
REVERSE_ORDER = False

# Use um indice numerico para forcar a face inicial; None usa a face ativa.
START_FACE_INDEX = None


def fail(message):
    raise RuntimeError("[Track Segments] " + message)


def selected_face_graph(selected_faces):
    """Retorna adjacencia por aresta entre as faces selecionadas."""
    selected = set(selected_faces)
    adjacency = {}

    for face in selected_faces:
        neighbors = set()
        for edge in face.edges:
            neighbors.update(other for other in edge.link_faces if other in selected and other is not face)
        adjacency[face] = sorted(neighbors, key=lambda item: item.index)

    visited = set()
    queue = deque([selected_faces[0]])
    while queue:
        face = queue.popleft()
        if face in visited:
            continue
        visited.add(face)
        queue.extend(adjacency[face])

    if len(visited) != len(selected_faces):
        fail(
            f"a selecao tem {len(selected_faces) - len(visited)} face(s) desconectada(s). "
            "Selecione uma unica faixa continua."
        )

    branching = sorted(face.index for face, neighbors in adjacency.items() if len(neighbors) > 2)
    if branching:
        preview = ", ".join(map(str, branching[:12]))
        suffix = "..." if len(branching) > 12 else ""
        fail(
            "a faixa possui bifurcacoes. Cada face deve tocar no maximo duas outras "
            f"faces selecionadas. Faces problematicas: {preview}{suffix}"
        )

    return adjacency


def active_selected_face(bm, selected):
    selected_set = set(selected)
    try:
        active = bm.faces.active
    except AttributeError:
        active = None

    if active in selected_set:
        return active

    active = bm.select_history.active
    return active if isinstance(active, bmesh.types.BMFace) and active in selected_set else None


def choose_start_face(bm, selected, adjacency, is_closed):
    by_index = {face.index: face for face in selected}

    if START_FACE_INDEX is not None:
        start = by_index.get(START_FACE_INDEX)
        if start is None:
            fail(f"START_FACE_INDEX={START_FACE_INDEX} nao pertence a selecao.")
    elif is_closed:
        start = active_selected_face(bm, selected) or min(selected, key=lambda face: face.index)
    else:
        endpoints = sorted(
            (face for face in selected if len(adjacency[face]) == 1),
            key=lambda face: face.index,
        )
        start = endpoints[-1 if REVERSE_ORDER else 0]

    if not is_closed and len(selected) > 1 and len(adjacency[start]) != 1:
        fail("em uma faixa aberta, START_FACE_INDEX precisa indicar uma das faces das pontas.")

    return start


def order_faces(bm, selected, adjacency):
    """Ordena uma cadeia aberta ou um ciclo simples de faces."""
    if len(selected) == 1:
        return selected[:], False

    degrees = Counter(len(adjacency[face]) for face in selected)
    is_closed = degrees[2] == len(selected)
    is_open = degrees[1] == 2 and degrees[2] == len(selected) - 2

    if not (is_closed or is_open):
        fail(
            "a topologia selecionada nao e uma cadeia nem um ciclo simples. "
            f"Distribuicao dos graus de vizinhanca: {dict(sorted(degrees.items()))}"
        )

    start = choose_start_face(bm, selected, adjacency, is_closed)
    ordered = [start]
    visited = {start}
    previous = None
    current = start

    if is_closed:
        first_options = adjacency[start]
        next_face = first_options[-1 if REVERSE_ORDER else 0]
    else:
        next_face = adjacency[start][0]

    while True:
        if is_closed and next_face is start:
            break
        if next_face in visited:
            fail(f"ciclo prematuro encontrado na face {next_face.index}.")

        ordered.append(next_face)
        visited.add(next_face)
        previous, current = current, next_face

        candidates = [face for face in adjacency[current] if face is not previous]
        if not candidates:
            break
        if len(candidates) != 1:
            fail(f"ordem ambigua na face {current.index}.")
        next_face = candidates[0]

    if len(ordered) != len(selected):
        fail(f"foram ordenadas {len(ordered)} de {len(selected)} faces.")

    return ordered, is_closed


def balanced_group_sizes(face_count, target_segments):
    """Distribui o resto uniformemente sem criar grupos vazios."""
    if target_segments < 1:
        fail("TARGET_SEGMENTS precisa ser maior que zero.")
    if target_segments > face_count:
        fail(
            f"TARGET_SEGMENTS={target_segments} excede as {face_count} faces selecionadas."
        )

    boundaries = [(index * face_count) // target_segments for index in range(target_segments + 1)]
    return [boundaries[index + 1] - boundaries[index] for index in range(target_segments)]


def main():
    obj = bpy.context.edit_object
    if obj is None or obj.type != "MESH":
        fail("execute em Edit Mode com um unico objeto de malha ativo.")

    mesh = obj.data
    bm = bmesh.from_edit_mesh(mesh)
    bm.faces.ensure_lookup_table()
    bm.edges.ensure_lookup_table()

    selected = [face for face in bm.faces if face.select]
    if not selected:
        fail("nenhuma face esta selecionada.")

    adjacency = selected_face_graph(selected)
    ordered, is_closed = order_faces(bm, selected, adjacency)
    sizes = balanced_group_sizes(len(ordered), TARGET_SEGMENTS)

    face_layer = bm.faces.layers.int.get(FACE_LAYER_NAME)
    if face_layer is None:
        face_layer = bm.faces.layers.int.new(FACE_LAYER_NAME)

    edge_layer = bm.edges.layers.int.get(EDGE_LAYER_NAME)
    if edge_layer is None:
        edge_layer = bm.edges.layers.int.new(EDGE_LAYER_NAME)

    # Permite rodar novamente sem acumular seams antigas. Na primeira execucao,
    # guarda o estado original; nas seguintes, restaura antes de remarcar.
    if MARK_BOUNDARIES_AS_SEAMS:
        original_seam_layer = bm.edges.layers.int.get(ORIGINAL_SEAM_LAYER_NAME)
        if original_seam_layer is None:
            original_seam_layer = bm.edges.layers.int.new(ORIGINAL_SEAM_LAYER_NAME)
            for edge in bm.edges:
                edge[original_seam_layer] = 1 if edge.seam else 0
        else:
            for edge in bm.edges:
                edge.seam = bool(edge[original_seam_layer])

    # -1 significa que a face nao pertence a faixa segmentada.
    for face in bm.faces:
        face[face_layer] = -1
    for edge in bm.edges:
        edge[edge_layer] = 0

    cursor = 0
    for segment_id, size in enumerate(sizes):
        for face in ordered[cursor : cursor + size]:
            face[face_layer] = segment_id
        cursor += size

    selected_set = set(selected)
    boundary_edges = []
    for edge in bm.edges:
        linked = [face for face in edge.link_faces if face in selected_set]
        if len(linked) == 2 and linked[0][face_layer] != linked[1][face_layer]:
            edge[edge_layer] = 1
            boundary_edges.append(edge)
            if MARK_BOUNDARIES_AS_SEAMS:
                edge.seam = True

    expected_boundaries = TARGET_SEGMENTS if is_closed else TARGET_SEGMENTS - 1
    if len(boundary_edges) != expected_boundaries:
        fail(
            f"foram encontradas {len(boundary_edges)} divisorias; eram esperadas "
            f"{expected_boundaries}. A topologia pode ter arestas nao manifold."
        )

    # Deixa somente as divisorias selecionadas para inspecao visual.
    for face in bm.faces:
        face.select_set(False)
    for edge in bm.edges:
        edge.select_set(False)
    for vert in bm.verts:
        vert.select_set(False)
    for edge in boundary_edges:
        edge.select_set(True)

    bm.select_mode = {"EDGE"}
    bm.select_flush_mode()
    bmesh.update_edit_mesh(mesh, loop_triangles=False, destructive=False)
    bpy.context.tool_settings.mesh_select_mode = (False, True, False)

    distribution = Counter(sizes)
    obj["track_segment_count"] = TARGET_SEGMENTS
    obj["track_segment_source_faces"] = len(ordered)
    obj["track_segment_closed"] = is_closed
    obj["track_segment_start_face"] = ordered[0].index

    print("\n[Track Segments] Demarcacao concluida")
    print(f"  objeto: {obj.name}")
    print(f"  faces: {len(ordered)}")
    print(f"  segmentos: {TARGET_SEGMENTS}")
    print(f"  tamanhos: {dict(sorted(distribution.items()))}")
    print(f"  circuito fechado: {is_closed}")
    print(f"  face inicial: {ordered[0].index}")
    print(f"  arestas divisorias: {len(boundary_edges)}")


main()
