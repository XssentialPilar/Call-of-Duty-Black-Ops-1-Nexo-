#pragma once
#include <cstring>

namespace checkpoint::campaign {
inline constexpr const char *levels[] = {
    "cuba", "so_narrative1_frontend", "vorkuta", "pentagon", "flashpoint", "so_narrative2_frontend",
    "khe_sanh", "hue_city", "kowloon", "so_narrative3_frontend", "fullahead", "creek_1",
    "so_narrative4_frontend", "river", "wmd_sr71", "wmd", "pow", "so_narrative5_frontend",
    "rebirth", "int_escape", "underwaterbase", "outro",
};
inline constexpr unsigned levelCount = sizeof(levels) / sizeof(*levels);
inline constexpr int lastPlayable = 20;
inline constexpr const char *skills[] = {"difficultyEasy","difficultyMedium","difficultyHard","difficultyFu"};
inline int mission(int progress) {
    return unsigned(progress) < levelCount ? progress : lastPlayable;
}
// mis_difficulty is the best *completed* difficulty, in the range 1..4.
// Only migrate from this older field when no explicit selection was saved.
// An empty digit belongs to an unfinished level, not to Recruit.
inline int resumeSkill(int saved, int progress, const char *completed) {
    if (unsigned(saved) < 4) return saved;
    if (completed && progress > 0) {
        int count = 0;
        while (count < progress && count < int(levelCount) && completed[count]) ++count;
        while (count) {
            const char c = completed[--count];
            if (c >= '1' && c <= '4') return c - '1';
        }
    }
    return 1; // Legacy progress with no difficulty evidence: engine default.
}
inline bool canResume(int map, int recordedProgress, int progress) {
    // A replay can inherit a later mis_01. Never treat that replay as
    // the current campaign. A newer map also survives a stale config.
    return unsigned(map) < levelCount && unsigned(recordedProgress) <= 50 &&
        unsigned(progress) <= 50 && map >= mission(progress) && map >= mission(recordedProgress);
}
}
