// Alias measurement for Dusty Pads: STRINGS, ANALOG and CHOIR (the saw /
// pulse timbres; ORGAN and GLASS are sines) on a held note at 48 kHz with
// the motion and the sampler off (GRIT 0, ENSEMBLE 0, DRIFT 0, TONE 0,
// RESAMPLE OFF, KEY TRACK OFF, HISS 0), worst folded harmonic in dBc (see
// alias.h), at high C (C6, 1046.5 Hz) and C4 (261.6 Hz). The band-limited
// timbres must stay below -90 dBc (CHOIR: -85, see below). Then the time for 8 voices on high notes
// (desktop, relative only).
//
// Build & run:  ./test/run.sh
#include <chrono>
#include <cmath>
#include <cstdio>
#include <vector>
#include "alias.h"
#include "dustypads.h"

using namespace dpads;

int main() {
  int bad = 0;
  struct T { const char *name; int timbre; bool check; };
  const T ts[] = {{"STRINGS", 0, true}, {"ANALOG", 256, true}, {"ORGAN", 512, false},
                  {"CHOIR", 768, true}, {"GLASS", 1023, false}};
  printf("== aliasing: worst folded harmonic, dBc (48 kHz, motion and sampler off) ==\n");
  for (const T &t : ts)
    for (float note : {84.f, 60.f}) {
      DustyPads1 e;
      e.init(0x1234567u);
      const int p[Params::kNumParams] = {t.timbre, 0, 0, 0, 0, 0, 0, 0};
      for (int i = 0; i < Params::kNumParams; ++i) e.setParam(i, p[i]);
      const double f = 440.0 * std::pow(2.0, (note - 69.0) / 12.0);
      e.setPitch(0, (float)(f / 48000.0));
      e.noteOn(0, true);
      const bool live[1] = {true};
      const int skip = 48000, len = 1 << 15;
      std::vector<float> x(skip + len);
      e.render(live, x.data(), (uint32_t)x.size());
      x.erase(x.begin(), x.begin() + skip);
      const double d = alias::worstFold(x, {alias::findFund(x, f, 48000)}, 48000);
      // (CHOIR is measured against its fundamental, which the fixed "ah"
      // formants leave ~15 dB under the 730-2440 Hz peaks: -85 dBc there)
      const bool ok = !t.check || d < (t.timbre == 768 ? -85.0 : -90.0);
      if (!ok) ++bad;
      printf("  %-7s note %3d (%7.1f Hz): %7.1f dBc  %s\n", t.name, (int)note, f, d, ok ? "ok" : "FAIL");
    }
  // DC: a naive ramp with minimum-phase steps sits slope x the steps' mean lag
  // off centre unless offset by it (kMinBlepDelay = the table's residual area
  // averaged over phases). The output is DC-blocked, so check the saw itself,
  // built exactly as the engine does (falling 1 - 2t + off, blepScan): at C7 it
  // must average ~0.
  {
    const float w = (float)(440.0 * std::pow(2.0, (96.0 - 69.0) / 12.0) / 48000.0);
    const float off = 2.f * kMinBlepDelay * w;
    float t = 0.123f, buf[64], blep[64 + kMinBlepTaps] = {};
    double m = 0, m0 = 0;
    const int blocks = 3000;
    for (int b = 0; b < blocks; ++b) {
      const float t0 = t;
      for (int s = 0; s < 64; ++s) {
        t += w;
        t = t >= 1.f ? t - 1.f : t;
        buf[s] = t;
      }
      blepScan(blep, 1, buf, t0, w, w, 1.f, 0.f, 64);
      for (int s = 0; s < 64; ++s) {
        const float y = 1.f - 2.f * buf[s] + blep[s];
        m += y + off;
        m0 += y;
      }
      for (int k = 0; k < kMinBlepTaps; ++k) blep[k] = blep[64 + k];
      for (int k = kMinBlepTaps; k < 64 + kMinBlepTaps; ++k) blep[k] = 0.f;
    }
    m /= blocks * 64.0;
    m0 /= blocks * 64.0;
    const bool ok = std::fabs(m) < 1e-3;
    if (!ok) ++bad;
    printf("== DC: band-limited saw at C7, mean %+.2e (%+.2e without the offset)  %s\n", m, m0, ok ? "ok" : "FAIL");
  }

  printf("== speed, 8 voices on high notes, ANALOG, ENSEMBLE 50 (desktop, relative only) ==\n");
  {
    DustyPads4 g[2];
    const bool live[4] = {true, true, true, true};
    for (auto &e : g) {
      e.init(0x1234567u);
      const int p[Params::kNumParams] = {256, 0, 50, 30, 0, 0, 0, 0};
      for (int i = 0; i < Params::kNumParams; ++i) e.setParam(i, p[i]);
      for (int j = 0; j < 4; ++j) {
        e.setPitch(j, 440.f * std::pow(2.f, (72.f + 3 * j - 69.f) / 12.f) / 48000.f);
        e.noteOn(j, true);
      }
    }
    v4f buf[64];
    const int blocks = 20000;
    const auto t0 = std::chrono::steady_clock::now();
    for (int b = 0; b < blocks; ++b) { g[0].render(live, buf, 64); g[1].render(live, buf, 64); }
    const double ns = std::chrono::duration<double, std::nano>(std::chrono::steady_clock::now() - t0).count();
    printf("  %.1f ns per sample\n", ns / (blocks * 64.0));
  }
  printf(bad ? "FAILED (%d)\n" : "aliasing ok\n", bad);
  return bad ? 1 : 0;
}
