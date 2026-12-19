#include <Geode/Geode.hpp>
#include <Geode/modify/MenuLayer.hpp>
#include <vector>
#include <cstdlib>

using namespace geode::prelude;

// ===================== chess engine =====================
// pieces: 1=P 2=N 3=B 4=R 5=Q 6=K ; white positive, black negative
// square index = rank*8 + file, rank 0 = white's first rank

struct Move {
    int from = 0, to = 0, promo = 0;
    bool ep = false, castle = false;
};

struct Pos {
    int b[64] = {};
    int turn = 1;     // 1 white, -1 black
    int castle = 15;  // 1 WK, 2 WQ, 4 BK, 8 BQ
    int ep = -1;
};

static const int KN[8][2] = {{1,2},{2,1},{2,-1},{1,-2},{-1,-2},{-2,-1},{-2,1},{-1,2}};
static const int KG[8][2] = {{1,0},{1,1},{0,1},{-1,1},{-1,0},{-1,-1},{0,-1},{1,-1}};
static const int DG[4][2] = {{1,1},{1,-1},{-1,1},{-1,-1}};
static const int OR[4][2] = {{1,0},{-1,0},{0,1},{0,-1}};

static inline bool inb(int r, int c) { return r >= 0 && r < 8 && c >= 0 && c < 8; }

static Pos startPos() {
    Pos p;
    int back[8] = {4, 2, 3, 5, 6, 3, 2, 4};
    for (int c = 0; c < 8; c++) {
        p.b[c] = back[c];
        p.b[8 + c] = 1;
        p.b[48 + c] = -1;
        p.b[56 + c] = -back[c];
    }
    return p;
}

static bool attacked(const Pos& p, int sq, int by) {
    int r = sq / 8, c = sq % 8;
    int pr = r - by;
    for (int dc = -1; dc <= 1; dc += 2) {
        if (inb(pr, c + dc) && p.b[pr * 8 + c + dc] == by * 1) return true;
    }
    for (auto& k : KN) {
        int rr = r + k[0], cc = c + k[1];
        if (inb(rr, cc) && p.b[rr * 8 + cc] == by * 2) return true;
    }
    for (auto& k : KG) {
        int rr = r + k[0], cc = c + k[1];
        if (inb(rr, cc) && p.b[rr * 8 + cc] == by * 6) return true;
    }
    for (auto& d : DG) {
        int rr = r + d[0], cc = c + d[1];
        while (inb(rr, cc)) {
            int v = p.b[rr * 8 + cc];
            if (v != 0) {
                if (v == by * 3 || v == by * 5) return true;
                break;
            }
            rr += d[0]; cc += d[1];
        }
    }
    for (auto& d : OR) {
        int rr = r + d[0], cc = c + d[1];
        while (inb(rr, cc)) {
            int v = p.b[rr * 8 + cc];
            if (v != 0) {
                if (v == by * 4 || v == by * 5) return true;
                break;
            }
            rr += d[0]; cc += d[1];
        }
    }
    return false;
}

static void addMove(std::vector<Move>& out, int from, int to, bool promoRank, bool ep = false, bool castle = false) {
    if (promoRank) {
        int pr[4] = {5, 4, 3, 2};
        for (int x : pr) { Move m; m.from = from; m.to = to; m.promo = x; out.push_back(m); }
    } else {
        Move m; m.from = from; m.to = to; m.ep = ep; m.castle = castle; out.push_back(m);
    }
}

