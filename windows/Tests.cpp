// SPDX-License-Identifier: GPL-2.0-or-later
#ifdef _WIN32
#define _WIN32_WINNT 0x0a00
#endif
#include "Deck.h"
#include <cassert>
#include <cstdio>
#ifdef _WIN32
#define NOMINMAX
#include <windows.h>
#include "Reader.h"
#include "Painter.h"
#endif
using namespace deck;

static void put(std::vector<uint8_t> &b, int i, unsigned value) {
    for (int n = 3; n >= 0; --n) {
        b[i + n] = value & 255;
        value >>= 8;
    }
}
int main() {
    bool rem;
    assert(clockSeconds(L"−03:09.1", rem) == 189.1 && rem);
    assert(clockSeconds(L"00:17,6", rem) == 17.6 && !rem);
    assert(!std::isfinite(clockSeconds(L"00:63", rem)));
    assert(bpm(L" 161,80") == 161.8 && !bpm(L"12A"));
    assert(key(L"E") && key(L"F#m") && key(L"12A") && !key(L"13B"));
    Index index;
    auto song = std::make_shared<Track>();
    song->path = L"unique";
    song->title = L"Night Transit";
    alias(index, song->title, song);
    std::vector<Label> labels = {{L"Night Transit", 10, 20, 200, 24},
                                 {L"160.00", 300, 20, 60, 18},
                                 {L"-03:09", 450, 25, 50, 18},
                                 {L".1", 500, 25, 10, 18},
                                 {L"00:17", 520, 25, 50, 18},
                                 {L".6", 570, 25, 10, 18},
                                 {L"Fm", 410, 20, 28, 20},
                                 {L"E", 600, 25, 22, 20, false, true},
                                 {L"161.80", 430, 180, 62, 24, true},
                                 {L"01:20", 24, 280, 40, 12}};
    auto b = bindDeck(labels, index);
    assert(b.song == song && b.time == 4 && b.frac == 5 && b.original == 1 && b.tempo == 8 &&
           b.currentKey == 7);
    labels.resize(4);
    assert(bindDeck(labels, index).time == 2);
    alias(index, L"night transit", std::make_shared<Track>());
    assert(!bindDeck(labels, index).song);
    Cursor cursor;
    cursor.sample(0, 0, 168, 160);
    cursor.sample(.1, .095, 168, 160);
    assert(std::abs(cursor.rate - 1.05) < .001);
    assert(cursor.sample(32, .15, 168, 160) == 32);
    std::vector<uint8_t> ext(336), dat(44);
    for (auto data : {&ext, &dat}) {
        memcpy(data->data(), "PMAI", 4);
        put(*data, 4, 12);
        put(*data, 16, 24);
        put(*data, 20, data->size() - 12);
    }
    memcpy(ext.data() + 12, "PWV5", 4);
    put(ext, 24, 2);
    put(ext, 28, 150);
    std::fill(ext.begin() + 36, ext.end(), 255);
    memcpy(dat.data() + 12, "PQTZ", 4);
    put(dat, 40, 500);
    auto wave = decodeWave({ext.data(), ext.size()}, {dat.data(), dat.size()});
    assert(wave.duration == 1 && wave.beats.size() == 1 && wave.beats[0] == .5);
    for (size_t n = 0; n < ext.size(); ++n)
        assert(decodeWave({ext.data(), n}, {}).samples.empty());
    std::vector<uint32_t> pixels(1920 * 174);
    drawWave(pixels.data() + 87 * 1920, 1920, wave, .5, 174);
    assert(pixels[87 * 1920 + 1212] && !pixels[87 * 1920 + 517]);
#ifdef _WIN32
    assert(SUCCEEDED(CoInitializeEx(nullptr, COINIT_MULTITHREADED)));
    Gdiplus::GdiplusStartupInput input;
    ULONG_PTR token;
    assert(Gdiplus::GdiplusStartup(&token, &input, nullptr) == Gdiplus::Ok);
    {
        std::vector<uint8_t> header(48);
        memcpy(header.data(), "PMAI", 4);
        put(header, 4, 12);
        memcpy(header.data() + 12, "PPTH", 4);
        put(header, 24, 20);
        Text name = L"Mix01.wav";
        for (size_t i = 0; i < name.size(); i++)
            header[29 + 2 * i] = uint8_t(name[i]);
        assert(filename(header) == name);
        header.resize(42);
        assert(filename(header).empty());
        Reader reader;
        assert(reader.cache);
        Canvas canvas;
        Frame frame;
        for (auto &lane : frame) {
            lane.song = song;
            lane.wave = std::make_shared<Wave>(wave);
            lane.stamp = 1;
            lane.position = .5;
            lane.tempo = 161.8;
            lane.currentKey = L"E";
        }
        canvas.draw(frame, 1, 8, true);
        for (int y : {87, 273})
            assert(canvas.pixels[y * width + 1212] == 0xffff405b);
        assert(!canvas.pixels[179 * width + 1212]);
        canvas.draw(frame, 3, 8, false);
        assert(std::all_of(canvas.pixels.begin(), canvas.pixels.end(), [](auto v) { return v == 0; }));
    }
    Gdiplus::GdiplusShutdown(token);
    CoUninitialize();
#endif
    puts("DeckCast tests passed");
}
