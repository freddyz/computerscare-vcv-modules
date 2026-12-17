#include <cassert>

#include "MegaHorse/Rate.hpp"

int main() {
  using namespace megahorse;
  for (const auto& set : sets) {
    auto& rates = set.rates;
    int unity = set.unity;
    int rateCount = rates.size();
    assert(rates[unity].ticks == 1 && rates[unity].beats == 1);
    for (int i = 0; i < rateCount; ++i) {
      auto ratio = rates[i];
      assert(set.nearest(ratio) == i);
      auto inverse = rates[rateCount - 1 - i];
      assert(ratio.ticks == inverse.beats && ratio.beats == inverse.ticks);
      if (i)
        assert(rates[i - 1].ticks * ratio.beats <
               ratio.ticks * rates[i - 1].beats);
      RateClock clock;
      assert(!clock.process(false, .7, ratio, 0));
      int count = 0;
      const int samples = 960;
      for (int t = 0; t < samples * ratio.beats * 4; t++) {
        if (clock.process(t % samples == 0, double(t % samples) / samples,
                          ratio, t / samples)) {
          int expected =
              (count * samples * ratio.beats + ratio.ticks - 1) / ratio.ticks;
          assert(t == expected);
          count++;
        }
      }
      assert(count == 4 * ratio.ticks);
      for (int i = 0; i < samples; i++)
        assert(!clock.process(false, 1. + double(i) / samples, ratio, 4 * ratio.beats));
    }
  }
  // Dial in the two divisions on different beats, then reconnect a lane.
  RateClock half, quarter;
  for (int beat = 0; beat < 32; ++beat) {
    if (beat == 13) quarter = {};
    bool h = half.process(true, 0, {1, beat < 2 ? 1 : 2}, beat);
    bool q = quarter.process(true, 0, {1, beat < 3 ? 1 : 4}, beat);
    if (beat >= 3) {
      assert(h == (beat % 2 == 0));
      assert(q == (beat % 4 == 0));
      assert(!q || h);
    }
  }
  assert(sets[Basic].rates[sets[Basic].nearest({7, 3})].ticks == 2);
}
