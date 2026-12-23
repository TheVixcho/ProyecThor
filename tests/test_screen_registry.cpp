// Pruebas de ScreenRegistry (dominio puro, sin Slint).
#include "ptest.h"
#include "ScreenRegistry.h"

using namespace proyecthor::core;

TEST(ScreenRegistry_FixedScreensHaveStableIds) {
    ScreenRegistry r;
    REQUIRE_EQ(r.size(), size_t(3));
    CHECK_EQ(r.screens()[0].id, toInt(ScreenId::Public));
    CHECK_EQ(r.screens()[1].id, toInt(ScreenId::Lan));
    CHECK_EQ(r.screens()[2].id, toInt(ScreenId::Stage));
    CHECK(r.screens()[0].role == ScreenRole::Public);
    CHECK(r.screens()[2].role == ScreenRole::Stage);
    CHECK_EQ(r.find(toInt(ScreenId::Stage))->style.textSize, 40.0f);
    CHECK(!r.isRoom(0));
    CHECK(!r.isRoom(2));
}

TEST(ScreenRegistry_CreateRoomAssignsIdAtLeast3AndSelectsIt) {
    ScreenRegistry r;
    const int id = r.createRoom("Lobby");
    CHECK_EQ(id, kFirstRoomId);
    CHECK(r.isRoom(id));
    CHECK_EQ(r.find(id)->name, std::string("Lobby"));
    CHECK_EQ(r.inspected(), id);
    CHECK_EQ(r.targetScreen(), id);
    CHECK(!r.targetsAll());
}

TEST(ScreenRegistry_RoomNamesAreTrimmedAndUnique) {
    ScreenRegistry r;
    const int a = r.createRoom("  Sala A  ");
    const int b = r.createRoom("Sala A");
    const int c = r.createRoom("sala a");
    CHECK_EQ(r.find(a)->name, std::string("Sala A"));
    CHECK_EQ(r.find(b)->name, std::string("Sala A (2)"));
    CHECK_EQ(r.find(c)->name, std::string("sala a (3)"));
    // No puede chocar con una pantalla fija
    const int d = r.createRoom("Stage / Escenario");
    CHECK_EQ(r.find(d)->name, std::string("Stage / Escenario (2)"));
}

TEST(ScreenRegistry_EmptyRoomNameGetsDefault) {
    ScreenRegistry r;
    const int id = r.createRoom("   ");
    CHECK_EQ(r.find(id)->name, std::string("Sala 3"));
}

TEST(ScreenRegistry_IdsNotReusedAfterDelete) {
    ScreenRegistry r;
    const int a = r.createRoom("A");
    const int b = r.createRoom("B");
    CHECK(r.deleteRoom(a));
    const int c = r.createRoom("C");
    CHECK(c != a);
    CHECK(c != b);
    CHECK_EQ(r.indexOf(b), 3); // el índice se desplaza, el id no
    CHECK_EQ(r.find(b)->name, std::string("B"));
}

TEST(ScreenRegistry_CannotDeleteFixedOrMissing) {
    ScreenRegistry r;
    CHECK(!r.deleteRoom(0));
    CHECK(!r.deleteRoom(1));
    CHECK(!r.deleteRoom(2));
    CHECK(!r.deleteRoom(99));
    CHECK_EQ(r.size(), size_t(3));
}

TEST(ScreenRegistry_DeleteInspectedRoomFallsBackToPublic) {
    ScreenRegistry r;
    const int a = r.createRoom("A");
    r.inspect(a);
    CHECK(r.deleteRoom(a));
    CHECK_EQ(r.inspected(), toInt(ScreenId::Public));
    CHECK(r.targetsAll()); // el destino era esa sala: vuelve a "Todas"
}

TEST(ScreenRegistry_DeleteOtherRoomKeepsInspectionAndTarget) {
    ScreenRegistry r;
    const int a = r.createRoom("A");
    const int b = r.createRoom("B");
    r.setTargetScreen(b);
    r.inspect(toInt(ScreenId::Lan));
    CHECK(r.deleteRoom(a));
    CHECK_EQ(r.inspected(), toInt(ScreenId::Lan));
    CHECK_EQ(r.targetScreen(), b);
}

