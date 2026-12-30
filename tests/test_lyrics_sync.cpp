#include "ptest.h"
#include "LyricsSync.h"
#include "AudioFollow.h"
#include <cmath>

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

// Secciones: diapositiva 0 a los 10 s, 1 a los 20 s, 0 (coro) a los 30 s, 2 a los 40 s.
static HybridFollower MakeFollower() {
    return HybridFollower({ { 10000, 0 }, { 12000, 0 }, { 20000, 1 }, { 30000, 0 }, { 40000, 2 } });
}

TEST(Hybrid_WaitsForOperatorThenFollows) {
    auto f = MakeFollower();
    CHECK_EQ(f.Update(999999, 0), -1);
    f.OperatorSlide(0, 1000);
    CHECK_EQ(f.Update(10000, 0), -1);
    CHECK_EQ(f.MsToNext(10000, 0), 1000);
    CHECK_EQ(f.Update(11000, 0), 1);
    CHECK_EQ(f.Update(21000, 0), 0);
    CHECK_EQ(f.Update(31000, 0), 2);
    CHECK_EQ(f.MsToNext(31000, 0), -1);
}

TEST(Hybrid_LearnsSlowerTempo) {
    auto f = MakeFollower();
    f.OperatorSlide(0, 0);
    CHECK_EQ(f.Update(9000, 0), -1);
    f.OperatorSlide(1, 9000);                 // tardó 9 s en vez de 10: va más rápido
    CHECK(f.Tempo() < 1.0);
    f.OperatorSlide(0, 100000);               // un solo largo no cambia el tempo
    CHECK(f.Tempo() > 0.9 && f.Tempo() < 1.0);
}

TEST(Hybrid_BackAfterEarlyChangeHolds) {
    auto f = MakeFollower();
    f.OperatorSlide(0, 0);
    CHECK_EQ(f.Update(10000, 0), 1);
    f.OperatorSlide(0, 11000);                // se adelantó
    CHECK(!f.Running());
    CHECK_EQ(f.Update(60000, 0), -1);
    f.OperatorSlide(1, 13000);
    CHECK(f.Running());
    CHECK_EQ(f.Update(25000, 0), 0);          // y sigue con el coro, no con el inicio
}

TEST(Hybrid_PauseAndReprojection) {
    auto f = MakeFollower();
    f.OperatorSlide(0, 0);
    f.OperatorSlide(0, 9000);                 // reproyectar no reinicia
    CHECK_EQ(f.MsToNext(9000, 0), 1000);
    f.TogglePause(9000);
    CHECK_EQ(f.Update(50000, 0), -1);
    f.TogglePause(50000);
    CHECK_EQ(f.Update(51000, 0), 1);
}

TEST(Hybrid_StartCountsTheIntro) {
    auto f = MakeFollower();
    f.Start(5000);
    CHECK_EQ(f.Update(14000, 0), -1);         // todavía en la introducción
    CHECK_EQ(f.MsToNext(14000, 0), 1000);
    CHECK_EQ(f.Update(15000, 0), 0);
    CHECK_EQ(f.Update(25000, 0), 1);
    f.Start(100000);                          // volver a empezar
    CHECK_EQ(f.Update(110000, 0), 0);
}

TEST(Record_IgnoresRepeatsAndUndoesMistakes) {
    std::vector<SlideCue> c;
    RecordCue(c, 0, 1000);
    RecordCue(c, 0, 1500);                    // reproyectar
    RecordCue(c, 1, 9000);
    RecordCue(c, 2, 12000);                   // de más...
    RecordCue(c, 1, 12800);                   // ...y atrás enseguida
    REQUIRE(c.size() == 2u);
    RecordCue(c, 0, 30000);                   // repetir de verdad sí cuenta
    REQUIRE(c.size() == 3u);
    CHECK_EQ(c[2].slide, 0);
}

TEST(Auto_PicksPlayingTrackAndCleansTitle) {
    const auto t = PickPlayerTrack("Playing\t\t(3) Grupo - Tema - YouTube\t5000000\t200000000\n"
                                   "Playing\tGrupo\tTema (Official Video)\t4000000\t200000000\n");
    CHECK(t.playing);
    CHECK_EQ(t.artist, std::string("Grupo"));
    CHECK_EQ(t.positionMs, 4000);
    CHECK_EQ(LyricsQuery(t.artist, t.title), std::string("Grupo Tema"));
    CHECK_EQ(LyricsQuery("", "(3) Grupo - Tema - YouTube"), std::string("Grupo - Tema"));
}

