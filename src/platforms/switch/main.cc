#include <sys/stat.h>
#include <ctime>
#include <cstdio>
#include <cstdint>
#include <SDL.h>
#include <SDL_image.h>
#include <switch.h>
#include <iostream>
#include <string>
#include <boost/filesystem.hpp>
#include "machine/rlvm_instance.h"
#include "utilities/file.h"
#include "nx_launcher.h"

namespace fs = boost::filesystem;

static void AppendPlaytimeLog(const std::string& sid, int secs) {
  time_t now = time(nullptr);
  struct tm* lt = localtime(&now);
  char date_buf[16] = {0};
  if (lt) std::strftime(date_buf, sizeof(date_buf), "%Y-%m-%d", lt);
  std::string path = std::string("sdmc:/switch/rlvm/playtime/") + sid + ".log";
  FILE* f = std::fopen(path.c_str(), "a");
  if (f) { std::fprintf(f, "%s %d\n", date_buf, secs); std::fclose(f); }
}

static void WritePlaytimeDelta(const std::string& sid, int secs) {
  if (secs <= 0) return;
  std::string pf = "sdmc:/switch/rlvm/playtime/" + sid + ".txt";
  int prev = 0;
  FILE* f = std::fopen(pf.c_str(), "r");
  if (f) { std::fscanf(f, "%d", &prev); std::fclose(f); }
  f = std::fopen(pf.c_str(), "w");
  if (f) { std::fprintf(f, "%d\n", prev + secs); std::fclose(f); AppendPlaytimeLog(sid, secs); }
}

extern "C" {
static Uint32 g_pt_last_ticks = 0;
static Uint64 g_pt_accum_ms = 0;
static Uint64 g_pt_saved_secs = 0;

void RLVMPlaytimeReset() {
  g_pt_last_ticks = 0;
  g_pt_accum_ms = 0;
  g_pt_saved_secs = 0;
}

void RLVMPlaytimeTick() {
  Uint32 now = SDL_GetTicks();
  if (g_pt_last_ticks == 0) {
    g_pt_last_ticks = now;
    return;
  }
  Uint32 delta = now - g_pt_last_ticks;
  g_pt_last_ticks = now;
  if (delta > 1000u) delta = 0;
  g_pt_accum_ms += delta;

  Uint64 total_secs = g_pt_accum_ms / 1000u;
  if (total_secs - g_pt_saved_secs < 300u) return;
  const char* sid = getenv("RLVM_SAVE_ID");
  if (!sid || !sid[0]) return;
  Uint64 to_write = total_secs - g_pt_saved_secs;
  WritePlaytimeDelta(sid, static_cast<int>(to_write));
  g_pt_saved_secs = total_secs;
}

int RLVMPlaytimeFlush() {
  Uint64 total_secs = g_pt_accum_ms / 1000u;
  Uint64 pending = total_secs - g_pt_saved_secs;
  if (pending == 0) return 0;
  const char* sid = getenv("RLVM_SAVE_ID");
  if (!sid || !sid[0]) return 0;
  WritePlaytimeDelta(sid, static_cast<int>(pending));
  g_pt_saved_secs = total_secs;
  return static_cast<int>(pending);
}
}