static void genMoves(const Pos& p, std::vector<Move>& out) {
    int t = p.turn;
    for (int sq = 0; sq < 64; sq++) {
        int v = p.b[sq];
        if (v == 0 || (v > 0) != (t > 0)) continue;
        int r = sq / 8, c = sq % 8;
        int a = std::abs(v);
        if (a == 1) {
            int startR = t == 1 ? 1 : 6;
            int promoR = t == 1 ? 7 : 0;
            int nr = r + t;
            if (inb(nr, c) && p.b[nr * 8 + c] == 0) {
                addMove(out, sq, nr * 8 + c, nr == promoR);
                if (r == startR && p.b[(r + 2 * t) * 8 + c] == 0) addMove(out, sq, (r + 2 * t) * 8 + c, false);
            }
            for (int dc = -1; dc <= 1; dc += 2) {
                int cc = c + dc;
                if (!inb(nr, cc)) continue;
                int to = nr * 8 + cc;
                if (p.b[to] != 0 && (p.b[to] > 0) != (t > 0)) addMove(out, sq, to, nr == promoR);
                else if (to == p.ep) addMove(out, sq, to, false, true);
            }
        } else if (a == 2 || a == 6) {
            const int (*offs)[2] = a == 2 ? KN : KG;
            for (int i = 0; i < 8; i++) {
                int rr = r + offs[i][0], cc = c + offs[i][1];
                if (!inb(rr, cc)) continue;
                int tv = p.b[rr * 8 + cc];
                if (tv == 0 || (tv > 0) != (t > 0)) addMove(out, sq, rr * 8 + cc, false);
            }
            if (a == 6) {
                int base = t == 1 ? 0 : 56;
                int ks = t == 1 ? 1 : 4, qs = t == 1 ? 2 : 8;
                if (sq == base + 4 && !attacked(p, sq, -t)) {
                    if ((p.castle & ks) && p.b[base + 5] == 0 && p.b[base + 6] == 0 && p.b[base + 7] == t * 4 &&
                        !attacked(p, base + 5, -t) && !attacked(p, base + 6, -t))
                        addMove(out, sq, base + 6, false, false, true);
                    if ((p.castle & qs) && p.b[base + 3] == 0 && p.b[base + 2] == 0 && p.b[base + 1] == 0 && p.b[base] == t * 4 &&
                        !attacked(p, base + 3, -t) && !attacked(p, base + 2, -t))
                        addMove(out, sq, base + 2, false, false, true);
                }
            }
        } else {
            bool diag = (a == 3 || a == 5), orth = (a == 4 || a == 5);
            for (int pass = 0; pass < 2; pass++) {
                if (pass == 0 && !diag) continue;
                if (pass == 1 && !orth) continue;
                const int (*dirs)[2] = pass == 0 ? DG : OR;
                for (int i = 0; i < 4; i++) {
                    int rr = r + dirs[i][0], cc = c + dirs[i][1];
                    while (inb(rr, cc)) {
                        int tv = p.b[rr * 8 + cc];
                        if (tv == 0) addMove(out, sq, rr * 8 + cc, false);
                        else {
                            if ((tv > 0) != (t > 0)) addMove(out, sq, rr * 8 + cc, false);
                            break;
                        }
                        rr += dirs[i][0]; cc += dirs[i][1];
                    }
                }
            }
        }
    }
}

static Pos applyMove(const Pos& p, const Move& m) {
    Pos q = p;
    int t = q.turn;
    int pc = q.b[m.from];
    q.b[m.to] = pc;
    q.b[m.from] = 0;
    if (m.ep) q.b[m.to - 8 * t] = 0;
    if (m.promo) q.b[m.to] = t * m.promo;
    if (m.castle) {
        if (m.to > m.from) { q.b[m.to - 1] = q.b[m.to + 1]; q.b[m.to + 1] = 0; }
        else { q.b[m.to + 1] = q.b[m.to - 2]; q.b[m.to - 2] = 0; }
    }
    q.ep = -1;
    if (std::abs(pc) == 1 && std::abs(m.to - m.from) == 16) q.ep = (m.from + m.to) / 2;
    int sqs[2] = {m.from, m.to};
    for (int sq : sqs) {
        if (sq == 4) q.castle &= ~3;
        if (sq == 0) q.castle &= ~2;
        if (sq == 7) q.castle &= ~1;
        if (sq == 60) q.castle &= ~12;
        if (sq == 56) q.castle &= ~8;
        if (sq == 63) q.castle &= ~4;
    }
    q.turn = -t;
    return q;
}

static int kingSq(const Pos& p, int side) {
    for (int i = 0; i < 64; i++) if (p.b[i] == side * 6) return i;
    return -1;
}

static bool inCheck(const Pos& p) {
    int k = kingSq(p, p.turn);
    return k >= 0 && attacked(p, k, -p.turn);
}

static std::vector<Move> legalMoves(const Pos& p) {
    std::vector<Move> all, res;
    genMoves(p, all);
    for (auto& m : all) {
        Pos q = applyMove(p, m);
        int k = kingSq(q, p.turn);
        if (k >= 0 && !attacked(q, k, -p.turn)) res.push_back(m);
    }
    return res;
}

// ===================== UI layer =====================

class ChessLayer : public CCLayer {
public:
    CCDrawNode* m_draw = nullptr;
    CCNode* m_pieces = nullptr;
    CCLabelBMFont* m_status = nullptr;
    Pos m_pos;
    std::vector<Move> m_legal;
    std::vector<Pos> m_hist;
    std::vector<std::pair<int, int>> m_lastHist;
    std::pair<int, int> m_last = {-1, -1};
    int m_sel = -1;
    bool m_over = false;
    float m_s = 30.f, m_ox = 0.f, m_oy = 0.f;

