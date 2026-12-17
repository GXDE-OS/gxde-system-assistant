#include "cpufreq-common.h"

#include <algorithm>
#include <cctype>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>

#include <sys/stat.h>

namespace fs = std::filesystem;

namespace
{
constexpr char kCpuRoot[] = "/sys/devices/system/cpu";

struct TurboPath
{
    fs::path path;
    bool enabledIsOne;
};

std::string trim(const std::string &text)
{
    const auto first = text.find_first_not_of(" \t\r\n");
    if (first == std::string::npos) {
        return {};
    }
    const auto last = text.find_last_not_of(" \t\r\n");
    return text.substr(first, last - first + 1);
}

std::string readText(const fs::path &path)
{
    std::ifstream stream(path);
    if (!stream) {
        return {};
    }
    std::ostringstream content;
    content << stream.rdbuf();
    return trim(content.str());
}

bool writeText(const fs::path &path, const std::string &value)
{
    std::ofstream stream(path, std::ios::trunc);
    if (!stream) {
        return false;
    }
    stream << value << '\n';
    return stream.good();
}

bool readInt(const fs::path &path, int &value)
{
    const std::string text = readText(path);
    if (text.empty()) {
        return false;
    }
    try {
        std::size_t parsed = 0;
        const int result = std::stoi(text, &parsed);
        if (parsed != text.size()) {
            return false;
        }
        value = result;
        return true;
    } catch (...) {
        return false;
    }
}

std::vector<int> cpuIds()
{
    std::vector<int> ids;
    std::error_code error;
    const fs::path root(kCpuRoot);
    if (!fs::exists(root, error)) {
        return ids;
    }
    for (fs::directory_iterator it(root, error), end; it != end && !error;
         it.increment(error)) {
        const std::string name = it->path().filename().string();
        if (name.compare(0, 3, "cpu") != 0) {
            continue;
        }
        const std::string index = name.substr(3);
        if (index.empty() ||
            !std::all_of(index.begin(), index.end(), [](unsigned char c) {
                return std::isdigit(c) != 0;
            })) {
            continue;
        }
        try {
            ids.push_back(std::stoi(index));
        } catch (...) {
            // Ignore entries that are not real CPU indexes.
        }
    }
    std::sort(ids.begin(), ids.end());
    return ids;
}

std::vector<int> parseCpuList(const std::string &text)
{
    std::vector<int> ids;
    std::string item;
    std::istringstream stream(text);
    while (std::getline(stream, item, ',')) {
        item = trim(item);
        if (item.empty()) {
            continue;
        }
        const auto dash = item.find('-');
        try {
            if (dash != std::string::npos) {
                const int first = std::stoi(item.substr(0, dash));
                const int last = std::stoi(item.substr(dash + 1));
                if (last >= first) {
                    for (int id = first; id <= last; ++id) {
                        ids.push_back(id);
                    }
                }
            } else {
                ids.push_back(std::stoi(item));
            }
        } catch (...) {
            // Ignore malformed ranges.
        }
    }
    std::sort(ids.begin(), ids.end());
    ids.erase(std::unique(ids.begin(), ids.end()), ids.end());
    return ids;
}

bool ensureStateDir()
{
    std::error_code error;
    const fs::path dir(Cpufreq::kStateDir);
    if (!fs::exists(dir, error) && !fs::create_directories(dir, error)) {
        return false;
    }
    ::chmod(dir.c_str(), 0755);
    return true;
}

bool writeStateFile(const char *name, const std::string &value)
{
    if (!ensureStateDir()) {
        return false;
    }
    const fs::path target = fs::path(Cpufreq::kStateDir) / name;
    const fs::path temporary = target.string() + ".tmp";
    if (!writeText(temporary, value)) {
        return false;
    }
    std::error_code error;
    fs::rename(temporary, target, error);
    if (error) {
        fs::remove(temporary, error);
        return false;
    }
    ::chmod(target.c_str(), 0644);
    return true;
}

void addTurboPath(std::vector<TurboPath> &paths, const fs::path &path,
                  bool enabledIsOne)
{
    std::error_code error;
    if (fs::exists(path, error) && !fs::is_directory(path, error)) {
        paths.push_back({path, enabledIsOne});
    }
}

std::vector<TurboPath> turboPaths()
{
    std::vector<TurboPath> paths;
    const fs::path root(kCpuRoot);
    addTurboPath(paths, root / "intel_pstate" / "no_turbo", false);
    addTurboPath(paths, root / "cpufreq" / "boost", true);
    addTurboPath(paths, root / "amd_pstate" / "boost", true);

    std::error_code error;
    const fs::path cpufreqDir = root / "cpufreq";
    if (fs::exists(cpufreqDir, error)) {
        for (fs::directory_iterator it(cpufreqDir, error), end;
             it != end && !error; it.increment(error)) {
            const std::string name = it->path().filename().string();
            if (name.compare(0, 6, "policy") == 0) {
                addTurboPath(paths, it->path() / "boost", true);
            }
        }
    }
    return paths;
}
} // namespace

