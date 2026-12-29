#pragma once
#include "fwc.hpp"
#include <Geode/Geode.hpp>

namespace fwc {

// Bridge between the pure engine and GD objects.
class Bridge {
public:
    static Bridge& get() { static Bridge b; return b; }

    Engine::Config buildConfig() const;
    void applyLevelSetup(PlayerObject* player);
    void disableStartPositions(gd::GameLevel* level);
    void onPlayStart();
    void onPlayReset();
    void onPlayExit();
    void runCountForCurrentLevel();
    void runManualSession(const std::vector<InputEvent>& inputs);
    void exportSession(const std::string& path, bool csv);
    void startRender(const std::string& replayPath);

    Engine engine{Engine::Config{}};
    ManualSession manual;
    BandSet bands;
    std::vector<InputEvent> currentInputs;
    fwc::CountResult lastResult;
    bool counting = false;
    bool layoutModeActive = false;
    bool skipDecoRestore = false;

private:
    Bridge() { bands.loadDefaults(false); engine.config() = buildConfig(); }
    void rebuildEngine();
public:
    void rebuildEnginePublic() { rebuildEngine(); }
};

} // namespace fwc
