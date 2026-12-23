// Pruebas de OverlayDocument (dominio puro, sin Slint).
#include "ptest.h"
#include "OverlayDocument.h"

#include <cmath>

using namespace proyecthor::core;

namespace {
bool near(float a, float b, float eps = 1e-4f) { return std::fabs(a - b) < eps; }

// Documento con reloj controlable para probar la agrupación temporal del deshacer.
struct Fake {
    OverlayDocument::Clock::time_point t = OverlayDocument::Clock::time_point{} + std::chrono::seconds(100);
    void advanceMs(int ms) { t += std::chrono::milliseconds(ms); }
};
}

TEST(Overlay_UniqueNameAddsSuffix) {
    CHECK_EQ(uniqueName({}, "Nuevo Overlay"), std::string("Nuevo Overlay"));
    CHECK_EQ(uniqueName({"Nuevo Overlay"}, "Nuevo Overlay"), std::string("Nuevo Overlay (2)"));
    CHECK_EQ(uniqueName({"Nuevo Overlay", "Nuevo Overlay (2)"}, "Nuevo Overlay"), std::string("Nuevo Overlay (3)"));
    CHECK_EQ(uniqueName({"A"}, "  "), std::string("Sin nombre"));
    CHECK_EQ(uniqueName({"nuevo overlay"}, "Nuevo Overlay"), std::string("Nuevo Overlay (2)"));
}

TEST(Overlay_CreateNewHasNoClassicClock) {
    auto d = OverlayDocument::createNew({"Nuevo Overlay"});
    CHECK_EQ(d.name, std::string("Nuevo Overlay (2)"));
    CHECK(!d.classic.showClock);
    CHECK_EQ(d.size(), size_t(0));
    CHECK(!d.dirty());
}

TEST(Overlay_SnapPureFunction) {
    CHECK(near(snap(0.51f, 0.2f, 0.02f), 0.5f));          // al centro
    CHECK(near(snap(0.115f, 0.2f, 0.02f), 0.1f));         // borde izquierdo a 0 → centro = w/2
    CHECK(near(snap(0.885f, 0.2f, 0.02f), 0.9f));         // borde derecho a 1
    CHECK(near(snap(0.3f, 0.2f, 0.02f), 0.3f));           // fuera de umbral: sin cambio
    CHECK(near(snap(0.51f, 0.2f, 0.0f), 0.51f));          // umbral 0 = desactivado
    CHECK_EQ(snapAxis(0.51f, 0.2f, 0.02f).guide, 1);
    CHECK_EQ(snapAxis(0.115f, 0.2f, 0.02f).guide, 0);
    CHECK_EQ(snapAxis(0.3f, 0.2f, 0.02f).guide, -1);
}

TEST(Overlay_SnapChoosesNearest) {
    // elemento ancho: centro 0.5 y bordes coinciden; empate → gana el centro
    auto r = snapAxis(0.5f, 1.0f, 0.05f);
    CHECK_EQ(r.guide, 1);
    // x=0.46, w=0.1: centro a 0.04, borde izq (0.05) a 0.41 → el centro
    CHECK(near(snap(0.46f, 0.1f, 0.05f), 0.5f));
}

TEST(Overlay_ClampGeometryKeepsInsideAndMinSize) {
    float x = -1, y = 2, w = 0.001f, h = 5;
    clampGeometry(x, y, w, h);
    CHECK(near(w, kOverlayMinSize));
    CHECK(near(h, 1.0f));
    CHECK(x >= w * 0.5f - 1e-6f);
    CHECK(near(y, 0.5f)); // h=1 → solo cabe al centro
}

TEST(Overlay_AddElementsSelectAndNormalize) {
    OverlayDocument d;
    d.classic.showClock = true;
    d.classic.titleText = "Título";
    d.classic.timerRunning = true;
    const int t = d.addText("Hola");
    CHECK_EQ(t, 0);
    CHECK_EQ(d.selected(), 0);
    CHECK(!d.classic.showClock);
    CHECK(d.classic.titleText.empty());
    CHECK(!d.classic.timerRunning);
    CHECK(d.dirty());
    const int c = d.addClock();
    CHECK_EQ(c, 1);
    CHECK(d.element(1)->type == ElementType::Clock);
    CHECK(d.element(1)->timerRunning);
    CHECK_EQ(d.size(), size_t(2));
}

