#include <switch.h>
#include "systems/sdl/sdl_event_system.h"
#include "systems/base/graphics_system.h"
#include "systems/base/system.h"
#include "systems/base/text_system.h"
#include "systems/base/text_window.h"
#include "machine/rlmachine.h"
#include "nx_tutorial.h"

extern "C" bool g_rlvm_is_paused;
extern "C" bool g_rlvm_finish_line;
extern "C" bool g_instant_line;
extern "C" bool g_is_textout_active;
extern "C" void RLVMPlaytimeTick();

namespace {
bool g_pad_init = false;
PadState g_pad;
float g_cx = 320.0f, g_cy = 240.0f;
bool g_touch_down = false;
int g_boost_ticks = 0;
bool g_a_sent_advance = false;
}

void PollSwitchInput(SDLEventSystem* ev, RLMachine& machine, Point& mouse_pos,
                     int& b1, int& b2, bool& ctrl_pressed) {
  if (!g_pad_init) {
    padConfigureInput(1, HidNpadStyleSet_NpadStandard);
    padInitializeDefault(&g_pad);
    hidInitializeTouchScreen();
    g_pad_init = true;
  }

  Size scr = machine.system().graphics().screen_size();
  float max_w = (scr.width() > 0) ? (float)scr.width() : 640.0f;
  float max_h = (scr.height() > 0) ? (float)scr.height() : 480.0f;

  padUpdate(&g_pad);
  RLVMPlaytimeTick();
  const bool exit_combo =
      (padGetButtons(&g_pad) & (HidNpadButton_Plus | HidNpadButton_Minus)) ==
      (HidNpadButton_Plus | HidNpadButton_Minus);
  if (exit_combo) {
    machine.Halt();
  }
  u64 kDown = padGetButtonsDown(&g_pad);
  u64 kHeld = padGetButtons(&g_pad);
  u64 kUp = padGetButtonsUp(&g_pad);
  HidAnalogStickState lstick = padGetStickPos(&g_pad, 0);
  HidAnalogStickState rstick = padGetStickPos(&g_pad, 1);

  // ZL / L3 buttons: Toggle text window visibility (send space key down/up)
  if (kDown & (HidNpadButton_ZL | HidNpadButton_StickL)) {
    SDL_Event ed{}; ed.type = SDL_KEYDOWN; ed.key.keysym.sym = SDLK_SPACE; SDL_PushEvent(&ed);
    SDL_Event eu{}; eu.type = SDL_KEYUP; eu.key.keysym.sym = SDLK_SPACE; SDL_PushEvent(&eu);
  }

  // R3 (right stick press): Open tutorial (exit combo has priority)
  if (!exit_combo && (kDown & HidNpadButton_StickR)) {
    const char* gfolder = getenv("RLVM_GAME_FOLDER");
    if (!gfolder) gfolder = getenv("RLVM_SAVE_ID");
    if (!gfolder) gfolder = "game";
    RunSwitchTutorial(gfolder);
    // Consume input frame to prevent click-through
    padUpdate(&g_pad);
    return;
  }

  auto win = machine.system().text().GetCurrentWindow();
  bool in_sel = (win && win->in_selection_mode());
  bool in_pause = machine.system().text().in_pause_state();

  HidTouchScreenState tstate = {0};
  if (hidGetTouchScreenStates(&tstate, 1) && tstate.count > 0) {
    float tx = (tstate.touches[0].x / 1280.0f) * max_w;
    float ty = (tstate.touches[0].y / 720.0f) * max_h;
    g_cx = tx; g_cy = ty;
    mouse_pos = Point((int)g_cx, (int)g_cy);
    ev->InjectMouseMovement(machine, mouse_pos); { SDL_Event me{}; me.type = SDL_MOUSEMOTION; me.motion.x = (int)g_cx; me.motion.y = (int)g_cy; SDL_PushEvent(&me); }
    if (!g_touch_down) {
      g_touch_down = true;
      if (!g_rlvm_is_paused) { g_rlvm_finish_line = true; g_boost_ticks = 15; }
      b1 = 1; ev->InjectMouseDown(machine); { SDL_Event be{}; be.type = SDL_MOUSEBUTTONDOWN; be.button.button = SDL_BUTTON_LEFT; be.button.state = SDL_PRESSED; be.button.x = (int)g_cx; be.button.y = (int)g_cy; SDL_PushEvent(&be); }
    }
  } else if (g_touch_down) {
    g_touch_down = false;
    b1 = 2; ev->InjectMouseUp(machine); { SDL_Event be{}; be.type = SDL_MOUSEBUTTONUP; be.button.button = SDL_BUTTON_LEFT; be.button.state = SDL_PRESSED; be.button.x = (int)g_cx; be.button.y = (int)g_cy; SDL_PushEvent(&be); }
  }

  float speed = (kHeld & (HidNpadButton_L | HidNpadButton_R)) ? 14.0f : 7.0f;
  float dx = 0.0f, dy = 0.0f;
  if (lstick.x > 4000 || lstick.x < -4000) dx = (lstick.x / 32767.0f) * speed;
  if (lstick.y > 4000 || lstick.y < -4000) dy = -(lstick.y / 32767.0f) * speed;
  if (rstick.x > 4000 || rstick.x < -4000) dx = (rstick.x / 32767.0f) * speed;
  if (rstick.y > 4000 || rstick.y < -4000) dy = -(rstick.y / 32767.0f) * speed;

  if (kDown & HidNpadButton_Up) {
    if (in_sel && win) {
      win->HighlightPrevSelection();
    } else {
      SDL_Event e{}; e.type = SDL_KEYDOWN; e.key.keysym.sym = SDLK_UP; SDL_PushEvent(&e);
    }
  }
  if (kUp & HidNpadButton_Up) {
    if (!in_sel) {
      SDL_Event e{}; e.type = SDL_KEYUP; e.key.keysym.sym = SDLK_UP; SDL_PushEvent(&e);
    }
  }
  if (kDown & HidNpadButton_Down) {
    if (in_sel && win) {
      win->HighlightNextSelection();
    } else {
      SDL_Event e{}; e.type = SDL_KEYDOWN; e.key.keysym.sym = SDLK_DOWN; SDL_PushEvent(&e);
    }
  }
  if (kUp & HidNpadButton_Down) {
    if (!in_sel) {
      SDL_Event e{}; e.type = SDL_KEYUP; e.key.keysym.sym = SDLK_DOWN; SDL_PushEvent(&e);
    }
  }

  if (kDown & HidNpadButton_Left) { SDL_Event be{}; be.type = SDL_MOUSEBUTTONDOWN; be.button.button = SDL_BUTTON_WHEELUP; be.button.state = SDL_PRESSED; be.button.x = (int)g_cx; be.button.y = (int)g_cy; SDL_PushEvent(&be); }
  if (kUp & HidNpadButton_Left) { SDL_Event be{}; be.type = SDL_MOUSEBUTTONUP; be.button.button = SDL_BUTTON_WHEELUP; be.button.state = SDL_RELEASED; be.button.x = (int)g_cx; be.button.y = (int)g_cy; SDL_PushEvent(&be); }
  if (kDown & HidNpadButton_Right) { SDL_Event be{}; be.type = SDL_MOUSEBUTTONDOWN; be.button.button = SDL_BUTTON_WHEELDOWN; be.button.state = SDL_PRESSED; be.button.x = (int)g_cx; be.button.y = (int)g_cy; SDL_PushEvent(&be); }
  if (kUp & HidNpadButton_Right) { SDL_Event be{}; be.type = SDL_MOUSEBUTTONUP; be.button.button = SDL_BUTTON_WHEELDOWN; be.button.state = SDL_RELEASED; be.button.x = (int)g_cx; be.button.y = (int)g_cy; SDL_PushEvent(&be); }

  if (dx != 0.0f || dy != 0.0f) {
    g_cx += dx; g_cy += dy;
    if (g_cx < 0) g_cx = 0;
    if (g_cy < 0) g_cy = 0;
    if (g_cx >= max_w) g_cx = max_w - 1;
    if (g_cy >= max_h) g_cy = max_h - 1;
    mouse_pos = Point((int)g_cx, (int)g_cy);
    ev->InjectMouseMovement(machine, mouse_pos); { SDL_Event me{}; me.type = SDL_MOUSEMOTION; me.motion.x = (int)g_cx; me.motion.y = (int)g_cy; SDL_PushEvent(&me); }
  }

  if (kDown & HidNpadButton_A) {
    g_boost_ticks = 8;
    if (!g_rlvm_is_paused) { g_rlvm_finish_line = true; g_boost_ticks = 15; }
    if (g_is_textout_active && !in_sel) {
      // Instant-complete only the current line; do not send advance events
      // or the following pause would be skipped immediately.
      g_instant_line = true;
      g_a_sent_advance = false;
    } else {
      g_instant_line = false;
      g_a_sent_advance = true;
      b1 = 1; ev->InjectMouseDown(machine); { SDL_Event be{}; be.type = SDL_MOUSEBUTTONDOWN; be.button.button = SDL_BUTTON_LEFT; be.button.state = SDL_PRESSED; be.button.x = (int)g_cx; be.button.y = (int)g_cy; SDL_PushEvent(&be); }
      if (in_sel && win) {
        win->SelectCurrentSelection();
      } else {
        SDL_Event e{}; e.type = SDL_KEYDOWN; e.key.keysym.sym = SDLK_RETURN; SDL_PushEvent(&e);
      }
    }
  }
  if (kUp & HidNpadButton_A) {
    if (g_a_sent_advance) {
      b1 = 2; ev->InjectMouseUp(machine); { SDL_Event be{}; be.type = SDL_MOUSEBUTTONUP; be.button.button = SDL_BUTTON_LEFT; be.button.state = SDL_PRESSED; be.button.x = (int)g_cx; be.button.y = (int)g_cy; SDL_PushEvent(&be); }
      if (!in_sel) {
        SDL_Event e{}; e.type = SDL_KEYUP; e.key.keysym.sym = SDLK_RETURN; SDL_PushEvent(&e);
      }
    }
    g_a_sent_advance = false;
  }

  if (g_boost_ticks > 0) g_boost_ticks--;
  if (g_rlvm_is_paused) { g_rlvm_finish_line = false; g_boost_ticks = 0; }
  ctrl_pressed = (kHeld & HidNpadButton_ZR) != 0;

  if (kDown & HidNpadButton_Y) { SDL_Event e{}; e.type = SDL_KEYDOWN; e.key.keysym.sym = SDLK_ESCAPE; SDL_PushEvent(&e); }
  if (kUp & HidNpadButton_Y) { SDL_Event e{}; e.type = SDL_KEYUP; e.key.keysym.sym = SDLK_ESCAPE; SDL_PushEvent(&e); }

  if (kDown & HidNpadButton_B) {
    if (in_sel) {
      SDL_Event e{}; e.type = SDL_KEYDOWN; e.key.keysym.sym = SDLK_ESCAPE; SDL_PushEvent(&e);
    } else {
      b2 = 1; SDL_Event be{}; be.type = SDL_MOUSEBUTTONDOWN; be.button.button = SDL_BUTTON_RIGHT; be.button.state = SDL_PRESSED; be.button.x = (int)g_cx; be.button.y = (int)g_cy; SDL_PushEvent(&be);
    }
  }
  if (kUp & HidNpadButton_B) {
    if (in_sel) {
      SDL_Event e{}; e.type = SDL_KEYUP; e.key.keysym.sym = SDLK_ESCAPE; SDL_PushEvent(&e);
    } else {
      b2 = 2; SDL_Event be{}; be.type = SDL_MOUSEBUTTONUP; be.button.button = SDL_BUTTON_RIGHT; be.button.state = SDL_RELEASED; be.button.x = (int)g_cx; be.button.y = (int)g_cy; SDL_PushEvent(&be);
    }
  }
}