TEST(Auto_HitByDurationAndBlocks) {
    std::vector<LyricsHit> h(3);
    h[0].synced = "x"; h[0].durationSec = 400;
    h[1].durationSec = 200;
    h[2].synced = "y"; h[2].durationSec = 203;
    CHECK_EQ(PickSyncedHit(h, 200), 2);
    CHECK_EQ(PickSyncedHit(h, 100), -1);
    const auto b = BuildLyricBlocks(ParseLrc("[00:01]a\n[00:03]b\n[00:05]c\n[00:07]\n[00:30]d\n[00:50]e"));
    REQUIRE(b.size() == 5u);
    CHECK_EQ(b[0].text, std::string("a\nb"));
    CHECK_EQ(b[2].text, std::string(""));
    CHECK_EQ(b[4].timeMs, 50000);
}

TEST(Follow_FindsPositionInReference) {
    // Secuencia de acordes pseudoaleatoria: cada medio segundo cambian dos notas.
    std::vector<Chroma> ref;
    unsigned seed = 7;
    for (int i = 0; i < 600; ++i) {
        if (i % 5 == 0) seed = seed * 1103515245u + 12345u;
        Chroma c{};
        const int a = (seed >> 8) % 12, b = (a + 1 + (seed >> 20) % 11) % 12;
        for (auto& v : c) v = -0.1291f;
        c[a] = c[b] = 0.6455f;
        ref.push_back(c);
    }
    AudioFollower f;
    f.SetSongs({ { "x", ref } });
    const std::vector<Chroma> live(ref.begin() + 200, ref.begin() + 320);
    const auto st = f.Feed(live);
    CHECK_EQ(st.song, 0);
    CHECK(st.posSec > 31.0 && st.posSec < 33.0);
    std::vector<Chroma> parsed;
    CHECK(ParseChroma(SerializeChroma(ref), parsed));
    CHECK_EQ(parsed.size(), ref.size());
    CHECK(!ParseChroma("basura", parsed));
}

TEST(Follow_PicksTheMonitorThatIsPlaying) {
    const std::string inputs = "Sink Input #1\n\tSink: 37\n\tCorked: no\n\tapplication.name = \"speech-dispatcher-dummy\"\n"
                               "Sink Input #2\n\tSink: 97\n\tCorked: no\n\tapplication.name = \"Brave\"\n";
    CHECK_EQ(PickActiveMonitor(inputs, "37\teq\tPipeWire\n97\teasyeffects_sink\tPipeWire\n"),
             std::string("easyeffects_sink.monitor"));
    CHECK_EQ(PickActiveMonitor("", "97\tx\n"), std::string(""));
}

TEST(Auto_LocalLyricsWithSyncedTimings) {
    CHECK(TitleMatches("Grupo - La Razón de mi Vida (en vivo)", "la razon de mi vida"));
    CHECK(!TitleMatches("Otra cosa", "La razón de mi vida"));
    CHECK(!TitleMatches("Santo es", "Santo"));
    const auto b = BlocksFromSlides(ParseLrc("[00:01]uno dos\n[00:02]tres\n[00:09]cuatro"), { "uno dos\ntres", "cuatro" });
    REQUIRE(b.size() == 2u);
    CHECK_EQ(b[1].timeMs, 9000);
    CHECK(BlocksFromSlides(ParseLrc("[00:01]nada que ver"), { "a b", "c d" }).empty());
}

TEST(Auto_FuzzyTitles) {
    CHECK(TitleMatches("La Rason De Mi Vida - Gladys Muñoz | Coros 2024", "La razón de mi vida"));   // errata
    CHECK(TitleMatches("Gladys Muñoz, razón y vida (letra)", "La razón de mi vida"));
    CHECK(!TitleMatches("Mora en mi vida - Gladys Muñoz", "La razón de mi vida"));
    CHECK_EQ(LyricsQuery("", "Grupo - Tema ft. Otro (En Vivo) #adoracion"), std::string("Grupo - Tema"));
    const auto q = LyricsQueries("Canal", "La razón de mi vida | Iglesia Central - Video Oficial");
    REQUIRE(q.size() >= 2u);
    CHECK_EQ(q[1], std::string("La razón de mi vida Iglesia Central"));
    CHECK(!HitMatches("Tom Waits - Little Drop Of Poison (Lyrics) HD", "Tom Waits", "Danno"));   // otra canción
    CHECK(HitMatches("Tom Waits - Little Drop Of Poison (Lyrics) HD", "Little Drop of Poison", "Tom Waits"));
}