    static ChessLayer* create() {
        auto ret = new ChessLayer();
        if (ret && ret->init()) {
            ret->autorelease();
            return ret;
        }
        CC_SAFE_DELETE(ret);
        return nullptr;
    }

    static CCScene* scene() {
        auto sc = CCScene::create();
        sc->addChild(ChessLayer::create());
        return sc;
    }

    bool init() override {
        if (!CCLayer::init()) return false;
        auto win = CCDirector::sharedDirector()->getWinSize();

        auto bg = CCLayerColor::create(ccc4(30, 34, 46, 255), win.width, win.height);
        this->addChild(bg, -2);

        m_s = std::min(win.height - 20.f, win.width - 20.f) / 8.f;
        m_ox = (win.width - m_s * 8.f) / 2.f;
        m_oy = (win.height - m_s * 8.f) / 2.f;

        m_draw = CCDrawNode::create();
        this->addChild(m_draw, 0);
        m_pieces = CCNode::create();
        this->addChild(m_pieces, 1);

        auto menu = CCMenu::create();
        menu->setPosition({0, 0});
        this->addChild(menu, 5);

        auto backSpr = CCSprite::createWithSpriteFrameName("GJ_arrow_03_001.png");
        auto backBtn = CCMenuItemSpriteExtra::create(backSpr, this, menu_selector(ChessLayer::onBack));
        backBtn->setPosition({25.f, win.height - 25.f});
        menu->addChild(backBtn);

        auto newSpr = ButtonSprite::create("New", 60, true, "bigFont.fnt", "GJ_button_01.png", 30.f, 0.6f);
        auto newBtn = CCMenuItemSpriteExtra::create(newSpr, this, menu_selector(ChessLayer::onNew));
        newBtn->setPosition({win.width - 55.f, win.height / 2.f + 30.f});
        menu->addChild(newBtn);

        auto undoSpr = ButtonSprite::create("Undo", 60, true, "bigFont.fnt", "GJ_button_02.png", 30.f, 0.6f);
        auto undoBtn = CCMenuItemSpriteExtra::create(undoSpr, this, menu_selector(ChessLayer::onUndo));
        undoBtn->setPosition({win.width - 55.f, win.height / 2.f - 30.f});
        menu->addChild(undoBtn);

        m_status = CCLabelBMFont::create("", "bigFont.fnt");
        m_status->setScale(0.45f);
        m_status->setPosition({m_ox / 2.f, win.height / 2.f});
        this->addChild(m_status, 5);

        m_pos = startPos();
        m_legal = legalMoves(m_pos);

        this->setTouchMode(kCCTouchesOneByOne);
        this->setTouchEnabled(true);
        this->setKeypadEnabled(true);

        refresh();
        return true;
    }

    void keyBackClicked() override { onBack(nullptr); }

    void onBack(CCObject*) {
        CCDirector::sharedDirector()->replaceScene(CCTransitionFade::create(0.4f, MenuLayer::scene(false)));
    }

    void onNew(CCObject*) {
        m_pos = startPos();
        m_hist.clear();
        m_lastHist.clear();
        m_last = {-1, -1};
        m_sel = -1;
        m_over = false;
        m_legal = legalMoves(m_pos);
        refresh();
    }

    void onUndo(CCObject*) {
        if (m_hist.empty()) return;
        m_pos = m_hist.back(); m_hist.pop_back();
        m_last = m_lastHist.back(); m_lastHist.pop_back();
        m_sel = -1;
        m_over = false;
        m_legal = legalMoves(m_pos);
        refresh();
    }

    bool ccTouchBegan(CCTouch* touch, CCEvent*) override {
        if (m_over) return true;
        CCPoint p = this->convertTouchToNodeSpace(touch);
        int c = (int)std::floor((p.x - m_ox) / m_s);
        int r = (int)std::floor((p.y - m_oy) / m_s);
        if (!inb(r, c)) { m_sel = -1; refresh(); return true; }
        int sq = r * 8 + c;
        if (m_sel >= 0) {
            for (auto& m : m_legal) {
                if (m.from == m_sel && m.to == sq && (m.promo == 0 || m.promo == 5)) {
                    doMove(m);
                    return true;
                }
            }
        }
        int v = m_pos.b[sq];
        if (v != 0 && (v > 0) == (m_pos.turn > 0)) m_sel = sq;
        else m_sel = -1;
        refresh();
        return true;
    }

