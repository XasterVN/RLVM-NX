#include "encodings/western.h"
#include <cstdint>
#include <string>

bool Cp1252::IsItalic(uint16_t ch) const { return (ch > 0x8300 && ch < 0x8900); }
uint16_t GetItalic(uint16_t ch) { return (ch > 0x8700) ? ch + 0x0200 : ch - (ch >= 0x8380 ? 0x8320 : 0x831f); }
uint16_t Italicise(uint16_t ch) {
  if (ch == 0x20 || ch > 0xff) return ch;
  if (ch > 0x8900) return ch - 0x0200;
  return ch + (ch >= 0x60 ? 0x8320 : 0x831f);
}
Cp1252::Cp1252() { NoTransforms = false; }
bool Cp1252::DbcsDelim(char* str) const {
  unsigned char s0 = (unsigned char)str[0], s1 = (unsigned char)str[1];
  return s0 == 0x89 && (s1 == 0x82 or s1 == 0x84 or s1 == 0x91 || s1 == 0x93);
}
uint16_t Cp1252::JisDecode(uint16_t ch) const {
  if (ch <= 0x7f) return ch;
  if (ch >= 0xa1 && ch <= 0xdf) return ch + 0x1f;
  if (ch >= 0x8980 && ch <= 0x89bf) return ch & 0xff;
  if (ch == 0x89c0) return 0xff;
  if (IsItalic(ch)) return JisDecode(GetItalic(ch));
  return 0;
}
uint16_t JisEncode(uint16_t ch) {
  if (ch <= 0x7f) return ch;
  if (ch >= 0x80 && ch <= 0xbf) return ch | 0x8900;
  if (ch >= 0xc0 && ch <= 0xfe) return ch - 0x1f;
  if (ch == 0xff) return 0x89c0;
  return 0;
}
void Cp1252::JisEncodeString(const char* src, char* buf, size_t buflen) const {
  while (*src && buflen--) {
    unsigned int ch = JisEncode((unsigned char)*src);
    if (ch <= 0xff) *buf++ = ch;
    else { *buf++ = (ch >> 8) & 0xff; *buf++ = ch & 0xff; }
    ++src;
  }
}
uint16_t Cp1252::Convert(uint16_t ch) const {
  if (ch >= 0xC0 && ch <= 0xFF) return 0x0410 + (ch - 0xC0);
  if (ch == 0xA8) return 0x0401;
  if (ch == 0xB8) return 0x0451;
  if (ch == 0xAB) return 0x00AB;
  if (ch == 0xBB) return 0x00BB;
  if (ch == 0x96) return 0x2013;
  if (ch == 0x97) return 0x2014;
  if (ch == 0x85) return 0x2026;
  return ch;
}
std::wstring Cp1252::ConvertString(const std::string& in_string) const {
  std::wstring rv;
  rv.reserve(in_string.size());
  const unsigned char* s = (const unsigned char*)in_string.c_str();
  while (*s) rv += Convert(*s++);
  return rv;
}
