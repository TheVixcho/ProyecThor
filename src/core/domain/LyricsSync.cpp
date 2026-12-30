#include "LyricsSync.h"
#include <cstdlib>
#include <cmath>
#include <regex>
#include <set>
#include <cctype>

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

std::string SongMemoryFile(const std::string& key) {
    unsigned long long hash = 1469598103934665603ull;   // FNV-1a
    for (const unsigned char ch : key) hash = (hash ^ ch) * 1099511628211ull;
    static const char* kHex = "0123456789abcdef";
    std::string name(16, '0');
    for (int i = 15; i >= 0; --i, hash >>= 4) name[static_cast<size_t>(i)] = kHex[hash & 0xf];
    return name + ".json";
}

std::string SerializeSongMemory(const std::string& key, const SongMemory& m) {
    const nlohmann::json j = { { "key", key }, { "delay", m.delay }, { "chosen", m.chosen },
                               { "title", m.hit.title }, { "artist", m.hit.artist },
                               { "synced", m.hit.synced }, { "duration", m.hit.durationSec } };
    return j.dump(2, ' ', false, nlohmann::json::error_handler_t::replace);
}

bool ParseSongMemory(const std::string& json, const std::string& key, SongMemory& out) {
    out = {};
    const auto j = nlohmann::json::parse(json, nullptr, false);
    if (!j.is_object() || Field(j, "key") != key) return false;
    if (const auto it = j.find("delay"); it != j.end() && it->is_number_integer()) out.delay = it->get<int>();
    if (const auto it = j.find("chosen"); it != j.end() && it->is_boolean()) out.chosen = it->get<bool>();
    if (const auto it = j.find("duration"); it != j.end() && it->is_number()) out.hit.durationSec = it->get<double>();
    out.hit.title  = Field(j, "title");
    out.hit.artist = Field(j, "artist");
    out.hit.synced = Field(j, "synced");
    return true;
}

int LyricsLanguage(const std::string& text) {
    // Palabras muy frecuentes que no existen en el otro idioma («me», «he» o «a» quedan fuera).
    static const char* kSpanish[] = { "que", "de", "el", "la", "los", "las", "y", "en", "un", "una", "mi", "tu",
        "te", "por", "con", "para", "como", "pero", "yo", "eres", "estoy", "quiero", "amor", "es", "lo", "al", "del", "más", "sin", "ya" };
    static const char* kEnglish[] = { "the", "and", "you", "i", "to", "of", "my", "in", "it", "is", "your", "that",
        "we", "love", "be", "for", "on", "with", "but", "all", "when", "don't", "i'm", "can", "this", "so", "know", "are", "not", "just" };
    int es = 0, en = 0, words = 0;
    std::string word;
    bool tag = false;   // las marcas [00:12.34] del LRC no cuentan
    for (size_t i = 0; i <= text.size(); ++i) {
        const unsigned char c = i < text.size() ? static_cast<unsigned char>(text[i]) : ' ';
        if (c == '[') tag = true;
        const bool letter = !tag && (std::isalpha(c) || c >= 0x80 || (c == '\'' && !word.empty()));
        if (c == ']') tag = false;
        if (letter) {
            word += static_cast<char>(c < 0x80 ? std::tolower(c) : c);
            continue;
        }
        if (word.empty()) continue;
        ++words;
        for (const char* w : kSpanish) if (word == w) { ++es; break; }
        for (const char* w : kEnglish) if (word == w) { ++en; break; }
        word.clear();
    }
    // Hace falta una buena parte de palabras conocidas y que un idioma domine claro.
    if (words < 8) return 0;
    if (es * 8 >= words && es >= en * 2) return 1;
    if (en * 8 >= words && en >= es * 2) return 2;
    return 0;
}

void KeepLanguage(std::vector<LyricsHit>& hits, int language) {
    if (language == 0) return;
    hits.erase(std::remove_if(hits.begin(), hits.end(), [language](const LyricsHit& h) {
        return LyricsLanguage(h.synced.empty() ? h.plain : h.synced) != language;
    }), hits.end());
}

bool ParseSongRec(const std::string& json, RecognizedSong& out) {
    out = {};
    const auto j = nlohmann::json::parse(json, nullptr, false);
    if (!j.is_object()) return false;
    const auto track = j.find("track");
    if (track == j.end() || !track->is_object()) return false;   // no la reconoció
    out.title  = Field(*track, "title");
    out.artist = Field(*track, "subtitle");
    const auto matches = j.find("matches");
    if (matches != j.end() && matches->is_array() && !matches->empty() && (*matches)[0].is_object()) {
        const auto off = (*matches)[0].find("offset");
        if (off != (*matches)[0].end() && off->is_number()) out.offsetSec = off->get<double>();
    }
    return !out.title.empty();
}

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

