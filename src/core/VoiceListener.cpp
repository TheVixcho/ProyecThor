#include "VoiceListener.h"

#if defined(__linux__) || defined(_WIN32)
#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <deque>
#include <filesystem>
#include <fstream>
#include <future>
#include <mutex>
#include <thread>
#include <vector>

#ifdef _WIN32
#include <windows.h>
#include <audioclient.h>
#include <mmdeviceapi.h>
#include <mmreg.h>
#else
#include <csignal>
#include <fcntl.h>
#include <spawn.h>
#include <sys/wait.h>
#include <unistd.h>

extern char** environ;
#endif
#endif

namespace ProyecThor::Core {

#if defined(__linux__) || defined(_WIN32)
namespace {
namespace fs = std::filesystem;
constexpr size_t kRate   = 16000;
constexpr size_t kWindow = kRate * 12;   // lo que se transcribe
constexpr size_t kFirst  = kRate * 5;    // mínimo para el primer intento
constexpr size_t kHop    = kRate * 2;    // audio nuevo antes de repetir

long long SteadyMs() {
    return std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now().time_since_epoch()).count();
}

fs::path FromUtf8(const std::string& s) { return fs::path(std::u8string(s.begin(), s.end())); }
std::string ToUtf8(const fs::path& p) { const auto u = p.u8string(); return std::string(u.begin(), u.end()); }

bool WriteWav(const fs::path& path, const std::vector<int16_t>& pcm) {
    std::ofstream out(path, std::ios::binary | std::ios::trunc);
    const auto le = [&out](uint32_t v, int bytes) { for (int i = 0; i < bytes; ++i) out.put(static_cast<char>(v >> (8 * i))); };
    const auto size = static_cast<uint32_t>(pcm.size() * 2);
    out << "RIFF"; le(36 + size, 4); out << "WAVEfmt "; le(16, 4); le(1, 2); le(1, 2);
    le(kRate, 4); le(kRate * 2, 4); le(2, 2); le(16, 2); out << "data"; le(size, 4);
    for (int16_t v : pcm) le(static_cast<uint16_t>(v), 2);
    return static_cast<bool>(out);
}

#ifdef _WIN32
std::wstring Wide(const std::string& s) { return FromUtf8(s).wstring(); }

// Lo que escribe whisper-cli, sin abrir ventana de consola (40 s como mucho).
std::string RunEngine(const std::string& engine, const std::string& model, const std::string& language,
                      const fs::path& wav) {
    SECURITY_ATTRIBUTES sa = { sizeof(sa), nullptr, TRUE };
    HANDLE readEnd = nullptr, writeEnd = nullptr;
    if (!CreatePipe(&readEnd, &writeEnd, &sa, 1 << 16)) return {};
    SetHandleInformation(readEnd, HANDLE_FLAG_INHERIT, 0);
    std::wstring cmd = L"\"" + Wide(engine) + L"\" -m \"" + Wide(model) + L"\" -l " + Wide(language)
                     + L" -nt -np -mc 0 -f \"" + wav.wstring() + L"\"";
    STARTUPINFOW si = {};
    si.cb = sizeof(si);
    si.dwFlags = STARTF_USESTDHANDLES;
    si.hStdOutput = writeEnd;
    PROCESS_INFORMATION pi = {};
    const BOOL ok = CreateProcessW(nullptr, cmd.data(), nullptr, nullptr, TRUE, CREATE_NO_WINDOW,
                                   nullptr, nullptr, &si, &pi);
    CloseHandle(writeEnd);
    std::string text;
    if (ok) {
        const long long limit = SteadyMs() + 40000;
        for (;;) {
            DWORD ready = 0;
            if (!PeekNamedPipe(readEnd, nullptr, 0, nullptr, &ready, nullptr)) break;   // terminó
            if (ready) {
                char buf[1024];
                DWORD got = 0;
                if (!ReadFile(readEnd, buf, sizeof(buf), &got, nullptr) || !got) break;
                text.append(buf, got);
            } else if (SteadyMs() > limit) {
                TerminateProcess(pi.hProcess, 1);
                break;
            } else {
                Sleep(50);
            }
        }
        CloseHandle(pi.hThread);
        CloseHandle(pi.hProcess);
    }
    CloseHandle(readEnd);
    return text;
}
#else
std::string Quote(const std::string& s) {
    std::string out = "'";
    for (char c : s) if (c == '\'') out += "'\\''"; else out += c;
    return out + "'";
}

std::string RunEngine(const std::string& engine, const std::string& model, const std::string& language,
                      const fs::path& wav) {
    // El motor descargado trae sus bibliotecas al lado.
    const fs::path dir = FromUtf8(engine).parent_path();
    const std::string libs = dir.empty() ? std::string() : "LD_LIBRARY_PATH=" + Quote(dir.string()) + " ";
    const std::string cmd = libs + "timeout 40 " + Quote(engine) + " -m " + Quote(model) + " -l " + Quote(language)
                          + " -nt -np -mc 0 -f " + Quote(wav.string()) + " 2>/dev/null";
    std::string text;
    if (FILE* p = popen(cmd.c_str(), "r")) {
        char out[1024];
        for (size_t n; (n = std::fread(out, 1, sizeof(out), p)) > 0;) text.append(out, n);
        pclose(p);
    }
    return text;
}
#endif
} // namespace

