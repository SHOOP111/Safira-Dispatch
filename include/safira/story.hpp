#pragma once

#include "safira/base.hpp"

namespace safira {

// All progress, including the current line and any outstanding choice, travels
// in the save. The script has no mutable state and needs no update tick.
struct Story {
    int stage{};
    int page{};
    int flags{};    // decisions
    int marks{};    // evidence and completed leads
    int puzzle{};   // current investigation
    int ending{};   // zero until the closing scene is complete
    bool talking{};
};

inline constexpr float storyRadius = 6.5f;

Target storyTarget(const Story&, const City&);
bool beginStory(Story&, const City&, const Player&);
Talk storyTalk(const Story&);
void advanceStory(Story&, Player&, int choice = 0);
std::string storyChapter(const Story&);
std::vector<std::string> storyJournal(const Story&);
bool validStory(const Story&);

} // namespace safira
