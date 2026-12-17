#include "../cpufreq-common.h"

#include <iostream>
#include <string>
#include <unistd.h>

namespace
{
void PrintUsage()
{
    std::cerr << "usage: sysbro-cpufreq-helper status\n"
              << "       sysbro-cpufreq-helper set-cores full|medium|saving\n"
              << "       sysbro-cpufreq-helper set-turbo on|off\n"
              << "       sysbro-cpufreq-helper restore\n";
}
} // namespace

int main(int argc, char **argv)
{
    using namespace Cpufreq;

    if (argc < 2) {
        PrintUsage();
        return 2;
    }

    const std::string command = argv[1];

    if (command == "status") {
        bool enabled = false;
        std::cout << "mode=" << modeToString(readSavedMode()) << "\n"
                  << "turbo_saved=" << (readSavedTurbo() ? "on" : "off") << "\n"
                  << "turbo_supported=" << (turboSupported() ? "yes" : "no") << "\n"
                  << "turbo_current="
                  << (!turboSupported() ? "unavailable" :
                      (readTurboEnabled(enabled) ? (enabled ? "on" : "off") : "unknown"))
                  << "\n"
                  << "cores_total=" << totalCpuCount() << "\n"
                  << "cores_online=" << onlineCpuCount() << "\n";
        return 0;
    }

    if (::geteuid() != 0) {
        std::cerr << "此操作需要 root 权限\n";
        return 1;
    }

    if (command == "set-cores" && argc == 3) {
        CoreMode mode = CoreMode::Full;
        if (!parseMode(argv[2], mode)) {
            std::cerr << "无效的 CPU 核心档位: " << argv[2] << "\n";
            return 2;
        }
        if (!writeSavedMode(mode)) {
            std::cerr << "无法保存 CPU 核心档位\n";
            return 1;
        }
        const int changed = applyCoreMode(mode);
        if (changed < 0) {
            std::cerr << "未找到 CPU sysfs 接口\n";
            return 1;
        }
        std::cout << "OK " << changed << "\n";
        return 0;
    }

    if (command == "set-turbo" && argc == 3) {
        const std::string value = argv[2];
        bool enabled = false;
        if (value == "on") {
            enabled = true;
        } else if (value == "off") {
            enabled = false;
        } else {
            std::cerr << "无效的睿频设置: " << value << "\n";
            return 2;
        }
        if (!writeSavedTurbo(enabled)) {
            std::cerr << "无法保存睿频设置\n";
            return 1;
        }
        if (!setTurboEnabled(enabled)) {
            std::cerr << "无法写入睿频接口（内核可能不支持）\n";
            return 1;
        }
        std::cout << "OK\n";
        return 0;
    }

    if (command == "restore" && argc == 2) {
        std::string message;
        if (!applySavedState(&message)) {
            std::cerr << message << "\n";
            return 1;
        }
        std::cout << message << "\n";
        return 0;
    }

    PrintUsage();
    return 2;
}
