#pragma once
#include <cmath>
#include <cstdint>
#include <string>
#include <vector>

namespace megahorse {
struct Ratio {
  int ticks, beats;
  std::string label() const {
    if (beats == 1) return "x" + std::to_string(ticks);
    if (ticks == 1) return "/" + std::to_string(beats);
    return std::to_string(ticks) + "/" + std::to_string(beats);
  }
};

struct RateSet {
  const char* name;
  std::vector<Ratio> rates;
  int unity;

  RateSet(const char* name, std::initializer_list<Ratio> faster)
      : name(name), unity(faster.size()) {
    for (auto it = faster.end(); it != faster.begin();) {
      --it;
      rates.push_back({it->beats, it->ticks});
    }
    rates.push_back({1, 1});
    rates.insert(rates.end(), faster.begin(), faster.end());
  }

  int nearest(Ratio speed) const {
    int best = unity;
    double distance = 100;
    for (int i = 0; i < int(rates.size()); ++i) {
      auto r = rates[i];
      // Log distance gives matching choices on both sides of unity.
      double d = std::abs(
          std::log(double(r.ticks * speed.beats) / (r.beats * speed.ticks)));
      if (d < distance) {
        distance = d;
        best = i;
      }
    }
    return best;
  }
};

enum { Basic, Integers, Primes, Ratios, Binary, Close };
static const RateSet sets[] = {
    {"Basic", {{2, 1}, {3, 1}, {4, 1}, {6, 1}, {8, 1}, {12, 1}, {16, 1}}},
    {"Integers",
     {{2, 1},
      {3, 1},
      {4, 1},
      {5, 1},
      {6, 1},
      {7, 1},
      {8, 1},
      {9, 1},
      {10, 1},
      {11, 1},
      {12, 1},
      {13, 1},
      {14, 1},
      {15, 1},
      {16, 1}}},
    {"Primes",
     {{2, 1},
      {3, 1},
      {5, 1},
      {7, 1},
      {11, 1},
      {13, 1},
      {17, 1},
      {19, 1},
      {23, 1},
      {29, 1},
      {31, 1}}},
    {"Ratios",
     {{5, 4},
      {4, 3},
      {3, 2},
      {5, 3},
      {2, 1},
      {7, 3},
      {5, 2},
      {8, 3},
      {3, 1},
      {10, 3},
      {7, 2},
      {11, 3},
      {4, 1},
      {5, 1},
      {6, 1},
      {8, 1},
      {12, 1},
      {16, 1}}},
    {"Binary", {{2, 1}, {4, 1}, {8, 1}, {16, 1}, {32, 1}, {64, 1}}},
    {"Close",
     {{65, 64},
      {33, 32},
      {17, 16},
      {9, 8},
      {8, 7},
      {7, 6},
      {6, 5},
      {5, 4},
      {4, 3},
      {3, 2}}}};
constexpr int setCount = sizeof(sets) / sizeof(sets[0]);

// Beat zero belongs to the clock source. Rejoin its grid on the next
// edge after a rate change, predicting only subdivisions within each beat.
struct RateClock {
  int next = 0;
  bool active = false;
  Ratio speed{0, 1};

  bool process(bool edge, double phase, Ratio ratio, uint64_t beatIndex) {
    if (edge) {
      int remainder = (beatIndex % ratio.beats) * ratio.ticks % ratio.beats;
      next = remainder ? ratio.beats - remainder : 0;
      speed = ratio;
      active = true;
    } else if (speed.ticks != ratio.ticks || speed.beats != ratio.beats) {
      active = false;
    }
    if (!active || next >= ratio.ticks || phase * ratio.ticks < next)
      return false;
    next += ratio.beats;
    return true;
  }
};
}  // namespace megahorse
