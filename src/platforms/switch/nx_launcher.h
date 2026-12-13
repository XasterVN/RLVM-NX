#pragma once
#include <string>

struct LauncherResult {
  bool launch = false;
  bool wide_screen = false;
  bool fps30 = false;
  int font_bold = 0;
  int font_scale = 100;
  int font_width = 100;
  int font_spacing = 0;
  std::string game_path;
  std::string save_id;
  std::string font_path;
};

LauncherResult RunSwitchLauncher();
