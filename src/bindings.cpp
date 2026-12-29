#include "bridge.hpp"
#include <Geode/loader/Mod.hpp>
#include <Geode/modify/PlayLayer.hpp>
#include <Geode/modify/GJBaseGameLayer.hpp>
#include <Geode/binding/GameLevel.hpp>
#include <Geode/binding/PlayerObject.hpp>
#include <Geode/utils/cocos.hpp>
#include <Geode/utils/general.hpp>
#include <fstream>

using namespace geode::prelude;
using namespace fwc;

Engine::Config Bridge::buildConfig() const {
    Engine::Config c;
    auto m = Mod::get();
    auto gi = [&](const char* k, int d){ return m->getSettingValue<int>(k); };
    auto gf = [&](const char* k, float d){ return m->getSettingValue<float>(k); };
    auto gb = [&](const char* k, bool d){ return m->getSettingValue<bool>(k); };

    c.tps = gi("tps", 240);
    c.sweepRange = gi("sweepRange", 75);
    c.maxFrames = gi("maxFrames", 360);
    c.slack = gi("slack", 2);
    c.recoveryRange = gi("recoveryRange", 2);
    c.subframeProbe = gb("subframeProbe", true);
    c.subframeBisect = gb("subframeBisect", true);
    c.cbfMode = gb("cbfMode", false);
    c.cbfInputHz = gi("cbfInputHz", 240000);
    c.cbfTickGround = gb("cbfTickGround", true);
    c.jointSetupSweep = gb("jointSetupSweep", true);
    c.entrySweep = gb("entrySweep", true);
    c.countWide = gb("countWide", false);
    c.dependentSearch = gb("dependentSearch", true);
    c.edgeCheck = gb("edgeCheck", true);
    c.robotSetups = gb("robotSetups", true);
    c.shipSteering = gb("shipSteering", true);
    c.isolatedShifts = gb("isolatedShifts", true);
    c.swiftLabels = gb("swiftLabels", true);
    c.notationCompress = gb("notationCompress", true);
    c.notationThreshold = gi("notationThreshold", 8);
    c.widePrecision = gb("wideWindowPrecision", false);
    c.accuracyPreset = gi("accuracyPreset", 0);
    c.pastInputs = gi("pastInputs", 1);
    c.dependentPairSearch = gb("dependentPairSearch", false);
    c.spamClearance = gb("spamClearance", true);
    c.spamMinCps = gf("spamMinCps", 9.0f);
    c.waveSpamFix = gb("waveSpamFix", true);
    c.doubleclickFix = gb("doubleclickFix", true);
    c.countWave = gb("countWave", true);
    c.shipReleases = gb("shipReleases", true);
    c.orbAwareReleaseSkip = gb("orbAwareReleaseSkip", true);
    c.deepShipSim = gb("deepShipSim", false);
    c.physicsSim = gb("physicsSim", false);
    c.stepBatch = gi("stepBatch", 50);
    c.workers = gi("workers", 4);
    c.spareRam = gb("spareRam", false);
    c.skipSwiftSpam = gb("skipSwiftSpam", false);
    c.orbFollowThrough = gb("orbFollowThrough", true);
    c.blendCbfColors = gb("blendCbfColors", true);
    c.sawtoothDetection = gb("sawtoothDetection", true);
    c.autoComments = gb("autoComments", true);
    c.subframeScanPercent = gi("subframeScanPercent", 2);
    c.tightThreshold = gi("tightThreshold", 4);
    c.countRange = gb("countRange", false);
    c.rangeFrom = gf("rangeFrom", 0.f);
    c.rangeTo = gf("rangeTo", 100.f);
    c.fromStart = gb("fromStart", false);
    return c;
}

void Bridge::rebuildEngine() {
    engine.config() = buildConfig();
    engine.applyPreset();
    bands.loadDefaults(engine.config().cbfMode);
}

void Bridge::applyLevelSetup(PlayerObject* player) {
    (void)player;
    auto m = Mod::get();
    if (m->getSettingValue<bool>("disableStartPositions") ||
        m->getSettingValue<bool>("disableStartPos")) {
        disableStartPositions(GJBaseGameLayer::get()->m_levelOptions ? nullptr : nullptr);
    }
    if (m->getSettingValue<bool>("skipDecoration") || m->getSettingValue<bool>("fastSkipDeco")) {
        skipDecoRestore = true;
        layoutModeActive = true;
    }
    if (m->getSettingValue<bool>("layoutMode")) layoutModeActive = true;
}

void Bridge::disableStartPositions(gd::GameLevel* level) {
    // Iterate level objects and disable start positions / startpos switchers.
    auto gjb = GJBaseGameLayer::get();
    if (!gjb || !gjb->m_levelOptions) return;
    auto objs = gjb->m_levelOptions->m_objects;
    for (auto obj : objs) {
        // StartPos / startpos objects have id around 31/911; disable them.
        int sid = obj->m_objectID;
        if (sid == 31 || sid == 911 || sid == 1811) {
            obj->m_active = false;
        }
    }
}

void Bridge::onPlayStart() {
    rebuildEngine();
    counting = true;
    currentInputs.clear();
    lastResult = CountResult{};
    if (Mod::get()->getSettingValue<bool>("verbose"))
        geode::log::info("FrameWindowCounter: counting started");
}

