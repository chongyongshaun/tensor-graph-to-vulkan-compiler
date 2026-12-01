#include "TGVC/Frontend/SupportReport.h"

namespace tgvc::frontend {

std::string supportReport() {
  return "TGVC operator support (matrix mvp-1, schema 1.0.0, frozen)\n"
         "dtype: float32\n"
         "ranks: 1..4 (MatMul: 2)\n"
         "shapes: static positive integer literals, at most 16777216 elements\n"
         "rejections: unsupported_operator unsupported_dtype unsupported_rank "
         "dynamic_dimension unsupported_attribute malformed_graph\n"
         "operators:\n"
         "  Constant  arity 0  shape from attributes, float32 literal\n"
         "  Add       arity 2  identical shapes\n"
         "  Mul       arity 2  identical shapes\n"
         "  ReLU      arity 1  same shape as input\n"
         "  MatMul    arity 2  rank 2, inner dimensions equal\n"
         "  Reshape   arity 1  element count preserved, at most one inferred dimension\n"
         "  Transpose arity 1  complete unique permutation\n";
}

} // namespace tgvc::frontend
