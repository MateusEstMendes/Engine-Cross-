"""Gera a malha de teste do marco 1.2, sem dependências externas."""

import json
import math
from pathlib import Path
import struct

data = bytearray()
views = []
accessors = []


def accessor(fmt, kind, component, rows, **extra):
    data.extend(b"\0" * (-len(data) % 4))
    offset = len(data)
    for row in rows:
        data.extend(struct.pack("<" + fmt, *row))
    views.append(dict(buffer=0, byteOffset=offset, byteLength=len(data) - offset))
    accessors.append(dict(bufferView=len(views) - 1, componentType=component, type=kind,
                          count=len(rows), **extra))
    return len(accessors) - 1


columns, rows = 50, 49
positions, joints, weights, indices = [], [], [], []
for row in range(rows):
    for column in range(columns):
        x = 3 * column / (columns - 1)
        positions.append((x, 0.8, 0.8 * row / (rows - 1) - 0.4))
        hand_weight = max(0.0, min(1.0, x - 1.0))
        joints.append((0, 1, 0, 0))
        weights.append((hand_weight, 1.0 - hand_weight, 0, 0))
        if row and column:
            vertex = row * columns + column
            left, above = vertex - 1, vertex - columns
            indices.extend(( (above - 1,), (left,), (above,), (above,), (left,), (vertex,) ))

position = accessor("3f", "VEC3", 5126, positions, min=[0, .8, -.4], max=[3, .8, .4])
normal = accessor("3f", "VEC3", 5126, [(0, 1, 0)] * len(positions))
joint = accessor("4B", "VEC4", 5121, joints)
weight = accessor("4f", "VEC4", 5126, weights)
index = accessor("H", "SCALAR", 5123, indices)

identity = (1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1)
inverse = accessor("16f", "MAT4", 5126, [identity[:12] + (-1.5, -.8, 0, 1),
                                        identity[:12] + (0, -.8, 0, 1)])
times = accessor("f", "SCALAR", 5126, [(0,), (1,), (2,)], min=[0], max=[2])
zero = (0, 0, 0, 0)
rest = (0, 0, 0, 1)
bend = (0, 0, math.sin(.55), math.cos(.55))
rotation = accessor("4f", "VEC4", 5126, [zero, rest, zero, zero, bend, zero, zero, rest, zero])
translation = accessor("3f", "VEC3", 5126, [(0, .8, 0), (0, 1.3, 0), (0, .8, 0)])
scale = accessor("3f", "VEC3", 5126, [(1, 1, 1), (1, 1, 1), (1.5, 1, 1)])


def clip(name, target, path, output, interpolation):
    return dict(name=name, samplers=[dict(input=times, output=output, interpolation=interpolation)],
                channels=[dict(sampler=0, target=dict(node=target, path=path))])


glb = dict(
    asset=dict(version="2.0"), scene=1, scenes=[dict(nodes=[]), dict(nodes=[0, 1])],
    nodes=[dict(name="Faixa", mesh=0, skin=0, translation=[9, 0, 0]),
           dict(name="Raiz", children=[2], translation=[0, .8, 0]),
           dict(name="Intermediário", children=[3], translation=[.25, 0, 0]),
           dict(name="Ponta", translation=[1.25, 0, 0])],
    skins=[dict(joints=[3, 1], inverseBindMatrices=inverse, skeleton=1)],
    materials=[dict(pbrMetallicRoughness=dict(baseColorFactor=[.22, .75, .66, 1]))],
    meshes=[dict(primitives=[dict(indices=index, material=0,
                                 attributes=dict(POSITION=position, NORMAL=normal, JOINTS_0=joint, WEIGHTS_0=weight))])],
    animations=[clip("Flexão", 3, "rotation", rotation, "CUBICSPLINE"),
                clip("Salto", 1, "translation", translation, "STEP"),
                clip("Escala", 2, "scale", scale, "LINEAR")],
    buffers=[dict(byteLength=len(data))], bufferViews=views, accessors=accessors)
payload = json.dumps(glb, separators=(",", ":")).encode()
payload += b" " * (-len(payload) % 4)
data.extend(b"\0" * (-len(data) % 4))
header = struct.pack("<4sII", b"glTF", 2, 28 + len(payload) + len(data))
folder = Path(__file__).parent / "fixtures"
folder.mkdir(exist_ok=True)
(folder / "ribbon.glb").write_bytes(header + struct.pack("<I4s", len(payload), b"JSON") + payload
                                   + struct.pack("<I4s", len(data), b"BIN\0") + data)
(folder / "invalid.glb").write_bytes(struct.pack("<4sII", b"glTF", 2, 28))
