#pragma once
#include <algorithm>
#include <cmath>
#include <functional>
#include <vector>

namespace beekapoo {
struct ModuleGroupCount {
  int params = 0, inputs = 0, outputs = 0;
  float extraWeight = 0;
};
struct ModuleGroupRect {
  float x, y, width, height;
};
// Each module tiles its parameter/title face with separate input/output faces.
// Include each face's content inset when choosing side-by-side versus stacked.
struct ModulePortLayout {
  ModuleGroupRect input{}, output{};
  int inputColumns = 1, outputColumns = 1;
  float height = 0;
};
inline ModulePortLayout modulePortLayout(int inputs, int outputs, float width,
                                         float rowHeight = 40) {
  ModulePortLayout p;
  auto rows = [](int count, int cols) { return (count + cols - 1) / cols; };
  int columns = std::max(1, int((width - 12) / 22));
  p.inputColumns = std::max(1, std::min(inputs, columns));
  p.outputColumns = std::max(1, std::min(outputs, columns));
  bool beside = inputs && outputs && width >= 72;
  if (beside) {
    int total = std::max(2, int((width - 24) / 22));
    int inCols = std::max(1, std::min(inputs, total / 2));
    int outCols = std::max(1, std::min(outputs, total - inCols));
    inCols = std::max(1, std::min(inputs, total - outCols));
    beside = std::max(rows(inputs, inCols), rows(outputs, outCols)) <=
             rows(inputs, columns) + rows(outputs, columns);
    if (beside) {
      p.inputColumns = inCols;
      p.outputColumns = outCols;
    }
  }
  float inHeight = inputs ? 10 + rows(inputs, p.inputColumns) * rowHeight : 0;
  float outHeight =
      outputs ? 10 + rows(outputs, p.outputColumns) * rowHeight : 0;
  if (beside) {
    p.height = std::max(inHeight, outHeight);
    float split =
        12 + (width - 24) * p.inputColumns / (p.inputColumns + p.outputColumns);
    p.input = {0, 0, split, p.height};
    p.output = {split, 0, width - split, p.height};
  } else {
    p.height = inHeight + outHeight;
    p.input = {0, 0, inputs ? width : 0, inHeight};
    p.output = {0, inHeight, outputs ? width : 0, outHeight};
  }
  return p;
}
// Partition the panel into content-weighted tiles. Each split can run across
// or down the panel; sparse modules are not stretched to a whole row/column.
inline std::vector<ModuleGroupRect> moduleGroupLayout(
    const std::vector<ModuleGroupCount>& groups, float width, float height,
    const std::vector<ModuleGroupRect>& previous = {}) {
  if (groups.empty() || width < 24 || height < 24) return {};
  const float gap = 2;
  struct Plan {
    std::vector<ModuleGroupRect> cells;
    float cost = 0;
    bool fits = true;
  };
  float bestScore = INFINITY;
  std::vector<ModuleGroupRect> bestCells;
  for (int unit = 60; unit >= 16; unit -= 2) {
    const float caption = unit >= 24 ? 14.f : 2.f;
    const float portRow = unit >= 24 ? 40.f : 24.f;
    std::vector<float> weights;
    for (const auto& g : groups)
      weights.push_back(30.f * std::max(36, unit + 12) +
                        (g.params + g.extraWeight) * (unit + 2) *
                            (unit + caption) +
                        (g.inputs + g.outputs) * 36.f * (portRow + 10));
    std::function<Plan(int, int, ModuleGroupRect, int)> pack;
    pack = [&](int begin, int end, ModuleGroupRect area, int depth) -> Plan {
      if (end - begin == 1) {
        const auto& g = groups[begin];
        float inner = area.width - 12;
        int cols = std::max(1, int(inner / (unit + 2)));
        auto ports = modulePortLayout(g.inputs, g.outputs, area.width, portRow);
        float neededHeight = 30 +
                             ((g.params + cols - 1) / cols) * (unit + caption) +
                             ports.height;
        float neededWidth = g.params ? unit + 12.f : 36.f;
        float shortage =
            std::max(0.f, neededWidth / std::max(1.f, area.width) - 1) +
            std::max(0.f, neededHeight / std::max(1.f, area.height) - 1);
        float aspect =
            std::log(std::max(1.f, area.width) / std::max(1.f, area.height));
        Plan leaf;
        leaf.cells.push_back(area);
        leaf.cost = shortage * 10000.f +
                    aspect * aspect * aspect * aspect * (g.params ? 1.f : 3.f);
        // Compare matching module faces only. Feasibility still wins.
        if (previous.size() == groups.size() && previous[begin].width > 0) {
          auto p = previous[begin];
          float dx = (area.x - p.x) / width, dy = (area.y - p.y) / height;
          float dw = (area.width - p.width) / width,
                dh = (area.height - p.height) / height;
          leaf.cost += 12.f * (dx * dx + dy * dy + dw * dw + dh * dh);
        }
        leaf.fits = area.width >= neededWidth && area.height >= neededHeight;
        return leaf;
      }
      float total = 0;
      for (int i = begin; i < end; ++i) total += weights[i];
      int split = begin + 1;
      float before = weights[begin],
            difference = std::abs(before - total * .5f);
      float sum = before;
      for (int i = begin + 1; i < end - 1; ++i) {
        sum += weights[i];
        if (std::abs(sum - total * .5f) < difference) {
          split = i + 1;
          before = sum;
          difference = std::abs(sum - total * .5f);
        }
      }
      Plan best;
      best.cost = INFINITY;
      // Bound work for unusually large collections. The first four levels
      // explore both directions; deeper splits follow the longer dimension.
      int radius = depth < 2 && end - begin <= 12 ? 1 : 0;
      for (int division = std::max(begin + 1, split - radius);
           division <= std::min(end - 1, split + radius); ++division) {
        float share = 0;
        for (int i = begin; i < division; ++i) share += weights[i];
        for (int axis = 0; axis < 2; ++axis) {
          if (depth >= 4 && axis != (area.height > area.width ? 1 : 0))
            continue;
          ModuleGroupRect a = area, b = area;
          float length = (axis ? area.height : area.width) - gap;
          if (length <= 0) continue;
          float cut = length * share / total;
          if (axis) {
            a.height = cut;
            b.y += cut + gap;
            b.height = length - cut;
          } else {
            a.width = cut;
            b.x += cut + gap;
            b.width = length - cut;
          }
          auto left = pack(begin, division, a, depth + 1);
          auto right = pack(division, end, b, depth + 1);
          bool fits = left.fits && right.fits;
          float cost = left.cost + right.cost;
          if (best.cells.empty() || (fits && !best.fits) ||
              (fits == best.fits && cost < best.cost)) {
            best = std::move(left);
            best.cells.insert(best.cells.end(), right.cells.begin(),
                              right.cells.end());
            best.fits = fits;
            best.cost = cost;
          }
        }
      }
      if (best.cells.empty()) best.fits = false;
      return best;
    };
    auto plan = pack(0, int(groups.size()), {0, 0, width, height}, 0);
    if (plan.fits) {
      // A slightly smaller control is preferable to an almost empty tower.
      float score = plan.cost / groups.size() + 2.f * std::log(60.f / unit) +
                    (unit < 24 ? 3.f : 0.f);
      if (score < bestScore) {
        bestScore = score;
        bestCells = std::move(plan.cells);
      }
    }
  }
  return bestCells;
}
}  // namespace beekapoo
