#include <3ds.h>
#include <citro2d.h>
#include <cstdio>

#include "engine/asset_loader.hpp"
#include "engine/audio_player.hpp"
#include "engine/bitmap_font.hpp"
#include "engine/save_system.hpp"
#include "scene/bar_scene.hpp"
#include "scene/minigame_scene.hpp"
#include "scene/room_scene.hpp"
#include "scene/title_scene.hpp"

int main(int argc, char* argv[]) {
    (void)argc;
    (void)argv;

    romfsInit();
    gfxInitDefault();
    C3D_Init(C3D_DEFAULT_CMDBUF_SIZE);
    C2D_Init(C2D_DEFAULT_MAX_OBJECTS);
    C2D_Prepare();

    C3D_RenderTarget* topTarget = C2D_CreateScreenTarget(GFX_TOP, GFX_LEFT);
    C3D_RenderTarget* botTarget = C2D_CreateScreenTarget(GFX_BOTTOM, GFX_LEFT);

    vh::AssetLoader assets;
    bool assetsOk = assets.init();

    vh::BitmapFont font;
    bool fontOk = assetsOk && font.load(assets.resolvePath("font/cn12.vfont"));

    vh::SaveSystem saves;
    vh::AudioPlayer audio;
    if (assetsOk) {
        saves.init(assets.baseDir());
        audio.init(assets.baseDir());
    }

    if (!assetsOk || !fontOk) {
        C2D_Fini();
        C3D_Fini();
        consoleInit(GFX_TOP, nullptr);
        std::printf("========================================\n");
        std::printf("  VA-11 Hall-A 3DS (Ultimate Edition)\n");
        std::printf("========================================\n\n");
        std::printf("[ERROR] Assets not found!\n\n");
        std::printf("Please copy sd_card_ready/3ds/va11halla\n");
        std::printf("to sdmc:/3ds/va11halla/ on your SD card.\n\n");
        std::printf("Press START to exit.\n");

        while (aptMainLoop()) {
            hidScanInput();
            if (hidKeysDown() & KEY_START) break;
            gfxFlushBuffers();
            gfxSwapBuffers();
            gspWaitForVBlank();
        }

        audio.shutdown();
        assets.shutdown();
        gfxExit();
        romfsExit();
        return 0;
    }

    vh::TitleScene    titleScene;
    vh::RoomScene     roomScene;
    vh::BarScene      barScene;
    vh::MinigameScene minigameScene;

    roomScene.initData(assets.baseDir());
    barScene.init(assets);

    // 全局玩家进度状态
    vh::AppState state = vh::AppState::TITLE;
    int currentDay = 1;
    int money = 200;
    int servedCount = 0;
    uint32_t ownedItems = 0;
    int perfectDays = 0;
    uint32_t storyFlags = 0;
    int drunkServed = 0;
    int shmupHigh = 0;

    bool isFirstDayNewGame = false; // 标记 12月13日新游戏首次上班先热身 tutorial.txt 再无缝衔接到 script1.txt

    titleScene.enter(assets, audio, true);

    u64 prevTick = svcGetSystemTick();
    constexpr double TICKS_PER_SEC = 268123480.0;

    while (aptMainLoop()) {
        u64 nowTick = svcGetSystemTick();
        float dt = static_cast<float>(static_cast<double>(nowTick - prevTick) / TICKS_PER_SEC);
        prevTick = nowTick;
        if (dt > 0.1f) dt = 0.1f;

        hidScanInput();
        u32 kDown = hidKeysDown();
        u32 kHeld = hidKeysHeld();
        if (kDown & KEY_START) break;

        touchPosition touch{};
        hidTouchRead(&touch);
        bool touchDown = (kDown & KEY_TOUCH) != 0;
        bool touchHeld = (kHeld & KEY_TOUCH) != 0;

        if (state == vh::AppState::TITLE) {
            vh::TitleAction ta = titleScene.update(dt, kDown, touchDown, touch, saves, assets, audio);
            if (ta.requestExit) {
                break;
            }
            if (ta.loadSlot) {
                vh::SaveData d{};
                if (saves.load(ta.slotIndex, d)) {
                    currentDay  = d.day;
                    money       = d.money;
                    servedCount = d.servedCount;
                    ownedItems  = d.ownedItems;
                    perfectDays = d.perfectDays;
                    storyFlags  = d.storyFlags;
                    drunkServed = d.drunkServed;
                    shmupHigh   = d.shmupHighScore;
                    if (d.inRoom && currentDay >= vh::DAY_MIN_MAIN && currentDay <= vh::DAY_MAX_MAIN) {
                        state = vh::AppState::ROOM;
                        roomScene.enter(currentDay, assets, audio);
                    } else {
                        bool dist = roomScene.isJillDistracted(currentDay, ownedItems);
                        state = vh::AppState::BAR;
                        barScene.startScenario(currentDay, d.pc, money, servedCount, ownedItems, perfectDays,
                                               storyFlags, drunkServed, shmupHigh, dist, assets, audio, false);
                        audio.playTrackIndex(d.bgmIndex);
                    }
                }
            } else if (ta.startNewGame) {
                // 1:1 原版新游戏开局顺序：
                // Anna 梦境序幕 (ROOM[13] anna_scene) -> 惊醒进入 12月13日 Jill 公寓 -> 去酒吧上班 (tutorial.txt -> script1.txt)
                currentDay  = 1;
                money       = 0;
                servedCount = 0;
                ownedItems  = 0;
                perfectDays = 0;
                storyFlags  = 0;
                drunkServed = 0;
                isFirstDayNewGame = true;
                state = vh::AppState::BAR;
                barScene.startScenario(vh::DAY_ANNA_INTRO, 0, money, servedCount, ownedItems, perfectDays,
                                       storyFlags, drunkServed, shmupHigh, false, assets, audio, true);
            } else if (ta.openRoomDay) {
                vh::SaveData d{};
                if (saves.load(vh::SaveSystem::SLOT_AUTO, d)) {
                    money       = d.money;
                    servedCount = d.servedCount;
                    ownedItems  = d.ownedItems;
                    perfectDays = d.perfectDays;
                    storyFlags  = d.storyFlags;
                    drunkServed = d.drunkServed;
                    shmupHigh   = d.shmupHighScore;
                    currentDay  = (d.day >= vh::DAY_MIN_MAIN && d.day <= vh::DAY_MAX_MAIN) ? d.day : 1;
                } else {
                    currentDay = 1;
                    money = 200;
                }
                state = vh::AppState::ROOM;
                roomScene.enter(currentDay, assets, audio);
            } else if (ta.openScenario) {
                state = vh::AppState::BAR;
                barScene.startScenario(ta.scenarioDay, 0, money, servedCount, ownedItems, perfectDays,
                                       storyFlags, drunkServed, shmupHigh, false, assets, audio, true);
            } else if (ta.openMinigame) {
                state = vh::AppState::MINIGAME;
                minigameScene.enter(shmupHigh, assets, audio);
            }
        } else if (state == vh::AppState::ROOM) {
            vh::RoomAction ra = roomScene.update(dt, kDown, kHeld, touchDown, touchHeld, touch, money, ownedItems, saves, assets, audio);
            if (ra.boughtItem) {
                barScene.setMoney(money);
                barScene.setOwnedItems(ownedItems);
                barScene.setStoryFlags(storyFlags);
                barScene.setDrunkServed(drunkServed);
                barScene.setShmupHigh(shmupHigh);
                barScene.doSave(vh::SaveSystem::SLOT_AUTO, true, currentDay, audio, saves, false);
            }
            if (ra.requestSave) {
                barScene.setMoney(money);
                barScene.setOwnedItems(ownedItems);
                barScene.setStoryFlags(storyFlags);
                barScene.setDrunkServed(drunkServed);
                barScene.setShmupHigh(shmupHigh);
                barScene.doSave(ra.saveSlot, true, currentDay, audio, saves, false);
                roomScene.showToast("已保存至档位 " + std::to_string(ra.saveSlot), 1.6f);
            } else if (ra.requestLoad) {
                vh::SaveData d{};
                if (saves.load(ra.saveSlot, d)) {
                    currentDay  = d.day;
                    money       = d.money;
                    servedCount = d.servedCount;
                    ownedItems  = d.ownedItems;
                    perfectDays = d.perfectDays;
                    storyFlags  = d.storyFlags;
                    drunkServed = d.drunkServed;
                    shmupHigh   = d.shmupHighScore;
                    isFirstDayNewGame = false;
                    if (d.inRoom && currentDay >= vh::DAY_MIN_MAIN && currentDay <= vh::DAY_MAX_MAIN) {
                        roomScene.enter(currentDay, assets, audio);
                        roomScene.showToast("读取成功！", 1.6f);
                    } else {
                        bool dist = roomScene.isJillDistracted(currentDay, ownedItems);
                        state = vh::AppState::BAR;
                        barScene.startScenario(currentDay, d.pc, money, servedCount, ownedItems, perfectDays,
                                               storyFlags, drunkServed, shmupHigh, dist, assets, audio, false);
                        audio.playTrackIndex(d.bgmIndex);
                    }
                }
            } else if (ra.launchShmup) {
                state = vh::AppState::MINIGAME;
                minigameScene.enter(shmupHigh, assets, audio);
            } else if (ra.goToWork) {
                bool dist = roomScene.isJillDistracted(currentDay, ownedItems);
                int startSc = (currentDay == 1 && isFirstDayNewGame) ? vh::DAY_TUTORIAL : currentDay;
                isFirstDayNewGame = false;
                state = vh::AppState::BAR;
                barScene.startScenario(startSc, 0, money, servedCount, ownedItems, perfectDays,
                                       storyFlags, drunkServed, shmupHigh, dist, assets, audio, true);
                barScene.doSave(vh::SaveSystem::SLOT_AUTO, false, startSc, audio, saves, false);
            } else if (ra.backToTitle) {
                state = vh::AppState::TITLE;
                titleScene.enter(assets, audio, false);
            }
        } else if (state == vh::AppState::MINIGAME) {
            vh::ShmupResult sr = minigameScene.update(dt, kDown, kHeld, touchDown, touch, audio);
            if (sr.newHighScore) {
                shmupHigh = minigameScene.highScore();
            }
            if (sr.exitToRoom) {
                barScene.setShmupHigh(shmupHigh);
                barScene.doSave(vh::SaveSystem::SLOT_AUTO, true, currentDay, audio, saves, false);
                state = vh::AppState::ROOM;
                roomScene.enter(currentDay, assets, audio);
            }
        } else if (state == vh::AppState::BAR) {
            vh::BarResult br = barScene.update(dt, kDown, touchDown, touch, assets, audio, saves);
            money       = barScene.money();
            servedCount = barScene.servedCount();
            ownedItems  = barScene.ownedItems();
            perfectDays = barScene.perfectDays();
            storyFlags  = barScene.storyFlags();
            drunkServed = barScene.drunkServed();
            shmupHigh   = barScene.shmupHigh();

            if (br.goRoom) {
                currentDay = br.nextRoomDay;
                state = vh::AppState::ROOM;
                roomScene.enter(currentDay, assets, audio);
            } else if (br.goTitle) {
                state = vh::AppState::TITLE;
                titleScene.enter(assets, audio, false);
            }
        }

        audio.update();

        C3D_FrameBegin(C3D_FRAME_SYNCDRAW);

        C2D_TargetClear(topTarget, C2D_Color32(0x0B, 0x07, 0x14, 0xFF));
        C2D_SceneBegin(topTarget);
        if (state == vh::AppState::TITLE)         titleScene.renderTop(assets, font);
        else if (state == vh::AppState::ROOM)     roomScene.renderTop(assets, font, currentDay, money, ownedItems);
        else if (state == vh::AppState::MINIGAME) minigameScene.renderTop(assets, font);
        else                                      barScene.renderTop(assets, font, audio);

        C2D_TargetClear(botTarget, C2D_Color32(0x14, 0x0E, 0x20, 0xFF));
        C2D_SceneBegin(botTarget);
        if (state == vh::AppState::TITLE)         titleScene.renderBottom(assets, font, saves, audio);
        else if (state == vh::AppState::ROOM)     roomScene.renderBottom(assets, font, saves, currentDay, money, ownedItems, shmupHigh);
        else if (state == vh::AppState::MINIGAME) minigameScene.renderBottom(font);
        else                                      barScene.renderBottom(assets, font, audio, saves);

        C3D_FrameEnd(0);
    }

    audio.shutdown();
    font.unload();
    assets.shutdown();
    C2D_Fini();
    C3D_Fini();
    gfxExit();
    romfsExit();
    return 0;
}
