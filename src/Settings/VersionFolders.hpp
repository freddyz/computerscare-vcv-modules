#pragma once
#include "VersionTree.hpp"

namespace cssettings {
struct VersionFolders {
  std::string current, project, versions, destination;
  std::vector<std::string> files;
  PatchStems known;
  std::string branchParent;
  std::unordered_set<std::string> scanned;
  void collect(const std::string& path) {
    auto file = system::getFilename(path);
    if (!patchFile(file)) return;
    files.push_back(path);
    known.insert(system::getStem(path));
  }
  void scan(const std::string& path) {
    if (!scanned.insert(path).second || !system::isDirectory(path)) return;
    for (auto& entry : system::getEntries(path)) collect(entry);
  }
  explicit VersionFolders(const std::string& source, int location) {
    current = system::getDirectory(source);
    auto stem = system::getStem(source);
    if (stem.empty() || stem == "." || stem == "..")
      throw std::runtime_error("Choose a patch filename first.");
    collect(source);
    // The save location depends on the open file, never on family inference.
    bool shared = foldedFilename(system::getFilename(current)) == "versions";
    auto home = shared ? system::getDirectory(current) : current;
    versions = shared ? current : system::join(home, "Versions");
    scan(home);
    auto folder = system::getFilename(home);
    // A folder called take is also evidence for a branch like take-blue,
    // even when the original take.vcv has been moved away.
    bool inserted = known.insert(folder).second;
    auto localRoot = family(stem, known);
    bool matches = (folder == stem ||
                    (!localRoot.empty() && family(folder, known) == localRoot));
    if (inserted && !matches) known.erase(folder);
    if (inserted && matches && branchBase(stem, known) == folder &&
        stem != folder)
      branchParent = folder;
    bool siblings = !matches && !shared && hasRelatedPatch(stem, known);
    if (shared && !matches) {
      // A lone original next to Versions isn't a renamed project. Two
      // related files in that directory are the same evidence as opening
      // either of them directly. files[0] is the open file in Versions.
      int related = 0;
      auto homeRoot = family(stem, known);
      for (size_t i = 1; i < files.size() && !homeRoot.empty(); ++i) {
        if (family(system::getStem(files[i]), known) == homeRoot &&
            ++related == 2) {
          siblings = true;
          break;
        }
      }
    }
    scan(versions);
    auto base = matches ? system::getDirectory(home) : home;
    scan(base);
    if (matches) scan(system::join(base, "Versions"));
    auto root = family(stem, known);
    if (root.empty() || root == "." || root == "..") root = stem;
    auto initial = stem;
    if (shared && !matches) {
      // Find the original alongside Versions, including names like Buchla281.
      for (auto name = stem; !name.empty();) {
        if (system::exists(system::join(base, name + ".vcv"))) {
          initial = name;
          break;
        }
        auto ancestor = parentStem(name, known);
        if (ancestor == name) break;
        name = ancestor;
      }
    }
    auto candidate = system::join(base, root);
    auto exact = system::join(base, initial);
    // Prefer an established project over loose siblings outside it.
    if (matches)
      project = home;
    else if (system::isDirectory(exact))
      project = exact;
    else if (system::isDirectory(candidate) && candidate != versions)
      project = candidate;
    else
      project = siblings ? home : exact;
    // A project may have its own Versions folder as well as older saves
    // alongside the original. Only inspect these specific directories.
    for (const auto& dir : {project, candidate}) {
      scan(dir);
      if (dir != versions) scan(system::join(dir, "Versions"));
    }
    destination = location == Alongside  ? current
                  : location == Versions ? versions
                                         : project;
  }
  std::vector<std::string> names() const {
    std::vector<std::string> result;
    for (const auto& path : files) result.push_back(system::getFilename(path));
    // BranchCandidates also needs the folder evidence for unnumbered parents.
    if (!branchParent.empty()) result.push_back(branchParent + ".vcv");
    return result;
  }
};
}  // namespace cssettings
