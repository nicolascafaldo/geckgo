#include "render/GlRenderer.hpp"
#include "render/GeckoLogoData.hpp"

#include <fontconfig/fontconfig.h>
#include <ft2build.h>
#include FT_FREETYPE_H

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <vector>

namespace geckgo {

namespace {

constexpr const char* kRectVS = R"GLSL(
attribute vec2 a_pos;
uniform vec2 u_viewport;
uniform vec4 u_rect;
varying vec2 v_local;
void main() {
  vec2 px = u_rect.xy + a_pos * u_rect.zw;
  v_local = a_pos * u_rect.zw;
  vec2 ndc = vec2(
    (px.x / u_viewport.x) * 2.0 - 1.0,
    1.0 - (px.y / u_viewport.y) * 2.0
  );
  gl_Position = vec4(ndc, 0.0, 1.0);
}
)GLSL";

constexpr const char* kRectFS = R"GLSL(
precision mediump float;
varying vec2 v_local;
uniform vec2 u_size;
uniform float u_radius;
uniform float u_border_px;
uniform vec4 u_fill;
uniform vec4 u_border;

float sd_round_box(vec2 p, vec2 b, float r) {
  vec2 q = abs(p) - b + vec2(r);
  return min(max(q.x, q.y), 0.0) + length(max(q, 0.0)) - r;
}

void main() {
  vec2 half_sz = u_size * 0.5;
  float r = min(u_radius, min(half_sz.x, half_sz.y));
  float d = sd_round_box(v_local - half_sz, half_sz, r);
  float aa = 0.75;
  float outer_alpha = 1.0 - smoothstep(-aa, aa, d);
  float inner_alpha = 1.0 - smoothstep(-aa, aa, d + u_border_px);
  vec4 col = mix(u_border, u_fill, u_border_px > 0.0 ? inner_alpha : 1.0);
  gl_FragColor = vec4(col.rgb, col.a * outer_alpha);
}
)GLSL";

constexpr const char* kTexVS = R"GLSL(
attribute vec4 a_vert;
uniform vec2 u_viewport;
varying vec2 v_uv;
void main() {
  v_uv = a_vert.zw;
  vec2 ndc = vec2(
    (a_vert.x / u_viewport.x) * 2.0 - 1.0,
    1.0 - (a_vert.y / u_viewport.y) * 2.0
  );
  gl_Position = vec4(ndc, 0.0, 1.0);
}
)GLSL";

constexpr const char* kTextFS = R"GLSL(
precision mediump float;
varying vec2 v_uv;
uniform sampler2D u_atlas;
uniform vec4 u_color;
void main() {
  float alpha = texture2D(u_atlas, v_uv).a;
  gl_FragColor = vec4(u_color.rgb, u_color.a * alpha);
}
)GLSL";

constexpr const char* kQuadFS = R"GLSL(
precision mediump float;
varying vec2 v_uv;
uniform sampler2D u_tex;
void main() {
  gl_FragColor = texture2D(u_tex, v_uv);
}
)GLSL";

GLuint compile_shader(GLenum type, const char* src) {
  GLuint sh = glCreateShader(type);
  glShaderSource(sh, 1, &src, nullptr);
  glCompileShader(sh);
  GLint ok = 0;
  glGetShaderiv(sh, GL_COMPILE_STATUS, &ok);
  if (!ok) {
    char log[512] = {};
    glGetShaderInfoLog(sh, sizeof(log), nullptr, log);
    std::fprintf(stderr, "geckgo: shader compile error: %s\n", log);
    glDeleteShader(sh);
    return 0;
  }
  return sh;
}

GLuint link_program(const char* vs_src, const char* fs_src, const char* attr0) {
  GLuint vs = compile_shader(GL_VERTEX_SHADER, vs_src);
  GLuint fs = compile_shader(GL_FRAGMENT_SHADER, fs_src);
  if (!vs || !fs) {
    if (vs) glDeleteShader(vs);
    if (fs) glDeleteShader(fs);
    return 0;
  }
  GLuint prog = glCreateProgram();
  glAttachShader(prog, vs);
  glAttachShader(prog, fs);
  glBindAttribLocation(prog, 0, attr0);
  glLinkProgram(prog);
  glDeleteShader(vs);
  glDeleteShader(fs);

  GLint ok = 0;
  glGetProgramiv(prog, GL_LINK_STATUS, &ok);
  if (!ok) {
    glDeleteProgram(prog);
    return 0;
  }
  return prog;
}

}  // namespace

