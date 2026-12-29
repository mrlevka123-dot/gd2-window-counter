#include "overlay.hpp"
#include "bridge.hpp"
#include <Geode/loader/Mod.hpp>
#include <Geode/utils/cocos.hpp>
#include <fmt/format.h>

using namespace geode::prelude;
using namespace fwc;

Overlay* Overlay::create() {
    auto* ret = new Overlay();
    if (ret && ret->init()) ret->autorelease(); else CC_SAFE_DELETE(ret);
    return ret;
}

bool Overlay::init() {
    if (!CCNode::init()) return false;
    auto m = Mod::get();
    cfg_ = Bridge::get().engine.config();
    bands_ = Bridge::get().bands;
    showHud_ = m->getSettingValue<bool>("showHud");
    showWatermark_ = m->getSettingValue<bool>("showWatermark");
    watermarkText_ = m->getSettingValue<std::string>("watermarkText");
    watermarkSize_ = m->getSettingValue<int>("watermarkSize");
    watermarkOpacity_ = m->getSettingValue<int>("watermarkOpacity");
    showComments_ = m->getSettingValue<bool>("showComments");
    commentHold_ = m->getSettingValue<float>("commentHold");
    commentFade_ = m->getSettingValue<float>("commentFade");
    subframeDecimals_ = m->getSettingValue<int>("subframeDecimals");
    revealBands_ = m->getSettingValue<bool>("revealBands");
    font_ = cocos2d::CCFontAtlasCache::sharedFontAtlas()->findFont(
        m->getSettingValue<std::string>("hudFont").empty() ? "bigFont.fnt"
            : m->getSettingValue<std::string>("hudFont").c_str());
    return true;
}

void Overlay::setResult(const CountResult& r) { result_ = r; }
void Overlay::setBands(const BandSet& bs) { bands_ = bs; }
void Overlay::setConfig(const Engine::Config& c) { cfg_ = c; }

void Overlay::update(float dt) {
    CCNode::update(dt);
    // Pull latest result each frame so live counting shows as it goes.
    auto& b = Bridge::get();
    if (b.counting && !b.lastResult.marks.empty()) result_ = b.lastResult;
    setDirty(); // force redraw via draw()
}

void Overlay::drawWorld(cocos2d::CCDrawNode* dn) {
    auto gjb = GJBaseGameLayer::get();
    if (!gjb) return;
    float camX = gjb->m_objectLayer ? gjb->m_objectLayer->getPositionX() : 0.f;
    float camY = gjb->m_objectLayer ? gjb->m_objectLayer->getPositionY() : 0.f;

    // Reveal bands: a band is hidden until the player passes its first input.
    bandCounts_.clear();
    if (revealBands_) {
        // Determine revealed set from marks' percent ordering — simplified:
        // reveal band once any mark in it has percent <= player progress.
        float prog = gjb->m_gameState.m_levelTime; // proxy
        for (auto& m : result_.marks) {
            int bandId = -1;
            if (cfg_.cbfMode) {
                if (auto* b = bands_.cbfBandFor(m.subframe)) bandId = b->id;
            } else {
                if (auto* b = bands_.bandFor(m.window)) bandId = b->id;
            }
            if (bandId >= 0) {
                bandCounts_[bandId]++;
                if (!bandRevealed_.count(bandId)) bandRevealed_[bandId] = (m.percent <= prog * 100.f);
            }
        }
    }

    for (auto& m : result_.marks) {
        const Band* band = nullptr;
        if (cfg_.cbfMode) band = bands_.cbfBandFor(m.subframe);
        else band = bands_.bandFor(m.window);
        if (!band) continue;
        if (revealBands_ && bandRevealed_.count(band->id) && !bandRevealed_[band->id]) continue;

        float wx = m.x - camX;
        float wy = m.y - camY;
        auto& col = band->markerColor;
        ccColor4F c{col[0], col[1], col[2], col[3]};

        if (Mod::get()->getSettingValue<bool>("showMarkers")) {
            // Marker shape: circle / square / diamond.
            int shape = Mod::get()->getSettingValue<int>("markerShape");
            float r = 6.f * Mod::get()->getSettingValue<float>("markerScale");
            if (shape == 1) {
                dn->drawSolidRect({wx-r, wy-r, wx+r, wy+r}, c);
            } else if (shape == 2) {
                dn->drawSolidPoly(std::vector<ccVertex>{{wx,wy+r},{wx+r,wy},{wx,wy-r},{wx-r,wy}},
                                  std::vector<GLubyte>{0,1,2,3}, 4, c);
            } else {
                dn->drawSolidCircle({wx, wy}, r, 0, 12, c);
            }
        }

        if (Mod::get()->getSettingValue<bool>("showBands")) {
            // Draw a horizontal band segment across the window range.
            float half = static_cast<float>(m.window) * 0.5f;
            dn->drawSegment({wx - half * 10.f, wy}, {wx + half * 10.f, wy}, 2.f, c);
        }

        // Label.
        if (Mod::get()->getSettingValue<bool>("labelWindow") > 0) {
            std::string txt = cfg_.cbfMode
                ? fmt::format("{:.{}f}", m.subframe, subframeDecimals_)
                : fmt::format("{}f", m.window);
            if (m.uncertain) txt += "?";
            if (m.sawtooth) txt += "~";
            auto label = cocos2d::CCLabelBMFont::create(txt.c_str(), "bigFont.fnt");
            label->setPosition({wx, wy + 14.f});
            label->setScale(0.4f);
            label->setColor({col[0]*255, col[1]*255, col[2]*255});
            addChild(label);
        }

        // Auto comment (sawtooth / uncertain / shared / cbf).
        if (showComments_ && !m.noteAuto.empty()) {
            auto cl = cocos2d::CCLabelBMFont::create(m.noteAuto.c_str(), "bigFont.fnt");
            cl->setPosition({wx, wy - 14.f});
            cl->setScale(0.3f);
            cl->setOpacity(180);
            addChild(cl);
        }
    }
}

