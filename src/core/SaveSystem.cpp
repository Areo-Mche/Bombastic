#include "core/SaveSystem.hpp"

#include <algorithm>
#include <filesystem>
#include <fstream>

namespace bombastic {

std::vector<ScoreEntry> SaveSystem::loadScores(const std::string& path) {
    std::vector<ScoreEntry> list;
    std::ifstream in(path);
    if (!in.is_open()) return list;

    ScoreEntry e{};
    while (in >> e.score >> e.distance >> e.maxCombo >> e.maxWeapon) {
        list.push_back(e);
    }

    std::sort(list.begin(), list.end(), [](const ScoreEntry& a, const ScoreEntry& b) {
        return a.score > b.score;
    });
    if (list.size() > 10) list.resize(10);
    return list;
}

bool SaveSystem::saveScore(const std::string& path, const ScoreEntry& entry) {
    auto list = loadScores(path);
    bool isNewBest = list.empty() || (entry.score > list.front().score);

    list.push_back(entry);
    std::sort(list.begin(), list.end(), [](const ScoreEntry& a, const ScoreEntry& b) {
        return a.score > b.score;
    });
    if (list.size() > 10) list.resize(10);

    try {
        std::filesystem::path p(path);
        if (p.has_parent_path()) {
            std::filesystem::create_directories(p.parent_path());
        }
        std::ofstream out(path, std::ios::trunc);
        if (out.is_open()) {
            for (const auto& s : list) {
                out << s.score << ' ' << s.distance << ' ' << s.maxCombo << ' ' << s.maxWeapon << '\n';
            }
        }
    } catch (...) {
        // در صورت عدم دسترسی نوشتن، اجرای بازی مختل نشود
    }

    return isNewBest;
}

} // namespace bombastic