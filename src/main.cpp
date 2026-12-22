#include <Geode/Geode.hpp>
#include <Geode/modify/PlayLayer.hpp>
#include <Geode/modify/GJBaseGameLayer.hpp>
#include <Geode/modify/PauseLayer.hpp>
#include <matjson.hpp>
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

    std::filesystem::path getMacroPath(int levelId) {
        return Mod::get()->getSaveDir() / ("macro_" + std::to_string(levelId) + ".json");
    }

    void saveMacro(int levelId) {
        if (levelId <= 0 || steps.empty()) return;
        matjson::Value arr = matjson::Value::array();
        for (const auto& s : steps) {
            matjson::Value obj;
            obj["f"] = s.frame;
            obj["d"] = s.down;
            obj["b"] = s.button;
            obj["p1"] = s.isPlayer1;
            obj["x"] = static_cast<double>(s.x);
            obj["y"] = static_cast<double>(s.y);
            obj["yv"] = s.yVel;
            arr.push(obj);
        }
        (void)utils::file::writeString(getMacroPath(levelId), arr.dump());
    }

    void loadMacro(int levelId) {
        steps.clear();
        loadedLevelId = levelId;
        playIndex = 0;
        if (levelId <= 0) return;

        auto path = getMacroPath(levelId);
        if (!std::filesystem::exists(path)) return;

        auto res = utils::file::readString(path);
        if (!res) return;

        auto parsed = matjson::parse(res.unwrap());
        if (!parsed) return;

        auto arr = parsed.unwrap();
        if (!arr.isArray()) return;

        for (const auto& item : arr) {
            MacroStep s;
            s.frame = item["f"].asInt().unwrapOr(0);
            s.down = item["d"].asBool().unwrapOr(false);
            s.button = item["b"].asInt().unwrapOr(1);
            s.isPlayer1 = item["p1"].asBool().unwrapOr(true);
            s.x = static_cast<float>(item["x"].asDouble().unwrapOr(0.0));
            s.y = static_cast<float>(item["y"].asDouble().unwrapOr(0.0));
            s.yVel = item["yv"].asDouble().unwrapOr(0.0);
            steps.push_back(s);
        }
    }

    void rollbackToFrame(int frame) {
        while (!steps.empty() && steps.back().frame >= frame) {
            steps.pop_back();
        }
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
    struct Fields {
        std::vector<int> checkpointFrames;
    };

    bool init(GJGameLevel* level, bool useReplay, bool dontCreateObjects) {
        if (!PlayLayer::init(level, useReplay, dontCreateObjects)) return false;

        auto& eng = SilicateEngine::get();
        int id = level ? level->m_levelID.value() : -1;
        if (eng.loadedLevelId != id) {
            eng.loadMacro(id);
        }
        eng.currentFrame = 0;
        eng.playIndex = 0;
        return true;
    }

    void storeCheckpoint(CheckpointObject* cp) {
        PlayLayer::storeCheckpoint(cp);
        m_fields->checkpointFrames.push_back(SilicateEngine::get().currentFrame);
    }

    void removeLastCheckpoint() {
        PlayLayer::removeLastCheckpoint();
        if (!m_fields->checkpointFrames.empty()) {
            m_fields->checkpointFrames.pop_back();
        }
    }

    void resetLevel() {
        PlayLayer::resetLevel();
        auto& eng = SilicateEngine::get();

        int restoreFrame = 0;
        if (m_isPracticeMode && !m_fields->checkpointFrames.empty()) {
            restoreFrame = m_fields->checkpointFrames.back();
        } else {
            m_fields->checkpointFrames.clear();
        }

        eng.currentFrame = restoreFrame;

        if (eng.getMode() == "Record") {
            eng.rollbackToFrame(restoreFrame);
        } else if (eng.getMode() == "Playback") {
            eng.playIndex = 0;
            while (eng.playIndex < eng.steps.size() && eng.steps[eng.playIndex].frame < restoreFrame) {
                eng.playIndex++;
            }
        }
    }

    void levelComplete() {
        auto& eng = SilicateEngine::get();
        if (eng.getMode() == "Record" && m_level) {
            eng.saveMacro(m_level->m_levelID.value());
        }
        PlayLayer::levelComplete();
    }

    void onQuit() {
        auto& eng = SilicateEngine::get();
        if (eng.getMode() == "Record" && m_level) {
            eng.saveMacro(m_level->m_levelID.value());
        }
        PlayLayer::onQuit();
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

class $modify(SilicatePauseLayer, PauseLayer) {
    void customSetup() {
        PauseLayer::customSetup();

        auto winSize = CCDirector::sharedDirector()->getWinSize();
        auto menu = CCMenu::create();
        menu->setPosition({0.f, 0.f});
        this->addChild(menu, 100);

        std::string mode = SilicateEngine::get().getMode();
        std::string label = "Bot: " + mode;

        auto spr = ButtonSprite::create(label.c_str(), 70, true, "bigFont.fnt", "GJ_button_01.png", 25.f, 0.45f);
        auto btn = CCMenuItemSpriteExtra::create(spr, this, menu_selector(SilicatePauseLayer::onCycleMode));
        btn->setPosition({winSize.width - 55.f, 25.f});
        menu->addChild(btn);
    }

    void onCycleMode(CCObject* sender) {
        std::string current = SilicateEngine::get().getMode();
        std::string next = "Record";
        if (current == "Record") next = "Playback";
        else if (current == "Playback") next = "Off";

        Mod::get()->setSettingValue<std::string>("mode", next);

        auto btn = static_cast<CCMenuItemSpriteExtra*>(sender);
        std::string label = "Bot: " + next;
        auto newSpr = ButtonSprite::create(label.c_str(), 70, true, "bigFont.fnt", "GJ_button_01.png", 25.f, 0.45f);
        btn->setNormalImage(newSpr);
    }
};
