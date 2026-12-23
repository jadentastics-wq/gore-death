#include <Geode/Geode.hpp>
#include <Geode/modify/PlayLayer.hpp>
#include <vector>
#include <cmath>
#include <cstdlib>

using namespace geode::prelude;

static float rnd(float a, float b) {
    return a + (b - a) * (std::rand() / static_cast<float>(RAND_MAX));
}

constexpr float FLOOR_Y = 90.f;
constexpr int GORE_ID = 7777;

struct Bit {
    CCPoint pos, vel;
    float size;
    ccColor4F color;
    float life;   // < 0 means it stays until respawn
    bool gravity;
};

static void playModSound(char const* file) {
    auto path = Mod::get()->getResourcesDir() / file;
    FMODAudioEngine::sharedEngine()->playEffect(geode::utils::string::pathToString(path));
}

class GoreNode : public CCNode {
    std::vector<Bit> m_bits;
    CCDrawNode* m_draw = nullptr;
    SimplePlayer* m_ship = nullptr;
    CCPoint m_shipVel, m_wound;
    float m_time = 0.f, m_drip = 0.f;
    bool m_impaled = false;

    static SimplePlayer* makeIcon(int frame, IconType type) {
        auto gm = GameManager::get();
        auto icon = SimplePlayer::create(1);
        icon->updatePlayerFrame(frame, type);
        icon->setColors(gm->colorForIdx(gm->getPlayerColor()), gm->colorForIdx(gm->getPlayerColor2()));
        if (Mod::get()->getSettingValue<bool>("glow")) {
            // your glow color if icon glow is on, otherwise your second color
            int idx = gm->getPlayerGlow() ? gm->getPlayerGlowColor() : gm->getPlayerColor2();
            icon->setGlowOutline(gm->colorForIdx(idx));
        } else {
            icon->disableGlowOutline();
        }
        return icon;
    }

    void add(Bit const& bit) {
        if (m_bits.size() < 700) m_bits.push_back(bit);
    }

    void blood(CCPoint at, int count, float power) {
        count = count * Mod::get()->getSettingValue<int64_t>("blood-amount") / 100;
        for (int i = 0; i < count; i++) {
            add({ at, { rnd(-power, power), rnd(-power * .5f, power) }, rnd(.8f, 2.8f),
                  { rnd(.45f, .75f), 0.f, 0.f, 1.f }, -1.f, true });
        }
    }

    void explode(CCPoint at) {
        float p = Mod::get()->getSettingValue<int64_t>("explosion-power") / 100.f;
        add({ at, { 0, 0 }, 38.f * p, { 1.f, .95f, .8f, .9f }, .18f, false });
        for (int i = 0; i < 45; i++) {
            add({ at, { rnd(-130, 130) * p, rnd(-30, 170) * p }, rnd(3, 9) * p,
                  { 1.f, rnd(.25f, .7f), 0.f, .85f }, rnd(.25f, .7f), false });
        }
        for (int i = 0; i < 20; i++) {
            add({ at, { rnd(-60, 60), rnd(10, 80) }, rnd(5, 12),
                  { .2f, .2f, .2f, .6f }, rnd(.6f, 1.4f), false });
        }
        for (int i = 0; i < 25; i++) { // metal scraps
            add({ at, { rnd(-220, 220) * p, rnd(60, 300) * p }, rnd(1.5f, 4),
                  { .35f, .35f, .38f, 1.f }, -1.f, true });
        }
        playModSound("metalexplode.ogg");
    }

public:
    static GoreNode* create(PlayerObject* player, GameObject* hazard) {
        auto node = new GoreNode();
        if (node->init()) {
            node->autorelease();
            node->setup(player, hazard);
            return node;
        }
        delete node;
        return nullptr;
    }

