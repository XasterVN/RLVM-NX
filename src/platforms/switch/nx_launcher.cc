#include "nx_launcher.h"
#include <switch.h>
#include <SDL.h>
#include <SDL_ttf.h>
#include <SDL_image.h>
#include <dirent.h>
#include <sys/stat.h>
#include <ctime>
#include <cstdio>
#include <cstring>
#include <cmath>
#include <vector>
#include <algorithm>
#include <cstdint>
#include <map>
#include <unordered_map>
#include "utilities/file.h"
namespace fs = boost::filesystem;
namespace {
struct GameEntry {
  std::string dir_name, title, path, save_id;
  int secs = 0;
  SDL_Texture* cover = nullptr;
  bool is_icon = false;
  std::vector<std::string> fonts;
  std::string selected_font;
};
struct Config { int lang = 0, theme = 0, accent = 0, view = 0, aspect = 0, fps30 = 0; int font_bold = 0, font_scale = 100, font_width = 100, font_spacing = 0; };
static int ClampCfgInt(int v, int lo, int hi) { return v < lo ? lo : (v > hi ? hi : v); }
static bool IsBlockedFolder(const std::string& name) {
  std::string n = name;
  for (auto& c : n) c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
  return n == "COVERS" or n == "FONTS" or n == "GUIDES" or
         n == "SAVES" or n == "PLAYTIME" or n == "TITLES" or n == "TUTORIAL" or
         n == "GAMES" or n == "KINETICDATA" or n == "REALLIVEDATA";
}
static int ClampFontPct(int v, int lo) {
  v = ClampCfgInt(v, lo, lo + 30);
  int snapped = lo + ((v - lo + 2) / 5) * 5;
  if (snapped > lo + 30) snapped = lo + 30;
  return snapped;
}
void LoadCfg(Config& c) { FILE* f = std::fopen("sdmc:/switch/rlvm/launcher.cfg", "r"); if (f) { std::fscanf(f, "%d %d %d %d %d %d %d %d %d %d", &c.lang, &c.theme, &c.accent, &c.view, &c.aspect, &c.fps30, &c.font_bold, &c.font_scale, &c.font_width, &c.font_spacing); std::fclose(f); } c.lang = ClampCfgInt(c.lang, 0, 1); c.theme = ClampCfgInt(c.theme, 0, 2); c.accent = ClampCfgInt(c.accent, 0, 4); c.view = ClampCfgInt(c.view, 0, 2); c.aspect = ClampCfgInt(c.aspect, 0, 1); c.fps30 = ClampCfgInt(c.fps30, 0, 1); c.font_bold = ClampCfgInt(c.font_bold, 0, 1); c.font_scale = ClampFontPct(c.font_scale, 85); c.font_width = ClampFontPct(c.font_width, 80); c.font_spacing = ClampCfgInt(c.font_spacing, -3, 2); }
void SaveCfg(const Config& c) { FILE* f = std::fopen("sdmc:/switch/rlvm/launcher.cfg", "w"); if (f) { std::fprintf(f, "%d %d %d %d %d %d %d %d %d %d\n", c.lang, c.theme, c.accent, c.view, c.aspect, c.fps30, c.font_bold, c.font_scale, c.font_width, c.font_spacing); std::fclose(f); } }
int LoadSecs(const std::string& id) { int s = 0; FILE* f = std::fopen(("sdmc:/switch/rlvm/playtime/" + id + ".txt").c_str(), "r"); if (f) { std::fscanf(f, "%d", &s); std::fclose(f); } return s; }

struct PlaytimeDay { std::string date; int secs = 0; };
std::vector<PlaytimeDay> LoadPlaytimeLog(const std::string& id) {
  std::vector<PlaytimeDay> days;
  FILE* f = std::fopen(("sdmc:/switch/rlvm/playtime/" + id + ".log").c_str(), "r");
  if (!f) return days;
  char date_buf[16] = {0};
  int secs = 0;
  while (std::fscanf(f, "%15s %d", date_buf, &secs) == 2) {
    days.push_back({date_buf, secs});
    date_buf[0] = 0;
    secs = 0;
  }
  std::fclose(f);
  return days;
}

struct PlaytimeStats {
  int today = 0;
  int week = 0;
  bool has_data = false;
  std::string peak_date;
  int peak_secs = 0;
};

PlaytimeStats CalcPlaytimeStats(const std::string& id) {
  PlaytimeStats st;
  std::map<std::string, int> per_day;
  for (const auto& d : LoadPlaytimeLog(id)) per_day[d.date] += d.secs;
  if (per_day.empty()) return st;

  time_t now = time(nullptr);
  struct tm lt_now = {};
  struct tm* lt = localtime(&now);
  if (lt) lt_now = *lt;
  char today_buf[16] = {0};
  std::strftime(today_buf, sizeof(today_buf), "%Y-%m-%d", &lt_now);
  std::string today = today_buf;
  lt_now.tm_hour = 0;
  lt_now.tm_min = 0;
  lt_now.tm_sec = 0;
  time_t today_start = mktime(&lt_now);
  time_t week_start = today_start - 6 * 86400;

  for (const auto& entry : per_day) {
    struct tm dt = {};
    int y = 0, mo = 0, d = 0;
    if (std::sscanf(entry.first.c_str(), "%d-%d-%d", &y, &mo, &d) != 3) continue;
    dt.tm_year = y - 1900;
    dt.tm_mon = mo - 1;
    dt.tm_mday = d;
    time_t day_t = mktime(&dt);
    if (entry.first == today) st.today += entry.second;
    if (day_t >= week_start && day_t <= today_start) st.week += entry.second;
    if (entry.second > st.peak_secs) {
      st.peak_secs = entry.second;
      st.peak_date = entry.first;
      st.has_data = true;
    }
  }
  return st;
}
std::string FormatPlaytime(int secs, bool ru) {
  int h = secs / 3600;
  int m = (secs % 3600) / 60;
  char buf[64] = {0};
  if (h == 0) {
    std::snprintf(buf, sizeof(buf), ru ? "%d мин" : "%d min", m);
  } else if (h < 100) {
    std::snprintf(buf, sizeof(buf), ru ? "%d ч %d мин" : "%d h %d min", h, m);
  } else {
    std::snprintf(buf, sizeof(buf), ru ? "%d ч" : "%d h", h);
  }
  return buf;
}
std::string LoadTitle(const std::string& id) { char buf[256] = {0}; FILE* f = std::fopen(("sdmc:/switch/rlvm/titles/" + id + ".txt").c_str(), "r"); if (f) { std::fgets(buf, sizeof(buf), f); std::fclose(f); } std::string t = buf; while (!t.empty() and (t.back() == '\n' or t.back() == '\r')) t.pop_back(); return t.empty() ? id : t; }
void SaveTitle(const std::string& id, const std::string& t) { FILE* f = std::fopen(("sdmc:/switch/rlvm/titles/" + id + ".txt").c_str(), "w"); if (f) { std::fputs(t.c_str(), f); std::fclose(f); } }
std::string AskKeyboard(const std::string& init_txt, bool ru) { SwkbdConfig kbd; if (R_FAILED(swkbdCreate(&kbd, 0))) return init_txt; swkbdConfigMakePresetDefault(&kbd); swkbdConfigSetInitialText(&kbd, init_txt.c_str()); swkbdConfigSetHeaderText(&kbd, ru ? "Введите название игры" : "Enter game title"); swkbdConfigSetStringLenMax(&kbd, 64); char out[256] = {0}; Result rc = swkbdShow(&kbd, out, sizeof(out)); swkbdClose(&kbd); return (R_SUCCEEDED(rc) and out[0]) ? std::string(out) : init_txt; }

std::vector<std::string> GetGameFonts(const std::string& game_dir) {
  std::vector<std::string> fonts;
  fs::path font_dir = fs::path(game_dir) / "fonts";
  if (!fs::exists(font_dir)) {
    try { fs::create_directories(font_dir); } catch (...) {}
  }
  if (fs::exists(font_dir) && fs::is_directory(font_dir)) {
    DIR* d = opendir(font_dir.string().c_str());
    if (d) {
      struct dirent* ent;
      while ((ent = readdir(d)) != nullptr) {
        std::string fname = ent->d_name;
        if (fname == "." || fname == "..") continue;
        std::string ext = "";
        size_t dot = fname.find_last_of('.');
        if (dot != std::string::npos) {
          ext = fname.substr(dot);
          for (auto& c : ext) c = std::tolower(c);
        }
        if (ext == ".ttf" || ext == ".otf" || ext == ".ttc") {
          fonts.push_back(fname);
        }
      }
      closedir(d);
    }
  }
  std::sort(fonts.begin(), fonts.end());
  return fonts;
}

std::string LoadGameFont(const std::string& save_id) {
  char buf[256] = {0};
  FILE* f = std::fopen(("sdmc:/switch/rlvm/fonts/" + save_id + ".txt").c_str(), "r");
  if (f) {
    std::fgets(buf, sizeof(buf), f);
    std::fclose(f);
  }
  std::string s = buf;
  while (!s.empty() && (s.back() == '\n' || s.back() == '\r')) s.pop_back();
  return s;
}

void SaveGameFont(const std::string& save_id, const std::string& font_name) {
  mkdir("sdmc:/switch/rlvm/fonts", 0777);
  FILE* f = std::fopen(("sdmc:/switch/rlvm/fonts/" + save_id + ".txt").c_str(), "w");
  if (f) {
    std::fputs(font_name.c_str(), f);
    std::fclose(f);
  }
}

// Fallback ICO loader for files IMG_Load cannot decode (e.g. CLANNAD_FV.ICO,
// 766 bytes: likely a single PNG-compressed or DIB entry our SDL_image
// build rejects). Parses ICONDIR/entries with strict bounds checks, tries
// entries largest-first, and decodes each entry in memory: PNG entries via
// IMG_LoadPNG_RW, DIB entries by prepending a synthetic 14-byte
// BITMAPFILEHEADER and halving the doubled DIB height (XOR+AND masks) for
// SDL_LoadBMP_RW. Returns nullptr on any malformed input.
SDL_Surface* LoadIcoFallback(const std::string& path) {
  FILE* f = std::fopen(path.c_str(), "rb");
  if (!f) return nullptr;
  std::fseek(f, 0, SEEK_END);
  long fsize = std::ftell(f);
  std::fseek(f, 0, SEEK_SET);
  if (fsize < 6) { std::fclose(f); return nullptr; }
  std::vector<unsigned char> data((size_t)fsize);
  if (std::fread(data.data(), 1, data.size(), f) != data.size()) {
    std::fclose(f);
    return nullptr;
  }
  std::fclose(f);

  auto rd16 = [&](size_t off) -> uint16_t {
    return (uint16_t)(data[off] | ((uint16_t)data[off + 1] << 8));
  };
  auto rd32 = [&](size_t off) -> uint32_t {
    return (uint32_t)data[off] | ((uint32_t)data[off + 1] << 8) |
           ((uint32_t)data[off + 2] << 16) | ((uint32_t)data[off + 3] << 24);
  };

  if (rd16(0) != 0 || rd16(2) != 1) return nullptr;  // reserved=0, type=1 (icon)
  int count = rd16(4);
  if (count <= 0 || count > 64) return nullptr;
  if (data.size() < 6 + (size_t)count * 16) return nullptr;

  struct IcoEntry { uint32_t offset; uint32_t size; int area; };
  std::vector<IcoEntry> entries;
  for (int i = 0; i < count; ++i) {
    size_t e = 6 + (size_t)i * 16;
    int w = data[e] ? data[e] : 256;
    int h = data[e + 1] ? data[e + 1] : 256;
    uint32_t sz = rd32(e + 8);
    uint32_t off = rd32(e + 12);
    if (sz == 0 || off > data.size() || sz > data.size() - off) continue;
    entries.push_back({off, sz, w * h});
  }
  std::sort(entries.begin(), entries.end(),
            [](const IcoEntry& a, const IcoEntry& b) { return a.area > b.area; });

  for (const auto& en : entries) {
    const unsigned char* img = data.data() + en.offset;
    size_t img_len = en.size;
    if (img_len >= 8 && img[0] == 0x89 && img[1] == 'P' && img[2] == 'N' &&
        img[3] == 'G' && img[4] == 0x0D && img[5] == 0x0A && img[6] == 0x1A &&
        img[7] == 0x0A) {
      SDL_RWops* rw = SDL_RWFromConstMem(img, (int)img_len);
      if (rw) {
        SDL_Surface* s = IMG_LoadPNG_RW(rw);
        SDL_RWclose(rw);
        if (s) return s;
      }
      continue;
    }
    // DIB entry: BITMAPINFOHEADER (usually 40 bytes) with doubled height.
    if (img_len < 16 || rd32(en.offset) < 16) continue;
    uint32_t bi_size = rd32(en.offset);
    if (img_len < bi_size) continue;
    int32_t dib_h = (int32_t)rd32(en.offset + 8);
    if (dib_h == 0) continue;
    // Build a BMP in memory: 14-byte BITMAPFILEHEADER + DIB with height/2.
    std::vector<unsigned char> bmp(14 + img_len);
    bmp[0] = 'B'; bmp[1] = 'M';
    uint32_t total = (uint32_t)bmp.size();
    uint32_t hdr = 14 + bi_size;
    std::memcpy(&bmp[2], &total, 4);
    std::memcpy(&bmp[10], &hdr, 4);
    std::memcpy(bmp.data() + 14, img, img_len);
    int32_t half_h = dib_h / 2;
    if (half_h == 0) half_h = dib_h;
    std::memcpy(bmp.data() + 14 + 8, &half_h, 4);
    SDL_RWops* rw = SDL_RWFromConstMem(bmp.data(), (int)bmp.size());
    if (!rw) continue;
    SDL_Surface* s = SDL_LoadBMP_RW(rw, 0);
    SDL_RWclose(rw);
    if (s) return s;
  }
  return nullptr;
}
SDL_Texture* TryLoadCover(SDL_Renderer* ren, const std::string& id, const std::string& dir, bool& out_is_icon) {
  out_is_icon = false;
  for (const auto& p : {"sdmc:/switch/rlvm/covers/" + id + ".jpg", "sdmc:/switch/rlvm/covers/" + id + ".png", dir + "/cover.jpg", dir + "/cover.png", "sdmc:/switch/rlvm/" + id + "/cover.jpg", "sdmc:/switch/rlvm/" + id + "/cover.png"})
    if (fs::exists(p)) { SDL_Texture* t = IMG_LoadTexture(ren, p.c_str()); if (t) return t; }
  
  DIR* d = opendir(dir.c_str());
  if (d) {
    struct dirent* ent;
    std::string best_ico = "";
    uintmax_t max_size = 0;
    while ((ent = readdir(d)) != nullptr) {
      std::string fname = ent->d_name;
      if (fname == "." || fname == "..") continue;
      std::string ext = "";
      size_t dot = fname.find_last_of('.');
      if (dot != std::string::npos) {
        ext = fname.substr(dot);
        for (auto& c : ext) c = std::tolower(c);
      }
      if (ext == ".ico") {
        fs::path p = fs::path(dir) / fname;
        if (fs::is_regular_file(p)) {
          uintmax_t sz = 0;
          try { sz = fs::file_size(p); } catch (...) {}
          if (best_ico.empty() || sz > max_size) {
            best_ico = p.string();
            max_size = sz;
          }
        }
      }
    }
    closedir(d);
    if (!best_ico.empty()) {
      SDL_Surface* surf = IMG_Load(best_ico.c_str());
      if (!surf) surf = LoadIcoFallback(best_ico);
      if (surf) {
        SDL_Texture* t = SDL_CreateTextureFromSurface(ren, surf);
        SDL_FreeSurface(surf);
        if (t) {
          out_is_icon = true;
          return t;
        }
      }
    }
  }
  // Gameexe.ini may sit in a subfolder (KINETICDATA/REALLIVEDATA) while the
  // .ico lives in the parent game folder: search it too.
  {
    fs::path parent = fs::path(dir).parent_path();
    if (!parent.empty() && parent != fs::path(dir)) {
      DIR* pd = opendir(parent.string().c_str());
      if (pd) {
        struct dirent* ent;
        std::string best_parent_ico = "";
        uintmax_t max_parent_size = 0;
        while ((ent = readdir(pd)) != nullptr) {
          std::string fname = ent->d_name;
          if (fname == "." || fname == "..") continue;
          std::string ext = "";
          size_t dot = fname.find_last_of('.');
          if (dot != std::string::npos) {
            ext = fname.substr(dot);
            for (auto& c : ext) c = std::tolower(c);
          }
          if (ext == ".ico") {
            fs::path p = parent / fname;
            if (fs::is_regular_file(p)) {
              uintmax_t sz = 0;
              try { sz = fs::file_size(p); } catch (...) {}
              if (best_parent_ico.empty() || sz > max_parent_size) {
                best_parent_ico = p.string();
                max_parent_size = sz;
              }
            }
          }
        }
        closedir(pd);
        if (!best_parent_ico.empty()) {
          SDL_Surface* surf = IMG_Load(best_parent_ico.c_str());
          if (!surf) surf = LoadIcoFallback(best_parent_ico);
          if (surf) {
            SDL_Texture* t = SDL_CreateTextureFromSurface(ren, surf);
            SDL_FreeSurface(surf);
            if (t) {
              out_is_icon = true;
              return t;
            }
          }
        }
      }
    }
  }
  return nullptr;
 } void DrawPill(SDL_Renderer* ren, int x, int y, int w, int h, int r, SDL_Color c) {
  if (r * 2 > h) r = h / 2;
  if (r * 2 > w) r = w / 2;
  SDL_SetRenderDrawBlendMode(ren, SDL_BLENDMODE_BLEND);
  SDL_SetRenderDrawColor(ren, c.r, c.g, c.b, c.a);
  SDL_Rect mid = {x + r, y, w - 2 * r, h};
  SDL_RenderFillRect(ren, &mid);
  for (int dy = 0; dy < h; ++dy) {
    float cy = (dy < r) ? (r - dy - 0.5f) : (dy >= h - r ? (dy - (h - r) + 0.5f) : 0.0f);
    if (cy > 0.0f) {
      float dx = std::sqrt(std::max(0.0f, (float)(r * r) - cy * cy));
      int ix = (int)dx; float frac = dx - ix;
      SDL_RenderDrawLine(ren, x + r - ix, y + dy, x + r, y + dy);
      SDL_RenderDrawLine(ren, x + w - r - 1, y + dy, x + w - r - 1 + ix, y + dy);
      SDL_SetRenderDrawColor(ren, c.r, c.g, c.b, (Uint8)(c.a * frac));
      SDL_RenderDrawPoint(ren, x + r - ix - 1, y + dy);
      SDL_RenderDrawPoint(ren, x + w - r + ix, y + dy);
      SDL_SetRenderDrawColor(ren, c.r, c.g, c.b, c.a);
    } else {
      SDL_RenderDrawLine(ren, x, y + dy, x + r, y + dy);
      SDL_RenderDrawLine(ren, x + w - r - 1, y + dy, x + w - 1, y + dy);
    }
  }
}

void DrawGear(SDL_Renderer* ren, int cx, int cy, SDL_Color fg, SDL_Color bg_c) {
  SDL_Vertex verts[8 * 4 * 3 + 24 * 3];
  int indices[8 * 6 + 24 * 3];
  int v = 0, ii = 0;
  auto pt = [&](float x, float y, const SDL_Color& c) {
    verts[v] = SDL_Vertex{{cx + x, cy + y}, c, {0.0f, 0.0f}};
    return v++;
  };
  const float kPi = 3.14159265f;
  for (int i = 0; i < 8; ++i) {
    float a = i * kPi / 4.0f;
    float dx = std::cos(a), dy = std::sin(a);
    float px = -dy, py = dx;
    int base = v;
    pt(dx * 5.0f + px * 2.6f, dy * 5.0f + py * 2.6f, fg);
    pt(dx * 5.0f - px * 2.6f, dy * 5.0f - py * 2.6f, fg);
    pt(dx * 12.0f - px * 2.0f, dy * 12.0f - py * 2.0f, fg);
    pt(dx * 12.0f + px * 2.0f, dy * 12.0f + py * 2.0f, fg);
    indices[ii++] = base + 0; indices[ii++] = base + 1; indices[ii++] = base + 2;
    indices[ii++] = base + 0; indices[ii++] = base + 2; indices[ii++] = base + 3;
  }
  const int kSeg = 24;
  for (int i = 0; i < kSeg; ++i) {
    float a0 = i * 2.0f * kPi / kSeg;
    float a1 = (i + 1) * 2.0f * kPi / kSeg;
    int base = v;
    pt(0.0f, 0.0f, fg);
    pt(std::cos(a0) * 7.0f, std::sin(a0) * 7.0f, fg);
    pt(std::cos(a1) * 7.0f, std::sin(a1) * 7.0f, fg);
    indices[ii++] = base + 0; indices[ii++] = base + 1; indices[ii++] = base + 2;
  }
  SDL_RenderGeometry(ren, nullptr, verts, v, indices, ii);
  v = 0; ii = 0;
  for (int i = 0; i < kSeg; ++i) {
    float a0 = i * 2.0f * kPi / kSeg;
    float a1 = (i + 1) * 2.0f * kPi / kSeg;
    int base = v;
    pt(0.0f, 0.0f, bg_c);
    pt(std::cos(a0) * 3.2f, std::sin(a0) * 3.2f, bg_c);
    pt(std::cos(a1) * 3.2f, std::sin(a1) * 3.2f, bg_c);
    indices[ii++] = base + 0; indices[ii++] = base + 1; indices[ii++] = base + 2;
  }
  SDL_RenderGeometry(ren, nullptr, verts, v, indices, ii);
}

struct CachedTxt {
  SDL_Texture* tex = nullptr;
  int w = 0;
  int h = 0;
};
std::unordered_map<std::string, CachedTxt> g_txt_cache;

void ClearTxtCache() {
  for (auto& kv : g_txt_cache) {
    if (kv.second.tex) SDL_DestroyTexture(kv.second.tex);
  }
  g_txt_cache.clear();
}

void DrawTxt(SDL_Renderer* ren, TTF_Font* font, const char* txt, int x, int y, SDL_Color col, int align = 0) {
  if (!font or !txt or !txt[0]) return;
  // Key: font address + RGB (alpha excluded, applied via AlphaMod) + text.
  std::string key;
  key.reserve(16 + strlen(txt));
  key.append(reinterpret_cast<const char*>(&font), sizeof(font));
  key.push_back(static_cast<char>(col.r));
  key.push_back(static_cast<char>(col.g));
  key.push_back(static_cast<char>(col.b));
  key += txt;
  auto it = g_txt_cache.find(key);
  if (it == g_txt_cache.end()) {
    if (g_txt_cache.size() > 512) ClearTxtCache();
    SDL_Surface* s = TTF_RenderUTF8_Blended(font, txt, SDL_Color{col.r, col.g, col.b, 255});
    if (!s) return;
    SDL_Texture* t = SDL_CreateTextureFromSurface(ren, s);
    if (!t) { SDL_FreeSurface(s); return; }
    CachedTxt ct;
    ct.tex = t;
    ct.w = s->w;
    ct.h = s->h;
    SDL_FreeSurface(s);
    it = g_txt_cache.emplace(std::move(key), ct).first;
  }
  const CachedTxt& ct = it->second;
  int dx = (align == 1) ? (x - ct.w / 2) : (align == 2 ? (x - ct.w) : x);
  SDL_Rect dst = {dx, y, ct.w, ct.h};
  SDL_SetTextureAlphaMod(ct.tex, col.a);
  SDL_RenderCopy(ren, ct.tex, nullptr, &dst);
  SDL_SetTextureAlphaMod(ct.tex, 255);
}

bool HasGameFiles(const fs::path& dir, fs::path& out_root) {
  if (!fs::exists(dir) or !fs::is_directory(dir)) return false;
  if (!CorrectPathCase(dir / "Gameexe.ini").empty()) { out_root = dir; return true; }
  if (!CorrectPathCase(dir / "KINETICDATA" / "Gameexe.ini").empty()) { out_root = dir / "KINETICDATA"; return true; }
  if (!CorrectPathCase(dir / "REALLIVEDATA" / "Gameexe.ini").empty()) { out_root = dir / "REALLIVEDATA"; return true; }
  return false;
}

std::vector<GameEntry> ScanGames(SDL_Renderer* ren) {
  std::vector<GameEntry> list;
  const fs::path root = "sdmc:/switch/rlvm";
  std::vector<fs::path> seen_paths;

  auto try_add_game = [&](const fs::path& cand) {
    if (std::find(seen_paths.begin(), seen_paths.end(), cand) != seen_paths.end()) return;
    seen_paths.push_back(cand);
    fs::path resolved;
    if (!HasGameFiles(cand, resolved)) return;
    std::string name = cand.filename().string();
    if (name.empty() or IsBlockedFolder(name)) return;
    try {
      std::vector<std::string> fonts = GetGameFonts(resolved.string());
      std::string saved_font = LoadGameFont(name);
      if (saved_font.empty() && fonts.size() == 1) {
        saved_font = fonts[0];
        SaveGameFont(name, saved_font);
      } else if (!saved_font.empty()) {
        bool found = false;
        for (const auto& f : fonts) {
          if (f == saved_font) { found = true; break; }
        }
        if (!found) saved_font = "";
      }
      bool is_icon = false;
      SDL_Texture* cover_tex = TryLoadCover(ren, name, resolved.string(), is_icon);
      list.push_back({name, LoadTitle(name), resolved.string(), name, LoadSecs(name), cover_tex, is_icon, fonts, saved_font});
    } catch (...) {}
  };

  auto scan_dir = [&](const fs::path& dir, bool is_games_container) {
    DIR* d = opendir(dir.string().c_str());
    if (!d) return;
    struct dirent* ent;
    while ((ent = readdir(d)) != nullptr) {
      std::string name = ent->d_name;
      if (name == "." or name == ".." or IsBlockedFolder(name)) {
        if (!is_games_container or IsBlockedFolder(name)) continue;
      }
      fs::path cand = dir / name;
      bool is_blocked = IsBlockedFolder(name);
      if (is_blocked) continue;
      try_add_game(cand);
    }
    closedir(d);
  };

  // Level 0: games directly under the NRO directory
  scan_dir(root, false);

  // Levels 1-2: games under GAMES/, including one nested category level.
  // The GAMES folder itself is never treated as a game.
  try {
    fs::path games_dir = root / "GAMES";
    if (fs::exists(games_dir) && fs::is_directory(games_dir)) {
      for (const auto& entry : fs::directory_iterator(games_dir)) {
        if (!fs::is_directory(entry.path())) continue;
        if (IsBlockedFolder(entry.path().filename().string())) continue;
        try_add_game(entry.path());
        // nested games inside a category folder under GAMES/
        scan_dir(entry.path(), true);
      }
    }
  } catch (...) {}

  std::sort(list.begin(), list.end(), [](const GameEntry& a, const GameEntry& b) { return a.title < b.title; });
  // Stable de-duplication by resolved path in case a game folder is seen twice via different roots.
  std::vector<GameEntry> deduped;
  for (const auto& g : list) {
    bool dup = false;
    for (const auto& h : deduped) if (h.path == g.path) { dup = true; break; }
    if (!dup) deduped.push_back(g);
  }
  return deduped;
}
TTF_Font* OpenPreviewFont(const std::string& path, int base_size, int bold, int scale_pct) {
  int scaled = (int)std::lround(base_size * scale_pct / 100.0f);
  if (scaled < 8) scaled = 8;
  TTF_Font* f = TTF_OpenFont(path.c_str(), scaled);
  if (f) TTF_SetFontStyle(f, bold ? TTF_STYLE_BOLD : TTF_STYLE_NORMAL);
  return f;
}
SDL_Texture* RenderPreviewTexture(SDL_Renderer* ren, TTF_Font* font, const char* txt,
                                  SDL_Color col, int width_pct, int spacing = 0) {
  if (!font || !txt || !txt[0]) return nullptr;
  const int pad = 4;
  const int font_h = TTF_FontHeight(font);
  const int surf_h = font_h + 8;
  struct PreviewGlyph { SDL_Surface* surf; int glyph_w; int advance; uint32_t cp; };
  std::vector<PreviewGlyph> glyphs;
  int total_w = 0;
  for (size_t i = 0; txt[i];) {
    unsigned char c = static_cast<unsigned char>(txt[i]);
    int len = 1;
    uint32_t cp = c;
    if ((c & 0xE0) == 0xC0) { len = 2; cp = c & 0x1F; }
    else if ((c & 0xF0) == 0xE0) { len = 3; cp = c & 0x0F; }
    else if ((c & 0xF8) == 0xF0) { len = 4; cp = c & 0x07; }
    for (int k = 1; k < len && txt[i + k]; ++k) cp = (cp << 6) | (static_cast<unsigned char>(txt[i + k]) & 0x3F);
    std::string ch(txt + i, len);
    int minx = 0, maxx = 0, miny = 0, maxy = 0, advance = 0;
    TTF_GlyphMetrics(font, cp, &minx, &maxx, &miny, &maxy, &advance);
    if (advance <= 0) advance = std::max(1, font_h / 3);
    SDL_Surface* gs = TTF_RenderUTF8_Blended(font, ch.c_str(), SDL_Color{col.r, col.g, col.b, 255});
    int glyph_w = advance;
    if (gs) {
      if (width_pct != 100) {
        int new_w = std::max(1, (int)std::lround(gs->w * width_pct / 100.0f));
        if (new_w != gs->w) {
          SDL_Surface* scaled = SDL_CreateRGBSurface(
              0, new_w, gs->h, gs->format->BitsPerPixel, gs->format->Rmask,
              gs->format->Gmask, gs->format->Bmask, gs->format->Amask);
          if (scaled) {
            SDL_Rect sr = {0, 0, gs->w, gs->h};
            SDL_Rect dr = {0, 0, scaled->w, scaled->h};
            if (SDL_BlitScaled(gs, &sr, scaled, &dr) == 0) {
              SDL_FreeSurface(gs);
              gs = scaled;
            } else {
              SDL_FreeSurface(scaled);
            }
          }
        }
        glyph_w = std::max(1, (int)std::lround(advance * width_pct / 100.0f));
      } else {
        glyph_w = advance;
      }
      SDL_SetSurfaceBlendMode(gs, SDL_BLENDMODE_BLEND);
      glyphs.push_back({gs, glyph_w, advance, cp});
    } else {
      glyphs.push_back({nullptr, glyph_w, advance, cp});
    }
    if (cp == 0x20) total_w += glyph_w;
    else total_w += std::max(1, glyph_w + spacing);
    i += len;
  }
  if (glyphs.empty() || total_w <= 0) {
    for (auto& g : glyphs) if (g.surf) SDL_FreeSurface(g.surf);
    return nullptr;
  }
  SDL_Surface* s = SDL_CreateRGBSurface(0, total_w, surf_h, 32,
                                        0x00FF0000u, 0x0000FF00u, 0x000000FFu, 0xFF000000u);
  if (!s) {
    for (auto& g : glyphs) if (g.surf) SDL_FreeSurface(g.surf);
    return nullptr;
  }
  SDL_FillRect(s, nullptr, 0);
  int cursor_x = 0;
  for (auto& g : glyphs) {
    if (g.surf) {
      SDL_Rect dst = {cursor_x, pad, g.surf->w, g.surf->h};
      SDL_BlitSurface(g.surf, nullptr, s, &dst);
    }
    if (g.cp == 0x20) cursor_x += g.glyph_w;
    else cursor_x += std::max(1, g.glyph_w + spacing);
  }
  for (auto& g : glyphs) if (g.surf) SDL_FreeSurface(g.surf);
  SDL_Texture* t = SDL_CreateTextureFromSurface(ren, s);
  SDL_FreeSurface(s);
  return t;
}
}  // namespace
LauncherResult RunSwitchLauncher() {
  LauncherResult res; Config cfg; LoadCfg(cfg);
  
  DIR* sdmc_test = opendir("sdmc:/");
  if (!sdmc_test) {
    // Attempt mount or create base structure if sdmc is unmounted/inaccessible
    mkdir("sdmc:/switch", 0777);
    mkdir("sdmc:/switch/rlvm", 0777);
  } else {
    closedir(sdmc_test);
  }
  mkdir("sdmc:/switch/rlvm/TUTORIAL", 0777);

  SDL_Init(SDL_INIT_VIDEO); TTF_Init(); IMG_Init(IMG_INIT_PNG | IMG_INIT_JPG);
  SDL_Window* win = SDL_CreateWindow("RLVM", 0, 0, 1280, 720, SDL_WINDOW_SHOWN);
  SDL_Renderer* ren = SDL_CreateRenderer(win, -1, SDL_RENDERER_ACCELERATED | SDL_RENDERER_PRESENTVSYNC);
  TTF_Font* f_big = TTF_OpenFont("sdmc:/switch/rlvm/font.ttf", 30);
  TTF_Font* f_med = TTF_OpenFont("sdmc:/switch/rlvm/font.ttf", 21);
  TTF_Font* f_sml = TTF_OpenFont("sdmc:/switch/rlvm/font.ttf", 17);
  auto games = ScanGames(ren);
  PadState pad; padConfigureInput(1, HidNpadStyleSet_NpadStandard); padInitializeDefault(&pad);
  hidInitializeTouchScreen(); psmInitialize();
  const SDL_Color accents[5] = {{155,89,255,255},{38,40,48,255},{245,195,35,255},{55,175,255,255},{255,95,165,255}};
  int sel = 0, menu_page = 0, set_idx = 0; std::string status_msg;
  float carousel_pos = 0.0f;
  bool carousel_init = false;
  float settings_anim = 0.0f;
  float settings_cursor_y = 94.0f;
  int settings_page = 0;
  int font_set_idx = 0;
  PlaytimeStats cached_pt_stats;
  std::string cached_pt_id;
  Uint32 cached_pt_ticks = 0;
  Uint32 last_ticks = SDL_GetTicks();

  auto cleanup = [&]() {
    ClearTxtCache();
    for (auto& g : games) {
      if (g.cover) {
        SDL_DestroyTexture(g.cover);
        g.cover = nullptr;
      }
    }
    psmExit();
    if (f_big) { TTF_CloseFont(f_big); f_big = nullptr; }
    if (f_med) { TTF_CloseFont(f_med); f_med = nullptr; }
    if (f_sml) { TTF_CloseFont(f_sml); f_sml = nullptr; }
    if (ren) { SDL_DestroyRenderer(ren); ren = nullptr; }
    if (win) { SDL_DestroyWindow(win); win = nullptr; }
    IMG_Quit(); TTF_Quit(); SDL_Quit();
  };

  while (appletMainLoop()) {
    Uint32 now_ticks = SDL_GetTicks();
    float dt = (now_ticks - last_ticks) / 1000.0f;
    last_ticks = now_ticks;
    if (dt < 0.0f) dt = 0.0f;
    if (dt > 0.1f) dt = 0.1f;
    padUpdate(&pad); u64 kDown = padGetButtonsDown(&pad); bool ru = (cfg.lang == 0);
    if (!games.empty()) {
      if (sel < 0) sel = 0;
      if (sel >= (int)games.size()) sel = (int)games.size() - 1;
    }
    if (menu_page == 0) {
      if (kDown & HidNpadButton_Plus) break;
      if (kDown & HidNpadButton_X) { menu_page = 1; set_idx = 0; status_msg.clear(); }
      if (!games.empty()) {
        int step_v = (cfg.view == 1) ? 4 : 1;
        if (kDown & (HidNpadButton_Right | HidNpadButton_StickLRight | HidNpadButton_StickRRight)) sel = (sel + 1) % (int)games.size();
        if (kDown & (HidNpadButton_Left | HidNpadButton_StickLLeft | HidNpadButton_StickRLeft)) sel = (sel - 1 + (int)games.size()) % (int)games.size();
        if (kDown & (HidNpadButton_Down | HidNpadButton_StickLDown | HidNpadButton_StickRDown)) sel = (sel + step_v) % (int)games.size();
        if (kDown & (HidNpadButton_Up | HidNpadButton_StickLUp | HidNpadButton_StickRUp)) sel = (sel - step_v + (int)games.size()) % (int)games.size();
        if (kDown & HidNpadButton_A) { SDL_SetRenderDrawColor(ren, cfg.theme==2?0:(cfg.theme==0?15:242), cfg.theme==2?0:(cfg.theme==0?16:244), cfg.theme==2?0:(cfg.theme==0?22:248), 255); SDL_RenderClear(ren); DrawPill(ren, 440, 315, 400, 90, 26, accents[cfg.accent]); DrawTxt(ren, f_big, cfg.lang==0 ? "Загрузка..." : "Loading...", 640, 342, cfg.accent>=2 ? SDL_Color{20,22,30,255} : SDL_Color{255,255,255,255}, 1); SDL_RenderPresent(ren); res.launch = true; res.wide_screen = (cfg.aspect == 1); res.fps30 = (cfg.fps30 == 1); res.font_bold = cfg.font_bold; res.font_scale = cfg.font_scale; res.font_width = cfg.font_width; res.font_spacing = cfg.font_spacing; res.game_path = games[sel].path; res.save_id = games[sel].save_id; setenv("RLVM_GAME_FOLDER", games[sel].dir_name.c_str(), 1); res.font_path = games[sel].selected_font.empty() ? "" : (fs::path(games[sel].path) / "fonts" / games[sel].selected_font).string(); cleanup(); return res; }
      }
    } else if (menu_page == 1) {
      if (kDown & (HidNpadButton_B | HidNpadButton_X)) menu_page = 0;
      if (kDown & (HidNpadButton_Down | HidNpadButton_StickLDown | HidNpadButton_StickRDown)) set_idx = (set_idx + 1) % 14;
      if (kDown & (HidNpadButton_Up | HidNpadButton_StickLUp | HidNpadButton_StickRUp)) set_idx = (set_idx + 13) % 14;
      if (kDown & (HidNpadButton_A | HidNpadButton_Right | HidNpadButton_Left)) {
        int dir = (kDown & HidNpadButton_Left) ? -1 : 1;
        if (set_idx == 0) menu_page = 2;
        else if (set_idx == 1) cfg.lang = 1 - cfg.lang;
        else if (set_idx == 2) { cfg.view = (cfg.view + 3 + dir) % 3; carousel_init = false; }
        else if (set_idx == 3) cfg.theme = (cfg.theme + 1) % 3;
        else if (set_idx == 4) cfg.accent = (cfg.accent + 5 + dir) % 5;
        else if (set_idx == 5) cfg.aspect = 1 - cfg.aspect;
        else if (set_idx == 6) cfg.fps30 = 1 - cfg.fps30;
        else if (set_idx == 7 and !games.empty()) {
          if (games[sel].fonts.empty()) {
            status_msg = ru ? "Шрифты в папке fonts не найдены" : "No fonts found in fonts/";
          } else {
            status_msg.clear();
            int num_opts = 1 + (int)games[sel].fonts.size();
            int opt_idx = 0;
            for (int i = 0; i < (int)games[sel].fonts.size(); ++i) {
              if (games[sel].fonts[i] == games[sel].selected_font) { opt_idx = i + 1; break; }
            }
            opt_idx = (opt_idx + num_opts + dir) % num_opts;
            if (opt_idx == 0) games[sel].selected_font = "";
            else games[sel].selected_font = games[sel].fonts[opt_idx - 1];
            SaveGameFont(games[sel].save_id, games[sel].selected_font);
          }
        }
        else if (set_idx == 8) menu_page = 5;
        else if (set_idx == 9 and !games.empty()) { games[sel].title = AskKeyboard(games[sel].title, ru); SaveTitle(games[sel].dir_name, games[sel].title); }
        else if (set_idx == 10 and !games.empty()) {
          std::remove(("sdmc:/switch/rlvm/saves/" + games[sel].save_id + "/filecache.idx").c_str());
          status_msg = ru ? "Кэш быстрого запуска сброшен!" : "Fast-launch cache reset!";
        }
        else if (set_idx == 11 and !games.empty()) {
          std::remove(("sdmc:/switch/rlvm/playtime/" + games[sel].save_id + ".txt").c_str());
          std::remove(("sdmc:/switch/rlvm/playtime/" + games[sel].save_id + ".log").c_str());
          games[sel].secs = 0;
          cached_pt_id.clear();
          cached_pt_ticks = 0;
          status_msg = ru ? "Время игры сброшено" : "Playtime reset";
        }
        else if (set_idx == 12) menu_page = 3;
        else if (set_idx == 13) menu_page = 4;
        SaveCfg(cfg);
      }
    } else if (menu_page >= 2) {
      if (kDown & HidNpadButton_B) menu_page = 1;
      else if (menu_page == 5) {
        if (kDown & (HidNpadButton_Down | HidNpadButton_StickLDown | HidNpadButton_StickRDown)) font_set_idx = (font_set_idx + 1) % 4;
        if (kDown & (HidNpadButton_Up | HidNpadButton_StickLUp | HidNpadButton_StickRUp)) font_set_idx = (font_set_idx + 3) % 4;
        if (kDown & (HidNpadButton_A | HidNpadButton_Left | HidNpadButton_Right)) {
          int dir = (kDown & HidNpadButton_Left) ? -1 : 1;
          if (font_set_idx == 0) cfg.font_bold = 1 - cfg.font_bold;
          else if (font_set_idx == 1) {
            int idx85 = (cfg.font_scale - 85) / 5;
            idx85 = (idx85 + 7 + dir) % 7;
            cfg.font_scale = 85 + idx85 * 5;
          } else if (font_set_idx == 2) {
            int idx80 = (cfg.font_width - 80) / 5;
            idx80 = (idx80 + 7 + dir) % 7;
            cfg.font_width = 80 + idx80 * 5;
          } else if (font_set_idx == 3) {
            int idx = (cfg.font_spacing + 3 + 6 + dir) % 6;
            cfg.font_spacing = idx - 3;
          }
          SaveCfg(cfg);
        }
      }
      else if (menu_page == 2 && (kDown & (HidNpadButton_A | HidNpadButton_Y)) && !games.empty()) {
        std::remove(("sdmc:/switch/rlvm/playtime/" + games[sel].save_id + ".txt").c_str());
        std::remove(("sdmc:/switch/rlvm/playtime/" + games[sel].save_id + ".log").c_str());
        games[sel].secs = 0;
        cached_pt_id.clear();
        cached_pt_ticks = 0;
        status_msg = ru ? "Время игры сброшено" : "Playtime reset";
      } else if (menu_page != 2 && (kDown & HidNpadButton_A)) menu_page = 1;
    }
    settings_page = (menu_page >= 1) ? menu_page : settings_page;
    float settings_target = (menu_page >= 1) ? 1.0f : 0.0f;
    float anim_step = dt / 0.15f;
    if (anim_step <= 0.0f) anim_step = 0.001f;
    if (settings_anim < settings_target) {
      settings_anim += anim_step;
      if (settings_anim > settings_target) settings_anim = settings_target;
    } else if (settings_anim > settings_target) {
      settings_anim -= anim_step;
      if (settings_anim < settings_target) settings_anim = settings_target;
    }
    float settings_target_y = 90.0f + set_idx * 38.0f;
    float cursor_k = 1.0f - expf(-28.0f * dt);
    settings_cursor_y += (settings_target_y - settings_cursor_y) * cursor_k;
    bool dark = (cfg.theme == 0 or cfg.theme == 2);
    bool amoled = (cfg.theme == 2);
    SDL_Color bg = amoled ? SDL_Color{0,0,0,255} : (cfg.theme == 0 ? SDL_Color{15,16,22,255} : SDL_Color{242,244,248,255});
    SDL_Color card = amoled ? SDL_Color{10,10,12,255} : (cfg.theme == 0 ? SDL_Color{28,30,40,255} : SDL_Color{255,255,255,255});
    SDL_Color panel = amoled ? SDL_Color{14,14,18,255} : card;
    SDL_Color fg = dark ? SDL_Color{244,246,250,255} : SDL_Color{22,24,32,255};
    SDL_Color sub = dark ? SDL_Color{140,146,162,255} : SDL_Color{105,112,128,255};
    SDL_Color acc = accents[cfg.accent];
    SDL_Color acc_txt = (cfg.accent >= 2) ? SDL_Color{20,22,30,255} : SDL_Color{255,255,255,255};

    SDL_SetRenderDrawColor(ren, bg.r, bg.g, bg.b, 255); SDL_RenderClear(ren);
    if (!games.empty() && sel >= 0 && sel < (int)games.size() && games[sel].cover && !games[sel].is_icon) {
      SDL_SetTextureAlphaMod(games[sel].cover, dark ? 35 : 25);
      SDL_Rect bg_r = {0, 0, 1280, 720}; SDL_RenderCopy(ren, games[sel].cover, nullptr, &bg_r);
      SDL_SetTextureAlphaMod(games[sel].cover, 255);
    }
    DrawPill(ren, 48, 28, 42, 42, 14, acc); DrawTxt(ren, f_med, "R", 69, 36, acc_txt, 1); DrawTxt(ren, f_big, "RLVM", 104, 32, fg);
    {
      int vw = 0, vh = 0;
      if (f_big) TTF_SizeUTF8(f_big, "RLVM", &vw, &vh);
      int tw = 0, th = 0;
      if (f_sml) TTF_SizeUTF8(f_sml, "1.1", &tw, &th);
      int bx = 104 + vw + 12, by = 32 + vh - th - 11;
      DrawPill(ren, bx, by, tw + 24, th + 10, (th + 10) / 2, acc);
      DrawTxt(ren, f_sml, "1.1", bx + (tw + 24) / 2, by + 5, acc_txt, 1);
    }
    time_t now = time(nullptr); struct tm* lt = localtime(&now); u32 bat = 100; psmGetBatteryChargePercentage(&bat);
    char sys_buf[64]; std::snprintf(sys_buf, sizeof(sys_buf), "%02d:%02d   |   %u%%", lt ? lt->tm_hour : 12, lt ? lt->tm_min : 0, bat);
    DrawPill(ren, 965, 30, 200, 40, 20, card); DrawTxt(ren, f_sml, sys_buf, 1065, 40, fg, 1);
    DrawPill(ren, 1180, 30, 52, 40, 20, acc); DrawGear(ren, 1206, 50, acc_txt, acc);
    if (appletGetAppletType() != AppletType_Application && f_sml) {
      const char* applet_msg = ru ? "Applet Mode: мало RAM (держите R на игре)" : "Applet Mode: Low RAM (Hold R on a game)";
      int aw = 0, ah = 0;
      TTF_SizeUTF8(f_sml, applet_msg, &aw, &ah);
      DrawPill(ren, 640 - (aw + 28) / 2, 84, aw + 28, ah + 12, (ah + 12) / 2, SDL_Color{180, 60, 60, 255});
      DrawTxt(ren, f_sml, applet_msg, 640, 90, SDL_Color{255, 255, 255, 255}, 1);
    }
    char pt_buf[64] = {0};
    if (games.empty()) {
      DrawTxt(ren, f_med, ru ? "Игры не найдены. Скопируйте папку в sdmc:/switch/rlvm/" : "No games found in sdmc:/switch/rlvm/", 640, 340, sub, 1);
    } else {
      std::snprintf(pt_buf, sizeof(pt_buf), ru ? "Наиграно: %s" : "Playtime: %s", FormatPlaytime(games[sel].secs, ru).c_str());
      if (cfg.view == 0) {
        if (!carousel_init) { carousel_pos = (float)sel; carousel_init = true; }
        carousel_pos += ((float)sel - carousel_pos) * (1.0f - expf(-22.0f * dt));
        if (fabsf((float)sel - carousel_pos) < 0.001f) carousel_pos = (float)sel;
        if (carousel_pos < 0.0f) carousel_pos = 0.0f;
        float cmax = (float)((int)games.size() - 1);
        if (carousel_pos > cmax) carousel_pos = cmax;
        for (int i = 0; i < (int)games.size(); ++i) {
          float d = (float)i - carousel_pos;
          float ad = fabsf(d);
          if (ad > 1.35f) continue;
          float t = ad < 1.0f ? ad : 1.0f;
          int cw = (int)(255.0f + (195.0f - 255.0f) * t);
          int ch = (int)(350.0f + (270.0f - 350.0f) * t);
          int ccx = (int)(640.0f + d * 305.0f);
          int cx = ccx - cw / 2, cy = 325 - ch / 2;
          bool focused = (ad < 0.5f);
          SDL_Color ccard = card;
          ccard.a = (Uint8)(card.a * (1.0f - 0.35f * t));
          if (focused) DrawPill(ren, cx - 5, cy - 5, cw + 10, ch + 10, 22, acc);
          DrawPill(ren, cx, cy, cw, ch, 18, ccard);
          if (games[i].cover) {
            Uint8 mod = (Uint8)(255.0f * (1.0f - 0.35f * t));
            SDL_SetTextureColorMod(games[i].cover, mod, mod, mod);
            if (games[i].is_icon) {
              int icon_w = (int)(80.0f * (1.0f - 0.35f * t));
              int icon_h = icon_w;
              SDL_Rect ir = {cx + (cw - icon_w) / 2, cy + (ch - icon_h) / 2 - 15, icon_w, icon_h};
              SDL_RenderCopy(ren, games[i].cover, nullptr, &ir);
            } else {
              SDL_Rect ir = {cx + 8, cy + 8, cw - 16, ch - 16};
              SDL_RenderCopy(ren, games[i].cover, nullptr, &ir);
            }
            SDL_SetTextureColorMod(games[i].cover, 255, 255, 255);
          }
          else DrawTxt(ren, f_med, games[i].title.c_str(), ccx, cy + ch / 2 - 12, fg, 1);
        }
        DrawPill(ren, 420, 535, 440, 46, 23, acc); DrawTxt(ren, f_med, games[sel].title.c_str(), 640, 545, acc_txt, 1);
      } else if (cfg.view == 1) {
        for (int i = 0; i < (int)games.size() and i < 8; ++i) {
          int cx = 130 + (i % 4) * 265, cy = 120 + (i / 4) * 250;
          if (i == sel) DrawPill(ren, cx - 4, cy - 4, 238, 224, 20, acc);
          DrawPill(ren, cx, cy, 230, 216, 16, card);
          if (games[i].cover) {
            if (games[i].is_icon) {
              int icon_w = 64, icon_h = 64;
              SDL_Rect ir = {cx + (230 - icon_w) / 2, cy + 12 + (150 - icon_h) / 2, icon_w, icon_h};
              SDL_RenderCopy(ren, games[i].cover, nullptr, &ir);
            } else {
              SDL_Rect ir = {cx + 8, cy + 8, 214, 160};
              SDL_RenderCopy(ren, games[i].cover, nullptr, &ir);
            }
          }
          DrawTxt(ren, f_sml, games[i].title.c_str(), cx + 115, cy + 180, fg, 1);
        }
      } else {
        for (int i = 0; i < (int)games.size() and i < 5; ++i) {
          int cy = 125 + i * 95;
          if (i == sel) DrawPill(ren, 116, cy - 4, 1048, 82, 22, acc);
          DrawPill(ren, 120, cy, 1040, 74, 18, card);
          if (games[i].cover && !games[i].is_icon) {
            SDL_Rect ir = {136, cy + 10, 54, 54};
            SDL_RenderCopy(ren, games[i].cover, nullptr, &ir);
            SDL_SetRenderDrawBlendMode(ren, SDL_BLENDMODE_BLEND);
            SDL_SetRenderDrawColor(ren, sub.r, sub.g, sub.b, 180);
            SDL_Rect frame = {136, cy + 10, 54, 54};
            SDL_RenderDrawRect(ren, &frame);
            DrawTxt(ren, f_med, games[i].title.c_str(), 205, cy + 22, fg);
          } else if (games[i].cover && games[i].is_icon) {
            SDL_Rect ir = {140, cy + 21, 32, 32};
            SDL_RenderCopy(ren, games[i].cover, nullptr, &ir);
            DrawTxt(ren, f_med, games[i].title.c_str(), 185, cy + 22, fg);
          } else {
            DrawTxt(ren, f_med, games[i].title.c_str(), 155, cy + 22, fg);
          }
        }
      }
    }
    if (!games.empty()) {
      if (cached_pt_id != games[sel].save_id || now_ticks - cached_pt_ticks >= 1000u) {
        cached_pt_stats = CalcPlaytimeStats(games[sel].save_id);
        cached_pt_id = games[sel].save_id;
        cached_pt_ticks = now_ticks;
      }
    }
    {
      const char* hint_txt = ru ? "[A] Играть   [X] Настройки   [+] Выход" : "[A] Play   [X] Settings   [+] Exit";
      int tw = 0, th = 0;
      if (f_sml) TTF_SizeUTF8(f_sml, hint_txt, &tw, &th);
      int bw = tw + 36;
      DrawPill(ren, 40, 656, bw, 40, 20, acc);
      DrawPill(ren, 42, 658, bw - 4, 36, 18, card);
      DrawTxt(ren, f_sml, hint_txt, 40 + bw / 2, 666, sub, 1);
    }
    if (pt_buf[0]) {
      int tw = 0, th = 0;
      if (f_med) TTF_SizeUTF8(f_med, pt_buf, &tw, &th);
      int bw = tw + 36;
      int bx = 1240 - bw;
      DrawPill(ren, bx, 656, bw, 40, 20, acc);
      DrawPill(ren, bx + 2, 658, bw - 4, 36, 18, card);
      DrawTxt(ren, f_med, pt_buf, bx + bw / 2, 662, fg, 1);
    }
    if (settings_anim > 0.001f) {
      int cur_page = (menu_page >= 1) ? menu_page : settings_page;
      float sa = settings_anim;
      float ease = 1.0f - (1.0f - sa) * (1.0f - sa) * (1.0f - sa);
      int panel_x = 660 + (int)((1.0f - ease) * 40.0f);
      int text_dx = panel_x - 660;
      SDL_Color anim_fg = fg;
      anim_fg.a = (Uint8)(fg.a * ease);
      SDL_Color anim_sub = sub;
      anim_sub.a = (Uint8)(sub.a * ease);
      SDL_Color anim_acc = acc;
      anim_acc.a = (Uint8)(acc.a * ease);
      SDL_Color anim_acc_txt = acc_txt;
      anim_acc_txt.a = (Uint8)(acc_txt.a * ease);
      SDL_SetRenderDrawBlendMode(ren, SDL_BLENDMODE_BLEND); SDL_SetRenderDrawColor(ren, 0, 0, 0, (Uint8)(140 * ease));
      SDL_Rect dim = {0, 0, 1280, 720}; SDL_RenderFillRect(ren, &dim);
      SDL_Color anim_card = panel;
      anim_card.a = (Uint8)(255 * ease);
      DrawPill(ren, panel_x, 20, 600, 680, 26, anim_card);
      if (cur_page == 1) {
        DrawTxt(ren, f_big, ru ? "Настройки" : "Settings", 705 + text_dx, 42, anim_fg);
        const char* names_ru[14] = {"Статистика", "Язык", "Вид", "Тема фона", "Цвет акцента", "Экран в игре", "Частота кадров", "Шрифт игры", "Настройка шрифта", "Переименовать", "Сброс кэша", "Сбросить время игры", "Управление", "Частые вопросы"};
        const char* names_en[14] = {"Statistics", "Language", "View Mode", "Theme", "Accent Color", "Aspect Ratio", "Frame Rate", "Game Font", "Font Settings", "Rename Game", "Reset Cache", "Reset Playtime", "Controls", "FAQ"};
        const char* views[3] = {ru ? "Карусель" : "Carousel", ru ? "Плитка" : "Grid", ru ? "Список" : "List"};
        const char* cols[5] = {ru ? "Фиолетовый" : "Purple", ru ? "Чёрный" : "Black", ru ? "Жёлтый" : "Yellow", ru ? "Голубой" : "Blue", ru ? "Розовый" : "Pink"};
        std::string font_val_str = ru ? "По умолчанию" : "Default";
        if (!games.empty() && !games[sel].selected_font.empty()) {
          font_val_str = games[sel].selected_font;
        }
        const char* vals[14] = {
          ru ? "Открыть >" : "Open >",
          ru ? "Русский" : "English",
          views[cfg.view],
          ru ? (cfg.theme == 2 ? "AMOLED" : (cfg.theme == 0 ? "Чёрная" : "Белая")) : (cfg.theme == 2 ? "AMOLED" : (cfg.theme == 0 ? "Dark" : "Light")),
          cols[cfg.accent],
          cfg.aspect == 0 ? "4:3" : "16:9",
          cfg.fps30 == 0 ? "60 FPS" : "30 FPS",
          games.empty() ? (ru ? "Нет игр" : "No games") : font_val_str.c_str(),
          ru ? "Открыть >" : "Open >",
          ru ? "[A] Клавиатура" : "[A] Keyboard",
          ru ? "[A] Сбросить" : "[A] Reset",
          ru ? "[A] Сбросить" : "[A] Reset",
          ru ? "Открыть >" : "Open >",
          ru ? "Открыть >" : "Open >"
        };
        DrawPill(ren, 690 + text_dx, (int)settings_cursor_y, 540, 38, 19, anim_acc);
        for (int i = 0; i < 14; ++i) {
          int ry = 94 + i * 38;
          SDL_Color tc = (i == set_idx) ? anim_acc_txt : anim_fg;
          DrawTxt(ren, f_med, ru ? names_ru[i] : names_en[i], 715 + text_dx, ry + 4, tc); DrawTxt(ren, f_sml, vals[i], 1205 + text_dx, ry + 7, tc, 2);
        }
        if (!status_msg.empty()) DrawTxt(ren, f_sml, status_msg.c_str(), 960 + text_dx, 608, anim_acc, 1);
        {
          const char* settings_hint = ru ? "[A] Открыть / Изменить   [B] Закрыть" : "[A] Open / Change   [B] Close";
          int hint_w = 0, hint_h = 0;
          if (f_sml) TTF_SizeUTF8(f_sml, settings_hint, &hint_w, &hint_h);
          DrawTxt(ren, f_sml, settings_hint, panel_x + (600 - hint_w) / 2, 660, anim_sub);
        }
      } else if (cur_page == 2) {
        DrawTxt(ren, f_big, ru ? "Статистика" : "Statistics", 705 + text_dx, 48, anim_fg);
        if (games.empty()) {
          DrawTxt(ren, f_med, ru ? "Игры не найдены" : "No games found", 710 + text_dx, 160, anim_fg);
        } else {
          const PlaytimeStats& st = cached_pt_stats;
          char st_total[128] = {0}, st_today[128] = {0}, st_week[128] = {0}, st_peak[160] = {0};
          std::snprintf(st_total, sizeof(st_total), ru ? "Всего наиграно: %s" : "Total playtime: %s", FormatPlaytime(games[sel].secs, ru).c_str());
          std::snprintf(st_today, sizeof(st_today), ru ? "Сегодня: %s" : "Today: %s", FormatPlaytime(st.today, ru).c_str());
          std::snprintf(st_week, sizeof(st_week), ru ? "За 7 дней: %s" : "Last 7 days: %s", FormatPlaytime(st.week, ru).c_str());
          if (st.has_data) std::snprintf(st_peak, sizeof(st_peak), ru ? "Пик активности: %s (%s)" : "Peak activity: %s (%s)", st.peak_date.c_str(), FormatPlaytime(st.peak_secs, ru).c_str());
          else std::snprintf(st_peak, sizeof(st_peak), ru ? "Пик активности: Нет данных" : "Peak activity: No data");
          DrawTxt(ren, f_med, st_total, 710 + text_dx, 150, anim_fg);
          DrawTxt(ren, f_med, st_today, 710 + text_dx, 210, anim_fg);
          DrawTxt(ren, f_med, st_week, 710 + text_dx, 270, anim_fg);
          DrawTxt(ren, f_med, st_peak, 710 + text_dx, 330, anim_fg);
          if (!status_msg.empty()) DrawTxt(ren, f_sml, status_msg.c_str(), 960 + text_dx, 608, anim_acc, 1);
          {
            const char* stats_hint = ru ? "[Y] / [A] Сбросить время игры   [B] Назад" : "[Y] / [A] Reset playtime   [B] Back";
            int hint_w = 0, hint_h = 0;
            if (f_sml) TTF_SizeUTF8(f_sml, stats_hint, &hint_w, &hint_h);
            DrawTxt(ren, f_sml, stats_hint, panel_x + (600 - hint_w) / 2, 650, anim_sub);
          }
        }
        if (games.empty()) {
          const char* back_hint = ru ? "[B] Назад" : "[B] Back";
          int hint_w = 0, hint_h = 0;
          if (f_sml) TTF_SizeUTF8(f_sml, back_hint, &hint_w, &hint_h);
          DrawTxt(ren, f_sml, back_hint, panel_x + (600 - hint_w) / 2, 650, anim_sub);
        }
      } else if (cur_page == 5) {
        DrawTxt(ren, f_big, ru ? "Настройка шрифта" : "Font Settings", 705 + text_dx, 48, anim_fg);
        struct FontRowDef { const char* ru_name; const char* en_name; char val[24]; };
        char bold_val[16] = {0}, scale_val[16] = {0}, width_val[16] = {0}, spacing_val[16] = {0};
        std::snprintf(bold_val, sizeof(bold_val), "%s", cfg.font_bold ? (ru ? "Вкл" : "On") : (ru ? "Выкл" : "Off"));
        std::snprintf(scale_val, sizeof(scale_val), "%d%%", cfg.font_scale);
        std::snprintf(width_val, sizeof(width_val), "%d%%", cfg.font_width);
        std::snprintf(spacing_val, sizeof(spacing_val), "%+d px", cfg.font_spacing);
        FontRowDef rows[4] = {
            {ru ? "Жирный текст" : "Bold", bold_val},
            {ru ? "Размер шрифта" : "Font Size", scale_val},
            {ru ? "Ширина букв" : "Font Width", width_val},
            {ru ? "Интервал букв" : "Letter Spacing", spacing_val}};
        float font_cursor_y = 94.0f + font_set_idx * 42.0f;
        DrawPill(ren, 690 + text_dx, (int)font_cursor_y, 540, 42, 21, anim_acc);
        for (int i = 0; i < 4; ++i) {
          int ry = 98 + i * 42;
          SDL_Color tc = (i == font_set_idx) ? anim_acc_txt : anim_fg;
          DrawTxt(ren, f_med, rows[i].ru_name, 715 + text_dx, ry + 4, tc);
          DrawTxt(ren, f_sml, rows[i].val, 1205 + text_dx, ry + 7, tc, 2);
        }
        std::string preview_path = "sdmc:/switch/rlvm/font.ttf";
        if (!games.empty() && !games[sel].selected_font.empty()) {
          preview_path = (fs::path(games[sel].path) / "fonts" / games[sel].selected_font).string();
        }
        if (fs::exists(preview_path)) {
          TTF_Font* pf = OpenPreviewFont(preview_path, 25, cfg.font_bold, cfg.font_scale);
          if (pf) {
            SDL_Texture* preview_ru_tex = RenderPreviewTexture(ren, pf, ru ? "Привет, новый день!" : "Hello, a new day!", anim_fg, cfg.font_width, cfg.font_spacing);
            SDL_Texture* preview_en_tex = RenderPreviewTexture(ren, pf, "Hello, a new day!", anim_fg, cfg.font_width, cfg.font_spacing);
            int preview_x = 710 + text_dx;
            if (preview_ru_tex) { SDL_Rect dst = {preview_x, 300, 0, 0}; SDL_QueryTexture(preview_ru_tex, nullptr, nullptr, &dst.w, &dst.h); SDL_RenderCopy(ren, preview_ru_tex, nullptr, &dst); }
            if (preview_en_tex) { SDL_Rect dst = {preview_x, 355, 0, 0}; SDL_QueryTexture(preview_en_tex, nullptr, nullptr, &dst.w, &dst.h); SDL_RenderCopy(ren, preview_en_tex, nullptr, &dst); }
            if (preview_ru_tex) SDL_DestroyTexture(preview_ru_tex);
            if (preview_en_tex) SDL_DestroyTexture(preview_en_tex);
            TTF_CloseFont(pf);
          }
        } else {
          DrawTxt(ren, f_med, ru ? "Шрифт превью не найден" : "Preview font not found", 710 + text_dx, 300, anim_fg);
        }
        {
          const char* font_hint = ru ? "[A] Изменить   [B] Назад" : "[A] Change   [B] Back";
          int hint_w = 0, hint_h = 0;
          if (f_sml) TTF_SizeUTF8(f_sml, font_hint, &hint_w, &hint_h);
          DrawTxt(ren, f_sml, font_hint, panel_x + (600 - hint_w) / 2, 650, anim_sub);
        }
      } else if (cur_page == 3) {
        DrawTxt(ren, f_big, ru ? "Управление в игре" : "In-Game Controls", 705 + text_dx, 48, anim_fg);
        const char* ctrls_ru[8] = {
          "A / Тачскрин  —  Далее / Выбор",
          "Левый стик  —  Перемещение курсора",
          "D-Pad Влево / Вправо  —  История текста",
          "D-Pad Вверх / Вниз  —  Выбор вариантов",
          "L3 / ZL  —  Скрыть окно диалога",
          "R3 (Нажатие правого стика)  —  Открыть туториал",
          "B  —  Системное меню / Сохранение",
          "+ и - вместе  —  Выход в меню RLVM"
        };
        const char* ctrls_en[8] = {
          "A / Touch  —  Advance / Select",
          "Left Stick  —  Move Cursor",
          "D-Pad Left / Right  —  Text History",
          "D-Pad Up / Down  —  Choice Selection",
          "L3 / ZL  —  Hide text window",
          "R3 (Right Stick Press)  —  Open tutorial / guide",
          "B  —  System Menu / Save",
          "+ and - together  —  Return to RLVM Menu"
        };
        for (int i = 0; i < 8; ++i) DrawTxt(ren, f_med, ru ? ctrls_ru[i] : ctrls_en[i], 710 + text_dx, 115 + i * 55, anim_fg);
        {
          const char* back_hint = ru ? "[B] Назад" : "[B] Back";
          int hint_w = 0, hint_h = 0;
          if (f_sml) TTF_SizeUTF8(f_sml, back_hint, &hint_w, &hint_h);
          DrawTxt(ren, f_sml, back_hint, panel_x + (600 - hint_w) / 2, 650, anim_sub);
        }
      } else {
        DrawTxt(ren, f_big, ru ? "Частые вопросы / FAQ" : "FAQ", 705 + text_dx, 48, anim_fg);
        if (ru) {
          const char* faq_ru[13] = {
            "1. Долго грузится игра?",
            "Подождите от 1 до 10 минут: в игре много",
            "файлов и ресурсов, после загрузки всё будет",
            "работать нормально.",
            "2. Будет ли проект обновляться?",
            "Да, автор будет со временем тестировать и",
            "добавлять поддержку всё большего числа новелл.",
            "3. Игра вылетает или возникла ошибка?",
            "Кидайте лог (из папки sdmc:/switch/rlvm/)",
            "автору в Telegram или на GitHub.",
            "4. Как поставить свою обложку для игры?",
            "Положите файл cover.jpg (или cover.png) в папку",
            "игры либо в sdmc:/switch/rlvm/COVERS/<имя_игры>.jpg."};
          int faq_y = 118;
          for (int i = 0; i < 13; ++i) {
            bool is_question = (i == 0 || i == 4 || i == 7 || i == 10);
            if (i > 0) faq_y += is_question ? 32 : 24;
            DrawTxt(ren, f_med, faq_ru[i], 705 + text_dx, faq_y, is_question ? anim_acc : anim_fg);
          }
        } else {
          const char* faq_en[13] = {
            "1. The game takes long to load?",
            "Please wait 1 to 10 minutes: the game has many",
            "files and resources. After loading, it will",
            "work normally.",
            "2. Will the project be updated?",
            "Yes, the author will test and add support",
            "for more and more novels over time.",
            "3. The game crashes or an error occurred?",
            "Send the log file (from sdmc:/switch/rlvm/)",
            "to the author on Telegram or GitHub.",
            "4. How to set a custom game cover?",
            "Put cover.jpg (or cover.png) into the game folder",
            "or into sdmc:/switch/rlvm/COVERS/<game_folder>.jpg."};
          int faq_y = 118;
          for (int i = 0; i < 13; ++i) {
            bool is_question = (i == 0 || i == 4 || i == 7 || i == 10);
            if (i > 0) faq_y += is_question ? 32 : 24;
            DrawTxt(ren, f_med, faq_en[i], 705 + text_dx, faq_y, is_question ? anim_acc : anim_fg);
          }
        }
        {
          const char* back_hint = ru ? "[B] Назад" : "[B] Back";
          int hint_w = 0, hint_h = 0;
          if (f_sml) TTF_SizeUTF8(f_sml, back_hint, &hint_w, &hint_h);
          DrawTxt(ren, f_sml, back_hint, panel_x + (600 - hint_w) / 2, 650, anim_sub);
        }
      }
    }
    SDL_RenderPresent(ren);
    SDL_Delay(1);
  }
  ClearTxtCache();
  for (auto& g : games) if (g.cover) SDL_DestroyTexture(g.cover);
  psmExit();
  if (f_big) TTF_CloseFont(f_big); if (f_med) TTF_CloseFont(f_med); if (f_sml) TTF_CloseFont(f_sml);
  IMG_Quit(); TTF_Quit(); SDL_DestroyRenderer(ren); SDL_DestroyWindow(win); SDL_Quit();
  return res;
}
