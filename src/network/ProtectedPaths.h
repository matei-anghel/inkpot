#pragma once

#include <HiddenItems.h>
#include <string.h>
#include <strings.h>

#include <algorithm>
#include <iterator>
#include <string>
#include <string_view>

#include "util/PluginLocations.h"

// Credential stores no web request (file manager, plugin endpoints) or plugin
// manifest may read or write: their secrets are obfuscated with a device
// key, so the files must stay on the device. Mirrors the getFilePath() of
// WifiCredentialStore, OpdsServerStore, KOReaderCredentialStore, OpdsTokenStore,
// LcpPassphraseStore and LcpDeviceStore. Prefix match, so the stores'
// temp/backup siblings are covered too.
namespace protectedpaths {

inline constexpr const char* SENSITIVE_FILES[] = {"/.crosspoint/wifi.json",
                                                  "/.crosspoint/opds.json",
                                                  "/.crosspoint/koreader.json",
                                                  "/.crosspoint/opds_tokens.json",
                                                  "/.crosspoint/lcp_passphrases.json",
                                                  "/.crosspoint/lcp_device.json"};

// Visible root folders the firmware loads from, besides PluginLocations::ROOTS.
inline constexpr const char* DATA_FOLDERS[] = {"/fonts", "/dictionaries"};

// The name SdFat opens for a path segment: it skips leading spaces and drops
// trailing dots and spaces.
inline std::string_view openedName(const std::string_view segment) {
  const size_t first = segment.find_first_not_of(' ');
  const size_t last = segment.find_last_not_of(". ");
  return last == std::string_view::npos ? std::string_view{} : segment.substr(first, last - first + 1);
}

// SdFat also opens a name by its generated 8.3 alias (".crosspoint" is
// CROSSP~1), which no spelling check can map back to the long name.
inline bool isShortAlias(const char* first, const char* last) {
  const char* tilde = static_cast<const char*>(memchr(first, '~', static_cast<size_t>(last - first)));
  if (!tilde || tilde + 1 >= last || tilde[1] < '0' || tilde[1] > '9') return false;
  const char* dot = static_cast<const char*>(memchr(first, '.', static_cast<size_t>(last - first)));
  const size_t base = static_cast<size_t>((dot ? dot : last) - first);
  const size_t ext = dot ? static_cast<size_t>(last - dot - 1) : 0;
  return base <= 8 && ext <= 3;
}

// The path SdFat opens: "//", "/./" and ".." resolved and each name as opened,
// so another spelling cannot dodge a match. Sets shallowAlias when one of the
// first two names is an 8.3 alias.
inline std::string canonicalPath(const char* path, bool& shallowAlias) {
  shallowAlias = false;
  std::string canon;
  canon.reserve(strlen(path) + 1);
  int depth = 0;
  for (const char* seg = path; *seg;) {
    while (*seg == '/') seg++;
    const char* end = strchr(seg, '/');
    const size_t len = end ? static_cast<size_t>(end - seg) : strlen(seg);
    if (len == 2 && seg[0] == '.' && seg[1] == '.') {
      const size_t slash = canon.rfind('/');
      canon.erase(slash == std::string::npos ? 0 : slash);
      if (depth > 0) depth--;
    } else {
      const std::string_view name = openedName({seg, len});
      if (!name.empty()) {
        // The stores sit two levels deep; an alias further down cannot reach one.
        if (depth < 2 && isShortAlias(name.data(), name.data() + name.size())) shallowAlias = true;
        canon += '/';
        canon.append(name);
        depth++;
      }
    }
    seg += len;
  }
  return canon;
}

inline bool isSensitivePath(const char* path) {
  bool shallowAlias;
  const std::string canon = canonicalPath(path, shallowAlias);
  if (shallowAlias) return true;
  // FAT names are case-insensitive.
  return std::any_of(std::begin(SENSITIVE_FILES), std::end(SENSITIVE_FILES),
                     [&canon](const char* file) { return strncasecmp(canon.c_str(), file, strlen(file)) == 0; });
}

// A dotfile or a system folder, by the name SdFat would open. The plugin
// endpoints permit dotfiles, so they do not use this.
inline bool isProtectedName(const std::string_view name) {
  const size_t first = name.find_first_not_of(' ');
  return (first != std::string_view::npos && name[first] == '.') || FsHelpers::isHiddenItem(openedName(name));
}

// A credential store, or any path with a protected name in it.
inline bool isProtectedPath(const char* path) {
  if (isSensitivePath(path)) return true;
  for (const char* seg = path; *seg;) {
    const size_t len = strcspn(seg, "/");
    if (isProtectedName({seg, len})) return true;
    seg += len;
    if (*seg == '/') seg++;
  }
  return false;
}

// A plugin root or anything in it. Browser plugins install and remove plugins
// through the file manager's routes, also in the hidden roots.
inline bool isInPluginRoot(const char* path) {
  if (isSensitivePath(path)) return false;
  bool shallowAlias;
  const std::string canon = canonicalPath(path, shallowAlias);
  return std::any_of(std::begin(PluginLocations::ROOTS), std::end(PluginLocations::ROOTS), [&canon](const char* root) {
    const size_t len = strlen(root);
    return strncasecmp(canon.c_str(), root, len) == 0 && (canon[len] == '\0' || canon[len] == '/');
  });
}

// A visible folder the firmware loads from. The folder itself must not be
// deleted, renamed or moved; its contents may change.
inline bool isDataFolder(const char* path) {
  bool shallowAlias;
  const std::string canon = canonicalPath(path, shallowAlias);
  const auto matches = [&canon](const char* folder) { return strcasecmp(canon.c_str(), folder) == 0; };
  return std::any_of(std::begin(DATA_FOLDERS), std::end(DATA_FOLDERS), matches) ||
         std::any_of(std::begin(PluginLocations::ROOTS), std::end(PluginLocations::ROOTS), matches);
}

// A plugin-supplied path (web request or device.json): absolute, no parent
// refs, not a credential store.
inline bool isPluginPath(const std::string& p) {
  return p.size() > 1 && p[0] == '/' && p.find("..") == std::string::npos && !isSensitivePath(p.c_str());
}

}  // namespace protectedpaths
