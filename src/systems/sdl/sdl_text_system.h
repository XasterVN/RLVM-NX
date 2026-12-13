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

#ifndef SRC_SYSTEMS_SDL_SDL_TEXT_SYSTEM_H_
#define SRC_SYSTEMS_SDL_SDL_TEXT_SYSTEM_H_

#include <SDL_ttf.h>

#include <map>
#include <set>
#include <string>
#include <tuple>
#include <unordered_map>

#include "systems/base/text_system.h"

class Point;
class RLMachine;
class SDLSystem;
class SDLTextWindow;
class TextWindow;

class SDLTextSystem : public TextSystem {
 public:
  SDLTextSystem(SDLSystem& system, Gameexe& gameexe);
  ~SDLTextSystem();

  virtual std::shared_ptr<TextWindow> GetTextWindow(int text_window_number) override;

  virtual Size RenderGlyphOnto(const std::string& current,
                               int font_size,
                               bool italic,
                               const RGBColour& font_colour,
                               const RGBColour* shadow_colour,
                               int insertion_point_x,
                               int insertion_point_y,
                               const std::shared_ptr<Surface>& destination) override;
  virtual int GetCharWidth(int size, uint32_t codepoint) override;
  bool FontIsMonospaced() override;
  int font_scale_percent() const override { return font_scale_percent_; }
  int font_letter_spacing() const override { return font_letter_spacing_; }

  // Returns (and caches) a SDL_ttf font object for a font of |size|.
  std::shared_ptr<TTF_Font> GetFontOfSize(int size);
  std::shared_ptr<TTF_Font> GetFallbackFontOfSize(int size);

 private:
  // Font storage.
  typedef std::map<int, std::shared_ptr<TTF_Font>> FontSizeMap;
  FontSizeMap map_;
  FontSizeMap fallback_map_;

  SDLSystem& sdl_system_;

  // Cache of computed glyph widths keyed by (font pointer, size, codepoint)
  // as a tuple: a struct key, NOT a bitwise-combined integer, so distinct
  // triples can never collide. Speeds up fast text skipping (ZR).
  typedef std::tuple<TTF_Font*, int, uint32_t> WidthCacheKey;
  struct WidthCacheKeyHash {
    size_t operator()(const WidthCacheKey& key) const {
      size_t h = std::hash<void*>()(std::get<0>(key));
      h ^= std::hash<int>()(std::get<1>(key)) + 0x9e3779b9 + (h << 6) + (h >> 2);
      h ^= std::hash<uint32_t>()(std::get<2>(key)) + 0x9e3779b9 + (h << 6) + (h >> 2);
      return h;
    }
  };
  std::unordered_map<WidthCacheKey, int, WidthCacheKeyHash> width_cache_;

  // Font sizes whose fallback TTF_OpenFont already failed this session:
  // don't re-hit the disk for every missing glyph.
  std::set<int> fallback_missing_;

  std::unique_ptr<bool> is_monospace_;

  bool font_bold_ = false;
  int font_scale_percent_ = 100;
  float font_scale_mult_ = 1.0f;
  float font_width_mult_ = 1.0f;
  int font_letter_spacing_ = 0;
};

#endif  // SRC_SYSTEMS_SDL_SDL_TEXT_SYSTEM_H_
