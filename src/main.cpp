
#include <Geode/Geode.hpp>
#include <Geode/modify/PlayLayer.hpp>

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <random>
#include <string>

using namespace geode::prelude;

namespace {
    constexpr float kPanelWidth = 118.f;
    constexpr float kPanelHeight = 32.f;

    constexpr std::array<float, 11> kBase = {
        100.f, 106.f, 112.f, 122.f, 132.f,
        140.f, 148.f, 156.f, 164.f, 170.f, 174.f
    };

    float clampPercent(float p) {
        return std::clamp(p, 0.f, 100.f);
    }

    std::uint32_t makeSeed() {
        static std::uint32_t attemptCounter = 0;
        ++attemptCounter;

        std::random_device rd;
        const auto now = static_cast<std::uint64_t>(
            std::chrono::steady_clock::now().time_since_epoch().count()
        );

        return static_cast<std::uint32_t>(rd())
            ^ static_cast<std::uint32_t>(rd() << 1)
            ^ static_cast<std::uint32_t>(now)
            ^ (attemptCounter * 0x9E3779B9u);
    }
}

class $modify(HeartRatePlayLayer, PlayLayer) {
    struct Fields {
        CCScale9Sprite* outer = nullptr;
        CCScale9Sprite* inner = nullptr;
        CCLabelTTF* heart = nullptr;
        CCLabelBMFont* value = nullptr;

        std::array<float, 11> knots{};
        int displayedValue = -1;
        bool curveReady = false;
    };

    void makeNewAttemptCurve() {
        auto* f = m_fields.self();

        std::mt19937 rng(makeSeed());
        std::uniform_real_distribution<float> jitter(-4.5f, 4.5f);

        for (size_t i = 0; i < f->knots.size(); ++i) {
            f->knots[i] = kBase[i] + jitter(rng);
        }

        f->knots[0] = std::clamp(f->knots[0], 90.f, 110.f);

        f->knots[4] = std::clamp(f->knots[4], 130.f, 145.f);
        f->knots[5] = std::clamp(f->knots[5], 135.f, 150.f);
        f->knots[6] = std::clamp(f->knots[6], 140.f, 155.f);

        f->knots[9] = std::clamp(f->knots[9], 160.f, 178.f);
        f->knots[10] = std::clamp(f->knots[10], 160.f, 180.f);

        for (size_t i = 1; i < f->knots.size(); ++i) {
            f->knots[i] = std::max(
                f->knots[i],
                f->knots[i - 1] + 0.5f
            );
        }

        f->curveReady = true;
        f->displayedValue = -1;
    }

    float valueAt(float percent) {
        auto* f = m_fields.self();

        if (!f->curveReady) {
            makeNewAttemptCurve();
        }

        const float scaled = clampPercent(percent) / 10.f;
        const int index = std::min(
            static_cast<int>(scaled), 9
        );

        const float t = scaled - static_cast<float>(index);
        const float smooth = t * t * (3.f - 2.f * t);

        return f->knots[index]
            + (f->knots[index + 1] - f->knots[index]) * smooth;
    }

    void updateValueColor(int bpm) {
        auto* f = m_fields.self();
        if (!f->value) return;

        if (bpm < 120) {
            f->value->setColor({35, 245, 65});
        }
        else if (bpm < 130) {
            f->value->setColor({255, 90, 35});
        }
        else {
            f->value->setColor({255, 35, 35});
        }
    }

    void createHud() {
        auto* f = m_fields.self();
        if (f->outer) return;

        auto win = CCDirector::get()->getWinSize();

        auto* parent = m_uiLayer
            ? static_cast<CCNode*>(m_uiLayer)
            : static_cast<CCNode*>(this);

        const float panelX = win.width + 24.f;
        const float panelY = win.height - 20.f;

        // Rounded white outline.
        f->outer = CCScale9Sprite::create("GJ_button_01.png");
        f->inner = CCScale9Sprite::create("GJ_button_01.png");

        if (f->outer && f->inner) {
            f->outer->setContentSize({
                kPanelWidth, kPanelHeight
            });
            f->outer->setColor({255, 255, 255});
            f->outer->setOpacity(255);
            f->outer->setAnchorPoint({1.f, 0.5f});
            f->outer->setPosition({panelX, panelY});
            f->outer->setZOrder(9999);

            f->inner->setContentSize({
                kPanelWidth - 3.f,
                kPanelHeight - 3.f
            });
            f->inner->setColor({0, 0, 0});
            f->inner->setOpacity(255);
            f->inner->setAnchorPoint({1.f, 0.5f});
            f->inner->setPosition({
                panelX - 1.5f, panelY
            });
            f->inner->setZOrder(10000);

            parent->addChild(f->outer);
            parent->addChild(f->inner);
        }

        f->heart = CCLabelTTF::create("♥", "Arial", 23.f);

        if (f->heart) {
            f->heart->setColor({255, 20, 35});
            f->heart->setAnchorPoint({0.5f, 0.5f});
            f->heart->setPosition({
                win.width - 68.f, panelY
            });
            f->heart->setZOrder(10001);
            parent->addChild(f->heart);
        }

        f->value = CCLabelBMFont::create("100", "bigFont.fnt");

        if (f->value) {
            f->value->setScale(0.43f);
            f->value->setAnchorPoint({0.f, 0.5f});
            f->value->setPosition({
                win.width - 48.f, panelY
            });
            f->value->setZOrder(10001);
            parent->addChild(f->value);
            updateValueColor(100);
        }
    }

    bool init(
        GJGameLevel* level,
        bool useReplay,
        bool dontCreateObjects
    ) {
        if (!PlayLayer::init(
            level, useReplay, dontCreateObjects
        )) {
            return false;
        }

        makeNewAttemptCurve();
        createHud();

        return true;
    }

    void resetLevel() {
        PlayLayer::resetLevel();
        makeNewAttemptCurve();
    }

    // IMPORTANT: PlayLayer uses postUpdate in GD 2.2081.
    void postUpdate(float dt) {
        PlayLayer::postUpdate(dt);

        auto* f = m_fields.self();
        if (!f->value) return;

        const float percent = getCurrentPercent();

        const int next = static_cast<int>(
            std::lround(valueAt(percent))
        );

        if (next != f->displayedValue) {
            f->displayedValue = next;

            f->value->setString(
                std::to_string(next).c_str()
            );

            updateValueColor(next);
        }
    }
};
