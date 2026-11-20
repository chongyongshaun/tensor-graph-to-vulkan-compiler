// A module in the canonical form the JSON frontend will produce: constants,
// elementwise arithmetic and a clamp, all on statically shaped tensors.
module {
  %a = tgvc.constant dense<[[1.0, 2.0], [3.0, 4.0]]> : !tgvc.tensor<2x2xf32>
  %b = tgvc.constant dense<[[5.0, 6.0], [7.0, 8.0]]> : !tgvc.tensor<2x2xf32>
  %sum = tgvc.add %a, %b : !tgvc.tensor<2x2xf32>
  %product = tgvc.mul %sum, %a : !tgvc.tensor<2x2xf32>
  %clamped = tgvc.relu %product : !tgvc.tensor<2x2xf32>
}
