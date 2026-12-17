#ifndef CPUFREQ_COMMON_H
#define CPUFREQ_COMMON_H

#include <string>

namespace Cpufreq {

constexpr char kHelperPath[] = "/usr/lib/gxde-system-assistant/sysbro-cpufreq-helper";
constexpr char kStateDir[] = "/var/lib/gxde-system-assistant/cpufreq";

enum class CoreMode {
    Full,
    Medium,
    Saving,
};

bool parseMode(const std::string &text, CoreMode &mode);
std::string modeToString(CoreMode mode);

int totalCpuCount();
int onlineCpuCount();
int coreCountForMode(CoreMode mode, int total);

CoreMode readSavedMode();
bool writeSavedMode(CoreMode mode);
bool readSavedTurbo();
bool writeSavedTurbo(bool enabled);

bool turboSupported();
bool readTurboEnabled(bool &enabled);
bool setTurboEnabled(bool enabled);

int applyCoreMode(CoreMode mode);
bool applySavedState(std::string *message = nullptr);

} // namespace Cpufreq

#endif // CPUFREQ_COMMON_H
