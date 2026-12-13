// -*- Mode: C++; tab-width:2; indent-tabs-mode: nil; c-basic-offset: 2 -*-
// vi:tw=80:et:ts=2:sts=2
//
// -----------------------------------------------------------------------
//
// This file is part of RLVM, a RealLive virtual machine clone.
//
// -----------------------------------------------------------------------

#include "utilities/switch_trace.h"

#if defined(SWITCH) || defined(__SWITCH__)
#include <cstdio>
#include <ctime>
#include <mutex>
#include <sstream>
#include <iomanip>
#include <sys/stat.h>
#include <unistd.h>

namespace {
std::mutex g_trace_mutex;
const char* kTracePath = "sdmc:/switch/rlvm/trace.log";
const size_t kMaxTraceSize = 2 * 1024 * 1024; // 2 MB

FILE* GetTraceFile(bool force_reopen = false) {
  static FILE* f = nullptr;
  struct stat st;
  
  if (f) {
    if (stat(kTracePath, &st) == 0 && (size_t)st.st_size > kMaxTraceSize) {
      fclose(f);
      f = nullptr;
    }
  }

  if (!f || force_reopen) {
    if (f) {
      fclose(f);
      f = nullptr;
    }
    f = fopen(kTracePath, "w");
  }
  return f;
}
} // namespace

void SwitchTrace(const std::string& message) {
  // Disabled to prevent SD card I/O performance bottleneck.
}

std::string BytesToHex(const void* data, size_t size) {
  const unsigned char* p = static_cast<const unsigned char*>(data);
  std::ostringstream oss;
  oss << std::hex << std::setfill('0');
  for (size_t i = 0; i < size; ++i) {
    oss << std::setw(2) << static_cast<int>(p[i]);
  }
  return oss.str();
}

std::string BytesToHex(const std::string& s) {
  return BytesToHex(s.data(), s.size());
}
#endif