class SwitchRLVMInstance : public RLVMInstance {
 public:
  SwitchRLVMInstance() : RLVMInstance() {}
  virtual ~SwitchRLVMInstance() {}
  virtual fs::path SelectGameDirectory() override { return fs::path("sdmc:/switch/rlvm/game"); }
  virtual void ReportFatalError(const std::string& m, const std::string& i) { FILE* ef = fopen("sdmc:/switch/rlvm/error.log", "w"); if (ef) { fprintf(ef, "%s: %s\n", m.c_str(), i.c_str()); fclose(ef); } RLVMInstance::ReportFatalError(m, i); }
  virtual bool AskUserPrompt(const std::string&, const std::string&, const std::string&, const std::string&) override { return true; }
};
int main(int argc, char* argv[]) {
  socketInitializeDefault(); nxlinkStdio();
  for (const char* dir : {"sdmc:/switch/rlvm", "sdmc:/switch/rlvm/GAMES",
                          "sdmc:/switch/rlvm/TUTORIAL", "sdmc:/switch/rlvm/COVERS",
                          "sdmc:/switch/rlvm/FONTS", "sdmc:/switch/rlvm/saves",
                          "sdmc:/switch/rlvm/playtime", "sdmc:/switch/rlvm/covers",
                          "sdmc:/switch/rlvm/titles"})
    mkdir(dir, 0777);
  // First run with no bundled font: extract the Switch system shared font
  // (Cyrillic + Japanese) once. Never overwrite an existing font.ttf.
  if (access("sdmc:/switch/rlvm/font.ttf", F_OK) != 0) {
    if (R_SUCCEEDED(plInitialize(PlServiceType_User))) {
      PlFontData font = {};
      if (R_SUCCEEDED(plGetSharedFontByType(&font, PlSharedFontType_Standard)) &&
          font.address && font.size > 0) {
        FILE* ff = std::fopen("sdmc:/switch/rlvm/font.ttf", "wb");
        if (ff) {
          std::fwrite(font.address, 1, font.size, ff);
          std::fclose(ff);
        }
      }
      plExit();
    }
  }
  setenv("HOME", "sdmc:/switch/rlvm", 1);

  while (appletMainLoop()) {
    LauncherResult choice = RunSwitchLauncher();
    if (!choice.launch) break;
    setenv("RLVM_SAVE_ID", choice.save_id.c_str(), 1);
    setenv("RLVM_GAME_FOLDER", choice.save_id.c_str(), 1);
    setenv("RLVM_WIDE", choice.wide_screen ? "1" : "0", 1); setenv("RLVM_FPS30", choice.fps30 ? "1" : "0", 1);
    char font_env_buf[16];
    std::snprintf(font_env_buf, sizeof(font_env_buf), "%d", choice.font_bold); setenv("RLVM_FONT_BOLD", font_env_buf, 1);
    std::snprintf(font_env_buf, sizeof(font_env_buf), "%d", choice.font_scale); setenv("RLVM_FONT_SCALE", font_env_buf, 1);
    std::snprintf(font_env_buf, sizeof(font_env_buf), "%d", choice.font_width); setenv("RLVM_FONT_WIDTH", font_env_buf, 1);
    std::snprintf(font_env_buf, sizeof(font_env_buf), "%d", choice.font_spacing); setenv("RLVM_FONT_SPACING", font_env_buf, 1);
    IMG_Init(IMG_INIT_PNG | IMG_INIT_JPG);
    SwitchRLVMInstance instance;
    if (!choice.font_path.empty() && fs::exists(choice.font_path)) {
      instance.set_custom_font(choice.font_path);
    } else if (fs::exists("sdmc:/switch/rlvm/font.ttf")) {
      instance.set_custom_font("sdmc:/switch/rlvm/font.ttf");
    }
    fs::path gamerootPath(choice.game_path);
    if (fs::exists(gamerootPath)) {
      RLVMPlaytimeReset();
      try { try { instance.Run(gamerootPath); } catch (const std::exception& e) { FILE* ef = fopen("sdmc:/switch/rlvm/error.log", "w"); if (ef) { fprintf(ef, "EXC: %s\n", e.what()); fclose(ef); } } } catch (const std::exception& e) { FILE* ef = fopen("sdmc:/switch/rlvm/error.log", "w"); if (ef) { fprintf(ef, "EXC: %s\n", e.what()); fclose(ef); } }
      RLVMPlaytimeFlush();
    }
    IMG_Quit();
    {
      std::string nro_path;
      if (argc > 0 && argv[0] && std::string(argv[0]).compare(0, 6, "sdmc:/") == 0 &&
          access(argv[0], F_OK) == 0) {
        nro_path = argv[0];
      } else if (access("sdmc:/switch/rlvm/RLVM-NX.nro", F_OK) == 0) {
        nro_path = "sdmc:/switch/rlvm/RLVM-NX.nro";
      }
      if (!nro_path.empty() && envHasNextLoad()) {
        std::string quoted_nro_path = "\"" + nro_path + "\"";
        envSetNextLoad(nro_path.c_str(), quoted_nro_path.c_str());
      }
    }
    break;
  }
  if (SDL_WasInit(0) != 0) {
    SDL_Quit();
  }
  socketExit();
  return 0;
}
