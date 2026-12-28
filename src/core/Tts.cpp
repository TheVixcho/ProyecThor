#include "Tts.h"

#include <algorithm>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <system_error>
#include <vector>

#ifdef _WIN32
#include <windows.h>
#else
#include <csignal>
#include <spawn.h>
#include <sys/wait.h>
#include <unistd.h>
extern char** environ;
#endif

namespace ProyecThor::Tts {
namespace fs = std::filesystem;

std::string Speaker::FindEngine() {
#ifdef _WIN32
    const char* names[] = { "espeak-ng.exe" };
    const char sep = ';';
    std::vector<std::string> dirs = { "C:\\Program Files\\eSpeak NG", "C:\\Program Files (x86)\\eSpeak NG" };
#else
    const char* names[] = { "espeak-ng", "espeak" };
    const char sep = ':';
    std::vector<std::string> dirs = { "/usr/bin", "/usr/local/bin", "/opt/homebrew/bin", "/app/bin" };
#endif
    if (const char* path = std::getenv("PATH")) {
        std::string all = path;
        for (size_t a = 0; a <= all.size();) {
            size_t b = all.find(sep, a);
            if (b == std::string::npos) b = all.size();
            if (b > a) dirs.push_back(all.substr(a, b - a));
            a = b + 1;
        }
    }
    std::error_code ec;
    for (const auto& d : dirs)
        for (const char* n : names) {
            const fs::path p = fs::path(d) / n;
            if (fs::is_regular_file(p, ec)) return p.string();
        }
    return {};
}

bool Speaker::Speak(const std::string& text, const Options& opt) {
    Stop();
    const std::string exe = FindEngine();
    if (exe.empty() || text.empty()) return false;

    std::error_code ec;
    const fs::path tmp = fs::temp_directory_path(ec) /
#ifdef _WIN32
        ("proyecthor-tts-" + std::to_string(GetCurrentProcessId()) + ".txt");
#else
        ("proyecthor-tts-" + std::to_string(getpid()) + ".txt");
#endif
    {
        std::ofstream out(tmp, std::ios::binary | std::ios::trunc);
        if (!out) return false;
        out << text;
    }
    m_TextFile = tmp.string();

    // El código de idioma viene de una lista fija; aun así se filtra.
    std::string voice;
    for (char c : opt.language)
        if ((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '-') voice += c;
    if (voice.empty()) voice = "es";
    if (opt.female) voice += "+f3";

    const std::string wpm = std::to_string(std::clamp(opt.wpm, 80, 320));
    const std::string pitch = std::to_string(std::clamp(opt.pitch, 0, 99));

#ifdef _WIN32
    std::wstring cmd = L"\"" + fs::path(exe).wstring() + L"\" -v " + std::wstring(voice.begin(), voice.end()) +
                       L" -s " + std::wstring(wpm.begin(), wpm.end()) + L" -p " +
                       std::wstring(pitch.begin(), pitch.end()) + L" -b 1 -f \"" + tmp.wstring() + L"\"";
    STARTUPINFOW si{};
    si.cb = sizeof(si);
    PROCESS_INFORMATION pi{};
    if (!CreateProcessW(nullptr, cmd.data(), nullptr, nullptr, FALSE, CREATE_NO_WINDOW, nullptr, nullptr, &si, &pi))
        return false;
    CloseHandle(pi.hThread);
    m_Process = pi.hProcess;
#else
    std::vector<std::string> args = { exe, "-v", voice, "-s", wpm, "-p", pitch, "-b", "1", "-f", m_TextFile };
    std::vector<char*> argv;
    for (auto& a : args) argv.push_back(a.data());
    argv.push_back(nullptr);
    pid_t pid = -1;
    if (posix_spawn(&pid, exe.c_str(), nullptr, nullptr, argv.data(), environ) != 0) return false;
    m_Pid = pid;
#endif
    return true;
}

bool Speaker::IsSpeaking() {
#ifdef _WIN32
    if (!m_Process) return false;
    if (WaitForSingleObject(static_cast<HANDLE>(m_Process), 0) == WAIT_TIMEOUT) return true;
    CloseHandle(static_cast<HANDLE>(m_Process));
    m_Process = nullptr;
#else
    if (m_Pid <= 0) return false;
    if (waitpid(static_cast<pid_t>(m_Pid), nullptr, WNOHANG) == 0) return true;
    m_Pid = -1;
#endif
    return false;
}

void Speaker::Stop() {
#ifdef _WIN32
    if (m_Process) {
        TerminateProcess(static_cast<HANDLE>(m_Process), 0);
        CloseHandle(static_cast<HANDLE>(m_Process));
        m_Process = nullptr;
    }
#else
    if (m_Pid > 0) {
        kill(static_cast<pid_t>(m_Pid), SIGTERM);
        waitpid(static_cast<pid_t>(m_Pid), nullptr, 0);
        m_Pid = -1;
    }
#endif
    if (!m_TextFile.empty()) {
        std::error_code ec;
        fs::remove(m_TextFile, ec);
        m_TextFile.clear();
    }
}

} // namespace ProyecThor::Tts
