#pragma once
// ProyecThor — Atajos de teclado configurables.
//
// Cada acción de la interfaz tiene un identificador estable ("live.clear-text",
// "nav.bible"…) que MainWindow.run-action() despacha. Este módulo guarda qué
// combinación de teclas dispara cada acción, resuelve eventos de teclado y
// persiste solo las diferencias con los valores por defecto.
#include <map>
#include <string>
#include <vector>

namespace proyecthor {

struct ShortcutAction {
    const char* id;
    const char* label;        // texto en español para Ajustes › Atajos
    const char* group;        // agrupación visual
    const char* defaultKeys;  // combinación por defecto ("" = sin atajo)
};

// Convierte un evento de teclado de Slint (texto + modificadores) en una
// combinación canónica, p. ej. "Ctrl+Shift+P", "F1", "AvPág".
// Devuelve "" si la tecla es solo un modificador o no se puede asignar.
std::string NormalizeKeyCombo(const std::string& text, bool ctrl, bool shift, bool alt);

class ShortcutMap {
public:
    ShortcutMap();

    static const std::vector<ShortcutAction>& Actions();
    static const ShortcutAction* FindAction(const std::string& id);

    std::string KeysFor(const std::string& actionId) const;
    // Texto para mostrar en la interfaz (en macOS, "Ctrl" se muestra como "⌘").
    std::string DisplayFor(const std::string& actionId) const;
    // Acción asociada a la combinación, o "" si no hay ninguna.
    std::string Resolve(const std::string& combo) const;

    // Asigna la combinación. Si ya pertenecía a otra acción se le quita y se
    // devuelve el id de esa acción (para avisar al usuario); si no, "".
    std::string Assign(const std::string& actionId, const std::string& combo);
    void Clear(const std::string& actionId);
    void ResetDefaults();

    // Persistencia: solo lo que difiere del valor por defecto ("" = sin atajo).
    std::map<std::string, std::string> Overrides() const;
    void ApplyOverrides(const std::map<std::string, std::string>& overrides);

    static std::string DisplayCombo(const std::string& combo);

private:
    void RebuildIndex();

    std::map<std::string, std::string> m_Keys;     // acción → combinación
    std::map<std::string, std::string> m_ByCombo;  // combinación → acción
};

} // namespace proyecthor
