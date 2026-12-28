#include "InkpotTheme.h"

#include <Bitmap.h>
#include <GfxRenderer.h>
#include <HalStorage.h>
#include <I18n.h>

#include <algorithm>
#include <string>
#include <vector>

#include "RecentBooksStore.h"
#include "components/UITheme.h"
#include "fontIds.h"

Rect InkpotTheme::coverSlot(const Rect area) {
  const int width = std::min(area.width, InkpotMetrics::coverSlotWidth);
  const int height = std::min(area.height, InkpotMetrics::values.homeCoverHeight);
  return Rect{area.x + (area.width - width) / 2, area.y + (area.height - height) / 2, width, height};
}

void InkpotTheme::drawRecentBookCover(GfxRenderer& renderer, Rect rect, const std::vector<RecentBook>& recentBooks,
                                      const int, bool& coverRendered, bool& coverBufferStored, bool& bufferRestored,
                                      std::function<bool()> storeCoverBuffer, int) const {
  if (bufferRestored) return;

  if (recentBooks.empty()) {
    const int textHeight = renderer.getLineHeight(UI_12_FONT_ID) + renderer.getLineHeight(UI_10_FONT_ID);
    const int y = rect.y + (rect.height - textHeight) / 2;
    renderer.drawCenteredText(UI_12_FONT_ID, y, tr(STR_NO_OPEN_BOOK));
    renderer.drawCenteredText(UI_10_FONT_ID, y + renderer.getLineHeight(UI_12_FONT_ID), tr(STR_START_READING));
    return;
  }

  const RecentBook& book = recentBooks[0];
  if (!book.coverBmpPath.empty()) {
    HalFile file;
    if (Storage.openFileForRead(
            "HOME", UITheme::getCoverThumbPath(book.coverBmpPath, InkpotMetrics::values.homeCoverHeight), file)) {
      Bitmap bitmap(file);
      if (bitmap.parseHeaders() == BmpReaderError::Ok && drawCoverThumbFill(renderer, bitmap, coverSlot(rect))) {
        coverBufferStored = storeCoverBuffer();
        coverRendered = coverBufferStored;
        return;
      }
    }
  }

  // No cover: title over author, centered as one block.
  const int titleLineHeight = renderer.getLineHeight(UI_12_FONT_ID);
  const int authorLineHeight = renderer.getLineHeight(UI_10_FONT_ID);
  const int textWidth = rect.width - 20;
  const auto lines = renderer.wrappedText(UI_12_FONT_ID, book.title.c_str(), textWidth, 3);
  int height = titleLineHeight * static_cast<int>(lines.size());
  if (!book.author.empty()) height += authorLineHeight * 3 / 2;

  int y = rect.y + (rect.height - height) / 2;
  for (const auto& line : lines) {
    renderer.drawCenteredText(UI_12_FONT_ID, y, line.c_str());
    y += titleLineHeight;
  }
  if (!book.author.empty()) {
    y += authorLineHeight / 2;
    renderer.drawCenteredText(UI_10_FONT_ID, y,
                              renderer.truncatedText(UI_10_FONT_ID, book.author.c_str(), textWidth).c_str());
  }
}

void InkpotTheme::drawButtonMenu(GfxRenderer& renderer, Rect rect, int buttonCount, int selectedIndex,
                                 const std::function<std::string(int index)>& buttonLabel,
                                 const std::function<UIIcon(int index)>&) const {
  constexpr int tileHeight = InkpotMetrics::values.menuRowHeight;
  constexpr int stride = tileHeight + InkpotMetrics::values.menuSpacing;
  constexpr int margin = InkpotMetrics::values.contentSidePadding;
  const int tileX = rect.x + margin;
  const int tileWidth = rect.width - 2 * margin;

  // A long menu slides up toward the cover instead of running into the hints.
  const int menuHeight = buttonCount * stride - InkpotMetrics::values.menuSpacing;
  const int lastStart = renderer.getScreenHeight() - InkpotMetrics::menuBottomMargin - menuHeight;
  const int menuY = std::min(rect.y, lastStart);

  for (int i = 0; i < buttonCount; ++i) {
    const int tileY = menuY + i * stride;
    const bool selected = i == selectedIndex;
    if (selected) {
      renderer.fillRect(tileX, tileY, tileWidth, tileHeight);
    } else {
      renderer.drawRect(tileX, tileY, tileWidth, tileHeight);
    }
    const auto label = renderer.truncatedText(UI_10_FONT_ID, buttonLabel(i).c_str(), tileWidth - 20);
    const int textX = tileX + (tileWidth - renderer.getTextWidth(UI_10_FONT_ID, label.c_str())) / 2;
    const int textY = tileY + (tileHeight - renderer.getLineHeight(UI_10_FONT_ID)) / 2;
    renderer.drawText(UI_10_FONT_ID, textX, textY, label.c_str(), !selected);
  }
}
