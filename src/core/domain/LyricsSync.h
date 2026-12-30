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

// Lo que CancionesAuto recuerda de una canción entre sesiones.
struct SongMemory {
    int       delay  = 10;       // décimas de segundo; + = antes
    bool      chosen = false;    // la letra la eligió el usuario
    LyricsHit hit;               // letra guardada; synced vacío = ninguna
};
std::string SongMemoryFile(const std::string& key);   // nombre de archivo estable
std::string SerializeSongMemory(const std::string& key, const SongMemory& memory);
bool ParseSongMemory(const std::string& json, const std::string& key, SongMemory& out);

// Respuesta de `songrec audio-file-to-recognized-song` (la de Shazam).
struct RecognizedSong {
    std::string title, artist;
    double      offsetSec = 0;   // segundo de la canción donde empieza lo grabado
};
bool ParseSongRec(const std::string& json, RecognizedSong& out);

// Idioma de una letra según sus palabras más comunes: 1 español, 2 inglés,
// 0 no se sabe (muy corta, mezclada u otro idioma).
int LyricsLanguage(const std::string& text);
// Deja solo las de ese idioma (0 = todas). Las que no se sabe, se quedan fuera.
void KeepLanguage(std::vector<LyricsHit>& hits, int language);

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

// ── Letra automática de lo que suena (como un widget de letras) ──
struct PlayerTrack {
    bool        playing = false;
    std::string artist, title;
    int64_t     positionMs = 0, lengthMs = 0;
};
// Salida de `playerctl -a metadata` con formato "status\tartist\ttitle\tposition\tlength"
// (tiempos en microsegundos). Prefiere el que suena y dice quién es el artista.
PlayerTrack PickPlayerTrack(const std::string& output);
// Texto de búsqueda sin la basura de los títulos de video.
std::string LyricsQuery(const std::string& artist, const std::string& title);
// Búsquedas a probar en orden, de la más completa a las partes sueltas del título.
std::vector<std::string> LyricsQueries(const std::string& artist, const std::string& title);
// ¿Es esa letra la de lo que suena? El título tiene que cuadrar y, entre título y
// artista, explicar al menos la mitad de lo que dice el reproductor.
bool HitMatches(const std::string& playing, const std::string& title, const std::string& artist);
// Qué parte de las palabras clave de `title` aparece (con alguna errata) en `text`.
double TitleScore(const std::string& text, const std::string& title, int* found = nullptr);
// La versión sincronizada cuya duración encaja; -1 si ninguna sirve.
int PickSyncedHit(const std::vector<LyricsHit>& hits, double lengthSec);
// El título de una canción de la biblioteca aparece en lo que dice el reproductor.
bool TitleMatches(const std::string& player, const std::string& title);
// Las estrofas propias con los tiempos de una letra sincronizada (cambios, no líneas).
struct LyricBlock;
std::vector<LyricBlock> BlocksFromSlides(const std::vector<LrcLine>& lines, const std::vector<std::string>& slides);

struct LyricBlock {
    int64_t     timeMs = 0;
    std::string text;            // vacío = parte instrumental
};
std::vector<LyricBlock> BuildLyricBlocks(const std::vector<LrcLine>& lines);

// Quita de la letra lo que no se canta: lo que va entre paréntesis o corchetes y las
// marcas de repetición «//». Las líneas que queden vacías desaparecen.
std::string CleanLyricText(const std::string& text, bool parentheses, bool slashes);

// Grabación de tiempos: apunta que en `timeMs` se pasó a `slide`. Repetir la misma no
// cuenta, y volver enseguida a la anterior deshace un pulsado por error.
void RecordCue(std::vector<SlideCue>& cues, int slide, int64_t timeMs);

// Modo híbrido (banda en vivo, sin pista): un reloj propio recorre los tiempos de
// la letra y el operador manda. Cada cambio manual lo vuelve a enganchar y, con
// dos cambios seguidos, se mide si la banda va más lenta o rápida que la grabación.
// Los instantes `nowMs` son de cualquier reloj monótono.
class HybridFollower {
public:
    HybridFollower() = default;
    explicit HybridFollower(const std::vector<SlideCue>& timeline);

    // El operador puso esta diapositiva: el reloj se engancha a su comienzo. Volver
    // una atrás justo después de un cambio automático (se adelantó) deja el reloj
    // en espera hasta el siguiente cambio manual.
    void OperatorSlide(int slide, int64_t nowMs);
    // La canción empieza ahora (desde el segundo 0, contando la introducción).
    void Start(int64_t nowMs);
    // Diapositiva que hay que mostrar ahora, o -1 si no toca cambiar. `leadMs`
    // adelanta el cambio para que dé tiempo a leer.
    int  Update(int64_t nowMs, int64_t leadMs);
    void TogglePause(int64_t nowMs);

    bool    Running() const { return m_Running; }
    int64_t MsToNext(int64_t nowMs, int64_t leadMs) const;  // -1 si no hay cambio previsto
    double  Tempo() const { return m_Factor; }              // >1: más lento que la grabación

private:
    double PosAt(int64_t nowMs) const;

    std::vector<SlideCue> m_Sections;   // un aviso por cada cambio de diapositiva
    int     m_Cur      = -1;
    bool    m_Running  = false;
    bool    m_Paused   = false;
    double  m_Factor   = 1.0;
    double  m_SongMs   = 0;             // posición de la canción en m_RealMs
    int64_t m_RealMs   = 0;
    int     m_PressIdx = -1;            // último enganche, para medir el tempo
    int64_t m_PressMs  = 0;
    int64_t m_AutoMs   = -1;            // cuándo avanzó solo por última vez
};

} // namespace core
} // namespace proyecthor
