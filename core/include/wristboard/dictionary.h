// Wristboard dictionaries: frequency-ordered word lists, prefix suggestions,
// autocorrect (Damerau-Levenshtein), next-word bigrams and user-learned words.
#pragma once

#include <string>
#include <unordered_map>
#include <vector>

#include "wristboard/types.h"

namespace wristboard {

class Dictionary {
 public:
  explicit Dictionary(Language language);

  Language language() const { return language_; }

  // Frequency-ordered words starting with `prefix`. Accent-insensitive for
  // Spanish ("que" suggests "que" before "qué"). `prefix` may be empty, in
  // which case an empty list is returned. Up to `max_count` results.
  std::vector<std::string> suggestions(const std::string& prefix, int max_count) const;

  // True if `word` is a known dictionary word (case/accent-insensitive),
  // a learned word, or an accepted short token (numbers, emoji).
  bool contains(const std::string& word) const;

  // Best correction for a misspelled word, or "" when the word is already
  // known or no close candidate exists. Returned word keeps dictionary
  // spelling (including Spanish accents); the caller applies capitalization.
  std::string autocorrect(const std::string& word) const;

  // Words that commonly follow `previous` (curated + learned bigrams).
  std::vector<std::string> next_words(const std::string& previous, int max_count) const;

  // Learned user words are suggested before dictionary words.
  void learn_word(const std::string& word);
  void learn_bigram(const std::string& previous, const std::string& next);

  // Frequency rank (0 = most common), or -1 when unknown.
  int rank_of(const std::string& word) const;

  // Total dictionary entries (excluding learned words).
  size_t size() const { return words_.size(); }
  const std::vector<std::string>& words() const { return words_; }

 private:
  Language language_;
  std::vector<std::string> words_;       // frequency order, lowercase
  std::vector<std::string> folded_;      // fold_accents(words_[i])
  std::unordered_map<std::string, int> rank_;  // folded word -> index
  std::vector<std::string> learned_words_;
  std::unordered_map<std::string, std::vector<std::string>> bigrams_;

  int edit_distance(const std::string& a, const std::string& b, int max_dist) const;
  static std::string normalize_key(const std::string& s);
  static bool is_known_token(const std::string& word);
};

}  // namespace wristboard
