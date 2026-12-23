#pragma once

// Búsqueda bíblica sin dependencias de UI:
//  - Normalización (minúsculas + sin acentos) para comparar "genesis" con "Génesis".
//  - Interpretación de citas mientras se escribe ("je 1:4", "1co13 4-7", "jn3:16").
//  - Sugerencias de libros/citas para el autocompletado.
//  - Búsqueda por palabras en toda la Biblia con índice precalculado.

#include <string>
#include <vector>
#include "BibleTypes.h"

namespace ProyecThor::Bible {

// Minúsculas ASCII + elimina acentos latinos (á→a, ñ→n, ç→c...). Si outMap no es
// nulo, outMap[i] = byte del texto original al que corresponde el byte i del resultado.
std::string Normalize(const std::string& utf8, std::vector<size_t>* outMap = nullptr);

struct ReferenceQuery {
    std::string      bookText;        // parte del libro tal como se escribió (normalizada)
    std::vector<int> bookCandidates;  // índices en BibleData::books, mejor primero
    int              chapter  = -1;   // 1-based, -1 si no se escribió
    int              verse    = -1;   // 1-based, -1 si no se escribió
    int              verseEnd = -1;   // rango "4-7", -1 si no hay
    // Todos los tramos de versículos: "3:16-18, 21" -> {16,18},{21,21}. El primero
    // coincide con verse/verseEnd. Vacío si no se escribió versículo.
    std::vector<std::pair<int, int>> ranges;
    bool             looksLikeReference = false; // hay un libro reconocible
};

// Versículos sueltos de los tramos, ordenados y sin repetir (máx. 500).
std::vector<int> ExpandRanges(const std::vector<std::pair<int, int>>& ranges);

// Lista compacta de números de versículo: {16,17,18,21} -> "16-18, 21".
std::string FormatVerseList(std::vector<int> verses);

// Interpreta una cita parcial o completa. Nunca lanza.
ReferenceQuery ParseReference(const ProyecThor::UI::BibleData& bible, const std::string& query);

// Libros cuyo nombre o abreviatura encaja con el texto (normalizado, sin espacios).
std::vector<int> MatchBooks(const ProyecThor::UI::BibleData& bible, const std::string& bookText);

// Cita encontrada dentro de un texto libre (notas del sermón).
struct FoundReference {
    ReferenceQuery query;   // ya interpretada; bookCandidates.front() es el libro
    std::string    source;  // trozo del texto original ("Ro 8:28-30")
};

// Extrae todas las citas de un texto libre, en orden:
// "Jn 3:16, Ro 8:28-30 y luego Sal 23:1-4" -> 3 citas. Ignora números sueltos
// y palabras que no sean libros. Solo devuelve citas con capítulo válido.
std::vector<FoundReference> ExtractReferences(const ProyecThor::UI::BibleData& bible, const std::string& text);

struct WordHit {
    int         book    = -1;
    int         chapter = -1;  // índice 0-based en BookData::chapters
    int         verse   = -1;  // índice 0-based en ChapterData::verses
    std::string before;        // contexto previo (recortado, con "…")
    std::string match;         // texto exacto que coincide (con sus acentos originales)
    std::string after;         // contexto posterior (recortado, con "…")
};

// Índice de búsqueda: textos normalizados de cada versículo, calculados una sola vez
// al cargar la Biblia para que buscar mientras se escribe sea instantáneo.
class WordIndex {
public:
    void Build(const ProyecThor::UI::BibleData& bible);
    void UpdateVerse(const ProyecThor::UI::BibleData& bible, int book, int chapter, int verse);
    bool Empty() const { return m_Entries.empty(); }

    // Busca todas las palabras (AND, en cualquier orden) o una frase exacta entre comillas.
    // Devuelve como máximo `limit` resultados; outTotal recibe el total encontrado.
    // scope: 0=toda la Biblia, 1=AT, 2=NT, 3=solo el libro scopeBook.
    std::vector<WordHit> Search(const ProyecThor::UI::BibleData& bible, const std::string& query,
                                int limit, int& outTotal, int scope = 0, int scopeBook = -1) const;

private:
    struct Entry { int book, chapter, verse; std::string norm; };
    std::vector<Entry> m_Entries;
};

} // namespace ProyecThor::Bible