GlRenderer::~GlRenderer() {
  destroy();
}

std::string GlRenderer::find_system_sans_font() {
  std::string result;
  if (FcInit()) {
    const char* families[] = {"Inter", "Adwaita Sans", "Cantarell", "Noto Sans", "DejaVu Sans", "Liberation Sans", "sans-serif"};
    for (const char* fam : families) {
      FcPattern* pat = FcNameParse(reinterpret_cast<const FcChar8*>(fam));
      FcConfigSubstitute(nullptr, pat, FcMatchPattern);
      FcDefaultSubstitute(pat);
      FcResult fc_res = FcResultMatch;
      FcPattern* match = FcFontMatch(nullptr, pat, &fc_res);
      if (match) {
        FcChar8* file = nullptr;
        if (FcPatternGetString(match, FC_FILE, 0, &file) == FcResultMatch && file) {
          result = reinterpret_cast<const char*>(file);
        }
        FcPatternDestroy(match);
      }
      FcPatternDestroy(pat);
      if (!result.empty()) break;
    }
  }
  if (result.empty()) {
    result = "/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf";
  }
  return result;
}

bool GlRenderer::build_font_atlas(FontAtlas& atlas, const std::string& font_path, int pixel_size) {
  FT_Library ft = nullptr;
  if (FT_Init_FreeType(&ft) != 0) return false;

  FT_Face face = nullptr;
  if (FT_New_Face(ft, font_path.c_str(), 0, &face) != 0) {
    FT_Done_FreeType(ft);
    return false;
  }

  FT_Set_Pixel_Sizes(face, 0, static_cast<FT_UInt>(pixel_size));
  atlas.pixel_size = pixel_size;
  atlas.ascender = static_cast<float>(face->size->metrics.ascender >> 6);
  atlas.line_h = std::max(static_cast<float>(face->size->metrics.height >> 6), static_cast<float>(pixel_size) * 1.25f);

  constexpr int kAtlasW = 512;
  constexpr int kAtlasH = 512;
  std::vector<uint8_t> pixels(kAtlasW * kAtlasH, 0);

  int pen_x = 2;
  int pen_y = 2;
  int row_h = 0;

  for (int c = 32; c < 127; ++c) {
    if (FT_Load_Char(face, static_cast<FT_ULong>(c), FT_LOAD_RENDER) != 0) continue;
    const FT_GlyphSlot g = face->glyph;
    const int gw = static_cast<int>(g->bitmap.width);
    const int gh = static_cast<int>(g->bitmap.rows);

    if (pen_x + gw + 2 >= kAtlasW) {
      pen_x = 2;
      pen_y += row_h + 2;
      row_h = 0;
    }
    if (pen_y + gh + 2 >= kAtlasH) break;

    for (int y = 0; y < gh; ++y) {
      for (int x = 0; x < gw; ++x) {
        pixels[static_cast<size_t>(pen_y + y) * kAtlasW + static_cast<size_t>(pen_x + x)] =
            g->bitmap.buffer[y * g->bitmap.pitch + x];
      }
    }

    auto& info = atlas.glyphs[c - 32];
    info.u0 = static_cast<float>(pen_x) / kAtlasW;
    info.v0 = static_cast<float>(pen_y) / kAtlasH;
    info.u1 = static_cast<float>(pen_x + gw) / kAtlasW;
    info.v1 = static_cast<float>(pen_y + gh) / kAtlasH;
    info.w = static_cast<float>(gw);
    info.h = static_cast<float>(gh);
    info.bearing_x = static_cast<float>(g->bitmap_left);
    info.bearing_y = static_cast<float>(g->bitmap_top);
    info.advance = static_cast<float>(g->advance.x >> 6);

    pen_x += gw + 2;
    row_h = std::max(row_h, gh);
  }

  glGenTextures(1, &atlas.texture);
  glBindTexture(GL_TEXTURE_2D, atlas.texture);
  glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
  glTexImage2D(GL_TEXTURE_2D, 0, GL_ALPHA, kAtlasW, kAtlasH, 0, GL_ALPHA, GL_UNSIGNED_BYTE, pixels.data());
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);

  FT_Done_Face(face);
  FT_Done_FreeType(ft);
  return true;
}

