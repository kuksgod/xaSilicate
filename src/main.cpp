#include <Geode/Geode.hpp>
#include <Geode/modify/PlayLayer.hpp>
#include <Geode/modify/GJBaseGameLayer.hpp>
#include <vector>
#include <string>

using namespace geode::prelude;

struct MacroStep {
    int frame;
    bool down;
    int button;
    bool isPlayer1;
    float x;
    float y;
    double yVel;
};

class SilicateEngine {
public:
    std::vector<MacroStep> steps;
    int currentFrame = 0;
    size_t playIndex = 0;
    int loadedLevelId = -1;

    static SilicateEngine& get() {
        static SilicateEngine instance;
        return instance;
    }

    std::string getMode() {
        return Mod::get()->getSettingValue<std::string>("mode");
    }
};

class $modify(SilicateBaseLayer, GJBaseGameLayer) {
    void handleButton(bool down, int button, bool isPlayer1) {
        GJBaseGameLayer::handleButton(down, button, isPlayer1);

        auto& eng = SilicateEngine::get();
        if (eng.getMode() == "Record") {
            PlayerObject* target = isPlayer1 ? m_player1 : m_player2;
            if (!target && m_player1) target = m_player1;
            if (target) {
                eng.steps.push_back({
                    eng.currentFrame,
                    down,
                    button,
                    isPlayer1,
                    target->getPositionX(),
                    target->getPositionY(),
                    target->m_yVelocity
                });
            }
        }
    }
};

class $modify(SilicatePlayLayer, PlayLayer) {
    void setupHasCompleted() {
        PlayLayer::setupHasCompleted();

        auto& eng = SilicateEngine::get();
        int id = m_level ? m_level->m_levelID.value() : -1;
        if (eng.loadedLevelId != id) {
            eng.steps.clear();
            eng.loadedLevelId = id;
        }
        eng.currentFrame = 0;
        eng.playIndex = 0;

        auto winSize = CCDirector::sharedDirector()->getWinSize();
        auto menu = CCMenu::create();
        menu->setPosition({0.f, 0.f});
        this->addChild(menu, 100);

        std::string label = "Bot: " + eng.getMode();
        auto spr = ButtonSprite::create(label.c_str(), 65, true, "bigFont.fnt", "GJ_button_01.png", 22.f, 0.4f);
        auto btn = CCMenuItemSpriteExtra::create(spr, this, menu_selector(SilicatePlayLayer::onToggleBotMode));
        btn->setPosition({48.f, winSize.height - 20.f});
        menu->addChild(btn);
    }

    void onToggleBotMode(CCObject* sender) {
        std::string current = SilicateEngine::get().getMode();
        std::string next = "Record";
        if (current == "Record") next = "Playback";
        else if (current == "Playback") next = "Off";

        Mod::get()->setSettingValue<std::string>("mode", next);

        auto btn = static_cast<CCMenuItemSpriteExtra*>(sender);
        std::string label = "Bot: " + next;
        auto newSpr = ButtonSprite::create(label.c_str(), 65, true, "bigFont.fnt", "GJ_button_01.png", 22.f, 0.4f);
        btn->setNormalImage(newSpr);
    }

    void resetLevel() {
        PlayLayer::resetLevel();
        auto& eng = SilicateEngine::get();

        eng.currentFrame = 0;
        eng.playIndex = 0;
        if (eng.getMode() == "Record") {
            eng.steps.clear();
        }
    }

    void postUpdate(float dt) {
        auto& eng = SilicateEngine::get();
        std::string mode = eng.getMode();

        if (mode != "Off" && Mod::get()->getSettingValue<bool>("safe-mode")) {
            m_isTestMode = true;
        }

        if (mode == "Playback") {
            bool useFix = Mod::get()->getSettingValue<bool>("frame-fix");
            while (eng.playIndex < eng.steps.size() && eng.steps[eng.playIndex].frame <= eng.currentFrame) {
                const auto& step = eng.steps[eng.playIndex];
                if (useFix) {
                    PlayerObject* target = step.isPlayer1 ? m_player1 : m_player2;
                    if (target) {
                        target->setPosition({step.x, step.y});
                        target->m_yVelocity = step.yVel;
                    }
                }
                this->handleButton(step.down, step.button, step.isPlayer1);
                eng.playIndex++;
            }
        }

        PlayLayer::postUpdate(dt);

        if (!m_player1 || !m_player1->m_isDead) {
            eng.currentFrame++;
        }
    }
};
