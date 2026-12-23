#include "BibleSearch.h"

#include <algorithm>
#include <cctype>

namespace ProyecThor::Bible {

using ProyecThor::UI::BibleData;

namespace {

// Abreviaturas habituales (español + inglés) por número canónico (1..66).
// Se comparan normalizadas y sin espacios: "1 Co" -> "1co".
const char* const kAliases[66][7] = {
    {"gn","gen","ge","genesis"},                 {"ex","exo","exod","exodus"},
    {"lv","lev","levit"},                         {"nm","num","nu","numbers"},
    {"dt","deut","deu"},                          {"jos","josh","joshua"},
    {"jue","jc","judg","judges"},                 {"rt","rut","ruth"},
    {"1s","1sa","1sam","1samuel"},                {"2s","2sa","2sam","2samuel"},
    {"1r","1re","1rey","1kgs","1ki","1kings"},    {"2r","2re","2rey","2kgs","2ki","2kings"},
    {"1cr","1cro","1chr","1chron"},               {"2cr","2cro","2chr","2chron"},
    {"esd","ezr","ezra"},                         {"neh","ne"},
    {"est","esth","esther"},                      {"jb","job"},
    {"sal","sl","ps","psa","psalm","psalms"},     {"pr","pro","prov","proverbs"},
    {"ec","ecl","ecc","eccl"},                    {"cnt","cant","ct","song","sos"},
    {"is","isa","isaiah"},                        {"jer","jr","jeremiah"},
    {"lm","lam","lamentations"},                  {"ez","eze","ezek","ezekiel"},
    {"dn","dan","daniel"},                        {"os","hos","hosea"},
    {"jl","joel"},                                {"am","amos"},
    {"abd","ab","obad","obadiah"},                {"jon","jonah"},
    {"mi","miq","mic","micah"},                   {"nah","na","nahum"},
    {"hab","habakkuk"},                           {"sof","so","zeph","zephaniah"},
    {"hag","ag","haggai"},                        {"zac","za","zech","zechariah"},
    {"mal","ml","malachi"},                       {"mt","mat","matt","matthew"},
    {"mr","mc","mar","mk","mark"},                {"lc","luc","lk","luke"},
    {"jn","jua","joh","john"},                    {"hch","hech","act","acts"},
    {"ro","rom","romans"},                        {"1co","1cor","1corinthians"},
    {"2co","2cor","2corinthians"},                {"ga","gal","galatians"},
    {"ef","efe","eph","ephesians"},               {"fil","flp","php","phil","philippians"},
    {"col","colossians"},                         {"1ts","1tes","1th","1thess"},
    {"2ts","2tes","2th","2thess"},                {"1ti","1tim","1timothy"},
    {"2ti","2tim","2timothy"},                    {"tit","ti","titus"},
    {"flm","filem","phm","phlm","philemon"},      {"he","heb","hebrews"},
    {"stg","sant","snt","jas","james"},           {"1p","1pe","1ped","1pet","1peter"},
    {"2p","2pe","2ped","2pet","2peter"},          {"1jn","1jua","1joh","1john"},
    {"2jn","2jua","2joh","2john"},                {"3jn","3jua","3joh","3john"},
    {"jud","jds","jude"},                         {"ap","apo","apoc","rev","revelation"},
};

std::string StripSpaces(const std::string& s) {
    std::string out;
    out.reserve(s.size());
    for (char c : s) if (c != ' ' && c != '.') out.push_back(c);
    return out;
}

std::string Trim(const std::string& s) {
    size_t a = s.find_first_not_of(' ');
    if (a == std::string::npos) return {};
    size_t b = s.find_last_not_of(' ');
    return s.substr(a, b - a + 1);
}

int CanonOf(const BibleData& bible, int bookIdx) {
    int c = bible.books[bookIdx].canonicalNumber;
    return (c >= 1 && c <= 66) ? c : bookIdx + 1;
}

bool IsWordByte(unsigned char c) {
    return std::isalnum(c) || c >= 0x80;
}

// Avanza/retrocede hasta un límite de carácter UTF-8 válido.
size_t Utf8Floor(const std::string& s, size_t pos) {
    while (pos > 0 && pos < s.size() && (static_cast<unsigned char>(s[pos]) & 0xC0) == 0x80) --pos;
    return pos;
}

} // namespace

std::string Normalize(const std::string& in, std::vector<size_t>* outMap) {
    std::string out;
    out.reserve(in.size());
    if (outMap) { outMap->clear(); outMap->reserve(in.size()); }

    auto emit = [&](char c, size_t srcPos) {
        out.push_back(c);
        if (outMap) outMap->push_back(srcPos);
    };

    for (size_t i = 0; i < in.size(); ++i) {
        unsigned char c = static_cast<unsigned char>(in[i]);
        if (c < 0x80) {
            emit(static_cast<char>(std::tolower(c)), i);
            continue;
        }
        if (c == 0xC3 && i + 1 < in.size()) {
            unsigned char b = static_cast<unsigned char>(in[i + 1]);
            if (b >= 0x80 && b <= 0x9F) b = static_cast<unsigned char>(b + 0x20); // mayúscula -> minúscula
            char folded = 0;
            if (b >= 0xA0 && b <= 0xA5)                    folded = 'a';
            else if (b == 0xA7)                            folded = 'c';
            else if (b >= 0xA8 && b <= 0xAB)               folded = 'e';
            else if (b >= 0xAC && b <= 0xAF)               folded = 'i';
            else if (b == 0xB1)                            folded = 'n';
            else if ((b >= 0xB2 && b <= 0xB6) || b == 0xB8) folded = 'o';
            else if (b >= 0xB9 && b <= 0xBC)               folded = 'u';
            else if (b == 0xBD || b == 0xBF)               folded = 'y';
            if (folded) {
                emit(folded, i);
                ++i;
                continue;
            }
        }
        // Otro carácter multibyte: se copia tal cual.
        size_t len = (c >= 0xF0) ? 4 : (c >= 0xE0) ? 3 : (c >= 0xC0) ? 2 : 1;
        for (size_t k = 0; k < len && i + k < in.size(); ++k) emit(in[i + k], i);
        i += len - 1;
    }
    return out;
}

std::vector<int> MatchBooks(const BibleData& bible, const std::string& bookText) {
    const std::string key = StripSpaces(Normalize(bookText));
    std::vector<int> result;
    if (key.empty()) return result;

    std::vector<std::pair<int, int>> scored; // (score, bookIdx)
    for (int i = 0; i < static_cast<int>(bible.books.size()); ++i) {
        const int canon = CanonOf(bible, i);
        const std::string nameKey = StripSpaces(Normalize(bible.books[i].name));
        int score = -1;

        bool aliasExact = false, aliasPrefix = false;
        for (const char* a : kAliases[canon - 1]) {
            if (!a) break;
            std::string alias(a);
            if (alias == key) aliasExact = true;
            else if (alias.compare(0, key.size(), key) == 0) aliasPrefix = true;
        }

        if (nameKey == key || aliasExact)                         score = 0;
        else if (nameKey.compare(0, key.size(), key) == 0)        score = 1;
        else if (aliasPrefix)                                     score = 2;
        else if (key.size() >= 3 && nameKey.find(key) != std::string::npos) score = 3;

        if (score >= 0) scored.emplace_back(score, i);
    }
    std::stable_sort(scored.begin(), scored.end(),
        [](const auto& a, const auto& b) { return a.first < b.first; });
    for (const auto& s : scored) result.push_back(s.second);
    return result;
}

ReferenceQuery ParseReference(const BibleData& bible, const std::string& query) {
    ReferenceQuery r;
    const std::string q = Trim(Normalize(query));
    if (q.empty()) return r;

    // El libro puede empezar por número ("1 co", "2sam"): se salta el número inicial
    // y se busca el primer dígito que aparezca DESPUÉS de alguna letra.
    size_t i = 0;
    while (i < q.size() && (std::isdigit(static_cast<unsigned char>(q[i])) || q[i] == ' ')) ++i;
    bool sawLetter = false;
    size_t split = q.size();
    for (size_t k = i; k < q.size(); ++k) {
        unsigned char c = static_cast<unsigned char>(q[k]);
        if (std::isalpha(c) || c >= 0x80) sawLetter = true;
        else if (sawLetter && std::isdigit(c)) { split = k; break; }
    }
    if (!sawLetter) return r;

    r.bookText = Trim(q.substr(0, split));
    while (!r.bookText.empty() && (r.bookText.back() == '.' || r.bookText.back() == ',')) r.bookText.pop_back();

    // Números: capítulo [sep verso [- versoFin] [, verso [- versoFin]]...]
    std::vector<int>  nums;
    std::vector<char> seps; // separador ANTES de cada número (desde el 2º)
    char pendingSep = 0;
    for (size_t k = split; k < q.size();) {
        const unsigned char c = static_cast<unsigned char>(q[k]);
        if (std::isdigit(c)) {
            int n = 0;
            while (k < q.size() && std::isdigit(static_cast<unsigned char>(q[k])) && n < 100000) {
                n = n * 10 + (q[k] - '0');
                ++k;
            }
            if (!nums.empty()) seps.push_back(pendingSep ? pendingSep : ' ');
            nums.push_back(n);
            pendingSep = 0;
            if (nums.size() >= 64) break;
        } else if (c == 0xE2 && k + 2 < q.size() && static_cast<unsigned char>(q[k + 1]) == 0x80 &&
                   (static_cast<unsigned char>(q[k + 2]) == 0x93 || static_cast<unsigned char>(q[k + 2]) == 0x94)) {
            pendingSep = '-'; // guion largo/medio "16–18"
            k += 3;
        } else if (c == ';' || ((std::isalpha(c) || c >= 0x80) && !nums.empty())) {
            break; // otra cita u otro texto: fin de la parte numérica
        } else {
            if (c == '-' || c == ':' || c == '.' || c == ',') {
                // "16-18, 21": la coma no se pisa con un guion o punto posterior.
                if (pendingSep != ',') pendingSep = static_cast<char>(c);
            }
            ++k;
        }
    }
    if (!nums.empty()) r.chapter = nums[0];
    if (nums.size() >= 2 && seps[0] != '-') { // "juan 3-4" sin versículo: capítulo 3
        std::pair<int, int> cur{ nums[1], nums[1] };
        for (size_t i = 2; i < nums.size(); ++i) {
            const char sep = seps[i - 1];
            if (sep == '-') {
                cur.second = nums[i];
            } else if (sep == ',' || sep == '.') {
                r.ranges.push_back(cur);
                cur = { nums[i], nums[i] };
            } else {
                break; // "jn 3 16 18": el número suelto se ignora
            }
        }
        r.ranges.push_back(cur);
        for (auto& rg : r.ranges) {
            if (rg.second < rg.first) rg.second = rg.first;
        }
        r.verse = r.ranges.front().first;
        if (r.ranges.front().second > r.verse) r.verseEnd = r.ranges.front().second;
    }

    r.bookCandidates = MatchBooks(bible, r.bookText);
    r.looksLikeReference = !r.bookCandidates.empty();
    return r;
}

std::vector<int> ExpandRanges(const std::vector<std::pair<int, int>>& ranges) {
    std::vector<int> out;
    for (const auto& rg : ranges) {
        for (int v = rg.first; v <= rg.second && out.size() < 500; ++v) {
            if (v >= 1) out.push_back(v);
        }
    }
    std::sort(out.begin(), out.end());
    out.erase(std::unique(out.begin(), out.end()), out.end());
    return out;
}

std::string FormatVerseList(std::vector<int> verses) {
    std::sort(verses.begin(), verses.end());
    verses.erase(std::unique(verses.begin(), verses.end()), verses.end());
    std::string out;
    for (size_t i = 0; i < verses.size();) {
        size_t j = i;
        while (j + 1 < verses.size() && verses[j + 1] == verses[j] + 1) ++j;
        if (!out.empty()) out += ", ";
        out += std::to_string(verses[i]);
        if (j > i) out += "-" + std::to_string(verses[j]);
        i = j + 1;
    }
    return out;
}

void WordIndex::Build(const BibleData& bible) {
    m_Entries.clear();
    size_t total = 0;
    for (const auto& b : bible.books)
        for (const auto& c : b.chapters) total += c.verses.size();
    m_Entries.reserve(total);
    for (int bi = 0; bi < static_cast<int>(bible.books.size()); ++bi) {
        const auto& b = bible.books[bi];
        for (int ci = 0; ci < static_cast<int>(b.chapters.size()); ++ci) {
            const auto& c = b.chapters[ci];
            for (int vi = 0; vi < static_cast<int>(c.verses.size()); ++vi) {
                m_Entries.push_back({ bi, ci, vi, Normalize(c.verses[vi].text) });
            }
        }
    }
}

void WordIndex::UpdateVerse(const BibleData& bible, int book, int chapter, int verse) {
    for (auto& e : m_Entries) {
        if (e.book == book && e.chapter == chapter && e.verse == verse) {
            e.norm = Normalize(bible.books[book].chapters[chapter].verses[verse].text);
            return;
        }
    }
}

std::vector<WordHit> WordIndex::Search(const BibleData& bible, const std::string& query,
                                       int limit, int& outTotal, int scope, int scopeBook) const {
    outTotal = 0;
    std::vector<WordHit> hits;
    std::string q = Trim(Normalize(query));
    if (q.empty()) return hits;

    // Frase exacta entre comillas, o todas las palabras en cualquier orden.
    std::vector<std::string> terms;
    if (q.size() >= 2 && q.front() == '"' && q.back() == '"') {
        std::string phrase = Trim(q.substr(1, q.size() - 2));
        if (!phrase.empty()) terms.push_back(phrase);
    } else {
        std::string cur;
        for (char ch : q) {
            if (IsWordByte(static_cast<unsigned char>(ch))) cur.push_back(ch);
            else if (!cur.empty()) { terms.push_back(cur); cur.clear(); }
        }
        if (!cur.empty()) terms.push_back(cur);
    }
    if (terms.empty()) return hits;

    // Cada término debe empezar en inicio de palabra ("amor" no coincide con "clamor").
    // Las coincidencias de palabra completa ("amor") van antes que los prefijos ("amorreo").
    auto findAtWordStart = [](const std::string& hay, const std::string& t, bool& whole) -> size_t {
        size_t p = hay.find(t);
        size_t firstPrefix = std::string::npos;
        while (p != std::string::npos) {
            const bool startOk = (p == 0) || !IsWordByte(static_cast<unsigned char>(hay[p - 1]));
            if (startOk) {
                const size_t end = p + t.size();
                if (end >= hay.size() || !IsWordByte(static_cast<unsigned char>(hay[end]))) {
                    whole = true;
                    return p;
                }
                if (firstPrefix == std::string::npos) firstPrefix = p;
            }
            p = hay.find(t, p + 1);
        }
        whole = false;
        return firstPrefix;
    };

    struct Match { int score; size_t entry; size_t pos; };
    std::vector<Match> matches;
    for (size_t ei = 0; ei < m_Entries.size(); ++ei) {
        const auto& e = m_Entries[ei];
        if (scope == 3 && e.book != scopeBook) continue;
        if (scope == 1 || scope == 2) {
            const bool nt = CanonOf(bible, e.book) >= 40;
            if ((scope == 1) == nt) continue;
        }
        size_t firstPos = std::string::npos;
        int score = 0;
        bool all = true;
        for (const auto& t : terms) {
            bool whole = false;
            size_t p = findAtWordStart(e.norm, t, whole);
            if (p == std::string::npos) { all = false; break; }
            if (!whole) ++score;
            if (firstPos == std::string::npos) firstPos = p;
        }
        if (all) matches.push_back({ score, ei, firstPos });
    }
    outTotal = static_cast<int>(matches.size());
    std::stable_sort(matches.begin(), matches.end(),
        [](const Match& a, const Match& b) { return a.score < b.score; });

    for (const auto& m : matches) {
        if (static_cast<int>(hits.size()) >= limit) break;
        const auto& e = m_Entries[m.entry];
        const size_t firstPos = m.pos;
        const std::string& text = bible.books[e.book].chapters[e.chapter].verses[e.verse].text;
        std::vector<size_t> map;
        Normalize(text, &map);
        const size_t tLen = terms[0].size();
        if (firstPos >= map.size()) continue;
        size_t oStart = map[firstPos];
        size_t oEnd   = (firstPos + tLen < map.size()) ? map[firstPos + tLen] : text.size();

        // Contexto: ~50 bytes antes (cortando en espacio) y el resto lo elide la UI.
        size_t ctxStart = 0;
        bool cutBefore = false;
        if (oStart > 50) {
            ctxStart = text.find(' ', oStart - 50);
            if (ctxStart == std::string::npos || ctxStart >= oStart) ctxStart = Utf8Floor(text, oStart - 50);
            else ++ctxStart;
            cutBefore = true;
        }

        WordHit h;
        h.book    = e.book;
        h.chapter = e.chapter;
        h.verse   = e.verse;
        h.before  = (cutBefore ? "…" : "") + text.substr(ctxStart, oStart - ctxStart);
        h.match   = text.substr(oStart, oEnd - oStart);
        h.after   = text.substr(oEnd);
        hits.push_back(std::move(h));
    }
    return hits;
}

std::vector<FoundReference> ExtractReferences(const BibleData& bible, const std::string& text) {
    std::vector<FoundReference> out;
    if (bible.books.empty() || text.empty()) return out;

    auto isLetter = [](unsigned char c) { return std::isalpha(c) || c >= 0x80; };
    auto isDigit  = [](unsigned char c) { return std::isdigit(c) != 0; };
    auto at       = [&](size_t k) { return static_cast<unsigned char>(text[k]); };
    const size_t n = text.size();

    size_t k = 0;
    while (k < n) {
        // Un capítulo empieza en un número precedido (saltando espacios) por una letra o un
        // punto de abreviatura. Así "16" en "3:16" o "30" en "28-30" no cuentan como capítulo.
        if (!isDigit(at(k)) || (k > 0 && isDigit(at(k - 1)))) { ++k; continue; }
        size_t b = k;
        while (b > 0 && (text[b - 1] == ' ' || text[b - 1] == '\t')) --b;
        if (b == 0 || !(isLetter(at(b - 1)) || text[b - 1] == '.')) { ++k; continue; }

        // Fin de la parte numérica: cap [ (:|.) vers [ - versFin ] ]
        size_t e = k;
        while (e < n && isDigit(at(e))) ++e;
        auto skipSp = [&](size_t p) { while (p < n && (text[p] == ' ' || text[p] == '\t')) ++p; return p; };
        size_t p = skipSp(e);
        if (p < n && (text[p] == ':' || text[p] == '.')) {
            size_t d = skipSp(p + 1);
            if (d < n && isDigit(at(d))) {
                e = d;
                while (e < n && isDigit(at(e))) ++e;
                size_t r = skipSp(e);
                if (r < n && text[r] == '-') {
                    size_t d2 = skipSp(r + 1);
                    if (d2 < n && isDigit(at(d2))) {
                        e = d2;
                        while (e < n && isDigit(at(e))) ++e;
                    }
                }
            }
        }

        // Palabras del libro hacia atrás (hasta 4, p. ej. "Cantar de los Cantares"),
        // con un número 1-3 opcional delante ("1 Co", "2 Timoteo").
        std::vector<size_t> starts;
        size_t q = b;
        while (starts.size() < 4 && q > 0) {
            size_t end = q;
            while (end > 0 && (text[end - 1] == ' ' || text[end - 1] == '\t')) --end;
            if (end == 0) break;
            size_t s0 = end;
            if (text[s0 - 1] == '.') --s0;
            if (s0 > 0 && isLetter(at(s0 - 1))) {
                while (s0 > 0 && isLetter(at(s0 - 1))) --s0;
                if (s0 > 0 && isDigit(at(s0 - 1))) { // "1co" pegado
                    size_t d0 = s0 - 1;
                    if (!(d0 > 0 && isDigit(at(d0 - 1))) && text[d0] >= '1' && text[d0] <= '3') { starts.push_back(d0); break; }
                    break;
                }
                starts.push_back(s0);
                q = s0;
            } else if (isDigit(at(s0 - 1)) && text[s0 - 1] >= '1' && text[s0 - 1] <= '3' &&
                       !(s0 > 1 && isDigit(at(s0 - 2))) && !starts.empty() && s0 == end) {
                starts.push_back(s0 - 1); // número de libro: siempre lo último
                break;
            } else {
                break; // puntuación o número: fin del nombre del libro
            }
        }

        bool found = false;
        for (size_t w = starts.size(); w-- > 0 && !found;) {
            const std::string cand = text.substr(starts[w], e - starts[w]);
            ReferenceQuery rq = ParseReference(bible, cand);
            if (!rq.looksLikeReference || rq.chapter < 1) continue;
            if (StripSpaces(rq.bookText).size() < 2) continue;
            const auto& book = bible.books[rq.bookCandidates.front()];
            if (rq.chapter > static_cast<int>(book.chapters.size())) continue;
            out.push_back({ std::move(rq), cand });
            found = true;
        }
        k = found ? e : k + 1;
        while (k < n && isDigit(at(k))) ++k;
    }
    return out;
}

} // namespace ProyecThor::Bible
