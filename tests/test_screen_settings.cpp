// Pruebas de la migración/persistencia de pantallas y estilos (ScreenSettings): formato histórico de
// settings_slint.json → ScreenRegistry, y ida y vuelta compatible hacia atrás.
#include "ptest.h"
#include "ScreenSettings.h"

using namespace proyecthor::core;
using nlohmann::json;

namespace {

TextStyle fallbackStyle() {
    TextStyle s;
    s.textSize = 72.0f;
    s.colorR = 10; s.colorG = 20; s.colorB = 30;
    return s;
}

StyleStore twoStyles() {
    StyleStore st;
    TextStyle a; a.name = "Clásico"; a.textSize = 50;
    TextStyle b; b.name = "Noche";   b.textSize = 66;
    st.add(a); st.add(b);
    return st;
}

// Ejemplo del formato HISTÓRICO que escribía SavePersistedState (ids = posición, índices de estilo).
json legacySettings() {
    return json::parse(R"JSON({
      "savedStyles": [ {"name":"Clásico","textSize":50}, {"name":"Noche","textSize":66} ],
      "screenStyles": [
        {"id":0,"name":"Público Principal","assignedStyleIdx":0,"useOwnStyle":false,"style":{"name":"Clásico","textSize":50,"uppercase":true}},
        {"id":1,"name":"LAN / Smart TV (8080)","assignedStyleIdx":1,"useOwnStyle":true,"style":{"name":"Noche","textSize":66}},
        {"id":2,"name":"Stage / Escenario","assignedStyleIdx":-1,"useOwnStyle":false,"style":{"textSize":40}},
        {"id":3,"name":"Sala 2 / Lobby","assignedStyleIdx":-1,"useOwnStyle":false,"style":{"textSize":50}},
        {"id":4,"name":"Capilla","assignedStyleIdx":1,"useOwnStyle":true,"style":{"name":"Noche","textSize":66,"colorR":200}}
      ]
    })JSON");
}

} // namespace

TEST(ScreenSettings_MigratesLegacyFormat) {
    ScreenRegistry reg;
    loadScreenRegistry(legacySettings(), twoStyles(), fallbackStyle(), reg);

    REQUIRE_EQ(reg.size(), size_t(5));
    const auto* pub = reg.find(0);
    CHECK_EQ(pub->styleName, std::string("Clásico"));
    CHECK(!pub->ownStyle);
    CHECK(pub->style.uppercase);
    CHECK_EQ(pub->style.textSize, 50.0f);

    const auto* lan = reg.find(1);
    CHECK_EQ(lan->styleName, std::string("Noche"));
    CHECK(lan->ownStyle);

    const auto* stage = reg.find(2);
    CHECK_EQ(stage->styleName, std::string(""));
    CHECK_EQ(stage->style.textSize, 40.0f);

    const auto* room = reg.find(4);
    REQUIRE(room != nullptr);
    CHECK_EQ(room->name, std::string("Capilla"));
    CHECK(room->isRoom());
    CHECK(room->ownStyle);
    CHECK_EQ(room->styleName, std::string("Noche"));
    CHECK_EQ(room->style.colorR, uint8_t(200));
    // Los campos que no están en el JSON salen del estilo global (como hacía el código anterior)
    CHECK_EQ(room->style.colorG, uint8_t(20));

    // Destino "Todas" y Público inspeccionado tras cargar; la sala siguiente no reutiliza el id 4
    CHECK(reg.targetsAll());
    CHECK_EQ(reg.inspected(), 0);
    CHECK_EQ(reg.createRoom("Nueva"), 5);
}

TEST(ScreenSettings_LegacyWithoutOwnStyleKeyInfersFromAssignment) {
    json j = legacySettings();
    j["screenStyles"][1].erase("useOwnStyle"); // LAN asignada a otro estilo que Público → propia
    j["screenStyles"][3]["assignedStyleIdx"] = 0; // Sala igual que Público → sigue a Público
    j["screenStyles"][3].erase("useOwnStyle");
    ScreenRegistry reg;
    loadScreenRegistry(j, twoStyles(), fallbackStyle(), reg);
    CHECK(reg.find(1)->ownStyle);
    CHECK(!reg.find(3)->ownStyle);
}

TEST(ScreenSettings_LegacyInvalidStyleIndexBecomesCustom) {
    json j = legacySettings();
    j["screenStyles"][1]["assignedStyleIdx"] = 9; // índice fuera de rango
    ScreenRegistry reg;
    loadScreenRegistry(j, twoStyles(), fallbackStyle(), reg);
    CHECK_EQ(reg.find(1)->styleName, std::string(""));
}

TEST(ScreenSettings_NoScreenStylesUsesGlobalStyleAndDefaultRoom) {
    ScreenRegistry reg;
    loadScreenRegistry(json::object(), StyleStore(), fallbackStyle(), reg);
    REQUIRE_EQ(reg.size(), size_t(4)); // Público, LAN, Stage + "Sala 2 / Lobby"
    CHECK_EQ(reg.find(0)->style.textSize, 72.0f);
    CHECK_EQ(reg.find(1)->style.colorB, uint8_t(30));
    CHECK_EQ(reg.find(2)->style.textSize, 40.0f);
    CHECK_EQ(reg.find(3)->name, std::string("Sala 2 / Lobby"));
    CHECK_EQ(reg.find(3)->style.textSize, 72.0f);
    CHECK(reg.find(3)->isRoom());
    CHECK(reg.targetsAll());
}

