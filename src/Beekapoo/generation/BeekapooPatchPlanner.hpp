#pragma once
#include <algorithm>
#include <cstdint>
#include <random>
#include <set>
#include <string>
#include <vector>

#include "Beekapoo/generation/BeekapooPatchCatalog.hpp"
#include "Beekapoo/patch/BeekapooParameterSelection.hpp"

// Standalone graph planning. Port numbers belong only to the separate catalog;
// no Rack modules, JSON, UI objects or engine state are needed here.
namespace beekapoo_patch {
struct Endpoint {
  int node, port;
};
inline bool operator==(Endpoint a, Endpoint b) {
  return a.node == b.node && a.port == b.port;
}
struct Cable {
  Endpoint from, to;
};
struct Plan {
  std::vector<int> modules;
  std::vector<Cable> cables;
  std::vector<Endpoint> inputs, outputs, parameters;
};
struct ExposureCounts {
  int inputs, outputs, parameters;
};
inline int moduleCount(unsigned value) {
  const int weights[] = {14, 22, 20, 14, 10, 7, 6, 4, 3};
  value %= 100;
  for (int i = 0; i < 9; ++i) {
    if (value < unsigned(weights[i])) return i + 3;
    value -= weights[i];
  }
  return 11;
}
class Planner {
  std::mt19937 random;
  int pick(int n) { return int(random() % unsigned(n)); }
  int weighted(const std::vector<double>& weights) {
    double total = 0;
    for (double w : weights) total += w;
    if (total <= 0) return -1;
    double draw = (double(random()) / 4294967296.) * total;
    for (size_t i = 0; i < weights.size(); ++i) {
      draw -= weights[i];
      if (weights[i] > 0 && draw < 0) return int(i);
    }
    for (int i = int(weights.size()) - 1; i >= 0; --i)
      if (weights[i] > 0) return i;
    return -1;
  }
  template <class T>
  void shuffle(std::vector<T>& v) {
    for (int i = int(v.size()) - 1; i > 0; --i) std::swap(v[i], v[pick(i + 1)]);
  }
  const std::vector<Spec>& specs;
  bool useful(const Plan& p, int node, const Control& control) const {
    return controlUseful(
        control,
        [&](int input) {
          for (const auto& c : p.cables)
            if (c.to == Endpoint{node, input}) return true;
          return false;
        },
        [&](int output) {
          for (auto e : p.outputs)
            if (e == Endpoint{node, output}) return true;
          for (const auto& c : p.cables)
            if (c.from == Endpoint{node, output}) return true;
          return false;
        });
  }
  int chooseOutput(const Spec& spec, int needsInput = -1,
                   bool modulation = false) {
    int priority = -1;
    std::vector<int> choices;
    for (int i = 0; i < int(spec.outputs.size()); ++i) {
      const auto& out = spec.outputs[i];
      if (modulation && out.modulationWeight == 0) continue;
      if (needsInput >= 0 && !out.requirements.empty() != bool(needsInput))
        continue;
      if (out.priority > priority) {
        priority = out.priority;
        choices.clear();
      }
      if (out.priority == priority) choices.push_back(i);
    }
    // New modules start on the first participating channel. Multiple outputs
    // within that row (such as Pulses trigger/gate) remain interchangeable.
    for (const auto& row : spec.channels) {
      std::vector<int> first;
      for (int index : choices)
        if (std::find(row.outputs.begin(), row.outputs.end(),
                      spec.outputs[index].port) != row.outputs.end())
          first.push_back(index);
      if (!first.empty()) {
        choices = std::move(first);
        break;
      }
    }
    std::vector<double> weights;
    for (int i : choices)
      weights.push_back(modulation ? spec.outputs[i].modulationWeight : 1.);
    int chosen = weighted(weights);
    return chosen < 0 ? -1 : choices[chosen];
  }
  std::set<int> upstream(const Plan& p, int node) const {
    std::set<int> found{node};
    for (size_t pass = 0; pass < p.modules.size(); ++pass) {
      auto size = found.size();
      for (const auto& c : p.cables)
        if (found.count(c.to.node)) found.insert(c.from.node);
      if (found.size() == size) break;
    }
    return found;
  }
  std::vector<Endpoint> readyOutputs(const Plan& p,
                                     bool preferred = false) const {
    std::vector<Endpoint> result;
    for (int node = 0; node < int(p.modules.size()); ++node)
      for (const auto& out : specs[p.modules[node]].outputs) {
        bool ready = true;
        for (const auto& group : out.requirements) {
          bool connected = false;
          for (const auto& c : p.cables)
            if (c.to.node == node &&
                std::find(group.anyOf.begin(), group.anyOf.end(), c.to.port) !=
                    group.anyOf.end())
              connected = true;
          ready &= connected;
        }
        if (ready) result.push_back({node, out.port});
      }
    if (preferred) {
      std::map<int, int> priorities;
      for (auto e : result)
        priorities[e.node] =
            std::max(priorities[e.node], outputRule(p, e).priority);
      result.erase(std::remove_if(result.begin(), result.end(),
                                  [&](Endpoint e) {
                                    return outputRule(p, e).priority <
                                           priorities[e.node];
                                  }),
                   result.end());
    }
    return result;
  }
  const Output& outputRule(const Plan& p, Endpoint e) const {
    const auto& outputs = specs[p.modules[e.node]].outputs;
    return *std::find_if(outputs.begin(), outputs.end(),
                         [&](const Output& out) { return out.port == e.port; });
  }
  // Add return cables to useful, unoccupied controls. A return must close an
  // existing path; it must not consume jacks promised by an exact panel size.
  void addFeedback(Plan& p, std::set<std::pair<int, int>>& occupied,
                   int reserve) {
    int remaining = pick(100) < 75 ? 1 + (pick(100) < 35) : 0;
    while (remaining-- > 0) {
      std::vector<Endpoint> targets;
      std::vector<double> weights;
      std::vector<std::vector<Endpoint>> returns;
      auto outputs = readyOutputs(p, true);
      int freeInputs = 0;
      for (int node = 0; node < int(p.modules.size()); ++node)
        for (const auto& in : specs[p.modules[node]].modulationInputs) {
          if (occupied.count({node, in.id}) || !useful(p, node, in)) continue;
          ++freeInputs;
          if (!in.feedbackWeight) continue;
          std::vector<Endpoint> sources;
          for (auto out : outputs)
            if (out.node != node && outputRule(p, out).modulationWeight > 0 &&
                upstream(p, out.node).count(node))
              sources.push_back(out);
          if (sources.empty()) continue;
          targets.push_back({node, in.id});
          weights.push_back(in.feedbackWeight);
          returns.push_back(std::move(sources));
        }
      if (freeInputs <= reserve) break;
      int target = weighted(weights);
      if (target < 0) break;
      const auto& choices = returns[target];
      std::vector<double> sourceWeights;
      for (auto e : choices)
        sourceWeights.push_back(outputRule(p, e).modulationWeight);
      auto from = choices[weighted(sourceWeights)];
      auto to = targets[target];
      p.cables.push_back({from, to});
      occupied.insert({to.node, to.port});
    }
  }

