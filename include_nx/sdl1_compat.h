#pragma once
#include <SDL.h>

#define SDL_SRCALPHA 0x00010000
#define SDL_SRCCOLORKEY 0x00001000

#define SDL_HWSURFACE 0x00000001
#define SDL_OPENGL 0x00000002
#define SDL_ANYFORMAT 0x10000000
#define SDL_DOUBLEBUF 0x40000000
#define SDL_FULLSCREEN 0x80000000

#define SDL_BUTTON_WHEELUP 4
#define SDL_BUTTON_WHEELDOWN 5
#define SDL_ACTIVEEVENT (SDL_USEREVENT + 100)
#define SDL_VIDEOEXPOSE (SDL_USEREVENT + 101)
#define SDL_APPINPUTFOCUS 0x02
#define SDL_APPMOUSEFOCUS 0x01

#define KMOD_META KMOD_GUI
#define SDLK_KP0 SDLK_KP_0
#define SDLK_KP1 SDLK_KP_1
#define SDLK_KP2 SDLK_KP_2
#define SDLK_KP3 SDLK_KP_3
#define SDLK_KP4 SDLK_KP_4
#define SDLK_KP5 SDLK_KP_5
#define SDLK_KP6 SDLK_KP_6
#define SDLK_KP7 SDLK_KP_7
#define SDLK_KP8 SDLK_KP_8
#define SDLK_KP9 SDLK_KP_9
#define SDLK_NUMLOCK SDLK_NUMLOCKCLEAR
#define SDLK_SCROLLOCK SDLK_SCROLLLOCK
#define SDLK_RMETA SDLK_RGUI
#define SDLK_LMETA SDLK_LGUI
#define SDLK_LSUPER SDLK_LGUI
#define SDLK_RSUPER SDLK_RGUI
#define SDLK_PRINT SDLK_PRINTSCREEN

typedef SDL_Keycode SDLKey;
typedef SDL_Keymod SDLMod;

inline int SDL_SetAlpha(SDL_Surface* s, Uint32 flag, Uint8 alpha) {
  if (flag & SDL_SRCALPHA) {
    SDL_SetSurfaceBlendMode(s, SDL_BLENDMODE_BLEND);
    return SDL_SetSurfaceAlphaMod(s, alpha);
  }
  SDL_SetSurfaceBlendMode(s, SDL_BLENDMODE_NONE);
  return 0;
}

inline int SDL_SetColorKey_Compat(SDL_Surface* s, Uint32 flag, Uint32 key) {
  return SDL_SetColorKey(s, (flag & SDL_SRCCOLORKEY) ? SDL_TRUE : SDL_FALSE, key);
}

inline SDL_Surface* SDL_DisplayFormat(SDL_Surface* s) {
  return SDL_ConvertSurfaceFormat(s, SDL_PIXELFORMAT_RGB888, 0);
}

inline SDL_Surface* SDL_DisplayFormatAlpha(SDL_Surface* s) {
  return SDL_ConvertSurfaceFormat(s, SDL_PIXELFORMAT_ARGB8888, 0);
}

#define SDL_RLEACCELOK 0x00004000

struct SDL_PixelFormat_Compat {
  Uint8 BitsPerPixel = 32;
};

struct SDL_VideoInfo {
  SDL_PixelFormat_Compat* vfmt;
};

inline SDL_Window* g_nx_window = nullptr;
inline SDL_GLContext g_nx_glctx = nullptr;

inline const SDL_VideoInfo* SDL_GetVideoInfo() {
  static SDL_PixelFormat_Compat fmt{32};
  static SDL_VideoInfo info{&fmt};
  return &info;
}

inline SDL_Surface* SDL_SetVideoMode(int width, int height, int bpp, Uint32 flags) {
  if (!g_nx_window) {
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 2);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 0);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_ES);
    g_nx_window = SDL_CreateWindow("rlvm-nx", SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED,
                                   1280, 720, SDL_WINDOW_OPENGL | SDL_WINDOW_FULLSCREEN);
    g_nx_glctx = SDL_GL_CreateContext(g_nx_window);
  }
  static SDL_Surface* dummy = SDL_CreateRGBSurface(0, width, height, 32, 0, 0, 0, 0);
  return dummy;
}

inline void SDL_GL_SwapBuffers() {
  if (g_nx_window) SDL_GL_SwapWindow(g_nx_window);
}

inline void SDL_WM_SetIcon(SDL_Surface*, Uint8*) {}
inline void SDL_WM_SetCaption(const char*, const char*) {}
#define SDL_AllocSurface SDL_CreateRGBSurface
