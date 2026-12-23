#include "LyricsSync.h"

#include <nlohmann/json.hpp>

#include <algorithm>
#include <cstdio>

namespace proyecthor {
namespace core {

namespace {

std::string Field(const nlohmann::json& j, const char* key) {
    const auto it = j.find(key);
    return (it != j.end() && it->is_string()) ? it->get<std::string>() : std::string();
}

// Solo letras y números, en minúsculas y sin tildes (la ñ cuenta como n).
std::string Fold(const std::string& s) {
    static const char* const kLatin1 = "aaaaaaaceeeeiiiidnooooo ouuuuyts";
    std::string out;
    for (size_t i = 0; i < s.size(); ++i) {
        const unsigned char c = static_cast<unsigned char>(s[i]);
        if (c < 0x80) {
            if (c >= 'A' && c <= 'Z') out += static_cast<char>(c + 32);
            else if ((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9')) out += static_cast<char>(c);
        } else if (c == 0xC3 && i + 1 < s.size()) {
            const unsigned char d = static_cast<unsigned char>(s[++i]);
            const char f = kLatin1[(d - 0x80) & 0x1F];
            if (f != ' ') out += f;
        } else if (c >= 0xC4 && c < 0xE0) {
            out += static_cast<char>(c);
            if (i + 1 < s.size()) out += s[++i];
        } else if (c >= 0xE0) {
            // Comillas tipográficas, ♪ y similares (3-4 bytes): se ignoran.
            const size_t extra = c >= 0xF0 ? 3 : 2;
            if (c == 0xE2 || c >= 0xF0) { i += extra; continue; }
            out.append(s, i, extra + 1);
            i += extra;
        } else {
            ++i; // signos Latin-1 (¡ ¿ « »)
        }
    }
    return out;
}

bool SameLine(const std::string& a, const std::string& b) {
    if (a == b) return true;
    const std::string& shorter = a.size() < b.size() ? a : b;
    const std::string& longer  = a.size() < b.size() ? b : a;
    return shorter.size() >= 8 && longer.find(shorter) != std::string::npos;
}

} // namespace

bool ParseLyricsSearch(const std::string& json, std::vector<LyricsHit>& out) {
    out.clear();
    const auto j = nlohmann::json::parse(json, nullptr, false);
    if (!j.is_array()) return false;
    for (const auto& e : j) {
        if (!e.is_object()) continue;
        LyricsHit h;
        h.title  = Field(e, "trackName");
        h.artist = Field(e, "artistName");
        h.plain  = Field(e, "plainLyrics");
        h.synced = Field(e, "syncedLyrics");
        if (const auto it = e.find("duration"); it != e.end() && it->is_number()) h.durationSec = it->get<double>();
        if (h.plain.empty()) {
            for (const auto& l : ParseLrc(h.synced)) h.plain += l.text + "\n";
        }
        if (!h.plain.empty()) out.push_back(std::move(h));
    }
    return true;
}

std::vector<LrcLine> ParseLrc(const std::string& lrc) {
    std::vector<LrcLine> out;
    size_t start = 0;
    while (start < lrc.size()) {
        size_t end = lrc.find('\n', start);
        if (end == std::string::npos) end = lrc.size();
        const std::string row = lrc.substr(start, end - start);
        start = end + 1;

        // Una línea puede llevar varias marcas: "[00:10.00][01:20.00]Coro"
        std::vector<int64_t> times;
        size_t pos = 0;
        while (pos < row.size() && row[pos] == '[') {
            const size_t close = row.find(']', pos);
            if (close == std::string::npos) break;
            int minutes = 0, seconds = 0, consumed = 0;
            const std::string tag = row.substr(pos + 1, close - pos - 1);
            if (std::sscanf(tag.c_str(), "%d:%d%n", &minutes, &seconds, &consumed) != 2) break;
            int64_t ms = (static_cast<int64_t>(minutes) * 60 + seconds) * 1000;
            int scale = 100;
            for (size_t k = static_cast<size_t>(consumed) + 1;
                 k < tag.size() && scale > 0 && tag[k] >= '0' && tag[k] <= '9'; ++k, scale /= 10) {
                ms += (tag[k] - '0') * scale;
            }
            times.push_back(ms);
            pos = close + 1;
        }
        if (times.empty()) continue;

        std::string text = row.substr(pos);
        const size_t a = text.find_first_not_of(" \t\r");
        const size_t b = text.find_last_not_of(" \t\r");
        text = a == std::string::npos ? std::string() : text.substr(a, b - a + 1);
        for (const int64_t t : times) out.push_back({ t, text });
    }
    std::stable_sort(out.begin(), out.end(),
                     [](const LrcLine& x, const LrcLine& y) { return x.timeMs < y.timeMs; });
    return out;
}

std::vector<SlideCue> BuildSlideTimeline(const std::vector<LrcLine>& lines,
                                         const std::vector<std::string>& slides) {
    struct Row { std::string key; int slide; };
    std::vector<Row> rows;
    for (size_t s = 0; s < slides.size(); ++s) {
        size_t start = 0;
        while (start <= slides[s].size()) {
            size_t end = slides[s].find('\n', start);
            if (end == std::string::npos) end = slides[s].size();
            std::string key = Fold(slides[s].substr(start, end - start));
            if (!key.empty()) rows.push_back({ std::move(key), static_cast<int>(s) });
            start = end + 1;
        }
    }

    std::vector<SlideCue> out;
    size_t next = 0;
    for (const auto& line : lines) {
        const std::string key = Fold(line.text);
        if (key.empty()) continue;
        for (size_t n = 0; n < rows.size(); ++n) {
            const size_t i = (next + n) % rows.size();
            if (!SameLine(rows[i].key, key)) continue;
            out.push_back({ line.timeMs, rows[i].slide });
            // Si la línea cantada es solo un trozo, la fila sigue esperando el resto.
            next = key.size() < rows[i].key.size() ? i : i + 1;
            break;
        }
    }
    return out;
}

int SlideAt(const std::vector<SlideCue>& timeline, int64_t posMs) {
    int slide = -1;
    for (const auto& cue : timeline) {
        if (cue.timeMs > posMs) break;
        slide = cue.slide;
    }
    return slide;
}

} // namespace core
} // namespace proyecthor
