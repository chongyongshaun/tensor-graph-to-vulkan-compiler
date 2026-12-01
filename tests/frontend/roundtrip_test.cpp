#include "TGVC/Dialect/TGVC.h"
#include "TGVC/Frontend/GraphImporter.h"
#include "TGVC/Frontend/SupportReport.h"

#include "mlir/Dialect/Func/IR/FuncOps.h"
#include "mlir/IR/BuiltinOps.h"
#include "mlir/IR/MLIRContext.h"
#include "mlir/IR/Verifier.h"
#include "mlir/Parser/Parser.h"
#include "llvm/Support/raw_ostream.h"

#include "nlohmann/json.hpp"

#include <gtest/gtest.h>

#include <fstream>
#include <sstream>
#include <string>

namespace {

using namespace tgvc::frontend;

std::string readFixture(const std::string& relative) {
  std::ifstream file(std::string(TGVC_SOURCE_ROOT) + "/" + relative);
  std::stringstream buffer;
  buffer << file.rdbuf();
  return buffer.str();
}

std::string printModule(mlir::ModuleOp module) {
  std::string text;
  llvm::raw_string_ostream stream(text);
  module.print(stream);
  stream.flush();
  return text;
}

class RoundTripTest : public ::testing::Test {
protected:
  RoundTripTest() {
    context.loadDialect<tgvc::TGVCDialect>();
    context.loadDialect<mlir::func::FuncDialect>();
  }

  mlir::MLIRContext context;
};

void expectRoundTrip(mlir::MLIRContext& context, const std::string& json) {
  ImportResult imported = importGraphJson(json, &context);
  ASSERT_TRUE(imported) << imported.error;
  const std::string text = printModule(*imported.module);

  auto reparsed = mlir::parseSourceString<mlir::ModuleOp>(text, &context);
  ASSERT_TRUE(reparsed.get() != nullptr) << text;
  EXPECT_TRUE(mlir::succeeded(mlir::verify(*reparsed))) << text;
  EXPECT_EQ(printModule(*reparsed), text);
}

TEST_F(RoundTripTest, AddGraphRoundTripsThroughText) {
  const std::string json = readFixture("tests/fixtures/add_2x2.json");
  expectRoundTrip(context, json);
  ImportResult imported = importGraphJson(json, &context);
  ASSERT_TRUE(imported) << imported.error;
  EXPECT_TRUE(printModule(*imported.module).find("tgvc.add") != std::string::npos);
}

TEST_F(RoundTripTest, AllOperatorsRoundTripThroughText) {
  expectRoundTrip(context, readFixture("tests/frontend/inputs/all_operators.json"));
}

TEST_F(RoundTripTest, SupportReportMatchesFrozenMatrix) {
  const nlohmann::json schema =
      nlohmann::json::parse(readFixture("schemas/tgvc-operators-v1.json"));
  const std::string report = supportReport();

  for (const auto& rejection : schema.at("rejection_taxonomy")) {
    const std::string reason = rejection.at("reason").get<std::string>();
    EXPECT_TRUE(report.find(reason) != std::string::npos) << reason;
  }
  for (const auto& entry : schema.at("operators")) {
    const std::string name = entry.at("name").get<std::string>();
    EXPECT_TRUE(report.find(name) != std::string::npos) << name;
  }
}

} // namespace
