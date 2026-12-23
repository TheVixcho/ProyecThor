// Pruebas de ServiceQueue (dominio puro, sin Slint).
#include "ptest.h"
#include "ServiceQueue.h"

#include <nlohmann/json.hpp>

using namespace proyecthor::core;

namespace {
QueueItem Mk(QueueCategory c, const std::string& title, int tab = -1) {
    QueueItem it;
    it.category = c;
    it.title    = title;
    it.tab = tab >= 0 ? tab : (c == QueueCategory::Bible ? 1 : (c == QueueCategory::Documents ? 10 : 0));
    return it;
}
QueueItem Song(const std::string& t) { return Mk(QueueCategory::Songs, t); }
QueueItem Verse(const std::string& t) { return Mk(QueueCategory::Bible, t); }
QueueItem Doc(const std::string& t) { return Mk(QueueCategory::Documents, t); }
QueueItem Vid(const std::string& t, bool img = false) {
    QueueItem it = Mk(QueueCategory::Videos, t);
    it.isImage = img;
    return it;
}
QueueItem Ovl(const std::string& t) { return Mk(QueueCategory::Overlays, t); }

std::string Titles(const ServiceQueue& q) {
    std::string s;
    for (const auto& it : q.items()) { if (!s.empty()) s += ","; s += it.title; }
    return s;
}
} // namespace

TEST(Queue_Vacia_PorDefecto) {
    ServiceQueue q;
    CHECK(q.Empty());
    CHECK_EQ(q.Size(), 0);
    CHECK(!q.Dirty());
    CHECK_EQ(q.Revision(), 0u);
    CHECK_EQ(q.CurrentIndex(QueueGroup::Library), -1);
    CHECK(q.At(0) == nullptr);
    CHECK(q.At(-1) == nullptr);
}

TEST(Queue_Add_MantieneOrdenYConteos) {
    ServiceQueue q;
    CHECK_EQ(q.Add(Song("a")), 0);
    CHECK_EQ(q.Add(Verse("b")), 1);
    CHECK_EQ(q.Add(Song("c")), 2);
    CHECK_EQ(q.Add(Vid("v")), 3);
    CHECK_EQ(q.Add(Ovl("o")), 4);
    CHECK_EQ(q.Add(Doc("d")), 5);
    CHECK_EQ(Titles(q), std::string("a,b,c,v,o,d"));
    CHECK_EQ(q.Count(QueueCategory::Songs), 2);
    CHECK_EQ(q.Count(QueueCategory::Bible), 1);
    CHECK_EQ(q.Count(QueueCategory::Documents), 1);
    CHECK_EQ(q.Count(QueueCategory::Videos), 1);
    CHECK_EQ(q.Count(QueueCategory::Overlays), 1);
    CHECK(q.Dirty());
}

TEST(Queue_Insert_AcotaIndice) {
    ServiceQueue q;
    q.Add(Song("a"));
    q.Add(Song("b"));
    CHECK_EQ(q.Insert(1, Song("x")), 1);
    CHECK_EQ(q.Insert(-5, Song("first")), 0);
    CHECK_EQ(q.Insert(99, Song("last")), 4);
    CHECK_EQ(Titles(q), std::string("first,a,x,b,last"));
}

TEST(Queue_Insert_DesplazaElActual) {
    ServiceQueue q;
    q.Add(Song("a"));
    q.Add(Song("b"));
    q.SetCurrent(1);
    q.Insert(0, Song("z"));
    CHECK_EQ(q.CurrentIndex(QueueGroup::Library), 2);
    CHECK_EQ(q.At(q.CurrentIndex(QueueGroup::Library))->title, std::string("b"));
}

TEST(Queue_Remove_FueraDeRango) {
    ServiceQueue q;
    q.Add(Song("a"));
    CHECK(!q.Remove(-1));
    CHECK(!q.Remove(1));
    CHECK_EQ(q.Size(), 1);
    CHECK(q.Remove(0));
    CHECK(q.Empty());
}

TEST(Queue_Remove_AjustaActual) {
    ServiceQueue q;
    for (const char* t : {"a", "b", "c", "d"}) q.Add(Song(t));
    q.SetCurrent(2);
    q.Remove(0);  // el actual (c) pasa del índice 2 al 1
    CHECK_EQ(q.CurrentIndex(QueueGroup::Library), 1);
    q.Remove(1);  // se borra el actual
    CHECK_EQ(q.CurrentIndex(QueueGroup::Library), -1);
}

