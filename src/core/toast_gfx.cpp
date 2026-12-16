#include "core/toast_gfx.hpp"

#include <algorithm>
#include <cmath>
#include <cstring>

namespace sjt {

namespace {

struct Glyph {
  char c;
  const char* rows[7];
};

const Glyph kGlyphs[] = {
    {'A', {".###.", "#...#", "#...#", "#####", "#...#", "#...#", "#...#"}},
    {'B', {"####.", "#...#", "#...#", "####.", "#...#", "#...#", "####."}},
    {'C', {".###.", "#...#", "#....", "#....", "#....", "#...#", ".###."}},
    {'D', {"####.", "#...#", "#...#", "#...#", "#...#", "#...#", "####."}},
    {'E', {"#####", "#....", "#....", "####.", "#....", "#....", "#####"}},
    {'F', {"#####", "#....", "#....", "####.", "#....", "#....", "#...."}},
    {'G', {".###.", "#...#", "#....", "#.###", "#...#", "#...#", ".###."}},
    {'H', {"#...#", "#...#", "#...#", "#####", "#...#", "#...#", "#...#"}},
    {'I', {".###.", "..#..", "..#..", "..#..", "..#..", "..#..", ".###."}},
    {'J', {"..###", "...#.", "...#.", "...#.", "...#.", "#..#.", ".##.."}},
    {'K', {"#...#", "#..#.", "#.#..", "##...", "#.#..", "#..#.", "#...#"}},
    {'L', {"#....", "#....", "#....", "#....", "#....", "#....", "#####"}},
    {'M', {"#...#", "##.##", "#.#.#", "#.#.#", "#...#", "#...#", "#...#"}},
    {'N', {"#...#", "##..#", "#.#.#", "#..##", "#...#", "#...#", "#...#"}},
    {'O', {".###.", "#...#", "#...#", "#...#", "#...#", "#...#", ".###."}},
    {'P', {"####.", "#...#", "#...#", "####.", "#....", "#....", "#...."}},
    {'Q', {".###.", "#...#", "#...#", "#...#", "#.#.#", "#..#.", ".##.#"}},
    {'R', {"####.", "#...#", "#...#", "####.", "#.#..", "#..#.", "#...#"}},
    {'S', {".####", "#....", "#....", ".###.", "....#", "....#", "####."}},
    {'T', {"#####", "..#..", "..#..", "..#..", "..#..", "..#..", "..#.."}},
    {'U', {"#...#", "#...#", "#...#", "#...#", "#...#", "#...#", ".###."}},
    {'V', {"#...#", "#...#", "#...#", "#...#", "#...#", ".#.#.", "..#.."}},
    {'W', {"#...#", "#...#", "#...#", "#.#.#", "#.#.#", "##.##", "#...#"}},
    {'X', {"#...#", "#...#", ".#.#.", "..#..", ".#.#.", "#...#", "#...#"}},
    {'Y', {"#...#", "#...#", ".#.#.", "..#..", "..#..", "..#..", "..#.."}},
    {'Z', {"#####", "....#", "...#.", "..#..", ".#...", "#....", "#####"}},
    {'0', {".###.", "#...#", "#..##", "#.#.#", "##..#", "#...#", ".###."}},
    {'1', {"..#..", ".##..", "..#..", "..#..", "..#..", "..#..", ".###."}},
    {'2', {".###.", "#...#", "....#", "...#.", "..#..", ".#...", "#####"}},
    {'3', {"####.", "....#", "....#", ".###.", "....#", "....#", "####."}},
    {'4', {"...#.", "..##.", ".#.#.", "#..#.", "#####", "...#.", "...#."}},
    {'5', {"#####", "#....", "####.", "....#", "....#", "#...#", ".###."}},
    {'6', {".###.", "#....", "#....", "####.", "#...#", "#...#", ".###."}},
    {'7', {"#####", "....#", "...#.", "..#..", ".#...", ".#...", ".#..."}},
    {'8', {".###.", "#...#", "#...#", ".###.", "#...#", "#...#", ".###."}},
    {'9', {".###.", "#...#", "#...#", ".####", "....#", "....#", ".###."}},
    {'-', {".....", ".....", ".....", "#####", ".....", ".....", "....."}},
    {':', {".....", "..#..", "..#..", ".....", "..#..", "..#..", "....."}},
    {'.', {".....", ".....", ".....", ".....", ".....", ".##..", ".##.."}},
    {'/', {"....#", "....#", "...#.", "..#..", ".#...", "#....", "#...."}},
    {'!', {"..#..", "..#..", "..#..", "..#..", "..#..", ".....", "..#.."}},
    {'?', {".###.", "#...#", "....#", "...#.", "..#..", ".....", "..#.."}},
    {'+', {".....", "..#..", "..#..", "#####", "..#..", "..#..", "....."}},
    {'(', {"...#.", "..#..", ".#...", ".#...", ".#...", "..#..", "...#."}},
    {')', {".#...", "..#..", "...#.", "...#.", "...#.", "..#..", ".#..."}},
};

const Glyph* find_glyph(char c) {
  if (c >= 'a' && c <= 'z') c = static_cast<char>(c - 'a' + 'A');
  for (const auto& g : kGlyphs) {
    if (g.c == c) return &g;
  }
  return nullptr;
}

inline float clamp01(float v) { return std::max(0.0f, std::min(1.0f, v)); }

inline uint8_t to_u8(float v) {
  return static_cast<uint8_t>(clamp01(v) * 255.0f + 0.5f);
}

// Signed distance to a rounded rectangle centered at (cx, cy), half-extents
// (hx, hy) with corner radius r. Negative inside.
float rounded_rect_sdf(float px, float py, float cx, float cy, float hx, float hy,
                       float r) {
  const float qx = std::fabs(px - cx) - (hx - r);
  const float qy = std::fabs(py - cy) - (hy - r);
  const float ox = std::max(qx, 0.0f);
  const float oy = std::max(qy, 0.0f);
  return std::sqrt(ox * ox + oy * oy) + std::min(std::max(qx, qy), 0.0f) - r;
}

} // namespace

void render_toast_rgba(const std::string& text, int width, int height,
                       std::vector<uint8_t>& out) {
  out.assign(static_cast<size_t>(width) * static_cast<size_t>(height) * 4, 0);
  if (width <= 0 || height <= 0) return;

  const float W = static_cast<float>(width);
  const float H = static_cast<float>(height);
  const float radius = std::min(18.0f, H * 0.28f);

  // Measure text.
  const int scale = std::max(2, height / 24);
  const int cell_w = 6 * scale;
  const int glyph_h = 7 * scale;
  const int n = static_cast<int>(text.size());
  const int text_w = n > 0 ? n * cell_w - scale : 0;
  const int start_x = (width - text_w) / 2;
  const int start_y = (height - glyph_h) / 2;

  // Background card + text pixels in a mask.
  for (int y = 0; y < height; ++y) {
    for (int x = 0; x < width; ++x) {
      const float px = static_cast<float>(x) + 0.5f;
      const float py = static_cast<float>(y) + 0.5f;
      const float sdf = rounded_rect_sdf(px, py, W * 0.5f, H * 0.5f, W * 0.5f - 2.0f,
                                         H * 0.5f - 2.0f, radius);
      const float coverage = clamp01(0.5f - sdf);
      if (coverage <= 0.0f) continue;

      // Border band ~2px wide, accent blue; interior dark.
      float r = 0.075f, g = 0.085f, b = 0.11f;
      if (sdf > -2.5f) {
        r = 0.30f;
        g = 0.55f;
        b = 0.95f;
      }

      // Text overlay (fully inside the card).
      const int tx = x - start_x;
      const int ty = y - start_y;
      if (tx >= 0 && ty >= 0 && tx < text_w && ty < glyph_h) {
        const int col = tx / cell_w;
        const int in_cell_x = tx % cell_w;
        const int row_y = ty / scale;
        if (col >= 0 && col < n && in_cell_x < 5 * scale && row_y < 7) {
          const Glyph* glyph = find_glyph(text[static_cast<size_t>(col)]);
          if (glyph && glyph->rows[row_y][in_cell_x / scale] == '#') {
            r = 0.96f;
            g = 0.97f;
            b = 1.0f;
          }
        }
      }

      // Premultiplied alpha output.
      uint8_t* dst = &out[(static_cast<size_t>(y) * width + x) * 4];
      dst[0] = to_u8(r * coverage);
      dst[1] = to_u8(g * coverage);
      dst[2] = to_u8(b * coverage);
      dst[3] = to_u8(coverage);
    }
  }
}

void render_thumbnail_rgba(int size, std::vector<uint8_t>& out) {
  out.assign(static_cast<size_t>(size) * static_cast<size_t>(size) * 4, 0);
  if (size <= 0) return;
  const float S = static_cast<float>(size);

  for (int y = 0; y < size; ++y) {
    for (int x = 0; x < size; ++x) {
      const float px = static_cast<float>(x) + 0.5f;
      const float py = static_cast<float>(y) + 0.5f;

      const float card = clamp01(
          0.5f - rounded_rect_sdf(px, py, S * 0.5f, S * 0.5f, S * 0.47f, S * 0.47f,
                                  S * 0.16f));
      if (card <= 0.0f) continue;

      // Background gradient-ish solid.
      float r = 0.10f, g = 0.12f, b = 0.16f;

      const float cx_l = S * 0.31f, cx_r = S * 0.69f;
      const float cy = S * 0.58f;
      const float base_r = S * 0.17f;
      const float knob_r = S * 0.085f;
      const float knob_cy = S * 0.55f;

      auto circle_cov = [](float px, float py, float cx, float cy, float rad,
                           float width) {
        const float d = std::sqrt((px - cx) * (px - cx) + (py - cy) * (py - cy));
        // ring if width >= 0, else filled disc
        if (width > 0.0f) {
          return clamp01(width * 0.5f + 0.5f - std::fabs(d - rad));
        }
        return clamp01(rad + 0.5f - d);
      };

      // Stick wells (dark) with light ring.
      const float ring_l = circle_cov(px, py, cx_l, cy, base_r, S * 0.045f);
      const float ring_r = circle_cov(px, py, cx_r, cy, base_r, S * 0.045f);
      const float ring = std::max(ring_l, ring_r);
      if (ring > 0.0f) {
        r = r * (1.0f - ring) + 0.72f * ring;
        g = g * (1.0f - ring) + 0.76f * ring;
        b = b * (1.0f - ring) + 0.82f * ring;
      }

      // Stick knobs (accent blue).
      const float knob = std::max(circle_cov(px, py, cx_l - S * 0.015f, knob_cy,
                                             knob_r, -1.0f),
                                  circle_cov(px, py, cx_r + S * 0.015f, knob_cy,
                                             knob_r, -1.0f));
      if (knob > 0.0f) {
        r = r * (1.0f - knob) + 0.35f * knob;
        g = g * (1.0f - knob) + 0.65f * knob;
        b = b * (1.0f - knob) + 1.0f * knob;
      }

      // Diagonal slash: disabled mark.
      const float x0 = S * 0.20f, y0 = S * 0.80f;
      const float x1 = S * 0.80f, y1 = S * 0.20f;
      const float vx = x1 - x0, vy = y1 - y0;
      const float t = clamp01(((px - x0) * vx + (py - y0) * vy) / (vx * vx + vy * vy));
      const float dx = px - (x0 + vx * t);
      const float dy = py - (y0 + vy * t);
      const float dist = std::sqrt(dx * dx + dy * dy);
      const float slash = clamp01(S * 0.035f + 0.5f - dist);
      if (slash > 0.0f) {
        r = r * (1.0f - slash) + 0.96f * slash;
        g = g * (1.0f - slash) + 0.32f * slash;
        b = b * (1.0f - slash) + 0.28f * slash;
      }

      uint8_t* dst = &out[(static_cast<size_t>(y) * size + x) * 4];
      dst[0] = to_u8(r);
      dst[1] = to_u8(g);
      dst[2] = to_u8(b);
      dst[3] = to_u8(card);
    }
  }
}

void flip_rows_rgba(std::vector<uint8_t>& rgba, int width, int height) {
  if (width <= 0 || height <= 1) return;
  const size_t row = static_cast<size_t>(width) * 4;
  if (rgba.size() < row * static_cast<size_t>(height)) return;
  std::vector<uint8_t> tmp(row);
  for (int y = 0; y < height / 2; ++y) {
    uint8_t* a = &rgba[static_cast<size_t>(y) * row];
    uint8_t* b = &rgba[static_cast<size_t>(height - 1 - y) * row];
    std::memcpy(tmp.data(), a, row);
    std::memcpy(a, b, row);
    std::memcpy(b, tmp.data(), row);
  }
}

} // namespace sjt