TEST(Overlay_AddImageRespectsAspect) {
    OverlayDocument d;
    const int i = d.addImage("/img/logo.png", 2.0f);
    const auto* e = d.element(i);
    REQUIRE(e != nullptr);
    CHECK(near(e->w, 0.4f));
    CHECK(near(e->h, 0.4f * kCanvasAspect / 2.0f));
    CHECK(near(e->imageAspect, 2.0f));
    // imagen muy alta: nunca se sale del lienzo
    const int j = d.addImage("/img/tall.png", 0.05f);
    CHECK(d.element(j)->h <= 1.0f);
    CHECK(d.element(j)->w >= kOverlayMinSize);
    // sin aspecto conocido: caja cuadrada por defecto
    const int k = d.addImage("/img/x.png");
    CHECK(near(d.element(k)->w, 0.4f));
    CHECK(near(d.element(k)->h, 0.4f));
}

TEST(Overlay_RemoveElement) {
    OverlayDocument d;
    d.addText("a"); d.addText("b"); d.addText("c");
    CHECK(d.removeElement(1));
    CHECK_EQ(d.size(), size_t(2));
    CHECK_EQ(d.element(1)->text, std::string("c"));
    CHECK_EQ(d.selected(), -1);
    CHECK(!d.removeElement(5));
    CHECK(!d.removeElement(-1));
}

TEST(Overlay_DuplicateOffsetsAndUnlocks) {
    OverlayDocument d;
    d.addText("a");
    d.setLocked(0, true);
    const int c = d.duplicate(0);
    CHECK_EQ(c, 1);
    CHECK_EQ(d.selected(), 1);
    CHECK(!d.element(1)->locked);
    CHECK(near(d.element(1)->x, d.element(0)->x + 0.03f));
    CHECK_EQ(d.duplicate(9), -1);
}

TEST(Overlay_DuplicateNearEdgeStaysInside) {
    OverlayDocument d;
    d.addText("a");
    d.setGeometry(0, 0.99f, 0.99f, 0.2f, 0.2f);
    d.duplicate(0);
    const auto* e = d.element(1);
    CHECK(e->x + e->w * 0.5f <= 1.0f + 1e-5f);
    CHECK(e->y + e->h * 0.5f <= 1.0f + 1e-5f);
}

TEST(Overlay_ZOrderOperations) {
    OverlayDocument d;
    d.addText("A"); d.addText("B"); d.addText("C");
    CHECK_EQ(d.bringForward(0), 1);   // A↔B → B A C
    CHECK_EQ(d.element(1)->text, std::string("A"));
    CHECK_EQ(d.bringForward(2), -1);  // ya está al frente
    CHECK_EQ(d.sendBackward(1), 0);   // A B C
    CHECK_EQ(d.sendBackward(0), -1);
    CHECK_EQ(d.bringToFront(0), 2);   // B C A
    CHECK_EQ(d.element(2)->text, std::string("A"));
    CHECK_EQ(d.selected(), 2);
    CHECK_EQ(d.sendToBack(2), 0);     // A B C
    CHECK_EQ(d.element(0)->text, std::string("A"));
    CHECK_EQ(d.bringToFront(5), -1);
}

TEST(Overlay_SetGeometryClampsToCanvasAndMinSize) {
    OverlayDocument d;
    d.addText("a");
    CHECK(d.setGeometry(0, -0.5f, 1.7f, 0.4f, 0.2f));
    const auto* e = d.element(0);
    CHECK(near(e->x, 0.2f));
    CHECK(near(e->y, 0.9f));
    CHECK(d.setGeometry(0, 0.5f, 0.5f, 0.0f, -3.0f));
    CHECK(near(e->w, kOverlayMinSize));
    CHECK(near(e->h, kOverlayMinSize));
    CHECK(d.setGeometry(0, 0.5f, 0.5f, 9.0f, 9.0f));
    CHECK(near(e->w, 1.0f));
    CHECK(near(e->h, 1.0f));
}

TEST(Overlay_SetGeometryRejectsLockedNaNAndNoop) {
    OverlayDocument d;
    d.addText("a");
    d.setGeometry(0, 0.5f, 0.5f, 0.3f, 0.3f);
    CHECK(!d.setGeometry(0, 0.5f, 0.5f, 0.3f, 0.3f));         // sin cambios
    CHECK(!d.setGeometry(0, NAN, 0.5f, 0.3f, 0.3f));          // NaN
    d.setLocked(0, true);
    CHECK(!d.setGeometry(0, 0.2f, 0.2f, 0.3f, 0.3f));         // bloqueado
    CHECK(near(d.element(0)->x, 0.5f));
    CHECK(!d.setGeometry(4, 0.2f, 0.2f, 0.3f, 0.3f));         // índice inválido
}

