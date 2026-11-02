import { readFileSync, writeFileSync, mkdirSync } from 'node:fs';
import { fileURLToPath } from 'node:url';
import { dirname, join, resolve } from 'node:path';

const here = dirname(fileURLToPath(import.meta.url));
const source = resolve(here, '..', 'cd', 'data', 'CSEL.NYA');
const destination = join(here, 'assets', 'csel-mesh.js');
const bytes = readFileSync(source);

if (bytes.length < 12) throw new Error('CSEL.NYA incompleto');
const type = bytes.readUInt32BE(0);
const meshCount = bytes.readUInt32BE(4);
if (type !== 1 || meshCount < 1 || meshCount > 32) {
  throw new Error(`Cabecalho NYA inesperado: tipo ${type}, meshes ${meshCount}`);
}

let offset = 12;
const meshes = [];
const bounds = { min: [Infinity, Infinity, Infinity], max: [-Infinity, -Infinity, -Infinity] };
const fixed = (at) => bytes.readInt32BE(at) / 65536;

for (let meshIndex = 0; meshIndex < meshCount; meshIndex += 1) {
  if (offset + 8 > bytes.length) throw new Error('Cabecalho de mesh truncado');
  const vertexCount = bytes.readUInt32BE(offset);
  const faceCount = bytes.readUInt32BE(offset + 4);
  offset += 8;
  if (vertexCount > 10000 || faceCount > 20000) throw new Error('Mesh excede limite do exportador');

  const vertices = [];
  for (let vertex = 0; vertex < vertexCount; vertex += 1) {
    if (offset + 12 > bytes.length) throw new Error('Vertices truncados');
    const point = [fixed(offset), fixed(offset + 4), fixed(offset + 8)]
      .map((value) => Math.round(value * 1000) / 1000);
    for (let axis = 0; axis < 3; axis += 1) {
      bounds.min[axis] = Math.min(bounds.min[axis], point[axis]);
      bounds.max[axis] = Math.max(bounds.max[axis], point[axis]);
    }
    vertices.push(point);
    offset += 12;
  }

  const faces = [];
  for (let face = 0; face < faceCount; face += 1) {
    if (offset + 20 > bytes.length) throw new Error('Faces truncadas');
    faces.push([
      bytes.readUInt16BE(offset + 12),
      bytes.readUInt16BE(offset + 14),
      bytes.readUInt16BE(offset + 16),
      bytes.readUInt16BE(offset + 18),
    ]);
    offset += 20;
  }

  // CSEL.NYA uses smooth NYA meshes: 8-byte face flags, then 12-byte normals.
  const tailBytes = faceCount * 8 + vertexCount * 12;
  if (offset + tailBytes > bytes.length) throw new Error('Atributos ou normais truncados');
  offset += tailBytes;
  meshes.push({ vertices, faces });
}

const payload = {
  source: '../cd/data/CSEL.NYA',
  vertexCount: meshes.reduce((sum, mesh) => sum + mesh.vertices.length, 0),
  faceCount: meshes.reduce((sum, mesh) => sum + mesh.faces.length, 0),
  bounds,
  meshes,
};
mkdirSync(dirname(destination), { recursive: true });
writeFileSync(destination,
  `// Gerado por export-csel-preview.mjs a partir de cd/data/CSEL.NYA.\n` +
  `window.INTERLAGOS_CSEL = ${JSON.stringify(payload)};\n`);
console.log(`CSEL exportado: ${payload.vertexCount} vertices, ${payload.faceCount} faces`);