TEST(Auto_CleansParenthesesAndRepeatMarks) {
    CHECK_EQ(CleanLyricText("//Santo es el Señor//\n(Coro) [x2]\nAleluya (amén)", true, true),
             std::string("Santo es el Señor\nAleluya"));
    CHECK_EQ(CleanLyricText("//a// (b)", false, true), std::string("a (b)"));
    CHECK_EQ(CleanLyricText("//a// (b)", true, false), std::string("a"));
}

// Canción sintética: un acorde distinto cada medio segundo, subida `shift` semitonos.
static std::vector<Chroma> SynthSong(unsigned seed, int shift, int chords) {
    std::vector<int16_t> pcm;
    for (int c = 0; c < chords; ++c) {
        double hz[3];
        for (double& h : hz) {
            seed = seed * 1103515245u + 12345u;
            h = 220.0 * std::pow(2.0, (static_cast<int>((seed >> 16) % 24) + shift) / 12.0);
        }
        for (int i = 0; i < kFollowRate / 2; ++i) {
            const double t = static_cast<double>(pcm.size()) / kFollowRate;
            double v = 0;
            for (double h : hz) v += std::sin(2.0 * 3.14159265358979 * h * t);
            pcm.push_back(static_cast<int16_t>(v * 5000));
        }
    }
    ChromaExtractor x;
    std::vector<Chroma> out;
    x.Push(pcm.data(), pcm.size(), out);
    return out;
}

TEST(Follow_SameSongInAnotherKey) {
    const auto ref = SynthSong(7, 0, 120);
    for (int shift : { 0, 1, -3, 5 }) {
        const auto played = SynthSong(7, shift, 120);
        AudioFollower f;
        f.SetSongs({ { "x", ref } });
        const auto st = f.Feed({ played.begin() + 200, played.begin() + 320 });
        CHECK_EQ(st.song, 0);
        CHECK(st.posSec > 31.0 && st.posSec < 33.0);
        CHECK_EQ(st.shift, (shift + 12) % 12);
    }
    AudioFollower other;
    other.SetSongs({ { "x", ref } });
    const auto unrelated = SynthSong(99, 0, 120);
    CHECK_EQ(other.Feed({ unrelated.begin() + 200, unrelated.begin() + 320 }).song, -1);
}

TEST(Auto_SongMemoryRoundTrip) {
    SongMemory m;
    m.delay = -15;
    m.chosen = true;
    m.hit.title = "Canción";
    m.hit.synced = "[00:01]uno";
    const std::string key = "p\nGrupo\nCanción";
    SongMemory r;
    REQUIRE(ParseSongMemory(SerializeSongMemory(key, m), key, r));
    CHECK_EQ(r.delay, -15);
    CHECK(r.chosen);
    CHECK_EQ(r.hit.synced, m.hit.synced);
    CHECK(!ParseSongMemory(SerializeSongMemory(key, m), "otra", r));
    CHECK(!ParseSongMemory("basura", key, r));
    CHECK_EQ(SongMemoryFile(key).size(), 21u);
}

TEST(Auto_ParseSongRec) {
    RecognizedSong s;
    REQUIRE(ParseSongRec(R"({"matches":[{"offset":42.5}],"track":{"title":"Tema","subtitle":"Grupo"}})", s));
    CHECK_EQ(s.title, std::string("Tema"));
    CHECK_EQ(s.artist, std::string("Grupo"));
    CHECK(s.offsetSec > 42.4 && s.offsetSec < 42.6);
    CHECK(!ParseSongRec(R"({"matches":[]})", s));
    CHECK(!ParseSongRec("error de red", s));
}

TEST(Auto_LyricsLanguage) {
    const std::string es = "[00:01.00]Yo quiero que tu amor\n[00:05.00]sea para mi la luz del camino";
    const std::string en = "[00:01.00]I know that you love me\n[00:05.00]and we are the light of the world";
    CHECK_EQ(LyricsLanguage(es), 1);
    CHECK_EQ(LyricsLanguage(en), 2);
    CHECK_EQ(LyricsLanguage("la la la na na"), 0);
    std::vector<LyricsHit> hits(2);
    hits[0].synced = es;
    hits[1].synced = en;
    KeepLanguage(hits, 2);
    REQUIRE(hits.size() == 1u);
    CHECK_EQ(hits[0].synced, en);
}