TEST(Queue_MoverArribaAbajo_LimitesDeLaCategoria) {
    ServiceQueue q;
    q.Add(Song("a")); q.Add(Song("b")); q.Add(Song("c"));
    CHECK(!q.MoveUp(0));      // ya es el primero
    CHECK(!q.MoveDown(2));    // ya es el último
    CHECK(q.MoveUp(2));
    CHECK_EQ(Titles(q), std::string("a,c,b"));
    CHECK(q.MoveDown(0));
    CHECK_EQ(Titles(q), std::string("c,a,b"));
    CHECK(!q.MoveUp(-1));
    CHECK(!q.MoveDown(7));
}

TEST(Queue_Mover_SaltaItemsDeOtraCategoria) {
    ServiceQueue q;
    q.Add(Song("s1"));      // 0
    q.Add(Verse("v1"));     // 1
    q.Add(Doc("d1"));       // 2
    q.Add(Song("s2"));      // 3
    CHECK(q.MoveUp(3));     // intercambia con s1 (vecino de su categoría), no con d1
    CHECK_EQ(Titles(q), std::string("s2,v1,d1,s1"));
    CHECK(!q.MoveUp(1));    // v1 es el único de Biblia
    CHECK(!q.MoveDown(2));  // d1 es el único documento
    CHECK_EQ(Titles(q), std::string("s2,v1,d1,s1"));
}

TEST(Queue_Swap_NoCruzaCategorias) {
    ServiceQueue q;
    q.Add(Song("s")); q.Add(Verse("v")); q.Add(Vid("x"));
    CHECK(!q.Swap(0, 1));
    CHECK(!q.Swap(1, 2));
    CHECK(!q.Swap(0, 0));
    CHECK(!q.Swap(0, 9));
    CHECK_EQ(Titles(q), std::string("s,v,x"));
}

TEST(Queue_Swap_ActualSigueAlElemento) {
    ServiceQueue q;
    q.Add(Vid("a")); q.Add(Vid("b")); q.Add(Vid("c"));
    q.SetCurrent(0);
    CHECK(q.Swap(0, 2));
    CHECK_EQ(q.CurrentIndex(QueueGroup::Videos), 2);
    CHECK_EQ(q.At(2)->title, std::string("a"));
}

TEST(Queue_VecinosEnCategoria) {
    ServiceQueue q;
    q.Add(Song("s1")); q.Add(Verse("v1")); q.Add(Song("s2")); q.Add(Verse("v2")); q.Add(Song("s3"));
    CHECK_EQ(q.PrevInCategory(0), -1);
    CHECK_EQ(q.NextInCategory(0), 2);
    CHECK_EQ(q.PrevInCategory(4), 2);
    CHECK_EQ(q.NextInCategory(4), -1);
    CHECK_EQ(q.PrevInCategory(3), 1);
    CHECK_EQ(q.IndexInCategory(4), 2);
    CHECK_EQ(q.NthInCategory(QueueCategory::Bible, 1), 3);
    CHECK_EQ(q.NthInCategory(QueueCategory::Bible, 2), -1);
    CHECK_EQ(q.NthInCategory(QueueCategory::Videos, 0), -1);
    CHECK_EQ(q.PrevInCategory(99), -1);
}

TEST(Queue_ClearCategory_SoloEsaCategoria) {
    ServiceQueue q;
    q.Add(Song("s1")); q.Add(Verse("v1")); q.Add(Song("s2")); q.Add(Doc("d1"));
    q.ClearCategory(QueueCategory::Songs);
    CHECK_EQ(Titles(q), std::string("v1,d1"));
    CHECK_EQ(q.Count(QueueCategory::Songs), 0);
    CHECK_EQ(q.Count(QueueCategory::Bible), 1);
    q.ClearCategory(QueueCategory::Overlays);  // vacía: no cambia nada
    CHECK_EQ(q.Size(), 2);
}

TEST(Queue_ClearCategory_RemapeaActual) {
    ServiceQueue q;
    q.Add(Song("s1")); q.Add(Vid("v1")); q.Add(Song("s2")); q.Add(Vid("v2"));
    q.SetCurrent(3);                       // v2
    q.SetCurrent(2);                       // s2
    q.ClearCategory(QueueCategory::Songs); // quedan v1, v2
    CHECK_EQ(q.CurrentIndex(QueueGroup::Library), -1);
    CHECK_EQ(q.CurrentIndex(QueueGroup::Videos), 1);
    CHECK_EQ(q.At(1)->title, std::string("v2"));
}

