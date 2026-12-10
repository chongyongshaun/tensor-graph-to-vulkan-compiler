# Testing guide

The repository has one test entry point: `ctest`. Every layer below is registered
there, so a change is verified by one command rather than by remembering which
runner belongs to which language.

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Debug
cmake --build build -j
ctest --test-dir build --output-on-failure
```

## Layers

| Layer | Location | What it protects | Prefix |
|---|---|---|---|
| Build smoke | `tests/CMakeLists.txt` | The driver this build produced answers `--version` and `--help`, and rejects a bad option | `build.` |
| Policy and schema | `tests/scope` | The frozen capability matrix, and its agreement with the documentation | `scope.` |
| Unit | `tests/unit` | Library behaviour: version parsing and comparison | `unit.` |
| Fixtures and goldens | `tests/fixtures` | Determinism and the golden-test policy itself | `fixtures.` |
| Behaviour (lit) | `tests/lit` | What the driver prints and exits with | `lit.` |
| Python harness | `tests/python` | The same, from the harness that later hosts the NumPy oracle | `python.` |
| End to end | `tests/e2e` | Graph JSON through compile, artifact creation, Vulkan execution and NumPy comparison | `e2e.` |

lit and pytest are optional. When a tool is missing, the suite says so in the
configure output instead of silently narrowing coverage; CTest then runs
everything that does not need it. The end-to-end layer is registered only when
MLIR and the Vulkan headers are present, and needs pytest with NumPy on the host.

## Determinism

A randomized test must be replayable from its source alone. Two rules enforce
that:

1. `tgvc::test::Random` has no default constructor - a test names its seed
   (`Random random(20260101);`). A sequence that fails can therefore be
   regenerated without asking the author what the seed was.
2. Every generated fixture records its seed twice: in the fixture file and in
   `tests/fixtures/seed_manifest.json`. `FixturePolicy.EveryRandomizedFixtureDeclaresItsSeed`
   fails if the two disagree or a fixture is added without an entry.

Seeds are fixed values, never the clock and never `std::random_device`.

## Goldens

A golden file is a reviewed expectation, stored under `tests/golden/`. It is
used where a full binary comparison would be unstable but a structural assertion
would be too weak - printed IR, package manifests, diagnostic text.

Goldens are not updated by accident:

- `ExpectGolden(name, actual)` compares and fails with the file path and the
  command that regenerates it.
- The update path is `scripts/update_goldens.sh`, which sets
  `TGVC_UPDATE_GOLDENS=1` and prints `git diff -- tests/golden` afterwards.
- Only the exact string `1` counts as a request to update. `true`, `yes`, `""`
  and an unset variable all read as a normal comparison.

The diff is the artifact a reviewer approves. Committing a regenerated golden
without reading the diff turns the test into a rubber stamp, which is worse than
having no golden at all.

## What is not tested

Prose is not tested. Documents (`docs/*.md`) are reviewed by people; tests guard
code and the machine-readable schemas those documents are generated from. A test
that greps a markdown file for a phrase fails for the wrong reason and passes
without proving anything about the system.

## Adding a test

1. Put it in the layer whose contract it protects; do not create a new layer for
   one file.
2. Prefer a gtest suite in the owning directory. Use lit when the behaviour is
   "what the executable prints and exits with", and pytest when the harness needs
   Python.
3. Make it fail first: run it before the implementation exists and keep the
   failure as evidence in the ticket.
4. If it needs data, add a fixture and an entry in `seed_manifest.json`.
5. If it prints something stable, consider a golden rather than a substring
   assertion.