TEST(ScreenRegistry_RenameRoom) {
    ScreenRegistry r;
    const int a = r.createRoom("A");
    r.createRoom("B");
    CHECK(r.renameRoom(a, "B"));
    CHECK_EQ(r.find(a)->name, std::string("B (2)"));
    CHECK(!r.renameRoom(a, "  "));
    CHECK(!r.renameRoom(0, "Otro")); // las fijas no se renombran
    CHECK(r.renameRoom(a, "B (2)")); // renombrar a su propio nombre no lo cambia
    CHECK_EQ(r.find(a)->name, std::string("B (2)"));
}

TEST(ScreenRegistry_TargetAllTargetsEverything) {
    ScreenRegistry r;
    r.createRoom("A");
    r.setTargetAll();
    for (const auto& s : r.screens()) CHECK(r.isTargeted(s.id));
    CHECK_EQ(r.targetedIds().size(), size_t(4));
}

TEST(ScreenRegistry_TargetSingleOnlyThatOne) {
    ScreenRegistry r;
    CHECK(r.setTargetScreen(toInt(ScreenId::Lan)));
    CHECK(!r.isTargeted(0));
    CHECK(r.isTargeted(1));
    CHECK(!r.isTargeted(2));
    CHECK_EQ(r.inspected(), 1);
    CHECK(!r.isTargeted(77)); // inexistente
    CHECK(!r.setTargetScreen(77));
}

TEST(ScreenRegistry_LegacyTargetModeRoundTrip) {
    ScreenRegistry r;
    r.createRoom("A");
    CHECK_EQ(r.legacyTargetMode(), 4); // sala A: índice 3 + 1
    r.setTargetAll();
    CHECK_EQ(r.legacyTargetMode(), 0);
    CHECK(r.setTargetFromLegacyMode(1));
    CHECK_EQ(r.targetScreen(), toInt(ScreenId::Public));
    CHECK(r.setTargetFromLegacyMode(3));
    CHECK_EQ(r.targetScreen(), toInt(ScreenId::Stage));
    CHECK(r.setTargetFromLegacyMode(4));
    CHECK_EQ(r.targetScreen(), kFirstRoomId);
    CHECK(!r.setTargetFromLegacyMode(9));
    CHECK(r.setTargetFromLegacyMode(0));
    CHECK(r.targetsAll());
}

TEST(ScreenRegistry_InspectValidatesId) {
    ScreenRegistry r;
    CHECK(r.inspect(2));
    CHECK_EQ(r.inspected(), 2);
    CHECK(!r.inspect(50));
    CHECK_EQ(r.inspected(), 2);
}

TEST(ScreenRegistry_LiveAndFrozenFlags) {
    ScreenRegistry r;
    CHECK(!r.isLive(0));
    CHECK(r.setLive(0, true));
    CHECK(r.setLive(2, true));
    CHECK_EQ(r.liveIds().size(), size_t(2));
    CHECK(r.setFrozen(0, true));
    CHECK(r.isFrozen(0));
    r.setLive(0, false); // apagar descongela
    CHECK(!r.isFrozen(0));
    CHECK(!r.setLive(42, true));
    CHECK(!r.isLive(42));
}

TEST(ScreenRegistry_LiveTextGoesOnlyToTargeted) {
    ScreenRegistry r;
    r.setTargetScreen(toInt(ScreenId::Lan));
    CHECK_EQ(r.setLiveTextTargeted("Hola", "Juan 3:16", true), 1);
    CHECK_EQ(r.find(1)->rawText, std::string("Hola"));
    CHECK(r.find(0)->rawText.empty());
    r.setTargetAll();
    CHECK_EQ(r.clearTextTargeted(), 3);
    CHECK(r.find(1)->rawText.empty());
}

TEST(ScreenRegistry_UppercaseStyleAffectsDisplayText) {
    ScreenRegistry r;
    TextStyle st;
    st.uppercase = true;
    st.indexUppercase = true;
    r.applyStyle(0, st, "Mayus");
    r.setLiveText(0, "canción ñandú", "Juan 3:16", true);
    CHECK_EQ(r.find(0)->displayText, std::string("CANCIÓN ÑANDÚ"));
    CHECK_EQ(r.find(0)->displayRef, std::string("JUAN 3:16"));
    r.setLiveText(0, "texto", "ref", false); // la referencia solo se pone en mayúsculas en la Biblia
    CHECK_EQ(r.find(0)->displayRef, std::string("ref"));
}

