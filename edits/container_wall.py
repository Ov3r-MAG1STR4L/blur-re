"""Walls of a reversed route made of fixed containers (2026-11-26 test, Route 66 R), in the route's own actor lists
only (so absent from the original route), instead of invisible walls in the level collision.

amax.bin: two clones of the docks' red container (DynamicObjDef #2018, 13.7 x 2.9 x 2.4 m, x from -13.7 to 0, z from
0 to 2.4): PhysType Fixed (the 2026-11-26 trucks: a Fixed object blocks the car), one visible, one "invisible"
(DrawDistance 0.01 m: does it keep its collision?). Containers stacked every 2.9 m along make_reverse.WALLS.
Blur_test only; backups *.avant_conteneur. Run with Blur closed: python edits/container_wall.py"""
import math, os, shutil, struct, sys
HERE = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, HERE)
import config, neon, make_reverse as mr
from blurxt import XT, decode_names, encode_names
from kslfwrite import KSLF

BT = config.BLUR_TEST
AM = os.path.join(BT, "gamedata", "xt", "amax.bin")
AP = os.path.join(BT, "gamedata", "levels", "usa_amboy", "actorpack.xt")
LP = os.path.join(BT, "levels", "usa_amboy", "Level.levelphysics")
ROUTE, LISTS = "USA_Amboy_1R", (0xFFFF0C01, 0xFFFF0C04)       # Route 66 R solo / multi cloned lists (by hash)
SRC, LEN, HIGH, THICK = "#2018", 13.7, 2.9, 2.4                # ContainerRed
DEFS = {"visible": (0xB1E20001, "RevWallContainer", 0.0), "invisible": (0xB1E20002, "RevWallInvisible", 0.01)}


def backup(p):
    if not os.path.isfile(p + ".avant_conteneur"):
        shutil.copy2(p, p + ".avant_conteneur")


def walls():
    """make_reverse.WALLS of the route, 31-point chunks joined again (a chunk starts on the last point of the
    previous one) -> [(kind, height above the road, [(x, yb, yt, z)])]; kinds: the 7.5 m path visible, others not"""
    out = []
    for w in mr.WALLS[ROUTE]:
        if out and out[-1][2][-1] == w[0]:
            out[-1][2].extend(w[1:])
        else:
            out.append([None, None, list(w)])
    for o in out:
        o[1] = max(yt - (yb + 1.0) for _, yb, yt, _ in o[2])     # yb = road - 1.0 (make_reverse: y - 1.5, road y - 0.5)
        o[0] = "visible" if o[1] > 7.0 else "invisible"
    return out


def layout():
    """[(kind, Mat43 rows)]: chords of LEN m along each wall, round(height / HIGH) containers high (at least 1)"""
    items = []
    for kind, h, pts in walls():
        s = [0.0]
        for a, b in zip(pts, pts[1:]):
            s.append(s[-1] + math.dist((a[0], a[3]), (b[0], b[3])))

        def at(d):
            i = max(j for j in range(len(s)) if s[j] <= d) if d < s[-1] else len(s) - 2
            a, b = pts[i], pts[min(i + 1, len(pts) - 1)]
            t = 0.0 if s[i + 1] == s[i] else (d - s[i]) / (s[i + 1] - s[i])
            return [a[k] + (b[k] - a[k]) * t for k in range(4)]
        ends = [min(LEN * (i + 1), s[-1]) for i in range(math.ceil(s[-1] / LEN))]
        for e in ends:
            A, B = at(max(e - LEN, 0.0)), at(e)
            dx, dz = B[0] - A[0], B[3] - A[3]
            n = math.hypot(dx, dz) or 1.0
            ax, az = (dx / n, 0.0, dz / n), (-dz / n, 0.0, dx / n)
            road = min(A[1], B[1]) + 1.0 - 0.3                     # 0.3 m into the ground: no gap under it
            for layer in range(max(1, round(h / HIGH))):
                o = (B[0] - THICK / 2 * az[0], road + layer * HIGH, B[3] - THICK / 2 * az[2])
                items.append((kind, (ax, (0.0, 1.0, 0.0), az, o)))
    return items


