#include "modules/module_mov.h"
#include <string>
#include <vector>
#include "machine/rlmachine.h"
#include "machine/rloperation.h"
#include "machine/rloperation/default_value.h"
#include "systems/base/system.h"
#include "libreallive/gameexe.h"
#include "machine/rloperation/rlop_store.h"
#include "utilities/file.h"

extern void PlaySwitchMovieFile(const std::string& filepath);

namespace {
void RunMovie(RLMachine& machine, const std::string& name) {
  static const std::vector<std::string> exts = {"avi", "mpg", "mpeg", "wmv", "mp4", "ogv"};
  boost::filesystem::path p = machine.system().FindFile(name, exts);
  if (p.empty()) p = CorrectPathCase(boost::filesystem::path(machine.system().gameexe()("__GAMEPATH").ToString()) / name);
  if (!p.empty()) PlaySwitchMovieFile(p.string());
}

struct movPlay_0 : public RLOpcode<StrConstant_T> {
  void operator()(RLMachine& machine, std::string fn) { RunMovie(machine, fn); }
};
struct movPlayEx_0 : public RLOpcode<StrConstant_T, IntConstant_T, IntConstant_T, IntConstant_T, IntConstant_T> {
  void operator()(RLMachine& machine, std::string fn, int, int, int, int) { RunMovie(machine, fn); }
};
struct movLoop_0 : public RLOpcode<StrConstant_T> {
  void operator()(RLMachine& machine, std::string fn) { RunMovie(machine, fn); }
};
struct movWait : public RLOpcode<> { void operator()(RLMachine&) {} };
struct movPlaying : public RLStoreOpcode<> { int operator()(RLMachine&) { return 0; } };
struct movStop : public RLOpcode<> { void operator()(RLMachine&) {} };
}  // namespace

MovModule::MovModule() : RLModule("Mov", 1, 26) {
  AddOpcode(0, 0, "movPlay", new movPlay_0);
  AddOpcode(1, 0, "movPlayEx", new movPlayEx_0);
  AddOpcode(2, 0, "movLoop", new movLoop_0);
  AddOpcode(3, 0, "movWait", new movWait);
  AddOpcode(4, 0, "movPlaying", new movPlaying);
  AddOpcode(5, 0, "movStop", new movStop);
  AddOpcode(20, 0, "movPlayEXC", new movPlay_0);
}