TEST(ScreenRegistry_CloneFromPublicCopiesContentKeepsStyle) {
    ScreenRegistry r;
    r.setLiveText(0, "Letra", "", false);
    r.setBackground(0, "Cielo", "/fondos/cielo.mp4", true, false);
    r.setOverlay(0, "Reloj", "/ov/reloj.ptoverlay", "reloj", true);
    r.setAlert(0, "Aviso");
    TextStyle own; own.textSize = 33.0f;
    r.applyStyle(1, own, "Propio");
    CHECK(r.cloneFromPublic(1));
    const auto* lan = r.find(1);
    CHECK_EQ(lan->rawText, std::string("Letra"));
    CHECK_EQ(lan->bgPath, std::string("/fondos/cielo.mp4"));
    CHECK(lan->bgIsVideo);
    CHECK_EQ(lan->overlayId, std::string("reloj"));
    CHECK(lan->overlayAboveText);
    CHECK_EQ(lan->alertText, std::string("Aviso"));
    CHECK_EQ(lan->style.textSize, 33.0f);
    CHECK_EQ(lan->styleName, std::string("Propio"));
    CHECK(lan->ownStyle);
}

TEST(ScreenRegistry_CloneFromPublicRejectsPublicAndMissing) {
    ScreenRegistry r;
    CHECK(!r.cloneFromPublic(0));
    CHECK(!r.cloneFromPublic(30));
}

TEST(ScreenRegistry_ApplyStyleSemantics) {
    ScreenRegistry r;
    const int room = r.createRoom("A");
    TextStyle st; st.textSize = 77.0f;

    // Público: solo Público
    CHECK(r.applyStyle(0, st, "S"));
    CHECK_EQ(r.find(0)->style.textSize, 77.0f);
    CHECK(r.find(1)->style.textSize != 77.0f);
    CHECK(!r.find(0)->ownStyle);

    // Otra pantalla: activa estilo propio y no toca Público
    TextStyle st2; st2.textSize = 22.0f;
    CHECK(r.applyStyle(1, st2, "T"));
    CHECK(r.find(1)->ownStyle);
    CHECK_EQ(r.find(0)->style.textSize, 77.0f);

    // Todas: pisa todo sin tocar ownStyle
    TextStyle st3; st3.textSize = 50.0f;
    CHECK(r.applyStyle(kAllScreens, st3, "U"));
    CHECK_EQ(r.find(room)->style.textSize, 50.0f);
    CHECK(r.find(1)->ownStyle);
    CHECK(!r.applyStyle(99, st3, "U"));
}

TEST(ScreenRegistry_SetOwnStyleFalseCopiesPublic) {
    ScreenRegistry r;
    TextStyle pub; pub.textSize = 90.0f;
    r.applyStyle(0, pub, "Grande");
    TextStyle own; own.textSize = 20.0f;
    r.applyStyle(1, own, "Chico");
    CHECK(r.setOwnStyle(1, false));
    CHECK(!r.find(1)->ownStyle);
    CHECK_EQ(r.find(1)->style.textSize, 90.0f);
    CHECK_EQ(r.find(1)->styleName, std::string("Grande"));
    CHECK(!r.setOwnStyle(0, true)); // Público no tiene estilo propio
    CHECK(r.setOwnStyle(1, true));
    CHECK(r.find(1)->ownStyle);
}

TEST(ScreenRegistry_NewRoomInheritsPublicStyle) {
    ScreenRegistry r;
    TextStyle pub; pub.textSize = 71.0f;
    r.applyStyle(0, pub, "X");
    const int id = r.createRoom("Sala");
    CHECK_EQ(r.find(id)->style.textSize, 71.0f);
    CHECK_EQ(r.find(id)->styleName, std::string("X"));
    CHECK(!r.find(id)->ownStyle);
}

TEST(ScreenRegistry_RefreshForgetRenameStyleRefs) {
    ScreenRegistry r;
    TextStyle a; a.textSize = 10.0f;
    r.applyStyle(0, a, "A");
    r.applyStyle(1, a, "A");
    r.applyStyle(2, a, "B");
    CHECK_EQ(r.screensUsingStyle("A").size(), size_t(2));
    TextStyle a2; a2.textSize = 99.0f;
    CHECK_EQ(r.refreshStyleUsers("A", a2), 2);
    CHECK_EQ(r.find(1)->style.textSize, 99.0f);
    CHECK_EQ(r.find(2)->style.textSize, 10.0f);
    CHECK_EQ(r.renameStyleRef("A", "Z"), 2);
    CHECK_EQ(r.find(0)->styleName, std::string("Z"));
    CHECK_EQ(r.forgetStyle("Z"), 2);
    CHECK(r.find(0)->styleName.empty());
    CHECK_EQ(r.find(0)->style.textSize, 99.0f); // conserva parámetros
}

