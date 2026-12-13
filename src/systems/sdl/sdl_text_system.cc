// -*- Mode: C++; tab-width:2; indent-tabs-mode: nil; c-basic-offset: 2 -*-
// vi:tw=80:et:ts=2:sts=2
//
// -----------------------------------------------------------------------
//
// This file is part of RLVM, a RealLive virtual machine clone.
//
// -----------------------------------------------------------------------
//
// Copyright (C) 2006, 2007 Elliot Glaysher
//
// This program is free software; you can redistribute it and/or modify
// it under the terms of the GNU General Public License as published by
// the Free Software Foundation; either version 3 of the License, or
// (at your option) any later version.
//
// This program is distributed in the hope that it will be useful,
// but WITHOUT ANY WARRANTY; without even the implied warranty of
// MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
// GNU General Public License for more details.
//
// You should have received a copy of the GNU General Public License
// along with this program; if not, write to the Free Software
// Foundation, Inc., 51 Franklin St, Fifth Floor, Boston, MA 02110-1301, USA.
//
// -----------------------------------------------------------------------

#include "systems/sdl/sdl_text_system.h"

#include <SDL_ttf.h>
#include <utf8.h>

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <iostream>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>

#include "systems/base/graphics_system.h"
#include "systems/base/rect.h"
#include "systems/base/system_error.h"
#include "systems/base/text_key_cursor.h"
#include "systems/sdl/sdl_surface.h"
#include "systems/sdl/sdl_system.h"
#include "systems/sdl/sdl_text_window.h"
#include "systems/sdl/sdl_utils.h"
#include "utilities/exception.h"
#include "utilities/find_font_file.h"
#include "libreallive/gameexe.h"

namespace {
int EnvIntClamped(const char* name, int def, int lo, int hi) {
  const char* v = std::getenv(name);
  if (!v || !v[0]) return def;
  char* end = nullptr;
  long parsed = std::strtol(v, &end, 10);
  if (end == v) return def;
  if (parsed < lo) return lo;
  if (parsed > hi) return hi;
  return static_cast<int>(parsed);
}
int SnapFontPct(int v, int lo) {
  v = std::max(lo, std::min(lo + 30, v));
  int snapped = lo + ((v - lo + 2) / 5) * 5;
  return std::min(snapped, lo + 30);
}
int ScaledFontSize(int size, float mult) {
  return std::max(8, static_cast<int>(std::lround(size * mult)));
}
int ScaledGlyphWidth(int w, float mult) {
  return std::max(1, static_cast<int>(std::lround(w * mult)));
}
std::shared_ptr<SDL_Surface> ScaleSurfaceWidth(
    const std::shared_ptr<SDL_Surface>& src, float mult) {
  if (!src || src->w <= 0 || src->h <= 0) return src;
  int new_w = std::max(1, static_cast<int>(std::lround(src->w * mult)));
  if (new_w == src->w) return src;
  std::shared_ptr<SDL_Surface> dst(
      SDL_CreateRGBSurface(0, new_w, src->h, src->format->BitsPerPixel,
                           src->format->Rmask, src->format->Gmask,
                           src->format->Bmask, src->format->Amask),
      SDL_FreeSurface);
  if (!dst) return src;
  SDL_Rect src_rect = {0, 0, src->w, src->h};
  SDL_Rect dst_rect = {0, 0, dst->w, dst->h};
  if (SDL_BlitScaled(src.get(), &src_rect, dst.get(), &dst_rect) != 0) return src;
  return dst;
}
}  // namespace

SDLTextSystem::SDLTextSystem(SDLSystem& system, Gameexe& gameexe)
    : TextSystem(system, gameexe), sdl_system_(system) {
  if (TTF_Init() == -1) {
    std::ostringstream oss;
    oss << "Error initializing SDL_ttf: " << TTF_GetError();
    throw SystemError(oss.str());
  }
  font_bold_ = EnvIntClamped("RLVM_FONT_BOLD", 0, 0, 1) != 0;
  font_scale_percent_ = SnapFontPct(EnvIntClamped("RLVM_FONT_SCALE", 100, 85, 115), 85);
  int width_pct = SnapFontPct(EnvIntClamped("RLVM_FONT_WIDTH", 100, 80, 110), 80);
  font_scale_mult_ = font_scale_percent_ / 100.0f;
  font_width_mult_ = width_pct / 100.0f;
  font_letter_spacing_ = EnvIntClamped("RLVM_FONT_SPACING", 0, -3, 2);
}

