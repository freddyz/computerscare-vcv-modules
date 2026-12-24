#pragma once
#include <jansson.h>

#include <algorithm>
#include <map>
#include <set>
#include <tuple>
#include <vector>

namespace beekapoo {
// Saved identities refer to source controls, never to widget addresses or
// transient proxy slots. Common jack rows have their own order.
struct PanelKey {
  // These values are part of the patch format.
  enum Kind {
    Param = 0,
    Input = 1,
    Output = 2,
    Block = 3,
    CommonInput = 4,
    CommonOutput = 5,
    CommonParam = 6
  };
  int64_t module;
  int kind;
  int index;
  int64_t shared;
  PanelKey(int64_t m = -1, int k = Param, int i = 0, int64_t s = -1)
      : module(m), kind(k), index(i), shared(s) {}
  bool operator<(const PanelKey& b) const {
    return std::tie(module, kind, index, shared) <
           std::tie(b.module, b.kind, b.index, b.shared);
  }
  bool operator==(const PanelKey& b) const {
    return !(*this < b) && !(b < *this);
  }
  using List = std::pair<int, int64_t>;
  List list() const {
    bool sharedList = kind == CommonParam || kind == Block ||
                      kind == CommonInput || kind == CommonOutput;
    return {kind, sharedList ? -1 : module};
  }
  bool isParam() const { return kind == Param || kind == CommonParam; }
  PanelKey source() const {
    return isParam() ? PanelKey(module, Param, index) : *this;
  }
  bool sameList(const PanelKey& b) const { return list() == b.list(); }
};
struct PanelOrder {
  enum class Drop { Before, Swap, After };
  std::vector<PanelKey> saved;
  bool flatOrdered() const {
    return std::any_of(saved.begin(), saved.end(), [](const PanelKey& k) {
      return k.kind == PanelKey::CommonParam;
    });
  }

  template <class T, class Key>
  void orderAndAppend(std::vector<T>& list, Key key) {
    if (saved.empty() || list.empty()) return;
    std::map<PanelKey, size_t> rank;
    std::set<PanelKey::List> customized;
    for (size_t i = 0; i < saved.size(); ++i) {
      rank.emplace(saved[i], i);
      customized.insert(saved[i].list());
    }
    // Remember additions in exposure order so a subsequent lower ID doesn't
    // jump ahead of them. Unedited lists keep their automatic ordering.
    for (const auto& item : list) {
      auto id = key(item);
      if (customized.count(id.list()) && rank.emplace(id, saved.size()).second)
        saved.push_back(id);
    }
    auto position = [&](const T& item) {
      auto it = rank.find(key(item));
      return it == rank.end() ? saved.size() : it->second;
    };
    std::stable_sort(list.begin(), list.end(), [&](const T& a, const T& b) {
      return position(a) < position(b);
    });
  }

  // Capture only the list being edited. Retain hidden entries for re-exposure.
  bool move(const std::vector<PanelKey>& visible, PanelKey from, PanelKey to,
            Drop drop) {
    bool after = drop == Drop::After;
    if (from == to || !from.sameList(to)) return false;
    auto a = std::find(visible.begin(), visible.end(), from);
    auto b = std::find(visible.begin(), visible.end(), to);
    if (a == visible.end() || b == visible.end() ||
        (drop != Drop::Swap && (after ? b + 1 == a : a + 1 == b)))
      return false;
    for (auto k : visible)
      if (from.sameList(k) &&
          std::find(saved.begin(), saved.end(), k) == saved.end())
        saved.push_back(k);
    auto source = std::find(saved.begin(), saved.end(), from);
    if (drop == Drop::Swap) {
      std::iter_swap(source, std::find(saved.begin(), saved.end(), to));
      return true;
    }
    saved.erase(source);
    saved.insert(std::find(saved.begin(), saved.end(), to) + int(after), from);
    return true;
  }
  void read(json_t* array) {
    saved.clear();
    std::set<PanelKey> seen;
    size_t i;
    json_t* entry;
    json_array_foreach(array, i, entry) {
      json_int_t module, shared = -1;
      int kind, index;
      if (json_unpack(entry, "{s:I,s:i,s:i,s?I}", "module", &module, "kind",
                      &kind, "index", &index, "shared", &shared) ||
          module < 0 || kind < 0 || kind > PanelKey::CommonParam || index < 0)
        continue;
      PanelKey k(module, kind, index, shared);
      if (seen.insert(k).second) saved.push_back(k);
    }
  }
  void write(json_t* root) const {
    if (saved.empty()) return;
    auto* array = json_array();
    for (const auto& k : saved) {
      auto* entry = json_pack("{s:I,s:i,s:i}", "module", json_int_t(k.module),
                              "kind", k.kind, "index", k.index);
      if (k.shared >= 0)
        json_object_set_new(entry, "shared", json_integer(k.shared));
      json_array_append_new(array, entry);
    }
    json_object_set_new(root, "panelOrder", array);
  }
};
}  // namespace beekapoo
