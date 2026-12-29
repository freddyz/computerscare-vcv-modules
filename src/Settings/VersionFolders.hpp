#pragma once
#include "VersionTree.hpp"

namespace cssettings {
inline const char* folderMarker() { return ".computerscare-patch-folder.json"; }
inline std::string originalFilename(const std::string& dir) {
  auto path = system::join(dir, folderMarker());
  if (!system::exists(path)) return {};
  auto* marker = json_load_file(path.c_str(), 0, nullptr);
  DEFER({ json_decref(marker); });
  auto* initial = json_string_value(json_object_get(marker, "initialFile"));
  std::string name = initial ? initial : "";
  if (json_integer_value(json_object_get(marker, "computerscarePatchFolder")) !=
          1 ||
      name.find_first_of("/\\:") != std::string::npos || !patchFile(name))
    return {};
  return name;
}

// Read just the adjacent project and Versions directories. The marker ties a
// moved project folder to its original without storing any absolute paths.
struct VersionFolders {
  std::string current, project, versions, destination, initial;
  std::vector<std::string> files;
  PatchStems known;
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
    auto marker = originalFilename(current);
    bool shared = system::getFilename(current) == "Versions" && marker.empty();
    if (!marker.empty()) known.insert(system::getStem(marker));
    bool managed = !marker.empty() && family(system::getStem(marker), known) ==
                                          family(stem, known);
    auto base = (managed || shared) ? parent : current;
    if (managed) collect(system::join(parent, marker));
    scan(base);
    versions = system::join(base, "Versions");
    scan(versions);
    auto root = family(stem, known);
    if (root.empty() || root == "." || root == "..") root = stem;
    initial = system::getFilename(source);
    if (shared) {
      // Find the original alongside Versions, including names like Buchla281.
      for (auto name = stem; !name.empty();) {
        if (system::exists(system::join(base, name + ".vcv"))) {
          initial = name + ".vcv";
          break;
        }
        auto ancestor = parentStem(name, known);
        if (ancestor == name) break;
        name = ancestor;
      }
    }
    auto candidate = system::join(base, root);
    auto exact = system::join(base, system::getStem(initial));
    if (managed || (!shared && (system::getFilename(current) == stem ||
                                system::getFilename(current) == root)))
      project = current;
    else if (system::isDirectory(exact) && originalFilename(exact) == initial)
      project = exact;
    else if (system::isDirectory(candidate) && candidate != versions)
      project = candidate;
    else
      project = exact;
    scan(project);
    if (exact != project && !originalFilename(exact).empty()) scan(exact);
    if (project != candidate && !originalFilename(candidate).empty())
      scan(candidate);
    destination = location == Alongside  ? current
                  : location == Versions ? versions
                                         : project;
  }
  std::vector<std::string> names() const {
    std::vector<std::string> result;
    for (const auto& path : files) result.push_back(system::getFilename(path));
    return result;
  }
};
}  // namespace cssettings
