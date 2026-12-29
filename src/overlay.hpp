#pragma once
#include <Geode/Geode.hpp>
#include "fwc.hpp"

namespace fwc {

// Renders measured windows as bands + markers + labels in a CCNode overlay.
class Overlay : public cocos2d::CCNode {
public:
    static Overlay* create();
    bool init() override;
    void update(float dt) override;
    void setResult(const CountResult& r);
    void setBands(const BandSet& bs);
    void setConfig(const Engine::Config& c);

    // HUD band readouts (top of screen).
    void drawHud(cocos2d::CCDrawNode* dn, const cocos2d::CCRect& screen);
    // World-space bands and markers.
    void drawWorld(cocos2d::CCDrawNode* dn);

private:
    CountResult result_;
    BandSet bands_;
    Engine::Config cfg_;
    std::map<int, int> bandCounts_;      // band id -> count (for reveal)
    std::map<int, bool> bandRevealed_;
    float hudX_ = 8.f, hudY_ = 8.f;
    float commentX_ = 50.f, commentY_ = 75.f;
    float commentHold_ = 2.f, commentFade_ = 0.5f;
    int subframeDecimals_ = 3;
    bool showHud_ = true, showWatermark_ = false, showComments_ = true;
    bool revealBands_ = false;
    std::string watermarkText_ = "Frame Window Counter";
    int watermarkSize_ = 10, watermarkOpacity_ = 30;
    cocos2d::CCFontAtlas* font_ = nullptr;
};

} // namespace fwc
