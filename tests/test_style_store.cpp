// Pruebas de StyleStore y TextStyle (dominio puro, sin Slint).
#include "ptest.h"
#include "Naming.h"
#include "StyleStore.h"

using namespace proyecthor::core;

namespace {
TextStyle styled(const char* name, float size) {
    TextStyle s;
    s.name = name;
    s.textSize = size;
    return s;
}
}

TEST(StyleStore_AddUniqueNames) {
    StyleStore st;
    CHECK_EQ(st.add(styled("Clásico", 60)), std::string("Clásico"));
    CHECK_EQ(st.add(styled("Clásico", 70)), std::string("Clásico (2)"));
    CHECK_EQ(st.add(styled("clásico", 80)), std::string("clásico (3)")); // 'á' no es ASCII: distinto, pero…
    CHECK_EQ(st.size(), size_t(3));
}

TEST(StyleStore_AddEmptyNameGetsDefault) {
    StyleStore st;
    CHECK_EQ(st.add(styled("  ", 60)), std::string("Estilo 1"));
    CHECK_EQ(st.add(styled("", 60)), std::string("Estilo 2"));
}

TEST(StyleStore_FindIsCaseInsensitiveAscii) {
    StyleStore st;
    st.add(styled("Noche", 55));
    REQUIRE(st.find("noche") != nullptr);
    CHECK_EQ(st.find("NOCHE")->textSize, 55.0f);
    CHECK(st.find("Dia") == nullptr);
    CHECK_EQ(st.indexOf("noche"), 0);
    CHECK_EQ(st.indexOf("x"), -1);
}

TEST(StyleStore_UpdateKeepsName) {
    StyleStore st;
    st.add(styled("A", 10));
    CHECK(st.update("A", styled("OTRO", 99)));
    CHECK_EQ(st.find("A")->textSize, 99.0f);
    CHECK_EQ(st.find("A")->name, std::string("A"));
    CHECK(!st.update("zzz", styled("x", 1)));
}

TEST(StyleStore_RenameUniqueAndMissing) {
    StyleStore st;
    st.add(styled("A", 1));
    st.add(styled("B", 2));
    CHECK_EQ(st.rename("A", "B"), std::string("B (2)"));
    CHECK_EQ(st.rename("B (2)", "B (2)"), std::string("B (2)")); // mismo nombre: no choca consigo mismo
    CHECK_EQ(st.rename("nada", "X"), std::string(""));
    CHECK_EQ(st.rename("B", "   "), std::string(""));
}

TEST(StyleStore_Remove) {
    StyleStore st;
    st.add(styled("A", 1));
    CHECK(st.remove("a"));
    CHECK(!st.remove("a"));
    CHECK_EQ(st.size(), size_t(0));
}

TEST(StyleStore_ApplyToScreenFollowsRegistryRules) {
    StyleStore st;
    ScreenRegistry reg;
    st.add(styled("Grande", 90));
    CHECK(st.applyToScreen(reg, "grande", toInt(ScreenId::Lan)));
    CHECK_EQ(reg.find(1)->style.textSize, 90.0f);
    CHECK(reg.find(1)->ownStyle);
    CHECK_EQ(reg.find(1)->styleName, std::string("Grande")); // nombre canónico
    CHECK_EQ(reg.find(0)->style.textSize, 60.0f);
    CHECK(!st.applyToScreen(reg, "inexistente", 0));
    CHECK(st.applyToScreen(reg, "Grande", kAllScreens));
    CHECK_EQ(reg.find(2)->style.textSize, 90.0f);
}

TEST(StyleStore_StyleOfScreen) {
    StyleStore st;
    ScreenRegistry reg;
    st.add(styled("S", 33));
    CHECK(st.styleOfScreen(reg, 0) == nullptr);
    st.applyToScreen(reg, "S", 0);
    REQUIRE(st.styleOfScreen(reg, 0) != nullptr);
    CHECK_EQ(st.styleOfScreen(reg, 0)->textSize, 33.0f);
    CHECK(st.styleOfScreen(reg, 99) == nullptr);
}

