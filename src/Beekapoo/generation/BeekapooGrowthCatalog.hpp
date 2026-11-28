#pragma once
// Frozen pre-definition Grow policy. Intentionally independent of generation
// JSON.
#include "Beekapoo/generation/BeekapooPatchCatalog.hpp"
namespace beekapoo_growth {
using namespace beekapoo_patch;
// Existing Grow port rules, preserved when generation moved to runtime JSON.
// clang-format off
inline const std::map<std::pair<std::string, std::string>, Spec>& portLibrary() {
  static const std::map<std::pair<std::string, std::string>, Spec> rules = {
    {{"Fundamental", "ADSR"}, {"ADSR", {{0, {}, {}}, {1, {}, {}}, {2, {}, {}}, {3, {}, {}}, {5, {}, {}}}, {{0, {{{4}}}, 0}}, {}, {}, {{0, {}, {}}, {1, {}, {}}, {2, {}, {}}, {3, {}, {}}, {4, {}, {}}, {5, {}, {}}}}},
    {{"Fundamental", "Delay"}, {"Delay", {{0, {}, {}}, {1, {}, {}}, {2, {}, {}}, {3, {}, {}}, {5, {}, {}}}, {{0, {{{4}}}, 0}}, {}, {}, {{0, {}, {}}, {1, {}, {}}, {2, {}, {}}, {3, {}, {}}, {4, {}, {}}, {5, {}, {}}}}},
    {{"Fundamental", "LFO"}, {"LFO", {{0, {}, {}}, {2, {}, {}}, {3, {}, {{{3}}}}, {4, {}, {}}}, {{0, {}, 0}, {1, {}, 0}, {2, {}, 0}, {3, {}, 0}}, {}, {}, {{0, {}, {}}, {2, {}, {}}, {3, {}, {{{3}}}}, {4, {}, {}}}}},
    {{"Fundamental", "Noise"}, {"Noise", {}, {{0, {}, 0}, {1, {}, 0}, {2, {}, 0}}, {}, {}, {}}},
    {{"Fundamental", "VCA-1"}, {"VCA-1", {{0, {}, {}}}, {{0, {{{1}}}, 0}}, {}, {}, {{0, {}, {}}, {1, {}, {}}}}},
    {{"Fundamental", "VCF"}, {"VCF", {{0, {}, {}}, {1, {}, {}}, {2, {}, {}}}, {{0, {{{3}}}, 0}, {1, {{{3}}}, 0}}, {}, {}, {{0, {}, {}}, {1, {}, {}}, {2, {}, {}}, {3, {}, {}}}}},
    {{"Fundamental", "VCMixer"}, {"VCMixer", {{0, {}, {{{0}}}}, {5, {{{1}}}, {{{0, 1}}}}, {6, {{{2}}}, {{{0, 2}}}}, {7, {{{3}}}, {{{0, 3}}}}, {8, {{{4}}}, {{{0, 4}}}}}, {{0, {{{1, 2, 3, 4}}}, 1}, {1, {{{1}}}, 0}, {2, {{{2}}}, 0}, {3, {{{3}}}, 0}, {4, {{{4}}}, 0}}, {}, {}, {{0, {}, {{{0}}}}, {1, {}, {}}, {2, {}, {}}, {3, {}, {}}, {4, {}, {}}, {5, {{{1}}}, {{{0, 1}}}}, {6, {{{2}}}, {{{0, 2}}}}, {7, {{{3}}}, {{{0, 3}}}}, {8, {{{4}}}, {{{0, 4}}}}}}},
    {{"Fundamental", "VCO"}, {"VCO", {{0, {}, {}}, {1, {}, {}}, {2, {}, {}}, {3, {}, {{{3}}}}}, {{0, {}, 0}, {1, {}, 0}, {2, {}, 0}, {3, {}, 0}}, {}, {}, {{0, {}, {}}, {1, {}, {}}, {2, {}, {}}, {3, {}, {{{3}}}}}}},
  };
  return rules;
}
// clang-format on

inline const std::vector<Spec>& library() {
  static const std::vector<Spec> specs = [] {
    std::vector<Spec> result;
    auto add = [&](const char* slug, std::vector<Control> parameters,
                   std::vector<Range> initial) {
      Spec s = portLibrary().at({"Fundamental", slug});
      s.parameters = std::move(parameters);
      s.initial = std::move(initial);
      result.push_back(std::move(s));
    };
    add("VCO", {2, {5, {}, {{{3}}}}},
        {{2, -24, 12},
         Range::modulation(4),
         {5, .25f, .75f},
         Range::modulation(6)});
    add("LFO", {2, {5, {}, {{{3}}}}},
        {{2, -3, 2},
         Range::modulation(3),
         {5, .3f, .7f},
         Range::modulation(6)});
    add("Noise", {}, {});
    add("VCF", {0, 2},
        {{0, .45f, .8f},
         {2, .05f, .4f},
         Range::modulation(3),
         Range::modulation(5),
         Range::modulation(6)});
    add("VCA-1", {0}, {{0, .5f, .85f}});
    add("Delay", {0, 1, 3},
        {{0, .45f, .75f},
         {1, .1f, .45f},
         {3, .2f, .55f},
         Range::modulation(4),
         Range::modulation(5),
         Range::modulation(6),
         Range::modulation(7)});
    add("ADSR", {0, 1, 2, 3},
        {{0, .15f, .45f},
         {1, .2f, .5f},
         {2, .3f, .8f},
         {3, .2f, .6f},
         Range::modulation(4),
         Range::modulation(5),
         Range::modulation(6),
         Range::modulation(7)});
    add("VCMixer",
        {{0, {}, {{{0}}}},
         {1, {{{1}}}, {{{0, 1}}}},
         {2, {{{2}}}, {{{0, 2}}}},
         {3, {{{3}}}, {{{0, 3}}}},
         {4, {{{4}}}, {{{0, 4}}}}},
        {{0, .6f, 1}, {1, .7f, 1}, {2, .7f, 1}, {3, .7f, 1}, {4, .7f, 1}});
    return result;
  }();
  return specs;
}
}  // namespace beekapoo_growth
