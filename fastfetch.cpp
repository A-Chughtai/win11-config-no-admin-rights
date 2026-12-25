// Build: g++ -O2 -static -o fastfetch.exe fastfetch.cpp

#include <windows.h>
#include <tlhelp32.h>

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <iomanip>
#include <iostream>
#include <sstream>
#include <string>
#include <vector>

// ---------------------------------------------------------------- colors ---

// These are the terminal's own colors, so the output always matches its theme
// (Gruvbox, Catppuccin, ...). 30-37 are normal, 90-97 are the bright versions.
enum Color {
    DARK_RED = 31, DARK_GREEN, DARK_YELLOW, DARK_BLUE,
    GRAY = 90, RED, GREEN, YELLOW, BLUE, PURPLE, AQUA, WHITE
};

const Color FRAME = GRAY;

bool useColor = false;
bool useIcons = true;  // needs a Nerd Font; turn off with --no-icons

std::string paint(const std::string& text, Color c) {
    if (!useColor)
        return text;
    return "\x1b[" + std::to_string(c) + "m" + text + "\x1b[0m";
}

std::string repeat(const std::string& s, int count) {
    std::string out;
    for (int i = 0; i < count; ++i)
        out += s;
    return out;
}

void removeAll(std::string& text, const std::string& what) {
    for (size_t at; (at = text.find(what)) != std::string::npos;)
        text.erase(at, what.size());
}

// ----------------------------------------------------------- system info ---

std::string getUsername() {
    char buffer[256];
    DWORD size = sizeof(buffer);

    if (GetUserNameA(buffer, &size))
        return buffer;

    return "Unknown";
}

std::string getHostname() {
    char buffer[256];
    DWORD size = sizeof(buffer);

    if (GetComputerNameA(buffer, &size))
        return buffer;

    return "Unknown";
}

// Reads a string from HKEY_LOCAL_MACHINE, or returns "" if it isn't there.
std::string readRegistry(const char* key, const char* value) {
    char buffer[256] = "";
    DWORD size = sizeof(buffer);

    if (RegGetValueA(HKEY_LOCAL_MACHINE, key, value, RRF_RT_REG_SZ,
                     NULL, buffer, &size) != ERROR_SUCCESS)
        return "";

    return buffer;
}

std::string getOS() {
    const char* key = "SOFTWARE\\Microsoft\\Windows NT\\CurrentVersion";
    std::string name = readRegistry(key, "ProductName");
    const std::string version = readRegistry(key, "DisplayVersion");
    const std::string build = readRegistry(key, "CurrentBuildNumber");

    if (name.empty())
        return "Windows";

    // Windows 11 still calls itself "Windows 10" here; the build number doesn't.
    if (name.rfind("Windows 10", 0) == 0 && std::atoi(build.c_str()) >= 22000)
        name.replace(0, 10, "Windows 11");

    return version.empty() ? name : name + " " + version;
}

std::string getKernel() {
    const char* key = "SOFTWARE\\Microsoft\\Windows NT\\CurrentVersion";
    DWORD revision = 0, size = sizeof(revision);
    RegGetValueA(HKEY_LOCAL_MACHINE, key, "UBR", RRF_RT_REG_DWORD, NULL, &revision, &size);

    return "NT 10.0." + readRegistry(key, "CurrentBuildNumber")
         + "." + std::to_string(revision);
}

std::string getCPU() {
    std::string name = readRegistry(
        "HARDWARE\\DESCRIPTION\\System\\CentralProcessor\\0",
        "ProcessorNameString"
    );

    // "11th Gen Intel(R) Core(TM) i5-1135G7 @ 2.40GHz" -> "Intel Core i5-1135G7 @ 2.40GHz"
    removeAll(name, "(R)");
    removeAll(name, "(TM)");
    const size_t gen = name.find(" Gen ");
    if (gen != std::string::npos && gen <= 4)
        name.erase(0, gen + 5);

    // Some CPUs pad their name with trailing spaces.
    name.erase(name.find_last_not_of(' ') + 1);
    return name.empty() ? "Unknown" : name;
}

