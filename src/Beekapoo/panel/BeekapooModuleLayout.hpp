#pragma once
#include <algorithm>
#include <cmath>
#include <vector>

namespace beekapoo {
struct ModuleGroupCount {
  int params = 0, inputs = 0, outputs = 0;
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
// Ordered shelves of module blocks. Try larger controls first, then add columns
// as width permits. Short final rows share the available width.
inline std::vector<ModuleGroupRect> moduleGroupLayout(
    const std::vector<ModuleGroupCount>& groups, float width, float height) {
  if (groups.empty() || width < 24 || height < 24) return {};
  const float gap = 2;
  for (int unitPixels = 60; unitPixels >= 16; unitPixels -= 2) {
    const float unit = unitPixels;
    int bestColumns = 0;
    float bestRequired = INFINITY;
    std::vector<float> bestRows;
    for (int columns = 1;
         columns <=
         std::min(int(groups.size()), int((width + gap) / (unit + 12 + gap)));
         ++columns) {
      std::vector<float> rows;
      bool fits = true;
      for (int first = 0; first < int(groups.size()); first += columns) {
        int count = std::min(columns, int(groups.size()) - first);
        float innerWidth = (width - gap * (count - 1)) / count - 12;
        if (innerWidth < std::max(16.f, unit)) {
          fits = false;
          break;
        }
        int pcols = std::max(1, int(innerWidth / (unit + 2)));
        float row = 0;
        for (int i = first; i < first + count; ++i) {
          auto g = groups[i];
          int pr = (g.params + pcols - 1) / pcols;
          auto ports = modulePortLayout(g.inputs, g.outputs, innerWidth + 12,
                                        unit >= 24 ? 40.f : 24.f);
          row = std::max(
              row, 24.f + pr * (unit + (unit >= 24 ? 14 : 2)) + ports.height);
        }
        rows.push_back(row);
      }
      if (!fits) continue;
      float required = gap * (rows.size() - 1);
      for (float row : rows) required += row;
      if (required <= height && required < bestRequired) {
        bestRequired = required;
        bestColumns = columns;
        bestRows = rows;
      }
    }
    if (!bestColumns) continue;
    std::vector<ModuleGroupRect> result;
    float y = 0;
    float extra = (height - bestRequired) / bestRows.size();
    for (int first = 0, row = 0; first < int(groups.size());
         first += bestColumns, ++row) {
      int count = std::min(bestColumns, int(groups.size()) - first);
      float w = (width - gap * (count - 1)) / count, h = bestRows[row] + extra;
      for (int col = 0; col < count; ++col)
        result.push_back({col * (w + gap), y, w, h});
      y += h + gap;
    }
    return result;
  }
  return {};
}
}  // namespace beekapoo
