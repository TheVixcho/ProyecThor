#pragma once
// Persistencia de pantallas y estilos en settings_slint.json (C++ puro, sin Slint).
// Migra el formato histórico ("screenStyles" por posición con assignedStyleIdx/useOwnStyle) al
// ScreenRegistry y escribe un formato compatible hacia atrás (histórico + "screenRegistry").
#include "ScreenRegistry.h"
#include "StyleStore.h"

#include <nlohmann/json.hpp>

namespace proyecthor::core {

// Carga las pantallas desde `settings`. Prefiere "screenRegistry" (ids estables); si no existe migra
// "screenStyles". `fallback` es el estilo global de la UI: base de cada pantalla en el formato histórico
// (Stage con letra 40) y estilo de la sala por defecto. Las referencias a estilos inexistentes pasan a
// "personalizado". Garantiza la sala por defecto "Sala 2 / Lobby" si no hay ninguna sala. Deja el destino
// en "Todas" y Público inspeccionado.
void loadScreenRegistry(const nlohmann::json& settings, const StyleStore& styles,
                        const TextStyle& fallback, ScreenRegistry& reg);

// Escribe en `settings` "screenStyles" (formato histórico, legible por versiones anteriores) y
// "screenRegistry" (autoritativo para esta versión).
void saveScreenRegistry(const ScreenRegistry& reg, const StyleStore& styles, nlohmann::json& settings);

} // namespace proyecthor::core