PlayerTrack PickPlayerTrack(const std::string& output) {
    PlayerTrack best;
    int bestRank = -1;
    size_t start = 0;
    while (start < output.size()) {
        size_t end = output.find('\n', start);
        if (end == std::string::npos) end = output.size();
        std::vector<std::string> f;
        size_t at = start;
        while (at <= end) {
            size_t tab = output.find('\t', at);
            if (tab == std::string::npos || tab > end) tab = end;
            f.push_back(output.substr(at, tab - at));
            at = tab + 1;
        }
        start = end + 1;
        if (f.size() < 5 || f[2].empty()) continue;
        PlayerTrack t;
        t.playing    = f[0] == "Playing";
        t.artist     = f[1];
        t.title      = f[2];
        t.positionMs = std::atoll(f[3].c_str()) / 1000;
        t.lengthMs   = std::atoll(f[4].c_str()) / 1000;
        const int rank = (t.playing ? 2 : 0) + (t.artist.empty() ? 0 : 1);
        if (rank > bestRank) { best = t; bestRank = rank; }
    }
    return best;
}

std::string LyricsQuery(const std::string& artist, const std::string& title) {
    const auto icase = std::regex::icase;
    std::string t = std::regex_replace(title, std::regex("^\\(\\d+\\)\\s*"), "");
    t = std::regex_replace(t, std::regex("\\s*-\\s*YouTube$"), "");
    // Paréntesis o corchetes con datos del video, no de la canción.
    t = std::regex_replace(t, std::regex("\\s*[\\(\\[][^\\)\\]]*(official|oficial|video|audio|lyric|letra|visualizer|remaster|live|vivo|cover|karaoke|pista|hd|4k)[^\\)\\]]*[\\)\\]]", icase), "");
    t = std::regex_replace(t, std::regex("#\\S+|\\b(video oficial|official video|official music video|audio oficial|con letra|lyric video|en vivo|karaoke|lyrics|letra|hd|4k)\\b", icase), "");
    t = std::regex_replace(t, std::regex("\\s+(ft|feat)\\.?\\s.*?(?=\\s[-|]|$)", icase), "");
    t = std::regex_replace(t, std::regex("[\"]|\\s{2,}"), " ");
    t = std::regex_replace(t, std::regex("^[\\s\\-|]+|[\\s\\-|]+$"), "");
    std::string a = std::regex_replace(artist, std::regex("\\s*-\\s*Topic$|VEVO$", icase), "");
    if (a.empty() || t.find(" - ") != std::string::npos) return t;
    return a + " " + t;
}

std::vector<std::string> LyricsQueries(const std::string& artist, const std::string& title) {
    std::vector<std::string> out;
    const auto add = [&out](const std::string& q) {
        if (q.size() >= 4 && out.size() < 4 && std::find(out.begin(), out.end(), q) == out.end()) out.push_back(q);
    };
    add(LyricsQuery(artist, title));
    // "Artista - Canción | Iglesia": cada trozo por separado, el más largo primero.
    const std::string clean = LyricsQuery("", title);
    const std::regex sep("\\s+-\\s+|\\s*(\\||//|–|—|:)\\s*");
    std::vector<std::string> parts(std::sregex_token_iterator(clean.begin(), clean.end(), sep, -1), std::sregex_token_iterator());
    // Lo habitual es «Canción - Artista | lo demás»: primero los dos juntos, luego sueltos.
    if (parts.size() > 1) add(parts[0] + " " + parts[1]);
    for (const auto& p : parts) add(p);
    return out;
}

