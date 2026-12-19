#pragma once
#include "PatchSaves.hpp"
#include "VersionTree.hpp"
#if defined(ARCH_WIN)
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#else
#include <sys/stat.h>
#if defined(ARCH_LIN)
#include <fcntl.h>
#include <sys/syscall.h>
#include <unistd.h>
#endif
#endif

namespace cssettings {
// Never substitute POSIX ctime (metadata change) for the birth time.
inline bool metadata(const std::string& path, Version& v) {
#ifdef ARCH_WIN
  WIN32_FILE_ATTRIBUTE_DATA info;
  if (!GetFileAttributesExW(string::UTF8toUTF16(path).c_str(),
                            GetFileExInfoStandard, &info) ||
      (info.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY))
    return false;
  auto seconds = [](FILETIME ft) -> std::time_t {
    uint64_t ticks = (uint64_t(ft.dwHighDateTime) << 32) | ft.dwLowDateTime;
    return ticks ? ticks / 10000000ULL - 11644473600ULL : 0;
  };
  v.created = seconds(info.ftCreationTime);
  v.modified = seconds(info.ftLastWriteTime);
  v.bytes = (uint64_t(info.nFileSizeHigh) << 32) | info.nFileSizeLow;
#else
  struct stat st;
  if (stat(path.c_str(), &st) || !S_ISREG(st.st_mode)) return false;
  v.bytes = st.st_size;
  v.modified = st.st_mtime;
#ifdef ARCH_MAC
  v.created = st.st_birthtimespec.tv_sec;
#elif defined(SYS_statx) && defined(STATX_BTIME)
  struct statx extra{};
  if (syscall(SYS_statx, AT_FDCWD, path.c_str(), 0, STATX_BTIME, &extra) == 0 &&
      (extra.stx_mask & STATX_BTIME))
    v.created = extra.stx_btime.tv_sec;
#endif
#endif
  v.path = path;
  return true;
}

inline std::string originalFilename(const std::string& dir) {
  json_error_t error;
  auto* marker = json_load_file(
      system::join(dir, PatchSaves::folderMarker()).c_str(), 0, &error);
  if (!marker) return {};
  auto* initial = json_string_value(json_object_get(marker, "initialFile"));
  std::string name = initial ? initial : "";
  if (json_integer_value(json_object_get(marker, "computerscarePatchFolder")) !=
          1 ||
      name.find_first_of("/\\:") != std::string::npos)
    name.clear();
  json_decref(marker);
  return name;
}
inline Version* scanVersions(VersionTree& tree, const std::string& path) {
  auto stem = system::getStem(path), root = family(stem);
  auto* current = tree.add(stem);
  auto add = [&](const std::string& file) {
    if (string::lowercase(system::getExtension(file)) != ".vcv") return;
    auto name = system::getStem(file);
    if (family(name) != root ||
        (tree.entries.count(name) && !tree.entries.at(name).path.empty()))
      return;
    Version data;
    if (!metadata(file, data)) return;
    auto* item = tree.add(name);
    item->path = file;
    item->modified = data.modified;
    item->created = data.created;
    item->bytes = data.bytes;
  };
  metadata(path, *current);
  auto dir = system::getDirectory(path);
  auto scan = [&](const std::string& folder) {
    for (auto& file : system::getEntries(folder)) add(file);
  };
  scan(dir);
  // A managed folder usually leaves the original patch one level above it.
  auto initial = originalFilename(dir);
  if (!initial.empty()) add(system::join(system::getDirectory(dir), initial));
  auto child = system::join(dir, stem);
  if (originalFilename(child) == system::getFilename(path)) scan(child);
  tree.prepare(current);
  return current;
}
}  // namespace cssettings