TEST(Overlay_SetGeometryKeepAspectOnImages) {
    OverlayDocument d;
    const int i = d.addImage("/a.png", 2.0f);
    GeometryOptions byW; byW.keepAspect = KeepAspect::ByWidth;
    CHECK(d.setGeometry(i, 0.5f, 0.5f, 0.3f, 0.9f, byW));   // el alto pedido se ignora
    CHECK(near(d.element(i)->w, 0.3f));
    CHECK(near(d.element(i)->h, 0.3f * kCanvasAspect / 2.0f));
    GeometryOptions byH; byH.keepAspect = KeepAspect::ByHeight;
    CHECK(d.setGeometry(i, 0.5f, 0.5f, 0.9f, 0.2f, byH));
    CHECK(near(d.element(i)->h, 0.2f));
    CHECK(near(d.element(i)->w, 0.2f * 2.0f / kCanvasAspect));
    // El texto ignora keepAspect
    const int t = d.addText("t");
    CHECK(d.setGeometry(t, 0.5f, 0.5f, 0.3f, 0.1f, byW));
    CHECK(near(d.element(t)->h, 0.1f));
}

TEST(Overlay_SetGeometryWithSnap) {
    OverlayDocument d;
    d.addText("a");
    GeometryOptions o; o.snapThreshold = 0.02f;
    CHECK(d.setGeometry(0, 0.505f, 0.495f, 0.3f, 0.2f, o));
    CHECK(near(d.element(0)->x, 0.5f));
    CHECK(near(d.element(0)->y, 0.5f));
    CHECK(d.setGeometry(0, 0.16f, 0.5f, 0.3f, 0.2f, o)); // borde izq a 0.01 → pega a 0
    CHECK(near(d.element(0)->x, 0.15f));
}

TEST(Overlay_FitBoxToImage) {
    OverlayDocument d;
    const int i = d.addImage("/a.png");
    CHECK(!d.fitBoxToImage(i)); // sin aspecto conocido
    CHECK(d.setImageAspect(i, 4.0f));
    CHECK(d.fitBoxToImage(i));
    CHECK(near(d.element(i)->h, d.element(i)->w * kCanvasAspect / 4.0f));
    const int t = d.addText("t");
    CHECK(!d.fitBoxToImage(t));
}

TEST(Overlay_UndoRestoresPreviousState) {
    OverlayDocument d;
    d.addText("a");
    d.addText("b");
    CHECK(d.undo());
    CHECK_EQ(d.size(), size_t(1));
    CHECK(d.undo());
    CHECK_EQ(d.size(), size_t(0));
    CHECK(!d.undo());
    CHECK(d.canRedo());
    CHECK(d.redo());
    CHECK(d.redo());
    CHECK_EQ(d.size(), size_t(2));
    CHECK(!d.redo());
}

TEST(Overlay_NewActionClearsRedo) {
    OverlayDocument d;
    d.addText("a");
    d.undo();
    CHECK(d.canRedo());
    d.addText("b");
    CHECK(!d.canRedo());
}

TEST(Overlay_UndoCoalescesSameKeyWithinWindow) {
    Fake f;
    OverlayDocument d;
    d.setTimeSource([&] { return f.t; });
    d.addText("a");
    d.clearHistory();
    for (int i = 1; i <= 10; ++i) {
        f.advanceMs(100);
        d.edit(0, "fsize", [&](OverlayElement& e) { e.fontSize = 60.0f + i; });
    }
    CHECK_EQ(d.undoDepth(), size_t(1));       // 10 ediciones → un solo paso
    CHECK(near(d.element(0)->fontSize, 70.0f));
    CHECK(d.undo());
    CHECK(near(d.element(0)->fontSize, 64.0f)); // vuelve al valor previo a la primera edición
}

TEST(Overlay_UndoDoesNotCoalesceDifferentKeyOrAfterPause) {
    Fake f;
    OverlayDocument d;
    d.setTimeSource([&] { return f.t; });
    d.addText("a");
    d.clearHistory();
    d.edit(0, "fsize", [](OverlayElement& e) { e.fontSize = 70; });
    f.advanceMs(100);
    d.edit(0, "opacity", [](OverlayElement& e) { e.opacity = 0.5f; });   // otra clave
    CHECK_EQ(d.undoDepth(), size_t(2));
    f.advanceMs(100);
    d.edit(0, "opacity", [](OverlayElement& e) { e.opacity = 0.4f; });   // misma clave → agrupa
    CHECK_EQ(d.undoDepth(), size_t(2));
    f.advanceMs(2000);
    d.edit(0, "opacity", [](OverlayElement& e) { e.opacity = 0.3f; });   // pausa larga → nuevo paso
    CHECK_EQ(d.undoDepth(), size_t(3));
    d.edit(0, nullptr, [](OverlayElement& e) { e.bold = false; });       // sin clave nunca agrupa
    d.edit(0, nullptr, [](OverlayElement& e) { e.bold = true; });
    CHECK_EQ(d.undoDepth(), size_t(5));
}

