#include <Geode/Geode.hpp>
#include "bridge.hpp"
#include "overlay.hpp"
#include "gui.hpp"
#include <Geode/modify/MenuLayer.hpp>
#include <Geode/binding/ButtonSprite.hpp>
#include <Geode/utils/cocos.hpp>

using namespace geode::prelude;
using namespace fwc;

$on_mod(Loaded) {
    // Register settings listener to rebuild engine on changes.
    listenForSettingChanges<bool>("cbfMode", [](auto, auto, auto) {
        Bridge::get().rebuildEnginePublic();
    });
    listenForSettingChanges<int>("accuracyPreset", [](auto, auto, auto) {
        Bridge::get().rebuildEnginePublic();
    });

    // Add overlay + menu button once the running scene exists.
    queueInMainThread([] {
        auto scene = cocos2d::CCDirector::sharedDirector()->getRunningScene();
        if (!scene) return;
        auto overlay = Overlay::create();
        overlay->setResult(Bridge::get().lastResult);
        overlay->setBands(Bridge::get().bands);
        overlay->setConfig(Bridge::get().engine.config());
        scene->addChild(overlay, 999);
    });
}

// Menu button to open the counter menu.
class $modify(FWCMenuLayer2, MenuLayer) {
    void onMoreGames(cocos2d::CCObject*) {
        MenuLayer::onMoreGames(arg0);
        // Add a custom button next to the existing ones.
        auto btn = gd::CCMenuItemSpriteExtra::create(
            "FrameWindows", this, menu_selector(FWCMenuLayer2::onFrameWindows));
        btn->setPosition({-200.f, -100.f});
        m_buttonMenu->addChild(btn);
    }

    void onFrameWindows(cocos2d::CCObject*) {
        CounterMenu::create()->show();
    }
};
