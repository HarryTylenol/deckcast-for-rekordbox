// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include "../Waveform.h"
#include <array>
#include <cwctype>
#include <memory>
#include <string>
#include <unordered_map>

namespace deck {
using Text = std::wstring;
inline Text trim(Text s) {
    auto first = s.find_first_not_of(L" \r\n\t");
    if (first == Text::npos)
        return {};
    return s.substr(first, s.find_last_not_of(L" \r\n\t") - first + 1);
}
inline Text norm(Text s) {
    s = trim(s);
    for (auto &c : s)
        c = std::towlower(c);
    return s;
}
inline bool digits(const Text &s) { return !s.empty() && s.find_first_not_of(L"0123456789") == Text::npos; }
inline double number(Text s) {
    s = trim(s);
    std::replace(s.begin(), s.end(), L',', L'.');
    if (s.empty() || s.size() > 12)
        return NAN;
    auto dot = s.find(L'.');
    if (dot == Text::npos)
        return digits(s) ? std::wcstod(s.c_str(), nullptr) : NAN;
    auto frac = s.substr(dot + 1);
    if (!digits(s.substr(0, dot)) || !digits(frac))
        return NAN;
    return std::wcstol(s.c_str(), nullptr, 10) +
           std::wcstod(frac.c_str(), nullptr) / std::pow(10., frac.size());
}
inline double bpm(Text s) {
    if (s.size() >= 3 && s.substr(s.size() - 3) == L"BPM")
        s.resize(s.size() - 3);
    double n = number(s);
    return n >= 35 && n <= 350 ? n : 0;
}
inline double clockSeconds(Text s, bool &remaining) {
    s = trim(s);
    remaining = !s.empty() && (s.front() == L'-' || s.front() == L'−');
    if (remaining || (!s.empty() && s.front() == L'+'))
        s.erase(0, 1);
    auto pos = s.find(L':');
    if (pos > 3 || !digits(s.substr(0, pos)))
        return NAN;
    double sec = number(s.substr(pos + 1));
    return sec < 60 ? 60 * number(s.substr(0, pos)) + sec : NAN;
}
inline bool key(const Text &s) {
    if (s.empty() || s.size() > 4)
        return false;
    if ((s.back() == L'A' || s.back() == L'B') && digits(s.substr(0, s.size() - 1))) {
        int n = std::wcstol(s.c_str(), nullptr, 10);
        return n > 0 && n <= 12;
    }
    if (s[0] < L'A' || s[0] > L'G')
        return false;
    size_t n = s.size() - (s.back() == L'm');
    return n == 1 || (n == 2 && Text(L"#b♯♭").find(s[1]) != Text::npos);
}
struct Label {
    Text text;
    int x, y, width, height;
    bool edit = false, button = false;
};
struct Track {
    Text title, artist, originalKey, path;
    double originalBpm = 0;
};
using Song = std::shared_ptr<Track>;
using Index = std::unordered_map<Text, Song>;
inline void alias(Index &index, Text name, Song song) {
    name = norm(name);
    if (name.empty())
        return;
    auto [it, created] = index.emplace(name, song);
    if (!created && it->second && it->second->path != song->path)
        it->second.reset();
}
struct Binding {
    int title = -1, time = -1, frac = -1, tempo = -1, original = -1, currentKey = -1;
    Song song;
};
inline Binding bindDeck(const std::vector<Label> &labels, const Index &index) {
    Binding b;
    int best = -10000;
    for (int i = 0; i < (int)labels.size(); ++i) {
        const auto &t = labels[i];
        if (t.button || t.edit)
            continue;
        auto it = index.find(norm(t.text));
        if (it == index.end() || !it->second)
            continue;
        for (int j = 0; j < (int)labels.size(); ++j) {
            auto &c = labels[j];
            bool rem;
            if (c.x <= t.x || c.y < t.y - 18 || c.y > t.y + 70 || !std::isfinite(clockSeconds(c.text, rem)))
                continue;
            int frac = -1;
            if (c.text.find_first_of(L".,") == Text::npos) {
                for (int k = 0; k < (int)labels.size(); ++k) {
                    auto &f = labels[k];
                    int gap = f.x - c.x - c.width;
                    if (gap >= -9 && gap < 24 && std::abs(f.y - c.y) < 16 && f.text.size() > 1 &&
                        (f.text[0] == L'.' || f.text[0] == L',') && digits(f.text.substr(1))) {
                        frac = k;
                        break;
                    }
                }
                if (frac < 0)
                    continue;
            }
            int score = (rem ? 0 : 100) + t.height + c.height - std::abs(c.y - t.y);
            if (score > best) {
                best = score;
                b.title = i;
                b.time = j;
                b.frac = frac;
                b.song = it->second;
            }
        }
    }
    if (!b.song)
        return b;
    auto &clock = labels[b.time];
    for (int i = 0; i < (int)labels.size(); ++i) {
        auto &v = labels[i];
        if (v.edit && bpm(v.text)) {
            if (b.tempo < 0 || std::abs(v.y - clock.y) < std::abs(labels[b.tempo].y - clock.y))
                b.tempo = i;
            continue;
        }
        if (std::abs(v.y - clock.y) > 45 || i == b.title)
            continue;
        if (!v.button && bpm(v.text) && v.text.find_first_of(L".,") != Text::npos)
            b.original = i;
        if (key(v.text) && (v.button || b.currentKey < 0))
            b.currentKey = i;
    }
    if (b.tempo < 0)
        b.tempo = b.original;
    return b;
}
struct Lane {
    Song song;
    std::shared_ptr<const Wave> wave;
    Text currentKey;
    double position = 0, stamp = 0, rate = 0, tempo = 0;
};
using Frame = std::array<Lane, 2>;
} // namespace deck
