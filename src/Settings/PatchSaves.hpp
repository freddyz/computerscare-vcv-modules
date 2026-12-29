#pragma once
#include <osdialog.h>

#include <history.hpp>
#include <patch.hpp>
#include <stdexcept>

#include "../PatchSaveNaming.hpp"
#include "Settings.hpp"

namespace cssettings {
// One pending branch name shared by the panel, toolbar, logo menu and
// shortcuts.
struct PatchSaves {
  std::string plannedSource, plannedDirectory;
  unsigned branchStart = 0;
  struct SaveTargets {
    std::string version, branch;
  };
  static const char* folderMarker() {
    return ".computerscare-patch-folder.json";
  }
  static std::string originalFilename(const std::string& dir) {
    json_error_t error;
    auto* marker =
        json_load_file(system::join(dir, folderMarker()).c_str(), 0, &error);
    if (!marker) return {};
    auto* initial = json_string_value(json_object_get(marker, "initialFile"));
    std::string name = initial ? initial : "";
    if (json_integer_value(
            json_object_get(marker, "computerscarePatchFolder")) != 1 ||
        name.find_first_of("/\\:") != std::string::npos)
      name.clear();
    json_decref(marker);
    return name;
  }
  void writeJson(const std::string& path, json_t* value) {
    std::string temporary = path + ".tmp";
    int result = json_dump_file(value, temporary.c_str(), JSON_INDENT(2));
    json_decref(value);
    if (result != 0 || !system::rename(temporary, path)) {
      system::remove(temporary);
      throw std::runtime_error("Could not write " + path);
    }
  }
  bool managedFolder(const std::string& directory) {
    std::string path = system::join(directory, folderMarker());
    if (!system::exists(path)) return false;
    json_error_t error;
    json_t* root = json_load_file(path.c_str(), 0, &error);
    bool valid = root && json_integer_value(json_object_get(
                             root, "computerscarePatchFolder")) == 1;
    if (root) json_decref(root);
    if (!valid)
      throw std::runtime_error("Unrecognized patch-folder marker: " + path);
    return true;
  }
  std::string saveDirectory(const std::string& source, bool create) {
    std::string directory = system::getDirectory(source);
    if (!prefs.folderMode) return directory;
    if (managedFolder(directory)) return directory;
    std::string stem = system::getStem(source);
    // Also reuse a manually created patchxyz/patchxyz.vcv folder.
    if (system::getFilename(directory) != stem)
      directory = system::join(directory, stem);
    if (create) {
      if (!system::isDirectory(directory) &&
          !system::createDirectories(directory))
        throw std::runtime_error("Could not create patch folder: " + directory);
      if (!managedFolder(directory)) {
        json_t* marker = json_object();
        json_object_set_new(marker, "computerscarePatchFolder",
                            json_integer(1));
        json_object_set_new(marker, "initialFile",
                            json_string(system::getFilename(source).c_str()));
        writeJson(system::join(directory, folderMarker()), marker);
      }
    }
    return directory;
  }
  SaveTargets saveTargets(const std::string& source) {
    const std::string directory = saveDirectory(source, false);
    // Keep the random branch choice stable across menus, tooltips and saving.
    if (source != plannedSource || directory != plannedDirectory) {
      plannedSource = source;
      plannedDirectory = directory;
      branchStart =
          random::u32() % unsigned(computerscare::patch_saves::words().size());
    }
    std::vector<std::string> existing;
    if (system::isDirectory(directory))
      for (const auto& path : system::getEntries(directory))
        existing.push_back(system::getFilename(path));
    const auto stem = system::getStem(source);
    SaveTargets targets;
    targets.version = system::join(
        directory, computerscare::patch_saves::nextFilename(stem, existing));
    while (system::exists(targets.version))
      targets.version = system::join(
          directory, computerscare::patch_saves::nextFilename(
                         system::getStem(targets.version), existing));
    auto initial = originalFilename(directory);
    if (!initial.empty()) existing.push_back(initial);
    computerscare::patch_saves::BranchCandidates candidates(stem, existing,
                                                            branchStart);
    do {
      targets.branch = system::join(directory, candidates.next());
    } while (system::exists(targets.branch));
    return targets;
  }
  std::string saveTooltip(bool branch) {
    const auto& source = APP->patch->path;
    if (source.empty())
      return "Current patch: Unsaved\nChoose a filename first";
    try {
      auto targets = saveTargets(source);
      return "Current patch: " + system::getFilename(source) + "\n" +
             (branch ? "Save branch: " : "Save version: ") +
             system::getFilename(branch ? targets.branch : targets.version);
    } catch (const std::exception& error) {
      return error.what();
    }
  }
  void showError(const std::string& message) {
    WARN("Patch save: %s", message.c_str());
    osdialog_message(OSDIALOG_WARNING, OSDIALOG_OK, message.c_str());
  }
  void appendMenu(ui::Menu* menu) {
    menu->addChild(createMenuLabel("Patch saves"));
    const auto source = APP->patch->path;
    menu->addChild(createMenuLabel(
        "Current patch: " + (source.empty() ? std::string("Unsaved")
                                            : system::getFilename(source))));
    try {
      auto targets = source.empty() ? SaveTargets{} : saveTargets(source);
      menu->addChild(createMenuItem("Save version",
                                    source.empty()
                                        ? "Choose filename…"
                                        : system::getFilename(targets.version),
                                    [this] { savePatch(false); }));
      menu->addChild(createMenuItem("Save branch",
                                    source.empty()
                                        ? "Choose filename…"
                                        : system::getFilename(targets.branch),
                                    [this] { savePatch(true); }));
    } catch (const std::exception& error) {
      menu->addChild(createMenuLabel(error.what()));
    }
    menu->addChild(createMenuItem(
        "Browse versions…",
        prefs.shortcuts ? widget::getKeyCommandName(
                              GLFW_KEY_V, RACK_MOD_CTRL | GLFW_MOD_ALT)
                        : "",
        showVersions, source.empty()));
    menu->addChild(new MenuSeparator);
    addToggle(menu, "Save in patch folder", prefs.folderMode);
    appendPreferences(menu);
    if (!APP->patch->path.empty()) {
      try {
        std::string directory = saveDirectory(APP->patch->path, false);
        menu->addChild(
            createMenuLabel("Folder: " + system::getFilename(directory)));
        menu->addChild(createMenuItem(
            revealLabel(), "",
            [directory, source]() {
              if (system::getDirectory(source) == directory)
                revealPatch(source);
              else
                revealPatch(directory, true);
            },
            !system::isDirectory(directory)));
        menu->addChild(createMenuItem("Copy folder path", "", [directory]() {
          glfwSetClipboardString(APP->window->win, directory.c_str());
        }));
      } catch (const std::exception& error) {
        menu->addChild(createMenuLabel(error.what()));
      }
    }
  }
  void savePatch(bool branch) {
    if (APP->patch->path.empty()) APP->patch->saveDialog();
    const std::string source = APP->patch->path;
    if (source.empty()) return;

    int previousSavedIndex = APP->history->savedIndex;
    try {
      saveDirectory(source, true);
      const auto targets = saveTargets(source);
      const auto& target = branch ? targets.branch : targets.version;
      // Match Rack Save As: serialize a clean history state; restore on
      // failure.
      APP->history->setSaved();
      APP->patch->save(target);
      APP->patch->path = target;
      APP->patch->pushRecentPath(target);
    } catch (const std::exception& error) {
      APP->history->savedIndex = previousSavedIndex;
      showError(error.what());
    }
  }
};
inline PatchSaves& saves() {
  static PatchSaves service;
  return service;
}
}  // namespace cssettings
