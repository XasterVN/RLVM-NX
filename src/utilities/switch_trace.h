// -*- Mode: C++; tab-width:2; indent-tabs-mode: nil; c-basic-offset: 2 -*-
// vi:tw=80:et:ts=2:sts=2
//
// -----------------------------------------------------------------------
//
// This file is part of RLVM, a RealLive virtual machine clone.
//
// -----------------------------------------------------------------------

#ifndef SRC_UTILITIES_SWITCH_TRACE_H_
#define SRC_UTILITIES_SWITCH_TRACE_H_

#include <string>

#if defined(SWITCH) || defined(__SWITCH__)
void SwitchTrace(const std::string& message);
std::string BytesToHex(const void* data, size_t size);
std::string BytesToHex(const std::string& s);
#else
inline void SwitchTrace(const std::string& message) {}
inline std::string BytesToHex(const void* data, size_t size) { return ""; }
inline std::string BytesToHex(const std::string& s) { return ""; }
#endif

#endif  // SRC_UTILITIES_SWITCH_TRACE_H_
