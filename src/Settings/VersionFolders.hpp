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
    scan(current);
    auto parent = system::getDirectory(current);
    auto folder = system::getFilename(current);
    bool shared = folder == "Versions";
    // A folder called take is also evidence for a branch like take-blue,
    // even when the original take.vcv has been moved away.
    bool inserted = !shared && known.insert(folder).second;
    auto localRoot = family(stem, known);
    bool matches =
        !shared && (folder == stem ||
                    (!localRoot.empty() && family(folder, known) == localRoot));
    if (inserted && !matches) known.erase(folder);
    if (inserted && matches && branchBase(stem, known) == folder &&
        stem != folder)
      branchParent = folder;
    bool siblings = !shared && !matches && hasRelatedPatch(stem, known);
    auto base = (matches || shared) ? parent : current;
    scan(base);
    versions = system::join(base, "Versions");
    scan(versions);
    auto root = family(stem, known);
    if (root.empty() || root == "." || root == "..") root = stem;
    auto initial = stem;
    if (shared) {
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
      project = current;
    else if (system::isDirectory(exact))
      project = exact;
    else if (system::isDirectory(candidate) && candidate != versions)
      project = candidate;
    else
      project = siblings ? current : exact;
    scan(project);
    if (candidate != project) scan(candidate);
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
