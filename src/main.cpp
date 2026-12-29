#include <Geode/Geode.hpp>
#include <Geode/modify/PlayLayer.hpp>
#include <Geode/modify/GJBaseGameLayer.hpp>

using namespace geode::prelude;

static bool s_playing = false;

class Cinematic : public CCNode {
    float m_t = 0;
    CCSize W;
    ccColor3B m_c1, m_c2;
    CCDrawNode *m_bg, *m_body, *m_eyes, *m_fx;
    CCNode* m_chara;
    SimplePlayer* m_head;
    std::function<void()> m_done;

    static ccColor4F col(ccColor3B c, float a = 1) {
        return { c.r / 255.f, c.g / 255.f, c.b / 255.f, a };
    }
    // Azar fijo por cuadro: da el efecto de dibujo a mano
    static float rnd(int i) {
        float v = std::sin(i * 127.1f) * 43758.5f;
        return v - std::floor(v);
    }
    static float ease(float x) {
        x = std::clamp(x, 0.f, 1.f);
        return 1 - std::pow(1 - x, 3.f);
    }
    void quad(CCDrawNode* d, CCPoint a, CCPoint b, CCPoint c, CCPoint e, ccColor4F f) {
        CCPoint v[4] = { a, b, c, e };
        d->drawPolygon(v, 4, f, 0, f);
    }
    void limb(CCPoint a, CCPoint b, float r, ccColor4F fill) {
        m_body->drawSegment(a, b, r + 2.5f, { 0, 0, 0, 1 });
        m_body->drawSegment(a, b, r, fill);
    }
    void radialLines(CCPoint c, int seed, int n, float inner, ccColor4F color) {
        for (int i = 0; i < n; i++) {
            float a = rnd(seed + i) * 6.283f;
            float w = 0.008f + rnd(seed + i + 50) * 0.025f;
            float r = inner * (0.7f + rnd(seed + i + 90));
            CCPoint v[3] = {
                c + ccp(std::cos(a), std::sin(a)) * r,
                c + ccp(std::cos(a - w), std::sin(a - w)) * W.width,
                c + ccp(std::cos(a + w), std::sin(a + w)) * W.width
            };
            m_fx->drawPolygon(v, 3, color, 0, color);
        }
    }
    void background(ccColor4F c) {
        quad(m_bg, ccp(-80, -80), ccp(W.width + 80, -80),
             ccp(W.width + 80, W.height + 80), ccp(-80, W.height + 80), c);
    }
    // Cuerpo anime. punch: 0 = guardia, 1 = puño hacia la cámara
    void drawHero(float punch, float wind, bool silhouette, ccColor4F ink) {
        ccColor4F skin = silhouette ? ink : col(m_c1);
        ccColor4F suit = silhouette ? ink : ccColor4F{ .12f, .12f, .16f, 1 };
        float s = std::sin(wind * 14) * 6;

        // capa que ondea
        quad(m_body, ccp(-14, 20), ccp(14, 20), ccp(-20 + s, -75), ccp(-85 - s, -55),
             silhouette ? ink : col(m_c2));
        // piernas
        limb(ccp(-8, -28), ccp(-30, -55), 9, suit);
        limb(ccp(-30, -55), ccp(-38, -90), 7, suit);
        limb(ccp(8, -28), ccp(32, -48), 9, suit);
        limb(ccp(32, -48), ccp(28, -88), 7, suit);
        // torso y músculos
        quad(m_body, ccp(-27, 24), ccp(27, 24), ccp(12, -32), ccp(-12, -32), suit);
        if (!silhouette) {
            m_body->drawSegment(ccp(-17, 10), ccp(-2, 6), 1.2f, col(m_c1));
            m_body->drawSegment(ccp(17, 10), ccp(2, 6), 1.2f, col(m_c1));
            m_body->drawSegment(ccp(0, 4), ccp(0, -22), 1, col(m_c1));
        }
        // brazo atrás
        limb(ccp(-24, 18), ccp(-48, -2), 8, skin);
        limb(ccp(-48, -2), ccp(-34, 14), 7, skin);
        // brazo del golpe: el puño crece (escorzo)
        CCPoint elbow = ccpLerp(ccp(52, 0), ccp(36, 2), punch);
        CCPoint fist = ccpLerp(ccp(30, 22), ccp(30, -18), punch);
        float size = 10 + punch * 38;
        limb(ccp(24, 18), elbow, 9, skin);
        limb(elbow, fist, 8 + punch * 10, skin);
        limb(fist, fist + ccp(1, 0), size, skin);
        for (int i = -1; i <= 1; i++) {
            m_body->drawSegment(fist + ccp(i * size * .35f, size * .55f),
                                fist + ccp(i * size * .35f, size * .05f),
                                size * .04f, { 0, 0, 0, silhouette ? 0.f : 1.f });
        }
    }
    void drawFace(float open, bool silhouette) {
        if (silhouette) return;
        for (int side : { -1, 1 }) {
            float x = side * 8.f;
            float h = 5 * open + 1;
            quad(m_eyes, ccp(x - 6, 1), ccp(x, 1 + h), ccp(x + 6, 1), ccp(x, 1 - h * .6f), { 1, 1, 1, 1 });
            m_eyes->drawDot(ccp(x, 1), 2.4f * open + .5f, col(m_c2));
            // ceja seria
            m_eyes->drawSegment(ccp(x - side * 7, 6 + h * .5f), ccp(x + side * 7, 10 + h * .5f), 1.4f, { 0, 0, 0, 1 });
        }
    }

