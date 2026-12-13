#include "nx_tutorial.h"
#include <switch.h>
#include <SDL.h>
#include <SDL_ttf.h>
#include <GLES2/gl2.h>
#include <cstdint>
#include <vector>
#include <string>
#include <fstream>
#include <sstream>
#include <algorithm>
#include <cmath>
#include <unordered_map>
#include <sys/stat.h>
#include <boost/filesystem.hpp>

namespace fs = boost::filesystem;

// Legacy GL1 fixed-function entry points are provided by gl_compat.cc
// (GLES2 has no glColor4f / matrix stack), mirroring the portlibs GL/gl.h
// declarations used by the rest of the SDL backend.
#ifndef GL_PROJECTION
#define GL_PROJECTION 0x1701
#endif
#ifndef GL_MODELVIEW
#define GL_MODELVIEW 0x1700
#endif
#ifndef GL_UNPACK_ROW_LENGTH
#define GL_UNPACK_ROW_LENGTH 0x0CF3
#endif
#ifndef GL_SCISSOR_TEST
#define GL_SCISSOR_TEST 0x0C11
#endif
extern "C" {
void glColor4f(float r, float g, float b, float a);
void glMatrixMode(unsigned int mode);
void glLoadIdentity();
void glOrtho(double left, double right, double bottom, double top, double nearVal, double farVal);
}

namespace {

// Helper to render text as an OpenGL texture
GLuint RenderTextToTexture(TTF_Font* font, const std::string& text, SDL_Color color, int& out_w, int& out_h) {
  if (!font || text.empty()) return 0;
  SDL_Surface* surf = TTF_RenderUTF8_Blended(font, text.c_str(), color);
  if (!surf) return 0;

  SDL_Surface* conv = SDL_ConvertSurfaceFormat(surf, SDL_PIXELFORMAT_ABGR8888, 0);
  if (!conv) {
    SDL_FreeSurface(surf);
    return 0;
  }
  out_w = conv->w;
  out_h = conv->h;

  GLuint tex = 0;
  glGenTextures(1, &tex);
  glBindTexture(GL_TEXTURE_2D, tex);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
  glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, conv->w, conv->h, 0, GL_RGBA, GL_UNSIGNED_BYTE, conv->pixels);
  SDL_FreeSurface(conv);
  SDL_FreeSurface(surf);
  return tex;
}

void DrawQuad(float x, float y, float w, float h, float r, float g, float b, float a) {
  // Simple solid color quad
  glDisable(GL_TEXTURE_2D);
  // Normalized device coordinates (-1 to 1)
  float x1 = (x / 1280.0f) * 2.0f - 1.0f;
  float y1 = 1.0f - (y / 720.0f) * 2.0f;
  float x2 = ((x + w) / 1280.0f) * 2.0f - 1.0f;
  float y2 = 1.0f - ((y + h) / 720.0f) * 2.0f;

  GLfloat vertices[] = {
    x1, y1,
    x2, y1,
    x2, y2,
    x1, y2
  };

  static GLuint prg = 0;
  static GLint loc = -1;
  if (prg == 0) {
    const char* vs_s = "attribute vec2 aP;void main(){gl_Position=vec4(aP,0.0,1.0);}";
    const char* fs_s = "precision mediump float;uniform vec4 uC;void main(){gl_FragColor=uC;}";
    GLuint vs = glCreateShader(GL_VERTEX_SHADER);
    glShaderSource(vs, 1, &vs_s, 0);
    glCompileShader(vs);
    GLuint fs = glCreateShader(GL_FRAGMENT_SHADER);
    glShaderSource(fs, 1, &fs_s, 0);
    glCompileShader(fs);
    prg = glCreateProgram();
    glAttachShader(prg, vs);
    glAttachShader(prg, fs);
    glBindAttribLocation(prg, 0, "aP");
    glLinkProgram(prg);
    glDeleteShader(vs);
    glDeleteShader(fs);
    loc = glGetUniformLocation(prg, "uC");
  }

  glUseProgram(prg);
  glUniform4f(loc, r, g, b, a);

  glEnableVertexAttribArray(0);
  glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 0, vertices);
  glDrawArrays(GL_TRIANGLE_FAN, 0, 4);
}

