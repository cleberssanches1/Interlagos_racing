"""Cria um objeto por ``track_segment_id`` gravado pelo script de demarcacao.

Execute primeiro ``blender_mark_track_segments.py``. Depois, com o mesmo objeto
ativo, rode este arquivo pelo Text Editor do Blender.

Por seguranca, KEEP_SOURCE_OBJECT=True mantem a malha original intacta. As UVs,
os indices de materiais e os atributos de malha suportados pelo BMesh sao
copiados para cada segmento. Todos os objetos mantem a mesma matrix_world do
objeto de origem, portanto continuam alinhados entre si.
"""

from collections import Counter

import bmesh
import bpy


# -----------------------------------------------------------------------------
# Configuracao
# -----------------------------------------------------------------------------

FACE_LAYER_NAME = "track_segment_id"
OUTPUT_COLLECTION_NAME = "TRACK_SEGMENTS_190"
OBJECT_PREFIX = "SEG_"
ID_OFFSET = 0

# True e nao destrutivo. False remove da origem as faces transformadas em objetos.
KEEP_SOURCE_OBJECT = True


def fail(message):
    raise RuntimeError("[Create Track Segments] " + message)


def get_source_object():
    obj = bpy.context.active_object
    if obj is None or obj.type != "MESH":
        fail("selecione e deixe ativo o objeto de malha demarcado.")

    if obj.mode != "OBJECT":
        bpy.ops.object.mode_set(mode="OBJECT")
    return obj


def read_segment_counts(source):
    bm = bmesh.new()
    bm.from_mesh(source.data)
    bm.faces.ensure_lookup_table()

    layer = bm.faces.layers.int.get(FACE_LAYER_NAME)
    if layer is None:
        bm.free()
        fail(
            f"o atributo '{FACE_LAYER_NAME}' nao existe. "
            "Execute primeiro o script de demarcacao."
        )

    counts = Counter(face[layer] for face in bm.faces if face[layer] >= 0)
    if not counts:
        bm.free()
        fail(f"nenhuma face possui '{FACE_LAYER_NAME}' maior ou igual a zero.")

    segment_ids = sorted(counts)
    expected = list(range(segment_ids[-1] + 1))
    if segment_ids != expected:
        bm.free()
        missing = sorted(set(expected) - set(segment_ids))
        fail(f"IDs de segmento nao sao continuos; ausentes: {missing[:20]}.")

    return bm, layer, counts


def ensure_clean_destination(object_names):
    collection = bpy.data.collections.get(OUTPUT_COLLECTION_NAME)
    if collection is not None and len(collection.objects):
        fail(
            f"a colecao '{OUTPUT_COLLECTION_NAME}' ja contem objetos. "
            "Renomeie/remova a colecao ou altere OUTPUT_COLLECTION_NAME."
        )

    collisions = [name for name in object_names if bpy.data.objects.get(name) is not None]
    if collisions:
        preview = ", ".join(collisions[:12])
        suffix = "..." if len(collisions) > 12 else ""
        fail(
            f"ja existem objetos com os nomes de saida: {preview}{suffix}. "
            "Altere OBJECT_PREFIX ou remova os objetos antigos."
        )

    if collection is None:
        collection = bpy.data.collections.new(OUTPUT_COLLECTION_NAME)
        bpy.context.scene.collection.children.link(collection)
        return collection, True

    return collection, False


def copy_material_slots(source_mesh, destination_mesh):
    for material in source_mesh.materials:
        destination_mesh.materials.append(material)


def build_segment_object(source, base_bm, segment_id, object_name, collection):
    part = base_bm.copy()
    try:
        layer = part.faces.layers.int.get(FACE_LAYER_NAME)
        if layer is None:
            fail(f"o atributo '{FACE_LAYER_NAME}' se perdeu durante a copia.")

        unwanted = [face for face in part.faces if face[layer] != segment_id]
        bmesh.ops.delete(part, geom=unwanted, context="FACES")

        # Garante que nao sobrem vertices/arestas soltos da geometria descartada.
        loose_verts = [vert for vert in part.verts if not vert.link_faces]
        if loose_verts:
            bmesh.ops.delete(part, geom=loose_verts, context="VERTS")

        if not part.faces:
            fail(f"o segmento {segment_id} ficou sem faces.")

        mesh = bpy.data.meshes.new(object_name + "_MESH")
        part.to_mesh(mesh)
        mesh.update()
    finally:
        part.free()

    copy_material_slots(source.data, mesh)

    obj = bpy.data.objects.new(object_name, mesh)
    collection.objects.link(obj)
    obj.matrix_world = source.matrix_world.copy()
    obj["track_segment_id"] = segment_id
    obj["track_segment_face_count"] = len(mesh.polygons)
    return obj


def remove_tagged_faces_from_source(source):
    bm = bmesh.new()
    try:
        bm.from_mesh(source.data)
        layer = bm.faces.layers.int.get(FACE_LAYER_NAME)
        if layer is None:
            fail(f"o atributo '{FACE_LAYER_NAME}' nao existe mais na origem.")

        tagged = [face for face in bm.faces if face[layer] >= 0]
        bmesh.ops.delete(bm, geom=tagged, context="FACES")

        loose_verts = [vert for vert in bm.verts if not vert.link_faces]
        if loose_verts:
            bmesh.ops.delete(bm, geom=loose_verts, context="VERTS")

        bm.to_mesh(source.data)
        source.data.update()
    finally:
        bm.free()


def main():
    source = get_source_object()
    base_bm, _layer, counts = read_segment_counts(source)
    segment_ids = sorted(counts)
    object_names = [f"{OBJECT_PREFIX}{segment_id + ID_OFFSET:03d}" for segment_id in segment_ids]

    collection = None
    collection_was_created = False
    created = []

    try:
        collection, collection_was_created = ensure_clean_destination(object_names)

        for segment_id, object_name in zip(segment_ids, object_names):
            created.append(
                build_segment_object(source, base_bm, segment_id, object_name, collection)
            )

        if not KEEP_SOURCE_OBJECT:
            remove_tagged_faces_from_source(source)
    except Exception:
        for obj in created:
            mesh = obj.data
            bpy.data.objects.remove(obj, do_unlink=True)
            if mesh.users == 0:
                bpy.data.meshes.remove(mesh)
        if collection_was_created and collection is not None and not collection.objects:
            bpy.data.collections.remove(collection)
        raise
    finally:
        base_bm.free()

    bpy.ops.object.select_all(action="DESELECT")
    for obj in created:
        obj.select_set(True)
    bpy.context.view_layer.objects.active = created[0]

    distribution = Counter(counts.values())
    print("\n[Create Track Segments] Criacao concluida")
    print(f"  origem: {source.name}")
    print(f"  colecao: {collection.name}")
    print(f"  objetos: {len(created)}")
    print(f"  distribuicao de faces: {dict(sorted(distribution.items()))}")
    print(f"  origem preservada: {KEEP_SOURCE_OBJECT}")


main()
