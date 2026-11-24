# The TGVC dialect

The dialect is the compiler's canonical form. Everything upstream of it (the JSON
frontend, an ONNX adapter later) translates into `tgvc`, and everything downstream
(optimisation, scheduling, bufferisation, code generation) reads `tgvc` and nothing else.
ADR [0002](adr/0002-custom-mlir-dialect.md) records why; this document records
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

## Operations

Four operations exist: `tgvc.constant`, `tgvc.add`, `tgvc.mul` and `tgvc.relu`.

```mlir
module {
  %a = tgvc.constant dense<[[1.0, 2.0], [3.0, 4.0]]> : !tgvc.tensor<2x2xf32>
  %b = tgvc.constant dense<[[5.0, 6.0], [7.0, 8.0]]> : !tgvc.tensor<2x2xf32>
  %sum = tgvc.add %a, %b : !tgvc.tensor<2x2xf32>
  %product = tgvc.mul %sum, %a : !tgvc.tensor<2x2xf32>
  %clamped = tgvc.relu %product : !tgvc.tensor<2x2xf32>
}
```

`tgvc.constant` carries the literal *with* its type and the result type is that same type,
so the operation cannot disagree with the value it holds: one `:` and one type, not two.
The other three print one type too, because their operands and result are required to be
identical — that is the frozen matrix expressed in the IR rather than in a checker nobody
runs.

The type rules are enforced by the generated verifier, not by convention:

| Situation | Result |
|---|---|
| `2x2` + `2x3` | rejected at parse time: `requires the same type for all operands and results` |
| a builtin `tensor<2x2xf32>` where `!tgvc.tensor` is expected | rejected: the operand constraint names the dialect type |
| `tgvc.constant` over `tensor<2x2xf64>` | rejected: `expected element type f32, got 'f64'` |
| `tgvc.constant` over a `0x0` or rank-5 shape | rejected by the type parser before the operation is built |

**Constant folding.** Because `TensorType` implements `ShapedType`, a `DenseElementsAttr`
can carry the dialect type directly, so folding is type-preserving and lives in the
canonicalizer:

```
tgvc.add (const 1 2 3 4), (const 5 6 7 8)  ->  tgvc.constant 6 8 10 12
tgvc.mul (const 1 2 3 4), (const 5 6 7 8)  ->  tgvc.constant 5 12 21 32
tgvc.relu (const -1.5 0 2.5 -0)            ->  tgvc.constant 0 0 2.5 0
```

`RELU` maps negative values to positive zero and leaves `-0.0` as zero, matching the
`max(x, 0)` definition in [SCOPE.md](SCOPE.md). Folding is asserted on the resulting
numbers, not on printed text, so a printing change cannot hide a folding bug.

### Matrix, reshape and transpose

```mlir
%c = tgvc.matmul %a, %b : !tgvc.tensor<2x3xf32>, !tgvc.tensor<3x2xf32> -> !tgvc.tensor<2x2xf32>
%flat = tgvc.reshape %a : !tgvc.tensor<2x2xf32> -> !tgvc.tensor<4xf32>
%t = tgvc.transpose %a {perm = array<i64: 1, 0>} : !tgvc.tensor<2x3xf32> -> !tgvc.tensor<3x2xf32>
```

These three print both sides of the arrow, because their result type is a *computed*
shape rather than a copy of their operand's. The verifiers check the computation:

| Operation | Rule | Rejection |
|---|---|---|
| `matmul` | rank 2 on both operands, `lhs[1] == rhs[0]`, result `lhs[0] x rhs[1]` | `inner dimensions disagree: lhs is 2x2 and rhs is 3x2` |
| `reshape` | identical element counts, identical element type | `reshape must preserve the element count: 4 elements become 5` |
| `transpose` | the permutation names every dimension exactly once and is in range | `the permutation must name every dimension: rank is 2 but the permutation has 1 entries` |

The `-1` sentinel is a *frontend* convenience: the JSON importer resolves it before the IR
is built, so the dialect only ever sees complete static shapes.

### One implementation of each rule

The rules above live in `include/TGVC/Dialect/Inference.h` as
`checkIdenticalShapes`, `checkMatMulShape`, `checkReshapeShape` and
`checkTransposeShape`, and the operation verifiers call them. A rule therefore exists once:
a bug is fixed in one function, its unit test (`tests/dialect/inference_test.cpp`) covers
every verifier that uses it, and the diagnostic text is written next to the check instead
of at three call sites.

### The dialect cannot drift from the frozen matrix

`tests/dialect/conformance_test.cpp` reads `schemas/tgvc-operators-v1.json` at test time
and compares it with the dialect: the set of registered `tgvc.*` operations must equal the
set in the matrix, and every operator's operand and result counts must match the declared
arity. Adding an operation without a matrix record, or a matrix record without an
operation, fails the suite — which is the executable half of the "support matrix and
implementation stay synchronised" requirement.

## What is deliberately absent

| Absent | Arrives with |
|---|---|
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
