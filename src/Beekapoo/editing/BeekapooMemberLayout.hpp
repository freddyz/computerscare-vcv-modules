#pragma once
#include <algorithm>
#include <cstddef>
#include <numeric>
#include <vector>

namespace beekapoo {
struct MemberCell {
  int x;
  int row;
  int width;
};

// Rack links matching panel edges in the same row. Reproduce those links
// with one HP per module and one empty HP between unrelated chains.
inline std::vector<int> hiddenMemberColumns(
    const std::vector<MemberCell>& cells) {
  std::vector<std::size_t> order(cells.size());
  std::iota(order.begin(), order.end(), std::size_t(0));
  std::stable_sort(order.begin(), order.end(),
                   [&](std::size_t a, std::size_t b) {
                     if (cells[a].row != cells[b].row)
                       return cells[a].row < cells[b].row;
                     return cells[a].x < cells[b].x;
                   });
  std::vector<int> columns(cells.size());
  const MemberCell* previous = nullptr;
  int column = 0;
  for (auto i : order) {
    const auto& cell = cells[i];
    if (previous &&
        (previous->row != cell.row || previous->x + previous->width != cell.x))
      ++column;
    columns[i] = column++;
    previous = &cell;
  }
  return columns;
}

inline MemberCell nextMemberCell(const std::vector<MemberCell>& cells) {
  if (cells.empty()) return {0, 0, 0};
  MemberCell next = cells.front();
  for (const auto& cell : cells)
    if (cell.row > next.row ||
        (cell.row == next.row && cell.x + cell.width > next.x + next.width))
      next = cell;
  // Leave one HP so adding a module cannot create an expander connection.
  next.x += next.width + 1;
  next.width = 0;
  return next;
}
}  // namespace beekapoo
