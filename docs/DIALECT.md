# The TGVC dialect

The dialect is the compiler's canonical form. Everything upstream of it (the JSON
frontend, an ONNX adapter later) translates into `tgvc`, and everything downstream
(optimisation, scheduling, bufferisation, code generation) reads `tgvc` and nothing else.
ADR [0002](adr/0002-tgvc-dialect-as-canonical-ir.md) records why; this document records
what exists today.

## The tensor type

```
!tgvc.tensor<2x3xf32>
```

The type carries its shape and element type, so the frozen support matrix is enforced by
the IR rather than by a verifier that might be forgotten:

- **Rank** 1 to 4. Rank 0 is not a tensor here; rank 5 is outside the MVP.
- **Dimensions** are positive integer literals. There is no `?`: a dynamic dimension
  cannot be *written*, not merely rejected later.
- **Element type** is `f32` only. `float32` is the only dtype in the matrix
  ([SCOPE.md](SCOPE.md)).
- **Element count** is at most `16777216` (2²⁴), the allocation bound the runtime is
  prepared to honour.

The shape rules are also exposed as C++ predicates (`TensorType::isValidShape`,
`TensorType::elementCount`) because TF-014's verifiers need the same answers without a
parser.

### Diagnostics

Every rejection names the rule and the location:

| Input | Message |
|---|---|
| `!tgvc.tensor<?xf32>` | `expected static shape` |
| `!tgvc.tensor<1x1x1x1x1xf32>` | `expected a rank between 1 and 4, got 5` |
| `!tgvc.tensor<0x2xf32>` | `dimension 0 is not a positive integer literal` |
| `!tgvc.tensor<4097x4096xf32>` | `tensor has 16781312 elements, exceeding the limit of 16777216` |
| `!tgvc.tensor<2x2xf64>` | `expected element type f32, got 'f64' (float32 is the only supported dtype)` |

## The layout attribute

```
#tgvc.layout<row_major>
#tgvc.layout<column_major>
```

The MVP lowers row-major only. The attribute exists so that the layout is *stated* in the
IR instead of assumed, and so a future schedule can ask for column-major without a syntax
change. An unknown name is rejected: `unknown layout 'weird', expected row_major or
column_major`.

## What is deliberately absent

| Absent | Arrives with |
|---|---|
| Operations (`tgvc.add`, `tgvc.matmul`, …) | TF-013 (Constant/Add/Mul/ReLU), TF-014 (MatMul/Reshape/Transpose) |
| Shape and type inference utilities | TF-015 |
| Passes (canonicalisation, fusion) | milestone M4 |
| Dynamic shapes, other dtypes, sparse tensors | not in release 1.0 ([SCOPE.md](SCOPE.md)) |

Operations are declared in TableGen; the type and the attribute are written by hand in
C++. That split is deliberate: TableGen generates verifiers and builders for operations,
which is where the value is, while the two value classes are small enough that hand-writing
them keeps the build simple and the diagnostics exactly as above.

## Loading and printing: `tgvc-opt`

```
tgvc-opt model.mlir
tgvc-opt --allow-unregistered-dialect model.mlir
```

The tool parses one file, verifies it and prints it back. It is the file-level contract
that TF-012's acceptance criteria name: a module written by hand, by a test, or later by
the JSON frontend must load through this executable. `--allow-unregistered-dialect` exists
so a test can use a placeholder operation before the real operations land; it is a testing
convenience, not a compiler mode.

```mlir
module {
  "test.use"() : () -> !tgvc.tensor<2x2xf32>
}
```

## Building with MLIR

MLIR is optional at configure time; without it the dialect and `tgvc-opt` are skipped and
the rest of the project still builds and tests.

```
cmake -S . -B build -DMLIR_DIR=/path/to/llvm/lib/cmake/mlir
```

`cmake/MLIR.cmake` reports which branch was taken. The pinned MLIR version belongs in
`deps/manifest.json` (TF-007) once the dialect is on the critical path for CI.

## Testing

| Layer | What it proves |
|---|---|
| `tests/dialect/dialect_test.cpp` | Type/attribute contract, every diagnostic, parse-and-print round-trip |
| CTest `dialect.cli_*` | The same contract through the `tgvc-opt` executable |

Run them with the normal suite: `ctest --test-dir build --output-on-failure`.
