#pragma once
#include <osdialog.h>

#include <history.hpp>
#include <patch.hpp>
#include <stdexcept>

#include "../PatchSaveNaming.hpp"
#include "Settings.hpp"
#include "VersionFolders.hpp"

namespace cssettings {
// One pending branch name shared by the panel, toolbar, logo menu and
// shortcuts.
struct PatchSaves {
  std::string plannedSource, plannedDirectory;
  unsigned branchStart = 0;
  struct SaveTargets {
    std::string version, branch;
  };
  void writeJson(const std::string& path, json_t* value) {
    std::string temporary = path + ".tmp";
    int result = json_dump_file(value, temporary.c_str(), JSON_INDENT(2));
    json_decref(value);
    if (result != 0 || !system::rename(temporary, path)) {
      system::remove(temporary);
      throw std::runtime_error("Could not write " + path);
    }
  }
  void prepare(const VersionFolders& folders) {
    const auto& directory = folders.destination;
    if (!system::isDirectory(directory) &&
        !system::createDirectories(directory))
      throw std::runtime_error("Could not create patch folder: " + directory);
    if (prefs.naming.location != Project || directory == folders.versions)
      return;
    auto path = system::join(directory, folderMarker());
    if (system::exists(path)) {
      if (originalFilename(directory).empty())
        throw std::runtime_error("Unrecognized patch-folder marker: " + path);
      return;
    }
    auto* marker = json_pack("{s:i,s:s}", "computerscarePatchFolder", 1,
                             "initialFile", folders.initial.c_str());
    writeJson(path, marker);
  }
  SaveTargets plan(const VersionFolders& folders, const std::string& source,
                   const std::string& word = "") {
    const auto& directory = folders.destination;
    if (source != plannedSource || directory != plannedDirectory) {
      plannedSource = source;
      plannedDirectory = directory;
      branchStart = random::u32() % prefs.naming.vocabulary().size();
    }
    auto existing = folders.names();
    auto stem = system::getStem(source);
    SaveTargets targets;
    targets.version =
        system::join(directory, nextFilename(stem, existing, prefs.naming));
    BranchCandidates candidates(stem, existing, branchStart);
    auto name =
        word.empty() ? candidates.next(prefs.naming) : candidates.named(word);
    if (!name.empty()) targets.branch = system::join(directory, name);
    return targets;
  }
  SaveTargets saveTargets(const std::string& source,
                          const std::string& word = "") {
    return plan(VersionFolders(source, prefs.naming.location), source, word);
  }
  std::string saveTooltip(bool branch) {
    const auto& source = APP->patch->path;
    if (source.empty()) return "Choose a filename first";
    try {
      auto targets = saveTargets(source);
      auto file = branch ? targets.branch : targets.version;
      if (file.empty()) return "Choose a shorter branch name or more words.";
      auto dir = system::getDirectory(file);
      return system::getFilename(source) + " → " + system::getFilename(file) +
             "\n" +
             (system::isDirectory(dir) ? "Folder: " : "Create folder: ") + dir +
             (branch ? "\nShift-click to name the branch" : "");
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
                                    source.empty()        ? "Choose filename…"
                                    : prefs.naming.prompt ? "Choose name…"
                                    : targets.branch.empty()
                                        ? "Name too long"
                                        : system::getFilename(targets.branch),
                                    [this] { savePatch(true); }));
    } catch (const std::exception& error) {
      menu->addChild(createMenuLabel(error.what()));
    }
    menu->addChild(createMenuItem("Save named branch…", "Shift+click Branch",
                                  [] { showBranchEditor(false); }));
    menu->addChild(createMenuItem(
        "Save snapshot", "Keep current patch",
        [this] { savePatch(false, true); }, source.empty()));
    menu->addChild(createMenuItem(
        "Browse versions…", prefs.shortcuts ? shortcutName(GLFW_KEY_V) : "",
        showVersions, source.empty()));
    menu->addChild(new MenuSeparator);
    menu->addChild(createSubmenuItem("Versioning preferences", "",
                                     appendVersionPreferences));
    appendPreferences(menu);
    if (!APP->patch->path.empty()) {
      try {
        std::string directory =
            VersionFolders(source, prefs.naming.location).destination;
        menu->addChild(createMenuLabel(
            std::string(system::isDirectory(directory) ? "Folder: "
                                                       : "Create folder: ") +
            system::getFilename(directory)));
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
  void writePatch(bool branch, bool snapshot, const std::string& word = "") {
    const std::string source = APP->patch->path;
    if (source.empty()) throw std::runtime_error("Save your patch first.");
    VersionFolders folders(source, prefs.naming.location);
    auto targets = plan(folders, source, word);
    const auto& target = branch ? targets.branch : targets.version;
    if (target.empty())
      throw std::runtime_error("Choose a shorter branch name or more words.");
    prepare(folders);
    if (system::exists(target))
      throw std::runtime_error("File already exists: " + target);
    int previous = APP->history->savedIndex;
    bool keepHistory = snapshot;
    DEFER({
      if (keepHistory) APP->history->savedIndex = previous;
    });
    APP->history->setSaved();
    try {
      APP->patch->save(target);
    } catch (...) {
      keepHistory = true;
      throw;
    }
    if (!snapshot) {
      APP->patch->path = target;
      APP->patch->pushRecentPath(target);
    }
  }
  void savePatch(bool branch, bool snapshot = false) {
    if (branch &&
        (prefs.naming.prompt || (APP->window->getMods() & GLFW_MOD_SHIFT))) {
      showBranchEditor(false);
      return;
    }
    if (APP->patch->path.empty() && !snapshot) APP->patch->saveDialog();
    if (APP->patch->path.empty()) return;
    try {
      writePatch(branch, snapshot);
    } catch (const std::exception& error) {
      showError(error.what());
    }
  }
};
inline PatchSaves& saves() {
  static PatchSaves service;
  return service;
}
}  // namespace cssettings
