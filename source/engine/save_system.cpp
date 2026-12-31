#include "save_system.hpp"

#include <cstdio>
#include <cstring>
#include <sys/stat.h>

namespace vh {

void SaveSystem::init(const std::string& baseDir) {
    // RomFS 为只读文件系统，存档始终安全写入 SD 卡独立目录并自动逐级创建
    if (baseDir.rfind("romfs:", 0) == 0) {
        mkdir("sdmc:/3ds", 0777);
        m_saveDir = "sdmc:/3ds/va11halla_saves";
    } else {
        m_saveDir = baseDir + "/saves";
    }
    mkdir(m_saveDir.c_str(), 0777);
}

std::string SaveSystem::slotPath(int slot) const {
    return m_saveDir + "/slot" + std::to_string(slot) + ".sav";
}

bool SaveSystem::save(int slot, const SaveData& data) const {
    if (slot < 0 || slot >= SLOT_COUNT) return false;
    mkdir(m_saveDir.c_str(), 0777);
    FILE* f = std::fopen(slotPath(slot).c_str(), "wb");
    if (!f) return false;
    size_t written = std::fwrite(&data, sizeof(SaveData), 1, f);
    std::fclose(f);
    return written == 1;
}

bool SaveSystem::load(int slot, SaveData& out) const {
    if (slot < 0 || slot >= SLOT_COUNT) return false;
    FILE* f = std::fopen(slotPath(slot).c_str(), "rb");
    if (!f) return false;
    SaveData tmp{};
    size_t rd = std::fread(&tmp, sizeof(SaveData), 1, f);
    std::fclose(f);
    if (rd != 1) return false;
    if (std::memcmp(tmp.magic, "VH3S", 4) != 0 || tmp.version != 3) return false;
    out = tmp;
    return true;
}

bool SaveSystem::exists(int slot) const {
    SaveData tmp{};
    return load(slot, tmp);
}

std::string SaveSystem::getSlotSummary(int slot) const {
    SaveData d{};
    if (!load(slot, d)) return "空档位";
    if (d.summary[0] != '\0') return std::string(d.summary);
    char buf[96];
    int mon = static_cast<int>(d.money);
    unsigned int pcVal = static_cast<unsigned int>(d.pc);
    if (d.day == 0) std::snprintf(buf, sizeof(buf), "教程关 | $%d | 行%u", mon, pcVal);
    else if (d.day <= 19) std::snprintf(buf, sizeof(buf), "Day %u | $%d | %s", d.day, mon, d.inRoom ? "公寓" : "酒吧");
    else std::snprintf(buf, sizeof(buf), "番外/自由 | $%d", mon);
    return std::string(buf);
}

} // namespace vh
