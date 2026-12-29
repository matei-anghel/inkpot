#include "LegacyInkpotImport.h"

#include <Epub.h>
#include <FsHelpers.h>
#include <HalStorage.h>
#include <Logging.h>
#include <Memory.h>
#include <Serialization.h>

#include <algorithm>
#include <string>
#include <vector>

#include "CrossPointSettings.h"
#include "CrossPointState.h"
#include "OpdsServerStore.h"
#include "RecentBooksStore.h"
#include "WifiCredentialStore.h"
#include "util/Wallpapers.h"

namespace {
using S = CrossPointSettings;

constexpr char SETTINGS_BIN[] = "/.crosspoint/settings.bin";
constexpr char STATE_BIN[] = "/.crosspoint/state.bin";
constexpr char RECENT_BIN[] = "/.crosspoint/recent.bin";
constexpr char WIFI_BIN[] = "/.crosspoint/wifi.bin";
constexpr size_t MAX_TEXT = 512;

// Opens path when its successor is missing.
bool openLegacy(const char* path, const char* successor, HalFile& file) {
  return !Storage.exists(successor) && Storage.exists(path) && Storage.openFileForRead("IMP", path, file);
}

// The fork's settings.bin in file order. Upstream used the same name and
// version for other layouts; the field count tells them apart.
struct LegacySettings {
  uint8_t sleepScreen, extraParagraphSpacing, shortPwrBtn, statusBar, orientation, frontButtonLayout, sideButtonLayout,
      fontFamily, fontSize, lineSpacing, paragraphAlignment, sleepTimeout, refreshFrequency, screenMargin, coverMode;
  std::string opdsUrl;
  uint8_t textAntiAliasing, hideBattery, longPressChapterSkip, hyphenation;
  std::string opdsUser, opdsPassword;
  uint8_t coverFilter;

