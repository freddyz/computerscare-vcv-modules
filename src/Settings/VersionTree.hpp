#pragma once
#include <algorithm>
#include <cstdint>
#include <ctime>
#include <map>

#include "../PatchSaveNaming.hpp"
namespace cssettings {
using namespace computerscare::patch_saves;

// Numbers are siblings. Missing intermediate names remain as groups.
inline std::string parentStem(const std::string& stem,
                              const PatchStems& known = {}) {
  auto parts = splitNumber(stem);
  if (parts.digits.empty()) return branchBase(stem, known);
  auto sep = versionSeparator(parts);
  return parts.base.substr(0, parts.base.size() - sep.size());
}
inline std::string family(std::string stem, const PatchStems& known = {}) {
  for (;;) {
    auto parent = parentStem(stem, known);
    if (parent == stem) return stem;
    stem = parent;
  }
}
inline bool hasRelatedPatch(const std::string& stem, const PatchStems& known) {
  auto root = family(stem, known);
  if (root.empty()) return false;
  for (const auto& other : known)
    if (other != stem && family(other, known) == root) return true;
  return false;
}
struct Version {
  std::string stem, path;
  std::time_t created = 0, modified = 0;
  uint64_t bytes = 0;
  Version* parent = nullptr;
  std::vector<Version*> children;
  bool expanded = false;
  int depth = 0;
};
enum class DateColumn { Default, Created, Modified };
struct DateOrder {
  DateColumn column;
  bool oldest;
  DateOrder(DateColumn c = DateColumn::Default, bool ascending = false)
      : column(c), oldest(ascending) {}
  bool operator()(const Version* a, const Version* b) const {
    auto x = column == DateColumn::Created ? a->created : a->modified;
    auto y = column == DateColumn::Created ? b->created : b->modified;
    // Undated groups and unavailable timestamps stay last in either direction.
    if (!x || !y) return x && !y;
    return oldest ? x < y : x > y;
  }
};
struct VersionTree {
  PatchStems known;
  std::map<std::string, Version> entries;
  Version* root = nullptr;
  Version* add(const std::string& stem) {
    auto inserted = entries.emplace(stem, Version{});
    auto* v = &inserted.first->second;
    if (!inserted.second) return v;
    v->stem = stem;
    auto parent = parentStem(stem, known);
    if (parent == stem)
      root = v;
    else {
      v->parent = add(parent);
      v->parent->children.push_back(v);
      v->depth = v->parent->depth + 1;
    }
    return v;
  }
  void prepare(Version* current) {
    for (auto& pair : entries) {
      auto& children = pair.second.children;
      std::sort(children.begin(), children.end(), [](Version* a, Version* b) {
        auto x = splitNumber(a->stem), y = splitNumber(b->stem);
        if (x.digits.empty() != y.digits.empty()) return !x.digits.empty();
        auto n = normalizedNumber(x.digits), m = normalizedNumber(y.digits);
        if (n != m) return greaterNumber(m, n);
        return a->stem < b->stem;
      });
    }
    for (auto* node = current; node; node = node->parent) node->expanded = true;
  }
  static void append(std::vector<Version*>& rows, Version* node,
                     DateOrder order) {
    if (!node) return;
    if (!node->stem.empty()) rows.push_back(node);
    if (!node->expanded || node->children.empty()) return;
    if (order.column == DateColumn::Default || node->children.size() == 1) {
      for (auto* child : node->children) append(rows, child, order);
      return;
    }
    auto siblings = node->children;
    std::stable_sort(siblings.begin(), siblings.end(), order);
    for (auto* child : siblings) append(rows, child, order);
  }
  std::vector<Version*> list(bool recent, const std::string& search,
                             DateOrder order = {}) {
    std::vector<Version*> rows;
    if (!recent && search.empty()) {
      append(rows, root, order);
      return rows;
    }
    auto fold = [](std::string s) {
      for (char& c : s)
        if (c >= 'A' && c <= 'Z') c += 'a' - 'A';
      return s;
    };
    auto query = fold(search);
    for (auto& p : entries) {
      auto& v = p.second;
      if (!v.path.empty() &&
          fold(v.stem + ".vcv").find(query) != std::string::npos)
        rows.push_back(&v);
    }
    std::stable_sort(rows.begin(), rows.end(), order);
    return rows;
  }
};
}  // namespace cssettings