TEST(Overlay_UndoGeometryDragIsSingleStep) {
    Fake f;
    OverlayDocument d;
    d.setTimeSource([&] { return f.t; });
    d.addText("a");
    d.clearHistory();
    for (int i = 0; i < 30; ++i) {
        f.advanceMs(16);
        d.setGeometry(0, 0.3f + 0.01f * i, 0.5f, 0.4f, 0.14f);
    }
    CHECK_EQ(d.undoDepth(), size_t(1));
    d.undo();
    CHECK(near(d.element(0)->x, 0.5f));
}

TEST(Overlay_UndoStackCappedAt50) {
    OverlayDocument d;
    for (int i = 0; i < 80; ++i) d.addText("x");
    CHECK_EQ(d.undoDepth(), kOverlayUndoMax);
    int n = 0;
    while (d.undo()) ++n;
    CHECK_EQ(n, 50);
    CHECK_EQ(d.size(), size_t(30)); // los 30 más antiguos ya no se pueden deshacer
}

TEST(Overlay_UndoFixesSelectionAndRenormalizes) {
    OverlayDocument d;
    d.addText("a");
    d.addText("b");
    d.select(1);
    d.undo();
    CHECK_EQ(d.selected(), -1);
    d.undo();
    CHECK_EQ(d.size(), size_t(0));
}

TEST(Overlay_DirtyFlag) {
    OverlayDocument d;
    CHECK(!d.dirty());
    d.addText("a");
    CHECK(d.dirty());
    d.markSaved();
    CHECK(!d.dirty());
    d.undo();
    CHECK(d.dirty());
}

TEST(Overlay_SelectValidatesIndex) {
    OverlayDocument d;
    d.addText("a");
    CHECK(d.select(0));
    CHECK(!d.select(3));
    CHECK_EQ(d.selected(), -1);
}

TEST(Overlay_EditSanitizesValues) {
    OverlayDocument d;
    d.addText("a");
    d.edit(0, nullptr, [](OverlayElement& e) {
        e.fontSize = 9999; e.opacity = 7; e.align = 5; e.w = 4; e.x = -3;
    });
    const auto* e = d.element(0);
    CHECK(near(e->fontSize, 400.0f));
    CHECK(near(e->opacity, 1.0f));
    CHECK_EQ(e->align, 2);
    CHECK(near(e->w, 1.0f));
    CHECK(near(e->x, 0.5f));
}

TEST(Overlay_JsonRoundTripPreservesEverything) {
    OverlayDocument d;
    d.id = "mi_overlay";
    d.name = "Bienvenida";
    d.addText("Hola mundo");
    d.edit(0, nullptr, [](OverlayElement& e) { e.textR = 10; e.textG = 20; e.textB = 30; e.align = 0; e.bold = false; e.opacity = 0.5f; });
    d.addImage("/img/a.png", 1.5f);
    d.edit(1, nullptr, [](OverlayElement& e) { e.imageFit = ImageFit::Cover; });
    d.setLocked(1, true);
    d.addClock();
    d.edit(2, nullptr, [](OverlayElement& e) { e.clockMode = 1; e.timeFormat = 4; e.initialSec = 600; });

    OverlayDocument r;
    REQUIRE(OverlayDocument::parse(d.serialize(), r));
    CHECK_EQ(r.id, std::string("mi_overlay"));
    CHECK_EQ(r.name, std::string("Bienvenida"));
    REQUIRE_EQ(r.size(), size_t(3));
    CHECK_EQ(r.element(0)->text, std::string("Hola mundo"));
    CHECK_EQ(r.element(0)->textG, uint8_t(20));
    CHECK_EQ(r.element(0)->align, 0);
    CHECK(!r.element(0)->bold);
    CHECK(near(r.element(0)->opacity, 0.5f));
    CHECK(r.element(1)->type == ElementType::Image);
    CHECK(r.element(1)->imageFit == ImageFit::Cover);
    CHECK(r.element(1)->locked);
    CHECK(near(r.element(1)->imageAspect, 1.5f));
    CHECK_EQ(r.element(1)->imagePath, std::string("/img/a.png"));
    CHECK_EQ(r.element(2)->clockMode, 1);
    CHECK_EQ(r.element(2)->timeFormat, 4);
    CHECK_EQ(r.element(2)->initialSec, 600);
    CHECK_EQ(r.element(2)->currentSec, 600);
    CHECK(!r.dirty());
    CHECK(!r.canUndo());
    CHECK_EQ(r.selected(), -1);
}

