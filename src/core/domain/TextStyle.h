#pragma once
// Parámetros de un estilo de texto de proyección (espejo de SlintApp::SavedTextStyle,
// sin dependencias de Slint). Se usa en StyleStore y en ScreenRegistry.
#include <nlohmann/json.hpp>

#include <cstdint>
#include <string>

namespace proyecthor::core {

struct TextStyle {
    std::string name;
    float       textSize     = 60.0f;
    float       marginH      = 64.0f;
    float       lyricsPosX   = 0.5f;
    float       lyricsPosY   = 0.5f;
    float       lyricsWidth  = 0.90f;
    float       lyricsHeight = 0.55f;

    // Índice (referencia bíblica)
    bool        indexEnabled    = true;
    float       indexPosX       = 0.5f;
    float       indexPosY       = 0.86f;
    float       indexWidth      = 0.50f;
    float       indexHeight     = 0.14f;
    float       indexSize       = 30.0f;
    int         indexAlign      = 1;
    int         indexFontFamIdx = 0;
    std::string indexFontName;
    int         indexFontWtIdx  = 1;
    uint8_t     indexColorR = 251, indexColorG = 191, indexColorB = 36;
    bool        indexShadow    = true;
    bool        indexOutline   = false;
    bool        indexGlow      = false;
    bool        indexBoxBg     = true;
    bool        indexUppercase = false;

    // Letra
    int         textAlign  = 1;   // 0=izq, 1=centro, 2=der
    int         textValign = 1;
    uint8_t     colorR = 255, colorG = 255, colorB = 255;
    int         fontFamIdx = 0;
    std::string fontName;
    int         fontWtIdx  = 1;
    bool        shadow    = true;
    bool        outline   = false;
    bool        glow      = false;
    bool        neon      = false;
    bool        text3d    = false;
    bool        underline = false;
    bool        uppercase = false;
    bool        boxBg     = false;
    int         textFitMode = 0; // 0=Normal, 1=Auto-Achicar, 2=Auto-Cortar en bloques

    bool operator==(const TextStyle& o) const;
    bool operator!=(const TextStyle& o) const { return !(*this == o); }

    // Mismo formato que settings_slint.json ("savedStyles" / "screenStyles[].style").
    nlohmann::json toJson() const;
    // Tolerante: campos ausentes/erróneos conservan los de `base`.
    static TextStyle fromJson(const nlohmann::json& j, const TextStyle& base);
    static TextStyle fromJson(const nlohmann::json& j);
};

} // namespace proyecthor::core
