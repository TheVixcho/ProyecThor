#pragma once
// Seguir una canción por el sonido (no por las palabras): el audio se resume en
// vectores de 12 notas (cromas) y se busca en qué punto de una grabación de
// referencia encajan los últimos segundos. Lógica pura, sin hilos ni E/S de audio.
#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace proyecthor {
namespace core {

constexpr int kFollowRate   = 16000;   // Hz, mono, s16
constexpr int kFollowWindow = 4096;    // muestras por análisis
constexpr int kFollowHop    = 1600;    // 10 cromas por segundo
constexpr double kFollowFps = static_cast<double>(kFollowRate) / kFollowHop;

using Chroma = std::array<float, 12>;  // media 0 y norma 1; todo ceros = silencio

class ChromaExtractor {
public:
    void Push(const int16_t* samples, size_t count, std::vector<Chroma>& out);
    void Reset() { m_Buffer.clear(); }
private:
    std::vector<int16_t> m_Buffer;
};

struct FollowSong {
    std::string         id;
    std::vector<Chroma> frames;
};

struct FollowState {
    int    song   = -1;    // índice en la lista; -1 = todavía no se sabe
    double posSec = 0;     // posición estimada en la referencia
    double score  = 0;     // parecido del último intento (0..1)
    int    shift  = 0;     // semitonos por encima de la referencia (0..11)
};

class AudioFollower {
public:
    void SetSongs(std::vector<FollowSong> songs);
    // Audio nuevo; devuelve dónde cree que va. Recalcula una vez por segundo y
    // entre medias avanza la posición con el propio audio.
    const FollowState& Feed(const std::vector<Chroma>& frames);

private:
    struct Hit { int song = -1; size_t end = 0; double score = 0, rival = 0; int shift = 0; };
    Hit Search(int onlySong, size_t from, size_t to, const std::vector<int>& shifts) const;
    std::vector<int> LikelyShifts() const;   // tonos en los que vale la pena buscar
    void Analyze();

    std::vector<FollowSong> m_Songs;
    std::vector<Chroma>     m_Live;       // últimos segundos oídos
    FollowState             m_State;
    int    m_SinceAnalyze = 0;
    int    m_CandSong     = -1;           // candidato pendiente de confirmar
    double m_CandPos      = 0;
    int    m_CandShift    = 0;
    int    m_Misses       = 0;
    int    m_Elsewhere    = 0;
};

// De la salida (en inglés) de `pactl list sink-inputs` y `pactl list sinks short`,
// el monitor por donde de verdad suena algo; vacío = usar el predeterminado.
std::string PickActiveMonitor(const std::string& sinkInputs, const std::string& sinksShort);

// Formato de la huella en disco.
std::string SerializeChroma(const std::vector<Chroma>& frames);
bool ParseChroma(const std::string& data, std::vector<Chroma>& out);

} // namespace core
} // namespace proyecthor
