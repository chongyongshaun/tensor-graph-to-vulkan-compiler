# Tests

CTest is the single entry point. Every layer is registered in the same suite, so
`ctest --test-dir build --output-on-failure` runs all of it and nothing needs a
second command.

| Layer | Location | Framework | What it proves |
|---|---|---|---|
| Smoke | `tests/smoke/` | gtest | The toolchain and CTest wiring work at all |
| Policy and schema | `tests/scope/` | gtest | The capability matrix is the frozen one, and the rejection taxonomy is enforced |
| Unit | `tests/unit/` | gtest | Interfaces behave as declared (version parsing, comparison, build version) |
| Behavioural | `tests/lit/` | lit | The driver's observable contract: output lines, exit statuses |
| Python | `tests/python/` | pytest | Consumer-level checks and, later, NumPy differential oracles (TF-025) |

## Why the layers are separate

- **gtest** owns anything that constructs C++ types. It runs fast, links the
  real libraries, and can assert on types rather than on text.
- **lit** owns behaviour seen from outside the process. A test says `RUN: %tgvc
  --version | grep -E ...`, which is exactly what a user would type, and the
  failure shows the command that failed.
- **pytest** owns the Python-only work the backlog mandates: numerical oracles,
  fixture generation, and harnesses that would be awkward in C++.

A rule that keeps them honest: a check belongs in the lowest layer that can
express it. Do not assert in Python what a gtest can assert faster, and do not
assert in gtest what only the process boundary can observe.

## Running

```bash
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Debug
cmake --build build
ctest --test-dir build --output-on-failure          # everything
ctest --test-dir build -R '^unit\.' --output-on-failure   # one layer
```

Individual layers can be run directly:

```bash
build/bin/tgvc --version
./build/tests/unit/tgvc_unit_tests --gtest_filter='VersionTest.*'
lit -v --param tgvc_bin=build/bin/tgvc tests/lit
TGVC_BIN=build/bin/tgvc pytest -q tests/python
```

## Optional layers

`lit` and `pytest` are optional dependencies (see `deps/manifest.json`). When
either is missing, its layer is not registered and CMake prints why at
configure time. The rest of the suite still runs; coverage is not silently
pretended.

`lit` additionally needs POSIX semaphores, because it runs tests in a
multiprocessing pool. In a sandbox that forbids them (an agent shell with no
usable `/dev/shm` is one) the configure step reports
`POSIX semaphores unavailable: the lit layer is not registered here`; run the
layer with `lit -v --param tgvc_bin=<binary> tests/lit` on an ordinary machine.

## Fixtures

Fixtures live under `tests/fixtures/` and are checked in only when they are
small and deterministic. A fixture generated at test time is regenerated from a
seed, never captured from a device: a test that depends on saved GPU output
tests the driver, not the compiler.