struct VoiceListener::State {
    std::mutex          mutex;
    std::deque<int16_t> ring;
    uint64_t            total = 0;
    long long           lastMs = 0;
    std::atomic<bool>   stop { false };
    std::thread         reader;
#ifndef _WIN32
    pid_t               pid = -1;
    int                 fd = -1;
#endif

    void Push(const int16_t* samples, size_t count) {
        std::lock_guard<std::mutex> lock(mutex);
        ring.insert(ring.end(), samples, samples + count);
        while (ring.size() > kWindow) ring.pop_front();
        total += count;
        lastMs = SteadyMs();
    }
};

bool VoiceListener::CaptureAvailable() {
#ifdef _WIN32
    return true;
#else
    return std::system("command -v parec >/dev/null 2>&1") == 0;
#endif
}

std::string VoiceListener::FindEngine(const std::string& dir) {
#ifdef _WIN32
    const fs::path name = L"whisper-cli.exe";
#else
    const fs::path name = "whisper-cli";
#endif
    std::error_code ec;
    for (fs::recursive_directory_iterator it(FromUtf8(dir), ec), end; !ec && it != end; it.increment(ec))
        if (it->path().filename() == name) return ToUtf8(it->path());
#ifndef _WIN32
    if (std::system("command -v whisper-cli >/dev/null 2>&1") == 0) return "whisper-cli";
#endif
    return {};
}

namespace {
#ifdef _WIN32
// Lo que suena por la salida predeterminada (loopback), ya en 16 kHz mono.
template <class S> void CaptureLoopback(S& state, std::promise<bool> started) {
    const HRESULT com = CoInitializeEx(nullptr, COINIT_MULTITHREADED);
    IMMDeviceEnumerator* devices = nullptr;
    IMMDevice* device = nullptr;
    IAudioClient* client = nullptr;
    IAudioCaptureClient* capture = nullptr;
    WAVEFORMATEX format = {};
    format.wFormatTag = WAVE_FORMAT_PCM;
    format.nChannels = 1;
    format.nSamplesPerSec = kRate;
    format.wBitsPerSample = 16;
    format.nBlockAlign = 2;
    format.nAvgBytesPerSec = kRate * 2;
    const DWORD flags = AUDCLNT_STREAMFLAGS_LOOPBACK | 0x80000000u /* AUTOCONVERTPCM */
                      | 0x08000000u /* SRC_DEFAULT_QUALITY */;
    const bool ok =
        SUCCEEDED(CoCreateInstance(__uuidof(MMDeviceEnumerator), nullptr, CLSCTX_ALL, __uuidof(IMMDeviceEnumerator),
                                   reinterpret_cast<void**>(&devices)))
        && SUCCEEDED(devices->GetDefaultAudioEndpoint(eRender, eConsole, &device))
        && SUCCEEDED(device->Activate(__uuidof(IAudioClient), CLSCTX_ALL, nullptr, reinterpret_cast<void**>(&client)))
        && SUCCEEDED(client->Initialize(AUDCLNT_SHAREMODE_SHARED, flags, 10000000, 0, &format, nullptr))
        && SUCCEEDED(client->GetService(__uuidof(IAudioCaptureClient), reinterpret_cast<void**>(&capture)))
        && SUCCEEDED(client->Start());
    started.set_value(ok);
    while (ok && !state.stop) {
        Sleep(50);
        UINT32 packet = 0;
        while (SUCCEEDED(capture->GetNextPacketSize(&packet)) && packet > 0) {
            BYTE* data = nullptr;
            UINT32 frames = 0;
            DWORD status = 0;
            if (FAILED(capture->GetBuffer(&data, &frames, &status, nullptr, nullptr))) break;
            if (status & AUDCLNT_BUFFERFLAGS_SILENT) {
                const std::vector<int16_t> silence(frames, 0);
                state.Push(silence.data(), frames);
            } else {
                state.Push(reinterpret_cast<const int16_t*>(data), frames);
            }
            capture->ReleaseBuffer(frames);
        }
    }
    if (ok) client->Stop();
    if (capture) capture->Release();
    if (client) client->Release();
    if (device) device->Release();
    if (devices) devices->Release();
    if (SUCCEEDED(com)) CoUninitialize();
}
#endif
} // namespace

