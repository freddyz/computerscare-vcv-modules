#pragma once
#include <string>

#include "BeekapooBlockBounds.hpp"
#include "BeekapooOrder.hpp"

namespace beekapoo {
// Block IDs are local to this layout. Only parameter references use Rack IDs.
constexpr int customHeadingLabel = 4;
struct CustomLayout {
  using Drop = PanelOrder::Drop;
  struct Block {
    int64_t id;
    std::string title, name;
    std::vector<PanelKey> params;
    bool placeholder;
  };
  BlockBounds bounds;
  bool active = false;
  std::vector<Block> blocks;
  Block* find(int64_t id) {
    for (auto& b : blocks)
      if (b.id == id) return &b;
    return nullptr;
  }
  int64_t owner(PanelKey k) const {
    for (auto& b : blocks)
      if (std::find(b.params.begin(), b.params.end(), k) != b.params.end())
        return b.id;
    return -1;
  }
  Block& add(std::string title = "") {
    int64_t id = 1;
    while (find(id)) ++id;
    if (title.empty()) title = "Block " + std::to_string(id);
    blocks.push_back({id, title, "", {}, false});
    return blocks.back();
  }
  void prune() {
    for (auto& b : blocks)
      if (!b.params.empty()) b.placeholder = false;
    blocks.erase(std::remove_if(blocks.begin(), blocks.end(),
                                [](const Block& b) {
                                  return b.params.empty() && !b.placeholder;
                                }),
                 blocks.end());
  }
  void include(PanelKey k) {
    if (owner(k) >= 0) return;
    if (!find(0)) blocks.push_back({0, "Other", "", {}, false});
    find(0)->params.push_back(k);
  }
  // Resolve the destination after erasing so moves within a block are safe.
  bool move(PanelKey from, PanelKey to, Drop drop) {
    if (from == to) return false;
    if (from.kind == PanelKey::Block) {
      auto* a = find(from.module);
      auto* b = find(to.module);
      if (!a || !b || to.kind != PanelKey::Block) return false;
      if (drop == Drop::Swap)
        std::swap(*a, *b);
      else {
        Block lifted = std::move(*a);
        blocks.erase(blocks.begin() + (a - blocks.data()));
        auto pos = find(to.module) - blocks.data();
        blocks.insert(blocks.begin() + pos + (drop == Drop::After),
                      std::move(lifted));
      }
      return true;
    }
    auto* a = find(owner(from));
    if (!a) return false;
    auto* b = find(to.kind == PanelKey::Block ? to.module : owner(to));
    if (!b) return false;
    auto src = std::find(a->params.begin(), a->params.end(), from);
    if (to.kind == PanelKey::Block) {
      a->params.erase(src);
      b->params.push_back(from);
    } else if (drop == Drop::Swap) {
      std::iter_swap(src, std::find(b->params.begin(), b->params.end(), to));
    } else {
      a->params.erase(src);
      auto dest = std::find(b->params.begin(), b->params.end(), to);
      b->params.insert(dest + (drop == Drop::After), from);
    }
    prune();
    return true;
  }
  void write(json_t* root) const {
    if (!active && blocks.empty()) return;
    json_object_set_new(root, "customActive", json_boolean(active));
    bounds.write(root);
    auto* headings = json_array();
    auto* params = json_array();
    for (auto& b : blocks) {
      json_array_append_new(
          headings, json_pack("{s:I,s:s,s:s,s:b}", "id", json_int_t(b.id),
                              "title", b.title.c_str(), "name", b.name.c_str(),
                              "empty", int(b.placeholder)));
      for (auto k : b.params)
        json_array_append_new(
            params,
            json_pack("{s:I,s:I,s:i}", "block", json_int_t(b.id), "module",
                      json_int_t(k.module), "index", k.index));
    }
    json_object_set_new(root, "customBlocks", headings);
    json_object_set_new(root, "customBlockParams", params);
  }
  void read(json_t* root) {
    blocks.clear();
    bounds.read(root);
    active = json_is_true(json_object_get(root, "customActive"));
    size_t i;
    json_t* entry;
    json_array_foreach(json_object_get(root, "customBlocks"), i, entry) {
      json_int_t id;
      const char *title, *name;
      if (!json_unpack(entry, "{s:I,s:s,s:s}", "id", &id, "title", &title,
                       "name", &name) &&
          id >= 0 && !find(id))
        blocks.push_back({id,
                          title,
                          name,
                          {},
                          json_is_true(json_object_get(entry, "empty"))});
    }
    std::set<PanelKey> seen;
    json_array_foreach(json_object_get(root, "customBlockParams"), i, entry) {
      json_int_t id, m;
      int index;
      if (json_unpack(entry, "{s:I,s:I,s:i}", "block", &id, "module", &m,
                      "index", &index) ||
          m < 0 || index < 0)
        continue;
      PanelKey k(m, PanelKey::Param, index);
      if (auto* b = find(id))
        if (seen.insert(k).second) b->params.push_back(k);
    }
    prune();
  }
};
}  // namespace beekapoo
