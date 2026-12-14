# Diagnostic catalog

The initial catalog of the graph frontend. Every rejected graph reports one of the six
codes below; the code, the graph name and the offending field are printed in a stable
`<code>: <graph>: <field>: <message> (suggestion: <remediation>)` shape, and the tool exits
with status 1. The first four parts are stable for scripts; the suggestion is user-facing guidance
(also available programmatically via `diagnosticRemediation`).

| Code | Means | Example message |
|---|---|---|
| `unsupported_operator` | The node names an operator outside the frozen matrix | `unsupported_operator: add_2x2: ops[0].op: operator "Conv" is outside the frozen matrix` |
| `unsupported_dtype` | A tensor or constant literal is not `float32` | `unsupported_dtype: add_2x2: inputs.a.dtype: dtype "float16" is not supported` |
| `unsupported_rank` | A tensor has rank 0 or rank above 4; MatMul operands must be rank 2 | `unsupported_rank: add_2x2: inputs.a.shape: rank 5 exceeds the frozen maximum of 4` |
| `dynamic_dimension` | A dimension is `null` or a string instead of a positive integer | `dynamic_dimension: add_2x2: inputs.a.shape[0]: dimension must be a static positive integer` |
| `unsupported_attribute` | An attribute is outside the operator's frozen set | `unsupported_attribute: add_2x2: ops[0].axis: attribute "axis" is not supported by "Add"` |
| `malformed_graph` | The graph shape is invalid: wrong version, missing or unknown input, duplicate output, arity mismatch, broadcasting attempt, element-count mismatch, bad permutation, invalid JSON | `malformed_graph: add_2x2: ops[0].inputs: operands have shapes [2, 2] and [2, 3]; elementwise broadcasting is outside the frozen matrix` |

## Suggested remediation

Each category carries one fixed remediation sentence, so a failure says what to change rather
than only what was wrong. The exact strings are frozen by
[tests/golden/diagnostic_catalog.golden](../tests/golden/diagnostic_catalog.golden).

| Code | Suggestion |
|---|---|
| `unsupported_operator` | use one of Constant, Add, Mul, ReLU, MatMul, Reshape or Transpose, or move this node outside the compiled region |
| `unsupported_dtype` | convert the tensor or literal to float32; no other dtype is supported |
| `unsupported_rank` | use a tensor of rank 1 to 4; MatMul operands must be rank 2 |
| `dynamic_dimension` | replace the dimension with a positive integer literal, or compile one specialized graph per fixed shape |
| `unsupported_attribute` | remove the attribute or express the operation using only the fields in schemas/tgvc-graph-v1.json |
| `malformed_graph` | fix the field named above so the document matches schemas/tgvc-graph-v1.json |

## Negative model suite

[tests/frontend/inputs/negative/](../tests/frontend/inputs/negative/) holds one rejected graph per
category. Each is imported by `tgvc-frontend-tests`, and the exact diagnostic text is compared
against a reviewed golden file under [tests/golden/](../tests/golden/) (`diagnostic_<case>.golden`).
The suite also checks that a rejected graph produces no MLIR module, and
`frontend.negative_models_never_create_artifacts` runs `tgvc-run` over every negative fixture to
confirm it fails before writing `main.spv` or `manifest.json`. Unsupported input therefore never
reaches code generation.

To review a diagnostic change, update the goldens explicitly and read the diff:

```
scripts/update_goldens.sh
```

## Rules

- The code identifies the category, the graph name identifies the document, and the field
  path locates the object inside it (`inputs.a.shape[0]`, `ops[0].inputs[1]`, ...).
- A rejected graph never reaches the dialect: the importer validates the whole document
  before building MLIR.
- The categories are frozen by [SCOPE.md](SCOPE.md) and checked against
  `schemas/tgvc-operators-v1.json` by the frontend test suite.

## Reproducing a diagnostic

```
tgvc-opt --import-json path/to/graph.json
tgvc-opt path/to/graph.json --dump-shapes
tgvc-opt --support-report
```
