// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <vector>

static uint32_t be32(const uint8_t *p) {
    return (uint32_t(p[0]) << 24) | (uint32_t(p[1]) << 16) | (uint32_t(p[2]) << 8) | p[3];
}
struct Bin {
    float lo, mid, hi;
};
struct Wave {
    double hz = 150, duration = 0;
    std::vector<Bin> samples;
    std::vector<double> beats;
    bool analyzed = false;
};
struct Bytes {
    const uint8_t *bytes;
    size_t length;
};
template <class F> static void chunks(Bytes data, F consume) {
    auto b = (const uint8_t *)data.bytes;
    size_t n = data.length;
    if (n < 12 || memcmp(b, "PMAI", 4))
        return;
    for (size_t x = be32(b + 4); x + 12 <= n;) {
        size_t h = be32(b + x + 4), l = be32(b + x + 8);
        if (h < 12 || l < h || l > n - x)
            return;
        consume(b + x, h, l - h);
        x += l;
    }
}
static Wave decodeWave(Bytes ext, Bytes dat) {
    Wave w;
    chunks(ext, [&](const uint8_t *p, size_t h, size_t n) {
        if (memcmp(p, "PWV5", 4) || h < 24 || be32(p + 12) != 2 || n % 2 || be32(p + 16) != n / 2 ||
            n > 2 * 150 * 60 * 180)
            return;
        w.samples.resize(n / 2);
        w.duration = n / (2 * w.hz);
        for (size_t i = 0; i < n / 2; i++) {
            unsigned raw = p[h + i * 2] * 256 + p[h + i * 2 + 1];
            float a = ((raw >> 2) & 31) / 31.f;
            float mid = ((raw >> 10) & 7) / 7.f, hi = ((raw >> 13) & 7) / 7.f;
            w.samples[i] = {a, a * (.15f + .7f * mid), a * .67f * hi};
        }
        w.analyzed = true;
    });
    chunks(dat, [&](const uint8_t *p, size_t h, size_t n) {
        if (memcmp(p, "PQTZ", 4) || n % 8)
            return;
        for (size_t i = 0; i < n; i += 8) {
            double t = be32(p + h + i + 4) * .001;
            if (t > w.duration || (!w.beats.empty() && t <= w.beats.back()))
                return;
            w.beats.push_back(t);
        }
    });
    return w;
}

// row points to the lane centerline in a 1920-wide BGRA buffer.
static void drawWave(uint32_t *row, int width, const Wave &w, double p, double zoom) {
    constexpr int left = 516, right = 1908, cx = 1212;
    for (int x = left; x < right; x++) {
        double j = (p + (x + .5 - cx) / zoom) * w.hz;
        if (j < 0 || j >= w.samples.size())
            continue;
        size_t k = size_t(j);
        auto a = w.samples[k], b = w.samples[std::min(k + 1, w.samples.size() - 1)];
        float f = float(j - k);
        int lo = int(68 * (a.lo + f * (b.lo - a.lo)) + .5);
        int mid = int(68 * (a.mid + f * (b.mid - a.mid)) + .5);
        int hi = int(68 * (a.hi + f * (b.hi - a.hi)) + .5);
        for (int y = 0; y < lo; y++) {
            uint32_t pixel = y < hi ? 0xfffff0cd : (y < mid ? 0xffff962e : 0xff247dff);
            row[x + y * int(width)] = row[x - (y + 1) * int(width)] = pixel;
        }
    }
}
// Track the phase of the 10 Hz readout without snapping to each new
// display tick. All times below are seconds on the OBS monotonic clock.
struct Cursor {
    double raw = NAN, changed = 0, rate = 0, phase = 0, last = 0;
    double sample(double t, double sec, double bpm, double original) {
        double speed = bpm > 0 && original > 0 ? std::clamp(bpm / original, .25, 3.) : 1.;
        double dt = sec - last, age = sec - changed;
        last = sec;
        if (!std::isfinite(raw) || dt < 0 || dt > .45) {
            changed = sec;
            rate = 0;
            return phase = raw = t;
        }
        phase += dt * rate;
        if (fabs(t - raw) < .0005) {
            // Freeze only once; repeated samples must not restart the clock.
            if (rate && age > .1 / std::abs(rate) + .075) {
                rate = 0;
                phase = raw;
            }
            return phase;
        }
        double step = t - raw;
        raw = t;
        changed = sec;
        double sign = std::copysign(1., step);
        double error = t - phase;
        if (fabs(error) > .19 || (!rate && fabs(step) > .15)) {
            // Seek, cue or loop wrap. Wait for the next tick to detect motion.
            rate = 0;
            return phase = t;
        }
        if (rate == 0 || rate * step < 0) {
            rate = sign * speed;
            return phase = t;
        }
        // An observed tick landed between two polls. Steer the slope only,
        // never the position, with a jitter dead band and limited correction.
        error += sign * .5 * std::min(dt, .05) * speed;
        double correction = std::copysign(std::max(0., fabs(error) - .008), error);
        double target = sign * speed + std::clamp(correction * 1.8, -.06, .06);
        rate += std::clamp(age / .26, .15, 1.) * (target - rate);
        return phase;
    }
};
