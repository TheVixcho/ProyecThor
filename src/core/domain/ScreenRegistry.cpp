#include "ScreenRegistry.h"

#include "JsonSafe.h"
#include "Naming.h"

#include <algorithm>

namespace proyecthor::core {

namespace js = jsonsafe;

ScreenRegistry::ScreenRegistry() {
    ScreenState pub;
    pub.id        = toInt(ScreenId::Public);
    pub.name      = "Público Principal";
    pub.roleBadge = "HDMI / VENTANA";
    pub.role      = ScreenRole::Public;

    ScreenState lan;
    lan.id        = toInt(ScreenId::Lan);
    lan.name      = "LAN / Smart TV (8080)";
    lan.roleBadge = "RED WI-FI / LAN";
    lan.role      = ScreenRole::Lan;

    ScreenState stg;
    stg.id             = toInt(ScreenId::Stage);
    stg.name           = "Stage / Escenario";
    stg.roleBadge      = "MONITOR ESCENARIO";
    stg.role           = ScreenRole::Stage;
    stg.style.textSize = 40.0f; // por defecto el escenario usa letra más pequeña

    screens_.reserve(8);
    screens_.push_back(std::move(pub));
    screens_.push_back(std::move(lan));
    screens_.push_back(std::move(stg));
}

// ── Consulta ────────────────────────────────────────────────────────────────

const ScreenState* ScreenRegistry::find(int id) const {
    for (const auto& s : screens_)
        if (s.id == id) return &s;
    return nullptr;
}
ScreenState* ScreenRegistry::find(int id) {
    for (auto& s : screens_)
        if (s.id == id) return &s;
    return nullptr;
}
int ScreenRegistry::indexOf(int id) const {
    for (size_t i = 0; i < screens_.size(); ++i)
        if (screens_[i].id == id) return static_cast<int>(i);
    return -1;
}
int ScreenRegistry::idAt(int index) const {
    if (index < 0 || index >= static_cast<int>(screens_.size())) return -1;
    return screens_[static_cast<size_t>(index)].id;
}
bool ScreenRegistry::isRoom(int id) const {
    const auto* s = find(id);
    return s && s->isRoom();
}

std::vector<std::string> ScreenRegistry::allNames(int exceptId) const {
    std::vector<std::string> names;
    names.reserve(screens_.size());
    for (const auto& s : screens_)
        if (s.id != exceptId) names.push_back(s.name);
    return names;
}

// ── Salas ───────────────────────────────────────────────────────────────────

ScreenState ScreenRegistry::makeRoom(int id, const std::string& name) const {
    ScreenState room;
    room.id        = id;
    room.name      = name;
    room.roleBadge = "SALA INDEPENDIENTE";
    room.role      = ScreenRole::Room;
    room.style     = screens_.front().style; // hereda el estilo de Público, pero lo sigue
    room.styleName = screens_.front().styleName;
    room.ownStyle  = false;
    return room;
}

int ScreenRegistry::createRoom(const std::string& rawName) {
    std::string clean = js::trim(rawName);
    if (clean.empty()) clean = "Sala " + std::to_string(screens_.size());
    clean = uniqueName(allNames(), clean);

    const int id = nextRoomId_++;
    screens_.push_back(makeRoom(id, clean));
    inspected_ = id;
    target_    = id;
    return id;
}

bool ScreenRegistry::deleteRoom(int id) {
    if (id < kFirstRoomId) return false;
    const int idx = indexOf(id);
    if (idx < 0 || !screens_[static_cast<size_t>(idx)].isRoom()) return false;
    screens_.erase(screens_.begin() + idx);
    if (inspected_ == id) inspected_ = toInt(ScreenId::Public);
    if (target_ == id)    target_    = kAllScreens;
    return true;
}

bool ScreenRegistry::renameRoom(int id, const std::string& name) {
    auto* s = find(id);
    if (!s || !s->isRoom()) return false;
    const std::string clean = js::trim(name);
    if (clean.empty()) return false;
    s->name = uniqueName(allNames(id), clean);
    return true;
}

// ── Inspección y destino ────────────────────────────────────────────────────

bool ScreenRegistry::inspect(int id) {
    if (!contains(id)) return false;
    inspected_ = id;
    return true;
}

void ScreenRegistry::setTargetAll() { target_ = kAllScreens; }

bool ScreenRegistry::setTargetScreen(int id) {
    if (!contains(id)) return false;
    target_    = id;
    inspected_ = id;
    return true;
}

bool ScreenRegistry::isTargeted(int id) const {
    if (!contains(id)) return false;
    return target_ == kAllScreens || target_ == id;
}

std::vector<int> ScreenRegistry::targetedIds() const {
    std::vector<int> out;
    for (const auto& s : screens_)
        if (target_ == kAllScreens || target_ == s.id) out.push_back(s.id);
    return out;
}

int ScreenRegistry::legacyTargetMode() const {
    if (target_ == kAllScreens) return 0;
    return indexOf(target_) + 1;
}

bool ScreenRegistry::setTargetFromLegacyMode(int mode) {
    if (mode <= 0) { setTargetAll(); return true; }
    const int id = idAt(mode - 1);
    if (id < 0) return false;
    return setTargetScreen(id);
}

// ── En vivo ─────────────────────────────────────────────────────────────────

bool ScreenRegistry::setLive(int id, bool on) {
    auto* s = find(id);
    if (!s) return false;
    s->live = on;
    if (!on) s->frozen = false; // una salida apagada no puede estar congelada
    return true;
}
bool ScreenRegistry::isLive(int id) const {
    const auto* s = find(id);
    return s && s->live;
}
std::vector<int> ScreenRegistry::liveIds() const {
    std::vector<int> out;
    for (const auto& s : screens_)
        if (s.live) out.push_back(s.id);
    return out;
}
bool ScreenRegistry::setFrozen(int id, bool frozen) {
    auto* s = find(id);
    if (!s) return false;
    s->frozen = frozen;
    return true;
}
bool ScreenRegistry::isFrozen(int id) const {
    const auto* s = find(id);
    return s && s->frozen;
}

// ── Contenido ───────────────────────────────────────────────────────────────

void ScreenRegistry::refreshDisplay(ScreenState& sc) const {
    sc.displayText = sc.style.uppercase ? toUpperUtf8(sc.rawText) : sc.rawText;
    sc.displayRef  = (sc.liveIsBible && sc.style.indexUppercase) ? toUpperUtf8(sc.rawRef) : sc.rawRef;
}

bool ScreenRegistry::setLiveText(int id, const std::string& text, const std::string& ref, bool isBible) {
    auto* s = find(id);
    if (!s) return false;
    s->rawText     = text;
    s->rawRef      = ref;
    s->liveIsBible = isBible;
    refreshDisplay(*s);
    return true;
}

int ScreenRegistry::setLiveTextTargeted(const std::string& text, const std::string& ref, bool isBible) {
    int n = 0;
    for (auto& s : screens_) {
        if (!isTargeted(s.id)) continue;
        setLiveText(s.id, text, ref, isBible);
        ++n;
    }
    return n;
}

int ScreenRegistry::clearTextTargeted() {
    return setLiveTextTargeted("", "", false);
}

bool ScreenRegistry::setBackground(int id, const std::string& name, const std::string& path,
                                   bool isVideo, bool isStatic) {
    auto* s = find(id);
    if (!s) return false;
    s->bgName     = name.empty() ? "Sin fondo" : name;
    s->bgPath     = path;
    s->bgIsVideo  = isVideo;
    s->bgIsStatic = isStatic;
    return true;
}

bool ScreenRegistry::clearBackground(int id) { return setBackground(id, "", "", false, false); }

bool ScreenRegistry::setOverlay(int id, const std::string& name, const std::string& path,
                                const std::string& overlayId, bool aboveText) {
    auto* s = find(id);
    if (!s) return false;
    s->overlayName      = name.empty() ? "Sin overlay" : name;
    s->overlayPath      = path;
    s->overlayId        = overlayId;
    s->overlayAboveText = aboveText;
    return true;
}

bool ScreenRegistry::clearOverlay(int id) { return setOverlay(id, "", "", "", false); }

bool ScreenRegistry::setAlert(int id, const std::string& text) {
    auto* s = find(id);
    if (!s) return false;
    s->alertText = text;
    return true;
}

bool ScreenRegistry::cloneFromPublic(int id) {
    if (id == toInt(ScreenId::Public)) return false;
    auto* dst = find(id);
    if (!dst) return false;
    const ScreenState& pub = screens_.front();
    // Copias por valor antes de tocar `dst` (dst nunca es screens_.front(), pero así es robusto).
    const std::string text = pub.rawText, ref = pub.rawRef;
    const bool bible = pub.liveIsBible;
    setLiveText(id, text, ref, bible);
    dst->bgName = pub.bgName;  dst->bgPath = pub.bgPath;
    dst->bgIsVideo = pub.bgIsVideo;  dst->bgIsStatic = pub.bgIsStatic;
    dst->overlayName = pub.overlayName;  dst->overlayPath = pub.overlayPath;
    dst->overlayId = pub.overlayId;  dst->overlayAboveText = pub.overlayAboveText;
    dst->alertText = pub.alertText;
    return true;
}

// ── Estilo ──────────────────────────────────────────────────────────────────

void ScreenRegistry::applyStyleInternal(ScreenState& sc, const TextStyle& st, const std::string& styleName) {
    sc.style     = st;
    sc.styleName = styleName;
    refreshDisplay(sc);
}

bool ScreenRegistry::applyStyle(int screenId, const TextStyle& st, const std::string& styleName) {
    if (screenId == kAllScreens) {
        for (auto& s : screens_) applyStyleInternal(s, st, styleName);
        return true;
    }
    auto* s = find(screenId);
    if (!s) return false;
    if (s->id != toInt(ScreenId::Public)) s->ownStyle = true;
    applyStyleInternal(*s, st, styleName);
    return true;
}

bool ScreenRegistry::setOwnStyle(int id, bool enabled) {
    if (id == toInt(ScreenId::Public)) return false;
    auto* s = find(id);
    if (!s) return false;
    s->ownStyle = enabled;
    if (!enabled) {
        const ScreenState& pub = screens_.front();
        applyStyleInternal(*s, pub.style, pub.styleName);
    }
    return true;
}

int ScreenRegistry::refreshStyleUsers(const std::string& styleName, const TextStyle& st) {
    if (styleName.empty()) return 0;
    int n = 0;
    for (auto& s : screens_) {
        if (s.styleName != styleName) continue;
        applyStyleInternal(s, st, styleName);
        ++n;
    }
    return n;
}

int ScreenRegistry::forgetStyle(const std::string& styleName) {
    if (styleName.empty()) return 0;
    int n = 0;
    for (auto& s : screens_) {
        if (s.styleName != styleName) continue;
        s.styleName.clear(); // conserva los parámetros: queda como estilo personalizado
        ++n;
    }
    return n;
}

int ScreenRegistry::renameStyleRef(const std::string& oldName, const std::string& newName) {
    if (oldName.empty() || oldName == newName) return 0;
    int n = 0;
    for (auto& s : screens_) {
        if (s.styleName != oldName) continue;
        s.styleName = newName;
        ++n;
    }
    return n;
}

std::vector<int> ScreenRegistry::screensUsingStyle(const std::string& styleName) const {
    std::vector<int> out;
    if (styleName.empty()) return out;
    for (const auto& s : screens_)
        if (s.styleName == styleName) out.push_back(s.id);
    return out;
}

// ── Persistencia ────────────────────────────────────────────────────────────

nlohmann::json ScreenRegistry::toJson() const {
    nlohmann::json arr = nlohmann::json::array();
    for (const auto& s : screens_) {
        arr.push_back({
            {"id", s.id},
            {"name", s.name},
            {"ownStyle", s.ownStyle},
            {"styleName", s.styleName},
            {"style", s.style.toJson()},
        });
    }
    return {{"version", 1}, {"nextRoomId", nextRoomId_}, {"screens", std::move(arr)}};
}

bool ScreenRegistry::fromJson(const nlohmann::json& j) {
    if (!j.is_object()) return false;

    // Acepta el formato propio ("screens") y el histórico de settings_slint.json ("screenStyles").
    const nlohmann::json* arr = nullptr;
    if (j.contains("screens") && j["screens"].is_array()) arr = &j["screens"];
    else if (j.contains("screenStyles") && j["screenStyles"].is_array()) arr = &j["screenStyles"];

    ScreenRegistry fresh; // partimos de los valores por defecto
    int maxId = kFirstRoomId - 1;

    if (arr) {
        int pos = 0;
        for (const auto& item : *arr) {
            const int position = pos++;
            if (!item.is_object()) continue;
            const int id = js::get<int>(item, "id", position);
            if (id < 0) continue;

            ScreenState* sc = fresh.find(id);
            if (!sc) {
                if (id < kFirstRoomId) continue;
                // sala nueva
                std::string name = js::trim(js::get<std::string>(item, "name", ""));
                if (name.empty()) name = "Sala " + std::to_string(id);
                name = uniqueName(fresh.allNames(), name);
                fresh.screens_.push_back(fresh.makeRoom(id, name));
                sc = &fresh.screens_.back();
                maxId = std::max(maxId, id);
            }
            if (item.contains("style") && item["style"].is_object())
                sc->style = TextStyle::fromJson(item["style"], sc->style);
            sc->styleName = js::get<std::string>(item, "styleName", "");
            const bool own = item.contains("ownStyle") ? js::get<bool>(item, "ownStyle", false)
                                                       : js::get<bool>(item, "useOwnStyle", false);
            sc->ownStyle = (sc->id == toInt(ScreenId::Public)) ? false : own;
        }
    }

    fresh.nextRoomId_ = std::max(js::get<int>(j, "nextRoomId", kFirstRoomId), maxId + 1);
    fresh.nextRoomId_ = std::max(fresh.nextRoomId_, kFirstRoomId);
    *this = std::move(fresh);
    return true;
}

} // namespace proyecthor::core
