// The support matrix and the dialect must not drift apart.
//
// `schemas/tgvc-operators-v1.json` is the frozen contract, and this test reads
// it: every operator it declares has to exist in the dialect with the declared
// arity, and the dialect must not grow an operator the matrix does not know
// about. TF-015 owns keeping the two in sync; this is the executable half.
#include "TGVC/Dialect/TGVC.h"
#include "TGVC/Dialect/TGVCOps.h"
#include "TGVC/Dialect/TGVCTypes.h"

#include "mlir/IR/BuiltinOps.h"
#include "mlir/IR/MLIRContext.h"
#include "mlir/IR/Operation.h"
#include "mlir/Parser/Parser.h"
#include "nlohmann/json.hpp"
#include "llvm/ADT/StringRef.h"
#include "gtest/gtest.h"

#include <fstream>
#include <map>
#include <set>
#include <string>

namespace tgvc {
namespace {

using Json = nlohmann::json;

class ConformanceTest : public ::testing::Test {
protected:
  ConformanceTest() : context_(mlir::MLIRContext::Threading::DISABLED) {
    context_.getOrLoadDialect<TGVCDialect>();
  }

  static Json Matrix() {
    const std::string path = std::string(TGVC_SOURCE_ROOT) + "/schemas/tgvc-operators-v1.json";
    std::ifstream stream(path);
    EXPECT_TRUE(stream.good()) << "cannot read " << path;
    return Json::parse(stream);
  }

  // A minimal but valid module per operator, used to count actual operands and
  // results. The op has to construct and verify for its arity to be meaningful.
  static std::string Fixture(const std::string& name) {
    if (name == "Constant") {
      return R"mlir(
module {
  %c = tgvc.constant dense<[[1.0, 2.0]]> : !tgvc.tensor<1x2xf32>
}
)mlir";
    }
    if (name == "ReLU") {
      return R"mlir(
module {
  %a = tgvc.constant dense<[[1.0, 2.0]]> : !tgvc.tensor<1x2xf32>
  %r = tgvc.relu %a : !tgvc.tensor<1x2xf32>
}
)mlir";
    }
    if (name == "Reshape") {
      return R"mlir(
module {
  %a = tgvc.constant dense<[[1.0, 2.0], [3.0, 4.0]]> : !tgvc.tensor<2x2xf32>
  %r = tgvc.reshape %a : !tgvc.tensor<2x2xf32> -> !tgvc.tensor<4xf32>
}
)mlir";
    }
    if (name == "Transpose") {
      return R"mlir(
module {
  %a = tgvc.constant dense<[[1.0, 2.0], [3.0, 4.0]]> : !tgvc.tensor<2x2xf32>
  %r = tgvc.transpose %a {perm = array<i64: 1, 0>} : !tgvc.tensor<2x2xf32> -> !tgvc.tensor<2x2xf32>
}
)mlir";
    }
    if (name == "MatMul") {
      return R"mlir(
module {
  %a = tgvc.constant dense<[[1.0, 2.0], [3.0, 4.0]]> : !tgvc.tensor<2x2xf32>
  %b = tgvc.constant dense<[[1.0, 2.0], [3.0, 4.0]]> : !tgvc.tensor<2x2xf32>
  %r = tgvc.matmul %a, %b : !tgvc.tensor<2x2xf32>, !tgvc.tensor<2x2xf32> -> !tgvc.tensor<2x2xf32>
}
)mlir";
    }
    if (name == "Add" || name == "Mul") {
      const std::string op = name == "Add" ? "add" : "mul";
      return R"mlir(
module {
  %a = tgvc.constant dense<[[1.0, 2.0]]> : !tgvc.tensor<1x2xf32>
  %b = tgvc.constant dense<[[3.0, 4.0]]> : !tgvc.tensor<1x2xf32>
  %r = tgvc.)mlir" +
             op + R"mlir( %a, %b : !tgvc.tensor<1x2xf32>
}
)mlir";
    }
    return {};
  }

  std::string Mnemonic(const std::string& operatorName) {
    std::string lower = operatorName;
    for (auto& character : lower) {
      character = static_cast<char>(std::tolower(static_cast<unsigned char>(character)));
    }
    return lower;
  }

  mlir::MLIRContext context_;
};

TEST_F(ConformanceTest, TheDialectImplementsExactlyTheFrozenMatrix) {
  const Json matrix = Matrix();
  std::set<std::string> declared;
  for (const auto& record : matrix.at("operators")) {
    declared.insert(Mnemonic(record.at("name").get<std::string>()));
  }

  std::set<std::string> implemented;
  for (const auto& registered : context_.getRegisteredOperations()) {
    const llvm::StringRef name = registered.getStringRef();
    if (name.starts_with("tgvc.")) {
      implemented.insert(name.drop_front(5).str());
    }
  }

  EXPECT_EQ(declared, implemented)
      << "the matrix and the dialect disagree about which operators exist";
}

TEST_F(ConformanceTest, EveryOperatorHasTheDeclaredArity) {
  const Json matrix = Matrix();
  for (const auto& record : matrix.at("operators")) {
    const std::string name = record.at("name").get<std::string>();
    const auto inputs = record.at("arity").at("inputs").get<int>();
    const auto outputs = record.at("arity").at("outputs").get<int>();

    const std::string source = Fixture(name);
    ASSERT_FALSE(source.empty()) << "no fixture for " << name;
    auto module = mlir::parseSourceString<mlir::ModuleOp>(source, mlir::ParserConfig(&context_));
    ASSERT_TRUE(module) << name << ": the fixture does not parse";

    const std::string qualified = "tgvc." + Mnemonic(name);
    int matched = 0;
    module->walk([&](mlir::Operation* operation) {
      if (operation->getName().getStringRef() == qualified) {
        ++matched;
        EXPECT_EQ(operation->getNumOperands(), inputs)
            << name << " declares " << inputs << " inputs";
        EXPECT_EQ(operation->getNumResults(), outputs)
            << name << " declares " << outputs << " outputs";
      }
    });
    EXPECT_GE(matched, 1) << "no " << qualified << " in its own fixture";
  }
}

} // namespace
} // namespace tgvc
