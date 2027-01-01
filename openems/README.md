# openems Docker image

**openEMS 0.37.0**, the open-source FDTD electromagnetic solver, with **CSXCAD** (its geometry library) and the
Python modules of both, for simulating PCB antennas and other RF structures headless: S-parameters, input
impedance, near-field to far-field transforms and radiation efficiency. It is the base of the agent box and the
grader box of a task that runs openEMS. About **1.2 GB unpacked** (about 290 MB compressed).

There are no Linux binaries upstream: no apt package, no conda-forge or PyPI build. openEMS compiles from source
in 3 min 18 s cold on an 18-core machine, close to the limit of a DOP cold build on slower builders, so a box
builds `FROM` this image instead.

## Included

| Part | Version | From |
|------|---------|------|
| openEMS-Project (meta repository) | v0.37.0 (2026-10-09), commit `974294ba` | GitHub `thliebig/openEMS-Project` |
| openEMS (FDTD engine, `openEMS` binary, Python module `openEMS`) | `305df56a`, the commit v0.37.0 records | submodule |
| CSXCAD (geometry, Python module `CSXCAD`) | `c46e3206` | submodule |
| fparser | `4b9c845b` | submodule |
| python3, numpy, h5py | 3.13, Debian trixie's | Debian trixie |
| make, `openems-smoke-test` | | Debian, this folder's `scripts/` |

The tag and each submodule commit are checked during the build. The libraries are in `/opt/openEMS/lib` (found
through `/etc/ld.so.conf.d`, not `LD_LIBRARY_PATH`), the binaries in `/opt/openEMS/bin` (linked into
`/usr/local/bin`), the Python modules found through a `.pth` file in python3's dist-packages. Both work without any
environment variable, so a login shell (`su - root -c ...`, as DOP runs commands) finds them too. Nothing needs the
internet at run time.

## Not included

| Left out | Why |
|----------|-----|
| AppCSXCAD, the Qt geometry viewer | a GUI; nothing headless uses it |
| The Octave/MATLAB interface | the Python modules cover the same API |
| Compilers, CMake, -dev headers, Cython | build stage only |
| Any task or grader file | an image holds the toolchain only; a task's box adds its own files |

## Using it

```python
from CSXCAD import ContinuousStructure
from openEMS import openEMS
# build the model, FDTD.Write2XML("sim.xml"), then run:
#   openEMS sim.xml --engine=multithreaded --numThreads=4
```

## Smoke test

```bash
docker run --rm ghcr.io/talentrator/dop-docker-images/openems:latest openems-smoke-test
```

It simulates a half-wave dipole in free space (copper sheet arms, a lumped port, PML, a near-field to far-field
box) and checks its resonance (2.3–2.7 GHz) and radiation efficiency (0.9–1.15), then the same dipole with a
150 Ω lumped resistor in one arm, whose efficiency must fall under 0.75. It exits non-zero on any failure. About
10 seconds on 4 cores.

## Build

```bash
docker build -t openems .
```

CI builds it natively for `linux/amd64` and `linux/arm64` and publishes
`ghcr.io/talentrator/dop-docker-images/openems:{latest,0.37.0,sha-<short>}`. In DOP, use the multi-arch index
digest from the run summary.
