// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include <gdiplus.h>
#include "Deck.h"

namespace deck {
constexpr int width = 1920, height = 360;
struct Canvas {
    std::vector<uint32_t> pixels = std::vector<uint32_t>(width * height);
    void draw(const Frame &frame, double now, int span, bool background) {
        using namespace Gdiplus;
        std::fill(pixels.begin(), pixels.end(), 0);
        for (int i = 0; i < 2; ++i) {
            const auto &lane = frame[i];
            if (!lane.song || !lane.wave || lane.wave->samples.empty() || now - lane.stamp > 1)
                continue;
            const auto &w = *lane.wave;
            double p = std::clamp(lane.position + lane.rate * std::clamp(now - lane.stamp, -.06, .22), 0.,
                                  w.duration);
            auto *base = pixels.data() + i * 186 * width;
            constexpr uint32_t white = 0xfff6faff, muted = 0xffb6c7d8;
            uint32_t accent = i ? 0xffffab53 : 0xff5ad8ff;
            auto bar = [&](int x, int y, int dx, int dy, uint32_t color) {
                for (int j = y; j < y + dy; ++j)
                    std::fill_n(base + j * width + x, dx, color);
            };
            if (background)
                bar(0, 0, width, 174, 0xd7050b16);
            bar(18, 19, 5, 51, accent);
            bar(350, 145, 125, 4, 0x663b464e);
            bar(350, 145, int(125 * p / w.duration), 4, accent);
            bar(498, 15, 1, 144, 0x663b464e);
            {
                Bitmap bitmap(width, 174, width * 4, PixelFormat32bppPARGB, (BYTE *)base);
                Graphics g(&bitmap);
                g.SetTextRenderingHint(TextRenderingHintAntiAliasGridFit);
                StringFormat format;
                format.SetFormatFlags(StringFormatFlagsNoWrap);
                format.SetTrimming(StringTrimmingEllipsisCharacter);
                auto label = [&](const Text &s, int x, int y, int size, uint32_t color, int limit,
                                 bool bold = true) {
                    Font font(L"Segoe UI", float(size), bold ? FontStyleBold : FontStyleRegular, UnitPixel);
                    SolidBrush brush{Color(color)};
                    g.DrawString(s.c_str(), -1, &font,
                                 RectF(float(x), float(y), float(limit), float(size * 1.55)), &format,
                                 &brush);
                };
                int seconds = int(std::ceil(w.duration - p));
                wchar_t time[32], tempo[32];
                swprintf(time, 32, L"−%02d:%02d", seconds / 60, seconds % 60);
                swprintf(tempo, 32, L"%.2f", lane.tempo);
                label(i ? L"DECK  2" : L"DECK  1", 33, 11, 21, accent, 140);
                label(time, 375, 10, 23, white, 118, false);
                label(lane.song->title, 30, 41, 31, white, 456);
                label(lane.song->artist, 33, 83, 23, muted, 450, false);
                label(lane.tempo ? tempo : L"—", 30, 122, 28, white, 110);
                label(L"BPM", 141, 135, 16, muted, 54);
                label(L"KEY", 204, 135, 16, muted, 46);
                label(lane.currentKey.empty() ? L"—" : lane.currentKey, 249, 125, 25, accent, 100);
            }
            double zoom = 1392. / span;
            bar(516, 87, 1392, 1, 0x80445464);
            auto it = std::lower_bound(w.beats.begin(), w.beats.end(), p - span * .5);
            for (; it != w.beats.end() && *it <= p + span * .5; ++it) {
                int x = 1212 + int(std::round((*it - p) * zoom));
                bar(x, 21, 1, 132, 0x55283442);
                bar(x, 8, 1, 11, 0xffadb7c0);
                bar(x, 155, 1, 11, 0xffadb7c0);
            }
            drawWave(base + 87 * width, width, w, p, zoom);
            bar(1210, 0, 2, 174, white);
            bar(1212, 0, 2, 174, 0xffff405b);
        }
    }
};
} // namespace deck
