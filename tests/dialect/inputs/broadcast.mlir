// 2x2 + 2x3 must be rejected: the frozen matrix has no broadcasting.
module {
  %a = tgvc.constant dense<[[1.0, 2.0], [3.0, 4.0]]> : !tgvc.tensor<2x2xf32>
  %b = tgvc.constant dense<[[1.0, 2.0, 3.0], [4.0, 5.0, 6.0]]> : !tgvc.tensor<2x3xf32>
  %sum = "tgvc.add"(%a, %b) : (!tgvc.tensor<2x2xf32>, !tgvc.tensor<2x3xf32>) -> !tgvc.tensor<2x2xf32>
}
