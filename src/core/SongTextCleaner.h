#pragma once
// Limpieza y formato automático de letras de canciones (texto UTF-8 plano).
// Sin dependencias de Slint: lógica pura y testeable.
#include <string>

namespace ProyecThor {

struct SongCleanOptions {
    bool removeParens        = true;   // "Aleluya (x2)" -> "Aleluya"
    bool removeBrackets      = false;  // "[Am] Santo" -> "Santo" (acordes / indicaciones)
    bool removeSectionLabels = false;  // quita líneas "(Coro)", "[Estribillo]", "Verso 2:"
    bool removeMarks         = true;   // "//", "/", "||", ":||:", "x2", "2x"
    bool removeBullets       = true;   // viñetas, guiones y numeración inicial ("1. ", "- ")
    int  linesPerSlide       = 0;      // 0 = Auto; 1..4 = líneas por diapositiva
};

// Devuelve el texto limpio. Siempre normaliza espacios (dobles, extremos, tabuladores,
// NBSP) y comprime líneas en blanco. Las cabeceras "Autor:/Título:" iniciales se conservan.
// Las etiquetas de estrofa ("[Coro]", "Verso 2") se respetan salvo removeSectionLabels.
std::string CleanSongText(const std::string& text, const SongCleanOptions& opt);

// ¿La línea es una etiqueta de estrofa ("Coro", "Verso 2:", "Puente"...)? Sin delimitadores.
bool IsSongSectionName(const std::string& s);

// ¿Es UTF-8 válido? (para no tocar archivos en otras codificaciones al importar)
bool IsValidUtf8(const std::string& s);

} // namespace ProyecThor
