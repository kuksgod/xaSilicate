#include <Geode/Geode.hpp>
#include <Geode/modify/MenuLayer.hpp>
#include <Geode/modify/PlayLayer.hpp>
#include <Geode/modify/GJBaseGameLayer.hpp>
#include <Geode/ui/Popup.hpp>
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

class XaBotMenuPopup : public geode::Popup<> {
protected:
    ButtonSprite* m_modeSpr = nullptr;

    bool setup() override {
        this->setTitle("xaSilicate Menu");

        auto winSize = m_mainLayer->getContentSize();
        auto menu = CCMenu::create();
        menu->setPosition({winSize.width / 2.f, winSize.height / 2.f});
        m_mainLayer->addChild(menu);

        std::string modeLabel = "Modo: " + SilicateEngine::get().getMode();
        m_modeSpr = ButtonSprite::create(modeLabel.c_str(), 140, true, "bigFont.fnt", "GJ_button_01.png", 30.f, 0.5f);
        auto modeBtn = CCMenuItemSpriteExtra::create(m_modeSpr, this, menu_selector(XaBotMenuPopup::onCycleMode));
        modeBtn->setPosition({0.f, 45.f});
        menu->addChild(modeBtn);

        addToggle(menu, "Anti-Desync", "frame-fix", 0.f);
        addToggle(menu, "Safe Mode", "safe-mode", -35.f);

        auto clearSpr = ButtonSprite::create("Limpar Macro", 130, true, "bigFont.fnt", "GJ_button_06.png", 26.f, 0.45f);
        auto clearBtn = CCMenuItemSpriteExtra::create(clearSpr, this, menu_selector(XaBotMenuPopup::onClearMacro));
        clearBtn->setPosition({0.f, -72.f});
        menu->addChild(clearBtn);

        return true;
    }

    void addToggle(CCMenu* menu, const char* text, const char* key, float yPos) {
        bool val = Mod::get()->getSettingValue<bool>(key);
        auto toggler = CCMenuItemToggler::createWithStandardSprites(
            this,
            menu_selector(XaBotMenuPopup::onToggleSetting),
            0.7f
        );
        toggler->toggle(val);
        toggler->setPosition({-65.f, yPos});
        toggler->setID(key);
        menu->addChild(toggler);

        auto label = CCLabelBMFont::create(text, "bigFont.fnt");
        label->setScale(0.45f);
        label->setAnchorPoint({0.f, 0.5f});
        label->setPosition({-42.f, yPos});
        menu->addChild(label);
    }

    void onToggleSetting(CCObject* sender) {
        auto toggler = static_cast<CCMenuItemToggler*>(sender);
        std::string key = toggler->getID();
        Mod::get()->setSettingValue<bool>(key, !toggler->isToggled());
    }

    void onCycleMode(CCObject* sender) {
        std::string current = SilicateEngine::get().getMode();
        std::string next = "Record";
        if (current == "Record") next = "Playback";
        else if (current == "Playback") next = "Off";

        Mod::get()->setSettingValue<std::string>("mode", next);

        auto btn = static_cast<CCMenuItemSpriteExtra*>(sender);
        std::string modeLabel = "Modo: " + next;
        auto newSpr = ButtonSprite::create(modeLabel.c_str(), 140, true, "bigFont.fnt", "GJ_button_01.png", 30.f, 0.5f);
        btn->setNormalImage(newSpr);
    }

    void onClearMacro(CCObject*) {
        SilicateEngine::get().steps.clear();
        SilicateEngine::get().playIndex = 0;
        FLAlertLayer::create("xaSilicate", "Macro limpa com sucesso!", "OK")->show();
    }

public:
    static XaBotMenuPopup* create() {
        auto ret = new XaBotMenuPopup();
        if (ret && ret->initAnchored(250.f, 215.f)) {
            ret->autorelease();
            return ret;
        }
        CC_SAFE_DELETE(ret);
        return nullptr;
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

class $modify(SilicateMenuLayer, MenuLayer) {
    bool init() {
        if (!MenuLayer::init()) return false;

        auto winSize = CCDirector::sharedDirector()->getWinSize();
        auto menu = CCMenu::create();
        menu->setPosition({0.f, 0.f});
        this->addChild(menu, 100);

        auto spr = ButtonSprite::create("XA", 28, true, "bigFont.fnt", "GJ_button_01.png", 28.f, 0.55f);
        auto btn = CCMenuItemSpriteExtra::create(spr, this, menu_selector(SilicateMenuLayer::onOpenPopup));
        btn->setPosition({28.f, winSize.height / 2.f});
        menu->addChild(btn);

        return true;
    }

    void onOpenPopup(CCObject*) {
        XaBotMenuPopup::create()->show();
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

        auto spr = ButtonSprite::create("XA", 26, true, "bigFont.fnt", "GJ_button_01.png", 26.f, 0.5f);
        auto btn = CCMenuItemSpriteExtra::create(spr, this, menu_selector(SilicatePlayLayer::onOpenPopup));
        btn->setPosition({26.f, winSize.height / 2.f});
        menu->addChild(btn);
    }

    void onOpenPopup(CCObject*) {
        XaBotMenuPopup::create()->show();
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