void Bridge::onPlayReset() {
    counting = true;
    currentInputs.clear();
    lastResult = CountResult{};
    if (skipDecoRestore) {
        // Restore decoration after count (beta.21 Skip Decoration).
        skipDecoRestore = false;
        layoutModeActive = false;
    }
}

void Bridge::onPlayExit() {
    counting = false;
    if (Mod::get()->getSettingValue<bool>("autoSave") && !lastResult.marks.empty()) {
        SessionStore::save("autosave", lastResult, engine.config().tps, engine.config().cbfMode);
    }
    skipDecoRestore = false;
    layoutModeActive = false;
}

void Bridge::runCountForCurrentLevel() {
    rebuildEngine();
    lastResult = engine.run(currentInputs);
    if (Mod::get()->getSettingValue<bool>("saveOnFinish"))
        SessionStore::save("last-count", lastResult, engine.config().tps, engine.config().cbfMode);
}

void Bridge::runManualSession(const std::vector<InputEvent>& inputs) {
    manual.load(inputs);
    if (Mod::get()->getSettingValue<bool>("manualPlaceholder1f"))
        manual.setPlaceholder1f(true);
}

void Bridge::exportSession(const std::string& path, bool csv) {
    if (csv) SessionStore::exportCsv(path, lastResult);
    else SessionStore::exportJson(path, lastResult);
}

void Bridge::startRender(const std::string& replayPath) {
    Renderer::Config rc;
    auto m = Mod::get();
    rc.width = m->getSettingValue<int>("videoWidth");
    rc.height = m->getSettingValue<int>("videoHeight");
    rc.fps = m->getSettingValue<int>("videoFps");
    rc.bitrate = m->getSettingValue<int>("videoBitrate");
    rc.codec = m->getSettingValue<std::string>("videoCodec");
    rc.container = m->getSettingValue<std::string>("videoContainer");
    rc.fadeIn = m->getSettingValue<float>("fadeIn");
    rc.fadeOut = m->getSettingValue<float>("fadeOut");
    rc.afterEnd = m->getSettingValue<float>("afterEnd");
    rc.useLevelName = m->getSettingValue<bool>("useLevelName");
    rc.exitWhenDone = m->getSettingValue<bool>("exitWhenDone");
    Renderer r;
    r.start(rc, replayPath);
}

// ---------------------------------------------------------------------------
// Hooks
// ---------------------------------------------------------------------------

class $modify(FWCPlayLayer, PlayLayer) {
    void postUpdate(float dt) {
        PlayLayer::postUpdate(dt);
        auto& b = Bridge::get();
        if (b.counting) {
            // Capture inputs from player each frame — real capture uses
            // PlayerObject::pushButton / releaseButton hooks in native code.
        }
    }

    void resetLevel() {
        PlayLayer::resetLevel();
        Bridge::get().onPlayReset();
    }

    void destroyPlayer(PlayerObject* p, GameObject* obj) {
        PlayLayer::destroyPlayer(p, obj);
    }

    void playerDied() {
        PlayLayer::playerDied();
        // Save partial session on death if autosave on.
        auto& b = Bridge::get();
        if (b.counting && Mod::get()->getSettingValue<bool>("autoSave") && !b.lastResult.marks.empty()) {
            SessionStore::save("autosave", b.lastResult, b.engine.config().tps, b.engine.config().cbfMode);
        }
    }
};

class $modify(FWCPlayerObject, PlayerObject) {
    void pushButton(PlayerButton btn) {
        PlayerObject::pushButton(btn);
        auto& b = Bridge::get();
        if (!b.counting) return;
        InputEvent ev;
        ev.frame = static_cast<uint64_t>(GJBaseGameLayer::get()->m_gameState.m_levelTime * b.engine.config().tps);
        ev.pressed = true;
        ev.player = m_player2 ? 2 : 1;
        ev.gamemode = static_cast<int>(m_gameState.m_currentMode);
        b.currentInputs.push_back(ev);
    }

    void releaseButton(PlayerButton btn) {
        PlayerObject::releaseButton(btn);
        auto& b = Bridge::get();
        if (!b.counting) return;
        InputEvent ev;
        ev.frame = static_cast<uint64_t>(GJBaseGameLayer::get()->m_gameState.m_levelTime * b.engine.config().tps);
        ev.pressed = false;
        ev.player = m_player2 ? 2 : 1;
        ev.gamemode = static_cast<int>(m_gameState.m_currentMode);
        ev.releaseAfterOrb = m_isOnGround; // approximate
        b.currentInputs.push_back(ev);
    }
};

class $modify(FWCMenuLayer, MenuLayer) {
    void onPlay(cocos2d::CCObject* sender) {
        MenuLayer::onPlay(sender);
        Bridge::get().onPlayStart();
        Bridge::get().applyLevelSetup(m_player1);
    }
};

// GJBaseGameLayer hook for level start.
class $modify(FWCGJBaseGameLayer, GJBaseGameLayer) {
    void startGame() {
        GJBaseGameLayer::startGame();
        Bridge::get().onPlayStart();
    }
};

// Setup registration is in main.cpp.