 public:
  explicit Planner(uint32_t seed, const std::vector<Spec>& catalog)
      : random(seed), specs(catalog) {}
  // Apply soft preferences after construction, preserving all hard rules and
  // output reachability. Keep the anchor cable so its source still contributes.
  void diversifyInputSources(Plan& p) {
    if (!validate(p).empty()) return;
    for (int node = 0; node < int(p.modules.size()); ++node) {
      const auto& groups = specs[p.modules[node]].preferDifferentSources;
      for (const auto& group : groups) {
        std::vector<Endpoint> seen;
        for (int input : group) {
          auto cable = std::find_if(
              p.cables.begin(), p.cables.end(),
              [&](const Cable& c) { return c.to == Endpoint{node, input}; });
          if (cable == p.cables.end()) continue;
          if (std::find(seen.begin(), seen.end(), cable->from) != seen.end()) {
            std::vector<Endpoint> excluded, used, spare;
            // A repair must respect overlapping preference groups as well.
            for (const auto& related : groups) {
              if (std::find(related.begin(), related.end(), input) ==
                  related.end())
                continue;
              for (const auto& other : p.cables)
                if (other.to.node == node && other.to.port != input &&
                    std::find(related.begin(), related.end(), other.to.port) !=
                        related.end())
                  excluded.push_back(other.from);
            }
            for (int source = 0; source < int(p.modules.size()); ++source) {
              if (source == node) continue;
              for (const auto& out : specs[p.modules[source]].outputs) {
                Endpoint candidate{source, out.port};
                if (std::find(excluded.begin(), excluded.end(), candidate) !=
                    excluded.end())
                  continue;
                bool active = std::find(p.outputs.begin(), p.outputs.end(),
                                        candidate) != p.outputs.end();
                for (const auto& c : p.cables) active |= c.from == candidate;
                (active ? used : spare).push_back(candidate);
              }
            }
            shuffle(used);
            shuffle(spare);
            used.insert(used.end(), spare.begin(), spare.end());
            Endpoint original = cable->from;
            for (auto candidate : used) {
              cable->from = candidate;
              if (validate(p).empty()) break;
              cable->from = original;
            }
          }
          seen.push_back(cable->from);
        }
      }
    }
  }
  // Pack equivalent channel rows in order only while creating a new graph.
  // Inputs, outputs and parameters move together; existing patches never do.
  void orderChannels(Plan& p) const {
    for (int node = 0; node < int(p.modules.size()); ++node) {
      const auto& rows = specs[p.modules[node]].channels;
      if (rows.empty()) continue;
      std::vector<int> order;
      auto mark = [&](Endpoint e, int kind) {
        if (e.node != node) return;
        for (int r = 0; r < int(rows.size()); ++r) {
          const auto& ports = kind == 0   ? rows[r].inputs
                              : kind == 1 ? rows[r].outputs
                                          : rows[r].parameters;
          if (std::find(ports.begin(), ports.end(), e.port) != ports.end() &&
              std::find(order.begin(), order.end(), r) == order.end())
            order.push_back(r);
        }
      };
      for (const auto& c : p.cables) {
        mark(c.from, 1);
        mark(c.to, 0);
      }
      for (auto e : p.outputs) mark(e, 1);
      for (auto e : p.inputs) mark(e, 0);
      for (auto e : p.parameters) mark(e, 2);
      std::sort(order.begin(), order.end());
      std::map<int, int> inputs, outputs, params;
      auto map = [&](const std::vector<int>& from, const std::vector<int>& to,
                     std::map<int, int>& out) {
        for (size_t i = 0; i < from.size(); ++i) out[from[i]] = to[i];
      };
      for (size_t i = 0; i < order.size(); ++i) {
        map(rows[order[i]].inputs, rows[i].inputs, inputs);
        map(rows[order[i]].outputs, rows[i].outputs, outputs);
        map(rows[order[i]].parameters, rows[i].parameters, params);
      }
      auto move = [&](Endpoint& e, const std::map<int, int>& mapping) {
        if (e.node == node) {
          auto found = mapping.find(e.port);
          if (found != mapping.end()) e.port = found->second;
        }
      };
      for (auto& c : p.cables) {
        move(c.from, outputs);
        move(c.to, inputs);
      }
      for (auto& e : p.outputs) move(e, outputs);
      for (auto& e : p.inputs) move(e, inputs);
      for (auto& e : p.parameters) move(e, params);
    }
  }
  std::vector<Endpoint> requiredParameters(const Plan& p) const {
    std::vector<Endpoint> result;
    auto add = [&](Endpoint e) {
      for (const auto& out : specs[p.modules[e.node]].outputs)
        if (out.port == e.port)
          for (int id : out.exposeParameters) {
            Endpoint param{e.node, id};
            if (std::find(result.begin(), result.end(), param) == result.end())
              result.push_back(param);
          }
    };
    for (const auto& c : p.cables) add(c.from);
    for (auto e : p.outputs) add(e);
    return result;
  }
  Plan make(int count = 0, const ExposureCounts* exact = nullptr) {
    count = count ? std::max(3, std::min(11, count)) : moduleCount(random());
    if (exact) {
      if (exact->inputs < 0 || exact->outputs < 0 || exact->parameters < 0)
        return {};
      // Dense existing panels may need more processors than a fresh Beek.
      count = std::max(
          count, std::max((exact->parameters + 3) / 4,
                          std::max((exact->inputs + 1) / 2, exact->outputs)));
    }
    // Draw once per new patch, independently of graph construction retries.
    int requestedInputs = exact ? exact->inputs : 1 + pick(3);
    int requestedOutputs = exact ? exact->outputs : 1 + pick(3);
    std::vector<int> sources, processors, starters, modulators;
    std::vector<double> processorWeights, modulatorWeights;
    for (int i = 0; i < int(specs.size()); ++i) {
      bool free = false, required = false;
      for (const auto& out : specs[i].outputs) {
        free |= out.requirements.empty();
        required |= !out.requirements.empty();
      }
      if (free) sources.push_back(i);
      double modulation = 0;
      for (const auto& out : specs[i].outputs)
        modulation = std::max(modulation, double(out.modulationWeight));
      if (required) {
        processors.push_back(i);
        processorWeights.push_back(1. / std::max(1., modulation));
      }
      if (modulation > 0) {
        modulators.push_back(i);
        modulatorWeights.push_back(modulation);
      }
      if (free || required) starters.push_back(i);
    }
    if (starters.empty()) return {};
    for (int attempt = 0; attempt < 256; ++attempt) {
      // Retry with more capacity rather than silently changing the panel.
      if (exact && attempt && attempt % 8 == 0) ++count;
      Plan p;
      std::set<std::pair<int, int>> occupied;
      auto wire = [&](Endpoint a, Endpoint b) {
        if (a.node == b.node || !occupied.insert({b.node, b.port}).second)
          return false;
        p.cables.push_back({a, b});
        return true;
      };
      // Usually seed the network with an independent source, but keep
      // processor-only loops possible, including in processor-only sets.
      const auto& starting =
          !sources.empty() && pick(100) < 80 ? sources : starters;
      p.modules.push_back(starting[pick(int(starting.size()))]);
      const auto& first = specs[p.modules.front()];
      int firstOutput = this->chooseOutput(first);
      if (firstOutput < 0) continue;
      std::vector<int> feedbackInputs;
      if (!requiredInputs(
              first, first.outputs[firstOutput], [&](int n) { return pick(n); },
              feedbackInputs))
        continue;
      Endpoint main{0, first.outputs[firstOutput].port};
      p.outputs = {main};
      for (int i = 1; i < count; ++i) {
        std::vector<Endpoint> targets;
        for (int j = 0; j < i; ++j) {
          for (const auto& in : specs[p.modules[j]].modulationInputs)
            if (!occupied.count({j, in.id}) &&
                !(j == 0 &&
                  std::find(feedbackInputs.begin(), feedbackInputs.end(),
                            in.id) != feedbackInputs.end()) &&
                useful(p, j, in))
              targets.push_back({j, in.id});
        }
        // Extra generators modulate a live path. Otherwise extend that path
        // through a processor. No node is added as unused decoration.
        bool modulator = !modulators.empty() && !targets.empty() &&
                         (processors.empty() || (i > 1 && pick(100) < 45));
        if (!modulator && processors.empty()) break;
        if (modulator) {
          int type = modulators[weighted(modulatorWeights)];
          int index = this->chooseOutput(specs[type], -1, true);
          if (index < 0) break;
          const auto& chosen = specs[type].outputs[index];
          std::vector<int> needed;
          if (!requiredInputs(
                  specs[type], chosen, [this](int n) { return pick(n); },
                  needed))
            break;
          auto drivers = readyOutputs(p, true);
          std::vector<double> weights;
          for (auto e : drivers)
            weights.push_back(outputRule(p, e).modulationWeight);
          if (!needed.empty() && std::none_of(weights.begin(), weights.end(),
                                              [](double w) { return w > 0; }))
            break;
          p.modules.push_back(type);
          for (int input : needed) wire(drivers[weighted(weights)], {i, input});
          wire({i, chosen.port}, targets[pick(int(targets.size()))]);
        } else {
          int type = processors[weighted(processorWeights)];
          p.modules.push_back(type);
          int outputIndex = this->chooseOutput(specs[type], true);
          if (outputIndex < 0) break;
          const auto& chosen = specs[type].outputs[outputIndex];
          std::vector<int> needed;
          if (!requiredInputs(
                  specs[type], chosen, [this](int n) { return pick(n); },
                  needed))
            break;
          for (int input : needed) wire(main, {i, input});
          main = {i, chosen.port};
          p.outputs = {main};
        }
      }
      if (int(p.modules.size()) != count) continue;
      // A processor can start the graph too. Close its reserved prerequisites
      // from the end of the chain before testing output/control eligibility.
      for (int input : feedbackInputs) wire(main, {0, input});
      addFeedback(p, occupied, exact ? requestedInputs : 0);
      // Keep a primary output that represents the whole network. Additional
      // outputs favor interaction too, instead of giving a module more lottery
      // tickets merely because it has many raw output jacks.
      auto candidates = readyOutputs(p);
      std::vector<double> outputWeights;
      for (auto e : candidates) {
        const auto& out = outputRule(p, e);
        double reach = double(upstream(p, e.node).size());
        int eligible = 0;
        for (const auto& other : specs[p.modules[e.node]].outputs)
          eligible += other.exposeWeight > 0;
        outputWeights.push_back(double(out.exposeWeight) * (1 + out.priority) *
                                reach * reach / std::max(1, eligible));
      }
      auto primaryWeights = outputWeights;
      std::map<int, int> primaryPriorities;
      for (auto e : candidates)
        if (upstream(p, e.node).size() == p.modules.size() &&
            outputRule(p, e).exposeWeight > 0)
          primaryPriorities[e.node] =
              std::max(primaryPriorities[e.node], outputRule(p, e).priority);
      for (size_t i = 0; i < candidates.size(); ++i)
        if (upstream(p, candidates[i].node).size() != p.modules.size() ||
            outputRule(p, candidates[i]).priority <
                primaryPriorities[candidates[i].node])
          primaryWeights[i] = 0;
      int primary = weighted(primaryWeights);
      // An intentionally output-free panel does not need an exposable output.
      if (primary < 0 && requestedOutputs > 0) continue;
      p.outputs.clear();
      if (primary >= 0) {
        p.outputs.push_back(candidates[primary]);
        outputWeights[primary] = 0;
      }
      while (int(p.outputs.size()) < requestedOutputs) {
        int next = weighted(outputWeights);
        if (next < 0) break;
        p.outputs.push_back(candidates[next]);
        outputWeights[next] = 0;
      }
      if (int(p.outputs.size()) < requestedOutputs) continue;
      if (exact && exact->outputs == 0) p.outputs.clear();
      for (int i = 0; i < count; ++i) {
        for (const auto& in : specs[p.modules[i]].modulationInputs)
          if (!occupied.count({i, in.id}) && useful(p, i, in))
            p.inputs.push_back({i, in.id});
        std::vector<int> eligible;
        for (const auto& param : specs[p.modules[i]].parameters)
          if (useful(p, i, param)) eligible.push_back(param.id);
        if (exact) {
          for (int id : eligible) p.parameters.push_back({i, id});
        } else if (!eligible.empty())
          p.parameters.push_back({i, eligible[pick(int(eligible.size()))]});
      }
      int inputCount = exact ? requestedInputs
                             : std::min(requestedInputs, int(p.inputs.size()));
      auto required = requiredParameters(p);
      for (auto e : required)
        if (std::find(p.parameters.begin(), p.parameters.end(), e) ==
            p.parameters.end())
          p.parameters.push_back(e);
      int paramCount = exact ? exact->parameters
                             : std::max(int(required.size()),
                                        std::min(4, int(p.parameters.size())));
      if (int(required.size()) > paramCount) continue;
      if (int(p.inputs.size()) < inputCount ||
          int(p.parameters.size()) < paramCount)
        continue;
      shuffle(p.inputs);
      p.inputs.resize(inputCount);
      std::map<int64_t, size_t> exposedParameters;
      for (auto e : required) {
        ++exposedParameters[e.node];
        p.parameters.erase(
            std::remove(p.parameters.begin(), p.parameters.end(), e),
            p.parameters.end());
      }
      p.parameters = beekapoo_selection::parameters(
          p.parameters, paramCount - required.size(), exposedParameters,
          [](Endpoint e) { return int64_t(e.node); }, random);
      p.parameters.insert(p.parameters.end(), required.begin(), required.end());
      orderChannels(p);
      if (std::any_of(p.outputs.begin(), p.outputs.end(), [&](Endpoint e) {
            return outputRule(p, e).exposeWeight == 0;
          }))
        continue;
      if (!validate(p).empty()) continue;
      diversifyInputSources(p);
      // A deliberately output-free panel still gets a connected inner patch.
      if (exact && exact->outputs == 0) p.outputs.clear();
      return p;
    }
    return {};
  }
  std::string validate(const Plan& p) const {
    if (p.modules.empty()) return "Empty patch";
    for (int type : p.modules)
      if (type < 0 || type >= int(specs.size())) return "Unknown module";
    auto validNode = [&](Endpoint e) {
      return e.node >= 0 && e.node < int(p.modules.size()) && e.port >= 0;
    };
    auto output = [&](Endpoint e) -> const Output* {
      if (!validNode(e)) return nullptr;
      for (const auto& o : specs[p.modules[e.node]].outputs)
        if (o.port == e.port) return &o;
      return nullptr;
    };
    std::set<std::pair<int, int>> occupied;
    for (const auto& c : p.cables) {
      if (!output(c.from) || !validNode(c.to) || c.from.node == c.to.node)
        return "Invalid cable";
      const auto& inputs = specs[p.modules[c.to.node]].inputRules;
      if (!inputs.empty() &&
          std::none_of(inputs.begin(), inputs.end(), [&](const Control& rule) {
            return rule.id == c.to.port;
          }))
        return "Unknown input";
      if (!occupied.insert({c.to.node, c.to.port}).second)
        return "Stacked input";
    }
    for (auto e : p.inputs)
      if (!validNode(e) || occupied.count({e.node, e.port}))
        return "Invalid exposed input";
    for (const auto& c : p.cables)
      for (const auto& rule : specs[p.modules[c.to.node]].inputRules)
        if (rule.id == c.to.port && !useful(p, c.to.node, rule))
          return "Unused control input";
    for (auto e : p.inputs) {
      bool found = false;
      for (const auto& rule : specs[p.modules[e.node]].modulationInputs)
        if (rule.id == e.port && useful(p, e.node, rule)) found = true;
      if (!found) return "Unused exposed input";
    }
    for (auto e : p.parameters) {
      if (!validNode(e)) return "Invalid exposed parameter";
      bool found = false;
      for (const auto& rule : specs[p.modules[e.node]].parameters)
        if (rule.id == e.port && useful(p, e.node, rule)) found = true;
      if (!found) return "Unused exposed parameter";
    }
    // Validate requirements for every output actually used, including the
    // external output. A cable into a CV alone cannot make a mixer live.
    std::vector<Endpoint> used = p.outputs;
    for (const auto& c : p.cables) used.push_back(c.from);
    for (auto e : used) {
      const auto* o = output(e);
      if (!o) return "Invalid output";
      for (const auto& r : o->requirements) {
        bool found = false;
        for (const auto& c : p.cables)
          if (c.to.node == e.node && std::find(r.anyOf.begin(), r.anyOf.end(),
                                               c.to.port) != r.anyOf.end()) {
            found |= output(c.from) != nullptr;
          }
        if (!found) return "Missing required input";
      }
    }
    for (auto required : requiredParameters(p))
      if (std::find(p.parameters.begin(), p.parameters.end(), required) ==
          p.parameters.end())
        return "Used output requires its exposed button";
    for (int node = 0; node < int(p.modules.size()); ++node) {
      const auto& rows = specs[p.modules[node]].channels;
      bool gap = false;
      for (const auto& row : rows) {
        bool used = false;
        auto match = [&](Endpoint e, const std::vector<int>& ids) {
          return e.node == node &&
                 std::find(ids.begin(), ids.end(), e.port) != ids.end();
        };
        for (const auto& c : p.cables)
          used |= match(c.from, row.outputs) || match(c.to, row.inputs);
        for (auto e : p.outputs) used |= match(e, row.outputs);
        for (auto e : p.inputs) used |= match(e, row.inputs);
        for (auto e : p.parameters) used |= match(e, row.parameters);
        if (used && gap) return "Channel rows must fill from the first row";
        if (!used) gap = true;
      }
    }
    std::set<int> live;
    for (auto e : p.outputs) live.insert(e.node);
    for (size_t pass = 0; pass < p.modules.size(); ++pass)
      for (const auto& c : p.cables)
        if (live.count(c.to.node)) live.insert(c.from.node);
    if (!p.outputs.empty() && live.size() != p.modules.size())
      return "Module has no path to an exposed output";
    return "";
  }
};
}  // namespace beekapoo_patch
