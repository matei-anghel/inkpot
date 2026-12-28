#pragma once

#include <cstddef>
#include <string>

// The picked sleep wallpaper: one BMP in /sleep, kept until the user steps to
// the next one from Settings. Names are plain file names, in card order.
namespace wallpapers {

inline constexpr char DIRECTORY[] = "/sleep";

// Name shown on the next sleep: the stored pick while it exists, otherwise the
// first usable file. Empty when /sleep holds no usable BMP.
std::string selected();

// Moves the pick to the following file, wrapping around, and saves it.
void selectNext();

// File at a position in card order; the first one when out of range.
std::string at(size_t index);

}  // namespace wallpapers
