#include "BibleEdits.h"

#include <filesystem>
#include <fstream>
#include <nlohmann/json.hpp>
#include "AppPaths.h"

namespace fs = std::filesystem;

namespace ProyecThor::UI::BibleEdits {

namespace {

// u8path está obsoleto en C++20; allí la ruta UTF-8 se construye desde u8string.
fs::path FromUtf8(const std::string& s) {
#if defined(__cpp_char8_t)
    return fs::path(std::u8string(s.begin(), s.end()));
#else
    return fs::u8path(s);
#endif
}

fs::path EditsFileFor(const std::string& biblePath) {
    fs::path bible = FromUtf8(biblePath);
    return FromUtf8(ProyecThor::BiblesPath()) / "edits" / (bible.stem().string() + ".json");
}

int CanonOf(const BibleData& bible, size_t bookIdx) {
    int c = bible.books[bookIdx].canonicalNumber;
    return c > 0 ? c : static_cast<int>(bookIdx) + 1;
}

} // namespace

std::string Key(int canonicalBook, int chapterNumber, int verseNumber) {
    return std::to_string(canonicalBook) + "." + std::to_string(chapterNumber) + "." +
           std::to_string(verseNumber);
}

void Apply(const std::string& biblePath, BibleData& bible,
           std::map<std::string, std::string>& originals) {
    originals.clear();
    std::error_code ec;
    const fs::path file = EditsFileFor(biblePath);
    if (!fs::exists(file, ec)) return;

    std::ifstream in(file);
    auto j = nlohmann::json::parse(in, nullptr, false);
    if (!j.is_object() || !j.contains("verses") || !j["verses"].is_object()) return;
    const auto& verses = j["verses"];

    for (size_t bi = 0; bi < bible.books.size(); ++bi) {
        auto& book = bible.books[bi];
        const int canon = CanonOf(bible, bi);
        for (auto& ch : book.chapters) {
            for (auto& v : ch.verses) {
                auto it = verses.find(Key(canon, ch.number, v.number));
                if (it == verses.end() || !it->is_string()) continue;
                originals[it.key()] = v.text;
                v.text   = it->get<std::string>();
                v.edited = true;
            }
        }
    }
}

bool Save(const std::string& biblePath, const BibleData& bible) {
    nlohmann::json verses = nlohmann::json::object();
    for (size_t bi = 0; bi < bible.books.size(); ++bi) {
        const int canon = CanonOf(bible, bi);
        for (const auto& ch : bible.books[bi].chapters)
            for (const auto& v : ch.verses)
                if (v.edited) verses[Key(canon, ch.number, v.number)] = v.text;
    }

    std::error_code ec;
    const fs::path file = EditsFileFor(biblePath);
    if (verses.empty()) {
        fs::remove(file, ec); // sin correcciones: no deja un archivo vacío
        return true;
    }
    fs::create_directories(file.parent_path(), ec);

    // Escritura atómica: archivo temporal + rename, para no corromperlo si se corta.
    const fs::path tmp = file.string() + ".tmp";
    {
        std::ofstream out(tmp, std::ios::trunc);
        if (!out.is_open()) return false;
        nlohmann::json root;
        root["version"] = 1;
        root["verses"]  = std::move(verses);
        out << root.dump(2);
        if (!out.good()) return false;
    }
    fs::rename(tmp, file, ec);
    if (ec) {
        fs::remove(file, ec);
        ec.clear();
        fs::rename(tmp, file, ec);
    }
    return !ec;
}

} // namespace ProyecThor::UI::BibleEdits
