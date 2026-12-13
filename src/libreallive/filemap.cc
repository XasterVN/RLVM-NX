#include "libreallive/filemap.h"
#include <fcntl.h>
#ifndef O_BINARY
const int O_BINARY = 0;
#endif
const HANDLE INVALID_HANDLE_VALUE = -1;

#ifdef SWITCH
#include <cstdio>
#define MAP_FAILED ((void*)-1)
#define PROT_READ 1
#define PROT_WRITE 2
#define MAP_SHARED 1
inline void* mmap(void*, size_t, int, int, int, off_t) { return MAP_FAILED; }
inline int munmap(void*, size_t) { return 0; }
#else
#include <sys/mman.h>
#endif

#include <sys/types.h>
#include <sys/stat.h>
#include <unistd.h>
#include <algorithm>
#include <cerrno>
#include <string>

namespace libreallive {

void Mapping::mclose() {
  if (mem && mapped) {
    munmap(mem, len);
  } else if (mem) {
    delete[] (char*)mem;
  }
  if (fp != INVALID_HANDLE_VALUE)
    close(fp);
}

void Mapping::mopen() {
  struct stat st;
  if (stat(fn_.c_str(), &st) != 0) {
    if (errno != ENOENT)
      throw Error("Could not open file");
    if (mode_ == Read)
      throw Error("File not found");
    if (msz_ == 0)
      throw Error("Cannot create empty file");
    len = msz_;
  } else {
    len = std::max(msz_, st.st_size);
  }
  fp = open(fn_.c_str(), O_BINARY | (mode_ == Read ? O_RDONLY : O_RDWR), 0644);
  if (fp == INVALID_HANDLE_VALUE)
    throw Error("Could not open file");
  mem = mmap(0, len, mode_ == Read ? PROT_READ : PROT_READ | PROT_WRITE, MAP_SHARED, fp, 0);
  if (mem == MAP_FAILED) {
    close(fp);
    fp = INVALID_HANDLE_VALUE;
    if (mode_ != Read) {
      throw Error("Could not map memory");
    } else {
      mapped = false;
      mem = (void*)(new char[len]);
      FILE* fh = fopen(fn_.c_str(), "rb");
      if (fh) {
        fread(mem, 1, len, fh);
        fclose(fh);
      }
    }
  } else {
    mapped = true;
  }
}

Mapping::Mapping(string filename, Mode mode, off_t min_size)
    : fp(INVALID_HANDLE_VALUE), mem(NULL), fn_(filename), mode_(mode), msz_(min_size) {
  mopen();
}

Mapping::~Mapping() { mclose(); }

}  // namespace libreallive
