#pragma once
// Letras sincronizadas (formato LRC, como las de lrclib.net): lectura de los
// resultados y correspondencia entre tiempos y diapositivas. Lógica pura.
#include <cstdint>
#include <string>
#include <vector>

namespace proyecthor {
namespace core {

struct LyricsHit {
    std::string title, artist;
    std::string plain;            // letra sin tiempos
    std::string synced;           // LRC; vacío si no hay tiempos
    double      durationSec = 0;  // 0 = desconocida
};

// Respuesta de /api/search. false si no es la lista JSON esperada.
bool ParseLyricsSearch(const std::string& json, std::vector<LyricsHit>& out);

struct LrcLine {
    int64_t     timeMs = 0;
    std::string text;
};
std::vector<LrcLine> ParseLrc(const std::string& lrc);

struct SlideCue {
    int64_t timeMs = 0;
    int     slide  = 0;
};

// Un aviso por cada línea cantada que se reconoce en alguna diapositiva. Busca
// hacia delante desde la última coincidencia y da la vuelta, así un coro escrito
// una sola vez vale para todas sus repeticiones.
std::vector<SlideCue> BuildSlideTimeline(const std::vector<LrcLine>& lines,
                                         const std::vector<std::string>& slides);

// Diapositiva que toca en ese instante; -1 antes de la primera línea cantada.
int SlideAt(const std::vector<SlideCue>& timeline, int64_t posMs);

} // namespace core
} // namespace proyecthor
