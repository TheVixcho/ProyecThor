#include "SongTextCleaner.h"

#include <algorithm>
#include <cctype>
#include <vector>

namespace ProyecThor {
namespace {

bool IsSpace(char c) { return c == ' ' || c == '\t'; }

std::string Trim(const std::string& s) {
    size_t b = 0, e = s.size();
    while (b < e && IsSpace(s[b])) ++b;
    while (e > b && IsSpace(s[e - 1])) --e;
    return s.substr(b, e - b);
}

bool StartsWith(const std::string& s, size_t pos, const char* lit) {
    size_t n = std::char_traits<char>::length(lit);
    return s.size() >= pos + n && s.compare(pos, n, lit) == 0;
}

// Minúsculas ASCII + latín básico (suficiente para los nombres de sección).
std::string FoldAscii(const std::string& s) {
    std::string o;
    for (size_t i = 0; i < s.size(); ++i) {
        unsigned char c = static_cast<unsigned char>(s[i]);
        if (c == 0xC3 && i + 1 < s.size()) {
            unsigned char d = static_cast<unsigned char>(s[i + 1]);
            ++i;
            switch (d) {
                case 0xA1: case 0x81: o += 'a'; break;
                case 0xA9: case 0x89: o += 'e'; break;
                case 0xAD: case 0x8D: o += 'i'; break;
                case 0xB3: case 0x93: o += 'o'; break;
                case 0xBA: case 0x9A: o += 'u'; break;
                default: o += '?'; break;
            }
        } else {
            o += static_cast<char>(std::tolower(c));
        }
    }
    return o;
}

// Sustituye NBSP/tabuladores por espacio, quita BOM y bytes de control (salvo '\n').
std::string NormalizeRaw(const std::string& in) {
    std::string o;
    o.reserve(in.size());
    size_t i = 0;
    if (StartsWith(in, 0, "\xEF\xBB\xBF")) i = 3;
    for (; i < in.size(); ++i) {
        unsigned char c = static_cast<unsigned char>(in[i]);
        if (c == 0xC2 && i + 1 < in.size() && static_cast<unsigned char>(in[i + 1]) == 0xA0) {
            o += ' '; ++i;
        } else if (c == 0xE2 && i + 2 < in.size() && static_cast<unsigned char>(in[i + 1]) == 0x80 &&
                   (static_cast<unsigned char>(in[i + 2]) >= 0x80 && static_cast<unsigned char>(in[i + 2]) <= 0x8B)) {
            o += ' '; i += 2; // espacios Unicode (en/em/thin...) y zero-width
        } else if (c == '\t') {
            o += ' ';
        } else if (c == '\r') {
            // se resuelve abajo: \r\n -> \n, \r suelto -> \n
            if (i + 1 < in.size() && in[i + 1] == '\n') continue;
            o += '\n';
        } else if (c < 0x20 && c != '\n') {
            // descarta controles
        } else {
            o += static_cast<char>(c);
        }
    }
    return o;
}

bool IsCabecera(const std::string& line) {
    std::string low = FoldAscii(Trim(line));
    return low.rfind("autor:", 0) == 0 || low.rfind("author:", 0) == 0 || low.rfind("artista:", 0) == 0 ||
           low.rfind("titulo:", 0) == 0 || low.rfind("title:", 0) == 0;
}

// Quita todos los grupos "open ... close" (con anidamiento) de la línea. Un delimitador sin
// pareja se deja intacto. Devuelve true si quitó algo.
bool StripGroups(std::string& line, char open, char close) {
    bool removed = false;
    std::string out;
    size_t i = 0;
    while (i < line.size()) {
        if (line[i] == open) {
            int depth = 0;
            size_t j = i;
            for (; j < line.size(); ++j) {
                if (line[j] == open) ++depth;
                else if (line[j] == close && --depth == 0) break;
            }
            if (j < line.size()) { i = j + 1; removed = true; continue; }
        }
        out += line[i++];
    }
    line = out;
    return removed;
}

bool IsWordByte(char c) {
    unsigned char u = static_cast<unsigned char>(c);
    return std::isalnum(u) || u >= 0x80;
}

// Quita ocurrencias de `lit` sin más.
bool RemoveAll(std::string& s, const char* lit) {
    size_t n = std::char_traits<char>::length(lit);
    bool any = false;
    for (size_t p = s.find(lit); p != std::string::npos; p = s.find(lit, p)) {
        s.erase(p, n);
        s.insert(p, " ");
        any = true;
    }
    return any;
}

// Marcas de repetición/compás: ":||:", "||", "|", "//", "/" aislada, "x2", "2x", "×2".
bool StripMarks(std::string& s) {
    bool any = false;
    for (const char* m : { ":||:", "||:", ":||", "|:", ":|", "\xE2\x80\x96", "||", "|" }) {
        any |= RemoveAll(s, m);
    }
    // Barras: solo las que están pegadas a espacio/extremo ("y/o" se respeta).
    std::string o;
    for (size_t i = 0; i < s.size();) {
        if (s[i] == '/' || s[i] == '\\') {
            size_t j = i;
            while (j < s.size() && (s[j] == '/' || s[j] == '\\')) ++j;
            bool leftOk  = (i == 0) || IsSpace(s[i - 1]);
            bool rightOk = (j == s.size()) || IsSpace(s[j]);
            if (leftOk || rightOk) { any = true; o += ' '; i = j; continue; }
            o.append(s, i, j - i); i = j; continue;
        }
        o += s[i++];
    }
    s = o;
    // Repeticiones "x2", "X3", "2x", "×2" como palabra independiente.
    o.clear();
    for (size_t i = 0; i < s.size();) {
        bool left = (i == 0) || !IsWordByte(s[i - 1]);
        size_t j = i;
        bool hit = false;
        if (left) {
            if ((s[i] == 'x' || s[i] == 'X') && i + 1 < s.size() && std::isdigit(static_cast<unsigned char>(s[i + 1]))) {
                j = i + 1;
                while (j < s.size() && std::isdigit(static_cast<unsigned char>(s[j]))) ++j;
                hit = true;
            } else if (StartsWith(s, i, "\xC3\x97") && i + 2 < s.size() && std::isdigit(static_cast<unsigned char>(s[i + 2]))) {
                j = i + 2;
                while (j < s.size() && std::isdigit(static_cast<unsigned char>(s[j]))) ++j;
                hit = true;
            } else if (std::isdigit(static_cast<unsigned char>(s[i]))) {
                j = i;
                while (j < s.size() && std::isdigit(static_cast<unsigned char>(s[j]))) ++j;
                if (j < s.size() && (s[j] == 'x' || s[j] == 'X')) { ++j; hit = true; }
            }
            if (hit && j < s.size() && IsWordByte(s[j])) hit = false;
        }
        if (hit) { any = true; o += ' '; i = j; continue; }
        o += s[i++];
    }
    s = o;
    return any;
}

// Viñeta/numeración inicial: "- ", "• ", "* ", "– ", "1. ", "2) ", y líneas solo de guiones.
void StripLeadingBullet(std::string& s) {
    s = Trim(s);
    bool allDash = !s.empty() && std::all_of(s.begin(), s.end(), [](char c) { return c == '-' || c == '_' || c == '=' || c == '*' || c == '.' || c == ' '; });
    if (allDash && s.find_first_of("-_=*") != std::string::npos) { s.clear(); return; }
    for (int guard = 0; guard < 3; ++guard) {
        size_t n = 0;
        if (!s.empty() && (s[0] == '-' || s[0] == '*' || s[0] == '+') && s.size() > 1 && IsSpace(s[1])) n = 1;
        else if (StartsWith(s, 0, "\xE2\x80\xA2") || StartsWith(s, 0, "\xE2\x80\x93") || StartsWith(s, 0, "\xE2\x80\x94") ||
                 StartsWith(s, 0, "\xE2\x97\x8F") || StartsWith(s, 0, "\xE2\x96\xAA")) n = 3;
        else if (StartsWith(s, 0, "\xC2\xB7")) n = 2;
        else if (!s.empty() && std::isdigit(static_cast<unsigned char>(s[0]))) {
            size_t j = 0;
            while (j < s.size() && j < 3 && std::isdigit(static_cast<unsigned char>(s[j]))) ++j;
            if (j < s.size() && (s[j] == '.' || s[j] == ')') && j + 1 < s.size() && IsSpace(s[j + 1])) n = j + 1;
        }
        if (n == 0) break;
        s.erase(0, n);
        s = Trim(s);
    }
}

void CollapseSpaces(std::string& s) {
    std::string o;
    bool prevSpace = true;
    for (char c : s) {
        if (IsSpace(c)) { if (!prevSpace) o += ' '; prevSpace = true; }
        else { o += c; prevSpace = false; }
    }
    while (!o.empty() && o.back() == ' ') o.pop_back();
    s = o;
}

// " ," -> "," tras haber quitado texto en medio.
void TidyPunctuation(std::string& s) {
    std::string o;
    for (size_t i = 0; i < s.size(); ++i) {
        if (s[i] == ' ' && i + 1 < s.size() && (s[i + 1] == ',' || s[i + 1] == '.' || s[i + 1] == ';' || s[i + 1] == ':')) continue;
        o += s[i];
    }
    s = o;
}

// "(Coro)" / "[Coro 2]" -> devuelve el nombre interno si es indicación de sección entre delimitadores.
bool DelimitedSection(const std::string& t, char open, char close, std::string& inner) {
    if (t.size() < 3 || t.front() != open || t.back() != close) return false;
    inner = Trim(t.substr(1, t.size() - 2));
    return IsSongSectionName(inner);
}

struct Line {
    std::string text;
    bool label = false; // etiqueta de estrofa conservada ("[Coro]")
};

} // namespace

bool IsSongSectionName(const std::string& raw) {
    std::string body = Trim(raw);
    if (body.empty() || body.size() > 40) return false;
    if (body.back() == ':') body.pop_back();
    std::string w = FoldAscii(body);
    while (!w.empty() && (std::isdigit(static_cast<unsigned char>(w.back())) || w.back() == ' ' || w.back() == 'x' || w.back() == '.')) w.pop_back();
    static const char* kNames[] = { "coro", "estribillo", "verso", "estrofa", "puente", "pre-coro", "precoro", "pre coro",
                                    "intro", "introduccion", "outro", "final", "interludio", "chorus", "verse", "bridge",
                                    "pre-chorus", "prechorus", "tag", "vamp" };
    for (const char* n : kNames) if (w == n) return true;
    return false;
}

bool IsValidUtf8(const std::string& s) {
    size_t i = 0;
    while (i < s.size()) {
        unsigned char c = static_cast<unsigned char>(s[i]);
        size_t n = c < 0x80 ? 0 : (c >= 0xC2 && c <= 0xDF) ? 1 : (c >= 0xE0 && c <= 0xEF) ? 2 : (c >= 0xF0 && c <= 0xF4) ? 3 : 99;
        if (n == 99 || i + n >= s.size() + (n == 0 ? 1 : 0)) return false;
        for (size_t k = 1; k <= n; ++k) {
            if ((static_cast<unsigned char>(s[i + k]) & 0xC0) != 0x80) return false;
        }
        i += n + 1;
    }
    return true;
}

std::string CleanSongText(const std::string& text, const SongCleanOptions& opt) {
    const std::string norm = NormalizeRaw(text);

    // 1) Partir en líneas.
    std::vector<std::string> raw;
    {
        size_t s = 0;
        while (s <= norm.size()) {
            size_t e = norm.find('\n', s);
            if (e == std::string::npos) { raw.push_back(norm.substr(s)); break; }
            raw.push_back(norm.substr(s, e - s));
            s = e + 1;
        }
    }

    // 2) Cabecera inicial (Autor:/Título:...) se conserva tal cual.
    std::vector<std::string> header;
    size_t start = 0;
    while (start < raw.size()) {
        std::string t = Trim(raw[start]);
        if (t.empty()) { ++start; continue; }
        if (IsCabecera(t)) { header.push_back(t); ++start; continue; }
        break;
    }

    // 3) Limpiar línea a línea y agrupar en bloques (separados por líneas en blanco).
    std::vector<std::vector<Line>> blocks;
    std::vector<Line> cur;
    auto flush = [&]() { if (!cur.empty()) { blocks.push_back(cur); cur.clear(); } };

    for (size_t k = start; k < raw.size(); ++k) {
        std::string l = Trim(raw[k]);
        if (l.empty()) { flush(); continue; }

        bool isLabel = false;
        std::string inner;
        bool atStart = cur.empty();
        if (DelimitedSection(l, '(', ')', inner) || DelimitedSection(l, '[', ']', inner)) {
            if (opt.removeSectionLabels) continue;
            l = "[" + inner + "]";   // etiqueta canónica: no se proyecta
            isLabel = true;
        } else if (atStart && IsSongSectionName(l)) {
            if (opt.removeSectionLabels) continue;
            isLabel = true;
        } else if (atStart && l.size() >= 2 && l.front() == '[' && l.back() == ']' && l.find_first_of("[]", 1) == l.size() - 1) {
            // "[Am]" o "[Intro: G D]" en línea sola: el parser lo toma por etiqueta.
            if (opt.removeBrackets || opt.removeSectionLabels) continue;
            isLabel = true;
        }

        if (!isLabel) {
            bool changed = false;
            if (opt.removeParens)   changed |= StripGroups(l, '(', ')');
            if (opt.removeBrackets) changed |= StripGroups(l, '[', ']');
            if (opt.removeMarks)    changed |= StripMarks(l);
            if (opt.removeBullets)  StripLeadingBullet(l);
            CollapseSpaces(l);
            if (changed) TidyPunctuation(l);
            if (l.empty()) continue; // la línea solo contenía marcas
            // Una línea de solo signos sueltos tras limpiar ("," "." "-") no es letra.
            if (changed && std::none_of(l.begin(), l.end(), [](char c) { return IsWordByte(c); })) continue;
        }
        cur.push_back({ l, isLabel });
    }
    flush();

    // 4) Re-partir en diapositivas.
    std::vector<std::vector<Line>> outBlocks;
    auto lyricCount = [](const std::vector<Line>& b) {
        int n = 0; for (const auto& x : b) if (!x.label) ++n; return n;
    };
    auto chunk = [&](const std::vector<Line>& b, int per, bool even) {
        std::vector<Line> labels, lyrics;
        for (const auto& x : b) (x.label && lyrics.empty() ? labels : lyrics).push_back(x);
        if (lyrics.empty()) { outBlocks.push_back(b); return; }
        int n = static_cast<int>(lyrics.size());
        int parts = (n + per - 1) / per;
        int base = even ? n / parts : per;
        int extra = even ? n % parts : 0;
        size_t idx = 0;
        for (int p = 0; p < parts && idx < lyrics.size(); ++p) {
            int take = even ? base + (p < extra ? 1 : 0) : per;
            std::vector<Line> nb;
            if (p == 0) nb = labels;
            for (int q = 0; q < take && idx < lyrics.size(); ++q) nb.push_back(lyrics[idx++]);
            outBlocks.push_back(nb);
        }
    };

    const int per = opt.linesPerSlide;
    if (per <= 0) {
        // Auto: se respetan los bloques; los de más de 4 líneas se parten de forma equilibrada.
        for (const auto& b : blocks) {
            if (lyricCount(b) > 4) chunk(b, 4, true);
            else outBlocks.push_back(b);
        }
    } else {
        const int N = std::min(per, 4);
        bool allSingle = blocks.size() > 1;
        for (const auto& b : blocks) if (lyricCount(b) != 1 || b.size() != 1) { allSingle = false; break; }
        if (allSingle) {
            // Texto con una línea en blanco tras cada verso: se trata como flujo continuo.
            std::vector<Line> flow;
            for (const auto& b : blocks) flow.push_back(b[0]);
            for (size_t i = 0; i < flow.size(); i += N) {
                outBlocks.emplace_back(flow.begin() + i, flow.begin() + std::min(flow.size(), i + N));
            }
        } else {
            // Se respetan las estrofas existentes y cada una se corta en trozos de N líneas.
            for (const auto& b : blocks) chunk(b, N, false);
        }
    }

    // 5) Serializar.
    std::string out;
    for (const auto& h : header) { out += h; out += '\n'; }
    if (!header.empty() && !outBlocks.empty()) out += '\n';
    for (size_t i = 0; i < outBlocks.size(); ++i) {
        if (i) out += "\n\n";
        for (size_t j = 0; j < outBlocks[i].size(); ++j) {
            if (j) out += '\n';
            out += outBlocks[i][j].text;
        }
    }
    return out;
}

} // namespace ProyecThor
