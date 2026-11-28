"""Blur .model (CPModel) de TAILLE LIBRE, à partir d'un gabarit du jeu (Projet J).

Map Builder (cpmodel.make_mesh) réécrit un modèle sans changer ses tailles. Ici on agrandit : flux de sommets,
flux de faces et texture couleur sont remplacés, puis on corrige les longueurs des sections qui les contiennent.

Gabarit : models/objects/usa_la_downtown/misc/sign_wetfloor.model (root.pak), 11 695 o : 1 flux de sommets
(pos f32x3, normale u8x4 canal 3, uv f16x2 = 20 o), 1 flux de faces u16, 2 maillages (bandes), textures
« sign_wetfloor_diff » (couleur) et « sign_wetfloor_ipr0 » (matériau, VERT = lumière propre).
Faits (2026-10-27, lus dans le gabarit) :
- section = titre 8 o + u32 longueur (en-tête compris) + u32 drapeaux ; "  CP" + section Model (longueur @0xC) ;
- flux de sommets : … u32 nb sommets, "RA\\0\\0", u32 octets, u32 16, zéros jusqu'à pos % 16 == 12, données ;
- flux de faces : 02 "RA\\1\\0" u32 nb index, 0, "RA\\0\\0", u32 octets, u32 16, zéros, données ;
- texture : … u32 longueur (= 0x1C + données), u32 largeur, u32 hauteur, u32 ?, u32 mips, "DXT1", 8 o, données ;
- maillage : "RA\\1\\0" matériau, définition, type de faces (0 liste, 1 bande), … puis
  "RA\\0\\0" début faces, nb index, début sommets, nb sommets.
Relecture de contrôle : lecteur BlurImportExport (TimberStalker) via cpmodel.parse de Map Builder (MIT).
"""
import math
import os
import struct
import sys

import config

MB = os.environ.get("BMB_DIR", config.MAP_BUILDER_DIR)
os.environ.setdefault("BMB_GAME", os.path.dirname(MB))
os.environ.setdefault("BMB_INSTALLED", "1")
sys.path[:0] = [os.path.join(MB, "model"), MB]
import cpmodel  # noqa: E402

DIFF, MAT = "sign_wetfloor_diff", "sign_wetfloor_ipr0"
SECTIONS = (b"Header", b"MdlDat", b"StrTab", b"Models", b"Element", b"Constr", b"Render", b"Scene", b"Coll",
            b"MtaDbg")


def _find1(d, pat, start=0):
    i = d.find(pat, start)
    assert i >= 0 and d.find(pat, i + 1) < 0, "motif absent ou pas unique : %r" % pat
    return i


def _sections(d):
    """[(offset du champ longueur, début, longueur)] de toutes les sections"""
    out = [(0xC, 4, struct.unpack_from("<I", d, 0xC)[0])]
    for name in SECTIONS:
        key = name.ljust(8, b"\0")
        i = d.find(key)
        while i >= 0:
            if d[i + 14:i + 16] in (b"A\0", b"C\0"):
                out.append((i + 8, i, struct.unpack_from("<I", d, i + 8)[0]))
            i = d.find(key, i + 1)
    return out