    void update(float dt) override {
        m_t += std::min(dt, 1.f / 30);
        float t = m_t;
        int frame = static_cast<int>(t * 12);   // animado "en doses"
        int seed = frame * 131;
        CCPoint mid = ccp(W.width / 2, W.height / 2);

        m_bg->clear(); m_body->clear(); m_eyes->clear(); m_fx->clear();

        bool impact = t < .4f || (t > 2.6f && t < 3.1f);
        bool white = static_cast<int>(t * 16) % 2 == 0;
        ccColor4F ink = white ? ccColor4F{ 0, 0, 0, 1 } : ccColor4F{ 1, 1, 1, 1 };
        ccColor4F paper = white ? ccColor4F{ 1, 1, 1, 1 } : ccColor4F{ 0, 0, 0, 1 };

        CCPoint pos = mid;
        float scale = 1.5f, rot = 0, punch = 0, open = 1, shake = 3;

        if (t < .4f) {                 // 1. golpe recibido
            background(paper);
            radialLines(mid, seed, 45, 70, ink);
            rot = -25; shake = 12;
        } else if (t < 1.5f) {         // 2. primer plano de la cara
            float p = ease((t - .4f) / 1.1f);
            background({ .05f, .02f, .08f, 1 });
            for (int i = 0; i < 30; i++) {
                float y = rnd(i) * W.height;
                float x = std::fmod(rnd(i + 40) * W.width + t * 900, W.width + 200) - 100;
                m_bg->drawSegment(ccp(x, y), ccp(x + 90, y), 1 + rnd(i + 7) * 3, col(m_c2, .7f));
            }
            scale = 5 + p * 1.5f;
            pos = mid + ccp(30 - 60 * p, -46 * scale);
            rot = 4 - 8 * p;
            open = t < 1.0f ? .1f : ease((t - 1.0f) * 6);
            shake = 1.5f;
        } else if (t < 2.6f) {         // 3. carga y puñetazo
            float p = (t - 1.5f) / 1.1f;
            background(col(m_c2, 1));
            radialLines(mid, seed, 35, 130, { 0, 0, 0, .8f });
            float run = ease(p / .6f);
            punch = ease((p - .6f) / .4f);
            scale = .2f + run * 1.6f + punch * .9f;
            pos = ccpLerp(ccp(-60, W.height + 40), mid, run);
            rot = (1 - run) * 380 - punch * 12;
            shake = 3 + punch * 8;
        } else if (t < 3.1f) {         // 4. impact frames
            background(paper);
            radialLines(mid + ccp(40, -20), seed, 60, 60, ink);
            punch = 1;
            scale = 2.8f + (frame % 2) * .5f;
            rot = (frame % 2) ? -18.f : 8.f;
            shake = 18;
        } else {                       // 5. onda de choque
            float p = (t - 3.1f) / 1.4f;
            background({ .95f, .55f, .15f, 1 });
            radialLines(mid, seed, 30, 160, { 1, 1, 1, .9f });
            for (int k = 0; k < 3; k++) {
                float r = ease(p * 1.3f - k * .15f) * W.width;
                for (int i = 0; i < 40 && r > 1; i++) {
                    float a = i * .157f, b = (i + 1) * .157f;
                    m_fx->drawSegment(mid + ccp(std::cos(a), std::sin(a)) * r,
                                      mid + ccp(std::cos(b), std::sin(b)) * r,
                                      8 * (1 - p), { 1, 1, 1, 1 });
                }
            }
            for (int i = 0; i < 28; i++) {   // escombros cúbicos
                float a = rnd(i) * 6.283f, d = ease(p) * (120 + rnd(i + 3) * 250);
                float s = 4 + rnd(i + 9) * 14, g = a + p * 8;
                CCPoint c = mid + ccp(std::cos(a), std::sin(a)) * d;
                CCPoint u = ccp(std::cos(g), std::sin(g)) * s, v = ccp(-u.y, u.x);
                quad(m_fx, c + u, c + v, c - u, c - v, col(i % 2 ? m_c1 : m_c2));
            }
            punch = 1 - ease(p);
            scale = 1.6f - ease(p) * .4f;
            pos = mid + ccp(-60 * ease(p), std::sin(t * 5) * 5);
            shake = 10 * (1 - p);
        }

        drawHero(punch, t, impact, ink);
        drawFace(open, impact);
        m_head->setColors(impact ? (white ? ccBLACK : ccWHITE) : m_c1,
                          impact ? (white ? ccBLACK : ccWHITE) : m_c2);
        m_chara->setPosition(pos);
        m_chara->setScale(scale);
        m_chara->setRotation(rot);
        this->setPosition(ccp((rnd(seed + 1) - .5f) * shake * 2, (rnd(seed + 2) - .5f) * shake * 2));

        if (t > 4.2f) {   // destello final
            float a = std::min((t - 4.2f) / .3f, 1.f);
            quad(m_fx, ccp(-80, -80), ccp(W.width + 80, -80),
                 ccp(W.width + 80, W.height + 80), ccp(-80, W.height + 80), { 1, 1, 1, a });
        }
        if (t >= 4.5f) {
            auto done = std::move(m_done);
            this->retain();
            this->autorelease();
            this->removeFromParent();
            if (done) done();
        }
    }