std::vector<std::string> getGPUs() {
    std::vector<std::string> gpus;
    DISPLAY_DEVICEA device;
    device.cb = sizeof(device);

    // Each GPU is listed once per display output, so skip the repeats.
    for (DWORD i = 0; EnumDisplayDevicesA(NULL, i, &device, 0); ++i) {
        std::string name = device.DeviceString;
        removeAll(name, "(R)");
        removeAll(name, "(TM)");
        const bool isVirtual = device.StateFlags & DISPLAY_DEVICE_MIRRORING_DRIVER;
        if (!isVirtual && std::find(gpus.begin(), gpus.end(), name) == gpus.end())
            gpus.push_back(name);
    }
    return gpus;
}

const double GB = 1024.0 * 1024.0 * 1024.0;

struct Usage {
    std::string name;
    double usedGB = 0;
    double totalGB = 0;

    int percent() const {
        return totalGB > 0 ? static_cast<int>(100 * usedGB / totalGB + 0.5) : 0;
    }
};

Usage getRAM() {
    MEMORYSTATUSEX info;
    info.dwLength = sizeof(info);

    Usage ram;
    ram.name = "memory";
    if (GlobalMemoryStatusEx(&info)) {
        ram.totalGB = info.ullTotalPhys / GB;
        ram.usedGB = (info.ullTotalPhys - info.ullAvailPhys) / GB;
    }
    return ram;
}

// Every internal drive (USB sticks and network drives are left out).
std::vector<Usage> getDisks() {
    std::vector<Usage> disks;
    const DWORD drives = GetLogicalDrives();

    for (int i = 0; i < 26; ++i) {
        if (!(drives & (1u << i)))
            continue;

        const std::string letter = std::string(1, static_cast<char>('A' + i)) + ":";
        const std::string root = letter + "\\";
        ULARGE_INTEGER total, free;
        if (GetDriveTypeA(root.c_str()) != DRIVE_FIXED
            || !GetDiskFreeSpaceExA(root.c_str(), NULL, &total, &free))
            continue;

        Usage disk;
        disk.name = "disk " + letter;
        disk.totalGB = total.QuadPart / GB;
        disk.usedGB = (total.QuadPart - free.QuadPart) / GB;
        disks.push_back(disk);
    }
    return disks;
}

struct Battery {
    bool present = false;
    bool charging = false;
    int percent = 0;
    std::string status;
};

Battery getBattery() {
    const BYTE UNKNOWN = 255, NO_BATTERY = 128, CHARGING = 8;
    SYSTEM_POWER_STATUS power;
    Battery battery;

    if (!GetSystemPowerStatus(&power) || power.BatteryFlag == UNKNOWN
        || (power.BatteryFlag & NO_BATTERY) || power.BatteryLifePercent == UNKNOWN)
        return battery;

    battery.present = true;
    battery.percent = power.BatteryLifePercent;

    if (power.BatteryFlag & CHARGING) {
        battery.charging = true;
        battery.status = "charging";
    } else if (power.ACLineStatus == 1) {
        battery.status = "plugged in";
    } else if (power.BatteryLifeTime != static_cast<DWORD>(-1)) {
        const DWORD minutes = power.BatteryLifeTime / 60;
        battery.status = std::to_string(minutes / 60) + "h "
                       + std::to_string(minutes % 60) + "m left";
    } else {
        battery.status = "on battery";
    }
    return battery;
}

std::string getUptime() {
    ULONGLONG minutes = GetTickCount64() / 60000;
    ULONGLONG days = minutes / (24 * 60);

    std::stringstream ss;
    if (days > 0)
        ss << days << "d ";
    ss << (minutes / 60) % 24 << "h " << minutes % 60 << "m";
    return ss.str();
}

std::string getArchitecture() {
    SYSTEM_INFO si;
    GetNativeSystemInfo(&si);

    switch (si.wProcessorArchitecture) {
        case PROCESSOR_ARCHITECTURE_AMD64: return "x64";
        case PROCESSOR_ARCHITECTURE_INTEL: return "x86";
        case PROCESSOR_ARCHITECTURE_ARM64: return "ARM64";
        default:                           return "Unknown";
    }
}

