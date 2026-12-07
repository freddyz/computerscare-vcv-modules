#pragma once
#include <array>

namespace beekapoo {
// Fixed presentation order, independent of CV channel and parameter IDs.
enum StripControl {
  WiggleExposed,
  WiggleAll,
  RandomExposed,
  RandomAll,
  NewSubpatch,
  GrowSubpatch,
  WiggleRange,
  WiggleProbability,
  RandomRange,
  RandomProbability,
  ClockEnabled,
  AdvanceStep,
  ResetStep,
  SaveNewStep,
  UpdateStep,
  RecallStep,
  DeleteStep,
  StripControlCount
};
static constexpr std::array<int, StripControlCount> controlStripOrder = {
    {WiggleExposed, WiggleAll, RandomExposed, RandomAll, NewSubpatch,
     ClockEnabled, AdvanceStep, ResetStep, WiggleRange, WiggleProbability,
     RandomRange, RandomProbability, GrowSubpatch, SaveNewStep, UpdateStep,
     RecallStep, DeleteStep}};
}  // namespace beekapoo