SDLTextSystem::~SDLTextSystem() {
  // We should be calling TTF_Quit() here, but somebody is holding on to a font
  // reference so we'll just leak the FreeType structures.
}

std::shared_ptr<TextWindow> SDLTextSystem::GetTextWindow(int text_window) {
  WindowMap::iterator it = text_window_.find(text_window);
  if (it == text_window_.end()) {
    it = text_window_.emplace(text_window,
                              std::shared_ptr<TextWindow>(new SDLTextWindow(
                                  sdl_system_, text_window))).first;
  }

  return it->second;
}

Size SDLTextSystem::RenderGlyphOnto(
    const std::string& current,
    int font_size,
    bool italic,
    const RGBColour& font_colour,
    const RGBColour* shadow_colour,
    int insertion_point_x,
    int insertion_point_y,
    const std::shared_ptr<Surface>& destination) {
  SDLSurface* sdl_surface = static_cast<SDLSurface*>(destination.get());

  std::shared_ptr<TTF_Font> font = GetFontOfSize(font_size);
  uint16_t codepoint = 0;
  try {
    std::string::const_iterator it = current.begin();
    if (it != current.end()) {
      codepoint = utf8::next(it, current.end());
    }
  } catch (...) {}

  SDL_Color sdl_colour;
  RGBColourToSDLColor(font_colour, &sdl_colour);
  std::shared_ptr<SDL_Surface> character(
      TTF_RenderUTF8_Blended(font.get(), current.c_str(), SDL_Color{255, 255, 255, 255}),
      SDL_FreeSurface);

  if (character == NULL && codepoint != 0) {
    font = GetFallbackFontOfSize(font_size);
    if (italic) {
      TTF_SetFontStyle(font.get(), (font_bold_ ? TTF_STYLE_BOLD : TTF_STYLE_NORMAL) | TTF_STYLE_ITALIC);
    }
    character.reset(
        TTF_RenderUTF8_Blended(font.get(), current.c_str(), SDL_Color{255, 255, 255, 255}),
        SDL_FreeSurface);
  }

  if (character == NULL) {
    // Bug during Kyou's path. The string is printed "". Regression in parser?
    std::cerr << "WARNING. TTF_RenderUTF8_Blended didn't render the "
              << "character \"" << current << "\". Hopefully continuing..."
              << std::endl;
    return Size(0, 0);
  }

  std::shared_ptr<SDL_Surface> shadow;
  if (shadow_colour && sdl_system_.text().font_shadow()) {
    SDL_Color sdl_shadow_colour;
    RGBColourToSDLColor(*shadow_colour, &sdl_shadow_colour);

    shadow.reset(
        TTF_RenderUTF8_Blended(font.get(), current.c_str(), sdl_shadow_colour),
        SDL_FreeSurface);
  }

  if (italic) {
    TTF_SetFontStyle(font.get(), font_bold_ ? TTF_STYLE_BOLD : TTF_STYLE_NORMAL);
  }

  if (font_width_mult_ != 1.0f) {
    character = ScaleSurfaceWidth(character, font_width_mult_);
    if (shadow) shadow = ScaleSurfaceWidth(shadow, font_width_mult_);
  }

  Point insertion(insertion_point_x, insertion_point_y);

  if (shadow) {
    Size offset(shadow->w, shadow->h);
    sdl_surface->blitFROMSurface(shadow.get(),
                                 Rect(Point(0, 0), offset),
                                 Rect(insertion + Point(2, 2), offset),
                                 255);
  }

  Size size(character->w, character->h);
  sdl_surface->blitFROMSurface(
      character.get(), Rect(Point(0, 0), size), Rect(insertion, size), 255);
  return size;
}

