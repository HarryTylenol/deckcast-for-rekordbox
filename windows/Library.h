// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include "Deck.h"
#include <filesystem>
#include <fstream>
#include <atomic>
#include <shlwapi.h>
#include <xmllite.h>
#include <wrl/client.h>

namespace deck {
namespace fs = std::filesystem;
using Microsoft::WRL::ComPtr;
inline std::vector<uint8_t> read(const fs::path &path, bool header = false) {
    std::ifstream in(path, std::ios::binary | std::ios::ate);
    auto n = in.tellg();
    if (n < 12 || n > 16 * 1024 * 1024)
        return {};
    std::vector<uint8_t> bytes(header ? std::min<size_t>(4096, size_t(n)) : size_t(n));
    in.seekg(0);
    if (!in.read((char *)bytes.data(), bytes.size()))
        return {};
    return bytes;
}
inline Text filename(const std::vector<uint8_t> &d) {
    if (d.size() < 28 || memcmp(d.data(), "PMAI", 4))
        return {};
    size_t x = be32(d.data() + 4);
    if (x + 16 > d.size() || memcmp(d.data() + x, "PPTH", 4))
        return {};
    size_t len = be32(d.data() + x + 12);
    if (len < 4 || len % 2 || x + 16 + len > d.size())
        return {};
    Text s;
    for (size_t i = x + 16; i < x + 16 + len; i += 2) {
        wchar_t c = (d[i] << 8) | d[i + 1];
        if (!c)
            break;
        s += c;
    }
    return fs::path(s).filename().wstring();
}
inline Text attribute(IXmlReader *reader, const wchar_t *name) {
    if (reader->MoveToAttributeByName(name, nullptr) != S_OK)
        return {};
    const wchar_t *value = nullptr;
    reader->GetValue(&value, nullptr);
    Text s = value ? value : L"";
    reader->MoveToElement();
    return s;
}
inline void addXml(Index &index, const Index &files, const Text &xml, const std::atomic<bool> &stop) {
    if (xml.empty())
        return;
    ComPtr<IStream> stream;
    ComPtr<IXmlReader> r;
    if (FAILED(SHCreateStreamOnFileEx(xml.c_str(), STGM_READ | STGM_SHARE_DENY_NONE, 0, FALSE, nullptr,
                                      &stream)) ||
        FAILED(CreateXmlReader(__uuidof(IXmlReader), (void **)r.GetAddressOf(), nullptr)))
        return;
    r->SetProperty(XmlReaderProperty_DtdProcessing, DtdProcessing_Prohibit);
    if (FAILED(r->SetInput(stream.Get())))
        return;
    XmlNodeType type;
    while (!stop && r->Read(&type) == S_OK) {
        const wchar_t *node = nullptr;
        if (type != XmlNodeType_Element || FAILED(r->GetLocalName(&node, nullptr)) || wcscmp(node, L"TRACK"))
            continue;
        Text url = attribute(r.Get(), L"Location");
        if (url.rfind(L"file://", 0) != 0)
            continue;
        wchar_t path[32768];
        DWORD length = 32768;
        if (FAILED(PathCreateFromUrlW(url.c_str(), path, &length, 0)))
            continue;
        auto file = files.find(norm(fs::path(path).filename().wstring()));
        if (file == files.end() || !file->second)
            continue;
        auto &song = file->second;
        Text title = attribute(r.Get(), L"Name");
        if (!title.empty())
            song->title = title;
        song->artist = attribute(r.Get(), L"Artist");
        song->originalKey = attribute(r.Get(), L"Tonality");
        song->originalBpm = bpm(attribute(r.Get(), L"AverageBpm"));
        alias(index, song->title, song);
        if (!song->artist.empty())
            alias(index, song->artist + L" - " + song->title, song);
    }
}
inline Index library(const Text &root, const Text &xml, const std::atomic<bool> &stop) {
    Index files, index;
    std::error_code ec;
    fs::recursive_directory_iterator it(root, fs::directory_options::skip_permission_denied, ec), end;
    for (; it != end && !ec && !stop; it.increment(ec)) {
        auto path = it->path();
        if (path.filename() != L"ANLZ0000.DAT")
            continue;
        auto name = filename(read(path, true));
        if (name.empty())
            continue;
        auto song = std::make_shared<Track>();
        song->path = path.wstring();
        song->title = fs::path(name).stem().wstring();
        auto pos = song->title.find(L" - ");
        if (pos != Text::npos) {
            song->artist = song->title.substr(0, pos);
            song->title.erase(0, pos + 3);
        }
        alias(files, name, song);
    }
    for (auto &[name, song] : files)
        if (song) {
            alias(index, fs::path(name).stem().wstring(), song);
            alias(index, song->title, song);
        }
    addXml(index, files, xml, stop);
    return index;
}
inline std::shared_ptr<Wave> waveform(const Text &path) {
    auto dat = read(path), ext = read(fs::path(path).replace_extension(L".EXT"));
    return std::make_shared<Wave>(decodeWave({ext.data(), ext.size()}, {dat.data(), dat.size()}));
}
} // namespace deck
