#include "TGVC/Frontend/Diagnostics.h"
#include "TGVC/Frontend/GraphImporter.h"
#include "support/golden.hpp"

#include "mlir/IR/MLIRContext.h"

#include <gtest/gtest.h>

#include <array>
#include <fstream>
#include <sstream>
#include <string>

namespace {

using namespace tgvc::frontend;

struct NegativeCase {
  const char* name;
  DiagnosticCode code;
  const char* fixture;
};

constexpr std::array<NegativeCase, 6> kNegativeCases{{
    {"unsupported_operator", DiagnosticCode::UnsupportedOperator,
     "tests/frontend/inputs/negative/unsupported_operator.json"},
    {"unsupported_dtype", DiagnosticCode::UnsupportedDtype,
     "tests/frontend/inputs/negative/unsupported_dtype.json"},
    {"unsupported_rank", DiagnosticCode::UnsupportedRank,
     "tests/frontend/inputs/negative/unsupported_rank.json"},
    {"dynamic_dimension", DiagnosticCode::DynamicDimension,
     "tests/frontend/inputs/negative/dynamic_dimension.json"},
    {"unsupported_attribute", DiagnosticCode::UnsupportedAttribute,
     "tests/frontend/inputs/negative/unsupported_attribute.json"},
    {"malformed_graph", DiagnosticCode::MalformedGraph,
     "tests/frontend/inputs/negative/malformed_graph.json"},
}};

std::string readFixture(const std::string& relative) {
  std::ifstream file(std::string(TGVC_SOURCE_ROOT) + "/" + relative);
  std::stringstream buffer;
  buffer << file.rdbuf();
  return buffer.str();
}

TEST(DiagnosticsTest, NegativeModelsProduceCataloguedDiagnostics) {
  mlir::MLIRContext context;
  for (const NegativeCase& negative : kNegativeCases) {
    const ImportResult result = importGraphJson(readFixture(negative.fixture), &context);
    EXPECT_FALSE(result) << negative.name;
    EXPECT_EQ(result.module.get(), nullptr) << negative.name;
    const std::string code(diagnosticCodeName(negative.code));
    EXPECT_EQ(result.error.rfind(code + ":", 0), 0) << result.error;
    EXPECT_NE(result.error.find("negative_"), std::string::npos) << result.error;
    EXPECT_NE(result.error.find("(suggestion: "), std::string::npos) << result.error;
    tgvc::test::golden::ExpectGolden(std::string("diagnostic_") + negative.name,
                                     result.error + "\n");
  }
}

TEST(DiagnosticsTest, EveryCategoryHasAStableRemediation) {
  const std::array<DiagnosticCode, 6> codes{
      DiagnosticCode::UnsupportedOperator,  DiagnosticCode::UnsupportedDtype,
      DiagnosticCode::UnsupportedRank,      DiagnosticCode::DynamicDimension,
      DiagnosticCode::UnsupportedAttribute, DiagnosticCode::MalformedGraph,
  };
  std::string catalog;
  for (const DiagnosticCode code : codes) {
    const std::string name(diagnosticCodeName(code));
    const std::string remediation(diagnosticRemediation(code));
    EXPECT_FALSE(name.empty());
    EXPECT_FALSE(remediation.empty());
    const std::string line = formatGraphDiagnostic(code, "graph", "field", "message");
    EXPECT_EQ(line.rfind(name + ": graph: field: message (suggestion: ", 0), 0) << line;
    catalog += line;
    catalog += "\n";
  }
  tgvc::test::golden::ExpectGolden("diagnostic_catalog", catalog);
}

} // namespace
