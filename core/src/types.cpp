#include "wristboard/types.h"

#include <algorithm>
#include <cstring>

namespace wristboard {

uint32_t utf8_next(const std::string& s, size_t& i) {
  if (i >= s.size()) return 0;
  unsigned char c = (unsigned char)s[i];
  uint32_t cp = 0;
  size_t n = 1;
  if (c < 0x80) {
    cp = c;
  } else if ((c >> 5) == 0x06) {
    cp = c & 0x1F;
    n = 2;
  } else if ((c >> 4) == 0x0E) {
    cp = c & 0x0F;
    n = 3;
  } else if ((c >> 3) == 0x1E) {
    cp = c & 0x07;
    n = 4;
  } else {
    cp = 0xFFFD;
  }
  if (i + n > s.size()) n = 1;
  for (size_t k = 1; k < n; ++k) {
    unsigned char cc = (unsigned char)s[i + k];
    if ((cc & 0xC0) != 0x80) {
      n = k;
      break;
    }
    cp = (cp << 6) | (cc & 0x3F);
  }
  i += n;
  return cp;
}

void utf8_append(std::string* out, uint32_t cp) {
  if (cp < 0x80) {
    out->push_back((char)cp);
  } else if (cp < 0x800) {
    out->push_back((char)(0xC0 | (cp >> 6)));
    out->push_back((char)(0x80 | (cp & 0x3F)));
  } else if (cp < 0x10000) {
    out->push_back((char)(0xE0 | (cp >> 12)));
    out->push_back((char)(0x80 | ((cp >> 6) & 0x3F)));
    out->push_back((char)(0x80 | (cp & 0x3F)));
  } else {
    out->push_back((char)(0xF0 | (cp >> 18)));
    out->push_back((char)(0x80 | ((cp >> 12) & 0x3F)));
    out->push_back((char)(0x80 | ((cp >> 6) & 0x3F)));
    out->push_back((char)(0x80 | (cp & 0x3F)));
  }
}

size_t utf8_prev_boundary(const std::string& s, size_t end) {
  if (end == 0) return 0;
  if (end > s.size()) end = s.size();
  --end;
  while (end > 0 && ((unsigned char)s[end] & 0xC0) == 0x80) --end;
  return end;
}

std::string utf8_pop_back(std::string* s, int count) {
  std::string removed;
  while (count-- > 0 && !s->empty()) {
    size_t b = utf8_prev_boundary(*s, s->size());
    std::string ch = s->substr(b);
    s->erase(b);
    removed.insert(0, ch);
  }
  return removed;
}

size_t utf8_length(const std::string& s) {
  size_t i = 0, n = 0;
  while (i < s.size()) {
    utf8_next(s, i);
    ++n;
  }
  return n;
}

std::vector<uint32_t> utf8_codepoints(const std::string& s) {
  std::vector<uint32_t> out;
  size_t i = 0;
  while (i < s.size()) out.push_back(utf8_next(s, i));
  return out;
}

namespace {
struct CasePair {
  uint32_t lower;
  uint32_t upper;
};
// Spanish + common Latin accented pairs used by the keyboard.
const CasePair kCasePairs[] = {
    {0x00E1, 0x00C1},  // á Á
    {0x00E9, 0x00C9},  // é É
    {0x00ED, 0x00CD},  // í Í
    {0x00F3, 0x00D3},  // ó Ó
    {0x00FA, 0x00DA},  // ú Ú
    {0x00FC, 0x00DC},  // ü Ü
    {0x00F1, 0x00D1},  // ñ Ñ
    {0x00E0, 0x00C0}, {0x00E8, 0x00C8}, {0x00EC, 0x00CC}, {0x00F2, 0x00D2},
    {0x00F9, 0x00D9}, {0x00E2, 0x00C2}, {0x00EA, 0x00CA}, {0x00EE, 0x00CE},
    {0x00F4, 0x00D4}, {0x00FB, 0x00DB}, {0x00E7, 0x00C7}, {0x00E4, 0x00C4},
    {0x00EB, 0x00CB}, {0x00EF, 0x00CF}, {0x00F6, 0x00D6}, {0x00FD, 0x00DD},
};
}  // namespace

std::string utf8_lower(std::string s) {
  size_t i = 0;
  while (i < s.size()) {
    size_t start = i;
    uint32_t cp = utf8_next(s, i);
    if (cp >= 'A' && cp <= 'Z') {
      s[start] = (char)(cp - 'A' + 'a');
    } else {
      for (const auto& p : kCasePairs) {
        if (cp == p.upper) {
          std::string enc;
          utf8_append(&enc, p.lower);
          s.replace(start, i - start, enc);
          i = start + enc.size();
          break;
        }
      }
    }
  }
  return s;
}

std::string utf8_upper_first(const std::string& s) {
  size_t i = 0;
  uint32_t cp = utf8_next(s, i);
  if (cp == 0) return s;
  std::string out;
  if (cp >= 'a' && cp <= 'z') {
    utf8_append(&out, cp - 'a' + 'A');
  } else {
    bool found = false;
    for (const auto& p : kCasePairs) {
      if (cp == p.lower) {
        utf8_append(&out, p.upper);
        found = true;
        break;
      }
    }
    if (!found) utf8_append(&out, cp);
  }
  out.append(s.substr(i));
  return out;
}

std::string utf8_upper(std::string s) {
  std::string out;
  size_t i = 0;
  while (i < s.size()) {
    size_t start = i;
    uint32_t cp = utf8_next(s, i);
    if (cp >= 'a' && cp <= 'z') {
      utf8_append(&out, cp - 'a' + 'A');
      continue;
    }
    bool mapped = false;
    for (const auto& p : kCasePairs) {
      if (cp == p.lower) {
        utf8_append(&out, p.upper);
        mapped = true;
        break;
      }
    }
    if (!mapped) out.append(s, start, i - start);
  }
  return out;
}

std::string fold_accents(const std::string& s) {
  std::string out;
  size_t i = 0;
  while (i < s.size()) {
    uint32_t cp = utf8_next(s, i);
    switch (cp) {
      case 0x00E1: case 0x00E0: case 0x00E2: case 0x00E4: cp = 'a'; break;
      case 0x00C1: case 0x00C0: case 0x00C2: case 0x00C4: cp = 'A'; break;
      case 0x00E9: case 0x00E8: case 0x00EA: case 0x00EB: cp = 'e'; break;
      case 0x00C9: case 0x00C8: case 0x00CA: case 0x00CB: cp = 'E'; break;
      case 0x00ED: case 0x00EC: case 0x00EE: case 0x00EF: cp = 'i'; break;
      case 0x00CD: case 0x00CC: case 0x00CE: case 0x00CF: cp = 'I'; break;
      case 0x00F3: case 0x00F2: case 0x00F4: case 0x00F6: cp = 'o'; break;
      case 0x00D3: case 0x00D2: case 0x00D4: case 0x00D6: cp = 'O'; break;
      case 0x00FA: case 0x00F9: case 0x00FB: case 0x00FC: cp = 'u'; break;
      case 0x00DA: case 0x00D9: case 0x00DB: case 0x00DC: cp = 'U'; break;
      case 0x00F1: cp = 'n'; break;
      case 0x00D1: cp = 'N'; break;
      case 0x00E7: cp = 'c'; break;
      case 0x00C7: cp = 'C'; break;
      case 0x00FD: case 0x00FF: cp = 'y'; break;
      default: break;
    }
    utf8_append(&out, cp);
  }
  return out;
}

bool is_word_text(const std::string& s) {
  if (s.empty()) return false;
  size_t i = 0;
  while (i < s.size()) {
    uint32_t cp = utf8_next(s, i);
    bool ok = (cp >= 'a' && cp <= 'z') || (cp >= 'A' && cp <= 'Z') ||
              (cp >= 0x00C0 && cp <= 0x00FF && cp != 0x00D7 && cp != 0x00F7) ||
              cp == '\'';
    if (!ok) return false;
  }
  return true;
}

}  // namespace wristboard
