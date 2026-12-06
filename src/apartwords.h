// Who said which words, when the words come from one place (the live transcription, with a time for
// each word) and the voices from another (this PC's speaker separation: who talked from when to when).
#pragma once
#include <cmath>
#include <string>
#include <vector>

#include "emotion.h"
#include "hear.h"

// Each word goes to whoever was talking at its middle (or nearest to it); spaces and words without a
// time stay with the word before. Empty when no word has a time: then nothing can be said about who.
inline std::vector<HearTurn> whoSaidWhat(const std::vector<HeardToken>& words, const std::vector<HearTurn>& spans) {
    std::vector<HearTurn> turns;
    bool timed = false;
    for (const HeardToken& w : words) timed = timed || (w.kind != kTokSpace && w.start >= 0 && w.end >= w.start);
    if (!timed || spans.empty()) return turns;
    int who = spans[0].speaker;
    for (const HeardToken& w : words) {
        if (w.kind != kTokSpace && w.start >= 0 && w.end >= w.start) {
            const float mid = (w.start + w.end) * 0.5f;
            float best = 1e9f;
            for (const HearTurn& s : spans) {
                const float d = mid < s.start ? s.start - mid : mid > s.end ? mid - s.end : 0.f;
                if (d < best) { best = d; who = s.speaker; }
            }
        }
        if (turns.empty() || (turns.back().speaker != who && w.kind != kTokSpace)) {
            HearTurn t;
            t.speaker = who;
            t.start = t.end = w.start >= 0 ? w.start : (turns.empty() ? 0.f : turns.back().end);
            turns.push_back(t);
        }
        turns.back().text += w.text;
        if (w.end >= 0) turns.back().end = w.end;
    }
    for (HearTurn& t : turns) {
        const size_t a = t.text.find_first_not_of(" \t"), b = t.text.find_last_not_of(" \t");
        t.text = a == std::string::npos ? std::string() : t.text.substr(a, b - a + 1);
    }
    return turns;
}
