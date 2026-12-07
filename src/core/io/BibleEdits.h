#pragma once

// Correcciones de versículos guardadas aparte del XML original.
// El XML de cada Biblia nunca se reescribe (puede estar en una carpeta de solo
// lectura y lleva datos de copyright): las correcciones se guardan en
// <bibles>/edits/<nombre>.json y se aplican al cargar. Así se pueden revertir.

#include <map>
#include <string>
#include "BibleTypes.h"

namespace ProyecThor::UI::BibleEdits {

// Clave estable: "<libro canónico>.<capítulo>.<versículo>" (números, no índices).
std::string Key(int canonicalBook, int chapterNumber, int verseNumber);

// Aplica las correcciones guardadas para esta Biblia. `originals` recibe el texto
// original de cada versículo corregido (para poder restaurarlo).
void Apply(const std::string& biblePath, BibleData& bible,
           std::map<std::string, std::string>& originals);

// Guarda todos los versículos con edited == true. Devuelve false si no pudo escribir.
bool Save(const std::string& biblePath, const BibleData& bible);

} // namespace ProyecThor::UI::BibleEdits
