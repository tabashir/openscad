#pragma once

namespace Calc {
double lerp(double a, double b, double t);
// Number of decimals needed to write the value, at most maxDecimals.
int decimalsRequired(double value, int maxDecimals = 7);
}  // namespace Calc