bool VoiceListener::Start(const std::string& engine, const std::string& device, const std::string& modelPath,
                          const std::string& language, Heard onHeard) {
    Stop();
    auto state = std::make_shared<State>();
    State* raw = state.get();   // Stop() espera a este hilo antes de soltar el estado
#ifdef _WIN32
    (void)device;
    std::promise<bool> started;
    auto ready = started.get_future();
    state->reader = std::thread([raw](std::promise<bool> p) { CaptureLoopback(*raw, std::move(p)); },
                                std::move(started));
    if (!ready.get()) { state->reader.join(); return false; }
#else
    int fd[2];
    if (pipe2(fd, O_CLOEXEC) != 0) return false;
    posix_spawn_file_actions_t actions;
    posix_spawn_file_actions_init(&actions);
    posix_spawn_file_actions_adddup2(&actions, fd[1], STDOUT_FILENO);
    const char* argv[] = { "parec", "-d", device.c_str(), "--raw", "--rate=16000", "--channels=1", "--format=s16le",
                           "--latency-msec=200", nullptr };
    pid_t pid = -1;
    const int err = posix_spawnp(&pid, "parec", &actions, nullptr, const_cast<char**>(argv), environ);
    posix_spawn_file_actions_destroy(&actions);
    close(fd[1]);
    if (err != 0) { close(fd[0]); return false; }
    state->pid = pid;
    state->fd = fd[0];
    state->reader = std::thread([raw] {
        std::vector<int16_t> buf(1600);
        size_t have = 0;
        for (;;) {
            const ssize_t got = read(raw->fd, reinterpret_cast<char*>(buf.data()) + have, buf.size() * 2 - have);
            if (got <= 0) break;
            have += static_cast<size_t>(got);
            raw->Push(buf.data(), have / 2);
            if (have & 1) reinterpret_cast<char*>(buf.data())[0] = reinterpret_cast<char*>(buf.data())[have - 1];
            have &= 1;
        }
    });
#endif
    m_State = state;

    // Suelto: whisper tarda segundos y detener la escucha no debe esperarlo.
    std::thread([state, engine, modelPath, language, onHeard = std::move(onHeard)] {
        std::error_code ec;
        const fs::path wav = fs::temp_directory_path(ec) / ("proyecthor-voz-" + std::to_string(SteadyMs()) + ".wav");
        uint64_t done = 0;
        while (!state->stop) {
            std::this_thread::sleep_for(std::chrono::milliseconds(200));
            std::vector<int16_t> pcm;
            long long endMs = 0;
            {
                std::lock_guard<std::mutex> lock(state->mutex);
                if (state->ring.size() < kFirst || state->total - done < kHop) continue;
                pcm.assign(state->ring.begin(), state->ring.end());
                done = state->total;
                endMs = state->lastMs;
            }
            double sum = 0;
            for (int16_t v : pcm) sum += static_cast<double>(v) * v;
            if (sum / static_cast<double>(pcm.size()) < 100.0 * 100.0) continue;   // silencio
            if (!WriteWav(wav, pcm)) continue;
            std::string text = RunEngine(engine, modelPath, language, wav);
            fs::remove(wav, ec);
            if (!state->stop && !text.empty()) onHeard(std::move(text), endMs);
        }
    }).detach();
    return true;
}

void VoiceListener::Stop() {
    if (!m_State) return;
    m_State->stop = true;
#ifndef _WIN32
    if (m_State->pid > 0) kill(m_State->pid, SIGTERM);
#endif
    if (m_State->reader.joinable()) m_State->reader.join();
#ifndef _WIN32
    if (m_State->fd >= 0) close(m_State->fd);
    if (m_State->pid > 0) waitpid(m_State->pid, nullptr, 0);
#endif
    m_State.reset();
}
#else
struct VoiceListener::State {};
bool VoiceListener::CaptureAvailable() { return false; }
std::string VoiceListener::FindEngine(const std::string&) { return {}; }
bool VoiceListener::Start(const std::string&, const std::string&, const std::string&, const std::string&, Heard) { return false; }
void VoiceListener::Stop() {}
#endif

} // namespace ProyecThor::Core