TEST(Queue_Clear_VaciaTodoYActual) {
    ServiceQueue q;
    q.Add(Song("a")); q.Add(Vid("b"));
    q.SetCurrent(0); q.SetCurrent(1);
    q.Clear();
    CHECK(q.Empty());
    CHECK_EQ(q.CurrentIndex(QueueGroup::Library), -1);
    CHECK_EQ(q.CurrentIndex(QueueGroup::Videos), -1);
    CHECK_EQ(q.Count(QueueCategory::Videos), 0);
}

TEST(Queue_SetCurrent_NoEnsuciaPeroSubeRevision) {
    ServiceQueue q;
    q.Add(Song("a"));
    q.MarkClean();
    const auto rev = q.Revision();
    CHECK(q.SetCurrent(0));
    CHECK(!q.Dirty());
    CHECK(q.Revision() > rev);
    CHECK(!q.SetCurrent(5));
}

TEST(Queue_Actual_PorGrupo) {
    ServiceQueue q;
    q.Add(Song("s")); q.Add(Verse("v")); q.Add(Vid("x"));
    q.SetCurrent(0);
    q.SetCurrent(1);  // Biblia comparte grupo con Letras: reemplaza
    CHECK_EQ(q.CurrentIndex(QueueGroup::Library), 1);
    q.SetCurrent(2);
    CHECK_EQ(q.CurrentIndex(QueueGroup::Library), 1);
    CHECK_EQ(q.CurrentIndex(QueueGroup::Videos), 2);
}

TEST(Queue_Next_Prev_SinBucle) {
    ServiceQueue q;
    q.Add(Vid("a")); q.Add(Song("s")); q.Add(Vid("b")); q.Add(Vid("c"));
    CHECK_EQ(q.Next(QueueCategory::Videos), 0);   // sin actual: primero
    q.SetCurrent(0);
    CHECK_EQ(q.Next(QueueCategory::Videos), 2);   // salta la canción
    q.SetCurrent(3);
    CHECK_EQ(q.Next(QueueCategory::Videos), 3);   // se queda en el último
    CHECK_EQ(q.Prev(QueueCategory::Videos), 2);
    q.SetCurrent(0);
    CHECK_EQ(q.Prev(QueueCategory::Videos), 0);   // se queda en el primero
    CHECK_EQ(q.Next(QueueCategory::Overlays), -1);
}

TEST(Queue_Next_Prev_ConBucle) {
    ServiceQueue q;
    q.Add(Vid("a")); q.Add(Vid("b"));
    q.SetLoop(true);
    q.SetCurrent(1);
    CHECK_EQ(q.Next(QueueCategory::Videos), 0);
    q.SetCurrent(0);
    CHECK_EQ(q.Prev(QueueCategory::Videos), 1);
}

TEST(Queue_AdvanceAuto_FinSinBucleLimpiaActual) {
    ServiceQueue q;
    q.Add(Vid("a")); q.Add(Vid("b"));
    CHECK_EQ(q.AdvanceAuto(QueueCategory::Videos), 0);  // sin actual: arranca por el primero
    CHECK_EQ(q.AdvanceAuto(QueueCategory::Videos), 1);
    CHECK_EQ(q.AdvanceAuto(QueueCategory::Videos), -1); // fin
    CHECK_EQ(q.CurrentIndex(QueueGroup::Videos), -1);
}

TEST(Queue_AdvanceAuto_ConBucleDaLaVuelta) {
    ServiceQueue q;
    q.Add(Vid("a")); q.Add(Vid("b"));
    q.SetLoop(true);
    q.SetCurrent(1);
    CHECK_EQ(q.AdvanceAuto(QueueCategory::Videos), 0);
    CHECK_EQ(q.CurrentIndex(QueueGroup::Videos), 0);
}