int SDLTextSystem::GetCharWidth(int size, uint32_t codepoint) {
  std::shared_ptr<TTF_Font> font = GetFontOfSize(size);
  // Injective struct key (font, size, full codepoint): no XOR packing, so
  // distinct triples can never collide, and codepoints > 0xFFFF are kept.
  WidthCacheKey cache_key(font.get(), size, codepoint);
  std::unordered_map<WidthCacheKey, int, WidthCacheKeyHash>::const_iterator
      cached = width_cache_.find(cache_key);
  if (cached != width_cache_.end()) {
    return cached->second;
  }

  int result = 0;
  bool metrics_ok = true;
  {
    int minx = 0, maxx = 0, miny = 0, maxy = 0, advance = 0;
    if (codepoint == 0 || TTF_GlyphMetrics(font.get(), codepoint, &minx, &maxx, &miny, &maxy, &advance) != 0 || advance == 0) {
      font = GetFallbackFontOfSize(size);
      if (TTF_GlyphMetrics(font.get(), codepoint, &minx, &maxx, &miny, &maxy, &advance) != 0) {
        metrics_ok = false;
      }
    }

    std::string font_filename = FindFontFile(system()).filename().string();
    bool is_custom = (font_filename != "msgothic.ttc" && font_filename != "font.ttf");

    if (is_custom) {
      if (codepoint == 0x0020) {
        result = std::max(5, size / 4);
      } else if (advance > 0 && advance < size * 0.9) {
        result = std::max(1, advance - 1);
      } else {
        int box_width = maxx - minx;
        if (box_width > 0) {
          int width = std::max(maxx, box_width);
          if (advance > 0 && width > advance) width = advance;
          result = width;
        } else {
          result = advance;
        }
      }
    } else {
      result = advance;
    }
  }

  if (font_width_mult_ != 1.0f && result > 0) {
    result = ScaledGlyphWidth(result, font_width_mult_);
  }

  if (metrics_ok) {
    width_cache_[cache_key] = result;
  }
  return result;
}

std::shared_ptr<TTF_Font> SDLTextSystem::GetFontOfSize(int size) {
  FontSizeMap::iterator it = map_.find(size);
  if (it == map_.end()) {
    std::string filename = FindFontFile(system()).native();
    TTF_Font* f = TTF_OpenFont(filename.c_str(), ScaledFontSize(size, font_scale_mult_));
    if (f == NULL) {
      std::ostringstream oss;
      oss << "Error loading font: " << TTF_GetError();
      throw SystemError(oss.str());
    }

    TTF_SetFontHinting(f, TTF_HINTING_LIGHT);
    TTF_SetFontStyle(f, font_bold_ ? TTF_STYLE_BOLD : TTF_STYLE_NORMAL);

    // Build a smart_ptr to own this font, and set a deleter function.
    std::shared_ptr<TTF_Font> font(f, TTF_CloseFont);

    map_[size] = font;

    // Now that we've put this font into the cache, we can safely use
    // GetCharWidth to ensure whether we're monospaced.
    if (!is_monospace_.get()) {
      is_monospace_.reset(new bool);
      // Why not use TTF_FontFaceIsFixedWidth()? Because that checks if the
      // font is fixed width, which msgothic.ttc among others is not. However,
      // it does use monospaced characters.
      *is_monospace_ = GetCharWidth(size, 'i') == GetCharWidth(size, 'm');
    }
    return font;
  } else {
    return it->second;
  }
}

std::shared_ptr<TTF_Font> SDLTextSystem::GetFallbackFontOfSize(int size) {
  if (fallback_missing_.count(size)) {
    return GetFontOfSize(size);
  }
  FontSizeMap::iterator it = fallback_map_.find(size);
  if (it == fallback_map_.end()) {
    boost::filesystem::path default_font_path = "sdmc:/switch/rlvm/font.ttf";
    if (!boost::filesystem::exists(default_font_path)) {
      default_font_path = FindFontFileFinal(system().gameexe(), "msgothic.ttc");
    }
    TTF_Font* f = TTF_OpenFont(default_font_path.native().c_str(), ScaledFontSize(size, font_scale_mult_));
    if (f == NULL) {
      // Remember the failure for this size: without this, every missing
      // glyph re-opens the fallback font file from disk.
      fallback_missing_.insert(size);
      return GetFontOfSize(size);
    }
    TTF_SetFontHinting(f, TTF_HINTING_LIGHT);
    TTF_SetFontStyle(f, font_bold_ ? TTF_STYLE_BOLD : TTF_STYLE_NORMAL);
    std::shared_ptr<TTF_Font> font(f, TTF_CloseFont);
    fallback_map_[size] = font;
    return font;
  } else {
    return it->second;
  }
}

bool SDLTextSystem::FontIsMonospaced() {
  return is_monospace_ ? *is_monospace_ : false;
}
