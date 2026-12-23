#include "StyleStore.h"

#include "JsonSafe.h"
#include "Naming.h"

#include <algorithm>
#include <cmath>
#include <sstream>

namespace proyecthor::core {

namespace js = jsonsafe;

const TextStyle* StyleStore::find(const std::string& name) const {
    const int i = indexOf(name);
    return i < 0 ? nullptr : &styles_[static_cast<size_t>(i)];
}

int StyleStore::indexOf(const std::string& name) const {
    for (size_t i = 0; i < styles_.size(); ++i)
        if (equalsIgnoreCaseAscii(styles_[i].name, name)) return static_cast<int>(i);
    return -1;
}

std::vector<std::string> StyleStore::names() const {
    std::vector<std::string> out;
    out.reserve(styles_.size());
    for (const auto& s : styles_) out.push_back(s.name);
    return out;
}

std::vector<std::string> StyleStore::allNames(const std::string& exceptName) const {
    std::vector<std::string> out;
    for (const auto& s : styles_)
        if (exceptName.empty() || !equalsIgnoreCaseAscii(s.name, exceptName)) out.push_back(s.name);
    return out;
}

std::string StyleStore::add(TextStyle st) {
    std::string base = js::trim(st.name);
    if (base.empty()) base = "Estilo " + std::to_string(styles_.size() + 1);
    st.name = uniqueName(allNames(), base);
    styles_.push_back(std::move(st));
    return styles_.back().name;
}

bool StyleStore::update(const std::string& name, const TextStyle& st) {
    const int i = indexOf(name);
    if (i < 0) return false;
    TextStyle copy = st;
    copy.name = styles_[static_cast<size_t>(i)].name; // el nombre no cambia al editar parámetros
    styles_[static_cast<size_t>(i)] = std::move(copy);
    return true;
}

std::string StyleStore::rename(const std::string& oldName, const std::string& newName) {
    const int i = indexOf(oldName);
    const std::string clean = js::trim(newName);
    if (i < 0 || clean.empty()) return "";
    auto& s = styles_[static_cast<size_t>(i)];
    s.name = uniqueName(allNames(s.name), clean);
    return s.name;
}

bool StyleStore::remove(const std::string& name) {
    const int i = indexOf(name);
    if (i < 0) return false;
    styles_.erase(styles_.begin() + i);
    return true;
}

// ── Con pantallas ───────────────────────────────────────────────────────────

bool StyleStore::applyToScreen(ScreenRegistry& reg, const std::string& name, int screenId) const {
    const TextStyle* st = find(name);
    if (!st) return false;
    return reg.applyStyle(screenId, *st, st->name);
}

int StyleStore::updateAndRefresh(ScreenRegistry& reg, const std::string& name, const TextStyle& st) {
    const int i = indexOf(name);
    if (i < 0) return -1;
    update(name, st);
    const TextStyle& stored = styles_[static_cast<size_t>(i)];
    return reg.refreshStyleUsers(stored.name, stored);
}

bool StyleStore::removeAndForget(ScreenRegistry& reg, const std::string& name) {
    const int i = indexOf(name);
    if (i < 0) return false;
    const std::string real = styles_[static_cast<size_t>(i)].name;
    styles_.erase(styles_.begin() + i);
    reg.forgetStyle(real);
    return true;
}

std::string StyleStore::renameAndRelink(ScreenRegistry& reg, const std::string& oldName, const std::string& newName) {
    const int i = indexOf(oldName);
    if (i < 0) return "";
    const std::string real = styles_[static_cast<size_t>(i)].name;
    const std::string fin = rename(real, newName);
    if (fin.empty()) return "";
    reg.renameStyleRef(real, fin);
    return fin;
}

const TextStyle* StyleStore::styleOfScreen(const ScreenRegistry& reg, int screenId) const {
    const ScreenState* s = reg.find(screenId);
    if (!s || s->styleName.empty()) return nullptr;
    return find(s->styleName);
}

// ── Persistencia ────────────────────────────────────────────────────────────

nlohmann::json StyleStore::toJson() const {
    nlohmann::json arr = nlohmann::json::array();
    for (const auto& s : styles_) arr.push_back(s.toJson());
    return arr;
}

void StyleStore::fromJson(const nlohmann::json& arr) {
    styles_.clear();
    if (!arr.is_array()) return;
    for (const auto& item : arr) {
        if (!item.is_object()) continue;
        TextStyle st = TextStyle::fromJson(item);
        if (js::trim(st.name).empty()) continue; // sin nombre no se puede referenciar
        st.name = uniqueName(allNames(), st.name);
        styles_.push_back(std::move(st));
    }
}

// ── Formato .theme ──────────────────────────────────────────────────────────

namespace {

std::string fmtColor(uint8_t r, uint8_t g, uint8_t b) {
    std::ostringstream o;
    o.precision(9);
    o << (r / 255.0f) << "," << (g / 255.0f) << "," << (b / 255.0f) << ",1";
    return o.str();
}

bool parseColor(const std::string& v, uint8_t& r, uint8_t& g, uint8_t& b) {
    std::istringstream ss(v);
    std::string tok;
    float rgb[3];
    for (int c = 0; c < 3; ++c) {
        if (!std::getline(ss, tok, ',')) return false;
        try { rgb[c] = std::stof(tok); } catch (...) { return false; }
    }
    auto conv = [](float f) { return static_cast<uint8_t>(std::lround(std::clamp(f, 0.0f, 1.0f) * 255.0f)); };
    r = conv(rgb[0]); g = conv(rgb[1]); b = conv(rgb[2]);
    return true;
}

} // namespace

std::string StyleStore::toThemeText(const TextStyle& st) {
    std::ostringstream f;
    f.precision(9);
    auto b = [](bool v) { return v ? 1 : 0; };
    f << "lyricsPosX="  << st.lyricsPosX  << "\n";
    f << "lyricsPosY="  << st.lyricsPosY  << "\n";
    f << "lyricsSizeW=" << st.lyricsWidth << "\n";
    f << "lyricsSizeH=" << st.lyricsHeight << "\n";
    f << "lyricsSize="  << st.textSize    << "\n";
    f << "lyricsHAlign=" << st.textAlign  << "\n";
    f << "lyricsVAlign=" << st.textValign << "\n";
    f << "lyricsColor=" << fmtColor(st.colorR, st.colorG, st.colorB) << "\n";
    f << "indexEnabled=" << b(st.indexEnabled) << "\n";
    f << "indexPosX="   << st.indexPosX   << "\n";
    f << "indexPosY="   << st.indexPosY   << "\n";
    f << "indexWidth="  << st.indexWidth  << "\n";
    f << "indexSizeW="  << st.indexWidth  << "\n";
    f << "indexSizeH="  << st.indexHeight << "\n";
    f << "indexSize="   << st.indexSize   << "\n";
    f << "indexAlign="  << st.indexAlign  << "\n";
    f << "indexFontFam=" << st.indexFontFamIdx << "\n";
    f << "indexFontWt=" << st.indexFontWtIdx << "\n";
    f << "indexColor="  << fmtColor(st.indexColorR, st.indexColorG, st.indexColorB) << "\n";
    f << "indexShadow=" << b(st.indexShadow) << "\n";
    f << "indexOutline=" << b(st.indexOutline) << "\n";
    f << "indexGlow="   << b(st.indexGlow) << "\n";
    f << "indexBoxBg="  << b(st.indexBoxBg) << "\n";
    f << "indexUpper="  << b(st.indexUppercase) << "\n";
    f << "lyricsFont="  << st.fontName << "\n";
    f << "indexFont="   << st.indexFontName << "\n";
    f << "slintFontFam=" << st.fontFamIdx << "\n";
    f << "slintFontWt=" << st.fontWtIdx << "\n";
    f << "slintShadow=" << b(st.shadow) << "\n";
    f << "slintOutline=" << b(st.outline) << "\n";
    f << "slintGlow="   << b(st.glow) << "\n";
    f << "slintNeon="   << b(st.neon) << "\n";
    f << "slint3D="     << b(st.text3d) << "\n";
    f << "slintUnder="  << b(st.underline) << "\n";
    f << "slintUpper="  << b(st.uppercase) << "\n";
    f << "slintBoxBg="  << b(st.boxBg) << "\n";
    f << "slintTextFit=" << st.textFitMode << "\n";
    return f.str();
}

bool StyleStore::fromThemeText(const std::string& text, const std::string& themeName, TextStyle& out) {
    TextStyle st;
    st.name = themeName;
    int recognized = 0;
    std::istringstream in(text);
    std::string line;
    while (std::getline(in, line)) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        const auto eq = line.find('=');
        if (eq == std::string::npos) continue;
        const std::string k = line.substr(0, eq);
        const std::string v = line.substr(eq + 1);
        try {
            auto flag = [&] { return std::stoi(v) != 0; };
            bool ok = true;
            if      (k == "lyricsPosX")   st.lyricsPosX   = std::stof(v);
            else if (k == "lyricsPosY")   st.lyricsPosY   = std::stof(v);
            else if (k == "lyricsSizeW")  st.lyricsWidth  = std::stof(v);
            else if (k == "lyricsSizeH")  st.lyricsHeight = std::stof(v);
            else if (k == "lyricsSize" || k == "size") st.textSize = std::stof(v);
            else if (k == "lyricsHAlign") st.textAlign    = std::stoi(v);
            else if (k == "lyricsVAlign") st.textValign   = std::stoi(v);
            else if (k == "indexEnabled") st.indexEnabled = flag();
            else if (k == "indexPosX")    st.indexPosX    = std::stof(v);
            else if (k == "indexPosY")    st.indexPosY    = std::stof(v);
            else if (k == "indexWidth" || k == "indexSizeW")   st.indexWidth  = std::stof(v);
            else if (k == "indexHeight" || k == "indexSizeH")  st.indexHeight = std::stof(v);
            else if (k == "indexSize")    st.indexSize    = std::stof(v);
            else if (k == "indexAlign")   st.indexAlign   = std::stoi(v);
            else if (k == "indexFontFam") st.indexFontFamIdx = std::stoi(v);
            else if (k == "indexFontWt")  st.indexFontWtIdx  = std::stoi(v);
            else if (k == "indexShadow")  st.indexShadow  = flag();
            else if (k == "indexOutline") st.indexOutline = flag();
            else if (k == "indexGlow")    st.indexGlow    = flag();
            else if (k == "indexBoxBg")   st.indexBoxBg   = flag();
            else if (k == "indexUpper")   st.indexUppercase = flag();
            else if (k == "indexColor")   { if (!parseColor(v, st.indexColorR, st.indexColorG, st.indexColorB)) ok = false; }
            else if (k == "lyricsFont" || k == "font") st.fontName = v;
            else if (k == "indexFont")    st.indexFontName = v;
            else if (k == "slintFontFam") st.fontFamIdx = std::stoi(v);
            else if (k == "slintFontWt")  st.fontWtIdx  = std::stoi(v);
            else if (k == "slintShadow")  st.shadow     = flag();
            else if (k == "slintOutline") st.outline    = flag();
            else if (k == "slintGlow")    st.glow       = flag();
            else if (k == "slintNeon")    st.neon       = flag();
            else if (k == "slint3D")      st.text3d     = flag();
            else if (k == "slintUnder")   st.underline  = flag();
            else if (k == "slintUpper")   st.uppercase  = flag();
            else if (k == "slintBoxBg")   st.boxBg      = flag();
            else if (k == "slintTextFit") st.textFitMode = std::clamp(std::stoi(v), 0, 2);
            else if (k == "lyricsColor" || k == "color") { if (!parseColor(v, st.colorR, st.colorG, st.colorB)) ok = false; }
            else ok = false;
            if (ok) ++recognized;
        } catch (...) {
            // línea con valor no numérico: se ignora, igual que el lector actual
        }
    }
    if (recognized == 0) return false;
    out = std::move(st);
    return true;
}

} // namespace proyecthor::core