void DrawTextureQuad(GLuint tex, float x, float y, float w, float h) {
  // Texture quads need the 2D texture binding enabled and a white
  // fragment color so the SDL text surface renders correctly.
  glEnable(GL_TEXTURE_2D);
  glColor4f(1.0f, 1.0f, 1.0f, 1.0f);
  float x1 = (x / 1280.0f) * 2.0f - 1.0f;
  float y1 = 1.0f - (y / 720.0f) * 2.0f;
  float x2 = ((x + w) / 1280.0f) * 2.0f - 1.0f;
  float y2 = 1.0f - ((y + h) / 720.0f) * 2.0f;

  GLfloat vertices[] = {
    x1, y1,  0.0f, 0.0f,
    x2, y1,  1.0f, 0.0f,
    x2, y2,  1.0f, 1.0f,
    x1, y2,  0.0f, 1.0f
  };

  static GLuint prg = 0;
  static GLint loc = -1;
  if (prg == 0) {
    const char* vs_s = "attribute vec2 aP;attribute vec2 aT;varying vec2 vT;void main(){vT=aT;gl_Position=vec4(aP,0.0,1.0);}";
    const char* fs_s = "precision mediump float;uniform sampler2D uS;varying vec2 vT;void main(){gl_FragColor=texture2D(uS,vT);}";
    GLuint vs = glCreateShader(GL_VERTEX_SHADER);
    glShaderSource(vs, 1, &vs_s, 0);
    glCompileShader(vs);
    GLuint fs = glCreateShader(GL_FRAGMENT_SHADER);
    glShaderSource(fs, 1, &fs_s, 0);
    glCompileShader(fs);
    prg = glCreateProgram();
    glAttachShader(prg, vs);
    glAttachShader(prg, fs);
    glBindAttribLocation(prg, 0, "aP");
    glBindAttribLocation(prg, 1, "aT");
    glLinkProgram(prg);
    glDeleteShader(vs);
    glDeleteShader(fs);
    loc = glGetUniformLocation(prg, "uS");
  }

  glUseProgram(prg);
  glUniform1i(loc, 0);
  glActiveTexture(GL_TEXTURE0);
  glBindTexture(GL_TEXTURE_2D, tex);

  glEnableVertexAttribArray(0);
  glEnableVertexAttribArray(1);
  glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 16, vertices);
  glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, 16, vertices + 2);
  glDrawArrays(GL_TRIANGLE_FAN, 0, 4);
}

}  // namespace

