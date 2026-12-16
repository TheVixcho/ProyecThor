#include "BibleXmlIO.h"
#include "BibleBookData.h"

#include <fstream>
#include <utility>
#include <algorithm>
#include <sstream>
#include <filesystem>

namespace fs = std::filesystem;

namespace ProyecThor::UI::XmlIO {

static std::string ExtractAttr(const std::string& xml, size_t searchStart, size_t searchEnd,
                                const std::string& attr) {
    std::string needle = attr + "=\"";
    size_t pos = xml.find(needle, searchStart);
    if (pos == std::string::npos || pos >= searchEnd) return "";
    pos += needle.size();
    size_t end = xml.find("\"", pos);
    if (end == std::string::npos || end > searchEnd) return "";
    return xml.substr(pos, end - pos);
}

// Busca "<nombre" comprobando que el nombre de la etiqueta termina ahí
// (así "<book" no coincide con "<books>" ni "<verse" con "<verses>").
static size_t FindTag(const std::string& xml, const char* tag, size_t from) {
    const size_t n = std::char_traits<char>::length(tag);
    size_t pos = from;
    while ((pos = xml.find(tag, pos)) != std::string::npos) {
        const size_t after = pos + n;
        if (after >= xml.size()) return pos;
        const char ch = xml[after];
        if (ch == ' ' || ch == '>' || ch == '/' || ch == '\t' || ch == '\n') return pos;
        pos = after;
    }
    return std::string::npos;
}

// Decodifica entidades XML básicas y numéricas, y quita etiquetas internas (<i>, <note>…).
static std::string CleanVerseText(const std::string& raw) {
    std::string out;
    out.reserve(raw.size());
    for (size_t i = 0; i < raw.size(); ++i) {
        const char ch = raw[i];
        if (ch == '<') {
            const size_t e = raw.find('>', i);
            if (e == std::string::npos) break;
            i = e;
            continue;
        }
        if (ch == '&') {
            const size_t e = raw.find(';', i);
            if (e != std::string::npos && e - i <= 10) {
                const std::string ent = raw.substr(i + 1, e - i - 1);
                std::string rep;
                if (ent == "amp") rep = "&";
                else if (ent == "lt") rep = "<";
                else if (ent == "gt") rep = ">";
                else if (ent == "quot") rep = "\"";
                else if (ent == "apos") rep = "'";
                else if (!ent.empty() && ent[0] == '#') {
                    long cp = 0;
                    try {
                        cp = (ent.size() > 1 && (ent[1] == 'x' || ent[1] == 'X'))
                            ? std::stol(ent.substr(2), nullptr, 16) : std::stol(ent.substr(1));
                    } catch (...) { cp = 0; }
                    if (cp > 0 && cp < 0x110000) {
                        if (cp < 0x80) rep += static_cast<char>(cp);
                        else if (cp < 0x800) { rep += static_cast<char>(0xC0 | (cp >> 6)); rep += static_cast<char>(0x80 | (cp & 0x3F)); }
                        else if (cp < 0x10000) { rep += static_cast<char>(0xE0 | (cp >> 12)); rep += static_cast<char>(0x80 | ((cp >> 6) & 0x3F)); rep += static_cast<char>(0x80 | (cp & 0x3F)); }
                        else { rep += static_cast<char>(0xF0 | (cp >> 18)); rep += static_cast<char>(0x80 | ((cp >> 12) & 0x3F)); rep += static_cast<char>(0x80 | ((cp >> 6) & 0x3F)); rep += static_cast<char>(0x80 | (cp & 0x3F)); }
                    }
                }
                if (!rep.empty()) { out += rep; i = e; continue; }
            }
        }
        out += ch;
    }
    return out;
}

bool LoadBible(const std::string& path, BibleData& outBible) {
    outBible = BibleData();

    std::ifstream file(path, std::ios::binary | std::ios::ate);
    if (!file.is_open()) return false;

    // Lectura directa a un único string (antes stringstream + .str() = 2 copias).
    const std::streamsize fileSize = file.tellg();
    if (fileSize <= 0) return false;
    std::string xml(static_cast<size_t>(fileSize), '\0');
    file.seekg(0);
    if (!file.read(xml.data(), fileSize)) return false;
    // Modo binario: normaliza CRLF como hacía el modo texto en Windows.
    xml.erase(std::remove(xml.begin(), xml.end(), '\r'), xml.end());
    if (xml.size() >= 3 && static_cast<unsigned char>(xml[0]) == 0xEF
        && static_cast<unsigned char>(xml[1]) == 0xBB && static_cast<unsigned char>(xml[2]) == 0xBF)
        xml.erase(0, 3);
    // UTF-16 no está soportado: se rechaza en vez de mostrar texto corrupto.
    if (xml.size() >= 2 && ((static_cast<unsigned char>(xml[0]) == 0xFF && static_cast<unsigned char>(xml[1]) == 0xFE)
        || (static_cast<unsigned char>(xml[0]) == 0xFE && static_cast<unsigned char>(xml[1]) == 0xFF))) return false;

    size_t biblePos = FindTag(xml, "<bible", 0);
    if (biblePos != std::string::npos) {
        size_t bibleTagEnd = xml.find(">", biblePos);
        if (bibleTagEnd == std::string::npos) bibleTagEnd = xml.size();
        outBible.translation = ExtractAttr(xml, biblePos, bibleTagEnd, "translation");
        outBible.info        = ExtractAttr(xml, biblePos, bibleTagEnd, "info");
        outBible.link        = ExtractAttr(xml, biblePos, bibleTagEnd, "link");
    }

    size_t bookPos = 0;
    while ((bookPos = FindTag(xml, "<book", bookPos)) != std::string::npos) {
        BookData book;
        int bookNum = 0;
        size_t numStart = xml.find("number=\"", bookPos);
        if (numStart != std::string::npos) {
            numStart += 8;
            size_t numEnd = xml.find("\"", numStart);
            try { bookNum = std::stoi(xml.substr(numStart, numEnd - numStart)); } catch (...) {}
        }
        book.canonicalNumber = bookNum;
        const char* canonicalName = BibleBooks::GetCanonicalBookName(bookNum);
        book.name = (canonicalName != nullptr)
            ? canonicalName
            : "Libro " + std::to_string(bookNum);

        size_t nextBookPos = FindTag(xml, "<book", bookPos + 5);
        if (nextBookPos == std::string::npos) nextBookPos = xml.length();

        size_t chapPos = bookPos;
        while ((chapPos = FindTag(xml, "<chapter", chapPos)) != std::string::npos
               && chapPos < nextBookPos) {
            ChapterData chapter;
            size_t cnumStart = xml.find("number=\"", chapPos);
            if (cnumStart != std::string::npos && cnumStart < nextBookPos) {
                cnumStart += 8;
                size_t cnumEnd = xml.find("\"", cnumStart);
                try { chapter.number = std::stoi(xml.substr(cnumStart, cnumEnd - cnumStart)); } catch (...) {}
            }
            size_t nextChapPos = FindTag(xml, "<chapter", chapPos + 8);
            if (nextChapPos == std::string::npos) nextChapPos = nextBookPos;

            size_t versPos = chapPos;
            while ((versPos = FindTag(xml, "<verse", versPos)) != std::string::npos
                   && versPos < nextChapPos) {
                VerseData verse;
                size_t vnumStart = xml.find("number=\"", versPos);
                if (vnumStart != std::string::npos && vnumStart < nextChapPos) {
                    vnumStart += 8;
                    size_t vnumEnd = xml.find("\"", vnumStart);
                    try { verse.number = std::stoi(xml.substr(vnumStart, vnumEnd - vnumStart)); } catch (...) {}
                }
                const size_t tagEnd = xml.find(">", versPos);
                if (tagEnd == std::string::npos) break;            // XML truncado
                const bool selfClosing = tagEnd > versPos && xml[tagEnd - 1] == '/';
                const size_t textStart = tagEnd + 1;
                size_t textEnd = selfClosing ? textStart : xml.find("</verse>", textStart);
                if (textEnd == std::string::npos) textEnd = nextChapPos < xml.size() ? nextChapPos : xml.size();
                if (!selfClosing && textStart < textEnd)
                    verse.text = CleanVerseText(xml.substr(textStart, textEnd - textStart));
                chapter.verses.push_back(std::move(verse));
                versPos = textEnd;
            }
            if (!chapter.verses.empty()) book.chapters.push_back(std::move(chapter));
            chapPos = nextChapPos;
        }
        if (!book.chapters.empty()) outBible.books.push_back(std::move(book));
        bookPos = nextBookPos;
    }

    outBible.name = fs::path(path).stem().string();
    return !outBible.books.empty();
}

bool SaveBible(const std::string& path, const BibleData& bible) {
    if (path.empty()) return false;

    std::ofstream out(path, std::ios::trunc);
    if (!out.is_open()) return false;

    out << "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n<bible";
    if (!bible.translation.empty()) out << " translation=\"" << bible.translation << "\"";
    if (!bible.info.empty())        out << " info=\""        << bible.info        << "\"";
    if (!bible.link.empty())        out << " link=\""        << bible.link        << "\"";
    out << ">\n";

    bool inTestament   = false;
    bool testamentIsNew = false;
    for (const auto& b : bible.books) {
        bool isNew = b.canonicalNumber >= 40;
        if (!inTestament || isNew != testamentIsNew) {
            if (inTestament) out << "  </testament>\n";
            out << "  <testament name=\"" << (isNew ? "New" : "Old") << "\">\n";
            inTestament    = true;
            testamentIsNew = isNew;
        }

        out << "    <book number=\"" << b.canonicalNumber << "\" name=\"" << b.name << "\">\n";
        for (const auto& c : b.chapters) {
            out << "      <chapter number=\"" << c.number << "\">\n";
            for (const auto& v : c.verses) {
                out << "        <verse number=\"" << v.number << "\">"
                    << v.text
                    << "</verse>\n";
            }
            out << "      </chapter>\n";
        }
        out << "    </book>\n";
    }
    if (inTestament) out << "  </testament>\n";

    out << "</bible>\n";
    out.close();

    return true;
}

}