TEST(Overlay_JsonSerializationKeepsLegacyKeys) {
    OverlayDocument d;
    d.addText("x");
    auto j = d.toJson();
    for (const char* k : {"id", "name", "showClock", "clockMode", "timeFormat", "initialSec", "titleText", "subText",
                          "textR", "bgOpacity", "showBorder", "borderR", "fontSize", "borderRadius", "boxPadding",
                          "minBoxWidth", "posPreset", "posX", "posY", "elements"})
        CHECK(j.contains(k));
    for (const char* k : {"type", "x", "y", "w", "h", "text", "fontSize", "textR", "align", "bold", "imagePath",
                          "opacity", "imageFit", "locked", "clockMode", "timeFormat", "initialSec", "timerRunning"})
        CHECK(j["elements"][0].contains(k));
}

TEST(Overlay_LoadsLegacyClassicOverlay) {
    // .ptoverlay clásico (sin elementos): se carga tal cual y conserva el reloj
    const char* txt = R"({"id":"Reloj_en_Vivo","name":"Reloj en Vivo","showClock":true,"clockMode":1,
        "timeFormat":4,"initialSec":300,"titleText":"Culto","bgOpacity":0.5,"posX":0.85,"posY":0.1})";
    OverlayDocument d;
    REQUIRE(OverlayDocument::parse(txt, d, "fallback"));
    CHECK(d.classic.showClock);
    CHECK_EQ(d.classic.clockMode, 1);
    CHECK_EQ(d.classic.currentSec, 300);
    CHECK_EQ(d.classic.titleText, std::string("Culto"));
    CHECK_EQ(d.size(), size_t(0));
}

TEST(Overlay_LoadNormalizesCanvasWithElements) {
    // Overlay con imagen y showClock=true (el bug del "reloj sobre la imagen"): el reloj clásico se apaga
    const char* txt = R"({"name":"X","showClock":true,"titleText":"t","subText":"s",
        "elements":[{"type":1,"imagePath":"/a.png","x":0.5,"y":0.5,"w":0.4,"h":0.4}]})";
    OverlayDocument d;
    REQUIRE(OverlayDocument::parse(txt, d));
    CHECK(!d.classic.showClock);
    CHECK(d.classic.titleText.empty());
    CHECK(d.classic.subText.empty());
    CHECK_EQ(d.size(), size_t(1));
}

TEST(Overlay_LoadToleratesMissingAndWrongFields) {
    const char* txt = R"({"name":42,"elements":[
        {"type":"mal","x":"a","w":-5,"h":99,"fontSize":"enorme","opacity":null,"imageFit":7},
        "no soy un objeto",
        {"type":2,"initialSec":-30,"clockMode":9,"timeFormat":-4}
    ]})";
    OverlayDocument d;
    REQUIRE(OverlayDocument::parse(txt, d, "stem"));
    CHECK_EQ(d.name, std::string("stem")); // nombre inválido → fallback
    REQUIRE_EQ(d.size(), size_t(2));
    const auto* a = d.element(0);
    CHECK(a->type == ElementType::Text);
    CHECK(near(a->w, kOverlayMinSize));
    CHECK(near(a->h, 1.0f));
    CHECK(near(a->fontSize, 48.0f));
    CHECK(near(a->opacity, 1.0f));
    CHECK(a->imageFit == ImageFit::Stretch); // 7 → recortado al máximo
    const auto* c = d.element(1);
    CHECK_EQ(c->initialSec, 0);
    CHECK_EQ(c->clockMode, 2);
    CHECK_EQ(c->timeFormat, 0);
}

TEST(Overlay_ParseRejectsCorruptText) {
    OverlayDocument d;
    d.name = "Intacto";
    CHECK(!OverlayDocument::parse("", d));
    CHECK(!OverlayDocument::parse("{no es json", d));
    CHECK(!OverlayDocument::parse("[1,2]", d));
    CHECK(!OverlayDocument::parse("\"texto\"", d));
    CHECK_EQ(d.name, std::string("Intacto"));
}

TEST(Overlay_LoadCapsElementCount) {
    nlohmann::json j;
    j["elements"] = nlohmann::json::array();
    for (int i = 0; i < 1000; ++i) j["elements"].push_back({{"type", 0}});
    auto d = OverlayDocument::fromJson(j);
    CHECK_EQ(d.size(), kOverlayMaxElements);
}
