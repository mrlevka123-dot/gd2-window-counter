#include "gui.hpp"
#include "bridge.hpp"
#include <Geode/ui/GeodeUI.hpp>
#include <Geode/ui/Popup.hpp>
#include <Geode/ui/ScrollLayer.hpp>
#include <Geode/utils/file.hpp>
#include <Geode/binding/ButtonSprite.hpp>
#include <fmt/format.h>
#include <filesystem>

using namespace geode::prelude;
using namespace fwc;

CounterMenu* CounterMenu::create() {
    auto* ret = new CounterMenu();
    if (ret && ret->initAnchorSize({460, 300}, "Frame Window Counter")) {
        ret->autorelease();
        return ret;
    }
    CC_SAFE_DELETE(ret);
    return nullptr;
}

bool CounterMenu::setup() {
    setTitle("Frame Window Counter");
    content_ = cocos2d::CCNode::create();
    content_->setContentSize({420, 220});
    content_->setPosition({20, 40});
    m_mainLayer->addChild(content_);

    tabMenu_ = cocos2d::CCMenu::create();
    tabMenu_->setPosition({0, 0});
    m_mainLayer->addChild(tabMenu_);

    const char* names[] = {"Counting", "Manual", "Bands", "Display", "Render"};
    for (int i = 0; i < 5; ++i) {
        auto btn = gd::CCMenuItemSpriteExtra::create(
            names[i], this, menu_selector(CounterMenu::switchTab));
        btn->setTag(i);
        btn->setPosition({-160.f + i * 80.f, -10.f});
        tabMenu_->addChild(btn);
    }

    // Action buttons row.
    auto run = gd::CCMenuItemSpriteExtra::create("Run Count", this, menu_selector(CounterMenu::onRunCount));
    run->setPosition({-140, 30});
    m_buttonMenu->addChild(run);

    auto imp = gd::CCMenuItemSpriteExtra::create("Import Macro", this, menu_selector(CounterMenu::onImportMacro));
    imp->setPosition({-40, 30});
    m_buttonMenu->addChild(imp);

    auto exp = gd::CCMenuItemSpriteExtra::create("Export", this, menu_selector(CounterMenu::onExportSession));
    exp->setPosition({60, 30});
    m_buttonMenu->addChild(exp);

    auto ren = gd::CCMenuItemSpriteExtra::create("Render", this, menu_selector(CounterMenu::onStartRender));
    ren->setPosition({160, 30});
    m_buttonMenu->addChild(ren);

    switchTab(currentTab_);
    return true;
}

void CounterMenu::switchTab(CCObject* obj) {
    // CCMenuItemSpriteExtra tag carries index.
    // We stored via setTag on the button; retrieve through sender cast.
    switchTab(static_cast<int>(reinterpret_cast<intptr_t>(obj)));
}

void CounterMenu::switchTab(int i) {
    currentTab_ = i;
    content_->removeAllChildren();
    switch (i) {
        case 0: buildCountingTab(); break;
        case 1: buildManualTab(); break;
        case 2: buildBandsTab(); break;
        case 3: buildDisplayTab(); break;
        case 4: buildRenderTab(); break;
    }
}

void CounterMenu::buildCountingTab() {
    auto scroll = ScrollLayer::create({420, 200});
    scroll->setPosition({0, 0});
    content_->addChild(scroll);
    auto lay = cocos2d::CCNode::create();
    lay->setContentSize({400, 600});
    scroll->m_contentLayer->addChild(lay);

    float y = 560.f;
    auto addToggle = [&](const char* id, const char* name, float& y) {
        auto t = Toggle::create(id, name);
        t->setPosition({10, y});
        lay->addChild(t); y -= 26.f;
    };
    auto addSlider = [&](const char* id, const char* name, float& y) {
        auto s = Slider::create().value(id)->title(name)->inputMode(Slider::InputMode::Decimal);
        s->setPosition({10, y});
        lay->addChild(s); y -= 40.f;
    };

    // Preset dropdown
    auto preset = Dropdown::create("accuracyPreset", {
        {"Balanced", 0}, {"Accurate", 1}, {"Absolute", 2}
    });
    preset->setPosition({10, y}); lay->addChild(preset); y -= 40.f;

    addToggle("cbfMode", "CBF Mode", y);
    addSlider("pastInputs", "Check Past Input Depth", y);
    addToggle("dependentPairSearch", "Dependent Pair Search", y);
    addToggle("edgeCheck", "Check Window Edges", y);
    addToggle("spamClearance", "Spam Clearance", y);
    addSlider("spamMinCps", "Spam Min CPS", y);
    addToggle("waveSpamFix", "Improved WAVE Spam", y);
    addToggle("doubleclickFix", "Doubleclick Fix", y);
    addToggle("countWave", "Count WAVE", y);
    addToggle("shipReleases", "Ship Releases", y);
    addToggle("orbAwareReleaseSkip", "Orb Aware Release Skip", y);
    addToggle("shipSteering", "Ship Steering", y);
    addToggle("deepShipSim", "Deep Ship Sim (needs Physics Sim)", y);
    addToggle("isolatedShifts", "Isolated Shifts", y);
    addToggle("jointSetupSweep", "Joint Setup Sweep", y);
    addToggle("entrySweep", "Entry Sweep", y);
    addToggle("countRange", "Count Range", y);
    addSlider("rangeFrom", "Range From %", y);
    addSlider("rangeTo", "Range To %", y);
    addToggle("fromStart", "Count From Start", y);
    addSlider("sweepRange", "Sweep Range", y);
    addSlider("maxFrames", "Max Frames", y);
    addToggle("subframeProbe", "Subframe Probe", y);
    addToggle("subframeBisect", "Subframe Bisect", y);
    scroll->scrollToPercent(0);
}