    void doMove(const Move& m) {
        m_hist.push_back(m_pos);
        m_lastHist.push_back(m_last);
        m_pos = applyMove(m_pos, m);
        m_last = {m.from, m.to};
        m_sel = -1;
        m_legal = legalMoves(m_pos);
        refresh();
    }

    void square(int r, int c, ccColor4F col) {
        CCPoint v[4] = {
            {m_ox + c * m_s, m_oy + r * m_s},
            {m_ox + (c + 1) * m_s, m_oy + r * m_s},
            {m_ox + (c + 1) * m_s, m_oy + (r + 1) * m_s},
            {m_ox + c * m_s, m_oy + (r + 1) * m_s}};
        m_draw->drawPolygon(v, 4, col, 0, col);
    }

    void refresh() {
        m_draw->clear();
        m_pieces->removeAllChildren();
        bool check = inCheck(m_pos);
        int ksq = kingSq(m_pos, m_pos.turn);

        for (int r = 0; r < 8; r++) {
            for (int c = 0; c < 8; c++) {
                bool light = (r + c) % 2 == 1;
                ccColor4F col = light ? ccc4f(0.93f, 0.85f, 0.69f, 1.f) : ccc4f(0.47f, 0.32f, 0.20f, 1.f);
                int sq = r * 8 + c;
                if (sq == m_last.first || sq == m_last.second) col = ccc4f(0.80f, 0.78f, 0.25f, 1.f);
                if (check && sq == ksq) col = ccc4f(0.85f, 0.2f, 0.2f, 1.f);
                if (sq == m_sel) col = ccc4f(0.3f, 0.7f, 0.9f, 1.f);
                square(r, c, col);
            }
        }
        if (m_sel >= 0) {
            for (auto& m : m_legal) {
                if (m.from != m_sel || (m.promo != 0 && m.promo != 5)) continue;
                int r = m.to / 8, c = m.to % 8;
                m_draw->drawDot({m_ox + (c + 0.5f) * m_s, m_oy + (r + 0.5f) * m_s}, m_s * 0.16f, ccc4f(0.2f, 0.8f, 0.3f, 0.9f));
            }
        }
        const char* letters = "PNBRQK";
        for (int sq = 0; sq < 64; sq++) {
            int v = m_pos.b[sq];
            if (!v) continue;
            int r = sq / 8, c = sq % 8;
            bool white = v > 0;
            CCPoint ctr = {m_ox + (c + 0.5f) * m_s, m_oy + (r + 0.5f) * m_s};
            auto dot = CCDrawNode::create();
            dot->drawDot(ctr, m_s * 0.42f, white ? ccc4f(0.97f, 0.97f, 0.97f, 1.f) : ccc4f(0.12f, 0.12f, 0.14f, 1.f));
            m_pieces->addChild(dot);
            char s[2] = {letters[std::abs(v) - 1], 0};
            auto lbl = CCLabelBMFont::create(s, "bigFont.fnt");
            lbl->setScale(m_s / 70.f);
            lbl->setColor(white ? ccc3(20, 20, 24) : ccc3(240, 240, 240));
            lbl->setPosition(ctr);
            if (!white) lbl->setRotation(180.f);
            m_pieces->addChild(lbl);
        }

        // status
        std::string text;
        m_over = false;
        if (m_legal.empty()) {
            m_over = true;
            if (check) text = std::string(m_pos.turn == 1 ? "Black" : "White") + "\nwins!\nCheckmate";
            else text = "Stalemate\nDraw";
        } else {
            text = std::string(m_pos.turn == 1 ? "White" : "Black") + "\nto move";
            if (check) text += "\nCHECK!";
        }
        m_status->setString(text.c_str());
    }
};

// ===================== main menu button =====================

class $modify(ChessMenu, MenuLayer) {
    bool init() {
        if (!MenuLayer::init()) return false;
        auto spr = ButtonSprite::create("Chess");
        auto btn = CCMenuItemSpriteExtra::create(spr, this, menu_selector(ChessMenu::onChess));
        btn->setID("chess-button"_spr);
        if (auto menu = this->getChildByID("bottom-menu")) {
            menu->addChild(btn);
            menu->updateLayout();
        } else {
            auto m = CCMenu::create();
            m->addChild(btn);
            m->setPosition({60.f, 40.f});
            this->addChild(m);
        }
        return true;
    }

    void onChess(CCObject*) {
        CCDirector::sharedDirector()->replaceScene(CCTransitionFade::create(0.4f, ChessLayer::scene()));
    }
};