// The programs that led to this one, closest first, as lowercase exe names.
std::vector<std::string> getAncestors() {
    std::vector<std::string> names;
    HANDLE snapshot = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (snapshot == INVALID_HANDLE_VALUE)
        return names;

    std::vector<PROCESSENTRY32> processes;
    PROCESSENTRY32 entry;
    entry.dwSize = sizeof(entry);
    for (BOOL ok = Process32First(snapshot, &entry); ok; ok = Process32Next(snapshot, &entry))
        processes.push_back(entry);
    CloseHandle(snapshot);

    const auto find = [&](DWORD pid) {
        return std::find_if(processes.begin(), processes.end(),
            [&](const PROCESSENTRY32& p) { return p.th32ProcessID == pid; });
    };

    // Windows reuses process ids, so cap the walk in case the chain loops.
    auto process = find(GetCurrentProcessId());
    for (int depth = 0; depth < 16 && process != processes.end(); ++depth) {
        process = find(process->th32ParentProcessID);
        if (process == processes.end())
            break;
        std::string name = process->szExeFile;
        CharLowerA(&name[0]);
        names.push_back(name);
    }
    return names;
}

std::string getShell(const std::vector<std::string>& ancestors) {
    const std::vector<std::pair<std::string, std::string>> SHELLS = {
        {"powershell.exe", "Windows PowerShell"},
        {"pwsh.exe",       "PowerShell"},
        {"cmd.exe",        "Command Prompt"},
        {"bash.exe",       "Bash"},
        {"zsh.exe",        "Zsh"},
        {"fish.exe",       "Fish"},
        {"sh.exe",         "sh"},
        {"nu.exe",         "Nushell"},
    };

    for (const std::string& exe : ancestors)
        for (const auto& shell : SHELLS)
            if (exe == shell.first)
                return shell.second;
    return "Unknown";
}

std::string getTerminal(const std::vector<std::string>& ancestors) {
    // Matched by the start of the name: "alacritty-v0.17.0-portable.exe" counts.
    const std::vector<std::pair<std::string, std::string>> TERMINALS = {
        {"alacritty",       "Alacritty"},
        {"wezterm",         "WezTerm"},
        {"windowsterminal", "Windows Terminal"},
        {"code.exe",        "VS Code"},
        {"mintty",          "Mintty"},
    };

    std::string name;
    for (const std::string& exe : ancestors)
        for (const auto& terminal : TERMINALS)
            if (name.empty() && exe.rfind(terminal.first, 0) == 0)
                name = terminal.second;

    // Inside psmux the chain stops at its server, but these are still passed on.
    if (name.empty()) {
        if (std::getenv("ALACRITTY_LOG"))      name = "Alacritty";
        else if (std::getenv("WEZTERM_PANE"))  name = "WezTerm";
        else if (std::getenv("WT_SESSION"))    name = "Windows Terminal";
        else                                   name = "Unknown";
    }
    return std::getenv("PSMUX_SESSION") ? name + " + psmux" : name;
}

// ------------------------------------------------------------------ logo ---

const int LOGO_WIDTH = 24;
const int LOGO_HEIGHT = 13;

