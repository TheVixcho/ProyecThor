#include "Shortcuts.h"

namespace proyecthor {

namespace {

// Decodifica un único punto de código UTF-8. Devuelve false si el texto no es
// exactamente un carácter.
bool DecodeSingleCodepoint(const std::string& s, char32_t& out) {
    if (s.empty()) return false;
    const auto* p = reinterpret_cast<const unsigned char*>(s.data());
    size_t len = 0;
    if (p[0] < 0x80)              { out = p[0]; len = 1; }
    else if ((p[0] >> 5) == 0x6)  { out = p[0] & 0x1F; len = 2; }
    else if ((p[0] >> 4) == 0xE)  { out = p[0] & 0x0F; len = 3; }
    else if ((p[0] >> 3) == 0x1E) { out = p[0] & 0x07; len = 4; }
    else return false;
    if (s.size() != len) return false;
    for (size_t i = 1; i < len; ++i) {
        if ((p[i] & 0xC0) != 0x80) return false;
        out = (out << 6) | (p[i] & 0x3F);
    }
    return true;
}

// Nombre visible de la tecla (sin modificadores), o "" si no es asignable.
std::string KeyName(char32_t cp, bool ctrl) {
    switch (cp) {
        case 0x08: return "Retroceso";
        case 0x09: case 0x19: return "Tab";
        case 0x0A: case 0x0D: return "Intro";
        case 0x1B: return "Esc";
        case 0x20: return "Espacio";
        case 0x7F: return "Supr";
        case 0xF700: return "↑";
        case 0xF701: return "↓";
        case 0xF702: return "←";
        case 0xF703: return "→";
        case 0xF727: return "Insert";
        case 0xF729: return "Inicio";
        case 0xF72B: return "Fin";
        case 0xF72C: return "RePág";
        case 0xF72D: return "AvPág";
        default: break;
    }
    if (cp >= 0xF704 && cp <= 0xF71B) return "F" + std::to_string(cp - 0xF704 + 1);
    // Modificadores sueltos (Shift, Ctrl, Alt, Meta, CapsLock…): no asignables
    if (cp >= 0x10 && cp <= 0x18) return "";
    // Algunos backends entregan Ctrl+letra como carácter de control (0x01..0x1A)
    if (ctrl && cp >= 0x01 && cp <= 0x1A) return std::string(1, static_cast<char>('A' + cp - 1));
    if (cp < 0x20) return "";
    if (cp >= 0xF700 && cp <= 0xF8FF) return ""; // resto de teclas especiales
    if (cp < 0x80) {
        char c = static_cast<char>(cp);
        if (c >= 'a' && c <= 'z') c = static_cast<char>(c - 'a' + 'A');
        return std::string(1, c);
    }
    // Carácter no ASCII (ñ, ç…): se guarda tal cual en UTF-8
    std::string out;
    if (cp < 0x800) {
        out += static_cast<char>(0xC0 | (cp >> 6));
        out += static_cast<char>(0x80 | (cp & 0x3F));
    } else if (cp < 0x10000) {
        out += static_cast<char>(0xE0 | (cp >> 12));
        out += static_cast<char>(0x80 | ((cp >> 6) & 0x3F));
        out += static_cast<char>(0x80 | (cp & 0x3F));
    } else {
        out += static_cast<char>(0xF0 | (cp >> 18));
        out += static_cast<char>(0x80 | ((cp >> 12) & 0x3F));
        out += static_cast<char>(0x80 | ((cp >> 6) & 0x3F));
        out += static_cast<char>(0x80 | (cp & 0x3F));
    }
    return out;
}

} // namespace

std::string NormalizeKeyCombo(const std::string& text, bool ctrl, bool shift, bool alt) {
    char32_t cp = 0;
    if (!DecodeSingleCodepoint(text, cp)) return "";
    const std::string key = KeyName(cp, ctrl);
    if (key.empty()) return "";
    std::string combo;
    if (ctrl)  combo += "Ctrl+";
    if (alt)   combo += "Alt+";
    if (shift) combo += "Shift+";
    return combo + key;
}

const std::vector<ShortcutAction>& ShortcutMap::Actions() {
    static const std::vector<ShortcutAction> kActions = {
        // En vivo
        { "live.prev",            "Anterior (diapositiva / página)",  "En vivo", "RePág" },
        { "live.next",            "Siguiente (diapositiva / página)", "En vivo", "AvPág" },
        { "live.clear-text",      "Quitar texto",                     "En vivo", "F1" },
        { "live.clear-bg",        "Quitar fondo",                     "En vivo", "F2" },
        { "live.clear-overlay",   "Quitar overlay",                   "En vivo", "F3" },
        { "live.freeze",          "Congelar / descongelar salida",    "En vivo", "F4" },
        { "live.clear-all",       "Borrar todo",                      "En vivo", "F5" },
        { "live.alert-public",    "Mostrar aviso en Público",         "En vivo", "" },
        { "live.clear-alerts",    "Quitar avisos",                    "En vivo", "F6" },
        { "live.lock",            "Bloquear / desbloquear salida",    "En vivo", "F7" },
        { "live.toggle-audience", "Abrir / cerrar salida Público",    "En vivo", "Ctrl+Shift+P" },
        { "live.toggle-stage",    "Abrir / cerrar Stage Display",     "En vivo", "Ctrl+Shift+S" },
        { "live.target-all",      "Enviar a todas las pantallas",     "En vivo", "" },
        { "live.target-public",   "Enviar solo a Público",            "En vivo", "" },
        { "live.target-lan",      "Enviar solo a LAN",                "En vivo", "" },
        { "live.target-stage",    "Enviar solo a Stage",              "En vivo", "" },
        // Ver
        { "view.live-monitor",    "Mostrar / ocultar Vista en vivo",  "Ver", "Ctrl+L" },
        { "view.pin-live",        "Fijar Vista en vivo en la columna","Ver", "" },
        { "view.sidebar",         "Desplegar / plegar las secciones", "Ver", "Ctrl+B" },
        { "view.island",          "Minimizar la Barra En Vivo",       "Ver", "" },
        // Navegación
        { "nav.library",          "Ir a Biblioteca",                  "Navegación", "Ctrl+1" },
        { "nav.songs",            "Ir a Canciones",                   "Navegación", "Ctrl+2" },
        { "nav.bible",            "Ir a Biblia",                      "Navegación", "Ctrl+3" },
        { "nav.media",            "Ir a Multimedia",                  "Navegación", "Ctrl+4" },
        { "nav.music",            "Ir a Música",                      "Navegación", "Ctrl+5" },
        { "nav.docs",             "Ir a Documentos",                  "Navegación", "Ctrl+6" },
        { "nav.styles",           "Ir a Estilos",                     "Navegación", "Ctrl+7" },
        { "nav.screens",          "Ir a Pantallas y salas",           "Navegación", "Ctrl+8" },
        { "nav.network",          "Ir a Red",                         "Navegación", "Ctrl+9" },
        { "nav.shaders",          "Ir a Shaders y EQ",                "Navegación", "" },
        { "nav.transitions",      "Ir a Transiciones",                "Navegación", "" },
        { "nav.overlays",         "Ir a Overlays",                    "Navegación", "" },
        { "nav.tiles",            "Ir a Tiles",                       "Navegación", "" },
        { "nav.capture",          "Ir a Captura",                     "Navegación", "" },
        { "nav.pads",             "Ir a Pads",                        "Navegación", "" },
        { "nav.alerts",           "Ir a Avisos",                      "Navegación", "" },
        { "nav.settings",         "Ir a Ajustes",                     "Navegación", "Ctrl+," },
        { "nav.help",             "Ir a Ayuda",                       "Navegación", "" },
        { "nav.debug",            "Ir a Consola de diagnóstico",      "Navegación", "" },
        // Archivo y edición
        { "file.services",        "Cultos y plantillas",              "Archivo", "Ctrl+Shift+O" },
        { "file.save-service",    "Guardar culto",                    "Archivo", "Ctrl+S" },
        { "file.new-song",        "Nueva canción",                    "Archivo", "Ctrl+N" },
        { "file.import",          "Importar archivo",                 "Archivo", "Ctrl+O" },
        { "file.import-bible",    "Importar Biblia",                  "Archivo", "" },
        { "file.import-doc",      "Importar documento / PDF",         "Archivo", "" },
        { "file.import-music",    "Importar música",                  "Archivo", "" },
        { "file.import-bg",       "Importar fondo",                   "Archivo", "" },
        { "file.import-overlay",  "Importar overlay PNG",             "Archivo", "" },
        { "file.scan",            "Escanear bibliotecas",             "Archivo", "Ctrl+R" },
        { "file.queue-add",       "Añadir selección a la cola",       "Archivo", "Ctrl+Intro" },
        { "file.clear-queue",     "Vaciar cola de letras",            "Archivo", "" },
        { "edit.song",            "Editar canción seleccionada",      "Archivo", "Ctrl+E" },
        { "edit.bible-favorite",  "Guardar versículo en favoritos",   "Archivo", "Ctrl+D" },
        { "edit.new-style",       "Nuevo estilo de texto",            "Archivo", "" },
        { "edit.new-clock",       "Nuevo overlay de reloj",           "Archivo", "" },
        { "edit.new-canvas",      "Nuevo overlay en lienzo",          "Archivo", "" },
        // Red y herramientas
        { "net.toggle-lan",       "Iniciar / detener transmisión LAN","Red y herramientas", "Ctrl+Shift+L" },
        { "net.toggle-chat",      "Iniciar / detener Chat LAN",       "Red y herramientas", "" },
        { "net.toggle-mobile",    "Iniciar / detener control celular","Red y herramientas", "" },
        { "tools.shortcuts",      "Abrir Atajos de teclado",          "Red y herramientas", "" },
        { "tools.perf",           "Modo rendimiento",                 "Red y herramientas", "" },
        { "tools.purge",          "Liberar memoria caché",            "Red y herramientas", "" },
    };
    return kActions;
}

const ShortcutAction* ShortcutMap::FindAction(const std::string& id) {
    for (const auto& a : Actions())
        if (id == a.id) return &a;
    return nullptr;
}

ShortcutMap::ShortcutMap() { ResetDefaults(); }

void ShortcutMap::ResetDefaults() {
    m_Keys.clear();
    for (const auto& a : Actions()) m_Keys[a.id] = a.defaultKeys;
    RebuildIndex();
}

void ShortcutMap::RebuildIndex() {
    m_ByCombo.clear();
    // Recorre en el orden de la tabla para que, ante un conflicto heredado de
    // un archivo editado a mano, gane la acción más importante (la primera).
    for (const auto& a : Actions()) {
        const auto it = m_Keys.find(a.id);
        if (it == m_Keys.end() || it->second.empty()) continue;
        m_ByCombo.emplace(it->second, a.id);
    }
}

std::string ShortcutMap::KeysFor(const std::string& actionId) const {
    const auto it = m_Keys.find(actionId);
    return it == m_Keys.end() ? std::string() : it->second;
}

std::string ShortcutMap::DisplayCombo(const std::string& combo) {
#ifdef __APPLE__
    // En macOS Slint entrega Cmd como "control"; se muestra con su símbolo.
    std::string out = combo;
    const std::string ctrl = "Ctrl+";
    for (size_t pos; (pos = out.find(ctrl)) != std::string::npos;) out.replace(pos, ctrl.size(), "⌘");
    return out;
#else
    return combo;
#endif
}

std::string ShortcutMap::DisplayFor(const std::string& actionId) const {
    return DisplayCombo(KeysFor(actionId));
}

std::string ShortcutMap::Resolve(const std::string& combo) const {
    if (combo.empty()) return {};
    const auto it = m_ByCombo.find(combo);
    return it == m_ByCombo.end() ? std::string() : it->second;
}

std::string ShortcutMap::Assign(const std::string& actionId, const std::string& combo) {
    if (combo.empty() || !FindAction(actionId)) return {};
    std::string displaced;
    const auto it = m_ByCombo.find(combo);
    if (it != m_ByCombo.end() && it->second != actionId) {
        displaced = it->second;
        m_Keys[displaced].clear();
    }
    m_Keys[actionId] = combo;
    RebuildIndex();
    return displaced;
}

void ShortcutMap::Clear(const std::string& actionId) {
    const auto it = m_Keys.find(actionId);
    if (it == m_Keys.end()) return;
    it->second.clear();
    RebuildIndex();
}

std::map<std::string, std::string> ShortcutMap::Overrides() const {
    std::map<std::string, std::string> out;
    for (const auto& a : Actions()) {
        const std::string cur = KeysFor(a.id);
        if (cur != a.defaultKeys) out[a.id] = cur;
    }
    return out;
}

void ShortcutMap::ApplyOverrides(const std::map<std::string, std::string>& overrides) {
    ResetDefaults();
    for (const auto& [id, keys] : overrides) {
        if (!FindAction(id)) continue; // acción retirada en una versión nueva
        // Si la combinación la usaba otra acción por defecto, esa la pierde.
        if (!keys.empty()) {
            for (auto& [otherId, otherKeys] : m_Keys)
                if (otherId != id && otherKeys == keys) otherKeys.clear();
        }
        m_Keys[id] = keys;
    }
    RebuildIndex();
}

} // namespace proyecthor
