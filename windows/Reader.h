// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include "Library.h"
#include <uiautomation.h>

namespace deck {
inline HWND rekordbox() {
    struct Candidate {
        HWND window = nullptr;
        double area = 0;
    } best;
    EnumWindows(
        [](HWND w, LPARAM data) -> BOOL {
            if (!IsWindowVisible(w) || IsIconic(w))
                return TRUE;
            RECT r{};
            if (!GetWindowRect(w, &r) || r.right - r.left < 420 || r.bottom - r.top < 240)
                return TRUE;
            DWORD pid = 0;
            GetWindowThreadProcessId(w, &pid);
            HANDLE process = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid);
            if (!process)
                return TRUE;
            wchar_t path[1024];
            DWORD n = 1024;
            bool match = QueryFullProcessImageNameW(process, 0, path, &n) &&
                         !_wcsicmp(PathFindFileNameW(path), L"rekordbox.exe");
            CloseHandle(process);
            auto &c = *reinterpret_cast<Candidate *>(data);
            double area = double(r.right - r.left) * (r.bottom - r.top);
            if (match && area > c.area)
                c = {w, area};
            return TRUE;
        },
        reinterpret_cast<LPARAM>(&best));
    return best.window;
}
using Element = ComPtr<IUIAutomationElement>;
struct Field {
    Element element;
    PROPERTYID property;
    Text value(bool cached = false) const {
        VARIANT v;
        VariantInit(&v);
        if (cached)
            element->GetCachedPropertyValue(property, &v);
        else
            element->GetCurrentPropertyValue(property, &v);
        Text s;
        if (v.vt == VT_BSTR && v.bstrVal)
            s = trim(v.bstrVal);
        VariantClear(&v);
        return s;
    }
};
struct Deck {
    std::vector<Label> labels;
    std::vector<Field> fields;
    Binding binding;
    Text value(int i) const { return i < 0 ? Text{} : fields[i].value(); }
    bool sample(Lane &lane, Cursor &cursor, double now) const {
        auto &b = binding;
        if (!b.song || !lane.wave || lane.wave->samples.empty())
            return false;
        if (value(b.title) != labels[b.title].text)
            return false;
        bool remaining;
        Text whole = value(b.time);
        if (b.frac >= 0 && whole.find_first_of(L".,") == Text::npos) {
            auto fraction = value(b.frac);
            if (fraction.empty() || (fraction[0] != L'.' && fraction[0] != L','))
                return false;
            if (fraction == L".0" || fraction == L".9") {
                auto check = value(b.time);
                if (check != whole) {
                    whole = check;
                    fraction = value(b.frac);
                }
            }
            whole += fraction;
        }
        double t = clockSeconds(whole, remaining);
        if (!std::isfinite(t) || t > lane.wave->duration + 2)
            return false;
        if (remaining)
            t = lane.wave->duration - t;
        auto original = b.song->originalBpm;
        if (!original && b.original >= 0)
            original = bpm(labels[b.original].text);
        lane.tempo = bpm(value(b.tempo));
        if (!lane.tempo)
            lane.tempo = original;
        auto k = value(b.currentKey);
        lane.currentKey = key(k) ? k : b.song->originalKey;
        lane.position = cursor.sample(t, now, lane.tempo, original);
        lane.stamp = now;
        lane.rate = cursor.rate;
        return true;
    }
};
struct Reader {
    ComPtr<IUIAutomation> automation;
    ComPtr<IUIAutomationCacheRequest> cache;
    RECT window{};
    double scale = 1;
    Deck decks[2];
    Reader() {
        if (FAILED(CoCreateInstance(__uuidof(CUIAutomation8), nullptr, CLSCTX_INPROC_SERVER,
                                    IID_PPV_ARGS(&automation))))
            return;
        ComPtr<IUIAutomation2> options;
        if (SUCCEEDED(automation.As(&options))) {
            options->put_ConnectionTimeout(1000);
            options->put_TransactionTimeout(500);
        }
        if (FAILED(automation->CreateCacheRequest(&cache)))
            return;
        cache->put_TreeScope(TreeScope_Children);
        ComPtr<IUIAutomationCondition> raw;
        if (SUCCEEDED(automation->get_RawViewCondition(&raw)))
            cache->put_TreeFilter(raw.Get());
        for (auto id : {UIA_ControlTypePropertyId, UIA_NamePropertyId, UIA_ValueValuePropertyId,
                        UIA_BoundingRectanglePropertyId, UIA_IsOffscreenPropertyId,
                        UIA_LegacyIAccessibleValuePropertyId})
            cache->AddProperty(id);
    }
    // Cache one level at a time so library rows never have to be enumerated.
    void walk(IUIAutomationElement *parent, int depth, int &budget, const std::atomic<bool> &stop) {
        if (depth > 28 || budget <= 0 || stop)
            return;
        Element cached;
        ComPtr<IUIAutomationElementArray> list;
        if (FAILED(parent->BuildUpdatedCache(cache.Get(), &cached)) ||
            FAILED(cached->GetCachedChildren(&list)) || !list)
            return;
        int count = 0;
        list->get_Length(&count);
        for (int i = 0; i < count && --budget > 0 && !stop; ++i) {
            Element e;
            if (FAILED(list->GetElement(i, &e)))
                continue;
            CONTROLTYPEID type = 0;
            e->get_CachedControlType(&type);
            if (type == UIA_TableControlTypeId || type == UIA_DataGridControlTypeId ||
                type == UIA_TreeControlTypeId || type == UIA_ListControlTypeId ||
                type == UIA_MenuControlTypeId || type == UIA_DataItemControlTypeId)
                continue;
            RECT r{};
            e->get_CachedBoundingRectangle(&r);
            bool edit = type == UIA_EditControlTypeId, button = type == UIA_ButtonControlTypeId;
            if (!edit && !button && type != UIA_TextControlTypeId && type != UIA_CustomControlTypeId) {
                walk(e.Get(), depth + 1, budget, stop);
                continue;
            }
            BOOL hidden = FALSE;
            e->get_CachedIsOffscreen(&hidden);
            if (!hidden && r.right > r.left && r.bottom > r.top && r.top >= window.top &&
                r.top < window.top + (window.bottom - window.top) * .8 && r.bottom - r.top < 130 * scale) {
                Field f{e, edit ? UIA_ValueValuePropertyId : UIA_NamePropertyId};
                Text s = f.value(true);
                if (edit && !bpm(s)) {
                    f.property = UIA_LegacyIAccessibleValuePropertyId;
                    s = f.value(true);
                }
                if (edit && !bpm(s)) {
                    f.property = UIA_NamePropertyId;
                    s = f.value(true);
                }
                if (!edit && s.empty()) {
                    f.property = UIA_ValueValuePropertyId;
                    s = f.value(true);
                }
                if (!s.empty() && s.size() < 380 && (!button || key(s)) && (!edit || bpm(s))) {
                    auto &d = decks[r.left + r.right >= window.left + window.right];
                    d.labels.push_back({s, int((r.left - window.left) / scale),
                                        int((r.top - window.top) / scale), int((r.right - r.left) / scale),
                                        int((r.bottom - r.top) / scale), edit, button});
                    d.fields.push_back(f);
                }
            }
            if (type == UIA_CustomControlTypeId)
                walk(e.Get(), depth + 1, budget, stop);
        }
    }
    bool scan(const Index &index, const std::atomic<bool> &stop) {
        for (auto &d : decks)
            d = {};
        HWND hwnd = rekordbox();
        Element root;
        if (!cache || !hwnd || !GetWindowRect(hwnd, &window) ||
            FAILED(automation->ElementFromHandle(hwnd, &root)))
            return false;
        scale = std::max(1., GetDpiForWindow(hwnd) / 96.);
        int budget = 1900;
        walk(root.Get(), 0, budget, stop);
        for (auto &d : decks)
            d.binding = bindDeck(d.labels, index);
        return true;
    }
};
} // namespace deck
