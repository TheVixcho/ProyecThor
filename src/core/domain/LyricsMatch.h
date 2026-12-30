#pragma once
// Reconoce cuál de MIS canciones se está cantando a partir de lo que se entiende
// (transcripción con errores) y por dónde van. Lógica pura.
#include <string>
#include <vector>

namespace proyecthor {
namespace core {

// Palabras en minúsculas, sin acentos ni signos.
std::vector<std::string> LyricWords(const std::string& text);

struct MatchSong {
    std::string              name;
    std::vector<std::string> blocks;   // estrofas, en orden
};

struct VoiceMatch {
    int    song = -1, block = -1;   // block = estrofa del final de lo oído
    int    words = 0;               // palabras oídas que cuadran
    double confidence = 0;          // 0..1: parte de lo oído que explica la canción
    double margin = 0;              // ventaja sobre la segunda canción distinta
    int    position = -1;           // palabra de la canción donde acaba lo oído
    int    wordsLeft = 0;           // palabras de esa estrofa aún sin cantar
    bool Sure() const { return words >= 4 && confidence >= 0.34 && margin >= 0.05; }
};

class LyricsMatcher {
public:
    void SetSongs(std::vector<MatchSong> songs);
    bool Empty() const { return m_Songs.empty(); }
    const MatchSong& Song(int i) const { return m_Songs[static_cast<size_t>(i)]; }
    // currentSong/currentPosition (-1 = ninguna): a igualdad se prefiere seguir.
    VoiceMatch Find(const std::string& heard, int currentSong = -1, int currentPosition = -1) const;

private:
    struct Indexed {
        std::vector<int> words, block;   // id de cada palabra y su estrofa
    };
    std::vector<MatchSong>   m_Songs;
    std::vector<Indexed>     m_Index;
    std::vector<std::string> m_Vocab;
    std::vector<double>      m_Weight;   // palabras raras pesan más
};

} // namespace core
} // namespace proyecthor
