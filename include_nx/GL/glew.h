#pragma once
#include <vector>
#define GL_GLEXT_PROTOTYPES
#include <GL/gl.h>
#include <GL/glext.h>
#define GLEW_OK 0
#define GLEW_ARB_fragment_shader 1
#define GLEW_ARB_multitexture 1
#define GLEW_VERSION_2_0 1
#define GLEW_ARB_texture_non_power_of_two 1
inline int glewInit() { return 0; }
inline const char* glewGetErrorString(int) { return "GL error"; }
inline bool glewIsSupported(const char*) { return true; }
inline const GLubyte* gluErrorString(GLenum) { return (const GLubyte*)"GL error"; }

inline void nx_glTexImage2D(GLenum target, GLint level, GLint internalformat, GLsizei width, GLsizei height, GLint border, GLenum format, GLenum type, const void* pixels) {
  if ((format == GL_ALPHA or format == GL_LUMINANCE or internalformat == 1) && pixels) {
    std::vector<unsigned char> buf(width * height * 4);
    const unsigned char* src = (const unsigned char*)pixels;
    for (int i = 0; i < width * height; ++i) {
      buf[i*4+0] = 255; buf[i*4+1] = 255; buf[i*4+2] = 255; buf[i*4+3] = src[i];
    }
    glTexImage2D(target, level, GL_RGBA, width, height, 0, GL_RGBA, GL_UNSIGNED_BYTE, buf.data());
  } else {
    GLenum fmt = (format == 3 || format == GL_RGB) ? GL_RGB : GL_RGBA;
    glTexImage2D(target, level, fmt, width, height, 0, fmt, GL_UNSIGNED_BYTE, pixels);
  }
}
inline void nx_glTexSubImage2D(GLenum target, GLint level, GLint xoffset, GLint yoffset, GLsizei width, GLsizei height, GLenum format, GLenum type, const void* pixels) {
  if (!pixels) return;
  if (format == 0x80E1) {
    static std::vector<unsigned char> buf; buf.resize(width * height * 4);
    const unsigned char* src = (const unsigned char*)pixels;
    for (int i = 0; i < width * height * 4; i += 4) { buf[i]=src[i+2]; buf[i+1]=src[i+1]; buf[i+2]=src[i]; buf[i+3]=src[i+3]; }
    glTexSubImage2D(target, level, xoffset, yoffset, width, height, GL_RGBA, GL_UNSIGNED_BYTE, buf.data());
  } else if (format == GL_ALPHA or format == GL_LUMINANCE or format == 1) {
    static std::vector<unsigned char> buf; buf.resize(width * height * 4);
    const unsigned char* src = (const unsigned char*)pixels;
    for (int i = 0; i < width * height; ++i) { buf[i*4+0]=255; buf[i*4+1]=255; buf[i*4+2]=255; buf[i*4+3]=src[i]; }
    glTexSubImage2D(target, level, xoffset, yoffset, width, height, GL_RGBA, GL_UNSIGNED_BYTE, buf.data());
  } else {
    GLenum fmt = (format == 3 || format == GL_RGB) ? GL_RGB : GL_RGBA;
    glTexSubImage2D(target, level, xoffset, yoffset, width, height, fmt, GL_UNSIGNED_BYTE, pixels);
  }
}
#define glTexImage2D nx_glTexImage2D
#define glTexSubImage2D nx_glTexSubImage2D
inline void nx_glCopyTexSubImage2D(GLenum target, GLint level, GLint xoffset, GLint yoffset, GLint x, GLint y, GLsizei width, GLsizei height) {
  if (width <= 0 || height <= 0) return;
  static std::vector<unsigned int> src(960 * 720), dst;
  dst.resize(width * height);
  std::fill(dst.begin(), dst.end(), 0x00000000); glTexSubImage2D(target, level, xoffset, yoffset, width, height, GL_RGBA, GL_UNSIGNED_BYTE, dst.data()); return;
  for (int dy = 0; dy < height; ++dy) {
    int sy = (dy * 720) / height;
    for (int dx = 0; dx < width; ++dx) {
      int sx = (dx * 960) / width;
      dst[dy * width + dx] = src[sy * 960 + sx];
    }
  }
  glTexSubImage2D(target, level, xoffset, yoffset, width, height, GL_RGBA, GL_UNSIGNED_BYTE, dst.data());
}
#define glCopyTexSubImage2D nx_glCopyTexSubImage2D
