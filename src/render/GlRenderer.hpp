#pragma once

#include "chrome/Theme.hpp"

#include <GLES2/gl2.h>
#include <cstdint>
#include <string>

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

// Modern OpenGL ES 2 SDF Rounded-Rect + FreeType2 Anti-Aliased Font + Textured Quad Renderer
// Modeled on the crisp visual pipeline of iceberg-nm & waytzar (zero GTK/GDK/Qt).
class GlRenderer {
 public:
  GlRenderer() = default;
  ~GlRenderer();

  GlRenderer(const GlRenderer&) = delete;
  GlRenderer& operator=(const GlRenderer&) = delete;

  bool init();
  void destroy();

  void begin_frame(uint32_t width, uint32_t height, Color4f clear_color);
  void draw_round_rect(float x, float y, float w, float h, float radius, Color4f fill,
                       float border_px = 0.0f, Color4f border = {0, 0, 0, 0});
  void draw_textured_rect(float x, float y, float w, float h, GLuint texture, bool flip_y = false);
  void draw_gecko_logo(float x, float y, float size);

  // Smooth FreeType2 anti-aliased text rendering (font_slot: 0 = 13px UI, 1 = 16px medium, 2 = 22px heading)
  float draw_text(float x, float y, const std::string& text, Color4f color, int font_slot = 0, float max_x = -1.0f);
  float measure_text(const std::string& text, int font_slot = 0) const;
  float line_height(int font_slot = 0) const;

 private:
  struct GlyphInfo {
    float u0 = 0, v0 = 0, u1 = 0, v1 = 0;
    float w = 0, h = 0;
    float bearing_x = 0, bearing_y = 0;
    float advance = 0;
  };

  struct FontAtlas {
    GLuint texture = 0;
    int pixel_size = 13;
    float ascender = 11.0f;
    float line_h = 16.0f;
    GlyphInfo glyphs[96]{};  // ASCII 32..127
  };

  bool build_font_atlas(FontAtlas& atlas, const std::string& font_path, int pixel_size);
  static std::string find_system_sans_font();

  uint32_t vp_w_ = 1024;
  uint32_t vp_h_ = 700;

  GLuint rect_prog_ = 0;
  GLuint text_prog_ = 0;
  GLuint quad_prog_ = 0;
  GLuint unit_vbo_ = 0;
  GLuint dyn_vbo_ = 0;
  GLuint logo_tex_ = 0;

  FontAtlas fonts_[3]{};
  bool initialized_ = false;
};

}  // namespace geckgo
