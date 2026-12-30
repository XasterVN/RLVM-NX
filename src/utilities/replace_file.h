#ifndef SRC_UTILITIES_REPLACE_FILE_H_
#define SRC_UTILITIES_REPLACE_FILE_H_

#include <cstdio>
#include <string>

// Moves `from` over `to`. Horizon refuses to rename onto an existing file, so
// the old file is removed and the rename is tried again.
inline bool ReplaceFile(const std::string& from, const std::string& to) {
  if (std::rename(from.c_str(), to.c_str()) == 0) return true;
  std::remove(to.c_str());
  return std::rename(from.c_str(), to.c_str()) == 0;
}

#endif  // SRC_UTILITIES_REPLACE_FILE_H_