TEST(ScreenRegistry_BackgroundAndOverlayDefaultsAfterClear) {
    ScreenRegistry r;
    r.setBackground(0, "Fondo", "/a.png", false, true);
    r.setOverlay(0, "Ov", "/o.png", "", false);
    CHECK(r.clearBackground(0));
    CHECK(r.clearOverlay(0));
    CHECK_EQ(r.find(0)->bgName, std::string("Sin fondo"));
    CHECK(r.find(0)->bgPath.empty());
    CHECK_EQ(r.find(0)->overlayName, std::string("Sin overlay"));
    CHECK(!r.setBackground(9, "", "", false, false));
}

TEST(ScreenRegistry_JsonRoundTrip) {
    ScreenRegistry r;
    const int a = r.createRoom("Lobby");
    const int b = r.createRoom("Cafetería");
    TextStyle st; st.textSize = 44.0f; st.fontName = "Inter";
    r.applyStyle(a, st, "Estilo 1");
    r.deleteRoom(b);

    ScreenRegistry r2;
    CHECK(r2.fromJson(r.toJson()));
    REQUIRE_EQ(r2.size(), size_t(4));
    const auto* lobby = r2.find(a);
    REQUIRE(lobby != nullptr);
    CHECK_EQ(lobby->name, std::string("Lobby"));
    CHECK(lobby->ownStyle);
    CHECK_EQ(lobby->styleName, std::string("Estilo 1"));
    CHECK_EQ(lobby->style.textSize, 44.0f);
    CHECK_EQ(lobby->style.fontName, std::string("Inter"));
    // El id borrado no se reutiliza tras recargar
    const int c = r2.createRoom("Nueva");
    CHECK(c > b);
}

TEST(ScreenRegistry_FromJsonCorruptOrOldIsSafe) {
    ScreenRegistry r;
    r.createRoom("Previa");
    CHECK(!r.fromJson(nlohmann::json::parse("[1,2,3]")));
    CHECK_EQ(r.size(), size_t(4)); // no toca el estado si no es un objeto
    CHECK(r.fromJson(nlohmann::json::object()));
    CHECK_EQ(r.size(), size_t(3)); // objeto vacío → por defecto
    // Entradas basura: tipos erróneos, ids duplicados y salas con id < 3 se descartan
    auto j = nlohmann::json::parse(R"({"screens":[
        5, "x", {"id":"raro"},
        {"id":3,"name":"Sala X","ownStyle":"si","style":{"textSize":"grande","colorR":300}},
        {"id":3,"name":"Duplicada"},
        {"id":1,"ownStyle":true}
    ], "nextRoomId": "no"})");
    CHECK(r.fromJson(j));
    REQUIRE_EQ(r.size(), size_t(4));
    CHECK_EQ(r.find(3)->name, std::string("Sala X"));
    CHECK_EQ(r.find(3)->style.textSize, 60.0f);  // texto no numérico → por defecto
    CHECK_EQ(r.find(3)->style.colorR, uint8_t(255)); // 300 se recorta a 255
    CHECK(r.find(1)->ownStyle);
    CHECK(r.createRoom("Otra") >= 4);
}

TEST(ScreenRegistry_FromLegacyScreenStylesFormat) {
    // Formato histórico de settings_slint.json: "screenStyles" con id/name/useOwnStyle/style
    auto j = nlohmann::json::parse(R"({"screenStyles":[
        {"id":0,"name":"Público","assignedStyleIdx":-1,"useOwnStyle":false,"style":{"textSize":55}},
        {"id":1,"name":"LAN","useOwnStyle":true,"style":{"textSize":45}},
        {"id":2,"name":"Stage"},
        {"id":3,"name":"Sala 2 / Lobby","useOwnStyle":true}
    ]})");
    ScreenRegistry r;
    CHECK(r.fromJson(j));
    REQUIRE_EQ(r.size(), size_t(4));
    CHECK_EQ(r.find(0)->style.textSize, 55.0f);
    CHECK(r.find(1)->ownStyle);
    CHECK(r.find(3)->isRoom());
    CHECK_EQ(r.find(3)->name, std::string("Sala 2 / Lobby"));
}
