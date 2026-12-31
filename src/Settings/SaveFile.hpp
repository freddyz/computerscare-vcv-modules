#pragma once
#include "../Computerscare.hpp"
#ifdef ARCH_WIN
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#else
#include <unistd.h>
#ifdef ARCH_LIN
#include <fcntl.h>
#include <sys/syscall.h>
#endif
#endif

namespace cssettings {
// Rack opens its archive with truncation. Write a private temporary file in
// the destination directory, then publish without replacing a late arrival.
inline bool publishPatch(const std::string& temp, const std::string& target) {
#ifdef ARCH_WIN
  return MoveFileW(string::UTF8toUTF16(temp).c_str(),
                   string::UTF8toUTF16(target).c_str());
#else
#ifdef ARCH_MAC
  if (__builtin_available(macOS 10.12, *))
    if (renamex_np(temp.c_str(), target.c_str(), RENAME_EXCL) == 0) return true;
#elif defined(SYS_renameat2) && defined(RENAME_NOREPLACE)
  if (syscall(SYS_renameat2, AT_FDCWD, temp.c_str(), AT_FDCWD, target.c_str(),
              RENAME_NOREPLACE) == 0)
    return true;
#endif
  // Older filesystems may only support exclusive creation by hard link.
  return ::link(temp.c_str(), target.c_str()) == 0;
#endif
}

template <class Write>
void saveNewFile(const std::string& target, Write write) {
  auto dir = system::getDirectory(target);
  auto temp =
      system::join(dir, ".vatch-" + std::to_string(random::u64()) + ".tmp");
#ifdef ARCH_WIN
  HANDLE file =
      CreateFileW(string::UTF8toUTF16(temp).c_str(), GENERIC_WRITE, 0, nullptr,
                  CREATE_NEW, FILE_ATTRIBUTE_NORMAL, nullptr);
  if (file == INVALID_HANDLE_VALUE)
    throw std::runtime_error("Cannot create a temporary file in " + dir);
  CloseHandle(file);
#else
  auto* file = std::fopen(temp.c_str(), "wbx");
  if (!file)
    throw std::runtime_error("Cannot create a temporary file in " + dir);
  std::fclose(file);
#endif
  DEFER({ system::remove(temp); });
  write(temp);
  if (!publishPatch(temp, target))
    throw std::runtime_error(
        system::exists(target)
            ? "File already exists: " + target
            : "Could not save without replacing an existing file: " + target);
}
}  // namespace cssettings