def add_defs():
    k = KSLF(AM)
    have = {h for h, _, _ in k.index}
    for kind, (h, name, dd) in DEFS.items():
        if h not in have:
            k.clone(SRC, name, h)
    k.resort_index()
    open(AM, "wb").write(k.build())
    names = {h: n for n, t, v, h in XT(AM).records()}
    for kind, (h, name, dd) in DEFS.items():
        for path, v in (("PhysType", "Fixed"), ("DrawDistance", dd), ("DisplayShadow", kind == "visible")):
            b = XT(AM).patched(names[h], path, v)
            open(AM, "wb").write(b)


def add_actors(items):
    x = XT(AP)
    tpl, used, lists = None, set(), {}
    for n, t, v, h in x.records():
        used |= {a["SerialisableUid"] for a in v.get("LevelActors", []) if a and "SerialisableUid" in a}
        if h in LISTS:
            lists[h] = n
        if n == neon.TEMPLATE_LIST and tpl is None:
            c = next(i for i, ch in enumerate(x._ch) if x._names[ch[0]] == "DynamicObjActor")
            ct, cn, co, esz = x._ch[c]
            tpl, tdyn = bytes(x._d[co:co + esz]), ct
    assert tpl and len(tpl) == 140 and len(lists) == 2
    k = KSLF(AP)
    pos = {h: i for i, (h, _, _) in enumerate(k.index)}
    slot = {kind: pos[h] if h in pos else k.add_external(h, "DynamicObjDef") for kind, (h, _, _) in DEFS.items()}
    uid = 0x4E200000
    for lh in LISTS:
        lst = lists[lh]
        r = k._record_pos(lst)
        idx, chunks, data, strings = k.records[r]
        plain = bytearray(decode_names(strings) if strings else b"\0")
        c_new, add = len(chunks), bytearray()
        for i, (kind, m) in enumerate(items):
            while uid in used:
                uid += 1
            used.add(uid)
            a = bytearray(tpl)
            name_ofs = len(plain)
            plain += b"RevWall%03d\0" % i
            struct.pack_into("<III", a, 0, uid, name_ofs, 0)
            struct.pack_into("<12f", a, 12, *[c for row in m for c in row])
            struct.pack_into("<I", a, 60, slot[kind])
            add += a
        while len(plain) % 4:
            plain += b"\0"
        k.records[r] = [idx, list(chunks) + [(tdyn, len(items), 0)], data + bytes(add), encode_names(bytes(plain))]
        k.append_to_array(lst, "LevelActors", [(i << 16) | c_new for i in range(len(items))])
    k.resort_index()
    open(AP, "wb").write(k.build())


if __name__ == "__main__":
    for p in (AM, AP, LP):
        backup(p)
    # actorpack from before the truck test (no trucks), collision of Amboy original (no invisible walls)
    shutil.copyfile(AP + ".avant_camion", AP)
    shutil.copyfile(os.path.join(mr.GAME, "levels", "usa_amboy", "Level.levelphysics"), LP)
    items = layout()
    add_defs()
    add_actors(items)
    # checks
    for f in (AM, AP):
        ix = [e[0] for e in XT(f).index()]
        assert ix == sorted(ix), f
    v = {h: (n, val) for n, t, val, h in XT(AM).records()}
    for kind, (h, name, dd) in DEFS.items():
        print(kind, v[h][0], v[h][1]["PhysType"], v[h][1]["DrawDistance"], v[h][1]["Model"])
    want = {"@%08x" % h: kind for kind, (h, _, _) in DEFS.items()}
    for n, t, val, h in XT(AP).records():
        if h in LISTS:
            got = [want[a["DynamicObjType"]] for a in val["LevelActors"] if a and a.get("DynamicObjType") in want]
            print(hex(h), {k: got.count(k) for k in DEFS})
    old = list(XT(AM + ".avant_conteneur").records())
    new = list(XT(AM).records())
    assert len(new) == len(old) + sum(1 for _ in DEFS) or len(new) == len(old)
    olds = {(a[3], a[1]): a[2] for a in old}
    print("amax : fiches changées hors clones :", [n for n, t, val, h in new if (h, t) in olds and olds[(h, t)] != val])
