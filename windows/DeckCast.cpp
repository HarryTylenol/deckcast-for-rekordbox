// SPDX-License-Identifier: GPL-2.0-or-later
#define NOMINMAX
#define _WIN32_WINNT 0x0a00
#include <windows.h>
#include <shlobj.h>
#include "Reader.h"
#include "Painter.h"
#include <obs-module.h>
extern "C" uint64_t os_gettime_ns(void);
#include <thread>
#include <mutex>
#include <condition_variable>

OBS_DECLARE_MODULE()
OBS_MODULE_USE_DEFAULT_LOCALE("DeckCast", "en-US")
namespace deck {
static ULONG_PTR gdiplus;
static double seconds() { return os_gettime_ns() * 1e-9; }
static Text wide(const char *s) {
    int n = MultiByteToWideChar(CP_UTF8, 0, s, -1, nullptr, 0);
    if (!n)
        return {};
    Text value(n, 0);
    MultiByteToWideChar(CP_UTF8, 0, s, -1, value.data(), n);
    value.pop_back();
    return value;
}
enum State { Waiting, Indexing, NoFiles, NoTrack, One, Both, Error };
static const char *message(State state) {
    switch (state) {
    case Waiting:
        return obs_module_text("Waiting");
    case Indexing:
        return obs_module_text("Reading");
    case NoFiles:
        return obs_module_text("NoFiles");
    case NoTrack:
        return obs_module_text("NoTrack");
    case One:
        return obs_module_text("One");
    case Both:
        return obs_module_text("Both");
    default:
        return obs_module_text("Error");
    }
}
struct Source {
    std::atomic<bool> stop = false, visible = false, background = true;
    std::atomic<int> span = 8;
    std::atomic<State> state = Waiting;
    std::mutex mutex;
    std::condition_variable cv;
    Text root, xml;
    bool reload = true;
    Frame frame;
    Canvas canvas;
    gs_texture_t *texture = nullptr;
    uint64_t last = 0;
    std::thread worker;
    void update(obs_data_t *data) {
        std::lock_guard lock(mutex);
        Text dir = wide(obs_data_get_string(data, "analysis")), file = wide(obs_data_get_string(data, "xml"));
        if (root != dir || xml != file) {
            root = dir;
            xml = file;
            reload = true;
        }
        span = std::clamp<int64_t>(obs_data_get_int(data, "span"), 4, 16);
        background = obs_data_get_bool(data, "background");
        cv.notify_one();
    }
    explicit Source(obs_data_t *data) {
        update(data);
        worker = std::thread([this] {
            if (FAILED(CoInitializeEx(nullptr, COINIT_MULTITHREADED))) {
                state = Error;
                return;
            }
            try {
                run();
            } catch (...) {
                state = Error;
            }
            CoUninitialize();
        });
    }
    ~Source() {
        stop = true;
        cv.notify_one();
        worker.join();
        if (texture) {
            obs_enter_graphics();
            gs_texture_destroy(texture);
            obs_leave_graphics();
        }
    }
    void run() {
        Reader reader;
        if (!reader.cache) {
            state = Error;
            return;
        }
        Index index;
        Frame next;
        Cursor clocks[2];
        double scanAt = 0;
        while (!stop) {
            std::unique_lock lock(mutex);
            if (!visible) {
                frame = {};
                next = {};
                scanAt = 0;
                cv.wait_for(lock, std::chrono::milliseconds(300));
                continue;
            }
            if (reload) {
                auto dir = root, file = xml;
                reload = false;
                state = Indexing;
                frame = {};
                lock.unlock();
                index = library(dir, file, stop);
                next = {};
                scanAt = 0;
                if (index.empty())
                    state = NoFiles;
                continue;
            }
            if (index.empty()) {
                cv.wait_for(lock, std::chrono::seconds(1));
                continue;
            }
            lock.unlock();
            if (seconds() >= scanAt) {
                if (!reader.scan(index, stop)) {
                    state = Waiting;
                    lock.lock();
                    frame = {};
                    cv.wait_for(lock, std::chrono::milliseconds(750));
                    continue;
                }
                for (int i = 0; i < 2; ++i) {
                    auto song = reader.decks[i].binding.song;
                    auto &lane = next[i];
                    if (song != lane.song || (song && (!lane.wave || lane.wave->samples.empty()))) {
                        lane = {};
                        clocks[i] = {};
                        lane.song = song;
                        if (song)
                            lane.wave = waveform(song->path);
                    }
                }
                scanAt = seconds() + 3;
            }
            int count = 0;
            for (int i = 0; i < 2; ++i) {
                if (reader.decks[i].sample(next[i], clocks[i], seconds()))
                    ++count;
                else {
                    next[i].stamp = 0;
                    scanAt = std::min(scanAt, seconds() + 1);
                }
            }
            lock.lock();
            frame = next;
            state = count == 2 ? Both : count ? One : NoTrack;
            cv.wait_for(lock, std::chrono::milliseconds(count ? 32 : 250));
        }
    }
    void render() {
        auto pts = obs_get_video_frame_time();
        if (!texture || !pts || pts != last) {
            last = pts;
            Frame f;
            {
                std::lock_guard lock(mutex);
                f = frame;
            }
            canvas.draw(f, pts ? pts * 1e-9 : seconds(), span, background);
            if (!texture)
                texture = gs_texture_create(width, height, GS_BGRA, 1, nullptr, GS_DYNAMIC);
            if (texture)
                gs_texture_set_image(texture, (const uint8_t *)canvas.pixels.data(), width * 4, false);
        }
        if (texture)
            obs_source_draw(texture, 0, 0, width, height, false);
    }
};
static obs_properties_t *properties(void *ptr) {
    auto p = obs_properties_create();
    obs_properties_add_text(p, "state", message(ptr ? static_cast<Source *>(ptr)->state.load() : Waiting),
                            OBS_TEXT_INFO);
    obs_properties_add_path(p, "analysis", obs_module_text("Folder"), OBS_PATH_DIRECTORY, nullptr, nullptr);
    obs_properties_add_path(p, "xml", obs_module_text("XML"), OBS_PATH_FILE, "XML (*.xml)", nullptr);
    obs_properties_add_int_slider(p, "span", obs_module_text("Span"), 4, 16, 1);
    obs_properties_add_bool(p, "background", obs_module_text("Background"));
    obs_properties_add_button2(
        p, "reload", obs_module_text("Reload"),
        [](obs_properties_t *, obs_property_t *, void *data) {
            if (auto s = static_cast<Source *>(data)) {
                std::lock_guard lock(s->mutex);
                s->reload = true;
                s->cv.notify_one();
            }
            return true;
        },
        ptr);
    return p;
}
} // namespace deck
MODULE_EXPORT const char *obs_module_name() { return "DeckCast for rekordbox"; }
MODULE_EXPORT bool obs_module_load() {
    using namespace deck;
    Gdiplus::GdiplusStartupInput input;
    if (Gdiplus::GdiplusStartup(&gdiplus, &input, nullptr) != Gdiplus::Ok)
        return false;
    static obs_source_info info{};
    info.id = "deckscope_rb_dual";
    info.type = OBS_SOURCE_TYPE_INPUT;
    info.output_flags = OBS_SOURCE_VIDEO;
    info.get_name = [](void *) { return "DeckCast for rekordbox · Decks 1 + 2"; };
    info.get_defaults = [](obs_data_t *d) {
        wchar_t roaming[MAX_PATH];
        if (SUCCEEDED(SHGetFolderPathW(nullptr, CSIDL_APPDATA, nullptr, SHGFP_TYPE_CURRENT, roaming))) {
            auto base = fs::path(roaming) / L"Pioneer" / L"rekordbox";
            obs_data_set_default_string(d, "analysis", (base / L"share/PIONEER/USBANLZ").u8string().c_str());
            obs_data_set_default_string(d, "xml", (base / L"rekordbox.xml").u8string().c_str());
        }
        obs_data_set_default_int(d, "span", 8);
        obs_data_set_default_bool(d, "background", true);
    };
    info.create = [](obs_data_t *d, obs_source_t *) -> void * {
        try {
            return new Source(d);
        } catch (...) {
            return nullptr;
        }
    };
    info.destroy = [](void *p) { delete static_cast<Source *>(p); };
    info.update = [](void *p, obs_data_t *d) { static_cast<Source *>(p)->update(d); };
    info.get_properties = properties;
    info.get_width = [](void *) -> uint32_t { return width; };
    info.get_height = [](void *) -> uint32_t { return height; };
    info.show = [](void *p) {
        auto s = static_cast<Source *>(p);
        s->visible = true;
        s->cv.notify_one();
    };
    info.hide = [](void *p) { static_cast<Source *>(p)->visible = false; };
    info.video_render = [](void *p, gs_effect_t *) { static_cast<Source *>(p)->render(); };
    obs_register_source(&info);
    return true;
}
MODULE_EXPORT void obs_module_unload() { Gdiplus::GdiplusShutdown(deck::gdiplus); }