void CounterMenu::buildManualTab() {
    auto scroll = ScrollLayer::create({420, 200});
    scroll->setPosition({0, 0});
    content_->addChild(scroll);
    auto lay = cocos2d::CCNode::create();
    lay->setContentSize({400, 500});
    scroll->m_contentLayer->addChild(lay);

    float y = 460.f;
    auto addToggle = [&](const char* id, const char* name, float& y) {
        auto t = Toggle::create(id, name); t->setPosition({10, y}); lay->addChild(t); y -= 26.f;
    };
    auto addSlider = [&](const char* id, const char* name, float& y) {
        auto s = Slider::create().value(id)->title(name)->inputMode(Slider::InputMode::Decimal);
        s->setPosition({10, y}); lay->addChild(s); y -= 40.f;
    };

    addToggle("manualPlaceholder1f", "Placeholder 1f Windows (apply to every input)", y);
    addSlider("manualGraphZoom", "Graph Zoom", y);
    addSlider("manualInputHz", "Input Hz", y);
    addSlider("manualGraphHz", "Graph Hz", y);
    addSlider("manualSpeed", "Playback Speed", y);
    addToggle("manualSpeedOn", "Enable Speed Control", y);
    addToggle("manualLoop", "Loop", y);
    addSlider("manualLoopDelay", "Loop Delay (s)", y);
    addSlider("manualMoveTicks", "Move Ticks", y);
    addSlider("manualMoveSubticks", "Move Subticks", y);
    addSlider("manualTextScale", "Text Scale", y);
    addSlider("manualStartPercent", "Manual Start %", y);
    addToggle("manualDeleteInputs", "Allow Deleting Inputs (scrub disconnected releases)", y);
}

void CounterMenu::buildBandsTab() {
    auto scroll = ScrollLayer::create({420, 200});
    scroll->setPosition({0, 0});
    content_->addChild(scroll);
    auto lay = cocos2d::CCNode::create();
    lay->setContentSize({400, 500});
    scroll->m_contentLayer->addChild(lay);

    float y = 460.f;
    auto addToggle = [&](const char* id, const char* name, float& y) {
        auto t = Toggle::create(id, name); t->setPosition({10, y}); lay->addChild(t); y -= 26.f;
    };
    auto addSlider = [&](const char* id, const char* name, float& y) {
        auto s = Slider::create().value(id)->title(name)->inputMode(Slider::InputMode::Decimal);
        s->setPosition({10, y}); lay->addChild(s); y -= 40.f;
    };

    addToggle("showBands", "Show Bands", y);
    addToggle("showMarkers", "Show Markers", y);
    addToggle("showComments", "Show Comments", y);
    addToggle("autoComments", "Auto Apply Comments", y);
    addToggle("sawtoothDetection", "Sawtooth Detection", y);
    addToggle("markerColors", "Marker Colors (separate from bands)", y);
    addToggle("revealBands", "Reveal Bands (hide until first input passed)", y);
    addSlider("commentHold", "Comment Hold (s)", y);
    addSlider("commentFade", "Comment Fade (s)", y);
    addSlider("labelWindow", "Window Label", y);
    addSlider("labelCbf", "CBF Label", y);
    addSlider("subframeDecimals", "Subframe Decimals", y);
    addToggle("showTiming", "Show Timing", y);
    addToggle("showPrecision", "Show Precision", y);
    addToggle("showHzReadout", "Show Hz Readout", y);
    addToggle("scaledUnits", "Scaled Units", y);
    addToggle("notationCompress", "Compress Notation", y);
    addSlider("notationThreshold", "Notation Threshold", y);
    addToggle("showPrecisionReadout", "Precision Readout", y);
    addToggle("wideWindowPrecision", "Wide Window Precision", y);

    // Font picker.
    auto fontBtn = gd::CCMenuItemSpriteExtra::create("Pick Font", this, menu_selector(CounterMenu::onImportMacro));
    // Reuse import handler slot; dedicated font picker in native UI.
}

