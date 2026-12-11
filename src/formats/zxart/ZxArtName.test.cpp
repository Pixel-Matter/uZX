#include "ZxArtName.h"

#include <JuceHeader.h>

namespace MoTool::uZX {

class ZxArtNameTest : public juce::UnitTest
{
public:
    ZxArtNameTest() : UnitTest("ZxArtName", "MoTool") {}

    void runTest() override {
        beginTest("A zxart name gives the author, title, year, party and place");
        expectName("nq - Frontiers (2016) (ZX Enhanced compo 2016, 2)",
                   "artist = nq, title = Frontiers, date = 2016, party = ZX Enhanced compo 2016, place = 2, ");
        expectName("A - B (2001) (Party, With, Commas, 03)",
                   "artist = A, title = B, date = 2001, party = Party, With, Commas, place = 3, ");

        beginTest("Underscores are spaces; other groups, dashes inside words and a second dash stay in the title");
        expectName("Sauron_-_Jam_(main_theme)_(1999)", "artist = Sauron, title = Jam (main theme), date = 1999, ");
        expectName("D-Juice_-_love_you_(summermilk)_(2000)",
                   "artist = D-Juice, title = love you (summermilk), date = 2000, ");
        expectName("Author - Title - Remix", "artist = Author, title = Title - Remix, ");

        beginTest("A collection's track number in front is left out");
        expectName("04_Igoval - ZX-SOS (1998)", "artist = Igoval, title = ZX-SOS, date = 1998, ");
        expectName("13. Gasman - Six Miles High (2005)", "artist = Gasman, title = Six Miles High, date = 2005, ");
        expectName("4mat - Title", "artist = 4mat, title = Title, ");

        beginTest("A year out of range stays in the title");
        expectName("Some - Tune (1975)", "artist = Some, title = Tune (1975), ");
        expectName("Some - Tune (" + juce::String(juce::Time::getCurrentTime().getYear() + 1) + ")",
                   "artist = Some, title = Tune (" + juce::String(juce::Time::getCurrentTime().getYear() + 1) + "), ");
        expectName("Some - Tune (1978)", "artist = Some, title = Tune, date = 1978, ");

        beginTest("A name with no author, year or party says nothing");
        expectName("hypergy", "");
        expectName("2019_nq_TESTOTUNOHARDOCORE", "");
        expectName("200_percent_partyfinal.1", "");
        expectName("Tune (live, take two)", "");
    }

private:
    void expectName(const juce::String& name, const juce::String& expected) {
        expectEquals(readZxArtName(name).getDescription(), expected, name);
    }
};

static ZxArtNameTest zxArtNameTest;

}  // namespace MoTool::uZX
