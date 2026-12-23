#pragma once
// Lectura tolerante de JSON para los módulos del dominio: un campo ausente, nulo
// o de tipo equivocado devuelve el valor por defecto en vez de lanzar excepción.
#include <nlohmann/json.hpp>

#include <algorithm>
#include <cstdint>
#include <limits>
#include <string>
#include <type_traits>

namespace proyecthor::core::jsonsafe {

template <class T>
inline T get(const nlohmann::json& j, const char* key, T def) {
    if (!j.is_object()) return def;
    auto it = j.find(key);
    if (it == j.end() || it->is_null()) return def;
    try {
        if constexpr (std::is_same_v<T, bool>) {
            if (it->is_boolean()) return it->get<bool>();
            if (it->is_number())  return it->get<double>() != 0.0;
            return def;
        } else if constexpr (std::is_same_v<T, std::string>) {
            return it->is_string() ? it->get<std::string>() : def;
        } else if constexpr (std::is_floating_point_v<T>) {
            return it->is_number() ? static_cast<T>(it->get<double>()) : def;
        } else {
            // enteros (incluye uint8_t): acepta números y los recorta al rango del tipo
            if (!it->is_number()) return def;
            const double v = it->get<double>();
            if (v != v) return def; // NaN
            const double lo = static_cast<double>(std::numeric_limits<T>::lowest());
            const double hi = static_cast<double>(std::numeric_limits<T>::max());
            return static_cast<T>(std::clamp(v, lo, hi));
        }
    } catch (...) {
        return def;
    }
}

inline std::string trim(const std::string& s) {
    size_t a = 0, b = s.size();
    while (a < b && (s[a] == ' ' || s[a] == '\t' || s[a] == '\r' || s[a] == '\n')) ++a;
    while (b > a && (s[b - 1] == ' ' || s[b - 1] == '\t' || s[b - 1] == '\r' || s[b - 1] == '\n')) --b;
    return s.substr(a, b - a);
}

} // namespace proyecthor::core::jsonsafe
