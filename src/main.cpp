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

struct Piece {
    CCDrawNode* node;
    CCPoint vel;
    float spin;
    bool resting;
};

class GoreNode : public CCNode {
    std::vector<Piece> m_pieces;
    std::vector<CCRect> m_solids;

    // highest block top (or the ground) under x, at or below fromY
    float surface(float x, float fromY) {
        float best = FLOOR_Y;
        for (auto const& r : m_solids) {
            float top = r.getMaxY();
            if (x >= r.getMinX() && x <= r.getMaxX() && top <= fromY + 1.f && top > best) best = top;
        }
        return best;
    }

    void findBlocks(CCPoint at) {
        auto layer = PlayLayer::get();
        if (!layer) return;
        for (auto object : CCArrayExt<GameObject*>(layer->m_objects)) {
            if (object->m_objectType != GameObjectType::Solid) continue;
            float x = object->getPositionX();
            if (x > at.x - 1300.f && x < at.x + 1300.f) m_solids.push_back(object->getObjectRect());
        }
    }
    std::vector<Bit> m_bits;
    CCDrawNode* m_draw = nullptr;
    CCNode* m_ship = nullptr;
    CCPoint m_shipVel, m_wound;
    float m_time = 0.f, m_drip = 0.f;
    bool m_impaled = false;

    // copy the pictures the player is wearing right now, so icons
    // from mods like More Icons show up too
    static CCNode* copyIcon(CCSprite* glow, CCSprite* second, CCSprite* first, CCSprite* extra) {
        auto icon = CCNode::create();
        if (!Mod::get()->getSettingValue<bool>("glow")) glow = nullptr;
        CCSprite* layers[] = { glow, second, first, extra };
        for (int i = 0; i < 4; i++) {
            auto source = layers[i];
            // the main picture is always copied; the others only if shown
            if (!source || (i != 2 && !source->isVisible())) continue;
            auto copy = CCSprite::createWithSpriteFrame(source->displayFrame());
            if (!copy) continue;
            copy->setColor(source->getColor());
            icon->addChild(copy, i);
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
        FMODAudioEngine::sharedEngine()->playEffect("metalexplode.ogg"_spr);
    }

    void breakApart(CCPoint at, float scale) {
        auto gm = GameManager::get();
        auto first = ccc4FFromccc3B(gm->colorForIdx(gm->getPlayerColor()));
        auto second = ccc4FFromccc3B(gm->colorForIdx(gm->getPlayerColor2()));
        for (int i = 0; i < 10; i++) {
            float r = rnd(4.f, 8.f) * scale;
            CCPoint shape[4] = {
                ccp(-r, rnd(-r, 0)), ccp(rnd(-r, 0), r),
                ccp(r, rnd(0, r) * .5f), ccp(rnd(0, r), -r * .7f)
            };
            auto node = CCDrawNode::create();
            node->setBlendFunc({ GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA });
            node->drawPolygon(shape, 4, i % 2 ? second : first, .8f, { 0.f, 0.f, 0.f, 1.f });
            node->setPosition(at + ccp(rnd(-8, 8), rnd(-8, 8)));
            this->addChild(node, 3);
            m_pieces.push_back({ node, ccp(rnd(-170, 170), rnd(60, 280)), rnd(-500, 500), false });
        }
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
        findBlocks(at);
        bool ship = player->m_isShip || player->m_isBird; // flying vehicles
        bool spike = hazard && hazard->m_objectRadius <= 0.f;

        FMODAudioEngine::sharedEngine()->playEffect("blood.ogg"_spr); // every gamemode

        if (ship && spike && Mod::get()->getSettingValue<bool>("impale")) {
            auto rect = hazard->getObjectRect();
            bool above = at.y > rect.getMidY();
            m_wound = ccp(rect.getMidX(), above ? rect.getMaxY() - 4.f : rect.getMinY() + 4.f);
            m_impaled = true;

            auto cube = copyIcon(player->m_iconGlow, player->m_iconSpriteSecondary,
                player->m_iconSprite, player->m_iconSpriteWhitener);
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

        if (player->m_isRobot || player->m_isSpider || player->m_isSwing || player->m_isDart || player->m_isBall) {
            breakApart(at, player->getScale());
            FMODAudioEngine::sharedEngine()->playEffect("metalexplode.ogg"_spr);
        }

        if (ship) {
            m_ship = copyIcon(player->m_vehicleGlow, player->m_vehicleSpriteSecondary,
                player->m_vehicleSprite, player->m_vehicleSpriteWhitener);
            m_ship->setScale(player->getScale());
            m_ship->setPosition(at);
            this->addChild(m_ship, 3);
            // fly off the way you were facing
            m_shipVel = ccp(player->m_isGoingLeft ? -190.f : 190.f, 110.f);
        }
        this->scheduleUpdate();
    }

    void update(float dt) override {
        m_time += dt;

        if (m_ship) {
            m_shipVel.y -= 320.f * dt;
            float oldY = m_ship->getPositionY();
            auto pos = m_ship->getPosition() + m_shipVel * dt;
            float ground = surface(pos.x, oldY - 8.f);
            bool landed = pos.y - 8.f <= ground;
            if (landed) pos.y = ground + 8.f;
            bool wall = false;
            for (auto const& r : m_solids) wall = wall || r.containsPoint(pos);
            m_ship->setPosition(pos);
            m_ship->setRotation(m_ship->getRotation() + 260.f * dt);
            add({ pos, { rnd(-10, 10), rnd(5, 30) }, rnd(3, 6),
                  { .15f, .15f, .15f, .55f }, rnd(.4f, .8f), false });
            if (landed || wall || m_time > 4.f) {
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

        for (auto& piece : m_pieces) {
            if (piece.resting) continue;
            piece.vel.y -= 600.f * dt;
            auto pos = piece.node->getPosition() + piece.vel * dt;
            piece.node->setRotation(piece.node->getRotation() + piece.spin * dt);
            float ground = surface(pos.x, piece.node->getPositionY() - 4.f);
            if (pos.y <= ground + 4.f && piece.vel.y < 0) {
                pos.y = ground + 4.f;
                piece.resting = true;
            }
            piece.node->setPosition(pos);
        }

        m_draw->clear();
        for (auto it = m_bits.begin(); it != m_bits.end();) {
            auto& b = *it;
            if (b.life >= 0.f && (b.life -= dt) <= 0.f) {
                it = m_bits.erase(it);
                continue;
            }
            if (b.gravity) b.vel.y -= 600.f * dt;
            float oldY = b.pos.y;
            b.pos = b.pos + b.vel * dt;
            float ground = b.gravity ? surface(b.pos.x, oldY) : FLOOR_Y;
            if (b.gravity && b.pos.y <= ground && b.vel.y < 0) {
                b.pos.y = ground + rnd(0, 1.5f);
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

        bool ship = player->m_isShip || player->m_isBird; // flying vehicles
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
