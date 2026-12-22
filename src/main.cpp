#include <Geode/Geode.hpp>
#include <Geode/modify/PlayLayer.hpp>
#include <Geode/modify/GJBaseGameLayer.hpp>
#include <Geode/modify/PauseLayer.hpp>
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

template <>
struct matjson::Serialize<MacroStep> {
    static Result<MacroStep> fromJson(matjson::Value const& val) {
        GEODE_UNWRAP_INTO(int f, val["f"].asInt());
        GEODE_UNWRAP_INTO(bool d, val["d"].asBool());
        GEODE_UNWRAP_INTO(int b, val["b"].asInt());
        GEODE_UNWRAP_INTO(bool p1, val["p1"].asBool());
        GEODE_UNWRAP_INTO(double x, val["x"].asDouble());
        GEODE_UNWRAP_INTO(double y, val["y"].asDouble());
        GEODE_UNWRAP_INTO(double yv, val["yv"].asDouble());
        return Ok(MacroStep{f, d, b, p1, static_cast<float>(x), static_cast<float>(y), yv});
    }

    static matjson::Value toJson(MacroStep const& s) {
        return matjson::makeObject({
            {"f", s.frame},
            {"d", s.down},
            {"b", s.button},
            {"p1", s.isPlayer1},
            {"x", static_cast<double>(s.x)},
            {"y", static_cast<double>(s.y)},
            {"yv", s.yVel}
        });
    }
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
        (void)utils::file::writeToJson(getMacroPath(levelId), steps);
    }

    void loadMacro(int levelId) {
        steps.clear();
        loadedLevelId = levelId;
        playIndex = 0;
        if (levelId <= 0) return;

        auto path = getMacroPath(levelId);
        if (!std::filesystem::exists(path)) return;

        auto res = utils::file::readFromJson<std::vector<MacroStep>>(path);
        if (res) {
            steps = res.unwrap();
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

    void setupHasCompleted() {
        PlayLayer::setupHasCompleted();

        auto& eng = SilicateEngine::get();
        int id = m_level ? m_level->m_levelID.value() : -1;
        if (eng.loadedLevelId != id) {
            eng.loadMacro(id);
        }
        eng.currentFrame = 0;
        eng.playIndex = 0;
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