namespace {

bool IsValidUtf8(const std::string& s) {
  size_t i = 0;
  auto is_cont = [&s](size_t pos) {
    return pos < s.size() &&
           (static_cast<unsigned char>(s[pos]) & 0xC0) == 0x80;
  };

  while (i < s.size()) {
    const unsigned char c = static_cast<unsigned char>(s[i]);
    if (c <= 0x7F) {
      ++i;
    } else if (c >= 0xC2 && c <= 0xDF) {
      if (!is_cont(i + 1)) return false;
      i += 2;
    } else if (c >= 0xE0 && c <= 0xEF) {
      if (!is_cont(i + 1) || !is_cont(i + 2)) return false;
      i += 3;
    } else if (c >= 0xF0 && c <= 0xF4) {
      if (!is_cont(i + 1) || !is_cont(i + 2) || !is_cont(i + 3)) return false;
      i += 4;
    } else {
      return false;
    }
  }
  return true;
}

uint32_t Cp1251ToCodepoint(unsigned char c) {
  static const uint32_t kCp1251High[0x80] = {
      0x0402, 0x0403, 0x201A, 0x0453, 0x201E, 0x2026, 0x2020, 0x2021,
      0x20AC, 0x2030, 0x0409, 0x2039, 0x040A, 0x040C, 0x040B, 0x040F,
      0x0452, 0x2018, 0x2019, 0x201C, 0x201D, 0x2022, 0x2013, 0x2014,
      0x0098, 0x2122, 0x0459, 0x203A, 0x045A, 0x045C, 0x045B, 0x045F,
      0x00A0, 0x040E, 0x045E, 0x0408, 0x00A4, 0x0490, 0x00A6, 0x00A7,
      0x0401, 0x00A9, 0x0404, 0x00AB, 0x00AC, 0x00AD, 0x00AE, 0x0407,
      0x00B0, 0x00B1, 0x0406, 0x0456, 0x0491, 0x00B5, 0x00B6, 0x00B7,
      0x0451, 0x2116, 0x0454, 0x00BB, 0x0458, 0x0405, 0x0455, 0x0457,
      0x0410, 0x0411, 0x0412, 0x0413, 0x0414, 0x0415, 0x0416, 0x0417,
      0x0418, 0x0419, 0x041A, 0x041B, 0x041C, 0x041D, 0x041E, 0x041F,
      0x0420, 0x0421, 0x0422, 0x0423, 0x0424, 0x0425, 0x0426, 0x0427,
      0x0428, 0x0429, 0x042A, 0x042B, 0x042C, 0x042D, 0x042E, 0x042F,
      0x0430, 0x0431, 0x0432, 0x0433, 0x0434, 0x0435, 0x0436, 0x0437,
      0x0438, 0x0439, 0x043A, 0x043B, 0x043C, 0x043D, 0x043E, 0x043F,
      0x0440, 0x0441, 0x0442, 0x0443, 0x0444, 0x0445, 0x0446, 0x0447,
      0x0448, 0x0449, 0x044A, 0x044B, 0x044C, 0x044D, 0x044E, 0x044F};
  return kCp1251High[c - 0x80];
}

void AppendUtf8(std::string& out, uint32_t cp) {
  if (cp <= 0x7F) {
    out.push_back(static_cast<char>(cp));
  } else if (cp <= 0x7FF) {
    out.push_back(static_cast<char>(0xC0 | (cp >> 6)));
    out.push_back(static_cast<char>(0x80 | (cp & 0x3F)));
  } else if (cp <= 0xFFFF) {
    out.push_back(static_cast<char>(0xE0 | (cp >> 12)));
    out.push_back(static_cast<char>(0x80 | ((cp >> 6) & 0x3F)));
    out.push_back(static_cast<char>(0x80 | (cp & 0x3F)));
  } else {
    out.push_back(static_cast<char>(0xF0 | (cp >> 18)));
    out.push_back(static_cast<char>(0x80 | ((cp >> 12) & 0x3F)));
    out.push_back(static_cast<char>(0x80 | ((cp >> 6) & 0x3F)));
    out.push_back(static_cast<char>(0x80 | (cp & 0x3F)));
  }
}

std::string ConvertCp1251ToUtf8Once(const std::string& s) {
  if (IsValidUtf8(s)) return s;

  std::string out;
  out.reserve(s.size() + s.size() / 4 + 16);
  for (size_t i = 0; i < s.size(); ++i) {
    const unsigned char c = static_cast<unsigned char>(s[i]);
    if (c < 0x80) {
      out.push_back(s[i]);
    } else {
      AppendUtf8(out, Cp1251ToCodepoint(c));
    }
  }
  return out;
}

// Decode one UTF-8 codepoint at byte offset i (advances i past it).
uint32_t NextCodepoint(const std::string& s, size_t& i) {
  unsigned char c = static_cast<unsigned char>(s[i]);
  if (c < 0x80) { ++i; return c; }
  if ((c & 0xE0) == 0xC0 && i + 1 < s.size()) {
    uint32_t cp = ((c & 0x1F) << 6) | (static_cast<unsigned char>(s[i + 1]) & 0x3F);
    i += 2;
    return cp;
  }
  if ((c & 0xF0) == 0xE0 && i + 2 < s.size()) {
    uint32_t cp = ((c & 0x0F) << 12) | ((static_cast<unsigned char>(s[i + 1]) & 0x3F) << 6) |
                  (static_cast<unsigned char>(s[i + 2]) & 0x3F);
    i += 3;
    return cp;
  }
  if ((c & 0xF8) == 0xF0 && i + 3 < s.size()) {
    uint32_t cp = ((c & 0x07) << 18) | ((static_cast<unsigned char>(s[i + 1]) & 0x3F) << 12) |
                  ((static_cast<unsigned char>(s[i + 2]) & 0x3F) << 6) |
                  (static_cast<unsigned char>(s[i + 3]) & 0x3F);
    i += 4;
    return cp;
  }
  ++i;
  return c;
}

uint32_t LowerCodepoint(uint32_t cp) {
  if (cp >= 'A' && cp <= 'Z') return cp + 32;
  if (cp >= 0x0410 && cp <= 0x042F) return cp + 32;  // А..Я -> а..я
  if (cp == 0x0401) return 0x0451;                    // Ё -> ё
  return cp;
}

std::vector<uint32_t> ToLowerCodepoints(const std::string& s) {
  std::vector<uint32_t> out;
  for (size_t i = 0; i < s.size();) out.push_back(LowerCodepoint(NextCodepoint(s, i)));
  return out;
}

bool ContainsCodepoints(const std::vector<uint32_t>& hay,
                        const std::vector<uint32_t>& needle) {
  if (needle.empty() || needle.size() > hay.size()) return false;
  for (size_t i = 0; i + needle.size() <= hay.size(); ++i) {
    bool eq = true;
    for (size_t j = 0; j < needle.size(); ++j) {
      if (hay[i + j] != needle[j]) { eq = false; break; }
    }
    if (eq) return true;
  }
  return false;
}

// Case-insensitive UTF-8 search starting after scroll_line (wrapping).
// Checks each line on its own and joined with the next line, so a query
// split across a wrapped line break still matches.
int FindTutorialMatch(const std::vector<std::string>& lines,
                      const std::vector<uint32_t>& needle, int scroll_line) {
  int total = (int)lines.size();
  if (total == 0 || needle.empty()) return -1;
  for (int step = 1; step <= total; ++step) {
    int cand = scroll_line + step;
    if (cand >= total) cand -= total;
    if (ContainsCodepoints(ToLowerCodepoints(lines[cand]), needle)) {
      return cand;
    }
    int next = cand + 1;
    if (next >= total) next -= total;
    std::string joined = lines[cand] + " " + lines[next];
    if (ContainsCodepoints(ToLowerCodepoints(joined), needle)) {
      return cand;
    }
  }
  return -1;
}

std::string AskSearchKeyboard(const std::string& init_txt) {
  SwkbdConfig kbd;
  if (R_FAILED(swkbdCreate(&kbd, 0))) return init_txt;
  swkbdConfigMakePresetDefault(&kbd);
  swkbdConfigSetType(&kbd, SwkbdType_Normal);
  swkbdConfigSetKeySetDisableBitmask(&kbd, 0);  // no keysets disabled
  swkbdConfigSetInitialText(&kbd, init_txt.c_str());
  swkbdConfigSetHeaderText(&kbd, "Поиск в туториале");
  swkbdConfigSetStringLenMax(&kbd, 64);
  char out[256] = {0};
  Result rc = swkbdShow(&kbd, out, sizeof(out));
  swkbdClose(&kbd);
  return (R_SUCCEEDED(rc) && out[0]) ? std::string(out) : init_txt;
}

}  // namespace

