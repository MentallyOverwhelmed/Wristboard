#include "wristboard/dictionary.h"

#include <algorithm>
#include <cstdint>
#include <utility>

namespace wristboard {

namespace {

const char* const kEnglishWords[] = {
#include "words_en.inc"
};

const char* const kSpanishWords[] = {
#include "words_es.inc"
};

struct BigramPair {
  const char* prev;
  const char* next;
};

// Curated high-value bigrams for next-word prediction.
const BigramPair kEnglishBigrams[] = {
    {"i", "am"},        {"i", "love"},     {"i", "need"},     {"i", "want"},
    {"i", "will"},      {"i", "have"},     {"i", "know"},     {"i", "think"},
    {"i", "can"},       {"i", "don't"},    {"you", "are"},    {"you", "can"},
    {"you", "want"},    {"how", "are"},    {"thank", "you"},  {"see", "you"},
    {"good", "morning"},{"good", "night"}, {"on", "my"},      {"on", "the"},
    {"in", "the"},      {"to", "the"},     {"of", "the"},     {"it", "is"},
    {"do", "you"},      {"are", "you"},    {"what", "is"},    {"what", "are"},
    {"can", "you"},     {"let", "me"},     {"let", "us"},     {"no", "problem"},
    {"no", "thanks"},   {"yes", "please"}, {"call", "me"},    {"text", "me"},
    {"all", "right"},   {"i'm", "sorry"},  {"i'm", "fine"},   {"i'm", "good"},
    {"be", "right"},    {"right", "now"},  {"love", "you"},   {"miss", "you"},
    {"good", "luck"},   {"have", "fun"},   {"be", "there"},   {"got", "it"},
    {"at", "home"},     {"at", "work"},    {"this", "is"},    {"that", "is"},
    {"the", "best"},    {"the", "first"},  {"the", "same"},   {"the", "world"},
    {"a", "lot"},       {"a", "good"},     {"a", "new"},      {"and", "then"},
};

const BigramPair kSpanishBigrams[] = {
    {"por", "favor"},      {"por", "qué"},       {"por", "supuesto"}, {"qué", "tal"},
    {"cómo", "estás"},     {"buenos", "días"},   {"buenas", "noches"},{"buenas", "tardes"},
    {"te", "quiero"},      {"lo", "siento"},     {"no", "sé"},        {"yo", "soy"},
    {"yo", "tengo"},       {"yo", "voy"},        {"para", "ti"},      {"en", "el"},
    {"de", "la"},          {"de", "que"},        {"a", "la"},         {"que", "tal"},
    {"todo", "bien"},      {"muy", "bien"},      {"muchas", "gracias"},{"nos", "vemos"},
    {"hasta", "luego"},    {"hasta", "mañana"},  {"qué", "haces"},    {"dónde", "estás"},
    {"estoy", "bien"},     {"te", "llamo"},      {"me", "llamo"},     {"me", "gusta"},
    {"puedes", "venir"},   {"voy", "a"},         {"tengo", "que"},    {"quiero", "ir"},
    {"a", "ver"},          {"de", "nada"},       {"sin", "problema"}, {"con", "permiso"},
    {"buen", "día"},       {"buena", "suerte"},  {"feliz", "cumpleaños"},{"feliz", "año"},
};

bool is_digit_or_symbol_token(const std::string& s) {
  if (s.empty()) return false;
  for (unsigned char c : s) {
    if (c >= 0x80) return false;  // emoji / non-Latin
    if (!(c == ' ' || c == ',' || c == '.' || c == '?' || c == '!' || c == '-' ||
          c == ':' || c == ';' || c == '\'' || (c >= '0' && c <= '9'))) {
      return false;
    }
  }
  return true;
}

}  // namespace

Dictionary::Dictionary(Language language) : language_(language) {
  const char* const* begin = language == Language::Spanish ? std::begin(kSpanishWords) : std::begin(kEnglishWords);
  const char* const* end = language == Language::Spanish ? std::end(kSpanishWords) : std::end(kEnglishWords);
  for (const char* const* p = begin; p != end; ++p) {
    words_.push_back(*p);
  }
  folded_.reserve(words_.size());
  rank_.reserve(words_.size() * 2);
  for (size_t i = 0; i < words_.size(); ++i) {
    folded_.push_back(fold_accents(words_[i]));
    rank_.emplace(folded_.back(), (int)i);
  }

  const BigramPair* bbegin = language == Language::Spanish ? std::begin(kSpanishBigrams) : std::begin(kEnglishBigrams);
  const BigramPair* bend = language == Language::Spanish ? std::end(kSpanishBigrams) : std::end(kEnglishBigrams);
  for (const BigramPair* p = bbegin; p != bend; ++p) {
    bigrams_[normalize_key(p->prev)].push_back(p->next);
  }
}

std::string Dictionary::normalize_key(const std::string& s) {
  return fold_accents(utf8_lower(s));
}

bool Dictionary::is_known_token(const std::string& word) {
  return is_digit_or_symbol_token(word);
}

int Dictionary::edit_distance(const std::string& a, const std::string& b, int max_dist) const {
  // Damerau-Levenshtein (optimal string alignment) over codepoints.
  std::vector<uint32_t> ca = utf8_codepoints(a);
  std::vector<uint32_t> cb = utf8_codepoints(b);
  int n = (int)ca.size();
  int m = (int)cb.size();
  if (std::abs(n - m) > max_dist) return max_dist + 1;
  std::vector<int> prev2(m + 1, 0), prev(m + 1, 0), cur(m + 1, 0);
  for (int j = 0; j <= m; ++j) prev[j] = j;
  for (int i = 1; i <= n; ++i) {
    cur[0] = i;
    int row_min = cur[0];
    for (int j = 1; j <= m; ++j) {
      int cost = ca[i - 1] == cb[j - 1] ? 0 : 1;
      int v = std::min(std::min(prev[j] + 1, cur[j - 1] + 1), prev[j - 1] + cost);
      if (i > 1 && j > 1 && ca[i - 1] == cb[j - 2] && ca[i - 2] == cb[j - 1]) {
        v = std::min(v, prev2[j - 2] + 1);
      }
      cur[j] = v;
      if (v < row_min) row_min = v;
    }
    if (row_min > max_dist) return max_dist + 1;
    prev2.swap(prev);
    prev.swap(cur);
  }
  return prev[m];
}

std::vector<std::string> Dictionary::suggestions(const std::string& prefix, int max_count) const {
  std::vector<std::string> out;
  if (prefix.empty() || max_count <= 0) return out;
  std::string key = normalize_key(prefix);

  // User-learned words first.
  for (const auto& w : learned_words_) {
    if ((int)out.size() >= max_count) return out;
    std::string fw = normalize_key(w);
    if (fw.compare(0, key.size(), key) == 0 && fw != key) out.push_back(w);
  }

  // Dictionary words in frequency order.
  std::string typed_lower = utf8_lower(prefix);
  for (size_t i = 0; i < words_.size() && (int)out.size() < max_count; ++i) {
    const std::string& fw = folded_[i];
    if (fw.size() < key.size()) continue;
    if (fw.compare(0, key.size(), key) != 0) continue;
    // Skip exact duplicate of what the user typed (no value in suggesting it).
    // Accented variants ("qué" for "que") are kept: their raw spelling differs.
    if (words_[i] == typed_lower) continue;
    if (std::find(out.begin(), out.end(), words_[i]) != out.end()) continue;
    out.push_back(words_[i]);
  }
  return out;
}

bool Dictionary::contains(const std::string& word) const {
  if (word.empty()) return false;
  if (is_known_token(word)) return true;
  std::string key = normalize_key(word);
  if (rank_.find(key) != rank_.end()) return true;
  for (const auto& w : learned_words_) {
    if (normalize_key(w) == key) return true;
  }
  return false;
}

std::string Dictionary::autocorrect(const std::string& word) const {
  if (word.size() < 3) return "";
  if (contains(word)) return "";
  size_t len = utf8_length(word);
  if (len < 3 || len > 14) return "";
  std::string key = normalize_key(word);

  int best_dist = 3;
  int best_rank = 1 << 30;
  std::string best;
  for (size_t i = 0; i < folded_.size(); ++i) {
    const std::string& cand = folded_[i];
    size_t clen = utf8_length(cand);
    if (clen + 2 < len || clen > len + 2) continue;
    // First-character mismatch is almost never a typo for len >= 4.
    if (len >= 4 && cand[0] != key[0]) continue;
    int max_allowed = (len >= 6 && std::abs((int)clen - (int)len) <= 1) ? 2 : 1;
    int d = edit_distance(key, cand, max_allowed);
    if (d > max_allowed) continue;
    if (d < best_dist || (d == best_dist && (int)i < best_rank)) {
      best_dist = d;
      best_rank = (int)i;
      best = words_[i];
    }
  }
  if (best.empty()) return "";
  // Single-character words in the list ("a", "i", "y", "o", "e", "u") should not be
  // produced by correcting a longer typo.
  if (utf8_length(best) <= 1) return "";
  return best;
}

int Dictionary::rank_of(const std::string& word) const {
  auto it = rank_.find(normalize_key(word));
  return it == rank_.end() ? -1 : it->second;
}

std::vector<std::string> Dictionary::next_words(const std::string& previous, int max_count) const {
  std::vector<std::string> out;
  if (previous.empty() || max_count <= 0) return out;
  auto it = bigrams_.find(normalize_key(previous));
  if (it != bigrams_.end()) {
    for (const auto& w : it->second) {
      if ((int)out.size() >= max_count) break;
      if (std::find(out.begin(), out.end(), w) == out.end()) out.push_back(w);
    }
  }
  return out;
}

void Dictionary::learn_word(const std::string& word) {
  if (word.empty() || word.size() > 64) return;
  if (!is_word_text(word)) return;
  std::string key = normalize_key(word);
  for (const auto& w : learned_words_) {
    if (normalize_key(w) == key) return;
  }
  if (learned_words_.size() >= 200) learned_words_.erase(learned_words_.begin());
  learned_words_.push_back(utf8_lower(word));
  if (rank_.find(key) == rank_.end()) rank_.emplace(key, (int)words_.size());
}

void Dictionary::learn_bigram(const std::string& previous, const std::string& next) {
  if (previous.empty() || next.empty()) return;
  if (!is_word_text(previous) || !is_word_text(next)) return;
  auto& list = bigrams_[normalize_key(previous)];
  if (std::find(list.begin(), list.end(), next) != list.end()) return;
  if (list.size() >= 16) list.erase(list.begin());
  list.insert(list.begin(), next);
}

}  // namespace wristboard