TEST(StyleStore_UpdateAndRefreshPropagatesToUsers) {
    StyleStore st;
    ScreenRegistry reg;
    st.add(styled("S", 33));
    st.applyToScreen(reg, "S", 0);
    st.applyToScreen(reg, "S", 1);
    CHECK_EQ(st.updateAndRefresh(reg, "S", styled("S", 44)), 2);
    CHECK_EQ(reg.find(0)->style.textSize, 44.0f);
    CHECK_EQ(reg.find(1)->style.textSize, 44.0f);
    CHECK_EQ(reg.find(2)->style.textSize, 40.0f); // no usaba el estilo
    CHECK_EQ(st.updateAndRefresh(reg, "nada", styled("x", 1)), -1);
}

TEST(StyleStore_RemoveAndForgetKeepsParams) {
    StyleStore st;
    ScreenRegistry reg;
    st.add(styled("S", 33));
    st.applyToScreen(reg, "S", 0);
    CHECK(st.removeAndForget(reg, "S"));
    CHECK(reg.find(0)->styleName.empty());
    CHECK_EQ(reg.find(0)->style.textSize, 33.0f);
    CHECK(!st.removeAndForget(reg, "S"));
}

TEST(StyleStore_RenameAndRelink) {
    StyleStore st;
    ScreenRegistry reg;
    st.add(styled("S", 33));
    st.add(styled("T", 1));
    st.applyToScreen(reg, "S", 0);
    CHECK_EQ(st.renameAndRelink(reg, "S", "T"), std::string("T (2)"));
    CHECK_EQ(reg.find(0)->styleName, std::string("T (2)"));
    CHECK(st.styleOfScreen(reg, 0) != nullptr);
}

TEST(StyleStore_JsonRoundTrip) {
    StyleStore st;
    TextStyle a = styled("A", 61);
    a.colorR = 1; a.colorG = 2; a.colorB = 3; a.neon = true; a.fontName = "Roboto";
    a.textFitMode = 2; a.indexColorB = 77; a.marginH = 12.5f;
    st.add(a);
    st.add(styled("B", 62));
    StyleStore r;
    r.fromJson(st.toJson());
    REQUIRE_EQ(r.size(), size_t(2));
    CHECK(*r.find("A") == *st.find("A"));
    CHECK_EQ(r.find("A")->fontName, std::string("Roboto"));
    CHECK(r.find("A")->neon);
    CHECK_EQ(r.find("A")->marginH, 12.5f);
}

TEST(StyleStore_JsonSkipsInvalidEntries) {
    auto j = nlohmann::json::parse(R"([
        5, {"textSize":10}, {"name":"","textSize":10}, {"name":"A","textSize":"x","colorR":-9},
        {"name":"A"}, {"name":"B","textFitMode":99,"shadow":"no"}
    ])");
    StyleStore st;
    st.fromJson(j);
    REQUIRE_EQ(st.size(), size_t(3));
    CHECK_EQ(st.styles()[0].name, std::string("A"));
    CHECK_EQ(st.styles()[0].textSize, 60.0f);       // tipo erróneo → por defecto
    CHECK_EQ(st.styles()[0].colorR, uint8_t(0));    // -9 se recorta a 0
    CHECK_EQ(st.styles()[1].name, std::string("A (2)"));
    CHECK_EQ(st.styles()[2].textFitMode, 2);
    CHECK(st.styles()[2].shadow);                   // "no" no es booleano → por defecto
    st.fromJson(nlohmann::json::parse("{\"x\":1}")); // no es array → vacío
    CHECK_EQ(st.size(), size_t(0));
}

