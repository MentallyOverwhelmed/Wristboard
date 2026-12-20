#include "wristboard/glide.h"

#include <algorithm>
#include <cmath>

#include "wristboard/layout.h"

namespace wristboard {

namespace {
constexpr double kInf = 1e9;
constexpr int kSamples = 160;
constexpr int kLetterSlots = 27;  // a-z plus slot 26 for Spanish ñ
constexpr int kNySlot = 26;

double dist2(double ax, double ay, double bx, double by) {
  double dx = ax - bx, dy = ay - by;
  return dx * dx + dy * dy;
}
}  // namespace

GlideDecoder::GlideDecoder(const Dictionary& dictionary, Language language)
    : dictionary_(dictionary), language_(language) {
  build_centers();
}

void GlideDecoder::build_centers() {
  LayoutInput in;
  in.page = Page::Letters;
  in.language = language_;
  in.shift = false;
  auto keys = build_layout(in);
  for (const auto& k : keys) {
    if (k.kind != KeyKind::Letter || k.lower.empty()) continue;
    if (k.lower == "\xC3\xB1" || k.lower == "\xC3\x91") {  // ñ / Ñ
      centers_[kNySlot] = Center{k.rect.cx(), k.rect.cy()};
      continue;
    }
    uint32_t cp = (unsigned char)k.lower[0];
    if (cp >= 'a' && cp <= 'z') {
      centers_[cp - 'a'] = Center{k.rect.cx(), k.rect.cy()};
    }
  }
}

int GlideDecoder::center_index(uint32_t cp) const {
  if (cp >= 'A' && cp <= 'Z') cp = cp - 'A' + 'a';
  if (cp == 0x00D1 || cp == 0x00F1) {  // ñ / Ñ
    if (centers_[kNySlot].x == 0.0 && centers_[kNySlot].y == 0.0) return -1;
    return kNySlot;
  }
  if (cp >= 0x00C0 && cp <= 0x00FF) {
    switch (cp) {
      case 0x00C1: case 0x00E1: case 0x00C0: case 0x00E0: case 0x00C2: case 0x00E2:
      case 0x00C4: case 0x00E4: cp = 'a'; break;
      case 0x00C9: case 0x00E9: case 0x00C8: case 0x00E8: case 0x00CA: case 0x00EA:
      case 0x00CB: case 0x00EB: cp = 'e'; break;
      case 0x00CD: case 0x00ED: case 0x00CC: case 0x00EC: case 0x00CE: case 0x00EE:
      case 0x00CF: case 0x00EF: cp = 'i'; break;
      case 0x00D3: case 0x00F3: case 0x00D2: case 0x00F2: case 0x00D4: case 0x00F4:
      case 0x00D6: case 0x00F6: cp = 'o'; break;
      case 0x00DA: case 0x00FA: case 0x00D9: case 0x00F9: case 0x00DB: case 0x00FB:
      case 0x00DC: case 0x00FC: cp = 'u'; break;
      case 0x00C7: case 0x00E7: cp = 'c'; break;
      case 0x00DD: case 0x00FD: case 0x00FF: cp = 'y'; break;
      default: return -1;
    }
  }
  if (cp < 'a' || cp > 'z') return -1;
  const Center& c = centers_[cp - 'a'];
  if (c.x == 0.0 && c.y == 0.0) return -1;
  return (int)(cp - 'a');
}

double GlideDecoder::path_length(const std::vector<Point>& path) {
  double total = 0.0;
  for (size_t i = 1; i < path.size(); ++i) {
    total += std::sqrt(dist2(path[i - 1].x, path[i - 1].y, path[i].x, path[i].y));
  }
  return total;
}

bool GlideDecoder::is_glide_path(const std::vector<Point>& path) {
  if (path.size() < 2) return false;
  if (path_length(path) < 48.0) return false;
  double dx = path.back().x - path.front().x;
  double dy = path.back().y - path.front().y;
  return std::sqrt(dx * dx + dy * dy) > 12.0 || path.size() >= 4;
}

std::vector<Point> GlideDecoder::resample(const std::vector<Point>& path, int count) const {
  std::vector<Point> out;
  if (path.empty() || count <= 0) return out;
  if (path.size() == 1) {
    out.assign(count, path[0]);
    return out;
  }
  double total = path_length(path);
  if (total <= 1e-6) {
    out.assign(count, path[0]);
    return out;
  }
  out.push_back(path.front());
  double step = total / (double)(count - 1);
  double target = step;
  double acc = 0.0;
  for (size_t i = 1; i < path.size() && (int)out.size() < count; ++i) {
    double seg = std::sqrt(dist2(path[i - 1].x, path[i - 1].y, path[i].x, path[i].y));
    if (seg <= 1e-9) continue;
    while (acc + seg >= target && (int)out.size() < count) {
      double t = (target - acc) / seg;
      out.push_back(Point{path[i - 1].x + (path[i].x - path[i - 1].x) * t,
                          path[i - 1].y + (path[i].y - path[i - 1].y) * t});
      target += step;
    }
    acc += seg;
  }
  while ((int)out.size() < count) out.push_back(path.back());
  return out;
}

std::vector<GlideCandidate> GlideDecoder::decode(const std::vector<Point>& path,
                                                 int max_results) const {
  std::vector<GlideCandidate> results;
  if (!is_glide_path(path) || max_results <= 0) return results;

  std::vector<Point> samples = resample(path, kSamples);
  const Point start = samples.front();
  const Point end = samples.back();

  // Distances between every path sample and every letter key center.
  double pt_to_letter[kSamples][kLetterSlots];
  double letter_min[kLetterSlots];
  for (int c = 0; c < kLetterSlots; ++c) letter_min[c] = kInf;
  for (int s = 0; s < kSamples; ++s) {
    for (int c = 0; c < kLetterSlots; ++c) {
      const Center& ctr = centers_[c];
      double d = (ctr.x == 0.0 && ctr.y == 0.0)
                     ? 1e6
                     : std::sqrt(dist2(samples[s].x, samples[s].y, ctr.x, ctr.y));
      pt_to_letter[s][c] = d;
      if (d < letter_min[c]) letter_min[c] = d;
    }
  }

  // Turning points of the swipe: places where the finger changed direction
  // (including the two endpoints). A real glide turns on the letters of the
  // word, so candidates whose letters sit on the turns score much better.
  // The direction window spans roughly 2.5% of the path on each side.
  const int turn_win = 4;
  std::vector<int> turns;
  turns.push_back(0);
  for (int s = turn_win; s + turn_win < kSamples; ++s) {
    double ax = samples[s].x - samples[s - turn_win].x;
    double ay = samples[s].y - samples[s - turn_win].y;
    double bx = samples[s + turn_win].x - samples[s].x;
    double by = samples[s + turn_win].y - samples[s].y;
    double la = std::sqrt(ax * ax + ay * ay);
    double lb = std::sqrt(bx * bx + by * by);
    if (la < 1e-6 || lb < 1e-6) continue;
    double dot = (ax * bx + ay * by) / (la * lb);
    if (dot < 0.45) {
      int last = turns.back();
      if (std::sqrt(dist2(samples[last].x, samples[last].y, samples[s].x, samples[s].y)) > 14.0) {
        turns.push_back(s);
      }
    }
  }
  if (turns.back() != kSamples - 1) turns.push_back(kSamples - 1);

  for (const std::string& word : dictionary_.words()) {
    size_t len = utf8_length(word);
    if (len < 2 || len > 12) continue;

    int seq[16];
    int seq_len = 0;
    bool ok = true;
    size_t i = 0;
    while (i < word.size()) {
      uint32_t cp = utf8_next(word, i);
      int idx = center_index(cp);
      if (idx < 0) {
        ok = false;
        break;
      }
      if (seq_len < 16) seq[seq_len++] = idx;
    }
    if (!ok || seq_len == 0) continue;

    const Center& first_c = centers_[seq[0]];
    const Center& last_c = centers_[seq[seq_len - 1]];
    double start_d = std::sqrt(dist2(start.x, start.y, first_c.x, first_c.y));
    double end_d = std::sqrt(dist2(end.x, end.y, last_c.x, last_c.y));
    // Endpoint gate: first and last letters must be near the ends of the swipe.
    if (start_d > 58.0 || end_d > 58.0) continue;

    // 1) Coverage: every letter key of the word must be touched by the path.
    double letter_cost = 0.0;
    for (int k = 0; k < seq_len; ++k) {
      double w = (k == 0 || k + 1 == seq_len) ? 1.25 : 1.0;
      letter_cost += letter_min[seq[k]] * w;
    }
    letter_cost /= (double)seq_len;

    // 2) Order: greedily match each letter to the earliest path sample at or
    // after the previous match. Out-of-order visits therefore cost distance.
    double order_cost = 0.0;
    int cursor = 0;
    for (int k = 0; k < seq_len; ++k) {
      int letter = seq[k];
      int found = -1;
      double found_d = kInf;
      // Earliest pass within reach of the letter key, refined to the closest
      // approach so corners line up with the letter center.
      for (int s = cursor; s < kSamples; ++s) {
        double d = pt_to_letter[s][letter];
        if (d <= 26.0) {
          found = s;
          found_d = d;
          for (int q = s + 1; q < kSamples && q < s + 18; ++q) {
            double dq = pt_to_letter[q][letter];
            if (dq < found_d) {
              found_d = dq;
              found = q;
            } else if (dq > found_d + 1.5) {
              break;  // moving away from the key again
            }
          }
          break;
        }
      }
      if (found >= 0) {
        order_cost += found_d;
        cursor = found;  // repeats may reuse the same sample
      } else {
        // Letter was never visited in order: charge the closest remaining sample.
        double best_d = kInf;
        for (int s = cursor; s < kSamples; ++s) {
          double d = pt_to_letter[s][letter];
          if (d < best_d) best_d = d;
        }
        order_cost += std::min(best_d, 180.0);
      }
    }
    order_cost /= (double)seq_len;

    // 3) Turns: direction changes must happen on letters of the word.
    double turn_cost = 0.0;
    for (int s : turns) {
      double best = kInf;
      for (int k = 0; k < seq_len; ++k) {
        double d = pt_to_letter[s][seq[k]];
        if (d < best) best = d;
      }
      turn_cost += best;
    }
    turn_cost /= (double)turns.size();

    double score = letter_cost + 0.8 * order_cost + 1.2 * turn_cost;

    int rank = dictionary_.rank_of(word);
    if (rank >= 0) score += std::min(rank, 1500) * 0.004;

    results.push_back(GlideCandidate{word, score});
  }

  std::sort(results.begin(), results.end(), [](const GlideCandidate& a, const GlideCandidate& b) {
    if (a.score != b.score) return a.score < b.score;
    return a.word < b.word;
  });
  if ((int)results.size() > max_results) results.resize(max_results);
  return results;
}

std::string GlideDecoder::best_word(const std::vector<Point>& path) const {
  auto ranked = decode(path, 2);
  if (ranked.empty()) return "";
  // Confidence gate: reject paths that do not clearly match any word.
  if (ranked[0].score > 12.0) return "";
  if (ranked.size() > 1 && ranked[0].score > 5.0 &&
      ranked[1].score - ranked[0].score < 1.0) {
    return "";
  }
  return ranked[0].word;
}

}  // namespace wristboard