    bool setup(std::function<void()> done) {
        if (!CCNode::init()) return false;
        m_done = std::move(done);
        W = CCDirector::get()->getWinSize();
        auto gm = GameManager::get();
        m_c1 = gm->colorForIdx(gm->getPlayerColor());
        m_c2 = gm->colorForIdx(gm->getPlayerColor2());

        m_bg = CCDrawNode::create();
        m_chara = CCNode::create();
        m_body = CCDrawNode::create();
        m_eyes = CCDrawNode::create();
        m_fx = CCDrawNode::create();
        m_head = SimplePlayer::create(gm->getPlayerFrame());
        m_head->setColors(m_c1, m_c2);
        m_head->setScale(1.3f);
        m_head->setPosition(ccp(0, 46));
        m_eyes->setPosition(ccp(0, 46));

        m_chara->addChild(m_body, 0);
        m_chara->addChild(m_head, 1);
        m_chara->addChild(m_eyes, 2);
        this->addChild(m_bg, 0);
        this->addChild(m_chara, 1);
        this->addChild(m_fx, 2);
        this->scheduleUpdate();
        this->update(0);
        return true;
    }

public:
    static Cinematic* create(std::function<void()> done) {
        auto node = new Cinematic();
        if (node->setup(std::move(done))) {
            node->autorelease();
            s_playing = true;
            return node;
        }
        delete node;
        return nullptr;
    }
    ~Cinematic() { s_playing = false; }
};

// Congela el juego mientras se ve la escena
class $modify(GJBaseGameLayer) {
    void update(float dt) {
        if (!s_playing) GJBaseGameLayer::update(dt);
    }
};

class $modify(DeathScene, PlayLayer) {
    struct Fields { bool pass = false; };

    void destroyPlayer(PlayerObject* player, GameObject* object) {
        if (m_fields->pass || object == m_anticheatSpike) {
            return PlayLayer::destroyPlayer(player, object);
        }
        if (s_playing) return;

        auto scene = Cinematic::create([this, player, object] {
            m_fields->pass = true;
            this->destroyPlayer(player, object);
            m_fields->pass = false;
        });
        if (!scene) return PlayLayer::destroyPlayer(player, object);
        scene->setID("death-cinematic"_spr);
        this->addChild(scene, 1000);
    }

    void resetLevel() {
        if (auto scene = this->getChildByID("death-cinematic"_spr)) {
            scene->removeFromParent();
        }
        s_playing = false;
        PlayLayer::resetLevel();
    }
};
