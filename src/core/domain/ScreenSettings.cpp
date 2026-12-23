#include "ScreenSettings.h"

#include "JsonSafe.h"

#include <algorithm>

namespace proyecthor::core {

namespace js = jsonsafe;

void loadScreenRegistry(const nlohmann::json& settings, const StyleStore& styles,
                        const TextStyle& fallback, ScreenRegistry& reg) {
    if (settings.is_object() && settings.contains("screenRegistry") && settings["screenRegistry"].is_object()) {
        reg.fromJson(settings["screenRegistry"]);
    } else {
        // Formato histórico: cada pantalla parte del estilo global y se le superponen los campos
        // guardados; assignedStyleIdx (índice en savedStyles) pasa a styleName (nombre).
        const auto& list = styles.styles();
        auto nameOfIdx = [&](int idx) -> std::string {
            return (idx >= 0 && idx < static_cast<int>(list.size())) ? list[static_cast<size_t>(idx)].name
                                                                    : std::string();
        };
        const nlohmann::json none = nlohmann::json::array();
        const nlohmann::json& src =
            (settings.is_object() && settings.contains("screenStyles") && settings["screenStyles"].is_array())
                ? settings["screenStyles"] : none;

        nlohmann::json arr = nlohmann::json::array();
        const int n = std::max<int>(kFirstRoomId, static_cast<int>(src.size()));
        int publicAssigned = -1;
        for (int pos = 0; pos < n; ++pos) {
            const nlohmann::json item = pos < static_cast<int>(src.size()) ? src[static_cast<size_t>(pos)]
                                                                           : nlohmann::json::object();
            const bool obj = item.is_object();
            TextStyle base = fallback;
            if (pos == toInt(ScreenId::Stage)) base.textSize = 40.0f; // Stage clásico
            nlohmann::json style = base.toJson();
            if (obj && item.contains("style") && item["style"].is_object()) style.update(item["style"]);

            int aIdx = obj ? js::get<int>(item, "assignedStyleIdx", -1) : -1;
            if (nameOfIdx(aIdx).empty()) aIdx = -1;
            if (pos == 0) publicAssigned = aIdx;
            bool own = false;
            if (pos > 0) {
                if (obj && item.contains("useOwnStyle")) own = js::get<bool>(item, "useOwnStyle", false);
                else own = (aIdx != publicAssigned); // sin dato explícito: propio si difiere de Público
            }
            arr.push_back({
                {"id", pos}, // en el formato histórico la posición es el id
                {"name", obj ? js::get<std::string>(item, "name", "") : std::string()},
                {"styleName", nameOfIdx(aIdx)},
                {"ownStyle", own},
                {"style", std::move(style)},
            });
        }
        reg.fromJson(nlohmann::json{{"screenStyles", std::move(arr)}});
    }

    // Referencias a estilos guardados que ya no existen → personalizado (se conservan los parámetros).
    for (const auto& ls : std::vector<ScreenState>(reg.screens())) {
        if (!ls.styleName.empty() && styles.indexOf(ls.styleName) < 0) {
            if (auto* s = reg.find(ls.id)) s->styleName.clear();
        }
    }
    // La sala por defecto siempre existe (comportamiento anterior a migrar al registro).
    if (reg.size() <= static_cast<size_t>(kFirstRoomId)) {
        const int id = reg.createRoom("Sala 2 / Lobby");
        if (auto* room = reg.find(id)) {
            room->style     = fallback;
            room->styleName.clear();
            room->ownStyle  = false;
        }
    }
    reg.setTargetAll();
    reg.inspect(toInt(ScreenId::Public));
}

void saveScreenRegistry(const ScreenRegistry& reg, const StyleStore& styles, nlohmann::json& settings) {
    nlohmann::json arr = nlohmann::json::array();
    int pos = 0;
    for (const auto& ls : reg.screens()) {
        arr.push_back({
            {"id", pos++}, // formato histórico: id == posición
            {"name", ls.name},
            {"assignedStyleIdx", styles.indexOf(ls.styleName)},
            {"useOwnStyle", ls.ownStyle},
            {"style", ls.style.toJson()},
        });
    }
    settings["screenStyles"]   = std::move(arr);
    settings["screenRegistry"] = reg.toJson();
}

} // namespace proyecthor::core
