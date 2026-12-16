#pragma once

#include <cstdint>
#include <vector>

namespace sjt {

// Offscreen RGBA render target backed by an OpenGL framebuffer.
// FBO entry points are resolved with glfwGetProcAddress so the same code
// works with the system GL headers on Windows and Linux.
class OffscreenTarget {
public:
  OffscreenTarget() = default;
  ~OffscreenTarget() { destroy(); }
  OffscreenTarget(const OffscreenTarget&) = delete;
  OffscreenTarget& operator=(const OffscreenTarget&) = delete;

  bool create(int width, int height);
  void destroy();
  bool valid() const { return fbo_ != 0; }
  int width() const { return width_; }
  int height() const { return height_; }

  void begin();
  void end();

  // Reads the pixels. If to_top_down is true, rows are flipped so row 0 is
  // the top of the image (OpenGL returns row 0 at the bottom).
  void read_pixels(std::vector<uint8_t>& out_rgba, bool to_top_down);

private:
  uint32_t fbo_ = 0;
  uint32_t color_ = 0;
  int width_ = 0;
  int height_ = 0;
  std::vector<uint8_t> raw_;
};

// Binds framebuffer 0 (the desktop window).
void gl_bind_default_framebuffer();

} // namespace sjt