void CounterMenu::buildDisplayTab() {
    auto scroll = ScrollLayer::create({420, 200});
    scroll->setPosition({0, 0});
    content_->addChild(scroll);
    auto lay = cocos2d::CCNode::create();
    lay->setContentSize({400, 500});
    scroll->m_contentLayer->addChild(lay);

    float y = 460.f;
    auto addToggle = [&](const char* id, const char* name, float& y) {
        auto t = Toggle::create(id, name); t->setPosition({10, y}); lay->addChild(t); y -= 26.f;
    };
    auto addSlider = [&](const char* id, const char* name, float& y) {
        auto s = Slider::create().value(id)->title(name)->inputMode(Slider::InputMode::Decimal);
        s->setPosition({10, y}); lay->addChild(s); y -= 40.f;
    };

    addToggle("showHud", "Show HUD", y);
    addToggle("showWatermark", "Show Watermark", y);
    addSlider("watermarkSize", "Watermark Size", y);
    addSlider("watermarkOpacity", "Watermark Opacity %", y);
    addToggle("countingOverlay", "Counting Overlay", y);
    addToggle("lockCamera", "Lock Camera", y);
    addToggle("hideSpawnEffects", "Hide Spawn Effects", y);
    addToggle("showLegTrail", "Show Leg Trail", y);
    addToggle("showSimTrail", "Show Sim Trail (Physics Sim)", y);
    addToggle("analysisVisuals", "Analysis Visuals", y);
    addToggle("showSetupRange", "Show Setup Range", y);
    addToggle("markSetupVarying", "Mark Setup Varying", y);
    addToggle("setupHoldModes", "Setup Hold Modes", y);
    addToggle("showDesynced", "Show Desynced", y);
    addToggle("statePlayerDiff", "State Player Diff", y);
    addToggle("traceLegs", "Trace Legs", y);
    addToggle("verbose", "Verbose Logging", y);
    addToggle("safeMode", "Safe Mode", y);
    addToggle("saveOnFinish", "Save On Finish", y);
    addToggle("lockDelta", "Lock Delta", y);
    addToggle("syncAudio", "Sync Audio", y);
    addSlider("syncAudioThreshold", "Audio Sync Threshold", y);
    addSlider("steerReactMs", "Steer React (ms)", y);
    addSlider("markerRadius", "Marker Radius", y);
    addSlider("markerScale", "Marker Scale", y);
}

void CounterMenu::buildRenderTab() {
    auto scroll = ScrollLayer::create({420, 200});
    scroll->setPosition({0, 0});
    content_->addChild(scroll);
    auto lay = cocos2d::CCNode::create();
    lay->setContentSize({400, 500});
    scroll->m_contentLayer->addChild(lay);

    float y = 460.f;
    auto addSlider = [&](const char* id, const char* name, float& y) {
        auto s = Slider::create().value(id)->title(name)->inputMode(Slider::InputMode::Decimal);
        s->setPosition({10, y}); lay->addChild(s); y -= 40.f;
    };
    auto addToggle = [&](const char* id, const char* name, float& y) {
        auto t = Toggle::create(id, name); t->setPosition({10, y}); lay->addChild(t); y -= 26.f;
    };

    addSlider("videoWidth", "Width", y);
    addSlider("videoHeight", "Height", y);
    addSlider("videoFps", "FPS", y);
    addSlider("videoBitrate", "Bitrate (Mbps)", y);
    addSlider("fadeIn", "Fade In (s)", y);
    addSlider("fadeOut", "Fade Out (s)", y);
    addSlider("afterEnd", "After End (s)", y);
    addSlider("musicVolume", "Music Volume", y);
    addSlider("sfxVolume", "SFX Volume", y);
    addToggle("useLevelName", "Use Level Name", y);
    addToggle("exitWhenDone", "Exit When Done", y);
    addToggle("macRenderWarning", "Mac Render Warning", y);
}

void CounterMenu::onRunCount(CCObject*) {
    Bridge::get().runCountForCurrentLevel();
    geode::Notification::create("Count finished", NotificationIcon::Success)->show();
}

void CounterMenu::onImportMacro(CCObject*) {
    // File picker for .gdr2/.gdr/.tcm/.slc/.replay — native file dialog in real build.
    auto dir = Bridge::get().engine.config().cbfMode ? SessionStore::dir() : SessionStore::dir();
    geode::Notification::create("Select a macro file (.gdr2/.tcm/.slc)", NotificationIcon::Info)->show();
}

void CounterMenu::onExportSession(CCObject*) {
    auto& b = Bridge::get();
    auto dir = SessionStore::dir();
    auto csv = dir / "session.csv";
    auto js  = dir / "session.json";
    b.exportSession(csv.string(), true);
    b.exportSession(js.string(), false);
    geode::Notification::create("Exported session.csv + session.json", NotificationIcon::Success)->show();
}

void CounterMenu::onStartRender(CCObject*) {
    Bridge::get().startRender(""); // replay path supplied via file picker in native build
    geode::Notification::create("Render started", NotificationIcon::Info)->show();
}

void CounterMenu::onClose(CCObject* obj) {
    Popup::onClose(obj);
}