bool GlRenderer::init() {
  if (initialized_) return true;

  rect_prog_ = link_program(kRectVS, kRectFS, "a_pos");
  text_prog_ = link_program(kTexVS, kTextFS, "a_vert");
  quad_prog_ = link_program(kTexVS, kQuadFS, "a_vert");
  if (!rect_prog_ || !text_prog_ || !quad_prog_) {
    destroy();
    return false;
  }

  const float unit_quad[] = {
      0.0f, 0.0f,
      0.0f, 1.0f,
      1.0f, 0.0f,
      1.0f, 1.0f,
  };
  glGenBuffers(1, &unit_vbo_);
  glBindBuffer(GL_ARRAY_BUFFER, unit_vbo_);
  glBufferData(GL_ARRAY_BUFFER, sizeof(unit_quad), unit_quad, GL_STATIC_DRAW);

  glGenBuffers(1, &dyn_vbo_);

  const std::string font_path = find_system_sans_font();
  build_font_atlas(fonts_[0], font_path, 13);
  build_font_atlas(fonts_[1], font_path, 15);
  build_font_atlas(fonts_[2], font_path, 22);

  glGenTextures(1, &logo_tex_);
  glBindTexture(GL_TEXTURE_2D, logo_tex_);
  glPixelStorei(GL_UNPACK_ALIGNMENT, 4);
  glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, static_cast<GLsizei>(kGeckoLogoWidth),
               static_cast<GLsizei>(kGeckoLogoHeight), 0, GL_RGBA, GL_UNSIGNED_BYTE, kGeckoLogoRGBA);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);

  initialized_ = true;
  return true;
}

void GlRenderer::destroy() {
  for (auto& f : fonts_) {
    if (f.texture) {
      glDeleteTextures(1, &f.texture);
      f.texture = 0;
    }
  }
  if (logo_tex_) { glDeleteTextures(1, &logo_tex_); logo_tex_ = 0; }
  if (unit_vbo_) { glDeleteBuffers(1, &unit_vbo_); unit_vbo_ = 0; }
  if (dyn_vbo_) { glDeleteBuffers(1, &dyn_vbo_); dyn_vbo_ = 0; }
  if (rect_prog_) { glDeleteProgram(rect_prog_); rect_prog_ = 0; }
  if (text_prog_) { glDeleteProgram(text_prog_); text_prog_ = 0; }
  if (quad_prog_) { glDeleteProgram(quad_prog_); quad_prog_ = 0; }
  initialized_ = false;
}

void GlRenderer::draw_gecko_logo(float x, float y, float size) {
  if (logo_tex_) {
    draw_textured_rect(x, y, size, size, logo_tex_, false);
  }
}

void GlRenderer::begin_frame(uint32_t width, uint32_t height, Color4f clear_color) {
  vp_w_ = std::max(width, 1u);
  vp_h_ = std::max(height, 1u);
  glViewport(0, 0, static_cast<GLsizei>(vp_w_), static_cast<GLsizei>(vp_h_));
  glEnable(GL_BLEND);
  glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
  glClearColor(clear_color.r, clear_color.g, clear_color.b, clear_color.a);
  glClear(GL_COLOR_BUFFER_BIT);
}

void GlRenderer::draw_round_rect(float x, float y, float w, float h, float radius,
                                 Color4f fill, float border_px, Color4f border) {
  if (!initialized_ || w <= 0.0f || h <= 0.0f) return;
  glUseProgram(rect_prog_);
  glUniform2f(glGetUniformLocation(rect_prog_, "u_viewport"), static_cast<float>(vp_w_), static_cast<float>(vp_h_));
  glUniform4f(glGetUniformLocation(rect_prog_, "u_rect"), x, y, w, h);
  glUniform2f(glGetUniformLocation(rect_prog_, "u_size"), w, h);
  glUniform1f(glGetUniformLocation(rect_prog_, "u_radius"), radius);
  glUniform1f(glGetUniformLocation(rect_prog_, "u_border_px"), border_px);
  glUniform4f(glGetUniformLocation(rect_prog_, "u_fill"), fill.r, fill.g, fill.b, fill.a);
  glUniform4f(glGetUniformLocation(rect_prog_, "u_border"), border.r, border.g, border.b, border.a);

  glBindBuffer(GL_ARRAY_BUFFER, unit_vbo_);
  glEnableVertexAttribArray(0);
  glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 0, nullptr);
  glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
}

