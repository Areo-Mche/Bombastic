#pragma once

#include <string>
#include <vector>

namespace bombastic {

struct ScoreEntry {
    int score = 0;
    int distance = 0;
    int maxCombo = 1;
    int maxWeapon = 1;
};

class SaveSystem {
public:
    static std::vector<ScoreEntry> loadScores(const std::string& path);
    // رکورد جدید را ذخیره می‌کند و true برمی‌گرداند اگر رتبه اول (New High Score) شود
    static bool saveScore(const std::string& path, const ScoreEntry& entry);
};

} // namespace bombastic