TEST(Queue_Ajustes_ImagenSegundosAcotados) {
    ServiceQueue q;
    CHECK_EQ(q.ImageSeconds(), 10);
    q.SetImageSeconds(0);   CHECK_EQ(q.ImageSeconds(), 2);
    q.SetImageSeconds(9999); CHECK_EQ(q.ImageSeconds(), 300);
    q.SetImageSeconds(45);  CHECK_EQ(q.ImageSeconds(), 45);
    q.SetAutoAdvance(true); CHECK(q.AutoAdvance());
}

TEST(Queue_Callback_UnaVezPorOperacion) {
    ServiceQueue q;
    int calls = 0;
    q.SetOnChanged([&] { ++calls; });
    q.Add(Song("a")); q.Add(Song("b"));
    CHECK_EQ(calls, 2);
    q.MoveUp(1);
    CHECK_EQ(calls, 3);
    q.MoveUp(0);          // sin cambio: no notifica
    CHECK_EQ(calls, 3);
    q.ClearCategory(QueueCategory::Songs);
    CHECK_EQ(calls, 4);
    q.SetOnChanged(nullptr);
    q.Add(Song("c"));
    CHECK_EQ(calls, 4);
}

TEST(Queue_Replace_ConservaPosicion) {
    ServiceQueue q;
    q.Add(Song("a")); q.Add(Song("b"));
    CHECK(q.Replace(1, Verse("z")));
    CHECK_EQ(q.At(1)->title, std::string("z"));
    CHECK_EQ(q.Count(QueueCategory::Bible), 1);
    CHECK_EQ(q.Count(QueueCategory::Songs), 1);
    CHECK(!q.Replace(5, Song("x")));
}

// ── Serialización ───────────────────────────────────────────────────────────

TEST(Json_IdaYVuelta_TodasLasCategorias) {
    ServiceQueue q;
    QueueItem s = Song("Sublime Gracia"); s.path = "/m/sublime.txt"; s.kind = "CANCIÓN"; s.subtitle = "John Newton";
    QueueItem b = Verse("Juan 3"); b.bibleBookIdx = 42; b.bibleChapter = 3; b.bibleRef = "Juan 3:16-18"; b.kind = "VERSÍCULO";
    QueueItem d = Doc("Anuncios"); d.path = "bookmark://x";
    QueueItem v = Vid("Intro", true); v.path = "/v/intro.png"; v.kind = "IMAGEN";
    QueueItem o = Ovl("Reloj"); o.path = "/o/reloj.json"; o.isCustom = true; o.data = "{\"x\":1}";
    q.Add(s); q.Add(b); q.Add(d); q.Add(v); q.Add(o);

    ServiceQueue r;
    REQUIRE(r.LoadJson(q.ToJson({"Culto", false, "01/01/2026 10:00", "1.0.0"})));
    REQUIRE_EQ(r.Size(), 5);
    CHECK_EQ(r.At(0)->title, std::string("Sublime Gracia"));
    CHECK_EQ(r.At(0)->subtitle, std::string("John Newton"));
    CHECK_EQ(r.At(0)->kind, std::string("CANCIÓN"));
    CHECK(r.At(0)->category == QueueCategory::Songs);
    CHECK_EQ(r.At(1)->bibleBookIdx, 42);
    CHECK_EQ(r.At(1)->bibleChapter, 3);
    CHECK_EQ(r.At(1)->bibleRef, std::string("Juan 3:16-18"));
    CHECK(r.At(1)->category == QueueCategory::Bible);
    CHECK(r.At(2)->category == QueueCategory::Documents);
    CHECK_EQ(r.At(2)->path, std::string("bookmark://x"));
    CHECK(r.At(3)->category == QueueCategory::Videos);
    CHECK(r.At(3)->isImage);
    CHECK(r.At(4)->category == QueueCategory::Overlays);
    CHECK(r.At(4)->isCustom);
    CHECK_EQ(r.At(4)->data, std::string("{\"x\":1}"));
    CHECK(!r.Dirty());
}