    void setup(PlayerObject* player, GameObject* hazard) {
        m_draw = CCDrawNode::create();
        m_draw->setBlendFunc({ GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA });
        this->addChild(m_draw, 2);

        auto at = player->getPosition();
        bool ship = player->m_isShip;
        bool spike = hazard && hazard->m_objectRadius <= 0.f;

        if (ship && spike && Mod::get()->getSettingValue<bool>("impale")) {
            auto rect = hazard->getObjectRect();
            bool above = at.y > rect.getMidY();
            m_wound = ccp(rect.getMidX(), above ? rect.getMaxY() - 4.f : rect.getMinY() + 4.f);
            m_impaled = true;

            auto cube = makeIcon(GameManager::get()->getPlayerFrame(), IconType::Cube);
            cube->setScale(.6f);
            cube->setPosition(m_wound);
            cube->setRotation(rnd(-35, 35));
            this->addChild(cube, 1);
            blood(m_wound, 70, 90.f);
        } else {
            blood(at, 160, 220.f);
            for (int i = 0; i < 28; i++) { // chunks
                add({ at, { rnd(-180, 180), rnd(20, 260) }, rnd(2, 4.5f),
                      { rnd(.5f, .9f), rnd(0, .15f), .05f, 1.f }, -1.f, true });
            }
        }

        if (ship) {
            playModSound("blood.ogg");
            m_ship = makeIcon(GameManager::get()->getPlayerShip(), IconType::Ship);
            m_ship->setScale(player->getScale());
            m_ship->setPosition(at);
            this->addChild(m_ship, 3);
            m_shipVel = ccp(190.f, 110.f);
        }
        this->scheduleUpdate();
    }

    void update(float dt) override {
        m_time += dt;

        if (m_ship) {
            m_shipVel.y -= 320.f * dt;
            auto pos = m_ship->getPosition() + m_shipVel * dt;
            m_ship->setPosition(pos);
            m_ship->setRotation(m_ship->getRotation() + 260.f * dt);
            add({ pos, { rnd(-10, 10), rnd(5, 30) }, rnd(3, 6),
                  { .15f, .15f, .15f, .55f }, rnd(.4f, .8f), false });
            if (pos.y <= FLOOR_Y + 8.f || m_time > 2.5f) {
                explode(pos);
                m_ship->removeFromParent();
                m_ship = nullptr;
            }
        }

        if (m_impaled && (m_drip += dt) > .09f) {
            m_drip = 0.f;
            if (Mod::get()->getSettingValue<int64_t>("blood-amount") > 0) {
                add({ m_wound + ccp(rnd(-3, 3), -6), { 0, -10 }, rnd(.8f, 1.8f),
                      { .6f, 0, 0, 1 }, -1.f, true });
            }
        }

        m_draw->clear();
        for (auto it = m_bits.begin(); it != m_bits.end();) {
            auto& b = *it;
            if (b.life >= 0.f && (b.life -= dt) <= 0.f) {
                it = m_bits.erase(it);
                continue;
            }
            if (b.gravity) b.vel.y -= 600.f * dt;
            b.pos = b.pos + b.vel * dt;
            if (b.gravity && b.pos.y <= FLOOR_Y && b.vel.y < 0) {
                b.pos.y = FLOOR_Y + rnd(0, 1.5f);
                b.vel = ccp(0, 0);
                b.gravity = false; // settles and stays
            }
            m_draw->drawDot(b.pos, b.size, b.color);
            ++it;
        }
    }
};

class $modify(GorePlayLayer, PlayLayer) {
    void destroyPlayer(PlayerObject* player, GameObject* object) {
        bool wasDead = !player || player->m_isDead;
        PlayLayer::destroyPlayer(player, object);

        // skip the anticheat spike, noclip, and repeat calls
        if (wasDead || object == m_anticheatSpike || !player->m_isDead) return;

        bool ship = player->m_isShip;
        if (auto gore = GoreNode::create(player, object)) {
            gore->setID("gore"_spr);
            gore->setTag(GORE_ID);
            m_objectLayer->addChild(gore, 1000);
            player->setVisible(false);
        }

        // change the respawn delay, only if the game was going to respawn
        if (this->getActionByTag(16)) {
            this->stopActionByTag(16);
            float wait = Mod::get()->getSettingValue<double>(ship ? "ship-respawn-time" : "respawn-time");
            auto seq = CCSequence::create(
                CCDelayTime::create(wait),
                CCCallFunc::create(this, callfunc_selector(PlayLayer::delayedResetLevel)),
                nullptr
            );
            seq->setTag(16);
            this->runAction(seq);
        }
    }

    void resetLevel() {
        if (m_objectLayer) {
            while (auto gore = m_objectLayer->getChildByTag(GORE_ID)) gore->removeFromParent();
        }
        if (m_player1) m_player1->setVisible(true);
        if (m_player2) m_player2->setVisible(true);
        PlayLayer::resetLevel();
    }
};
