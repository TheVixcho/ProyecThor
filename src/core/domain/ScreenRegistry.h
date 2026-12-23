#pragma once
// Registro de pantallas/salidas (C++ puro, sin Slint). Sustituye a SlintApp::m_Screens +
// m_InspectedScreenIdx + m_OutputTargetMode + IsScreenTargeted + Create/DeleteExtraScreen.
//
// Ids ESTABLES: 0=Público, 1=LAN, 2=Stage; las salas extra reciben ids >= 3 que no se
// reutilizan al borrar (a diferencia del índice del vector, que sí se desplaza).
#include "TextStyle.h"

#include <nlohmann/json.hpp>

#include <string>
#include <vector>

namespace proyecthor::core {

enum class ScreenId : int { Public = 0, Lan = 1, Stage = 2 };
constexpr int kFirstRoomId = 3;
constexpr int kAllScreens  = -1; // "todas" en destino y en aplicar estilo

constexpr int toInt(ScreenId id) { return static_cast<int>(id); }

enum class ScreenRole { Public, Lan, Stage, Room };

struct ScreenState {
    int         id = 0;
    std::string name;
    std::string roleBadge;
    ScreenRole  role = ScreenRole::Room;

    // Salida
    bool live   = false; // salida encendida (ventana/servidor activo)
    bool frozen = false; // congelada (mantiene el último fotograma)

    // Texto en vivo
    std::string rawText, rawRef;
    std::string displayText, displayRef; // con mayúsculas según el estilo
    bool        liveIsBible = false;
    std::string alertText;

    // Fondo
    std::string bgName = "Sin fondo";
    std::string bgPath;
    bool        bgIsVideo  = false;
    bool        bgIsStatic = false;

    // Overlay
    std::string overlayName = "Sin overlay";
    std::string overlayPath;
    std::string overlayId; // id del overlay de lienzo (.ptoverlay), vacío si es PNG/ninguno
    bool        overlayAboveText = false;

    // Estilo
    TextStyle   style;
    std::string styleName;      // estilo guardado asignado ("" = personalizado/predeterminado)
    bool        ownStyle = false; // true = independiente (no sigue ni afecta a Público)

    bool isRoom() const { return role == ScreenRole::Room; }
};

class ScreenRegistry {
public:
    ScreenRegistry(); // crea Público, LAN y Stage (Stage con tamaño de letra 40)

    // ── Consulta ────────────────────────────────────────────────────────────
    size_t size() const { return screens_.size(); }
    const std::vector<ScreenState>& screens() const { return screens_; }
    const ScreenState* find(int id) const;
    ScreenState*       find(int id);
    int  indexOf(int id) const; // posición en screens() o -1
    int  idAt(int index) const; // id en esa posición o -1
    bool contains(int id) const { return find(id) != nullptr; }
    bool isRoom(int id) const;

    // ── Salas extra ─────────────────────────────────────────────────────────
    // Crea una sala (nombre recortado y único; vacío → "Sala N"). Copia el estilo de Público,
    // la deja inspeccionada y como destino único. Devuelve su id.
    int  createRoom(const std::string& name);
    // Solo salas (id >= 3). Si era la inspeccionada vuelve a Público; si era el destino, a "Todas".
    bool deleteRoom(int id);
    bool renameRoom(int id, const std::string& name); // nombre único entre todas las pantallas

    // ── Inspección y destino ────────────────────────────────────────────────
    bool inspect(int id);
    int  inspected() const { return inspected_; }

    void setTargetAll();
    bool setTargetScreen(int id); // destino único; también inspecciona esa pantalla
    bool targetsAll() const { return target_ == kAllScreens; }
    int  targetScreen() const { return target_; } // kAllScreens si son todas
    bool isTargeted(int id) const;
    std::vector<int> targetedIds() const;
    // Código histórico de SlintApp::m_OutputTargetMode: 0=Todas, 1=Público, 2=LAN, 3=Stage, 4+=salas
    // (índice+1 en el vector, no id estable).
    int  legacyTargetMode() const;
    bool setTargetFromLegacyMode(int mode);

    // ── En vivo / congelado ─────────────────────────────────────────────────
    bool setLive(int id, bool on);
    bool isLive(int id) const;
    std::vector<int> liveIds() const;
    bool setFrozen(int id, bool frozen);
    bool isFrozen(int id) const;

    // ── Contenido ───────────────────────────────────────────────────────────
    bool setLiveText(int id, const std::string& text, const std::string& ref, bool isBible);
    int  setLiveTextTargeted(const std::string& text, const std::string& ref, bool isBible); // nº de pantallas
    int  clearTextTargeted();
    bool setBackground(int id, const std::string& name, const std::string& path, bool isVideo, bool isStatic);
    bool clearBackground(int id);
    bool setOverlay(int id, const std::string& name, const std::string& path,
                    const std::string& overlayId, bool aboveText);
    bool clearOverlay(int id);
    bool setAlert(int id, const std::string& text);
    // Copia desde Público texto, fondo, overlay y alerta (conserva el estilo del destino). No vale para Público.
    bool cloneFromPublic(int id);

    // ── Estilo ──────────────────────────────────────────────────────────────
    // screenId == kAllScreens: todas (no cambia ownStyle). Público: solo Público.
    // Otra pantalla: activa ownStyle y no toca a las demás.
    bool applyStyle(int screenId, const TextStyle& st, const std::string& styleName);
    // Activa/desactiva el estilo propio (no vale para Público). Al desactivar copia el de Público.
    bool setOwnStyle(int id, bool enabled);
    // Reaplica `st` a todas las pantallas que usan el estilo guardado `styleName`; devuelve cuántas.
    int  refreshStyleUsers(const std::string& styleName, const TextStyle& st);
    // Al borrar/renombrar un estilo guardado: desasigna ("" ) o renombra la referencia.
    int  forgetStyle(const std::string& styleName);
    int  renameStyleRef(const std::string& oldName, const std::string& newName);
    std::vector<int> screensUsingStyle(const std::string& styleName) const;

    // ── Persistencia (solo lo persistible: salas, estilos, ownStyle) ─────────
    nlohmann::json toJson() const;
    // Tolerante: JSON viejo/corrupto → deja el estado por defecto y devuelve false si no es un objeto.
    bool fromJson(const nlohmann::json& j);

private:
    ScreenState makeRoom(int id, const std::string& name) const;
    std::vector<std::string> allNames(int exceptId = -2) const;
    void applyStyleInternal(ScreenState& sc, const TextStyle& st, const std::string& styleName);
    void refreshDisplay(ScreenState& sc) const;

    std::vector<ScreenState> screens_;
    int inspected_   = toInt(ScreenId::Public);
    int target_      = kAllScreens;
    int nextRoomId_  = kFirstRoomId;
};

} // namespace proyecthor::core