TEST(Json_FormatoEnDisco_CompatibleConSerializeService) {
    ServiceQueue q;
    q.Add(Song("a"));
    q.Add(Vid("v"));
    q.Add(Ovl("o"));
    auto j = nlohmann::json::parse(q.ToJson({"Mi culto", true, "ahora", "1.2.3"}));
    CHECK_EQ(j["format"].get<std::string>(), std::string("proyecthor-service"));
    CHECK_EQ(j["version"].get<int>(), 1);
    CHECK_EQ(j["name"].get<std::string>(), std::string("Mi culto"));
    CHECK(j["template"].get<bool>());
    CHECK_EQ(j["app"].get<std::string>(), std::string("1.2.3"));
    REQUIRE(j["queue"].is_array());
    CHECK_EQ(j["queue"].size(), 1u);
    CHECK(j["queue"][0].contains("bibleChapter"));
    CHECK(j["queue"][0].contains("tab"));
    CHECK_EQ(j["videoQueue"].size(), 1u);
    CHECK(j["videoQueue"][0].contains("isImage"));
    CHECK_EQ(j["overlayQueue"].size(), 1u);
    CHECK(j["overlayQueue"][0].contains("isCustom"));
    CHECK(!j.contains("playback"));
}

TEST(Json_LeeFormatoAntiguoDeSlintApp) {
    const char* legacy = R"({
      "format":"proyecthor-service","version":1,"name":"Domingo","template":false,
      "savedAt":"01/01/2025 09:00","app":"0.9.0",
      "queue":[
        {"tab":0,"title":"Canción 1","kind":"CANCIÓN","path":"/a.txt","bibleBookIdx":-1,"bibleChapter":1,"bibleRef":""},
        {"tab":1,"title":"Juan 3","kind":"VERSÍCULO","path":"","bibleBookIdx":42,"bibleChapter":3,"bibleRef":"Juan 3:16"},
        {"tab":10,"title":"Doc","kind":"","path":"/d.pdf","bibleBookIdx":-1,"bibleChapter":1,"bibleRef":""}],
      "videoQueue":[{"title":"V","path":"/v.mp4","kind":"VIDEO","isImage":false}],
      "overlayQueue":[{"title":"O","path":"/o.json","isCustom":true}]})";
    ServiceQueue q;
    REQUIRE(q.LoadJson(legacy));
    CHECK_EQ(q.Size(), 5);
    CHECK_EQ(q.Count(QueueCategory::Songs), 1);
    CHECK_EQ(q.Count(QueueCategory::Bible), 1);
    CHECK_EQ(q.Count(QueueCategory::Documents), 1);
    CHECK_EQ(q.Count(QueueCategory::Videos), 1);
    CHECK_EQ(q.Count(QueueCategory::Overlays), 1);
    CHECK(q.At(4)->isCustom);
}

TEST(Json_CamposAusentesTomanValoresPorDefecto) {
    ServiceQueue q;
    REQUIRE(q.LoadJson(R"({"queue":[{}, {"title":"solo titulo"}],"videoQueue":[{}],"overlayQueue":[{}]})"));
    REQUIRE_EQ(q.Size(), 4);
    CHECK_EQ(q.At(0)->title, std::string(""));
    CHECK_EQ(q.At(0)->tab, 0);
    CHECK_EQ(q.At(0)->bibleBookIdx, -1);
    CHECK_EQ(q.At(0)->bibleChapter, 1);
    CHECK_EQ(q.At(1)->title, std::string("solo titulo"));
    CHECK(!q.At(2)->isImage);
}

TEST(Json_TiposIncorrectos_NoLanzan) {
    ServiceQueue q;
    REQUIRE(q.LoadJson(R"({"queue":[{"tab":"uno","title":5,"path":null,"bibleChapter":"x","bibleBookIdx":[1]},
                                    42,"texto",null,[1,2],{"tab":1.0,"bibleChapter":-4}],
                           "videoQueue":"no es array","overlayQueue":{"a":1}})"));
    REQUIRE_EQ(q.Size(), 2);
    CHECK_EQ(q.At(0)->tab, 0);
    CHECK_EQ(q.At(0)->title, std::string(""));
    CHECK_EQ(q.At(0)->bibleChapter, 1);
    CHECK(q.At(1)->category == QueueCategory::Bible);   // 1.0 se acepta como entero
    CHECK_EQ(q.At(1)->bibleChapter, 1);                 // capítulo negativo se acota a 1
}

TEST(Json_Corrupto_DevuelveFalseYNoTocaElContenido) {
    ServiceQueue q;
    q.Add(Song("intacta"));
    CHECK(!q.LoadJson(""));
    CHECK(!q.LoadJson("{"));
    CHECK(!q.LoadJson("esto no es json"));
    CHECK(!q.LoadJson("[1,2,3]"));       // no es objeto
    CHECK(!q.LoadJson("\"texto\""));
    CHECK(!q.LoadJson(R"({"queue":[{"title":"x")"));  // truncado
    CHECK_EQ(q.Size(), 1);
    CHECK_EQ(q.At(0)->title, std::string("intacta"));
}

