"""Looks for parts in each other's way. Run inside Fusion, with the model from build.py open.

fit() compares every part with every other one, slides the side rails in, drops the back, the
tray and the card in and out, and turns the leg. Prints overlaps above 0.5 cubic mm.
"""
import adsk.core as core
import adsk.fusion as fusion


def fit(least=0.5):
    d, tm = fusion.Design.cast(core.Application.get().activeProduct), fusion.TemporaryBRepManager.get()
    size = {q.name: q.value for q in d.userParameters}
    every = {c.name: [tm.copy(b) for b in c.bRepBodies] for c in d.allComponents if c != d.rootComponent}

    def moved(name, x=0, y=0, z=0, turn=0):
        m = core.Matrix3D.create()
        m.setToRotation(turn * 0.017453292519943295, core.Vector3D.create(0, 0, 1), core.Point3D.create(size["HUB_X"], size["HUB_Y"], 0))
        t = m.translation
        m.translation = core.Vector3D.create(t.x + x / 10, t.y + y / 10, t.z + z / 10)
        out = [tm.copy(b) for b in every[name]]
        for b in out:
            tm.transform(b, m)
        return out

    def clash(a_list, b_list):
        v = 0
        for a in a_list:
            for b in b_list:
                if a.boundingBox.intersects(b.boundingBox):
                    t = tm.copy(a)
                    if not tm.booleanOperation(t, b, fusion.BooleanTypes.IntersectionBooleanType):
                        raise RuntimeError("could not compare")
                    v += t.volume * 1000 if t.faces.count else 0
        return v

    def say(what, found):
        print(what, "|", [(n, round(v, 1)) for n, v in found if v > least] or "free")

    names = list(every)
    say("Standing in landscape", [(f"{a} / {b}", clash(every[a], every[b])) for i, a in enumerate(names) for b in names[i + 1:]])
    for side, s in (("Rail right", 1), ("Rail left", -1)):
        say(f"{side} slides in", [(f"{o} at {x}", clash(moved(side, x=s * x), every[o])) for x in range(0, 45, 4) for o in ("REF screen", "Rail top", "Rail bottom")])
    still = ("REF screen", "Rail top", "Rail bottom", "Rail left", "Rail right")
    for part, others in (("Board tray", still), ("Back left", still + ("Board tray", "REF main board")), ("Back right", still + ("Board tray", "REF main board", "REF card and plug"))):
        say(f"{part} goes in from behind", [(f"{o} at {z}", clash(moved(part, z=z), every[o])) for z in range(0, 25, 4) for o in others])
    card = every["REF card and plug"]
    card = min(card, key=lambda b: b.volume)
    every["card"] = [card]
    walls = ("Back left", "Back right", "Board tray", "Rail bottom", "Rail right", "REF screen")
    say("Card comes out", [(f"{o} at {p}", clash(moved("card", x=p[0], z=p[1]), every[o])) for p in [(x, 0) for x in range(0, 7)] + [(6, z) for z in range(2, 20, 3)] for o in walls])
    # The springy tip presses on the back on purpose, so the leg is compared without it.
    say("Leg and disc turn", [(f"{n} / {o} at {a}", clash(moved(n, turn=a), every[o])) for a in range(0, 91, 10) for n in ("Disc", "Leg") for o in ("Back left", "Back right", "REF screen")])
