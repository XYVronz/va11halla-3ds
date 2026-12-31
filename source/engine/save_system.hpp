#pragma once

#include <cstdint>
#include <string>

namespace vh {

struct SaveData {
    char magic[4] = {'V', 'H', '3', 'S'};
    uint16_t version = 3;
    uint16_t day = 0;
    uint32_t pc = 0;
    int32_t money = 200;
    int32_t servedCount = 0;
    int32_t bgmIndex = 0;
    uint32_t ownedItems = 0;      // 16 件房间家具位图
    uint16_t inRoom = 0;          // 1=公寓, 0=酒吧
    uint16_t perfectDays = 0;     // 零失误天数
    uint32_t storyFlags = 0;      // 跨天多结局解锁位图 (StoryFlag)
    int32_t drunkServed = 0;      // 累计高酒精 (Karmotrine>=6) 上酒次数
    int32_t shmupHighScore = 0;   // Model Warrior Julianne 最高分
    char summary[96] = {0};
};

class SaveSystem {
public:
    static constexpr int SLOT_AUTO = 0;
    static constexpr int SLOT_COUNT = 4;

    void init(const std::string& baseDir);
    bool save(int slot, const SaveData& data) const;
    bool load(int slot, SaveData& out) const;
    bool exists(int slot) const;
    std::string getSlotSummary(int slot) const;

private:
    std::string slotPath(int slot) const;
    std::string m_saveDir;
};

} // namespace vh