TEST(Json_Utf8Invalido_SeRepara) {
    // 0xFF 0xFE no son UTF-8 válido: se sustituyen por U+FFFD y el resto se conserva.
    std::string text = "{\"queue\":[{\"tab\":0,\"title\":\"Se\xFF\xFE\xC3\xB1" "or\",\"path\":\"/ok\"}]}";
    ServiceQueue q;
    REQUIRE(q.LoadJson(text));
    REQUIRE_EQ(q.Size(), 1);
    CHECK_EQ(q.At(0)->path, std::string("/ok"));
    CHECK(q.At(0)->title.find("\xC3\xB1" "or") != std::string::npos);  // "ñor" intacto
    CHECK(q.At(0)->title.find("\xEF\xBF\xBD") != std::string::npos);
}

TEST(Json_Utf8Invalido_EnItemsAlSerializar) {
    ServiceQueue q;
    QueueItem it = Song(std::string("mal\xFF") + "bien");
    q.Add(it);
    const std::string out = q.ToJson();   // no debe lanzar
    ServiceQueue r;
    REQUIRE(r.LoadJson(out));
    REQUIRE_EQ(r.Size(), 1);
    CHECK(r.At(0)->title.find("bien") != std::string::npos);
}

TEST(Json_ConBOM) {
    ServiceQueue q;
    REQUIRE(q.LoadJson("\xEF\xBB\xBF{\"queue\":[{\"title\":\"a\"}]}"));
    CHECK_EQ(q.Size(), 1);
}

TEST(Json_Unicode_IdaYVuelta) {
    ServiceQueue q;
    q.Add(Song("Aleluya — 你好 🎵 ñandú"));
    ServiceQueue r;
    REQUIRE(r.LoadJson(q.ToJson()));
    CHECK_EQ(r.At(0)->title, std::string("Aleluya — 你好 🎵 ñandú"));
}

TEST(Json_CitasDelPosit_NoSeGuardanPeroSeConservanAlCargar) {
    ServiceQueue q;
    q.Add(Song("a"));
    QueueItem note = Verse("Cita"); note.fromNote = true;
    q.Add(note);
    ServiceQueue r;
    REQUIRE(r.LoadJson(q.ToJson()));
    CHECK_EQ(r.Size(), 1);                    // la cita no está en disco

    // Cargar un culto sobre una cola con citas del pósit las conserva (tras los ítems cargados).
    REQUIRE(q.LoadJson(R"({"queue":[{"title":"x"},{"title":"y"}]})"));
    REQUIRE_EQ(q.Size(), 3);
    CHECK_EQ(Titles(q), std::string("x,y,Cita"));
    CHECK(q.At(2)->fromNote);
    REQUIRE(q.LoadJson(R"({"queue":[]})", /*keepNoteItems=*/false));
    CHECK(q.Empty());
}

TEST(Json_Cargar_ReseteaActualYSucio) {
    ServiceQueue q;
    q.Add(Song("a"));
    q.SetCurrent(0);
    CHECK(q.Dirty());
    REQUIRE(q.LoadJson(R"({"queue":[{"title":"n"}]})"));
    CHECK_EQ(q.CurrentIndex(QueueGroup::Library), -1);
    CHECK(!q.Dirty());
}

TEST(Json_Playback_OpcionalIdaYVuelta) {
    ServiceQueue q;
    q.SetAutoAdvance(true); q.SetImageSeconds(25); q.SetLoop(true);
    ServiceSerializeOptions opts; opts.includePlayback = true;
    ServiceQueue r;
    REQUIRE(r.LoadJson(q.ToJson(opts)));
    CHECK(r.AutoAdvance());
    CHECK_EQ(r.ImageSeconds(), 25);
    CHECK(r.Loop());

    // Sin "playback" en el archivo los ajustes actuales no se tocan.
    r.SetImageSeconds(40);
    REQUIRE(r.LoadJson(q.ToJson()));
    CHECK_EQ(r.ImageSeconds(), 40);
}

