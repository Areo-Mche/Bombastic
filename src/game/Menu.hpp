#pragma once

#include "core/Renderer.hpp"
#include "core/SaveSystem.hpp"

#include <string>
#include <vector>

namespace bombastic {

class Menu {
public:
    void renderMain(Renderer& renderer, int selectedIdx, float elapsed,
                    bool soundEnabled, bool logoAnimEnabled) const;
    void renderControls(Renderer& renderer) const;
    void renderLeaderboard(Renderer& renderer, const std::vector<ScoreEntry>& scores) const;
    void renderPause(Renderer& renderer, int selectedIdx, bool soundEnabled) const;
    void renderGameOver(Renderer& renderer, const std::string& reason,
                        const ScoreEntry& runStats, bool isNewRecord) const;
};

} // namespace bombastic