namespace {
std::vector<std::string> KeyWords(const std::string& text) {
    static const std::set<std::string> kFiller = { "a", "al", "de", "del", "el", "en", "es", "la", "las", "lo", "los", "me", "mi",
        "mis", "que", "se", "su", "te", "tu", "un", "una", "y", "con", "por", "the", "of", "and", "to", "my", "is", "in" };
    std::vector<std::string> all, keys;
    std::string word;
    const auto flush = [&]() {
        const std::string w = Fold(word);
        word.clear();
        if (w.empty()) return;
        all.push_back(w);
        if (!kFiller.count(w)) keys.push_back(w);
    };
    for (const unsigned char ch : text) {
        if (ch < 0x80 && !std::isalnum(ch)) flush();
        else word += static_cast<char>(ch);
    }
    flush();
    return keys.empty() ? all : keys;
}

// Iguales, o a una letra de distancia si son largas.
bool SameWord(const std::string& a, const std::string& b) {
    if (a == b) return true;
    if (a.size() < 5 || b.size() < 5 || a.size() > b.size() + 1 || b.size() > a.size() + 1) return false;
    size_t i = 0;
    while (i < a.size() && i < b.size() && a[i] == b[i]) ++i;
    const size_t x = a.size() >= b.size() ? i + 1 : i, y = b.size() >= a.size() ? i + 1 : i;
    return a.compare(x, std::string::npos, b, y, std::string::npos) == 0;
}
} // namespace

double TitleScore(const std::string& text, const std::string& title, int* found) {
    const auto have = KeyWords(text), want = KeyWords(title);
    int hits = 0;
    for (const auto& w : want)
        if (std::any_of(have.begin(), have.end(), [&w](const std::string& h) { return SameWord(h, w); })) ++hits;
    if (found) *found = hits;
    return want.empty() ? 0.0 : static_cast<double>(hits) / static_cast<double>(want.size());
}

int PickSyncedHit(const std::vector<LyricsHit>& hits, double lengthSec) {
    int best = -1;
    double bestDiff = 0;
    for (int i = 0; i < static_cast<int>(hits.size()); ++i) {
        if (hits[i].synced.empty()) continue;
        if (lengthSec <= 0) return i;
        const double diff = std::abs(hits[i].durationSec - lengthSec);
        if (diff <= 15.0 && (best < 0 || diff < bestDiff)) { best = i; bestDiff = diff; }
    }
    return best;
}

std::vector<LyricBlock> BuildLyricBlocks(const std::vector<LrcLine>& lines) {
    std::vector<LyricBlock> out;
    int inBlock = 0;
    int64_t last = 0;
    for (const auto& line : lines) {
        if (line.text.empty()) {
            out.push_back({ line.timeMs, "" });
            inBlock = 0;
        } else if (inBlock == 1 && line.timeMs - last < 8000) {
            out.back().text += "\n" + line.text;
            inBlock = 2;
        } else {
            out.push_back({ line.timeMs, line.text });
            inBlock = 1;
        }
        last = line.timeMs;
    }
    return out;
}

bool HitMatches(const std::string& playing, const std::string& title, const std::string& artist) {
    return TitleScore(playing, title) >= 0.6 && TitleScore(title + " " + artist, LyricsQuery("", playing)) >= 0.5;
}

bool TitleMatches(const std::string& player, const std::string& title) {
    int found = 0;
    if (TitleScore(player, title, &found) < 0.75) return false;
    // Una sola palabra solo vale si es larga y lo que suena apenas dice nada más.
    return found >= 2 || (found == 1 && KeyWords(title).size() == 1 && KeyWords(title)[0].size() >= 6 && KeyWords(player).size() <= 3);
}

std::vector<LyricBlock> BlocksFromSlides(const std::vector<LrcLine>& lines, const std::vector<std::string>& slides) {
    std::vector<LyricBlock> out;
    std::set<int> used;
    int last = -1;
    for (const auto& cue : BuildSlideTimeline(lines, slides)) {
        used.insert(cue.slide);
        if (cue.slide == last) continue;
        last = cue.slide;
        out.push_back({ cue.timeMs, slides[cue.slide] });
    }
    // Si casi nada coincide, es otra letra.
    if (used.size() * 2 < std::set<std::string>(slides.begin(), slides.end()).size()) out.clear();
    return out;
}

std::string CleanLyricText(const std::string& text, bool parentheses, bool slashes) {
    static const std::regex kParen("\\([^()]*\\)|\\[[^\\[\\]]*\\]"), kSlash("/{2,}|\\\\{2,}"),
        kSpaces("[ \\t]{2,}"), kEdges("^[ \\t/]+|[ \\t/]+$");
    std::string out;
    for (size_t start = 0; start <= text.size();) {
        size_t end = text.find('\n', start);
        if (end == std::string::npos) end = text.size();
        std::string line = text.substr(start, end - start);
        start = end + 1;
        if (parentheses) line = std::regex_replace(line, kParen, "");
        if (slashes) line = std::regex_replace(line, kSlash, "");
        line = std::regex_replace(std::regex_replace(line, kSpaces, " "), kEdges, "");
        if (line.empty()) continue;
        if (!out.empty()) out += '\n';
        out += line;
    }
    return out;
}

