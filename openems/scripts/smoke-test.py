#!/usr/bin/env python3
"""openems-smoke-test: run openEMS the way an antenna task does, through the Python modules, and check the physics.

A half-wave dipole in free space (copper sheet arms, a lumped port, PML boundary, a near-field to far-field box):
  1. it resonates where a 56 mm dipole should (S11 minimum, 73 ohm reference, within 2.3..2.7 GHz), and its
     radiation efficiency, radiated over accepted power, is close to 1 (0.9..1.15);
  2. the same dipole with a 150 ohm lumped resistor in a break in one arm next to the feed loses power in it:
     radiation efficiency under 0.75.
Prints PASS/FAIL per check and exits non-zero on any failure. About half a minute on 4 cores; offline.
"""
import os
import subprocess
import sys
import tempfile

import numpy as np
from CSXCAD import ContinuousStructure
from CSXCAD.SmoothMeshLines import SmoothMeshLines
from openEMS import openEMS

F0, FC = 2.45e9, 1.0e9
L, W, GAP = 56.0, 1.0, 1.0          # mm: dipole length, strip width, feed gap
THREADS = str(min(4, os.cpu_count() or 1))


def dipole(path, resistor=None):
    fdtd = openEMS(NrTS=30000, EndCriteria=1e-4)
    fdtd.SetGaussExcite(F0, FC)
    fdtd.SetBoundaryCond(["PML_8"] * 6)
    csx = ContinuousStructure()
    fdtd.SetCSX(csx)
    grid = csx.GetGrid()
    grid.SetDeltaUnit(1e-3)
    cu = csx.AddConductingSheet("copper", conductivity=5.8e7, thickness=35e-6)
    # with a resistor, it sits in a 1 mm break in the upper arm next to the feed, as a chip part on a trace does
    cut = 1.0 if resistor else 0.0
    cu.AddBox([-W / 2, GAP / 2 + cut, 0], [W / 2, L / 2, 0], priority=10)
    cu.AddBox([-W / 2, -L / 2, 0], [W / 2, -GAP / 2, 0], priority=10)
    ys = [-L / 2, -GAP / 2, GAP / 2, L / 2]
    if resistor:
        r = csx.AddLumpedElement("load", ny="y", caps=True, R=resistor)
        r.AddBox([-W / 2, GAP / 2, 0], [W / 2, GAP / 2 + cut, 0], priority=20)
        ys.append(GAP / 2 + cut)
    port = fdtd.AddLumpedPort(1, 73, [-W / 2, -GAP / 2, 0], [W / 2, GAP / 2, 0], "y", 1.0, priority=5)
    lam = 3e8 / (F0 + FC) * 1e3
    air = lam / 2
    # fine cells over the dipole (and 2 mm either side of its plane), graded out to lambda/20 in the air
    for ax, pts in (("x", [-2, -W / 2, W / 2, 2]), ("y", sorted(ys)), ("z", [-2.0, 0.0, 2.0])):
        d = SmoothMeshLines(np.array(pts), lam / 60, 1.4)
        ext = air + (L / 2 if ax == "y" else 0)
        grid.SetLines(ax, SmoothMeshLines(np.concatenate([d, [-ext, ext]]), lam / 20, 1.4))
    nf = fdtd.CreateNF2FFBox(frequency=[F0])
    fdtd.Write2XML(os.path.join(path, "sim.xml"))
    p = subprocess.run(["openEMS", "sim.xml", "--engine=multithreaded", f"--numThreads={THREADS}"],
                       cwd=path, capture_output=True, text=True)
    if p.returncode != 0:
        raise RuntimeError(f"openEMS exited with {p.returncode}: {(p.stdout + p.stderr)[-1500:]}")
    f = np.linspace(1.6e9, 3.4e9, 361)
    port.CalcPort(path, f)
    s11 = 20 * np.log10(np.abs(port.uf_ref / port.uf_inc))
    port.CalcPort(path, [F0])
    nfr = nf.CalcNF2FF(path, [F0], np.arange(0, 181, 5.0), np.arange(0, 360, 7.5), read_cached=False)
    return float(f[int(np.argmin(s11))]), float(np.min(s11)), float(np.real(nfr.Prad[0] / port.P_acc[0]))


def main():
    fails = []

    def check(name, ok, detail):
        print(f"{'PASS' if ok else 'FAIL'} {name}: {detail}")
        if not ok:
            fails.append(name)

    print(f"openEMS {os.environ.get('OPENEMS_VERSION', '?')}, {THREADS} threads")
    with tempfile.TemporaryDirectory() as a, tempfile.TemporaryDirectory() as b:
        fr, smin, eff = dipole(a)
        check("dipole resonance", 2.3e9 <= fr <= 2.7e9, f"S11 minimum {smin:.1f} dB at {fr / 1e9:.3f} GHz")
        check("dipole radiation efficiency", 0.9 <= eff <= 1.15, f"{eff:.3f} at {F0 / 1e9} GHz")
        _, _, eff_r = dipole(b, resistor=150.0)
        check("lumped resistor loss", eff_r < 0.75, f"radiation efficiency {eff_r:.3f} with 150 ohm in one arm")
    print(f"\nFAIL ({len(fails)}): {' '.join(fails)}" if fails else "\nall checks passed")
    return 1 if fails else 0


if __name__ == "__main__":
    sys.exit(main())
