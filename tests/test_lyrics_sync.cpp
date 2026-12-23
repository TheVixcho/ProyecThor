#include "ptest.h"
#include "LyricsSync.h"

using namespace proyecthor::core;

TEST(LyricsSync_ParseLrc) {
    const auto l = ParseLrc("[ar:x]\n[00:12.34] Hola\n[01:02.5][00:20]Coro\r\n[00:30.000]\n");
    REQUIRE(l.size() == 4u);
    CHECK_EQ(l[0].timeMs, 12340);
    CHECK_EQ(l[1].timeMs, 20000);
    CHECK_EQ(l[1].text, std::string("Coro"));
    CHECK_EQ(l[2].text, std::string(""));
    CHECK_EQ(l[3].timeMs, 62500);
}

TEST(LyricsSync_ParseSearch) {
    std::vector<LyricsHit> hits;
    CHECK(!ParseLyricsSearch("", hits));
    CHECK(!ParseLyricsSearch("{\"code\":500}", hits));
    REQUIRE(ParseLyricsSearch(
        R"([{"trackName":"A","artistName":"B","duration":200.5,"plainLyrics":null,"syncedLyrics":"[00:01.00]uno"},)"
        R"({"trackName":"vacia","plainLyrics":null,"syncedLyrics":null}])", hits));
    REQUIRE(hits.size() == 1u);
    CHECK_EQ(hits[0].plain, std::string("uno\n"));
    CHECK_EQ(hits[0].artist, std::string("B"));
}

TEST(LyricsSync_RepeatedChorusAndAccents) {
    const std::vector<std::string> slides = { "Cuán grande es Él\nmi corazón", "Santo, santo\n¡Aleluya!" };
    const auto tl = BuildSlideTimeline(ParseLrc(
        "[00:10]cuan grande es el\n[00:12]Mi corazón\n[00:20]santo santo\n[00:22]Aleluya\n"
        "[00:30]uh uh\n[00:40]Cuan grande es El\n[00:50]Santo santo"), slides);
    CHECK_EQ(SlideAt(tl, 5000), -1);
    CHECK_EQ(SlideAt(tl, 12000), 0);
    CHECK_EQ(SlideAt(tl, 22000), 1);
    CHECK_EQ(SlideAt(tl, 30000), 1);
    CHECK_EQ(SlideAt(tl, 40000), 0);
    CHECK_EQ(SlideAt(tl, 99000), 1);
}

TEST(LyricsSync_NoMatch) {
    CHECK(BuildSlideTimeline(ParseLrc("[00:10]otra letra distinta"), { "nada que ver" }).empty());
    CHECK(BuildSlideTimeline(ParseLrc("[00:10]algo"), {}).empty());
}
