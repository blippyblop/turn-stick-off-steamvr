#include "ui/fbo.hpp"

#include <GLFW/glfw3.h>

#include <cstring>

// Constants that may be missing from older (Windows GL 1.1) headers.
#ifndef GL_FRAMEBUFFER
#define GL_FRAMEBUFFER 0x8D40
#endif
#ifndef GL_COLOR_ATTACHMENT0
#define GL_COLOR_ATTACHMENT0 0x8CE0
#endif
#ifndef GL_FRAMEBUFFER_COMPLETE
#define GL_FRAMEBUFFER_COMPLETE 0x8CD5
#endif
#ifndef GL_RGBA8
#define GL_RGBA8 0x8058
#endif
#ifndef GL_CLAMP_TO_EDGE
#define GL_CLAMP_TO_EDGE 0x812F
#endif

namespace sjt {

namespace {

using PfnGenFramebuffers = void (*)(GLsizei, GLuint*);
using PfnBindFramebuffer = void (*)(GLenum, GLuint);
using PfnFramebufferTexture2D = void (*)(GLenum, GLenum, GLenum, GLuint,
                                         GLint);
using PfnDeleteFramebuffers = void (*)(GLsizei, const GLuint*);
using PfnCheckFramebufferStatus = GLenum (*)(GLenum);

struct FboFunctions {
  PfnGenFramebuffers gen = nullptr;
  PfnBindFramebuffer bind = nullptr;
  PfnFramebufferTexture2D tex2d = nullptr;
  PfnDeleteFramebuffers del = nullptr;
  PfnCheckFramebufferStatus status = nullptr;
  bool loaded = false;
};

FboFunctions& fbo_functions() {
  static FboFunctions fn;
  if (!fn.loaded) {
    fn.gen = reinterpret_cast<PfnGenFramebuffers>(
        glfwGetProcAddress("glGenFramebuffers"));
    fn.bind = reinterpret_cast<PfnBindFramebuffer>(
        glfwGetProcAddress("glBindFramebuffer"));
    fn.tex2d = reinterpret_cast<PfnFramebufferTexture2D>(
        glfwGetProcAddress("glFramebufferTexture2D"));
    fn.del = reinterpret_cast<PfnDeleteFramebuffers>(
        glfwGetProcAddress("glDeleteFramebuffers"));
    fn.status = reinterpret_cast<PfnCheckFramebufferStatus>(
        glfwGetProcAddress("glCheckFramebufferStatus"));
    fn.loaded = true;
  }
  return fn;
}

} // namespace

void gl_bind_default_framebuffer() {
  FboFunctions& fn = fbo_functions();
  if (fn.bind) fn.bind(GL_FRAMEBUFFER, 0);
}

bool OffscreenTarget::create(int width, int height) {
  destroy();
  if (width <= 0 || height <= 0) return false;
  FboFunctions& fn = fbo_functions();
  if (!fn.gen || !fn.bind || !fn.tex2d || !fn.del || !fn.status) return false;

  glGenTextures(1, &color_);
  if (color_ == 0) return false;
  glBindTexture(GL_TEXTURE_2D, color_);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
  glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, width, height, 0, GL_RGBA,
               GL_UNSIGNED_BYTE, nullptr);
  glBindTexture(GL_TEXTURE_2D, 0);

  fn.gen(1, &fbo_);
  if (fbo_ == 0) {
    destroy();
    return false;
  }
  fn.bind(GL_FRAMEBUFFER, fbo_);
  fn.tex2d(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, color_, 0);
  const GLenum status = fn.status(GL_FRAMEBUFFER);
  fn.bind(GL_FRAMEBUFFER, 0);
  if (status != GL_FRAMEBUFFER_COMPLETE) {
    destroy();
    return false;
  }
  width_ = width;
  height_ = height;
  return true;
}

void OffscreenTarget::destroy() {
  FboFunctions& fn = fbo_functions();
  if (fbo_ != 0 && fn.del) {
    fn.del(1, &fbo_);
  }
  fbo_ = 0;
  if (color_ != 0) {
    glDeleteTextures(1, &color_);
    color_ = 0;
  }
  width_ = 0;
  height_ = 0;
  raw_.clear();
}

void OffscreenTarget::begin() {
  if (fbo_ == 0) return;
  FboFunctions& fn = fbo_functions();
  if (fn.bind) fn.bind(GL_FRAMEBUFFER, fbo_);
  glViewport(0, 0, width_, height_);
}

void OffscreenTarget::end() {
  FboFunctions& fn = fbo_functions();
  if (fn.bind) fn.bind(GL_FRAMEBUFFER, 0);
}

void OffscreenTarget::read_pixels(std::vector<uint8_t>& out_rgba,
                                  bool to_top_down) {
  const size_t bytes =
      static_cast<size_t>(width_) * static_cast<size_t>(height_) * 4;
  out_rgba.assign(bytes, 0);
  if (fbo_ == 0 || bytes == 0) return;
  raw_.resize(bytes);
  glPixelStorei(GL_PACK_ALIGNMENT, 1);
  glReadPixels(0, 0, width_, height_, GL_RGBA, GL_UNSIGNED_BYTE, raw_.data());
  const size_t row = static_cast<size_t>(width_) * 4;
  if (to_top_down) {
    for (int y = 0; y < height_; ++y) {
      std::memcpy(&out_rgba[static_cast<size_t>(y) * row],
                  &raw_[static_cast<size_t>(height_ - 1 - y) * row], row);
    }
  } else {
    std::memcpy(out_rgba.data(), raw_.data(), bytes);
  }
}

} // namespace sjt