  bool read(HalFile& file) {
    using serialization::tryReadPod;
    using serialization::tryReadString;
    constexpr uint8_t VERSION = 1;
    constexpr uint8_t FIELD_COUNT = 25;
    uint8_t version = 0;
    uint8_t count = 0;
    if (!tryReadPod(file, version) || !tryReadPod(file, count) || version != VERSION || count != FIELD_COUNT) {
      return false;
    }
    for (uint8_t* field : {&sleepScreen, &extraParagraphSpacing, &shortPwrBtn, &statusBar, &orientation,
                           &frontButtonLayout, &sideButtonLayout, &fontFamily, &fontSize, &lineSpacing,
                           &paragraphAlignment, &sleepTimeout, &refreshFrequency, &screenMargin, &coverMode}) {
      if (!tryReadPod(file, *field)) return false;
    }
    if (!tryReadString(file, opdsUrl, MAX_TEXT)) return false;
    for (uint8_t* field : {&textAntiAliasing, &hideBattery, &longPressChapterSkip, &hyphenation}) {
      if (!tryReadPod(file, *field)) return false;
    }
    return tryReadString(file, opdsUser, MAX_TEXT) && tryReadString(file, opdsPassword, MAX_TEXT) &&
           tryReadPod(file, coverFilter);
  }
};

void setIfBelow(uint8_t& target, const uint8_t value, const uint8_t limit) {
  if (value < limit) target = value;
}

void applyStatusBar(const uint8_t legacy) {
  enum : uint8_t { NONE, NO_PROGRESS, FULL, FULL_WITH_BAR, ONLY_BAR };
  if (legacy > ONLY_BAR) return;
  const bool text = legacy == NO_PROGRESS || legacy == FULL || legacy == FULL_WITH_BAR;
  SETTINGS.statusBarChapterPageCount = legacy == FULL || legacy == FULL_WITH_BAR;
  SETTINGS.statusBarBookProgressPercentage = legacy == FULL;
  SETTINGS.statusBarProgressBar = legacy == FULL_WITH_BAR || legacy == ONLY_BAR ? S::BOOK_PROGRESS : S::HIDE_PROGRESS;
  SETTINGS.statusBarTitle = text ? S::CHAPTER_TITLE : S::HIDE_TITLE;
  SETTINGS.statusBarBattery = text;
}

void applyFrontButtons(const uint8_t legacy) {
  // Role of each physical key, left to right.
  constexpr char LAYOUTS[][5] = {"BCLR", "LRBC", "LBCR", "BCRL"};
  if (legacy >= std::size(LAYOUTS)) return;
  for (uint8_t key = 0; key < 4; ++key) {
    switch (LAYOUTS[legacy][key]) {
      case 'B':
        SETTINGS.frontButtonBack = key;
        break;
      case 'C':
        SETTINGS.frontButtonConfirm = key;
        break;
      case 'L':
        SETTINGS.frontButtonLeft = key;
        break;
      default:
        SETTINGS.frontButtonRight = key;
        break;
    }
  }
}

void importSettings() {
  HalFile file;
  if (!openLegacy(SETTINGS_BIN, S::getFilePath(), file)) return;
  LegacySettings old{};
  if (!old.read(file)) {
    LOG_ERR("IMP", "settings.bin has another layout; keeping defaults");
    return;
  }
  file.close();

  constexpr uint8_t SLEEP_SCREENS[] = {S::DARK, S::LIGHT, S::CUSTOM, S::COVER, S::BLANK};
  if (old.sleepScreen < std::size(SLEEP_SCREENS)) SETTINGS.sleepScreen = SLEEP_SCREENS[old.sleepScreen];
  setIfBelow(SETTINGS.sleepScreenCoverMode, old.coverMode, S::SLEEP_SCREEN_COVER_MODE_COUNT);
  setIfBelow(SETTINGS.sleepScreenCoverFilter, old.coverFilter, S::SLEEP_SCREEN_COVER_FILTER_COUNT);
  setIfBelow(SETTINGS.hideBatteryPercentage, old.hideBattery, S::HIDE_BATTERY_PERCENTAGE_COUNT);
  setIfBelow(SETTINGS.refreshFrequency, old.refreshFrequency, S::REFRESH_FREQUENCY_COUNT);
  applyStatusBar(old.statusBar);

  setIfBelow(SETTINGS.fontFamily, old.fontFamily, S::FONT_FAMILY_COUNT);
  if (old.fontSize <= S::LEGACY_FONT_SIZE_MAX) SETTINGS.fontPointSize = 12 + old.fontSize * 2;
  // Tight / Normal / Wide sit one slot higher now that 1.0 exists.
  setIfBelow(SETTINGS.lineSpacing, old.lineSpacing + 1, S::LINE_SPACING_145);
  setIfBelow(SETTINGS.paragraphAlignment, old.paragraphAlignment, S::BOOK_STYLE);
  setIfBelow(SETTINGS.orientation, old.orientation, S::ORIENTATION_COUNT);
  if (old.screenMargin >= S::SCREEN_MARGIN_MIN && old.screenMargin <= S::SCREEN_MARGIN_MAX) {
    SETTINGS.screenMargin = old.screenMargin;
  }
  SETTINGS.extraParagraphSpacing = old.extraParagraphSpacing != 0;
  SETTINGS.textAntiAliasing = old.textAntiAliasing != 0;
  // The old hyphenation value (off by default there) is dropped for the new default.

  applyFrontButtons(old.frontButtonLayout);
  setIfBelow(SETTINGS.sideButtonLayout, old.sideButtonLayout, S::SIDE_BUTTONS_DISABLED);
  SETTINGS.longPressButtonBehavior = old.longPressChapterSkip ? S::CHAPTER_SKIP : S::OFF;
  // Value 3 was the retired orientation cycle.
  SETTINGS.shortPwrBtn = old.shortPwrBtn <= S::PAGE_TURN ? old.shortPwrBtn : static_cast<uint8_t>(S::IGNORE);
  if (old.sleepTimeout < S::SLEEP_TIMEOUT_COUNT) {
    SETTINGS.sleepTimeoutMinutes = S::sleepTimeoutEnumToMinutes(old.sleepTimeout);
  }
  SETTINGS.saveToFile();
  LOG_INF("IMP", "Imported settings.bin");

  if (!old.opdsUrl.empty() && !OPDS_STORE.hasServers()) {
    OpdsServer server;
    server.name = "OPDS";
    server.url = old.opdsUrl;
    server.username = old.opdsUser;
    server.password = old.opdsPassword;
    OPDS_STORE.addServer(server);
  }
}

void importWallpaper() {
  HalFile file;
  if (!openLegacy(STATE_BIN, CrossPointState::getFilePath(), file)) return;
  uint8_t version = 0;
  std::string openBook;
  uint8_t index = 0;
  if (!serialization::tryReadPod(file, version) || version != 2 ||
      !serialization::tryReadString(file, openBook, MAX_TEXT) || !serialization::tryReadPod(file, index)) {
    return;
  }
  file.close();
  APP_STATE.sleepWallpaper = wallpapers::at(index);
  APP_STATE.saveToFile();
}

void importRecentBooks() {
  HalFile file;
  if (!openLegacy(RECENT_BIN, RecentBooksStore::getFilePath(), file)) return;
  uint8_t version = 0;
  uint8_t count = 0;
  if (!serialization::tryReadPod(file, version) || version != 2 || !serialization::tryReadPod(file, count)) return;
  std::vector<RecentBook> books;
  books.reserve(std::min<size_t>(count, RecentBooksStore::MAX_RECENT_BOOKS));
  for (uint8_t i = 0; i < count && books.size() < RecentBooksStore::MAX_RECENT_BOOKS; ++i) {
    RecentBook book;
    if (!serialization::tryReadString(file, book.path, MAX_TEXT) ||
        !serialization::tryReadString(file, book.title, MAX_TEXT) ||
        !serialization::tryReadString(file, book.author, MAX_TEXT)) {
      break;
    }
    books.push_back(std::move(book));
  }
  file.close();

  // addBook() puts each entry first, so the newest goes last.
  for (auto book = books.rbegin(); book != books.rend(); ++book) {
    if (!Storage.exists(book->path.c_str())) continue;
    std::string cover;
    if (FsHelpers::hasReflowableBookExtension(book->path)) {
      auto epub = makeUniqueNoThrow<Epub>(book->path, "/.crosspoint");
      if (epub) {
        cover = epub->getThumbBmpPath();
      } else {
        LOG_ERR("IMP", "OOM: cover path");
      }
    }
    if (book->title.empty()) book->title = book->path.substr(book->path.find_last_of('/') + 1);
    RECENT_BOOKS.addBook(book->path, book->title, book->author, cover);
  }
  LOG_INF("IMP", "Imported %u recent books", static_cast<unsigned>(books.size()));
}

void importWifi() {
  HalFile file;
  if (!openLegacy(WIFI_BIN, WifiCredentialStore::getFilePath(), file)) return;
  uint8_t version = 0;
  uint8_t count = 0;
  if (!serialization::tryReadPod(file, version) || version != 1 || !serialization::tryReadPod(file, count)) return;
  std::vector<WifiCredential> networks;
  for (uint8_t i = 0; i < count; ++i) {
    WifiCredential network;
    if (!serialization::tryReadString(file, network.ssid, MAX_TEXT) ||
        !serialization::tryReadString(file, network.password, MAX_TEXT)) {
      break;
    }
    constexpr char KEY[] = "CrossPoint";
    for (size_t c = 0; c < network.password.size(); ++c) network.password[c] ^= KEY[c % (sizeof(KEY) - 1)];
    networks.push_back(std::move(network));
  }
  file.close();
  for (const auto& network : networks) WIFI_STORE.addCredential(network.ssid, network.password);
  LOG_INF("IMP", "Imported %u Wi-Fi networks", static_cast<unsigned>(networks.size()));
}
}  // namespace

void legacyimport::run() {
  importWallpaper();
  importSettings();
  importRecentBooks();
  importWifi();
}
