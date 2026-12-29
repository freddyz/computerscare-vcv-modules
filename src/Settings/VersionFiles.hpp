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

inline Version* scanVersions(VersionTree& tree, const std::string& path) {
  // Index stems before grouping, independent of directory iteration order.
  auto stem = system::getStem(path);
  auto dir = system::getDirectory(path);
  std::vector<std::string> files;
  auto collect = [&](const std::string& file) {
    if (string::lowercase(system::getExtension(file)) != ".vcv") return;
    tree.known.insert(system::getStem(file));
    files.push_back(file);
  };
  collect(path);
  for (auto& file : system::getEntries(dir)) collect(file);
  auto initial = PatchSaves::originalFilename(dir);
  if (!initial.empty())
    collect(system::join(system::getDirectory(dir), initial));
  auto child = system::join(dir, stem);
  if (PatchSaves::originalFilename(child) == system::getFilename(path))
    for (auto& file : system::getEntries(child)) collect(file);
  auto root = family(stem, tree.known);
  auto* current = tree.add(stem);
  for (auto& file : files) {
    auto name = system::getStem(file);
    if (family(name, tree.known) != root ||
        (tree.entries.count(name) && !tree.entries.at(name).path.empty()))
      continue;
    Version data;
    if (!metadata(file, data)) continue;
    auto* item = tree.add(name);
    item->path = file;
    item->modified = data.modified;
    item->created = data.created;
    item->bytes = data.bytes;
  }
  tree.prepare(current);
  return current;
}
}  // namespace cssettings
