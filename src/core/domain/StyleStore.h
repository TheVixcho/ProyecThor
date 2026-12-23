#pragma once
// Lista de estilos de texto guardados (C++ puro). Sustituye a m_SavedStyles y a la parte de dominio de
// SaveThemeFileToDisk/LoadThemeFilesFromDisk/ApplyCustomStyleToScreen. Las pantallas referencian un
// estilo por NOMBRE (estable ante borrados), no por índice.
#include "ScreenRegistry.h"
#include "TextStyle.h"

#include <nlohmann/json.hpp>

#include <string>
#include <vector>

namespace proyecthor::core {

class StyleStore {
public:
    // ── Consulta ────────────────────────────────────────────────────────────
    size_t size() const { return styles_.size(); }
    const std::vector<TextStyle>& styles() const { return styles_; }
    const TextStyle* find(const std::string& name) const; // sin distinguir mayúsculas ASCII
    int  indexOf(const std::string& name) const;          // -1 si no existe
    std::vector<std::string> names() const;

    // ── Edición ─────────────────────────────────────────────────────────────
    // Añade el estilo con nombre único (vacío → "Estilo N"). Devuelve el nombre final.
    std::string add(TextStyle st);
    // Reemplaza los parámetros del estilo `name` (conserva su nombre). false si no existe.
    bool update(const std::string& name, const TextStyle& st);
    // Renombra con nombre único; devuelve el nombre final o "" si no existe/vacío.
    std::string rename(const std::string& oldName, const std::string& newName);
    bool remove(const std::string& name);

    // ── Con pantallas (ScreenRegistry) ──────────────────────────────────────
    // Aplica el estilo guardado a una pantalla (o kAllScreens). Mismas reglas que ScreenRegistry::applyStyle.
    bool applyToScreen(ScreenRegistry& reg, const std::string& name, int screenId) const;
    // Edita un estilo y reaplica el cambio a las pantallas que lo usan. Devuelve cuántas se refrescaron (-1 si no existe).
    int  updateAndRefresh(ScreenRegistry& reg, const std::string& name, const TextStyle& st);
    // Borra el estilo; las pantallas que lo usaban conservan sus parámetros pero quedan como personalizadas.
    bool removeAndForget(ScreenRegistry& reg, const std::string& name);
    // Renombra y actualiza las referencias de las pantallas. Devuelve el nombre final o "".
    std::string renameAndRelink(ScreenRegistry& reg, const std::string& oldName, const std::string& newName);
    // Estilo guardado asignado a una pantalla (nullptr si es personalizado).
    const TextStyle* styleOfScreen(const ScreenRegistry& reg, int screenId) const;

    // ── Persistencia ────────────────────────────────────────────────────────
    nlohmann::json toJson() const;                 // array, igual que "savedStyles" de settings_slint.json
    void fromJson(const nlohmann::json& arr);      // tolerante: ignora entradas inválidas, deduplica nombres

    // Formato .theme (clave=valor por línea). No guarda marginH (igual que el actual).
    static std::string toThemeText(const TextStyle& st);
    // false si el texto no contiene ninguna clave reconocida. `themeName` pasa a ser el nombre del estilo.
    static bool fromThemeText(const std::string& text, const std::string& themeName, TextStyle& out);

private:
    std::vector<std::string> allNames(const std::string& exceptName = "") const;
    std::vector<TextStyle> styles_;
};

} // namespace proyecthor::core