void Overlay::drawHud(cocos2d::CCDrawNode* dn, const cocos2d::CCRect& screen) {
    if (!showHud_) return;
    // Count per band for HUD readout.
    std::map<int,int> counts;
    std::map<int,int> cbfCounts;
    for (auto& m : result_.marks) {
        if (cfg_.cbfMode) {
            if (auto* b = bands_.cbfBandFor(m.subframe)) cbfCounts[b->id]++;
        } else {
            if (auto* b = bands_.bandFor(m.window)) counts[b->id]++;
        }
    }
    float y = screen.origin.y + screen.size.height - 20.f;
    float x = screen.origin.x + 10.f;
    if (!cfg_.cbfMode) {
        for (auto& b : bands_.bands) {
            if (!b.showInHud) continue;
            if (revealBands_ && !bandRevealed_[b.id]) continue;
            std::string line = b.hudName.empty()
                ? fmt::format("{}-{}f: {}", b.minWindow, b.maxWindow, counts[b.id])
                : fmt::format("{}: {}", b.hudName, counts[b.id]);
            auto l = cocos2d::CCLabelBMFont::create(line.c_str(), "bigFont.fnt");
            l->setPosition({x, y}); l->setScale(0.35f);
            l->setColor({b.color[0]*255,b.color[1]*255,b.color[2]*255});
            addChild(l);
            y -= 14.f;
        }
    } else {
        for (auto& b : bands_.cbfBands) {
            if (!b.showInHud) continue;
            std::string line = fmt::format("{}: {}", b.hudName, cbfCounts[b.id]);
            auto l = cocos2d::CCLabelBMFont::create(line.c_str(), "bigFont.fnt");
            l->setPosition({x, y}); l->setScale(0.35f);
            l->setColor({b.color[0]*255,b.color[1]*255,b.color[2]*255});
            addChild(l);
            y -= 14.f;
        }
    }

    // Precision readout.
    if (Mod::get()->getSettingValue<bool>("showPrecisionReadout")) {
        float prec = Bridge::get().engine.precision(result_.marks, result_.marks.size(), cfg_.widePrecision);
        auto l = cocos2d::CCLabelBMFont::create(
            fmt::format("Precision: {:.1f}%", prec).c_str(), "bigFont.fnt");
        l->setPosition({x, y}); l->setScale(0.4f);
        addChild(l);
    }

    // Hz readout when CBF cut windows exist.
    if (Mod::get()->getSettingValue<bool>("showHzReadout") && cfg_.cbfMode) {
        auto l = cocos2d::CCLabelBMFont::create(
            fmt::format("CBF Input: {} Hz", cfg_.cbfInputHz).c_str(), "bigFont.fnt");
        l->setPosition({x, y - 14.f}); l->setScale(0.35f);
        addChild(l);
    }

    // Watermark.
    if (showWatermark_) {
        auto l = cocos2d::CCLabelBMFont::create(watermarkText_.c_str(), "bigFont.fnt");
        l->setPosition({screen.getMidX(), screen.origin.y + 12.f});
        l->setScale(watermarkSize_ / 10.f);
        l->setOpacity(watermarkOpacity_ * 2.55f);
        addChild(l);
    }
}

void Overlay::draw(cocos2d::CCRenderer* renderer, cocos2d::CZMTransformFlags flags) {
    // Remove old dynamic children before redraw — labels accumulate otherwise.
    // Keep it simple: this overlay is recreated each level.
    auto dn = cocos2d::CCDrawNode::create();
    auto size = cocos2d::CCDirector::sharedDirector()->getWinSize();
    drawHud(dn, {0,0,size.width,size.height});
    drawWorld(dn);
    dn->visit(renderer, flags, transform());
    CCNode::draw(renderer, flags);
}