TEST(StyleStore_ThemeTextRoundTrip) {
    TextStyle a = styled("Tema", 72);
    a.lyricsPosX = 0.25f; a.lyricsPosY = 0.6f; a.lyricsWidth = 0.8f; a.lyricsHeight = 0.4f;
    a.textAlign = 2; a.textValign = 0;
    a.colorR = 128; a.colorG = 64; a.colorB = 255;
    a.indexColorR = 10; a.indexColorG = 200; a.indexColorB = 99;
    a.indexEnabled = false; a.indexUppercase = true; a.indexGlow = true;
    a.fontName = "Open Sans"; a.indexFontName = "Lato";
    a.fontFamIdx = 3; a.fontWtIdx = 2; a.shadow = false; a.neon = true; a.text3d = true;
    a.underline = true; a.uppercase = true; a.boxBg = true; a.textFitMode = 1;

    TextStyle b;
    REQUIRE(StyleStore::fromThemeText(StyleStore::toThemeText(a), "Tema", b));
    CHECK_EQ(b.name, std::string("Tema"));
    CHECK_EQ(b.textSize, 72.0f);
    CHECK_EQ(b.lyricsPosX, 0.25f);
    CHECK_EQ(b.lyricsHeight, 0.4f);
    CHECK_EQ(b.textAlign, 2);
    CHECK_EQ(b.textValign, 0);
    CHECK_EQ(b.colorR, uint8_t(128));
    CHECK_EQ(b.colorG, uint8_t(64));
    CHECK_EQ(b.colorB, uint8_t(255));
    CHECK_EQ(b.indexColorG, uint8_t(200));
    CHECK(!b.indexEnabled);
    CHECK(b.indexUppercase);
    CHECK(b.indexGlow);
    CHECK_EQ(b.fontName, std::string("Open Sans"));
    CHECK_EQ(b.indexFontName, std::string("Lato"));
    CHECK_EQ(b.fontFamIdx, 3);
    CHECK(!b.shadow);
    CHECK(b.neon);
    CHECK(b.text3d);
    CHECK(b.underline);
    CHECK(b.uppercase);
    CHECK(b.boxBg);
    CHECK_EQ(b.textFitMode, 1);
}

TEST(StyleStore_ThemeTextToleratesGarbage) {
    TextStyle out;
    out.textSize = 1234;
    CHECK(!StyleStore::fromThemeText("", "X", out));
    CHECK(!StyleStore::fromThemeText("basura sin igual\n===\n", "X", out));
    CHECK_EQ(out.textSize, 1234.0f); // no se toca si falla
    // CRLF, valores rotos, claves desconocidas y alias viejos (size/font/color)
    const char* txt = "size=48\r\nfont=Arial\r\ncolor=1,0,0,1\r\nslintGlow=abc\r\nindexColor=oops\r\nclaveRara=1\r\nslintTextFit=9\r\n";
    CHECK(StyleStore::fromThemeText(txt, "Viejo", out));
    CHECK_EQ(out.textSize, 48.0f);
    CHECK_EQ(out.fontName, std::string("Arial"));
    CHECK_EQ(out.colorR, uint8_t(255));
    CHECK_EQ(out.colorG, uint8_t(0));
    CHECK(!out.glow);                       // "abc" no es número → ignorado
    CHECK_EQ(out.indexColorR, uint8_t(251)); // color roto → por defecto
    CHECK_EQ(out.textFitMode, 2);           // 9 → recortado
    CHECK_EQ(out.name, std::string("Viejo"));
}

TEST(TextStyle_FromJsonKeepsBaseOnMissingFields) {
    TextStyle base;
    base.textSize = 99; base.fontName = "Base";
    auto s = TextStyle::fromJson(nlohmann::json::parse(R"({"colorR":10})"), base);
    CHECK_EQ(s.colorR, uint8_t(10));
    CHECK_EQ(s.textSize, 99.0f);
    CHECK_EQ(s.fontName, std::string("Base"));
    auto s2 = TextStyle::fromJson(nlohmann::json::parse("7"), base);
    CHECK(s2 == base);
}

TEST(Naming_ToUpperUtf8) {
    CHECK_EQ(toUpperUtf8("ábc ñ ü é"), std::string("ÁBC Ñ Ü É"));
    CHECK_EQ(toUpperUtf8("÷ß日本"), std::string("÷ß日本")); // ÷ y ß no cambian; otros alfabetos se copian
    CHECK_EQ(toUpperUtf8(""), std::string(""));
}