// The waving Windows flag, drawn with braille characters. Each character is a
// grid of 2x4 dots, which gives a 48x52 canvas to draw on.
std::vector<std::string> buildLogo() {
    const double PI = 3.14159265358979;
    const int DOTS_X = LOGO_WIDTH * 2;
    const double WAVE = 3.5;     // how far the flag ripples up and down
    const double LEAN = 0.12;    // how far it leans to the right
    const double PANE_W = 19.5, PANE_H = 19.5, GAP = 2.5;
    const Color LIGHT[2][2] = {{RED, GREEN}, {BLUE, YELLOW}};
    const Color DARK[2][2] = {{DARK_RED, DARK_GREEN}, {DARK_BLUE, DARK_YELLOW}};

    // Which pane a dot belongs to: 0-3, or -1 for the background.
    const auto paneAt = [&](int x, int y) {
        const double u = x - (LOGO_HEIGHT * 4 - y) * LEAN;
        const double v = y - WAVE - 1.1 + WAVE * std::sin(2 * PI * x / DOTS_X);
        const int column = u >= PANE_W + GAP, row = v >= PANE_H + GAP;
        const double px = u - column * (PANE_W + GAP), py = v - row * (PANE_H + GAP);
        const bool inside = px >= 0 && px < PANE_W && py >= 0 && py < PANE_H;
        return inside ? row * 2 + column : -1;
    };

    // Braille numbers its dots in this order.
    const int BITS[4][2] = {{0x01, 0x08}, {0x02, 0x10}, {0x04, 0x20}, {0x40, 0x80}};

    std::vector<std::string> lines;
    for (int row = 0; row < LOGO_HEIGHT; ++row) {
        std::string line;
        for (int col = 0; col < LOGO_WIDTH; ++col) {
            int bits = 0, count[4] = {0, 0, 0, 0};
            for (int dy = 0; dy < 4; ++dy)
                for (int dx = 0; dx < 2; ++dx) {
                    const int pane = paneAt(col * 2 + dx, row * 4 + dy);
                    if (pane >= 0) {
                        bits |= BITS[dy][dx];
                        ++count[pane];
                    }
                }

            if (bits == 0) {
                line += ' ';
                continue;
            }

            // U+2800 + bits, encoded as UTF-8.
            const std::string dots = {
                '\xE2', static_cast<char>(0xA0 | (bits >> 6)),
                static_cast<char>(0x80 | (bits & 0x3F))
            };
            // The part of the ripple that faces away from the light is darker.
            const bool shadow = std::cos(2 * PI * (col + 0.5) / LOGO_WIDTH) < -0.35;
            const int pane = static_cast<int>(std::max_element(count, count + 4) - count);
            line += paint(dots, (shadow ? DARK : LIGHT)[pane / 2][pane % 2]);
        }
        lines.push_back(line);
    }
    return lines;
}

// ------------------------------------------------------------------ info ---

const int LABEL_WIDTH = 8;

std::string border(const std::string& left, const std::string& right) {
    return paint(left + repeat("─", LABEL_WIDTH + (useIcons ? 5 : 2)) + right, FRAME);
}

// One line: a boxed icon and label, then the value outside the box.
std::string row(const std::string& icon, const std::string& label, Color c,
                const std::string& value) {
    std::string padded = label;
    padded.resize(std::max<size_t>(LABEL_WIDTH, label.size()), ' ');

    return paint("│", FRAME) + ' '
         + paint((useIcons ? icon + "  " : "") + padded, c)
         + ' ' + paint("│", FRAME) + "  " + value;
}

std::string bar(int percent, Color c) {
    const int WIDTH = 10;
    const int filled = std::min(WIDTH, (percent * WIDTH + 50) / 100);

    std::stringstream number;
    number << std::setw(4) << percent << '%';
    return paint(repeat("━", filled), c)
         + paint(repeat("─", WIDTH - filled), GRAY)
         + paint(number.str(), c);
}

std::string usageBar(const Usage& usage) {
    const int percent = usage.percent();
    std::stringstream out;
    out << bar(percent, percent < 60 ? GREEN : percent < 85 ? YELLOW : RED)
        << std::fixed << std::setprecision(1)
        << "  " << usage.usedGB << " / " << usage.totalGB << " GB";
    return out.str();
}

std::string batteryIcon(const Battery& battery) {
    if (battery.charging)     return "\uF0E7";  // lightning bolt
    if (battery.percent > 87) return "\uF240";  // full ... empty
    if (battery.percent > 62) return "\uF241";
    if (battery.percent > 37) return "\uF242";
    if (battery.percent > 12) return "\uF243";
    return "\uF244";
}

std::string palette() {
    std::string out;
    for (Color c : {RED, YELLOW, GREEN, AQUA, BLUE, PURPLE, WHITE, GRAY})
        out += paint("●", c) + "  ";
    return out;
}

