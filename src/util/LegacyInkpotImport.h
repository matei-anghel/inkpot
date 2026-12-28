#pragma once

// Carries settings, Wi-Fi networks, recent books and the picked wallpaper over
// from Inkpot builds based on CrossPoint 0.16, which kept them in binary files.
// Each file is read only while its JSON successor does not exist, so this does
// nothing after the first boot. The old files are left in place.
namespace legacyimport {

// Call once at boot, after the stores have loaded.
void run();

}  // namespace legacyimport
