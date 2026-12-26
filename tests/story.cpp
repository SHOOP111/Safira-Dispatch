#include "check.hpp"
#include "safira/story.hpp"

#include <limits>

namespace {
using namespace safira;

bool hasNote(const Story& story, std::string_view phrase) {
    const auto journal = storyJournal(story);
    return std::any_of(journal.begin(), journal.end(), [phrase](const std::string& line) {
        return line.find(phrase) != std::string::npos;
    });
}

void checkText(const Talk& talk) {
    CHECK(!talk.speaker.empty() && talk.speaker.size() <= 21);
    CHECK(!talk.text.empty() && talk.text.size() <= 180);
    CHECK(talk.choices.size() <= 3);
    for (const auto& label : talk.choices) {
        CHECK(!label.empty() && label.size() <= 47);
    }
}

struct Walkthrough {
    const City& city;
    Story story{};
    Player player{};
    int solved{};

    // The player travels to the real map marker. No internal stage IDs or
    // bits are needed to enter a conversation or follow a branch.
    void visit(Site expected, int selection = -1, std::string_view answer = {}) {
        CHECK(validStory(story));
        CHECK(!story.talking && !story.ending);
        CHECK(storyTalk(story).text.empty());
        const auto target = storyTarget(story, city);
        CHECK(target.active);
        CHECK(distance(target.pos, city.at(expected).pos) < 0.01f);
        CHECK(target.detail.starts_with(city.at(expected).name));
        CHECK(target.title.size() <= 28 && target.detail.size() <= 48);
        CHECK(storyChapter(story).size() <= 28);
        const auto journal = storyJournal(story);
        CHECK(!journal.empty() && journal.front().starts_with(target.title));
        for (const auto& entry : journal) CHECK(!entry.empty() && entry.size() <= 110);

        const int before = player.money;
        const int rep = player.reputation;
        const int stage = story.stage;
        advanceStory(story, player);
        CHECK(story.stage == stage && !story.page);
        player.pos = target.pos + Vec{storyRadius + 0.5f, 0};
        CHECK(!beginStory(story, city, player));
        player.pos = target.pos + Vec{storyRadius, 0};
        CHECK(beginStory(story, city, player));
        CHECK(!beginStory(story, city, player));

        int choices = 0;
        for (int lines = 0; story.talking; ++lines) {
            CHECK(lines < 20);
            CHECK(validStory(story));
            CHECK(player.money == before && player.reputation == rep);
            const auto line = storyTalk(story);
            checkText(line);
            const int page = story.page;
            advanceStory(story, player, -1);
            advanceStory(story, player, 3);
            if (line.choices.size() < 3) advanceStory(story, player, 2);
            CHECK(story.talking && story.page == page && !story.puzzle);
            if (line.choices.empty()) {
                advanceStory(story, player);
                continue;
            }
            ++choices;
            CHECK(selection >= 0 && selection < static_cast<int>(line.choices.size()));
            if (!answer.empty()) {
                CHECK(line.choices[selection] == answer);
                CHECK(line.choices.size() == 3);
                // Try every wrong answer before using the answer key. The
                // clue must survive resuming at the marker, without a reward.
                for (int i = 0; i < 3; ++i) {
                    if (i == selection) continue;
                    advanceStory(story, player, i);
                    CHECK(story.talking && story.puzzle && story.page == page);
                    CHECK(validStory(story) && story.stage == stage);
                    auto clue = storyTalk(story);
                    checkText(clue);
                    CHECK(clue.text != line.text && clue.choices == line.choices);
                    Story resumed = story;
                    resumed.talking = false;
                    CHECK(beginStory(resumed, city, player));
                    CHECK(storyTalk(resumed).text == clue.text);
                    CHECK(player.money == before && player.reputation == rep);
                }
                ++solved;
            }
            advanceStory(story, player, selection);
        }
        CHECK(choices == (selection < 0 ? 0 : 1));
        CHECK(story.stage != stage && !story.page && !story.puzzle);
        CHECK(validStory(story));
        CHECK(player.money >= before && player.reputation >= rep);
        const int paid = player.money;
        advanceStory(story, player);
        CHECK(player.money == paid);
    }
};

enum class Projects { None, Fare, Rota, FareThenRota, RotaThenFare };

void campaign(const City& city, Projects projects, int ending, bool other) {
    Walkthrough run{city};
    auto& story = run.story;
    run.player.car = other ? 0 : -1;
    run.visit(Site::Depot, other);
    run.visit(Site::Fountain, other);
    run.visit(Site::Mosque, other);
    run.visit(other ? Site::School : Site::Bakery);
    CHECK(hasNote(story, other ? "Olive School" : "bakers"));
    run.visit(Site::Fountain, 1, "56 jars");
    run.visit(Site::Printshop, 2, "The splash");
    run.visit(Site::Depot, other);
    CHECK(storyChapter(story).starts_with("2 /"));

    const auto deed = [&] {
        run.visit(Site::Archive);
        run.visit(Site::Library, 1, "Pointing to a footnote");
        run.visit(Site::TeaHouse);
        CHECK(hasNote(story, "Zaynab allowed"));
    };
    const auto cargo = [&] {
        run.visit(Site::Warehouse);
        run.visit(Site::Pier, other);
        run.visit(Site::Bridge, 0, "Five jars");
        CHECK(hasNote(story, other ? "crew delegate" : "without naming"));
    };
    if (other) { cargo(); deed(); }
    else { deed(); cargo(); }
    run.visit(Site::Council, 1, "Twenty-one jars");
    CHECK(storyChapter(story).starts_with("3 /"));
    run.visit(Site::Terminal);
    run.visit(Site::Lighthouse);
    run.visit(Site::Museum, 2, "23.30");
    run.visit(Site::Station);
    run.visit(Site::Warehouse, other);
    run.visit(Site::Mosque);
    run.visit(Site::Depot);
    CHECK(storyChapter(story).starts_with("4 /"));

    const auto fares = [&] {
        run.visit(Site::Observatory);
        run.visit(Site::Stadium, 1, "23.30");
        run.visit(Site::Pier);
        CHECK(hasNote(story, "Employers signed"));
    };
    const auto rota = [&] {
        run.visit(Site::Clinic);
        run.visit(Site::Workshop, 2, "Low spring lever");
        run.visit(Site::Garden);
        run.visit(Site::Souk, 0, "Lina and Rafi");
        CHECK(hasNote(story, "signed a rota"));
    };
    switch (projects) {
    case Projects::None:
        run.visit(Site::Depot, 2);
        break;
    case Projects::Fare:
        run.visit(Site::Depot, 0);
        fares();
        run.visit(Site::Depot, 1);
        break;
    case Projects::Rota:
        run.visit(Site::Depot, 1);
        rota();
        run.visit(Site::Depot, 1);
        break;
    case Projects::FareThenRota:
        run.visit(Site::Depot, 0);
        fares();
        run.visit(Site::Depot, 0);
        rota();
        break;
    case Projects::RotaThenFare:
        run.visit(Site::Depot, 1);
        rota();
        run.visit(Site::Depot, 0);
        fares();
        break;
    }

    CHECK(storyChapter(story).starts_with("5 /"));
    run.visit(Site::Council, 1, "Everyone had to pay to use a cup.");
    const bool both = projects == Projects::FareThenRota || projects == Projects::RotaThenFare;
    CHECK(run.solved == (both ? 10 : projects == Projects::Rota ? 9 : projects == Projects::Fare ? 8 : 7));
    run.visit(Site::Council, ending == 1 ? 0 : ending == 4 ? 2 : 1);
    if (both && (ending == 2 || ending == 3)) run.visit(Site::Council, ending - 2);
    constexpr Site epilogues[] = {Site::Archive, Site::Terminal, Site::Garden, Site::Orchard};
    run.visit(epilogues[ending - 1]);
    run.visit(Site::Fountain);
    run.visit(Site::Depot);
    CHECK(story.ending == ending);
    CHECK(hasNote(story, storyChapter(story)));
    CHECK(run.player.money > 2000 && run.player.reputation > 15);
    CHECK(!storyTarget(story, city).active);
    CHECK(!beginStory(story, city, run.player));
    CHECK(storyTalk(story).text.empty());
    Story broken = story;
    broken.ending = ending % 4 + 1;
    CHECK(!validStory(broken));
    broken = story;
    broken.marks = 0;
    CHECK(!validStory(broken));
    broken = story;
    broken.talking = true;
    CHECK(!validStory(broken));
}
} // namespace