void RunSwitchTutorial(const std::string& game_folder_name) {
  mkdir("sdmc:/switch/rlvm/TUTORIAL", 0777);

  std::string path1 = "sdmc:/switch/rlvm/TUTORIAL/" + game_folder_name + ".txt";
  std::string path2 = "sdmc:/switch/rlvm/TUTORIAL/" + game_folder_name + ".TXT";
  std::string target_path = "";

  if (fs::exists(path1)) target_path = path1;
  else if (fs::exists(path2)) target_path = path2;

  TTF_Font* font = TTF_OpenFont("sdmc:/switch/rlvm/font.ttf", 20);
  if (!font) {
    if (TTF_WasInit() == 0) TTF_Init();
    font = TTF_OpenFont("sdmc:/switch/rlvm/font.ttf", 20);
  }

  GLint saved_unpack_alignment = 4;
  glGetIntegerv(GL_UNPACK_ALIGNMENT, &saved_unpack_alignment);
  if (saved_unpack_alignment <= 0) saved_unpack_alignment = 4;
  auto restore_gl_state = [&]() {
    glUseProgram(0);
    glDisable(GL_SCISSOR_TEST);
    glDisable(GL_TEXTURE_2D);
    glBindTexture(GL_TEXTURE_2D, 0);
    glPixelStorei(GL_UNPACK_ALIGNMENT, saved_unpack_alignment);
    glPixelStorei(GL_UNPACK_ROW_LENGTH, 0);
  };

  // Wait until the L3 / B press that opened the tutorial is released,
  // so we don't instantly close it right after opening.
  {
    PadState pad_wait;
    padConfigureInput(1, HidNpadStyleSet_NpadStandard);
    padInitializeDefault(&pad_wait);
    Uint32 wait_start = SDL_GetTicks();
    while (true) {
      if (!appletMainLoop()) { if (font) TTF_CloseFont(font); return; }
      padUpdate(&pad_wait);
      if (!(padGetButtons(&pad_wait) & (HidNpadButton_StickR | HidNpadButton_B))) break;
      if (SDL_GetTicks() - wait_start >= 3000u) break;
      SDL_Delay(1);
    }
  }

  // Set up OpenGL state used by tutorial rendering
  glViewport(0, 0, 1280, 720);
  glMatrixMode(GL_PROJECTION);
  glLoadIdentity();
  glOrtho(0.0, 1280.0, 720.0, 0.0, -1.0, 1.0);
  glMatrixMode(GL_MODELVIEW);
  glLoadIdentity();
  glEnable(GL_BLEND);
  glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
  glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
  glPixelStorei(GL_UNPACK_ROW_LENGTH, 0);

  if (target_path.empty()) {
    // Show the notification banner for 2 seconds (120 frames) so the game
    // doesn't erase it with its next frame.
    std::string msg = "Туториал не найден: TUTORIAL/" + game_folder_name + ".txt";
    PadState pad;
    padConfigureInput(1, HidNpadStyleSet_NpadStandard);
    padInitializeDefault(&pad);

    int tw = 0, th = 0;
    SDL_Color tc = {255, 255, 255, 255};
    GLuint ttex = RenderTextToTexture(font, msg, tc, tw, th);

    int frames = 0;
    while (frames < 120 && appletMainLoop()) {
      padUpdate(&pad);
      if (padGetButtonsDown(&pad) & (HidNpadButton_B | HidNpadButton_Minus | HidNpadButton_A)) break;

      glViewport(0, 0, 1280, 720);
      glClearColor(0, 0, 0, 1);
      glClear(GL_COLOR_BUFFER_BIT);

      // Draw background banner box
      float bw = (float)(tw + 60);
      float bh = (float)(th + 30);
      float bx = (1280.0f - bw) / 2.0f;
      float by = (720.0f - bh) / 2.0f;
      DrawQuad(bx, by, bw, bh, 0.15f, 0.16f, 0.22f, 0.90f);

      if (ttex) {
        DrawTextureQuad(ttex, bx + 30.0f, by + 15.0f, (float)tw, (float)th);
      }

      SDL_GL_SwapBuffers();
      ++frames;
    }
    if (ttex) glDeleteTextures(1, &ttex);
    restore_gl_state();
    if (font) TTF_CloseFont(font);
    return;
  }

  // Read tutorial file with UTF-8 support & BOM stripping
  std::ifstream file(target_path, std::ios::binary);
  if (!file.is_open()) {
    restore_gl_state();
    if (font) TTF_CloseFont(font);
    return;
  }

  std::string content((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());
  file.close();

  // Strip UTF-8 BOM if present
  if (content.size() >= 3 && (unsigned char)content[0] == 0xEF && (unsigned char)content[1] == 0xBB && (unsigned char)content[2] == 0xBF) {
    content = content.substr(3);
  }

  // Convert a CP1251 tutorial to UTF-8 once, at load time. Valid UTF-8,
  // including ASCII-only text, is returned unchanged by this check.
  content = ConvertCp1251ToUtf8Once(content);

  // Split content into lines and word-wrap
  std::vector<std::string> lines;
  std::stringstream ss(content);
  std::string raw_line;
  while (std::getline(ss, raw_line)) {
    while (!raw_line.empty() && (raw_line.back() == '\r' || raw_line.back() == '\n')) {
      raw_line.pop_back();
    }
    // Simple word-wrap or chunking if line is too long (approx 65 chars per line at font size 20)
    if (raw_line.empty()) {
      lines.push_back("");
    } else {
      std::string current = "";
      std::string word = "";
      for (size_t i = 0; i < raw_line.size(); ++i) {
        char c = raw_line[i];
        if (c == ' ' || c == '\t') {
          if (!current.empty() && current.size() + word.size() > 60) {
            lines.push_back(current);
            current = word;
          } else {
            if (!current.empty()) current += " ";
            current += word;
          }
          word = "";
        } else {
          word += c;
        }
      }
      if (!word.empty()) {
        if (!current.empty() && current.size() + word.size() > 60) {
          lines.push_back(current);
          current = word;
        } else {
          if (!current.empty()) current += " ";
          current += word;
        }
      }
      if (!current.empty()) {
        lines.push_back(current);
      }
    }
  }

  if (lines.empty()) lines.push_back("(Пустой файл туториала / Empty tutorial)");

  // Load saved scroll position
  std::string pos_path = "sdmc:/switch/rlvm/TUTORIAL/" + game_folder_name + ".pos";
  int scroll_line = 0;
  FILE* pf = std::fopen(pos_path.c_str(), "r");
  if (pf) {
    std::fscanf(pf, "%d", &scroll_line);
    std::fclose(pf);
  }

  if (scroll_line < 0) scroll_line = 0;
  if (scroll_line >= (int)lines.size()) scroll_line = 0;

  PadState pad;
  padConfigureInput(1, HidNpadStyleSet_NpadStandard);
  padInitializeDefault(&pad);
  hidInitializeTouchScreen();

  bool running = true;
  int visible_lines = 24;
  u64 held_ticks = 0;
  std::string last_search_query;
  int found_line = -1;
  float target_scroll = (float)scroll_line;
  float smooth_scroll = target_scroll;
  Uint32 last_ticks = SDL_GetTicks();

  struct LineTex { GLuint tex = 0; int w = 0; int h = 0; };
  std::unordered_map<int, LineTex> line_cache;
  LineTex header_cache;
  LineTex footer_cache;
  LineTex progress_cache;
  int progress_cached_line = -1;
  int progress_cached_total = -1;
  auto get_text_tex = [&](LineTex& slot, const std::string& txt, SDL_Color col) -> LineTex& {
    if (slot.tex == 0 && !txt.empty()) {
      int w = 0, h = 0;
      GLuint t = RenderTextToTexture(font, txt, col, w, h);
      if (t) {
        slot.tex = t;
        slot.w = w;
        slot.h = h;
      }
    }
    return slot;
  };
  auto get_line_tex = [&](int idx) -> LineTex& {
    auto it = line_cache.find(idx);
    if (it == line_cache.end()) {
      LineTex lt;
      if (!lines[idx].empty()) {
        SDL_Color lcol = {230, 235, 245, 255};
        int w = 0, h = 0;
        GLuint t = RenderTextToTexture(font, lines[idx], lcol, w, h);
        if (t) {
          lt.tex = t;
          lt.w = w;
          lt.h = h;
        }
      }
      it = line_cache.emplace(idx, lt).first;
    }
    return it->second;
  };

  int prev_swap_interval = SDL_GL_GetSwapInterval();
  SDL_GL_SetSwapInterval(1);

  while (running && appletMainLoop()) {
    Uint32 now_ticks = SDL_GetTicks();
    float dt = (now_ticks - last_ticks) / 1000.0f;
    last_ticks = now_ticks;
    if (dt < 0.0f) dt = 0.0f;
    if (dt > 0.1f) dt = 0.1f;
    padUpdate(&pad);
    u64 kDown = padGetButtonsDown(&pad);
    u64 kHeld = padGetButtons(&pad);

    if (kDown & (HidNpadButton_B | HidNpadButton_StickR)) {
      running = false;
    }

    int max_scroll = std::max(0, (int)lines.size() - visible_lines);
    int cur_line = (int)target_scroll;

    if (kDown & HidNpadButton_Y) {
      std::string q = AskSearchKeyboard(last_search_query);
      if (!q.empty()) {
        last_search_query = q;
        found_line = -1;
        std::vector<uint32_t> needle = ToLowerCodepoints(q);
        int hit = FindTutorialMatch(lines, needle, cur_line);
        if (hit >= 0) {
          found_line = hit;
          target_scroll = (float)std::max(0, hit - 2);
        }
      }
    }
    if ((kDown & HidNpadButton_X) && !last_search_query.empty()) {
      std::vector<uint32_t> needle = ToLowerCodepoints(last_search_query);
      int hit = FindTutorialMatch(lines, needle, cur_line);
      if (hit >= 0) {
        found_line = hit;
        target_scroll = (float)std::max(0, hit - 2);
      } else {
        found_line = -1;
      }
    }

    if (kDown & HidNpadButton_Up || (kHeld & HidNpadButton_Up && ++held_ticks % 8 == 0)) {
      target_scroll -= 1.0f;
    }
    if (kDown & HidNpadButton_Down || (kHeld & HidNpadButton_Down && ++held_ticks % 8 == 0)) {
      target_scroll += 1.0f;
    }
    if (kDown & (HidNpadButton_Left | HidNpadButton_L)) {
      target_scroll -= (float)visible_lines;
    }
    if (kDown & (HidNpadButton_Right | HidNpadButton_R)) {
      target_scroll += (float)visible_lines;
    }

    {
      HidAnalogStickState lstick = padGetStickPos(&pad, 0);
      HidAnalogStickState rstick = padGetStickPos(&pad, 1);
      float stick_speed = 0.0f;
      if (lstick.y > 4000 || lstick.y < -4000) {
        stick_speed += (lstick.y / 32767.0f) * 30.0f;
      }
      if (rstick.y > 4000 || rstick.y < -4000) {
        stick_speed += (rstick.y / 32767.0f) * 30.0f * 4.0f;
      }
      if (stick_speed != 0.0f) {
        target_scroll -= stick_speed * dt;
      }
    }

    // Touch: scrollbar drag (right zone) or swipe over the text area.
    {
      static bool touch_active = false;
      static bool touch_on_bar = false;
      static float touch_last_y = 0.0f;
      HidTouchScreenState tstate = {0};
      if (hidGetTouchScreenStates(&tstate, 1) && tstate.count > 0) {
        float tx = (float)tstate.touches[0].x;
        float ty = (float)tstate.touches[0].y;
        if (!touch_active) {
          touch_active = true;
          touch_on_bar = (tx >= 1200.0f);
        }
        if (touch_on_bar) {
          float frac = (ty - 95.0f) / 530.0f;
          if (frac < 0.0f) frac = 0.0f;
          if (frac > 1.0f) frac = 1.0f;
          target_scroll = frac * (float)max_scroll;
        } else if (touch_last_y != 0.0f) {
          target_scroll -= (ty - touch_last_y) / 21.0f;
        }
        touch_last_y = ty;
      } else {
        touch_active = false;
        touch_on_bar = false;
        touch_last_y = 0.0f;
      }
    }

    if (target_scroll < 0.0f) target_scroll = 0.0f;
    if (target_scroll > (float)max_scroll) target_scroll = (float)max_scroll;
    {
      float sk = 1.0f - expf(-22.0f * dt);
      smooth_scroll += (target_scroll - smooth_scroll) * sk;
      if (target_scroll < 0.0f) target_scroll = 0.0f;
      if (target_scroll > (float)max_scroll) target_scroll = (float)max_scroll;
      if (smooth_scroll < 0.0f) smooth_scroll = 0.0f;
      if (smooth_scroll > (float)max_scroll) smooth_scroll = (float)max_scroll;
    }
    scroll_line = (int)smooth_scroll;

    glViewport(0, 0, 1280, 720);
    glClearColor(0.08f, 0.09f, 0.12f, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT);

    // Header background & title
    DrawQuad(40, 30, 1200, 55, 0.15f, 0.17f, 0.24f, 1.0f);
    {
      std::string header_title = "Туториал: " + game_folder_name;
      SDL_Color hcol = {255, 255, 255, 255};
      LineTex& ht = get_text_tex(header_cache, header_title, hcol);
      if (ht.tex) {
        DrawTextureQuad(ht.tex, 60.0f, 45.0f, (float)ht.w, (float)ht.h);
      }
    }

    // Progress indicator (re-rendered only when the counters change)
    {
      int cur_line = (int)smooth_scroll;
      if (cur_line != progress_cached_line || (int)lines.size() != progress_cached_total) {
        if (progress_cache.tex) {
          glDeleteTextures(1, &progress_cache.tex);
          progress_cache.tex = 0;
        }
        char prog_buf[64];
        std::snprintf(prog_buf, sizeof(prog_buf), "Строка %d / %d (%d%%)", cur_line + 1, (int)lines.size(), (int)((cur_line * 100) / std::max(1, (int)lines.size())));
        SDL_Color pcol = {160, 170, 190, 255};
        progress_cached_line = cur_line;
        progress_cached_total = (int)lines.size();
        get_text_tex(progress_cache, prog_buf, pcol);
      }
      if (progress_cache.tex) {
        DrawTextureQuad(progress_cache.tex, 1200.0f - (float)progress_cache.w, 45.0f, (float)progress_cache.w, (float)progress_cache.h);
      }
    }

    // Content area background
    DrawQuad(40, 95, 1200, 530, 0.12f, 0.13f, 0.18f, 1.0f);

    // Render visible lines with pixel scroll, clipped to the reading area
    {
      int first = (int)smooth_scroll;
      float frac = smooth_scroll - (float)first;
      glEnable(GL_SCISSOR_TEST);
      glScissor(40, 720 - (95 + 530), 1200, 530);
      for (int i = -1; i < visible_lines + 1; ++i) {
        int line_idx = first + i;
        if (line_idx < 0 || line_idx >= (int)lines.size()) continue;
        float ly = 110.0f + ((float)i - frac) * 21.0f;
        if (line_idx == found_line) {
          DrawQuad(55.0f, ly - 2.0f, 1170.0f, 19.0f, 0.28f, 0.38f, 0.62f, 0.45f);
        }
        if (!lines[line_idx].empty()) {
          LineTex& lt = get_line_tex(line_idx);
          if (lt.tex) {
            DrawTextureQuad(lt.tex, 60.0f, ly, (float)lt.w, (float)lt.h);
          }
        }
      }
      glDisable(GL_SCISSOR_TEST);
    }

    // Pre-warm: cache up to 2 not-yet-cached lines from the buffer
    // around the screen so scrolling never stalls on texture creation.
    {
      int first = (int)smooth_scroll;
      int last = first + visible_lines;
      int made = 0;
      for (int idx = first - 25; idx <= last + 25 && made < 2; ++idx) {
        if (idx < 0 || idx >= (int)lines.size()) continue;
        if (lines[idx].empty()) continue;
        if (line_cache.find(idx) == line_cache.end()) {
          get_line_tex(idx);
          ++made;
        }
      }
      const int keep_lo = first - 60;
      const int keep_hi = last + 60;
      for (auto it = line_cache.begin(); it != line_cache.end();) {
        if (it->first < keep_lo || it->first > keep_hi) {
          if (it->second.tex) glDeleteTextures(1, &it->second.tex);
          it = line_cache.erase(it);
        } else {
          ++it;
        }
      }
    }

    // Scrollbar: track + sliding thumb on the right edge of the reading area
    if ((int)lines.size() > visible_lines) {
      float bar_x = 1246.0f;
      float bar_y = 95.0f;
      float bar_h = 530.0f;
      DrawQuad(bar_x, bar_y, 10.0f, bar_h, 0.20f, 0.22f, 0.30f, 0.55f);
      float total = (float)lines.size();
      float thumb_h = bar_h * ((float)visible_lines / total);
      if (thumb_h < 36.0f) thumb_h = 36.0f;
      if (thumb_h > bar_h) thumb_h = bar_h;
      float thumb_span = bar_h - thumb_h;
      float thumb_frac = (max_scroll > 0) ? (smooth_scroll / (float)max_scroll) : 0.0f;
      float thumb_y = bar_y + thumb_frac * thumb_span;
      DrawQuad(bar_x, thumb_y, 10.0f, thumb_h, 0.55f, 0.65f, 1.0f, 0.95f);
    }

    // Footer background & controls helper
    DrawQuad(40, 635, 1200, 50, 0.15f, 0.17f, 0.24f, 1.0f);
    {
      std::string footer_txt = "[Вверх/Вниз] Листать    [Влево/Вправо/L/R] Страница    [Y] Поиск  [X] Далее    [B / R3] Закрыть";
      SDL_Color fcol = {160, 170, 190, 255};
      LineTex& ft = get_text_tex(footer_cache, footer_txt, fcol);
      if (ft.tex) {
        DrawTextureQuad(ft.tex, 60.0f, 650.0f, (float)ft.w, (float)ft.h);
      }
    }

    SDL_GL_SwapBuffers();
    SDL_Delay(1);
  }

  // Wait until B / L3 is released after leaving the tutorial,
  // so the release doesn't immediately trigger something in the game.
  {
    Uint32 wait_start = SDL_GetTicks();
    while (true) {
      if (!appletMainLoop()) break;
      padUpdate(&pad);
      if (!(padGetButtons(&pad) & (HidNpadButton_B | HidNpadButton_StickR))) break;
      if (SDL_GetTicks() - wait_start >= 3000u) break;
      SDL_Delay(1);
    }
  }

  // Free cached text textures before restoring GL state
  for (auto& kv : line_cache) {
    if (kv.second.tex) glDeleteTextures(1, &kv.second.tex);
  }
  line_cache.clear();
  if (header_cache.tex) glDeleteTextures(1, &header_cache.tex);
  if (footer_cache.tex) glDeleteTextures(1, &footer_cache.tex);
  if (progress_cache.tex) glDeleteTextures(1, &progress_cache.tex);

  SDL_GL_SetSwapInterval(prev_swap_interval);

  // Restore OpenGL state expected by the game
  restore_gl_state();

  // Save scroll position
  pf = std::fopen(pos_path.c_str(), "w");
  if (pf) {
    std::fprintf(pf, "%d\n", (int)target_scroll);
    std::fclose(pf);
  }

  if (font) TTF_CloseFont(font);
}
