#pragma once
#include <Geode/Geode.hpp>
#include <random>
#include <vector>
#include <cmath>
#include <algorithm>

using namespace geode::prelude;

namespace gore {

inline float rnd(float a, float b) {
    static std::mt19937 gen{std::random_device{}()};
    return std::uniform_real_distribution<float>(a, b)(gen);
}

inline ccColor4F shade(ccColor3B c, float mul, float alpha = 1.f) {
    return { c.r / 255.f * mul, c.g / 255.f * mul, c.b / 255.f * mul, alpha };
}

inline CCDrawNode* makeCanvas() {
    auto node = CCDrawNode::create();
    node->setBlendFunc({ GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA });
    return node;
}

// Splatter that stays behind where the player died
inline void splat(CCDrawNode* canvas, CCPoint at, ccColor3B blood, float amount) {
    int count = static_cast<int>(22 * amount);
    for (int i = 0; i < count; i++) {
        float angle = rnd(0.f, 6.283f);
        float dist = rnd(0.f, 1.f);
        CCPoint pos = at + ccp(std::cos(angle), std::sin(angle)) * (dist * 34.f);
        canvas->drawDot(pos, (1.f - dist) * 5.f + 1.f, shade(blood, rnd(.55f, .9f), .8f));
    }
}

class Burst : public CCNode {
    struct Bit {
        CCPoint pos, vel;
        float radius, angle, spin, life;
        ccColor4F color;
        bool chunk;
    };

    std::vector<Bit> m_bits;
    CCDrawNode* m_canvas = nullptr;

    bool setup(CCPoint at, ccColor3B blood, ccColor3B skin, float amount, bool chunks, float gravityDir) {
        if (!CCNode::init()) return false;
        m_gravity = -620.f * gravityDir;
        m_canvas = makeCanvas();
        this->addChild(m_canvas);

        auto add = [&](float speed, float radius, ccColor4F color, bool chunk) {
            float angle = rnd(0.f, 6.283f);
            CCPoint vel = ccp(std::cos(angle), std::sin(angle)) * rnd(speed * .25f, speed);
            vel.y += 120.f * gravityDir;
            m_bits.push_back({ at, vel, radius, angle, rnd(-9.f, 9.f), rnd(.6f, 1.3f), color, chunk });
        };

        for (int i = 0; i < static_cast<int>(90 * amount); i++)
            add(340.f, rnd(1.f, 3.8f), shade(blood, rnd(.7f, 1.15f)), false);

        if (chunks) {
            for (int i = 0; i < static_cast<int>(9 * amount); i++)
                add(250.f, rnd(4.f, 8.f), shade(i % 2 ? skin : blood, i % 2 ? 1.f : .65f), true);
        }

        this->scheduleUpdate();
        return true;
    }

    float m_gravity = 0.f;

    void update(float dt) override {
        m_canvas->clear();
        bool alive = false;
        for (auto& b : m_bits) {
            if (b.life <= 0.f) continue;
            b.life -= dt;
            if (b.life <= 0.f) continue;
            alive = true;
            b.vel.y += m_gravity * dt;
            b.pos = b.pos + b.vel * dt;
            b.angle += b.spin * dt;

            auto color = b.color;
            color.a = std::min(1.f, b.life * 2.5f);

            if (b.chunk) {
                CCPoint verts[3];
                for (int i = 0; i < 3; i++) {
                    float a = b.angle + i * 2.094f;
                    verts[i] = b.pos + ccp(std::cos(a), std::sin(a)) * b.radius;
                }
                m_canvas->drawPolygon(verts, 3, color, 1.2f, { .35f, 0.f, 0.f, color.a });
                // drip trail behind each chunk
                m_canvas->drawDot(b.pos - b.vel * .025f, b.radius * .35f, { .5f, 0.f, 0.f, color.a * .7f });
            } else {
                m_canvas->drawDot(b.pos, b.radius, color);
            }
        }
        if (!alive) this->removeFromParent();
    }

public:
    static Burst* create(CCPoint at, ccColor3B blood, ccColor3B skin, float amount, bool chunks, float gravityDir) {
        auto ret = new Burst();
        if (ret->setup(at, blood, skin, amount, chunks, gravityDir)) {
            ret->autorelease();
            return ret;
        }
        delete ret;
        return nullptr;
    }
};

}
