# syntax=docker/dockerfile:1.7
#
# openEMS, the open-source FDTD electromagnetic solver, with CSXCAD (its geometry library) and the Python modules of
# both, for simulating PCB antennas and other RF structures headless: the base of the agent box and the grader box
# of a task that runs openEMS (S-parameters, input impedance, near-field to far-field, radiation efficiency).
#   openEMS-Project v0.37.0 (2026-10-09), built from the release tag with the submodule commits it records:
#     openEMS 305df56a, CSXCAD c46e3206, fparser 4b9c845b; checked below
#   Python   : python3 3.13 with numpy and h5py (Debian trixie), the CSXCAD and openEMS modules on PYTHONPATH
#   Tools    : make; openems-smoke-test
#   Arches   : linux/arm64 and linux/amd64
#
# There are no Linux binaries upstream (no apt, conda-forge or PyPI build), so it compiles: 3 min 18 s cold on an
# 18-core machine, close to what a DOP cold build allows. The compilers and -dev headers stay in the first stage.
# Not in it: AppCSXCAD and the Octave/MATLAB interface (GUI and Octave, not used headless), any grader or task file.
# Nothing here needs the internet at run time.
#
# Build (native): docker build -t openems .

# Declared once, before any stage: the publish workflow reads the version tag from this line
ARG OPENEMS_VERSION=0.37.0

FROM debian:trixie-slim@sha256:faa19aad47c2bab02ff384beff2e98af8a452d6a089015a639b502e123d48979 AS build

ARG OPENEMS_VERSION

RUN apt-get update && apt-get install -y --no-install-recommends \
        build-essential cmake git ca-certificates libhdf5-dev libvtk9-dev libboost-thread-dev libboost-chrono-dev \
        libboost-date-time-dev libboost-serialization-dev libboost-program-options-dev libboost-system-dev \
        libcgal-dev libtinyxml-dev python3-dev python3-pip cython3 python3-numpy python3-h5py python3-setuptools \
    && rm -rf /var/lib/apt/lists/*

# The release tag and the submodule commits it records, all checked
RUN git clone --depth 1 --branch v${OPENEMS_VERSION} --recurse-submodules --shallow-submodules \
        https://github.com/thliebig/openEMS-Project /src \
    && cd /src && test "$(git rev-parse HEAD)" = 974294ba7d812ef5a46a4760593057aee7ce6866 \
    && test "$(git -C fparser rev-parse HEAD)" = 4b9c845b449b520c4b8c5f23c74cd04820084f81 \
    && test "$(git -C CSXCAD rev-parse HEAD)" = c46e3206f20027b0b4605c797d07bddab76de942 \
    && test "$(git -C openEMS rev-parse HEAD)" = 305df56aa7df4d2f18c687083f484a96f9a22610

ENV P=/opt/openEMS
RUN cd /src/fparser && cmake -B b -DCMAKE_INSTALL_PREFIX=$P -DCMAKE_BUILD_TYPE=Release \
        && cmake --build b -j"$(nproc)" && cmake --install b \
    && cd /src/CSXCAD && cmake -B b -DCMAKE_INSTALL_PREFIX=$P -DFPARSER_ROOT_DIR=$P -DCMAKE_BUILD_TYPE=Release \
        && cmake --build b -j"$(nproc)" && cmake --install b \
    && cd /src/openEMS && cmake -B b -DCMAKE_INSTALL_PREFIX=$P -DFPARSER_ROOT_DIR=$P -DCSXCAD_ROOT_DIR=$P \
        -DCMAKE_BUILD_TYPE=Release && cmake --build b -j"$(nproc)" && cmake --install b

# openEMS's Cython code cimports CSXCAD, so CSXCAD goes in first
ENV CSXCAD_INSTALL_PATH=$P OPENEMS_INSTALL_PATH=$P CSXCAD_NOSCM=1 OPENEMS_NOSCM=1 \
    PYTHONPATH=/opt/openEMS/py/local/lib/python3.13/dist-packages
RUN pip install --break-system-packages --no-deps --no-build-isolation --prefix=$P/py /src/CSXCAD/python \
    && pip install --break-system-packages --no-deps --no-build-isolation --prefix=$P/py /src/openEMS/python \
    && python3 -c 'import CSXCAD, openEMS' \
    && rm -rf $P/share/doc $P/share/man

# ---------------------------------------------------------------------------
FROM debian:trixie-slim@sha256:faa19aad47c2bab02ff384beff2e98af8a452d6a089015a639b502e123d48979

ARG OPENEMS_VERSION

ENV DEBIAN_FRONTEND=noninteractive \
    LANG=C.UTF-8 \
    LC_ALL=C.UTF-8 \
    OPENEMS_VERSION=${OPENEMS_VERSION}

COPY --from=build /opt/openEMS /opt/openEMS

RUN apt-get update && apt-get install -y --no-install-recommends \
        python3 python3-numpy python3-h5py make \
        libhdf5-310 libhdf5-hl-310 libtinyxml2.6.2v5 libboost-thread1.83.0 libboost-chrono1.83.0 \
        libboost-date-time1.83.0 libboost-serialization1.83.0 libboost-program-options1.83.0 libvtk9.3 libgomp1 \
    && rm -rf /var/lib/apt/lists/* /usr/share/doc /usr/share/man

# The libraries are found through ld.so.conf, not a global LD_LIBRARY_PATH
RUN echo /opt/openEMS/lib > /etc/ld.so.conf.d/openems.conf && ldconfig

ENV PATH=/opt/openEMS/bin:$PATH \
    PYTHONPATH=/opt/openEMS/py/local/lib/python3.13/dist-packages \
    PYTHONDONTWRITEBYTECODE=1

# A login shell (su - root -c, as DOP runs commands) drops ENV: find the modules and the binary without it
RUN echo /opt/openEMS/py/local/lib/python3.13/dist-packages > /usr/lib/python3/dist-packages/openems.pth \
    && ln -s /opt/openEMS/bin/* /usr/local/bin/

COPY --chmod=755 scripts/smoke-test.py /usr/local/bin/openems-smoke-test
RUN python3 -c "import CSXCAD, openEMS, numpy, h5py" && openEMS --help | grep -q "openEMS 64bit" \
    && su - root -c 'cd /tmp && python3 -c "import CSXCAD, openEMS, numpy, h5py" && openEMS --help | grep -q "openEMS 64bit"'

LABEL org.opencontainers.image.title="openems" \
      org.opencontainers.image.description="openEMS ${OPENEMS_VERSION} FDTD solver + CSXCAD, with their Python modules (python3 3.13, numpy, h5py)"

WORKDIR /workdir
CMD ["/bin/bash"]
