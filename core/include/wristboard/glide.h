// Wristboard glide (swipe) typing decoder.
// Scores every dictionary word against the touch path using the letter key
// centers, then picks the best match.
#pragma once

#include <string>
#include <vector>

#include "wristboard/dictionary.h"
#include "wristboard/types.h"

namespace wristboard {

struct Point {
  double x = 0.0;
  double y = 0.0;
};

struct GlideCandidate {
  std::string word;
  double score = 1e9;  // lower is better
};

class GlideDecoder {
 public:
  GlideDecoder(const Dictionary& dictionary, Language language);

  // Ranked candidates for a touch path (best first). Returns an empty vector
  // when the path is too short or nothing plausible matches.
  std::vector<GlideCandidate> decode(const std::vector<Point>& path, int max_results = 4) const;

  // Best word or "" when there is no confident match.
  std::string best_word(const std::vector<Point>& path) const;

  // True when the sampled path is long enough to be treated as a glide.
  static bool is_glide_path(const std::vector<Point>& path);
  static double path_length(const std::vector<Point>& path);

 private:
  struct Center {
    double x = 0.0, y = 0.0;
  };
  const Dictionary& dictionary_;
  Language language_;
  Center centers_[64] = {};  // indexed by folded ASCII letter (a-z)

  void build_centers();
  int center_index(uint32_t codepoint) const;
  std::vector<Point> resample(const std::vector<Point>& path, int count) const;
};

}  // namespace wristboard