std::vector<std::string> buildInfo() {
    const std::vector<std::string> ancestors = getAncestors();

    std::vector<std::string> lines = {
        border("╭", "╮"),
        row("\uF007",     "user",     AQUA,   getUsername()),
        row("\uF109",     "host",     GREEN,  getHostname()),
        row("\uF17A",     "os",       YELLOW, getOS() + " " + getArchitecture()),
        row("\uF013",     "kernel",   RED,    getKernel()),
        row("\uF489",     "shell",    PURPLE, getShell(ancestors)),
        row("\uF120",     "terminal", BLUE,   getTerminal(ancestors)),
        row("\uF017",     "uptime",   AQUA,   getUptime()),
        border("├", "┤"),
        row("\uF4BC",     "cpu",      GREEN,  getCPU()),
    };

    for (const std::string& gpu : getGPUs())
        lines.push_back(row("\U000F08AE", "gpu", YELLOW, gpu));

    lines.push_back(row("\uEFC5", "memory", RED, usageBar(getRAM())));
    for (const Usage& disk : getDisks())
        lines.push_back(row("\uF0A0", disk.name, PURPLE, usageBar(disk)));

    const Battery battery = getBattery();
    if (battery.present) {
        const int percent = battery.percent;
        const Color c = percent > 40 ? GREEN : percent > 15 ? YELLOW : RED;
        lines.push_back(row(batteryIcon(battery), "battery", BLUE,
                            bar(percent, c) + "  " + battery.status));
    }

    if (useColor) {
        lines.push_back(border("├", "┤"));
        lines.push_back(row("\uE22B", "colors", WHITE, palette()));
    }
    lines.push_back(border("╰", "╯"));
    return lines;
}

// How many columns a line takes up, ignoring color codes.
int visibleWidth(const std::string& line) {
    int width = 0;
    bool inEscape = false;
    for (unsigned char c : line) {
        if (c == '\x1b')
            inEscape = true;
        else if (inEscape)
            inEscape = c != 'm';
        else if ((c & 0xC0) != 0x80)  // count each UTF-8 character once
            ++width;
    }
    return width;
}

// ------------------------------------------------------------------ main ---

int main(int argc, char** argv) {
    for (int i = 1; i < argc; ++i)
        if (std::string(argv[i]) == "--no-icons")
            useIcons = false;

    const UINT oldCodePage = GetConsoleOutputCP();
    SetConsoleOutputCP(CP_UTF8);

    // Colors are only used on a real terminal, so piping to a file stays clean.
    HANDLE out = GetStdHandle(STD_OUTPUT_HANDLE);
    DWORD oldMode = 0;
    const bool isConsole = GetConsoleMode(out, &oldMode);
    if (isConsole && !std::getenv("NO_COLOR"))
        useColor = SetConsoleMode(out, oldMode | ENABLE_PROCESSED_OUTPUT
                                               | ENABLE_VIRTUAL_TERMINAL_PROCESSING);

    const std::vector<std::string> logo = buildLogo();
    const std::vector<std::string> info = buildInfo();

    // Hide the logo when the window is too narrow to fit it beside the text.
    CONSOLE_SCREEN_BUFFER_INFO screen;
    bool showLogo = true;
    if (isConsole && GetConsoleScreenBufferInfo(out, &screen)) {
        int needed = 0;
        for (const std::string& line : info)
            needed = std::max(needed, 2 + LOGO_WIDTH + 2 + visibleWidth(line));
        showLogo = screen.srWindow.Right - screen.srWindow.Left + 1 > needed;
    }

    // Center the logo vertically against the text.
    const int height = static_cast<int>(std::max(logo.size(), info.size()));
    const int logoTop = (height - static_cast<int>(logo.size())) / 2;

    std::cout << '\n';
    for (int i = 0; i < height; ++i) {
        const int logoRow = i - logoTop;
        const bool onLogo = logoRow >= 0 && logoRow < static_cast<int>(logo.size());

        std::cout << "  ";
        if (showLogo)
            std::cout << (onLogo ? logo[logoRow] : std::string(LOGO_WIDTH, ' ')) << "  ";
        if (i < static_cast<int>(info.size()))
            std::cout << info[i];
        std::cout << '\n';
    }
    std::cout << '\n' << std::flush;

    // Leave the terminal the way we found it.
    if (isConsole)
        SetConsoleMode(out, oldMode);
    SetConsoleOutputCP(oldCodePage);

    return 0;
}
