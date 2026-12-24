#pragma once
#include <jansson.h>

#include <cstdint>

#include "BeekapooModuleLayout.hpp"

namespace beekapoo {
// Coordinates are relative to the available parameter area. IDs here are
// local Custom block IDs, never Rack module IDs.
struct BlockBounds {
  using Cell = ModuleGroupRect;
  float width = 0, height = 0;
  std::vector<int64_t> ids;
  std::vector<Cell> cells;

  // Fill a vacated tile with its immediate neighbours along a complete edge.
  // Transpose for the vertical case. Never leave an L-shaped control area.
  bool closeGap(size_t index) {
    for (bool vertical : {false, true}) {
      auto transpose = [](Cell& c) {
        std::swap(c.x, c.y);
        std::swap(c.width, c.height);
      };
      auto trial = cells;
      if (vertical)
        for (auto& c : trial) transpose(c);
      auto hole = trial[index];
      for (bool left : {true, false}) {
        std::vector<size_t> neighbours;
        float covered = -2;
        for (size_t i = 0; i < trial.size(); ++i) {
          auto c = trial[i];
          float gap = left ? hole.x - c.x - c.width : c.x - hole.x - hole.width;
          if (std::abs(gap - 2) > .01f || c.y < hole.y - .01f ||
              c.y + c.height > hole.y + hole.height + .01f)
            continue;
          neighbours.push_back(i);
          covered += c.height + 2;
        }
        if (std::abs(covered - hole.height) > .01f) continue;
        for (auto i : neighbours) {
          if (!left) trial[i].x = hole.x;
          trial[i].width += hole.width + 2;
        }
        if (vertical)
          for (auto& c : trial) transpose(c);
        cells = std::move(trial);
        cells.erase(cells.begin() + index);
        ids.erase(ids.begin() + index);
        return true;
      }
    }
    return false;
  }

  bool reuse(const std::vector<int64_t>& order,
             const std::vector<ModuleGroupCount>& counts, float w, float h) {
    if (width != w || height != h || cells.size() != ids.size() ||
        order.size() > ids.size())
      return false;
    for (size_t i = ids.size(); i-- > 0;)
      if (std::find(order.begin(), order.end(), ids[i]) == order.end() &&
          !closeGap(i))
        return false;
    if (ids != order) return false;
    for (size_t i = 0; i < cells.size(); ++i) {
      auto c = cells[i];
      int cols = int((c.width - 12) / 18);
      if (cols < 1 ||
          30 + 18 * ((counts[i].params + cols - 1) / cols) > c.height)
        return false;
    }
    return true;
  }
  void write(json_t* root) const {
    if (cells.empty()) return;
    auto* data = json_array();
    for (size_t i = 0; i < cells.size(); ++i) {
      auto c = cells[i];
      json_array_append_new(
          data, json_pack("[Iffff]", json_int_t(ids[i]), double(c.x),
                          double(c.y), double(c.width), double(c.height)));
    }
    json_object_set_new(
        root, "customBounds",
        json_pack("[ffo]", double(width), double(height), data));
  }
  void read(json_t* root) {
    *this = BlockBounds{};
    double w, h;
    json_t* data;
    if (json_unpack(json_object_get(root, "customBounds"), "[FFo]", &w, &h,
                    &data) ||
        !json_is_array(data) || !(w > 0 && w <= 30000 && h > 0 && h <= 380))
      return;
    BlockBounds parsed;
    parsed.width = w;
    parsed.height = h;
    size_t i;
    json_t* entry;
    json_array_foreach(data, i, entry) {
      json_int_t id;
      double x, y, cw, ch;
      if (json_unpack(entry, "[IFFFF]", &id, &x, &y, &cw, &ch) || id < 0 ||
          !(x >= 0 && y >= 0 && cw >= 28 && ch >= 48 && x + cw <= w + .01 &&
            y + ch <= h + .01))
        return;
      for (auto c : parsed.cells)
        if (x < c.x + c.width && x + cw > c.x && y < c.y + c.height &&
            y + ch > c.y)
          return;
      parsed.ids.push_back(id);
      parsed.cells.push_back({float(x), float(y), float(cw), float(ch)});
    }
    *this = std::move(parsed);
  }
};
}  // namespace beekapoo
