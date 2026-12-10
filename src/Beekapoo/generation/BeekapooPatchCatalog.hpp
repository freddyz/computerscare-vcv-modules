#pragma once
#include <algorithm>
#include <cmath>
#include <functional>
#include <map>
#include <set>
#include <string>
#include <vector>

// Rack-independent generation data. Port dependencies come from the
// per-manufacturer JSON, including parameter eligibility and initial values.
namespace beekapoo_patch {
struct Requirement {
  // All groups must be satisfied. Within a group, any one input is enough.
  std::vector<int> anyOf;
};
struct Output {
  int port;
  std::vector<Requirement> requirements;
  int priority;
  std::vector<int> exposeParameters;
  // Optional JSON preferences (0..1000, default 1). Zero disables that use.
  // Strong modulation preference also reduces selection as a serial processor.
  int exposeWeight = 1, modulationWeight = 1;
  Output(int port, std::vector<Requirement> requirements, int priority = 0,
         std::vector<int> exposeParameters = {}, int exposeWeight = 1,
         int modulationWeight = 1)
      : port(port),
        requirements(requirements),
        priority(priority),
        exposeParameters(std::move(exposeParameters)),
        exposeWeight(exposeWeight),
        modulationWeight(modulationWeight) {}
};
struct Range {
  int param;
  float low, high;
  bool randomPolarity;
  Range(int param, float low, float high, bool randomPolarity = false)
      : param(param), low(low), high(high), randomPolarity(randomPolarity) {}
  static Range modulation(int param) { return {param, .6f, 1.f, true}; }
  std::vector<std::pair<float, float>> ranges;
  std::vector<float> choices;
  std::vector<Requirement> requiresInputs, requiresOutputs;
  // A single random draw chooses an equally weighted band and a value in it.
  float sample(float uniform) const {
    uniform = std::max(0.f, std::min(.99999994f, uniform));
    if (!choices.empty()) return choices[size_t(uniform * choices.size())];
    if (!ranges.empty()) {
      float position = uniform * ranges.size();
      size_t index = size_t(position);
      return ranges[index].first +
             (position - index) * (ranges[index].second - ranges[index].first);
    }
    bool negative = randomPolarity && uniform < .5f;
    if (randomPolarity) uniform = 2.f * uniform - (negative ? 0.f : 1.f);
    float value = low + uniform * (high - low);
    return negative ? -value : value;
  }
};
struct Control {
  int id;
  std::vector<Requirement> prerequisites;
  std::vector<Requirement> affectedOutputs;
  // Preference for optional return cables; zero leaves this input out of that
  // pass without prohibiting ordinary modulation or required connections.
  int feedbackWeight = 1;
  Control(int id, std::vector<Requirement> prerequisites = {},
          std::vector<Requirement> outputs = {}, int feedbackWeight = 1)
      : id(id),
        prerequisites(prerequisites),
        affectedOutputs(outputs),
        feedbackWeight(feedbackWeight) {}
};
// Required input groups are ANDed; each group's input choices are ORed.
// affectedOutputs uses the same AND-of-OR groups for used outputs.
// Empty lists impose no restriction. Control IDs refer to the enclosing
// modulationInputs or parameters field, not to Rack objects.
template <class InputConnected, class OutputUsed>
inline bool controlUseful(const Control& control, InputConnected inputConnected,
                          OutputUsed outputUsed) {
  for (const auto& requirement : control.prerequisites) {
    bool met = false;
    for (int input : requirement.anyOf) met |= inputConnected(input);
    if (!met) return false;
  }
  for (const auto& group : control.affectedOutputs) {
    bool met = false;
    for (int output : group.anyOf) met |= outputUsed(output);
    if (!met) return false;
  }
  return true;
}
struct Channel {
  std::vector<int> inputs, outputs, parameters;
};
struct DataMask {
  std::string key;
  int size, minEnabled, maxEnabled;
};
struct Spec {
  std::string slug;
  std::vector<Control> modulationInputs;
  std::vector<Output> outputs;
  std::vector<Control> parameters;
  std::vector<Range> initial;
  std::vector<Control> inputRules;
  std::string initialData;
  bool explicitParameters = false;
  bool randomGeneration = true;
  std::vector<Channel> channels;
  // Groups of inputs that prefer distinct source output jacks, when possible.
  std::vector<std::vector<int>> preferDifferentSources;
  std::vector<DataMask> initialMasks;
  Spec(std::string slug = {}, std::vector<Control> inputs = {},
       std::vector<Output> outputs = {}, std::vector<Control> parameters = {},
       std::vector<Range> initial = {}, std::vector<Control> inputRules = {})
      : slug(std::move(slug)),
        modulationInputs(std::move(inputs)),
        outputs(std::move(outputs)),
        parameters(std::move(parameters)),
        initial(std::move(initial)),
        inputRules(std::move(inputRules)) {}
};

// Input rules inherit the requirements of the outputs they affect. This is
// why Delay CV does not need to repeat OUT's dependency on IN in the JSON.
template <class InputConnected, class OutputUsed>
inline bool portUseful(const Spec& spec, const Control& control,
                       InputConnected inputConnected, OutputUsed outputUsed) {
  std::set<int> active;
  std::function<bool(int)> readyInput = [&](int id) {
    if (!inputConnected(id) || !active.insert(id).second) return false;
    bool ready = true;
    for (const auto& input : spec.inputRules)
      if (input.id == id) ready &= controlUseful(input, readyInput, outputUsed);
    active.erase(id);
    return ready;
  };
  bool anyOutputUsed = false;
  for (const auto& output : spec.outputs)
    anyOutputUsed |= outputUsed(output.port);
  auto readyOutput = [&](int id) {
    // An unpatched captured module may still be grown or have controls exposed.
    // Explicit output dependencies (such as PWM -> Square) remain mandatory.
    if (!outputUsed(id) && (anyOutputUsed || !control.affectedOutputs.empty()))
      return false;
    for (const auto& output : spec.outputs)
      if (output.port == id) {
        for (const auto& group : output.requirements) {
          bool met = false;
          for (int input : group.anyOf) met |= readyInput(input);
          if (!met) return false;
        }
        return true;
      }
    return false;
  };
  if (!controlUseful(control, readyInput, readyOutput)) return false;
  for (const auto& output : spec.outputs)
    if (readyOutput(output.port)) return true;
  return false;
}
// Plan prerequisites before connecting a processor. No voltage/signal types.
// All groups must hold; choose one usable alternative from each group.
template <class Pick>
inline bool requiredInputs(const Spec& spec, const Output& output, Pick pick,
                           std::vector<int>& result) {
  std::set<int> active, connected;
  std::function<bool(int)> add;
  std::function<bool(const std::vector<Requirement>&)> satisfy;
  satisfy = [&](const std::vector<Requirement>& groups) {
    for (const auto& group : groups) {
      if (group.anyOf.empty()) return false;
      bool met = false;
      for (int port : group.anyOf) met |= connected.count(port) != 0;
      if (met) continue;
      size_t start = size_t(pick(int(group.anyOf.size())));
      for (size_t i = 0; i < group.anyOf.size() && !met; ++i) {
        auto before = connected;
        auto size = result.size();
        met = add(group.anyOf[(start + i) % group.anyOf.size()]);
        if (!met) {
          connected = before;
          result.resize(size);
        }
      }
      if (!met) return false;
    }
    return true;
  };
  add = [&](int port) {
    if (connected.count(port)) return true;
    if (!active.insert(port).second) return false;
    bool valid = true;
    for (const auto& rule : spec.inputRules)
      if (rule.id == port) {
        for (const auto& group : rule.affectedOutputs)
          valid &= std::find(group.anyOf.begin(), group.anyOf.end(),
                             output.port) != group.anyOf.end();
        if (valid) valid = satisfy(rule.prerequisites);
      }
    active.erase(port);
    if (valid) {
      connected.insert(port);
      result.push_back(port);
    }
    return valid;
  };
  return satisfy(output.requirements);
}
}  // namespace beekapoo_patch
