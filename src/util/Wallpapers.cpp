#include "Wallpapers.h"

#include <Bitmap.h>
#include <FsHelpers.h>
#include <HalStorage.h>
#include <Logging.h>

#include "CrossPointState.h"

namespace {
constexpr size_t MAX_NAME_LEN = 256;

// Calls visit(name) for each usable wallpaper until it returns false.
template <typename Visit>
void forEachWallpaper(Visit visit) {
  auto dir = Storage.open(wallpapers::DIRECTORY);
  if (!dir || !dir.isDirectory()) return;
  char name[MAX_NAME_LEN];
  for (auto file = dir.openNextFile(); file; file = dir.openNextFile()) {
    if (file.isDirectory()) continue;
    file.getName(name, sizeof(name));
    if (name[0] == '\0' || name[0] == '.' || !FsHelpers::hasBmpExtension(name)) continue;
    Bitmap bitmap(file);
    if (bitmap.parseHeaders() != BmpReaderError::Ok) continue;
    if (!visit(name)) return;
  }
}
}  // namespace

namespace wallpapers {

std::string at(const size_t index) {
  std::string first;
  std::string found;
  size_t position = 0;
  forEachWallpaper([&](const char* name) {
    if (position == 0) first = name;
    if (position++ != index) return true;
    found = name;
    return false;
  });
  return found.empty() ? first : found;
}

std::string selected() {
  const std::string& stored = APP_STATE.sleepWallpaper;
  if (!stored.empty() && Storage.exists((std::string(DIRECTORY) + "/" + stored).c_str())) return stored;
  return at(0);
}

void selectNext() {
  const std::string current = selected();
  std::string first;
  std::string next;
  bool passedCurrent = false;
  forEachWallpaper([&](const char* name) {
    if (first.empty()) first = name;
    if (passedCurrent) {
      next = name;
      return false;
    }
    passedCurrent = current == name;
    return true;
  });
  APP_STATE.sleepWallpaper = next.empty() ? first : next;
  APP_STATE.saveToFile();
  LOG_DBG("WALL", "Selected wallpaper: %s", APP_STATE.sleepWallpaper.c_str());
}

}  // namespace wallpapers