def _dxt1_alpha(px, w, h):
    """RGBA w x h (multiples de 4) -> DXT1 ; bloc avec un pixel transparent (alpha < 128) : mode 3 couleurs
    (c0 <= c1), index 3 = transparent ; sinon 4 couleurs. Extrémités = boîte des couleurs opaques du bloc."""
    import numpy as np
    a = np.frombuffer(px, np.uint8).reshape(h // 4, 4, w // 4, 4, 4).transpose(0, 2, 1, 3, 4).reshape(-1, 16, 4)
    rgb, op = a[:, :, :3].astype(np.int32), a[:, :, 3] >= 128
    big = np.where(op[:, :, None], rgb, -1).max(1)
    small = np.where(op[:, :, None], rgb, 999).min(1)
    big, small = np.maximum(big, 0), np.minimum(small, 255)
    c565 = lambda c: (c[:, 0] >> 3 << 11) | (c[:, 1] >> 2 << 5) | (c[:, 2] >> 3)
    hi, lo = c565(big), c565(small)
    alpha = ~op.all(1)
    c0, c1 = np.where(alpha, np.minimum(hi, lo), np.maximum(hi, lo)), np.where(alpha, np.maximum(hi, lo), np.minimum(hi, lo))
    four = ~alpha & (c0 == c1)                                   # couleur unie : c0 > c1 impossible, index 0 partout
    exp = lambda c: np.stack([(c >> 11 & 31) * 255 // 31, (c >> 5 & 63) * 255 // 63, (c & 31) * 255 // 31], 1)
    e0, e1 = exp(c0), exp(c1)
    pal = np.where(alpha[:, None, None], np.stack([e0, e1, (e0 + e1) // 2, e0], 1),
                   np.stack([e0, e1, (2 * e0 + e1) // 3, (e0 + 2 * e1) // 3], 1))
    idx = ((rgb[:, :, None, :] - pal[:, None, :, :]) ** 2).sum(3)
    idx[:, :, 3] = np.where(alpha[:, None], 1 << 30, idx[:, :, 3])
    k = idx.argmin(2)
    k = np.where(alpha[:, None] & ~op, 3, k)
    k = np.where(four[:, None], 0, k)
    bits = (k.astype(np.uint32) << (2 * np.arange(16, dtype=np.uint32))).sum(1).astype(np.uint32)
    out = np.zeros(len(a), dtype=[("c0", "<u2"), ("c1", "<u2"), ("i", "<u4")])
    out["c0"], out["c1"], out["i"] = c0, c1, bits
    return out.tobytes()


def _mips_alpha(px, w, h, mips):
    """comme cpmodel.encode_mips, mais RGBA (transparence 1 bit gardée à chaque niveau)"""
    import numpy as np
    img = np.frombuffer(px, np.uint8).reshape(h, w, 4).astype(np.float32)
    out = bytearray()
    for i in range(mips):
        if i:
            hh, ww = max(1, img.shape[0] // 2), max(1, img.shape[1] // 2)
            img = img[:hh * 2, :ww * 2].reshape(hh, 2, ww, 2, 4).mean((1, 3)) if img.shape[0] > 1 and img.shape[1] > 1                 else img[::2 if img.shape[0] > 1 else 1, ::2 if img.shape[1] > 1 else 1]
        bh, bw = max(4, -(-img.shape[0] // 4) * 4), max(4, -(-img.shape[1] // 4) * 4)
        pad = np.pad(img, ((0, bh - img.shape[0]), (0, bw - img.shape[1]), (0, 0)), mode="edge")
        out += _dxt1_alpha(np.round(pad).astype(np.uint8).tobytes(), bw, bh)
    return bytes(out)


PAD_MIN = 5


def stream_pad(rel):
    """zeros between a stream header ending `rel` bytes after the Scene section start and its data:
    PAD_MIN..PAD_MIN + 15, data aligned on 16 (empirical rule, see _assemble)"""
    return PAD_MIN + (-(rel + PAD_MIN)) % 16


def scene_start(d):
    s = [s for _, s, _ in _sections(d) if d[s:s + 8] == b"Scene\0\0\0"]
    assert len(s) == 1, s
    return s[0]


def _assemble(d, rep):
    """d with the replacements rep [(start, end, bytes) or (start, end, header, stream data)], section lengths
    corrected. Stream data: PAD_MIN..PAD_MIN + 15 zeros after the header, data aligned on 16 from the start of the
    Scene section (rule seen on all 2 590 vertex and all face streams of the original models, 2026-11-11 ; with 0
    the game read 16 bytes too far and crashed: Blur_vcolor, Blur.exe+0x2E380E)"""
    scene = scene_start(d)
    assert all(r[0] > scene for r in rep), "remplacement avant la section Scene"   # so it does not move
    # shift[k] = (début dans le gabarit, décalage des octets du gabarit qui suivent)
    out, at, shifts = bytearray(), 0, []
    for r in sorted(rep):
        assert r[0] >= at, "remplacements qui se chevauchent"
        out += d[at:r[0]]
        out += r[2]
        if len(r) == 4:
            out += b"\0" * stream_pad(len(out) - scene)
            out += r[3]
        at = r[1]
        shifts.append((r[0], len(out) - at))
    out += d[at:]

    def shift(pos):
        s = 0
        for a, g in shifts:
            if a < pos:
                s = g
        return s
    for lf, s, L in _sections(d):
        grow = shift(s + L) - shift(s)
        if grow:
            struct.pack_into("<I", out, lf + shift(lf), L + grow)
    return out


def build(template, verts, indices, rgb, w, h, glow=160, salt=None, pad_verts=None, pad_indices=None,
          colours=None, material=None, dxt5=False):
    """verts = [(x, y, z, nx, ny, nz, u, v)], indices = triangles (u16), rgb = octets RGB (ou RGBA : transparence
    1 bit du DXT1) w x h -> .model
    salt : nouveaux identifiants de texture (le jeu garde une texture par identifiant ; Map Builder fait pareil) ;
    pad_verts / pad_indices : taille fixe (sommets répétés, triangles vides) - tous les modèles Map Builder issus
    d'un même gabarit ont la même taille ; les nôtres de tailles différentes plantent au chargement (0x6DB2EB)
    colours : un (r, g, b, a) 0..255 par sommet, gabarit passé par add_colour() (stride 24) obligatoire"""
    if colours is not None:
        assert len(colours) == len(verts)
        verts = [tuple(v) + (tuple(c),) for v, c in zip(verts, colours)]
    if pad_verts:
        assert len(verts) <= pad_verts, (len(verts), pad_verts)
        verts = list(verts) + [verts[0]] * (pad_verts - len(verts))
    if pad_indices:
        assert len(indices) <= pad_indices, (len(indices), pad_indices)
        indices = list(indices) + [indices[0]] * (pad_indices - len(indices))
    assert len(verts) <= 0xFFFF
    d = template
    P = cpmodel.parse(d)
    stride = 24 if colours is not None else 20
    assert P["stride"] == stride and P["vcount"] == 68 and P["fcount"] == 104, "pas le gabarit attendu"
    rep = []                                        # (début, fin, octets) ou (début, fin, en-tête, données alignées)

    # texture couleur (taille libre)
    toff = P["textures"][DIFF][0]
    j = toff - 12                                   # "DXT1"
    assert d[j:j + 4] == b"DXT1"
    old_len = struct.unpack_from("<I", d, j - 20)[0]
    mips = int(math.log2(max(w, h))) + 1         # jusqu'au grand côté (gabarit 32x128 : 8 niveaux)
    if len(rgb) == w * h * 4 and min(rgb[3::4]) < 128:         # transparence : notre encodeur 1 bit
        tex = _mips_alpha(rgb, w, h, mips)              # (le shader du gabarit rend le transparent en noir, vu en jeu)
    else:                                                      # opaque : encodeur de Map Builder, comme avant
        tex = cpmodel.encode_mips(bytes(rgb[i] for i in range(len(rgb)) if i % 4 != 3) if len(rgb) == w * h * 4
                                  else rgb, w, h, mips)
    rep.append((j - 20, j - 8, struct.pack("<3I", 0x1C + len(tex), w, h)))
    rep.append((j - 4, j, struct.pack("<I", mips)))
    rep.append((toff, j - 16 + old_len, tex))
    # texture matériau : même taille, couleur unie (VERT = lumière : le niveau Map Builder n'éclaire pas les objets)
    moff, mw, mh, mm = P["textures"][MAT]
    if material is None:
        mat = cpmodel.encode_mips(cpmodel.solid(mw, mh, (0, glow, 0)), mw, mh, mm)
        rep.append((moff, moff + len(mat), mat))
    else:                          # own material map (R specular / reflection, G emissive, B Fresnel), w x h RGB
        jm = moff - 12
        assert d[jm:jm + 4] == b"DXT1"
        mpx, mw2, mh2 = material                  # (RGB bytes, width, height): any size, uv are normalised
        mm2 = int(math.log2(max(mw2, mh2))) + 1
        mat = cpmodel.encode_mips(mpx, mw2, mh2, mm2)
        rep.append((jm - 20, jm - 8, struct.pack("<3I", 0x1C + len(mat), mw2, mh2)))
        rep.append((jm - 4, jm, struct.pack("<I", mm2)))
        rep.append((moff, jm - 16 + struct.unpack_from("<I", d, jm - 20)[0], mat))

    # sommets
    vc = _find1(d, struct.pack("<I", 68) + b"RA\0\0" + struct.pack("<2I", 68 * stride, 16))
    vdata = b"".join(struct.pack("<3f4B2e", x, y, z, *(max(0, min(254, round(127 + 127 * c))) for c in (nx, ny, nz)),
                                 0, u, v) + bytes(rgba[0] if rgba else ()) for x, y, z, nx, ny, nz, u, v, *rgba in verts)
    assert len(vdata) == len(verts) * stride
    vs = P["vstart"]
    rep.append((vc, vs + 68 * stride,struct.pack("<I", len(verts)) + b"RA\0\0" + struct.pack("<2I", len(vdata), 16),
                vdata))
    # faces
    fc = _find1(d, b"\x02RA\x01\x00" + struct.pack("<I", 104), vs) + 5
    assert d[fc + 8:fc + 12] == b"RA\0\0" and struct.unpack_from("<I", d, fc + 12)[0] == 208
    fs = P["fstart"]
    fdata = struct.pack("<%dH" % len(indices), *indices)
    rep.append((fc, fs + 208, struct.pack("<I", len(indices)) + d[fc + 4:fc + 12] + struct.pack("<2I", len(fdata), 16),
                fdata))
    # maillages : les 2 niveaux de détail = tout, en liste de triangles
    for old in (struct.pack("<4I", 76, 28, 4, 64), struct.pack("<4I", 0, 76, 0, 52)):
        i = _find1(d, b"RA\0\0" + old, fs) + 4
        rep.append((i, i + 16, struct.pack("<4I", 0, len(indices), 0, len(verts))))
    i = fs
    for _ in range(2):
        i = d.find(b"RA\x01\x00" + struct.pack("<3I", 0, 0, 1), i + 1)
        assert i > fs
        rep.append((i + 12, i + 16, struct.pack("<I", 0)))

    out = _assemble(d, rep)
    xs, ys, zs = zip(*((v[0], v[1], v[2]) for v in verts))
    cpmodel.write_bbox(out, cpmodel.parse(bytes(out)), (min(xs), min(ys), min(zs), max(xs), max(ys), max(zs)))
    out = cpmodel.new_texture_ids(bytes(out), salt) if salt else bytes(out)
    if dxt5:                       # last: cpmodel.parse only finds "DXT1" textures (ids, boxes done above)
        out = alpha_test(to_dxt5(out, rgb, w, h, mips))
    return out


# serialised RenderingData::BlendState of a primitive (archive.inl): SrcBlend ONE, DestBlend INVSRCALPHA, BlendOp ADD
# (u32 each), then u8 AlphaBlendEnable, AlphaTestEnable, AlphaRef, AlphaToMaskEnable, then u32 CullMode, u32 ZBias
_BLEND = b"RA\0\0" + struct.pack("<3I", 1, 5, 0)
_OPAQUE, _PUNCH = bytes((0, 0, 0, 0)), bytes((0, 1, 0, 1))   # punch = fence01's tarpaulin primitives (G7, cut in game)


def alpha_test(d):
    """every primitive's blend state -> alpha test + alpha to mask, as fence01's cut-out tarpaulin. 2026-11-28:
    without it the game draws the primitive in the solid pass (no alpha test, renderlistbuild GetRenderPass) and
    the cut texels came out BLACK (palms, perforated hoardings, game captures)"""
    d, n, i = bytearray(d), 0, d.find(_BLEND)
    while i >= 0:
        j = i + len(_BLEND)
        assert d[j:j + 4] in (_OPAQUE, _PUNCH) and struct.unpack_from("<I", d, j + 4)[0] == 1, d[j:j + 12].hex()
        d[j:j + 4] = _PUNCH
        n, i = n + 1, d.find(_BLEND, j)
    assert n, "no blend state found"
    return bytes(d)


def _dxt5_alpha_blocks(a, w, h):
    """cut-out alpha (>= 128 shown) of a w x h mip -> DXT5 alpha blocks: a0 = 255, a1 = 0, index 0 / 1"""
    import numpy as np
    bw, bh = max(4, -(-w // 4) * 4), max(4, -(-h // 4) * 4)
    a = np.pad(a, ((0, bh - h), (0, bw - w)), mode="edge")
    b = (a < 128).reshape(bh // 4, 4, bw // 4, 4).transpose(0, 2, 1, 3).reshape(-1, 16).astype(np.uint64)
    bits = (b << (3 * np.arange(16, dtype=np.uint64))).sum(1)
    out = np.zeros((len(b), 8), np.uint8)
    out[:, 0], out[:, 1] = 255, 0
    for k in range(6):
        out[:, 2 + k] = (bits >> np.uint64(8 * k)) & np.uint64(0xFF)
    return out


def to_dxt5(d, rgba, w, h, mips):
    """the colour texture (DXT1) of a built model -> DXT5 with the cut-out alpha of rgba; RGB under the holes
    filled with the nearest shown texel first (no dark fringe from the black transparent texels of Unity)"""
    import numpy as np
    from scipy import ndimage
    px = np.frombuffer(bytes(rgba), np.uint8).reshape(h, w, 4)
    hole = px[:, :, 3] < 128
    rgb = px[:, :, :3]
    if hole.any() and (~hole).any():
        iy, ix = ndimage.distance_transform_edt(hole, return_distances=False, return_indices=True)
        rgb = rgb[iy, ix]
    colour = cpmodel.encode_mips(np.ascontiguousarray(rgb).tobytes(), w, h, mips)
    alpha, a, cw, ch = [], px[:, :, 3].astype(np.float32), w, h
    for i in range(mips):
        if i:
            nw, nh = max(cw // 2, 1), max(ch // 2, 1)
            a = a[:nh * 2, :nw * 2].reshape(nh, 2, nw, 2).mean((1, 3)) if cw > 1 and ch > 1 else a[::2 if ch > 1 else 1, ::2 if cw > 1 else 1]
            cw, ch = nw, nh
        alpha.append(_dxt5_alpha_blocks(a, cw, ch))
    alpha = np.concatenate(alpha)
    colour = np.frombuffer(colour, np.uint8).reshape(-1, 8)
    assert len(alpha) == len(colour), (len(alpha), len(colour))
    data = np.concatenate([alpha, colour], 1).tobytes()
    P = cpmodel.parse(d)
    toff = P["textures"][DIFF][0]
    j = toff - 12
    old_len = struct.unpack_from("<I", d, j - 20)[0]
    out = bytes(_assemble(d, [(j - 20, j - 16, struct.pack("<I", 0x1C + len(data))), (j, j + 4, b"DXT5"),
                              (toff, j - 16 + old_len, data)]))
    return realign(out)


STREAM_HEADER_END = struct.pack("<I", 16)


def realign(d):
    """stream data back on 16 from the Scene section after a size change in front of them (DXT5 doubles the
    texture: 699 064 o for 1 024 x 1 024 x 11 mips in DXT1, not a multiple of 16 -> every later stream 8 bytes off
    and the game read vertex colours as a count: crash Blur.exe+0x2D9EC5, 2026-11-16). The zero padding after each
    stream header (ending with u32 16) is rewritten by _assemble's rule."""
    import blurmesh
    m = blurmesh.read(d)
    rep = []
    for s in m["vertex_streams"] + m["face_streams"]:
        p = s["start"]
        while d[p - 1] == 0:
            p -= 1
        assert d[p - 1:p + 3] == STREAM_HEADER_END, "stream header not found"
        rep.append((p + 3, s["start"], b"", b""))      # header end .. data start: padding recomputed
    out = bytes(_assemble(d, rep))
    sc = scene_start(out)
    m2 = blurmesh.read(out)
    assert all((s["start"] - sc) % 16 == 0 for s in m2["vertex_streams"] + m2["face_streams"])
    return out


FX, FX_V = b"default_NB_NL_NV.fx", b"default_NB_NL.fx"
COLOUR_DEF = b"RA\0\0" + struct.pack("<HHIII", 0, 20, 0xB, 0, 9) + b"\0"     # définition : préfixe, offset, type, 0, canal, sous-canal
COLOUR_ELEM = b"RA\0\0" + struct.pack("<4I", 0xB, 0, 9, 0)                   # flux : type, ?, canal, sous-canal


def add_colour(template, fill=(255, 255, 255, 255)):
    """gabarit sign_wetfloor (pos, normale, uv = 20 o, shader default_NB_NL_NV) -> même modèle avec une couleur de
    sommet R,G,B,A (0xB canal 9, offset 20, stride 24) et le shader default_NB_NL (même famille, avec V = couleur),
    comme directionsigna.model. Seuls changent : les 2 noms de shader, la définition de vertex, l'en-tête et les
    données du flux de sommets ; les longueurs de section sont recalculées."""
    import blurmesh
    d = template
    m = blurmesh.read(d)
    assert len(m["vertex_streams"]) == 1, "un seul flux de sommets attendu"
    s = m["vertex_streams"][0]
    assert [(e["type"], e["channel"]) for e in s["elements"]] == [(6, 0), (0xB, 3), (8, 5)] and s["stride"] == 20
    rep = []
    i = -1
    for _ in range(2):                                  # nom du shader (chaîne précédée de sa longueur u32)
        i = d.find(FX, i + 1)
        assert i > 0 and struct.unpack_from("<I", d, i - 4)[0] == len(FX)
        rep.append((i - 4, i + len(FX), struct.pack("<I", len(FX_V)) + FX_V))
    assert d.find(FX, i + 1) < 0
    # définition de vertex : 3 éléments de 21 o juste avant "RA 01000000 RA RA <nom du shader>"
    first = d.find(FX) - 4 - 16
    assert d[first:first + 16] == b"RA\0\0" + struct.pack("<I", 1) + b"RA\0\0RA\0\0"
    n_at = first - 3 * 21 - 4
    assert struct.unpack_from("<I", d, n_at)[0] == 3 and d[n_at - 4:n_at] == b"RA\0\0"
    assert d[first - 21:first - 21 + 4] == b"RA\0\0" and struct.unpack_from("<HHI", d, first - 17) == (0, 16, 8)
    rep.append((n_at, n_at + 4, struct.pack("<I", 4)))
    rep.append((first, first, COLOUR_DEF))
    # en-tête du flux : stride, nb d'éléments, + élément couleur, + offset 20, longueur, données
    h = s["header"]
    rep.append((h + 9, h + 13, struct.pack("<I", 24)))
    rep.append((h + 17, h + 21, struct.pack("<I", 4)))
    p = h + 21 + 3 * 20
    rep.append((p, p, COLOUR_ELEM))
    assert d[p:p + 4] == b"RA\0\0" and struct.unpack_from("<4I", d, p + 4)[0] == 3
    rep.append((p + 4, p + 14, struct.pack("<I3H", 4, 0, 12, 16) + struct.pack("<H", 20)))
    q = p + 14                                         # u32 nb sommets, RA, longueur, 16
    assert struct.unpack_from("<I", d, q)[0] == s["count"] and d[q + 4:q + 8] == b"RA\0\0"
    raw = d[s["start"]:s["start"] + s["length"]]
    data = b"".join(raw[k:k + 20] + bytes(fill) for k in range(0, len(raw), 20))
    rep.append((q, s["start"] + s["length"], struct.pack("<I", s["count"]) + b"RA\0\0" + struct.pack("<2I", len(data), 16),
                data))
    out = bytes(_assemble(d, rep))
    # contrôles : relu par notre lecteur et par l'add-on, géométrie inchangée
    m2 = blurmesh.read(out)
    s2 = m2["vertex_streams"][0]
    assert s2["stride"] == 24 and s2["count"] == s["count"] and blurmesh.colour_offset(s2) == 20
    new = out[s2["start"]:s2["start"] + s2["length"]]
    assert all(new[24 * k:24 * k + 20] == raw[20 * k:20 * k + 20] for k in range(s["count"]))
    f, f2 = m["face_streams"][0], m2["face_streams"][0]
    assert d[f["start"]:f["start"] + f["length"]] == out[f2["start"]:f2["start"] + f2["length"]]
    P = cpmodel.parse(out)
    assert P["stride"] == 24 and P["elements"][-1] == (0xB, 9, 20)
    return out


def cube(size=10.0):
    V, I = [], []
    for ax in range(3):
        for s in (-1, 1):
            n = [0, 0, 0]
            n[ax] = s
            u_, v_ = (ax + 1) % 3, (ax + 2) % 3
            base = len(V)
            for a, b in ((-1, -1), (1, -1), (1, 1), (-1, 1)):
                p = [0.0] * 3
                p[ax], p[u_], p[v_] = size / 2 * s, size / 2 * a, size / 2 * b
                V.append((p[0], p[1] + size / 2, p[2], *n, (a + 1) / 2, (b + 1) / 2))
            I += [base, base + 1, base + 2, base, base + 2, base + 3] if s > 0 else \
                [base, base + 2, base + 1, base, base + 3, base + 2]
    return V, I


if __name__ == "__main__":
    # contrôle : un cube (damier 64x64) relu par le lecteur BlurImportExport
    t = open(sys.argv[1], "rb").read()
    V, I = cube()
    w = h = 64
    rgb = b"".join(bytes([230 if (x // 8 + y // 8) % 2 else 30] * 3) for y in range(h) for x in range(w))
    out = build(t, V, I, rgb, w, h)
    P = cpmodel.parse(out)
    assert P["vcount"] == len(V) and P["fcount"] == len(I), P
    assert P["textures"][DIFF][1:3] == (w, h), P["textures"]
    print("cube OK :", len(out), "octets,", P["vcount"], "sommets,", P["fcount"], "index", P["meshes"], P["bbox"])
    if len(sys.argv) > 2:
        open(sys.argv[2], "wb").write(out)
