# Diagnostic catalog

The initial catalog of the graph frontend. Every rejected graph reports one of the six
codes below; the code, the graph name and the offending field are printed in a stable
`<code>: <graph>: <field>: <message>` shape, and the tool exits with status 1.

| Code | Means | Example message |
|---|---|---|
| `unsupported_operator` | The node names an operator outside the frozen matrix | `unsupported_operator: add_2x2: ops[0].op: operator "Conv" is outside the frozen matrix` |
| `unsupported_dtype` | A tensor or constant literal is not `float32` | `unsupported_dtype: add_2x2: inputs.a.dtype: dtype "float16" is not supported` |
| `unsupported_rank` | A tensor has rank 0 or rank above 4; MatMul operands must be rank 2 | `unsupported_rank: add_2x2: inputs.a.shape: rank 5 exceeds the frozen maximum of 4` |
| `dynamic_dimension` | A dimension is `null` or a string instead of a positive integer | `dynamic_dimension: add_2x2: inputs.a.shape[0]: dimension must be a static positive integer` |
| `unsupported_attribute` | An attribute is outside the operator's frozen set | `unsupported_attribute: add_2x2: ops[0].axis: attribute "axis" is not supported by "Add"` |
| `malformed_graph` | The graph shape is invalid: wrong version, missing or unknown input, duplicate output, arity mismatch, broadcasting attempt, element-count mismatch, bad permutation, invalid JSON | `malformed_graph: add_2x2: ops[0].inputs: operands have shapes [2, 2] and [2, 3]; elementwise broadcasting is outside the frozen matrix` |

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
