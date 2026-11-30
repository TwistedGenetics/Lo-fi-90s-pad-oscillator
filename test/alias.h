// Alias measurement (as Paula's Revenge's testAuditBandLimited): Goertzel over a Blackman
// window; the worst folded harmonic in dBc relative to the fundamental.
//   high notes (f >= 800 Hz): harmonics k = 20..60, fold points 30 Hz..20 kHz, skipped if
//   within 40 Hz of a harmonic (can't tell them apart);
//   lower notes: every harmonic between fs/2 and 2 fs, guard min(40 Hz, f / 4).
// `fs` lists the oscillators' fundamentals (detuned pairs: both), the first is the reference.
#pragma once
#include <cmath>
#include <vector>
#include <algorithm>

namespace alias {
static double level(const std::vector<float> &x, double f, double rate) {
  const size_t n = x.size();
  const double w = 2.0 * M_PI * f / rate, c = 2.0 * std::cos(w);
  double s1 = 0, s2 = 0, wsum = 0;
  for (size_t i = 0; i < n; ++i) {
    const double a = 2.0 * M_PI * (double)i / (double)(n - 1);
    const double win = 0.42 - 0.5 * std::cos(a) + 0.08 * std::cos(2 * a);
    wsum += win;
    const double s0 = x[i] * win + c * s1 - s2;
    s2 = s1;
    s1 = s0;
  }
  return std::sqrt(std::max(0.0, s1 * s1 + s2 * s2 - c * s1 * s2)) * 2.0 / wsum;
}
// the strongest line within +-span of f0 (relative)
static double findFund(const std::vector<float> &x, double f0, double rate, double *lvl = nullptr, double span = 0.015) {
  double best = 0, f = f0;
  const double step = std::min(f0 * 0.0002, 0.1 * rate / (double)x.size());
  for (double g = f0 * (1 - span); g <= f0 * (1 + span); g += step) {
    const double l = level(x, g, rate);
    if (l > best) { best = l; f = g; }
  }
  if (lvl) *lvl = best;
  return f;
}
static double worstFold(const std::vector<float> &x, const std::vector<double> &fs, double rate) {
  const double ref = level(x, fs[0], rate);
  const double f = fs[0];
  int kLo = 20, kHi = 60;
  double guard = 40;
  if (f < 800) { kLo = (int)(0.5 * rate / f) + 1; kHi = (int)(2.0 * rate / f); guard = std::min(40.0, 0.25 * f); }
  double worst = 0;
  for (double fo : fs)
    for (int k = kLo; k <= kHi; ++k) {
      double a = std::fmod(k * fo, rate);
      if (a > rate * 0.5) a = rate - a;
      if (a < 30 || a > 20000) continue;
      bool near = false;
      for (double fh : fs) {
        const double h = a / fh;
        if (std::abs(h - std::round(h)) * fh < guard) near = true;
      }
      if (near) continue;
      worst = std::max(worst, level(x, a, rate));
    }
  return 20.0 * std::log10(worst / ref + 1e-12);
}
}  // namespace alias