void GlRenderer::draw_textured_rect(float x, float y, float w, float h, GLuint texture, bool flip_y) {
  if (!initialized_ || !texture || w <= 0.0f || h <= 0.0f) return;
  const float v0 = flip_y ? 1.0f : 0.0f;
  const float v1 = flip_y ? 0.0f : 1.0f;
  const float verts[] = {
      x,     y,     0.0f, v0,
      x,     y + h, 0.0f, v1,
      x + w, y,     1.0f, v0,
      x + w, y + h, 1.0f, v1,
  };

  glUseProgram(quad_prog_);
  glUniform2f(glGetUniformLocation(quad_prog_, "u_viewport"), static_cast<float>(vp_w_), static_cast<float>(vp_h_));
  glActiveTexture(GL_TEXTURE0);
  glBindTexture(GL_TEXTURE_2D, texture);
  glUniform1i(glGetUniformLocation(quad_prog_, "u_tex"), 0);

  glBindBuffer(GL_ARRAY_BUFFER, dyn_vbo_);
  glBufferData(GL_ARRAY_BUFFER, sizeof(verts), verts, GL_STREAM_DRAW);
  glEnableVertexAttribArray(0);
  glVertexAttribPointer(0, 4, GL_FLOAT, GL_FALSE, 0, nullptr);
  glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
}

float GlRenderer::measure_text(const std::string& text, int font_slot) const {
  const int slot = std::clamp(font_slot, 0, 2);
  const auto& atlas = fonts_[slot];
  float w = 0.0f;
  for (unsigned char c : text) {
    if (c < 32 || c >= 127) c = '?';
    w += atlas.glyphs[c - 32].advance;
  }
  return w;
}

float GlRenderer::line_height(int font_slot) const {
  return fonts_[std::clamp(font_slot, 0, 2)].line_h;
}

float GlRenderer::draw_text(float x, float y, const std::string& text, Color4f color, int font_slot, float max_x) {
  if (!initialized_ || text.empty()) return 0.0f;
  const int slot = std::clamp(font_slot, 0, 2);
  const auto& atlas = fonts_[slot];
  if (!atlas.texture) return 0.0f;

  std::vector<float> verts;
  verts.reserve(text.size() * 24);

  float pen_x = x;
  const float baseline = y + atlas.ascender;

  for (unsigned char c : text) {
    if (c < 32 || c >= 127) c = '?';
    const auto& g = atlas.glyphs[c - 32];
    if (max_x > 0.0f && pen_x + g.advance > max_x) break;

    if (g.w > 0.0f && g.h > 0.0f) {
      const float x0 = std::floor(pen_x + g.bearing_x);
      const float y0 = std::floor(baseline - g.bearing_y);
      const float x1 = x0 + g.w;
      const float y1 = y0 + g.h;

      const float quad[24] = {
          x0, y0, g.u0, g.v0,
          x0, y1, g.u0, g.v1,
          x1, y0, g.u1, g.v0,
          x1, y0, g.u1, g.v0,
          x0, y1, g.u0, g.v1,
          x1, y1, g.u1, g.v1,
      };
      verts.insert(verts.end(), quad, quad + 24);
    }
    pen_x += g.advance;
  }

  if (verts.empty()) return pen_x - x;

  glUseProgram(text_prog_);
  glUniform2f(glGetUniformLocation(text_prog_, "u_viewport"), static_cast<float>(vp_w_), static_cast<float>(vp_h_));
  glUniform4f(glGetUniformLocation(text_prog_, "u_color"), color.r, color.g, color.b, color.a);
  glActiveTexture(GL_TEXTURE0);
  glBindTexture(GL_TEXTURE_2D, atlas.texture);
  glUniform1i(glGetUniformLocation(text_prog_, "u_atlas"), 0);

  glBindBuffer(GL_ARRAY_BUFFER, dyn_vbo_);
  glBufferData(GL_ARRAY_BUFFER, static_cast<GLsizeiptr>(verts.size() * sizeof(float)), verts.data(), GL_STREAM_DRAW);
  glEnableVertexAttribArray(0);
  glVertexAttribPointer(0, 4, GL_FLOAT, GL_FALSE, 0, nullptr);
  glDrawArrays(GL_TRIANGLES, 0, static_cast<GLsizei>(verts.size() / 4));
  return pen_x - x;
}

}  // namespace geckgo
