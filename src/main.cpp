#include <Geode/Geode.hpp>
#include <Geode/modify/MenuLayer.hpp>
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

class XaBotMenuPopup : public FLAlertLayer {
protected:
    bool init() {
        if (!FLAlertLayer::init(150)) return false;

        auto winSize = CCDirector::sharedDirector()->getWinSize();

        auto bg = CCScale9Sprite::create("GJ_square01.png");
        bg->setContentSize({250.f, 215.f});
        bg->setPosition({winSize.width / 2.f, winSize.height / 2.f});
        m_mainLayer->addChild(bg);

        auto title = CCLabelBMFont::create("xaSilicate Menu", "goldFont.fnt");
        title->setScale(0.7f);
        title->setPosition({winSize.width / 2.f, winSize.height / 2.f + 85.f});
        m_mainLayer->addChild(title);

        m_buttonMenu = CCMenu::create();
        m_buttonMenu->setPosition({winSize.width / 2.f, winSize.height / 2.f});
        m_mainLayer->addChild(m_buttonMenu);

        auto closeSpr = CCSprite::createWithSpriteFrameName("GJ_closeBtn_001.png");
        closeSpr->setScale(0.75f);
        auto closeBtn = CCMenuItemSpriteExtra::create(closeSpr, this, menu_selector(XaBotMenuPopup::onClose));
        closeBtn->setPosition({-115.f, 95.f});
        m_buttonMenu->addChild(closeBtn);

        std::string modeLabel = "Modo: " + SilicateEngine::get().getMode();
        auto modeSpr = ButtonSprite::create(modeLabel.c_str(), 140, true, "bigFont.fnt", "GJ_button_01.png", 30.f, 0.5f);
        auto modeBtn = CCMenuItemSpriteExtra::create(modeSpr, this, menu_selector(XaBotMenuPopup::onCycleMode));
        modeBtn->setPosition({0.f, 40.f});
        m_buttonMenu->addChild(modeBtn);

        addToggle("Anti-Desync", "frame-fix", -5.f);
        addToggle("Safe Mode", "safe-mode", -40.f);

        auto clearSpr = ButtonSprite::create("Limpar Macro", 130, true, "bigFont.fnt", "GJ_button_06.png", 26.f, 0.45f);
        auto clearBtn = CCMenuItemSpriteExtra::create(clearSpr, this, menu_selector(XaBotMenuPopup::onClearMacro));
        clearBtn->setPosition({0.f, -78.f});
        m_buttonMenu->addChild(clearBtn);

        return true;
    }

    void addToggle(const char* text, const char* key, float yPos) {
        bool val = Mod::get()->getSettingValue<bool>(key);
        auto toggler = CCMenuItemToggler::createWithStandardSprites(
            this,
            menu_selector(XaBotMenuPopup::onToggleSetting),
            0.7f
        );
        toggler->toggle(val);
        toggler->setPosition({-65.f, yPos});
        toggler->setID(key);
        m_buttonMenu->addChild(toggler);

        auto label = CCLabelBMFont::create(text, "bigFont.fnt");
        label->setScale(0.45f);
        label->setAnchorPoint({0.f, 0.5f});
        label->setPosition({-42.f, yPos});
        m_buttonMenu->addChild(label);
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

    void onClose(CCObject*) {
        this->keyBackClicked();
    }

public:
    static XaBotMenuPopup* create() {
        auto ret = new XaBotMenuPopup();
        if (ret && ret->init()) {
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
        if (auto p = XaBotMenuPopup::create()) p->show();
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
        if (auto p = XaBotMenuPopup::create()) p->show();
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
