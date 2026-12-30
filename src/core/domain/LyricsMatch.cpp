#include "LyricsMatch.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <unordered_map>

namespace proyecthor {
namespace core {
namespace {

// ¿Se diferencian en una letra como mucho? (errores típicos al entender un canto)
bool Close(const std::string& a, const std::string& b) {
    if (a.size() < 4 || b.size() < 4) return false;
    const std::string& s = a.size() <= b.size() ? a : b;
    const std::string& l = a.size() <= b.size() ? b : a;
    if (l.size() - s.size() > 1) return false;
    size_t i = 0;
    while (i < s.size() && s[i] == l[i]) ++i;
    if (i == s.size()) return true;
    return s.size() == l.size() ? s.compare(i + 1, std::string::npos, l, i + 1, std::string::npos) == 0
                                : s.compare(i, std::string::npos, l, i + 1, std::string::npos) == 0;
}

} // namespace

std::vector<std::string> LyricWords(const std::string& text) {
    std::vector<std::string> out;
    std::string word;
    auto flush = [&] { if (!word.empty()) out.push_back(std::move(word)); word.clear(); };
    for (size_t i = 0; i < text.size(); ++i) {
        const unsigned char c = static_cast<unsigned char>(text[i]);
        if (c < 128) {
            if (std::isalnum(c)) word += static_cast<char>(std::tolower(c));
            else flush();
            continue;
        }
        const unsigned char d = i + 1 < text.size() ? static_cast<unsigned char>(text[i + 1]) : 0;
        if (c == 0xC3) {   // á é í ó ú ü ñ y sus mayúsculas
            const unsigned char low = static_cast<unsigned char>(d | 0x20);
            const char plain = low == 0xA1 ? 'a' : low == 0xA9 ? 'e' : low == 0xAD ? 'i' : low == 0xB3 ? 'o'
                             : (low == 0xBA || low == 0xBC) ? 'u' : low == 0xB1 ? 'n' : 0;
            if (plain) word += plain;
            ++i;
            continue;
        }
        // Cualquier otro signo (¡ ¿ … comillas) separa.
        flush();
        i += c >= 0xF0 ? 3 : c >= 0xE0 ? 2 : 1;
    }
    flush();
    return out;
}

void LyricsMatcher::SetSongs(std::vector<MatchSong> songs) {
    m_Songs = std::move(songs);
    m_Index.clear();
    m_Vocab.clear();
    std::unordered_map<std::string, int> ids;
    std::vector<int> songsWith, lastSong;
    for (size_t s = 0; s < m_Songs.size(); ++s) {
        Indexed ix;
        for (size_t b = 0; b < m_Songs[s].blocks.size(); ++b)
            for (auto& w : LyricWords(m_Songs[s].blocks[b])) {
                auto [it, fresh] = ids.emplace(w, static_cast<int>(m_Vocab.size()));
                if (fresh) { m_Vocab.push_back(w); songsWith.push_back(0); lastSong.push_back(-1); }
                const int id = it->second;
                if (lastSong[id] != static_cast<int>(s)) { lastSong[id] = static_cast<int>(s); ++songsWith[id]; }
                ix.words.push_back(id);
                ix.block.push_back(static_cast<int>(b));
            }
        m_Index.push_back(std::move(ix));
    }
    m_Weight.clear();
    const double total = static_cast<double>(m_Songs.size()) + 1;
    for (int n : songsWith) m_Weight.push_back(0.15 + std::log(total / (n + 0.5)) / std::log(total));
}

VoiceMatch LyricsMatcher::Find(const std::string& heard, int currentSong, int currentPosition) const {
    VoiceMatch best;
    const auto words = LyricWords(heard);
    if (words.size() < 3 || m_Songs.empty()) return best;

    // Cuánto vale cada palabra oída contra cada palabra de la biblioteca.
    std::unordered_map<std::string, int> ids;
    for (size_t i = 0; i < m_Vocab.size(); ++i) ids.emplace(m_Vocab[i], static_cast<int>(i));
    std::vector<std::vector<float>> value(words.size(), std::vector<float>(m_Vocab.size(), 0.f));
    double total = 0;
    for (size_t h = 0; h < words.size(); ++h) {
        const auto it = ids.find(words[h]);
        double weight = it != ids.end() ? m_Weight[it->second] : 0.6;
        for (size_t v = 0; v < m_Vocab.size(); ++v) {
            if (it != ids.end() && static_cast<int>(v) == it->second) value[h][v] = static_cast<float>(m_Weight[v]);
            else if (Close(words[h], m_Vocab[v])) value[h][v] = static_cast<float>(0.7 * std::min(weight, m_Weight[v]));
        }
        total += weight;
    }

    // Alineación local (Smith-Waterman) de lo oído contra cada canción.
    constexpr float kGap = 0.2f, kMiss = 0.2f;
    struct Cell { float score = 0; int hits = 0; };
    std::vector<double> songScore(m_Songs.size(), 0);
    double bestRank = 0;
    for (size_t s = 0; s < m_Songs.size(); ++s) {
        const Indexed& ix = m_Index[s];
        std::vector<Cell> prev(ix.words.size() + 1), row(ix.words.size() + 1);
        for (size_t h = 0; h < words.size(); ++h) {
            for (size_t p = 1; p <= ix.words.size(); ++p) {
                const float v = value[h][static_cast<size_t>(ix.words[p - 1])];
                Cell c { prev[p - 1].score + (v > 0 ? v : -kMiss), prev[p - 1].hits + (v > 0 ? 1 : 0) };
                if (prev[p].score - kGap > c.score) c = { prev[p].score - kGap, prev[p].hits };
                if (row[p - 1].score - kGap > c.score) c = { row[p - 1].score - kGap, row[p - 1].hits };
                if (c.score <= 0) c = {};
                row[p] = c;
                // Solo cuenta lo que acaba en una palabra que cuadra.
                if (v <= 0 || c.score <= 0) continue;
                // Empates (coros repetidos): la misma canción y lo que viene ahora.
                double rank = c.score;
                const int pos = static_cast<int>(p) - 1;
                if (static_cast<int>(s) == currentSong) {
                    rank += 0.35;
                    if (currentPosition >= 0) {
                        const int ahead = pos - currentPosition;
                        if (ahead >= 0 && ahead < 60) rank += 0.3 - ahead * 0.004;
                    }
                }
                // Lo más reciente de lo oído manda para saber por dónde van.
                rank += 0.02 * static_cast<double>(h);
                songScore[s] = std::max(songScore[s], static_cast<double>(c.score)
                                        + (static_cast<int>(s) == currentSong ? 0.35 : 0));
                if (rank > bestRank) {
                    bestRank = rank;
                    best.song = static_cast<int>(s);
                    best.block = ix.block[p - 1];
                    best.position = pos;
                    best.words = c.hits;
                    best.confidence = std::min(1.0, c.score / total);
                }
            }
            prev = row;
        }
    }
    if (best.song < 0) return best;
    // Ventaja sobre otra canción; las que comparten el mismo pasaje no cuentan.
    const auto& mine = m_Index[static_cast<size_t>(best.song)].words;
    const size_t from = static_cast<size_t>(std::max(0, best.position - 7));
    const std::vector<int> passage(mine.begin() + static_cast<long>(from), mine.begin() + best.position + 1);
    double second = 0;
    for (size_t s = 0; s < songScore.size(); ++s) {
        if (static_cast<int>(s) == best.song) continue;
        const auto& other = m_Index[s].words;
        if (std::search(other.begin(), other.end(), passage.begin(), passage.end()) != other.end()) continue;
        second = std::max(second, songScore[s]);
    }
    const auto& blockOf = m_Index[static_cast<size_t>(best.song)].block;
    for (size_t p = static_cast<size_t>(best.position) + 1; p < blockOf.size() && blockOf[p] == best.block; ++p)
        ++best.wordsLeft;
    best.margin = std::max(0.0, (songScore[static_cast<size_t>(best.song)] - second) / total);
    return best;
}

} // namespace core
} // namespace proyecthor
