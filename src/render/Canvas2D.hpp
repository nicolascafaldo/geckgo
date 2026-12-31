#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace geckgo {

struct Rect {
  int x = 0;
  int y = 0;
  int w = 0;
  int h = 0;

  bool contains(int px, int py) const {
    return px >= x && py >= y && px < (x + w) && py < (y + h);
  }
};

// Pack 0xRRGGBB into GL_RGBA little-endian uint32_t (0xFFBBGGRR)
constexpr uint32_t rgb(uint8_t r, uint8_t g, uint8_t b) {
  return 0xFF000000u | (static_cast<uint32_t>(b) << 16) | (static_cast<uint32_t>(g) << 8) | static_cast<uint32_t>(r);
}

constexpr uint32_t hex_rgb(uint32_t hex) {
  return rgb(static_cast<uint8_t>((hex >> 16) & 0xFFu),
             static_cast<uint8_t>((hex >> 8) & 0xFFu),
             static_cast<uint8_t>(hex & 0xFFu));
}

class Canvas2D {
 public:
  void resize(uint32_t w, uint32_t h);
  void clear(uint32_t color);

  void fill_rect(int x, int y, int w, int h, uint32_t color);
  void stroke_rect(int x, int y, int w, int h, uint32_t color);
  void draw_hline(int x, int y, int w, uint32_t color);

  int draw_text(int x, int y, const std::string& text, uint32_t color, int scale = 2, int max_x = -1);
  static int char_width(int scale = 2) { return 8 * scale; }
  static int char_height(int scale = 2) { return 8 * scale; }
  static int measure_text(const std::string& text, int scale = 2) {
    return static_cast<int>(text.size()) * char_width(scale);
  }

  const uint32_t* data() const { return pixels_.data(); }
  uint32_t width() const { return width_; }
  uint32_t height() const { return height_; }

 private:
  uint32_t width_ = 0;
  uint32_t height_ = 0;
  std::vector<uint32_t> pixels_;
};

}  // namespace geckgo