void RecordCue(std::vector<SlideCue>& cues, int slide, int64_t timeMs) {
    if (!cues.empty() && cues.back().slide == slide) return;
    if (cues.size() >= 2 && cues[cues.size() - 2].slide == slide && timeMs - cues.back().timeMs < 2000) {
        cues.pop_back();
        return;
    }
    cues.push_back({ timeMs, slide });
}

HybridFollower::HybridFollower(const std::vector<SlideCue>& timeline) {
    for (const auto& cue : timeline)
        if (m_Sections.empty() || m_Sections.back().slide != cue.slide) m_Sections.push_back(cue);
}

double HybridFollower::PosAt(int64_t nowMs) const {
    return m_Running ? m_SongMs + static_cast<double>(nowMs - m_RealMs) / m_Factor : m_SongMs;
}

void HybridFollower::Start(int64_t nowMs) {
    m_Cur      = -1;
    m_SongMs   = 0;
    m_RealMs   = nowMs;
    m_Running  = true;
    m_Paused   = false;
    m_PressIdx = -1;
    m_AutoMs   = -1;
}

void HybridFollower::OperatorSlide(int slide, int64_t nowMs) {
    // Volver a proyectar la misma (cambio de estilo, etc.) no reinicia la sección.
    if ((m_Running || m_Paused) && m_Cur >= 0 && m_Sections[m_Cur].slide == slide) return;

    // Se mira antes que nada: la anterior puede repetirse más adelante (coro).
    if (m_Running && m_AutoMs >= 0 && nowMs - m_AutoMs < 8000 && m_Cur > 0 && m_Sections[m_Cur - 1].slide == slide) {
        --m_Cur;
        m_Running = false;
        m_AutoMs  = -1;
        return;
    }

    // La aparición de esa diapositiva más cercana a la que toca ahora.
    const int expected = m_Cur + 1;
    int best = -1;
    for (int i = 0; i < static_cast<int>(m_Sections.size()); ++i) {
        if (m_Sections[i].slide != slide) continue;
        if (best < 0 || std::abs(i - expected) <= std::abs(best - expected)) best = i;
    }
    if (best < 0) return;   // diapositiva sin tiempos: el reloj sigue donde estaba

    m_Cur    = best;
    m_Paused = false;
    m_AutoMs = -1;
    if (m_PressIdx >= 0 && best > m_PressIdx) {
        const double song = static_cast<double>(m_Sections[best].timeMs - m_Sections[m_PressIdx].timeMs);
        const double ratio = song > 0 ? static_cast<double>(nowMs - m_PressMs) / song : 0;
        // Fuera de este margen hubo un solo, una repetición o una parada, no otro tempo.
        if (ratio > 0.7 && ratio < 1.4) m_Factor = (m_Factor + ratio) / 2.0;
    }
    m_PressIdx = best;
    m_PressMs  = nowMs;
    m_SongMs   = static_cast<double>(m_Sections[best].timeMs);
    m_RealMs   = nowMs;
    m_Running  = true;
}

int HybridFollower::Update(int64_t nowMs, int64_t leadMs) {
    if (!m_Running) return -1;
    const double pos = PosAt(nowMs) + static_cast<double>(leadMs);
    int idx = m_Cur;
    while (idx + 1 < static_cast<int>(m_Sections.size()) && pos >= static_cast<double>(m_Sections[idx + 1].timeMs)) ++idx;
    if (idx == m_Cur) return -1;
    m_Cur    = idx;
    m_AutoMs = nowMs;
    return m_Sections[idx].slide;
}

void HybridFollower::TogglePause(int64_t nowMs) {
    if (m_Running) {
        m_SongMs   = PosAt(nowMs);
        m_Running  = false;
        m_Paused   = true;
        m_PressIdx = -1;   // el tiempo parado no cuenta como tempo
    } else if (m_Paused) {
        m_RealMs  = nowMs;
        m_Running = true;
        m_Paused  = false;
    }
}

int64_t HybridFollower::MsToNext(int64_t nowMs, int64_t leadMs) const {
    if (!m_Running || m_Cur + 1 >= static_cast<int>(m_Sections.size())) return -1;
    const double song = static_cast<double>(m_Sections[m_Cur + 1].timeMs - leadMs) - PosAt(nowMs);
    return song > 0 ? static_cast<int64_t>(song * m_Factor) : 0;
}

} // namespace core
} // namespace proyecthor