TEST(Json_TabIncoherente_SeNormaliza) {
    ServiceQueue q;
    q.Add(Mk(QueueCategory::Bible, "b", /*tab=*/0));   // categoría Biblia pero tab 0
    ServiceQueue r;
    REQUIRE(r.LoadJson(q.ToJson()));
    CHECK(r.At(0)->category == QueueCategory::Bible);
}

TEST(Json_ColaGrande_Rendimiento) {
    ServiceQueue q;
    for (int i = 0; i < 5000; ++i) q.Add(i % 2 ? Song("s" + std::to_string(i)) : Vid("v" + std::to_string(i)));
    ServiceQueue r;
    REQUIRE(r.LoadJson(q.ToJson()));
    CHECK_EQ(r.Size(), 5000);
    CHECK_EQ(r.Count(QueueCategory::Songs), 2500);
}

TEST(Utf8_Sanitize) {
    CHECK_EQ(SanitizeUtf8("hola"), std::string("hola"));
    CHECK_EQ(SanitizeUtf8("a\xFF" "b"), std::string("a\xEF\xBF\xBD" "b"));
    CHECK_EQ(SanitizeUtf8("\xC0\xAF"), std::string("\xEF\xBF\xBD\xEF\xBF\xBD"));   // sobrelargo
    CHECK_EQ(SanitizeUtf8("\xED\xA0\x80"), std::string("\xEF\xBF\xBD\xEF\xBF\xBD\xEF\xBF\xBD"));  // sustituto
    CHECK_EQ(SanitizeUtf8("\xE2\x82"), std::string("\xEF\xBF\xBD\xEF\xBF\xBD"));   // truncado
    CHECK_EQ(SanitizeUtf8("ñ🎵"), std::string("ñ🎵"));
}

// ── Patrones que usa SlintApp (vídeos con índice LOCAL sobre una cola mixta) ─────────────────
TEST(Queue_Integracion_VideoLocalSobreColaMixta) {
    ServiceQueue q;
    q.Add(Song("s1")); q.Add(Vid("v0")); q.Add(Verse("b1")); q.Add(Vid("v1")); q.Add(Ovl("o0")); q.Add(Vid("v2"));
    // índice local de vídeo → global y de vuelta
    CHECK_EQ(q.NthInCategory(QueueCategory::Videos, 1), 3);
    CHECK_EQ(q.IndexInCategory(5), 2);
    q.SetCurrent(q.NthInCategory(QueueCategory::Videos, 1));     // reproduciendo v1
    // quitar un ítem de la lista principal ANTES del actual no pierde el vídeo en curso
    q.Remove(0);
    const QueueItem* cur = q.At(q.CurrentIndex(QueueGroup::Videos));
    CHECK(cur != nullptr);
    CHECK_EQ(cur->title, std::string("v1"));
    CHECK_EQ(q.IndexInCategory(q.CurrentIndex(QueueGroup::Videos)), 1);
    // el avance automático salta lo que no es vídeo y, sin bucle, al final limpia la marca
    CHECK_EQ(q.At(q.NextAuto(QueueCategory::Videos))->title, std::string("v2"));
    CHECK_EQ(q.AdvanceAuto(QueueCategory::Videos) >= 0, true);
    CHECK_EQ(q.AdvanceAuto(QueueCategory::Videos), -1);
    CHECK_EQ(q.CurrentIndex(QueueGroup::Videos), -1);
}

TEST(Queue_Integracion_ClearCategoryConservaActualDeOtroGrupo) {
    ServiceQueue q;
    q.Add(Song("s1")); q.Add(Vid("v0")); q.Add(Verse("b1"));
    q.SetCurrent(2);                                  // cita actual en la lista principal
    q.SetCurrent(1);                                  // y vídeo actual
    q.ClearCategory(QueueCategory::Songs);            // "vaciar solo la pestaña Letras"
    CHECK_EQ(q.At(q.CurrentIndex(QueueGroup::Library))->title, std::string("b1"));
    CHECK_EQ(q.At(q.CurrentIndex(QueueGroup::Videos))->title, std::string("v0"));
}

TEST(Queue_Integracion_PrevSinActualConBucle_VaAlPrimero) {
    // Nota: la lógica antigua de SlintApp iba al ÚLTIMO en este caso; el dominio va al primero.
    ServiceQueue q;
    q.Add(Vid("a")); q.Add(Vid("b")); q.Add(Vid("c"));
    q.SetLoop(true);
    CHECK_EQ(q.Prev(QueueCategory::Videos), 0);
}
