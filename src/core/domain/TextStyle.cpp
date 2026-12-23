#include "TextStyle.h"

#include "JsonSafe.h"

#include <algorithm>

namespace proyecthor::core {

namespace js = jsonsafe;

bool TextStyle::operator==(const TextStyle& o) const {
    return toJson() == o.toJson();
}

nlohmann::json TextStyle::toJson() const {
    return {
        {"name", name}, {"textSize", textSize}, {"marginH", marginH},
        {"lyricsPosX", lyricsPosX}, {"lyricsPosY", lyricsPosY},
        {"lyricsWidth", lyricsWidth}, {"lyricsHeight", lyricsHeight},
        {"indexEnabled", indexEnabled}, {"indexPosX", indexPosX}, {"indexPosY", indexPosY},
        {"indexWidth", indexWidth}, {"indexHeight", indexHeight}, {"indexSize", indexSize},
        {"indexAlign", indexAlign}, {"indexFontFamIdx", indexFontFamIdx},
        {"indexFontName", indexFontName}, {"indexFontWtIdx", indexFontWtIdx},
        {"indexColorR", indexColorR}, {"indexColorG", indexColorG}, {"indexColorB", indexColorB},
        {"indexShadow", indexShadow}, {"indexOutline", indexOutline}, {"indexGlow", indexGlow},
        {"indexBoxBg", indexBoxBg}, {"indexUppercase", indexUppercase},
        {"textAlign", textAlign}, {"textValign", textValign},
        {"colorR", colorR}, {"colorG", colorG}, {"colorB", colorB},
        {"fontFamIdx", fontFamIdx}, {"fontName", fontName}, {"fontWtIdx", fontWtIdx},
        {"shadow", shadow}, {"outline", outline}, {"glow", glow},
        {"neon", neon}, {"text3d", text3d}, {"underline", underline},
        {"uppercase", uppercase}, {"boxBg", boxBg}, {"textFitMode", textFitMode},
    };
}

TextStyle TextStyle::fromJson(const nlohmann::json& j) { return fromJson(j, TextStyle{}); }

TextStyle TextStyle::fromJson(const nlohmann::json& j, const TextStyle& base) {
    TextStyle s = base;
    if (!j.is_object()) return s;
    s.name            = js::get<std::string>(j, "name", base.name);
    s.textSize        = js::get<float>(j, "textSize", base.textSize);
    s.marginH         = js::get<float>(j, "marginH", base.marginH);
    s.lyricsPosX      = js::get<float>(j, "lyricsPosX", base.lyricsPosX);
    s.lyricsPosY      = js::get<float>(j, "lyricsPosY", base.lyricsPosY);
    s.lyricsWidth     = js::get<float>(j, "lyricsWidth", base.lyricsWidth);
    s.lyricsHeight    = js::get<float>(j, "lyricsHeight", base.lyricsHeight);
    s.indexEnabled    = js::get<bool>(j, "indexEnabled", base.indexEnabled);
    s.indexPosX       = js::get<float>(j, "indexPosX", base.indexPosX);
    s.indexPosY       = js::get<float>(j, "indexPosY", base.indexPosY);
    s.indexWidth      = js::get<float>(j, "indexWidth", base.indexWidth);
    s.indexHeight     = js::get<float>(j, "indexHeight", base.indexHeight);
    s.indexSize       = js::get<float>(j, "indexSize", base.indexSize);
    s.indexAlign      = js::get<int>(j, "indexAlign", base.indexAlign);
    s.indexFontFamIdx = js::get<int>(j, "indexFontFamIdx", base.indexFontFamIdx);
    s.indexFontName   = js::get<std::string>(j, "indexFontName", base.indexFontName);
    s.indexFontWtIdx  = js::get<int>(j, "indexFontWtIdx", base.indexFontWtIdx);
    s.indexColorR     = js::get<uint8_t>(j, "indexColorR", base.indexColorR);
    s.indexColorG     = js::get<uint8_t>(j, "indexColorG", base.indexColorG);
    s.indexColorB     = js::get<uint8_t>(j, "indexColorB", base.indexColorB);
    s.indexShadow     = js::get<bool>(j, "indexShadow", base.indexShadow);
    s.indexOutline    = js::get<bool>(j, "indexOutline", base.indexOutline);
    s.indexGlow       = js::get<bool>(j, "indexGlow", base.indexGlow);
    s.indexBoxBg      = js::get<bool>(j, "indexBoxBg", base.indexBoxBg);
    s.indexUppercase  = js::get<bool>(j, "indexUppercase", base.indexUppercase);
    s.textAlign       = js::get<int>(j, "textAlign", base.textAlign);
    s.textValign      = js::get<int>(j, "textValign", base.textValign);
    s.colorR          = js::get<uint8_t>(j, "colorR", base.colorR);
    s.colorG          = js::get<uint8_t>(j, "colorG", base.colorG);
    s.colorB          = js::get<uint8_t>(j, "colorB", base.colorB);
    s.fontFamIdx      = js::get<int>(j, "fontFamIdx", base.fontFamIdx);
    s.fontName        = js::get<std::string>(j, "fontName", base.fontName);
    s.fontWtIdx       = js::get<int>(j, "fontWtIdx", base.fontWtIdx);
    s.shadow          = js::get<bool>(j, "shadow", base.shadow);
    s.outline         = js::get<bool>(j, "outline", base.outline);
    s.glow            = js::get<bool>(j, "glow", base.glow);
    s.neon            = js::get<bool>(j, "neon", base.neon);
    s.text3d          = js::get<bool>(j, "text3d", base.text3d);
    s.underline       = js::get<bool>(j, "underline", base.underline);
    s.uppercase       = js::get<bool>(j, "uppercase", base.uppercase);
    s.boxBg           = js::get<bool>(j, "boxBg", base.boxBg);
    s.textFitMode     = std::clamp(js::get<int>(j, "textFitMode", base.textFitMode), 0, 2);
    return s;
}

} // namespace proyecthor::core
