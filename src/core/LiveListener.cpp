#include "LiveListener.h"

#if defined(__linux__)
#include <csignal>
#include <cstdio>
#include <fcntl.h>
#include <spawn.h>
#include <sys/wait.h>
#include <unistd.h>
extern char** environ;
#endif

namespace pc = proyecthor::core;

namespace ProyecThor::Core {

#if defined(__linux__)
static std::string Capture(const char* cmd) {
    std::string out;
    if (FILE* p = popen(cmd, "r")) {
        char buf[512];
        while (std::fgets(buf, sizeof(buf), p)) out += buf;
        pclose(p);
    }
    return out;
}
#endif

std::string LiveListener::CaptureDevice(bool microphone) {
    if (microphone) return "@DEFAULT_SOURCE@";
#if defined(__linux__)
    // El escritorio puede sonar por una salida que no es la predeterminada (ecualizador, etc.).
    const std::string monitor = pc::PickActiveMonitor(
        Capture("LC_ALL=C timeout 2 pactl list sink-inputs 2>/dev/null"),
        Capture("timeout 2 pactl list sinks short 2>/dev/null"));
    if (!monitor.empty()) return monitor;
#endif
    return "@DEFAULT_MONITOR@";
}

bool LiveListener::Start(bool microphone, std::vector<pc::FollowSong> songs, bool keepFrames) {
    Stop();
#if defined(__linux__)
    int fd[2];
    if (pipe2(fd, O_CLOEXEC) != 0) return false;
    posix_spawn_file_actions_t actions;
    posix_spawn_file_actions_init(&actions);
    posix_spawn_file_actions_adddup2(&actions, fd[1], STDOUT_FILENO);
    const std::string device = CaptureDevice(microphone);
    const char* argv[] = { "parec", "-d", device.c_str(), "--rate=16000", "--channels=1", "--format=s16le",
                           "--latency-msec=100", nullptr };
    pid_t pid = -1;
    const int err = posix_spawnp(&pid, "parec", &actions, nullptr, const_cast<char**>(argv), environ);
    posix_spawn_file_actions_destroy(&actions);
    close(fd[1]);
    if (err != 0) { close(fd[0]); return false; }
    m_Pid = pid;
    m_Fd  = fd[0];
    m_Follower.SetSongs(std::move(songs));
    m_State = {};
    m_Frames.clear();
    m_Thread = std::thread([this, keepFrames] { Run(keepFrames); });
    return true;
#else
    (void)microphone; (void)songs; (void)keepFrames;
    return false;
#endif
}

void LiveListener::Run(bool keepFrames) {
#if defined(__linux__)
    pc::ChromaExtractor extractor;
    std::vector<int16_t> samples(1600);
    std::vector<pc::Chroma> frames;
    size_t have = 0;   // bytes del bloque actual
    for (;;) {
        const ssize_t got = read(m_Fd, reinterpret_cast<char*>(samples.data()) + have, samples.size() * 2 - have);
        if (got <= 0) break;   // parec terminó (Stop o sin audio)
        have += static_cast<size_t>(got);
        if (have < samples.size() * 2) continue;
        have = 0;
        frames.clear();
        extractor.Push(samples.data(), samples.size(), frames);
        const pc::FollowState state = m_Follower.Feed(frames);
        std::lock_guard<std::mutex> lk(m_Mutex);
        m_State = state;
        if (keepFrames) m_Frames.insert(m_Frames.end(), frames.begin(), frames.end());
    }
#else
    (void)keepFrames;
#endif
}

void LiveListener::Stop() {
#if defined(__linux__)
    if (m_Pid > 0) kill(m_Pid, SIGTERM);
    if (m_Thread.joinable()) m_Thread.join();
    if (m_Pid > 0) waitpid(m_Pid, nullptr, 0);
    if (m_Fd >= 0) close(m_Fd);
#endif
    m_Pid = -1;
    m_Fd  = -1;
}

pc::FollowState LiveListener::State() const {
    std::lock_guard<std::mutex> lk(m_Mutex);
    return m_State;
}

std::vector<pc::Chroma> LiveListener::TakeFrames() {
    std::lock_guard<std::mutex> lk(m_Mutex);
    std::vector<pc::Chroma> out;
    out.swap(m_Frames);
    return out;
}

} // namespace ProyecThor::Core
