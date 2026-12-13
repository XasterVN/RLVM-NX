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

#include "systems/sdl/sdl_text_window.h"

#include <SDL_opengl.h>
#include <SDL_ttf.h>

#include <string>
#include <vector>

#include "libreallive/gameexe.h"
#include "systems/base/colour.h"
#include "systems/base/graphics_system.h"
#include "systems/base/selection_element.h"
#include "systems/base/system_error.h"
#include "systems/base/text_window_button.h"
#include "systems/sdl/sdl_surface.h"
#include "systems/sdl/sdl_system.h"
#include "systems/sdl/sdl_text_system.h"
#include "systems/sdl/sdl_utils.h"
#include "utf8cpp/utf8.h"
#include "utilities/exception.h"
#include "utilities/string_utilities.h"

SDLTextWindow::SDLTextWindow(SDLSystem& system, int window_num)
    : TextWindow(system, window_num), sdl_system_(system) {
  ClearWin();
}

SDLTextWindow::~SDLTextWindow() {}

std::shared_ptr<Surface> SDLTextWindow::GetTextSurface() { return surface_; }

std::shared_ptr<Surface> SDLTextWindow::GetNameSurface() {
  return name_surface_;
}

void SDLTextWindow::ClearWin() {
  TextWindow::ClearWin();

  // Allocate the text window surface
  if (!surface_)
    surface_.reset(new SDLSurface(getSDLGraphics(system()), GetTextSurfaceSize()));
  surface_->Fill(RGBAColour::Clear());

  name_surface_.reset();
}

void SDLTextWindow::RenderNameInBox(const std::string& utf8str) {
  RGBColour shadow = RGBAColour::Black().rgb();
  name_surface_ = system_.text().RenderText(
      utf8str, font_size_in_pixels(), 0, 0, font_colour_, &shadow, 0);
}

void SDLTextWindow::AddSelectionItem(const std::string& utf8str,
                                     int selection_id) {
  RGBColour shadow = RGBAColour::Black().rgb();
  RGBColour highlight_colour(255, 255, 0);

  int size = font_size_in_pixels();
  int total_width = 0;
  std::string::const_iterator it = utf8str.begin();
  std::string::const_iterator strend = utf8str.end();
  while (it != strend) {
    std::string::const_iterator char_start = it;
    int codepoint;
    try {
      codepoint = utf8::next(it, strend);
    } catch (...) {
      codepoint = static_cast<unsigned char>(*it);
      ++it;
    }
    total_width += system_.text().GetCharWidth(size, codepoint);
  }

  int text_width = total_width + 2; // +2 for shadow
  int text_height = size + 2; // +2 for shadow
  Size textSurfaceSize(text_width, text_height);

  std::shared_ptr<Surface> text_norm_surf = system().graphics().BuildSurface(textSurfaceSize);
  text_norm_surf->Fill(RGBAColour::Clear());

  std::shared_ptr<Surface> text_hi_surf = system().graphics().BuildSurface(textSurfaceSize);
  text_hi_surf->Fill(RGBAColour::Clear());

  it = utf8str.begin();
  int currentX = 0;
  int currentY = 0;
  while (it != strend) {
    std::string::const_iterator char_start = it;
    int codepoint;
    try {
      codepoint = utf8::next(it, strend);
    } catch (...) {
      codepoint = static_cast<unsigned char>(*it);
      ++it;
    }
    std::string character(char_start, it);

    system_.text().RenderGlyphOnto(character,
                                   size,
                                   false,
                                   font_colour_,
                                   &shadow,
                                   currentX,
                                   currentY,
                                   text_norm_surf);

    system_.text().RenderGlyphOnto(character,
                                   size,
                                   false,
                                   highlight_colour,
                                   &shadow,
                                   currentX,
                                   currentY,
                                   text_hi_surf);

    currentX += system_.text().GetCharWidth(size, codepoint);
  }

  Size textSize = text_norm_surf->GetSize();
  int padding_x = 8;
  int padding_y = 1;
  Size bannerSize(textSize.width() + padding_x * 2, textSize.height() + padding_y * 2);

  std::shared_ptr<SDLSurface> normal_surf(
      new SDLSurface(getSDLGraphics(system()), bannerSize));
  normal_surf->Fill(RGBAColour::Clear());
  text_norm_surf->BlitToSurface(*normal_surf, text_norm_surf->GetRect(), Rect(Point(padding_x, padding_y), textSize), 255);

  std::shared_ptr<SDLSurface> highlighted_surf(
      new SDLSurface(getSDLGraphics(system()), bannerSize));
  highlighted_surf->Fill(RGBAColour::Clear());
  highlighted_surf->Fill(RGBAColour(30, 144, 255, 160), highlighted_surf->GetRect());
  highlighted_surf->Fill(RGBAColour(255, 255, 255, 220), Rect(0, 0, Size(bannerSize.width(), 2)));
  highlighted_surf->Fill(RGBAColour(255, 255, 255, 220), Rect(0, bannerSize.height() - 2, Size(bannerSize.width(), 2)));
  highlighted_surf->Fill(RGBAColour(255, 255, 255, 220), Rect(0, 0, Size(2, bannerSize.height())));
  highlighted_surf->Fill(RGBAColour(255, 255, 255, 220), Rect(bannerSize.width() - 2, 0, Size(2, bannerSize.height())));
  text_hi_surf->BlitToSurface(*highlighted_surf, text_hi_surf->GetRect(), Rect(Point(padding_x, padding_y), textSize), 255);

  Point position = GetTextSurfaceRect().origin() +
                   Size(text_insertion_point_x_, text_insertion_point_y_) - Size(padding_x, padding_y);

  std::unique_ptr<SelectionElement> element(
      new SelectionElement(system(),
                           normal_surf,
                           highlighted_surf,
                           selectionCallback(),
                           selection_id,
                           position));

  text_insertion_point_y_ += (font_size_in_pixels_ + y_spacing_ + ruby_size_);
  selections_.push_back(std::move(element));
}

void SDLTextWindow::DisplayRubyText(const std::string& utf8str) {
  if (ruby_begin_point_ != -1) {
    std::shared_ptr<TTF_Font> font =
        sdl_system_.text().GetFontOfSize(ruby_text_size());
    int end_point = text_insertion_point_x_ - x_spacing_;

    if (ruby_begin_point_ > end_point) {
      ruby_begin_point_ = -1;
      throw rlvm::Exception("We don't handle ruby across line breaks yet!");
    }

    SDL_Color colour;
    RGBColourToSDLColor(font_colour_, &colour);
    SDL_Surface* tmp =
        TTF_RenderUTF8_Blended(font.get(), utf8str.c_str(), colour);
    if (!tmp) {
      ruby_begin_point_ = -1;
      return;
    }

    // Render glyph to surface
    int w = tmp->w;
    int h = tmp->h;
    int height_location = text_insertion_point_y_ - ruby_text_size();
    int width_start =
        int(ruby_begin_point_ + ((end_point - ruby_begin_point_) * 0.5f) -
            (w * 0.5f));
    surface_->blitFROMSurface(
        tmp,
        Rect(Point(0, 0), Size(w, h)),
        Rect(Point(width_start, height_location), Size(w, h)),
        255);
    SDL_FreeSurface(tmp);

    system_.graphics().MarkScreenAsDirty(GUT_TEXTSYS);

    ruby_begin_point_ = -1;
  }

  last_token_was_name_ = false;
}
