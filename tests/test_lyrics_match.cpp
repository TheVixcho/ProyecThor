#include "ptest.h"
#include "LyricsMatch.h"

using namespace proyecthor::core;

namespace {
LyricsMatcher Library() {
    LyricsMatcher m;
    m.SetSongs({
        { "Voz de mi amado", { "La voz de mi amado se oye ya", "Ya viene saltando sobre los montes",
                               "Y el mar se abrió\nY el pueblo del Señor cruzó" } },
        { "Danza de amor", { "Las bodas del cordero ya se acercan", "Esta es la danza\nEs la danza de amor" } },
        { "Me reivindicará", { "Perdido estaba en el olvido", "Porque tú me reivindicarás\nY tus promesas yo las tomaré" } },
    });
    return m;
}
}

TEST(LyricsMatch_Words) {
    const auto w = LyricWords("¡Señor, ABRIÓ… el mar!");
    CHECK(w.size() == 4);
    CHECK(w[0] == "senor");
    CHECK(w[1] == "abrio");
}

TEST(LyricsMatch_FindsSongAndStanzaWithMistakes) {
    const auto m = Library();
    const auto hit = m.Find("y el mar se abrio i el pueblo del señor cruso");
    CHECK(hit.Sure());
    CHECK(hit.song == 0);
    CHECK(hit.block == 2);
}

TEST(LyricsMatch_StanzaIsWhereTheSingingEnds) {
    const auto m = Library();
    const auto hit = m.Find("las bodas del cordero ya se acercan esta es la danza es la danza de amor");
    CHECK(hit.song == 1);
    CHECK(hit.block == 1);
}

TEST(LyricsMatch_IgnoresTalking) {
    const auto m = Library();
    CHECK(!m.Find("buenos dias hermanos vamos a abrir la biblia en el libro de juan").Sure());
    CHECK(!m.Find("gracias por ver el video").Sure());
}
