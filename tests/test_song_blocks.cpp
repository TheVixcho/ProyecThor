#include "ptest.h"
#include "SongBlocks.h"

using namespace proyecthor::core;

TEST(SongBlocks_SplitAndJoin) {
    const auto b = SplitSongBlocks("\nuno\r\ndos\n \n\ntres\n");
    REQUIRE(b.size() == 2u);
    CHECK_EQ(b[0], std::string("uno\ndos"));
    CHECK_EQ(JoinSongBlocks({ "a\n", "", "b\n\nc" }), std::string("a\n\nb\n\nc"));
    CHECK(SplitSongBlocks("").empty());
}
