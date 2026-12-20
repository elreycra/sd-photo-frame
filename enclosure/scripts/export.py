"""Saves the open model as files on this computer. Nothing goes to the Fusion cloud.

Run inside Fusion, with the model from build.py open:
  stls()     ../classic/stl/*.stl, every printed part, turned the way it lies on the printer
  fit_test() ../classic/stl/fit-test.stl, with the design from build.fit_test() open
  whole()    ../classic/classic.step and ../classic/classic.f3d, the whole frame
  for_pictures(folder)   loose parts for pictures.py. They are not part of the repo
  in_place(folder)       every part as one STL in its place in the frame, for gaps.py. Not part of the repo either
Afterwards run  python3 stl.py  for the print checks. That one needs no Fusion.
"""
import importlib.util
import os
import pathlib
import tempfile

import adsk.core as core
import adsk.fusion as fusion

HERE = pathlib.Path(__file__).resolve().parent
OUT = HERE.parent / "classic"


def _module(name):
    spec = importlib.util.spec_from_file_location(f"frame_{name}", HERE / f"{name}.py")
    m = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(m)
    return m


def _save(em, options, path):
    if not em.execute(options) or not os.path.getsize(path):
        raise RuntimeError(f"could not write {path}")


def one(em, stl, component, part, path, turn=None):
    if component.bRepBodies.count != 1 or component.bRepBodies.item(0).lumps.count != 1:
        raise RuntimeError(f"{part} should be one body in one piece")
    with tempfile.TemporaryDirectory() as tmp:
        raw = os.path.join(tmp, "raw.stl")
        o = em.createSTLExportOptions(component.bRepBodies.item(0), raw)
        o.isBinaryFormat, o.sendToPrintUtility = True, False
        o.meshRefinement = fusion.MeshRefinementSettings.MeshRefinementHigh
        o.unitType = fusion.DistanceUnits.MillimeterDistanceUnits
        _save(em, o, raw)
        stl.write(stl.lay_down(part, stl.read(raw), turn), path)


def stls(parts=None):
    d = fusion.Design.cast(core.Application.get().activeProduct)
    stl = _module("stl")
    every = {c.name: c for c in d.allComponents}
    (OUT / "stl").mkdir(parents=True, exist_ok=True)
    for part in parts or stl.PARTS:
        one(d.exportManager, stl, every[part], part, OUT / "stl" / f"{stl.file_name(part)}.stl")
    print("saved", len(parts or stl.PARTS), "STL files")


def fit_test():
    """All test pieces side by side in one file. Needs the design from build.fit_test() open."""
    d, stl = fusion.Design.cast(core.Application.get().activeProduct), _module("stl")
    every, together, x = {c.name: c for c in d.allComponents}, [], 0.0
    with tempfile.TemporaryDirectory() as tmp:
        for part, turn in stl.TESTS.items():
            path = os.path.join(tmp, "one.stl")
            one(d.exportManager, stl, every[part], part, path, turn)
            tri = stl.read(path)
            together += [tuple((p[0] + x, p[1], p[2]) for p in t) for t in tri]
            x += max(p[0] for t in tri for p in t) + 6
    stl.write(together, OUT / "stl" / "fit-test.stl")
    print("saved fit-test.stl")


def for_pictures(folder):
    """Every solid in its place in the frame, as STL, for pictures.py."""
    d = fusion.Design.cast(core.Application.get().activeProduct)
    pathlib.Path(folder).mkdir(parents=True, exist_ok=True)
    for c in d.allComponents:
        for i, b in enumerate(c.bRepBodies):
            path = os.path.join(folder, f"{c.name}--{i:02d} {b.name.split(' (')[0]}.stl")
            o = d.exportManager.createSTLExportOptions(b, path)
            o.isBinaryFormat, o.sendToPrintUtility = True, False
            o.meshRefinement = fusion.MeshRefinementSettings.MeshRefinementHigh
            o.unitType = fusion.DistanceUnits.MillimeterDistanceUnits
            _save(d.exportManager, o, path)


def in_place(folder):
    """Every part, and every stand-in for a bought one, as one STL in its place in the frame."""
    d, stl = fusion.Design.cast(core.Application.get().activeProduct), _module("stl")
    pathlib.Path(folder).mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory() as tmp:
        for c in d.allComponents:
            if c == d.rootComponent:
                continue
            together, raw = [], os.path.join(tmp, "raw.stl")
            for b in c.bRepBodies:
                o = d.exportManager.createSTLExportOptions(b, raw)
                o.isBinaryFormat, o.sendToPrintUtility = True, False
                o.meshRefinement = fusion.MeshRefinementSettings.MeshRefinementHigh
                o.unitType = fusion.DistanceUnits.MillimeterDistanceUnits
                _save(d.exportManager, o, raw)
                together += stl.read(raw)
            stl.write(together, pathlib.Path(folder) / f"{stl.file_name(c.name)}.stl")
    print("saved every part in its place")


def whole():
    d = fusion.Design.cast(core.Application.get().activeProduct)
    em = d.exportManager
    for o in (em.createSTEPExportOptions(str(OUT / "classic.step"), d.rootComponent), em.createFusionArchiveExportOptions(str(OUT / "classic.f3d"))):
        _save(em, o, o.filename)
    print("saved classic.step and classic.f3d")
