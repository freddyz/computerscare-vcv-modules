#include "Settings/Settings.hpp"
#ifdef ARCH_WIN
#include <shlobj.h>
#include <windows.h>
#else
#include <spawn.h>
#include <sys/wait.h>

#include <cerrno>
#include <thread>
#ifdef ARCH_MAC
#include <crt_externs.h>
#else
extern char** environ;
#endif
#endif

namespace cssettings {
const char* revealLabel() {
#ifdef ARCH_MAC
  return "Show in Finder";
#elif defined(ARCH_WIN)
  return "Show in Explorer";
#else
  return "Open Containing Folder";
#endif
}

void revealPatch(const std::string& path, bool directory) {
  if (path.empty()) return;
  auto absolute = system::getAbsolute(path);
#ifdef ARCH_WIN
  auto wide = string::UTF8toUTF16(absolute);
  std::replace(wide.begin(), wide.end(), L'/', L'\\');
  HRESULT init = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
  auto* item = ILCreateFromPathW(wide.c_str());
  HRESULT result =
      item ? SHOpenFolderAndSelectItems(item, 0, nullptr, 0) : E_FAIL;
  if (item) ILFree(item);
  if (SUCCEEDED(init)) CoUninitialize();
  if (FAILED(result))
    system::openDirectory(directory ? absolute
                                    : system::getDirectory(absolute));
#else
  // Pass the path as one argument, including any shell metacharacters.
#ifdef ARCH_MAC
  char command[] = "/usr/bin/open", option[] = "-R";
  char* args[] = {command, option, &absolute[0], nullptr};
  auto env = *_NSGetEnviron();
#else
  if (!directory) absolute = system::getDirectory(absolute);
  char command[] = "xdg-open";
  char* args[] = {command, &absolute[0], nullptr};
  auto env = environ;
#endif
  pid_t child;
  int error = posix_spawnp(&child, command, nullptr, nullptr, args, env);
  if (error) {
    WARN("Could not launch %s (%d)", command, error);
    return;
  }
  std::thread([child] {
    while (waitpid(child, nullptr, 0) < 0 && errno == EINTR) {
    }
  }).detach();
#endif
}
}  // namespace cssettings
