"""Test 2026-11-26: a fixed, unbreakable object (RustyTruck01, DynamicObjDef #1559, PhysType Fixed) in the lists of
Route 66 R only (as the neons): does it block the car on the reverse, and is it absent from Route 66?
Amboy collision back to the original (walls removed) so only the trucks can block."""
import json, math, os, shutil, struct, sys
sys.path.insert(0, r"C:\Users\sanqu\Jeux_WII\blur_tools")
import config, neon, make_reverse as mr
from blurxt import XT, decode_names, encode_names
from kslfwrite import KSLF

BT = config.BLUR_TEST
AP = os.path.join(BT, "gamedata", "levels", "usa_amboy", "actorpack.xt")
LP = os.path.join(BT, "levels", "usa_amboy", "Level.levelphysics")
TRUCK = 0x4B65B08F                                            # amax DynamicObjDef #1559, RustyTruck01, Fixed
for p in (AP, LP):
    if not os.path.isfile(p + ".avant_camion"):
        shutil.copy2(p, p + ".avant_camion")

# 10 trucks every 4 m along the first 40 m of the recorded path the wall closes
path = json.load(open(os.path.join(r"C:\Users\sanqu\Jeux_WII\blur_tools", "edits", "route66r_path1.json")))
items, acc, last = [], 0.0, path[0]
for a, b in zip(path, path[1:]):
    acc += math.dist((a[0], a[2]), (b[0], b[2]))
    if acc >= 4.0 or not items:
        dx, dz = b[0] - a[0], b[2] - a[2]
        n = math.hypot(dx, dz)
        ax, az = (dx / n, 0.0, dz / n), (-dz / n, 0.0, dx / n)
        items.append(("truck", (ax, (0.0, 1.0, 0.0), az, (b[0], b[1] - 0.5, b[2]))))
        acc = 0.0
    if len(items) == 10:
        break

# neon.add_actors, but the truck's def hash is below the pack's top hash: add_external + resort_index
x = XT(AP)
tpl, used = None, set()
for n, t, v, h in x.records():
    used |= {a["SerialisableUid"] for a in v.get("LevelActors", []) if a and "SerialisableUid" in a}
    if n == neon.TEMPLATE_LIST and tpl is None:
        c = next(i for i, ch in enumerate(x._ch) if x._names[ch[0]] == "DynamicObjActor")
        ct, cn, co, esz = x._ch[c]
        tpl, tdyn = bytes(x._d[co:co + esz]), ct
assert tpl and len(tpl) == 140
k = KSLF(AP)
pos = {h: i for i, (h, _, _) in enumerate(k.index)}
slot = pos[TRUCK] if TRUCK in pos else k.add_external(TRUCK, "DynamicObjDef")
uid = 0x4E100000
for lst in neon.LISTS:
    r = k._record_pos(lst)
    idx, chunks, data, strings = k.records[r]
    plain = bytearray(decode_names(strings) if strings else b"\0")
    c_new, add = len(chunks), bytearray()
    for i, (key, m) in enumerate(items):
        while uid in used:
            uid += 1
        used.add(uid)
        a = bytearray(tpl)
        name_ofs = len(plain)
        plain += b"Truck%03d\0" % i
        struct.pack_into("<III", a, 0, uid, name_ofs, 0)
        struct.pack_into("<12f", a, 12, *[c for row in m for c in row])
        struct.pack_into("<I", a, 60, slot)
        add += a
    while len(plain) % 4:
        plain += b"\0"
    k.records[r] = [idx, list(chunks) + [(tdyn, len(items), 0)], data + bytes(add), encode_names(bytes(plain))]
    k.append_to_array(lst, "LevelActors", [(i << 16) | c_new for i in range(len(items))])
k.resort_index()
open(AP, "wb").write(k.build())

# collision: original (walls out)
shutil.copyfile(os.path.join(mr.GAME, "levels", "usa_amboy", "Level.levelphysics"), LP)

# checks
y = XT(AP)
ix = [e[0] for e in y.index()]
assert ix == sorted(ix)
want = "@%08x" % TRUCK
for n, t, v, h in y.records():
    if n in neon.LISTS:
        tr = [a for a in v["LevelActors"] if a and a.get("DynamicObjType") == want]
        assert len(tr) == 10, (n, len(tr))
        print(n, len(tr), "camions, 1er à", [round(tr[0]["WorldMatrix"]["aw"][q], 1) for q in ("vx", "vy", "vz")])
old = list(XT(AP + ".avant_camion").records())
new = list(y.records())
assert len(old) == len(new)
diff = [a[0] for a, b in zip(old, new) if a[1:] != b[1:]]
print("listes changées :", diff)
