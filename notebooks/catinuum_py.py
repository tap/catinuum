# Copyright 2026 Timothy Place
"""The notebooks' bridge to catinuum's shipping C++: its C ABI (capi/catinuum_c.h), bound by
catenae's bridge (catenae's notebooks/catenae_py.py) under the prefix catinuum_c_.

    import catinuum_py as catinuum
    lib = catinuum.load()                 # build/capi/libcatinuum_c.so, built here if it is missing
    chain = lib.chain("pitch_by_4")       # its shipped configuration, reset
    y = chain.process(x, block=480)       # x: frames at the host's rate, in calls of 480 frames, a
                                          # hop of the detector's each; y: the detector's input
    period = chain.read("period")[0]      # the latest result's, in frames of the detector's input

CATINUUM_C_LIBRARY names another build of the shared target. catenae's scripts/notebooks.py runs
these notebooks with --root naming this tree, catenae's notebooks/ on the kernel's path.
"""
from __future__ import annotations

import os
import pathlib
import platform
import subprocess

import catenae_py
from catenae_py import CatenaeError, Library, agrees, bounded

__all__ = ["CatenaeError", "Library", "agrees", "bounded", "library_path", "load"]

ROOT = pathlib.Path(__file__).resolve().parents[1]


def library_path() -> pathlib.Path:
    """The shared target: CATINUUM_C_LIBRARY, or this tree's build/capi, built here if missing."""
    named = os.environ.get("CATINUUM_C_LIBRARY")
    if named:
        return pathlib.Path(named)
    suffix = {"Darwin": ".dylib", "Windows": ".dll"}.get(platform.system(), ".so")
    path = ROOT / "build" / "capi" / f"libcatinuum_c{suffix}"
    if not path.exists():
        subprocess.run(
            ["cmake", "-S", str(ROOT), "-B", str(ROOT / "build"), "-DCMAKE_BUILD_TYPE=Release"],
            check=True,
            stdout=subprocess.DEVNULL,
        )
        subprocess.run(["cmake", "--build", str(ROOT / "build"), "--target", "catinuum_c", "-j"], check=True)
    return path


def load(path: os.PathLike | str | None = None) -> Library:
    """catinuum's shared target, its entries bound by catenae's bridge."""
    return catenae_py.load(path or library_path(), prefix="catinuum_c_")
