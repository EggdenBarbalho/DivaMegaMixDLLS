"""First FT Glitter conversion. Source fields retained in conversion manifest.
Binary layouts: ReDIVA Glitter/file_writer.cpp (FT, little endian).
This is a prototype: P4D random-color/size functions are approximated by curves.
"""

import json
import math
import struct as S
from pathlib import Path

from PIL import Image

ROOT = Path(__file__).resolve().parents[1]
SRC = ROOT / "res"
OUT = ROOT / "build/particles"
OUT.mkdir(parents=True, exist_ok=True)
RAW = OUT / "intermediate"
RAW.mkdir(exist_ok=True)


def pad(b):
    return bytes(b) + bytes((-len(b)) % 16)


def fnv(s):
    h = 0xCBF29CE484222325
    for c in s.encode():
        h = ((h ^ c) * 0x100000001B3) & 0xFFFFFFFFFFFFFFFF
    return h ^ (h >> 32)


def f2(sig, data=b"", children=(), version=0, depth=0, root=True):
    data = pad(data)
    kids = b"".join(f2(s, d, c, v, depth + 1, False) for s, d, c, v in children)
    if children:
        kids += header("EOFC", 0, 0, depth + 1, 0)
    return (
        header(sig, len(data) + len(kids), len(data), depth, version)
        + data
        + kids
        + (header("EOFC", 0, 0, 0, 0) if root else b"")
    )


def header(sig, size, section, depth, version):
    return S.pack(
        "<4sIII B3xIII", sig.encode(), size, 32, 0x10000000, depth, section, version, 0
    )


def put(b, o, fmt, *v):
    S.pack_into("<" + fmt, b, o, *v)


def curve(typ, keys):
    d = bytearray(32)
    put(d, 0, "IIIfHHH", typ, 0, 0, 0, len(keys), keys[0][0], keys[-1][0])
    k = b"".join(S.pack("<hhf", 1, int(f), float(v)) for f, v in keys)
    return ("CURV", d, [("KEYS", k, [], 1)], 1)


def anim(curves):
    return ("ANIM", b"", curves, 0)


textures = sorted((SRC / "textures").glob("*.dds"))
texnames = [p.stem for p in textures]
hashes = [fnv(n) for n in texnames]
# RGBA conversion preserves decoded pixels, including original alpha and black.
parts = []
offset = 12 + 4 * len(textures)
for p in textures:
    im = Image.open(p).convert("RGBA")
    w, h = im.size
    pixels = im.tobytes()
    t = (
        S.pack("<IIII", 0x04505854, 1, 0x01010101, 16)
        + S.pack("<IIIIII", 0x02505854, w, h, 2, 0, len(pixels))
        + pixels
    )
    parts.append((offset, t))
    offset += len(t)
