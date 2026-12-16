#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace sjt {

// Small built-in bitmap font, no external assets required.
//
// Renders a toast card (premultiplied RGBA, top-down rows) for the HUD
// overlay. Glyphs are uppercase; input is uppercased automatically.
void render_toast_rgba(const std::string& text, int width, int height,
                       std::vector<uint8_t>& out);

// Renders a 128x128 style dashboard thumbnail: two thumbsticks with a slash
// through them (straight alpha RGBA, top-down rows).
void render_thumbnail_rgba(int size, std::vector<uint8_t>& out);

// Reverses row order of an RGBA buffer in place (top-down <-> bottom-up).
void flip_rows_rgba(std::vector<uint8_t>& rgba, int width, int height);

} // namespace sjt
