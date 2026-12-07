#pragma once
#include <algorithm>
#include <cstdint>
#include <random>
#include <set>
#include <string>
#include <vector>

#include "Beekapoo/generation/BeekapooPatchCatalog.hpp"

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
  int chooseOutput(const Spec& spec, int needsInput = -1) {
    int priority = -1;
    std::vector<int> choices;
    for (int i = 0; i < int(spec.outputs.size()); ++i) {
      const auto& out = spec.outputs[i];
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
    return choices.empty() ? -1 : choices[pick(int(choices.size()))];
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
    std::vector<int> sources, processors, starters;
    for (int i = 0; i < int(specs.size()); ++i) {
      bool free = false, required = false;
      for (const auto& out : specs[i].outputs) {
        free |= out.requirements.empty();
        required |= !out.requirements.empty();
      }
      if (free) sources.push_back(i);
      if (required) processors.push_back(i);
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
      p.modules.push_back(starters[pick(int(starters.size()))]);
      auto chooseOutput = [&](int node) {
        const auto& spec = specs[p.modules[node]];
        int index = this->chooseOutput(spec, false);
        return Endpoint{node, index < 0 ? -1 : spec.outputs[index].port};
      };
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
        bool modulator = !sources.empty() && !targets.empty() &&
                         (processors.empty() || (i > 1 && pick(100) < 45));
        if (!modulator && processors.empty()) break;
        if (modulator) {
          auto choices = sources;
          int type = choices[pick(int(choices.size()))];
          p.modules.push_back(type);
          Endpoint output = chooseOutput(i);
          wire(output, targets[pick(int(targets.size()))]);
        } else {
          int type = processors[pick(int(processors.size()))];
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
      if (requestedOutputs > 1) {
        std::vector<Endpoint> additional;
        for (int i = 0; i < count; ++i)
          for (const auto& out : specs[p.modules[i]].outputs) {
            Endpoint e{i, out.port};
            if (e == main) continue;
            bool ready = true;
            for (const auto& req : out.requirements) {
              bool connected = false;
              for (int input : req.anyOf)
                connected |= occupied.count({i, input});
              ready &= connected;
            }
            if (ready) additional.push_back(e);
          }
        shuffle(additional);
        if (int(additional.size()) < requestedOutputs - 1) continue;
        p.outputs.insert(p.outputs.end(), additional.begin(),
                         additional.begin() + requestedOutputs - 1);
      }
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
      shuffle(p.parameters);
      for (auto e : required)
        p.parameters.erase(
            std::remove(p.parameters.begin(), p.parameters.end(), e),
            p.parameters.end());
      p.parameters.resize(paramCount - required.size());
      p.parameters.insert(p.parameters.end(), required.begin(), required.end());
      orderChannels(p);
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
