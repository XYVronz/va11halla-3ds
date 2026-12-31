#pragma once

#include "../engine/asset_loader.hpp"
#include "../engine/audio_player.hpp"
#include "../engine/bitmap_font.hpp"
#include "../engine/types.hpp"
#include <3ds.h>
#include <vector>

namespace vh {

struct ShmupResult {
    bool exitToRoom = false;
    bool newHighScore = false;
};

/**
 * 原版隐藏复古横版射击小游戏《Model Warrior Julianne》
 * - 使用 100% 原版像素精灵 (sprplayer / sprbullet / sprENEMY / BOSspr / bossgirl / sprEXPLOSION / juliovercn)
 * - 原版三层视差卷轴背景 (clouds / trees / trees2) + 原版 BGM (stage_theme / base_of_the_titans) + 射击爆炸音效
 * - 60 FPS 流畅弹幕射击：方向键/摇杆移动，A/Y 连射，B 紧急清屏脉冲，下屏显示得分/最高分/血量仪表盘
 */
class MinigameScene {
public:
    void enter(int highScore, AssetLoader& assets, AudioPlayer& audio);

    ShmupResult update(
        float dt,
        u32 kDown,
        u32 kHeld,
        bool touchDown,
        touchPosition touch,
        AudioPlayer& audio
    );

    void renderTop(AssetLoader& assets, const BitmapFont& font);
    void renderBottom(const BitmapFont& font);

    int highScore() const { return m_highScore; }

private:
    struct Bullet { float x, y, vx, vy; bool friendly; int dmg; };
    struct Enemy  { float x, y, vx, vy, hp, timer; int kind; };
    struct Boom   { float x, y, timer; };

    void resetRun(AudioPlayer& audio);
    void spawnEnemy();
    void spawnBoss(AudioPlayer& audio);

    float m_px = 46.0f, m_py = 110.0f;
    int m_hp = 5;
    int m_bombs = 2;
    float m_invuln = 0.0f;
    float m_fireCd = 0.0f;
    float m_animTime = 0.0f;
    float m_scroll = 0.0f;
    float m_spawnTimer = 0.0f;

    int m_score = 0;
    int m_highScore = 0;
    int m_kills = 0;
    int m_wave = 1;
    bool m_paused = false;
    bool m_gameOver = false;
    bool m_victory = false;

    // Boss 状态
    bool m_bossActive = false;
    float m_bossX = 340.0f, m_bossY = 100.0f;
    float m_bossHp = 0.0f, m_bossMaxHp = 120.0f;
    float m_bossTimer = 0.0f;
    float m_bossFireCd = 0.0f;

    std::vector<Bullet> m_bullets;
    std::vector<Enemy>  m_enemies;
    std::vector<Boom>   m_booms;
};

} // namespace vh