TEST(ScreenSettings_DeletedDefaultRoomIsRecreated) {
    json j = legacySettings();
    j["screenStyles"].erase(j["screenStyles"].begin() + 3, j["screenStyles"].end()); // solo 3 pantallas
    ScreenRegistry reg;
    loadScreenRegistry(j, twoStyles(), fallbackStyle(), reg);
    REQUIRE_EQ(reg.size(), size_t(4));
    CHECK_EQ(reg.screens().back().name, std::string("Sala 2 / Lobby"));
}

TEST(ScreenSettings_RoundTripKeepsStableIdsAndStyleNames) {
    StyleStore styles = twoStyles();
    ScreenRegistry reg;
    loadScreenRegistry(legacySettings(), styles, fallbackStyle(), reg);
    reg.deleteRoom(3);          // ids restantes: 0,1,2,4 (el 4 conserva su id)
    reg.createRoom("Otra");     // id 5

    json out = json::object();
    saveScreenRegistry(reg, styles, out);

    ScreenRegistry back;
    loadScreenRegistry(json::parse(out.dump()), styles, fallbackStyle(), back);
    REQUIRE_EQ(back.size(), size_t(5));
    CHECK_EQ(back.idAt(3), 4);
    CHECK_EQ(back.idAt(4), 5);
    CHECK_EQ(back.find(4)->name, std::string("Capilla"));
    CHECK_EQ(back.find(4)->styleName, std::string("Noche"));
    CHECK(back.find(4)->ownStyle);
    CHECK_EQ(back.createRoom("X"), 6);
}

TEST(ScreenSettings_WritesBackwardCompatibleLegacyArray) {
    StyleStore styles = twoStyles();
    ScreenRegistry reg;
    loadScreenRegistry(legacySettings(), styles, fallbackStyle(), reg);
    json out = json::object();
    saveScreenRegistry(reg, styles, out);

    // Una versión anterior solo lee "screenStyles": id=posición, assignedStyleIdx y useOwnStyle
    REQUIRE(out["screenStyles"].is_array());
    REQUIRE_EQ(out["screenStyles"].size(), size_t(5));
    CHECK_EQ(out["screenStyles"][1]["assignedStyleIdx"].get<int>(), 1);
    CHECK_EQ(out["screenStyles"][0]["assignedStyleIdx"].get<int>(), 0);
    CHECK_EQ(out["screenStyles"][2]["assignedStyleIdx"].get<int>(), -1);
    CHECK(out["screenStyles"][1]["useOwnStyle"].get<bool>());
    CHECK_EQ(out["screenStyles"][4]["name"].get<std::string>(), std::string("Capilla"));
    CHECK(out["screenStyles"][4]["style"].contains("textSize"));
    CHECK(out["screenRegistry"].is_object());
}

TEST(ScreenSettings_RenamedStyleKeepsAssignmentByName) {
    StyleStore styles = twoStyles();
    ScreenRegistry reg;
    loadScreenRegistry(legacySettings(), styles, fallbackStyle(), reg);
    // Borrar el estilo 0 desplazaba los índices antes; por nombre la LAN sigue en "Noche"
    styles.removeAndForget(reg, "Clásico");
    json out = json::object();
    saveScreenRegistry(reg, styles, out);
    CHECK_EQ(out["screenStyles"][0]["assignedStyleIdx"].get<int>(), -1);
    CHECK_EQ(out["screenStyles"][1]["assignedStyleIdx"].get<int>(), 0); // "Noche" ahora es el índice 0
}

TEST(ScreenSettings_ThemeFileRoundTripKeepsValuesWithinRounding) {
    TextStyle st; st.name = "T"; st.textSize = 77; st.colorR = 100; st.colorG = 33; st.colorB = 255;
    st.indexColorR = 251; st.indexColorG = 191; st.indexColorB = 36; st.shadow = false; st.neon = true;
    TextStyle back;
    REQUIRE(StyleStore::fromThemeText(StyleStore::toThemeText(st), "T", back));
    CHECK_EQ(back.colorR, uint8_t(100));
    CHECK_EQ(back.colorG, uint8_t(33));
    CHECK_EQ(back.colorB, uint8_t(255));
    CHECK_EQ(back.indexColorG, uint8_t(191));
    CHECK_EQ(back.textSize, 77.0f);
    CHECK(!back.shadow);
    CHECK(back.neon);
}

TEST(ScreenSettings_ReadsExistingThemeFileFromPreviousVersion) {
    // Contenido tal como lo escribía SaveThemeFileToDisk (precisión 6 de ostream)
    const std::string legacy =
        "lyricsPosX=0.5\nlyricsPosY=0.5\nlyricsSizeW=0.9\nlyricsSizeH=0.55\nlyricsSize=60\n"
        "lyricsHAlign=1\nlyricsVAlign=1\nlyricsColor=1,0.392157,0.0392157,1\nindexEnabled=1\n"
        "indexColor=0.984314,0.74902,0.141176,1\nlyricsFont=Ubuntu\nslintShadow=1\nslintTextFit=2\n";
    TextStyle st;
    REQUIRE(StyleStore::fromThemeText(legacy, "Viejo", st));
    CHECK_EQ(st.name, std::string("Viejo"));
    CHECK_EQ(st.colorR, uint8_t(255));
    CHECK_EQ(st.colorG, uint8_t(100));  // 0.392157*255 = 100.00003 → 100
    CHECK_EQ(st.colorB, uint8_t(10));
    CHECK_EQ(st.fontName, std::string("Ubuntu"));
    CHECK_EQ(st.textFitMode, 2);
}
