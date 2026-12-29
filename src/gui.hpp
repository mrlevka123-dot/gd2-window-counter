#pragma once
#include <Geode/Geode.hpp>
#include "fwc.hpp"

namespace fwc {

// Tabbed counter menu — Counting / Manual / Bands / Display / Render.
class CounterMenu : public geode::Popup {
public:
    static CounterMenu* create();
    bool setup() override;
    void onImportMacro(CCObject*);
    void onExportSession(CCObject*);
    void onStartRender(CCObject*);
    void onRunCount(CCObject*);
    void onClose(CCObject*) override;
private:
    cocos2d::CCMenu* tabMenu_ = nullptr;
    cocos2d::CCNode* content_ = nullptr;
    int currentTab_ = 0;
    void buildCountingTab();
    void buildManualTab();
    void buildBandsTab();
    void buildDisplayTab();
    void buildRenderTab();
    void switchTab(int i);
};

} // namespace fwc