void testStory() {
    using namespace safira;
    const City city = makeCity();
    CHECK(validStory({}));
    CHECK(!validStory(Story{.stage = -1}));
    CHECK(!validStory(Story{.stage = 999}));
    CHECK(!validStory(Story{.page = -1}));
    CHECK(!validStory(Story{.page = 99}));
    CHECK(!validStory(Story{.flags = 1}));
    CHECK(!validStory(Story{.marks = 1}));
    CHECK(!validStory(Story{.puzzle = 1}));
    CHECK(!validStory(Story{.ending = 4}));

    // Every combination of project order and available vote. Repeat with
    // opposite choices for each personal decision and each evidence route.
    for (bool other : {false, true}) {
        campaign(city, Projects::None, 1, other);
        campaign(city, Projects::Fare, 1, other);
        campaign(city, Projects::Fare, 2, other);
        campaign(city, Projects::Rota, 1, other);
        campaign(city, Projects::Rota, 3, other);
        for (int ending = 1; ending <= 4; ++ending) {
            campaign(city, Projects::FareThenRota, ending, other);
            campaign(city, Projects::RotaThenFare, ending, other);
        }
    }

    Walkthrough capped{city};
    capped.player.money = capped.player.reputation = std::numeric_limits<int>::max();
    capped.visit(Site::Depot, 0);
    capped.visit(Site::Fountain, 1);
    CHECK(capped.player.money == std::numeric_limits<int>::max());
    CHECK(capped.player.reputation == std::numeric_limits<int>::max());
}
