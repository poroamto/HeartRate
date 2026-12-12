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
    constexpr float kPanelWidth = 286.f;
    constexpr float kPanelHeight = 76.f;

    // Baseline curve: 0%, 20%, 40%, 60%, 80%, 100%.
    constexpr std::array<float, 6> kBase = {
        105.f, 110.f, 130.f, 145.f, 165.f, 172.f
    };

    float clampPercent(float p) {
        return std::clamp(p, 0.f, 100.f);
    }

    float baseAt(float percent) {
        const float scaled = clampPercent(percent) / 20.f;
        const int index = std::min(static_cast<int>(scaled), 4);
        const float t = scaled - static_cast<float>(index);
        return kBase[index] + (kBase[index + 1] - kBase[index]) * t;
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

        // A separate randomized curve is generated for every attempt.
        // Small random offsets are interpolated between points to keep motion smooth.
        for (size_t i = 0; i < f->knots.size(); ++i) {
            const float p = static_cast<float>(i) * 10.f;
            f->knots[i] = baseAt(p) + jitter(rng);
        }

        // Keep the beginning/end in the requested visual ranges.
        f->knots[0] = std::clamp(f->knots[0], 100.f, 110.f);
        f->knots[1] = std::clamp(f->knots[1], 100.f, 115.f);
        f->knots[9] = std::clamp(f->knots[9], 158.f, 178.f);
        f->knots[10] = std::clamp(f->knots[10], 160.f, 180.f);

        f->curveReady = true;
        f->displayedValue = -1;
    }

    float valueAt(float percent) {
        auto* f = m_fields.self();
        if (!f->curveReady) {
            makeNewAttemptCurve();
        }

        const float scaled = clampPercent(percent) / 10.f;
        const int index = std::min(static_cast<int>(scaled), 9);
        const float t = scaled - static_cast<float>(index);

        // Smoothstep interpolation avoids abrupt jumps at the control points.
        const float smooth = t * t * (3.f - 2.f * t);
        return f->knots[index] + (f->knots[index + 1] - f->knots[index]) * smooth;
    }

    void createHud() {
        auto* f = m_fields.self();
        if (f->outer) return;

        auto win = CCDirector::get()->getWinSize();

        // Two nine-slice panels create a thin white outline around a black pill.
        f->outer = CCScale9Sprite::create("square02_001.png");
        f->inner = CCScale9Sprite::create("square02_001.png");

        if (f->outer && f->inner) {
            f->outer->setContentSize({kPanelWidth, kPanelHeight});
            f->outer->setColor({255, 255, 255});
            f->outer->setOpacity(255);
            f->outer->setAnchorPoint({1.f, 0.5f});
            f->outer->setPosition({win.width + 34.f, win.height - 66.f});
            f->outer->setZOrder(9999);

            f->inner->setContentSize({kPanelWidth - 5.f, kPanelHeight - 5.f});
            f->inner->setColor({0, 0, 0});
            f->inner->setOpacity(245);
            f->inner->setAnchorPoint({1.f, 0.5f});
            f->inner->setPosition({win.width + 31.5f, win.height - 66.f});
            f->inner->setZOrder(10000);

            auto* parent = m_uiLayer ? static_cast<CCNode*>(m_uiLayer)
                                     : static_cast<CCNode*>(this);
            parent->addChild(f->outer);
            parent->addChild(f->inner);
        }

        auto* parent = m_uiLayer ? static_cast<CCNode*>(m_uiLayer)
                                 : static_cast<CCNode*>(this);

        f->heart = CCLabelTTF::create("♥", "Arial", 48.f);
        if (f->heart) {
            f->heart->setColor({255, 20, 35});
            f->heart->setAnchorPoint({0.5f, 0.5f});
            f->heart->setPosition({win.width - 210.f, win.height - 66.f});
            f->heart->setZOrder(10001);
            parent->addChild(f->heart);
        }

        f->value = CCLabelBMFont::create("105", "bigFont.fnt");
        if (f->value) {
            f->value->setColor({35, 245, 65});
            f->value->setScale(0.82f);
            f->value->setAnchorPoint({0.f, 0.5f});
            f->value->setPosition({win.width - 158.f, win.height - 66.f});
            f->value->setZOrder(10001);
            parent->addChild(f->value);
        }
    }

    bool init(GJGameLevel* level, bool useReplay, bool dontCreateObjects) {
        if (!PlayLayer::init(level, useReplay, dontCreateObjects)) {
            return false;
        }

        createHud();
        makeNewAttemptCurve();
        return true;
    }

    void resetLevel() {
        PlayLayer::resetLevel();
        makeNewAttemptCurve();
    }

    void update(float dt) {
        PlayLayer::update(dt);

        auto* f = m_fields.self();
        if (!f->value) return;

        const int next = static_cast<int>(std::lround(valueAt(getCurrentPercent())));
        if (next != f->displayedValue) {
            f->displayedValue = next;
            f->value->setString(std::to_string(next).c_str());
        }
    }
};
