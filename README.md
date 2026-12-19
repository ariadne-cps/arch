# Ariadne ARCH

[![Build](https://github.com/ariadne-cps/arch/actions/workflows/ci.yml/badge.svg?branch=main)](https://github.com/ariadne-cps/arch/actions/workflows/ci.yml?query=branch%3Amain)

C++ benchmark suite for the Ariadne framework, organized under `suite/nln/`.
It contains the following executables:

- `ROBE25`
- `CVDP23`
- `LALO20`
- `LOVO25`
- `SPRE22`
- `arch_suite`, which runs the five benchmarks above in sequence.

## Build

The repository includes Ariadne as a Git submodule at `ss/ari`. Ariadne and
the benchmark executables are compiled in the **same CMake build tree**,
without installing Ariadne or finding an external installation. CMake
initializes `ss/ari` as needed, synchronizes on changed recorded Gitlinks,
and preserves intentional local checkouts otherwise.

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release -DBUILD_PYTHON_BINDINGS=OFF
cmake --build build --parallel
```

When updating an existing clone, the former `ss/ard` checkout may remain as
an obsolete local directory; review local changes before removing it.

## Continuous integration

GitHub Actions checks compilation on Ubuntu, macOS, and Windows, using
`sccache` when available. The benchmarks are **not executed** in CI.

## STL safety specifications

CVDP23 and all three LALO20 instances now express their original strict
safety bounds as bounded STL globally formulas. CVDP23 uses
`G_[0,7](y1 < 2.75 && y2 < 2.75)`; LALO20 uses
`G_[0,20](x4 < 4.5)` for W001 and W005, and
`G_[0,20](x4 < 5)` for W01. The formula is distinct from the universal
verification query: Reasoning's `A` consumes the native history of the
existing UPPER orbit, and STL owns the temporal monitor. Only a definitely
true result sets the ARCH verified flag. Indeterminate evidence is not a
counterexample. The default STL work budgets impose no practical limits; these UPPER-only
runs provide no witness candidates. No additional evolution is performed.
The original initial sets, remaining numerical configurations, time horizons, plots,
CSV fields and LALO20 final-width accuracy metrics are retained.

The obsolete evolution-time subdivision switches in CVDP23 and SPRE22
have been removed. Initial admission subdivision is a separate mechanism
and is left at its default depth of zero; it is not a replacement for the
removed runtime switch. SPRE22 retains its existing backend and recombination policy.
