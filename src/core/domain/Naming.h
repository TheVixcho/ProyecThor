#pragma once
// Utilidades de texto del dominio (sin dependencias): nombres únicos y mayúsculas UTF-8.
#include <string>
#include <vector>

namespace proyecthor::core {

// Compara sin distinguir mayúsculas ASCII (suficiente para nombres de overlays/salas/estilos).
bool equalsIgnoreCaseAscii(const std::string& a, const std::string& b);

// Devuelve `base` si no está en `existing`; si no, "base (2)", "base (3)"… hasta encontrar uno libre.
// `base` vacío → "Sin nombre". Los espacios de los extremos se recortan.
std::string uniqueName(const std::vector<std::string>& existing, const std::string& base);

// Mayúsculas para UTF-8: ASCII y Latín-1 (áéíóúñü…). El resto de bytes se copia tal cual.
std::string toUpperUtf8(const std::string& s);

} // namespace proyecthor::core
