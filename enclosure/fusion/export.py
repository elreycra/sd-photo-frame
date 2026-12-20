"""Saves the open model as files on this computer. Nothing goes to the Fusion cloud.

Run export() inside Fusion, with the model from build.py open. It writes:
  photo-frame.f3d       the editable model, with its parameters and history
  ../step/*.step        every printed part, in its place in the frame
  ../print/*.stl        every printed part, turned the way it should lie on the printer
Afterwards run  python3 stl.py  for the print checks. That one needs no Fusion.
"""
import importlib.util
import os
import pathlib
import tempfile

import adsk.core as core
import adsk.fusion as fusion

HERE = pathlib.Path(__file__).resolve().parent


def _stl():
    spec = importlib.util.spec_from_file_location("frame_stl", HERE / "stl.py")
    m = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(m)
    return m


def _save(em, options, path):
    if not em.execute(options) or not os.path.getsize(path):
        raise RuntimeError(f"could not write {path}")


def export():
    d = fusion.Design.cast(core.Application.get().activeProduct)
    stl, em = _stl(), d.exportManager
    parts = {c.name: c for c in d.allComponents}
    for folder in ("step", "print"):
        (HERE.parent / folder).mkdir(exist_ok=True)
    with tempfile.TemporaryDirectory() as tmp:
        for name in stl.PARTS:
            c, short = parts[name], stl.file_name(name)
            if c.bRepBodies.count != 1:
                raise RuntimeError(f"{name} should be one body")
            path = str(HERE.parent / "step" / f"{short}.step")
            _save(em, em.createSTEPExportOptions(path, c), path)
            path = os.path.join(tmp, f"{short}.stl")
            o = em.createSTLExportOptions(c.bRepBodies.item(0), path)
            o.isBinaryFormat, o.sendToPrintUtility = True, False
            o.meshRefinement = fusion.MeshRefinementSettings.MeshRefinementHigh
            o.unitType = fusion.DistanceUnits.MillimeterDistanceUnits
            _save(em, o, path)
            stl.write(stl.lay_down(name, stl.read(path)), HERE.parent / "print" / f"{short}.stl")
            print("saved", name)
    path = str(HERE / "photo-frame.f3d")
    _save(em, em.createFusionArchiveExportOptions(path), path)
    print("saved photo-frame.f3d")