txp = (
    S.pack("<III", 0x03505854, len(parts), 0x01010100 | len(parts))
    + b"".join(S.pack("<I", o) for o, t in parts)
    + b"".join(t for o, t in parts)
)
(RAW / "heaven_miku_dlc.drs").write_bytes(
    f2("DVRS", children=[("TXPC", txp, [], 0)], version=1)
)
effects = []
manifest = []
for idx, p in enumerate(sorted((SRC / "effects").glob("0*.json"))):
    src = json.loads(p.read_text())
    bone = src["attachment"]["attachedSourceBoneName"]
    name = "HEAVEN_DLC_" + bone.upper()
    eh = fnv(name)
    d = bytearray(80)
    put(d, 0, "Qiii", eh, 0, 10770, 0)
    put(d, 20, "I", 0xFFFFFFFF)
    put(d, 56, "fi", 1, 2)
    put(d, 64, "iii", 0, 0, idx)
    emitters = []
    emrows = []
    for leaf in src["effect"]["_scenegraph"]["epl_leaves"]:
        lb = leaf["binary"]
        if lb["type"] != 1:
            continue
        e = lb["payload"]["particle_emitter"]
        tex = Path(lb["payload"]["embedded_file"]["name"]["string"]).stem
        life = max(2, min(21, round(e["unknown_0x04"] * 60)))
        interval = max(1.0, e["unknown_0x10"][0] * 60)
        size = e["unknown_0x70"] * 0.45
        ed = bytearray(112)
        put(ed, 0, "iiiii", 216, 10554, 0, -1, 0)
        put(ed, 20, "hhffhh", 0, 10, interval, 1, 0, 0)
        put(ed, 60, "3f", 1, 1, 1)
        put(ed, 96, "3f", 0.006, 0.006, 0.006)
        q = bytearray(256)
        put(q, 0, "iii", life, 0, 0)
        put(q, 24, "3f", 0, 0, math.pi)
        put(q, 60, "3f", size, size, size)
        put(q, 72, "3f", size * 0.2, size * 0.2, 0)
        put(q, 88, "ii", 4, 0x200)
        put(q, 96, "ff", 0, 0)
        put(q, 112, "3f", 0, 1, 0)
        put(q, 124, "3f", 0, 0, 0)
        put(q, 192, "f", 1)
        put(q, 196, "Ii", 0x40000000, 128)
        put(q, 204, "ff", 0, 1)
        put(q, 212, "Q", fnv(tex))
        put(q, 220, "4B", 255, 255, 255, 255)
        put(q, 224, "iiiii", 2, 0, 1, 1, 0)
        put(q, 244, "hhii", 0, 1, 0, 0)
        # Source's four randomized colors are retained as a deterministic color ramp.
        colors = e["unknown_0x38"]["payload"]
        curves = []
        for ch, shift in [(10, 24), (11, 16), (12, 8)]:
            curves.append(
                curve(
                    ch,
                    [
                        (round(j * (life - 1) / 3), (int(col) >> shift & 255) / 255)
                        for j, col in enumerate(colors)
                    ],
                )
            )
        curves.append(
            curve(
                13,
                [
                    (0, 0),
                    (max(1, round(life * 0.1)), 1),
                    (max(2, round(life * 0.65)), 1),
                    (life - 1, 0),
                ],
            )
        )
        emitters.append(("EMIT", ed, [("PTCL", q, [anim(curves)], 3)], 2))
        emrows.append(
            {
                "sourceName": lb["name"]["string"],
                "texture": tex,
                "lifeFrames": life,
                "intervalFrames": interval,
                "sizeMetersPrototype": size,
                "sourceEmitter": e,
            }
        )
    effects.append(("EFCT", d, emitters, 7))
    manifest.append(
        {
            "name": name,
            "hash": hex(eh),
            "sourceBone": bone,
            "nativeAnchorSlot": idx,
            "emitters": emrows,
        }
    )
effects.append(("DVRS", S.pack("<II4Q", 4, 0, *hashes), [], 0))
(RAW / "heaven_miku_dlc.dve").write_bytes(f2("DVEF", children=effects, version=9))
names = (
    S.pack("<I", 6)
    + b"".join(x["name"].encode().ljust(128, b"\0") for x in manifest)
    + bytes(12)
)
(RAW / "heaven_miku_dlc.lst").write_bytes(f2("LIST", children=[("GEFF", names, [], 0)]))
# Uncompressed FArc; offsets and lengths big endian, payload little endian.
files = [RAW / f"heaven_miku_dlc.{ext}" for ext in ("drs", "dve", "lst")]
hs = 4 + sum(len(p.name.encode()) + 1 + 8 for p in files)
pos = (8 + hs + 15) // 16 * 16
entries = []
payload = bytearray(pos)
for p in files:
    b = p.read_bytes()
    entries.append(p.name.encode() + b"\0" + S.pack(">II", pos, len(b)))
    payload.extend(pad(b))
    pos += len(pad(b))
head = b"FArc" + S.pack(">II", hs, 16) + b"".join(entries)
payload[: len(head)] = head
(OUT / "heaven_miku_dlc.farc").write_bytes(payload)
(OUT / "conversion.json").write_text(
    json.dumps(
        {
            "status": "prototype, runtime validation required",
            "format": "FT Glitter v7 / effect7 emitter2 particle3",
            "textureHashes": dict(zip(texnames, map(hex, hashes))),
            "activationSeconds": [3.6, 179.5],
            "effects": manifest,
            "limitations": [
                "P4D random color converted to deterministic life ramp",
                "Particle size needs visual calibration",
                "Native osage bridge required; stock character anchors do not include hair",
            ],
            "sourceLayouts": [
                "ReDIVA/src/CRE/Glitter/file_writer.cpp",
                "GFD-Studio/GFDLibrary/Effects/EplLeafParticle.cs",
            ],
        },
        indent=2,
    )
)
if len(manifest) != 6:
    raise ValueError("Expected six hair anchor effects")
(OUT / "particle_hashes.h").write_text(
    "static const unsigned long long particle_hashes[6] = {"
    + ",".join(x["hash"] + "ULL" for x in manifest)
    + "};\n"
)
print(
    "NATIVE_PARTICLES_BUILT",
    len(manifest),
    "effects",
    sum(len(m["emitters"]) for m in manifest),
    "emitters",
    len(payload),
    "bytes",
)
