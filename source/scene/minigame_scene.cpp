#include "minigame_scene.hpp"

#include <citro2d.h>
#include <cmath>
#include <cstdio>
#include <cstdlib>

namespace vh {

namespace {
const uint32_t COL_BG     = C2D_Color32(0x10, 0x0A, 0x22, 0xFF);
const uint32_t COL_PANEL  = C2D_Color32(0x1E, 0x15, 0x32, 0xFF);
const uint32_t COL_ACCENT = C2D_Color32(0xE8, 0x45, 0x9C, 0xFF);
const uint32_t COL_CYAN   = C2D_Color32(0x56, 0xF0, 0xFF, 0xFF);
const uint32_t COL_GOLD   = C2D_Color32(0xFF, 0xD8, 0x5A, 0xFF);
const uint32_t COL_GREEN  = C2D_Color32(0x52, 0xE6, 0x8A, 0xFF);
const uint32_t COL_RED    = C2D_Color32(0xFF, 0x4A, 0x60, 0xFF);
const uint32_t COL_WHITE  = C2D_Color32(0xF2, 0xF4, 0xFA, 0xFF);
const uint32_t COL_DIM    = C2D_Color32(0x9A, 0x8E, 0xB5, 0xFF);
} // namespace

void MinigameScene::enter(int highScore, AssetLoader& assets, AudioPlayer& audio) {
    m_highScore = highScore;
    assets.clearTransient();
    resetRun(audio);
}

void MinigameScene::resetRun(AudioPlayer& audio) {
    m_px = 46.0f;
    m_py = 110.0f;
    m_hp = 5;
    m_bombs = 2;
    m_invuln = 0.0f;
    m_fireCd = 0.0f;
    m_animTime = 0.0f;
    m_scroll = 0.0f;
    m_spawnTimer = 0.6f;

    m_score = 0;
    m_kills = 0;
    m_wave = 1;
    m_paused = false;
    m_gameOver = false;
    m_victory = false;
    m_bossActive = false;

    m_bullets.clear();
    m_enemies.clear();
    m_booms.clear();

    audio.setAutoAdvance(false);
    audio.playBgm("stage_theme");
}

void MinigameScene::spawnEnemy() {
    Enemy e{};
    e.x = static_cast<float>(TOP_W + 20);
    e.y = static_cast<float>(28 + (std::rand() % 168));
    e.kind = std::rand() % 3;
    e.vx = -(75.0f + m_wave * 12.0f + (e.kind * 16.0f));
    e.vy = 0.0f;
    e.hp = 2.0f + e.kind * 1.5f + m_wave * 0.5f;
    e.timer = static_cast<float>(std::rand() % 100) * 0.05f;
    m_enemies.push_back(e);
}

void MinigameScene::spawnBoss(AudioPlayer& audio) {
    m_bossActive = true;
    m_bossX = 430.0f;
    m_bossY = 100.0f;
    m_bossMaxHp = 80.0f + m_wave * 40.0f;
    m_bossHp = m_bossMaxHp;
    m_bossTimer = 0.0f;
    m_bossFireCd = 1.0f;
    audio.setAutoAdvance(false);
    audio.playBgm("base_of_the_titans");
    audio.playSfx("prompt");
}

ShmupResult MinigameScene::update(
    float dt,
    u32 kDown,
    u32 kHeld,
    bool touchDown,
    touchPosition touch,
    AudioPlayer& audio
) {
    ShmupResult res{};

    // 下屏触控按钮（暂停 / 重玩 / 返回公寓）
    if (touchDown) {
        int tx = touch.px, ty = touch.py;
        if (tx >= 16 && tx < 154 && ty >= 192 && ty < 228) {
            if (m_gameOver) resetRun(audio);
            else m_paused = !m_paused;
            audio.playSfx("buttonclick");
            return res;
        }
        if (tx >= 166 && tx < 304 && ty >= 192 && ty < 228) {
            audio.playSfx("cancel_sound");
            res.exitToRoom = true;
            return res;
        }
    }

    if (m_gameOver) {
        if (kDown & KEY_A) {
            audio.playSfx("ok_sound");
            resetRun(audio);
        } else if (kDown & KEY_B) {
            audio.playSfx("cancel_sound");
            res.exitToRoom = true;
        }
        return res;
    }

    if (kDown & KEY_SELECT) {
        m_paused = !m_paused;
        audio.playSfx("buttonclick");
    }
    if (m_paused) return res;

    m_animTime += dt;
    m_scroll += dt * 75.0f;
    if (m_invuln > 0.0f) m_invuln -= dt;
    if (m_fireCd > 0.0f) m_fireCd -= dt;

    // 摇杆 + 方向键 8 向操控
    circlePosition cpad{};
    hidCircleRead(&cpad);
    float mx = 0.0f, my = 0.0f;
    if (kHeld & KEY_LEFT)  mx -= 1.0f;
    if (kHeld & KEY_RIGHT) mx += 1.0f;
    if (kHeld & KEY_UP)    my -= 1.0f;
    if (kHeld & KEY_DOWN)  my += 1.0f;
    if (std::abs(cpad.dx) > 20) mx = static_cast<float>(cpad.dx) / 156.0f;
    if (std::abs(cpad.dy) > 20) my = -static_cast<float>(cpad.dy) / 156.0f;

    constexpr float SPEED = 155.0f;
    m_px += mx * SPEED * dt;
    m_py += my * SPEED * dt;
    if (m_px < 4.0f) m_px = 4.0f;
    if (m_px > TOP_W - 40.0f) m_px = TOP_W - 40.0f;
    if (m_py < 18.0f) m_py = 18.0f;
    if (m_py > TOP_H - 34.0f) m_py = TOP_H - 34.0f;

    // A / Y 连射
    if (((kHeld & KEY_A) || (kHeld & KEY_Y)) && m_fireCd <= 0.0f) {
        m_fireCd = 0.13f;
        m_bullets.push_back({ m_px + 28.0f, m_py + 6.0f, 340.0f, 0.0f, true, 1 });
        audio.playSfx("shot");
    }

    // B 键释放清屏脉冲炸弹
    if ((kDown & KEY_B) && m_bombs > 0) {
        m_bombs--;
        audio.playSfx("explosion");
        // 清除所有敌弹并重创屏幕敌人
        std::vector<Bullet> kept;
        for (const auto& b : m_bullets) if (b.friendly) kept.push_back(b);
        m_bullets = std::move(kept);
        for (auto& e : m_enemies) e.hp -= 10.0f;
        if (m_bossActive) m_bossHp -= 18.0f;
        m_booms.push_back({ m_px + 60.0f, m_py, 0.0f });
    }

    // 刷怪或触发 Boss
    if (!m_bossActive) {
        m_spawnTimer -= dt;
        if (m_spawnTimer <= 0.0f) {
            spawnEnemy();
            m_spawnTimer = std::max(0.32f, 0.95f - m_wave * 0.10f);
        }
        if (m_kills >= m_wave * 14) {
            spawnBoss(audio);
        }
    } else {
        m_bossTimer += dt;
        if (m_bossX > 325.0f) m_bossX -= 65.0f * dt;
        m_bossY = 100.0f + std::sin(m_bossTimer * 2.0f) * 72.0f;

        m_bossFireCd -= dt;
        if (m_bossFireCd <= 0.0f) {
            m_bossFireCd = std::max(0.45f, 0.95f - m_wave * 0.08f);
            // 扇形 5 连弹幕
            for (int k = -2; k <= 2; ++k) {
                float ang = 3.14159f + k * 0.22f;
                m_bullets.push_back({
                    m_bossX, m_bossY + 14.0f,
                    std::cos(ang) * 140.0f, std::sin(ang) * 140.0f,
                    false, 1
                });
            }
            audio.playSfx("shot_alt");
        }
    }

    // 更新子弹与碰撞
    for (size_t i = 0; i < m_bullets.size(); ) {
        Bullet& b = m_bullets[i];
        b.x += b.vx * dt;
        b.y += b.vy * dt;

        bool dead = (b.x < -30 || b.x > TOP_W + 30 || b.y < -20 || b.y > TOP_H + 20);
        if (!dead && b.friendly) {
            for (auto& e : m_enemies) {
                if (e.hp > 0 && std::abs(b.x - e.x) < 20.0f && std::abs(b.y - e.y) < 18.0f) {
                    e.hp -= static_cast<float>(b.dmg);
                    dead = true;
                    break;
                }
            }
            if (!dead && m_bossActive && std::abs(b.x - m_bossX) < 24.0f && std::abs(b.y - m_bossY) < 24.0f) {
                m_bossHp -= static_cast<float>(b.dmg);
                m_score += 15;
                dead = true;
            }
        } else if (!dead && !b.friendly && m_invuln <= 0.0f) {
            if (std::abs(b.x - (m_px + 14.0f)) < 12.0f && std::abs(b.y - (m_py + 12.0f)) < 10.0f) {
                dead = true;
                m_hp--;
                m_invuln = 1.4f;
                audio.playSfx("hurt");
                m_booms.push_back({ m_px, m_py, 0.0f });
            }
        }

        if (dead) m_bullets.erase(m_bullets.begin() + i);
        else ++i;
    }

    // 更新敌人
    for (size_t i = 0; i < m_enemies.size(); ) {
        Enemy& e = m_enemies[i];
        e.timer += dt;
        e.x += e.vx * dt;
        if (e.kind == 1) e.y += std::sin(e.timer * 4.2f) * 68.0f * dt;
        else if (e.kind == 2) e.y += ((m_py > e.y) ? 28.0f : -28.0f) * dt;

        // 偶尔发射敌弹
        if (e.x < 360.0f && e.x > 100.0f && (std::rand() % 110) == 0) {
            float dx = (m_px - e.x);
            float dy = (m_py - e.y);
            float len = std::sqrt(dx * dx + dy * dy);
            if (len > 1.0f) {
                m_bullets.push_back({ e.x, e.y + 8.0f, (dx / len) * 125.0f, (dy / len) * 125.0f, false, 1 });
            }
        }

        // 与玩家碰撞
        if (m_invuln <= 0.0f && std::abs(e.x - m_px) < 22.0f && std::abs(e.y - m_py) < 20.0f) {
            e.hp = 0;
            m_hp--;
            m_invuln = 1.4f;
            audio.playSfx("hurt");
        }

        if (e.hp <= 0.0f) {
            m_score += 100 + e.kind * 50;
            m_kills++;
            m_booms.push_back({ e.x - 16.0f, e.y - 16.0f, 0.0f });
            audio.playSfx("explosion");
            m_enemies.erase(m_enemies.begin() + i);
        } else if (e.x < -40.0f) {
            m_enemies.erase(m_enemies.begin() + i);
        } else {
            ++i;
        }
    }

    // 检查 Boss 击破
    if (m_bossActive && m_bossHp <= 0.0f) {
        m_bossActive = false;
        m_score += 2000 * m_wave;
        m_wave++;
        m_bombs = std::min(3, m_bombs + 1);
        m_hp = std::min(5, m_hp + 1);
        m_booms.push_back({ m_bossX - 16.0f, m_bossY - 16.0f, 0.0f });
        audio.playSfx("explosion2");
        audio.setAutoAdvance(false);
    audio.playBgm("stage_theme");
    }

    // 更新爆炸动画
    for (size_t i = 0; i < m_booms.size(); ) {
        m_booms[i].timer += dt;
        if (m_booms[i].timer >= 0.36f) m_booms.erase(m_booms.begin() + i);
        else ++i;
    }

    if (m_score > m_highScore) {
        m_highScore = m_score;
        res.newHighScore = true;
    }

    if (m_hp <= 0) {
        m_gameOver = true;
        audio.playBgm("better_luck_next_time");
    }

    return res;
}

void MinigameScene::renderTop(AssetLoader& assets, const BitmapFont& font) {
    // 天空渐变底色
    C2D_DrawRectSolid(0, 0, 0.0f, TOP_W, TOP_H, C2D_Color32(0x18, 0x10, 0x34, 0xFF));

    // 原版三层视差卷轴背景 (clouds, trees, trees2)
    auto drawScroll = [&](const char* name, float speed, float y, float z) {
        if (const VTexSprite* sp = assets.getSprite(name, false)) {
            float off = -std::fmod(m_scroll * speed, static_cast<float>(sp->orig_w));
            C2D_DrawImageAt(sp->image, off, y, z, nullptr, 1.0f, 1.0f);
            C2D_DrawImageAt(sp->image, off + sp->orig_w, y, z, nullptr, 1.0f, 1.0f);
        }
    };
    drawScroll("shmup_clouds", 0.35f, 14.0f, 0.05f);
    drawScroll("shmup_trees",  0.75f, 118.0f, 0.10f);
    drawScroll("shmup_trees2", 1.25f, 138.0f, 0.15f);

    if (m_gameOver) {
        if (const VTexSprite* go = assets.getSprite("juliovercn", false)) {
            C2D_DrawImageAt(go->image, 0.0f, 0.0f, 0.80f, nullptr, 1.0f, 1.0f);
        } else {
            C2D_DrawRectSolid(0, 0, 0.80f, TOP_W, TOP_H, C2D_Color32(0x0B, 0x06, 0x16, 0xDD));
            font.drawText(140, 96, 0.85f, COL_RED, "GAME OVER");
        }
        char sc[64];
        std::snprintf(sc, sizeof(sc), "得分：%d  |  最高分：%d", m_score, m_highScore);
        C2D_DrawRectSolid(0, 214, 0.85f, TOP_W, 26, C2D_Color32(0x0B, 0x06, 0x16, 0xE0));
        font.drawText((TOP_W - font.measureWidth(sc)) * 0.5f, 221, 0.90f, COL_GOLD, sc);
        return;
    }

    // 自机 Julianne (无敌闪烁)
    if (m_invuln <= 0.0f || std::fmod(m_invuln, 0.14f) < 0.07f) {
        int pf = static_cast<int>(m_animTime * 10.0f) % 3;
        if (const VTexSprite* pl = assets.getSprite("sprplayer_" + std::to_string(pf), false)) {
            C2D_DrawImageAt(pl->image, m_px, m_py, 0.40f, nullptr, 1.0f, 1.0f);
        }
    }

    // 敌人
    for (const auto& e : m_enemies) {
        const char* sn = (e.kind == 0) ? "sprENEMY" : (e.kind == 1 ? "enemyCHILD2spr" : "enemyCHILD3spr");
        if (const VTexSprite* sp = assets.getSprite(sn, false)) {
            C2D_DrawImageAt(sp->image, e.x, e.y, 0.35f, nullptr, 1.0f, 1.0f);
        }
    }

    // Boss 机体 + 少女核心
    if (m_bossActive) {
        if (const VTexSprite* bs = assets.getSprite("BOSspr", false)) {
            C2D_DrawImageAt(bs->image, m_bossX, m_bossY, 0.36f, nullptr, 1.0f, 1.0f);
        }
        if (const VTexSprite* bg = assets.getSprite("bossgirl", false)) {
            C2D_DrawImageAt(bg->image, m_bossX + 2.0f, m_bossY - 12.0f, 0.38f, nullptr, 1.0f, 1.0f);
        }
        // 顶部 Boss 血条
        float ratio = std::max(0.0f, m_bossHp / m_bossMaxHp);
        C2D_DrawRectSolid(80, 20, 0.65f, 240, 8, C2D_Color32(0x28, 0x10, 0x20, 0xEE));
        C2D_DrawRectSolid(80, 20, 0.68f, 240.0f * ratio, 8, COL_ACCENT);
    }

    // 子弹
    int bf = static_cast<int>(m_animTime * 12.0f) % 2;
    for (const auto& b : m_bullets) {
        std::string sn = b.friendly
            ? ("sprbullet_" + std::to_string(bf))
            : ("BOSSBULLETSPR_" + std::to_string(bf));
        if (const VTexSprite* sp = assets.getSprite(sn, false)) {
            C2D_DrawImageAt(sp->image, b.x, b.y, 0.45f, nullptr, 1.0f, 1.0f);
        }
    }

    // 爆炸
    for (const auto& bm : m_booms) {
        int ef = std::min(3, static_cast<int>(bm.timer / 0.09f));
        if (const VTexSprite* sp = assets.getSprite("sprEXPLOSION_" + std::to_string(ef), false)) {
            C2D_DrawImageAt(sp->image, bm.x, bm.y, 0.50f, nullptr, 1.0f, 1.0f);
        }
    }

    // 顶部复古 HUD
    C2D_DrawRectSolid(0, 0, 0.60f, TOP_W, 16, C2D_Color32(0x0A, 0x06, 0x14, 0xCC));
    char hud[96];
    std::snprintf(hud, sizeof(hud), "MODEL WARRIOR JULIANNE | WAVE %d | SCORE %d", m_wave, m_score);
    font.drawText(6, 2, 0.65f, COL_CYAN, hud);

    if (m_paused) {
        C2D_DrawRectSolid(120, 96, 0.85f, 160, 44, C2D_Color32(0x0C, 0x07, 0x16, 0xEA));
        font.drawText(166, 112, 0.90f, COL_GOLD, "游戏暂停");
    }
}

void MinigameScene::renderBottom(const BitmapFont& font) {
    C2D_DrawRectSolid(0, 0, 0.0f, BOT_W, BOT_H, COL_BG);
    C2D_DrawRectSolid(0, 0, 0.1f, BOT_W, 24, COL_PANEL);
    C2D_DrawRectSolid(0, 23, 0.15f, BOT_W, 2, COL_ACCENT);
    const char* title = "内置卡带小游戏：Model Warrior Julianne";
    font.drawText((BOT_W - font.measureWidth(title)) * 0.5f, 5, 0.2f, COL_CYAN, title);

    // 仪表盘
    C2D_DrawRectSolid(16, 34, 0.1f, 288, 146, COL_PANEL);
    C2D_DrawRectSolid(16, 34, 0.15f, 4, 146, COL_CYAN);

    char s1[64], s2[64], s3[64], s4[64];
    std::snprintf(s1, sizeof(s1), "当前得分：%d", m_score);
    std::snprintf(s2, sizeof(s2), "历史最高：%d", m_highScore);
    std::snprintf(s3, sizeof(s3), "波次：Wave %d   %s", m_wave, m_bossActive ? "[BOSS 战!]" : "");
    std::snprintf(s4, sizeof(s4), "脉冲炸弹：%d 枚", m_bombs);

    font.drawText(28, 44, 0.3f, COL_WHITE, s1);
    font.drawText(28, 64, 0.3f, COL_GOLD, s2);
    font.drawText(28, 84, 0.3f, m_bossActive ? COL_ACCENT : COL_CYAN, s3);

    // 生命值格子
    font.drawText(28, 106, 0.3f, COL_WHITE, "机体耐久：");
    for (int i = 0; i < 5; ++i) {
        C2D_DrawRectSolid(96 + i * 24, 106, 0.3f, 20, 12, (i < m_hp) ? COL_GREEN : C2D_Color32(0x36, 0x26, 0x46, 0xFF));
    }
    font.drawText(28, 128, 0.3f, COL_CYAN, s4);

    // 底部按钮
    C2D_DrawRectSolid(16, 192, 0.2f, 138, 36, C2D_Color32(0x22, 0x5A, 0x7A, 0xFF));
    const char* b1 = m_gameOver ? "再来一局" : (m_paused ? "继续游戏" : "暂停游戏");
    font.drawText(16 + (138 - font.measureWidth(b1)) * 0.5f, 204, 0.35f, COL_WHITE, b1);

    C2D_DrawRectSolid(166, 192, 0.2f, 138, 36, C2D_Color32(0x52, 0x20, 0x34, 0xFF));
    const char* b2 = "退出回公寓";
    font.drawText(166 + (138 - font.measureWidth(b2)) * 0.5f, 204, 0.35f, COL_WHITE, b2);
}

} // namespace vh