namespace Cpufreq
{
bool parseMode(const std::string &text, CoreMode &mode)
{
    if (text == "full") {
        mode = CoreMode::Full;
    } else if (text == "medium") {
        mode = CoreMode::Medium;
    } else if (text == "saving") {
        mode = CoreMode::Saving;
    } else {
        return false;
    }
    return true;
}

std::string modeToString(CoreMode mode)
{
    switch (mode) {
    case CoreMode::Medium:
        return "medium";
    case CoreMode::Saving:
        return "saving";
    case CoreMode::Full:
    default:
        return "full";
    }
}

int totalCpuCount()
{
    return static_cast<int>(cpuIds().size());
}

int onlineCpuCount()
{
    const std::vector<int> ids = parseCpuList(readText(fs::path(kCpuRoot) / "online"));
    if (!ids.empty()) {
        return static_cast<int>(ids.size());
    }

    int count = 0;
    for (const int id : cpuIds()) {
        int online = 0;
        if (readInt(fs::path(kCpuRoot) / ("cpu" + std::to_string(id)) / "online",
                    online) &&
            online == 1) {
            ++count;
        }
    }
    return count > 0 ? count : totalCpuCount();
}

int coreCountForMode(CoreMode mode, int total)
{
    if (total <= 0) {
        return 0;
    }
    if (mode == CoreMode::Full) {
        return total;
    }
    const int saving = std::max(1, total / 2);
    if (mode == CoreMode::Saving) {
        return saving;
    }
    return saving + (total - saving) / 2;
}

CoreMode readSavedMode()
{
    CoreMode mode = CoreMode::Full;
    parseMode(readText(fs::path(kStateDir) / "mode"), mode);
    return mode;
}

bool writeSavedMode(CoreMode mode)
{
    return writeStateFile("mode", modeToString(mode));
}

bool readSavedTurbo()
{
    const std::string value = readText(fs::path(kStateDir) / "turbo");
    return value != "0";
}

bool writeSavedTurbo(bool enabled)
{
    return writeStateFile("turbo", enabled ? "1" : "0");
}

bool turboSupported()
{
    return !turboPaths().empty();
}

bool readTurboEnabled(bool &enabled)
{
    for (const TurboPath &item : turboPaths()) {
        int value = 0;
        if (!readInt(item.path, value) || (value != 0 && value != 1)) {
            continue;
        }
        enabled = item.enabledIsOne ? value == 1 : value == 0;
        return true;
    }
    return false;
}

bool setTurboEnabled(bool enabled)
{
    bool written = false;
    for (const TurboPath &item : turboPaths()) {
        const int raw = item.enabledIsOne ? (enabled ? 1 : 0) : (enabled ? 0 : 1);
        if (writeText(item.path, std::to_string(raw))) {
            written = true;
        }
    }
    return written;
}

int applyCoreMode(CoreMode mode)
{
    const std::vector<int> ids = cpuIds();
    if (ids.empty()) {
        return -1;
    }
    const int keep = coreCountForMode(mode, static_cast<int>(ids.size()));
    int changed = 0;
    for (const int id : ids) {
        const fs::path online =
            fs::path(kCpuRoot) / ("cpu" + std::to_string(id)) / "online";
        int current = 0;
        if (!fs::exists(online) || !readInt(online, current)) {
            continue;
        }
        const int desired = id < keep ? 1 : 0;
        if (current != desired && writeText(online, std::to_string(desired))) {
            ++changed;
        }
    }
    return changed;
}

bool applySavedState(std::string *message)
{
    const CoreMode mode = readSavedMode();
    const bool turbo = readSavedTurbo();
    const int changed = applyCoreMode(mode);
    const bool turboOk = turboSupported() ? setTurboEnabled(turbo) : true;

    if (message) {
        std::ostringstream text;
        text << "restored mode=" << modeToString(mode) << ", cores_changed=" << changed
             << ", turbo=" << (turbo ? "on" : "off")
             << ", turbo_applied=" << (turboOk ? "yes" : "no");
        *message = text.str();
    }
    return changed >= 0 && turboOk;
}
} // namespace Cpufreq
