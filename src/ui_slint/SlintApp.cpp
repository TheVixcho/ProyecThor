#include "UiStrings.h"   // Tr()
#include "SlintApp.h"
#include "core/domain/SongBlocks.h"
#include "domain/ScreenSettings.h"
#include "AppPaths.h"
#include "BibleXmlIO.h"
#include "BibleEdits.h"
#include "OSCSender.h"
#include "Version.h"
#include "stb_image.h"
#include "stb_image_resize2.h"
#include "stb_image_write.h"
#include "ui/framework/PatchNotesData.h"

#include <nlohmann/json.hpp>

#include <algorithm>
#include <set>
#include <cctype>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <unordered_set>
#include <cstring>
#include <ctime>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <limits>
#include <random>
#include <sstream>
#include <thread>
#include <condition_variable>
#include <deque>
#include <mutex>

#ifdef _WIN32
#include <windows.h>
#include <commdlg.h>
#include <objbase.h>
#include <shellapi.h>
#include <psapi.h>
#pragma comment(lib, "comdlg32.lib")
#pragma comment(lib, "ole32.lib")
#elif defined(__APPLE__)
#include <mach/mach.h>
#include <sys/resource.h>
#include <sys/sysctl.h>
#include <unistd.h>
#else
#include <unistd.h>
#endif

namespace fs = std::filesystem;

namespace ProyecThor::SlintUI {

namespace pcore = proyecthor::core;

static std::string SongSectionLabel(const std::string& rawLine);

namespace {
// Categoría de la UI de la cola (0 letras/música, 3 Biblia, 4 documentos) → categoría del dominio.
pcore::QueueCategory LibraryCategoryFromUi(int cat) {
    return cat == 3 ? pcore::QueueCategory::Bible
         : cat == 4 ? pcore::QueueCategory::Documents
                    : pcore::QueueCategory::Songs;
}
// Primer ítem de una categoría con esa ruta (nullptr si no está): para avisos de "ya estaba".
const pcore::QueueItem* FindQueueItemByPath(const pcore::ServiceQueue& q, pcore::QueueCategory c,
                                            const std::string& path) {
    for (const auto& it : q.items()) if (it.category == c && it.path == path) return &it;
    return nullptr;
}
} // namespace

namespace {

// Total de RAM física del sistema en GB (redondeado hacia abajo). 0 si no se
// puede determinar. Se usa para auto-detectar hardware modesto: un Pentium
// Gold reporta 4 hilos (hardware_concurrency no lo marca como gama baja), pero
// suele venir con 8 GB o menos, así que la RAM es el mejor indicador.
unsigned long long SystemRamGb() {
#ifdef _WIN32
    MEMORYSTATUSEX ms = {};
    ms.dwLength = sizeof(ms);
    if (GlobalMemoryStatusEx(&ms))
        return ms.ullTotalPhys / (1024ULL * 1024 * 1024);
    return 0;
#elif defined(__APPLE__)
    int64_t mem = 0;
    size_t len = sizeof(mem);
    int mib[2] = { CTL_HW, HW_MEMSIZE };
    if (sysctl(mib, 2, &mem, &len, nullptr, 0) == 0 && mem > 0)
        return static_cast<unsigned long long>(mem) / (1024ULL * 1024 * 1024);
    return 0;
#else
    std::ifstream meminfo("/proc/meminfo");
    std::string key;
    unsigned long long kb = 0;
    while (meminfo >> key) {
        if (key == "MemTotal:") { meminfo >> kb; break; }
        meminfo.ignore(std::numeric_limits<std::streamsize>::max(), '\n');
    }
    return kb / (1024ULL * 1024);
#endif
}

// PROYECTHOR_PERF=1: tiempo desde que arrancó el proceso y memoria residente (Linux).
bool PerfEnabled() {
    static const bool on = [] { const char* p = std::getenv("PROYECTHOR_PERF"); return p && *p == '1'; }();
    return on;
}
void PerfLog(const char* what) {
    if (!PerfEnabled()) return;
#ifdef __linux__
    double up = 0; unsigned long long startTicks = 0;
    if (FILE* f = std::fopen("/proc/uptime", "r")) { if (std::fscanf(f, "%lf", &up) != 1) up = 0; std::fclose(f); }
    if (FILE* f = std::fopen("/proc/self/stat", "r")) {
        char buf[2048]; size_t n = std::fread(buf, 1, sizeof(buf) - 1, f); buf[n] = 0; std::fclose(f);
        if (const char* p = std::strrchr(buf, ')')) {
            int field = 2;
            for (const char* q = p + 1; *q; ++q) if (*q == ' ' && ++field == 22) { startTicks = std::strtoull(q + 1, nullptr, 10); break; }
        }
    }
    long rssKb = 0;
    if (FILE* f = std::fopen("/proc/self/status", "r")) {
        char line[256];
        while (std::fgets(line, sizeof(line), f)) if (std::strncmp(line, "VmRSS:", 6) == 0) { rssKb = std::atol(line + 6); break; }
        std::fclose(f);
    }
    std::fprintf(stderr, "[perf] %s: %.3fs desde el arranque, RSS=%ld MB\n", what,
                 up - static_cast<double>(startTicks) / static_cast<double>(sysconf(_SC_CLK_TCK)), rssKb / 1024);
#else
    std::fprintf(stderr, "[perf] %s\n", what);
#endif
}

// Heurística de gama baja: 2 o menos núcleos lógicos, o 8 GB de RAM o menos.
// Cubre el caso Pentium Gold (4 hilos pero 8 GB) que el chequeo de solo
// núcleos dejaba pasar.
bool IsLowEndHardware() {
    if (std::thread::hardware_concurrency() <= 2)
        return true;
    const unsigned long long ramGb = SystemRamGb();
    return ramGb != 0 && ramGb <= 8;
}

std::string PathToUtf8(const fs::path& p) {
#ifdef _WIN32
    const std::wstring w = p.wstring();
    if (w.empty()) return {};
    int len = WideCharToMultiByte(CP_UTF8, 0, w.data(), static_cast<int>(w.size()), nullptr, 0, nullptr, nullptr);
    if (len <= 0) return {};
    std::string out(static_cast<size_t>(len), '\0');
    WideCharToMultiByte(CP_UTF8, 0, w.data(), static_cast<int>(w.size()), out.data(), len, nullptr, nullptr);
    return out;
#else
    return p.string();
#endif
}

fs::path Utf8ToFsPath(const std::string& u8) {
    if (u8.empty()) return {};
#ifdef _WIN32
    int len = MultiByteToWideChar(CP_UTF8, 0, u8.data(), static_cast<int>(u8.size()), nullptr, 0);
    if (len <= 0) return fs::path(u8);
    std::wstring w(static_cast<size_t>(len), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, u8.data(), static_cast<int>(u8.size()), w.data(), len);
    return fs::path(w);
#else
    return fs::path(u8);
#endif
}

#ifdef _WIN32
std::string WinWideToUtf8(const wchar_t* w, int wLen = -1) {
    if (!w) return {};
    int len = WideCharToMultiByte(CP_UTF8, 0, w, wLen, nullptr, 0, nullptr, nullptr);
    if (len <= 0) return {};
    std::string out(static_cast<size_t>(len), '\0');
    WideCharToMultiByte(CP_UTF8, 0, w, wLen, out.data(), len, nullptr, nullptr);
    if (wLen == -1 && !out.empty() && out.back() == '\0') out.pop_back();
    return out;
}

std::wstring WinUtf8ToWide(const std::string& u8) {
    if (u8.empty()) return {};
    int len = MultiByteToWideChar(CP_UTF8, 0, u8.data(), static_cast<int>(u8.size()), nullptr, 0);
    if (len <= 0) return {};
    std::wstring w(static_cast<size_t>(len), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, u8.data(), static_cast<int>(u8.size()), w.data(), len);
    return w;
}
#endif

const std::vector<std::string>& VideoExtensions() {
    static const std::vector<std::string> exts = {
        ".mp4", ".mkv", ".mov", ".webm", ".avi", ".wmv", ".m4v", ".flv", ".ts", ".mpg", ".mpeg"
    };
    return exts;
}

const std::vector<std::string>& ImageExtensions() {
    static const std::vector<std::string> exts = {
        ".png", ".jpg", ".jpeg", ".webp", ".bmp"
    };
    return exts;
}

unsigned char* StbiLoadUtf8(const std::string& utf8Path, int* w, int* h, int* comp, int reqComp) {
    std::ifstream in(Utf8ToFsPath(utf8Path), std::ios::binary | std::ios::ate);
    if (!in.is_open()) return nullptr;
    const std::streamsize sz = in.tellg();
    if (sz <= 0 || sz > 256 * 1024 * 1024) return nullptr;
    std::vector<unsigned char> buf(static_cast<size_t>(sz));
    in.seekg(0, std::ios::beg);
    if (!in.read(reinterpret_cast<char*>(buf.data()), sz)) return nullptr;
    return stbi_load_from_memory(buf.data(), static_cast<int>(buf.size()), w, h, comp, reqComp);
}

std::string ResolveToolCommand(const char* toolName) {
#ifdef _WIN32
    wchar_t exeBuf[MAX_PATH] = {};
    if (GetModuleFileNameW(nullptr, exeBuf, MAX_PATH) > 0) {
        fs::path candidate = fs::path(exeBuf).parent_path() / (std::string(toolName) + ".exe");
        std::error_code ec;
        if (fs::exists(candidate, ec) && fs::is_regular_file(candidate, ec)) {
            return "\"" + PathToUtf8(candidate) + "\"";
        }
    }
#endif
    return toolName;
}

// Escritura atómica (tmp + rename), definida más abajo.
bool WriteTextAtomic(const fs::path& dst, const std::string& text);

// Cita un argumento (ruta de usuario) para el shell sin que se interprete nada:
// POSIX -> comillas simples ('\'' para la comilla); así $(), `` y $VAR quedan literales.
// Windows (cmd.exe) -> comillas dobles: '"' no es válido en nombres de archivo,
// y dentro de comillas &|<>^ son literales.
std::string ShellArg(const std::string& s) {
#ifdef _WIN32
    return "\"" + s + "\"";
#else
    std::string o = "'";
    for (char c : s) {
        if (c == '\'') o += "'\\''";
        else o += c;
    }
    o += "'";
    return o;
#endif
}

int RunCommandHiddenStatus(const std::string& utf8Cmd) {
#ifdef _WIN32
    STARTUPINFOW si = {};
    si.cb          = sizeof(si);
    si.dwFlags     = STARTF_USESHOWWINDOW;
    si.wShowWindow = SW_HIDE;

    PROCESS_INFORMATION pi = {};
    // /s + comillas externas: cmd quita solo ese par y no reinterpreta las comillas internas.
    std::wstring wCmd = WinUtf8ToWide("cmd.exe /d /s /c \"" + utf8Cmd + "\"");
    if (wCmd.empty()) return -1;

    BOOL ok = CreateProcessW(nullptr, wCmd.data(), nullptr, nullptr,
                             FALSE, CREATE_NO_WINDOW, nullptr, nullptr, &si, &pi);
    if (!ok) return -1;

    WaitForSingleObject(pi.hProcess, INFINITE);
    DWORD exitCode = 1;
    GetExitCodeProcess(pi.hProcess, &exitCode);
    CloseHandle(pi.hProcess);
    CloseHandle(pi.hThread);
    return static_cast<int>(exitCode);
#else
    return std::system(utf8Cmd.c_str());
#endif
}

bool HasExtension(const fs::path& p, const std::vector<std::string>& exts) {
    std::string ext = PathToUtf8(p.extension());
    std::transform(ext.begin(), ext.end(), ext.begin(),
                   [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return std::find(exts.begin(), exts.end(), ext) != exts.end();
}

// ── Miniaturas persistentes ─────────────────────────────────────────────────
// Clave estable entre ejecuciones (FNV-1a de ruta + tamaño + fecha), así una
// miniatura se regenera solo si el archivo cambia.
std::string ThumbCacheDir() {
    return PathToUtf8(Utf8ToFsPath(ProyecThor::GetAssetsPath()) / "thumbnails" / "cache");
}

std::string ThumbKeyFor(const std::string& path) {
    std::error_code ec;
    fs::path p = Utf8ToFsPath(path);
    const auto sz = fs::file_size(p, ec);
    if (ec) return "";
    const auto mt = fs::last_write_time(p, ec).time_since_epoch().count();
    if (ec) return "";
    // "v2": versión del algoritmo de miniaturas (invalida las antiguas, p. ej. fotogramas oscuros).
    const std::string k = "v2|" + path + "|" + std::to_string(sz) + "|" + std::to_string(static_cast<long long>(mt));
    uint64_t h = 1469598103934665603ULL;
    for (unsigned char c : k) { h ^= c; h *= 1099511628211ULL; }
    char buf[20];
    std::snprintf(buf, sizeof(buf), "%016llx", static_cast<unsigned long long>(h));
    return buf;
}

// Devuelve la ruta de la miniatura ya generada, o "" si aún no existe.
std::string FindThumbFile(const std::string& dir, const std::string& key) {
    if (key.empty()) return "";
    std::error_code ec;
    for (const char* ext : { ".jpg", ".png" }) {
        fs::path f = Utf8ToFsPath(dir) / (key + ext);
        if (fs::exists(f, ec) && fs::file_size(f, ec) > 0) return PathToUtf8(f);
    }
    return "";
}

static void StbiWriteToVector(void* ctx, void* data, int size) {
    auto* v = static_cast<std::vector<unsigned char>*>(ctx);
    auto* b = static_cast<unsigned char*>(data);
    v->insert(v->end(), b, b + size);
}

static bool WriteBytesUtf8(const fs::path& dst, const std::vector<unsigned char>& bytes) {
    if (bytes.empty()) return false;
    fs::path tmp = dst;
    tmp += ".tmp";
    {
        std::ofstream out(tmp, std::ios::binary | std::ios::trunc);
        if (!out.is_open()) return false;
        out.write(reinterpret_cast<const char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
        if (!out) return false;
    }
    std::error_code ec;
    fs::rename(tmp, dst, ec);
    if (ec) { fs::remove(tmp, ec); return false; }
    return true;
}

// Luminancia media de un JPG pequeño (para descartar fotogramas negros de fundido).
static double MeanLuma(const fs::path& jpg) {
    int w = 0, h = 0, comp = 0;
    unsigned char* d = StbiLoadUtf8(PathToUtf8(jpg), &w, &h, &comp, 3);
    if (!d || w <= 0 || h <= 0) { if (d) stbi_image_free(d); return -1.0; }
    double sum = 0.0;
    const size_t n = static_cast<size_t>(w) * static_cast<size_t>(h);
    for (size_t i = 0; i < n; ++i)
        sum += 0.299 * d[i * 3] + 0.587 * d[i * 3 + 1] + 0.114 * d[i * 3 + 2];
    stbi_image_free(d);
    return sum / static_cast<double>(n);
}

// Genera la miniatura en disco. Pensado para hilos de trabajo: no toca Slint.
// Vídeo: segundo fotograma (el primero si el clip es muy corto); si sale casi
// negro (fundido de entrada) se toma el del segundo 1. Imagen: 320x180 máx.
// Devuelve la ruta generada o "".
std::string GenerateThumbFile(const std::string& src, bool isVideo,
                              const std::string& dir, const std::string& ffmpegBin) {
    const std::string key = ThumbKeyFor(src);
    if (key.empty()) return "";
    std::string existing = FindThumbFile(dir, key);
    if (!existing.empty()) return existing;

    std::error_code ec;
    fs::path dirPath = Utf8ToFsPath(dir);
    fs::create_directories(dirPath, ec);

    if (!isVideo) {
        const int maxTw = 320, maxTh = 180;
        int w = 0, h = 0, comp = 0;
        unsigned char* data = StbiLoadUtf8(src, &w, &h, &comp, 4);
        if (!data || w <= 0 || h <= 0) { if (data) stbi_image_free(data); return ""; }
        int tw = w, th = h;
        std::vector<unsigned char> px;
        if (w > maxTw || h > maxTh) {
            double sc = std::min(static_cast<double>(maxTw) / w, static_cast<double>(maxTh) / h);
            tw = std::max(1, static_cast<int>(std::round(w * sc)));
            th = std::max(1, static_cast<int>(std::round(h * sc)));
            px.resize(static_cast<size_t>(tw) * th * 4);
            stbir_resize_uint8_srgb(data, w, h, w * 4, px.data(), tw, th, tw * 4, STBIR_RGBA);
        } else {
            px.assign(data, data + static_cast<size_t>(w) * h * 4);
        }
        stbi_image_free(data);
        const bool hasAlpha = (comp == 2 || comp == 4);
        std::vector<unsigned char> bytes;
        fs::path dst = dirPath / (key + (hasAlpha ? ".png" : ".jpg"));
        if (hasAlpha) stbi_write_png_to_func(StbiWriteToVector, &bytes, tw, th, 4, px.data(), tw * 4);
        else          stbi_write_jpg_to_func(StbiWriteToVector, &bytes, tw, th, 4, px.data(), 82);
        return WriteBytesUtf8(dst, bytes) ? PathToUtf8(dst) : "";
    }

    fs::path dst = dirPath / (key + ".jpg");
    fs::path tmp = dirPath / (key + ".part.jpg");
#ifdef _WIN32
    const std::string sink = " >nul 2>&1";
#else
    const std::string sink = " >/dev/null 2>&1";
#endif
    const std::string in  = " -i " + ShellArg(src);
    const std::string out = " -frames:v 1 -q:v 4 " + ShellArg(PathToUtf8(tmp)) + sink;
    const std::string base = ffmpegBin + " -nostdin -y -v error -threads 1";
    auto ok = [&]() { return fs::exists(tmp, ec) && fs::file_size(tmp, ec) > 0; };

    // Segundo fotograma (n = 1); si no existe, el primero.
    RunCommandHiddenStatus(base + in + " -vf \"select=gte(n\\,1),scale=320:-2\"" + out);
    if (!ok()) RunCommandHiddenStatus(base + in + " -vf scale=320:-2" + out);
    if (!ok()) return "";
    // Los fondos en bucle suelen abrir con un fundido desde negro/oscuro: si el
    // fotograma sale oscuro se prueban otros instantes y se conserva el más
    // luminoso (se corta en cuanto uno supera el umbral).
    double bestLuma = MeanLuma(tmp);
    if (bestLuma >= 0.0 && bestLuma < 30.0) {
        fs::path best = dirPath / (key + ".best.jpg");
        fs::rename(tmp, best, ec);
        for (const char* t : { "1", "2", "4" }) {
            RunCommandHiddenStatus(base + " -ss " + t + in + " -vf scale=320:-2" + out);
            if (!ok()) continue;
            const double l = MeanLuma(tmp);
            if (l > bestLuma) {
                bestLuma = l;
                fs::rename(tmp, best, ec);   // sustituye al mejor anterior
            } else {
                fs::remove(tmp, ec);
            }
            if (bestLuma >= 30.0) break;
        }
        fs::rename(best, tmp, ec);
    }
    fs::rename(tmp, dst, ec);
    return ec ? "" : PathToUtf8(dst);
}

std::string RunCommandCapture(const std::string& cmd) {
    std::string out;
#ifdef _WIN32
    // Usar CreateProcessW con CREATE_NO_WINDOW en vez de _popen para que NO
    // aparezca una ventana de consola/PowerShell parpadeando y para soportar
    // rutas Unicode/UTF-8 correctamente en Windows.
    SECURITY_ATTRIBUTES sa = { sizeof(sa), nullptr, TRUE };
    HANDLE readPipe = nullptr, writePipe = nullptr;
    if (!CreatePipe(&readPipe, &writePipe, &sa, 0))
        return out;
    SetHandleInformation(readPipe, HANDLE_FLAG_INHERIT, 0);

    STARTUPINFOW si = {};
    si.cb          = sizeof(si);
    si.dwFlags     = STARTF_USESTDHANDLES | STARTF_USESHOWWINDOW;
    si.wShowWindow = SW_HIDE;
    si.hStdOutput  = writePipe;
    si.hStdError   = writePipe;
    si.hStdInput   = GetStdHandle(STD_INPUT_HANDLE);

    PROCESS_INFORMATION pi = {};
    // cmd.exe /d /c para resolver programas en PATH y comandos con tuberías/redirecciones.
    std::wstring wCmd = WinUtf8ToWide("cmd.exe /d /s /c \"" + cmd + "\"");
    if (wCmd.empty()) {
        CloseHandle(writePipe);
        CloseHandle(readPipe);
        return out;
    }

    BOOL ok = CreateProcessW(nullptr, wCmd.data(), nullptr, nullptr,
                             TRUE, CREATE_NO_WINDOW, nullptr, nullptr, &si, &pi);
    CloseHandle(writePipe);
    if (!ok) {
        CloseHandle(readPipe);
        return out;
    }

    char buf[512];
    DWORD read = 0;
    while (ReadFile(readPipe, buf, sizeof(buf), &read, nullptr) && read > 0)
        out.append(buf, read);

    CloseHandle(readPipe);
    WaitForSingleObject(pi.hProcess, INFINITE);
    CloseHandle(pi.hProcess);
    CloseHandle(pi.hThread);
#else
    FILE* pipe = popen(cmd.c_str(), "r");
    if (!pipe) return out;
    char buf[512];
    while (fgets(buf, sizeof(buf), pipe) != nullptr) {
        out += buf;
    }
    pclose(pipe);
#endif
    return out;
}

#if !defined(_WIN32) && !defined(__APPLE__)
// Diálogo nativo de archivos/carpetas en Linux: zenity si está instalado; si no, kdialog
// (cancelar zenity NO abre kdialog). Devuelve la salida cruda (una ruta por línea).
//   filters: pares {etiqueta, globs} para zenity; kdialog usa los globs del primero.
std::string RunNativeDialog(bool folder, bool multiple, const std::string& title,
                            const std::vector<std::pair<std::string, std::string>>& filters = {}) {
    std::string zen = "zenity --file-selection";
    if (folder)   zen += " --directory";
    if (multiple) zen += " --multiple --separator=" + ShellArg("\n");
    zen += " --title=" + ShellArg(title);
    for (const auto& f : filters) zen += " --file-filter=" + ShellArg(f.first + " | " + f.second);
    zen += " 2>/dev/null";

    std::string kd = "kdialog ";
    if (folder) {
        kd += "--getexistingdirectory ~";
    } else {
        kd += "--getopenfilename ~";
        if (!filters.empty()) kd += " " + ShellArg(filters.front().second);
        if (multiple) kd += " --multiple --separate-output";
    }
    kd += " 2>/dev/null";

    return RunCommandCapture("if command -v zenity >/dev/null 2>&1; then " + zen + "; else " + kd + "; fi");
}
#endif

std::string FindFirstExisting(const std::vector<std::string>& candidates) {
    for (const auto& c : candidates) {
        std::error_code ec;
        if (fs::exists(c, ec) && fs::is_regular_file(c, ec)) return c;
    }
    return "";
}

std::string SanitizeFilename(const std::string& name) {
    std::string out;
    for (unsigned char uc : name) {
        if (uc < 0x20 || uc == '/' || uc == '\\' || uc == ':' || uc == '*' || uc == '?' ||
            uc == '"' || uc == '<' || uc == '>' || uc == '|') {
            out += '_';
        } else {
            out += static_cast<char>(uc);
        }
    }
    while (!out.empty() && out.front() == ' ') out.erase(out.begin());
    while (!out.empty() && (out.back() == ' ' || out.back() == '.')) out.pop_back();
    return out.empty() ? Tr("Nueva Cancion") : out;
}

std::string TruncateUtf8(const std::string& s, size_t maxBytes) {
    if (s.size() <= maxBytes) return s;
    size_t i = maxBytes;
    while (i > 0 && (static_cast<unsigned char>(s[i]) & 0xC0) == 0x80) {
        --i;
    }
    return s.substr(0, i);
}

} // namespace

SlintApp::SlintApp()
    : m_Splash((PerfLog("inicio constructor"), SplashWindow::create()))
    , m_Main((PerfLog("splash creado"), MainWindow::create()))
    , m_Projector((PerfLog("ventana principal creada"), ProjectorWindow::create()))
    , m_Stage(StageWindow::create())
    , m_LibraryModel(std::make_shared<slint::VectorModel<LibraryItem>>())
    , m_SlidesModel(std::make_shared<slint::VectorModel<SlideItem>>())
    , m_SlideRowsModel(std::make_shared<slint::VectorModel<SlideGridRow>>())
    , m_MusicTracksModel(std::make_shared<slint::VectorModel<MusicTrackItem>>())
    , m_MusicGridRowsModel(std::make_shared<slint::VectorModel<MusicGridRow>>())
    , m_MusicScanFoldersModel(std::make_shared<slint::VectorModel<slint::SharedString>>())
    , m_SongScanFoldersModel(std::make_shared<slint::VectorModel<slint::SharedString>>())
    , m_MediaScanFoldersModel(std::make_shared<slint::VectorModel<slint::SharedString>>())
    , m_BgScanFoldersModel(std::make_shared<slint::VectorModel<slint::SharedString>>())
    , m_HubSongsModel(std::make_shared<slint::VectorModel<LibraryItem>>())
    , m_HubMediaModel(std::make_shared<slint::VectorModel<LibraryItem>>())
    , m_HubMusicModel(std::make_shared<slint::VectorModel<MusicTrackItem>>())
    , m_HubDocsModel(std::make_shared<slint::VectorModel<LibraryItem>>())
    , m_HubCollectionsModel(std::make_shared<slint::VectorModel<HubCollection>>())
    , m_HubResultsModel(std::make_shared<slint::VectorModel<HubItem>>())
    , m_DocPagesModel(std::make_shared<slint::VectorModel<DocPageItem>>())
    , m_QueueModel(std::make_shared<slint::VectorModel<QueueItem>>())
    , m_PadsModel(std::make_shared<slint::VectorModel<PadItem>>())
    , m_CaptureModel(std::make_shared<slint::VectorModel<CaptureDeviceItem>>())
    , m_SmartTvModel(std::make_shared<slint::VectorModel<SmartTvItem>>())
    , m_SavedStyleCardsModel(std::make_shared<slint::VectorModel<StyleCardItem>>())
    , m_BgDockModel(std::make_shared<slint::VectorModel<LibraryItem>>())
    , m_BgFoldersModel(std::make_shared<slint::VectorModel<BgFolderItem>>())
    , m_OverlayLayersModel(std::make_shared<slint::VectorModel<LibraryItem>>())
    , m_VideoQueueModel(std::make_shared<slint::VectorModel<VideoQueueItem>>())
    , m_BibleBooksModel(std::make_shared<slint::VectorModel<BibleBookItem>>())
    , m_BibleChaptersModel(std::make_shared<slint::VectorModel<int>>())
    , m_BibleHistoryModel(std::make_shared<slint::VectorModel<SlideItem>>())
    , m_BibleFavoritesModel(std::make_shared<slint::VectorModel<SlideItem>>())
    , m_BibleVersionNamesModel(std::make_shared<slint::VectorModel<slint::SharedString>>())
    , m_SongPlaylistNamesModel(std::make_shared<slint::VectorModel<slint::SharedString>>())
    , m_SystemFontsModel(std::make_shared<slint::VectorModel<slint::SharedString>>())
    , m_OverlayQueueModel(std::make_shared<slint::VectorModel<QueueItem>>())
    , m_ActiveLayersModel(std::make_shared<slint::VectorModel<ActiveLayerItem>>())
    , m_OvCanvasModel(std::make_shared<slint::VectorModel<OverlayElementItem>>())
    , m_ProjOvCanvasModel(std::make_shared<slint::VectorModel<OverlayElementItem>>())
    , m_PreviewOvCanvasModel(std::make_shared<slint::VectorModel<OverlayElementItem>>())
    , m_ScreenMatrixModel(std::make_shared<slint::VectorModel<ScreenMatrixItem>>())
    , m_PanelScreensModel(std::make_shared<slint::VectorModel<PanelScreen>>())
    , m_PanelOffModel(std::make_shared<slint::VectorModel<PanelScreen>>())
    , m_MusicLiveWaveModel(std::make_shared<slint::VectorModel<float>>())
    , m_MusicTrackWaveModel(std::make_shared<slint::VectorModel<float>>())
    , m_ToolbarConfig(DefaultToolbarConfig())
    , m_AppAliveFlag(std::make_shared<std::atomic<bool>>(true))
    , m_MusicPlayer(true)
    , m_Player(true)
    , m_HoverPlayer(true)
{
    for (int i = 0; i < 8; ++i) {
        m_Pads[i].name = "Pad " + std::to_string(i + 1);
    }
    for (int i = 0; i < 12; ++i) {
        m_LiveWaveSmoothed[i] = 0.08f;
        m_MusicLiveWaveModel->push_back(0.08f);
    }
    m_MusicTrackEnvelope.assign(56, 0.14f);
    for (int i = 0; i < 56; ++i) {
        m_MusicTrackWaveModel->push_back(0.14f);
    }

    // Configure lightweight hover preview player (320x180, silent) & independent Music player
    m_HoverPlayer.SetRenderSize(320, 180);
    m_MusicPlayer.SetAudioOnlyMode(true);
    m_MusicPlayer.SetVolume(85);

    m_Splash->set_app_version(slint::SharedString(PROYECTHOR_VERSION_STRING));
    m_Main->set_app_version(slint::SharedString(PROYECTHOR_VERSION_STRING));
    m_Main->set_library_items(m_LibraryModel);
    m_Main->set_slides(m_SlidesModel);
    m_Main->set_slide_rows(m_SlideRowsModel);
    m_Main->set_music_tracks(m_MusicTracksModel);
    m_Main->set_music_grid_rows(m_MusicGridRowsModel);
    m_Main->set_music_scan_folders(m_MusicScanFoldersModel);
    m_Main->set_song_scan_folders(m_SongScanFoldersModel);
    m_Main->set_media_scan_folders(m_MediaScanFoldersModel);
    m_Main->set_bg_scan_folders(m_BgScanFoldersModel);
    m_Main->set_music_live_wave(m_MusicLiveWaveModel);
    m_DynEqOffsetsModel = std::make_shared<slint::VectorModel<float>>(std::vector<float>(5, 0.0f));
    m_Main->set_music_dyn_eq_offsets(m_DynEqOffsetsModel);
    m_Main->set_music_track_waveform(m_MusicTrackWaveModel);
    m_Main->set_hub_recent_songs(m_HubSongsModel);
    m_Main->set_hub_recent_media(m_HubMediaModel);
    m_Main->set_hub_recent_music(m_HubMusicModel);
    m_Main->set_hub_recent_docs(m_HubDocsModel);
    m_Main->set_hub_collections(m_HubCollectionsModel);
    m_Main->set_hub_results(m_HubResultsModel);
    m_Main->set_doc_pages(m_DocPagesModel);
    m_Main->set_queue_items(m_QueueModel);
    m_Main->set_overlay_queue_items(m_OverlayQueueModel);
    m_Main->set_active_layers(m_ActiveLayersModel);
    m_Main->set_ov_canvas_elements(m_OvCanvasModel);
    m_Main->set_screen_matrix_items(m_ScreenMatrixModel);
    m_Main->set_panel_screens(m_PanelScreensModel);
    m_Main->set_panel_screens_off(m_PanelOffModel);
    m_Main->set_song_playlist_names(m_SongPlaylistNamesModel);
    m_Main->set_system_font_names(m_SystemFontsModel);
    m_Main->set_pads(m_PadsModel);
    m_Main->set_capture_devices(m_CaptureModel);
    m_Main->set_smart_tv_devices(m_SmartTvModel);
    m_Main->set_saved_style_cards(m_SavedStyleCardsModel);
    ApplyToolbarConfigToUi();

    // Pre-fill local LAN IP address for IP-based streaming
    auto localIps = ProyecThor::Core::SmartTvCaster::GetLocalIPv4Addresses();
    if (!localIps.empty()) {
        m_Main->set_lan_host_ip(slint::SharedString(localIps[0]));
    }
    m_Main->set_bg_dock_items(m_BgDockModel);
    m_Main->set_bg_folders(m_BgFoldersModel);
    m_Main->set_overlay_layer_items(m_OverlayLayersModel);
    m_Main->set_video_queue_items(m_VideoQueueModel);
    m_Main->set_bible_books(m_BibleBooksModel);
    m_Main->set_bible_chapter_numbers(m_BibleChaptersModel);
    m_Main->set_bible_history(m_BibleHistoryModel);
    m_Main->set_bible_favorites(m_BibleFavoritesModel);
    m_Main->set_bible_version_names(m_BibleVersionNamesModel);
    m_BibleSelModel     = std::make_shared<slint::VectorModel<bool>>();
    m_BibleWordSelModel = std::make_shared<slint::VectorModel<bool>>();
    m_Main->set_bible_multi_sel(m_BibleSelModel);
    m_Main->set_bible_word_sel(m_BibleWordSelModel);

    InitAssetsAndSplash();

    m_Main->window().on_close_requested([this]() {
        for (auto& [id, room] : m_RoomWindows) room.win->hide();
        m_Projector->hide();
        m_Stage->hide();
        slint::quit_event_loop();
        return slint::CloseRequestResponse::HideWindow;
    });

    m_Projector->window().on_close_requested([this]() {
        m_ProjectorVisible = false;
        m_Main->set_audience_live(false);
        UpdatePlayerRenderSize();
        return slint::CloseRequestResponse::HideWindow;
    });
    m_Stage->window().on_close_requested([this]() {
        m_StageVisible = false;
        m_Main->set_stage_live(false);
        return slint::CloseRequestResponse::HideWindow;
    });

    InitMultiScreens();
    RefreshMonitorList();
    BindCallbacks();
    ScanSystemFonts();
    {
        const slint::SharedString sys(m_DefaultSansFont);
        m_Main->global<OutputFont>().set_family(sys);
        m_Projector->global<OutputFont>().set_family(sys);
        m_Stage->global<OutputFont>().set_family(sys);
    }
    LoadPersistedState();
    ApplyToolbarConfigToUi();
    SyncAlertConfig();          // estilo del aviso guardado → proyector
    RefreshShortcutsUi("");
    // Revalida las pantallas de salida cargadas (Público y Stage) contra los
    // monitores reales; por defecto Público usa siempre la pantalla secundaria.
    ResolveSelectedMonitors();
    ApplyGpuAndUpscalerConfig();
    UpdatePlayerRenderSize();
    m_Player.SetScaleMode(m_BgScaleMode);

    // Event-driven video frame delivery directly from SlintVideoPlayer's async render worker
    // (eliminates 33ms timer bottleneck that capped 60/120 FPS video at ~24 FPS!)
    auto aliveFlag = m_AppAliveFlag;
    m_Player.SetFrameReadyCallback([this, aliveFlag]() {
        slint::invoke_from_event_loop([this, aliveFlag]() {
            if (!aliveFlag || !aliveFlag->load(std::memory_order_acquire)) return;
            DeliverVideoFrameToOutputs();
        });
    });

    // Navegador (HTML locales / sitios HTTPS): motor headless Chromium/Edge vía CDP
    m_WebEngine.SetProfileDir(PathToUtf8(Utf8ToFsPath(ProyecThor::GetAppDataRoot()) / "web_profile"));
    // Buzón de un solo hueco ("latest wins"): el hilo CDP deja aquí el frame ya copiado
    // a un SharedPixelBuffer (la copia de 8 MB ocurre fuera del hilo de UI) y solo
    // encola UN invoke_from_event_loop a la vez; si la UI va tarde, el frame viejo
    // se sobrescribe en vez de acumular lambdas de 8 MB sin límite.
    struct WebFrameSlot {
        std::mutex m;
        slint::SharedPixelBuffer<slint::Rgba8Pixel> pb;
        bool pending = false;
    };
    auto webSlot = std::make_shared<WebFrameSlot>();
    m_WebEngine.SetFrameCallback([this, aliveFlag, webSlot](std::vector<uint8_t>&& rgba, int w, int h) {
        if (w <= 0 || h <= 0 || rgba.size() < static_cast<size_t>(w) * static_cast<size_t>(h) * 4) return;
        slint::SharedPixelBuffer<slint::Rgba8Pixel> pbNew(static_cast<uint32_t>(w), static_cast<uint32_t>(h));
        std::memcpy(pbNew.begin(), rgba.data(), static_cast<size_t>(w) * static_cast<size_t>(h) * 4);
        bool schedule = false;
        {
            std::lock_guard<std::mutex> lk(webSlot->m);
            webSlot->pb = std::move(pbNew);
            schedule = !webSlot->pending;
            webSlot->pending = true;
        }
        if (!schedule) return; // ya hay un lambda en cola: recogerá este frame más nuevo
        slint::invoke_from_event_loop([this, aliveFlag, webSlot]() mutable {
            slint::SharedPixelBuffer<slint::Rgba8Pixel> pb;
            {
                std::lock_guard<std::mutex> lk(webSlot->m);
                pb = std::exchange(webSlot->pb, {});
                webSlot->pending = false;
            }
            if (!aliveFlag || !aliveFlag->load(std::memory_order_acquire)) return;
            if (pb.width() == 0 || pb.height() == 0) return;
            slint::Image img(pb);
            m_WebLatestFrame = img;
            m_HasWebFrame    = true;
            m_Main->set_web_preview_image(img);
            m_Main->set_has_web_preview(true);
            // Sync OFF: se proyecta solo el primer frame tras "Proyectar"; Sync ON: todos.
            if (m_WebLiveActive && (m_Main->get_web_live_sync() || m_WebProjectFirstFrame) &&
                !m_Main->get_output_locked()) {
                m_WebProjectFirstFrame = false;
                ProjectWebFrameToScreens(img, m_WebCurrentTitle);
            }
        });
    });
    m_WebEngine.SetStatusCallback([this, aliveFlag](const std::string& url, const std::string& title, const std::string& statusMsg, bool /*loading*/) {
        slint::invoke_from_event_loop([this, aliveFlag, url, title, statusMsg]() {
            if (!aliveFlag || !aliveFlag->load(std::memory_order_acquire)) return;
            if (!title.empty()) m_WebCurrentTitle = title;
            if (!url.empty())   m_Main->set_web_url_input(slint::SharedString(url));
            if (!statusMsg.empty()) m_Main->set_web_status(slint::SharedString(statusMsg));
        });
    });

    DetectGpuCapabilitiesAsync();
    LoadThemeFilesFromDisk();
    LoadSongPlaylists();
    SyncQueueSettingsFromUi();
    LoadServiceAutosave();
    ApplyThemePreset(m_ActiveThemeIdx);
    RefreshPadsModel();
    RefreshSavedStylesModel();
    RefreshMusicScanFoldersModel();
    RefreshSongScanFoldersModel();
    RefreshMediaScanFoldersModel();
    RefreshBgScanFoldersModel();
    RefreshBgDock();
    LoadCustomOverlaysFromDisk();
    RefreshOverlayLayers();
    LoadChangelogText();
    CheckFirewallStatusAsync();
    SyncProjectorStyle();
    SyncTilesState();
    ApplyShaders();
    SyncClockOverlay();
    SyncScreenOutputs();
    m_MirrorTimer.start(slint::TimerMode::Repeated, std::chrono::milliseconds(33), [this]() { RefreshMonitorMirror(); });
    AppendDebugLog("ProyecThor v" + std::string(PROYECTHOR_VERSION_STRING) + " inicializado.");

    StartMobileServer();

    // Configure default ImGui StreamingPanel LAN config (1280x720, Normal MJPEG 30fps, 80% JPEG)
    m_LanConfig.sendBackground  = true;
    m_LanConfig.transparentMode = false;
    m_LanConfig.sendText        = true;
    m_LanConfig.sendOverlay     = true;
    m_LanConfig.videoMode       = ProyecThor::Core::StreamConfig::VideoMode::HighQuality;
    m_LanConfig.frameWidth      = 1280;
    m_LanConfig.frameHeight     = 720;
    m_LanConfig.jpegQuality     = 80;
    m_LanConfig.targetFPS       = 30;

    // Configure Independent Lightweight Chat LAN Server (Puerto 8082 — SIN Video)
    m_ChatServer.SetChatStore(&m_ChatStore);

    // Start tick timer at configured target FPS (30 / 60 / 120 FPS)
    if (!m_TickTimer) {
        StartTickTimer(true);
    }
}

// Worker único del navegador embebido: cola ordenada + scroll fusionado.
void SlintApp::PostWebTask(std::function<void()> task) {
    if (!task) return;
    {
        std::lock_guard<std::mutex> lk(m_WebWorkerMutex);
        if (m_WebWorkerStop) return;
        if (!m_WebWorker.joinable()) {
            m_WebWorker = std::thread([this]() {
                for (;;) {
                    std::function<void()> job;
                    {
                        std::unique_lock<std::mutex> lk(m_WebWorkerMutex);
                        m_WebWorkerCv.wait(lk, [this]() {
                            return m_WebWorkerStop || !m_WebWorkerQueue.empty();
                        });
                        if (m_WebWorkerStop) return;
                        job = std::move(m_WebWorkerQueue.front());
                        m_WebWorkerQueue.pop_front();
                    }
                    try { job(); } catch (...) {}
                }
            });
        }
        m_WebWorkerQueue.push_back(std::move(task));
    }
    m_WebWorkerCv.notify_one();
}

void SlintApp::PostWebScroll(int dy) {
    if (dy == 0) return;
    bool needPost = false;
    {
        std::lock_guard<std::mutex> lk(m_WebWorkerMutex);
        m_WebPendingScrollDy += dy;
        if (!m_WebScrollQueued) { m_WebScrollQueued = true; needPost = true; }
    }
    if (!needPost) return;   // ya hay un scroll en cola: se suma al pendiente
    PostWebTask([this]() {
        int d = 0;
        {
            std::lock_guard<std::mutex> lk(m_WebWorkerMutex);
            d = m_WebPendingScrollDy;
            m_WebPendingScrollDy = 0;
            m_WebScrollQueued = false;
        }
        if (d != 0) m_WebEngine.ScrollBy(0, d);
    });
}

void SlintApp::StopWebWorker() {
    {
        std::lock_guard<std::mutex> lk(m_WebWorkerMutex);
        m_WebWorkerStop = true;
        m_WebWorkerQueue.clear();
    }
    m_WebWorkerCv.notify_all();
    if (m_WebWorker.joinable()) m_WebWorker.join();
}

// Espera acotada a los hilos desacoplados (SpawnTracked) al cerrar.
void SlintApp::WaitForTrackedTasks(int maxMs) {
    const auto deadline = std::chrono::steady_clock::now() + std::chrono::milliseconds(maxMs);
    while (m_ActiveTasks && m_ActiveTasks->load(std::memory_order_acquire) > 0 &&
           std::chrono::steady_clock::now() < deadline) {
        std::this_thread::sleep_for(std::chrono::milliseconds(10));
    }
}

SlintApp::~SlintApp() {
    if (m_AppAliveFlag) {
        m_AppAliveFlag->store(false, std::memory_order_release);
    }
    m_WaveExtractGen.fetch_add(1);   // cancela la extracción de onda en curso
    StopWebWorker();
    m_WebEngine.SetFrameCallback(nullptr);
    m_WebEngine.SetStatusCallback(nullptr);
    m_WebEngine.Stop();
    m_Player.SetFrameReadyCallback(nullptr);
    SaveServiceAutosave();   // la cola sobrevive al cierre
    SavePersistedState();
    if (m_LanServer) {
        m_LanServer->Stop();
        m_LanServer.reset();
    }
    m_ChatServer.Stop();
    m_MobileServer.Stop();
    m_SplashTimer.reset();
    m_TickTimer.reset();
    if (m_FontScanThread.joinable()) m_FontScanThread.join();
    if (m_LibraryScanThread.joinable()) m_LibraryScanThread.join();
    m_HoverPlayer.Stop();
    m_MusicPlayer.Stop();
    m_Player.Stop();
    WaitForTrackedTasks(3000);   // hilos desacoplados: espera acotada antes de liberar miembros
}

void SlintApp::InitAssetsAndSplash() {
    std::string logoPath = FindFirstExisting({
        "proyecthor.png",
        "assets/proyecthor.png",
        "../assets/proyecthor.png",
        "packaging/proyecthor.png"
    });
    if (!logoPath.empty()) {
        auto logo = slint::Image::load_from_path(slint::SharedString(logoPath));
        m_Splash->set_logo_image(logo);
        m_Splash->set_has_logo(true);
        m_Main->set_logo_image(logo);
        m_Main->set_has_logo(true);
    }

    // ImGui SplashScreen parity: rotate across the 4 panoramic artworks persisted in splash_state.txt
    struct SplashArt { const char* file; const char* credit; };
    static const SplashArt kSplashArt[] = {
        {"splash_bg1.jpg", "Foto por Fabiola Fernandez"},
        {"splash_bg5.jpg", "Arte por TheVixcho"},
        {"splash_bg2.jpg", "Arte por TheVixcho"},
        {"splash_bg7.jpg", "Arte por TheVixcho"}
    };
    int artIdx = 0;
    fs::path stateFile = fs::path(ProyecThor::GetAppDataRoot()) / "splash_state.txt";
    {
        std::ifstream in(stateFile);
        if (in.is_open()) {
            int last = 0;
            if (in >> last) artIdx = (last + 1) % 4;
        }
        std::error_code ec;
        fs::create_directories(stateFile.parent_path(), ec);
        WriteTextAtomic(stateFile, std::to_string(artIdx));
    }

    std::string chosenBg;
    std::string chosenCredit = kSplashArt[artIdx].credit;
    for (int offset = 0; offset < 4; ++offset) {
        const auto& art = kSplashArt[(artIdx + offset) % 4];
        std::string f = art.file;
        chosenBg = FindFirstExisting({
            f,
            "assets/" + f,
            "../assets/" + f,
            PathToUtf8(fs::path(ProyecThor::GetAssetsPath()) / f),
            "bg_splash3.jpg",
            "assets/bg_splash3.jpg"
        });
        if (!chosenBg.empty()) {
            chosenCredit = art.credit;
            break;
        }
    }

    m_Splash->set_credit_text(slint::SharedString(chosenCredit));
    if (!chosenBg.empty()) {
        auto bg = slint::Image::load_from_path(slint::SharedString(chosenBg));
        m_Splash->set_bg_image(bg);
        m_Splash->set_has_bg(true);
    }
}

struct SlintApp::SplashScanResult {
    std::atomic<bool>       done{false};
    bool                    ok = false;     // escrito antes de done (release/acquire)
    std::vector<MediaEntry> songs;
    std::vector<MediaEntry> music;
};

int SlintApp::Run() {
    PerfLog("constructor terminado");
    // ImGui-style progressive splash screen with status + resource detail
    m_SplashStep = 0;
    m_Splash->set_progress(0.0f);
    m_Splash->set_status_text(Tr("Iniciando ProyecThor..."));
    m_Splash->set_detail_text("");
    m_Splash->show();

    // Todo lo pesado se hace aquí, con la pantalla de carga visible, para que
    // después la app vaya fluida: biblioteca, Biblias (XML), motor de vídeo,
    // fondos/overlays y miniaturas (generadas una sola vez y guardadas en disco).
    // La carga es REAL: cada tarea se anuncia, se ejecuta y solo entonces el
    // progreso avanza; la ventana principal se abre en cuanto todo está listo,
    // sin esperas de relleno.
    struct SplashTask {
        const char* status;
        const char* detail;
        float weight;                    // peso relativo en la barra de progreso
        std::function<void()> run;
    };
    auto tasks = std::make_shared<std::vector<SplashTask>>();
    tasks->push_back({Tr("Cargando biblioteca..."), Tr("Canciones, música, multimedia y documentos"), 25.f,
        [this]() { RefreshLibraryHub(); }});
    tasks->push_back({Tr("Cargando Biblias..."), Tr("Leyendo y preparando la versión seleccionada"), 10.f,
        [this]() { if (m_BiblePaths.empty()) ScanBibles(); }});
    tasks->push_back({Tr("Iniciando motor de video (libmpv)..."), Tr("Así el primer video no se traba al operar"), 15.f,
        [this]() { m_Player.Warmup(); m_HoverPlayer.Warmup(); }});
    tasks->push_back({Tr("Preparando fondos y overlays..."), Tr("Escaneando carpetas de fondos"), 10.f,
        [this]() { RefreshBgDock(); RefreshOverlayLayers(); }});
    tasks->push_back({Tr("Buscando miniaturas..."), Tr("Comprobando cuáles faltan por generar"), 5.f,
        [this]() {
            PrewarmThumbnails();
            m_SplashThumbTotal    = m_ThumbPending.size();
            m_SplashThumbLastLeft = m_ThumbPending.size();
            m_SplashThumbStart    = std::chrono::steady_clock::now();
        }});
    constexpr float kThumbWeight = 35.f;   // el resto de la barra: generación real de miniaturas
    float totalWeight = kThumbWeight;
    for (const auto& t : *tasks) totalWeight += t.weight;

    struct SplashState { size_t idx = 0; bool announced = false; float doneWeight = 0.f; bool finished = false; };
    auto st = std::make_shared<SplashState>();

    m_SplashTimer = std::make_unique<slint::Timer>(
        std::chrono::milliseconds(40),
        [this, tasks, st, totalWeight, kThumbWeight]() {
            static const bool prof = std::getenv("PROYECTHOR_PROFILE_STARTUP") != nullptr;
            static auto tPrev = std::chrono::steady_clock::now();
            auto logStep = [&](const char* what) {
                if (!prof) return;
                const auto now = std::chrono::steady_clock::now();
                std::fprintf(stderr, "[startup] %s: %lld ms\n", what,
                    static_cast<long long>(std::chrono::duration_cast<std::chrono::milliseconds>(now - tPrev).count()));
                tPrev = now;
            };

            if (st->finished) { FinishSplash(); return; }

            // 1) Tareas de carga: un tick para anunciar (se pinta) y otro para ejecutar.
            if (st->idx < tasks->size()) {
                auto& t = (*tasks)[st->idx];
                if (!st->announced) {
                    m_Splash->set_progress(st->doneWeight / totalWeight);
                    m_Splash->set_status_text(t.status);
                    m_Splash->set_detail_text(t.detail);
                    st->announced = true;
                    return;
                }
                t.run();
                logStep(t.status);
                st->doneWeight += t.weight;
                st->announced = false;
                ++st->idx;
                return;
            }

            // 2) Miniaturas nuevas (solo la primera vez o con archivos nuevos): se espera
            // a TODAS; solo se abandona si no hay ningún avance en 2 minutos
            // (p. ej. un archivo que bloquea a ffmpeg).
            if (!m_ThumbPending.empty()) {
                const auto nowT = std::chrono::steady_clock::now();
                if (m_ThumbPending.size() != m_SplashThumbLastLeft) {
                    m_SplashThumbLastLeft = m_ThumbPending.size();
                    m_SplashThumbStart = nowT;
                }
                if (nowT - m_SplashThumbStart < std::chrono::seconds(120)) {
                    const size_t total = std::max(m_SplashThumbTotal, m_ThumbPending.size());
                    const size_t done  = total - m_ThumbPending.size();
                    m_Splash->set_progress((st->doneWeight + kThumbWeight * static_cast<float>(done) / static_cast<float>(total)) / totalWeight);
                    m_Splash->set_status_text(Tr("Generando miniaturas (solo la primera vez)..."));
                    m_Splash->set_detail_text(slint::SharedString(
                        std::to_string(done) + Tr(" de ") + std::to_string(total) + " archivos"));
                    return;
                }
            }

            // 3) Todo listo: se muestra el 100 % un instante y se abre la ventana principal.
            logStep("miniaturas");
            m_Splash->set_progress(1.0f);
            m_Splash->set_status_text(Tr("Listo para proyectar"));
            m_Splash->set_detail_text(m_ThumbPending.empty()
                ? "ProyecThor Open Source • Slint + libmpv"
                : Tr("Las miniaturas restantes se terminan en segundo plano"));
            st->finished = true;
        }
    );

    slint::run_event_loop();
    return 0;
}

void SlintApp::FinishSplash() {
    m_SplashTimer.reset();
    m_Main->show();
    m_Splash->hide();
    PerfLog("ventana principal visible");
    // Modo demo para capturas de la web (scripts/demo-screenshots.sh): perfil
    // vacío, escena montada automáticamente y sin abrir salidas ni consultar red.
    if (const char* scene = std::getenv("PROYECTHOR_DEMO_SCENE"); scene && *scene) {
        RunDemoScene(scene);
        return;
    }
    if (const char* perf = std::getenv("PROYECTHOR_PERF"); perf && *perf == '1') {
        RunPerfProbe();
        return;
    }
    if (const char* perf = std::getenv("PROYECTHOR_PERF"); perf && *perf == '2') {
        RunBibleStress();
        return;
    }
    // Comprobación automática de actualizaciones, en segundo plano y sin molestar:
    // si hay una versión nueva aparece el aviso "⬆ Actualización" en la barra superior.
    slint::Timer::single_shot(std::chrono::seconds(4), [this]() { CheckGitHubUpdatesAsync(); });
    // Novedades de la versión recién instalada (una sola vez por versión).
    slint::Timer::single_shot(std::chrono::milliseconds(1500), [this]() { MaybeShowWhatsNew(); });
}

namespace {
// Las notas se escriben como texto ("### Sección" y "• [TIPO] cambio"); aquí se separan para dibujarlas.
void AppendNoteLines(const std::string& notes, std::vector<NoteLine>& out) {
    std::istringstream in(notes);
    std::string line;
    while (std::getline(in, line)) {
        if (line.empty()) continue;
        NoteLine n;
        n.kind = 2;
        if (line.rfind("> ", 0) == 0) {
            n.kind = 3;   // resumen destacado
            line.erase(0, 2);
        } else if (line.rfind("### ", 0) == 0) {
            n.kind = 1;
            line.erase(0, 4);
        } else {
            static const std::string kBullet = "• ";
            if (line.rfind(kBullet, 0) == 0) line.erase(0, kBullet.size());
            const auto close = line.find("] ");
            if (!line.empty() && line[0] == '[' && close != std::string::npos) {
                const std::string tag = line.substr(1, close - 1);
                n.tag  = slint::SharedString(tag);
                n.tone = (tag == "NUEVO" || tag == "NEW") ? 1 : (tag == "MEJORA" || tag == "IMPROVED") ? 2
                       : (tag == "CORREGIDO" || tag == "FIXED") ? 3 : (tag == "CAMBIO" || tag == "CHANGED") ? 4 : 0;
                line.erase(0, close + 2);
            }
        }
        n.text = slint::SharedString(line);
        out.push_back(n);
    }
}
} // namespace

void SlintApp::MaybeShowWhatsNew() {
    if (!m_WhatsNewPending) return;
    if (m_Main->get_welcome_open()) return;   // no se apilan sobre la bienvenida inicial
    // En plena proyección no se molesta: queda pendiente para la próxima apertura.
    if (m_ProjectorVisible || m_StageVisible) return;
    const auto& reg = ProyecThor::UI::GetPatchNotesRegistry();
    const bool en = (m_UiLanguage == "en");
    for (const auto& r : reg) {
        if (std::string(r.version) != PROYECTHOR_VERSION_STRING) continue;
        const bool hasEn = en && r.summaryEn[0] != '\0';
        m_Main->set_whatsnew_version(slint::SharedString(PROYECTHOR_VERSION_STRING));
        m_Main->set_whatsnew_badge(slint::SharedString(hasEn ? r.modalBadgeEn : r.modalBadge));
        std::vector<NoteLine> lines;
        AppendNoteLines(hasEn ? r.summaryEn : r.summary, lines);
        m_Main->set_whatsnew_lines(std::make_shared<slint::VectorModel<NoteLine>>(std::move(lines)));
        m_Main->set_whatsnew_open(true);
        break;
    }
    // Se marca como visto aunque no haya entrada (no se vuelve a intentar).
    m_WhatsNewPending = false;
    SavePersistedState();
}

// ── Medición de rendimiento (PROYECTHOR_PERF=1) ──────────────────────────────
// Recorre las secciones dos veces (en frío y en caliente) y escribe en stderr
// cuánto tarda el código C++ del cambio y cuánto hasta el primer fotograma.
void SlintApp::RunPerfProbe() {
    using clk = std::chrono::steady_clock;
    struct State {
        std::vector<int> tabs{13, 0, 1, 2, 9, 10, 4, 15, 14, 5, 8, 6, 17, 7, 11, 12};
        size_t i = 0;
        int pass = 0;
        clk::time_point t0;
        double syncMs = 0;
        bool waiting = false;
        double total[2] = {0, 0};
    };
    auto st = std::make_shared<State>();
    auto logProc = [](const char* what) { PerfLog(what); };
    m_Main->window().set_rendering_notifier([st](slint::RenderingState s, slint::GraphicsAPI) {
        if (s != slint::RenderingState::AfterRendering || !st->waiting) return;
        st->waiting = false;
        const double frameMs = std::chrono::duration<double, std::milli>(clk::now() - st->t0).count();
        st->total[st->pass] += frameMs;
        std::fprintf(stderr, "[perf] pass=%d tab=%2d cpp=%7.1fms frame=%7.1fms\n",
                     st->pass, st->tabs[st->i], st->syncMs, frameMs);
    });
    auto step = std::make_shared<std::function<void()>>();
    *step = [this, st, step, logProc]() {
        if (st->waiting) std::fprintf(stderr, "[perf] tab=%d sin fotograma\n", st->tabs[st->i]);
        // avanzar
        static bool first = true;
        if (!first) {
            if (++st->i >= st->tabs.size()) {
                std::fprintf(stderr, "[perf] pass=%d total=%.1fms\n", st->pass, st->total[st->pass]);
                st->i = 0;
                if (++st->pass >= 2) { logProc("fin"); slint::quit_event_loop(); return; }
            }
        }
        first = false;
        const int tab = st->tabs[st->i];
        st->waiting = true;
        st->t0 = clk::now();
        m_Main->set_active_tab(tab);
        m_Main->invoke_tab_changed(tab);
        st->syncMs = std::chrono::duration<double, std::milli>(clk::now() - st->t0).count();
        m_Main->window().request_redraw();
        slint::Timer::single_shot(std::chrono::milliseconds(700), [step]() { (*step)(); });
    };
    slint::Timer::single_shot(std::chrono::milliseconds(1500), [step]() { (*step)(); });
}

// PROYECTHOR_PERF=2: carga todas las Biblias en bucle y busca palabras comunes,
// midiendo cuánto bloquea cada operación el hilo de la interfaz y la RAM.
void SlintApp::RunBibleStress() {
    using clk = std::chrono::steady_clock;
    auto ms = [](clk::time_point a) { return std::chrono::duration<double, std::milli>(clk::now() - a).count(); };
    if (m_BiblePaths.empty()) ScanBibles();
    m_Main->set_active_tab(1);
    m_Main->invoke_tab_changed(1);
    std::fprintf(stderr, "[bible] %zu versiones\n", m_BiblePaths.size());
    PerfLog("[bible] inicio");
    const char* words[] = {"amor", "Dios", "the", "e", "\"en el principio\"", "zzzz"};
    for (int round = 0; round < 3; ++round) {
        for (int v = 0; v < static_cast<int>(m_BiblePaths.size()); ++v) {
            auto t0 = clk::now();
            LoadSelectedBible(v);
            const double load = ms(t0);
            double worst = 0;
            std::string worstW;
            for (const char* w : words) {
                auto t1 = clk::now();
                RunBibleWordSearch(w);
                const double d = ms(t1);
                if (d > worst) { worst = d; worstW = w; }
            }
            std::fprintf(stderr, "[bible] ronda %d %-32s carga=%7.1fms busqueda_max=%7.1fms (%s) libros=%zu\n", round,
                         PathToUtf8(fs::path(m_BiblePaths[v]).filename()).c_str(), load, worst, worstW.c_str(), m_Bible.books.size());
        }
        PerfLog("[bible] fin de ronda");
    }
    // Varias citas a la vez (RVR1960): debe listar 1 + 1 + 3 versículos, marcados y sin proyectar.
    for (int v = 0; v < static_cast<int>(m_BiblePaths.size()); ++v)
        if (m_BiblePaths[v].find("RVR1960.xml") != std::string::npos) { LoadSelectedBible(v); break; }
    const bool okMulti = RunBibleMultiRef("Juan 3:16; Romanos 8:28; Salmos 23:1-3; Zzz 1:1");
    std::fprintf(stderr, "[bible] multi-cita ok=%d resultados=%zu seleccionados=%zu\n", okMulti,
                 m_BibleWordHits.size(), static_cast<size_t>(std::count(m_BibleWordSel.begin(), m_BibleWordSel.end(), 1)));
    for (const auto& h : m_BibleWordHits)
        std::fprintf(stderr, "[bible]   %s %d:%d -> %.50s\n", m_Bible.books[h.book].name.c_str(),
                     m_Bible.books[h.book].chapters[h.chapter].number,
                     m_Bible.books[h.book].chapters[h.chapter].verses[h.verse].number, h.match.c_str());
    slint::quit_event_loop();
}

// ── Modo demo (solo para capturas de la web) ─────────────────────────────────
void SlintApp::RunDemoScene(const std::string& scene) {
    m_Main->set_tutorial_modal_open(false);
    m_Main->window().set_fullscreen(true);

    auto after = [this](int ms, std::function<void()> fn) {
        slint::Timer::single_shot(std::chrono::milliseconds(ms), std::move(fn));
    };
    // PROYECTHOR_AUTO_TEST=1: arranca con DetectionAuto en marcha (pruebas).
    if (std::getenv("PROYECTHOR_AUTO_TEST")) {
        after(2000, [this]() {
            m_Main->set_auto_songs_detect_auto(true);
            m_Main->set_auto_songs_by_text(false);
            m_Main->set_listen_mic(false);
            StartAutoSongs();
        });
    }
    // PROYECTHOR_DEMO_SHOT=<archivo.ppm>: la ventana se guarda sola y la app se cierra.
    if (const char* shot = std::getenv("PROYECTHOR_DEMO_SHOT"); shot && *shot) {
        after(7000, [this, path = std::string(shot)]() {
            if (const auto img = m_Main->window().take_snapshot()) {
                std::ofstream out(path, std::ios::binary);
                out << "P6\n" << img->width() << " " << img->height() << "\n255\n";
                for (const auto& px : *img) out.put(static_cast<char>(px.r)).put(static_cast<char>(px.g)).put(static_cast<char>(px.b));
            }
            slint::quit_event_loop();
        });
    }
    // Pone de fondo la imagen del dock cuyo título contiene `name` (si existe).
    auto demoBackground = [this](const std::string& name) {
        for (size_t i = 0; i < m_BgDockModel->row_count(); ++i) {
            auto row = m_BgDockModel->row_data(i);
            if (row && std::string(row->title).find(name) != std::string::npos) {
                SelectDockBackground(static_cast<int>(i));
                return;
            }
        }
    };
    // Abre la canción de ejemplo (o la primera) y proyecta su 2.ª diapositiva.
    auto songOnAir = [this, after, demoBackground](bool pinned) {
        m_Main->set_active_tab(0);
        after(400, [this, pinned, after, demoBackground]() {
            int pick = 0;
            for (int i = 0; i < static_cast<int>(m_FilteredIndices.size()); ++i) {
                if (m_AllEntries[m_FilteredIndices[i]].title.find("de ejemplo") != std::string::npos) { pick = i; break; }
            }
            if (!m_FilteredIndices.empty()) {
                m_Main->set_selected_library_index(pick);
                SelectLibraryItem(pick);
            }
            demoBackground("splash_bg2");
            m_Main->set_live_pinned(pinned);
            after(300, [this]() {
                const int idx = m_SlidesModel->row_count() > 1 ? 1 : 0;
                m_Main->set_active_slide_index(idx);
                ProjectSlide(idx);
            });
        });
    };

    if (scene == "autosongs") {
        m_Main->set_active_tab(18);
    } else if (scene == "songs") {
        songOnAir(true);
    } else if (scene == "sections") {
        songOnAir(true);
        after(1200, [this]() { m_Main->set_nav_expanded(true); });
    } else if (scene == "bible") {
        m_Main->set_active_tab(1);
        after(500, [this, demoBackground]() {
            m_Main->set_live_pinned(true);
            demoBackground("Azul profundo");
            NavigateBibleTo(42, 3, 16, 0);  // Juan 3:16
            ProjectSlide(std::max(0, m_Main->get_active_slide_index()));
        });
    } else if (scene == "media") {
        m_Main->set_active_tab(2);
        after(500, [this]() {
            if (!m_FilteredIndices.empty()) {
                m_Main->set_selected_library_index(0);
                SelectLibraryItem(0);
            }
        });
    } else if (scene == "services") {
        songOnAir(true);
        after(1200, [this]() { m_Main->invoke_run_action_demo("file.services"); });
    } else if (scene == "alerts") {
        songOnAir(true);
        after(1200, [this]() {
            m_Main->set_active_tab(17);
            const slint::SharedString msg = "Reunión de líderes al finalizar el servicio";
            m_Main->set_alert_input(msg);
            m_Main->invoke_send_public_alert(msg);
        });
    } else if (scene == "locked") {
        songOnAir(true);
        after(1200, [this]() { m_Main->set_output_locked(true); });
    } else if (scene == "shortcuts") {
        m_Main->set_settings_active_section(8);
        m_Main->set_active_tab(7);
    }
}

namespace {
// Ajustes > "Renderizador por software": archivo marcador junto a settings_slint.json.
// main_slint.cpp lo lee al arrancar (SoftwareRendererMarkerExists); efecto tras reiniciar.
fs::path SoftwareRendererMarkerPath() {
    return Utf8ToFsPath(ProyecThor::GetAppDataRoot()) / "software_renderer";
}
bool ReadSoftwareRendererMarker() {
    std::error_code ec;
    return fs::exists(SoftwareRendererMarkerPath(), ec);
}
void WriteSoftwareRendererMarker(bool on) {
    std::error_code ec;
    const fs::path marker = SoftwareRendererMarkerPath();
    if (on) {
        fs::create_directories(marker.parent_path(), ec);
        std::ofstream(marker, std::ios::trunc) << "1\n";
    } else {
        fs::remove(marker, ec);
    }
}
} // namespace

static int64_t SteadyMs() {
    return std::chrono::duration_cast<std::chrono::milliseconds>(
        std::chrono::steady_clock::now().time_since_epoch()).count();
}

// Se adelanta un poco para que la congregación llegue a leer.
static constexpr int64_t kLyricsLeadMs = 400;

void SlintApp::BindCallbacks() {
    m_Main->set_use_software_renderer(ReadSoftwareRendererMarker());
    m_Main->on_software_renderer_changed([this](bool on) {
        WriteSoftwareRendererMarker(on);
        AppendDebugLog(on ? "Renderizador por software activado (se aplica al reiniciar)."
                          : Tr("Renderizador por software desactivado (se aplica al reiniciar)."));
    });
    m_Main->on_tab_changed([this](int tab) {
        StopHoverVideoPreview();
        m_Main->set_bible_version_menu_open(false);
        m_Main->set_scale_menu_open(false);
        m_Main->set_library_menu_open(false);
        m_Main->set_design_menu_open(false);
        m_Main->set_net_menu_open(false);
        // Si C++ ya cambió de pestaña y la cargó (Dashboard, cola, importar...), este
        // aviso llega después: recargar aquí perdería la selección recién hecha.
        const bool alreadyLoaded = (tab == m_ActiveTab);
        m_ActiveTab = tab;
        if (!alreadyLoaded) {
            m_SearchQuery.clear();
            m_Main->set_search_query("");
        }
        if (SongEditorDirty()) {
            if (tab != 0) ShowToast(Tr("La canción en edición tiene cambios sin guardar: vuelve a Canciones para guardarla."), 2, 4000);
        } else {
            m_Main->set_song_editor_open(false);
        }
        m_OverlayEditorOpen = false;
        m_Main->set_overlay_editor_open(false);
        if (alreadyLoaded) return;
        if (tab == 13) {
            RefreshLibraryHub();
        } else if (tab == 0 || tab == 1 || tab == 2 || tab == 10) {
            LoadTabData(tab);
        } else if (tab == 5) {
            CheckFirewallStatusAsync();
        } else if (tab == 8) {
            RefreshCaptureDevices();
        } else if (tab == 9) {
            if (!m_MusicScanned) ScanMusicTracks();
        } else if (tab == 12 || tab == 7) {
            RefreshDebugInfo();
        } else if (tab == 14) {
            RefreshScreenMatrixModel();
        }
    });

    m_Main->on_bg_subtab_changed([this](int sub) {
        StopHoverVideoPreview();
        m_BgSubtab = sub;
        if (m_ActiveTab == 3) {
            LoadTabData(3);
        }
    });

    m_Main->on_search_changed([this](slint::SharedString q) {
        m_SearchQuery = std::string(q);
        // Debounce: RefreshLibraryModel lee las estrofas de cada canción;
        // en un HDD hacerlo en cada pulsación congela la UI.
        m_LibrarySearchTimer.start(slint::TimerMode::SingleShot, std::chrono::milliseconds(180),
            [this]() { RefreshLibraryModel(); });
        SearchOnlineSongs();
    });

    m_Main->on_library_item_selected([this](int idx) {
        if (m_ActiveTab == 0 && SongEditorDirty()) {
            // Volver a marcar la canción que se está editando mientras se decide.
            int editIdx = -1;
            for (int i = 0; i < static_cast<int>(m_FilteredIndices.size()); ++i) {
                if (m_AllEntries[m_FilteredIndices[i]].path == m_EditingSongPath) { editIdx = i; break; }
            }
            m_Main->set_selected_library_index(editIdx);
            GuardSongEditor([this, idx]() {
                m_Main->set_selected_library_index(idx);
                SelectLibraryItem(idx);
            });
            return;
        }
        SelectLibraryItem(idx);
    });

    m_Main->on_slide_clicked([this](int idx) {
        ProjectSlide(idx);
    });
    m_Main->on_slide_columns_changed([this](int) {
        RebuildSlideGridRows();
        SavePersistedState();
    });

    m_Main->on_next_slide([this]() {
        if (OutputLockBlocks()) return;
        if (m_ActiveTab == 1 && StepBiblePage(+1)) return;
        if (StepLiveSong(+1)) return;
        int count = static_cast<int>(m_SlidesModel->row_count());
        if (count <= 0) return;
        int cur = m_Main->get_active_slide_index();
        int next = (cur < 0) ? 0 : std::min(cur + 1, count - 1);
        m_Main->set_active_slide_index(next);
        ProjectSlide(next);
    });

    m_Main->on_prev_slide([this]() {
        if (OutputLockBlocks()) return;
        if (m_ActiveTab == 1 && StepBiblePage(-1)) return;
        if (StepLiveSong(-1)) return;
        int count = static_cast<int>(m_SlidesModel->row_count());
        if (count <= 0) return;
        int cur = m_Main->get_active_slide_index();
        int prev = std::max(cur - 1, 0);
        m_Main->set_active_slide_index(prev);
        ProjectSlide(prev);
    });

    // Song Editor (Título + Autor + Estrofas)
    m_Main->on_new_song_clicked([this]() { GuardSongEditor([this]() { OpenNewSongEditor(); }); });
    m_Main->on_edit_song_clicked([this]() { GuardSongEditor([this]() { OpenEditSongEditor(); }); });
    m_Main->on_save_song_clicked([this](slint::SharedString t, slint::SharedString a, slint::SharedString b) {
        SaveEditedSong(std::string(t), std::string(a), std::string(b));
    });
    m_Main->on_cancel_song_editor([this]() {
        GuardSongEditor([]() {});
    });
    m_Main->on_clean_song_text([this]() { CleanEditorSong(); });
    m_Main->on_search_song_lyrics([this]() { SearchSongLyrics(); });
    m_Main->on_apply_lyrics_hit([this](int i) { ApplyLyricsHit(i); });
    m_Main->on_close_lyrics_results([this]() {
        ++m_LyricsSearchGen;
        m_Main->set_lyrics_results_open(false);
    });
    BindAutoSongs();
    m_Main->on_set_lyrics_mode([this](int mode) { SetLyricsMode(mode); });
    m_Main->on_toggle_timing_record([this]() { ToggleTimingRecord(); });
    m_Main->on_cancel_timing_record([this]() {
        CancelTimingRecord();
        m_Main->set_lyrics_status("");
    });
    m_Main->on_start_lyrics([this]() { StartHybridSong(); });
    m_Main->on_toggle_lyrics_pause([this]() {
        m_Hybrid.TogglePause(SteadyMs());
        UpdateHybridStatus(SteadyMs());
    });
    m_Main->on_refresh_editor_blocks([this]() { RefreshEditorBlocks(); });
    m_Main->on_song_block_edited([this](int i, slint::SharedString t) { UpdateEditorBlock(i, std::string(t)); });
    m_Main->on_song_block_action([this](int i, int a) { EditorBlockAction(i, a); });
    m_Main->on_song_block_move([this](int a, int b) { MoveEditorBlock(a, b); });
    m_Main->on_song_block_restore([this]() { RestoreEditorBlock(); });
    m_Main->on_song_title_edited([this]() { UpdateTitleWarning(); });
    m_Main->on_search_online_changed([this]() { SearchOnlineSongs(); SavePersistedState(); });
    m_Main->on_open_online_song([this](int i) { OpenOnlineSong(i); });
    m_Main->on_undo_clean_song([this]() { UndoEditorClean(); });
    m_Main->on_song_clean_prefs_changed([this]() { SyncSongCleanFromUi(); SavePersistedState(); });
    m_Main->on_confirm_accepted([this]() {
        auto fn = std::move(m_ConfirmOk);
        m_ConfirmOk = nullptr;
        m_ConfirmCancel = nullptr;
        if (fn) fn();
    });
    m_Main->on_confirm_cancelled([this]() {
        auto fn = std::move(m_ConfirmCancel);
        m_ConfirmOk = nullptr;
        m_ConfirmCancel = nullptr;
        if (fn) fn();
    });

    // Service Queue (Letras, Videos, Overlays) & Song Playlists
    m_Main->on_add_current_to_queue([this]() { AddCurrentToQueue(); });
    m_Main->on_queue_item_clicked([this](int idx) { ActivateQueueItem(idx); });
    m_Main->on_queue_move_item([this](int cat, int from, int to) { MoveQueueItem(cat, from, to); });
    m_Main->on_queue_remove_item([this](int cat, int idx) { RemoveQueueItem(cat, idx); });
    // Cultos y plantillas
    m_Main->on_service_refresh([this]() { RefreshServiceLists(); });
    m_Main->on_service_save([this](slint::SharedString n) {
        std::string err;
        if (SaveServiceFile(std::string(n), m_ServiceFolder, err)) {
            m_CurrentServiceName = std::string(n);
            m_CurrentServiceFolder = m_ServiceFolder;
            m_Main->set_current_service_name(n);
            SetServiceDirty(false);
            m_Main->set_service_status(slint::SharedString(Tr("Playlist «") + std::string(n) + "» guardada."));
            RefreshServiceLists();
        } else {
            m_Main->set_service_status(slint::SharedString(err));
        }
    });
    m_Main->on_service_open([this](slint::SharedString p) {
        if (OpenServiceFile(std::string(p), false)) {
            m_Main->set_service_dialog_open(false);
        } else {
            m_Main->set_service_status(Tr("No se pudo abrir la playlist (archivo dañado o movido)."));
        }
    });
    m_Main->on_service_open_folder([this](slint::SharedString p) { OpenServiceFolderPath(std::string(p)); });
    m_Main->on_service_folder_up([this]() {
        const auto pos = m_ServiceFolder.find_last_of('/');
        OpenServiceFolder(pos == std::string::npos ? std::string() : m_ServiceFolder.substr(0, pos));
    });
    m_Main->on_service_new_folder([this](slint::SharedString n) {
        m_Main->set_service_status(CreateServiceFolder(std::string(n)) ? Tr("Carpeta creada.") : Tr("No se pudo crear la carpeta."));
        RefreshServiceLists();
    });
    m_Main->on_service_move_here([this](slint::SharedString p) {
        m_Main->set_service_status(MoveServiceFile(std::string(p)) ? Tr("Playlist movida.") : Tr("No se pudo mover la playlist."));
        RefreshServiceLists();
    });
    m_Main->on_service_delete([this](slint::SharedString p) {
        if (DeleteServiceFile(std::string(p))) {
            m_Main->set_service_status(Tr("Eliminado."));
        } else {
            m_Main->set_service_status(Tr("No se pudo eliminar."));
        }
        RefreshServiceLists();
    });
    m_Main->on_service_new_empty([this]() {
        m_ServiceLoading = true;
        m_ServiceQueue.LoadJson("{}", true);   // vacía el culto; las citas del pósit se conservan
        ResetVideoQueuePlayback();
        RefreshQueueModel();
        RefreshVideoQueueModel();
        RefreshOverlayQueueModel();
        m_ServiceLoading = false;
        m_CurrentServiceName.clear();
        m_Main->set_current_service_name("");
        SetServiceDirty(false);
        m_Main->set_service_name_input("");
        m_Main->set_service_status(Tr("Cola vacía lista para una playlist nueva."));
    });
    // Ctrl+S: guarda el culto abierto; si aún no tiene nombre, abre el diálogo
    m_Main->on_service_quick_save([this]() {
        if (m_CurrentServiceName.empty()) {
            m_Main->set_service_status("");
            m_Main->set_service_name_input("");
            RefreshServiceLists();
            m_Main->set_service_dialog_open(true);
            return;
        }
        std::string err;
        if (SaveServiceFile(m_CurrentServiceName, m_CurrentServiceFolder, err)) SetServiceDirty(false);
        else AppendDebugLog("Guardar culto: " + err);
    });
    m_Main->on_clear_queue([this]() {
        // Vacía las tres pestañas de la lista principal (letras/música, Biblia, documentos).
        const int cnt = m_ServiceQueue.Count(pcore::QueueCategory::Songs) +
                        m_ServiceQueue.Count(pcore::QueueCategory::Bible) +
                        m_ServiceQueue.Count(pcore::QueueCategory::Documents);
        if (cnt == 0) return;
        AskConfirm(Tr("Vaciar cola de letras"),
                   Tr("Se quitarán los ") + std::to_string(cnt) + Tr(" elementos de la cola. ¿Continuar?"),
                   Tr("Vaciar cola"), true, [this]() {
                       m_ServiceQueue.ClearCategory(pcore::QueueCategory::Songs);
                       m_ServiceQueue.ClearCategory(pcore::QueueCategory::Bible);
                       m_ServiceQueue.ClearCategory(pcore::QueueCategory::Documents);
                       RefreshQueueModel();
                   });
    });
    // Vaciar solo una pestaña de la cola (0 letras/música, 3 Biblia, 4 documentos)
    m_Main->on_clear_queue_kind([this](int cat) {
        const pcore::QueueCategory ccat = LibraryCategoryFromUi(cat);
        const int cnt = m_ServiceQueue.Count(ccat);
        if (cnt == 0) return;
        AskConfirm(Tr("Vaciar cola"), Tr("Se quitarán ") + std::to_string(cnt) + Tr(" elementos de esta pestaña. ¿Continuar?"),
                   Tr("Vaciar"), true, [this, ccat]() {
                       m_ServiceQueue.ClearCategory(ccat);
                       RefreshQueueModel();
                   });
    });
    m_Main->on_add_overlay_to_queue([this]() { AddSelectedOverlayToQueue(); });
    m_Main->on_overlay_queue_clicked([this](int idx) { ToggleOverlayQueueItem(idx); });
    m_Main->on_clear_overlay_queue([this]() {
        if (m_ServiceQueue.Count(pcore::QueueCategory::Overlays) == 0) return;
        AskConfirm(Tr("Vaciar cola de overlays"), Tr("Se quitarán todos los overlays de la cola. ¿Continuar?"),
                   Tr("Vaciar cola"), true, [this]() {
                       m_ServiceQueue.ClearCategory(pcore::QueueCategory::Overlays);
                       RefreshOverlayQueueModel();
                   });
    });
    m_Main->on_create_song_playlist([this](slint::SharedString name) {
        CreateSongPlaylist(std::string(name));
    });
    m_Main->on_select_song_playlist([this](int idx) { SelectSongPlaylist(idx); });
    m_Main->on_toggle_playlist_filter([this]() { TogglePlaylistFilter(); });
    m_Main->on_add_song_to_playlist([this]() { AddSelectedSongToPlaylist(); });
    m_Main->on_send_playlist_to_queue([this]() { SendActivePlaylistToQueue(); });
    m_Main->on_library_sort_changed([this](int) { RefreshLibraryModel(); });
    m_Main->on_media_kind_filter_changed([this](int) { RefreshLibraryModel(); });
    // Reordenar / quitar canciones de la playlist que se está viendo.
    m_Main->on_playlist_move_song([this](slint::SharedString path, int delta) {
        if (m_ActiveSongPlaylistIdx < 0 || m_ActiveSongPlaylistIdx >= static_cast<int>(m_SongPlaylists.size())) return;
        auto& v = m_SongPlaylists[m_ActiveSongPlaylistIdx].songPaths;
        auto it = std::find(v.begin(), v.end(), std::string(path));
        if (it == v.end()) return;
        const int from = static_cast<int>(it - v.begin());
        const int to = from + delta;
        if (to < 0 || to >= static_cast<int>(v.size())) return;
        std::swap(v[from], v[to]);
        SaveSongPlaylists();
        RefreshLibraryModel();
    });
    m_Main->on_playlist_remove_song([this](slint::SharedString path) {
        if (m_ActiveSongPlaylistIdx < 0 || m_ActiveSongPlaylistIdx >= static_cast<int>(m_SongPlaylists.size())) return;
        auto& pl = m_SongPlaylists[m_ActiveSongPlaylistIdx];
        const auto before = pl.songPaths.size();
        pl.songPaths.erase(std::remove(pl.songPaths.begin(), pl.songPaths.end(), std::string(path)), pl.songPaths.end());
        if (pl.songPaths.size() == before) return;
        m_Main->set_active_playlist_song_count(static_cast<int>(pl.songPaths.size()));
        SaveSongPlaylists();
        RefreshLibraryModel();
        ShowToast(Tr("Quitada de «") + pl.name + "»", 0, 1600);
    });
    m_Main->on_delete_song_playlist([this](int idx) {
        if (idx < 0 || idx >= static_cast<int>(m_SongPlaylists.size())) return;
        AskConfirm(Tr("Borrar playlist"),
                   Tr("¿Borrar la playlist «") + m_SongPlaylists[idx].name + Tr("»? Las canciones no se eliminan."),
                   Tr("Borrar playlist"), true, [this, idx]() { DeleteSongPlaylist(idx); });
    });

    // Bible Fullscreen
    m_Main->on_cycle_bible_version([this]() {
        if (m_BiblePaths.empty()) return;
        m_CurrentBibleVersionIdx = (m_CurrentBibleVersionIdx + 1) % static_cast<int>(m_BiblePaths.size());
        LoadSelectedBible(m_CurrentBibleVersionIdx);
    });
    m_Main->on_bible_version_selected([this](int idx) {
        LoadSelectedBible(idx);
    });
    BindBibleExtras();
    m_Main->on_import_bible_clicked([this]() { ImportFileAsync(false); });
    m_Main->on_bible_search_submitted([this](slint::SharedString q) { SearchBible(std::string(q)); });
    m_Main->on_bible_search_edited([this](slint::SharedString q) { OnBibleSearchEdited(std::string(q)); });
    m_Main->on_bible_filter_changed([this](int) {
        RefreshBibleBooks();
        // Mantiene resaltado el libro abierto si sigue visible con el nuevo filtro.
        auto it = std::find(m_BibleFilteredBookIndices.begin(), m_BibleFilteredBookIndices.end(), m_CurrentBibleBookIdx);
        m_Main->set_selected_bible_book_idx(it != m_BibleFilteredBookIndices.end()
            ? static_cast<int>(it - m_BibleFilteredBookIndices.begin()) : -1);
    });
    m_Main->on_bible_book_selected([this](int idx) { SelectBibleBook(idx); });
    m_Main->on_bible_chapter_changed([this](int chap) {
        if (m_CurrentBibleBookIdx >= 0) {
            LoadBibleChapter(m_CurrentBibleBookIdx, chap);
        }
    });
    m_Main->on_bible_favorite_current([this]() { AddCurrentVerseToFavorites(); });
    m_Main->on_bible_suggestion_accepted([this](int idx) { AcceptBibleSuggestion(idx); });
    m_Main->on_bible_word_search_edited([this](slint::SharedString q) {
        // Debounce: busca 180 ms después de la última tecla para no recorrer
        // la Biblia entera en cada pulsación.
        std::string query(q);
        m_BibleWordTimer.start(slint::TimerMode::SingleShot, std::chrono::milliseconds(180),
            [this, query]() { RunBibleWordSearch(query); });
    });
    m_Main->on_bible_word_hit_clicked([this](int idx, bool project) { OpenBibleWordHit(idx, project); });
    m_Main->on_bible_note_edited([this](slint::SharedString t) {
        m_BibleNoteText = std::string(t);
        // Debounce: sincroniza la cola 400 ms después de la última tecla.
        m_BibleNoteTimer.start(slint::TimerMode::SingleShot, std::chrono::milliseconds(400),
            [this]() { SyncBibleNoteToQueue(); SavePersistedState(); });
    });
    m_Main->on_bible_note_reset_shown([this]() {
        m_BibleNoteShown.clear();
        RefreshQueueModel();
    });
    m_Main->on_bible_verse_edit([this](int idx) { OpenBibleVerseEditor(idx); });
    m_Main->on_bible_verse_edit_save([this](slint::SharedString t) { SaveBibleVerseEdit(std::string(t), false); });
    m_Main->on_bible_verse_edit_restore([this]() { SaveBibleVerseEdit("", true); });
    m_Main->on_bible_verse_favorite([this](int idx) {
        auto slide = m_SlidesModel->row_data(idx);
        if (!slide) return;
        for (size_t i = 0; i < m_BibleFavoritesModel->row_count(); ++i) {
            if (auto f = m_BibleFavoritesModel->row_data(i); f && f->badge == slide->badge) {
                m_BibleFavoritesModel->erase(i); // segundo clic: lo quita
                return;
            }
        }
        m_BibleFavoritesModel->insert(0, *slide);
    });
    m_Main->on_bible_history_clicked([this](int idx) {
        if (auto item = m_BibleHistoryModel->row_data(idx)) {
            // Varios versículos: se reabre el capítulo y se proyectan juntos (paginados).
            const auto rq = ProyecThor::Bible::ParseReference(m_Bible, std::string(item->ref_text));
            if (rq.looksLikeReference && rq.chapter >= 1 && (rq.verseEnd > rq.verse || rq.ranges.size() > 1)) {
                ProjectBibleQuery(rq.bookCandidates.front(), rq);
                return;
            }
            m_RawLiveText = std::string(item->body);
            m_RawLiveRef  = std::string(item->ref_text);
            m_LiveIsBible = true;
            m_LiveBiblePart = 0;
            for (int i = 0; i < static_cast<int>(m_Screens.size()); ++i) {
                if (!IsScreenTargeted(i)) continue;
                SetScreenLiveText(m_Screens[i], m_RawLiveText, m_RawLiveRef, true);
            }
            UpdateBibleLiveIndex();
            SyncScreenOutputs();
            TriggerSlideTransition();
        }
    });
    m_Main->on_bible_favorite_clicked([this](int idx) {
        if (auto item = m_BibleFavoritesModel->row_data(idx)) {
            // Varios versículos: se reabre el capítulo y se proyectan juntos (paginados).
            const auto rq = ProyecThor::Bible::ParseReference(m_Bible, std::string(item->ref_text));
            if (rq.looksLikeReference && rq.chapter >= 1 && (rq.verseEnd > rq.verse || rq.ranges.size() > 1)) {
                ProjectBibleQuery(rq.bookCandidates.front(), rq);
                return;
            }
            m_RawLiveText = std::string(item->body);
            m_RawLiveRef  = std::string(item->ref_text);
            m_LiveIsBible = true;
            m_LiveBiblePart = 0;
            for (int i = 0; i < static_cast<int>(m_Screens.size()); ++i) {
                if (!IsScreenTargeted(i)) continue;
                SetScreenLiveText(m_Screens[i], m_RawLiveText, m_RawLiveRef, true);
            }
            UpdateBibleLiveIndex();
            SyncScreenOutputs();
            TriggerSlideTransition();
        }
    });

    // Selección múltiple de versículos, páginas y filtros de búsqueda
    m_Main->on_bible_verse_modified_click([this](int idx, bool shift, bool ctrl) { BibleSelectClick(idx, shift, ctrl); });
    m_Main->on_bible_extend_selection([this](int delta) { BibleExtendSelection(delta); });
    m_Main->on_bible_sel_project([this]() {
        if (m_BibleSelVerses.empty() || m_CurrentBibleBookIdx < 0) return;
        const std::vector<int> sel = m_BibleSelVerses;
        ProjectBibleVerses(m_CurrentBibleBookIdx, m_CurrentBibleChapter, sel);
    });
    m_Main->on_bible_sel_queue([this]() { QueueBibleSelection(); });
    m_Main->on_bible_sel_favorite([this]() { FavoriteBibleSelection(); });
    m_Main->on_bible_sel_clear([this]() {
        m_BibleSelAnchor = m_BibleSelCursor = -1;
        SetBibleSelection({}, false);
    });
    m_Main->on_bible_page_step([this](int delta) {
        if (OutputLockBlocks()) return;
        StepBiblePage(delta);
    });
    m_Main->on_bible_chapter_step([this](int delta) { BibleChapterStep(delta); });
    m_Main->on_bible_book_filter_edited([this](slint::SharedString t) {
        RefreshBibleBooks(std::string(t));
        auto it = std::find(m_BibleFilteredBookIndices.begin(), m_BibleFilteredBookIndices.end(), m_CurrentBibleBookIdx);
        m_Main->set_selected_bible_book_idx(it != m_BibleFilteredBookIndices.end()
            ? static_cast<int>(it - m_BibleFilteredBookIndices.begin()) : -1);
    });
    m_Main->on_bible_book_filter_accepted([this]() {
        // Enter en el filtro de libros abre el primero de la lista.
        if (!m_BibleFilteredBookIndices.empty()) SelectBibleBook(0);
    });
    m_Main->on_bible_word_options_changed([this]() {
        const std::string wq(m_Main->get_bible_word_query());
        if (!wq.empty()) RunBibleWordSearch(wq);
    });
    m_Main->on_bible_word_hit_toggle([this](int idx) {
        if (idx < 0 || idx >= static_cast<int>(m_BibleWordSel.size())) return;
        m_BibleWordSel[idx] = m_BibleWordSel[idx] ? 0 : 1;
        m_BibleWordSelModel->set_row_data(idx, m_BibleWordSel[idx] != 0);
        UpdateBibleWordSelection();
    });
    m_Main->on_bible_word_sel_all([this](bool on) {
        for (size_t i = 0; i < m_BibleWordSel.size(); ++i) {
            m_BibleWordSel[i] = on ? 1 : 0;
            m_BibleWordSelModel->set_row_data(i, on);
        }
        UpdateBibleWordSelection();
    });
    m_Main->on_bible_word_sel_queue([this]() { QueueBibleWordSelection(); });

    // Media Preview, Hover Video Preview & Video Queue
    // Vista previa al pasar el ratón: espera 300 ms quieto sobre la fila, así barrer
    // la lista con el ratón no arranca/para un decodificador por cada fila.
    m_Main->on_library_item_hovered([this](int filteredIdx) {
        m_HoverDelayTimer.stop();
        if (filteredIdx < 0 || filteredIdx >= static_cast<int>(m_FilteredIndices.size())) {
            StopHoverVideoPreview();
            return;
        }
        const auto& entry = m_AllEntries[m_FilteredIndices[filteredIdx]];
        if ((m_ActiveTab == 2 || (m_ActiveTab == 3 && m_BgSubtab == 0)) && entry.isVideo) {
            const std::string path = entry.path;
            m_HoverDelayTimer.start(slint::TimerMode::SingleShot, std::chrono::milliseconds(300),
                                    [this, path]() { StartHoverVideoPreview(path); });
        } else {
            StopHoverVideoPreview();
        }
    });
    m_Main->on_dock_bg_hovered([this](int idx) {
        m_HoverDelayTimer.stop();
        if (idx < 0 || idx >= static_cast<int>(m_BgDockEntries.size())) {
            StopHoverVideoPreview();
            return;
        }
        const auto& entry = m_BgDockEntries[idx];
        if (entry.isVideo) {
            const std::string path = entry.path;
            m_HoverDelayTimer.start(slint::TimerMode::SingleShot, std::chrono::milliseconds(300),
                                    [this, path]() { StartHoverVideoPreview(path); });
        } else {
            StopHoverVideoPreview();
        }
    });
    m_Main->on_project_selected_media([this]() { ProjectSelectedMedia(); });
    m_Main->on_add_selected_to_video_queue([this]() { AddSelectedToVideoQueue(); });
    m_Main->on_toggle_video_queue_play([this]() { ToggleVideoQueuePlay(); });
    m_Main->on_prev_video_queue([this]() { PrevVideoQueueItem(); });
    m_Main->on_next_video_queue([this]() { NextVideoQueueItem(); });
    m_Main->on_play_video_queue_item([this](int idx) { PlayVideoQueueIndex(idx); });
    m_Main->on_move_video_queue_item([this](int from, int to) { MoveVideoQueueItem(from, to); });
    m_Main->on_remove_video_queue_item([this](int idx) { RemoveVideoQueueItem(idx); });
    m_Main->on_clear_video_queue([this]() {
        const int cnt = m_ServiceQueue.Count(pcore::QueueCategory::Videos);
        if (cnt == 0) return;
        AskConfirm(Tr("Vaciar cola de vídeos"),
                   Tr("Se quitarán los ") + std::to_string(cnt) + Tr(" elementos de la cola de vídeos. ¿Continuar?"),
                   Tr("Vaciar cola"), true, [this]() { ClearVideoQueue(); });
    });

    // Live Output, Freeze, Scaling/FSR & Manual Scan
    m_Main->on_toggle_audience([this]() { ToggleAudienceWindow(); });
    m_Main->on_close_audience_if_open([this]() {
        if (m_ProjectorVisible) ToggleAudienceWindow();
    });
    m_Projector->on_close_requested([this]() {
        if (m_ProjectorVisible) ToggleAudienceWindow();
    });
    m_Projector->on_next_slide_requested([this]() {
        if (OutputLockBlocks()) return;
        if (m_ActiveTab == 10 && !m_DocPagePaths.empty()) {
            int next = std::min(static_cast<int>(m_DocPagePaths.size()) - 1, m_ActiveDocPageIdx + 1);
            m_Main->set_active_doc_page_idx(next);
            ProjectDocPage(next);
            return;
        }
        if (m_ActiveTab == 1 && StepBiblePage(+1)) return;
        if (StepLiveSong(+1)) return;
        int count = static_cast<int>(m_SlidesModel->row_count());
        if (count <= 0) return;
        int cur = m_Main->get_active_slide_index();
        int next = (cur < 0) ? 0 : std::min(cur + 1, count - 1);
        m_Main->set_active_slide_index(next);
        ProjectSlide(next);
    });
    m_Projector->on_prev_slide_requested([this]() {
        if (OutputLockBlocks()) return;
        if (m_ActiveTab == 10 && !m_DocPagePaths.empty()) {
            int prev = std::max(0, m_ActiveDocPageIdx - 1);
            m_Main->set_active_doc_page_idx(prev);
            ProjectDocPage(prev);
            return;
        }
        if (m_ActiveTab == 1 && StepBiblePage(-1)) return;
        if (StepLiveSong(-1)) return;
        int count = static_cast<int>(m_SlidesModel->row_count());
        if (count <= 0) return;
        int cur = m_Main->get_active_slide_index();
        int prev = std::max(cur - 1, 0);
        m_Main->set_active_slide_index(prev);
        ProjectSlide(prev);
    });
    m_Main->on_toggle_stage([this]() { ToggleStageWindow(); });
    m_Stage->on_close_requested([this]() {
        if (m_StageVisible) ToggleStageWindow();
    });
    m_Main->on_toggle_freeze([this]() { ToggleFreeze(); });
    m_Main->on_scale_mode_changed([this](int mode) { ApplyScalingMode(mode); });
    m_Main->on_output_res_changed([this](int preset) { ApplyOutputResolution(preset); });
    m_Main->on_target_fps_changed([this](int fps) { ApplyTargetFps(fps); });
    m_Main->on_scan_libraries([this]() { ScanAllLibrariesManual(); });
    m_Main->on_bg_folder_entered([this](slint::SharedString rel) {
        StopHoverVideoPreview();
        m_BgCurrentRelDir = std::string(rel);
        m_BgDockNavOnly = true;   // solo navegación: reutilizar conteos de subcarpetas
        RefreshBgDock();
    });
    m_Main->on_bg_folder_up([this]() {
        StopHoverVideoPreview();
        if (!m_BgCurrentRelDir.empty()) {
            fs::path p = fs::path(m_BgCurrentRelDir).parent_path();
            m_BgCurrentRelDir = (p == "." || p.empty()) ? "" : p.generic_string();
        }
        m_BgDockNavOnly = true;
        RefreshBgDock();
    });
    m_Main->on_bg_folder_created([this](slint::SharedString name) {
        CreateBgSubfolder(std::string(name));
    });
    m_Main->on_clear_text([this]() { ClearText(); });
    m_Main->on_clear_background([this]() { ClearBackground(); });
    m_Main->on_clear_overlay([this]() { ClearOverlay(); });
    m_Main->on_clear_all([this]() { ClearAll(); });
    m_Main->on_cancel_pairing([this]() {
        m_MobileServer.CancelPairing();
        m_PairTimer.stop();
        m_Main->set_pair_visible(false);
    });
    m_Main->on_forget_phones([this]() {
        m_MobileServer.ForgetPairedPhones();
        SavePersistedState();
        ShowToast(Tr("Se olvidaron los celulares emparejados"), 1);
    });

    // Music Player (Tab 9 - independent audio)
    m_Main->on_music_track_clicked([this](int idx) {
        // Clic en la pista que suena: pausa / reanuda en vez de reiniciarla.
        if (idx == m_CurrentMusicIdx && m_MusicPlayer.IsPlaying()) {
            const bool next = !m_MusicPlayer.IsPaused();
            m_MusicPlayer.SetPause(next);
            m_Main->set_music_paused(next);
            return;
        }
        PlayMusicTrack(idx);
    });
    m_Main->on_music_toggle_pause([this]() {
        if (!m_MusicPlayer.IsPlaying() && !m_MusicEntries.empty()) {
            PlayMusicTrack(m_CurrentMusicIdx >= 0 ? m_CurrentMusicIdx : 0);
            return;
        }
        bool next = !m_MusicPlayer.IsPaused();
        m_MusicPlayer.SetPause(next);
        m_Main->set_music_paused(next);
    });
    m_Main->on_music_stop([this]() {
        m_MusicPlayer.Stop();
        ResetMusicNowPlaying();
    });
    m_Main->on_music_prev([this]() {
        if (m_MusicEntries.empty()) return;
        int n = static_cast<int>(m_MusicEntries.size());
        int target = (m_CurrentMusicIdx <= 0) ? (n - 1) : (m_CurrentMusicIdx - 1);
        PlayMusicTrack(target);
    });
    m_Main->on_music_next([this]() {
        if (m_MusicEntries.empty()) return;
        int n = static_cast<int>(m_MusicEntries.size());
        int target = m_Main->get_music_shuffle() ? RandomMusicIndex() : (m_CurrentMusicIdx + 1) % n;
        PlayMusicTrack(target);
    });
    m_Main->on_music_search_changed([this](slint::SharedString) { RebuildMusicGridRows(); });
    m_Main->on_library_key_nav([this](int delta) {
        if (m_ActiveTab != 0 && m_ActiveTab != 2) return;
        const int n = static_cast<int>(m_FilteredIndices.size());
        if (n == 0) return;
        const int cur = m_Main->get_selected_library_index();
        const int next = (cur < 0) ? (delta > 0 ? 0 : n - 1) : std::clamp(cur + delta, 0, n - 1);
        if (next == cur) return;
        m_Main->set_selected_library_index(next);
        SelectLibraryItem(next);
    });
    m_Main->on_music_key_nav([this](int delta) {
        if (m_MusicVisible.empty()) return;
        const int sel = m_Main->get_music_selected_index();
        auto it = std::find(m_MusicVisible.begin(), m_MusicVisible.end(), sel >= 0 ? sel : m_CurrentMusicIdx);
        int pos = (it == m_MusicVisible.end()) ? (delta > 0 ? -1 : static_cast<int>(m_MusicVisible.size()))
                                                : static_cast<int>(it - m_MusicVisible.begin());
        pos = std::clamp(pos + delta, 0, static_cast<int>(m_MusicVisible.size()) - 1);
        m_Main->set_music_selected_index(m_MusicVisible[pos]);
    });
    m_Main->on_music_key_activate([this]() {
        const int sel = m_Main->get_music_selected_index();
        if (sel < 0) { m_Main->invoke_music_toggle_pause(); return; }
        m_Main->invoke_music_track_clicked(sel);
    });
    m_Main->on_music_shuffle_toggled([this]() {
        const bool next = !m_Main->get_music_shuffle();
        m_Main->set_music_shuffle(next);
        // Si no suena nada, "Aleatorio" arranca una pista al azar.
        if (next && !m_MusicPlayer.IsPlaying() && !m_MusicEntries.empty()) PlayMusicTrack(RandomMusicIndex());
    });
    m_Main->on_music_toggle_loop([this]() {
        bool next = !m_Main->get_music_loop();
        m_Main->set_music_loop(next);
        // Sin reiniciar la pista: solo cambia el modo de repetición del reproductor.
        m_MusicPlayer.SetLoop(next);
        SavePersistedState();
    });
    m_Main->on_music_volume_changed([this](float v) { m_MusicPlayer.SetVolume(static_cast<int>(v)); });
    m_Main->on_music_seek_changed([this](float p) {
        m_MusicPlayer.SetPosition(p);
        m_LastMusicPos = p;
        m_LastMusicSec = -1;
    });
    m_Main->on_import_music_clicked([this]() { ImportFileAsync(false, false, 9); });
    m_Main->on_browse_music_folder([this]() { BrowseMusicFolderAsync(); });
    m_Main->on_add_music_folder([this](slint::SharedString p) { AddMusicScanFolder(std::string(p)); });
    m_Main->on_remove_music_folder([this](int idx) { RemoveMusicScanFolder(idx); });
    m_Main->on_browse_song_folder([this]() { BrowseSongFolderAsync(); });
    m_Main->on_add_song_folder([this](slint::SharedString p) { AddSongScanFolder(std::string(p)); });
    m_Main->on_remove_song_folder([this](int idx) { RemoveSongScanFolder(idx); });
    m_Main->on_browse_media_folder([this]() { BrowseMediaFolderAsync(); });
    m_Main->on_add_media_folder([this](slint::SharedString p) { AddMediaScanFolder(std::string(p)); });
    m_Main->on_remove_media_folder([this](int idx) { RemoveMediaScanFolder(idx); });
    m_Main->on_browse_bg_folder([this]() { BrowseBgFolderAsync(); });
    m_Main->on_add_bg_folder([this](slint::SharedString p) { AddBgScanFolder(std::string(p)); });
    m_Main->on_remove_bg_folder([this](int idx) { RemoveBgScanFolder(idx); });
    m_Main->on_music_eq_changed([this]() {
        ApplyMusicEqualizer(true);
        SavePersistedState();
    });
    m_Main->on_music_eq_preset_selected([this](int idx) {
        ApplyMusicEqPreset(idx);
        SavePersistedState();
    });
    m_Main->on_music_dynamic_eq_toggled([this](bool enabled) {
        if (!enabled) {
            for (int b = 0; b < 5; ++b) {
                m_DynEqOffsets[b] = 0.0f; m_DynEqApplied[b] = 0.0f;
                m_DynEqOffsetsModel->set_row_data(b, 0.0f);
            }
            m_DynEqMode.clear();
            m_Main->set_music_dynamic_eq_status(Tr("Inactiva — activa para nivelación y balance espectral adaptativo"));
        } else {
            m_Main->set_music_dynamic_eq_status(Tr("EQ Dinámica • Analizando señal..."));
        }
        ApplyMusicEqualizer(true);
        SavePersistedState();
    });
    m_Main->on_music_dynamic_eq_intensity_changed([this]() { SavePersistedState(); });
    // Efectos (reverb, eco, ensanchado): debounce para no reconstruir la cadena en cada paso del slider.
    m_Main->on_music_fx_changed([this]() {
        m_MusicFxTimer.start(slint::TimerMode::SingleShot, std::chrono::milliseconds(150), [this]() {
            ApplyMusicEffects();
            SavePersistedState();
        });
    });

    // Library Hub (Tab 13) quick jump actions
    m_Main->on_hub_open_song([this](slint::SharedString path) {
        std::string target(path);
        m_ActiveTab = 0;
        m_Main->set_active_tab(0);
        LoadTabData(0);
        for (int i = 0; i < static_cast<int>(m_FilteredIndices.size()); ++i) {
            if (m_AllEntries[m_FilteredIndices[i]].path == target) {
                m_Main->set_selected_library_index(i);
                SelectLibraryItem(i);
                break;
            }
        }
    });
    m_Main->on_hub_open_media([this](slint::SharedString path) {
        std::string target(path);
        m_ActiveTab = 2;
        m_Main->set_active_tab(2);
        LoadTabData(2);
        for (int i = 0; i < static_cast<int>(m_FilteredIndices.size()); ++i) {
            if (m_AllEntries[m_FilteredIndices[i]].path == target) {
                m_Main->set_selected_library_index(i);
                SelectLibraryItem(i);
                break;
            }
        }
    });
    m_Main->on_hub_play_music([this](int idx) {
        if (!m_MusicScanned) ScanMusicTracks();
        PlayMusicTrack(idx);
    });
    m_Main->on_hub_open_doc([this](slint::SharedString path) {
        std::string target(path);
        m_ActiveTab = 10;
        m_Main->set_active_tab(10);
        LoadTabData(10);
        for (int i = 0; i < static_cast<int>(m_FilteredIndices.size()); ++i) {
            if (m_AllEntries[m_FilteredIndices[i]].path == target) {
                m_Main->set_selected_library_index(i);
                SelectLibraryItem(i);
                break;
            }
        }
    });

    // Dashboard unificado (tab 13)
    m_Main->on_hub_search_changed([this](slint::SharedString q) {
        std::string query(q);
        m_HubSearchTimer.start(slint::TimerMode::SingleShot, std::chrono::milliseconds(180),
            [this, query]() { HubSetSearch(query); });
    });
    m_Main->on_hub_filter_changed([this](int filter) {
        HubApplyFilter(filter);
    });
    m_Main->on_hub_item_open([this](int kind, slint::SharedString path) {
        HandleItemOpenFromHub(kind, std::string(path));
    });
    m_Main->on_hub_item_project([this](int kind, slint::SharedString path) {
        HandleItemPlay(kind, std::string(path));
    });
    m_Main->on_hub_item_queue([this](int kind, slint::SharedString path) {
        HandleItemQueue(kind, std::string(path));
    });
    m_Main->on_hub_item_toggle_favorite([this](int kind, slint::SharedString path) {
        ToggleHubFavorite(kind, std::string(path));
    });

    // Documents (Tab 10)
    m_Main->on_doc_subtab_changed([this](int sub) {
        m_DocSubtab = std::clamp(sub, 0, 1);
        m_Main->set_doc_subtab(m_DocSubtab);
        if (m_ActiveTab == 10) {
            LoadTabData(10);
        }
    });
    m_Main->on_doc_page_clicked([this](int idx) { ProjectDocPage(idx); });
    m_Main->on_doc_prev_page([this]() {
        if (OutputLockBlocks()) return;
        if (m_DocPagePaths.empty()) return;
        int prev = std::max(0, m_ActiveDocPageIdx - 1);
        ProjectDocPage(prev);
    });
    m_Main->on_doc_next_page([this]() {
        if (OutputLockBlocks()) return;
        if (m_DocPagePaths.empty()) return;
        int next = std::min(static_cast<int>(m_DocPagePaths.size()) - 1, m_ActiveDocPageIdx + 1);
        ProjectDocPage(next);
    });
    m_Main->on_import_document_clicked([this]() { ImportFileAsync(false, false, 10); });

    // Navegador (HTML local y Webs HTTPS dentro de Documentos)
    m_Main->on_web_import_html([this]() { ImportFileAsync(false, false, 10); });
    m_Main->on_web_navigate([this](slint::SharedString raw) {
        NavigateWebAsync(std::string(raw), false);
    });
    m_Main->on_web_reload([this]() {
        PostWebTask([this]() {
            std::lock_guard<std::mutex> lk(m_WebNavMutex);
            m_WebEngine.Reload();
        });
    });
    m_Main->on_web_back([this]() {
        PostWebTask([this]() {
            std::lock_guard<std::mutex> lk(m_WebNavMutex);
            m_WebEngine.GoBack();
        });
    });
    m_Main->on_web_forward([this]() {
        PostWebTask([this]() {
            std::lock_guard<std::mutex> lk(m_WebNavMutex);
            m_WebEngine.GoForward();
        });
    });
    m_Main->on_web_scroll([this](int dy) { PostWebScroll(dy); });
    m_Main->on_web_click_at([this](float nx, float ny) {
        PostWebTask([this, nx, ny]() { m_WebEngine.ClickNormalized(nx, ny); });
    });
    m_Main->on_web_nav_key([this](slint::SharedString k) {
        std::string ks(k);
        PostWebTask([this, ks]() { m_WebEngine.SendNavKey(ks); });
    });
    m_Main->on_web_zoom_delta([this](int delta) {
        m_WebZoomPercent = std::clamp(m_WebZoomPercent + delta, 50, 250);
        m_Main->set_web_zoom_percent(m_WebZoomPercent);
        double factor = static_cast<double>(m_WebZoomPercent) / 100.0;
        PostWebTask([this, factor]() { m_WebEngine.SetZoomFactor(factor); });
    });
    m_Main->on_web_project_live([this]() {
        if (OutputLockBlocks()) return;
        if (!m_HasWebFrame) {
            std::string curUrl(m_Main->get_web_url_input());
            if (!curUrl.empty() && curUrl != "https://") {
                NavigateWebAsync(curUrl, true);
            }
            return;
        }
        m_WebLiveActive = true;
        m_Main->set_web_live_active(true);
        ProjectWebFrameToScreens(m_WebLatestFrame, m_WebCurrentTitle);
    });
    m_Main->on_web_stop_live([this]() {
        if (OutputLockBlocks()) return;
        m_WebLiveActive = false;
        m_Main->set_web_live_active(false);
        for (int i = 0; i < static_cast<int>(m_Screens.size()); ++i) {
            if (!IsScreenTargeted(i)) continue;
            RemoveLayerOnScreen(i, "bg");
        }
        SyncScreenOutputs();
    });
    m_Main->on_web_save_bookmark([this](slint::SharedString raw) {
        SaveWebBookmark(std::string(raw));
    });

    // QR desde texto — previsualización en vivo y guardado como PNG en Documentos.
    m_Main->on_qr_text_changed([this](slint::SharedString txt) {
        std::string s(txt);
        if (s.empty()) {
            m_Main->set_has_qr_preview(false);
            m_Main->set_qr_status("");
            return;
        }
        m_Main->set_qr_preview_image(GenerateQrImage(s, 6, 2));
        m_Main->set_has_qr_preview(true);
        m_Main->set_qr_status("");
    });
    m_Main->on_qr_save_clicked([this](slint::SharedString textS, slint::SharedString nameS) {
        std::string text(textS);
        if (text.empty()) return;

        // Nombre de archivo seguro (sin separadores ni caracteres problemáticos).
        std::string stem(nameS);
        std::string safe;
        for (char c : stem) {
            unsigned char uc = static_cast<unsigned char>(c);
            if (uc >= 0x80) { safe.push_back(c); continue; }
            if (std::isalnum(uc) || c == ' ' || c == '-' || c == '_') safe.push_back(c);
            else safe.push_back('_');
        }
        while (!safe.empty() && safe.front() == ' ') safe.erase(safe.begin());
        while (!safe.empty() && safe.back()  == ' ') safe.pop_back();
        if (safe.empty()) safe = "qr";

        fs::path dir  = Utf8ToFsPath(ProyecThor::DocumentsPath());
        std::error_code ec;
        fs::create_directories(dir, ec);
        fs::path out = dir / Utf8ToFsPath(safe + ".png");
        // Evita pisar un archivo existente: añade sufijo incremental.
        int n = 1;
        while (fs::exists(out, ec)) {
            out = dir / Utf8ToFsPath(safe + "_" + std::to_string(++n) + ".png");
        }

        if (SaveQrPng(text, PathToUtf8(out))) {
            m_Main->set_qr_status(slint::SharedString(
                Tr("QR guardado como \"") + PathToUtf8(out.stem()) + Tr("\" en Documentos.")));
            // Refresca la lista de documentos para que aparezca de inmediato.
            m_CachedTabEntries.erase(10);
            m_ActiveTab = 10;
            m_Main->set_active_tab(10);
            LoadTabData(10);
            m_Main->set_qr_modal_open(false);
        } else {
            m_Main->set_qr_status(Tr("No se pudo generar el QR (¿texto demasiado largo?)."));
        }
    });

    // Debug & Firewall
    m_Main->on_debug_clear_log([this]() {
        m_DebugLogLines.clear();
        m_Main->set_debug_log("");
    });
    m_Main->on_debug_refresh([this]() { RefreshDebugInfo(); });
    m_Main->on_open_firewall_ports([this]() { OpenFirewallPortsAsync(); });

    // libmpv media transport
    m_Main->on_toggle_pause([this]() {
        bool next = !m_Player.IsPaused();
        m_Player.SetPause(next);
        m_Main->set_media_paused(next);
    });
    m_Main->on_stop_media([this]() { ClearBackground(); });
    m_Main->on_toggle_mute([this]() {
        bool next = !m_Player.IsMuted();
        m_Player.SetMute(next);
        m_Main->set_media_muted(next);
    });
    m_Main->on_toggle_loop([this]() {
        bool next = !m_Main->get_media_loop();
        m_Main->set_media_loop(next);
        if (m_HasVideoBg && !m_CurrentBgPath.empty()) {
            m_Player.SetLoop(next);
        }
    });
    m_Main->on_volume_changed([this](float v) {
        m_Player.SetVolume(static_cast<int>(v));
    });
    m_Main->on_seek_changed([this](float pos) {
        m_Player.SetPosition(pos);
        m_LastMediaPos = pos;
        m_LastMediaSec = -1;
    });

    // Design, Full Style Editor, Shaders, Transitions, Tiles & Alerts
    m_Main->on_style_changed([this]() {
        SyncProjectorStyle();
        if (!m_Main->get_style_editor_open()) SavePersistedState();
    });
    m_Main->on_font_preset_selected([this](int targetBox, int presetIdx) {
        std::string resolved = ResolveFontPreset(presetIdx);
        if (targetBox == 1) {
            m_Main->set_index_font_family_idx(presetIdx);
            m_Main->set_index_font_family_name(slint::SharedString(resolved));
        } else {
            m_Main->set_font_family_idx(presetIdx);
            m_Main->set_font_family_name(slint::SharedString(resolved));
        }
        SyncProjectorStyle();
        if (!m_Main->get_style_editor_open()) SavePersistedState();
    });
    m_Main->on_system_font_selected([this](int targetBox, slint::SharedString name) {
        std::string fName(name);
        if (targetBox == 1) {
            m_Main->set_index_font_family_idx(fName.empty() ? 0 : -1);
            m_Main->set_index_font_family_name(name);
        } else {
            m_Main->set_font_family_idx(fName.empty() ? 0 : -1);
            m_Main->set_font_family_name(name);
        }
        SyncProjectorStyle();
        if (!m_Main->get_style_editor_open()) SavePersistedState();
    });
    m_Main->on_font_search_changed([this](slint::SharedString q) {
        RefreshFontPickerModel(std::string(q));
    });
    m_Main->on_open_new_style_editor([this]() { OpenNewStyleEditor(); });
    m_Main->on_open_edit_style_editor([this](int idx) { OpenEditStyleEditor(idx); });
    m_Main->on_save_style_editor([this](slint::SharedString name) { SaveStyleEditor(std::string(name)); });
    m_Main->on_cancel_style_editor([this]() { CancelStyleEditor(); });
    m_Main->on_duplicate_custom_style([this](int idx) { DuplicateCustomStyle(idx); });
    m_Main->on_load_custom_style([this](int idx) { LoadCustomStyle(idx); });
    m_Main->on_delete_custom_style([this](int idx) { DeleteCustomStyle(idx); });
    m_Main->on_select_style_target([this](int mode) { SelectStyleTarget(mode); });
    m_Main->on_apply_style_to_screen([this](int styleIdx, int screenIdx) { ApplyCustomStyleToScreen(styleIdx, screenIdx); });
    m_Main->on_set_screen_own_style([this](int screenIdx, bool enabled) { SetScreenOwnStyle(screenIdx, enabled); });
    m_Main->on_text_color_rgb_changed([this](float r, float g, float b) {
        SetTextColorRGB(static_cast<uint8_t>(std::clamp(r, 0.0f, 255.0f)),
                        static_cast<uint8_t>(std::clamp(g, 0.0f, 255.0f)),
                        static_cast<uint8_t>(std::clamp(b, 0.0f, 255.0f)));
    });
    m_Main->on_text_color_selected([this](int idx) { SelectTextColor(idx); });
    m_Main->on_index_color_rgb_changed([this](float r, float g, float b) {
        SetIndexColorRGB(static_cast<uint8_t>(std::clamp(r, 0.0f, 255.0f)),
                         static_cast<uint8_t>(std::clamp(g, 0.0f, 255.0f)),
                         static_cast<uint8_t>(std::clamp(b, 0.0f, 255.0f)));
    });
    m_Main->on_index_color_selected([this](int idx) { SelectIndexColor(idx); });
    m_Main->on_shaders_changed([this]() { ApplyShaders(); });
    m_Main->on_reset_shaders([this]() { ResetShaders(); });
    m_Main->on_eq_changed([this]() { ApplyEqualizer(); });
    m_Main->on_apply_eq_preset([this](int idx) { ApplyEqPreset(idx); });
    m_Main->on_transition_changed([this]() {
        SyncProjectorStyle();
        SavePersistedState();
    });
    m_Main->on_select_transition_preset([this](int idx) { SelectTransitionPreset(idx); });
    m_Main->on_replay_transition_preview([this]() { ReplayTransitionPreview(); });
    m_Main->on_test_transition([this]() { TriggerSlideTransition(); });
    m_Main->on_tiles_changed([this]() {
        SyncTilesState();
        SavePersistedState();
    });

    m_Main->on_send_public_alert([this](slint::SharedString msg) {
        std::string sMsg(msg);
        for (int i = 0; i < static_cast<int>(m_Screens.size()); ++i) {
            if (!IsScreenTargeted(i)) continue;
            m_Screens[i].alertText = sMsg;
        }
        m_HasActivePublicAlert = false;
        for (const auto& sc : m_Screens) {
            if (!sc.alertText.empty()) { m_HasActivePublicAlert = true; RequestFastTick(); break; }
        }
        m_AlertTickerPos  = 0.0f;
        m_AlertPulsePhase = 0.0f;
        SyncAlertConfig();
        SyncScreenOutputs();
        if (!AudienceFrozen() && !m_Screens[0].alertText.empty()) {
            if (m_Main->get_alert_anim_mode() == 2) {
                m_Projector->set_alert_visible(false);
                slint::ComponentWeakHandle<ProjectorWindow> weakProj(m_Projector);
                slint::Timer::single_shot(std::chrono::milliseconds(25), [weakProj]() {
                    if (auto locked = weakProj.lock()) {
                        (*locked)->set_alert_visible(true);
                    }
                });
            } else {
                m_Projector->set_alert_visible(true);
            }
        }
    });
    m_Main->on_send_stage_alert([this](slint::SharedString msg) {
        m_Main->set_active_stage_alert(msg);
        if (m_Screens.size() > 2) m_Screens[2].alertText = std::string(msg);
        m_Stage->set_stage_alert(msg);
        SyncScreenOutputs();
    });
    m_Main->on_alert_config_changed([this]() { SyncAlertConfig(); SavePersistedState(); });
    m_Main->on_queue_settings_changed([this]() {
        // Con el avance automático apagado cancelamos el disparo pendiente de la imagen actual.
        SyncQueueSettingsFromUi();
        if (!m_ServiceQueue.AutoAdvance()) m_VideoQueueImageTimer.stop();
        SavePersistedState();
    });
    m_Main->on_clear_alerts([this]() {
        for (int i = 0; i < static_cast<int>(m_Screens.size()); ++i) {
            if (!IsScreenTargeted(i)) continue;
            m_Screens[i].alertText.clear();
        }
        m_HasActivePublicAlert = false;
        for (const auto& sc : m_Screens) {
            if (!sc.alertText.empty()) { m_HasActivePublicAlert = true; RequestFastTick(); break; }
        }
        if (IsScreenTargeted(2)) {
            m_Main->set_active_stage_alert("");
            m_Stage->set_stage_alert("");
        }
        SyncScreenOutputs();
    });

    // Custom Overlay & Time/Clock Editor (per-screen & multi-screen routing)
    m_Main->on_open_new_overlay_editor([this](bool withClock) {
        OpenNewOverlayEditor(withClock);
    });
    m_Main->on_open_edit_overlay_editor([this](int idx) {
        OpenEditOverlayEditor(idx);
    });
    m_Main->on_open_edit_active_overlay([this]() {
        OpenEditActiveScreenOverlay();
    });
    m_Main->on_save_overlay_editor([this](bool alsoApply) {
        SaveOverlayEditor(alsoApply);
    });
    m_Main->on_apply_overlay_editor([this](int explicitTarget) {
        SyncOverlayEditorStateFromUi();
        ApplyOverlayConfigToTargets(m_EditingOverlay, explicitTarget);
    });
    m_Main->on_cancel_overlay_editor([this]() {
        CancelOverlayEditor();
    });
    m_Main->on_ov_editor_set_minutes([this](int mins) {
        OverlayEditorSetMinutes(mins);
    });
    m_Main->on_ov_editor_set_manual_time([this](slint::SharedString mStr, slint::SharedString sStr) {
        OverlayEditorSetManualTime(std::string(mStr), std::string(sStr));
    });
    m_Main->on_ov_editor_timer_toggle([this]() {
        OverlayEditorTimerToggle();
    });
    m_Main->on_ov_editor_timer_reset([this]() {
        OverlayEditorTimerReset();
    });
    m_Main->on_ov_editor_select_text_color([this](int r, int g, int b) {
        SetOverlayEditorTextColorRGB(static_cast<uint8_t>(r), static_cast<uint8_t>(g), static_cast<uint8_t>(b));
    });
    m_Main->on_ov_editor_select_bg_color([this](int r, int g, int b) {
        SetOverlayEditorBgColorRGB(static_cast<uint8_t>(r), static_cast<uint8_t>(g), static_cast<uint8_t>(b));
    });
    m_Main->on_ov_editor_select_border_color([this](int r, int g, int b) {
        SetOverlayEditorBorderColorRGB(static_cast<uint8_t>(r), static_cast<uint8_t>(g), static_cast<uint8_t>(b));
    });
    m_Main->on_ov_editor_props_changed([this]() {
        SyncOverlayEditorStateFromUi();
    });

    // Photoshop-Style Real Active Layers & Multi-Screen / Multi-Room Matrix
    m_Main->on_remove_active_layer([this](slint::SharedString id) {
        RemoveActiveLayer(std::string(id));
    });
    m_Main->on_move_active_layer([this](slint::SharedString id, int dir) {
        MoveActiveLayer(std::string(id), dir);
    });
    // ── Editor de Overlays Canvas (tab 15) ──
    m_Main->on_ov_canvas_new([this]() { OvCanvasNew(); });
    m_Main->on_ov_canvas_open([this](int idx) { OvCanvasOpen(idx); });
    m_Main->on_ov_canvas_save([this]() { OvCanvasSave(); });
    m_Main->on_ov_canvas_add_text([this]() { OvCanvasAddText(); });
    m_Main->on_ov_canvas_add_image([this]() { OvCanvasAddImage(); });
    m_Main->on_ov_canvas_add_clock([this]() { OvCanvasAddClock(); });
    m_Main->on_ov_canvas_select_element([this](int idx) {
        m_Main->set_ov_canvas_selected(idx);
        PushOvSelectedToUi();
    });
    m_Main->on_ov_canvas_delete_element([this](int idx) { OvCanvasDeleteElement(idx); });
    m_Main->on_ov_canvas_duplicate_element([this](int idx) { OvCanvasDuplicateElement(idx); });
    m_Main->on_ov_canvas_move_element_z([this](int idx, int dir) { OvCanvasMoveElementZ(idx, dir); });
    m_Main->on_ov_canvas_element_geometry([this](int idx, float x, float y, float w, float h) {
        OvCanvasSetGeometry(idx, x, y, w, h);
    });
    m_Main->on_ov_canvas_project([this]() { OvCanvasProject(); });
    // Inspector del elemento seleccionado
    m_Main->on_ov_canvas_name_changed([this](slint::SharedString s) {
        m_EditingOverlay.name = std::string(s);
        m_Main->set_ov_canvas_dirty(true);
    });
    m_Main->on_ov_canvas_undo([this]() { OvCanvasUndo(); });
    m_Main->on_ov_canvas_send_edge([this](int idx, bool front) { OvCanvasSendToEdge(idx, front); });
    m_Main->on_ov_canvas_fit_box([this](int idx) { OvCanvasFitBoxToImage(idx); });
    // Edita una propiedad del elemento seleccionado: instantánea (agrupada por clave) + solo su fila.
    auto editSel = [this](const char* undoKey, auto&& fn) {
        int i = m_Main->get_ov_canvas_selected();
        if (i < 0 || i >= static_cast<int>(m_EditingOverlay.elements.size())) return;
        auto& e = m_EditingOverlay.elements[i];
        OvPushUndo(undoKey);
        fn(e);
        UpdateOvRow(i);
    };
    m_Main->on_ov_sel_text_changed([editSel](slint::SharedString s) {
        editSel("text", [&](OverlayElement& e) { e.text = std::string(s); });
    });
    m_Main->on_ov_sel_font_size_changed([editSel](float v) {
        editSel("fsize", [&](OverlayElement& e) { e.fontSize = std::clamp(v, 6.0f, 400.0f); });
    });
    m_Main->on_ov_sel_align_changed([this, editSel](int a) {
        editSel("align", [&](OverlayElement& e) { e.align = std::clamp(a, 0, 2); });
        m_Main->set_ov_sel_align(std::clamp(a, 0, 2));
    });
    m_Main->on_ov_sel_bold_toggled([this, editSel](bool b) {
        editSel("bold", [&](OverlayElement& e) { e.bold = b; });
        m_Main->set_ov_sel_bold(b);
    });
    m_Main->on_ov_sel_opacity_changed([editSel](float v) {
        editSel("opacity", [&](OverlayElement& e) { e.opacity = std::clamp(v, 0.0f, 1.0f); });
    });
    m_Main->on_ov_sel_clock_mode_changed([this, editSel](int m) {
        editSel(nullptr, [&](OverlayElement& e) {
            e.clockMode = std::clamp(m, 0, 2);
            e.currentSec = (e.clockMode == 1) ? e.initialSec : 0;
            e.timerRunning = true;
        });
        m_Main->set_ov_sel_clock_mode(std::clamp(m, 0, 2));
    });
    m_Main->on_ov_sel_time_format_changed([this, editSel](int f) {
        editSel(nullptr, [&](OverlayElement& e) { e.timeFormat = std::clamp(f, 0, 4); });
        m_Main->set_ov_sel_time_format(std::clamp(f, 0, 4));
    });
    m_Main->on_ov_sel_initial_min_changed([this, editSel](int mins) {
        const int mm = std::clamp(mins, 1, 600);
        editSel("initmin", [&](OverlayElement& e) {
            e.initialSec = mm * 60;
            e.currentSec = (e.clockMode == 1) ? e.initialSec : 0;
        });
        m_Main->set_ov_sel_initial_min(mm);
    });
    m_Main->on_ov_sel_fit_changed([this, editSel](int f) {
        editSel(nullptr, [&](OverlayElement& e) { e.imageFit = std::clamp(f, 0, 2); });
        m_Main->set_ov_sel_fit(std::clamp(f, 0, 2));
    });
    m_Main->on_ov_sel_lock_toggled([this](bool lk) {
        int i = m_Main->get_ov_canvas_selected();
        if (i < 0 || i >= static_cast<int>(m_EditingOverlay.elements.size())) return;
        OvPushUndo(nullptr);
        m_EditingOverlay.elements[i].locked = lk;
        UpdateOvRow(i);
        m_Main->set_ov_sel_locked(lk);
    });
    m_Main->on_ov_sel_color_changed([this, editSel](int r, int g, int b) {
        editSel("color", [&](OverlayElement& e) {
            e.textR = static_cast<uint8_t>(std::clamp(r, 0, 255));
            e.textG = static_cast<uint8_t>(std::clamp(g, 0, 255));
            e.textB = static_cast<uint8_t>(std::clamp(b, 0, 255));
        });
        int i = m_Main->get_ov_canvas_selected();
        if (i >= 0 && i < static_cast<int>(m_EditingOverlay.elements.size())) {
            const auto& e = m_EditingOverlay.elements[i];
            m_Main->set_ov_sel_color(slint::Color::from_rgb_uint8(e.textR, e.textG, e.textB));
        }
    });
    m_Main->on_select_output_target([this](int mode) {
        // El registro decide el destino (0=Todas, n=pantalla n-1) e inspecciona la pantalla elegida.
        m_Registry.setTargetFromLegacyMode(std::max(0, mode));
        m_Main->set_output_target_mode(OutputTargetMode());
        m_Main->set_inspected_screen_idx(InspectedScreenIdx());
        SyncInspectedScreenToPreview();
        RefreshActiveLayersModel();
        RefreshScreenMatrixModel();
    });
    m_Main->on_open_room([this](int scrIdx, int dest) { OpenRoomOutput(scrIdx, dest); });
    m_Main->on_toggle_panel_screen([this](int scrIdx) { TogglePanelScreen(scrIdx); });
    m_Main->on_inspect_screen([this](int scrIdx) {
        if (m_Registry.inspect(ScreenIdAt(scrIdx))) {
            m_Main->set_inspected_screen_idx(InspectedScreenIdx());
            SyncInspectedScreenToPreview();
            RefreshActiveLayersModel();
            RefreshScreenMatrixModel();
        }
    });
    m_Main->on_screen_toggle_layer([this](int scrIdx, slint::SharedString layerId) {
        ToggleLayerOnScreen(scrIdx, std::string(layerId));
    });
    m_Main->on_screen_send_current([this](int scrIdx) {
        SendCurrentSelectionToScreen(scrIdx);
    });
    m_Main->on_screen_clone_public([this](int scrIdx) {
        ClonePublicToScreen(scrIdx);
    });
    m_Main->on_screen_clear_all([this](int scrIdx) {
        ClearAllOnScreen(scrIdx);
    });
    m_Main->on_create_extra_screen([this](slint::SharedString name) {
        CreateExtraScreen(std::string(name));
    });
    m_Main->on_delete_extra_screen([this](int scrIdx) {
        DeleteExtraScreen(scrIdx);
    });

    // Pads
    m_Main->on_pad_triggered([this](int idx) { TriggerPad(idx); });
    m_Main->on_pad_saved([this](int idx) { SaveToPad(idx); });

    // Capture Devices
    m_Main->on_refresh_capture_devices([this]() { RefreshCaptureDevices(); });
    m_Main->on_start_capture_device([this](int idx) { StartCaptureDevice(idx); });
    m_Main->on_stop_capture_or_url([this]() {
        m_Main->set_selected_capture_idx(-1);
        ClearBackground();
        m_Main->set_capture_status(Tr("Captura detenida."));
    });

    // Network Hub (Servicios independientes — LAN portado de ImGui StreamingPanel)
    m_Main->on_toggle_lan_stream([this]() { ToggleLanStream(); RefreshPanelScreens(); });
    m_Main->on_lan_config_changed([this]() { ApplyLanConfig(); });
    m_Main->on_copy_lan_url([this]() {
        if (IsLanRunning()) {
            CopyToClipboard(m_LanServer->GetBaseURL());
            m_Main->set_lan_copy_feedback(Tr("¡Copiado!"));
            slint::ComponentWeakHandle<MainWindow> weakM(m_Main);
            slint::Timer::single_shot(std::chrono::milliseconds(1600), [weakM]() {
                if (auto locked = weakM.lock()) {
                    (*locked)->set_lan_copy_feedback(Tr("Copiar"));
                }
            });
        }
    });
    m_Main->on_scan_smart_tvs([this]() { ScanSmartTvsAsync(); });
    m_Main->on_cast_to_smart_tv([this](int idx) { CastToSmartTv(idx); });
    m_Main->on_cast_to_smart_tv_ip([this](slint::SharedString ip) { CastToSmartTvIp(std::string(ip)); });
    m_Main->on_stop_smart_tv_cast([this](int idx) { StopSmartTvCast(idx); });
    m_Main->on_toggle_chat_server([this]() { ToggleChatServer(); });
    m_Main->on_send_chat_message([this](slint::SharedString msg) {
        m_ChatStore.PostChatMessage("PC Operador", std::string(msg));
        RefreshChatLog();
    });
    m_Main->on_send_osc([this](slint::SharedString h, slint::SharedString p,
                               slint::SharedString a, slint::SharedString args) {
        SendOscCommand(std::string(h), std::string(p), std::string(a), std::string(args));
    });

    // Themes, Import & Settings
    m_Main->on_theme_selected([this](int idx) {
        ApplyThemePreset(idx);
        SavePersistedState();
    });
    m_Main->on_import_file_clicked([this]() { ImportFileAsync(false, false); });
    m_Main->on_import_background_clicked([this]() { ImportFileAsync(true, false); });
    m_Main->on_import_overlay_clicked([this]() { ImportFileAsync(false, true); });
    m_Main->on_dock_bg_selected([this](int idx) { SelectDockBackground(idx); });
    m_Main->on_overlay_layer_selected([this](int idx) { SelectOverlayLayer(idx); });
    m_Main->on_overlay_layer_add_to_queue([this](int idx) { AddOverlayLayerToQueue(idx); });
    m_Main->on_dock_solid_color_selected([this](int idx) { SelectSolidBgColor(idx); });
    m_Main->on_open_legacy_imgui([this]() { LaunchLegacyImGui(); });
    m_Main->on_fsr_changed([this](bool enabled) {
        m_UpscalerMode = enabled ? (m_UpscalerMode > 0 ? m_UpscalerMode : 2) : 0;
        m_Main->set_upscaler_mode(m_UpscalerMode);
        ApplyGpuAndUpscalerConfig();
        SavePersistedState();
    });
    m_Main->on_gpu_config_changed([this]() {
        ApplyGpuAndUpscalerConfig();
        SavePersistedState();
    });
    m_Main->on_apply_low_spec_preset([this]() {
        ApplyLowSpecPreset();
    });
    m_Main->on_purge_ram_cache([this]() {
        PurgeMemoryCaches();
    });
    m_Main->on_performance_mode_changed([this](bool perf) {
        m_HoverPlayer.SetRenderSize(perf ? 256 : 320, perf ? 144 : 180);
        UpdatePlayerRenderSize();
        ApplyTargetFps(m_TargetFps);
        m_Main->set_perf_reduce_motion(perf);
        if (perf) PurgeMemoryCaches();
        SavePersistedState();
    });
    // Vista previa del operador: apagar / limitar FPS / priorizar salida.
    // No toca al reproductor principal ni a la salida pública; solo cambia
    // cuánto se entrega a la vista previa (ver DeliverVideoFrameToOutputs).
    m_Main->on_preview_config_changed([this]() {
        m_LastPreviewDeliverMs = 0; // re-arma el gate para que surta efecto ya
        SavePersistedState();
    });
    // Idioma de la interfaz: aplica la traducción empaquetada en vivo y la
    // persiste. slint::select_bundled_translation re-traduce todas las
    // cadenas @tr(...) visibles sin reiniciar la app.
    // Fin (o salto) de la bienvenida del primer arranque: guarda la configuración
    // para que el archivo exista y no vuelva a aparecer.
    m_Main->on_welcome_finished([this]() {
        m_Main->set_welcome_open(false);
        m_WhatsNewPending = false;   // instalación nueva: las novedades no tienen sentido
        SavePersistedState();
    });
    // Paneles acoplables: al arrastrar el asa de un panel, cuando el puntero pasa de la
    // mitad del vecino visible se intercambian de sitio (el orden se guarda al soltar).
    m_Main->on_panel_drag_step([this](int p, float delta) {
        if (p < 0 || p > 3) return;
        int   pos[4] = { m_Main->get_pos_lib(), m_Main->get_pos_center(), m_Main->get_pos_content(), m_Main->get_pos_preview() };
        bool  vis[4] = { m_Main->get_vis_lib(), true, m_Main->get_vis_content(), m_Main->get_vis_preview() };
        float w[4]   = { m_Main->get_w_lib(), m_Main->get_w_center(), m_Main->get_w_content(), m_Main->get_w_preview() };
        if (!vis[p]) return;
        std::vector<int> order;                       // paneles visibles de izquierda a derecha
        for (int k = 0; k < 4; ++k)
            for (int q = 0; q < 4; ++q)
                if (pos[q] == k && vis[q]) order.push_back(q);
        auto it = std::find(order.begin(), order.end(), p);
        if (it == order.end()) return;
        const int idx = static_cast<int>(it - order.begin());
        const int nb  = delta > 0 ? idx + 1 : idx - 1;
        if (nb < 0 || nb >= static_cast<int>(order.size())) return;
        const int q = order[nb];
        if (std::fabs(delta) < w[q] * 0.5f + 14.f) return;   // histéresis: evita ir y volver
        std::swap(pos[p], pos[q]);
        m_Main->set_pos_lib(pos[0]);     m_Main->set_pos_center(pos[1]);
        m_Main->set_pos_content(pos[2]); m_Main->set_pos_preview(pos[3]);
    });
    m_Main->on_panels_changed([this]() {
        m_PanelLayout = m_Main->get_panel_layout();
        SavePersistedState();
    });
    m_Main->on_language_changed([this](slint::SharedString code) {
        ApplyUiLanguage(std::string(code));
        SavePersistedState();
    });
    m_Main->on_fullscreen_changed([this](bool fs) {
        if (m_ProjectorVisible) {
            PlaceOutputWindow(false, fs);
        }
        SavePersistedState();
    });
    m_Main->on_stage_fullscreen_changed([this](bool fs) {
        if (m_StageVisible) {
            PlaceOutputWindow(true, fs);
        }
        SavePersistedState();
    });
    m_Main->on_projection_monitor_changed([this](int idx) {
        if (idx < 0 || idx >= static_cast<int>(m_Monitors.size())) return;
        m_ProjectionMonitorIdx        = idx;
        m_ProjectionMonitorName       = m_Monitors[idx].name;
        m_ProjectionMonitorUserChosen = true;
        m_Main->set_projection_monitor_idx(m_ProjectionMonitorIdx);
        m_Main->set_projection_monitor_auto(false);
        // Si Stage está en modo automático, re-evalúa para evitar solaparlo con Público si hay otra pantalla libre.
        if (!m_StageMonitorUserChosen) {
            int oldStage = m_StageMonitorIdx;
            ResolveSelectedMonitors();
            if (m_StageVisible && m_StageMonitorIdx != oldStage) {
                MoveStageToSelectedMonitorLive();
            }
        }
        if (m_ProjectorVisible) {
            MoveProjectorToSelectedMonitorLive();
        }
        SavePersistedState();
    });
    m_Main->on_stage_monitor_changed([this](int idx) {
        if (idx < 0 || idx >= static_cast<int>(m_Monitors.size())) return;
        m_StageMonitorIdx        = idx;
        m_StageMonitorName       = m_Monitors[idx].name;
        m_StageMonitorUserChosen = true;
        m_Main->set_stage_monitor_idx(m_StageMonitorIdx);
        m_Main->set_stage_monitor_auto(false);
        if (m_StageVisible) {
            MoveStageToSelectedMonitorLive();
        }
        SavePersistedState();
    });
    m_Main->on_refresh_monitors([this]() {
        std::string prevProjName  = (m_ProjectionMonitorIdx >= 0 && m_ProjectionMonitorIdx < static_cast<int>(m_Monitors.size()))
            ? m_Monitors[m_ProjectionMonitorIdx].name : "";
        std::string prevStageName = (m_StageMonitorIdx >= 0 && m_StageMonitorIdx < static_cast<int>(m_Monitors.size()))
            ? m_Monitors[m_StageMonitorIdx].name : "";
        RefreshMonitorList();
        AppendDebugLog("Monitores detectados: " + std::to_string(m_Monitors.size())
            + Tr(" (Público -> Pantalla ") + std::to_string(m_ProjectionMonitorIdx + 1)
            + Tr(", Stage -> Pantalla ") + std::to_string(m_StageMonitorIdx + 1) + ")");
        if (m_ProjectorVisible && m_ProjectionMonitorIdx >= 0 &&
            m_ProjectionMonitorIdx < static_cast<int>(m_Monitors.size()) &&
            m_Monitors[m_ProjectionMonitorIdx].name != prevProjName) {
            MoveProjectorToSelectedMonitorLive();
        }
        if (m_StageVisible && m_StageMonitorIdx >= 0 &&
            m_StageMonitorIdx < static_cast<int>(m_Monitors.size()) &&
            m_Monitors[m_StageMonitorIdx].name != prevStageName) {
            MoveStageToSelectedMonitorLive();
        }
    });
    m_Main->on_reset_monitors_default([this]() {
        m_ProjectionMonitorUserChosen = false;
        m_ProjectionMonitorName.clear();
        m_ProjectionMonitorIdx = -1;
        m_StageMonitorUserChosen = false;
        m_StageMonitorName.clear();
        m_StageMonitorIdx = -1;
        ResolveSelectedMonitors();
        if (m_ProjectorVisible) MoveProjectorToSelectedMonitorLive();
        if (m_StageVisible)     MoveStageToSelectedMonitorLive();
        SavePersistedState();
    });
    m_Main->on_visual_effects_changed([this]() {
        m_EnableGlassTranslucency = m_Main->get_enable_glass_translucency();
        m_EnableGlassSheen        = m_Main->get_enable_glass_sheen();
        m_EnableAmbientBg         = m_Main->get_enable_ambient_bg();
        m_EnableMusicLights       = m_Main->get_music_ambient_lights();
        m_PanelLayout             = m_Main->get_panel_layout();
        m_EnableAnimations        = m_Main->get_enable_animations();
        m_Main->global<Theme>().set_animations(m_EnableAnimations);
        ApplyThemePreset(m_ActiveThemeIdx);
        SavePersistedState();
    });
    m_Main->on_check_github_updates([this]() { CheckGitHubUpdatesAsync(); });
    auto openExternalUrl = [this](const std::string& url) {
        // Solo https:// y sin caracteres de control/espacios/comillas (nada llega crudo al shell).
        const bool urlOk = url.rfind("https://", 0) == 0 &&
            std::all_of(url.begin(), url.end(), [](unsigned char c) {
                return c > 0x20 && c != 0x7F && c != '\'' && c != '"' && c != '`' && c != '\\';
            });
        if (!urlOk) {
            AppendDebugLog("Enlace externo rechazado (esquema/caracteres no válidos).");
            return;
        }
        AppendDebugLog("Abriendo enlace externo en el navegador: " + url);
        SpawnTracked([url]() {
#ifdef _WIN32
            ShellExecuteA(nullptr, "open", url.c_str(), nullptr, nullptr, SW_SHOWNORMAL);
#elif defined(__APPLE__)
            std::string cmd = "open " + ShellArg(url) + " >/dev/null 2>&1 &";
            int rc = std::system(cmd.c_str());
            (void)rc;
#else
            std::string cmd = "xdg-open " + ShellArg(url) + " >/dev/null 2>&1 &";
            int rc = std::system(cmd.c_str());
            (void)rc;
#endif
        });
    };
    m_Main->on_start_update([this]() { StartUpdate(); });
    m_Main->on_cancel_update([this]() {
        if (m_UpdateCancel) m_UpdateCancel->store(true);
        m_Main->set_update_modal_open(false);
    });
    m_Main->on_open_update_page([this, openExternalUrl]() {
        if (m_UpdatePageUrl.rfind("https://github.com/", 0) == 0 &&
            m_UpdatePageUrl.find('\'') == std::string::npos) {
            openExternalUrl(m_UpdatePageUrl);
        }
        m_Main->set_update_modal_open(false);
    });
    m_Main->on_open_kofi_donations([openExternalUrl]() {
        openExternalUrl("https://ko-fi.com/vixcho");
    });
    m_Main->on_open_website([openExternalUrl]() {
        openExternalUrl("https://thevixcho.github.io/ProyecThor/");
    });
    m_Main->on_tts_install([openExternalUrl]() {
        openExternalUrl("https://github.com/espeak-ng/espeak-ng/releases");
    });
    m_Main->on_open_bible_repo([openExternalUrl]() {
        openExternalUrl("https://github.com/Beblia/Holy-Bible-XML-Format");
    });
    m_Main->on_open_discord([openExternalUrl]() {
        openExternalUrl("https://discord.gg/QJ6wGHQjs6");
    });
    m_Main->on_open_instagram([openExternalUrl]() {
        openExternalUrl("https://www.instagram.com/theproyecthor/");
    });
    m_Main->on_open_whatsapp([openExternalUrl]() {
        openExternalUrl("https://whatsapp.com/channel/0029Vb7e9tj3WHTdNivIxR19");
    });
    auto updateHelpQr = [this](int idx) {
        struct HelpQrEntry {
            const char* label;
            const char* url;
        };
        static constexpr HelpQrEntry kHelpQrEntries[] = {
            {"Sitio Web Oficial", "https://thevixcho.github.io/ProyecThor/"},
            {"Discord (Soporte y Comunidad)", "https://discord.gg/QJ6wGHQjs6"},
            {"Instagram (@theproyecthor)", "https://www.instagram.com/theproyecthor/"},
            {"Canal de WhatsApp", "https://whatsapp.com/channel/0029Vb7e9tj3WHTdNivIxR19"},
        };
        const int safeIdx = (idx >= 0 && idx < 4) ? idx : 1;
        const auto& entry = kHelpQrEntries[safeIdx];
        m_Main->set_help_qr_idx(safeIdx);
        m_Main->set_help_qr_label(slint::SharedString(Tr(entry.label)));
        m_Main->set_help_qr_url(slint::SharedString(entry.url));
        m_Main->set_help_qr_image(GenerateQrImage(entry.url, 5, 2));
    };
    updateHelpQr(1);
    m_Main->on_select_help_qr([updateHelpQr](int idx) {
        updateHelpQr(idx);
    });
    m_Main->on_tutorial_preference_changed([this](bool showOnStart) {
        m_Main->set_show_tutorial_on_start(showOnStart);
        m_Main->set_tutorial_dont_show_again(!showOnStart);
        SavePersistedState();
    });
    m_Main->on_item_action_play([this](int kind, slint::SharedString path) {
        HandleItemPlay(kind, std::string(path));
    });
    m_Main->on_item_action_queue([this](int kind, slint::SharedString path) {
        HandleItemQueue(kind, std::string(path));
    });
    m_Main->on_item_action_rename([this](int kind, slint::SharedString path, slint::SharedString newName) {
        HandleItemRename(kind, std::string(path), std::string(newName));
    });
    m_Main->on_item_action_delete([this](int kind, slint::SharedString path) {
        HandleItemDelete(kind, std::string(path));
    });

    // Atajos de teclado configurables. shortcut-label es "pure": solo lee el mapa.
    m_Main->on_shortcut_label([this](slint::SharedString actionId, int /*rev*/) {
        return slint::SharedString(m_Shortcuts.DisplayFor(std::string(actionId)));
    });
    m_Main->on_resolve_shortcut([this](slint::SharedString text, bool ctrl, bool shift, bool alt) {
        const std::string combo = proyecthor::NormalizeKeyCombo(std::string(text), ctrl, shift, alt);
        return slint::SharedString(m_Shortcuts.Resolve(combo));
    });
    m_Main->on_shortcut_assign([this](slint::SharedString actionId, slint::SharedString text,
                                      bool ctrl, bool shift, bool alt) {
        const std::string combo = proyecthor::NormalizeKeyCombo(std::string(text), ctrl, shift, alt);
        if (combo.empty()) return; // solo un modificador: se sigue esperando la tecla
        const std::string displaced = m_Shortcuts.Assign(std::string(actionId), combo);
        std::string status;
        if (!displaced.empty()) {
            const auto* a = proyecthor::ShortcutMap::FindAction(displaced);
            status = proyecthor::ShortcutMap::DisplayCombo(combo) + Tr(" se quitó de «") +
                     (a ? a->label : displaced.c_str()) + "»";
        }
        m_Main->set_shortcut_capturing("");
        RefreshShortcutsUi(status);
        SavePersistedState();
    });
    m_Main->on_shortcut_clear([this](slint::SharedString actionId) {
        m_Shortcuts.Clear(std::string(actionId));
        RefreshShortcutsUi("");
        SavePersistedState();
    });
    m_Main->on_shortcuts_reset([this]() {
        m_Shortcuts.ResetDefaults();
        m_Main->set_shortcut_capturing("");
        RefreshShortcutsUi(Tr("Atajos restaurados a los valores por defecto"));
        SavePersistedState();
    });
    m_Main->on_ui_layout_changed([this]() { SavePersistedState(); });

    // Personalización de la barra superior
    m_Main->on_toolbar_item_toggled([this](slint::SharedString key, bool visible) {
        ToggleToolbarItem(std::string(key), visible);
    });
    m_Main->on_reset_toolbar_defaults([this]() {
        ResetToolbarDefaults();
    });
}

void SlintApp::LoadTabData(int tab) {
    // Al cambiar de pestaña la búsqueda de la anterior no aplica.
    if (tab != m_LoadedTab) {
        m_LoadedTab = tab;
        m_SearchQuery.clear();
        m_Main->set_search_query("");
    }
    m_Main->set_search_match_slide_index(-1);
    m_AllEntries.clear();
    m_SlidesModel->clear();
    m_SlideRowsModel->clear();
    m_Main->set_selected_library_index(-1);
    m_Main->set_selected_library_path("");
    m_Main->set_active_slide_index(-1);
    m_Main->set_selected_song_author("");
    m_Main->set_chapter_count(1);

    if (tab == 1) {
        m_Main->set_selected_item_title(Tr("Biblia — Selecciona un libro"));
        if (m_BiblePaths.empty()) {
            ScanBibles();
        }
        RefreshLibraryModel();
        return;
    }

    auto cacheIt = m_CachedTabEntries.find(tab);
    if (cacheIt != m_CachedTabEntries.end()) {
        m_AllEntries = cacheIt->second;
    } else {
        if (tab == 0) {
            ScanSongs();
        } else if (tab == 2) {
            ScanMedia(false);
        } else if (tab == 10) {
            ScanDocuments();
        }
        m_CachedTabEntries[tab] = m_AllEntries;
    }

    if (tab == 0) {
        m_Main->set_selected_item_title(Tr("Canciones — Selecciona una canción"));
    } else if (tab == 2) {
        m_Main->set_selected_item_title(Tr("Multimedia — Videos e Imágenes"));
    } else if (tab == 10) {
        m_Main->set_doc_title(m_DocSubtab == 1
            ? Tr("Navegador — Selecciona un HTML/URL o ingresa https://")
            : Tr("Documentos — Selecciona un PDF o imagen"));
    }

    RefreshLibraryModel();

    // Al volver a Canciones se muestra la canción que sigue en vivo.
    if (tab == 0 && !m_LiveSongPath.empty() && !m_LiveIsBible && !m_RawLiveText.empty()) {
        for (int i = 0; i < static_cast<int>(m_FilteredIndices.size()); ++i) {
            if (m_AllEntries[m_FilteredIndices[i]].path == m_LiveSongPath) {
                m_Main->set_selected_library_index(i);
                SelectLibraryItem(i);
                break;
            }
        }
    }
}

void SlintApp::RefreshLibraryModel() {
    m_LibraryModel->clear();
    m_FilteredIndices.clear();
    m_SearchMatchedStanzas.clear();

    const std::vector<std::string>* activePlPaths = nullptr;
    if (m_ActiveTab == 0 && m_PlaylistFilterActive &&
        m_ActiveSongPlaylistIdx >= 0 &&
        m_ActiveSongPlaylistIdx < static_cast<int>(m_SongPlaylists.size())) {
        activePlPaths = &m_SongPlaylists[m_ActiveSongPlaylistIdx].songPaths;
    }

    std::string needle = FoldKey(m_SearchQuery);
    // Orden de recorrido: por nombre (ya ordenadas al escanear), por recientes, o
    // en el orden de la playlist cuando se está viendo una (para reordenarla).
    std::vector<int> order;
    order.reserve(m_AllEntries.size());
    if (activePlPaths) {
        for (const auto& sp : *activePlPaths) {
            for (int i = 0; i < static_cast<int>(m_AllEntries.size()); ++i) {
                if (m_AllEntries[i].path == sp) { order.push_back(i); break; }
            }
        }
    } else {
        for (int i = 0; i < static_cast<int>(m_AllEntries.size()); ++i) order.push_back(i);
        if ((m_ActiveTab == 0 || m_ActiveTab == 2) && m_Main->get_library_sort() == 1) {
            std::stable_sort(order.begin(), order.end(), [this](int a, int b) {
                return m_AllEntries[a].mtime > m_AllEntries[b].mtime;
            });
        }
    }
    const int mediaKind = (m_ActiveTab == 2) ? m_Main->get_media_kind_filter() : 0;  // 0 todo · 1 vídeo · 2 imagen
    for (int i : order) {
        const auto& e = m_AllEntries[i];
        if (m_ActiveTab == 10) {
            if (m_DocSubtab == 0 && e.isWeb) continue;
            if (m_DocSubtab == 1 && !e.isWeb) continue;
        }
        if (mediaKind == 1 && !e.isVideo) continue;
        if (mediaKind == 2 && !e.isImage) continue;
        int matchedStanza = -1;
        if (!needle.empty()) {
            bool metaMatch = (FoldKey(e.title).find(needle) != std::string::npos ||
                              FoldKey(e.subtitle).find(needle) != std::string::npos);
            if (m_ActiveTab == 0) {
                // Estrofas en minúsculas cacheadas al escanear (sin E/S por pulsación).
                std::vector<std::string> parsed;
                const std::vector<std::string>* stanzas = &e.lowerStanzas;
                if (!e.stanzasCached) {
                    parsed = ParseSongStanzas(e.path);
                    for (auto& st : parsed) st = FoldKey(st);
                    stanzas = &parsed;
                }
                for (size_t si = 0; si < stanzas->size(); ++si) {
                    if ((*stanzas)[si].find(needle) != std::string::npos) {
                        matchedStanza = static_cast<int>(si);
                        break;
                    }
                }
                if (matchedStanza >= 0) {
                    m_SearchMatchedStanzas[e.path] = matchedStanza;
                }
            }
            if (!metaMatch && matchedStanza < 0) {
                continue;
            }
        }
        m_FilteredIndices.push_back(i);
        LibraryItem item;
        item.title    = slint::SharedString(e.title);
        std::string sub = e.subtitle;
        if (matchedStanza >= 0) {
            sub = sub.empty()
                ? (Tr("Estrofa ") + std::to_string(matchedStanza + 1))
                : (sub + Tr(" • Estrofa ") + std::to_string(matchedStanza + 1));
        }
        item.subtitle = slint::SharedString(Tr(sub.c_str()));
        item.path     = slint::SharedString(e.path);
        item.has_thumbnail = false;
        if ((m_ActiveTab == 2 || m_ActiveTab == 3) && (e.isVideo || e.isImage || e.isOverlay)) {
            slint::Image thumb;
            if (LoadOrCreateThumbnail(e.path, e.isVideo, thumb)) {
                item.thumbnail     = thumb;
                item.has_thumbnail = true;
            }
        }
        m_LibraryModel->push_back(item);
    }

    // El índice seleccionado es relativo a la lista filtrada: se reubica por ruta
    // para que Editar / A cola / A playlist actúen sobre el elemento correcto.
    if (m_ActiveTab != 1) {
        const std::string selPath(m_Main->get_selected_library_path());
        int newSel = -1;
        if (!selPath.empty()) {
            for (int i = 0; i < static_cast<int>(m_FilteredIndices.size()); ++i) {
                if (m_AllEntries[m_FilteredIndices[i]].path == selPath) { newSel = i; break; }
            }
        }
        m_Main->set_selected_library_index(newSel);
    }
}

namespace {
fs::path SongMetaPath(const std::string& songPath) {
    std::string fname = PathToUtf8(Utf8ToFsPath(songPath).filename());
    for (char& ch : fname) { if (ch == ':') ch = '_'; }
    return Utf8ToFsPath(ProyecThor::GetAssetsPath()) / "songs_meta" / Utf8ToFsPath(fname + ".json");
}

nlohmann::json ReadSongMetaJson(const std::string& songPath) {
    std::ifstream f(SongMetaPath(songPath));
    if (!f.is_open()) return nlohmann::json::object();
    auto j = nlohmann::json::parse(f, nullptr, false);
    return j.is_object() ? j : nlohmann::json::object();
}

std::string SongLrc(const nlohmann::json& meta) {
    const auto it = meta.find("lrc");
    return (it != meta.end() && it->is_string()) ? it->get<std::string>() : std::string();
}

// Tiempos grabados por el operador; vacío si no hay o si las estrofas ya no son las mismas.
std::vector<proyecthor::core::SlideCue> RecordedTimeline(const nlohmann::json& meta,
                                                         const std::vector<std::string>& bodies) {
    std::vector<proyecthor::core::SlideCue> out;
    const auto it = meta.find("cues");
    if (it == meta.end() || !it->is_array()) return out;
    for (const auto& c : *it) {
        if (!c.is_object() || !c.contains("ms") || !c.contains("slide") || !c.contains("text")) return {};
        if (!c["ms"].is_number_integer() || !c["slide"].is_number_integer() || !c["text"].is_string()) return {};
        const int slide = c["slide"].get<int>();
        if (slide < 0 || slide >= static_cast<int>(bodies.size()) || c["text"].get<std::string>() != bodies[slide]) return {};
        out.push_back({ c["ms"].get<int64_t>(), slide });
    }
    return out;
}
} // namespace

void SlintApp::SelectLibraryItem(int filteredIdx) {
    if (filteredIdx < 0 || filteredIdx >= static_cast<int>(m_FilteredIndices.size())) return;
    int realIdx = m_FilteredIndices[filteredIdx];
    const auto& entry = m_AllEntries[realIdx];
    m_Main->set_selected_library_path(slint::SharedString(entry.path));

    if (m_ActiveTab == 0) {
        CloseSongEditorIfClean();
        m_Main->set_selected_item_title(slint::SharedString(entry.title));
        m_Main->set_selected_song_author(slint::SharedString(entry.author));
        m_Main->set_song_has_sync(!SongLrc(ReadSongMetaJson(entry.path)).empty());
        std::vector<std::string> labels;
        auto stanzas = ParseSongStanzas(entry.path, &labels);
        int matchedStanza = -1;
        if (auto it = m_SearchMatchedStanzas.find(entry.path); it != m_SearchMatchedStanzas.end()) {
            matchedStanza = it->second;
        } else if (!m_SearchQuery.empty()) {
            std::string needle = FoldKey(m_SearchQuery);
            for (size_t si = 0; si < stanzas.size(); ++si) {
                if (FoldKey(stanzas[si]).find(needle) != std::string::npos) {
                    matchedStanza = static_cast<int>(si);
                    break;
                }
            }
        }
        m_SlidesModel->clear();
        for (size_t i = 0; i < stanzas.size(); ++i) {
            SlideItem s;
            std::string badge = (i < labels.size() && !labels[i].empty())
                ? labels[i] : (Tr("Estrofa ") + std::to_string(i + 1));
            if (static_cast<int>(i) == matchedStanza) {
                badge += Tr(" • Coincide");
            }
            s.badge    = slint::SharedString(badge);
            s.body     = slint::SharedString(stanzas[i]);
            s.ref_text = slint::SharedString(entry.title);
            m_SlidesModel->push_back(s);
        }
        // "EN VIVO" solo si esta canción es la que está en pantalla; la coincidencia
        // de búsqueda se resalta aparte (no mueve el punto de partida de Siguiente).
        const bool isLiveSong = !m_LiveIsBible && !m_RawLiveText.empty() && entry.path == m_LiveSongPath &&
                                m_LiveSongIdx >= 0 && m_LiveSongIdx < static_cast<int>(stanzas.size());
        m_Main->set_active_slide_index(isLiveSong ? m_LiveSongIdx : -1);
        m_Main->set_search_match_slide_index(
            (matchedStanza >= 0 && matchedStanza < static_cast<int>(stanzas.size())) ? matchedStanza : -1);
        RebuildSlideGridRows();
    } else if (m_ActiveTab == 10) {
        if (entry.isWeb) {
            m_DocSubtab = 1;
            m_Main->set_doc_subtab(1);
            std::string targetUrl = entry.webUrl.empty() ? entry.path : entry.webUrl;
            m_Main->set_web_url_input(slint::SharedString(targetUrl));
            NavigateWebAsync(targetUrl, false);
        } else {
            m_DocSubtab = 0;
            m_Main->set_doc_subtab(0);
            OpenDocumentAsync(entry.path);
        }
    } else if (m_ActiveTab == 2) {
        // Multimedia: Load into Preview ONLY (does NOT interrupt Live output until user clicks "Enviar a Pantalla" or "+ Cola Videos")
        m_SelectedPreviewEntry    = entry;
        m_HasSelectedPreviewEntry = true;
        m_Main->set_selected_item_title(slint::SharedString(entry.title));
        m_Main->set_selected_media_info(slint::SharedString(std::string(Tr(entry.subtitle.c_str())) + " • " + PathToUtf8(Utf8ToFsPath(entry.path).filename())));

        slint::Image thumb;
        if ((entry.isVideo || entry.isImage) && LoadOrCreateThumbnail(entry.path, entry.isVideo, thumb)) {
            m_Main->set_selected_media_preview(thumb);
            m_Main->set_has_selected_media_preview(true);
        } else {
            m_Main->set_has_selected_media_preview(false);
        }
        m_SlidesModel->clear();
        m_Main->set_active_slide_index(-1);
    } else if (m_ActiveTab == 3) {
        // Fondos / Overlays: Preview + immediate live apply
        m_SelectedPreviewEntry    = entry;
        m_HasSelectedPreviewEntry = true;
        m_Main->set_selected_item_title(slint::SharedString(entry.title));
        m_Main->set_selected_media_info(slint::SharedString(std::string(Tr(entry.subtitle.c_str())) + " • " + PathToUtf8(Utf8ToFsPath(entry.path).filename())));

        slint::Image thumb;
        if (LoadOrCreateThumbnail(entry.path, entry.isVideo, thumb)) {
            m_Main->set_selected_media_preview(thumb);
            m_Main->set_has_selected_media_preview(true);
        } else {
            m_Main->set_has_selected_media_preview(false);
        }
        ProjectSelectedMedia();
        m_SlidesModel->clear();
        m_Main->set_active_slide_index(-1);
    }
}

void SlintApp::ProjectSlide(int index) {
    if (OutputLockBlocks()) return;
    if (index < 0 || index >= static_cast<int>(m_SlidesModel->row_count())) return;
    if (m_ActiveTab >= 2) return;

    auto slide = m_SlidesModel->row_data(index);
    if (!slide.has_value()) return;
    EnsureAudienceOutput();

    if (!m_AutoPath.empty() &&
        (m_ActiveTab != 0 || std::string(m_Main->get_selected_library_path()) != m_AutoPath)) {
        StopAutoLyrics();
    }
    StopAutoSongs(false);
    NoteOperatorSlide(index);
    m_LiveIsBible = (m_ActiveTab == 1);
    m_RawLiveText = std::string(slide->body);
    m_RawLiveRef  = std::string(slide->ref_text);
    m_LiveBiblePart = 0;
    for (int k = index - 1; k >= 0; --k) {
        auto prev = m_SlidesModel->row_data(k);
        if (!prev || prev->ref_text != slide->ref_text) break;
        ++m_LiveBiblePart;
    }
    UpdateBibleLiveIndex();

    for (int i = 0; i < static_cast<int>(m_Screens.size()); ++i) {
        if (!IsScreenTargeted(i)) continue;
        SetScreenLiveText(m_Screens[i], m_RawLiveText, m_RawLiveRef, m_LiveIsBible);
    }

    if (m_ActiveTab == 0) {
        // Copia de las estrofas en vivo (pocas cadenas): el pedal sigue con ellas
        // aunque se cambie de pestaña o se previsualice otra canción.
        const std::string livePath(m_Main->get_selected_library_path());
        if (livePath != m_LiveSongPath || m_LiveSongSlides.size() != m_SlidesModel->row_count()) {
            m_LiveSongSlides.clear();
            for (size_t k = 0; k < m_SlidesModel->row_count(); ++k) {
                if (auto r = m_SlidesModel->row_data(k)) m_LiveSongSlides.push_back(*r);
            }
            m_LiveSongPath = livePath;
        }
        m_LiveSongIdx = index;
    } else {
        m_LiveSongSlides.clear();
        m_LiveSongPath.clear();
        m_LiveSongIdx = -1;
    }

    if (m_ActiveTab == 1) {
        PushBibleHistory(std::string(slide->badge), std::string(slide->body), std::string(slide->ref_text));
        // Un versículo suelto sustituye a la selección múltiple y a sus páginas.
        m_BiblePages.clear();
        m_BiblePageIdx = 0;
        m_Main->set_bible_page_count(0);
        m_BibleSelAnchor = m_BibleSelCursor = slide->verse_num;
        if (slide->verse_num > 0) SetBibleSelection({ slide->verse_num }, false);
    }
    SyncStageNextSlide();
    SyncTilesState();
    SyncScreenOutputs();
    if (IsScreenTargeted(0)) {
        TriggerSlideTransition();
    }
}

bool SlintApp::StepLiveSong(int delta) {
    if (m_ActiveTab == 1) return false;
    if (m_LiveIsBible || m_RawLiveText.empty() || m_LiveSongSlides.empty() || m_LiveSongIdx < 0) return false;
    // Viendo la propia canción en vivo: la navegación normal ya la cubre.
    if (m_ActiveTab == 0 && std::string(m_Main->get_selected_library_path()) == m_LiveSongPath) return false;
    const int n = static_cast<int>(m_LiveSongSlides.size());
    const int target = std::clamp(m_LiveSongIdx + delta, 0, n - 1);
    if (m_LiveSongPath == m_AutoPath || m_LiveSongPath == m_RecPath) NoteOperatorSlide(target);
    ShowLiveSongSlide(target);
    return true;
}

// Proyecta una estrofa de m_LiveSongSlides aunque la vista muestre otra cosa.
void SlintApp::ShowLiveSongSlide(int index) {
    const int n = static_cast<int>(m_LiveSongSlides.size());
    if (index < 0 || index >= n) return;
    m_LiveSongIdx = index;
    const auto& sl = m_LiveSongSlides[index];
    m_LiveIsBible = false;
    m_RawLiveText = std::string(sl.body);
    m_RawLiveRef  = std::string(sl.ref_text);
    m_LiveBiblePart = 0;
    for (int i = 0; i < static_cast<int>(m_Screens.size()); ++i) {
        if (!IsScreenTargeted(i)) continue;
        SetScreenLiveText(m_Screens[i], m_RawLiveText, m_RawLiveRef, false);
    }
    m_Stage->set_next_text(index + 1 < n ? m_LiveSongSlides[index + 1].body : slint::SharedString());
    if (m_ActiveTab == 0 && std::string(m_Main->get_selected_library_path()) == m_LiveSongPath) {
        m_Main->set_active_slide_index(index);
    }
    SyncTilesState();
    SyncScreenOutputs();
    if (IsScreenTargeted(0)) TriggerSlideTransition();
}

void SlintApp::SyncStageNextSlide() {
    int cur = m_Main->get_active_slide_index();
    int count = static_cast<int>(m_SlidesModel->row_count());
    if (cur >= 0 && cur + 1 < count) {
        auto next = m_SlidesModel->row_data(cur + 1);
        if (next.has_value()) {
            m_Stage->set_next_text(next->body);
            return;
        }
    }
    m_Stage->set_next_text("");
}

void SlintApp::ClearText() {
    if (OutputLockBlocks()) return;
    StopAutoSongs(false);
    StopAutoLyrics();
    if (IsScreenTargeted(0)) {
        m_RawLiveText.clear();
        m_RawLiveRef.clear();
        m_LiveIsBible = false;
        m_Main->set_active_slide_index(-1);
        m_Main->set_bible_live_slide_idx(-1);
    }
    for (int i = 0; i < static_cast<int>(m_Screens.size()); ++i) {
        if (!IsScreenTargeted(i)) continue;
        m_Screens[i].rawText.clear();
        m_Screens[i].rawRef.clear();
        m_Screens[i].displayText.clear();
        m_Screens[i].displayRef.clear();
        m_Screens[i].isBible = false;
    }
    if (IsScreenTargeted(2)) {
        m_Stage->set_next_text("");
    }
    SyncScreenOutputs();
}

void SlintApp::ClearBackground() {
    if (OutputLockBlocks()) return;
    // Web/documento en vivo: apagarlo, o con Sync ON el siguiente frame lo volvería a proyectar.
    m_WebLiveActive = false;
    m_WebProjectFirstFrame = false;
    m_Main->set_web_live_active(false);
    m_ActiveDocPageIdx = -1;
    m_Main->set_active_doc_page_idx(-1);
    for (int i = 0; i < static_cast<int>(m_Screens.size()); ++i) {
        if (!IsScreenTargeted(i)) continue;
        m_Screens[i].bgName       = "Sin fondo";
        m_Screens[i].bgPath.clear();
        m_Screens[i].hasBgImage   = false;
        m_Screens[i].bgIsStatic   = false;
        m_Screens[i].bgIsVideo    = false;
        m_Screens[i].hasBgThumb   = false;
        m_Screens[i].bgImage      = slint::Image();
        m_Screens[i].bgThumb      = slint::Image();
        m_Screens[i].bgSolidColor = slint::Color::from_rgb_uint8(3, 3, 4);
        m_Screens[i].bgSolidRgb[0] = 0.0f;
        m_Screens[i].bgSolidRgb[1] = 0.0f;
        m_Screens[i].bgSolidRgb[2] = 0.0f;
    }

    bool anyVideoStillUsed = false;
    for (const auto& sc : m_Screens) {
        if (sc.bgIsVideo) { anyVideoStillUsed = true; break; }
    }
    if (!anyVideoStillUsed) {
        m_Player.Stop();
        m_CurrentBgPath.clear();
        m_HasStaticImage = false;
        m_HasVideoBg = false;
        m_Main->set_media_position(0.0f);
        m_Main->set_media_time_label("00:00 / 00:00");
    }
    if (IsScreenTargeted(1)) {
        ClearLanFrame();
    }
    ReleaseStaticSourceIfUnused();
    SyncScreenOutputs();
}

void SlintApp::ClearOverlay() {
    if (OutputLockBlocks()) return;
    if (IsScreenTargeted(0)) {
        m_ActiveOverlayPath.clear();
    }
    for (int i = 0; i < static_cast<int>(m_Screens.size()); ++i) {
        if (!IsScreenTargeted(i)) continue;
        m_Screens[i].overlayName = "Sin overlay";
        m_Screens[i].overlayPath.clear();
        m_Screens[i].hasOverlayImage = false;
        m_Screens[i].hasOverlayThumb = false;
        m_Screens[i].overlayImage    = slint::Image();
        m_Screens[i].overlayThumb    = slint::Image();
        m_Screens[i].hasCustomOverlay = false;
    }
    RefreshOverlayQueueModel();
    RefreshOverlayLayers();
    SyncClockOverlay();
    SyncScreenOutputs();
}

void SlintApp::ClearAll() {
    if (OutputLockBlocks()) return;
    for (int i = 0; i < static_cast<int>(m_Screens.size()); ++i) {
        if (!IsScreenTargeted(i)) continue;
        m_Screens[i].hasCustomOverlay = false;
        m_Screens[i].alertText.clear();
    }
    ClearText();
    ClearBackground();
    ClearOverlay();
}

void SlintApp::ScanSystemFonts() {
    m_AllSystemFonts.clear();
    m_SystemFontFiles.clear();
#ifdef _WIN32
    m_DefaultSansFont  = "Arial";
    m_DefaultSerifFont = "Georgia";
    m_DefaultMonoFont  = "Consolas";
    m_AllSystemFonts = {
        "Arial", "Bahnschrift", "Calibri", "Cambria", "Candara", "Comic Sans MS",
        "Consolas", "Constantia", "Corbel", "Courier New", "Ebrima",
        "Franklin Gothic Medium", "Gabriola", "Georgia", "Impact", "Lucida Console",
        "Montserrat", "Open Sans", "Roboto", "Segoe UI", "Tahoma",
        "Times New Roman", "Trebuchet MS", "Verdana"
    };
#elif defined(__APPLE__)
    m_DefaultSansFont  = "Helvetica Neue";
    m_DefaultSerifFont = "Georgia";
    m_DefaultMonoFont  = "Menlo";
    m_AllSystemFonts = {
        "Arial", "Avenir", "Avenir Next", "Courier New", "Futura", "Georgia",
        "Gill Sans", "Helvetica", "Helvetica Neue", "Impact", "Menlo",
        "Monaco", "Optima", "Palatino", "SF Pro", "Times New Roman",
        "Trebuchet MS", "Verdana"
    };
    const char* homeEnv = std::getenv("HOME");
    std::vector<fs::path> macFontDirs = {
        "/System/Library/Fonts",
        "/System/Library/Fonts/Supplemental",
        "/Library/Fonts"
    };
    if (homeEnv) macFontDirs.push_back(fs::path(homeEnv) / "Library/Fonts");
    for (const auto& dir : macFontDirs) {
        std::error_code ec;
        if (!fs::exists(dir, ec) || !fs::is_directory(dir, ec)) continue;
        for (const auto& entry : fs::directory_iterator(dir, ec)) {
            if (!entry.is_regular_file(ec)) continue;
            if (!HasExtension(entry.path(), { ".ttf", ".otf" })) continue;
            std::string stem = PathToUtf8(entry.path().stem());
            if (stem.empty() || stem[0] == '.') continue;
            if (m_SystemFontFiles.find(stem) == m_SystemFontFiles.end()) {
                m_SystemFontFiles[stem] = PathToUtf8(entry.path());
            }
            if (std::find(m_AllSystemFonts.begin(), m_AllSystemFonts.end(), stem) == m_AllSystemFonts.end()) {
                m_AllSystemFonts.push_back(stem);
            }
        }
    }
    std::sort(m_AllSystemFonts.begin(), m_AllSystemFonts.end());
#else
    auto trimLine = [](std::string s) {
        while (!s.empty() && (s.back() == '\n' || s.back() == '\r' || s.back() == ' ')) s.pop_back();
        while (!s.empty() && s.front() == ' ') s.erase(s.begin());
        return s;
    };
    // Valores por defecto: una sola llamada (un shell en vez de tres). Se necesitan ya,
    // porque los estilos de proyección guardados los resuelven al cargar.
    {
        std::istringstream defs(RunCommandCapture(
            "fc-match -f '%{family[0]}' sans 2>/dev/null; echo; "
            "fc-match -f '%{family[0]}' serif 2>/dev/null; echo; "
            "fc-match -f '%{family[0]}' monospace 2>/dev/null; echo"));
        std::string l1, l2, l3;
        std::getline(defs, l1); std::getline(defs, l2); std::getline(defs, l3);
        l1 = trimLine(l1); l2 = trimLine(l2); l3 = trimLine(l3);
        m_DefaultSansFont = l1; m_DefaultSerifFont = l2; m_DefaultMonoFont = l3;
    }
    if (m_DefaultSansFont.empty())  m_DefaultSansFont  = "Noto Sans";
    if (m_DefaultSerifFont.empty()) m_DefaultSerifFont = "Noto Serif";
    if (m_DefaultMonoFont.empty())  m_DefaultMonoFont  = "Noto Sans Mono";

    // fc-list (lento en HDD / muchas fuentes) va a un hilo; la lista y los archivos se
    // publican en el hilo de UI. Hasta entonces el selector sale vacío y la LAN usa la
    // fuente por defecto del navegador.
    if (m_FontScanThread.joinable()) return; // ya en curso
    auto alive = m_AppAliveFlag;
    m_FontScanThread = std::thread([this, alive, trimLine]() {
        std::unordered_map<std::string, std::string> fontFiles;
        std::string raw = RunCommandCapture("fc-list : family style file 2>/dev/null");
        std::istringstream iss(raw);
        std::string line;
        std::vector<std::string> unique;
        std::unordered_map<std::string, int> fontScore;
        while (std::getline(iss, line)) {
            if (!line.empty() && line.back() == '\r') line.pop_back();
            auto firstColon = line.find(':');
            if (firstColon == std::string::npos) continue;
            std::string filePath = trimLine(line.substr(0, firstColon));
            std::string rest     = line.substr(firstColon + 1);
            auto stylePos        = rest.find(":style=");
            std::string famPart  = (stylePos != std::string::npos) ? rest.substr(0, stylePos) : rest;
            std::string stylePart = (stylePos != std::string::npos) ? rest.substr(stylePos + 7) : "";

            // fc-list can output comma-separated aliases per line; take primary family
            auto comma = famPart.find(',');
            if (comma != std::string::npos) famPart = famPart.substr(0, comma);
            std::string fam = trimLine(famPart);
            if (fam.empty()) continue;
            std::string low = ToLowerUtf8(fam);
            if (low.find(".pcf") != std::string::npos || low.find("cursor") != std::string::npos ||
                low.find("icomoon") != std::string::npos || low.find("fontawesome") != std::string::npos ||
                low.find("emoji") != std::string::npos || low.find("dingbat") != std::string::npos) {
                continue;
            }
            unique.push_back(fam);

            // Cache best .ttf / .otf file per family for LAN @font-face serving
            std::string lowFile = ToLowerUtf8(filePath);
            if (lowFile.size() >= 4 &&
                (lowFile.rfind(".ttf") == lowFile.size() - 4 || lowFile.rfind(".otf") == lowFile.size() - 4)) {
                std::string lowStyle = ToLowerUtf8(stylePart);
                int score = 1;
                if (lowStyle.find("regular") != std::string::npos) score = 5;
                else if (lowStyle.find("medium") != std::string::npos) score = 4;
                else if (lowStyle.find("bold") != std::string::npos) score = 3;
                if (lowStyle.find("italic") != std::string::npos || lowStyle.find("oblique") != std::string::npos) score -= 2;
                auto it = fontScore.find(fam);
                if (it == fontScore.end() || score > it->second) {
                    fontScore[fam] = score;
                    fontFiles[fam] = filePath;
                }
            }
        }
        std::sort(unique.begin(), unique.end());
        unique.erase(std::unique(unique.begin(), unique.end()), unique.end());
        if (!alive->load(std::memory_order_acquire)) return;
        slint::invoke_from_event_loop([this, alive, fams = std::move(unique), files = std::move(fontFiles)]() mutable {
            if (!alive->load(std::memory_order_acquire)) return;
            m_AllSystemFonts  = std::move(fams);
            m_SystemFontFiles = std::move(files);
            RefreshFontPickerModel("");
        });
    });
    return;
#endif
    RefreshFontPickerModel("");
}

void SlintApp::RefreshFontPickerModel(const std::string& filter) {
    m_SystemFontsModel->clear();
    std::string needle = ToLowerUtf8(filter);
    for (const auto& fam : m_AllSystemFonts) {
        if (!needle.empty() && ToLowerUtf8(fam).find(needle) == std::string::npos) continue;
        m_SystemFontsModel->push_back(slint::SharedString(fam));
    }
}

std::string SlintApp::ResolveFontPreset(int presetIdx) const {
    switch (presetIdx) {
        case 1: return m_DefaultSansFont;
        case 2: return m_DefaultSerifFont;
        case 3: return m_DefaultMonoFont;
        default: return "";
    }
}

std::string SlintApp::ResolveStyleFontName(const SavedTextStyle& st, bool indexBox) const {
    if (indexBox) {
        if (!st.indexFontName.empty()) return st.indexFontName;
        return ResolveFontPreset(st.indexFontFamIdx);
    }
    if (!st.fontName.empty()) return st.fontName;
    const std::string preset = ResolveFontPreset(st.fontFamIdx);
    // «Predeterminada» = la sans del sistema, dicha por su nombre: así Público, Stage, la vista previa y
    // la página LAN usan la misma fuente y cortan las líneas igual.
    return preset.empty() ? m_DefaultSansFont : preset;
}

std::string SlintApp::ResolveFontFilePath(const std::string& family, int weight) const {
    if (family.empty() || family == "Predeterminada") return "";
#if !defined(_WIN32) && !defined(__APPLE__)
    // fontconfig da el archivo del grosor pedido. Se guarda: esto se consulta en cada sincronización.
    static std::map<std::string, std::string> cache;
    if (family.find_first_of("'\\\n") == std::string::npos) {
        const std::string key = family + (weight >= 900 ? ":black" : weight >= 800 ? ":extrabold" : weight >= 700 ? ":bold" : ":regular");
        auto hit = cache.find(key);
        if (hit == cache.end()) {
            std::string out;
            const std::string cmd = "fc-match -f '%{file}' '" + family + ":weight=" + key.substr(family.size() + 1) + "' 2>/dev/null";
            if (FILE* p = popen(cmd.c_str(), "r")) {
                char buf[512];
                while (std::fgets(buf, sizeof(buf), p)) out += buf;
                pclose(p);
            }
            hit = cache.emplace(key, out).first;
        }
        if (!hit->second.empty()) return hit->second;
    }
#else
    (void)weight;
#endif
    auto it = m_SystemFontFiles.find(family);
    if (it != m_SystemFontFiles.end()) return it->second;
    return "";
}

void SlintApp::SetScreenLiveText(ScreenOutputState& sc, const std::string& rawText, const std::string& rawRef, bool isBible) {
    sc.isBible     = isBible;
    sc.rawText     = rawText;
    sc.rawRef      = rawRef;
    const auto& st = StyleOf(sc);
    sc.displayText = st.uppercase ? ToUpperUtf8(rawText) : rawText;
    sc.displayRef  = (isBible && st.indexUppercase) ? ToUpperUtf8(rawRef) : rawRef;
}

void SlintApp::ApplyStyleToProjector(const SavedTextStyle& st, ProjectorWindow& proj) {
    static const int kFontWeights[] = { 400, 700, 900 };
    int wtIdx    = std::clamp(st.fontWtIdx, 0, 2);
    int idxWtIdx = std::clamp(st.indexFontWtIdx, 0, 2);
    std::string mainFont = ResolveStyleFontName(st, false);
    std::string idxFont  = ResolveStyleFontName(st, true);

    proj.set_text_size(st.textSize);
    proj.set_text_fit_mode(st.textFitMode);
    proj.set_text_align(st.textAlign);
    proj.set_text_valign(st.textValign);
    proj.set_text_shadow(st.shadow);
    proj.set_text_outline(st.outline);
    proj.set_text_glow(st.glow);
    proj.set_text_neon(st.neon);
    proj.set_text_3d(st.text3d);
    proj.set_text_underline(st.underline);
    proj.set_text_box_bg(st.boxBg);
    proj.set_text_color(slint::Color::from_rgb_uint8(st.colorR, st.colorG, st.colorB));
    proj.set_font_family_name(slint::SharedString(mainFont));
    proj.set_font_weight_val(kFontWeights[wtIdx]);
    proj.set_text_margin_h(st.marginH);
    proj.set_lyrics_pos_x(st.lyricsPosX);
    proj.set_lyrics_pos_y(st.lyricsPosY);
    proj.set_lyrics_width(st.lyricsWidth);
    proj.set_lyrics_height(st.lyricsHeight);

    proj.set_index_box_enabled(st.indexEnabled);
    proj.set_index_pos_x(st.indexPosX);
    proj.set_index_pos_y(st.indexPosY);
    proj.set_index_width(st.indexWidth);
    proj.set_index_height(st.indexHeight);
    proj.set_index_size(st.indexSize);
    proj.set_index_align(st.indexAlign);
    proj.set_index_color(slint::Color::from_rgb_uint8(st.indexColorR, st.indexColorG, st.indexColorB));
    proj.set_index_font_family_name(slint::SharedString(idxFont));
    proj.set_index_font_weight_val(kFontWeights[idxWtIdx]);
    proj.set_index_shadow(st.indexShadow);
    proj.set_index_outline(st.indexOutline);
    proj.set_index_glow(st.indexGlow);
    proj.set_index_box_bg(st.indexBoxBg);

    proj.set_transition_type(m_Main->get_transition_type());
    proj.set_transition_dur(static_cast<int64_t>(m_Main->get_transition_duration_ms()));
}

void SlintApp::SyncProjectorStyle() {
    std::string mainFont(m_Main->get_font_family_name());
    if (mainFont.empty() && m_Main->get_font_family_idx() > 0) {
        mainFont = ResolveFontPreset(m_Main->get_font_family_idx());
        m_Main->set_font_family_name(slint::SharedString(mainFont));
    }
    std::string idxFont(m_Main->get_index_font_family_name());
    if (idxFont.empty() && m_Main->get_index_font_family_idx() > 0) {
        idxFont = ResolveFontPreset(m_Main->get_index_font_family_idx());
        m_Main->set_index_font_family_name(slint::SharedString(idxFont));
    }

    if (m_Main->get_style_editor_open()) {
        // While editing in Style Editor, live-preview onto Projector only if targeting All or Público
        if (!AudienceFrozen() && (m_StyleTargetMode == 0 || m_StyleTargetMode == 1)) {
            ApplyStyleToProjector(CaptureCurrentStyleFromUI(""), *m_Projector);
        }
        return;
    }

    // Normal mode: every screen uses its own independent SavedTextStyle (estado en m_Registry)
    for (auto& sc : m_Screens) RefreshScreenDisplay(sc);
    SyncScreenOutputs();
}

SlintApp::SavedTextStyle SlintApp::CaptureCurrentStyleFromUI(const std::string& name) const {
    SavedTextStyle st;
    st.name            = name;
    st.textSize        = m_Main->get_text_size();
    st.marginH         = m_Main->get_text_margin_h();
    st.lyricsPosX      = m_Main->get_lyrics_pos_x();
    st.lyricsPosY      = m_Main->get_lyrics_pos_y();
    st.lyricsWidth     = m_Main->get_lyrics_width();
    st.lyricsHeight    = m_Main->get_lyrics_height();
    st.indexEnabled    = m_Main->get_index_box_enabled();
    st.indexPosX       = m_Main->get_index_pos_x();
    st.indexPosY       = m_Main->get_index_pos_y();
    st.indexWidth      = m_Main->get_index_width();
    st.indexHeight     = m_Main->get_index_height();
    st.indexSize       = m_Main->get_index_size();
    st.indexAlign      = m_Main->get_index_align();
    st.indexFontFamIdx = m_Main->get_index_font_family_idx();
    st.indexFontName   = std::string(m_Main->get_index_font_family_name());
    st.indexFontWtIdx  = m_Main->get_index_font_weight_idx();
    st.indexColorR     = static_cast<uint8_t>(std::clamp(m_Main->get_index_color_r(), 0.0f, 255.0f));
    st.indexColorG     = static_cast<uint8_t>(std::clamp(m_Main->get_index_color_g(), 0.0f, 255.0f));
    st.indexColorB     = static_cast<uint8_t>(std::clamp(m_Main->get_index_color_b(), 0.0f, 255.0f));
    st.indexShadow     = m_Main->get_index_shadow();
    st.indexOutline    = m_Main->get_index_outline();
    st.indexGlow       = m_Main->get_index_glow();
    st.indexBoxBg      = m_Main->get_index_box_bg();
    st.indexUppercase  = m_Main->get_index_uppercase();
    st.textAlign       = m_Main->get_text_align();
    st.textValign      = m_Main->get_text_valign();
    st.colorR          = static_cast<uint8_t>(std::clamp(m_Main->get_text_color_r(), 0.0f, 255.0f));
    st.colorG          = static_cast<uint8_t>(std::clamp(m_Main->get_text_color_g(), 0.0f, 255.0f));
    st.colorB          = static_cast<uint8_t>(std::clamp(m_Main->get_text_color_b(), 0.0f, 255.0f));
    st.fontFamIdx      = m_Main->get_font_family_idx();
    st.fontName        = std::string(m_Main->get_font_family_name());
    st.fontWtIdx       = m_Main->get_font_weight_idx();
    st.shadow          = m_Main->get_text_shadow();
    st.outline         = m_Main->get_text_outline();
    st.glow            = m_Main->get_text_glow();
    st.neon            = m_Main->get_text_neon();
    st.text3d          = m_Main->get_text_3d();
    st.underline       = m_Main->get_text_underline();
    st.uppercase       = m_Main->get_text_uppercase();
    st.boxBg           = m_Main->get_text_box_bg();
    st.textFitMode     = m_Main->get_text_fit_mode();
    return st;
}

void SlintApp::ApplyStyleStructToUI(const SavedTextStyle& st) {
    m_Main->set_text_size(st.textSize);
    m_Main->set_text_margin_h(st.marginH);
    m_Main->set_lyrics_pos_x(st.lyricsPosX);
    m_Main->set_lyrics_pos_y(st.lyricsPosY);
    m_Main->set_lyrics_width(st.lyricsWidth);
    m_Main->set_lyrics_height(st.lyricsHeight);
    m_Main->set_index_box_enabled(st.indexEnabled);
    m_Main->set_index_pos_x(st.indexPosX);
    m_Main->set_index_pos_y(st.indexPosY);
    m_Main->set_index_width(st.indexWidth);
    m_Main->set_index_height(st.indexHeight);
    m_Main->set_index_size(st.indexSize);
    m_Main->set_index_align(st.indexAlign);
    m_Main->set_index_font_family_idx(st.indexFontFamIdx);
    m_Main->set_index_font_family_name(slint::SharedString(
        !st.indexFontName.empty() ? st.indexFontName : ResolveFontPreset(st.indexFontFamIdx)));
    m_Main->set_index_font_weight_idx(st.indexFontWtIdx);
    m_Main->set_index_shadow(st.indexShadow);
    m_Main->set_index_outline(st.indexOutline);
    m_Main->set_index_glow(st.indexGlow);
    m_Main->set_index_box_bg(st.indexBoxBg);
    m_Main->set_index_uppercase(st.indexUppercase);
    m_Main->set_text_align(st.textAlign);
    m_Main->set_text_valign(st.textValign);
    m_Main->set_font_family_idx(st.fontFamIdx);
    m_Main->set_font_family_name(slint::SharedString(
        !st.fontName.empty() ? st.fontName : ResolveFontPreset(st.fontFamIdx)));
    m_Main->set_font_weight_idx(st.fontWtIdx);
    m_Main->set_text_shadow(st.shadow);
    m_Main->set_text_outline(st.outline);
    m_Main->set_text_glow(st.glow);
    m_Main->set_text_neon(st.neon);
    m_Main->set_text_3d(st.text3d);
    m_Main->set_text_underline(st.underline);
    m_Main->set_text_uppercase(st.uppercase);
    m_Main->set_text_box_bg(st.boxBg);
    m_Main->set_text_fit_mode(st.textFitMode);
    SetIndexColorRGB(st.indexColorR, st.indexColorG, st.indexColorB);
    SetTextColorRGB(st.colorR, st.colorG, st.colorB);
}

std::string SlintApp::GetStyleTargetShortLabel(int targetMode) const {
    if (targetMode <= 0) return Tr("Todas las pantallas");
    int scrIdx = targetMode - 1;
    if (scrIdx == 0) return "Público";
    if (scrIdx == 1) return "LAN (8080)";
    if (scrIdx == 2) return "Stage";
    if (scrIdx >= 0 && scrIdx < static_cast<int>(m_Screens.size())) return ScreenLogic(scrIdx).name;
    return Tr("Todas las pantallas");
}

void SlintApp::SelectStyleTarget(int targetMode) {
    m_StyleTargetMode = std::clamp(targetMode, 0, static_cast<int>(m_Screens.size()));
    m_Main->set_style_target_mode(m_StyleTargetMode);
    m_Main->set_style_target_label(slint::SharedString(GetStyleTargetShortLabel(m_StyleTargetMode)));
    if (m_StyleTargetMode >= 1) {
        int scrIdx = m_StyleTargetMode - 1;
        if (scrIdx < static_cast<int>(m_Screens.size())) {
            m_Main->set_active_saved_style_idx(AssignedStyleIdx(scrIdx));
            m_Registry.inspect(ScreenIdAt(scrIdx));
            m_Main->set_inspected_screen_idx(scrIdx);
            SyncInspectedScreenToPreview();
            RefreshActiveLayersModel();
            RefreshScreenMatrixModel();
        }
    } else if (!m_Screens.empty()) {
        int firstIdx = AssignedStyleIdx(0);
        bool allLinkedSame = true;
        for (int i = 1; i < static_cast<int>(m_Screens.size()); ++i) {
            if (!UsesOwnStyle(i) && AssignedStyleIdx(i) != firstIdx) {
                allLinkedSame = false;
                break;
            }
        }
        m_Main->set_active_saved_style_idx(allLinkedSame ? firstIdx : -1);
    }
    RefreshSavedStylesModel();
}

void SlintApp::SetScreenOwnStyle(int screenIdx, bool enabled) {
    if (screenIdx <= 0 || screenIdx >= static_cast<int>(m_Screens.size())) return;
    // El registro decide: al desactivar copia el estilo (y la asignación) de Público.
    m_Registry.setOwnStyle(ScreenIdAt(screenIdx), enabled);
    RefreshScreenDisplay(m_Screens[screenIdx]);
    SyncScreenOutputs();
    RefreshSavedStylesModel();
    SavePersistedState();
}

void SlintApp::ApplyCustomStyleToScreen(int styleIdx, int screenIdx) {
    if (styleIdx < 0 || styleIdx >= static_cast<int>(m_StyleStore.size())) return;
    const std::string styleName = m_StyleStore.styles()[styleIdx].name;
    if (screenIdx < 0) {
        // Todas: el estilo se aplica a todas las pantallas.
        m_StyleStore.applyToScreen(m_Registry, styleName, proyecthor::core::kAllScreens);
    } else if (screenIdx < static_cast<int>(m_Screens.size())) {
        // Público: solo cambia Público. Pantalla secundaria (LAN, Stage, sala): el registro activa el
        // estilo independiente y NO afecta a Público ni a otras pantallas.
        m_StyleStore.applyToScreen(m_Registry, styleName, ScreenIdAt(screenIdx));
    } else {
        return;
    }
    for (auto& sc : m_Screens) RefreshScreenDisplay(sc);
    const SavedTextStyle& st = m_StyleStore.styles()[styleIdx];

    if (screenIdx <= 0) {
        ApplyStyleStructToUI(st);
        m_Main->set_active_saved_style_idx(styleIdx);
    } else if (m_StyleTargetMode >= 1 && (m_StyleTargetMode - 1) == screenIdx) {
        m_Main->set_active_saved_style_idx(styleIdx);
    }
    if (screenIdx >= 0 && screenIdx < static_cast<int>(m_Screens.size())) {
        m_Registry.inspect(ScreenIdAt(screenIdx));
        m_Main->set_inspected_screen_idx(screenIdx);
    }
    SyncScreenOutputs();
    RefreshSavedStylesModel();
    SavePersistedState();
}

void SlintApp::OpenNewStyleEditor() {
    m_StyleBeforeEdit = CaptureCurrentStyleFromUI("");
    m_EditingStyleIdx = -1;
    int seedIdx = (m_StyleTargetMode >= 1 && (m_StyleTargetMode - 1) < static_cast<int>(m_Screens.size()))
        ? (m_StyleTargetMode - 1)
        : 0;
    if (seedIdx >= 0 && seedIdx < static_cast<int>(m_Screens.size())) {
        ApplyStyleStructToUI(StyleOf(seedIdx));
    }
    m_Main->set_editing_style_name(Tr("Mi Estilo ") + slint::SharedString(std::to_string(m_StyleStore.size() + 1)));
    m_Main->set_style_editor_box(0);
    m_Main->set_style_editor_open(true);
    m_OverlayEditorOpen = false;
    m_Main->set_overlay_editor_open(false);
}

void SlintApp::OpenEditStyleEditor(int idx) {
    if (idx < 0 || idx >= static_cast<int>(m_StyleStore.size())) return;
    m_StyleBeforeEdit = CaptureCurrentStyleFromUI("");
    m_EditingStyleIdx = idx;
    ApplyStyleStructToUI(m_StyleStore.styles()[idx]);
    m_Main->set_editing_style_name(slint::SharedString(m_StyleStore.styles()[idx].name));
    m_Main->set_style_editor_box(0);
    m_Main->set_style_editor_open(true);
    m_OverlayEditorOpen = false;
    m_Main->set_overlay_editor_open(false);
}

void SlintApp::SaveStyleEditor(const std::string& rawName) {
    std::string cleanName = rawName;
    while (!cleanName.empty() && cleanName.front() == ' ') cleanName.erase(cleanName.begin());
    while (!cleanName.empty() && cleanName.back() == ' ')  cleanName.pop_back();
    if (cleanName.empty()) cleanName = Tr("Estilo ") + std::to_string(m_StyleStore.size() + 1);

    SavedTextStyle st = CaptureCurrentStyleFromUI(cleanName);
    std::string finalName;   // nombre definitivo en el StyleStore (único)
    int savedIdx = -1;

    if (m_EditingStyleIdx >= 0 && m_EditingStyleIdx < static_cast<int>(m_StyleStore.size())) {
        const std::string oldName = m_StyleStore.styles()[m_EditingStyleIdx].name;
        finalName = oldName;
        if (oldName != cleanName) {
            // Renombrado: borra el .theme viejo y actualiza la referencia de las pantallas que lo usan
            std::error_code ec;
            fs::remove(fs::path(ProyecThor::GetAppDataRoot()) / "themes" / (SanitizeFilename(oldName) + ".theme"), ec);
            const std::string renamed = m_StyleStore.renameAndRelink(m_Registry, oldName, cleanName);
            if (!renamed.empty()) finalName = renamed;
        }
        m_StyleStore.update(finalName, st);
    } else {
        const int existing = m_StyleStore.indexOf(cleanName);
        if (existing >= 0) {
            finalName = m_StyleStore.styles()[existing].name;
            m_StyleStore.update(finalName, st);
        } else {
            finalName = m_StyleStore.add(st);
        }
    }
    savedIdx = m_StyleStore.indexOf(finalName);
    st = *m_StyleStore.find(finalName); // con el nombre definitivo

    SaveThemeFileToDisk(st);
    m_Main->set_style_editor_open(false);
    m_Main->set_active_saved_style_idx(savedIdx);

    // Apply saved style to targeted screen(s) AND refresh any screen already using this edited style
    if (m_StyleTargetMode <= 1) {
        // 0 = Todas (todas las pantallas), 1 = solo Público (más las que ya usaban este estilo al editarlo)
        m_Registry.applyStyle(m_StyleTargetMode == 0 ? proyecthor::core::kAllScreens
                                                     : proyecthor::core::toInt(proyecthor::core::ScreenId::Public),
                              st, finalName);
    } else {
        const int targetId = ScreenIdAt(m_StyleTargetMode - 1);
        if (m_StyleTargetMode - 1 >= 1 && targetId >= 0) {
            m_Registry.applyStyle(targetId, st, finalName); // activa el estilo propio de esa pantalla
        }
    }
    if (m_EditingStyleIdx >= 0) m_Registry.refreshStyleUsers(finalName, st);
    for (auto& sc : m_Screens) RefreshScreenDisplay(sc);

    SyncScreenOutputs();
    RefreshSavedStylesModel();
    SavePersistedState();
}

void SlintApp::CancelStyleEditor() {
    ApplyStyleStructToUI(m_StyleBeforeEdit);
    m_Main->set_style_editor_open(false);
    SyncScreenOutputs();
}

void SlintApp::DuplicateCustomStyle(int idx) {
    if (idx < 0 || idx >= static_cast<int>(m_StyleStore.size())) return;
    SavedTextStyle copy = m_StyleStore.styles()[idx];
    copy.name += Tr(" (Copia)");
    const std::string finalName = m_StyleStore.add(copy); // nombre único
    SaveThemeFileToDisk(*m_StyleStore.find(finalName));
    RefreshSavedStylesModel();
    SavePersistedState();
}

void SlintApp::LoadCustomStyle(int idx) {
    if (idx < 0 || idx >= static_cast<int>(m_StyleStore.size())) return;
    m_Main->set_active_saved_style_idx(idx);
    int screenTarget = (m_StyleTargetMode <= 0) ? -1 : (m_StyleTargetMode - 1);
    ApplyCustomStyleToScreen(idx, screenTarget);
}

void SlintApp::DeleteCustomStyle(int idx) {
    if (idx < 0 || idx >= static_cast<int>(m_StyleStore.size())) return;
    const std::string name = m_StyleStore.styles()[idx].name;
    std::error_code ec;
    fs::remove(fs::path(ProyecThor::GetAppDataRoot()) / "themes" / (SanitizeFilename(name) + ".theme"), ec);
    // Las pantallas que lo usaban conservan sus parámetros pero quedan como personalizadas
    // (las referencias son por nombre: no hay índices que desplazar).
    m_StyleStore.removeAndForget(m_Registry, name);
    if (m_Main->get_active_saved_style_idx() == idx) m_Main->set_active_saved_style_idx(-1);
    else if (m_Main->get_active_saved_style_idx() > idx) m_Main->set_active_saved_style_idx(m_Main->get_active_saved_style_idx() - 1);
    SyncLanStyleProperties();
    RefreshSavedStylesModel();
    RefreshScreenMatrixModel();
    SavePersistedState();
}

void SlintApp::RefreshSavedStylesModel() {
    m_SavedStyleCardsModel->clear();
    static const char* kFamNames[] = { "Default", "Sans", "Serif", "Mono" };
    static const int kFontWeights[] = { 400, 700, 900 };

    auto shortScreenName = [this](int i) -> std::string {
        if (i == 0) return "Público";
        if (i == 1) return "LAN";
        if (i == 2) return "Stage";
        return Tr(ScreenLogic(i).name.c_str());
    };

    // Estilo guardado asignado a cada pantalla (por nombre en el registro → índice en la lista).
    std::vector<int> assignedOf(m_Screens.size(), -1);
    for (int i = 0; i < static_cast<int>(m_Screens.size()); ++i) assignedOf[i] = AssignedStyleIdx(i);

    for (int sidx = 0; sidx < static_cast<int>(m_StyleStore.size()); ++sidx) {
        const auto& st = m_StyleStore.styles()[sidx];
        StyleCardItem card;
        card.name             = slint::SharedString(st.name);
        card.text_color       = slint::Color::from_rgb_uint8(st.colorR, st.colorG, st.colorB);
        card.box_bg           = st.boxBg;
        card.font_family_name = slint::SharedString(ResolveStyleFontName(st, false));
        card.font_weight_val  = kFontWeights[std::clamp(st.fontWtIdx, 0, 2)];

        std::string fontLabel = !st.fontName.empty()
            ? st.fontName
            : kFamNames[std::clamp(st.fontFamIdx, 0, 3)];
        std::string sum = std::to_string(static_cast<int>(st.textSize)) + "px • " + fontLabel;
        if (st.shadow)    sum += Tr(" • Sombra");
        if (st.outline)   sum += Tr(" • Contorno");
        if (st.glow)      sum += " • Glow";
        if (st.neon)      sum += Tr(" • Neón");
        if (st.text3d)    sum += " • 3D";
        if (st.boxBg)     sum += Tr(" • Caja");
        if (st.indexEnabled) sum += Tr(" • +Índice");
        card.summary = slint::SharedString(sum);

        auto targetsModel = std::make_shared<slint::VectorModel<StyleScreenTarget>>();
        std::string assignedLbl;
        bool activeOnTarget = false;
        bool allLinkedUsing = !m_Screens.empty();
        for (int i = 0; i < static_cast<int>(m_Screens.size()); ++i) {
            bool isAssigned = (assignedOf[i] == sidx);
            if ((i == 0 || !UsesOwnStyle(i)) && !isAssigned) allLinkedUsing = false;
            if (isAssigned) {
                if (!assignedLbl.empty()) assignedLbl += ", ";
                assignedLbl += shortScreenName(i);
            }
            if (m_StyleTargetMode == i + 1 && isAssigned) {
                activeOnTarget = true;
            }
            StyleScreenTarget tgt;
            tgt.screen_id = i;
            tgt.label     = slint::SharedString(shortScreenName(i));
            tgt.active    = isAssigned;
            targetsModel->push_back(tgt);
        }
        if (m_StyleTargetMode <= 0 && allLinkedUsing) activeOnTarget = true;
        card.active_on_target       = activeOnTarget;
        card.assigned_screens_label = slint::SharedString(assignedLbl);
        card.screen_targets         = targetsModel;

        m_SavedStyleCardsModel->push_back(card);
    }
}

void SlintApp::SaveThemeFileToDisk(const SavedTextStyle& st) {
    fs::path dir = fs::path(ProyecThor::GetAppDataRoot()) / "themes";
    std::error_code ec;
    fs::create_directories(dir, ec);
    const fs::path themePath = dir / (SanitizeFilename(st.name) + ".theme");
    // Serialización del dominio (StyleStore::toThemeText); la escritura es atómica.
    WriteTextAtomic(themePath, proyecthor::core::StyleStore::toThemeText(st));
}

void SlintApp::LoadThemeFilesFromDisk() {
    fs::path dir = fs::path(ProyecThor::GetAppDataRoot()) / "themes";
    std::error_code ec;
    if (!fs::exists(dir, ec) || !fs::is_directory(dir, ec)) return;

    for (const auto& entry : fs::directory_iterator(dir, ec)) {
        if (!entry.is_regular_file(ec) || entry.path().extension() != ".theme") continue;
        std::string themeName = PathToUtf8(entry.path().stem());
        if (m_StyleStore.indexOf(themeName) >= 0) continue; // ya cargado desde settings_slint.json

        std::ifstream f(entry.path());
        if (!f.is_open()) continue;
        std::ostringstream buf;
        buf << f.rdbuf();
        SavedTextStyle st;
        if (!proyecthor::core::StyleStore::fromThemeText(buf.str(), themeName, st)) continue; // sin claves reconocibles
        m_StyleStore.add(std::move(st));
    }
}

void SlintApp::ApplyShaders() {
    int br     = static_cast<int>(m_Main->get_shader_brightness());
    int ct     = static_cast<int>(m_Main->get_shader_contrast());
    int sat    = static_cast<int>(m_Main->get_shader_saturation());
    int gm     = static_cast<int>(m_Main->get_shader_gamma());
    bool blur  = m_Main->get_shader_blur();
    int preset = m_Main->get_shader_preset();
    bool fsr   = m_Main->get_fsr_enabled();

    m_Player.SetVideoFilters(br, ct, sat, gm, blur, preset, fsr);
    if (!AudienceFrozen()) {
        m_Projector->set_vignette_enabled(m_Main->get_shader_vignette());
        m_Projector->set_shader_brightness(static_cast<float>(br));
        m_Projector->set_shader_preset(preset);
        m_Projector->set_bg_is_static_image(m_HasStaticImage);
    }
    m_Main->set_bg_is_static_image(m_HasStaticImage);
}

void SlintApp::ResetShaders() {
    m_Main->set_shader_preset(0);
    m_Main->set_shader_brightness(0.0f);
    m_Main->set_shader_contrast(0.0f);
    m_Main->set_shader_saturation(0.0f);
    m_Main->set_shader_gamma(0.0f);
    m_Main->set_shader_blur(false);
    m_Main->set_shader_vignette(false);
    ApplyShaders();
}

void SlintApp::ApplyEqualizer() {
    m_Player.SetAudioEqualizer(
        m_Main->get_eq_enabled(),
        m_Main->get_eq_bass(),
        m_Main->get_eq_mid(),
        m_Main->get_eq_treble());
}

void SlintApp::ApplyEqPreset(int presetIdx) {
    m_Main->set_eq_enabled(true);
    if (presetIdx == 0) { // Plano
        m_Main->set_eq_bass(0.0f); m_Main->set_eq_mid(0.0f); m_Main->set_eq_treble(0.0f);
    } else if (presetIdx == 1) { // Voz / Predicación
        m_Main->set_eq_bass(-3.0f); m_Main->set_eq_mid(4.0f); m_Main->set_eq_treble(2.0f);
    } else if (presetIdx == 2) { // Alabanza
        m_Main->set_eq_bass(5.0f); m_Main->set_eq_mid(1.0f); m_Main->set_eq_treble(4.0f);
    } else if (presetIdx == 3) { // Acústico
        m_Main->set_eq_bass(2.0f); m_Main->set_eq_mid(2.0f); m_Main->set_eq_treble(3.0f);
    }
    ApplyEqualizer();
}

void SlintApp::TriggerSlideTransition() {
    if (AudienceFrozen()) return;
    int type = m_Main->get_transition_type();
    if (type == 0) {
        m_Projector->set_transition_visible(true);
        return;
    }
    m_Projector->set_transition_dur(0);
    m_Projector->set_transition_visible(false);

    slint::ComponentWeakHandle<ProjectorWindow> weakProj(m_Projector);
    int64_t durMs = static_cast<int64_t>(m_Main->get_transition_duration_ms());
    slint::Timer::single_shot(std::chrono::milliseconds(25), [weakProj, durMs]() {
        if (auto locked = weakProj.lock()) {
            (*locked)->set_transition_dur(durMs);
            (*locked)->set_transition_visible(true);
        }
    });
}

void SlintApp::SelectTransitionPreset(int presetIdx) {
    struct PresetDef { int type; float durMs; };
    static const PresetDef kPresets[6] = {
        { 0, 100.0f }, // 0: Corte Directo
        { 1, 350.0f }, // 1: Fundido Suave (Default)
        { 1, 900.0f }, // 2: Fundido Cinematográfico
        { 2, 400.0f }, // 3: Deslizar Izquierda
        { 3, 420.0f }, // 4: Deslizar Arriba
        { 4, 400.0f }  // 5: Deslizar Derecha
    };
    int idx = std::clamp(presetIdx, 0, 5);
    m_Main->set_active_transition_preset(idx);
    m_Main->set_transition_type(kPresets[idx].type);
    m_Main->set_transition_duration_ms(kPresets[idx].durMs);
    SyncProjectorStyle();
    SavePersistedState();
    ReplayTransitionPreview();
}

void SlintApp::ReplayTransitionPreview() {
    int type = m_Main->get_transition_type();
    if (type == 0) {
        m_Main->set_trans_preview_dur(0);
        m_Main->set_trans_preview_visible(true);
        return;
    }
    m_Main->set_trans_preview_dur(0);
    m_Main->set_trans_preview_visible(false);

    slint::ComponentWeakHandle<MainWindow> weakMain(m_Main);
    int64_t durMs = static_cast<int64_t>(m_Main->get_transition_duration_ms());
    slint::Timer::single_shot(std::chrono::milliseconds(25), [weakMain, durMs]() {
        if (auto locked = weakMain.lock()) {
            (*locked)->set_trans_preview_dur(durMs);
            (*locked)->set_trans_preview_visible(true);
        }
    });
}

void SlintApp::SyncTilesState() {
    if (ApplyParallelTiles()) return;
    bool enabled = m_Main->get_tiles_enabled();
    m_Projector->set_tiles_enabled(enabled);
    m_Projector->set_tiles_layout(m_Main->get_tiles_layout());
    m_Projector->set_tiles_show_divider(m_Main->get_tiles_divider());

    if (!enabled) { m_Main->set_live_tile2_text(""); return; }

    int cur   = m_Main->get_active_slide_index();
    int count = static_cast<int>(m_SlidesModel->row_count());
    int cont  = m_Main->get_tiles_continuity(); // 0=Next, 1=Prev
    int idx2  = (cont == 0) ? (cur + 1) : (cur - 1);

    if (cur >= 0 && idx2 >= 0 && idx2 < count) {
        if (auto s2 = m_SlidesModel->row_data(idx2)) {
            std::string body = std::string(s2->body);
            bool upper = !m_Screens.empty() ? StyleOf(0).uppercase : m_Main->get_text_uppercase();
            if (upper) body = ToUpperUtf8(body);
            m_Projector->set_tile2_text(slint::SharedString(body));
            m_Projector->set_tile2_ref(s2->ref_text);
            m_Main->set_live_tile2_text(slint::SharedString(body));
            return;
        }
    }
    m_Projector->set_tile2_text("");
    m_Projector->set_tile2_ref("");
    m_Main->set_live_tile2_text("");
}

std::string SlintApp::ToUpperUtf8(const std::string& s) {
    std::string out;
    out.reserve(s.size());
    for (size_t i = 0; i < s.size(); ++i) {
        unsigned char c = static_cast<unsigned char>(s[i]);
        if (c < 0x80) {
            out.push_back(static_cast<char>(std::toupper(c)));
        } else if (c == 0xC3 && i + 1 < s.size()) {
            unsigned char c2 = static_cast<unsigned char>(s[i + 1]);
            if (c2 >= 0xA0 && c2 <= 0xBE && c2 != 0xB7) {
                c2 = static_cast<unsigned char>(c2 - 0x20);
            }
            out.push_back(static_cast<char>(c));
            out.push_back(static_cast<char>(c2));
            ++i;
        } else {
            out.push_back(static_cast<char>(c));
        }
    }
    return out;
}

void SlintApp::SetTextColorRGB(uint8_t r, uint8_t g, uint8_t b) {
    m_Main->set_text_color_r(static_cast<float>(r));
    m_Main->set_text_color_g(static_cast<float>(g));
    m_Main->set_text_color_b(static_cast<float>(b));
    m_Main->set_text_color(slint::Color::from_rgb_uint8(r, g, b));
    SyncProjectorStyle();
}

void SlintApp::SelectTextColor(int colorIdx) {
    m_Main->set_text_color_idx(colorIdx);
    switch (colorIdx) {
        case 1:  SetTextColorRGB(254, 243, 199); break; // Crema
        case 2:  SetTextColorRGB(212, 212, 216); break; // Gris claro
        case 3:  SetTextColorRGB(245, 196, 81);  break; // Dorado
        case 4:  SetTextColorRGB(250, 204, 21);  break; // Amarillo
        case 5:  SetTextColorRGB(56, 189, 248);  break; // Celeste
        case 6:  SetTextColorRGB(59, 130, 246);  break; // Azul
        case 7:  SetTextColorRGB(74, 222, 128);  break; // Verde
        case 8:  SetTextColorRGB(248, 113, 113); break; // Rojo coral
        case 9:  SetTextColorRGB(236, 72, 153);  break; // Rosa
        case 10: SetTextColorRGB(192, 132, 252); break; // Violeta
        case 11: SetTextColorRGB(251, 146, 60);  break; // Naranja
        case 12: SetTextColorRGB(45, 212, 191);  break; // Turquesa
        case 13: SetTextColorRGB(9, 9, 11);      break; // Negro
        default: SetTextColorRGB(255, 255, 255); break; // Blanco
    }
}

void SlintApp::SetIndexColorRGB(uint8_t r, uint8_t g, uint8_t b) {
    m_Main->set_index_color_r(static_cast<float>(r));
    m_Main->set_index_color_g(static_cast<float>(g));
    m_Main->set_index_color_b(static_cast<float>(b));
    m_Main->set_index_color(slint::Color::from_rgb_uint8(r, g, b));
    SyncProjectorStyle();
}

void SlintApp::SelectIndexColor(int colorIdx) {
    switch (colorIdx) {
        case 1: SetIndexColorRGB(251, 191, 36);  break; // Dorado
        case 2: SetIndexColorRGB(56, 189, 248);  break; // Celeste
        case 3: SetIndexColorRGB(212, 212, 216); break; // Plata
        default: SetIndexColorRGB(255, 255, 255); break; // Blanco
    }
}

void SlintApp::SyncAlertConfig() {
    m_Projector->set_alert_anim_mode(m_Main->get_alert_anim_mode());
    m_Projector->set_alert_position(m_Main->get_alert_position());
    m_Projector->set_alert_theme(m_Main->get_alert_theme());
    m_Projector->set_alert_ticker_pos(m_AlertTickerPos);
    m_Projector->set_alert_pulse_alpha(1.0f);
    m_Main->set_alert_ticker_pos(m_AlertTickerPos);
    m_Main->set_alert_pulse_alpha(1.0f);
}

slint::Color SlintApp::TextColorFromIndex(int idx) {
    switch (idx) {
        case 1: return slint::Color::from_rgb_uint8(254, 243, 199); // Crema
        case 2: return slint::Color::from_rgb_uint8(212, 212, 216); // Plata
        case 3: return slint::Color::from_rgb_uint8(245, 196, 81);  // Dorado
        case 4: return slint::Color::from_rgb_uint8(250, 204, 21);  // Amarillo
        default: return slint::Color::from_rgb_uint8(255, 255, 255); // Blanco
    }
}

void SlintApp::ToggleAudienceWindow() {
    m_ProjectorVisible = !m_ProjectorVisible;
    m_Main->set_audience_live(m_ProjectorVisible);
    {
        std::lock_guard<std::mutex> lk(m_LiveSnapMutex);
        ++m_StreamVersion;
    }
    if (m_ProjectorVisible) {
        UpdatePlayerRenderSize();
        SyncProjectorStyle();
        m_Player.SetScaleMode(m_BgScaleMode);
        m_Projector->set_bg_scale_mode(m_BgScaleMode);
        m_Projector->show();
        // Mueve al monitor elegido y luego aplica fullscreen (ver PlaceOutputWindow).
        PlaceOutputWindow(false, m_Main->get_fullscreen_output());
    } else {
        ++m_ProjectorPlaceGen; // cancela una colocación pendiente
        m_Projector->window().set_fullscreen(false);
        m_Projector->hide();
        UpdatePlayerRenderSize();
    }
}

void SlintApp::GetOutputResolution(int& outW, int& outH) const {
    switch (m_OutputResPreset) {
        case 0:  outW = 1280; outH = 720;  break; // 720p (16:9)
        case 2:  outW = 1440; outH = 900;  break; // 16:10
        case 3:  outW = 1280; outH = 960;  break; // 4:3
        case 4:  outW = 3840; outH = 2160; break; // 2160p (4K UHD)
        case 1:
        default: outW = 1920; outH = 1080; break; // 1080p (16:9)
    }
}

bool SlintApp::RenderScaledStaticImage(const std::string& path, slint::Image& outImg) {
    if (path.empty()) return false;

    // Reuse cached decoded source pixels when re-scaling the same image (instant Cover/Fill/Contain switch!)
    if (m_StaticSrcPath != path || m_StaticSrcRgba.empty() || m_StaticSrcW <= 0 || m_StaticSrcH <= 0) {
        int w = 0, h = 0, comp = 0;
        unsigned char* data = StbiLoadUtf8(path, &w, &h, &comp, 4);
        if (!data || w <= 0 || h <= 0) {
            if (data) stbi_image_free(data);
            outImg = slint::Image::load_from_path(slint::SharedString(path));
            return true;
        }
        m_StaticSrcPath = path;
        const bool perf = m_Main->get_performance_mode();
        // Tope de la caché = 1,5× la resolución de salida (margen para Cover/zoom), máx. 4K:
        // con salida 1080p son ~19 MB en vez de 33 MB.
        int capOutW = 1920, capOutH = 1080;
        GetOutputResolution(capOutW, capOutH);
        const int maxCacheW = perf ? 1280 : std::clamp(capOutW * 3 / 2, 1280, 3840);
        const int maxCacheH = perf ? 720  : std::clamp(capOutH * 3 / 2, 720, 2160);
        if (w > maxCacheW || h > maxCacheH) {
            // Downscale oversized source (e.g. 6000x4000 96MB photo -> 3.5MB in Low-Spec mode) to protect 4GB RAM!
            double sc = std::min(static_cast<double>(maxCacheW) / w, static_cast<double>(maxCacheH) / h);
            int cw = std::max(1, static_cast<int>(std::round(w * sc)));
            int ch = std::max(1, static_cast<int>(std::round(h * sc)));
            m_StaticSrcRgba.resize(static_cast<size_t>(cw) * static_cast<size_t>(ch) * 4);
            stbir_resize_uint8_srgb(data, w, h, w * 4, m_StaticSrcRgba.data(), cw, ch, cw * 4, STBIR_RGBA);
            stbi_image_free(data);
            m_StaticSrcW = cw;
            m_StaticSrcH = ch;
        } else {
            m_StaticSrcW = w;
            m_StaticSrcH = h;
            m_StaticSrcRgba.assign(data, data + static_cast<size_t>(w) * static_cast<size_t>(h) * 4);
            stbi_image_free(data);
        }
    }

    int outW = 1920, outH = 1080;
    GetOutputResolution(outW, outH);

    slint::SharedPixelBuffer<slint::Rgba8Pixel> dstBuf(
        static_cast<uint32_t>(outW), static_cast<uint32_t>(outH));
    auto* dst = reinterpret_cast<uint8_t*>(dstBuf.begin());

    // Clear output frame to solid black (opaque alpha=255) for clean letterbox/pillarbox in Contain mode
    const size_t totalPx = static_cast<size_t>(outW) * static_cast<size_t>(outH);
    for (size_t i = 0; i < totalPx; ++i) {
        dst[i * 4 + 0] = 0;
        dst[i * 4 + 1] = 0;
        dst[i * 4 + 2] = 0;
        dst[i * 4 + 3] = 255;
    }

    const int srcW = m_StaticSrcW;
    const int srcH = m_StaticSrcH;
    const uint8_t* src = m_StaticSrcRgba.data();

    if (m_BgScaleMode == 1) {
        // 1 = Estirar (Fill — stretches entire source to exact outW x outH)
        stbir_resize_uint8_srgb(
            src, srcW, srcH, srcW * 4,
            dst, outW, outH, outW * 4,
            STBIR_RGBA);
    } else if (m_BgScaleMode == 2) {
        // 2 = Original (Contain — fits entire source inside outW x outH preserving exact aspect)
        double scale = std::min(static_cast<double>(outW) / srcW, static_cast<double>(outH) / srcH);
        int fitW = std::clamp(static_cast<int>(std::round(srcW * scale)), 1, outW);
        int fitH = std::clamp(static_cast<int>(std::round(srcH * scale)), 1, outH);
        int offX = (outW - fitW) / 2;
        int offY = (outH - fitH) / 2;
        uint8_t* dstSub = dst + (static_cast<size_t>(offY) * outW + offX) * 4;
        stbir_resize_uint8_srgb(
            src, srcW, srcH, srcW * 4,
            dstSub, fitW, fitH, outW * 4,
            STBIR_RGBA);
    } else {
        // 0 = Recortar / Llenar (Cover — center-crops source to match output aspect, fills 100%)
        double srcAr = static_cast<double>(srcW) / static_cast<double>(srcH);
        double dstAr = static_cast<double>(outW) / static_cast<double>(outH);
        int cropX = 0, cropY = 0, cropW = srcW, cropH = srcH;
        if (srcAr > dstAr) {
            cropW = std::clamp(static_cast<int>(std::round(srcH * dstAr)), 1, srcW);
            cropX = (srcW - cropW) / 2;
        } else if (srcAr < dstAr) {
            cropH = std::clamp(static_cast<int>(std::round(srcW / dstAr)), 1, srcH);
            cropY = (srcH - cropH) / 2;
        }
        const uint8_t* srcSub = src + (static_cast<size_t>(cropY) * srcW + cropX) * 4;
        stbir_resize_uint8_srgb(
            srcSub, cropW, cropH, srcW * 4,
            dst, outW, outH, outW * 4,
            STBIR_RGBA);
    }

    outImg = slint::Image(dstBuf);
    return true;
}

void SlintApp::ReapplyCurrentStaticImage() {
    if (!m_HasStaticImage || m_CurrentBgPath.empty()) return;
    slint::Image img;
    if (RenderScaledStaticImage(m_CurrentBgPath, img)) {
        m_Main->set_live_preview_image(img);
        m_Main->set_has_live_preview_image(true);
        if (!AudienceFrozen()) {
            m_Projector->set_bg_image(img);
            m_Projector->set_has_bg_image(true);
        }
        if (IsLanRunning()) UpdateLanStaticFrame(img);
    }
}

void SlintApp::UpdatePlayerRenderSize() {
    const bool perf = m_Main->get_performance_mode();
    const bool lowCoreCpu = (std::thread::hardware_concurrency() <= 2);
    const bool lanNeedsVideo = IsLanRunning() && !m_LanConfig.transparentMode && m_LanConfig.sendBackground;
    int outW = 1920, outH = 1080;
    GetOutputResolution(outW, outH);

    if (m_ProjectorVisible) {
        int maxW = (perf || lowCoreCpu) ? (lowCoreCpu ? 854 : 960) : outW;
        int w = std::min(outW, maxW);
        int h = std::max(360, static_cast<int>(std::round(static_cast<double>(w) * outH / std::max(1, outW))));
        w &= ~1; h &= ~1;
        m_Player.SetRenderSize(w, h);
    } else if (lanNeedsVideo) {
        int w = std::clamp(m_LanConfig.frameWidth, 640, (perf || lowCoreCpu) ? 960 : 1280);
        int h = std::clamp(m_LanConfig.frameHeight, 360, (perf || lowCoreCpu) ? 540 : 720);
        m_Player.SetRenderSize(w, h);
    } else {
        int w = (perf || lowCoreCpu) ? 480 : 640;
        int h = std::max(270, static_cast<int>(std::round(static_cast<double>(w) * outH / std::max(1, outW))));
        w &= ~1; h &= ~1;
        m_Player.SetRenderSize(w, h);
    }
}

void SlintApp::ApplyOutputResolution(int preset) {
    m_OutputResPreset = std::clamp(preset, 0, 4);
    m_Main->set_output_res_preset(m_OutputResPreset);
    UpdatePlayerRenderSize();
    ReapplyCurrentStaticImage();
    SavePersistedState();
}

void SlintApp::ApplyUiLanguage(const std::string& code) {
    // Solo idiomas con traducción empaquetada. "es" es el idioma fuente
    // (los msgid de @tr están en español), así que seleccionar "es" vuelve
    // a las cadenas originales. Cualquier código desconocido cae a "es".
    std::string lang = (code == "en") ? "en" : "es";
    m_UiLanguage = lang;
    g_UiEnglish = (lang == "en");
    m_Main->set_ui_language(slint::SharedString(lang));
    // Para el idioma fuente pasamos "" (sin bundle) -> usa los msgid tal cual.
    slint::select_bundled_translation(lang == "es" ? "" : lang);
    AppendDebugLog("Idioma de interfaz: " + lang);
    RefreshShortcutsUi("");
    LoadChangelogText();   // las notas internas se muestran en el idioma elegido
}

void SlintApp::ApplyTargetFps(int fps) {
    if (fps != 30 && fps != 60 && fps != 120) fps = 60;
    m_TargetFps = fps;
    m_Main->set_target_fps(m_TargetFps);
    m_Player.SetMaxFps(m_TargetFps);

    // Run UI tick timer at exact target FPS (30 FPS = 33ms, 60 FPS = 16ms, 120 FPS = 8ms)
    StartTickTimer(true);
    SavePersistedState();
}

void SlintApp::ApplyGpuAndUpscalerConfig() {
    m_GpuHwdecMode      = std::clamp(m_Main->get_gpu_hwdec_mode(), 0, 4);
    m_NvencEnabled      = m_Main->get_nvenc_enabled();
    m_UpscalerMode      = std::clamp(m_Main->get_upscaler_mode(), 0, 4);
    m_UpscalerSharpness = std::clamp(m_Main->get_upscaler_sharpness() / 100.0f, 0.0f, 1.0f);
    m_SmoothMotion60    = m_Main->get_smooth_motion_60();

    m_Main->set_fsr_enabled(m_UpscalerMode > 0);
    m_Player.SetGpuBackend(m_GpuHwdecMode);
    // Keep hover preview on lightweight CPU decode (256x144 / 320x180) so it NEVER
    // steals or thrashes NVIDIA NVDEC hardware decoder sessions from the main player!
    m_HoverPlayer.SetGpuBackend(4);
    m_HoverPlayer.SetMaxFps(20);
    m_Player.SetUpscaler(m_UpscalerMode, m_UpscalerSharpness, m_SmoothMotion60);
    m_Player.SetMaxFps(m_TargetFps);
    ApplyShaders();

    static const char* kHwLabels[] = { "Auto GPU", "NVIDIA NVDEC/CUDA", "Direct3D 11", "VAAPI/Vulkan", "Solo CPU" };
    static const char* kUpLabels[] = { "Bilineal Rápido", "AMD FSR 1.0", "FidelityFX CAS+", "NVIDIA NIS", "LanczosHQ 4K" };

#ifdef __APPLE__
    const std::string decodeLabel = (m_GpuHwdecMode == 4) ? Tr("Solo CPU") : "VideoToolbox GPU";
    std::string status = "GPU: " + m_DetectedGpuName +
                         " • Render: Metal (Skia) • Decode: " + decodeLabel +
                         Tr(" • Reescalado: ") + std::string(Tr(kUpLabels[m_UpscalerMode]));
#elif defined(_WIN32) && (defined(_M_ARM64) || defined(__aarch64__))
    const std::string decodeLabel = (m_GpuHwdecMode == 4) ? Tr("Solo CPU") : "Direct3D 11 (ARM64)";
    std::string status = "GPU: " + m_DetectedGpuName +
                         " • Render: Direct3D/Skia • Decode: " + decodeLabel +
                         Tr(" • Reescalado: ") + std::string(Tr(kUpLabels[m_UpscalerMode]));
#else
    std::string status = "GPU: " + m_DetectedGpuName +
                         " • Decode: " + std::string(kHwLabels[m_GpuHwdecMode]) +
                         Tr(" • Reescalado: ") + std::string(Tr(kUpLabels[m_UpscalerMode]));
    if (m_NvencEnabled) {
        status += m_NvencAvailable ? Tr(" • NVENC: ACTIVO") : Tr(" • NVENC: Fallback seguro (GPU sin NVENC)");
    }
#endif
    m_Main->set_gpu_status_label(slint::SharedString(status));
}

void SlintApp::ApplyLowSpecPreset() {
    const unsigned int cores = std::max(1u, std::thread::hardware_concurrency());
    m_Main->set_performance_mode(true);
    // Use hardware GPU decode (Auto -> uses GT 710 NVDEC/D3D11VA or Intel QuickSync so the 2-core CPU stays free!)
    m_GpuHwdecMode = 0;
    m_Main->set_gpu_hwdec_mode(0);
    // CAS+unsharp son filtros lavfi en CPU: solo compensan con >4 hilos.
    m_UpscalerMode = (cores <= 4) ? 0 : 2;
    m_Main->set_upscaler_mode(m_UpscalerMode);
    m_SmoothMotion60 = false;
    m_Main->set_smooth_motion_60(false);
    m_HoverPlayer.SetRenderSize(256, 144);

    // Vista previa casi quieta + prioridad total a la salida pública: en un
    // Celeron/Pentium de 2 núcleos esto es lo que más libera al decodificador.
    m_Main->set_preview_enabled(true);
    m_Main->set_preview_max_fps(5);
    m_Main->set_prioritize_output(true);
    m_LastPreviewDeliverMs = 0;

    ApplyGpuAndUpscalerConfig();
    UpdatePlayerRenderSize();
    ApplyTargetFps(30);
    PurgeMemoryCaches();
    SavePersistedState();
    AppendDebugLog("Perfil PC Modesta activado (2 núcleos / GT 710 / 4GB RAM): GPU Decode + RAM optimizada.");
}

void SlintApp::PurgeMemoryCaches() {
    m_ThumbCache.clear();
    if (!m_HasStaticImage) {
        m_StaticSrcPath.clear();
        m_StaticSrcRgba.clear();
        m_StaticSrcRgba.shrink_to_fit();
        m_StaticSrcW = 0;
        m_StaticSrcH = 0;
    }
    AppendDebugLog("Caché de miniaturas y buffers en RAM liberados.");
    if (m_ActiveTab == 12) RefreshDebugInfo();
}

void SlintApp::DeliverVideoFrameToOutputs() {
    if (!m_HasVideoBg) return;
    slint::Image frame;
    if (!m_Player.PollFrame(frame)) return;

    ++m_PerfVideoFrames;
    const uint64_t seq = ++m_DeliveredVideoSeq;

    // 1. Audience ProjectorWindow ALWAYS receives 100% of frames (full 30 / 60 / 120 FPS!)
    if (!m_Screens.empty() && m_Screens[0].bgIsVideo) {
        m_Screens[0].bgImage    = frame;
        m_Screens[0].hasBgImage = true;
        if (!AudienceFrozen()) {
            m_Projector->set_bg_image(frame);
            m_Projector->set_has_bg_image(true);
        }
    }

    // LAN y salas con el mismo vídeo: su vista previa enseña el fotograma actual (imagen compartida, sin copia).
    for (size_t i = 1; i < m_Screens.size(); ++i) {
        if (!m_Screens[i].bgIsVideo || i == 2) continue;
        m_Screens[i].bgImage    = frame;
        m_Screens[i].hasBgImage = true;
        const auto room = m_RoomWindows.find(m_Screens[i].id);
        if (room != m_RoomWindows.end()) {
            room->second.win->set_bg_image(frame);
            room->second.win->set_has_bg_image(true);
        }
    }

    // 2. Smart decimation for MainWindow's small preview monitor so MainWindow's eglSwapBuffers
    //    never serializes against ProjectorWindow VSync on Wayland/OpenGL (eliminates 20/30fps VSync cap!)
    const bool perf = m_Main->get_performance_mode();

    // ── Ahorro de energía: vista previa del operador ──────────────────────
    // La salida al público (bloque 1, arriba) ya recibió el 100% de los
    // cuadros SIEMPRE. Acá decidimos cuánto de eso llega a la vista previa
    // del operador, que es el costo evitable en PC de bajos recursos:
    //   preview-enabled=false -> no se entrega NADA a la vista previa.
    //   prioritize-output=true -> la vista previa se fuerza a ~1 FPS para
    //                             dejarle todo el equipo a la salida pública.
    //   preview-max-fps>0     -> tope duro de FPS por tiempo real (1/5/15/30).
    if (!m_Main->get_preview_enabled())
        return;
    // Vista en vivo cerrada (ni fija ni desplegada) y sin editor de estilos:
    // nadie ve la vista previa, así que no se gasta en copiar cuadros a la UI.
    if (!m_Main->get_live_preview_needed())
        return;

    int previewCapFps = m_Main->get_preview_max_fps();
    if (m_Main->get_prioritize_output()) {
        // "Modo salida": la referencia del operador basta a 1 FPS. Si el
        // usuario ya pidió un tope más bajo, se respeta el más restrictivo.
        previewCapFps = (previewCapFps > 0) ? std::min(previewCapFps, 1) : 1;
    }

    if (previewCapFps > 0) {
        const int64_t nowMs = std::chrono::duration_cast<std::chrono::milliseconds>(
            std::chrono::steady_clock::now().time_since_epoch()).count();
        const int64_t minIntervalMs = 1000 / static_cast<int64_t>(previewCapFps);
        // Margen de 2ms para no perder un cuadro justo en el borde del
        // intervalo por el jitter del scheduler.
        if ((nowMs - m_LastPreviewDeliverMs) < (minIntervalMs - 2)) {
            return;
        }
        m_LastPreviewDeliverMs = nowMs;
    }

    uint64_t previewDecim = 1;
    if (previewCapFps > 0) {
        // Ya pasamos el filtro por tiempo real de arriba: este cuadro debe
        // entregarse tal cual, sin volver a decimarlo por secuencia (si no,
        // el tope efectivo quedaría muy por debajo del pedido).
        previewDecim = 1;
    } else if (m_ProjectorVisible) {
        if (perf) {
            previewDecim = (m_TargetFps >= 120) ? 8 : (m_TargetFps >= 60 ? 4 : 2);
        } else {
            previewDecim = (m_TargetFps >= 120) ? 6 : (m_TargetFps >= 60 ? 3 : 2);
        }
    } else if (perf && m_TargetFps >= 60) {
        previewDecim = (m_TargetFps >= 120) ? 4 : 2;
    }

    if ((seq % previewDecim) == 0 || seq <= 2) {
        if (InspectedScreenIdx() >= 0 && InspectedScreenIdx() < static_cast<int>(m_Screens.size()) &&
            m_Screens[InspectedScreenIdx()].bgIsVideo) {
            if (InspectedScreenIdx() > 0) {
                m_Screens[InspectedScreenIdx()].bgImage    = frame;
                m_Screens[InspectedScreenIdx()].hasBgImage = true;
            }
            m_Main->set_live_preview_image(frame);
            m_Main->set_has_live_preview_image(true);
        }
        if ((m_ActiveTab == 2 || m_ActiveTab == 3) && !m_HoverVideoActive) {
            m_Main->set_selected_media_preview(frame);
            m_Main->set_has_selected_media_preview(true);
        }
    }
}

void SlintApp::DetectGpuCapabilitiesAsync() {
    auto aliveFlag = m_AppAliveFlag;
    SpawnTracked([this, aliveFlag]() {
        std::string gpuName;
        bool hasNvenc = false;

#ifdef _WIN32
        gpuName = RunCommandCapture("nvidia-smi --query-gpu=name --format=csv,noheader 2>nul");
        if (gpuName.empty()) {
            gpuName = RunCommandCapture("powershell -NoProfile -Command \"(Get-CimInstance Win32_VideoController | Select-Object -First 1 -ExpandProperty Name)\" 2>nul");
        }
        std::string encs = RunCommandCapture("ffmpeg -hide_banner -encoders 2>nul");
#elif defined(__APPLE__)
        gpuName = RunCommandCapture("system_profiler SPDisplaysDataType 2>/dev/null | grep -iE 'Chipset Model|Modelo de chipset' | head -n 1 | sed 's/^.*: //'");
        if (gpuName.empty()) {
            gpuName = RunCommandCapture("sysctl -n machdep.cpu.brand_string 2>/dev/null");
        }
        std::string encs = RunCommandCapture("ffmpeg -hide_banner -encoders 2>/dev/null");
#else
        gpuName = RunCommandCapture("nvidia-smi --query-gpu=name --format=csv,noheader 2>/dev/null");
        if (gpuName.empty()) {
            gpuName = RunCommandCapture("lspci 2>/dev/null | grep -iE 'vga|3d|display' | head -n 1 | sed 's/^.*: //'");
        }
        std::string encs = RunCommandCapture("ffmpeg -hide_banner -encoders 2>/dev/null");
#endif
        while (!gpuName.empty() && (gpuName.back() == '\n' || gpuName.back() == '\r' || gpuName.back() == ' ')) {
            gpuName.pop_back();
        }
        auto nlPos = gpuName.find('\n');
        if (nlPos != std::string::npos) gpuName = gpuName.substr(0, nlPos);
        if (gpuName.empty()) gpuName = Tr("GPU Estándar del Sistema");

        std::string lowGpu = ToLowerUtf8(gpuName);
        bool isNvidia = (lowGpu.find("nvidia") != std::string::npos || lowGpu.find("geforce") != std::string::npos ||
                         lowGpu.find("quadro") != std::string::npos || lowGpu.find("rtx") != std::string::npos ||
                         lowGpu.find("gtx") != std::string::npos);
        bool isGt710  = (lowGpu.find("gt 710") != std::string::npos || lowGpu.find("gt710") != std::string::npos);
        if (isNvidia && !isGt710 && encs.find("h264_nvenc") != std::string::npos) {
            hasNvenc = true;
        }

        slint::invoke_from_event_loop([this, aliveFlag, gpuName, hasNvenc]() {
            if (!aliveFlag || !aliveFlag->load(std::memory_order_acquire)) return;
            m_DetectedGpuName = gpuName;
            m_NvencAvailable  = hasNvenc;
            ApplyGpuAndUpscalerConfig();
        });
    });
}

void SlintApp::ToggleStageWindow() {
    m_StageVisible = !m_StageVisible;
    m_Main->set_stage_live(m_StageVisible);
    RefreshPanelScreens();
    if (m_StageVisible) {
        m_Stage->show();
        PlaceOutputWindow(true, m_Main->get_stage_fullscreen());
    } else {
        ++m_StagePlaceGen;
        m_Stage->window().set_fullscreen(false);
        m_Stage->hide();
    }
}

void SlintApp::ToggleFreeze() {
    // El congelado de la audiencia es estado lógico de Público en el registro.
    m_Registry.setFrozen(proyecthor::core::toInt(proyecthor::core::ScreenId::Public), !AudienceFrozen());
    m_Main->set_audience_frozen(AudienceFrozen());
    AppendDebugLog(AudienceFrozen() ? "FREEZE ACTIVADO: ventana secundaria congelada." : "FREEZE DESACTIVADO: sincronizando salida.");
    if (!AudienceFrozen()) {
        ResyncProjectorFromLive();
    }
}

void SlintApp::ResyncProjectorFromLive() {
    ApplyShaders();
    ApplyScalingMode(m_BgScaleMode);
    SyncAlertConfig();
    SyncTilesState();
    SyncScreenOutputs();
}

void SlintApp::ApplyScalingMode(int mode) {
    m_BgScaleMode = std::clamp(mode, 0, 2);
    m_Main->set_bg_scale_mode(m_BgScaleMode);
    m_Player.SetScaleMode(m_BgScaleMode);
    if (!AudienceFrozen()) {
        m_Projector->set_bg_scale_mode(m_BgScaleMode);
    }
    ReapplyCurrentStaticImage();
    SavePersistedState();
}

void SlintApp::ScanAllLibrariesManual() {
    m_CachedTabEntries.clear();
    m_ThumbCache.clear();
    m_MusicScanned = false;
    RefreshBgDock();
    RefreshOverlayLayers();
    if (m_ActiveTab == 13) {
        RefreshLibraryHub();
    } else if (m_ActiveTab == 0 || m_ActiveTab == 1 || m_ActiveTab == 2 || m_ActiveTab == 10) {
        if (m_ActiveTab == 1) m_BiblePaths.clear();
        LoadTabData(m_ActiveTab);
    } else if (m_ActiveTab == 9) {
        ScanMusicTracks();
    }
    AppendDebugLog("Escaneo manual de bibliotecas completado.");
    ShowToast(Tr("Bibliotecas actualizadas"), 1, 1800);
    if (m_ActiveTab == 12) RefreshDebugInfo();
}

void SlintApp::RebuildSlideGridRows() {
    m_SlideRowsModel->clear();
    int cols = std::clamp(m_Main->get_slide_columns(), 1, 4);
    int total = static_cast<int>(m_SlidesModel->row_count());
    for (int i = 0; i < total; i += cols) {
        auto cellsModel = std::make_shared<slint::VectorModel<SlideGridCell>>();
        for (int c = 0; c < cols; ++c) {
            SlideGridCell cell;
            int idx = i + c;
            if (idx < total) {
                if (auto s = m_SlidesModel->row_data(idx)) {
                    cell.index = idx;
                    cell.badge = s->badge;
                    cell.body  = s->body;
                    cell.valid = true;
                }
            } else {
                cell.index = -1;
                cell.valid = false;
            }
            cellsModel->push_back(cell);
        }
        SlideGridRow row;
        row.cells = cellsModel;
        m_SlideRowsModel->push_back(row);
    }
}

// ── Song Editor & Metadata (ImGui songs_meta/*.json compatible) ──────────────
void SlintApp::ReadSongMeta(const std::string& songPath, std::string& outTitle, std::string& outAuthor) {
    fs::path p = Utf8ToFsPath(songPath);
    outTitle  = PathToUtf8(p.stem());
    outAuthor.clear();

    // 1. Check ImGui songs_meta/<filename>.json
    std::string fname = PathToUtf8(p.filename());
    for (char& ch : fname) { if (ch == ':') ch = '_'; }
    fs::path metaPath = Utf8ToFsPath(ProyecThor::GetAssetsPath()) / "songs_meta" / Utf8ToFsPath(fname + ".json");
    std::ifstream mf(metaPath);
    if (mf.is_open()) {
        try {
            nlohmann::json j;
            mf >> j;
            if (j.is_object()) {
                std::string mt = j.value("title", "");
                std::string ma = j.value("artistAuthor", "");
                if (ma.empty()) ma = j.value("author", "");
                if (ma.empty()) ma = j.value("artist", "");
                if (!mt.empty()) outTitle  = mt;
                if (!ma.empty()) outAuthor = ma;
            }
        } catch (...) {}
    }

    // 2. Fallback: inline headers in first lines of .txt/.song (e.g. "Autor: ..." / "Titulo: ...")
    if (outAuthor.empty()) {
        std::ifstream sf(Utf8ToFsPath(songPath));
        std::string line;
        for (int i = 0; i < 4 && std::getline(sf, line); ++i) {
            if (!line.empty() && line.back() == '\r') line.pop_back();
            std::string low = ToLowerUtf8(line);
            if (low.rfind("autor:", 0) == 0 || low.rfind("author:", 0) == 0 || low.rfind("artista:", 0) == 0) {
                auto colon = line.find(':');
                if (colon != std::string::npos) {
                    outAuthor = line.substr(colon + 1);
                    while (!outAuthor.empty() && outAuthor.front() == ' ') outAuthor.erase(outAuthor.begin());
                }
            } else if (low.rfind("titulo:", 0) == 0 || low.rfind("título:", 0) == 0 || low.rfind("title:", 0) == 0) {
                auto colon = line.find(':');
                if (colon != std::string::npos) {
                    std::string t = line.substr(colon + 1);
                    while (!t.empty() && t.front() == ' ') t.erase(t.begin());
                    if (!t.empty()) outTitle = t;
                }
            }
        }
    }

    // 3. Fallback: infer author from "Title - Author" or "Title (Author)"
    if (outAuthor.empty()) {
        auto dashPos = outTitle.rfind(" - ");
        if (dashPos != std::string::npos && dashPos > 0 && dashPos + 3 < outTitle.size()) {
            outAuthor = outTitle.substr(dashPos + 3);
            outTitle  = outTitle.substr(0, dashPos);
            while (!outAuthor.empty() && outAuthor.front() == ' ') outAuthor.erase(outAuthor.begin());
            while (!outTitle.empty() && outTitle.back() == ' ') outTitle.pop_back();
        }
        // "Título (algo)" NO se interpreta como autor: suele ser "(En vivo)", "(Coro)", "(Remix)"...
    }
}

void SlintApp::WriteSongMeta(const std::string& songPath, const std::string& title, const std::string& author) {
    try {
        fs::path p = Utf8ToFsPath(songPath);
        std::string fname = PathToUtf8(p.filename());
        for (char& ch : fname) { if (ch == ':') ch = '_'; }
        fs::path metaDir = Utf8ToFsPath(ProyecThor::GetAssetsPath()) / "songs_meta";
        std::error_code ec;
        fs::create_directories(metaDir, ec);
        fs::path metaPath = metaDir / Utf8ToFsPath(fname + ".json");

        nlohmann::json j = nlohmann::json::object();
        {
            std::ifstream existing(metaPath);
            if (existing.is_open()) {
                try { existing >> j; } catch (...) {}
            }
        }
        if (!j.is_object()) j = nlohmann::json::object();
        j["version"]      = j.value("version", 1);
        j["title"]        = title;
        j["artistAuthor"] = author;
        WriteTextAtomic(metaPath, j.dump(2, ' ', false, nlohmann::json::error_handler_t::replace));
    } catch (...) {}
}

// Preferencias de limpieza de letras: propiedades Slint <-> copia C++ (la usa también la importación).
void SlintApp::SyncSongCleanFromUi() {
    m_SongClean.removeParens        = m_Main->get_clean_parens();
    m_SongClean.removeBrackets      = m_Main->get_clean_brackets();
    m_SongClean.removeSectionLabels = m_Main->get_clean_labels();
    m_SongClean.removeMarks         = m_Main->get_clean_marks();
    m_SongClean.removeBullets       = m_Main->get_clean_bullets();
    m_SongClean.linesPerSlide       = std::clamp(m_Main->get_clean_lines_per_slide(), 0, 4);
    m_SongCleanOnImport             = m_Main->get_clean_on_import();
}

void SlintApp::SyncSongCleanToUi() {
    m_Main->set_clean_parens(m_SongClean.removeParens);
    m_Main->set_clean_brackets(m_SongClean.removeBrackets);
    m_Main->set_clean_labels(m_SongClean.removeSectionLabels);
    m_Main->set_clean_marks(m_SongClean.removeMarks);
    m_Main->set_clean_bullets(m_SongClean.removeBullets);
    m_Main->set_clean_lines_per_slide(m_SongClean.linesPerSlide);
    m_Main->set_clean_on_import(m_SongCleanOnImport);
}

// "Limpiar y formatear": aplica las preferencias al cuerpo del editor; se puede deshacer una vez.
void SlintApp::CleanEditorSong() {
    SyncSongCleanFromUi();
    const std::string before = std::string(m_Main->get_editor_song_body());
    const std::string after  = ProyecThor::CleanSongText(before, m_SongClean);
    if (after == before) { ShowToast(Tr("La letra ya está limpia"), 0, 1500); return; }
    m_EditorCleanPrev = before;
    m_Main->set_editor_song_body(slint::SharedString(after));
    m_Main->set_editor_clean_result(slint::SharedString(after));
    m_Main->set_editor_clean_can_undo(true);
    RefreshEditorBlocks();
}

void SlintApp::UndoEditorClean() {
    if (!m_Main->get_editor_clean_can_undo()) return;
    m_Main->set_editor_song_body(slint::SharedString(m_EditorCleanPrev));
    m_Main->set_editor_clean_can_undo(false);
    RefreshEditorBlocks();
}

void SlintApp::OpenNewSongEditor() {
    m_EditingSongPath.clear();
    m_Main->set_editor_song_title("");
    m_Main->set_editor_song_author("");
    m_Main->set_editor_song_body("");
    m_EditorSnapTitle.clear();
    m_EditorSnapAuthor.clear();
    m_EditorSnapBody.clear();
    m_EditorCleanPrev.clear();
    m_Main->set_editor_clean_can_undo(false);
    ResetLyricsSearch();
    RefreshEditorBlocks();
    m_Main->set_song_editor_open(true);
}

bool SlintApp::SongEditorDirty() const {
    if (!m_Main->get_song_editor_open()) return false;
    return std::string(m_Main->get_editor_song_title())  != m_EditorSnapTitle ||
           std::string(m_Main->get_editor_song_author()) != m_EditorSnapAuthor ||
           std::string(m_Main->get_editor_song_body())   != m_EditorSnapBody;
}

void SlintApp::CloseSongEditorIfClean() {
    if (!SongEditorDirty()) m_Main->set_song_editor_open(false);
}

// Ejecuta proceed() tras cerrar el editor; si hay cambios sin guardar, pregunta antes.
void SlintApp::GuardSongEditor(std::function<void()> proceed) {
    if (!SongEditorDirty()) {
        m_Main->set_song_editor_open(false);
        if (proceed) proceed();
        return;
    }
    AskConfirm(Tr("Cambios sin guardar"),
               Tr("La canción que estás editando tiene cambios sin guardar. ¿Descartarlos?"),
               Tr("Descartar cambios"), true,
               [this, proceed]() {
                   m_Main->set_song_editor_open(false);
                   m_EditingSongPath.clear();
                   if (proceed) proceed();
               });
}

void SlintApp::AskConfirm(const std::string& title, const std::string& message, const std::string& okLabel,
                          bool danger, std::function<void()> onOk, std::function<void()> onCancel) {
    m_ConfirmOk     = std::move(onOk);
    m_ConfirmCancel = std::move(onCancel);
    m_Main->set_confirm_title(slint::SharedString(title));
    m_Main->set_confirm_message(slint::SharedString(message));
    m_Main->set_confirm_ok_label(slint::SharedString(okLabel));
    m_Main->set_confirm_danger(danger);
    m_Main->set_confirm_open(true);
}

void SlintApp::OpenEditSongEditor() {
    int fIdx = m_Main->get_selected_library_index();
    if (fIdx < 0 || fIdx >= static_cast<int>(m_FilteredIndices.size())) return;
    const auto& entry = m_AllEntries[m_FilteredIndices[fIdx]];

    std::ifstream f(Utf8ToFsPath(entry.path));
    std::ostringstream ss;
    if (f.is_open()) ss << f.rdbuf();

    m_EditingSongPath = entry.path;
    m_Main->set_editor_song_title(slint::SharedString(entry.title));
    m_Main->set_editor_song_author(slint::SharedString(entry.author));
    m_Main->set_editor_song_body(slint::SharedString(ss.str()));
    m_EditorSnapTitle  = entry.title;
    m_EditorSnapAuthor = entry.author;
    m_EditorSnapBody   = ss.str();
    m_EditorCleanPrev.clear();
    m_Main->set_editor_clean_can_undo(false);
    ResetLyricsSearch();
    RefreshEditorBlocks();
    m_Main->set_song_editor_open(true);
}

namespace { bool WriteTextAtomic(const fs::path& dst, const std::string& text); }

void SlintApp::ShowToast(const std::string& text, int kind, int durationMs) {
    m_Main->set_toast_text(slint::SharedString(text));
    m_Main->set_toast_kind(kind);
    m_Main->set_toast_visible(true);
    m_ToastTimer.start(slint::TimerMode::SingleShot, std::chrono::milliseconds(durationMs),
                       [this]() { m_Main->set_toast_visible(false); });
}

void SlintApp::SaveEditedSong(const std::string& title, const std::string& author, const std::string& body) {
    std::string safeName = SanitizeFilename(title);
    fs::path dir = Utf8ToFsPath(ProyecThor::SongsPath());
    std::error_code ec;
    fs::create_directories(dir, ec);

    fs::path targetPath;
    if (m_EditingSongPath.empty()) {
        targetPath = dir / Utf8ToFsPath(safeName + ".txt");
        for (int n = 2; fs::exists(targetPath, ec) && n < 1000; ++n) {
            targetPath = dir / Utf8ToFsPath(safeName + "_" + std::to_string(n) + ".txt");
        }
    } else {
        targetPath = Utf8ToFsPath(m_EditingSongPath);
    }

    if (!WriteTextAtomic(targetPath, body)) {
        // El editor sigue abierto para no perder el texto.
        ShowToast(Tr("No se pudo guardar la canción: ") + PathToUtf8(targetPath), 3);
        return;
    }
    const std::string savedPath = PathToUtf8(targetPath);
    WriteSongMeta(savedPath, title.empty() ? safeName : title, author);
    if (m_EditorLrcPicked) {
        auto meta = ReadSongMetaJson(savedPath);
        if (m_EditorLrc.empty()) { meta.erase("lrc"); meta.erase("lrcDuration"); }
        else { meta["lrc"] = m_EditorLrc; meta["lrcDuration"] = m_EditorLrcSecs; }
        WriteTextAtomic(SongMetaPath(savedPath),
                        meta.dump(2, ' ', false, nlohmann::json::error_handler_t::replace));
    }
    ResetLyricsSearch();
    StopAutoLyrics();

    m_EditingSongPath.clear();
    m_CachedTabEntries.erase(0);
    m_Main->set_song_editor_open(false);
    LoadTabData(0);

    // Select newly saved song
    for (int i = 0; i < static_cast<int>(m_FilteredIndices.size()); ++i) {
        if (m_AllEntries[m_FilteredIndices[i]].path == savedPath) {
            m_Main->set_selected_library_index(i);
            SelectLibraryItem(i);
            break;
        }
    }
}

// ── Letras de internet y avance automático ──────────────────────────────────
namespace {
std::shared_ptr<slint::VectorModel<LyricsHitItem>> LyricsModel(const std::vector<pcore::LyricsHit>& hits) {
    auto model = std::make_shared<slint::VectorModel<LyricsHitItem>>();
    for (const auto& h : hits) {
        LyricsHitItem item;
        item.title  = slint::SharedString(h.title);
        item.artist = slint::SharedString(h.artist);
        const int secs = static_cast<int>(h.durationSec);
        char len[16] = "";
        if (secs > 0) std::snprintf(len, sizeof(len), "%d:%02d", secs / 60, secs % 60);
        item.length = slint::SharedString(len);
        item.synced = !h.synced.empty();
        model->push_back(item);
    }
    return model;
}

std::string LyricsStatus(bool ok, size_t count, bool en) {
    if (!ok) return en ? "Search failed. Check your connection." : "No se pudo buscar. Revisa la conexión.";
    if (count == 0) return en ? "No online results." : "Sin resultados en internet.";
    return en ? "Pick a result (lrclib.net)" : "Elige un resultado (lrclib.net)";
}
} // namespace

void SlintApp::ResetLyricsSearch() {
    ++m_LyricsSearchGen;
    m_LyricsHits.clear();
    m_EditorLrc.clear();
    m_EditorLrcSecs   = 0;
    m_EditorLrcPicked = false;
    m_Main->set_lyrics_results_open(false);
}

void SlintApp::SearchSongLyrics() {
    std::string query = std::string(m_Main->get_editor_song_title());
    const std::string author = std::string(m_Main->get_editor_song_author());
    if (query.find_first_not_of(" \t") == std::string::npos) {
        ShowToast(Tr("Escribe el título de la canción para buscarla"), 2);
        return;
    }
    if (!author.empty()) query += " " + author;

    const uint64_t gen = ++m_LyricsSearchGen;
    m_LyricsHits.clear();
    m_Main->set_lyrics_results(std::make_shared<slint::VectorModel<LyricsHitItem>>());
    m_Main->set_lyrics_search_status(UiText("Buscando…", "Searching…"));
    m_Main->set_lyrics_results_open(true);

    FetchLyrics(query, [this, gen](bool ok, std::vector<pcore::LyricsHit> hits) {
        if (gen != m_LyricsSearchGen) return;
        m_LyricsHits = std::move(hits);
        m_Main->set_lyrics_results(LyricsModel(m_LyricsHits));
        m_Main->set_lyrics_search_status(slint::SharedString(LyricsStatus(ok, m_LyricsHits.size(), m_UiLanguage == "en")));
    });
}

void SlintApp::FetchLyrics(const std::string& query,
                           std::function<void(bool, std::vector<pcore::LyricsHit>)> done) {
    // Codificado completo: el texto del usuario nunca llega a la shell tal cual.
    std::string encoded;
    for (const unsigned char c : query) {
        if (std::isalnum(c) && c < 0x80) encoded += static_cast<char>(c);
        else {
            char hex[4];
            std::snprintf(hex, sizeof(hex), "%%%02X", c);
            encoded += hex;
        }
    }
    std::string cmd = "curl -fsSL --proto \"=https\" --max-time 12 -H \"User-Agent: ProyecThor\" "
                      "\"https://lrclib.net/api/search?q=" + encoded + "\"";
#ifdef _WIN32
    cmd += " 2>nul";
#else
    cmd += " 2>/dev/null";
#endif

    auto alive = m_AppAliveFlag;
    SpawnTracked([alive, cmd, done = std::move(done)]() {
        std::vector<pcore::LyricsHit> hits;
        const bool ok = pcore::ParseLyricsSearch(RunCommandCapture(cmd), hits);
        slint::invoke_from_event_loop([alive, done, ok, hits = std::move(hits)]() {
            if (*alive) done(ok, hits);
        });
    });
}

void SlintApp::SearchOnlineSongs() {
    const uint64_t gen = ++m_OnlineSearchGen;
    m_OnlineSearchTimer.stop();
    m_OnlineHits.clear();
    m_Main->set_online_results(std::make_shared<slint::VectorModel<LyricsHitItem>>());
    const std::string query = std::string(m_Main->get_search_query());
    if (!m_Main->get_search_online() || m_ActiveTab != 0 || query.find_first_not_of(" \t") == std::string::npos) {
        m_Main->set_online_status("");
        return;
    }
    m_Main->set_online_status(UiText("Buscando…", "Searching…"));
    // Se espera a que deje de escribir antes de consultar.
    m_OnlineSearchTimer.start(slint::TimerMode::SingleShot, std::chrono::milliseconds(600), [this, gen, query]() {
        FetchLyrics(query, [this, gen](bool ok, std::vector<pcore::LyricsHit> hits) {
            if (gen != m_OnlineSearchGen) return;
            m_OnlineHits = std::move(hits);
            m_Main->set_online_results(LyricsModel(m_OnlineHits));
            m_Main->set_online_status(slint::SharedString(LyricsStatus(ok, m_OnlineHits.size(), m_UiLanguage == "en")));
        });
    });
}

void SlintApp::OpenOnlineSong(int index) {
    if (index < 0 || index >= static_cast<int>(m_OnlineHits.size())) return;
    const pcore::LyricsHit hit = m_OnlineHits[index];
    // Se abre en el editor para revisarla antes de guardarla.
    GuardSongEditor([this, hit]() {
        OpenNewSongEditor();
        m_Main->set_editor_song_title(slint::SharedString(hit.title));
        FillEditorFromHit(hit);
    });
}

void SlintApp::FillEditorFromHit(const pcore::LyricsHit& hit) {
    SyncSongCleanFromUi();
    const std::string cleaned = ProyecThor::CleanSongText(hit.plain, m_SongClean);
    m_EditorCleanPrev = std::string(m_Main->get_editor_song_body());
    m_Main->set_editor_song_body(slint::SharedString(cleaned));
    m_Main->set_editor_clean_result(slint::SharedString(cleaned));
    m_Main->set_editor_clean_can_undo(!m_EditorCleanPrev.empty());
    if (std::string(m_Main->get_editor_song_author()).empty()) {
        m_Main->set_editor_song_author(slint::SharedString(hit.artist));
    }
    m_EditorLrc       = hit.synced;
    m_EditorLrcSecs   = hit.durationSec;
    m_EditorLrcPicked = true;
    m_Main->set_lyrics_results_open(false);
    RefreshEditorBlocks();
}

void SlintApp::ApplyLyricsHit(int index) {
    if (index < 0 || index >= static_cast<int>(m_LyricsHits.size())) return;
    const pcore::LyricsHit hit = m_LyricsHits[index];
    if (std::string(m_Main->get_editor_song_body()).find_first_not_of(" \t\r\n") == std::string::npos) {
        FillEditorFromHit(hit);
    } else {
        AskConfirm(Tr("Reemplazar letra"), Tr("¿Sustituir el texto del editor por la letra elegida?"),
                   Tr("Reemplazar"), false, [this, hit]() { FillEditorFromHit(hit); });
    }
}

// ── Editor por cuadros ──────────────────────────────────────────────────────
namespace {
SongBlockItem MakeSongBlockItem(const std::string& text) {
    SongBlockItem item;
    const std::string first = text.substr(0, text.find('\n'));
    const std::string label = SongSectionLabel(first);
    int lines = text.empty() ? 0 : static_cast<int>(std::count(text.begin(), text.end(), '\n')) + 1;
    if (!label.empty() && lines > 0) --lines;
    item.label = slint::SharedString(label);
    item.text  = slint::SharedString(text);
    const size_t nl = text.find('\n');
    item.body  = slint::SharedString(label.empty() ? text : (nl == std::string::npos ? std::string() : text.substr(nl + 1)));
    item.lines = lines;
    return item;
}
} // namespace

void SlintApp::RefreshEditorBlocks() {
    m_EditorBlocks = pcore::SplitSongBlocks(std::string(m_Main->get_editor_song_body()));
    auto model = std::make_shared<slint::VectorModel<SongBlockItem>>();
    for (const auto& b : m_EditorBlocks) model->push_back(MakeSongBlockItem(b));
    m_Main->set_editor_blocks(model);
    m_DeletedBlocks.clear();
    m_Main->set_editor_deleted_count(0);
    UpdateTitleWarning();
}

void SlintApp::UpdateEditorBlock(int index, const std::string& text) {
    if (index < 0 || index >= static_cast<int>(m_EditorBlocks.size())) return;
    m_EditorBlocks[index] = text;
    m_Main->set_editor_song_body(slint::SharedString(pcore::JoinSongBlocks(m_EditorBlocks)));
    // Sin reconstruir el modelo: el cuadro conserva el cursor.
    m_Main->get_editor_blocks()->set_row_data(index, MakeSongBlockItem(text));
}

void SlintApp::EditorBlockAction(int index, int action) {
    const int n = static_cast<int>(m_EditorBlocks.size());
    if (action == 2) {
        m_EditorBlocks.insert(m_EditorBlocks.begin() + std::clamp(index + 1, 0, n), std::string());
    } else if (index < 0 || index >= n) {
        return;
    } else if (action == 3) {
        if (!m_EditorBlocks[index].empty()) m_DeletedBlocks.emplace_back(index, m_EditorBlocks[index]);
        m_EditorBlocks.erase(m_EditorBlocks.begin() + index);
    } else if (action == 4) {
        // Mitad y mitad; la etiqueta se queda con la primera parte.
        std::vector<std::string> lines;
        std::istringstream in(m_EditorBlocks[index]);
        for (std::string l; std::getline(in, l);) lines.push_back(l);
        const size_t first = (!lines.empty() && !SongSectionLabel(lines[0]).empty()) ? 1 : 0;
        if (lines.size() - first < 2) return;
        const size_t cut = first + (lines.size() - first + 1) / 2;
        std::string head, tail;
        for (size_t i = 0; i < lines.size(); ++i) {
            std::string& part = i < cut ? head : tail;
            if (!part.empty()) part += '\n';
            part += lines[i];
        }
        m_EditorBlocks[index] = head;
        m_EditorBlocks.insert(m_EditorBlocks.begin() + index + 1, tail);
    } else {
        MoveEditorBlock(index, index + (action == 0 ? -1 : 1));
        return;
    }
    ApplyEditorBlocks();
}

void SlintApp::MoveEditorBlock(int from, int to) {
    const int n = static_cast<int>(m_EditorBlocks.size());
    if (from < 0 || from >= n || to < 0 || to >= n || from == to) return;
    const std::string moved = m_EditorBlocks[from];
    m_EditorBlocks.erase(m_EditorBlocks.begin() + from);
    m_EditorBlocks.insert(m_EditorBlocks.begin() + to, moved);
    ApplyEditorBlocks();
}

void SlintApp::RestoreEditorBlock() {
    if (m_DeletedBlocks.empty()) return;
    const auto [index, text] = m_DeletedBlocks.back();
    m_DeletedBlocks.pop_back();
    const int n = static_cast<int>(m_EditorBlocks.size());
    m_EditorBlocks.insert(m_EditorBlocks.begin() + std::clamp(index, 0, n), text);
    ApplyEditorBlocks();
}

void SlintApp::ApplyEditorBlocks() {
    m_Main->set_editor_song_body(slint::SharedString(pcore::JoinSongBlocks(m_EditorBlocks)));
    auto model = std::make_shared<slint::VectorModel<SongBlockItem>>();
    for (const auto& b : m_EditorBlocks) model->push_back(MakeSongBlockItem(b));
    m_Main->set_editor_blocks(model);
    m_Main->set_editor_deleted_count(static_cast<int>(m_DeletedBlocks.size()));
}

void SlintApp::UpdateTitleWarning() {
    const std::string key = FoldKey(std::string(m_Main->get_editor_song_title()));
    std::string warning;
    const auto cached = m_CachedTabEntries.find(0);
    if (!key.empty() && cached != m_CachedTabEntries.end()) {
        for (const auto& e : cached->second) {
            if (e.path != m_EditingSongPath && FoldKey(e.title) == key) {
                warning = Tr("Ya existe una canción llamada «") + e.title + "»" +
                          (e.author.empty() ? "" : " (" + e.author + ")") + Tr(". Si guardas habrá dos.");
                break;
            }
        }
    }
    m_Main->set_editor_title_warning(slint::SharedString(warning));
}

void SlintApp::StopAutoLyrics() {
    if (m_ListenMode == ListenMode::Song) StopListening();
    m_AutoPath.clear();
    m_AutoSlides.clear();
    m_AutoTimeline.clear();
    m_AutoSlide = -1;
    m_Main->set_lyrics_mode(0);
    m_Main->set_lyrics_status("");
    m_Main->set_lyrics_running(false);
}

void SlintApp::SetLyricsMode(int mode) {
    if (mode == 0) CancelTimingRecord();
    if (mode == m_Main->get_lyrics_mode()) return;
    StopAutoLyrics();
    if (mode == 0 || m_ActiveTab != 0) return;
    const std::string path = std::string(m_Main->get_selected_library_path());
    CancelTimingRecord();
    const auto meta = ReadSongMetaJson(path);

    std::vector<SlideItem> slides;
    std::vector<std::string> bodies;
    for (size_t k = 0; k < m_SlidesModel->row_count(); ++k) {
        if (auto r = m_SlidesModel->row_data(k)) {
            slides.push_back(*r);
            bodies.emplace_back(std::string(r->body));
        }
    }
    // Los tiempos grabados mandan sobre los de internet.
    auto timeline = RecordedTimeline(meta, bodies);
    const bool recorded = !timeline.empty();
    if (!recorded && SongLrc(meta).empty()) { FindSongTimings(mode); return; }
    if (!recorded) timeline = pcore::BuildSlideTimeline(pcore::ParseLrc(SongLrc(meta)), bodies);
    // Con huella grabada, Automático escucha (sirve aunque el audio suene fuera de la app).
    if (mode == 1 && recorded && StartSoundFollow(path)) {
        m_AutoTimeline = std::move(timeline);
        m_AutoSlides   = std::move(slides);
        m_AutoPath     = path;
        m_AutoSlide    = -1;
        m_Main->set_lyrics_mode(1);
        m_Main->set_lyrics_status(UiText("Escuchando…", "Listening…"));
        return;
    }
    if (timeline.empty()) {
        ShowToast(UiText("La letra de las diapositivas no coincide con la sincronizada", "The slide lyrics do not match the synced ones"), 2, 4000);
        return;
    }
    const auto dur = meta.find("lrcDuration");
    m_AutoLrcSecs  = (!recorded && dur != meta.end() && dur->is_number()) ? dur->get<double>() : 0;
    m_AutoTimeline = std::move(timeline);
    m_AutoSlides   = std::move(slides);
    m_AutoPath     = path;
    m_AutoSlide    = -1;
    m_AutoLengthChecked = false;
    m_Main->set_lyrics_mode(mode);
    if (mode == 2) {
        // Empieza en espera: el primer cambio manual pone en marcha el reloj.
        m_Hybrid = pcore::HybridFollower(m_AutoTimeline);
        UpdateHybridStatus(SteadyMs());
        return;
    }
    if (!m_MusicPlayer.IsPlaying() && !(m_Player.IsPlaying() && !m_Player.IsMuted())) {
        ShowToast(UiText("Avance automático listo: reproduce la pista o el video de la canción", "Auto advance ready: play the song's track or video"), 0, 4000);
    }
}

void SlintApp::ToggleTimingRecord() {
    if (m_RecPath.empty()) {
        if (m_ActiveTab != 0) return;
        const std::string path = std::string(m_Main->get_selected_library_path());
        if (path.empty()) return;
        StopAutoLyrics();
        m_RecBodies.clear();
        for (size_t k = 0; k < m_SlidesModel->row_count(); ++k)
            if (auto r = m_SlidesModel->row_data(k)) m_RecBodies.emplace_back(std::string(r->body));
        if (m_RecBodies.empty()) return;
        m_RecPath    = path;
        m_RecStartMs = SteadyMs();
        m_RecCues.clear();
        m_Main->set_lyrics_recording(true);
        StopAutoSongs(false);
        StartChromaRecording();
        UpdateTimingRecord();
        ShowToast(UiText("Grabando: pulsa cada estrofa cuando empiece a cantarse", "Recording: press each stanza when it starts being sung"), 0, 4000);
        return;
    }
    if (m_RecCues.size() < 2) {
        CancelTimingRecord();
        ShowToast(UiText("No se guardó: hacen falta al menos dos cambios", "Not saved: at least two changes are needed"), 2, 4000);
        return;
    }
    nlohmann::json cues = nlohmann::json::array();
    for (const auto& c : m_RecCues)
        cues.push_back({ { "ms", c.timeMs }, { "slide", c.slide }, { "text", m_RecBodies[c.slide] } });
    auto meta = ReadSongMetaJson(m_RecPath);
    meta["cues"] = cues;
    const bool saved = WriteTextAtomic(SongMetaPath(m_RecPath),
                                       meta.dump(2, ' ', false, nlohmann::json::error_handler_t::replace));
    const bool sound = saved && SaveChromaRecording(m_RecPath);
    CancelTimingRecord();
    ShowToast(sound ? UiText("Guardado: la próxima vez usa Automático y el programa escuchará solo", "Saved: next time use Automatic and the app will listen on its own")
              : saved ? UiText("Tiempos guardados sin audio: usa Híbrido y «Empezar canción»", "Timings saved without audio: use Hybrid and «Start song»")
                    : UiText("No se pudieron guardar los tiempos", "Could not save the timings"), saved ? 0 : 3, 5000);
}

void SlintApp::CancelTimingRecord() {
    if (m_ListenMode == ListenMode::Record) StopListening();
    m_RecPath.clear();
    m_RecCues.clear();
    m_RecBodies.clear();
    m_Main->set_lyrics_recording(false);
}

void SlintApp::UpdateTimingRecord() {
    if (m_RecPath.empty()) return;
    const int64_t secs = (SteadyMs() - m_RecStartMs) / 1000;
    char text[64];
    std::snprintf(text, sizeof(text), UiText("Grabando %d:%02d · %d cambios", "Recording %d:%02d · %d changes"),
                  static_cast<int>(secs / 60), static_cast<int>(secs % 60), static_cast<int>(m_RecCues.size()));
    if (std::string(m_Main->get_lyrics_status()) != text) m_Main->set_lyrics_status(text);
}

void SlintApp::NoteOperatorSlide(int index) {
    if (!m_RecPath.empty() && index >= 0 && index < static_cast<int>(m_RecBodies.size())) {
        const bool sameSong = m_ActiveTab == 0 ? std::string(m_Main->get_selected_library_path()) == m_RecPath
                                               : m_LiveSongPath == m_RecPath;
        if (sameSong) {
            pcore::RecordCue(m_RecCues, index, SteadyMs() - m_RecStartMs);
            UpdateTimingRecord();
        }
        return;
    }
    if (m_AutoPath.empty() || m_Main->get_lyrics_mode() != 2) return;
    m_Hybrid.OperatorSlide(index, SteadyMs());
    UpdateHybridStatus(SteadyMs());
}

// Solo guarda los tiempos junto a la canción: la letra del usuario no se toca.
void SlintApp::FindSongTimings(int mode) {
    const std::string path = std::string(m_Main->get_selected_library_path());
    // Solo el título: con el autor el buscador deja fuera la mayoría; luego manda la coincidencia de estrofas.
    const std::string query = std::string(m_Main->get_selected_item_title());
    if (path.empty() || query.empty()) return;

    std::vector<std::string> bodies;
    for (size_t k = 0; k < m_SlidesModel->row_count(); ++k)
        if (auto r = m_SlidesModel->row_data(k)) bodies.emplace_back(std::string(r->body));

    ShowToast(UiText("Buscando los tiempos de la canción…", "Searching the song timings…"), 0, 3000);
    const uint64_t gen = ++m_LyricsSearchGen;
    FetchLyrics(query, [this, gen, path, bodies, mode](bool ok, std::vector<pcore::LyricsHit> hits) {
        if (gen != m_LyricsSearchGen || std::string(m_Main->get_selected_library_path()) != path) return;
        const pcore::LyricsHit* best = nullptr;
        size_t bestSlides = 0;
        for (const auto& hit : hits) {
            if (hit.synced.empty()) continue;
            std::set<int> found;
            for (const auto& cue : pcore::BuildSlideTimeline(pcore::ParseLrc(hit.synced), bodies)) found.insert(cue.slide);
            if (found.size() > bestSlides) { bestSlides = found.size(); best = &hit; }
        }
        // Con menos de la mitad reconocida sería otra canción o una letra muy distinta.
        if (!best || bestSlides * 2 < bodies.size()) {
            ShowToast(ok ? UiText("No hay tiempos en internet para esta letra", "No online timings for these lyrics") : UiText("No se pudo buscar: revisa la conexión", "Search failed: check your connection"), 2, 5000);
            return;
        }
        auto meta = ReadSongMetaJson(path);
        meta["lrc"] = best->synced;
        meta["lrcDuration"] = best->durationSec;
        if (!WriteTextAtomic(SongMetaPath(path),
                             meta.dump(2, ' ', false, nlohmann::json::error_handler_t::replace))) return;
        m_Main->set_song_has_sync(true);
        SetLyricsMode(mode);
    });
}

void SlintApp::StartHybridSong() {
    if (m_AutoPath.empty() || m_Main->get_lyrics_mode() != 2 || OutputLockBlocks()) return;
    EnsureAudienceOutput();
    m_Hybrid.Start(SteadyMs());
    UpdateHybridStatus(SteadyMs());
}

void SlintApp::UpdateHybridStatus(int64_t nowMs) {
    std::string text;
    const int64_t left = m_Hybrid.MsToNext(nowMs, kLyricsLeadMs);
    if (m_Hybrid.Running()) {
        text = left < 0 ? UiText("Última parte", "Last part") : UiText("Cambia en ", "Changes in ") + std::to_string((left + 999) / 1000) + " s";
    } else {
        text = UiText("En espera", "Waiting");
    }
    if (std::string(m_Main->get_lyrics_status()) != text) m_Main->set_lyrics_status(slint::SharedString(text));
    m_Main->set_lyrics_running(m_Hybrid.Running());
}

// «· cambia en N s» hasta la siguiente diapositiva distinta; vacío si no hay más.
std::string SlintApp::NextChangeText(int64_t posMs) const {
    const int now = pcore::SlideAt(m_AutoTimeline, posMs);
    for (const auto& cue : m_AutoTimeline) {
        if (cue.timeMs <= posMs || cue.slide == now) continue;
        return std::string("  ·  ") + UiText("Cambia en ", "Changes in ") +
               std::to_string((cue.timeMs - posMs + 999) / 1000) + " s";
    }
    return {};
}

void SlintApp::UpdateAutoLyrics() {
    if (m_AutoPath.empty()) return;
    if (m_Main->get_lyrics_mode() == 2) {
        const int64_t now = SteadyMs();
        const int target = m_Hybrid.Update(now, kLyricsLeadMs);
        UpdateHybridStatus(now);
        if (target < 0 || OutputLockBlocks()) return;
        m_LiveSongSlides = m_AutoSlides;
        m_LiveSongPath   = m_AutoPath;
        ShowLiveSongSlide(target);
        return;
    }
    if (m_ListenMode == ListenMode::Song) {
        const auto state = m_Listener.State();
        std::string status = state.song < 0 ? UiText("Escuchando…", "Listening…") : UiText("Siguiendo por sonido", "Following by sound");
        if (state.song >= 0) status += NextChangeText(static_cast<int64_t>(state.posSec * 1000) + kLyricsLeadMs);
        if (std::string(m_Main->get_lyrics_status()) != status) m_Main->set_lyrics_status(slint::SharedString(status));
        if (state.song < 0) return;
        const int target = pcore::SlideAt(m_AutoTimeline, static_cast<int64_t>(state.posSec * 1000) + kLyricsLeadMs);
        if (target < 0 || target == m_AutoSlide) return;
        m_AutoSlide = target;
        if (OutputLockBlocks()) return;
        m_LiveSongSlides = m_AutoSlides;
        m_LiveSongPath   = m_AutoPath;
        ShowLiveSongSlide(target);
        return;
    }
    // Manda la pista de Música; si no, el video con sonido (los fondos van silenciados).
    SlintVideoPlayer* player = nullptr;
    if (m_MusicPlayer.IsPlaying()) player = &m_MusicPlayer;
    else if (m_Player.IsPlaying() && !m_Player.IsMuted()) player = &m_Player;
    std::string waiting = (!player || player->IsPaused()) ? UiText("Sin audio en la app", "No audio in the app") : UiText("Siguiendo la pista", "Following the track");
    if (player && !player->IsPaused()) waiting += NextChangeText(player->GetTimeMs() + kLyricsLeadMs);
    if (std::string(m_Main->get_lyrics_status()) != waiting) m_Main->set_lyrics_status(slint::SharedString(waiting));
    if (!player || player->IsPaused()) return;

    const int64_t length = player->GetLengthMs();
    if (!m_AutoLengthChecked && length > 0 && m_AutoLrcSecs > 0) {
        m_AutoLengthChecked = true;
        if (std::abs(static_cast<double>(length) / 1000.0 - m_AutoLrcSecs) > 7.0) {
            ShowToast(UiText("La pista dura distinto que la letra sincronizada: puede ir desfasada", "The track length differs from the synced lyrics: it may drift"), 2, 5000);
        }
    }

    const int target = pcore::SlideAt(m_AutoTimeline, player->GetTimeMs() + kLyricsLeadMs);
    if (target < 0 || target == m_AutoSlide) return;
    m_AutoSlide = target;
    if (OutputLockBlocks()) return;
    m_LiveSongSlides = m_AutoSlides;
    m_LiveSongPath   = m_AutoPath;
    ShowLiveSongSlide(target);
}

// ── Service Queue ────────────────────────────────────────────────────────────
// La lógica (orden, vecinos por categoría, marca "actual", bucle, JSON, estado "sucio") vive en
// proyecthor::core::ServiceQueue (src/core/domain). Aquí solo se traduce entre el dominio y los
// modelos Slint: filas de la lista principal ↔ índices globales, y QueueItem ↔ struct Slint.
pcore::QueueItem SlintApp::NewLibraryQueueItem(int tab) {
    pcore::QueueItem q;
    q.tab      = tab;
    q.category = pcore::ServiceQueue::CategoryFromTab(tab);
    return q;
}

int SlintApp::QueueRowOf(int globalIdx) const {
    const auto it = std::lower_bound(m_QueueRows.begin(), m_QueueRows.end(), globalIdx);
    return (it != m_QueueRows.end() && *it == globalIdx) ? static_cast<int>(it - m_QueueRows.begin()) : -1;
}

int SlintApp::QueueGlobalOfRow(int row) const {
    return (row >= 0 && row < static_cast<int>(m_QueueRows.size())) ? m_QueueRows[row] : -1;
}

int SlintApp::VideoGlobal(int local) const {
    return m_ServiceQueue.NthInCategory(pcore::QueueCategory::Videos, local);
}

int SlintApp::VideoLocal(int global) const {
    const pcore::QueueItem* it = m_ServiceQueue.At(global);
    return (it && it->category == pcore::QueueCategory::Videos) ? m_ServiceQueue.IndexInCategory(global) : -1;
}

int SlintApp::VideoCurrentLocal() const {
    return VideoLocal(m_ServiceQueue.CurrentIndex(pcore::QueueGroup::Videos));
}

int SlintApp::OverlayGlobal(int local) const {
    return m_ServiceQueue.NthInCategory(pcore::QueueCategory::Overlays, local);
}

// Propiedades Slint del engranaje de la cola → dominio. video-queue-loop se alterna en la UI sin
// callback, así que también se sincroniza justo antes de usarla (Anterior/Siguiente/Avance).
void SlintApp::SyncQueueSettingsFromUi() {
    m_ServiceQueue.SetAutoAdvance(m_Main->get_queue_auto_advance());
    m_ServiceQueue.SetImageSeconds(m_Main->get_queue_image_secs());
    m_ServiceQueue.SetLoop(m_Main->get_video_queue_loop());
}

void SlintApp::SetServiceDirty(bool dirty) {
    if (dirty) m_ServiceQueue.MarkDirty(); else m_ServiceQueue.MarkClean();
    if (m_Main->get_service_dirty() != dirty) m_Main->set_service_dirty(dirty);
}

void SlintApp::ResetVideoQueuePlayback() {
    m_VideoQueueImageTimer.stop();
    m_VideoQueuePlaying = false;
    m_Main->set_video_queue_playing(false);
}

bool SlintApp::QueueHasLibraryPath(const std::string& path) const {
    for (const auto& it : m_ServiceQueue.items())
        if (pcore::ServiceQueue::GroupOf(it.category) == pcore::QueueGroup::Library && it.path == path) return true;
    return false;
}

// Quita de TODAS las colas lo que apunte a `path` (archivo borrado). Si era el vídeo de la cola
// en reproducción, detiene la marca de reproducción. El llamador refresca los modelos.
void SlintApp::QueueRemoveByPath(const std::string& path) {
    bool wasCurrentVideo = false;
    for (int i = m_ServiceQueue.Size() - 1; i >= 0; --i) {
        const pcore::QueueItem* it = m_ServiceQueue.At(i);
        if (!it || it->path != path) continue;
        if (it->category == pcore::QueueCategory::Videos &&
            m_ServiceQueue.CurrentIndex(pcore::QueueGroup::Videos) == i) wasCurrentVideo = true;
        m_ServiceQueue.Remove(i);
    }
    if (wasCurrentVideo) ResetVideoQueuePlayback();
}

// Archivo renombrado/movido: actualiza ruta y título en todas las colas.
void SlintApp::QueueRepath(const std::string& oldPath, const std::string& newPath, const std::string& newTitle) {
    for (int i = 0; i < m_ServiceQueue.Size(); ++i) {
        const pcore::QueueItem* it = m_ServiceQueue.At(i);
        if (!it || it->path != oldPath) continue;
        pcore::QueueItem c = *it;
        c.path  = newPath;
        c.title = newTitle;
        m_ServiceQueue.Replace(i, std::move(c));
    }
}

int SlintApp::AddOverlayQueueEntry(const std::string& title, const std::string& path, bool isCustom) {
    if (FindQueueItemByPath(m_ServiceQueue, pcore::QueueCategory::Overlays, path)) return -1;
    pcore::QueueItem o;
    o.category = pcore::QueueCategory::Overlays;
    o.title    = title;
    o.path     = path;
    o.isCustom = isCustom;
    return m_ServiceQueue.Add(std::move(o));
}

QueueItem SlintApp::QueueItemToSlint(const pcore::QueueItem& q, int globalIdx) const {
    QueueItem item;
    item.title = slint::SharedString(q.title);
    if (q.fromNote) {
        item.kind = slint::SharedString(Tr(m_BibleNoteShown.count(q.bibleRef) ? "CITA •" : "CITA"));
    } else {
        item.kind = slint::SharedString(Tr(q.kind.c_str()));
    }
    item.tab = q.tab;
    // Vecinos de la misma categoría, expresados como FILAS del modelo (la UI no conoce índices globales).
    const int prev = m_ServiceQueue.PrevInCategory(globalIdx);
    const int next = m_ServiceQueue.NextInCategory(globalIdx);
    item.prev_idx = prev >= 0 ? QueueRowOf(prev) : -1;
    item.next_idx = next >= 0 ? QueueRowOf(next) : -1;
    item.current  = (globalIdx == m_ServiceQueue.CurrentIndex(pcore::QueueGroup::Library));
    return item;
}

void SlintApp::AddCurrentToQueue() {
    // Multimedia va a la cola de vídeos, no a la de letras.
    if (m_ActiveTab == 2) { AddSelectedToVideoQueue(); return; }
    int fIdx = m_Main->get_selected_library_index();
    if (fIdx < 0 || fIdx >= static_cast<int>(m_FilteredIndices.size())) return;
    const auto& entry = m_AllEntries[m_FilteredIndices[fIdx]];

    pcore::QueueItem q = NewLibraryQueueItem(m_ActiveTab);
    q.path = entry.path;
    if (m_ActiveTab == 0) {
        q.kind  = "CANCIÓN";
        q.title = entry.title;
    } else if (m_ActiveTab == 1) {
        q.kind         = "BIBLIA";
        q.title        = entry.title + " " + std::to_string(m_CurrentBibleChapter);
        q.bibleBookIdx = m_FilteredIndices[fIdx];
        q.bibleChapter = m_CurrentBibleChapter;
    } else if (m_ActiveTab == 2) {
        q.kind  = "MEDIA";
        q.title = entry.title;
    } else {
        q.kind  = "FONDO";
        q.title = entry.title;
    }
    const auto& items = m_ServiceQueue.items();
    const bool dup = std::any_of(items.begin(), items.end(), [&](const pcore::QueueItem& e) {
        return e.tab == q.tab && e.path == q.path && e.title == q.title;
    });
    const std::string label = q.title;
    m_ServiceQueue.Add(std::move(q));
    m_Main->set_queue_category(0);
    RefreshQueueModel();
    ShowToast(dup ? (Tr("Añadido otra vez a la cola (ya estaba): ") + label) : (Tr("Añadido a la cola: ") + label),
              dup ? 0 : 1, 1800);
}

void SlintApp::ActivateQueueItem(int index) {
    const int g = QueueGlobalOfRow(index);
    if (g < 0) return;
    m_ServiceQueue.SetCurrent(g);
    SyncQueueCurrentMarks();
    const pcore::QueueItem q = *m_ServiceQueue.At(g);
    if (q.tab == 1 && !q.bibleRef.empty()) {
        ActivateBibleRefQueueItem(q);
        return;
    }

    if (q.tab == 9) {
        if (!m_MusicScanned) ScanMusicTracks();
        for (int i = 0; i < static_cast<int>(m_MusicEntries.size()); ++i) {
            if (m_MusicEntries[i].path == q.path) {
                PlayMusicTrack(i);
                return;
            }
        }
        return;
    }

    // Documentos: el marcador / HTML vive en la subpestaña Navegador; si no se cambia,
    // el filtro de la lista lo oculta y no se puede seleccionar.
    if (q.tab == 10) {
        const bool isWeb = q.path.rfind("bookmark://", 0) == 0 ||
                           HasExtension(Utf8ToFsPath(q.path), { ".html", ".htm" });
        m_DocSubtab = isWeb ? 1 : 0;
        m_Main->set_doc_subtab(m_DocSubtab);
    }
    m_ActiveTab = q.tab;
    m_Main->set_active_tab(q.tab);
    LoadTabData(q.tab);

    if (q.tab == 1 && q.bibleBookIdx >= 0) {
        m_Main->set_selected_library_index(q.bibleBookIdx);
        m_CurrentBibleBookIdx = q.bibleBookIdx;
        m_Main->set_selected_chapter(q.bibleChapter);
        LoadBibleChapter(q.bibleBookIdx, q.bibleChapter);
        return;
    }

    for (int i = 0; i < static_cast<int>(m_FilteredIndices.size()); ++i) {
        if (m_AllEntries[m_FilteredIndices[i]].path == q.path) {
            m_Main->set_selected_library_index(i);
            SelectLibraryItem(i);
            break;
        }
    }
}

void SlintApp::RefreshQueueModel() {
    MarkServiceDirty();
    m_QueueModel->clear();
    // La lista principal agrupa letras/música, Biblia y documentos (categorías 0, 3 y 4 de la UI);
    // los vídeos y overlays tienen su propio modelo. m_QueueRows traduce fila → índice global.
    const auto& items = m_ServiceQueue.items();
    m_QueueRows.clear();
    for (int i = 0; i < static_cast<int>(items.size()); ++i)
        if (pcore::ServiceQueue::GroupOf(items[i].category) == pcore::QueueGroup::Library) m_QueueRows.push_back(i);
    for (const int g : m_QueueRows) m_QueueModel->push_back(QueueItemToSlint(items[g], g));
    m_Main->set_queue_count_songs(m_ServiceQueue.Count(pcore::QueueCategory::Songs));
    m_Main->set_queue_count_bible(m_ServiceQueue.Count(pcore::QueueCategory::Bible));
    m_Main->set_queue_count_docs(m_ServiceQueue.Count(pcore::QueueCategory::Documents));
}

// Marca el elemento activado de la cola sin reconstruir el modelo (ni marcar el culto como modificado).
void SlintApp::SyncQueueCurrentMarks() {
    const int curRow = QueueRowOf(m_ServiceQueue.CurrentIndex(pcore::QueueGroup::Library));
    for (size_t i = 0; i < m_QueueModel->row_count(); ++i) {
        auto row = m_QueueModel->row_data(i);
        if (!row) continue;
        const bool cur = static_cast<int>(i) == curRow;
        if (row->current != cur) { row->current = cur; m_QueueModel->set_row_data(i, *row); }
    }
}

// cat: 0 = lista principal (filas del modelo), 1 = vídeos, 2 = overlays (índices locales).
// El dominio solo intercambia dentro de la misma categoría.
void SlintApp::MoveQueueItem(int cat, int from, int to) {
    if (cat == 0) {
        if (m_ServiceQueue.Swap(QueueGlobalOfRow(from), QueueGlobalOfRow(to))) RefreshQueueModel();
    } else if (cat == 1) {
        if (m_ServiceQueue.Swap(VideoGlobal(from), VideoGlobal(to))) RefreshVideoQueueModel();
    } else if (cat == 2) {
        if (m_ServiceQueue.Swap(OverlayGlobal(from), OverlayGlobal(to))) RefreshOverlayQueueModel();
    }
}

void SlintApp::RemoveQueueItem(int cat, int idx) {
    if (cat == 0) {
        if (m_ServiceQueue.Remove(QueueGlobalOfRow(idx))) RefreshQueueModel();
    } else if (cat == 2) {
        if (m_ServiceQueue.Remove(OverlayGlobal(idx))) RefreshOverlayQueueModel();
    }
}

// ── Cultos y plantillas ─────────────────────────────────────────────────────
// Un culto es la cola de servicio completa (letras/Biblia/medios, vídeos y
// overlays) guardada con nombre en assets/services/<nombre>.json. Las
// plantillas van en assets/services/templates/. "_actual.json" guarda la cola
// al cerrar la app y se restaura al abrirla (no aparece en la lista).
namespace {
fs::path ServicesDir()  { return Utf8ToFsPath(ProyecThor::GetAssetsPath()) / "services"; }
fs::path TemplatesDir() { return ServicesDir() / "templates"; }

std::string NowStamp() {
    std::time_t t = std::time(nullptr);
    std::tm tmv{};
#ifdef _WIN32
    localtime_s(&tmv, &t);
#else
    localtime_r(&t, &tmv);
#endif
    char buf[32];
    std::strftime(buf, sizeof(buf), "%d/%m/%Y %H:%M", &tmv);
    return buf;
}

bool WriteTextAtomic(const fs::path& dst, const std::string& text) {
    std::error_code ec;
    fs::create_directories(dst.parent_path(), ec);
    fs::path tmp = dst;
    tmp += ".tmp";
    {
        std::ofstream out(tmp, std::ios::binary | std::ios::trunc);
        if (!out.is_open()) return false;
        out << text;
        if (!out) return false;
    }
    fs::rename(tmp, dst, ec);
    if (ec) { fs::remove(tmp, ec); return false; }
    return true;
}

std::string ReadTextFile(const fs::path& p) {
    std::ifstream in(p, std::ios::binary);
    if (!in.is_open()) return "";
    std::ostringstream ss;
    ss << in.rdbuf();
    return ss.str();
}

// Solo se permite borrar/abrir archivos dentro de la carpeta de cultos.
bool IsInsideServices(const fs::path& p) {
    std::error_code ec;
    const fs::path root = fs::weakly_canonical(ServicesDir(), ec);
    const fs::path abs  = fs::weakly_canonical(p, ec);
    if (ec) return false;
    const std::string r = PathToUtf8(root), a = PathToUtf8(abs);
    return a.size() > r.size() && a.compare(0, r.size(), r) == 0;
}
} // namespace

void SlintApp::MarkServiceDirty() {
    if (m_ServiceLoading) return;
    SetServiceDirty(true);
}

std::string SlintApp::SerializeService(const std::string& name, bool isTemplate) const {
    pcore::ServiceSerializeOptions o;
    o.name       = name;
    o.isTemplate = isTemplate;
    o.savedAt    = NowStamp();
    o.appVersion = PROYECTHOR_VERSION_STRING;
    return m_ServiceQueue.ToJson(o);   // mismo formato "proyecthor-service" v1 de siempre
}

bool SlintApp::ApplyServiceJson(const std::string& text) {
    m_ServiceLoading = true;
    // LoadJson no toca nada si el texto no es un JSON válido; conserva las citas del pósit.
    if (!m_ServiceQueue.LoadJson(text, true)) { m_ServiceLoading = false; return false; }
    ResetVideoQueuePlayback();   // los índices del culto anterior ya no existen
    RefreshQueueModel();
    RefreshVideoQueueModel();
    RefreshOverlayQueueModel();
    m_ServiceLoading = false;
    return true;
}

bool SlintApp::SaveServiceFile(const std::string& rawName, const std::string& folderRel, std::string& outError) {
    std::string name = rawName;
    while (!name.empty() && std::isspace(static_cast<unsigned char>(name.back()))) name.pop_back();
    while (!name.empty() && std::isspace(static_cast<unsigned char>(name.front()))) name.erase(name.begin());
    if (name.empty()) { outError = Tr("Escribe un nombre."); return false; }
    const fs::path dir = folderRel.empty() ? ServicesDir() : ServicesDir() / Utf8ToFsPath(folderRel);
    const fs::path dst = dir / Utf8ToFsPath(SanitizeFilename(name) + ".json");
    if (!IsInsideServices(dst) || !WriteTextAtomic(dst, SerializeService(name, false))) {
        outError = Tr("No se pudo escribir ") + PathToUtf8(dst);
        return false;
    }
    return true;
}

bool SlintApp::OpenServiceFile(const std::string& path, bool asTemplate) {
    const fs::path p = Utf8ToFsPath(path);
    if (!IsInsideServices(p)) return false;
    const std::string text = ReadTextFile(p);
    if (text.empty() || !ApplyServiceJson(text)) return false;
    std::string name;
    try { name = nlohmann::json::parse(text).value("name", ""); } catch (...) {}
    // Una plantilla crea un culto nuevo (sin nombre) con su contenido
    m_CurrentServiceName = asTemplate ? "" : name;
    {
        std::error_code ec2;
        const fs::path root = fs::weakly_canonical(ServicesDir(), ec2);
        const fs::path par  = fs::weakly_canonical(p.parent_path(), ec2);
        std::string rel = ec2 ? std::string() : PathToUtf8(par.lexically_relative(root));
        std::replace(rel.begin(), rel.end(), '\\', '/');
        m_CurrentServiceFolder = (rel == "." || rel.rfind("..", 0) == 0) ? std::string() : rel;
    }
    m_Main->set_current_service_name(slint::SharedString(m_CurrentServiceName));
    SetServiceDirty(asTemplate);
    return true;
}

void SlintApp::OpenServiceFolderPath(const std::string& absPath) {
    std::error_code ec;
    const fs::path root = fs::weakly_canonical(ServicesDir(), ec);
    const fs::path abs  = fs::weakly_canonical(Utf8ToFsPath(absPath), ec);
    if (ec) return;
    std::string rel = PathToUtf8(abs.lexically_relative(root));
    std::replace(rel.begin(), rel.end(), '\\', '/');
    OpenServiceFolder((rel == "." || rel.rfind("..", 0) == 0) ? std::string() : rel);
}

void SlintApp::OpenServiceFolder(const std::string& rel) {
    m_ServiceFolder = rel;
    RefreshServiceLists();
}

bool SlintApp::CreateServiceFolder(const std::string& rawName) {
    std::string name = SanitizeFilename(rawName);
    if (name.empty() || name[0] == '_' || name[0] == '.') return false;
    const fs::path dir = (m_ServiceFolder.empty() ? ServicesDir() : ServicesDir() / Utf8ToFsPath(m_ServiceFolder)) / Utf8ToFsPath(name);
    if (!IsInsideServices(dir)) return false;
    std::error_code ec;
    fs::create_directories(dir, ec);
    return !ec;
}

// Mueve una playlist (archivo) a la carpeta que se está viendo.
bool SlintApp::MoveServiceFile(const std::string& srcPath) {
    const fs::path src = Utf8ToFsPath(srcPath);
    std::error_code ec;
    if (!IsInsideServices(src) || !fs::is_regular_file(src, ec)) return false;
    const fs::path dstDir = m_ServiceFolder.empty() ? ServicesDir() : ServicesDir() / Utf8ToFsPath(m_ServiceFolder);
    fs::path dst = dstDir / src.filename();
    if (fs::equivalent(src.parent_path(), dstDir, ec)) return true;   // ya está aquí
    for (int i = 2; fs::exists(dst, ec) && i < 100; ++i)
        dst = dstDir / Utf8ToFsPath(PathToUtf8(src.stem()) + " (" + std::to_string(i) + ")" + PathToUtf8(src.extension()));
    fs::create_directories(dstDir, ec);
    fs::rename(src, dst, ec);
    if (ec) return false;
    if (m_CurrentServiceFolder.empty() == m_ServiceFolder.empty() || true) {
        // Si era la playlist abierta, Ctrl+S debe seguir guardándola en su nueva carpeta.
        // (Comparación por nombre: suficiente para el flujo normal.)
        try {
            const std::string name = nlohmann::json::parse(ReadTextFile(dst)).value("name", "");
            if (!name.empty() && name == m_CurrentServiceName) m_CurrentServiceFolder = m_ServiceFolder;
        } catch (...) {}
    }
    return true;
}

void SlintApp::RefreshServiceLists() {
    const fs::path dir = m_ServiceFolder.empty() ? ServicesDir() : ServicesDir() / Utf8ToFsPath(m_ServiceFolder);
    std::error_code ec;
    if (!m_ServiceFolder.empty() && !fs::is_directory(dir, ec)) { m_ServiceFolder.clear(); }
    const fs::path cur = m_ServiceFolder.empty() ? ServicesDir() : ServicesDir() / Utf8ToFsPath(m_ServiceFolder);

    std::vector<std::pair<std::string, ServiceFileItem>> folders;
    std::vector<std::pair<std::string, ServiceFileItem>> files;
    if (fs::is_directory(cur, ec)) {
        for (const auto& e : fs::directory_iterator(cur, ec)) {
            const std::string stem = PathToUtf8(e.path().stem());
            const std::string fname = PathToUtf8(e.path().filename());
            if (!fname.empty() && (fname[0] == '_' || fname[0] == '.')) continue;
            ServiceFileItem it;
            it.path = slint::SharedString(PathToUtf8(e.path()));
            if (e.is_directory(ec)) {
                it.is_folder = true;
                it.name = slint::SharedString(fname);
                int n = 0;
                std::error_code ec2;
                for (const auto& c : fs::directory_iterator(e.path(), ec2)) {
                    const std::string cn = PathToUtf8(c.path().filename());
                    if (!cn.empty() && cn[0] != '_' && cn[0] != '.') ++n;
                }
                it.count = n;
                folders.emplace_back(fname, std::move(it));
            } else if (e.is_regular_file(ec) && HasExtension(e.path(), { ".json" })) {
                std::string name = stem, date;
                int count = 0;
                try {
                    auto j = nlohmann::json::parse(ReadTextFile(e.path()));
                    name  = j.value("name", stem);
                    date  = j.value("savedAt", "");
                    for (const char* k : { "queue", "videoQueue", "overlayQueue" })
                        if (j.contains(k) && j[k].is_array()) count += static_cast<int>(j[k].size());
                } catch (...) {}
                it.name  = slint::SharedString(name);
                it.date  = slint::SharedString(date);
                it.count = count;
                it.is_folder = false;
                // Más recientes primero (fecha de modificación del archivo)
                const auto mt = fs::last_write_time(e.path(), ec).time_since_epoch().count();
                char key[32];
                std::snprintf(key, sizeof(key), "%020lld", static_cast<long long>(mt));
                files.emplace_back(key, std::move(it));
            }
        }
    }
    std::sort(folders.begin(), folders.end(), [](const auto& a, const auto& b) { return a.first < b.first; });
    std::sort(files.begin(), files.end(), [](const auto& a, const auto& b) { return a.first > b.first; });
    auto m = std::make_shared<slint::VectorModel<ServiceFileItem>>();
    for (auto& r : folders) m->push_back(std::move(r.second));
    for (auto& r : files)   m->push_back(std::move(r.second));
    m_Main->set_saved_services(m);
    m_Main->set_service_folder_label(slint::SharedString(m_ServiceFolder));
}

bool SlintApp::DeleteServiceFile(const std::string& path) {
    const fs::path p = Utf8ToFsPath(path);
    std::error_code ec;
    if (!IsInsideServices(p)) return false;
    if (fs::is_directory(p, ec)) return fs::remove_all(p, ec) > 0 && !ec;
    return fs::remove(p, ec);
}

void SlintApp::SaveServiceAutosave() {
    nlohmann::json j;
    try { j = nlohmann::json::parse(SerializeService(m_CurrentServiceName, false)); } catch (...) { return; }
    j["dirty"] = m_ServiceQueue.Dirty();
    WriteTextAtomic(ServicesDir() / "_actual.json", j.dump(2, ' ', false, nlohmann::json::error_handler_t::replace));
}

void SlintApp::LoadServiceAutosave() {
    const std::string text = ReadTextFile(ServicesDir() / "_actual.json");
    if (text.empty() || !ApplyServiceJson(text)) return;
    try {
        auto j = nlohmann::json::parse(text);
        m_CurrentServiceName = j.value("name", "");
        m_Main->set_current_service_name(slint::SharedString(m_CurrentServiceName));
        SetServiceDirty(j.value("dirty", false));
    } catch (...) {}
}

// ── Song Playlists (persisted in assets/playlists/song_playlists.json) ───────
void SlintApp::LoadSongPlaylists() {
    m_SongPlaylists.clear();
    fs::path plFile = Utf8ToFsPath(ProyecThor::GetAssetsPath()) / "playlists" / "song_playlists.json";
    std::ifstream f(plFile);
    if (!f.is_open()) {
        RefreshSongPlaylistsModel();
        return;
    }
    try {
        nlohmann::json j;
        f >> j;
        if (j.is_array()) {
            for (const auto& jp : j) {
                SongPlaylist pl;
                pl.name = jp.value("name", "");
                if (jp.contains("songs") && jp["songs"].is_array()) {
                    for (const auto& sp : jp["songs"]) {
                        if (sp.is_string()) pl.songPaths.push_back(sp.get<std::string>());
                    }
                }
                if (!pl.name.empty()) m_SongPlaylists.push_back(std::move(pl));
            }
        }
    } catch (...) {}
    RefreshSongPlaylistsModel();
}

void SlintApp::SaveSongPlaylists() {
    try {
        fs::path dir = Utf8ToFsPath(ProyecThor::GetAssetsPath()) / "playlists";
        std::error_code ec;
        fs::create_directories(dir, ec);
        nlohmann::json arr = nlohmann::json::array();
        for (const auto& pl : m_SongPlaylists) {
            arr.push_back({ {"name", pl.name}, {"songs", pl.songPaths} });
        }
        WriteTextAtomic(dir / "song_playlists.json", arr.dump(2, ' ', false, nlohmann::json::error_handler_t::replace));
    } catch (...) {}
}

void SlintApp::CreateSongPlaylist(const std::string& rawName) {
    std::string clean = rawName;
    while (!clean.empty() && clean.front() == ' ') clean.erase(clean.begin());
    while (!clean.empty() && clean.back() == ' ')  clean.pop_back();
    if (clean.empty()) return;

    SongPlaylist pl;
    pl.name = clean;
    m_SongPlaylists.push_back(std::move(pl));
    m_ActiveSongPlaylistIdx = static_cast<int>(m_SongPlaylists.size()) - 1;
    const bool wasFiltering = m_PlaylistFilterActive;
    m_PlaylistFilterActive  = false;
    m_Main->set_active_song_playlist_idx(m_ActiveSongPlaylistIdx);
    m_Main->set_playlist_filter_active(false);
    RefreshSongPlaylistsModel();
    // Con el filtro de playlist activo la lista mostraba otra playlist: refrescar.
    if (wasFiltering && m_ActiveTab == 0) RefreshLibraryModel();
    SaveSongPlaylists();
    ShowToast(Tr("Playlist creada: ") + clean, 1, 1800);
}

void SlintApp::SelectSongPlaylist(int idx) {
    if (idx < 0 || idx >= static_cast<int>(m_SongPlaylists.size())) {
        m_ActiveSongPlaylistIdx = -1;
        m_PlaylistFilterActive  = false;
        m_Main->set_active_song_playlist_idx(-1);
        m_Main->set_playlist_filter_active(false);
        m_Main->set_active_playlist_song_count(0);
        RefreshLibraryModel();
        return;
    }
    m_ActiveSongPlaylistIdx = idx;
    m_Main->set_active_song_playlist_idx(idx);
    m_Main->set_active_playlist_song_count(static_cast<int>(m_SongPlaylists[idx].songPaths.size()));
    if (m_PlaylistFilterActive) {
        RefreshLibraryModel();
    }
}

void SlintApp::TogglePlaylistFilter() {
    if (m_ActiveSongPlaylistIdx < 0 || m_ActiveSongPlaylistIdx >= static_cast<int>(m_SongPlaylists.size())) {
        m_PlaylistFilterActive = false;
        m_Main->set_playlist_filter_active(false);
        return;
    }
    m_PlaylistFilterActive = !m_PlaylistFilterActive;
    m_Main->set_playlist_filter_active(m_PlaylistFilterActive);
    RefreshLibraryModel();
}

void SlintApp::AddSelectedSongToPlaylist() {
    if (m_ActiveTab != 0) return;
    if (m_ActiveSongPlaylistIdx < 0 || m_ActiveSongPlaylistIdx >= static_cast<int>(m_SongPlaylists.size())) return;
    int fIdx = m_Main->get_selected_library_index();
    if (fIdx < 0 || fIdx >= static_cast<int>(m_FilteredIndices.size())) return;

    const auto& entry = m_AllEntries[m_FilteredIndices[fIdx]];
    auto& pl = m_SongPlaylists[m_ActiveSongPlaylistIdx];
    auto& paths = pl.songPaths;
    if (std::find(paths.begin(), paths.end(), entry.path) == paths.end()) {
        paths.push_back(entry.path);
        m_Main->set_active_playlist_song_count(static_cast<int>(paths.size()));
        SaveSongPlaylists();
        if (m_PlaylistFilterActive) RefreshLibraryModel();
        ShowToast(Tr("Añadida a «") + pl.name + "»: " + entry.title, 1, 1800);
    } else {
        ShowToast(Tr("Ya está en «") + pl.name + "»: " + entry.title, 0, 1800);
    }
}

void SlintApp::SendActivePlaylistToQueue() {
    if (m_ActiveSongPlaylistIdx < 0 || m_ActiveSongPlaylistIdx >= static_cast<int>(m_SongPlaylists.size())) return;
    const auto& pl = m_SongPlaylists[m_ActiveSongPlaylistIdx];
    // Título real de la canción (metadatos), no el nombre del archivo.
    const std::vector<MediaEntry>* songs = nullptr;
    if (auto it = m_CachedTabEntries.find(0); it != m_CachedTabEntries.end()) songs = &it->second;
    else if (m_ActiveTab == 0) songs = &m_AllEntries;
    for (const auto& sp : pl.songPaths) {
        pcore::QueueItem q = NewLibraryQueueItem(0);
        q.path  = sp;
        q.kind  = "PLAYLIST";
        if (songs) {
            for (const auto& e : *songs) if (e.path == sp) { q.title = e.title; break; }
        }
        if (q.title.empty()) { std::string a; ReadSongMeta(sp, q.title, a); }
        m_ServiceQueue.Add(std::move(q));
    }
    m_Main->set_queue_category(0);
    RefreshQueueModel();
    ShowToast(std::to_string(pl.songPaths.size()) + Tr(" canción(es) de «") + pl.name + Tr("» añadidas a la cola"), 1, 2000);
}

void SlintApp::DeleteSongPlaylist(int idx) {
    if (idx < 0 || idx >= static_cast<int>(m_SongPlaylists.size())) return;
    m_SongPlaylists.erase(m_SongPlaylists.begin() + idx);
    m_ActiveSongPlaylistIdx = -1;
    m_PlaylistFilterActive  = false;
    m_Main->set_active_song_playlist_idx(-1);
    m_Main->set_playlist_filter_active(false);
    m_Main->set_active_playlist_song_count(0);
    RefreshSongPlaylistsModel();
    RefreshLibraryModel();
    SaveSongPlaylists();
}

void SlintApp::RefreshSongPlaylistsModel() {
    m_SongPlaylistNamesModel->clear();
    for (const auto& pl : m_SongPlaylists) {
        m_SongPlaylistNamesModel->push_back(slint::SharedString(pl.name));
    }
    if (m_ActiveSongPlaylistIdx >= 0 && m_ActiveSongPlaylistIdx < static_cast<int>(m_SongPlaylists.size())) {
        m_Main->set_active_playlist_song_count(static_cast<int>(m_SongPlaylists[m_ActiveSongPlaylistIdx].songPaths.size()));
    } else {
        m_Main->set_active_playlist_song_count(0);
    }
}

// ── Overlay Queue (Category 2 in Service Queue) ──────────────────────────────
void SlintApp::AddSelectedOverlayToQueue() {
    if (!m_HasSelectedPreviewEntry || !m_SelectedPreviewEntry.isOverlay) return;
    if (const auto* ex = FindQueueItemByPath(m_ServiceQueue, pcore::QueueCategory::Overlays, m_SelectedPreviewEntry.path)) {
        ShowToast(Tr("Ya está en la cola de overlays: ") + ex->title, 0, 1800);
        return;
    }
    ShowToast(Tr("Añadido a la cola de overlays: ") + m_SelectedPreviewEntry.title, 1, 1800);
    AddOverlayQueueEntry(m_SelectedPreviewEntry.title, m_SelectedPreviewEntry.path, false);
    m_Main->set_queue_category(2);
    RefreshOverlayQueueModel();
}

void SlintApp::ToggleOverlayQueueItem(int index) {
    const pcore::QueueItem* oq = m_ServiceQueue.At(OverlayGlobal(index));
    if (!oq) return;
    const pcore::QueueItem o = *oq;
    if (o.isCustom) {
        for (const auto& cov : m_CustomOverlays) {
            if (cov.path == o.path) {
                ApplyOverlayConfigToTargets(cov);
                return;
            }
        }
        return;
    }
    int refScr = (InspectedScreenIdx() >= 0 && InspectedScreenIdx() < static_cast<int>(m_Screens.size())) ? InspectedScreenIdx() : 0;
    if (m_Screens[refScr].overlayPath == o.path && m_Screens[refScr].hasOverlayImage) {
        for (int i = 0; i < static_cast<int>(m_Screens.size()); ++i) {
            if (!IsScreenTargeted(i)) continue;
            RemoveLayerOnScreen(i, "overlay");
        }
        RefreshOverlayQueueModel();
        RefreshOverlayLayers();
        SyncScreenOutputs();
        return;
    }
    m_ActiveOverlayPath = o.path;
    auto img = slint::Image::load_from_path(slint::SharedString(o.path));
    slint::Image thumb;
    bool hasThumb = LoadOrCreateThumbnail(o.path, false, thumb);
    for (int i = 0; i < static_cast<int>(m_Screens.size()); ++i) {
        if (!IsScreenTargeted(i)) continue;
        m_Screens[i].overlayName     = o.title;
        m_Screens[i].overlayPath     = o.path;
        m_Screens[i].hasOverlayImage = true;
        m_Screens[i].overlayImage    = img;
        m_Screens[i].hasOverlayThumb = hasThumb;
        if (hasThumb) m_Screens[i].overlayThumb = thumb;
    }
    RefreshOverlayQueueModel();
    RefreshOverlayLayers();
    SyncScreenOutputs();
}

void SlintApp::RefreshOverlayQueueModel() {
    MarkServiceDirty();
    m_OverlayQueueModel->clear();
    int refScr = (InspectedScreenIdx() >= 0 && InspectedScreenIdx() < static_cast<int>(m_Screens.size())) ? InspectedScreenIdx() : 0;
    const bool hasImgLive = !m_Screens.empty() && m_Screens[refScr].hasOverlayImage;
    const std::string activeImgPath = !m_Screens.empty() ? m_Screens[refScr].overlayPath : m_ActiveOverlayPath;
    const bool hasCovLive = !m_Screens.empty() && m_Screens[refScr].hasCustomOverlay;
    const std::string activeCovPath = hasCovLive ? m_Screens[refScr].customOverlay.path : "";
    for (const auto& o : m_ServiceQueue.items()) {
        if (o.category != pcore::QueueCategory::Overlays) continue;
        QueueItem item;
        item.title = slint::SharedString(o.title);
        bool isOn = o.isCustom ? (hasCovLive && activeCovPath == o.path)
                               : (hasImgLive && activeImgPath == o.path);
        item.kind  = slint::SharedString(isOn ? "• ON" : (o.isCustom ? "TIEMPO" : "PNG"));
        item.current = isOn;
        m_OverlayQueueModel->push_back(item);
    }
}

// ── Hover Video Preview (dedicated silent low-res libmpv instance) ───────────
void SlintApp::StartHoverVideoPreview(const std::string& path) {
    if (path.empty()) {
        StopHoverVideoPreview();
        return;
    }
    if (m_HoverVideoActive && m_HoverVideoPath == path) return;
    // Clear previous cached hover frame immediately so the new item never flashes the old thumbnail
    m_Main->set_has_hover_video_frame(false);
    m_Main->set_hover_video_frame(slint::Image());
    m_HoverVideoPath   = path;
    m_HoverVideoActive = true;
    RequestFastTick();
    m_HoverPlayer.Play(path, true, true);
}

void SlintApp::StopHoverVideoPreview() {
    m_HoverDelayTimer.stop();
    if (m_HoverVideoActive) {
        m_HoverPlayer.Stop();
        m_HoverVideoActive = false;
        m_HoverVideoPath.clear();
    }
    m_Main->set_has_hover_video_frame(false);
    m_Main->set_hover_video_frame(slint::Image());
}

// ── Scene Pads ───────────────────────────────────────────────────────────────
void SlintApp::SaveToPad(int index) {
    if (index < 0 || index >= 8) return;
    auto& p = m_Pads[index];
    p.assigned     = true;
    p.text         = std::string(m_Main->get_live_text());
    p.ref          = std::string(m_Main->get_live_ref());
    p.bgPath       = m_CurrentBgPath;
    p.bgIsImage    = m_HasStaticImage;
    p.bgIsVideo    = m_HasVideoBg;
    p.textSize     = m_Main->get_text_size();
    p.textAlign    = m_Main->get_text_align();
    p.textValign   = m_Main->get_text_valign();
    p.textColorIdx = m_Main->get_text_color_idx();

    if (!p.ref.empty()) {
        p.name = "Pad " + std::to_string(index + 1) + " • " + TruncateUtf8(p.ref, 14);
    } else if (!p.bgPath.empty()) {
        p.name = "Pad " + std::to_string(index + 1) + " • " + TruncateUtf8(PathToUtf8(Utf8ToFsPath(p.bgPath).stem()), 14);
    } else {
        p.name = "Pad " + std::to_string(index + 1) + Tr(" • Escena");
    }

    RefreshPadsModel();
    SavePersistedState();
}

void SlintApp::TriggerPad(int index) {
    if (index < 0 || index >= 8 || !m_Pads[index].assigned) return;
    const auto& p = m_Pads[index];

    m_Main->set_text_size(p.textSize);
    m_Main->set_text_align(p.textAlign);
    m_Main->set_text_valign(p.textValign);
    SelectTextColor(p.textColorIdx);

    if (!m_Screens.empty()) {
        // Ajuste manual del estilo de Público desde el pad: queda como personalizado (sin estilo guardado).
        auto& pubSt = StyleOfMut(0);
        pubSt.textSize   = p.textSize;
        pubSt.textAlign  = p.textAlign;
        pubSt.textValign = p.textValign;
        pubSt.colorR     = static_cast<uint8_t>(std::clamp(m_Main->get_text_color_r(), 0.0f, 255.0f));
        pubSt.colorG     = static_cast<uint8_t>(std::clamp(m_Main->get_text_color_g(), 0.0f, 255.0f));
        pubSt.colorB     = static_cast<uint8_t>(std::clamp(m_Main->get_text_color_b(), 0.0f, 255.0f));
        m_Registry.find(ScreenIdAt(0))->styleName.clear();
        SetScreenLiveText(m_Screens[0], p.text, p.ref, false);
    }
    if (m_Screens.size() > 2) {
        SetScreenLiveText(m_Screens[2], p.text, p.ref, false);
    }
    SyncScreenOutputs();

    if (!p.bgPath.empty()) {
        m_CurrentBgPath = p.bgPath;
        m_Main->set_live_bg_name(slint::SharedString(PathToUtf8(Utf8ToFsPath(p.bgPath).stem())));
        if (p.bgIsImage) {
            m_Player.Stop();
            m_HasVideoBg = false;
            m_HasStaticImage = true;
            slint::Image img;
            RenderScaledStaticImage(p.bgPath, img);
            m_Main->set_live_preview_image(img);
            m_Main->set_has_live_preview_image(true);
            m_Projector->set_bg_image(img);
            m_Projector->set_has_bg_image(true);
            if (IsLanRunning()) UpdateLanStaticFrame(img);
        } else {
            m_HasStaticImage = false;
            m_HasVideoBg = p.bgIsVideo;
            m_Player.Play(p.bgPath, true, true);
        }
    }
}

void SlintApp::RefreshPadsModel() {
    m_PadsModel->clear();
    for (int i = 0; i < 8; ++i) {
        PadItem item;
        item.name     = slint::SharedString(m_Pads[i].name);
        item.assigned = m_Pads[i].assigned;
        if (m_Pads[i].assigned) {
            std::string sum;
            if (!m_Pads[i].text.empty()) {
                sum = TruncateUtf8(m_Pads[i].text, 60);
            } else if (!m_Pads[i].bgPath.empty()) {
                sum = Tr("Fondo: ") + PathToUtf8(Utf8ToFsPath(m_Pads[i].bgPath).filename());
            } else {
                sum = Tr("Solo estilo guardado");
            }
            item.summary = slint::SharedString(sum);
        } else {
            item.summary = "";
        }
        m_PadsModel->push_back(item);
    }
}

// ── Persistence (settings_slint.json) ────────────────────────────────────────
// Estilos por pantalla. Se escriben DOS representaciones:
//  · "screenStyles": formato histórico (array por posición con assignedStyleIdx/useOwnStyle). Lo siguen
//    leyendo las versiones anteriores y es el que se migra si no existe "screenRegistry".
//  · "screenRegistry": ScreenRegistry::toJson() (ids estables, styleName, nextRoomId). Es la fuente
//    autoritativa cuando está presente.
void SlintApp::SaveScreenStylesToJson(nlohmann::json& j) const {
    proyecthor::core::saveScreenRegistry(m_Registry, m_StyleStore, j);
}

void SlintApp::LoadScreenStylesFromJson(const nlohmann::json& j) {
    // estilo global ya cargado en la UI: base de las pantallas del formato histórico
    proyecthor::core::loadScreenRegistry(j, m_StyleStore, CaptureCurrentStyleFromUI(""), m_Registry);
    SyncScreensToRegistry();
}

void SlintApp::LoadPersistedState() {
    fs::path path = fs::path(ProyecThor::GetAppDataRoot()) / "settings_slint.json";
    std::ifstream f(path);
    if (!f.is_open()) {
        // Primer arranque sin settings guardados: en hardware modesto (<=2
        // núcleos o <=8 GB de RAM, p. ej. Pentium Gold + GT 710) activar el
        // modo rendimiento y 30 FPS por defecto para que la experiencia salga
        // fluida de entrada. El usuario puede cambiarlo después y se persiste.
        if (IsLowEndHardware()) {
            ApplyLowSpecPreset();
        }
        // Primer arranque real (no existe settings_slint.json): bienvenida +
        // configuración básica. Se persiste al terminar u omitir.
        m_Main->set_welcome_open(true);
        return;
    }

    try {
        nlohmann::json j;
        f >> j;
        m_Main->set_text_size(j.value("textSize", 60.0f));
        m_Main->set_text_align(j.value("textAlign", 1));
        m_Main->set_text_valign(j.value("textValign", 1));
        m_Main->set_text_shadow(j.value("textShadow", true));
        m_Main->set_text_outline(j.value("textOutline", false));
        m_Main->set_text_glow(j.value("textGlow", false));
        m_Main->set_text_uppercase(j.value("textUppercase", false));
        m_Main->set_text_margin_h(j.value("textMarginH", 64.0f));
        int savedFamIdx = j.value("fontFamIdx", 0);
        std::string savedFontName = j.value("fontName", std::string(""));
        if (savedFontName.empty() && savedFamIdx > 0) savedFontName = ResolveFontPreset(savedFamIdx);
        m_Main->set_font_family_idx(savedFamIdx);
        m_Main->set_font_family_name(slint::SharedString(savedFontName));
        std::string savedIdxFont = j.value("indexFontName", std::string(""));
        m_Main->set_index_font_family_name(slint::SharedString(savedIdxFont));
        m_Main->set_font_weight_idx(j.value("fontWtIdx", 1));
        m_Main->set_transition_type(j.value("transitionType", 1));
        m_Main->set_transition_duration_ms(j.value("transitionMs", 350.0f));
        m_Main->set_tiles_enabled(j.value("tilesEnabled", false));
        m_Main->set_tiles_layout(j.value("tilesLayout", 0));
        m_Main->set_text_box_bg(j.value("textBoxBg", false));

        if (j.contains("savedStyles") && j["savedStyles"].is_array()) {
            m_StyleStore.fromJson(j["savedStyles"]);
        }
        int colIdx = j.value("textColorIdx", 0);
        m_Main->set_text_color_idx(colIdx);
        m_Main->set_text_color(TextColorFromIndex(colIdx));

        LoadScreenStylesFromJson(j);
        m_StyleTargetMode = std::clamp(j.value("styleTargetMode", 0), 0, static_cast<int>(m_Screens.size()));
        m_Main->set_style_target_mode(m_StyleTargetMode);
        m_Main->set_style_target_label(slint::SharedString(GetStyleTargetShortLabel(m_StyleTargetMode)));
        m_Main->set_fullscreen_output(j.value("fullscreen", true));
        m_Main->set_stage_fullscreen(j.value("stageFullscreen", false));
        // Pantallas físicas elegidas para Público y Stage Display.
        // Solo se fija una selección manual cuando el usuario eligió explícitamente
        // un monitor; por defecto Público usa siempre la pantalla secundaria.
        m_ProjectionMonitorUserChosen = j.value("projectionMonitorUserChosen", false);
        m_ProjectionMonitorIdx        = j.value("projectionMonitorIdx", -1);
        m_ProjectionMonitorName       = j.value("projectionMonitorName", std::string(""));
        m_StageMonitorUserChosen      = j.value("stageMonitorUserChosen", false);
        m_StageMonitorIdx             = j.value("stageMonitorIdx", -1);
        m_StageMonitorName            = j.value("stageMonitorName", std::string(""));
        m_Main->set_fsr_enabled(j.value("fsr", true));
        m_BgScaleMode = std::clamp(j.value("bgScaleMode", 0), 0, 2);
        m_OutputResPreset = std::clamp(j.value("outputResPreset", 1), 0, 4);
        m_Main->set_bg_scale_mode(m_BgScaleMode);
        m_Main->set_output_res_preset(m_OutputResPreset);
        m_Projector->set_bg_scale_mode(m_BgScaleMode);
        m_Player.SetScaleMode(m_BgScaleMode);
        m_Main->set_slide_columns(std::clamp(j.value("slideColumns", 3), 1, 4));
        m_Main->set_slide_card_size(std::clamp(j.value("slideCardSize", 1), 0, 2));
        bool defaultPerf = IsLowEndHardware();
        bool perf = j.value("performanceMode", defaultPerf);
        m_Main->set_performance_mode(perf);
        m_Main->set_perf_reduce_motion(perf);
        m_HoverPlayer.SetRenderSize(perf ? 256 : 320, perf ? 144 : 180);

        // Vista previa del operador (ahorro de energía). En hardware de gama
        // baja arrancamos con la vista previa limitada a 15 FPS por defecto:
        // suficiente para operar, deja CPU/GPU para la salida pública.
        m_Main->set_preview_enabled(j.value("previewEnabled", true));
        m_Main->set_live_pinned(true);  // la Vista en vivo siempre va fija (aloja los controles en vivo)
        m_Main->set_queue_auto_advance(j.value("queueAutoAdvance", true));
        m_Main->set_queue_image_secs(std::clamp(j.value("queueImageSecs", 10), 2, 300));
        SyncQueueSettingsFromUi();
        m_Main->set_alert_anim_mode(std::clamp(j.value("alertAnimMode", 1), 0, 3));
        m_Main->set_alert_position(std::clamp(j.value("alertPosition", 0), 0, 1));
        m_Main->set_alert_theme(std::clamp(j.value("alertTheme", 0), 0, 3));
        if (j.contains("shortcuts") && j["shortcuts"].is_object()) {
            std::map<std::string, std::string> ov;
            for (auto it = j["shortcuts"].begin(); it != j["shortcuts"].end(); ++it)
                if (it.value().is_string()) ov[it.key()] = it.value().get<std::string>();
            m_Shortcuts.ApplyOverrides(ov);
        }
        m_Main->set_preview_max_fps(j.value("previewMaxFps", defaultPerf ? 15 : 0));
        m_Main->set_prioritize_output(j.value("prioritizeOutput", false));
        // Si se cerró la app a mitad de la bienvenida, vuelve a mostrarse.
        m_Main->set_welcome_open(j.value("welcomePending", false));

        // Idioma de la interfaz (i18n). Por defecto español.
        ApplyUiLanguage(j.value("uiLanguage", std::string("es")));

        // Novedades: solo si ya había configuración y la versión guardada difiere.
        m_LastSeenVersion = j.value("lastSeenVersion", std::string(""));
        m_WhatsNewPending = (m_LastSeenVersion != PROYECTHOR_VERSION_STRING);
        // Limpieza de letras (editor de canciones / importar .txt).
        m_SongClean.removeParens        = j.value("songCleanParens", true);
        m_SongClean.removeBrackets      = j.value("songCleanBrackets", false);
        m_SongClean.removeSectionLabels = j.value("songCleanLabels", false);
        m_SongClean.removeMarks         = j.value("songCleanMarks", true);
        m_SongClean.removeBullets       = j.value("songCleanBullets", true);
        m_SongClean.linesPerSlide       = std::clamp(j.value("songCleanLinesPerSlide", 0), 0, 4);
        m_SongCleanOnImport             = j.value("songCleanOnImport", true);
        m_Main->set_search_online(j.value("songSearchOnline", false));
        SyncSongCleanToUi();

        m_GpuHwdecMode      = std::clamp(j.value("gpuHwdecMode", 0), 0, 4);
        m_NvencEnabled      = j.value("nvencEnabled", false);
        int defaultUpscaler = defaultPerf ? 0 : (j.value("fsr", true) ? 2 : 0);
        m_UpscalerMode      = std::clamp(j.value("upscalerMode", defaultUpscaler), 0, 4);
        m_UpscalerSharpness = std::clamp(j.value("upscalerSharpness", 0.55f), 0.0f, 1.0f);
        m_SmoothMotion60    = j.value("smoothMotion60", false);
        m_Main->set_gpu_hwdec_mode(m_GpuHwdecMode);
        m_Main->set_nvenc_enabled(m_NvencEnabled);
        m_Main->set_upscaler_mode(m_UpscalerMode);
        m_Main->set_upscaler_sharpness(m_UpscalerSharpness * 100.0f);
        m_Main->set_smooth_motion_60(m_SmoothMotion60);
        m_Main->set_fsr_enabled(m_UpscalerMode > 0);

        int savedFps = j.value("targetFps", defaultPerf ? 30 : 60);
        if (savedFps != 30 && savedFps != 60 && savedFps != 120) savedFps = 60;
        m_TargetFps = savedFps;
        m_Main->set_target_fps(m_TargetFps);
        m_Player.SetMaxFps(m_TargetFps);
        StartTickTimer(true);
        UpdatePlayerRenderSize();
        m_ActiveThemeIdx = j.value("themeIdx", 0);
        m_EnableGlassTranslucency = j.value("enableGlassTranslucency", true);
        m_EnableGlassSheen        = j.value("enableGlassSheen", true);
        m_EnableAmbientBg         = j.value("enableAmbientBg", true);
        m_EnableMusicLights       = j.value("musicAmbientLights", false);
        m_Main->set_music_ambient_lights(m_EnableMusicLights);
        m_PanelLayout = std::clamp(j.value("panelLayout", 0), 0, 2);
        m_Main->set_panel_layout(m_PanelLayout);
        m_Main->set_panel_layout_applied(m_PanelLayout);
        // Orden y anchos guardados de los paneles (tras el preset, que reasigna el orden).
        if (j.contains("panelPos") && j["panelPos"].is_array() && j["panelPos"].size() == 4) {
            int pp[4]; bool ok = true; unsigned seen = 0;
            for (int k = 0; k < 4; ++k) {
                pp[k] = j["panelPos"][k].is_number_integer() ? j["panelPos"][k].get<int>() : -1;
                if (pp[k] < 0 || pp[k] > 3 || (seen & (1u << pp[k]))) { ok = false; break; }
                seen |= 1u << pp[k];
            }
            if (ok) {
                m_Main->set_pos_lib(pp[0]);     m_Main->set_pos_center(pp[1]);
                m_Main->set_pos_content(pp[2]); m_Main->set_pos_preview(pp[3]);
            }
        }
        m_Main->set_w_lib(std::clamp(j.value("panelWLib", 306.f), 200.f, 520.f));
        m_Main->set_w_content(std::clamp(j.value("panelWContent", 320.f), 220.f, 640.f));
        m_Main->set_w_preview(std::clamp(j.value("panelWPreview", 364.f), 364.f, 640.f));
        m_Main->set_enable_glass_translucency(m_EnableGlassTranslucency);
        m_Main->set_enable_glass_sheen(m_EnableGlassSheen);
        m_Main->set_enable_ambient_bg(m_EnableAmbientBg);
        m_EnableAnimations = j.value("enableAnimations", true);
        m_BibleNoteText    = j.value("bibleNoteText", std::string());
        m_Main->set_reader_paper(std::clamp(j.value("readerPaper", 0), 0, 3));
        m_Main->set_reader_font(std::clamp(j.value("readerFont", 0), 0, 2));
        m_Main->set_reader_size(std::clamp(j.value("readerSize", 16.0f), 11.0f, 34.0f));
        m_Main->set_bible_grid(j.value("bibleGrid", true));
        m_Main->set_bg_grid(j.value("backgroundsGrid", false));
        m_Main->set_auto_songs_local(j.value("autoSongsLocal", true));
        m_Main->set_auto_songs_choose(j.value("autoSongsChoose", false));
        m_Main->set_auto_songs_no_parens(j.value("autoSongsNoParens", false));
        m_Main->set_auto_songs_no_slashes(j.value("autoSongsNoSlashes", false));
        m_Main->set_auto_songs_recognize(j.value("autoSongsRecognize", false));
        m_Main->set_auto_songs_detect_auto(j.value("autoSongsDetectAuto", false));
        m_Main->set_auto_songs_language(j.value("autoSongsLanguage", 0));
        m_Main->set_auto_songs_local_only(j.value("autoSongsLocalOnly", false));
        m_Main->set_tts_language(std::clamp(j.value("ttsLanguage", 0), 0, 3));
        m_Main->set_tts_voice(std::clamp(j.value("ttsVoice", 0), 0, 1));
        m_Main->set_tts_speed(std::clamp(j.value("ttsSpeed", 160.0f), 90.0f, 260.0f));
        m_Main->set_tts_pitch(std::clamp(j.value("ttsPitch", 50.0f), 0.0f, 99.0f));
        m_Main->set_bible_note_text(slint::SharedString(m_BibleNoteText));
        m_Main->set_enable_animations(m_EnableAnimations);
        m_Main->global<Theme>().set_animations(m_EnableAnimations);
        bool showTut = j.value("showTutorialOnStart", true);
        m_Main->set_show_tutorial_on_start(showTut);
        m_Main->set_tutorial_dont_show_again(!showTut);
        m_Main->set_tutorial_modal_open(showTut);
        m_MusicScanFolders.clear();
        if (j.contains("musicScanFolders") && j["musicScanFolders"].is_array()) {
            for (const auto& dirVal : j["musicScanFolders"]) {
                if (dirVal.is_string()) {
                    std::string p = dirVal.get<std::string>();
                    if (!p.empty()) m_MusicScanFolders.push_back(p);
                }
            }
        }
        m_SongScanFolders.clear();
        if (j.contains("songScanFolders") && j["songScanFolders"].is_array()) {
            for (const auto& dirVal : j["songScanFolders"]) {
                if (dirVal.is_string()) {
                    std::string p = dirVal.get<std::string>();
                    if (!p.empty()) m_SongScanFolders.push_back(p);
                }
            }
        }
        m_MediaScanFolders.clear();
        if (j.contains("mediaScanFolders") && j["mediaScanFolders"].is_array()) {
            for (const auto& dirVal : j["mediaScanFolders"]) {
                if (dirVal.is_string()) {
                    std::string p = dirVal.get<std::string>();
                    if (!p.empty()) m_MediaScanFolders.push_back(p);
                }
            }
        }
        m_BgScanFolders.clear();
        if (j.contains("bgScanFolders") && j["bgScanFolders"].is_array()) {
            for (const auto& dirVal : j["bgScanFolders"]) {
                if (dirVal.is_string()) {
                    std::string p = dirVal.get<std::string>();
                    if (!p.empty()) m_BgScanFolders.push_back(p);
                }
            }
        }
        {
            const float vol = std::clamp(j.value("musicVolume", 85.0f), 0.0f, 130.0f);
            m_Main->set_music_volume(vol);
            m_MusicPlayer.SetVolume(static_cast<int>(vol));
            m_Main->set_music_loop(j.value("musicLoop", false));
        }
        m_Main->set_music_eq_enabled(j.value("musicEqEnabled", false));
        m_Main->set_music_dynamic_eq(j.value("musicDynamicEq", false));
        m_Main->set_music_eq_preset(j.value("musicEqPreset", 0));
        m_Main->set_music_eq_60(j.value("musicEq60", 0.0f));
        m_Main->set_music_eq_230(j.value("musicEq230", 0.0f));
        m_Main->set_music_eq_910(j.value("musicEq910", 0.0f));
        m_Main->set_music_eq_3600(j.value("musicEq3600", 0.0f));
        m_Main->set_music_eq_12000(j.value("musicEq12000", 0.0f));
        m_Main->set_music_dynamic_eq_intensity(j.value("musicDynamicEqIntensity", 60.0f));
        m_Main->set_music_fx_reverb(j.value("musicFxReverb", 0.0f));
        m_Main->set_music_fx_room(j.value("musicFxRoom", 1));
        m_Main->set_music_fx_echo(j.value("musicFxEcho", 0.0f));
        m_Main->set_music_fx_wide(j.value("musicFxWide", 0.0f));
        if (m_Main->get_music_fx_reverb() > 0 || m_Main->get_music_fx_echo() > 0 || m_Main->get_music_fx_wide() > 0)
            ApplyMusicEffects();   // solo si hay algo activo: evita iniciar mpv al arrancar
        if (m_Main->get_music_dynamic_eq()) {
            m_Main->set_music_dynamic_eq_status(Tr("EQ Dinámica • Lista"));
        }
        if (const auto it = j.find("pairedPhones"); it != j.end() && it->is_array()) {
            std::vector<PairedPhone> phones;
            for (const auto& ph : *it) {
                if (!ph.is_object()) continue;
                PairedPhone phone{ ph.value("token", std::string()), ph.value("name", std::string("Celular")) };
                if (!phone.token.empty()) phones.push_back(std::move(phone));
            }
            m_MobileServer.SetPairedPhones(std::move(phones));
        }

        if (j.contains("pads") && j["pads"].is_array()) {
            for (size_t i = 0; i < std::min<size_t>(8, j["pads"].size()); ++i) {
                const auto& jp = j["pads"][i];
                m_Pads[i].assigned     = jp.value("assigned", false);
                m_Pads[i].name         = jp.value("name", "Pad " + std::to_string(i + 1));
                m_Pads[i].text         = jp.value("text", "");
                m_Pads[i].ref          = jp.value("ref", "");
                m_Pads[i].bgPath       = jp.value("bgPath", "");
                m_Pads[i].bgIsImage    = jp.value("bgIsImage", false);
                m_Pads[i].bgIsVideo    = jp.value("bgIsVideo", false);
                m_Pads[i].textSize     = jp.value("textSize", 60.0f);
                m_Pads[i].textAlign    = jp.value("textAlign", 1);
                m_Pads[i].textValign   = jp.value("textValign", 1);
                m_Pads[i].textColorIdx = jp.value("textColorIdx", 0);
            }
        }

        if (j.contains("toolbarConfig") && j["toolbarConfig"].is_object()) {
            const auto& tb = j["toolbarConfig"];
            m_ToolbarConfig.show_hub        = tb.value("hub", true);
            m_ToolbarConfig.show_songs      = tb.value("songs", true);
            m_ToolbarConfig.show_bible      = tb.value("bible", true);
            m_ToolbarConfig.show_media      = tb.value("media", true);
            m_ToolbarConfig.show_music      = tb.value("music", true);
            m_ToolbarConfig.show_docs       = tb.value("docs", true);
            m_ToolbarConfig.show_capture    = tb.value("capture", true);
            m_ToolbarConfig.show_design     = tb.value("design", true);
            m_ToolbarConfig.show_tiles      = tb.value("tiles", true);
            m_ToolbarConfig.show_network    = tb.value("network", true);
            m_ToolbarConfig.show_scan       = tb.value("scan", true);
            m_ToolbarConfig.show_help       = tb.value("help", true);
            m_ToolbarConfig.show_debug      = tb.value("debug", true);
            m_ToolbarConfig.show_kofi       = tb.value("kofi", true);
            m_ToolbarConfig.show_screens    = tb.value("screens", true);
            m_ToolbarConfig.show_scale      = tb.value("scale", true);
            m_ToolbarConfig.show_freeze     = tb.value("freeze", true);
            m_ToolbarConfig.show_stage      = tb.value("stage", true);
        }
    } catch (...) {}
}

void SlintApp::RefreshShortcutsUi(const std::string& status) {
    // Las teclas se guardan con su nombre en español; aquí solo cambia lo que se ve.
    const auto keys = [](std::string combo) {
        for (const char* name : { "Retroceso", "Intro", "Espacio", "Supr", "Inicio", "Fin", "RePág", "AvPág" }) {
            const size_t at = combo.rfind(name);
            if (at != std::string::npos && at + std::string_view(name).size() == combo.size())
                combo.replace(at, std::string::npos, Tr(name));
        }
        return combo;
    };
    auto model = std::make_shared<slint::VectorModel<ShortcutItem>>();
    for (const auto& a : proyecthor::ShortcutMap::Actions()) {
        ShortcutItem it;
        it.action       = slint::SharedString(a.id);
        it.label        = slint::SharedString(Tr(a.label));
        it.group        = slint::SharedString(Tr(a.group));
        it.keys         = slint::SharedString(keys(m_Shortcuts.DisplayFor(a.id)));
        it.default_keys = slint::SharedString(keys(proyecthor::ShortcutMap::DisplayCombo(a.defaultKeys)));
        model->push_back(it);
    }
    m_Main->set_shortcut_items(model);
    m_Main->set_shortcut_status(slint::SharedString(status));
    // Fuerza a reevaluar las etiquetas de atajo (shortcut-label es pure)
    m_Main->set_shortcuts_rev(m_Main->get_shortcuts_rev() + 1);
}

void SlintApp::SavePersistedState() {
    fs::path dir = ProyecThor::GetAppDataRoot();
    std::error_code ec;
    fs::create_directories(dir, ec);

    nlohmann::json j;
    j["textSize"]        = m_Main->get_text_size();
    j["textAlign"]       = m_Main->get_text_align();
    j["textValign"]      = m_Main->get_text_valign();
    j["textShadow"]      = m_Main->get_text_shadow();
    j["textOutline"]     = m_Main->get_text_outline();
    j["textGlow"]        = m_Main->get_text_glow();
    j["textUppercase"]   = m_Main->get_text_uppercase();
    j["textMarginH"]     = m_Main->get_text_margin_h();
    j["fontFamIdx"]      = m_Main->get_font_family_idx();
    j["fontName"]        = std::string(m_Main->get_font_family_name());
    j["indexFontName"]   = std::string(m_Main->get_index_font_family_name());
    j["fontWtIdx"]       = m_Main->get_font_weight_idx();
    j["transitionType"]  = m_Main->get_transition_type();
    j["transitionMs"]    = m_Main->get_transition_duration_ms();
    j["tilesEnabled"]    = m_Main->get_tiles_enabled();
    j["tilesLayout"]     = m_Main->get_tiles_layout();
    j["textBoxBg"]       = m_Main->get_text_box_bg();

    j["savedStyles"]     = m_StyleStore.toJson();
    j["styleTargetMode"] = m_StyleTargetMode;
    SaveScreenStylesToJson(j);
    j["textColorIdx"]    = m_Main->get_text_color_idx();
    j["fullscreen"]                  = m_Main->get_fullscreen_output();
    j["stageFullscreen"]             = m_Main->get_stage_fullscreen();
    j["projectionMonitorUserChosen"] = m_ProjectionMonitorUserChosen;
    j["projectionMonitorIdx"]        = m_ProjectionMonitorUserChosen ? m_ProjectionMonitorIdx : -1;
    j["projectionMonitorName"]       = m_ProjectionMonitorUserChosen ? m_ProjectionMonitorName : std::string("");
    j["stageMonitorUserChosen"]      = m_StageMonitorUserChosen;
    j["stageMonitorIdx"]             = m_StageMonitorUserChosen ? m_StageMonitorIdx : -1;
    j["stageMonitorName"]            = m_StageMonitorUserChosen ? m_StageMonitorName : std::string("");
    j["fsr"]             = m_Main->get_fsr_enabled();
    j["bgScaleMode"]       = m_BgScaleMode;
    j["outputResPreset"]   = m_OutputResPreset;
    j["targetFps"]         = m_TargetFps;
    j["gpuHwdecMode"]      = m_GpuHwdecMode;
    j["nvencEnabled"]      = m_NvencEnabled;
    j["upscalerMode"]      = m_UpscalerMode;
    j["upscalerSharpness"] = m_UpscalerSharpness;
    j["smoothMotion60"]    = m_SmoothMotion60;
    j["slideColumns"]      = m_Main->get_slide_columns();
    j["slideCardSize"]   = m_Main->get_slide_card_size();
    j["performanceMode"] = m_Main->get_performance_mode();
    j["previewEnabled"]    = m_Main->get_preview_enabled();
    j["livePinned"]        = m_Main->get_live_pinned();
    j["queueAutoAdvance"]  = m_ServiceQueue.AutoAdvance();
    j["queueImageSecs"]    = m_ServiceQueue.ImageSeconds();
    j["alertAnimMode"]     = m_Main->get_alert_anim_mode();
    j["alertPosition"]     = m_Main->get_alert_position();
    j["alertTheme"]        = m_Main->get_alert_theme();
    {
        nlohmann::json sc = nlohmann::json::object();
        for (const auto& [id, keys] : m_Shortcuts.Overrides()) sc[id] = keys;
        j["shortcuts"] = sc;
    }
    j["previewMaxFps"]     = m_Main->get_preview_max_fps();
    j["prioritizeOutput"]  = m_Main->get_prioritize_output();
    j["uiLanguage"]        = m_UiLanguage;
    // Mientras las novedades estén pendientes se conserva la versión anterior.
    j["lastSeenVersion"]   = m_WhatsNewPending ? m_LastSeenVersion : std::string(PROYECTHOR_VERSION_STRING);
    j["songCleanParens"]         = m_SongClean.removeParens;
    j["songCleanBrackets"]       = m_SongClean.removeBrackets;
    j["songCleanLabels"]         = m_SongClean.removeSectionLabels;
    j["songCleanMarks"]          = m_SongClean.removeMarks;
    j["songCleanBullets"]        = m_SongClean.removeBullets;
    j["songCleanLinesPerSlide"]  = m_SongClean.linesPerSlide;
    j["songCleanOnImport"]       = m_SongCleanOnImport;
    j["songSearchOnline"]        = m_Main->get_search_online();
    if (m_Main->get_welcome_open()) j["welcomePending"] = true;
    j["themeIdx"]        = m_ActiveThemeIdx;
    j["enableGlassTranslucency"] = m_EnableGlassTranslucency;
    j["enableGlassSheen"]        = m_EnableGlassSheen;
    j["enableAnimations"]        = m_EnableAnimations;
    j["bibleNoteText"]           = m_BibleNoteText;
    j["readerPaper"]             = m_Main->get_reader_paper();
    j["readerFont"]              = m_Main->get_reader_font();
    j["readerSize"]              = m_Main->get_reader_size();
    j["bibleGrid"]               = m_Main->get_bible_grid();
    j["backgroundsGrid"]         = m_Main->get_bg_grid();
    j["autoSongsLocal"]          = m_Main->get_auto_songs_local();
    j["autoSongsChoose"]         = m_Main->get_auto_songs_choose();
    j["autoSongsNoParens"]       = m_Main->get_auto_songs_no_parens();
    j["autoSongsNoSlashes"]      = m_Main->get_auto_songs_no_slashes();
    j["autoSongsRecognize"]      = m_Main->get_auto_songs_recognize();
    j["autoSongsDetectAuto"]     = m_Main->get_auto_songs_detect_auto();
    j["autoSongsLanguage"]       = m_Main->get_auto_songs_language();
    j["autoSongsLocalOnly"]      = m_Main->get_auto_songs_local_only();
    j["ttsLanguage"]             = m_Main->get_tts_language();
    j["ttsVoice"]                = m_Main->get_tts_voice();
    j["ttsSpeed"]                = m_Main->get_tts_speed();
    j["ttsPitch"]                = m_Main->get_tts_pitch();
    j["enableAmbientBg"]         = m_EnableAmbientBg;
    j["musicAmbientLights"]      = m_EnableMusicLights;
    j["panelLayout"]             = m_PanelLayout;
    j["panelPos"]                = { m_Main->get_pos_lib(), m_Main->get_pos_center(), m_Main->get_pos_content(), m_Main->get_pos_preview() };
    j["panelWLib"]               = m_Main->get_w_lib();
    j["panelWContent"]           = m_Main->get_w_content();
    j["panelWPreview"]           = m_Main->get_w_preview();
    j["musicScanFolders"] = m_MusicScanFolders;
    j["songScanFolders"]  = m_SongScanFolders;
    j["mediaScanFolders"] = m_MediaScanFolders;
    j["bgScanFolders"]    = m_BgScanFolders;
    j["musicEqEnabled"]   = m_Main->get_music_eq_enabled();
    j["musicVolume"]      = m_Main->get_music_volume();
    j["musicLoop"]        = m_Main->get_music_loop();
    j["musicDynamicEq"]   = m_Main->get_music_dynamic_eq();
    j["musicDynamicEqIntensity"] = m_Main->get_music_dynamic_eq_intensity();
    j["musicFxReverb"] = m_Main->get_music_fx_reverb();
    j["musicFxRoom"]   = m_Main->get_music_fx_room();
    j["musicFxEcho"]   = m_Main->get_music_fx_echo();
    j["musicFxWide"]   = m_Main->get_music_fx_wide();
    j["musicEqPreset"]    = m_Main->get_music_eq_preset();
    j["musicEq60"]        = m_Main->get_music_eq_60();
    j["musicEq230"]       = m_Main->get_music_eq_230();
    j["musicEq910"]       = m_Main->get_music_eq_910();
    j["musicEq3600"]      = m_Main->get_music_eq_3600();
    j["musicEq12000"]        = m_Main->get_music_eq_12000();
    j["showTutorialOnStart"] = m_Main->get_show_tutorial_on_start();
    nlohmann::json phonesArr = nlohmann::json::array();
    for (const auto& phone : m_MobileServer.GetPairedPhones()) {
        phonesArr.push_back({ {"token", phone.token}, {"name", phone.name} });
    }
    j["pairedPhones"] = phonesArr;

    nlohmann::json padsArr = nlohmann::json::array();
    for (int i = 0; i < 8; ++i) {
        padsArr.push_back({
            {"assigned", m_Pads[i].assigned},
            {"name", m_Pads[i].name},
            {"text", m_Pads[i].text},
            {"ref", m_Pads[i].ref},
            {"bgPath", m_Pads[i].bgPath},
            {"bgIsImage", m_Pads[i].bgIsImage},
            {"bgIsVideo", m_Pads[i].bgIsVideo},
            {"textSize", m_Pads[i].textSize},
            {"textAlign", m_Pads[i].textAlign},
            {"textValign", m_Pads[i].textValign},
            {"textColorIdx", m_Pads[i].textColorIdx}
        });
    }
    j["pads"] = padsArr;

    j["toolbarConfig"] = {
        {"hub",        m_ToolbarConfig.show_hub},
        {"songs",      m_ToolbarConfig.show_songs},
        {"bible",      m_ToolbarConfig.show_bible},
        {"media",      m_ToolbarConfig.show_media},
        {"music",      m_ToolbarConfig.show_music},
        {"docs",       m_ToolbarConfig.show_docs},
        {"capture",    m_ToolbarConfig.show_capture},
        {"design",     m_ToolbarConfig.show_design},
        {"tiles",      m_ToolbarConfig.show_tiles},
        {"network",    m_ToolbarConfig.show_network},
        {"scan",       m_ToolbarConfig.show_scan},
        {"help",       m_ToolbarConfig.show_help},
        {"debug",      m_ToolbarConfig.show_debug},
        {"kofi",       m_ToolbarConfig.show_kofi},
        {"screens",    m_ToolbarConfig.show_screens},
        {"scale",      m_ToolbarConfig.show_scale},
        {"freeze",     m_ToolbarConfig.show_freeze},
        {"stage",      m_ToolbarConfig.show_stage}
    };

    // Escritura atómica: un cierre a mitad de guardado no deja el JSON truncado.
    try {
        WriteTextAtomic(dir / "settings_slint.json",
                        j.dump(2, ' ', false, nlohmann::json::error_handler_t::replace));
    } catch (...) {}
}

void SlintApp::StartTickTimer(bool fast) {
    int tickMs = 100; // reposo: nada animado ni reproduciéndose
    if (fast) tickMs = (m_TargetFps >= 120) ? 8 : (m_TargetFps >= 60 ? 16 : 33);
    m_TickFast = fast;
    m_TickSwitchPending = false;
    m_TickTimer = std::make_unique<slint::Timer>(
        std::chrono::milliseconds(tickMs),
        [this]() { OnTick(); }
    );
}

// Conservador: ante la duda, "ocupado" (frecuencia objetivo).
bool SlintApp::IsTickBusy() const {
    if (m_HasVideoBg || m_Player.IsPlaying() || m_VideoQueuePlaying) return true;
    if (m_HoverVideoActive) return true;
    if (m_MusicPlayer.IsPlaying() || !m_WaveIdleSettled) return true;
    if (m_HasActivePublicAlert) return true;
    if (IsLanRunning() && m_LanServer && m_LanServer->HasRecentFrameDemand()) return true;
    if (m_OverlayEditorOpen) return true;
    if (m_ActiveTab == 12 || m_ActiveTab == 15) return true; // depuración (FPS) / editor de overlays
    auto hasClock = [](const CustomOverlayConfig& ov) {
        if (ov.showClock || ov.timerRunning) return true;
        for (const auto& e : ov.elements) if (e.type == 2) return true;
        return false;
    };
    for (const auto& sc : m_Screens) {
        if (sc.hasCustomOverlay && hasClock(sc.customOverlay)) return true;
    }
    for (const auto& cov : m_CustomOverlays) {
        if (cov.timerRunning) return true;
    }
    return false;
}

// Cambia el intervalo fuera del callback del propio timer (no se puede destruir
// un slint::Timer mientras ejecuta su callback).
void SlintApp::ScheduleTickModeSwitch(bool fast) {
    if (m_TickSwitchPending) return;
    m_TickSwitchPending = true;
    auto alive = m_AppAliveFlag;
    slint::Timer::single_shot(std::chrono::milliseconds(0), [this, alive, fast]() {
        if (!alive || !alive->load(std::memory_order_acquire)) return;
        const auto now = std::chrono::steady_clock::now();
        if (fast) {
            m_TickLastBusy = now;
        } else if (now - m_TickLastBusy < std::chrono::seconds(1) || IsTickBusy()) {
            m_TickSwitchPending = false;   // algo se activó entretanto: seguir rápido
            return;
        }
        if (fast == m_TickFast) { m_TickSwitchPending = false; return; }
        StartTickTimer(fast);
    });
}

void SlintApp::RequestFastTick() {
    m_TickLastBusy = std::chrono::steady_clock::now();
    if (!m_TickFast) ScheduleTickModeSwitch(true);
}

void SlintApp::OnTick() {
    ++m_PerfTickFrames;
    const auto tickNow = std::chrono::steady_clock::now();

    // La salida puede cambiar de tamaño (pantalla completa, otro monitor): revisar ~2 veces/s
    // (en tiempo real: el intervalo del tick es adaptativo).
    if (tickNow - m_TickLastGeometry >= std::chrono::milliseconds(500)) {
        m_TickLastGeometry = tickNow;
        UpdateLiveOutputGeometry();
    }

    // 1. Drain any pending video frame if event-loop wakeup coalesced
    if (m_HasVideoBg) {
        DeliverVideoFrameToOutputs();
    }

    // 1a. ImGui StreamingPanel::Update() parity — async JPEG encode on dedicated FrameEncodeWorker thread
    UpdateLanFrameCapture();

    // 1b. Poll silent low-res hover video preview frame (never interrupts live output!)
    if (m_HoverVideoActive) {
        slint::Image hFrame;
        if (m_HoverPlayer.PollFrame(hFrame)) {
            m_Main->set_hover_video_frame(hFrame);
            m_Main->set_has_hover_video_frame(true);
        }
    }

    // 1c. Animate Public Alert Banner (Marquee Letrero & Pulse, speed normalized to 30 FPS)
    if (m_HasActivePublicAlert) {
        const float fpsScale = 30.0f / static_cast<float>(std::max(1, m_TargetFps));
        int anim = m_Main->get_alert_anim_mode();
        if (anim == 1) {
            m_AlertTickerPos += 0.0042f * fpsScale;
            if (m_AlertTickerPos > 1.0f) m_AlertTickerPos = 0.0f;
            m_Main->set_alert_ticker_pos(m_AlertTickerPos);
            if (!AudienceFrozen()) m_Projector->set_alert_ticker_pos(m_AlertTickerPos);
            for (auto& [id, room] : m_RoomWindows) room.win->set_alert_ticker_pos(m_AlertTickerPos);
        } else if (anim == 3) {
            m_AlertPulsePhase += 0.14f * fpsScale;
            float alpha = 0.72f + 0.28f * std::sin(m_AlertPulsePhase);
            m_Main->set_alert_pulse_alpha(alpha);
            if (!AudienceFrozen()) m_Projector->set_alert_pulse_alpha(alpha);
            for (auto& [id, room] : m_RoomWindows) room.win->set_alert_pulse_alpha(alpha);
        }
    }

    // 1d. Sync Independent Music Player + Live Audio Waveform + ProyecThor Dynamic EQ
    UpdateMusicWaveformAndDynamicEq();
    if (m_MusicPlayer.IsPlaying()) {
        if (!m_Main->get_music_seeking()) {
            float pos = m_MusicPlayer.GetPosition();
            if (std::abs(pos - m_LastMusicPos) > 0.0015f) {
                m_LastMusicPos = pos;
                m_Main->set_music_position(pos);
            }
        }
        int64_t tMs  = m_MusicPlayer.GetTimeMs();
        int64_t lMs  = m_MusicPlayer.GetLengthMs();
        int64_t tSec = tMs / 1000;
        int64_t lSec = lMs / 1000;
        if (tSec != m_LastMusicSec || lSec != m_LastMusicLenSec) {
            m_LastMusicSec    = tSec;
            m_LastMusicLenSec = lSec;
            std::string mLabel = FormatTimeMs(tMs) + " / " + FormatTimeMs(lMs);
            m_Main->set_music_time_label(slint::SharedString(mLabel));
        }
        bool paused = m_MusicPlayer.IsPaused();
        if (paused != m_LastMusicPaused) {
            m_LastMusicPaused = paused;
            m_Main->set_music_paused(paused);
        }
    }
    // Con "Repetir" la pista se repite sola (loop del reproductor) y nunca llega aquí.
    if (m_CurrentMusicIdx >= 0 && m_MusicPlayer.ConsumeEndReached()) {
        int nextIdx = m_CurrentMusicIdx + 1;
        if (m_Main->get_music_shuffle() && m_MusicEntries.size() > 1) {
            PlayMusicTrack(RandomMusicIndex());
        } else if (nextIdx < static_cast<int>(m_MusicEntries.size())) {
            PlayMusicTrack(nextIdx);
        } else {
            ResetMusicNowPlaying();   // fin de la lista: sin título/carátula/tiempo viejos
        }
    }

    UpdateAutoLyrics();
    UpdateTimingRecord();

    // 2. Auto-advance Video Queue when libmpv reaches natural EOF
    if (m_VideoQueuePlaying && m_Player.ConsumeEndReached()) {
        if (m_ServiceQueue.AutoAdvance()) AdvanceVideoQueue();
        else { m_VideoQueuePlaying = false; m_Main->set_video_queue_playing(false); RefreshVideoQueueModel(); }
    }

    // 3. Sync transport position & time label (respects ScrubBar drag + throttled writes)
    if (m_Player.IsPlaying()) {
        if (!m_Main->get_media_seeking()) {
            float pos = m_Player.GetPosition();
            if (std::abs(pos - m_LastMediaPos) > 0.0015f) {
                m_LastMediaPos = pos;
                m_Main->set_media_position(pos);
            }
        }
        int64_t tMs  = m_Player.GetTimeMs();
        int64_t lMs  = m_Player.GetLengthMs();
        int64_t tSec = tMs / 1000;
        int64_t lSec = lMs / 1000;
        if (tSec != m_LastMediaSec || lSec != m_LastMediaLenSec) {
            m_LastMediaSec    = tSec;
            m_LastMediaLenSec = lSec;
            std::string label = FormatTimeMs(tMs) + " / " + FormatTimeMs(lMs);
            m_Main->set_media_time_label(slint::SharedString(label));
        }
        bool paused = m_Player.IsPaused();
        if (paused != m_LastMediaPaused) {
            m_LastMediaPaused = paused;
            m_Main->set_media_paused(paused);
        }
    }

    // 3. Clock & Custom Overlay Timers (cada segundo real, independiente del intervalo del tick)
    if (m_TickLastSecond.time_since_epoch().count() == 0) m_TickLastSecond = tickNow;
    if (tickNow - m_TickLastSecond >= std::chrono::seconds(1)) {
        // Sin acumular deriva; si el hilo estuvo bloqueado mucho rato, no "recuperar" segundos en ráfaga.
        m_TickLastSecond += std::chrono::seconds(1);
        if (tickNow - m_TickLastSecond >= std::chrono::seconds(1)) m_TickLastSecond = tickNow;

        // Autoguardado de la cola cada 30 s si hay cambios (sobrevive a cuelgues en directo).
        if (++m_AutosaveSecs >= 30) {
            m_AutosaveSecs = 0;
            if (m_ServiceQueue.Dirty()) SaveServiceAutosave();
        }

        auto tickConfig = [](CustomOverlayConfig& ov) {
            auto tickClock = [](int clockMode, int& currentSec, bool& running) {
                if (!running) return;
                if (clockMode == 1) {
                    if (currentSec > 0) --currentSec;
                    if (currentSec == 0) running = false;
                } else if (clockMode == 2) {
                    ++currentSec;
                }
            };
            if (ov.showClock) tickClock(ov.clockMode, ov.currentSec, ov.timerRunning);
            // Avanzar también los elementos de reloj/timer del compositor canvas.
            for (auto& e : ov.elements) {
                if (e.type == 2) tickClock(e.clockMode, e.currentSec, e.timerRunning);
            }
        };

        for (auto& cov : m_CustomOverlays) tickConfig(cov);
        if (m_OverlayEditorOpen) tickConfig(m_EditingOverlay);
        for (auto& sc : m_Screens) {
            if (sc.hasCustomOverlay) tickConfig(sc.customOverlay);
        }

        SyncClockOverlay();
        // Re-empujar el modelo del compositor canvas al proyector para que los relojes/timers avancen en vivo.
        // Solo si hay algún reloj (type==2) y solo se actualiza su texto: reconstruir el modelo
        // entero cada segundo recargaba las imágenes de cada elemento sin necesidad.
        if (!m_Screens.empty() && !m_Screens[0].customOverlay.elements.empty()) {
            const auto& els = m_Screens[0].customOverlay.elements;
            const bool hasClockEl = std::any_of(els.begin(), els.end(),
                                                [](const auto& e) { return e.type == 2; });
            if (hasClockEl) {
                if (m_ProjOvCanvasModel->row_count() == els.size()) {
                    for (size_t ei = 0; ei < els.size(); ++ei) {
                        if (els[ei].type != 2) continue;
                        auto row = m_ProjOvCanvasModel->row_data(ei);
                        if (!row) continue;
                        CustomOverlayConfig tmp;
                        tmp.showClock  = true;
                        tmp.clockMode  = els[ei].clockMode;
                        tmp.timeFormat = els[ei].timeFormat;
                        tmp.initialSec = els[ei].initialSec;
                        tmp.currentSec = els[ei].currentSec;
                        slint::SharedString txt(FormatOverlayClockText(tmp));
                        if (row->clock_text != txt) {
                            row->clock_text = txt;
                            m_ProjOvCanvasModel->set_row_data(ei, *row);
                        }
                    }
                } else {
                    FillOvElementModel(m_ProjOvCanvasModel, m_Screens[0].customOverlay);
                    m_Projector->set_overlay_canvas_elements(m_ProjOvCanvasModel);
                }
            }
        }
        // Refrescar el lienzo del editor si está abierto, para ver el conteo en vivo.
        if (m_ActiveTab == 15 && !m_EditingOverlay.elements.empty()) {
            RefreshOvClockRows();   // solo relojes: reconstruir el modelo cada segundo rompía el arrastre
        }
        if (InspectedScreenIdx() >= 0 && InspectedScreenIdx() < static_cast<int>(m_Screens.size()) &&
            m_Screens[InspectedScreenIdx()].hasCustomOverlay) {
            RefreshActiveLayersModel();
        }
        if (m_ActiveTab == 14) {
            RefreshScreenMatrixModel();
        }

        if (m_ChatServer.IsRunning()) {
            RefreshChatLog();
        }
    }

    SampleAppTelemetry();

    // 4. Tick adaptativo: baja a ~100 ms tras 1 s sin actividad; sube en cuanto algo se activa.
    if (IsTickBusy()) {
        m_TickLastBusy = tickNow;
        if (!m_TickFast) ScheduleTickModeSwitch(true);
    } else if (m_TickFast && tickNow - m_TickLastBusy >= std::chrono::seconds(1)) {
        ScheduleTickModeSwitch(false);
    }
}

namespace {
int64_t EntryMtime(const fs::directory_entry& entry) {
    std::error_code ec;
    auto t = entry.last_write_time(ec);
    if (ec) return -1;
    return static_cast<int64_t>(t.time_since_epoch().count());
}
} // namespace

std::vector<SlintApp::MediaEntry> SlintApp::CollectSongEntries(const std::vector<std::string>& customDirs) {
    std::vector<fs::path> dirs = {
        Utf8ToFsPath(ProyecThor::SongsPath()),
        fs::path("assets/songs"),
        fs::path("bin/assets/songs"),
        fs::path("assets/bin/assets/songs")
    };
    for (const auto& customDir : customDirs) {
        if (!customDir.empty()) dirs.emplace_back(Utf8ToFsPath(customDir));
    }

    std::vector<MediaEntry> out;
    std::unordered_set<std::string> seen;
    for (const auto& dir : dirs) {
        std::error_code ec;
        if (!fs::exists(dir, ec) || !fs::is_directory(dir, ec)) continue;
        std::error_code itEc;
        for (fs::recursive_directory_iterator it(dir, fs::directory_options::skip_permission_denied, itEc), itEnd;
             !itEc && it != itEnd; it.increment(itEc)) {
            const auto& entry = *it;
            if (!entry.is_regular_file(ec)) continue;
            if (!HasExtension(entry.path(), { ".txt", ".song" })) continue;
            // Dedup por ruta canónica (misma carpeta añadida dos veces), no por nombre:
            // dos canciones homónimas en carpetas distintas se muestran ambas.
            std::error_code cEc;
            fs::path canon = fs::weakly_canonical(entry.path(), cEc);
            if (!seen.insert(PathToUtf8(cEc ? entry.path() : canon)).second) continue;

            std::string title, author;
            const std::string pathUtf8 = PathToUtf8(entry.path());
            ReadSongMeta(pathUtf8, title, author);

            MediaEntry m;
            m.title    = title;
            m.author   = author;
            std::string folder = PathToUtf8(entry.path().parent_path().filename());
            m.subtitle = !author.empty() ? author : (folder != "songs" ? folder : "Sin autor");
            m.path     = pathUtf8;
            m.mtime    = EntryMtime(entry);
            // Texto de búsqueda precalculado: la búsqueda ya no relee cada canción del disco.
            m.lowerStanzas = ParseSongStanzas(pathUtf8);
            for (auto& st : m.lowerStanzas) st = FoldKey(st);
            m.stanzasCached = true;
            out.push_back(std::move(m));
        }
    }
    return out;
}

void SlintApp::ScanSongs() {
    auto found = CollectSongEntries(m_SongScanFolders);
    m_AllEntries.insert(m_AllEntries.end(),
                        std::make_move_iterator(found.begin()), std::make_move_iterator(found.end()));
    SortEntriesByTitle(m_AllEntries);
}

void SlintApp::ScanBibles() {
    m_BiblePaths.clear();

    std::vector<fs::path> dirs = {
        ProyecThor::BiblesPath(),
        fs::path("assets/bibles"),
        fs::path("bin/assets/bibles"),
        fs::path("assets/bin/assets/bibles")
    };

    for (const auto& dir : dirs) {
        std::error_code ec;
        if (!fs::exists(dir, ec) || !fs::is_directory(dir, ec)) continue;
        for (const auto& entry : fs::directory_iterator(dir, ec)) {
            if (!entry.is_regular_file(ec)) continue;
            if (!HasExtension(entry.path(), { ".xml" })) continue;
            std::string p = PathToUtf8(entry.path());
            if (std::find(m_BiblePaths.begin(), m_BiblePaths.end(), p) != m_BiblePaths.end()) continue;
            m_BiblePaths.push_back(p);
        }
    }

    std::sort(m_BiblePaths.begin(), m_BiblePaths.end());

    // Populate dropdown menu with all installed Bible versions
    m_BibleVersionNamesModel->clear();
    for (const auto& p : m_BiblePaths) {
        std::string label = PathToUtf8(fs::path(p).stem());
        auto pos = label.find("Bible");
        if (pos != std::string::npos && pos > 0) label = label.substr(0, pos);
        m_BibleVersionNamesModel->push_back(slint::SharedString(label));
    }

    // Prefer SpanishRVR1960 by default if present
    if (!m_BiblePaths.empty()) {
        if (m_CurrentBibleVersionIdx >= static_cast<int>(m_BiblePaths.size())) {
            m_CurrentBibleVersionIdx = 0;
        }
        for (size_t i = 0; i < m_BiblePaths.size(); ++i) {
            if (m_BiblePaths[i].find("RVR1960") != std::string::npos && m_Bible.books.empty()) {
                m_CurrentBibleVersionIdx = static_cast<int>(i);
                break;
            }
        }
        LoadSelectedBible(m_CurrentBibleVersionIdx);
    } else {
        m_Main->set_current_bible_name(Tr("Sin Biblias"));
    }
}

namespace {

int BibleCanonOf(const ProyecThor::UI::BibleData& bible, int bookIdx) {
    int c = bible.books[bookIdx].canonicalNumber;
    return (c >= 1 && c <= 66) ? c : bookIdx + 1;
}

struct BibleSectionInfo { const char* name; uint32_t rgb; };

// Secciones del canon protestante (por número canónico) con su color.
BibleSectionInfo BibleSectionOf(int canon) {
    if (canon <= 5)  return { Tr("Pentateuco"),        0xf59e0b };
    if (canon <= 17) return { Tr("Históricos"),        0xfb923c };
    if (canon <= 22) return { Tr("Poéticos"),          0xa78bfa };
    if (canon <= 27) return { Tr("Profetas mayores"),  0xf472b6 };
    if (canon <= 39) return { Tr("Profetas menores"),  0xe879f9 };
    if (canon <= 43) return { Tr("Evangelios"),        0x38bdf8 };
    if (canon == 44) return { Tr("Hechos"),            0x22d3ee };
    if (canon <= 57) return { Tr("Epístolas paulinas"), 0x34d399 };
    if (canon <= 65) return { Tr("Epístolas generales"), 0x4ade80 };
    return { Tr("Profecía"), 0xf87171 };
}

std::string BibleRefLabel(const ProyecThor::UI::BookData& book, int chapter, int verse = -1, int verseEnd = -1) {
    std::string s = book.name + " " + std::to_string(chapter);
    if (verse >= 1) s += ":" + std::to_string(verse);
    if (verseEnd > verse && verse >= 1) s += "-" + std::to_string(verseEnd);
    return s;
}

std::string ShortenUtf8(const std::string& s, size_t maxBytes) {
    if (s.size() <= maxBytes) return s;
    size_t cut = maxBytes;
    while (cut > 0 && (static_cast<unsigned char>(s[cut]) & 0xC0) == 0x80) --cut;
    return s.substr(0, cut) + "…";
}

// Índice 0-based del versículo con ese número (los XML pueden saltarse números).
int FindVerseIdx(const ProyecThor::UI::ChapterData& ch, int verseNumber) {
    for (int i = 0; i < static_cast<int>(ch.verses.size()); ++i)
        if (ch.verses[i].number == verseNumber) return i;
    return -1;
}

} // namespace

void SlintApp::LoadSelectedBible(int versionIdx) {
    if (versionIdx < 0 || versionIdx >= static_cast<int>(m_BiblePaths.size())) return;

    // Recuerda libro/capítulo/versículo actuales para conservarlos en la nueva versión.
    int prevCanon = -1, prevChapter = m_CurrentBibleChapter, prevVerse = -1, prevPart = 0;
    if (m_CurrentBibleBookIdx >= 0 && m_CurrentBibleBookIdx < static_cast<int>(m_Bible.books.size())) {
        prevCanon = BibleCanonOf(m_Bible, m_CurrentBibleBookIdx);
        const int act = m_Main->get_active_slide_index();
        if (act >= 0 && act < static_cast<int>(m_SlidesModel->row_count())) {
            if (auto s = m_SlidesModel->row_data(act)) {
                prevVerse = s->verse_num;
                for (int k = act - 1; k >= 0; --k) {
                    auto p = m_SlidesModel->row_data(k);
                    if (!p || p->verse_num != prevVerse) break;
                    ++prevPart;
                }
            }
        }
    }

    ProyecThor::UI::BibleData loaded;
    if (!ProyecThor::UI::XmlIO::LoadBible(m_BiblePaths[versionIdx], loaded)) {
        // Archivo vacío, corrupto o no es una Biblia: se avisa y se conserva la versión anterior.
        ShowToast(Tr("No se pudo abrir la Biblia «") + PathToUtf8(fs::path(m_BiblePaths[versionIdx]).stem()) +
                  Tr("»: el archivo está vacío o dañado."), 2, 5000);
        if (m_CurrentBibleVersionIdx >= 0) m_Main->set_selected_bible_version_idx(m_CurrentBibleVersionIdx);
        return;
    }
    ProyecThor::UI::BibleEdits::Apply(m_BiblePaths[versionIdx], loaded, m_BibleOriginals);
    m_Bible = std::move(loaded);
    m_BibleWordIndex.Build(m_Bible);

    m_CurrentBibleVersionIdx = versionIdx;
    m_Main->set_selected_bible_version_idx(versionIdx);

    std::string shortName = PathToUtf8(fs::path(m_BiblePaths[versionIdx]).stem());
    auto pos = shortName.find("Bible");
    if (pos != std::string::npos && pos > 0) shortName = shortName.substr(0, pos);
    m_Main->set_current_bible_name(slint::SharedString(shortName));

    m_AllEntries.clear();
    for (const auto& b : m_Bible.books) {
        MediaEntry m;
        m.title    = b.name;
        m.subtitle = std::to_string(b.chapters.size()) + Tr(" capítulos");
        m.path     = b.name;
        m_AllEntries.push_back(std::move(m));
    }
    m_CurrentBibleBookIdx = -1;
    RefreshBibleBooks();
    if (m_Bible.books.empty()) return;

    int target = 0;
    if (prevCanon > 0) {
        for (int i = 0; i < static_cast<int>(m_Bible.books.size()); ++i) {
            if (BibleCanonOf(m_Bible, i) == prevCanon) { target = i; break; }
        }
    }
    NavigateBibleTo(target, prevCanon > 0 ? prevChapter : 1, prevVerse, prevPart);

    const std::string wq(m_Main->get_bible_word_query());
    if (!wq.empty()) RunBibleWordSearch(wq);
    SyncBibleNoteToQueue();
    // Lo que está en vivo pasa a mostrarse en la nueva versión, sin transición.
    RefreshLiveBibleText();
}

void SlintApp::RefreshBibleBooks(const std::string& bookFilter) {
    m_BibleBooksModel->clear();
    m_BibleFilteredBookIndices.clear();
    const int filter = m_Main->get_bible_testament_filter(); // 0=Todos, 1=AT, 2=NT

    // Con texto: libros que encajan por nombre o abreviatura (sin acentos), mejor primero.
    std::vector<int> order;
    if (!bookFilter.empty()) {
        order = ProyecThor::Bible::MatchBooks(m_Bible, bookFilter);
    } else {
        for (int i = 0; i < static_cast<int>(m_Bible.books.size()); ++i) order.push_back(i);
    }

    std::string prevSection;
    for (int i : order) {
        const auto& b = m_Bible.books[i];
        const int canon = BibleCanonOf(m_Bible, i);
        const bool isNT = canon >= 40;
        if (filter == 1 && isNT)  continue;
        if (filter == 2 && !isNT) continue;

        const auto sec = BibleSectionOf(canon);
        m_BibleFilteredBookIndices.push_back(i);
        BibleBookItem item;
        item.name          = slint::SharedString(b.name);
        {
            // Abreviatura: 3 caracteres sin espacios ("1 Corintios" -> "1Co"), respetando UTF-8.
            std::string ab;
            int chars = 0;
            for (size_t k = 0; k < b.name.size() && chars < 3;) {
                const unsigned char lead = static_cast<unsigned char>(b.name[k]);
                const size_t len = lead < 0x80 ? 1 : (lead >> 5) == 6 ? 2 : (lead >> 4) == 14 ? 3 : 4;
                if (lead != ' ') { ab += b.name.substr(k, len); ++chars; }
                k += len;
            }
            item.abbr = slint::SharedString(ab);
        }
        item.chapters      = static_cast<int>(b.chapters.size());
        item.is_nt         = isNT;
        item.section       = slint::SharedString(sec.name);
        item.section_start = bookFilter.empty() && prevSection != sec.name;
        item.accent        = slint::Color::from_rgb_uint8((sec.rgb >> 16) & 0xFF, (sec.rgb >> 8) & 0xFF, sec.rgb & 0xFF);
        prevSection        = sec.name;
        m_BibleBooksModel->push_back(item);
    }
}

void SlintApp::SelectBibleBook(int filteredBookIdx) {
    if (filteredBookIdx < 0 || filteredBookIdx >= static_cast<int>(m_BibleFilteredBookIndices.size())) return;
    NavigateBibleTo(m_BibleFilteredBookIndices[filteredBookIdx], 1, -1);
}

void SlintApp::NavigateBibleTo(int bookIdx, int chapter, int verse, int part) {
    if (bookIdx < 0 || bookIdx >= static_cast<int>(m_Bible.books.size())) return;

    auto it = std::find(m_BibleFilteredBookIndices.begin(), m_BibleFilteredBookIndices.end(), bookIdx);
    if (it == m_BibleFilteredBookIndices.end()) {
        // El libro estaba oculto por el filtro AT/NT: se quita el filtro.
        m_Main->set_bible_testament_filter(0);
        m_Main->set_bible_book_filter("");
        RefreshBibleBooks();
        it = std::find(m_BibleFilteredBookIndices.begin(), m_BibleFilteredBookIndices.end(), bookIdx);
    }
    if (it != m_BibleFilteredBookIndices.end()) {
        m_Main->set_selected_bible_book_idx(static_cast<int>(it - m_BibleFilteredBookIndices.begin()));
    }

    const int chapCount = static_cast<int>(m_Bible.books[bookIdx].chapters.size());
    const int ch = std::clamp(chapter, 1, std::max(1, chapCount));
    const bool sameBook = (m_CurrentBibleBookIdx == bookIdx);
    if (!sameBook) {
        m_CurrentBibleBookIdx = bookIdx;
        m_Main->set_chapter_count(std::max(1, chapCount));
        m_BibleChaptersModel->clear();
        for (int c = 1; c <= chapCount; ++c) m_BibleChaptersModel->push_back(c);
    }
    m_Main->set_selected_chapter(ch);
    // Evita recargar (y parpadear) si ya está en ese capítulo.
    if (!sameBook || ch != m_CurrentBibleChapter || m_SlidesModel->row_count() == 0) {
        LoadBibleChapter(bookIdx, ch);
    }

    if (verse >= 1) {
        const int rows = static_cast<int>(m_SlidesModel->row_count());
        int first = -1, count = 0;
        for (int k = 0; k < rows; ++k) {
            auto s = m_SlidesModel->row_data(k);
            if (!s) continue;
            if (s->verse_num == verse) { if (first < 0) first = k; ++count; }
            else if (first < 0 && s->verse_num > verse) { first = k; count = 1; break; } // número inexistente: el siguiente
        }
        if (first < 0 && rows > 0) { first = rows - 1; count = 1; }
        if (first >= 0) m_Main->set_active_slide_index(first + std::clamp(part, 0, std::max(0, count - 1)));
    }
}

void SlintApp::UpdateBibleSuggestions(const ProyecThor::Bible::ReferenceQuery& rq) {
    std::vector<BibleSuggestion> items;
    m_BibleSuggestionFills.clear();

    if (rq.looksLikeReference) {
        const size_t maxItems = rq.chapter >= 1 ? 4 : 6;
        for (int bi : rq.bookCandidates) {
            if (items.size() >= maxItems) break;
            const auto& book = m_Bible.books[bi];
            const int chapCount = static_cast<int>(book.chapters.size());
            BibleSuggestion s;
            std::string fill;
            if (rq.chapter < 1) {
                s.label  = slint::SharedString(book.name);
                s.detail = slint::SharedString(std::to_string(chapCount) + (chapCount == 1 ? Tr(" capítulo") : Tr(" capítulos")));
                s.kind   = 0;
                fill     = book.name + " ";
            } else {
                if (rq.chapter > chapCount) continue; // ese libro no tiene tantos capítulos
                const auto& chap = book.chapters[rq.chapter - 1];
                if (rq.verse < 1) {
                    s.label  = slint::SharedString(BibleRefLabel(book, chap.number));
                    s.detail = slint::SharedString(chap.verses.empty() ? "" :
                               ShortenUtf8(chap.verses.front().text, 110));
                    s.kind   = 1;
                    fill     = BibleRefLabel(book, chap.number) + ":";
                } else {
                    const int vi = FindVerseIdx(chap, rq.verse);
                    if (vi < 0) continue;
                    const std::string label = BibleRefLabel(book, chap.number, rq.verse, rq.verseEnd);
                    s.label  = slint::SharedString(label);
                    s.detail = slint::SharedString(ShortenUtf8(chap.verses[vi].text, 140));
                    s.kind   = 2;
                    fill     = label;
                }
            }
            items.push_back(std::move(s));
            m_BibleSuggestionFills.push_back(std::move(fill));
        }
    }
    m_Main->set_bible_suggestions(std::make_shared<slint::VectorModel<BibleSuggestion>>(std::move(items)));
    m_Main->set_bible_suggestion_idx(0);
}

void SlintApp::AcceptBibleSuggestion(int idx) {
    if (idx < 0 || idx >= static_cast<int>(m_BibleSuggestionFills.size())) return;
    const std::string fill = m_BibleSuggestionFills[idx];
    auto sugg = m_Main->get_bible_suggestions();
    const bool isVerse = sugg && idx < static_cast<int>(sugg->row_count()) && sugg->row_data(idx)->kind == 2;
    m_Main->set_bible_search_query(slint::SharedString(fill));
    m_Main->set_bible_suggestion_idx(0);
    if (isVerse) SearchBible(fill);          // versículo completo: proyecta
    else         OnBibleSearchEdited(fill);  // libro o capítulo: completa y sigue escribiendo
}

void SlintApp::OnBibleSearchEdited(const std::string& rawQuery) {
    if (m_Bible.books.empty()) return;
    m_Main->set_bible_submode(0);
    m_Main->set_bible_word_mode(false);

    const auto rq = ProyecThor::Bible::ParseReference(m_Bible, rawQuery);
    UpdateBibleSuggestions(rq);
    if (!rq.looksLikeReference) return;

    // Navegación en vivo mientras se escribe (sin proyectar). Con una sola letra
    // hay demasiados candidatos: espera a tener algo más concreto.
    if (rq.chapter < 1 && rq.bookText.size() < 2) return;
    NavigateBibleTo(rq.bookCandidates.front(), rq.chapter >= 1 ? rq.chapter : 1, rq.verse);
    // Rango o lista ("jn 3:16-18, 21"): se marca ya, Enter lo proyecta junto.
    if (rq.chapter >= 1 && (rq.verseEnd > rq.verse || rq.ranges.size() > 1)) {
        SetBibleSelection(ProyecThor::Bible::ExpandRanges(rq.ranges), true);
    }
}

void SlintApp::SearchBible(const std::string& rawQuery) {
    if (m_Bible.books.empty()) return;
    std::string q = rawQuery;
    while (!q.empty() && q.front() == ' ') q.erase(q.begin());
    while (!q.empty() && q.back() == ' ')  q.pop_back();
    if (q.empty()) return;

    // Si el usuario eligió otra sugerencia con las flechas, Enter la acepta.
    const int sel = m_Main->get_bible_suggestion_idx();
    if (sel > 0 && sel < static_cast<int>(m_BibleSuggestionFills.size())) {
        AcceptBibleSuggestion(sel);
        return;
    }

    // Varias citas a la vez: se listan (sin proyectar) y quedan marcadas para la cola.
    if (q.find(';') != std::string::npos || q.find('\n') != std::string::npos) {
        if (RunBibleMultiRef(q)) {
            m_Main->set_bible_word_query(slint::SharedString(q));
            return;
        }
    }

    const auto rq = ProyecThor::Bible::ParseReference(m_Bible, q);
    if (rq.looksLikeReference) {
        const int bookIdx = rq.bookCandidates.front();
        const auto& book  = m_Bible.books[bookIdx];
        m_Main->set_bible_word_mode(false);
        m_Main->set_bible_submode(0);
        if (rq.chapter < 1) {
            NavigateBibleTo(bookIdx, 1, -1);
            m_Main->set_bible_search_query(slint::SharedString(book.name + " "));
            UpdateBibleSuggestions(ProyecThor::Bible::ParseReference(m_Bible, book.name));
            return;
        }
        const int chap = std::clamp(rq.chapter, 1, static_cast<int>(book.chapters.size()));
        if (!ProjectBibleQuery(bookIdx, rq)) NavigateBibleTo(bookIdx, chap, 1);
        // Muestra cómo se interpretó la cita ("je 1 4" -> "Jeremías 1:4").
        m_Main->set_bible_search_query(slint::SharedString(rq.ranges.size() > 1
            ? BibleRefLabel(book, chap) + ":" + ProyecThor::Bible::FormatVerseList(ProyecThor::Bible::ExpandRanges(rq.ranges))
            : BibleRefLabel(book, chap, rq.verse, rq.verseEnd)));
        UpdateBibleSuggestions(ProyecThor::Bible::ReferenceQuery{});
        return;
    }

    // No es una cita: se busca como palabra en toda la Biblia.
    m_Main->set_bible_word_query(slint::SharedString(q));
    RunBibleWordSearch(q);
}

void SlintApp::RunBibleWordSearch(const std::string& query) {
    std::string q = query;
    while (!q.empty() && q.front() == ' ') q.erase(q.begin());
    while (!q.empty() && q.back() == ' ')  q.pop_back();

    std::vector<ProyecThor::Bible::WordHit> hits;
    int total = 0;
    if (q.size() >= 2 && !m_Bible.books.empty()) {
        // "Frase exacta": se busca como si estuviera entre comillas.
        std::string sq = q;
        if (m_Main->get_bible_word_exact() && !(sq.size() >= 2 && sq.front() == '"' && sq.back() == '"')) {
            sq.erase(std::remove(sq.begin(), sq.end(), '"'), sq.end());
            sq = "\"" + sq + "\"";
        }
        const int scope = m_Main->get_bible_word_scope(); // 0 todo · 1 AT · 2 NT · 3 libro abierto
        hits = m_BibleWordIndex.Search(m_Bible, sq, 300, total,
                                       (scope == 3 && m_CurrentBibleBookIdx < 0) ? 0 : scope,
                                       m_CurrentBibleBookIdx);
    }
    ApplyBibleHits(std::move(hits), total, q.size() >= 2, false);
}

// Muestra una lista de versículos en el panel de resultados (búsqueda por palabra o
// por varias citas). `selectAll` los deja marcados para añadirlos a la cola de una vez.
void SlintApp::ApplyBibleHits(std::vector<ProyecThor::Bible::WordHit> hits, int total, bool wordMode, bool selectAll) {
    m_BibleWordHits = std::move(hits);
    std::vector<BibleWordHitItem> items;
    items.reserve(m_BibleWordHits.size());
    for (const auto& h : m_BibleWordHits) {
        const auto& book = m_Bible.books[h.book];
        const auto& chap = book.chapters[h.chapter];
        BibleWordHitItem it;
        it.ref    = slint::SharedString(BibleRefLabel(book, chap.number, chap.verses[h.verse].number));
        it.before = slint::SharedString(h.before);
        it.match  = slint::SharedString(h.match);
        it.after  = slint::SharedString(h.after);
        items.push_back(std::move(it));
    }
    m_BibleWordSel.assign(items.size(), selectAll ? 1 : 0);
    m_BibleWordSelModel = std::make_shared<slint::VectorModel<bool>>(std::vector<bool>(items.size(), selectAll));
    m_Main->set_bible_word_sel(m_BibleWordSelModel);
    UpdateBibleWordSelection();
    m_Main->set_bible_word_hits(std::make_shared<slint::VectorModel<BibleWordHitItem>>(std::move(items)));
    m_Main->set_bible_word_total(total);
    m_Main->set_bible_word_mode(wordMode);
    if (wordMode) m_Main->set_bible_submode(0);
}

// Varias citas separadas por «;» o saltos de línea ("Juan 3:16; Rom 8:28; Sal 23:1-3").
// No proyecta nada: deja los versículos listados y marcados para añadirlos a la cola.
bool SlintApp::RunBibleMultiRef(const std::string& query) {
    if (m_Bible.books.empty()) return false;
    std::vector<std::string> parts;
    std::string cur;
    for (char ch : query) {
        if (ch == ';' || ch == '\n') { parts.push_back(cur); cur.clear(); }
        else cur += ch;
    }
    parts.push_back(cur);

    std::vector<ProyecThor::Bible::WordHit> hits;
    int total = 0;
    for (auto part : parts) {
        while (!part.empty() && part.front() == ' ') part.erase(part.begin());
        while (!part.empty() && part.back() == ' ')  part.pop_back();
        if (part.empty()) continue;
        const auto rq = ProyecThor::Bible::ParseReference(m_Bible, part);
        if (!rq.looksLikeReference || rq.bookCandidates.empty() || rq.chapter < 1) continue;
        const int bookIdx = rq.bookCandidates.front();
        const auto& book = m_Bible.books[bookIdx];
        int chapIdx = -1;
        for (int i = 0; i < static_cast<int>(book.chapters.size()); ++i)
            if (book.chapters[i].number == rq.chapter) { chapIdx = i; break; }
        if (chapIdx < 0) continue;
        const auto& chap = book.chapters[chapIdx];
        std::vector<int> wanted;   // números de versículo; vacío = capítulo completo
        if (!rq.ranges.empty()) wanted = ProyecThor::Bible::ExpandRanges(rq.ranges);
        for (int vi = 0; vi < static_cast<int>(chap.verses.size()); ++vi) {
            const int vn = chap.verses[vi].number;
            if (!wanted.empty() && std::find(wanted.begin(), wanted.end(), vn) == wanted.end()) continue;
            ++total;
            if (hits.size() >= 300) continue;
            ProyecThor::Bible::WordHit h;
            h.book = bookIdx; h.chapter = chapIdx; h.verse = vi;
            h.match = chap.verses[vi].text;
            hits.push_back(std::move(h));
        }
    }
    if (hits.empty()) return false;
    ApplyBibleHits(std::move(hits), total, true, true);
    return true;
}

void SlintApp::OpenBibleWordHit(int idx, bool project) {
    if (idx < 0 || idx >= static_cast<int>(m_BibleWordHits.size())) return;
    const auto h = m_BibleWordHits[idx];
    const int verseNum = m_Bible.books[h.book].chapters[h.chapter].verses[h.verse].number;
    m_Main->set_bible_word_mode(false);
    NavigateBibleTo(h.book, h.chapter + 1, verseNum);
    if (project) ProjectSlide(m_Main->get_active_slide_index());
}

void SlintApp::ProjectBibleRange(int bookIdx, int chapter, int verseStart, int verseEnd) {
    std::vector<int> verses;
    for (int v = verseStart; v <= std::max(verseStart, verseEnd) && verses.size() < 500; ++v) verses.push_back(v);
    ProjectBibleVerses(bookIdx, chapter, verses);
}

// ── Selección múltiple de versículos ────────────────────────────────────────
// La selección se guarda como números de versículo del capítulo abierto; la UI
// la ve como un modelo de bool paralelo a las filas (diapositivas) del capítulo.
void SlintApp::SetBibleSelection(std::vector<int> verses, bool explicitSel) {
    std::sort(verses.begin(), verses.end());
    verses.erase(std::unique(verses.begin(), verses.end()), verses.end());
    m_BibleSelVerses = std::move(verses);

    const int rows = static_cast<int>(m_SlidesModel->row_count());
    if (static_cast<int>(m_BibleSelModel->row_count()) != rows) {
        m_BibleSelModel = std::make_shared<slint::VectorModel<bool>>(std::vector<bool>(static_cast<size_t>(rows), false));
        m_Main->set_bible_multi_sel(m_BibleSelModel);
    }
    for (int k = 0; k < rows; ++k) {
        auto s = m_SlidesModel->row_data(k);
        const bool on = s && std::binary_search(m_BibleSelVerses.begin(), m_BibleSelVerses.end(), s->verse_num);
        if (m_BibleSelModel->row_data(k).value_or(false) != on) m_BibleSelModel->set_row_data(k, on);
    }
    const int count = static_cast<int>(m_BibleSelVerses.size());
    m_Main->set_bible_sel_count(count);
    m_Main->set_bible_sel_active(count >= 2 || (count == 1 && explicitSel));
    m_Main->set_bible_sel_label(slint::SharedString(BibleSelectionLabel()));
}

std::string SlintApp::BibleSelectionLabel() const {
    if (m_BibleSelVerses.empty() || m_CurrentBibleBookIdx < 0 ||
        m_CurrentBibleBookIdx >= static_cast<int>(m_Bible.books.size())) return {};
    const auto& book = m_Bible.books[m_CurrentBibleBookIdx];
    const int ci = std::clamp(m_CurrentBibleChapter - 1, 0, std::max(0, static_cast<int>(book.chapters.size()) - 1));
    if (book.chapters.empty()) return {};
    return BibleRefLabel(book, book.chapters[ci].number) + ":" + ProyecThor::Bible::FormatVerseList(m_BibleSelVerses);
}

void SlintApp::BibleSelectClick(int slideIdx, bool shift, bool ctrl) {
    auto s = m_SlidesModel->row_data(slideIdx);
    if (!s || s->verse_num <= 0) return;
    const int v = s->verse_num;
    std::vector<int> sel = m_BibleSelVerses;
    if (shift && m_BibleSelAnchor > 0) {
        const int a = std::min(m_BibleSelAnchor, v), b = std::max(m_BibleSelAnchor, v);
        if (!ctrl) sel.clear();
        for (int k = a; k <= b; ++k) sel.push_back(k);
        m_BibleSelCursor = v;
    } else {
        // Ctrl+clic (o Mayús sin ancla): añade o quita un versículo suelto.
        auto it = std::find(sel.begin(), sel.end(), v);
        if (it != sel.end()) sel.erase(it);
        else sel.push_back(v);
        m_BibleSelAnchor = v;
        m_BibleSelCursor = v;
    }
    // Solo se marcan versículos que existen en el capítulo (puede haber huecos).
    std::vector<int> valid;
    const int rows = static_cast<int>(m_SlidesModel->row_count());
    for (int k = 0; k < rows; ++k) {
        auto r = m_SlidesModel->row_data(k);
        if (r && std::find(sel.begin(), sel.end(), r->verse_num) != sel.end()) valid.push_back(r->verse_num);
    }
    m_Main->set_active_slide_index(slideIdx);
    SetBibleSelection(std::move(valid), true);
}

void SlintApp::BibleExtendSelection(int delta) {
    const int rows = static_cast<int>(m_SlidesModel->row_count());
    if (rows <= 0) return;
    // Versículos del capítulo en orden (sin repetir los trozos de un mismo versículo).
    std::vector<int> nums;
    for (int k = 0; k < rows; ++k) {
        auto r = m_SlidesModel->row_data(k);
        if (r && r->verse_num > 0 && (nums.empty() || nums.back() != r->verse_num)) nums.push_back(r->verse_num);
    }
    if (nums.empty()) return;
    if (m_BibleSelAnchor <= 0 || m_BibleSelCursor <= 0) {
        int start = nums.front();
        if (auto act = m_SlidesModel->row_data(m_Main->get_active_slide_index()); act && act->verse_num > 0) start = act->verse_num;
        m_BibleSelAnchor = m_BibleSelCursor = start;
    }
    auto pos = std::lower_bound(nums.begin(), nums.end(), m_BibleSelCursor);
    int ci = static_cast<int>(pos - nums.begin());
    ci = std::clamp(ci + delta, 0, static_cast<int>(nums.size()) - 1);
    m_BibleSelCursor = nums[ci];
    const int a = std::min(m_BibleSelAnchor, m_BibleSelCursor), b = std::max(m_BibleSelAnchor, m_BibleSelCursor);
    std::vector<int> sel;
    for (int n : nums) if (n >= a && n <= b) sel.push_back(n);
    for (int k = 0; k < rows; ++k) {
        auto r = m_SlidesModel->row_data(k);
        if (r && r->verse_num == m_BibleSelCursor) { m_Main->set_active_slide_index(k); break; }
    }
    SetBibleSelection(std::move(sel), true);
}

std::string SlintApp::BibleVersesText(int bookIdx, int chapter, const std::vector<int>& verses) const {
    std::string text;
    if (bookIdx < 0 || bookIdx >= static_cast<int>(m_Bible.books.size())) return text;
    const auto& book = m_Bible.books[bookIdx];
    if (chapter < 1 || chapter > static_cast<int>(book.chapters.size())) return text;
    for (const auto& v : book.chapters[chapter - 1].verses) {
        if (!std::binary_search(verses.begin(), verses.end(), v.number)) continue;
        if (!text.empty()) text += " ";
        text += v.text;
    }
    return text;
}

// Proyecta varios versículos juntos. Si no caben en una diapositiva (según el
// cuadro de texto del estilo de Público) se reparten en páginas por versículos
// completos, navegables con Anterior/Siguiente.
void SlintApp::ProjectBibleVerses(int bookIdx, int chapter, const std::vector<int>& rawVerses) {
    if (OutputLockBlocks()) return;
    if (bookIdx < 0 || bookIdx >= static_cast<int>(m_Bible.books.size())) return;
    std::vector<int> verses = rawVerses;
    std::sort(verses.begin(), verses.end());
    verses.erase(std::unique(verses.begin(), verses.end()), verses.end());
    if (verses.empty()) return;

    NavigateBibleTo(bookIdx, chapter, verses.front());
    const auto& book = m_Bible.books[bookIdx];
    const auto& chap = book.chapters[m_CurrentBibleChapter - 1];

    // Solo versículos que existen.
    std::vector<int> present;
    for (const auto& v : chap.verses)
        if (std::binary_search(verses.begin(), verses.end(), v.number)) present.push_back(v.number);
    if (present.empty()) return;
    SetBibleSelection(present, present.size() > 1);
    m_BibleSelAnchor = present.front();
    m_BibleSelCursor = present.back();

    // Presupuesto de caracteres por diapositiva (misma estimación que el auto-corte).
    const SavedTextStyle st = !m_Screens.empty() ? StyleOf(0) : SavedTextStyle{};
    const float boxW = std::clamp(st.lyricsWidth, 0.15f, 1.0f) * 1280.0f;
    const float boxH = std::clamp(st.lyricsHeight, 0.08f, 1.0f) * 720.0f;
    const float fSz  = std::max(14.0f, st.textSize);
    const int charsPerLine = std::max(12, static_cast<int>(boxW / (fSz * 0.56f)));
    const int maxLines     = std::max(1,  static_cast<int>(boxH / (fSz * 1.32f)));
    size_t budget = static_cast<size_t>(charsPerLine * maxLines);
    if (st.textFitMode == 1) budget = budget * 17 / 10; // el proyector achica el texto
    budget = std::max<size_t>(budget, 140);

    m_BiblePages.clear();
    std::vector<int> pageVerses;
    std::string pageText;
    auto flush = [&]() {
        if (pageVerses.empty()) return;
        m_BiblePages.push_back({ pageText, BibleRefLabel(book, chap.number) + ":" +
                                            ProyecThor::Bible::FormatVerseList(pageVerses) });
        pageVerses.clear();
        pageText.clear();
    };
    for (const auto& v : chap.verses) {
        if (!std::binary_search(present.begin(), present.end(), v.number)) continue;
        if (!pageText.empty() && pageText.size() + 1 + v.text.size() > budget) flush();
        if (!pageText.empty()) pageText += " ";
        pageText += v.text;
        pageVerses.push_back(v.number);
    }
    flush();

    const std::string fullRef = BibleRefLabel(book, chap.number) + ":" + ProyecThor::Bible::FormatVerseList(present);
    PushBibleHistory(fullRef, BibleVersesText(bookIdx, chap.number, present), fullRef);
    ShowBiblePage(0);
}

bool SlintApp::ProjectBibleQuery(int bookIdx, const ProyecThor::Bible::ReferenceQuery& rq) {
    if (rq.verse < 1) return false;
    const int chap = std::clamp(rq.chapter, 1, static_cast<int>(m_Bible.books[bookIdx].chapters.size()));
    if (rq.verseEnd > rq.verse || rq.ranges.size() > 1) {
        ProjectBibleVerses(bookIdx, chap, ProyecThor::Bible::ExpandRanges(rq.ranges));
    } else {
        NavigateBibleTo(bookIdx, chap, rq.verse);
        ProjectSlide(m_Main->get_active_slide_index());
    }
    return true;
}

void SlintApp::ShowBiblePage(int pageIdx) {
    if (m_BiblePages.empty()) return;
    EnsureAudienceOutput();
    m_BiblePageIdx = std::clamp(pageIdx, 0, static_cast<int>(m_BiblePages.size()) - 1);
    const auto& pg = m_BiblePages[m_BiblePageIdx];
    m_LiveIsBible   = true;
    m_LiveBiblePart = 0;
    m_RawLiveText   = pg.text;
    m_RawLiveRef    = pg.ref;
    for (int i = 0; i < static_cast<int>(m_Screens.size()); ++i) {
        if (!IsScreenTargeted(i)) continue;
        SetScreenLiveText(m_Screens[i], m_RawLiveText, m_RawLiveRef, true);
    }
    m_Main->set_bible_page_count(static_cast<int>(m_BiblePages.size()));
    m_Main->set_bible_page_idx(m_BiblePageIdx);
    m_Stage->set_next_text(m_BiblePageIdx + 1 < static_cast<int>(m_BiblePages.size())
        ? slint::SharedString(m_BiblePages[m_BiblePageIdx + 1].text) : slint::SharedString(""));
    UpdateBibleLiveIndex();
    SyncScreenOutputs();
    if (IsScreenTargeted(0)) TriggerSlideTransition();
}

// Anterior/Siguiente mientras hay páginas de "Proyectar juntos" en vivo. Devuelve
// false en los extremos para que la navegación normal siga por versículos.
bool SlintApp::StepBiblePage(int delta) {
    if (m_BiblePages.size() < 2 || !m_LiveIsBible) return false;
    if (m_BiblePageIdx >= static_cast<int>(m_BiblePages.size()) ||
        m_RawLiveRef != m_BiblePages[m_BiblePageIdx].ref) return false;
    const int next = m_BiblePageIdx + delta;
    if (next < 0 || next >= static_cast<int>(m_BiblePages.size())) {
        // Fin de las páginas: la navegación normal sigue tras el último (o antes del
        // primer) versículo seleccionado.
        if (!m_BibleSelVerses.empty()) {
            const int target = delta > 0 ? m_BibleSelVerses.back() : m_BibleSelVerses.front();
            const int rows = static_cast<int>(m_SlidesModel->row_count());
            int found = -1;
            for (int k = 0; k < rows; ++k) {
                auto r = m_SlidesModel->row_data(k);
                if (r && r->verse_num == target) { found = k; if (delta < 0) break; }
            }
            if (found >= 0) m_Main->set_active_slide_index(found);
        }
        return false;
    }
    ShowBiblePage(next);
    return true;
}

void SlintApp::QueueBibleSelection() {
    if (m_BibleSelVerses.empty() || m_CurrentBibleBookIdx < 0) return;
    pcore::QueueItem q = NewLibraryQueueItem(1);
    q.kind         = "CITA";
    q.bibleBookIdx = m_CurrentBibleBookIdx;
    q.bibleChapter = m_CurrentBibleChapter;
    q.bibleRef     = BibleSelectionLabel();
    q.title        = q.bibleRef;
    q.path         = "bible-ref:" + q.bibleRef;
    m_ServiceQueue.Add(std::move(q));
    m_Main->set_queue_category(0);
    RefreshQueueModel();
    ShowToast(Tr("Añadido a la cola: ") + BibleSelectionLabel(), 1, 1800);
}

void SlintApp::FavoriteBibleSelection() {
    if (m_BibleSelVerses.empty() || m_CurrentBibleBookIdx < 0) return;
    const std::string label = BibleSelectionLabel();
    for (size_t i = 0; i < m_BibleFavoritesModel->row_count(); ++i) {
        if (auto f = m_BibleFavoritesModel->row_data(i); f && std::string(f->badge) == label) {
            ShowToast(Tr("Ya está en favoritos: ") + label, 0, 1600);
            return;
        }
    }
    SlideItem s;
    s.badge    = slint::SharedString(label);
    s.body     = slint::SharedString(BibleVersesText(m_CurrentBibleBookIdx, m_CurrentBibleChapter, m_BibleSelVerses));
    s.ref_text = s.badge;
    s.verse_num = m_BibleSelVerses.front();
    m_BibleFavoritesModel->insert(0, s);
    ShowToast(Tr("Guardado en favoritos: ") + label, 1, 1600);
}

void SlintApp::BibleChapterStep(int delta) {
    if (m_Bible.books.empty()) return;
    int book = m_CurrentBibleBookIdx < 0 ? 0 : m_CurrentBibleBookIdx;
    int ch   = m_CurrentBibleChapter + delta;
    if (ch < 1) {
        if (book == 0) return;
        --book;
        ch = static_cast<int>(m_Bible.books[book].chapters.size());
    } else if (ch > static_cast<int>(m_Bible.books[book].chapters.size())) {
        if (book + 1 >= static_cast<int>(m_Bible.books.size())) return;
        ++book;
        ch = 1;
    }
    NavigateBibleTo(book, std::max(1, ch), -1);
}

void SlintApp::UpdateBibleWordSelection() {
    int count = 0;
    for (char c : m_BibleWordSel) count += c ? 1 : 0;
    m_Main->set_bible_word_sel_count(count);
}

void SlintApp::QueueBibleWordSelection() {
    int added = 0;
    for (size_t i = 0; i < m_BibleWordSel.size() && i < m_BibleWordHits.size(); ++i) {
        if (!m_BibleWordSel[i]) continue;
        const auto& h    = m_BibleWordHits[i];
        const auto& book = m_Bible.books[h.book];
        const auto& chap = book.chapters[h.chapter];
        pcore::QueueItem q = NewLibraryQueueItem(1);
        q.kind         = "CITA";
        q.bibleBookIdx = h.book;
        q.bibleChapter = chap.number;
        q.bibleRef     = BibleRefLabel(book, chap.number, chap.verses[h.verse].number);
        q.title        = q.bibleRef;
        q.path         = "bible-ref:" + q.bibleRef;
        m_ServiceQueue.Add(std::move(q));
        ++added;
    }
    if (added == 0) return;
    std::fill(m_BibleWordSel.begin(), m_BibleWordSel.end(), 0);
    for (size_t i = 0; i < m_BibleWordSelModel->row_count(); ++i) m_BibleWordSelModel->set_row_data(i, false);
    UpdateBibleWordSelection();
    m_Main->set_queue_category(0);
    RefreshQueueModel();
    ShowToast(std::to_string(added) + (added == 1 ? Tr(" cita añadida a la cola") : Tr(" citas añadidas a la cola")), 1, 1800);
}

void SlintApp::UpdateBibleLiveIndex() {
    int live = -1;
    if (m_LiveIsBible && !m_RawLiveRef.empty()) {
        const int rows = static_cast<int>(m_SlidesModel->row_count());
        int part = 0;
        for (int k = 0; k < rows; ++k) {
            auto s = m_SlidesModel->row_data(k);
            if (!s || std::string(s->ref_text) != m_RawLiveRef) continue;
            live = k;                       // último trozo encontrado (por si hay menos)
            if (part++ == m_LiveBiblePart) break;
        }
    }
    m_Main->set_bible_live_slide_idx(live);
}

void SlintApp::RefreshLiveBibleText() {
    if (!m_LiveIsBible || m_RawLiveRef.empty() || m_Bible.books.empty()) return;

    std::string newText;
    // 1) El versículo en vivo está en el capítulo cargado: usa su diapositiva (respeta los trozos).
    UpdateBibleLiveIndex();
    const int liveIdx = m_Main->get_bible_live_slide_idx();
    if (liveIdx >= 0) {
        if (auto s = m_SlidesModel->row_data(liveIdx)) newText = std::string(s->body);
    }
    // 2) Si no, resuelve la cita ("Juan 3:16" o "Juan 3:16-18") en la Biblia actual.
    if (newText.empty()) {
        const auto rq = ProyecThor::Bible::ParseReference(m_Bible, m_RawLiveRef);
        if (rq.looksLikeReference && rq.chapter >= 1 && rq.verse >= 1) {
            const auto& book = m_Bible.books[rq.bookCandidates.front()];
            if (rq.chapter <= static_cast<int>(book.chapters.size())) {
                newText = BibleVersesText(rq.bookCandidates.front(), rq.chapter,
                                          ProyecThor::Bible::ExpandRanges(rq.ranges));
            }
        }
    }
    if (newText.empty() || newText == m_RawLiveText) return;

    m_RawLiveText = newText;
    for (int i = 0; i < static_cast<int>(m_Screens.size()); ++i) {
        if (!IsScreenTargeted(i)) continue;
        SetScreenLiveText(m_Screens[i], m_RawLiveText, m_RawLiveRef, true);
    }
    SyncStageNextSlide();
    SyncScreenOutputs();
}

// ── Pósit de citas del sermón → cola de servicio ───────────────────────────
void SlintApp::SyncBibleNoteToQueue() {
    if (m_Bible.books.empty()) return; // sin Biblia cargada no se toca la cola

    std::vector<pcore::QueueItem> fresh;
    std::string labels;
    for (const auto& fr : ProyecThor::Bible::ExtractReferences(m_Bible, m_BibleNoteText)) {
        const auto& rq   = fr.query;
        const int   bi   = rq.bookCandidates.front();
        const auto& book = m_Bible.books[bi];
        const auto& chap = book.chapters[rq.chapter - 1];
        pcore::QueueItem q = NewLibraryQueueItem(1);
        q.kind         = "CITA";
        q.fromNote     = true;
        q.bibleBookIdx = bi;
        q.bibleChapter = rq.chapter;
        q.bibleRef     = BibleRefLabel(book, chap.number, rq.verse, rq.verseEnd > rq.verse ? rq.verseEnd : -1);
        q.title        = q.bibleRef;
        q.path         = "bible-note:" + q.bibleRef;
        if (!labels.empty()) labels += " · ";
        labels += q.bibleRef;
        fresh.push_back(std::move(q));
    }

    // Sustituye las entradas del pósit en el mismo sitio de la cola; lo añadido a mano no se toca.
    int insertAt = m_ServiceQueue.Size();
    for (int i = 0; i < m_ServiceQueue.Size(); ++i) {
        if (m_ServiceQueue.items()[i].fromNote) { insertAt = i; break; }
    }
    for (int i = m_ServiceQueue.Size() - 1; i >= 0; --i)
        if (m_ServiceQueue.items()[i].fromNote) m_ServiceQueue.Remove(i);
    insertAt = std::min(insertAt, m_ServiceQueue.Size());
    const size_t added = fresh.size();
    for (auto& q : fresh) m_ServiceQueue.Insert(insertAt++, std::move(q));

    std::string summary;
    if (added == 0) {
        summary = m_BibleNoteText.empty() ? "" : Tr("Ninguna cita reconocida todavía");
    } else {
        summary = std::to_string(added) + (added == 1 ? Tr(" cita en la cola: ") : Tr(" citas en la cola: ")) + labels;
        m_Main->set_queue_category(0);
    }
    m_Main->set_bible_note_summary(slint::SharedString(summary));
    RefreshQueueModel();
}

void SlintApp::ActivateBibleRefQueueItem(const pcore::QueueItem& q) {
    if (m_ActiveTab != 1) {
        m_ActiveTab = 1;
        m_Main->set_active_tab(1);
        LoadTabData(1);
    }
    if (m_Bible.books.empty()) return;

    // Se vuelve a interpretar la cita: así funciona aunque se haya cambiado de versión.
    const auto rq = ProyecThor::Bible::ParseReference(m_Bible, q.bibleRef);
    if (!rq.looksLikeReference || rq.chapter < 1) return;
    const int bookIdx = rq.bookCandidates.front();
    const int chap    = std::clamp(rq.chapter, 1, static_cast<int>(m_Bible.books[bookIdx].chapters.size()));

    if (!ProjectBibleQuery(bookIdx, rq)) {
        NavigateBibleTo(bookIdx, chap, -1); // capítulo entero: se abre sin proyectar
    }
    m_BibleNoteShown.insert(q.bibleRef);
    RefreshQueueModel();
}

void SlintApp::OpenBibleVerseEditor(int slideIdx) {
    if (slideIdx < 0 || slideIdx >= static_cast<int>(m_SlidesModel->row_count())) return;
    if (m_CurrentBibleBookIdx < 0 || m_CurrentBibleBookIdx >= static_cast<int>(m_Bible.books.size())) return;
    auto slide = m_SlidesModel->row_data(slideIdx);
    if (!slide || slide->verse_num <= 0) return;

    const auto& book = m_Bible.books[m_CurrentBibleBookIdx];
    const int chIdx  = m_CurrentBibleChapter - 1;
    if (chIdx < 0 || chIdx >= static_cast<int>(book.chapters.size())) return;
    const auto& chap = book.chapters[chIdx];
    const int vIdx   = FindVerseIdx(chap, slide->verse_num);
    if (vIdx < 0) return;

    m_BibleEditBook = m_CurrentBibleBookIdx;
    m_BibleEditChapter = chIdx;
    m_BibleEditVerse = vIdx;
    const auto key = ProyecThor::UI::BibleEdits::Key(BibleCanonOf(m_Bible, m_BibleEditBook), chap.number, chap.verses[vIdx].number);
    auto orig = m_BibleOriginals.find(key);
    m_Main->set_bible_edit_ref(slint::SharedString(BibleRefLabel(book, chap.number, chap.verses[vIdx].number)
                                                   + " · " + std::string(m_Main->get_current_bible_name())));
    m_Main->set_bible_edit_text(slint::SharedString(chap.verses[vIdx].text));
    m_Main->set_bible_edit_original(slint::SharedString(orig != m_BibleOriginals.end() ? orig->second : ""));
    m_Main->set_bible_edit_status("");
    m_Main->set_bible_edit_open(true);
}

void SlintApp::SaveBibleVerseEdit(const std::string& rawText, bool restoreOriginal) {
    if (m_BibleEditBook < 0 || m_BibleEditBook >= static_cast<int>(m_Bible.books.size())) return;
    auto& book = m_Bible.books[m_BibleEditBook];
    if (m_BibleEditChapter < 0 || m_BibleEditChapter >= static_cast<int>(book.chapters.size())) return;
    auto& chap = book.chapters[m_BibleEditChapter];
    if (m_BibleEditVerse < 0 || m_BibleEditVerse >= static_cast<int>(chap.verses.size())) return;
    auto& verse = chap.verses[m_BibleEditVerse];
    const auto key = ProyecThor::UI::BibleEdits::Key(BibleCanonOf(m_Bible, m_BibleEditBook), chap.number, verse.number);

    // El texto no admite saltos de línea ni espacios sobrantes.
    std::string text;
    for (char c : rawText) text.push_back((c == '\n' || c == '\r' || c == '\t') ? ' ' : c);
    while (text.find("  ") != std::string::npos) text.replace(text.find("  "), 2, " ");
    while (!text.empty() && text.front() == ' ') text.erase(text.begin());
    while (!text.empty() && text.back() == ' ')  text.pop_back();

    auto orig = m_BibleOriginals.find(key);
    if (restoreOriginal) {
        if (orig == m_BibleOriginals.end()) return;
        verse.text   = orig->second;
        verse.edited = false;
        m_BibleOriginals.erase(orig);
    } else {
        if (text.empty()) {
            m_Main->set_bible_edit_status(Tr("El versículo no puede quedar vacío."));
            return;
        }
        const std::string original = (orig != m_BibleOriginals.end()) ? orig->second : verse.text;
        if (text == original) {
            verse.text   = original;
            verse.edited = false;
            if (orig != m_BibleOriginals.end()) m_BibleOriginals.erase(orig);
        } else {
            if (orig == m_BibleOriginals.end()) m_BibleOriginals[key] = verse.text;
            verse.text   = text;
            verse.edited = true;
        }
    }

    if (!ProyecThor::UI::BibleEdits::Save(m_BiblePaths[m_CurrentBibleVersionIdx], m_Bible)) {
        m_Main->set_bible_edit_status(Tr("No se pudo guardar la corrección en disco."));
        return;
    }
    m_BibleWordIndex.UpdateVerse(m_Bible, m_BibleEditBook, m_BibleEditChapter, m_BibleEditVerse);

    // Refresca el capítulo visible (manteniendo la selección) y lo que esté en vivo.
    if (m_CurrentBibleBookIdx == m_BibleEditBook && m_CurrentBibleChapter == m_BibleEditChapter + 1) {
        const int act = m_Main->get_active_slide_index();
        LoadBibleChapter(m_BibleEditBook, m_CurrentBibleChapter);
        m_Main->set_active_slide_index(act);
    }
    RefreshLiveBibleText();
    const std::string wq(m_Main->get_bible_word_query());
    if (!wq.empty() && m_Main->get_bible_word_mode()) RunBibleWordSearch(wq);
    m_Main->set_bible_edit_open(false);
}

void SlintApp::PushBibleHistory(const std::string& badge, const std::string& body, const std::string& ref) {
    if (body.empty()) return;
    // Avoid consecutive duplicate
    if (m_BibleHistoryModel->row_count() > 0) {
        if (auto first = m_BibleHistoryModel->row_data(0)) {
            if (std::string(first->badge) == badge) return;
        }
    }
    SlideItem s;
    s.badge    = slint::SharedString(badge);
    s.body     = slint::SharedString(body);
    s.ref_text = slint::SharedString(ref);
    m_BibleHistoryModel->insert(0, s);
    while (m_BibleHistoryModel->row_count() > 40) {
        m_BibleHistoryModel->erase(m_BibleHistoryModel->row_count() - 1);
    }
}

void SlintApp::AddCurrentVerseToFavorites() {
    int idx = m_Main->get_active_slide_index();
    if (idx < 0 || idx >= static_cast<int>(m_SlidesModel->row_count())) return;
    auto slide = m_SlidesModel->row_data(idx);
    if (!slide.has_value()) return;
    for (size_t i = 0; i < m_BibleFavoritesModel->row_count(); ++i) {
        if (auto f = m_BibleFavoritesModel->row_data(i)) {
            if (f->badge == slide->badge) return;
        }
    }
    m_BibleFavoritesModel->insert(0, *slide);
}

// ── Media Preview & Video Queue (MonitorQueueEngine parity) ──────────────────
void SlintApp::ProjectSelectedMedia() {
    if (OutputLockBlocks()) return;
    if (!m_HasSelectedPreviewEntry) return;
    EnsureAudienceOutput();
    m_WebLiveActive = false;
    m_Main->set_web_live_active(false);
    const auto& entry = m_SelectedPreviewEntry;

    if (entry.isOverlay) {
        m_ActiveOverlayPath = entry.path;
        auto img = slint::Image::load_from_path(slint::SharedString(entry.path));
        slint::Image thumb;
        bool hasThumb = LoadOrCreateThumbnail(entry.path, false, thumb);
        for (int i = 0; i < static_cast<int>(m_Screens.size()); ++i) {
            if (!IsScreenTargeted(i)) continue;
            m_Screens[i].overlayName     = entry.title;
            m_Screens[i].overlayPath     = entry.path;
            m_Screens[i].hasOverlayImage = true;
            m_Screens[i].overlayImage    = img;
            m_Screens[i].hasOverlayThumb = hasThumb;
            if (hasThumb) m_Screens[i].overlayThumb = thumb;
        }
        RefreshOverlayQueueModel();
        RefreshOverlayLayers();
        SyncScreenOutputs();
    } else if (entry.isImage) {
        m_VideoQueuePlaying = false;
        m_Main->set_video_queue_playing(false);
        m_CurrentBgPath = entry.path;
        slint::Image img, thumb;
        RenderScaledStaticImage(entry.path, img);
        bool hasThumb = LoadOrCreateThumbnail(entry.path, false, thumb);
        for (int i = 0; i < static_cast<int>(m_Screens.size()); ++i) {
            if (!IsScreenTargeted(i)) continue;
            m_Screens[i].bgName     = entry.title;
            m_Screens[i].bgPath     = entry.path;
            m_Screens[i].hasBgImage = true;
            m_Screens[i].bgIsStatic = true;
            m_Screens[i].bgIsVideo  = false;
            m_Screens[i].bgImage    = img;
            m_Screens[i].hasBgThumb = hasThumb;
            if (hasThumb) m_Screens[i].bgThumb = thumb;
        }
        bool anyVid = false;
        for (const auto& sc : m_Screens) if (sc.bgIsVideo) { anyVid = true; break; }
        if (!anyVid) { m_Player.Stop(); m_HasVideoBg = false; }
        m_HasStaticImage = m_Screens[0].bgIsStatic;
        if (IsScreenTargeted(1) && IsLanRunning()) UpdateLanStaticFrame(img);
        SyncScreenOutputs();
    } else {
        bool isBg = (m_ActiveTab == 3);
        if (!isBg) {
            m_VideoQueuePlaying = false;
            m_Main->set_video_queue_playing(false);
        }
        // Stop hover video decoder & free static image RGBA cache before playing main video
        StopHoverVideoPreview();
        m_StaticSrcPath.clear();
        m_StaticSrcRgba.clear();
        m_StaticSrcRgba.shrink_to_fit();
        m_StaticSrcW = 0;
        m_StaticSrcH = 0;
        m_CurrentBgPath  = entry.path;
        m_HasVideoBg     = entry.isVideo;
        slint::Image thumb;
        bool hasThumb = LoadOrCreateThumbnail(entry.path, entry.isVideo, thumb);
        for (int i = 0; i < static_cast<int>(m_Screens.size()); ++i) {
            if (!IsScreenTargeted(i)) continue;
            m_Screens[i].bgName     = entry.title;
            m_Screens[i].bgPath     = entry.path;
            m_Screens[i].bgIsStatic = false;
            m_Screens[i].bgIsVideo  = entry.isVideo;
            if (i > 0 && i != InspectedScreenIdx()) m_Screens[i].bgImage = slint::Image();
            m_Screens[i].hasBgThumb = hasThumb;
            if (hasThumb) m_Screens[i].bgThumb = thumb;
        }
        m_HasStaticImage = m_Screens[0].bgIsStatic;
        m_Main->set_media_loop(isBg);
        m_Player.Play(entry.path, isBg, isBg);
        ApplyShaders();
        m_Main->set_media_paused(false);
        m_Main->set_media_muted(isBg);
        SyncScreenOutputs();
    }
}

void SlintApp::AddSelectedToVideoQueue() {
    if (!m_HasSelectedPreviewEntry) return;
    pcore::QueueItem e;
    e.category = pcore::QueueCategory::Videos;
    e.title    = m_SelectedPreviewEntry.title;
    e.path     = m_SelectedPreviewEntry.path;
    e.kind     = m_SelectedPreviewEntry.subtitle;
    e.isImage  = m_SelectedPreviewEntry.isImage;
    const bool dup = FindQueueItemByPath(m_ServiceQueue, pcore::QueueCategory::Videos, e.path) != nullptr;
    const std::string label = e.title;
    m_ServiceQueue.Add(std::move(e));
    m_Main->set_queue_category(1);
    RefreshVideoQueueModel();
    ShowToast(dup ? (Tr("Añadido otra vez a la cola de vídeos (ya estaba): ") + label)
                  : (Tr("Añadido a la cola de vídeos: ") + label), dup ? 0 : 1, 1800);
}

void SlintApp::ToggleVideoQueuePlay() {
    if (m_VideoQueuePlaying) {
        if (OutputLockBlocks()) return;
        const pcore::QueueItem* cur = m_ServiceQueue.At(m_ServiceQueue.CurrentIndex(pcore::QueueGroup::Videos));
        const bool queueOnAir = cur && m_CurrentBgPath == cur->path;
        m_ServiceQueue.ClearCurrent(pcore::QueueGroup::Videos);
        ResetVideoQueuePlayback();
        // Quita el fondo de la cola por completo (bgIsVideo, LAN, miniaturas...).
        // Si ya hay otro fondo en vivo, no se toca.
        if (queueOnAir) ClearBackground();
        RefreshVideoQueueModel();
    } else if (m_ServiceQueue.Count(pcore::QueueCategory::Videos) > 0) {
        PlayVideoQueueIndex(0);
    }
}

void SlintApp::PrevVideoQueueItem() {
    if (OutputLockBlocks()) return;
    if (m_ServiceQueue.Count(pcore::QueueCategory::Videos) == 0) return;
    SyncQueueSettingsFromUi();   // el bucle se alterna en la UI sin callback
    PlayVideoQueueIndex(VideoLocal(m_ServiceQueue.Prev(pcore::QueueCategory::Videos)));
}

void SlintApp::NextVideoQueueItem() {
    if (OutputLockBlocks()) return;
    if (m_ServiceQueue.Count(pcore::QueueCategory::Videos) == 0) return;
    SyncQueueSettingsFromUi();
    PlayVideoQueueIndex(VideoLocal(m_ServiceQueue.Next(pcore::QueueCategory::Videos)));
}

// Pasa al siguiente elemento de la cola (fin de vídeo o tiempo de imagen agotado).
void SlintApp::AdvanceVideoQueue() {
    m_VideoQueueImageTimer.stop();
    SyncQueueSettingsFromUi();
    const int nxt = m_ServiceQueue.NextAuto(pcore::QueueCategory::Videos);
    if (nxt >= 0) {
        PlayVideoQueueIndex(VideoLocal(nxt));
    } else {
        m_ServiceQueue.ClearCurrent(pcore::QueueGroup::Videos);
        ResetVideoQueuePlayback();
        RefreshVideoQueueModel();
    }
}

void SlintApp::PlayVideoQueueIndex(int idx) {
    if (OutputLockBlocks()) return;
    const int g = VideoGlobal(idx);
    const pcore::QueueItem* queued = m_ServiceQueue.At(g);
    if (!queued) return;
    EnsureAudienceOutput();
    m_VideoQueuePlaying    = true;
    RequestFastTick();
    m_ServiceQueue.SetCurrent(g);
    m_Main->set_video_queue_playing(true);

    const pcore::QueueItem item = *queued;
    m_CurrentBgPath = item.path;
    slint::Image thumb;
    bool hasThumb = LoadOrCreateThumbnail(item.path, !item.isImage, thumb);

    if (item.isImage) {
        slint::Image img;
        RenderScaledStaticImage(item.path, img);
        for (int i = 0; i < static_cast<int>(m_Screens.size()); ++i) {
            if (!IsScreenTargeted(i)) continue;
            m_Screens[i].bgName     = "Cola: " + item.title;
            m_Screens[i].bgPath     = item.path;
            m_Screens[i].hasBgImage = true;
            m_Screens[i].bgIsStatic = true;
            m_Screens[i].bgIsVideo  = false;
            m_Screens[i].bgImage    = img;
            m_Screens[i].hasBgThumb = hasThumb;
            if (hasThumb) m_Screens[i].bgThumb = thumb;
        }
        bool anyVid = false;
        for (const auto& sc : m_Screens) if (sc.bgIsVideo) { anyVid = true; break; }
        if (!anyVid) { m_Player.Stop(); m_HasVideoBg = false; }
        m_HasStaticImage = m_Screens[0].bgIsStatic;
        if (IsScreenTargeted(1) && IsLanRunning()) UpdateLanStaticFrame(img);
        // Las imágenes no tienen fin: avanzan tras N s (un solo disparo, sin sondeo) si el avance automático está activo.
        if (m_ServiceQueue.AutoAdvance()) {
            const int secs = m_ServiceQueue.ImageSeconds();
            m_VideoQueueImageTimer.start(slint::TimerMode::SingleShot, std::chrono::seconds(secs), [this, idx]() {
                if (m_VideoQueuePlaying && VideoCurrentLocal() == idx && !OutputLockBlocks() && m_ServiceQueue.AutoAdvance()) AdvanceVideoQueue();
            });
        } else {
            m_VideoQueueImageTimer.stop();
        }
    } else {
        m_VideoQueueImageTimer.stop();
        StopHoverVideoPreview();
        m_StaticSrcPath.clear();
        m_StaticSrcRgba.clear();
        m_StaticSrcRgba.shrink_to_fit();
        m_StaticSrcW = 0;
        m_StaticSrcH = 0;
        m_HasVideoBg     = true;
        RequestFastTick();
        for (int i = 0; i < static_cast<int>(m_Screens.size()); ++i) {
            if (!IsScreenTargeted(i)) continue;
            m_Screens[i].bgName     = "Cola: " + item.title;
            m_Screens[i].bgPath     = item.path;
            m_Screens[i].bgIsStatic = false;
            m_Screens[i].bgIsVideo  = true;
            if (i > 0 && i != InspectedScreenIdx()) m_Screens[i].bgImage = slint::Image();
            m_Screens[i].hasBgThumb = hasThumb;
            if (hasThumb) m_Screens[i].bgThumb = thumb;
        }
        m_HasStaticImage = m_Screens[0].bgIsStatic;
        m_Main->set_media_loop(false);
        m_Main->set_media_muted(false);
        m_Main->set_media_paused(false);
        m_Player.Play(item.path, false, false);
    }
    RefreshVideoQueueModel();
    SyncScreenOutputs();
}

void SlintApp::MoveVideoQueueItem(int from, int to) {
    if (m_ServiceQueue.Swap(VideoGlobal(from), VideoGlobal(to))) RefreshVideoQueueModel();
}

void SlintApp::RemoveVideoQueueItem(int idx) {
    const int g = VideoGlobal(idx);
    if (g < 0) return;
    const bool wasCurrent = (m_ServiceQueue.CurrentIndex(pcore::QueueGroup::Videos) == g);
    m_ServiceQueue.Remove(g);
    if (wasCurrent) ResetVideoQueuePlayback();
    RefreshVideoQueueModel();
}

void SlintApp::ClearVideoQueue() {
    m_ServiceQueue.ClearCategory(pcore::QueueCategory::Videos);
    m_ServiceQueue.ClearCurrent(pcore::QueueGroup::Videos);
    ResetVideoQueuePlayback();
    RefreshVideoQueueModel();
}

void SlintApp::RefreshVideoQueueModel() {
    MarkServiceDirty();
    m_VideoQueueModel->clear();
    const int cur = VideoCurrentLocal();
    int local = 0;
    for (const auto& q : m_ServiceQueue.items()) {
        if (q.category != pcore::QueueCategory::Videos) continue;
        VideoQueueItem item;
        item.title   = slint::SharedString(q.title);
        item.path    = slint::SharedString(q.path);
        item.kind    = slint::SharedString(Tr(q.kind.c_str()));
        item.playing = (m_VideoQueuePlaying && local == cur);
        m_VideoQueueModel->push_back(item);
        ++local;
    }
}

void SlintApp::LoadBibleChapter(int bookIdx, int chapterOneBased) {
    if (bookIdx < 0 || bookIdx >= static_cast<int>(m_Bible.books.size())) return;
    const auto& book = m_Bible.books[bookIdx];
    int chapIdx = std::clamp(chapterOneBased - 1, 0, std::max(0, static_cast<int>(book.chapters.size()) - 1));
    if (chapIdx >= static_cast<int>(book.chapters.size())) return;

    m_CurrentBibleChapter = chapIdx + 1;
    const auto& chap = book.chapters[chapIdx];
    m_Main->set_selected_item_title(slint::SharedString(book.name + " " + std::to_string(chap.number)));

    m_SlidesModel->clear();
    m_Main->set_active_slide_index(-1);
    const SavedTextStyle activeSt = !m_Screens.empty() ? StyleOf(0) : SavedTextStyle{};
    const bool autoSplit = (activeSt.textFitMode == 2);

    auto splitVerseToBox = [&activeSt](const std::string& text) -> std::vector<std::string> {
        const float boxW = std::clamp(activeSt.lyricsWidth, 0.15f, 1.0f) * 1280.0f;
        const float boxH = std::clamp(activeSt.lyricsHeight, 0.08f, 1.0f) * 720.0f;
        const float fSz  = std::max(14.0f, activeSt.textSize);
        const int charsPerLine = std::max(12, static_cast<int>(boxW / (fSz * 0.56f)));
        const int maxLines     = std::max(1,  static_cast<int>(boxH / (fSz * 1.32f)));
        const size_t maxChars  = static_cast<size_t>(charsPerLine * maxLines);
        if (text.size() <= maxChars) return { text };

        std::vector<std::string> chunks;
        size_t pos = 0;
        while (pos < text.size()) {
            if (text.size() - pos <= maxChars) {
                chunks.push_back(text.substr(pos));
                break;
            }
            size_t end = pos + maxChars;
            size_t cut = std::string::npos;
            // Prefer sentence or clause punctuation, then space
            for (size_t i = end; i > pos + maxChars / 2; --i) {
                char c = text[i - 1];
                if (c == '.' || c == ';' || c == ':' || c == '?' || c == '!') { cut = i; break; }
            }
            if (cut == std::string::npos) {
                for (size_t i = end; i > pos + maxChars / 3; --i) {
                    if (text[i - 1] == ',' || text[i - 1] == ' ') { cut = i; break; }
                }
            }
            if (cut == std::string::npos) cut = end;
            std::string part = text.substr(pos, cut - pos);
            while (!part.empty() && part.back() == ' ') part.pop_back();
            if (!part.empty()) chunks.push_back(std::move(part));
            pos = cut;
            while (pos < text.size() && text[pos] == ' ') ++pos;
        }
        return chunks.empty() ? std::vector<std::string>{ text } : chunks;
    };

    for (const auto& v : chap.verses) {
        std::string baseRef = book.name + " " + std::to_string(chap.number) + ":" + std::to_string(v.number);
        if (!autoSplit) {
            SlideItem s;
            s.badge     = slint::SharedString(baseRef);
            s.body      = slint::SharedString(v.text);
            s.ref_text  = s.badge;
            s.verse_num = v.number;
            s.edited    = v.edited;
            m_SlidesModel->push_back(s);
        } else {
            auto parts = splitVerseToBox(v.text);
            for (size_t pi = 0; pi < parts.size(); ++pi) {
                SlideItem s;
                std::string badge = (parts.size() > 1)
                    ? (baseRef + " (" + std::to_string(pi + 1) + "/" + std::to_string(parts.size()) + ")")
                    : baseRef;
                s.badge     = slint::SharedString(badge);
                s.body      = slint::SharedString(parts[pi]);
                s.ref_text  = slint::SharedString(baseRef);
                s.verse_num = v.number;
                s.edited    = v.edited;
                m_SlidesModel->push_back(s);
            }
        }
    }
    m_Main->set_bible_breadcrumb_book(slint::SharedString(book.name));
    // Capítulo nuevo: la selección múltiple empieza vacía.
    m_BibleSelAnchor = m_BibleSelCursor = -1;
    SetBibleSelection({}, false);
    UpdateBibleLiveIndex();
}

void SlintApp::ScanMedia(bool backgroundsOnly) {
    std::vector<fs::path> dirs;
    std::error_code dirEc;
    if (backgroundsOnly) {
        // Carpeta EXCLUSIVA de Fondos (igual que LayersBgTab::BgRootDir en ImGui)
        fs::path bgDir = Utf8ToFsPath(ProyecThor::GetAssetsPath()) / "backgrounds";
        fs::create_directories(bgDir, dirEc);
        dirs = { bgDir };
        for (const auto& customDir : m_BgScanFolders) {
            if (!customDir.empty()) dirs.emplace_back(Utf8ToFsPath(customDir));
        }
    } else {
        // Carpetas EXCLUSIVAS de Multimedia (SOLO Videos e Imágenes — Música tiene su propio panel!)
        dirs = {
            Utf8ToFsPath(ProyecThor::VideosPath()),
            Utf8ToFsPath(ProyecThor::ImagesPath())
        };
        for (const auto& customDir : m_MediaScanFolders) {
            if (!customDir.empty()) dirs.emplace_back(Utf8ToFsPath(customDir));
        }
    }

    const auto& videoExts = VideoExtensions();
    const auto& imageExts = ImageExtensions();

    std::unordered_set<std::string> seen;
    for (const auto& dir : dirs) {
        std::error_code ec;
        if (!fs::exists(dir, ec) || !fs::is_directory(dir, ec)) continue;
        // skip_permission_denied + increment(ec): una carpeta sin permiso no aborta el escaneo.
        std::error_code itEc;
        for (fs::recursive_directory_iterator rit(dir, fs::directory_options::skip_permission_denied, itEc), ritEnd;
             !itEc && rit != ritEnd; rit.increment(itEc)) {
            const auto& entry = *rit;
            if (!entry.is_regular_file(ec)) continue;
            bool isVid = HasExtension(entry.path(), videoExts);
            bool isImg = HasExtension(entry.path(), imageExts);
            if (!isVid && !isImg) continue;

            std::string fullPath = PathToUtf8(entry.path());
            if (!seen.insert(fullPath).second) continue;

            MediaEntry m;
            m.title    = PathToUtf8(entry.path().stem());
            m.subtitle = isVid ? "Video" : "Imagen";
            m.path     = fullPath;
            m.isVideo  = isVid;
            m.isImage  = isImg;
            m.isAudio  = false;
            m.mtime    = EntryMtime(entry);
            m_AllEntries.push_back(std::move(m));
        }
    }

    SortEntriesByTitle(m_AllEntries);
}

void SlintApp::ScanOverlays() {
    std::vector<fs::path> dirs = {
        fs::path(ProyecThor::OverlaysPath()),
        fs::path("assets/overlays")
    };

    for (const auto& dir : dirs) {
        std::error_code ec;
        if (!fs::exists(dir, ec) || !fs::is_directory(dir, ec)) continue;
        for (const auto& entry : fs::directory_iterator(dir, ec)) {
            if (!entry.is_regular_file(ec)) continue;
            if (!HasExtension(entry.path(), { ".png", ".webp" })) continue;

            MediaEntry m;
            m.title     = PathToUtf8(entry.path().stem());
            m.subtitle  = "Overlay PNG";
            m.path      = PathToUtf8(entry.path());
            m.isOverlay = true;
            m_AllEntries.push_back(std::move(m));
        }
    }
}

// ── Actualizaciones (GitHub Releases) ───────────────────────────────────────
// Repositorio oficial. Las betas se publican como "pre-release", que el
// endpoint /releases/latest ignora: por eso se lista /releases y se compara.
static constexpr const char* kGitHubRepo = "TheVixcho/ProyecThor";

namespace {
// Versión semántica simplificada: 1.0.0, 1.0.0-beta, 1.0.0-beta.3, v1.2.0-rc.1
struct SemVer {
    int major = 0, minor = 0, patch = 0;
    std::string pre;   // "" = estable (mayor que cualquier pre-release)
    int preNum = 0;
    bool ok = false;
};

SemVer ParseSemVer(std::string v) {
    SemVer r;
    if (!v.empty() && (v[0] == 'v' || v[0] == 'V')) v.erase(0, 1);
    const size_t dash = v.find('-');
    const std::string core = v.substr(0, dash);
    if (std::sscanf(core.c_str(), "%d.%d.%d", &r.major, &r.minor, &r.patch) < 2) return r;
    r.ok = true;
    if (dash != std::string::npos) {
        std::string pre = v.substr(dash + 1);
        const size_t dot = pre.find('.');
        if (dot != std::string::npos) {
            r.preNum = std::atoi(pre.c_str() + dot + 1);
            pre = pre.substr(0, dot);
        }
        std::transform(pre.begin(), pre.end(), pre.begin(),
                       [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
        r.pre = pre;
    }
    return r;
}

// <0 si a < b, 0 si iguales, >0 si a > b
int CompareSemVer(const SemVer& a, const SemVer& b) {
    if (a.major != b.major) return a.major - b.major;
    if (a.minor != b.minor) return a.minor - b.minor;
    if (a.patch != b.patch) return a.patch - b.patch;
    if (a.pre.empty() != b.pre.empty()) return a.pre.empty() ? 1 : -1;
    if (a.pre != b.pre) return a.pre < b.pre ? -1 : 1;   // alpha < beta < rc
    return a.preNum - b.preNum;
}
} // namespace

namespace {
// Markdown de las notas de un release → texto plano legible en la UI.
// El workflow marca la sección curada de cada idioma: <!--notes:es--> … <!--/notes-->.
std::string ReleaseNotesToPlain(std::string md, const std::string& lang) {
    auto section = [&](const std::string& l) -> std::string {
        const std::string open = "<!--notes:" + l + "-->", close = "<!--/notes-->";
        const size_t a = md.find(open);
        if (a == std::string::npos) return {};
        const size_t b = md.find(close, a);
        return md.substr(a + open.size(), b == std::string::npos ? std::string::npos : b - a - open.size());
    };
    std::string chosen = section(lang);
    if (chosen.empty()) chosen = section(lang == "en" ? "es" : "en");
    if (!chosen.empty()) md = chosen;
    std::istringstream in(md);
    std::string line, out;
    while (std::getline(in, line)) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        size_t h = 0;
        while (h < line.size() && line[h] == '#') ++h;
        if (h > 0) { while (h < line.size() && line[h] == ' ') ++h; line = line.substr(h); }
        for (const char* tok : {"**", "`"}) {
            const std::string t = tok;
            for (size_t pos; (pos = line.find(t)) != std::string::npos;) line.erase(pos, t.size());
        }
        if (line.rfind("- ", 0) == 0 || line.rfind("* ", 0) == 0) line = "• " + line.substr(2);
        out += line + "\n";
    }
    while (!out.empty() && (out.back() == '\n' || out.back() == ' ')) out.pop_back();
    if (out.size() > 4000) { out.resize(4000); out += "…"; }
    return out;
}

// Respaldo si el release no trae notas: primera línea de cada commit entre dos versiones.
// Un tag/repo de GitHub solo puede contener estos caracteres; cualquier otra cosa
// (comillas, $, `, espacios...) se rechaza antes de llegar a un comando de shell.
bool IsSafeGitToken(const std::string& t) {
    if (t.empty() || t.size() > 64) return false;
    return std::all_of(t.begin(), t.end(), [](unsigned char c) {
        return std::isalnum(c) || c == '.' || c == '_' || c == '-' || c == '+' || c == '/';
    });
}

std::string CommitsBetweenTags(const std::string& repo, const std::string& fromTag, const std::string& toTag) {
    if (!IsSafeGitToken(repo) || !IsSafeGitToken(fromTag) || !IsSafeGitToken(toTag)) return {};
    const std::string api = "https://api.github.com/repos/" + repo + "/compare/" + fromTag + "..." + toTag;
#ifdef _WIN32
    const std::string cmd = "curl -fsSL --max-time 15 -H \"User-Agent: ProyecThor\" \"" + api + "\" 2>nul";
#else
    const std::string cmd = "curl -fsSL --max-time 15 -H \"User-Agent: ProyecThor\" \"" + api + "\" 2>/dev/null";
#endif
    const std::string resp = RunCommandCapture(cmd);
    if (resp.empty()) return {};
    std::string out;
    try {
        const auto j = nlohmann::json::parse(resp);
        int n = 0;
        for (const auto& c : j.value("commits", nlohmann::json::array())) {
            if (c.value("parents", nlohmann::json::array()).size() > 1) continue;   // merges
            std::string msg = c["commit"].value("message", "");
            msg = msg.substr(0, msg.find('\n'));
            for (const char* tag : {" [skip release]", " [no release]"}) {
                const std::string t = tag;
                if (size_t pos = msg.find(t); pos != std::string::npos) msg.erase(pos, t.size());
            }
            if (msg.empty()) continue;
            out += "• " + msg + "\n";
            if (++n >= 40) break;
        }
    } catch (...) { return {}; }
    while (!out.empty() && out.back() == '\n') out.pop_back();
    return out;
}
} // namespace

void SlintApp::CheckGitHubUpdatesAsync() {
    const bool en = (m_UiLanguage == "en");
    m_Main->set_update_status(slint::SharedString(
        std::string(en ? "Checking GitHub Releases (" : "Consultando GitHub Releases (") + kGitHubRepo + ")..."));
    slint::ComponentWeakHandle<MainWindow> weakMain(m_Main);
    auto alive = m_AppAliveFlag;

    SpawnTracked([this, alive, weakMain, en]() {
        const std::string repo = kGitHubRepo;
        const std::string api  = "https://api.github.com/repos/" + repo + "/releases?per_page=30";
#ifdef _WIN32
        const std::string cmd = "curl -fsSL --max-time 15 -H \"User-Agent: ProyecThor\" "
                                "-H \"Accept: application/vnd.github+json\" \"" + api + "\" 2>nul";
#else
        const std::string cmd = "curl -fsSL --max-time 15 -H \"User-Agent: ProyecThor\" "
                                "-H \"Accept: application/vnd.github+json\" \"" + api + "\" 2>/dev/null";
#endif
        const std::string resp = RunCommandCapture(cmd);

        const SemVer current = ParseSemVer(PROYECTHOR_VERSION_STRING);
        // Quien usa una beta también recibe betas; las versiones estables solo ven estables.
        const bool wantPre = !current.pre.empty();

        std::string msg;
        bool newer = false;
        std::string newTag, pageUrl, notes;
        ProyecThor::Update::Asset asset;
        if (resp.empty()) {
            msg = en ? "Could not reach github.com/" + repo + " (no internet or API limit)."
                     : "No se pudo conectar con github.com/" + repo + " (sin internet o límite de la API).";
        } else {
            try {
                auto list = nlohmann::json::parse(resp);
                const nlohmann::json* best = nullptr;
                SemVer bestVer;
                if (list.is_array()) {
                    for (const auto& rel : list) {
                        if (rel.value("draft", false)) continue;
                        if (rel.value("prerelease", false) && !wantPre) continue;
                        const std::string relTag = rel.value("tag_name", "");
                        SemVer v = ParseSemVer(relTag);
                        if (!v.ok || !IsSafeGitToken(relTag)) continue;   // tag con caracteres raros: se ignora
                        if (!best || CompareSemVer(v, bestVer) > 0) { best = &rel; bestVer = v; }
                    }
                }
                if (!best) {
                    msg = en ? "No versions published yet at github.com/" + repo + "/releases."
                             : "Aún no hay versiones publicadas en github.com/" + repo + "/releases.";
                } else {
                    const std::string tag  = best->value("tag_name", "");
                    const std::string name = best->value("name", tag);
                    const std::string url  = best->value("html_url", "https://github.com/" + repo + "/releases");
                    const bool isPre = best->value("prerelease", false);
                    if (!current.ok || CompareSemVer(bestVer, current) > 0) {
                        newer = true;
                        msg = en ? std::string("New ") + (isPre ? "beta " : "") + "version available: " + name + " — " + url
                                 : std::string(Tr("Nueva versión ")) + (isPre ? "beta " : "") + "disponible: " + name + " — " + url;
                        newTag  = tag;
                        pageUrl = url;
                        notes   = ReleaseNotesToPlain(best->value("body", ""), en ? "en" : "es");
                        if (notes.empty() && current.ok)
                            notes = CommitsBetweenTags(repo, "v" + std::string(PROYECTHOR_VERSION_STRING), tag);
                        for (const auto& a : best->value("assets", nlohmann::json::array())) {
                            const std::string file = a.value("name", "");
                            if (!ProyecThor::Update::IsAssetForThisPlatform(file)) continue;
                            asset.name = file;
                            asset.url  = a.value("browser_download_url", "");
                            asset.size = a.value("size", std::uint64_t{0});
                            const auto digest = a.find("digest");
                            if (digest != a.end() && digest->is_string()) {
                                const std::string d = digest->get<std::string>();
                                if (d.rfind("sha256:", 0) == 0) asset.sha256 = d.substr(7);
                            }
                            break;
                        }
                    } else {
                        msg = (en ? "You already have the latest version (v" : "Ya tienes la versión más reciente (v")
                              + std::string(PROYECTHOR_VERSION_STRING) + ").";
                    }
                }
            } catch (...) {
                msg = en ? "Unexpected response from the GitHub Releases API."
                         : Tr("Respuesta inesperada de la API de GitHub Releases.");
            }
        }

        slint::invoke_from_event_loop([this, alive, weakMain, msg, newer, newTag, pageUrl, asset, notes, en]() {
            if (alive && !alive->load(std::memory_order_acquire)) return;
            auto locked = weakMain.lock();
            if (!locked) return;
            (*locked)->set_update_status(slint::SharedString(msg));
            (*locked)->set_update_available(newer);
            // No pisar una descarga en curso.
            if (!newer || m_UpdateCancel) return;
            m_UpdateTag     = newTag;
            m_UpdatePageUrl = pageUrl;
            m_UpdateAsset   = asset;
            // El instalador exige un SHA-256 (64 hex) del asset: sin él no se instala solo
            // y se ofrece la descarga manual desde la página de la versión.
            const bool shaOk = asset.sha256.size() == 64 &&
                std::all_of(asset.sha256.begin(), asset.sha256.end(),
                            [](unsigned char c) { return std::isxdigit(c) != 0; });
            const bool automatic = !asset.url.empty() && shaOk && ProyecThor::Update::CanSelfInstall();
            (*locked)->set_update_version(slint::SharedString(newTag));
            (*locked)->set_update_notes(slint::SharedString(notes));
            (*locked)->set_update_automatic(automatic);
            (*locked)->set_update_stage(0);
            (*locked)->set_update_detail(slint::SharedString(automatic
                ? (en ? "It will be downloaded, installed and ProyecThor will restart."
                      : Tr("Se descargará, se instalará y ProyecThor se reiniciará."))
                : (!asset.url.empty() && !shaOk && ProyecThor::Update::CanSelfInstall())
                ? (en ? "This release has no published SHA-256 checksum, so it cannot be installed automatically. Download it manually from the release page: " + pageUrl
                      : "Esta versión no publica su suma SHA-256, así que no se instala sola. Descárgala manualmente desde la página de la versión: " + pageUrl)
                : (en ? "This installation cannot update itself. Download it from the release page."
                      : Tr("Esta instalación no puede actualizarse sola. Descárgala desde la página de la versión."))));
            // En plena proyección no se interrumpe: queda el botón de la barra superior.
            if (!m_ProjectorVisible && !m_StageVisible) (*locked)->set_update_modal_open(true);
        });
    });
}

void SlintApp::StartUpdate() {
    const bool en = (m_UiLanguage == "en");
    if (m_UpdateCancel) return;
    if (!ProyecThor::Update::CanSelfInstall() || m_UpdateAsset.url.empty()) return;
    if (m_UpdateAsset.sha256.size() != 64) {   // sin checksum no se instala: enlace manual
        m_Main->set_update_stage(3);
        m_Main->set_update_detail(slint::SharedString(
            (en ? "No SHA-256 checksum published for this release. Download it manually: "
                : "Esta versión no publica su suma SHA-256. Descárgala manualmente: ") + m_UpdatePageUrl));
        return;
    }
    if (m_ProjectorVisible || m_StageVisible) {
        m_Main->set_update_stage(3);
        m_Main->set_update_detail(en ? "Close the projection outputs before updating."
                                     : Tr("Cierra las salidas de proyección antes de actualizar."));
        return;
    }
    m_Main->set_update_stage(1);
    m_Main->set_update_progress(0.f);
    m_Main->set_update_detail(en ? "Connecting..." : "Conectando...");

    auto cancel = std::make_shared<std::atomic<bool>>(false);
    m_UpdateCancel = cancel;
    auto alive = m_AppAliveFlag;
    slint::ComponentWeakHandle<MainWindow> weakMain(m_Main);
    const auto asset = m_UpdateAsset;

    SpawnTracked([this, alive, cancel, weakMain, asset, en]() {
        int lastPct = -1;
        std::string error;
        const std::string file = ProyecThor::Update::Download(asset, [&](float p) {
            if (cancel->load() || (alive && !alive->load(std::memory_order_acquire))) return false;
            const int pct = static_cast<int>(p * 100.f);
            if (pct != lastPct) {
                lastPct = pct;
                slint::invoke_from_event_loop([weakMain, cancel, p, pct, en]() {
                    auto locked = weakMain.lock();
                    if (!locked || cancel->load()) return;
                    (*locked)->set_update_progress(p);
                    (*locked)->set_update_detail(slint::SharedString(
                        std::string(en ? "Downloading... " : "Descargando... ") + std::to_string(pct) + " %"));
                });
            }
            return true;
        }, error);

        slint::invoke_from_event_loop([this, alive, cancel, weakMain, file, error, en]() {
            if (alive && !alive->load(std::memory_order_acquire)) return;
            auto locked = weakMain.lock();
            if (!locked) return;
            m_UpdateCancel.reset();   // solo aquí: hasta ahora no puede empezar otra descarga
            if (cancel->load()) return;

            std::string problem = error;
            if (!file.empty() && (m_ProjectorVisible || m_StageVisible)) {
                problem = en ? "A projection output was opened: close it and try again."
                             : Tr("Se abrió una salida de proyección: ciérrala y vuelve a intentarlo.");
            } else if (!file.empty()) {
                (*locked)->set_update_stage(2);
                (*locked)->set_update_detail(en ? "Installing. ProyecThor will close and reopen."
                                                : Tr("Instalando. ProyecThor se cerrará y volverá a abrirse."));
                if (ProyecThor::Update::LaunchInstaller(file, problem)) {
                    // Margen para que se vea el mensaje; el estado se guarda al salir.
                    slint::Timer::single_shot(std::chrono::milliseconds(1200), [this]() {
                        m_Projector->hide();
                        m_Stage->hide();
                        m_Main->hide();
                        slint::quit_event_loop();
                    });
                    return;
                }
            }
            (*locked)->set_update_stage(3);
            (*locked)->set_update_detail(slint::SharedString(problem));
            (*locked)->set_update_modal_open(true);
        });
    });
}

// Etiqueta de estrofa en una línea sola: "[Coro]", "[Verso 2]", "Puente", "Coro:", "Verso 2"...
// Devuelve la etiqueta limpia o "" si la línea es letra normal.
static std::string SongSectionLabel(const std::string& rawLine) {
    std::string t = rawLine;
    while (!t.empty() && (t.front() == ' ' || t.front() == '\t')) t.erase(t.begin());
    while (!t.empty() && (t.back() == ' ' || t.back() == '\t')) t.pop_back();
    if (t.size() < 2 || t.size() > 40) return "";
    if (t.front() == '[' && t.back() == ']') {
        std::string inner = t.substr(1, t.size() - 2);
        while (!inner.empty() && inner.front() == ' ') inner.erase(inner.begin());
        while (!inner.empty() && inner.back() == ' ') inner.pop_back();
        return inner;
    }
    std::string body = t;
    if (body.back() == ':') body.pop_back();
    // Quitar número final ("Verso 2", "Coro 1", "Estrofa 3x")
    std::string word = SlintApp::FoldKey(body);
    while (!word.empty() && (std::isdigit(static_cast<unsigned char>(word.back())) || word.back() == ' ' ||
                             word.back() == 'x' || word.back() == '.')) word.pop_back();
    static const char* kNames[] = { "coro", "estribillo", "verso", "estrofa", "puente", "pre-coro", "precoro",
                                    "pre coro", "intro", "introduccion", "outro", "final", "interludio",
                                    "chorus", "verse", "bridge", "pre-chorus", "prechorus", "tag", "vamp" };
    for (const char* n : kNames) {
        if (word == n) return body;
    }
    return "";
}

std::vector<std::string> SlintApp::ParseSongStanzas(const std::string& path, std::vector<std::string>* outLabels) {
    std::vector<std::string> stanzas;
    if (outLabels) outLabels->clear();
    std::ifstream f(Utf8ToFsPath(path));
    if (!f.is_open()) return stanzas;

    std::string line, current, pendingLabel;
    bool inHeader = true;
    while (std::getline(f, line)) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        bool blank = line.find_first_not_of(" \t") == std::string::npos;
        if (inHeader && !blank) {
            std::string low = ToLowerUtf8(line);
            if (low.rfind("autor:", 0) == 0 || low.rfind("author:", 0) == 0 ||
                low.rfind("artista:", 0) == 0 || low.rfind("titulo:", 0) == 0 ||
                low.rfind("título:", 0) == 0 || low.rfind("title:", 0) == 0) {
                continue; // skip metadata header lines so they don't project as lyrics
            }
        }
        inHeader = false;
        if (blank) {
            if (!current.empty()) {
                stanzas.push_back(current);
                if (outLabels) outLabels->push_back(pendingLabel);
                pendingLabel.clear();
                current.clear();
            }
        } else {
            // Una etiqueta al inicio de la estrofa nombra la estrofa y no se proyecta.
            if (current.empty()) {
                std::string lbl = SongSectionLabel(line);
                if (!lbl.empty()) { pendingLabel = lbl; continue; }
            }
            if (!current.empty()) current += "\n";
            current += line;
        }
    }
    if (!current.empty()) {
        stanzas.push_back(current);
        if (outLabels) outLabels->push_back(pendingLabel);
    }
    return stanzas;
}

std::string SlintApp::FormatTimeMs(int64_t ms) {
    if (ms < 0) ms = 0;
    int64_t totalSec = ms / 1000;
    int64_t mins = totalSec / 60;
    int64_t secs = totalSec % 60;
    std::ostringstream oss;
    oss << std::setw(2) << std::setfill('0') << mins << ":"
        << std::setw(2) << std::setfill('0') << secs;
    return oss.str();
}

std::string SlintApp::FormatCountdownSec(int totalSec) {
    if (totalSec < 0) totalSec = 0;
    int mins = totalSec / 60;
    int secs = totalSec % 60;
    std::ostringstream oss;
    oss << std::setw(2) << std::setfill('0') << mins << ":"
        << std::setw(2) << std::setfill('0') << secs;
    return oss.str();
}

std::string SlintApp::ToLowerUtf8(const std::string& s) {
    std::string out;
    out.reserve(s.size());
    for (size_t i = 0; i < s.size(); ++i) {
        unsigned char c = static_cast<unsigned char>(s[i]);
        if (c < 0x80) {
            out.push_back(static_cast<char>(std::tolower(c)));
        } else if (c == 0xC3 && i + 1 < s.size()) {
            unsigned char c2 = static_cast<unsigned char>(s[i + 1]);
            if (c2 >= 0x80 && c2 <= 0x9E && c2 != 0x97) {
                c2 = static_cast<unsigned char>(c2 + 0x20);
            }
            out.push_back(static_cast<char>(c));
            out.push_back(static_cast<char>(c2));
            ++i;
        } else {
            out.push_back(static_cast<char>(c));
        }
    }
    return out;
}

// Clave para ordenar/buscar sin distinguir mayúsculas ni acentos (Latin-1 en UTF-8).
// La ñ se conserva como letra propia ("n~": va después de la n al ordenar).
std::string SlintApp::FoldKey(const std::string& s) {
    std::string out;
    out.reserve(s.size());
    for (size_t i = 0; i < s.size(); ++i) {
        unsigned char c = static_cast<unsigned char>(s[i]);
        if (c < 0x80) {
            out.push_back(static_cast<char>(std::tolower(c)));
        } else if (c == 0xC3 && i + 1 < s.size()) {
            unsigned char c2 = static_cast<unsigned char>(s[i + 1]);
            ++i;
            if (c2 >= 0x80 && c2 <= 0x9E && c2 != 0x97) c2 = static_cast<unsigned char>(c2 + 0x20);
            char base = 0;
            if (c2 >= 0xA0 && c2 <= 0xA5) base = 'a';
            else if (c2 == 0xA7) base = 'c';
            else if (c2 >= 0xA8 && c2 <= 0xAB) base = 'e';
            else if (c2 >= 0xAC && c2 <= 0xAF) base = 'i';
            else if (c2 == 0xB1) { out += "n~"; continue; }
            else if ((c2 >= 0xB2 && c2 <= 0xB6) || c2 == 0xB8) base = 'o';
            else if (c2 >= 0xB9 && c2 <= 0xBC) base = 'u';
            else if (c2 == 0xBD || c2 == 0xBF) base = 'y';
            if (base) out.push_back(base);
            else { out.push_back(static_cast<char>(c)); out.push_back(static_cast<char>(c2)); }
        } else {
            out.push_back(static_cast<char>(c));
        }
    }
    return out;
}

void SlintApp::SortEntriesByTitle(std::vector<MediaEntry>& v) {
    std::vector<std::pair<std::string, size_t>> keys;
    keys.reserve(v.size());
    for (size_t i = 0; i < v.size(); ++i) keys.emplace_back(FoldKey(v[i].title), i);
    std::stable_sort(keys.begin(), keys.end(),
                     [](const auto& a, const auto& b) { return a.first < b.first; });
    std::vector<MediaEntry> sorted;
    sorted.reserve(v.size());
    for (const auto& k : keys) sorted.push_back(std::move(v[k.second]));
    v = std::move(sorted);
}

// ── 14 Themes migrated from ImGui ────────────────────────────────────────────
void SlintApp::ApplyThemePreset(int idx) {
    m_ActiveThemeIdx = std::clamp(idx, 0, 16);
    m_Main->set_active_theme_idx(m_ActiveThemeIdx);
    m_Main->set_christmas_mode(m_ActiveThemeIdx == 14);
    // Temas con fondo animado "shift" (gradiente que respira estilo Spotify/Aurora)
    m_Main->set_theme_animated(m_ActiveThemeIdx == 15 || m_ActiveThemeIdx == 16);
    m_Main->set_theme_anim_variant(m_ActiveThemeIdx == 16 ? 1 : 0);

    auto col = [](float r, float g, float b, float a = 1.0f) {
        auto cl = [](float v) -> uint8_t {
            return static_cast<uint8_t>(std::clamp(v * 255.0f, 0.0f, 255.0f));
        };
        return slint::Color::from_argb_uint8(cl(a), cl(r), cl(g), cl(b));
    };

    auto& th = m_Main->global<Theme>();

    struct Palette {
        float base[3], s0[3], s1[3], s2[3], s3[3];
        float acc[3], accL[3], txt[3], txtD[3];
        bool  lightTheme;
    };

    static const Palette kPalettes[17] = {
        // 0: Adwaita oscuro (libadwaita: ventana #242424, vista #1e1e1e, cabecera #303030, acento #3584e4)
        {{0.118f,0.118f,0.118f},{0.141f,0.141f,0.141f},{0.188f,0.188f,0.188f},{0.220f,0.220f,0.220f},{0.267f,0.267f,0.267f},
         {0.208f,0.518f,0.894f},{0.471f,0.682f,0.929f},{1.000f,1.000f,1.000f},{0.604f,0.600f,0.588f}, false},
        // 1: Adwaita claro (ventana #fafafa, tarjetas blancas, acento #3584e4)
        {{0.965f,0.961f,0.957f},{1.000f,1.000f,1.000f},{0.980f,0.980f,0.980f},{0.922f,0.922f,0.922f},{0.871f,0.867f,0.855f},
         {0.208f,0.518f,0.894f},{0.110f,0.443f,0.847f},{0.141f,0.141f,0.157f},{0.369f,0.361f,0.392f}, true},
        // 2: Naranja y Negro
        {{0.050f,0.045f,0.040f},{0.080f,0.065f,0.045f},{0.110f,0.085f,0.060f},{0.140f,0.105f,0.070f},{0.170f,0.130f,0.090f},
         {0.78f,0.44f,0.12f},{0.88f,0.58f,0.25f},{0.92f,0.88f,0.82f},{0.70f,0.55f,0.40f}, false},
        // 3: Jazz
        {{0.09f,0.05f,0.07f},{0.13f,0.07f,0.10f},{0.17f,0.09f,0.13f},{0.22f,0.12f,0.17f},{0.27f,0.15f,0.20f},
         {0.72f,0.55f,0.26f},{0.84f,0.68f,0.38f},{0.90f,0.86f,0.80f},{0.70f,0.56f,0.51f}, false},
        // 4: Ko-fi
        {{0.93f,0.90f,0.85f},{0.95f,0.92f,0.87f},{0.96f,0.96f,0.94f},{0.88f,0.82f,0.74f},{0.83f,0.75f,0.66f},
         {0.85f,0.42f,0.42f},{0.90f,0.55f,0.55f},{0.20f,0.13f,0.10f},{0.45f,0.35f,0.30f}, true},
        // 5: Deadlock
        {{0.045f,0.065f,0.055f},{0.060f,0.095f,0.080f},{0.080f,0.125f,0.105f},{0.100f,0.155f,0.130f},{0.130f,0.195f,0.160f},
         {0.42f,0.70f,0.32f},{0.55f,0.80f,0.45f},{0.85f,0.90f,0.86f},{0.58f,0.70f,0.62f}, false},
        // 6: Galaxia
        {{0.045f,0.038f,0.075f},{0.065f,0.050f,0.125f},{0.090f,0.068f,0.170f},{0.120f,0.092f,0.220f},{0.155f,0.118f,0.280f},
         {0.55f,0.38f,0.80f},{0.68f,0.52f,0.90f},{0.88f,0.86f,0.94f},{0.62f,0.58f,0.75f}, false},
        // 7: Mek (Catppuccin Mocha)
        {{0.118f,0.118f,0.180f},{0.165f,0.169f,0.235f},{0.192f,0.196f,0.267f},{0.271f,0.278f,0.353f},{0.345f,0.357f,0.439f},
         {0.537f,0.706f,0.980f},{0.706f,0.745f,0.996f},{0.804f,0.839f,0.957f},{0.651f,0.678f,0.784f}, false},
        // 8: Cyberpunk Neón
        {{0.043f,0.047f,0.086f},{0.071f,0.075f,0.141f},{0.102f,0.110f,0.200f},{0.141f,0.149f,0.271f},{0.180f,0.192f,0.349f},
         {0.000f,0.920f,0.980f},{1.000f,0.150f,0.550f},{0.900f,1.000f,1.000f},{0.480f,0.600f,0.670f}, false},
        // 9: Emerald Studio
        {{0.027f,0.063f,0.051f},{0.047f,0.094f,0.078f},{0.071f,0.141f,0.118f},{0.102f,0.188f,0.157f},{0.133f,0.251f,0.212f},
         {0.063f,0.725f,0.506f},{0.204f,0.827f,0.600f},{0.900f,0.970f,0.940f},{0.430f,0.610f,0.530f}, false},
        // 10: Crimson Velvet
        {{0.059f,0.024f,0.031f},{0.090f,0.039f,0.055f},{0.133f,0.063f,0.082f},{0.180f,0.086f,0.110f},{0.239f,0.110f,0.145f},
         {0.937f,0.267f,0.267f},{0.973f,0.443f,0.443f},{1.000f,0.900f,0.900f},{0.650f,0.420f,0.450f}, false},
        // 11: Midnight Blue
        {{0.020f,0.031f,0.067f},{0.039f,0.059f,0.122f},{0.063f,0.090f,0.180f},{0.094f,0.133f,0.247f},{0.129f,0.176f,0.322f},
         {0.220f,0.741f,0.973f},{0.490f,0.827f,0.988f},{0.878f,0.949f,0.996f},{0.450f,0.540f,0.650f}, false},
        // 12: Amethyst Violet
        {{0.039f,0.020f,0.071f},{0.067f,0.035f,0.122f},{0.106f,0.059f,0.180f},{0.149f,0.086f,0.251f},{0.200f,0.118f,0.329f},
         {0.659f,0.333f,0.969f},{0.753f,0.518f,0.988f},{0.953f,0.910f,1.000f},{0.576f,0.463f,0.659f}, false},
        // 13: Titanium Silver
        {{0.055f,0.059f,0.071f},{0.078f,0.086f,0.102f},{0.106f,0.118f,0.141f},{0.137f,0.153f,0.184f},{0.176f,0.196f,0.235f},
         {0.620f,0.680f,0.760f},{0.820f,0.860f,0.900f},{0.945f,0.961f,0.976f},{0.500f,0.560f,0.640f}, false},
        // 14: Navideño (Verde pino profundo + acento rojo/dorado festivo)
        {{0.020f,0.055f,0.035f},{0.035f,0.082f,0.055f},{0.050f,0.110f,0.075f},{0.070f,0.140f,0.098f},{0.095f,0.175f,0.125f},
         {0.863f,0.196f,0.212f},{0.953f,0.792f,0.388f},{0.965f,0.969f,0.957f},{0.620f,0.722f,0.655f}, false},
        // 15: DarkShift (Negro profundo + verde Spotify, fondo animado)
        {{0.027f,0.031f,0.027f},{0.055f,0.063f,0.055f},{0.082f,0.094f,0.082f},{0.110f,0.125f,0.110f},{0.145f,0.165f,0.145f},
         {0.114f,0.843f,0.376f},{0.306f,0.906f,0.506f},{0.945f,0.969f,0.949f},{0.584f,0.651f,0.600f}, false},
        // 16: AuroraShift (Azul noche + violeta/cian aurora, fondo animado)
        {{0.027f,0.031f,0.067f},{0.051f,0.055f,0.110f},{0.075f,0.082f,0.157f},{0.106f,0.114f,0.212f},{0.145f,0.157f,0.278f},
         {0.400f,0.431f,0.961f},{0.545f,0.792f,0.980f},{0.933f,0.945f,0.996f},{0.584f,0.616f,0.737f}, false},
    };

    const auto& p = kPalettes[m_ActiveThemeIdx];
    // Los presets Adwaita (0 y 1) son planos y opacos, como libadwaita: sin cristal ni brillo.
    const bool flat = m_ActiveThemeIdx <= 1;
    const bool glass = m_EnableGlassTranslucency && !flat;
    const bool sheen = m_EnableGlassSheen && !flat;
    const float aS0 = glass ? 0.84f : 1.0f;
    const float aS1 = glass ? (p.lightTheme ? 0.80f : 0.78f) : 1.0f;
    const float aS2 = glass ? (p.lightTheme ? 0.84f : 0.82f) : 1.0f;
    const float aS3 = glass ? 0.88f : 1.0f;
    const float aGl = glass ? (p.lightTheme ? 0.80f : 0.78f) : 1.0f;

    th.set_bg_root(col(p.base[0], p.base[1], p.base[2]));
    th.set_bg_surface_0(col(p.s0[0], p.s0[1], p.s0[2], aS0));
    th.set_bg_surface_1(col(p.s1[0], p.s1[1], p.s1[2], aS1));
    th.set_bg_surface_2(col(p.s2[0], p.s2[1], p.s2[2], aS2));
    th.set_bg_surface_hover(col(p.s3[0], p.s3[1], p.s3[2], aS3));
    th.set_bg_glass(col(p.s0[0], p.s0[1], p.s0[2], aGl));
    th.set_bg_input(col(p.base[0], p.base[1], p.base[2], glass ? 0.85f : 1.0f));
    th.set_accent(col(p.acc[0], p.acc[1], p.acc[2]));
    th.set_accent_strong(col(p.accL[0], p.accL[1], p.accL[2]));
    th.set_accent_soft(col(p.acc[0], p.acc[1], p.acc[2], 0.20f));
    th.set_border_accent(col(p.acc[0], p.acc[1], p.acc[2], 0.62f));
    th.set_text_primary(col(p.txt[0], p.txt[1], p.txt[2]));
    th.set_text_secondary(col(p.txtD[0], p.txtD[1], p.txtD[2]));

    if (p.lightTheme) {
        th.set_border_subtle(col(0, 0, 0, 0.11f));
        th.set_border_medium(col(0, 0, 0, 0.22f));
        th.set_glass_rim_top(col(1, 1, 1, sheen ? 0.72f : 0.0f));
        th.set_glass_sheen(col(1, 1, 1, sheen ? 0.42f : 0.0f));
        th.set_shadow_ambient(col(0, 0, 0, 0.14f));
        th.set_text_muted(col(0.35f, 0.35f, 0.38f));
        th.set_accent_fg(col(1, 1, 1));
    } else {
        th.set_border_subtle(col(1, 1, 1, 0.11f));
        th.set_border_medium(col(1, 1, 1, 0.21f));
        th.set_glass_rim_top(col(1, 1, 1, sheen ? 0.24f : 0.0f));
        th.set_glass_sheen(col(1, 1, 1, sheen ? 0.10f : 0.0f));
        th.set_shadow_ambient(col(0, 0, 0, 0.36f));
        th.set_text_muted(col(0.50f, 0.50f, 0.54f));
        // Dark text on bright accents, light text on dark/saturated accents
        float lum = 0.299f * p.acc[0] + 0.587f * p.acc[1] + 0.114f * p.acc[2];
        th.set_accent_fg(lum > 0.55f ? col(0.04f, 0.04f, 0.05f) : col(0.98f, 0.98f, 0.99f));
    }
}

// ── Import Files (Native File Dialog: Linux zenity/kdialog, Windows Win32) ───
void SlintApp::ImportFileAsync(bool forceBackgroundFolder, bool forceOverlayFolder, int explicitTargetTab) {
    int currentTab = (explicitTargetTab >= 0) ? explicitTargetTab : ((forceBackgroundFolder || forceOverlayFolder) ? 3 : m_ActiveTab);
    int currentBgSub = forceOverlayFolder ? 1 : (forceBackgroundFolder ? 0 : m_BgSubtab);
    int currentDocSub = m_DocSubtab;
    std::string bgRelDir = m_BgCurrentRelDir;
    const std::string thumbDir = ThumbCacheDir();
    const std::string ffmpeg   = ResolveToolCommand("ffmpeg");

    const ProyecThor::SongCleanOptions cleanOpt = m_SongClean;
    const bool cleanTxtOnImport = m_SongCleanOnImport;

    SpawnTracked([this, alive_ = m_AppAliveFlag, currentTab, currentBgSub, currentDocSub, bgRelDir, thumbDir, ffmpeg, cleanOpt, cleanTxtOnImport]() {
        std::vector<std::string> selectedPaths;
#ifdef _WIN32
        HRESULT hrCom = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE);
        std::vector<wchar_t> fileBuf(32768, L'\0');
        OPENFILENAMEW ofn = {};
        ofn.lStructSize = sizeof(ofn);
        ofn.lpstrFilter =
            L"Todos los soportados\0*.txt;*.song;*.xml;*.pdf;*.html;*.htm;*.mp4;*.mkv;*.mov;*.webm;*.avi;*.wmv;*.m4v;*.flv;*.ts;*.mpg;*.mpeg;*.png;*.jpg;*.jpeg;*.webp;*.bmp;*.mp3;*.wav;*.flac;*.ogg;*.m4a;*.opus\0"
            L"Videos e Imagenes (Multimedia)\0*.mp4;*.mkv;*.mov;*.webm;*.avi;*.wmv;*.m4v;*.flv;*.ts;*.mpg;*.mpeg;*.png;*.jpg;*.jpeg;*.webp;*.bmp\0"
            L"Paginas HTML / Web (*.html;*.htm)\0*.html;*.htm\0"
            L"Todos\0*.*\0";
        ofn.nFilterIndex = (currentTab == 10 && currentDocSub == 1) ? 3
                         : ((currentTab == 2 || currentTab == 3) ? 2 : 1);
        ofn.lpstrFile    = fileBuf.data();
        ofn.nMaxFile     = static_cast<DWORD>(fileBuf.size());
        ofn.lpstrTitle   = L"Importar archivo a ProyecThor";
        ofn.Flags        = OFN_EXPLORER | OFN_ALLOWMULTISELECT | OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST | OFN_NOCHANGEDIR;
        if (GetOpenFileNameW(&ofn)) {
            const wchar_t* p = fileBuf.data();
            std::wstring first(p);
            const wchar_t* next = p + first.size() + 1;
            if (*next == L'\0') {
                std::string u8 = WinWideToUtf8(first.c_str(), static_cast<int>(first.size()));
                if (!u8.empty()) selectedPaths.push_back(std::move(u8));
            } else {
                fs::path dirPath(first);
                while (*next != L'\0') {
                    std::wstring fname(next);
                    selectedPaths.push_back(PathToUtf8(dirPath / fname));
                    next += fname.size() + 1;
                }
            }
        }
        if (SUCCEEDED(hrCom)) CoUninitialize();
#elif defined(__APPLE__)
        std::string one = RunCommandCapture(
            "osascript -e 'POSIX path of (choose file with prompt \"Importar archivo a ProyecThor\")' 2>/dev/null");
        if (!one.empty()) selectedPaths.push_back(std::move(one));
#else
        // Selección múltiple, una ruta por línea.
        static const std::string kMediaGlobs =
            "*.txt *.song *.xml *.pdf *.html *.htm *.mp4 *.mkv *.mov *.webm *.avi *.wmv *.m4v *.flv *.ts *.mpg *.mpeg "
            "*.png *.jpg *.jpeg *.webp *.bmp *.mp3 *.wav *.flac *.ogg *.m4a *.opus";
        std::string many = RunNativeDialog(false, true, Tr("Importar archivos a ProyecThor"),
            {{Tr("Archivos soportados"), kMediaGlobs}, {Tr("Páginas HTML / Web"), "*.html *.htm"}, {Tr("Todos los archivos"), "*"}});
        {
            std::istringstream ls(many);
            std::string line;
            while (std::getline(ls, line)) {
                if (!line.empty() && line.back() == '\r') line.pop_back();
                if (!line.empty()) selectedPaths.push_back(line);
            }
        }
#endif
        int lastTargetTab = currentTab;
        bool lastIsWeb    = false;
        int importedCount = 0;
        std::string lastImportedPath;
        std::string lastError;

        for (auto& selectedPath : selectedPaths) {
            while (!selectedPath.empty() && (selectedPath.back() == '\n' || selectedPath.back() == '\r')) {
                selectedPath.pop_back();
            }
            if (selectedPath.empty()) continue;

            fs::path src = Utf8ToFsPath(selectedPath);
            std::error_code ec;
            if (!fs::exists(src, ec) || !fs::is_regular_file(src, ec)) continue;

            fs::path destDir;
            int targetTab = currentTab;
            bool isWebFile = false;
            if (HasExtension(src, { ".html", ".htm" })) {
                destDir = Utf8ToFsPath(ProyecThor::WebPath());
                targetTab = 10;
                isWebFile = true;
            } else if (HasExtension(src, { ".pdf" }) || currentTab == 10) {
                destDir = Utf8ToFsPath(ProyecThor::DocumentsPath());
                targetTab = 10;
            } else if (HasExtension(src, { ".txt", ".song" })) {
                destDir = Utf8ToFsPath(ProyecThor::SongsPath());
                targetTab = 0;
            } else if (HasExtension(src, { ".xml" })) {
                destDir = Utf8ToFsPath(ProyecThor::BiblesPath());
                targetTab = 1;
            } else if (currentTab == 3 && currentBgSub == 1 && HasExtension(src, { ".png", ".webp" })) {
                destDir = Utf8ToFsPath(ProyecThor::OverlaysPath());
                targetTab = 3;
            } else if (HasExtension(src, VideoExtensions())) {
                destDir = (currentTab == 3)
                    ? (Utf8ToFsPath(ProyecThor::GetAssetsPath()) / "backgrounds" / Utf8ToFsPath(bgRelDir))
                    : Utf8ToFsPath(ProyecThor::VideosPath());
                targetTab = (currentTab == 3) ? 3 : 2;
            } else if (HasExtension(src, ImageExtensions())) {
                destDir = (currentTab == 3)
                    ? (Utf8ToFsPath(ProyecThor::GetAssetsPath()) / "backgrounds" / Utf8ToFsPath(bgRelDir))
                    : Utf8ToFsPath(ProyecThor::ImagesPath());
                targetTab = (currentTab == 3) ? 3 : 2;
            } else if (HasExtension(src, { ".mp3", ".wav", ".flac", ".ogg", ".m4a", ".opus" })) {
                destDir = Utf8ToFsPath(ProyecThor::GetAssetsPath()) / "audio";
                targetTab = 9;
            } else {
                destDir = Utf8ToFsPath(ProyecThor::DocumentsPath());
            }

            fs::create_directories(destDir, ec);
            if (ec) {
                lastError = Tr("Error creando carpeta destino: ") + ec.message();
                continue;
            }

            fs::path destFile = destDir / src.filename();
            std::error_code eqEc;
            bool sameFile = fs::exists(destFile, eqEc) && fs::equivalent(src, destFile, eqEc);
            if (!sameFile && fs::exists(destFile, eqEc)) {
                // Ya hay un archivo con ese nombre: no se sobrescribe, se usa "nombre (2).ext".
                const std::string stem = PathToUtf8(src.stem());
                const std::string ext  = PathToUtf8(src.extension());
                for (int n = 2; n < 1000; ++n) {
                    destFile = destDir / Utf8ToFsPath(stem + " (" + std::to_string(n) + ")" + ext);
                    if (!fs::exists(destFile, eqEc)) break;
                }
            }
            if (!sameFile) {
                bool cleaned = false;
                if (cleanTxtOnImport && targetTab == 0 && HasExtension(src, { ".txt" })) {
                    // Letras .txt: se copian ya limpias (solo UTF-8 válido y de tamaño razonable).
                    std::ifstream in(src, std::ios::binary);
                    std::ostringstream buf;
                    if (in.is_open()) buf << in.rdbuf();
                    const std::string raw = buf.str();
                    if (!raw.empty() && raw.size() < (4u << 20) && IsValidUtf8(raw)) {
                        cleaned = WriteTextAtomic(destFile, ProyecThor::CleanSongText(raw, cleanOpt));
                        if (!cleaned) ec = std::make_error_code(std::errc::io_error);
                    }
                }
                if (!cleaned && !ec) fs::copy_file(src, destFile, fs::copy_options::none, ec);
                if (ec) {
                    lastError = Tr("No se pudo copiar ") + PathToUtf8(src.filename()) + ": " + ec.message();
                    continue;
                }
            }
            lastTargetTab    = targetTab;
            lastIsWeb        = isWebFile;
            lastImportedPath = PathToUtf8(destFile);
            ++importedCount;
            // Miniatura persistente al importar (2.º fotograma en vídeos): al abrir
            // la biblioteca solo se carga este archivo pequeño.
            const bool isVid = HasExtension(destFile, VideoExtensions());
            if (isVid || HasExtension(destFile, ImageExtensions())) {
                GenerateThumbFile(lastImportedPath, isVid, thumbDir, ffmpeg);
            }
        }

        if (importedCount == 0 && lastError.empty()) return;

        slint::invoke_from_event_loop([this, alive_, lastTargetTab, lastIsWeb, importedCount, lastImportedPath, lastError]() {
            if (!alive_->load(std::memory_order_acquire)) return;
            if (!lastError.empty()) {
                AppendDebugLog("Importar archivo: " + lastError);
                ShowToast(lastError, 3, 5000);
            } else if (importedCount > 1) {
                ShowToast(Tr("Importados ") + std::to_string(importedCount) + " archivos", 1, 2200);
            }
            if (importedCount == 0) {
                if (!lastError.empty()) {
                    m_Main->set_selected_media_info(slint::SharedString(lastError));
                }
                return;
            }

            m_CachedTabEntries.erase(lastTargetTab);
            if (lastTargetTab == 2) m_CachedTabEntries.erase(2);
            RefreshBgDock();
            RefreshOverlayLayers();
            if (lastTargetTab == 9) {
                ScanMusicTracks();
            } else if (lastTargetTab == 0 || lastTargetTab == 1 || lastTargetTab == 2 || lastTargetTab == 10) {
                if (lastTargetTab == 1) m_BiblePaths.clear();
                if (lastTargetTab == 10) {
                    m_DocSubtab = lastIsWeb ? 1 : 0;
                    m_Main->set_doc_subtab(m_DocSubtab);
                }
                m_ActiveTab = lastTargetTab;
                m_Main->set_active_tab(lastTargetTab);
                LoadTabData(lastTargetTab);
                if (!lastImportedPath.empty()) {
                    for (int i = 0; i < static_cast<int>(m_FilteredIndices.size()); ++i) {
                        if (m_AllEntries[m_FilteredIndices[i]].path == lastImportedPath) {
                            m_Main->set_selected_library_index(i);
                            SelectLibraryItem(i);
                            break;
                        }
                    }
                }
            }
        });
    });
}

// ── Bottom Backgrounds Dock, Thumbnails & Legacy ImGui Launcher ──────────────
struct SlintApp::ThumbQueueState {
    std::mutex                                mtx;
    std::condition_variable                   cv;
    std::deque<std::pair<std::string, bool>>  jobs;
    bool                                      workerRunning = false;
};

bool SlintApp::LoadOrCreateThumbnail(const std::string& path, bool isVideo, slint::Image& outImg) {
    if (path.empty()) return false;
    auto it = m_ThumbCache.find(path);
    if (it != m_ThumbCache.end()) {
        outImg = it->second;
        return true;
    }

    // Caché en RAM acotada (la de disco es la que manda; recargar desde ahí es barato).
    const size_t maxThumbCache = m_Main->get_performance_mode() ? 96 : 384;
    if (m_ThumbCache.size() >= maxThumbCache) {
        // Evicta la mitad en vez de vaciar todo: evita que cada fila vuelva a decodificar a la vez.
        const size_t target = maxThumbCache / 2;
        for (auto it2 = m_ThumbCache.begin(); it2 != m_ThumbCache.end() && m_ThumbCache.size() > target; )
            it2 = m_ThumbCache.erase(it2);
    }

    // Solo se lee la miniatura ya guardada (archivo de pocos KB). Si no existe,
    // se encarga a un hilo de trabajo y la UI no espera: la fila se actualiza
    // sola en OnThumbnailReady.
    const std::string file = FindThumbFile(ThumbCacheDir(), ThumbKeyFor(path));
    if (!file.empty()) {
        outImg = slint::Image::load_from_path(slint::SharedString(file));
        m_ThumbCache.emplace(path, outImg);
        return true;
    }
    QueueThumbnail(path, isVideo);
    return false;
}

void SlintApp::QueueThumbnail(const std::string& path, bool isVideo) {
    if (path.empty() || m_ThumbPending.count(path) || m_ThumbFailed.count(path)) return;
    if (!m_ThumbQueue) m_ThumbQueue = std::make_shared<ThumbQueueState>();
    m_ThumbPending.insert(path);

    auto q = m_ThumbQueue;
    std::lock_guard<std::mutex> lk(q->mtx);
    q->jobs.emplace_back(path, isVideo);
    if (q->workerRunning) { q->cv.notify_one(); return; }
    q->workerRunning = true;

    // Un solo hilo, secuencial y con ffmpeg a 1 hilo: no compite con la salida en vivo.
    auto aliveFlag = m_AppAliveFlag;
    const std::string dir    = ThumbCacheDir();
    const std::string ffmpeg = ResolveToolCommand("ffmpeg");
    SpawnTracked([this, q, aliveFlag, dir, ffmpeg]() {
        for (;;) {
            std::pair<std::string, bool> job;
            {
                std::unique_lock<std::mutex> lk(q->mtx);
                q->cv.wait_for(lk, std::chrono::seconds(20), [&] { return !q->jobs.empty(); });
                if (q->jobs.empty() || !aliveFlag->load(std::memory_order_acquire)) {
                    q->workerRunning = false;
                    return;
                }
                job = std::move(q->jobs.front());
                q->jobs.pop_front();
            }
            std::string file = GenerateThumbFile(job.first, job.second, dir, ffmpeg);
            if (!aliveFlag->load(std::memory_order_acquire)) {
                std::lock_guard<std::mutex> lk(q->mtx);
                q->workerRunning = false;
                return;
            }
            slint::invoke_from_event_loop([this, aliveFlag, path = job.first, file]() {
                if (!aliveFlag->load(std::memory_order_acquire)) return;
                OnThumbnailReady(path, file);
            });
        }
    });
}

void SlintApp::PrewarmThumbnails() {
    const auto& videoExts = VideoExtensions();
    const auto& imageExts = ImageExtensions();
    const std::string dir = ThumbCacheDir();
    // En RAM solo una parte (la caché de disco cubre el resto sin costo de memoria).
    const size_t ramBudget = m_Main->get_performance_mode() ? 48 : 192;

    std::vector<std::pair<std::string, bool>> items;
    std::set<std::string> seen;
    auto add = [&](const std::string& p, bool isVideo) {
        if (!p.empty() && seen.insert(p).second) items.emplace_back(p, isVideo);
    };

    auto mediaIt = m_CachedTabEntries.find(2);
    if (mediaIt != m_CachedTabEntries.end()) {
        for (const auto& e : mediaIt->second)
            if (e.isVideo || e.isImage) add(e.path, e.isVideo);
    }
    std::error_code ec;
    std::vector<fs::path> roots = { Utf8ToFsPath(ProyecThor::GetAssetsPath()) / "backgrounds",
                                    Utf8ToFsPath(ProyecThor::OverlaysPath()) };
    for (const auto& f : m_BgScanFolders)
        if (!f.empty()) roots.push_back(Utf8ToFsPath(f));
    for (const fs::path& root : roots) {
        if (!fs::is_directory(root, ec)) continue;
        for (fs::recursive_directory_iterator it(root, fs::directory_options::skip_permission_denied, ec), endIt;
             it != endIt; it.increment(ec)) {
            if (ec) break;
            if (!it->is_regular_file(ec)) continue;
            const bool v = HasExtension(it->path(), videoExts);
            if (v || HasExtension(it->path(), imageExts)) add(PathToUtf8(it->path()), v);
        }
    }

    for (const auto& [path, isVideo] : items) {
        if (m_ThumbCache.count(path)) continue;
        const std::string file = FindThumbFile(dir, ThumbKeyFor(path));
        if (file.empty()) {
            QueueThumbnail(path, isVideo);
        } else if (m_ThumbCache.size() < ramBudget) {
            m_ThumbCache.emplace(path, slint::Image::load_from_path(slint::SharedString(file)));
        }
    }
}

void SlintApp::OnThumbnailReady(const std::string& path, const std::string& thumbFile) {
    m_ThumbPending.erase(path);
    if (thumbFile.empty()) { m_ThumbFailed.insert(path); return; }

    slint::Image img = slint::Image::load_from_path(slint::SharedString(thumbFile));
    m_ThumbCache[path] = img;

    // Parchea solo las filas afectadas (sin reconstruir listas ni re-escanear carpetas).
    auto patch = [&](auto& model) {
        if (!model) return;
        for (size_t i = 0; i < model->row_count(); ++i) {
            auto row = model->row_data(i);
            if (row && !row->has_thumbnail && std::string(row->path) == path) {
                row->thumbnail     = img;
                row->has_thumbnail = true;
                model->set_row_data(i, *row);
            }
        }
    };
    patch(m_LibraryModel);
    patch(m_BgDockModel);
    patch(m_OverlayLayersModel);
    patch(m_HubResultsModel);

    if (m_HasSelectedPreviewEntry && m_SelectedPreviewEntry.path == path &&
        !m_Main->get_has_selected_media_preview()) {
        m_Main->set_selected_media_preview(img);
        m_Main->set_has_selected_media_preview(true);
    }

    bool screensChanged = false;
    for (auto& sc : m_Screens) {
        if (sc.bgPath == path && !sc.hasBgThumb) { sc.bgThumb = img; sc.hasBgThumb = true; screensChanged = true; }
        if (sc.overlayPath == path && !sc.hasOverlayThumb) { sc.overlayThumb = img; sc.hasOverlayThumb = true; screensChanged = true; }
    }
    if (screensChanged) RefreshActiveLayersModel();
}

void SlintApp::CreateBgSubfolder(const std::string& folderName) {
    std::string safe = SanitizeFilename(folderName);
    if (safe.empty()) return;
    fs::path rootDir = Utf8ToFsPath(ProyecThor::GetAssetsPath()) / "backgrounds";
    fs::path curDir  = m_BgCurrentRelDir.empty() ? rootDir : (rootDir / Utf8ToFsPath(m_BgCurrentRelDir));
    std::error_code ec;
    fs::create_directories(curDir / Utf8ToFsPath(safe), ec);
    RefreshBgDock();
}

void SlintApp::RefreshBgDock() {
    m_BgDockEntries.clear();
    m_BgDockModel->clear();
    m_BgFoldersModel->clear();

    // Carpeta EXCLUSIVA de Fondos con árbol de subcarpetas (como ImGui LayersBgTab)
    fs::path rootDir = Utf8ToFsPath(ProyecThor::GetAssetsPath()) / "backgrounds";
    std::error_code ec;
    fs::create_directories(rootDir, ec);

    fs::path curDir = m_BgCurrentRelDir.empty() ? rootDir : (rootDir / Utf8ToFsPath(m_BgCurrentRelDir));
    if (!fs::exists(curDir, ec) || !fs::is_directory(curDir, ec)) {
        m_BgCurrentRelDir.clear();
        curDir = rootDir;
    }

    m_Main->set_bg_can_go_up(!m_BgCurrentRelDir.empty());
    m_Main->set_bg_current_folder_label(slint::SharedString(
        m_BgCurrentRelDir.empty() ? Tr("Raíz") : (Tr("Raíz / ") + m_BgCurrentRelDir)));

    const auto& videoExts = VideoExtensions();
    const auto& imageExts = ImageExtensions();

    std::vector<fs::path> subdirs;
    std::vector<fs::path> files;
    for (const auto& entry : fs::directory_iterator(curDir, ec)) {
        if (entry.is_directory(ec)) {
            subdirs.push_back(entry.path());
        } else if (entry.is_regular_file(ec)) {
            if (HasExtension(entry.path(), videoExts) || HasExtension(entry.path(), imageExts)) {
                files.push_back(entry.path());
            }
        }
    }
    std::sort(subdirs.begin(), subdirs.end());
    std::sort(files.begin(), files.end());

    // Los conteos recursivos se cachean: navegar entre carpetas no vuelve a recorrer el
    // árbol. Cualquier otro refresco (importar, borrar, renombrar, re-escanear) los recalcula.
    const bool reuseCounts = m_BgDockNavOnly;
    m_BgDockNavOnly = false;
    if (!reuseCounts) m_BgFolderCountCache.clear();

    for (const auto& sd : subdirs) {
        const std::string key = PathToUtf8(sd);
        int count = 0;
        if (auto cit = m_BgFolderCountCache.find(key); cit != m_BgFolderCountCache.end()) {
            count = cit->second;
        } else {
            // skip_permission_denied + increment(ec): una carpeta sin permiso no aborta el escaneo.
            std::error_code itEc;
            for (fs::recursive_directory_iterator rit(sd, fs::directory_options::skip_permission_denied, itEc), ritEnd;
                 !itEc && rit != ritEnd; rit.increment(itEc)) {
                const auto& sub = *rit;
                if (sub.is_regular_file(ec) &&
                    (HasExtension(sub.path(), videoExts) || HasExtension(sub.path(), imageExts))) {
                    ++count;
                }
            }
            m_BgFolderCountCache[key] = count;
        }
        BgFolderItem fi;
        fi.name     = slint::SharedString(PathToUtf8(sd.filename()));
        fi.rel_path = slint::SharedString(fs::relative(sd, rootDir, ec).generic_string());
        fi.count    = count;
        m_BgFoldersModel->push_back(fi);
    }

    for (const auto& fp : files) {
        bool isVid = HasExtension(fp, videoExts);
        bool isImg = HasExtension(fp, imageExts);
        std::string fullPath = PathToUtf8(fp);
        std::string stem     = PathToUtf8(fp.stem());

        MediaEntry m;
        m.title    = stem;
        m.subtitle = isVid ? "VIDEO LOOP" : "IMAGEN";
        m.path     = fullPath;
        m.isVideo  = isVid;
        m.isImage  = isImg;
        m_BgDockEntries.push_back(m);

        LibraryItem item;
        item.title    = slint::SharedString(m.title);
        item.subtitle = slint::SharedString(Tr(std::string(m.subtitle).c_str()));
        item.path     = slint::SharedString(m.path);
        slint::Image thumb;
        item.has_thumbnail = LoadOrCreateThumbnail(fullPath, isVid, thumb);
        if (item.has_thumbnail) item.thumbnail = thumb;
        m_BgDockModel->push_back(item);
    }
}

void SlintApp::SelectDockBackground(int index) {
    if (OutputLockBlocks()) return;
    if (index < 0 || index >= static_cast<int>(m_BgDockEntries.size())) return;
    EnsureAudienceOutput();
    m_WebLiveActive = false;
    m_Main->set_web_live_active(false);
    const auto& entry = m_BgDockEntries[index];

    m_CurrentBgPath = entry.path;
    slint::Image thumb;
    bool hasThumb = LoadOrCreateThumbnail(entry.path, entry.isVideo, thumb);

    if (entry.isImage) {
        slint::Image img;
        RenderScaledStaticImage(entry.path, img);
        for (int i = 0; i < static_cast<int>(m_Screens.size()); ++i) {
            if (!IsScreenTargeted(i)) continue;
            m_Screens[i].bgName     = entry.title;
            m_Screens[i].bgPath     = entry.path;
            m_Screens[i].hasBgImage = true;
            m_Screens[i].bgIsStatic = true;
            m_Screens[i].bgIsVideo  = false;
            m_Screens[i].bgImage    = img;
            m_Screens[i].hasBgThumb = hasThumb;
            if (hasThumb) m_Screens[i].bgThumb = thumb;
        }
        bool anyVid = false;
        for (const auto& sc : m_Screens) if (sc.bgIsVideo) { anyVid = true; break; }
        if (!anyVid) { m_Player.Stop(); m_HasVideoBg = false; }
        m_HasStaticImage = m_Screens[0].bgIsStatic;
        if (IsScreenTargeted(1) && IsLanRunning()) UpdateLanStaticFrame(img);
    } else {
        StopHoverVideoPreview();
        m_StaticSrcPath.clear();
        m_StaticSrcRgba.clear();
        m_StaticSrcRgba.shrink_to_fit();
        m_StaticSrcW = 0;
        m_StaticSrcH = 0;
        m_HasVideoBg = true;
        RequestFastTick();
        for (int i = 0; i < static_cast<int>(m_Screens.size()); ++i) {
            if (!IsScreenTargeted(i)) continue;
            m_Screens[i].bgName     = entry.title;
            m_Screens[i].bgPath     = entry.path;
            m_Screens[i].bgIsStatic = false;
            m_Screens[i].bgIsVideo  = true;
            if (i > 0 && i != InspectedScreenIdx()) m_Screens[i].bgImage = slint::Image();
            m_Screens[i].hasBgThumb = hasThumb;
            if (hasThumb) m_Screens[i].bgThumb = thumb;
        }
        m_HasStaticImage = m_Screens[0].bgIsStatic;
        m_Main->set_media_loop(true);
        m_Main->set_media_muted(true);
        m_Main->set_media_paused(false);
        m_Player.Play(entry.path, true, true);
        ApplyShaders();
    }
    SyncScreenOutputs();
}

std::string SlintApp::FormatOverlayClockText(const CustomOverlayConfig& cfg) const {
    if (!cfg.showClock) return "";
    if (cfg.clockMode == 0) {
        auto now = std::chrono::system_clock::now();
        std::time_t tt = std::chrono::system_clock::to_time_t(now);
        std::tm localTm{};
#ifdef _WIN32
        localtime_s(&localTm, &tt);
#else
        localtime_r(&tt, &localTm);
#endif
        char buf[32];
        switch (cfg.timeFormat) {
            case 1: std::strftime(buf, sizeof(buf), "%H:%M", &localTm); break;
            case 2: std::strftime(buf, sizeof(buf), "%I:%M %p", &localTm); break;
            case 3: std::strftime(buf, sizeof(buf), "%I:%M:%S %p", &localTm); break;
            default: std::strftime(buf, sizeof(buf), "%H:%M:%S", &localTm); break;
        }
        return std::string(buf);
    }

    int sec = std::max(0, cfg.currentSec);
    int h   = sec / 3600;
    int m   = (sec % 3600) / 60;
    int s   = sec % 60;
    char buf[32];
    if (h > 0 || cfg.timeFormat == 0 || cfg.timeFormat == 3) {
        std::snprintf(buf, sizeof(buf), "%02d:%02d:%02d", h, m, s);
    } else if (cfg.timeFormat == 1) {
        std::snprintf(buf, sizeof(buf), "%02d:%02d", sec / 60, s);
    } else {
        std::snprintf(buf, sizeof(buf), "%02d:%02d", sec / 60, s);
    }
    return std::string(buf);
}

// Un overlay de canvas (con elementos) NO es un overlay clásico: el reloj/título/subtítulo clásicos
// (showClock=true por defecto) se dibujarían ADEMÁS de los elementos (p. ej. reloj sobre una imagen).
template <class Cfg>
static void NormalizeCanvasOverlay(Cfg& c) {
    if (c.elements.empty()) return;
    c.showClock = false;
    c.timerRunning = false;
    c.titleText.clear();
    c.subText.clear();
}

void SlintApp::LoadCustomOverlaysFromDisk() {
    m_CustomOverlays.clear();
    fs::path dir(ProyecThor::OverlaysPath());
    std::error_code ec;
    fs::create_directories(dir, ec);

    auto writeCfgJson = [](const fs::path& fp, const CustomOverlayConfig& ov) -> bool {
        nlohmann::json j;
        j["id"]           = ov.id;
        j["name"]         = ov.name;
        j["showClock"]    = ov.showClock;
        j["clockMode"]    = ov.clockMode;
        j["timeFormat"]   = ov.timeFormat;
        j["initialSec"]   = ov.initialSec;
        j["titleText"]    = ov.titleText;
        j["subText"]      = ov.subText;
        j["textR"]        = ov.textR;
        j["textG"]        = ov.textG;
        j["textB"]        = ov.textB;
        j["bgR"]          = ov.bgR;
        j["bgG"]          = ov.bgG;
        j["bgB"]          = ov.bgB;
        j["bgOpacity"]    = ov.bgOpacity;
        j["showBorder"]   = ov.showBorder;
        j["borderR"]      = ov.borderR;
        j["borderG"]      = ov.borderG;
        j["borderB"]      = ov.borderB;
        j["fontSize"]     = ov.fontSize;
        j["borderRadius"] = ov.borderRadius;
        j["boxPadding"]   = ov.boxPadding;
        j["minBoxWidth"]  = ov.minBoxWidth;
        j["posPreset"]    = ov.posPreset;
        j["posX"]         = ov.posX;
        j["posY"]         = ov.posY;
        return WriteTextAtomic(fp, j.dump(2, ' ', false, nlohmann::json::error_handler_t::replace));
    };

    std::vector<fs::path> found;
    if (fs::exists(dir, ec) && fs::is_directory(dir, ec)) {
        for (const auto& entry : fs::directory_iterator(dir, ec)) {
            if (!entry.is_regular_file(ec)) continue;
            if (HasExtension(entry.path(), { ".ptoverlay" })) {
                found.push_back(entry.path());
            }
        }
    }
    std::sort(found.begin(), found.end());

    // Seed 2 starter overlays only when directory has zero custom overlays yet
    if (found.empty()) {
        CustomOverlayConfig liveClk;
        liveClk.id         = "reloj_en_vivo";
        liveClk.name       = Tr("Reloj en Vivo");
        liveClk.showClock  = true;
        liveClk.clockMode  = 0;
        liveClk.timeFormat = 0;
        liveClk.posPreset  = 3;
        liveClk.fontSize   = 44.0f;
        fs::path p1 = dir / "Reloj_en_Vivo.ptoverlay";
        if (writeCfgJson(p1, liveClk)) found.push_back(p1);

        CustomOverlayConfig cd5;
        cd5.id         = "cuenta_regresiva_5m";
        cd5.name       = Tr("Cuenta Regresiva 5m");
        cd5.showClock  = true;
        cd5.clockMode  = 1;
        cd5.timeFormat = 4;
        cd5.initialSec = 300;
        cd5.currentSec = 300;
        cd5.titleText  = Tr("INICIAMOS EN");
        cd5.posPreset  = 0;
        cd5.fontSize   = 68.0f;
        cd5.borderR = 245; cd5.borderG = 158; cd5.borderB = 11;
        fs::path p2 = dir / "Cuenta_Regresiva_5m.ptoverlay";
        if (writeCfgJson(p2, cd5)) found.push_back(p2);
    }

    for (const auto& fp : found) {
        try {
            std::ifstream in(fp, std::ios::binary);
            if (!in.is_open()) continue;
            nlohmann::json j = nlohmann::json::parse(in, nullptr, false);
            if (j.is_discarded() || !j.is_object()) continue;

            CustomOverlayConfig ov;
            ov.path         = PathToUtf8(fp);
            ov.id           = j.value("id", PathToUtf8(fp.stem()));
            ov.name         = j.value("name", PathToUtf8(fp.stem()));
            ov.showClock    = j.value("showClock", true);
            ov.clockMode    = std::clamp(j.value("clockMode", 0), 0, 2);
            ov.timeFormat   = std::clamp(j.value("timeFormat", 0), 0, 4);
            ov.initialSec   = std::max(1, j.value("initialSec", 300));
            ov.currentSec   = (ov.clockMode == 1) ? ov.initialSec : 0;
            ov.timerRunning = false;
            ov.titleText    = j.value("titleText", "");
            ov.subText      = j.value("subText", "");
            ov.textR        = static_cast<uint8_t>(std::clamp(j.value("textR", 255), 0, 255));
            ov.textG        = static_cast<uint8_t>(std::clamp(j.value("textG", 255), 0, 255));
            ov.textB        = static_cast<uint8_t>(std::clamp(j.value("textB", 255), 0, 255));
            ov.bgR          = static_cast<uint8_t>(std::clamp(j.value("bgR", 9), 0, 255));
            ov.bgG          = static_cast<uint8_t>(std::clamp(j.value("bgG", 9), 0, 255));
            ov.bgB          = static_cast<uint8_t>(std::clamp(j.value("bgB", 11), 0, 255));
            ov.bgOpacity    = std::clamp(j.value("bgOpacity", 0.82f), 0.0f, 1.0f);
            ov.showBorder   = j.value("showBorder", true);
            ov.borderR      = static_cast<uint8_t>(std::clamp(j.value("borderR", 56), 0, 255));
            ov.borderG      = static_cast<uint8_t>(std::clamp(j.value("borderG", 189), 0, 255));
            ov.borderB      = static_cast<uint8_t>(std::clamp(j.value("borderB", 248), 0, 255));
            ov.fontSize     = std::clamp(j.value("fontSize", 42.0f), 16.0f, 280.0f);
            ov.borderRadius = std::clamp(j.value("borderRadius", 12.0f), 0.0f, 48.0f);
            ov.boxPadding   = std::clamp(j.value("boxPadding", 16.0f), 6.0f, 100.0f);
            ov.minBoxWidth  = std::clamp(j.value("minBoxWidth", 0.0f), 0.0f, 1800.0f);
            ov.posPreset    = std::clamp(j.value("posPreset", 3), 0, 7);
            ov.posX         = std::clamp(j.value("posX", 0.85f), 0.05f, 0.95f);
            ov.posY         = std::clamp(j.value("posY", 0.10f), 0.05f, 0.95f);
            // Compositor: elementos del canvas (si no existen, overlay clásico)
            if (j.contains("elements") && j["elements"].is_array()) {
                for (const auto& je : j["elements"]) {
                    if (!je.is_object()) continue;
                    OverlayElement e;
                    e.type     = std::clamp(je.value("type", 0), 0, 2);
                    e.x        = std::clamp(je.value("x", 0.5f), 0.0f, 1.0f);
                    e.y        = std::clamp(je.value("y", 0.5f), 0.0f, 1.0f);
                    e.w        = std::clamp(je.value("w", 0.3f), 0.02f, 1.0f);
                    e.h        = std::clamp(je.value("h", 0.12f), 0.02f, 1.0f);
                    e.text     = je.value("text", std::string());
                    e.fontSize = std::clamp(je.value("fontSize", 48.0f), 6.0f, 400.0f);
                    e.textR    = static_cast<uint8_t>(je.value("textR", 255));
                    e.textG    = static_cast<uint8_t>(je.value("textG", 255));
                    e.textB    = static_cast<uint8_t>(je.value("textB", 255));
                    e.align    = std::clamp(je.value("align", 1), 0, 2);
                    e.bold     = je.value("bold", true);
                    e.imagePath= je.value("imagePath", std::string());
                    e.opacity  = std::clamp(je.value("opacity", 1.0f), 0.0f, 1.0f);
                    e.imageFit = std::clamp(je.value("imageFit", 0), 0, 2);
                    e.locked   = je.value("locked", false);
                    e.clockMode  = std::clamp(je.value("clockMode", 0), 0, 2);
                    e.timeFormat = std::clamp(je.value("timeFormat", 0), 0, 4);
                    e.initialSec = std::max(0, je.value("initialSec", 300));
                    e.currentSec = e.initialSec;
                    e.timerRunning = je.value("timerRunning", false);
                    ov.elements.push_back(std::move(e));
                }
            }
            NormalizeCanvasOverlay(ov);
            m_CustomOverlays.push_back(std::move(ov));
        } catch (...) {}
    }
}

bool SlintApp::SaveCustomOverlayToDisk(CustomOverlayConfig& cfg) {
    fs::path dir(ProyecThor::OverlaysPath());
    std::error_code ec;
    fs::create_directories(dir, ec);

    std::string cleanName = cfg.name;
    while (!cleanName.empty() && cleanName.front() == ' ') cleanName.erase(cleanName.begin());
    while (!cleanName.empty() && cleanName.back() == ' ')  cleanName.pop_back();
    if (cleanName.empty()) cleanName = "Overlay Sin Título";
    cfg.name = cleanName;

    if (cfg.path.empty()) {
        std::string stem = SanitizeFilename(cleanName);
        fs::path target = dir / (stem + ".ptoverlay");
        if (fs::exists(target, ec)) {
            for (int n = 1; n < 1000; ++n) {
                fs::path cand = dir / (stem + "_" + std::to_string(n) + ".ptoverlay");
                if (!fs::exists(cand, ec)) { target = cand; break; }
            }
        }
        cfg.path = PathToUtf8(target);
        cfg.id   = PathToUtf8(target.stem());
    }

    nlohmann::json j;
    j["id"]           = cfg.id;
    j["name"]         = cfg.name;
    j["showClock"]    = cfg.showClock;
    j["clockMode"]    = cfg.clockMode;
    j["timeFormat"]   = cfg.timeFormat;
    j["initialSec"]   = cfg.initialSec;
    j["titleText"]    = cfg.titleText;
    j["subText"]      = cfg.subText;
    j["textR"]        = cfg.textR;
    j["textG"]        = cfg.textG;
    j["textB"]        = cfg.textB;
    j["bgR"]          = cfg.bgR;
    j["bgG"]          = cfg.bgG;
    j["bgB"]          = cfg.bgB;
    j["bgOpacity"]    = cfg.bgOpacity;
    j["showBorder"]   = cfg.showBorder;
    j["borderR"]      = cfg.borderR;
    j["borderG"]      = cfg.borderG;
    j["borderB"]      = cfg.borderB;
    j["fontSize"]     = cfg.fontSize;
    j["borderRadius"] = cfg.borderRadius;
    j["boxPadding"]   = cfg.boxPadding;
    j["minBoxWidth"]  = cfg.minBoxWidth;
    j["posPreset"]    = cfg.posPreset;
    j["posX"]         = cfg.posX;
    j["posY"]         = cfg.posY;

    // Compositor: elementos del canvas
    nlohmann::json elems = nlohmann::json::array();
    for (const auto& e : cfg.elements) {
        nlohmann::json je;
        je["type"]     = e.type;
        je["x"]        = e.x;  je["y"] = e.y;  je["w"] = e.w;  je["h"] = e.h;
        je["text"]     = e.text;
        je["fontSize"] = e.fontSize;
        je["textR"]    = e.textR; je["textG"] = e.textG; je["textB"] = e.textB;
        je["align"]    = e.align;
        je["bold"]     = e.bold;
        je["imagePath"]= e.imagePath;
        je["opacity"]  = e.opacity;
        je["imageFit"] = e.imageFit;
        je["locked"]   = e.locked;
        je["clockMode"]  = e.clockMode;
        je["timeFormat"] = e.timeFormat;
        je["initialSec"] = e.initialSec;
        je["timerRunning"] = e.timerRunning;
        elems.push_back(std::move(je));
    }
    j["elements"] = std::move(elems);

    return WriteTextAtomic(cfg.path, j.dump(2, ' ', false, nlohmann::json::error_handler_t::replace));
}

void SlintApp::SyncOverlayEditorUiFromState() {
    char secBuf[8];
    std::snprintf(secBuf, sizeof(secBuf), "%02d", std::max(0, m_EditingOverlay.initialSec % 60));
    m_Main->set_ov_ed_name(slint::SharedString(m_EditingOverlay.name));
    m_Main->set_ov_ed_show_clock(m_EditingOverlay.showClock);
    m_Main->set_ov_ed_clock_mode(m_EditingOverlay.clockMode);
    m_Main->set_ov_ed_time_format(m_EditingOverlay.timeFormat);
    m_Main->set_ov_ed_initial_min(std::max(0, m_EditingOverlay.initialSec / 60));
    m_Main->set_ov_ed_manual_min(slint::SharedString(std::to_string(std::max(0, m_EditingOverlay.initialSec / 60))));
    m_Main->set_ov_ed_manual_sec(slint::SharedString(secBuf));
    m_Main->set_ov_ed_timer_running(m_EditingOverlay.timerRunning);
    m_Main->set_ov_ed_clock_preview(slint::SharedString(FormatOverlayClockText(m_EditingOverlay)));
    m_Main->set_ov_ed_title(slint::SharedString(m_EditingOverlay.titleText));
    m_Main->set_ov_ed_sub(slint::SharedString(m_EditingOverlay.subText));
    m_Main->set_ov_ed_text_color(slint::Color::from_rgb_uint8(m_EditingOverlay.textR, m_EditingOverlay.textG, m_EditingOverlay.textB));
    m_Main->set_ov_ed_text_r(static_cast<float>(m_EditingOverlay.textR));
    m_Main->set_ov_ed_text_g(static_cast<float>(m_EditingOverlay.textG));
    m_Main->set_ov_ed_text_b(static_cast<float>(m_EditingOverlay.textB));
    m_Main->set_ov_ed_bg_color(slint::Color::from_rgb_uint8(m_EditingOverlay.bgR, m_EditingOverlay.bgG, m_EditingOverlay.bgB));
    m_Main->set_ov_ed_bg_opacity(m_EditingOverlay.bgOpacity);
    m_Main->set_ov_ed_show_border(m_EditingOverlay.showBorder);
    m_Main->set_ov_ed_border_color(slint::Color::from_rgb_uint8(m_EditingOverlay.borderR, m_EditingOverlay.borderG, m_EditingOverlay.borderB));
    m_Main->set_ov_ed_font_size(m_EditingOverlay.fontSize);
    m_Main->set_ov_ed_radius(m_EditingOverlay.borderRadius);
    m_Main->set_ov_ed_box_padding(m_EditingOverlay.boxPadding);
    m_Main->set_ov_ed_min_width(m_EditingOverlay.minBoxWidth);
    m_Main->set_ov_ed_pos_preset(m_EditingOverlay.posPreset);
    m_Main->set_ov_ed_pos_x(m_EditingOverlay.posX);
    m_Main->set_ov_ed_pos_y(m_EditingOverlay.posY);
}

void SlintApp::SyncOverlayEditorStateFromUi() {
    m_EditingOverlay.name         = std::string(m_Main->get_ov_ed_name());
    m_EditingOverlay.showClock    = m_Main->get_ov_ed_show_clock();
    int oldMode                   = m_EditingOverlay.clockMode;
    m_EditingOverlay.clockMode    = std::clamp(m_Main->get_ov_ed_clock_mode(), 0, 2);
    if (oldMode != m_EditingOverlay.clockMode) {
        m_EditingOverlay.timerRunning = false;
        m_EditingOverlay.currentSec   = (m_EditingOverlay.clockMode == 1) ? m_EditingOverlay.initialSec : 0;
        m_Main->set_ov_ed_timer_running(false);
    }
    m_EditingOverlay.timeFormat   = std::clamp(m_Main->get_ov_ed_time_format(), 0, 4);
    m_EditingOverlay.titleText    = std::string(m_Main->get_ov_ed_title());
    m_EditingOverlay.subText      = std::string(m_Main->get_ov_ed_sub());
    m_EditingOverlay.textR        = static_cast<uint8_t>(std::clamp(static_cast<int>(std::round(m_Main->get_ov_ed_text_r())), 0, 255));
    m_EditingOverlay.textG        = static_cast<uint8_t>(std::clamp(static_cast<int>(std::round(m_Main->get_ov_ed_text_g())), 0, 255));
    m_EditingOverlay.textB        = static_cast<uint8_t>(std::clamp(static_cast<int>(std::round(m_Main->get_ov_ed_text_b())), 0, 255));
    m_EditingOverlay.bgOpacity    = std::clamp(m_Main->get_ov_ed_bg_opacity(), 0.0f, 1.0f);
    m_EditingOverlay.showBorder   = m_Main->get_ov_ed_show_border();
    m_EditingOverlay.fontSize     = std::clamp(m_Main->get_ov_ed_font_size(), 16.0f, 280.0f);
    m_EditingOverlay.borderRadius = std::clamp(m_Main->get_ov_ed_radius(), 0.0f, 48.0f);
    m_EditingOverlay.boxPadding   = std::clamp(m_Main->get_ov_ed_box_padding(), 6.0f, 100.0f);
    m_EditingOverlay.minBoxWidth  = std::clamp(m_Main->get_ov_ed_min_width(), 0.0f, 1800.0f);
    m_EditingOverlay.posPreset    = std::clamp(m_Main->get_ov_ed_pos_preset(), 0, 7);
    m_EditingOverlay.posX         = std::clamp(m_Main->get_ov_ed_pos_x(), 0.05f, 0.95f);
    m_EditingOverlay.posY         = std::clamp(m_Main->get_ov_ed_pos_y(), 0.05f, 0.95f);

    m_Main->set_ov_ed_text_color(slint::Color::from_rgb_uint8(m_EditingOverlay.textR, m_EditingOverlay.textG, m_EditingOverlay.textB));
    m_Main->set_ov_ed_clock_preview(slint::SharedString(FormatOverlayClockText(m_EditingOverlay)));
}

void SlintApp::OpenNewOverlayEditor(bool withClock) {
    m_EditingOverlayIdx = -1;
    m_EditingOverlay = CustomOverlayConfig{};
    m_EditingOverlay.name      = withClock ? ("Overlay Tiempo " + std::to_string(m_CustomOverlays.size() + 1))
                                           : (Tr("Overlay Texto ") + std::to_string(m_CustomOverlays.size() + 1));
    m_EditingOverlay.showClock = withClock;
    if (!withClock) {
        m_EditingOverlay.titleText = Tr("Iglesia Central");
        m_EditingOverlay.subText   = Tr("Bienvenidos al Servicio");
        m_EditingOverlay.posPreset = 4;
        m_EditingOverlay.fontSize  = 34.0f;
    }
    m_OverlayEditorOpen = true;
    m_Main->set_overlay_editor_open(true);
    CloseSongEditorIfClean();
    SyncOverlayEditorUiFromState();
}

void SlintApp::OpenEditOverlayEditor(int layerIndex) {
    if (layerIndex < 0 || layerIndex >= static_cast<int>(m_OverlayLayerEntries.size())) return;
    const auto& entry = m_OverlayLayerEntries[layerIndex];
    if (!entry.isCustomOverlay || entry.customOverlayIdx < 0 ||
        entry.customOverlayIdx >= static_cast<int>(m_CustomOverlays.size())) return;
    m_EditingOverlayIdx = entry.customOverlayIdx;
    m_EditingOverlay    = m_CustomOverlays[m_EditingOverlayIdx];
    m_OverlayEditorOpen = true;
    m_Main->set_overlay_editor_open(true);
    CloseSongEditorIfClean();
    SyncOverlayEditorUiFromState();
}

void SlintApp::OpenEditActiveScreenOverlay() {
    int idx = std::clamp(InspectedScreenIdx(), 0, static_cast<int>(m_Screens.size()) - 1);
    const auto& sc = m_Screens[idx];
    if (sc.hasCustomOverlay) {
        m_EditingOverlayIdx = -1;
        for (int i = 0; i < static_cast<int>(m_CustomOverlays.size()); ++i) {
            if (!sc.customOverlay.path.empty() && m_CustomOverlays[i].path == sc.customOverlay.path) {
                m_EditingOverlayIdx = i;
                break;
            }
        }
        m_EditingOverlay = sc.customOverlay;
        m_OverlayEditorOpen = true;
        m_Main->set_overlay_editor_open(true);
        CloseSongEditorIfClean();
        SyncOverlayEditorUiFromState();
    } else {
        OpenNewOverlayEditor(true);
    }
}

void SlintApp::SyncOverlayTimerToAll(const CustomOverlayConfig& src) {
    if (src.path.empty()) return;
    for (auto& cov : m_CustomOverlays) {
        if (cov.path == src.path) {
            cov.initialSec   = src.initialSec;
            cov.currentSec   = src.currentSec;
            cov.timerRunning = src.timerRunning;
            cov.clockMode    = src.clockMode;
            cov.timeFormat   = src.timeFormat;
        }
    }
    for (auto& sc : m_Screens) {
        if (sc.hasCustomOverlay && sc.customOverlay.path == src.path) {
            sc.customOverlay.initialSec   = src.initialSec;
            sc.customOverlay.currentSec   = src.currentSec;
            sc.customOverlay.timerRunning = src.timerRunning;
            sc.customOverlay.clockMode    = src.clockMode;
            sc.customOverlay.timeFormat   = src.timeFormat;
        }
    }
}

void SlintApp::ApplyOverlayConfigToTargets(const CustomOverlayConfig& cfg, int explicitTargetMode) {
    if (explicitTargetMode >= 0) {
        m_Registry.setTargetFromLegacyMode(explicitTargetMode);
        m_Main->set_output_target_mode(OutputTargetMode());
        if (explicitTargetMode >= 1) m_Main->set_inspected_screen_idx(InspectedScreenIdx());
    }
    for (int i = 0; i < static_cast<int>(m_Screens.size()); ++i) {
        if (!IsScreenTargeted(i)) continue;
        m_Screens[i].customOverlay    = cfg;
        m_Screens[i].hasCustomOverlay = true;
    }
    // Con destino explícito se conserva visible en el monitor; sin él el destino no cambió.
    RefreshOverlayQueueModel();
    RefreshOverlayLayers();
    SyncClockOverlay();
    SyncScreenOutputs();
}

void SlintApp::SaveOverlayEditor(bool alsoApply) {
    SyncOverlayEditorStateFromUi();
    SaveCustomOverlayToDisk(m_EditingOverlay);

    if (m_EditingOverlayIdx >= 0 && m_EditingOverlayIdx < static_cast<int>(m_CustomOverlays.size())) {
        m_CustomOverlays[m_EditingOverlayIdx] = m_EditingOverlay;
    } else {
        m_CustomOverlays.push_back(m_EditingOverlay);
        m_EditingOverlayIdx = static_cast<int>(m_CustomOverlays.size()) - 1;
    }

    // Update any screen or queue entry referencing this overlay path
    for (int i = 0; i < m_ServiceQueue.Size(); ++i) {
        const pcore::QueueItem* oq = m_ServiceQueue.At(i);
        if (oq && oq->category == pcore::QueueCategory::Overlays && oq->isCustom &&
            oq->path == m_EditingOverlay.path && oq->title != m_EditingOverlay.name) {
            pcore::QueueItem c = *oq;
            c.title = m_EditingOverlay.name;
            m_ServiceQueue.Replace(i, std::move(c));
        }
    }
    for (auto& sc : m_Screens) {
        if (sc.hasCustomOverlay && sc.customOverlay.path == m_EditingOverlay.path) {
            sc.customOverlay = m_EditingOverlay;
        }
    }

    if (alsoApply) {
        ApplyOverlayConfigToTargets(m_EditingOverlay);
    } else {
        RefreshOverlayQueueModel();
        RefreshOverlayLayers();
        SyncClockOverlay();
        SyncScreenOutputs();
    }
    m_OverlayEditorOpen = false;
    m_Main->set_overlay_editor_open(false);
    AppendDebugLog("Overlay guardado: " + m_EditingOverlay.name);
}

void SlintApp::CancelOverlayEditor() {
    m_OverlayEditorOpen = false;
    m_Main->set_overlay_editor_open(false);
}

void SlintApp::OverlayEditorSetMinutes(int mins) {
    OverlayEditorSetManualTime(std::to_string(std::max(1, mins)), "00");
}

void SlintApp::OverlayEditorSetManualTime(const std::string& minStr, const std::string& secStr) {
    auto parseInt = [](const std::string& raw) -> int {
        int val = 0;
        bool any = false;
        for (unsigned char c : raw) {
            if (std::isdigit(c)) {
                val = std::min(val * 10 + (c - '0'), 99999);
                any = true;
            }
        }
        return any ? val : 0;
    };

    int total = 0;
    if (minStr.find(':') != std::string::npos) {
        std::vector<int> parts;
        std::stringstream ss(minStr);
        std::string tok;
        while (std::getline(ss, tok, ':')) parts.push_back(parseInt(tok));
        if (parts.size() >= 3) {
            total = parts[0] * 3600 + parts[1] * 60 + parts[2];
        } else if (parts.size() == 2) {
            total = parts[0] * 60 + parts[1];
        } else if (parts.size() == 1) {
            total = parts[0] * 60;
        }
    } else {
        int mins = std::clamp(parseInt(minStr), 0, 999);
        int secs = std::clamp(parseInt(secStr), 0, 3599);
        total = mins * 60 + secs;
    }

    total = std::clamp(total, 1, 359999);
    int outMin = total / 60;
    int outSec = total % 60;
    char secBuf[8];
    std::snprintf(secBuf, sizeof(secBuf), "%02d", outSec);

    m_EditingOverlay.initialSec = total;
    m_EditingOverlay.currentSec = total;
    m_Main->set_ov_ed_initial_min(outMin);
    m_Main->set_ov_ed_manual_min(slint::SharedString(std::to_string(outMin)));
    m_Main->set_ov_ed_manual_sec(slint::SharedString(secBuf));
    m_Main->set_ov_ed_clock_preview(slint::SharedString(FormatOverlayClockText(m_EditingOverlay)));
    SyncOverlayTimerToAll(m_EditingOverlay);
    SyncClockOverlay();
}

void SlintApp::OverlayEditorTimerToggle() {
    m_EditingOverlay.timerRunning = !m_EditingOverlay.timerRunning;
    m_Main->set_ov_ed_timer_running(m_EditingOverlay.timerRunning);
    SyncOverlayTimerToAll(m_EditingOverlay);
    SyncClockOverlay();
}

void SlintApp::OverlayEditorTimerReset() {
    m_EditingOverlay.timerRunning = false;
    m_EditingOverlay.currentSec   = (m_EditingOverlay.clockMode == 1) ? m_EditingOverlay.initialSec : 0;
    m_Main->set_ov_ed_timer_running(false);
    m_Main->set_ov_ed_clock_preview(slint::SharedString(FormatOverlayClockText(m_EditingOverlay)));
    SyncOverlayTimerToAll(m_EditingOverlay);
    SyncClockOverlay();
}

void SlintApp::SetOverlayEditorTextColorRGB(uint8_t r, uint8_t g, uint8_t b) {
    m_EditingOverlay.textR = r; m_EditingOverlay.textG = g; m_EditingOverlay.textB = b;
    m_Main->set_ov_ed_text_r(static_cast<float>(r));
    m_Main->set_ov_ed_text_g(static_cast<float>(g));
    m_Main->set_ov_ed_text_b(static_cast<float>(b));
    m_Main->set_ov_ed_text_color(slint::Color::from_rgb_uint8(r, g, b));
}

void SlintApp::SetOverlayEditorBgColorRGB(uint8_t r, uint8_t g, uint8_t b) {
    m_EditingOverlay.bgR = r; m_EditingOverlay.bgG = g; m_EditingOverlay.bgB = b;
    m_Main->set_ov_ed_bg_color(slint::Color::from_rgb_uint8(r, g, b));
}

void SlintApp::SetOverlayEditorBorderColorRGB(uint8_t r, uint8_t g, uint8_t b) {
    m_EditingOverlay.borderR = r; m_EditingOverlay.borderG = g; m_EditingOverlay.borderB = b;
    m_Main->set_ov_ed_border_color(slint::Color::from_rgb_uint8(r, g, b));
}

void SlintApp::RefreshOverlayLayers() {
    m_OverlayLayerEntries.clear();
    m_OverlayLayersModel->clear();

    int refScr = (InspectedScreenIdx() >= 0 && InspectedScreenIdx() < static_cast<int>(m_Screens.size())) ? InspectedScreenIdx() : 0;
    const bool covLive = !m_Screens.empty() && m_Screens[refScr].hasCustomOverlay;
    const std::string activeCovPath = covLive ? m_Screens[refScr].customOverlay.path : "";
    const std::string activeCovName = covLive ? m_Screens[refScr].customOverlay.name : "";

    auto modeTag = [](const CustomOverlayConfig& ov) -> std::string {
        if (!ov.elements.empty()) return "Canvas";
        if (!ov.showClock) return Tr("Texto / Pleca");
        if (ov.clockMode == 1) {
            int rem = ov.initialSec % 60;
            if (rem == 0) return Tr("Retroceso (") + std::to_string(std::max(1, ov.initialSec / 60)) + "m)";
            char buf[16];
            std::snprintf(buf, sizeof(buf), "%02d:%02d", ov.initialSec / 60, rem);
            return std::string(Tr("Retroceso (")) + buf + ")";
        }
        if (ov.clockMode == 2) return Tr("Cronómetro (↑)");
        return Tr("Hora en Vivo");
    };

    for (int i = 0; i < static_cast<int>(m_CustomOverlays.size()); ++i) {
        const auto& cov = m_CustomOverlays[i];
        bool isOn = covLive && ((!cov.path.empty() && activeCovPath == cov.path) || activeCovName == cov.name);

        MediaEntry m;
        m.title            = cov.name;
        m.subtitle         = isOn ? Tr("• ACTIVO") : modeTag(cov);
        m.path             = cov.path;
        m.isOverlay        = true;
        m.isCustomOverlay  = true;
        m.customOverlayIdx = i;
        m_OverlayLayerEntries.push_back(m);

        LibraryItem item;
        item.title         = slint::SharedString(m.title);
        item.subtitle      = slint::SharedString(Tr(std::string(m.subtitle).c_str()));
        item.path          = slint::SharedString(m.path);
        item.has_thumbnail = false;
        m_OverlayLayersModel->push_back(item);
    }

    std::vector<fs::path> dirs = {
        fs::path(ProyecThor::OverlaysPath()),
        fs::path("assets/overlays")
    };

    bool live = !m_Screens.empty() && m_Screens[refScr].hasOverlayImage;
    std::string activePath = !m_Screens.empty() ? m_Screens[refScr].overlayPath : m_ActiveOverlayPath;
    std::vector<std::string> seen;
    for (const auto& dir : dirs) {
        std::error_code ec;
        if (!fs::exists(dir, ec) || !fs::is_directory(dir, ec)) continue;
        for (const auto& entry : fs::directory_iterator(dir, ec)) {
            if (!entry.is_regular_file(ec)) continue;
            if (!HasExtension(entry.path(), { ".png", ".webp" })) continue;

            std::string fullPath = PathToUtf8(entry.path());
            if (std::find(seen.begin(), seen.end(), fullPath) != seen.end()) continue;
            seen.push_back(fullPath);

            MediaEntry m;
            m.title     = PathToUtf8(entry.path().stem());
            m.subtitle  = (live && activePath == fullPath) ? Tr("• ACTIVO") : "Overlay PNG";
            m.path      = fullPath;
            m.isOverlay = true;
            m_OverlayLayerEntries.push_back(m);

            LibraryItem item;
            item.title    = slint::SharedString(m.title);
            item.subtitle = slint::SharedString(Tr(std::string(m.subtitle).c_str()));
            item.path     = slint::SharedString(m.path);
            slint::Image thumb;
            item.has_thumbnail = LoadOrCreateThumbnail(fullPath, false, thumb);
            if (item.has_thumbnail) item.thumbnail = thumb;
            m_OverlayLayersModel->push_back(item);
        }
    }
}

void SlintApp::SelectOverlayLayer(int index) {
    if (OutputLockBlocks()) return;
    if (index < 0 || index >= static_cast<int>(m_OverlayLayerEntries.size())) return;
    const auto& entry = m_OverlayLayerEntries[index];
    int refScr = (InspectedScreenIdx() >= 0 && InspectedScreenIdx() < static_cast<int>(m_Screens.size())) ? InspectedScreenIdx() : 0;

    if (entry.isCustomOverlay) {
        if (entry.customOverlayIdx < 0 || entry.customOverlayIdx >= static_cast<int>(m_CustomOverlays.size())) return;
        const auto& cov = m_CustomOverlays[entry.customOverlayIdx];
        if (!m_Screens.empty() && m_Screens[refScr].hasCustomOverlay &&
            ((!cov.path.empty() && m_Screens[refScr].customOverlay.path == cov.path) ||
             m_Screens[refScr].customOverlay.name == cov.name)) {
            for (int i = 0; i < static_cast<int>(m_Screens.size()); ++i) {
                if (!IsScreenTargeted(i)) continue;
                m_Screens[i].hasCustomOverlay = false;
            }
            RefreshOverlayQueueModel();
            RefreshOverlayLayers();
            SyncClockOverlay();
            SyncScreenOutputs();
            return;
        }
        ApplyOverlayConfigToTargets(cov);
        return;
    }

    if (!m_Screens.empty() && m_Screens[refScr].overlayPath == entry.path && m_Screens[refScr].hasOverlayImage) {
        for (int i = 0; i < static_cast<int>(m_Screens.size()); ++i) {
            if (!IsScreenTargeted(i)) continue;
            RemoveLayerOnScreen(i, "overlay");
        }
        RefreshOverlayQueueModel();
        RefreshOverlayLayers();
        SyncScreenOutputs();
        return;
    }
    m_ActiveOverlayPath = entry.path;
    auto img = slint::Image::load_from_path(slint::SharedString(entry.path));
    slint::Image thumb;
    bool hasThumb = LoadOrCreateThumbnail(entry.path, false, thumb);
    for (int i = 0; i < static_cast<int>(m_Screens.size()); ++i) {
        if (!IsScreenTargeted(i)) continue;
        m_Screens[i].overlayName     = entry.title;
        m_Screens[i].overlayPath     = entry.path;
        m_Screens[i].hasOverlayImage = true;
        m_Screens[i].overlayImage    = img;
        m_Screens[i].hasOverlayThumb = hasThumb;
        if (hasThumb) m_Screens[i].overlayThumb = thumb;
    }
    RefreshOverlayQueueModel();
    RefreshOverlayLayers();
    SyncScreenOutputs();
}

void SlintApp::AddOverlayLayerToQueue(int index) {
    if (index < 0 || index >= static_cast<int>(m_OverlayLayerEntries.size())) return;
    const auto& entry = m_OverlayLayerEntries[index];
    const bool added = AddOverlayQueueEntry(entry.title, entry.path, entry.isCustomOverlay) >= 0;
    m_Main->set_queue_category(2);
    if (!added) return;
    RefreshOverlayQueueModel();
}

void SlintApp::SelectSolidBgColor(int colorIdx) {
    if (OutputLockBlocks()) return;
    static const struct { const char* name; uint8_t r, g, b; } kSolids[] = {
        {Tr("Negro"),      0,   0,   0},
        {Tr("Carbón"),     18,  18,  21},
        {Tr("Azul Noche"), 8,   18,  38},
        {Tr("Burdeo"),     36,  9,   17},
        {Tr("Esmeralda"),  7,   34,  25},
        {Tr("Violeta"),    23,  10,  43}
    };
    int idx = std::clamp(colorIdx, 0, 5);
    auto c = slint::Color::from_rgb_uint8(kSolids[idx].r, kSolids[idx].g, kSolids[idx].b);
    for (int i = 0; i < static_cast<int>(m_Screens.size()); ++i) {
        if (!IsScreenTargeted(i)) continue;
        m_Screens[i].bgName        = std::string("Color: ") + kSolids[idx].name;
        m_Screens[i].bgPath.clear();
        m_Screens[i].hasBgImage    = false;
        m_Screens[i].bgIsStatic    = false;
        m_Screens[i].bgIsVideo     = false;
        m_Screens[i].hasBgThumb    = false;
        m_Screens[i].bgImage       = slint::Image();
        m_Screens[i].bgThumb       = slint::Image();
        m_Screens[i].bgSolidColor  = c;
        m_Screens[i].bgSolidRgb[0] = kSolids[idx].r / 255.0f;
        m_Screens[i].bgSolidRgb[1] = kSolids[idx].g / 255.0f;
        m_Screens[i].bgSolidRgb[2] = kSolids[idx].b / 255.0f;
    }
    ReleaseStaticSourceIfUnused();
    bool anyVid = false;
    for (const auto& sc : m_Screens) if (sc.bgIsVideo) { anyVid = true; break; }
    if (!anyVid) {
        m_Player.Stop();
        m_HasVideoBg = false;
        m_CurrentBgPath.clear();
    }
    m_HasStaticImage = m_Screens[0].bgIsStatic;
    if (IsScreenTargeted(1)) ClearLanFrame();
    SyncScreenOutputs();
}

void SlintApp::LaunchLegacyImGui() {
#ifdef _WIN32
    std::system("start \"\" ProyecThor.exe");
#else
    std::system("./ProyecThor >/dev/null 2>&1 &");
#endif
}

// ── Capture Devices (V4L2 / DirectShow) & URL to Screen via libmpv ───────────
void SlintApp::RefreshCaptureDevices() {
    m_CaptureDevices.clear();
    m_CaptureModel->clear();
    m_Main->set_selected_capture_idx(-1);

#ifdef _WIN32
    // Windows DirectShow devices via PowerShell / WMI friendly names
    std::string out = RunCommandCapture(
        "powershell -NoProfile -Command \"Get-PnpDevice -Class Camera,Image -Status OK | Select-Object -ExpandProperty FriendlyName\" 2>nul");
    std::istringstream iss(out);
    std::string line;
    while (std::getline(iss, line)) {
        while (!line.empty() && (line.back() == '\r' || line.back() == '\n')) line.pop_back();
        if (line.empty()) continue;
        CaptureDev d;
        d.name = line;
        d.uri  = "av://dshow:video=" + line;
        m_CaptureDevices.push_back(d);
    }
#elif defined(__APPLE__)
    // macOS AVFoundation video capture devices via ffmpeg listing
    std::string out = RunCommandCapture("ffmpeg -f avfoundation -list_devices true -i \"\" 2>&1");
    std::istringstream iss(out);
    std::string line;
    bool inVideoSection = false;
    while (std::getline(iss, line)) {
        if (line.find("AVFoundation video devices:") != std::string::npos) {
            inVideoSection = true;
            continue;
        }
        if (line.find("AVFoundation audio devices:") != std::string::npos) {
            break;
        }
        if (!inVideoSection) continue;
        auto lb = line.rfind('[');
        auto rb = (lb != std::string::npos) ? line.find(']', lb) : std::string::npos;
        if (lb != std::string::npos && rb != std::string::npos && rb > lb + 1) {
            std::string idxStr = line.substr(lb + 1, rb - lb - 1);
            bool allDigits = !idxStr.empty() && std::all_of(idxStr.begin(), idxStr.end(),
                                                            [](unsigned char c) { return std::isdigit(c); });
            if (allDigits) {
                std::string name = line.substr(rb + 1);
                while (!name.empty() && (name.front() == ' ' || name.front() == '\t')) name.erase(name.begin());
                while (!name.empty() && (name.back() == '\r' || name.back() == '\n')) name.pop_back();
                if (!name.empty()) {
                    CaptureDev d;
                    d.name = name + " (AVFoundation #" + idxStr + ")";
                    d.uri  = "av://avfoundation:" + idxStr;
                    m_CaptureDevices.push_back(d);
                }
            }
        }
    }
#else
    // Linux V4L2 devices (/sys/class/video4linux/video*)
    std::error_code ec;
    fs::path v4lDir("/sys/class/video4linux");
    if (fs::exists(v4lDir, ec) && fs::is_directory(v4lDir, ec)) {
        std::vector<fs::path> nodes;
        for (const auto& entry : fs::directory_iterator(v4lDir, ec)) {
            nodes.push_back(entry.path());
        }
        std::sort(nodes.begin(), nodes.end());
        for (const auto& node : nodes) {
            std::string devName = PathToUtf8(node.filename()); // e.g. video0
            std::string friendly = devName;
            std::ifstream nf(node / "name");
            if (nf.is_open()) {
                std::getline(nf, friendly);
                while (!friendly.empty() && (friendly.back() == '\r' || friendly.back() == '\n'))
                    friendly.pop_back();
            }
            // Skip metadata-only nodes if index > 0 when readable
            std::ifstream idxF(node / "index");
            int devIdx = 0;
            if (idxF.is_open()) idxF >> devIdx;
            if (devIdx != 0) continue;

            CaptureDev d;
            d.name = friendly + " (/dev/" + devName + ")";
            d.uri  = "av://v4l2:/dev/" + devName;
            m_CaptureDevices.push_back(d);
        }
    }
#endif

    for (const auto& d : m_CaptureDevices) {
        CaptureDeviceItem item;
        item.name = slint::SharedString(d.name);
        item.uri  = slint::SharedString(d.uri);
        m_CaptureModel->push_back(item);
    }

    if (m_CaptureDevices.empty()) {
        m_Main->set_capture_status(Tr("No se detectaron cámaras ni capturadoras USB activas."));
    } else {
        m_Main->set_capture_status(slint::SharedString(
            std::to_string(m_CaptureDevices.size()) + Tr(" dispositivo(s) de captura detectado(s). Haz clic en uno para proyectarlo.")));
    }
}

void SlintApp::StartCaptureDevice(int index) {
    if (index < 0 || index >= static_cast<int>(m_CaptureDevices.size())) return;
    const auto& dev = m_CaptureDevices[index];

    m_HasStaticImage = false;
    m_HasVideoBg     = true;
    RequestFastTick();
    m_CurrentBgPath  = dev.uri;
    for (int i = 0; i < static_cast<int>(m_Screens.size()); ++i) {
        if (!IsScreenTargeted(i)) continue;
        m_Screens[i].bgName     = "Captura: " + dev.name;
        m_Screens[i].bgPath     = dev.uri;
        m_Screens[i].bgIsStatic = false;
        m_Screens[i].bgIsVideo  = true;
    }
    m_Main->set_capture_status(slint::SharedString(Tr("Capturando en vivo: ") + dev.name + " (" + dev.uri + ")"));
    m_Main->set_media_paused(false);
    m_Main->set_media_muted(true);
    m_Player.PlayLiveStream(dev.uri, false, true, true);
    SyncScreenOutputs();
}

// ── Network Hub: Full ImGui StreamingPanel + FrameEncodeWorker LAN Engine ────
void SlintApp::CopyToClipboard(const std::string& text) {
    if (text.empty()) return;
#ifdef _WIN32
    FILE* p = _popen("clip", "w");
    if (p) { std::fwrite(text.data(), 1, text.size(), p); _pclose(p); }
#elif defined(__APPLE__)
    FILE* p = popen("pbcopy", "w");
    if (p) { std::fwrite(text.data(), 1, text.size(), p); pclose(p); }
#else
    // Try Wayland wl-copy first, then X11 xclip / xsel
    FILE* p = popen("wl-copy 2>/dev/null || xclip -selection clipboard 2>/dev/null || xsel --clipboard --input 2>/dev/null", "w");
    if (p) { std::fwrite(text.data(), 1, text.size(), p); pclose(p); }
#endif
}

void SlintApp::WireLanServerProviders(ProyecThor::Core::NetworkStreamServer& srv) {
    // Keep Chat LAN strictly separate (port 8082)
    srv.SetChatStore(nullptr);

    srv.SetSnapshotProvider([this](int room) -> ProyecThor::Core::StreamSnapshot {
        std::lock_guard<std::mutex> lk(m_LiveSnapMutex);
        ProyecThor::Core::StreamSnapshot s;
        const auto it = m_LanFeeds.find(room);
        if (it != m_LanFeeds.end()) {
            s = it->second.snap;
            // El vídeo lo decodifica un solo reproductor: lo reciben las páginas cuya pantalla tiene vídeo.
            s.hasFrame  = m_LanHasFrame.load() && (room == 0 || it->second.bgIsVideo);
            s.isBgVideo = m_HasVideoBg;
            s.isProjecting = s.isProjecting || s.hasFrame;
        }
        s.version = m_StreamVersion;
        return s;
    });

    srv.SetFrameProvider([this]() -> std::vector<uint8_t> {
        std::lock_guard<std::mutex> lk(m_LanFrameMutex);
        return m_LanLatestJpeg;
    });

    srv.SetFontPathProvider([this](int room) -> std::string {
        std::lock_guard<std::mutex> lk(m_LiveSnapMutex);
        const auto it = m_LanFeeds.find(room);
        return it == m_LanFeeds.end() ? std::string() : it->second.fontPath;
    });

    // Se resuelven aquí (hilo de UI): el proveedor corre en el hilo del servidor.
    const std::string sysRegular = ResolveFontFilePath(m_DefaultSansFont, 400);
    const std::string sysBold    = ResolveFontFilePath(m_DefaultSansFont, 800);
    srv.SetAssetPathProvider([this, sysRegular, sysBold](int room, int i) -> std::string {
        std::lock_guard<std::mutex> lk(m_LiveSnapMutex);
        if (i == -1) return sysRegular;
        if (i == -2) return sysBold;
        const auto it = m_LanFeeds.find(room);
        if (it == m_LanFeeds.end() || i < 0 || i >= static_cast<int>(it->second.assets.size())) return std::string();
        return it->second.assets[static_cast<size_t>(i)];
    });

    srv.SetExactProvider([this](int room) -> std::vector<uint8_t> {
        std::lock_guard<std::mutex> lk(m_LiveSnapMutex);
        const auto it = m_LanFeeds.find(room);
        return it == m_LanFeeds.end() ? std::vector<uint8_t>() : it->second.exactPng;
    });

    srv.SetOverlayPathProvider([this](int room) -> std::string {
        std::lock_guard<std::mutex> lk(m_LiveSnapMutex);
        const auto it = m_LanFeeds.find(room);
        return it == m_LanFeeds.end() ? std::string() : it->second.pngPath;
    });
}

void SlintApp::UpdateLanFrameCapture() {
    if (!IsLanRunning() || m_LanConfig.transparentMode || !m_LanConfig.sendBackground) return;
    if (!m_HasVideoBg) return;
    bool videoWanted = m_Screens.size() <= 1 || m_Screens[1].bgIsVideo;
    for (const auto& [id, dest] : m_RoomDest) {
        const int idx = m_Registry.indexOf(id);
        if (dest < 0 && idx >= 0 && idx < static_cast<int>(m_Screens.size())) videoWanted = videoWanted || m_Screens[idx].bgIsVideo;
    }
    if (!videoWanted) return;
    // Sin clientes viendo /stream o /frame no tiene sentido escalar + JPEG.
    // El primer fotograma se captura siempre: la página solo pide /frame cuando el estado dice que hay uno.
    if (m_LanHasFrame.load() && !m_LanServer->HasRecentFrameDemand()) return;

    int fps = 30;
    if (m_LanConfig.videoMode == ProyecThor::Core::StreamConfig::VideoMode::LowLatency) {
        fps = 8;
    } else if (m_LanConfig.videoMode == ProyecThor::Core::StreamConfig::VideoMode::UltraStable) {
        fps = std::clamp(m_LanConfig.targetFPS, 24, 60);
    }

    const int64_t nowMs = std::chrono::duration_cast<std::chrono::milliseconds>(
        std::chrono::steady_clock::now().time_since_epoch()).count();
    const int64_t intervalMs = std::max<int64_t>(16, 1000 / std::max(1, fps));
    if (nowMs - m_LanLastCaptureMs < intervalMs) return;
    m_LanLastCaptureMs = nowMs;

    std::vector<uint8_t> rgb;
    int w = 0, h = 0;
    if (!m_Player.CopyLatestFrameRgb(rgb, m_LanConfig.frameWidth, m_LanConfig.frameHeight, w, h)) {
        return;
    }

    int q = std::clamp(m_LanConfig.jpegQuality, 20, 100);
    m_LanEncodeWorker.SubmitFrame(std::move(rgb), w, h, q, [this](std::vector<uint8_t> jpeg) {
        if (jpeg.empty()) return;
        {
            std::lock_guard<std::mutex> lk(m_LanFrameMutex);
            m_LanLatestJpeg = std::move(jpeg);
        }
        if (!m_LanHasFrame.exchange(true)) {
            std::lock_guard<std::mutex> lk(m_LiveSnapMutex);
            ++m_StreamVersion;
        }
    });
}

void SlintApp::UpdateLanStaticFrame(const slint::Image& img) {
    if (m_LanConfig.transparentMode || !m_LanConfig.sendBackground) return;
    auto rgbaOpt = img.to_rgba8();
    if (!rgbaOpt.has_value()) return;
    const auto& buf = *rgbaOpt;
    const int srcW = static_cast<int>(buf.width());
    const int srcH = static_cast<int>(buf.height());
    if (srcW <= 0 || srcH <= 0) return;

    int dstW = std::min(srcW, std::max(320, m_LanConfig.frameWidth));
    int dstH = std::min(srcH, std::max(180, m_LanConfig.frameHeight));
    std::vector<uint8_t> rgb(static_cast<size_t>(dstW) * static_cast<size_t>(dstH) * 3);
    const auto* src = reinterpret_cast<const uint8_t*>(buf.begin());
    for (int y = 0; y < dstH; ++y) {
        int sy = (y * srcH) / dstH;
        const uint8_t* sRow = src + static_cast<size_t>(sy) * static_cast<size_t>(srcW) * 4;
        uint8_t* dRow = rgb.data() + static_cast<size_t>(y) * static_cast<size_t>(dstW) * 3;
        for (int x = 0; x < dstW; ++x) {
            int sx = (x * srcW) / dstW;
            dRow[x * 3 + 0] = sRow[sx * 4 + 0];
            dRow[x * 3 + 1] = sRow[sx * 4 + 1];
            dRow[x * 3 + 2] = sRow[sx * 4 + 2];
        }
    }

    int q = std::clamp(m_LanConfig.jpegQuality, 20, 100);
    m_LanEncodeWorker.SubmitFrame(std::move(rgb), dstW, dstH, q, [this](std::vector<uint8_t> jpeg) {
        if (jpeg.empty()) return;
        {
            std::lock_guard<std::mutex> lk(m_LanFrameMutex);
            m_LanLatestJpeg = std::move(jpeg);
        }
        m_LanHasFrame.store(true);
        std::lock_guard<std::mutex> lk(m_LiveSnapMutex);
        ++m_StreamVersion;
    });
}

void SlintApp::ClearLanFrame() {
    {
        std::lock_guard<std::mutex> lk(m_LanFrameMutex);
        m_LanLatestJpeg.clear();
    }
    m_LanHasFrame.store(false);
    std::lock_guard<std::mutex> lk(m_LiveSnapMutex);
    ++m_StreamVersion;
}

void SlintApp::ToggleLanStream() {
    if (IsLanRunning()) {
        m_LanServer->Stop();
        m_LanServer.reset();
        m_Player.SetLanCaptureEnabled(false);
        ClearLanFrame();
        UpdatePlayerRenderSize();
        m_Main->set_lan_running(false);
        m_Main->set_lan_url(Tr("Inactivo — pulsa Iniciar para transmitir video/letras en tu red local"));
        m_Main->set_has_lan_qr(false);
        AppendDebugLog("Servidor LAN detenido.");
    } else {
        ApplyLanConfig();
        int port = 8080;
        try {
            std::string pStr = std::string(m_Main->get_lan_port_input());
            if (!pStr.empty()) port = std::clamp(std::stoi(pStr), 1024, 65535);
        } catch (...) { port = 8080; }

        std::string hostIp = std::string(m_Main->get_lan_host_ip());
        while (!hostIp.empty() && hostIp.front() == ' ') hostIp.erase(hostIp.begin());
        while (!hostIp.empty() && hostIp.back() == ' ')  hostIp.pop_back();

        // Exact ImGui PresentationCore::ToggleNetworkStream lifecycle (fresh server instance)
        m_LanServer = std::make_unique<ProyecThor::Core::NetworkStreamServer>();
        m_LanServer->SetConfig(m_LanConfig);
        WireLanServerProviders(*m_LanServer);

        if (m_LanServer->Start(port, hostIp)) {
            m_LanServer->SetConfig(m_LanConfig);
            std::string url = m_LanServer->GetBaseURL();
            m_Main->set_lan_running(true);
            m_Main->set_lan_url(slint::SharedString(url));
            m_Main->set_lan_qr_image(GenerateQrImage(url));
            m_Main->set_has_lan_qr(true);

            const bool captureBg = !m_LanConfig.transparentMode && m_LanConfig.sendBackground;
            m_Player.SetLanCaptureEnabled(captureBg);
            UpdatePlayerRenderSize();
            m_LanLastCaptureMs = 0;

            if (captureBg && m_HasStaticImage && m_Main->get_has_live_preview_image()) {
                UpdateLanStaticFrame(m_Main->get_live_preview_image());
            } else {
                std::lock_guard<std::mutex> lk(m_LiveSnapMutex);
                ++m_StreamVersion;
            }
            AppendDebugLog("Transmisión LAN iniciada en " + url);
        } else {
            m_LanServer.reset();
            m_Main->set_lan_url(slint::SharedString(
                Tr("Error al iniciar servidor LAN en puerto ") + std::to_string(port) + Tr(" (¿puerto ocupado?).")));
        }
    }
}

void SlintApp::RefreshSmartTvModel() {
    m_SmartTvModel->clear();
    for (int i = 0; i < static_cast<int>(m_SmartTvDevices.size()); ++i) {
        const auto& d = m_SmartTvDevices[i];
        SmartTvItem item;
        item.name   = slint::SharedString(d.name);
        item.ip     = slint::SharedString(d.ip);
        item.info   = slint::SharedString(
            (d.manufacturer.empty() ? "DLNA / UPnP" : d.manufacturer) + " • " + d.ip + ":" + std::to_string(d.port));
        item.active = (i == m_ActiveSmartTvIdx);
        m_SmartTvModel->push_back(item);
    }
}

void SlintApp::ScanSmartTvsAsync() {
    m_Main->set_smart_tv_scanning(true);
    m_Main->set_smart_tv_status(Tr("Buscando Smart TVs y pantallas DLNA / UPnP en tu red Wi-Fi / LAN..."));

    SpawnTracked([this, alive_ = m_AppAliveFlag]() {
        auto found = ProyecThor::Core::SmartTvCaster::DiscoverDevices(1800);
        slint::invoke_from_event_loop([this, alive_, found = std::move(found)]() mutable {
            if (!alive_->load(std::memory_order_acquire)) return;
            m_SmartTvDevices   = std::move(found);
            m_ActiveSmartTvIdx = -1;
            m_Main->set_smart_tv_scanning(false);
            RefreshSmartTvModel();
            if (m_SmartTvDevices.empty()) {
                m_Main->set_smart_tv_status(
                    Tr("No se detectaron Smart TVs DLNA automáticamente. Puedes ingresar la IP del TV arriba o abrir la URL LAN en el navegador de tu Smart TV."));
            } else {
                m_Main->set_smart_tv_status(slint::SharedString(
                    Tr("Se encontraron ") + std::to_string(m_SmartTvDevices.size()) +
                    Tr(" Smart TV(s) en tu red. Pulsa 'Enviar a TV' para proyectar.")));
            }
        });
    });
}

void SlintApp::CastToSmartTv(int index) {
    if (index < 0 || index >= static_cast<int>(m_SmartTvDevices.size())) return;
    if (!IsLanRunning()) {
        ToggleLanStream();
        if (!IsLanRunning()) {
            m_Main->set_smart_tv_status(Tr("No se pudo iniciar el servidor LAN local para enviar al Smart TV."));
            return;
        }
    }

    auto tv = m_SmartTvDevices[index];
    std::string baseUrl  = m_LanServer->GetBaseURL();
    std::string mjpegUrl = baseUrl + "/live.mjpg";
    std::string jpgUrl   = baseUrl + "/live.jpg";
    m_Main->set_smart_tv_status(slint::SharedString(Tr("Enviando señal en vivo a ") + tv.name + " (" + tv.ip + ")..."));

    SpawnTracked([this, alive_ = m_AppAliveFlag, index, tv, mjpegUrl, jpgUrl, baseUrl]() {
        std::string err;
        bool ok = ProyecThor::Core::SmartTvCaster::CastStreamToTv(tv, mjpegUrl, Tr("ProyecThor En Vivo"), true, err);
        if (!ok) {
            std::string err2;
            ok = ProyecThor::Core::SmartTvCaster::CastStreamToTv(tv, jpgUrl, Tr("ProyecThor En Vivo"), false, err2);
            if (!ok) err += " | Fallback JPEG: " + err2;
        }
        slint::invoke_from_event_loop([this, alive_, index, tv, ok, err, baseUrl]() {
            if (!alive_->load(std::memory_order_acquire)) return;
            if (ok) {
                m_ActiveSmartTvIdx = index;
                RefreshSmartTvModel();
                m_Main->set_smart_tv_status(slint::SharedString(
                    Tr("• Enviando en vivo a ") + tv.name + " (" + tv.ip + Tr("). También disponible en navegador: ") + baseUrl));
            } else {
                m_Main->set_smart_tv_status(slint::SharedString(
                    Tr("El TV (") + tv.name + Tr(") rechazó DLNA (") + err + "). Abre " + baseUrl + Tr(" en el navegador del Smart TV.")));
            }
        });
    });
}

void SlintApp::CastToSmartTvIp(const std::string& rawIp) {
    if (rawIp.empty()) return;
    if (!IsLanRunning()) {
        ToggleLanStream();
        if (!IsLanRunning()) return;
    }

    std::string baseUrl  = m_LanServer->GetBaseURL();
    std::string mjpegUrl = baseUrl + "/live.mjpg";
    std::string jpgUrl   = baseUrl + "/live.jpg";
    m_Main->set_smart_tv_status(slint::SharedString(Tr("Conectando con Smart TV en ") + rawIp + "..."));

    SpawnTracked([this, alive_ = m_AppAliveFlag, rawIp, mjpegUrl, jpgUrl, baseUrl]() {
        ProyecThor::Core::SmartTvDevice dev;
        std::string err;
        if (!ProyecThor::Core::SmartTvCaster::ProbeManualIp(rawIp, dev, err)) {
            slint::invoke_from_event_loop([this, alive_, err, baseUrl]() {
                if (!alive_->load(std::memory_order_acquire)) return;
                m_Main->set_smart_tv_status(slint::SharedString(err + " URL LAN: " + baseUrl));
            });
            return;
        }

        bool ok = ProyecThor::Core::SmartTvCaster::CastStreamToTv(dev, mjpegUrl, Tr("ProyecThor En Vivo"), true, err);
        if (!ok) {
            std::string err2;
            ok = ProyecThor::Core::SmartTvCaster::CastStreamToTv(dev, jpgUrl, Tr("ProyecThor En Vivo"), false, err2);
            if (!ok) err += " | Fallback JPEG: " + err2;
        }

        slint::invoke_from_event_loop([this, alive_, dev, ok, err, baseUrl]() {
            if (!alive_->load(std::memory_order_acquire)) return;
            int foundIdx = -1;
            for (int i = 0; i < static_cast<int>(m_SmartTvDevices.size()); ++i) {
                if (m_SmartTvDevices[i].ip == dev.ip) { foundIdx = i; break; }
            }
            if (foundIdx < 0) {
                m_SmartTvDevices.push_back(dev);
                foundIdx = static_cast<int>(m_SmartTvDevices.size()) - 1;
            }
            if (ok) {
                m_ActiveSmartTvIdx = foundIdx;
                RefreshSmartTvModel();
                m_Main->set_smart_tv_status(slint::SharedString(
                    Tr("• Transmitiendo a ") + dev.name + " (" + dev.ip + ")"));
            } else {
                RefreshSmartTvModel();
                m_Main->set_smart_tv_status(slint::SharedString(
                    Tr("Conectado a ") + dev.name + Tr(", pero DLNA devolvió error (") + err + "). Abre " + baseUrl + Tr(" en el navegador del TV.")));
            }
        });
    });
}

void SlintApp::StopSmartTvCast(int index) {
    if (index < 0 || index >= static_cast<int>(m_SmartTvDevices.size())) return;
    auto tv = m_SmartTvDevices[index];
    SpawnTracked([this, alive_ = m_AppAliveFlag, tv]() {
        std::string err;
        ProyecThor::Core::SmartTvCaster::StopCastOnTv(tv, err);
        slint::invoke_from_event_loop([this, alive_, tv]() {
            if (!alive_->load(std::memory_order_acquire)) return;
            m_ActiveSmartTvIdx = -1;
            RefreshSmartTvModel();
            m_Main->set_smart_tv_status(slint::SharedString(Tr("Transmisión detenida en ") + tv.name + "."));
        });
    });
}

void SlintApp::ApplyLanConfig() {
    m_LanConfig.transparentMode = m_Main->get_lan_transparent();
    m_LanConfig.sendBackground  = m_Main->get_lan_send_bg();
    m_LanConfig.sendText        = m_Main->get_lan_send_text();
    m_LanConfig.sendOverlay     = m_Main->get_lan_send_overlay();

    int resPreset = m_Main->get_lan_res_preset();
    if (resPreset == 0)      { m_LanConfig.frameWidth = 640;  m_LanConfig.frameHeight = 360;  }
    else if (resPreset == 2) { m_LanConfig.frameWidth = 1920; m_LanConfig.frameHeight = 1080; }
    else                     { m_LanConfig.frameWidth = 1280; m_LanConfig.frameHeight = 720;  }

    int vMode = m_Main->get_lan_video_mode();
    if (vMode == 0)      m_LanConfig.videoMode = ProyecThor::Core::StreamConfig::VideoMode::LowLatency;
    else if (vMode == 2) m_LanConfig.videoMode = ProyecThor::Core::StreamConfig::VideoMode::UltraStable;
    else                 m_LanConfig.videoMode = ProyecThor::Core::StreamConfig::VideoMode::HighQuality;

    m_LanConfig.targetFPS   = (m_Main->get_lan_target_fps() >= 60) ? 60 : 30;
    m_LanConfig.jpegQuality = std::clamp(static_cast<int>(std::round(m_Main->get_lan_jpeg_quality())), 20, 100);

    if (m_LanServer) {
        m_LanServer->SetConfig(m_LanConfig);
    }

    const bool captureBg = IsLanRunning() && !m_LanConfig.transparentMode && m_LanConfig.sendBackground;
    m_Player.SetLanCaptureEnabled(captureBg);
    UpdatePlayerRenderSize();

    if (m_LanConfig.transparentMode || !m_LanConfig.sendBackground) {
        ClearLanFrame();
    } else if (IsLanRunning() && m_HasStaticImage && m_Main->get_has_live_preview_image()) {
        UpdateLanStaticFrame(m_Main->get_live_preview_image());
    }
}

void SlintApp::ToggleChatServer() {
    if (m_ChatServer.IsRunning()) {
        m_ChatServer.Stop();
        m_Main->set_chat_running(false);
        m_Main->set_chat_url(Tr("Inactivo — inicia el Chat de Equipo sin activar transmisión de video"));
        m_Main->set_has_chat_qr(false);
    } else {
        if (m_ChatServer.Start(8082)) {
            std::string chatUrl = m_ChatServer.GetBaseURL() + "/chat";
            m_Main->set_chat_running(true);
            m_Main->set_chat_url(slint::SharedString(chatUrl));
            m_Main->set_chat_qr_image(GenerateQrImage(chatUrl));
            m_Main->set_has_chat_qr(true);
            m_LastChatMsgId = 0;
            RefreshChatLog();
        } else {
            m_Main->set_chat_url(Tr("Error al iniciar Chat LAN en puerto 8082 (¿puerto ocupado?)."));
        }
    }
}

// El servidor del celular está siempre activo: no hay nada que configurar.
void SlintApp::StartMobileServer() {
    m_MobileServer.SetCallbacks({
        [this](std::string pin, std::string device, int seconds) {
            slint::invoke_from_event_loop([this, alive = m_AppAliveFlag, pin, device, seconds]() {
                if (!alive->load(std::memory_order_acquire)) return;
                m_Main->set_pair_pin(slint::SharedString(pin.substr(0, 3) + " " + pin.substr(3)));
                m_Main->set_pair_device(slint::SharedString(device));
                m_Main->set_pair_visible(true);
                m_PairTimer.start(slint::TimerMode::SingleShot, std::chrono::seconds(seconds),
                                  [this]() { m_Main->set_pair_visible(false); });
            });
        },
        [this](bool paired, std::string device) {
            slint::invoke_from_event_loop([this, alive = m_AppAliveFlag, paired, device]() {
                if (!alive->load(std::memory_order_acquire)) return;
                m_PairTimer.stop();
                m_Main->set_pair_visible(false);
                if (paired) {
                    SavePersistedState();
                    ShowToast(device + Tr(" conectado"), 1);
                } else {
                    ShowToast(Tr("Emparejamiento cancelado: PIN incorrecto demasiadas veces"), 2);
                }
            });
        },
        // Hilo HTTP: delega en el hilo de UI y espera la respuesta.
        [this](std::string method, std::string route, ApiParams params) -> ApiReply {
            auto promise = std::make_shared<std::promise<ApiReply>>();
            auto future = promise->get_future();
            slint::invoke_from_event_loop([this, alive = m_AppAliveFlag, promise, method, route, params]() {
                if (!alive->load(std::memory_order_acquire)) return;
                try {
                    promise->set_value(HandleMobileApi(method, route, params));
                } catch (const std::exception&) {
                    promise->set_value({500, Tr("{\"error\":\"Error en el PC\"}")});
                }
            });
            // Se abandona si el servidor se está cerrando (el hilo de UI ya no atiende).
            for (int i = 0; i < 100 && m_MobileServer.IsRunning(); ++i) {
                if (future.wait_for(std::chrono::milliseconds(100)) == std::future_status::ready) {
                    try { return future.get(); } catch (const std::future_error&) { break; }
                }
            }
            return {503, Tr("{\"error\":\"El PC no respondió\"}")};
        }
    });
    if (!m_MobileServer.Start(8090)) ShowToast(m_MobileServer.GetLastError(), 3, 5000);
}

void SlintApp::RefreshChatLog() {
    auto msgs = m_ChatStore.GetMessagesSince(0);
    if (msgs.empty()) {
        if (m_ChatServer.IsRunning()) {
            m_Main->set_chat_log(Tr("Chat activo en ") + slint::SharedString(m_ChatServer.GetBaseURL()) + Tr("/chat — sin mensajes aún."));
        } else {
            m_Main->set_chat_log(Tr("Pulsa 'Iniciar Chat LAN (Puerto 8082)' para abrir el chat ligero sin video."));
        }
        return;
    }
    if (msgs.back().id == m_LastChatMsgId) return;
    m_LastChatMsgId = msgs.back().id;

    std::ostringstream oss;
    size_t start = msgs.size() > 10 ? msgs.size() - 10 : 0;
    for (size_t i = start; i < msgs.size(); ++i) {
        if (i > start) oss << "\n";
        oss << "[" << msgs[i].nickname << "] " << msgs[i].text;
    }
    m_Main->set_chat_log(slint::SharedString(oss.str()));
}

void SlintApp::SendOscCommand(const std::string& host, const std::string& portStr,
                              const std::string& address, const std::string& args) {
    int port = 9000;
    try { port = std::stoi(portStr); } catch (...) {}
    auto parsed = ProyecThor::Core::ParseOSCArgs(args);
    std::string err;
    bool ok = ProyecThor::Core::SendOSCMessage(host, port, address, parsed, &err);
    if (ok) {
        m_Main->set_osc_status(slint::SharedString(Tr("Enviado OK -> ") + host + ":" + std::to_string(port) + " " + address));
    } else {
        m_Main->set_osc_status(slint::SharedString(Tr("Error OSC: ") + err));
    }
}


// ── Music Player (Tab 9 - independent audio) ─────────────────────────────────
std::vector<SlintApp::MediaEntry> SlintApp::CollectMusicEntries(const std::vector<std::string>& customDirs) {
    std::vector<fs::path> dirs = {
        Utf8ToFsPath(ProyecThor::GetAssetsPath()) / "audio",
        Utf8ToFsPath(ProyecThor::GetAssetsPath()) / "music"
    };
    for (const auto& customDir : customDirs) {
        if (!customDir.empty()) dirs.emplace_back(Utf8ToFsPath(customDir));
    }
    const std::vector<std::string> audioExts = { ".mp3", ".wav", ".flac", ".ogg", ".m4a", ".opus" };
    std::unordered_set<std::string> seen;
    std::vector<MediaEntry> out;

    for (const auto& dir : dirs) {
        std::error_code ec;
        fs::create_directories(dir, ec);
        if (!fs::exists(dir, ec) || !fs::is_directory(dir, ec)) continue;
        // skip_permission_denied + increment(ec): una carpeta sin permiso no aborta el escaneo.
        std::error_code itEc;
        for (fs::recursive_directory_iterator rit(dir, fs::directory_options::skip_permission_denied, itEc), ritEnd;
             !itEc && rit != ritEnd; rit.increment(itEc)) {
            const auto& entry = *rit;
            if (!entry.is_regular_file(ec)) continue;
            if (!HasExtension(entry.path(), audioExts)) continue;
            std::string p = PathToUtf8(entry.path());
            if (!seen.insert(p).second) continue;

            MediaEntry m;
            m.title    = PathToUtf8(entry.path().stem());
            m.subtitle = PathToUtf8(entry.path().extension()) + " • " + PathToUtf8(entry.path().parent_path().filename());
            m.path     = p;
            m.isAudio  = true;
            m.mtime    = EntryMtime(entry);
            out.push_back(std::move(m));
        }
    }
    SortEntriesByTitle(out);
    return out;
}

int SlintApp::RandomMusicIndex() {
    const int n = static_cast<int>(m_MusicEntries.size());
    if (n <= 1) return 0;
    static std::mt19937 rng{ std::random_device{}() };
    std::uniform_int_distribution<int> dist(0, n - 2);
    int r = dist(rng);
    if (r >= m_CurrentMusicIdx && m_CurrentMusicIdx >= 0) ++r;   // nunca repite la actual
    return r;
}

void SlintApp::ResetMusicNowPlaying() {
    m_CurrentMusicIdx = -1;
    m_Main->set_music_playing(false);
    m_Main->set_music_paused(false);
    m_Main->set_music_position(0.0f);
    m_Main->set_music_time_label("00:00 / 00:00");
    m_Main->set_music_now_playing(Tr("Sin pista en reproducción"));
    m_Main->set_music_now_subtitle(Tr("Selecciona una pista para reproducir"));
    m_Main->set_has_music_now_cover(false);
    RefreshMusicModel();
    RefreshActiveLayersModel();
}

void SlintApp::ApplyScannedMusic(std::vector<MediaEntry> entries) {
    // La pista en reproducción se reubica por ruta (el índice cambia al reescanear).
    std::string curPath;
    if (m_CurrentMusicIdx >= 0 && m_CurrentMusicIdx < static_cast<int>(m_MusicEntries.size()))
        curPath = m_MusicEntries[m_CurrentMusicIdx].path;
    m_CurrentMusicIdx = -1;
    if (!curPath.empty()) {
        for (int i = 0; i < static_cast<int>(entries.size()); ++i) {
            if (entries[i].path == curPath) { m_CurrentMusicIdx = i; break; }
        }
    }
    m_MusicEntries = std::move(entries);
    m_MusicScanned = true;
    RefreshMusicModel();
    AppendDebugLog("Música escaneada: " + std::to_string(m_MusicEntries.size()) + " pista(s).");
}

void SlintApp::ScanMusicTracks() {
    ApplyScannedMusic(CollectMusicEntries(m_MusicScanFolders));
}

struct SlintApp::MusicCoverQueueState {
    std::mutex                mtx;
    std::condition_variable   cv;
    std::deque<std::string>   jobs;
    bool                      workerRunning = false;
};

namespace {
void MusicCoverPaths(const std::string& audioPath, fs::path& cover, fs::path& none) {
    std::error_code ec;
    fs::path thumbDir = fs::path(ProyecThor::GetAssetsPath()) / "thumbnails";
    fs::create_directories(thumbDir, ec);
    const size_t h = std::hash<std::string>{}(audioPath);
    cover = thumbDir / ("music_" + std::to_string(h) + ".jpg");
    none  = thumbDir / ("music_" + std::to_string(h) + ".none");
}

// Carga una imagen reducida (lado mayor <= maxDim) para mostrarla como miniatura:
// evita retener en RAM portadas cover.jpg de varios megapíxeles.
// Variante que devuelve solo el buffer de píxeles (válida en hilos de trabajo).
bool LoadPixelsDownscaled(const std::string& path, int maxDim, slint::SharedPixelBuffer<slint::Rgba8Pixel>& pb) {
    int w = 0, h = 0, comp = 0;
    unsigned char* data = StbiLoadUtf8(path, &w, &h, &comp, 4);
    if (!data || w <= 0 || h <= 0) { if (data) stbi_image_free(data); return false; }
    int tw = w, th = h;
    if (w > maxDim || h > maxDim) {
        const double sc = std::min(static_cast<double>(maxDim) / w, static_cast<double>(maxDim) / h);
        tw = std::max(1, static_cast<int>(std::round(w * sc)));
        th = std::max(1, static_cast<int>(std::round(h * sc)));
    }
    pb = slint::SharedPixelBuffer<slint::Rgba8Pixel>(static_cast<uint32_t>(tw), static_cast<uint32_t>(th));
    if (tw != w || th != h) {
        stbir_resize_uint8_srgb(data, w, h, w * 4, reinterpret_cast<unsigned char*>(pb.begin()),
                                tw, th, tw * 4, STBIR_RGBA);
    } else {
        std::memcpy(pb.begin(), data, static_cast<size_t>(w) * static_cast<size_t>(h) * 4);
    }
    stbi_image_free(data);
    return true;
}

bool LoadImageDownscaled(const std::string& path, int maxDim, slint::Image& out) {
    slint::SharedPixelBuffer<slint::Rgba8Pixel> pb;
    if (!LoadPixelsDownscaled(path, maxDim, pb)) return false;
    out = slint::Image(pb);
    return true;
}

// Hilo de trabajo: extrae la carátula embebida con ffmpeg; siempre deja jpg o marcador .none.
void GenerateMusicCoverFile(const std::string& audioPath, const std::string& ffmpegBin) {
    std::error_code ec;
    fs::path coverPath, noCoverMarker;
    MusicCoverPaths(audioPath, coverPath, noCoverMarker);
    if (fs::exists(coverPath, ec) || fs::exists(noCoverMarker, ec)) return;
#ifdef _WIN32
    const std::string sink = " 2>nul";
#else
    const std::string sink = " >/dev/null 2>&1";
#endif
    const std::string cmd = ffmpegBin + " -nostdin -y -v error -threads 1 -i " + ShellArg(audioPath) +
                            " -an -vcodec mjpeg -vframes 1 -vf scale=240:-1 " +
                            ShellArg(PathToUtf8(coverPath)) + sink;
    RunCommandHiddenStatus(cmd);
    if (!fs::exists(coverPath, ec) || fs::file_size(coverPath, ec) == 0) {
        fs::remove(coverPath, ec);
        std::ofstream m(noCoverMarker);
    }
}
} // namespace

bool SlintApp::ExtractMusicCoverArt(const std::string& audioPath, slint::Image& outImg) {
    if (audioPath.empty()) return false;
    const std::string cacheKey = "music_cover:" + audioPath;
    auto it = m_ThumbCache.find(cacheKey);
    if (it != m_ThumbCache.end()) {
        outImg = it->second;
        return true;
    }

    std::error_code ec;
    fs::path coverPath, noCoverMarker;
    MusicCoverPaths(audioPath, coverPath, noCoverMarker);

    if (fs::exists(coverPath, ec) && fs::file_size(coverPath, ec) > 0) {
        outImg = slint::Image::load_from_path(slint::SharedString(PathToUtf8(coverPath)));
        m_ThumbCache.emplace(cacheKey, outImg);
        return true;
    }
    if (fs::exists(noCoverMarker, ec)) {
        // Sin carátula embebida: probar cover/folder en la misma carpeta (solo stats baratos).
        fs::path dir = fs::path(audioPath).parent_path();
        for (const char* name : { "cover.jpg", "cover.png", "folder.jpg", "folder.png" }) {
            if (fs::exists(dir / name, ec)) {
                // Miniatura reducida y compartida por todas las pistas de la carpeta.
                const std::string folderKey = "folder_cover:" + PathToUtf8(dir / name);
                if (auto fit = m_ThumbCache.find(folderKey); fit != m_ThumbCache.end()) {
                    outImg = fit->second;
                } else if (!LoadImageDownscaled(PathToUtf8(dir / name), 256, outImg)) {
                    outImg = slint::Image::load_from_path(slint::SharedString(PathToUtf8(dir / name)));
                    m_ThumbCache.emplace(folderKey, outImg);
                } else {
                    m_ThumbCache.emplace(folderKey, outImg);
                }
                m_ThumbCache.emplace(cacheKey, outImg);
                return true;
            }
        }
        return false;
    }
    QueueMusicCover(audioPath);   // asíncrono; la fila se refresca al terminar
    return false;
}

void SlintApp::QueueMusicCover(const std::string& audioPath) {
    if (audioPath.empty() || !m_MusicCoverTried.insert(audioPath).second) return;
    if (!m_MusicCoverQueue) m_MusicCoverQueue = std::make_shared<MusicCoverQueueState>();
    auto q = m_MusicCoverQueue;
    std::lock_guard<std::mutex> lk(q->mtx);
    q->jobs.push_back(audioPath);
    if (q->workerRunning) { q->cv.notify_one(); return; }
    q->workerRunning = true;

    auto aliveFlag = m_AppAliveFlag;
    const std::string ffmpeg = ResolveToolCommand("ffmpeg");
    SpawnTracked([this, q, aliveFlag, ffmpeg]() {
        for (;;) {
            std::string job;
            {
                std::unique_lock<std::mutex> lk(q->mtx);
                q->cv.wait_for(lk, std::chrono::seconds(10), [&] { return !q->jobs.empty(); });
                if (q->jobs.empty() || !aliveFlag->load(std::memory_order_acquire)) {
                    q->workerRunning = false;
                    return;
                }
                job = std::move(q->jobs.front());
                q->jobs.pop_front();
            }
            GenerateMusicCoverFile(job, ffmpeg);
            if (!aliveFlag->load(std::memory_order_acquire)) {
                std::lock_guard<std::mutex> lk(q->mtx);
                q->workerRunning = false;
                return;
            }
            slint::invoke_from_event_loop([this, aliveFlag, job]() {
                if (!aliveFlag->load(std::memory_order_acquire)) return;
                OnMusicCoverReady(job);
            });
        }
    });
}

void SlintApp::OnMusicCoverReady(const std::string& /*audioPath*/) {
    // Varias carátulas terminan seguidas: un solo refresco del modelo por ráfaga.
    m_MusicCoverRefreshTimer.start(slint::TimerMode::SingleShot, std::chrono::milliseconds(300),
        [this]() {
            if (m_CurrentMusicIdx >= 0 && m_CurrentMusicIdx < static_cast<int>(m_MusicEntries.size())) {
                slint::Image cov;
                if (ExtractMusicCoverArt(m_MusicEntries[m_CurrentMusicIdx].path, cov)) {
                    m_Main->set_music_now_cover(cov);
                    m_Main->set_has_music_now_cover(true);
                }
            }
            RefreshMusicModel();
        });
}

void SlintApp::PlayMusicTrack(int idx) {
    if (idx < 0 || idx >= static_cast<int>(m_MusicEntries.size())) return;
    m_CurrentMusicIdx = idx;
    const auto& trk = m_MusicEntries[idx];
    m_MusicPlayer.Play(trk.path, m_Main->get_music_loop(), false);
    RequestFastTick();
    m_Main->set_music_playing(true);
    m_Main->set_music_paused(false);
    m_Main->set_music_now_playing(slint::SharedString(trk.title));
    m_Main->set_music_now_subtitle(slint::SharedString(trk.subtitle));
    slint::Image cov;
    if (ExtractMusicCoverArt(trk.path, cov)) {
        m_Main->set_music_now_cover(cov);
        m_Main->set_has_music_now_cover(true);
    } else {
        m_Main->set_has_music_now_cover(false);
    }
    ApplyMusicEqualizer(true);
    ExtractMusicWaveformAsync(trk.path);
    RefreshMusicModel();
    RefreshActiveLayersModel();
    AppendDebugLog("Reproduciendo música: " + trk.title);
}

void SlintApp::ExtractMusicWaveformAsync(const std::string& audioPath) {
    if (audioPath.empty()) return;
    const uint64_t gen = m_WaveExtractGen.fetch_add(1) + 1;

    // Reset real spectrum buffer immediately for the new track
    {
        std::lock_guard<std::mutex> lk(m_SpectrumMutex);
        m_TrackSpectrumFrames.clear();
        m_TrackSpectrumPeak = 0.06f;
    }

    SpawnTracked([this, alive_ = m_AppAliveFlag, audioPath, gen]() {
        // Real 256-point Radix-2 Cooley-Tukey FFT on 16kHz mono PCM (50ms = 800 samples/frame -> 20 real FFT frames/sec!)
        constexpr int kSampleRate = 16000;
        constexpr int kFrameSamples = 800; // 50ms per real spectrum frame
        constexpr int kFftN = 256;
        constexpr int kWaveBins = 56;
        constexpr float kPi = 3.14159265358979323846f;

        // Precompute Hann window + bit-reversal table
        float hann[kFftN];
        for (int i = 0; i < kFftN; ++i) {
            hann[i] = 0.5f * (1.0f - std::cos((2.0f * kPi * static_cast<float>(i)) / static_cast<float>(kFftN - 1)));
        }

        // 12 logarithmic frequency bands spanning 62.5Hz .. 8000Hz (bin k = k * 62.5 Hz)
        static const int kBandRanges[12][2] = {
            { 1, 1 },   //  62 Hz  (Sub)
            { 2, 2 },   // 125 Hz  (Kick/Bass)
            { 3, 4 },   // 187-250 Hz (Warm Bass)
            { 5, 6 },   // 312-375 Hz (Low Mid)
            { 7, 10 },  // 437-625 Hz (Body)
            { 11, 15 }, // 687-937 Hz (Mid)
            { 16, 22 }, // 1.0-1.4 kHz (Vocal Core)
            { 23, 32 }, // 1.4-2.0 kHz (Vocal Upper)
            { 33, 46 }, // 2.1-2.9 kHz (Presence)
            { 47, 66 }, // 2.9-4.1 kHz (Clarity)
            { 67, 94 }, // 4.2-5.9 kHz (Brilliance)
            { 95, 127 } // 5.9-7.9 kHz (Air/Cymbals)
        };
        // Perceptual tilt so high-frequency cymbals/air match sub-bass visually (pink-noise compensation)
        static const float kBandTilt[12] = {
            0.78f, 0.88f, 0.96f, 1.05f, 1.15f, 1.25f, 1.38f, 1.55f, 1.75f, 2.00f, 2.30f, 2.65f
        };

        auto computeRealFftBands = [&](const int16_t* pcm, std::array<float, 12>& outBands) {
            float re[kFftN];
            float im[kFftN];
            // Sample centered 256-sample window inside the 800-sample 50ms frame
            const int offset = (kFrameSamples - kFftN) / 2;
            for (int i = 0; i < kFftN; ++i) {
                re[i] = (static_cast<float>(pcm[offset + i]) / 32768.0f) * hann[i];
                im[i] = 0.0f;
            }
            // Bit-reversal permutation
            for (int i = 1, j = 0; i < kFftN; ++i) {
                int bit = kFftN >> 1;
                for (; j & bit; bit >>= 1) j ^= bit;
                j ^= bit;
                if (i < j) {
                    std::swap(re[i], re[j]);
                    std::swap(im[i], im[j]);
                }
            }
            // Iterative Radix-2 FFT butterflies
            for (int len = 2; len <= kFftN; len <<= 1) {
                float ang = -2.0f * kPi / static_cast<float>(len);
                float wlenRe = std::cos(ang);
                float wlenIm = std::sin(ang);
                for (int i = 0; i < kFftN; i += len) {
                    float wRe = 1.0f, wIm = 0.0f;
                    int half = len >> 1;
                    for (int j = 0; j < half; ++j) {
                        int u = i + j;
                        int v = i + j + half;
                        float tRe = re[v] * wRe - im[v] * wIm;
                        float tIm = re[v] * wIm + im[v] * wRe;
                        re[v] = re[u] - tRe;
                        im[v] = im[u] - tIm;
                        re[u] += tRe;
                        im[u] += tIm;
                        float nextWRe = wRe * wlenRe - wIm * wlenIm;
                        wIm = wRe * wlenIm + wIm * wlenRe;
                        wRe = nextWRe;
                    }
                }
            }
            // Extract true RMS magnitude per logarithmic frequency band
            for (int b = 0; b < 12; ++b) {
                int lo = kBandRanges[b][0];
                int hi = kBandRanges[b][1];
                float sumSq = 0.0f;
                for (int k = lo; k <= hi; ++k) {
                    sumSq += re[k] * re[k] + im[k] * im[k];
                }
                float mag = std::sqrt(sumSq / static_cast<float>(hi - lo + 1)) / (static_cast<float>(kFftN) * 0.25f);
                outBands[b] = mag * kBandTilt[b];
            }
        };

        std::vector<float> frameRms;
        frameRms.reserve(4096);
        std::vector<std::array<float, 12>> batch;
        batch.reserve(16);

#ifdef _WIN32
        std::string cmd = "ffmpeg -v error -threads 1 -i " + ShellArg(audioPath) + " -ac 1 -ar " + std::to_string(kSampleRate) + " -f s16le - 2>nul";
        FILE* pipe = _popen(cmd.c_str(), "rb");
#else
        std::string cmd = "ffmpeg -v error -threads 1 -i " + ShellArg(audioPath) + " -ac 1 -ar " + std::to_string(kSampleRate) + " -f s16le - 2>/dev/null";
        FILE* pipe = popen(cmd.c_str(), "r");
#endif
        if (pipe) {
            int16_t pcmBuf[kFrameSamples];
            while (m_WaveExtractGen.load() == gen) {
                size_t got = std::fread(pcmBuf, sizeof(int16_t), kFrameSamples, pipe);
                if (got < static_cast<size_t>(kFftN)) break;
                if (got < static_cast<size_t>(kFrameSamples)) {
                    std::memset(pcmBuf + got, 0, (kFrameSamples - got) * sizeof(int16_t));
                }

                // Exact frame RMS for the full-song waveform scrubbar
                double sumSq = 0.0;
                for (size_t i = 0; i < got; ++i) {
                    double s = static_cast<double>(pcmBuf[i]) / 32768.0;
                    sumSq += s * s;
                }
                frameRms.push_back(static_cast<float>(std::sqrt(sumSq / static_cast<double>(got))));

                // Real 12-band FFT spectrum for this 50ms slice of the song
                std::array<float, 12> bands{};
                computeRealFftBands(pcmBuf, bands);
                float localMax = 0.0f;
                for (float v : bands) localMax = std::max(localMax, v);
                batch.push_back(bands);

                // Stream progressively every 10 frames (~0.5s of audio) so real waves start dancing immediately!
                if (batch.size() >= 10) {
                    std::lock_guard<std::mutex> lk(m_SpectrumMutex);
                    if (m_WaveExtractGen.load() != gen) break;
                    for (const auto& f : batch) {
                        for (float v : f) m_TrackSpectrumPeak = std::max(m_TrackSpectrumPeak, v);
                        m_TrackSpectrumFrames.push_back(f);
                    }
                    batch.clear();
                }
            }
#ifdef _WIN32
            _pclose(pipe);
#else
            pclose(pipe);
#endif
        }

        if (m_WaveExtractGen.load() != gen) return;

        // Flush remaining frames
        if (!batch.empty()) {
            std::lock_guard<std::mutex> lk(m_SpectrumMutex);
            for (const auto& f : batch) {
                for (float v : f) m_TrackSpectrumPeak = std::max(m_TrackSpectrumPeak, v);
                m_TrackSpectrumFrames.push_back(f);
            }
        }

        // Build high-res 56-bar real full-track waveform envelope
        std::vector<float> bins(kWaveBins, 0.12f);
        float avgE = 0.45f;
        if (!frameRms.empty()) {
            float maxE = 0.001f;
            for (int b = 0; b < kWaveBins; ++b) {
                size_t start = (static_cast<size_t>(b) * frameRms.size()) / kWaveBins;
                size_t end   = std::max(start + 1, (static_cast<size_t>(b + 1) * frameRms.size()) / kWaveBins);
                end = std::min(end, frameRms.size());
                float acc = 0.0f;
                for (size_t k = start; k < end; ++k) acc += frameRms[k];
                float v = acc / static_cast<float>(std::max<size_t>(1, end - start));
                bins[b] = v;
                if (v > maxE) maxE = v;
            }
            float sumNorm = 0.0f;
            for (int b = 0; b < kWaveBins; ++b) {
                float norm = std::pow(std::clamp(bins[b] / maxE, 0.0f, 1.0f), 0.72f);
                bins[b] = std::clamp(0.08f + norm * 0.92f, 0.08f, 1.0f);
                sumNorm += bins[b];
            }
            avgE = sumNorm / static_cast<float>(kWaveBins);
        }

        slint::invoke_from_event_loop([this, alive_, gen, bins = std::move(bins), avgE]() {
            if (!alive_->load(std::memory_order_acquire)) return;
            if (m_WaveExtractGen.load() != gen) return;
            m_MusicTrackEnvelope  = bins;
            m_MusicTrackAvgEnergy = std::max(0.12f, avgE);
            m_MusicTrackWaveModel->clear();
            for (float v : m_MusicTrackEnvelope) {
                m_MusicTrackWaveModel->push_back(v);
            }
        });
    });
}

void SlintApp::ApplyMusicEqualizer(bool force) {
    bool eqOn  = m_Main->get_music_eq_enabled();
    bool dynOn = m_Main->get_music_dynamic_eq();

    float base[5] = {
        eqOn ? m_Main->get_music_eq_60()    : 0.0f,
        eqOn ? m_Main->get_music_eq_230()   : 0.0f,
        eqOn ? m_Main->get_music_eq_910()   : 0.0f,
        eqOn ? m_Main->get_music_eq_3600()  : 0.0f,
        eqOn ? m_Main->get_music_eq_12000() : 0.0f
    };

    float finalBands[5];
    for (int i = 0; i < 5; ++i) {
        finalBands[i] = std::clamp(base[i] + (dynOn ? m_DynEqOffsets[i] : 0.0f), -12.0f, 12.0f);
    }

    if (!force && dynOn) {
        float maxDelta = 0.0f;
        for (int i = 0; i < 5; ++i) {
            maxDelta = std::max(maxDelta, std::abs(finalBands[i] - m_DynEqApplied[i]));
        }
        if (maxDelta < 0.45f) return;
    }

    for (int i = 0; i < 5; ++i) m_DynEqApplied[i] = finalBands[i];

    if (m_MusicPlayer.IsPlaying() || m_CurrentMusicIdx >= 0) {
        m_MusicPlayer.SetMusicAudioFx(
            eqOn, dynOn,
            finalBands[0], finalBands[1], finalBands[2], finalBands[3], finalBands[4]);
    }
}

void SlintApp::ApplyMusicEqPreset(int presetIdx) {
    m_Main->set_music_eq_enabled(true);
    m_Main->set_music_eq_preset(presetIdx);
    switch (presetIdx) {
        case 1: // Alabanza (Warm lows + open highs)
            m_Main->set_music_eq_60(4.0f);  m_Main->set_music_eq_230(2.0f);
            m_Main->set_music_eq_910(1.0f); m_Main->set_music_eq_3600(3.0f); m_Main->set_music_eq_12000(4.5f);
            break;
        case 2: // Voz / Predicación
            m_Main->set_music_eq_60(-4.0f); m_Main->set_music_eq_230(-1.5f);
            m_Main->set_music_eq_910(4.0f); m_Main->set_music_eq_3600(3.5f); m_Main->set_music_eq_12000(1.5f);
            break;
        case 3: // Acústico
            m_Main->set_music_eq_60(1.5f);  m_Main->set_music_eq_230(2.5f);
            m_Main->set_music_eq_910(1.5f); m_Main->set_music_eq_3600(2.5f); m_Main->set_music_eq_12000(3.0f);
            break;
        case 4: // Bajos Profundos
            m_Main->set_music_eq_60(7.0f);  m_Main->set_music_eq_230(4.0f);
            m_Main->set_music_eq_910(0.0f); m_Main->set_music_eq_3600(1.0f); m_Main->set_music_eq_12000(2.0f);
            break;
        case 5: // Estudio (Hi-Fi)
            m_Main->set_music_eq_60(2.0f);  m_Main->set_music_eq_230(0.5f);
            m_Main->set_music_eq_910(0.0f); m_Main->set_music_eq_3600(2.0f); m_Main->set_music_eq_12000(3.5f);
            break;
        default: // 0: Plano
            m_Main->set_music_eq_60(0.0f);  m_Main->set_music_eq_230(0.0f);
            m_Main->set_music_eq_910(0.0f); m_Main->set_music_eq_3600(0.0f); m_Main->set_music_eq_12000(0.0f);
            break;
    }
    ApplyMusicEqualizer(true);
}

void SlintApp::UpdateMusicWaveformAndDynamicEq() {
    const bool active = m_MusicPlayer.IsPlaying() && !m_MusicPlayer.IsPaused();
    if (!active) {
        if (!m_WaveIdleSettled) {
            bool allCalm = true;
            for (int i = 0; i < 12; ++i) {
                m_LiveWaveSmoothed[i] += (0.08f - m_LiveWaveSmoothed[i]) * 0.25f;
                if (std::abs(m_LiveWaveSmoothed[i] - 0.08f) > 0.008f) allCalm = false;
                m_MusicLiveWaveModel->set_row_data(i, m_LiveWaveSmoothed[i]);
            }
            m_WaveIdleSettled = allCalm;
        }
        return;
    }

    m_WaveIdleSettled = false;

    // Sample 100% REAL millisecond-synced 12-band FFT spectrum of the currently playing song!
    const int64_t timeMs = std::max<int64_t>(0, m_MusicPlayer.GetTimeMs());
    std::array<float, 12> rawBands{};
    float normPeak = 0.08f;
    bool hasRealSpectrum = false;
    {
        std::lock_guard<std::mutex> lk(m_SpectrumMutex);
        if (!m_TrackSpectrumFrames.empty()) {
            hasRealSpectrum = true;
            normPeak = std::max(0.04f, m_TrackSpectrumPeak * 0.82f);
            float exactFrame = static_cast<float>(timeMs) / 50.0f; // 50ms per FFT frame
            int maxIdx = static_cast<int>(m_TrackSpectrumFrames.size()) - 1;
            int i0 = std::clamp(static_cast<int>(std::floor(exactFrame)), 0, maxIdx);
            int i1 = std::clamp(i0 + 1, 0, maxIdx);
            float frac = std::clamp(exactFrame - static_cast<float>(i0), 0.0f, 1.0f);
            for (int b = 0; b < 12; ++b) {
                rawBands[b] = m_TrackSpectrumFrames[i0][b] * (1.0f - frac)
                            + m_TrackSpectrumFrames[i1][b] * frac;
            }
        }
    }

    const bool eqActive = m_Main->get_music_eq_enabled() || m_Main->get_music_dynamic_eq();
    const float eqGains[5] = {
        eqActive ? ((m_Main->get_music_eq_enabled() ? m_Main->get_music_eq_60()    : 0.0f) + (m_Main->get_music_dynamic_eq() ? m_DynEqOffsets[0] : 0.0f)) : 0.0f,
        eqActive ? ((m_Main->get_music_eq_enabled() ? m_Main->get_music_eq_230()   : 0.0f) + (m_Main->get_music_dynamic_eq() ? m_DynEqOffsets[1] : 0.0f)) : 0.0f,
        eqActive ? ((m_Main->get_music_eq_enabled() ? m_Main->get_music_eq_910()   : 0.0f) + (m_Main->get_music_dynamic_eq() ? m_DynEqOffsets[2] : 0.0f)) : 0.0f,
        eqActive ? ((m_Main->get_music_eq_enabled() ? m_Main->get_music_eq_3600()  : 0.0f) + (m_Main->get_music_dynamic_eq() ? m_DynEqOffsets[3] : 0.0f)) : 0.0f,
        eqActive ? ((m_Main->get_music_eq_enabled() ? m_Main->get_music_eq_12000() : 0.0f) + (m_Main->get_music_dynamic_eq() ? m_DynEqOffsets[4] : 0.0f)) : 0.0f
    };

    float volFactor = std::clamp(m_Main->get_music_volume() / 100.0f, 0.12f, 1.25f);
    // Energía "cruda" (sin EQ ni volumen) para el controlador dinámico: así no se retroalimenta
    // con su propia corrección ni cambia al mover el volumen.
    float rawLow = 0.0f, rawMid = 0.0f, rawHigh = 0.0f;

    for (int i = 0; i < 12; ++i) {
        float targetAmp = 0.08f;
        float rawNorm   = 0.0f;
        if (hasRealSpectrum) {
            int eqIdx = std::clamp((i * 5) / 12, 0, 4);
            float eqScale = std::pow(10.0f, eqGains[eqIdx] / 28.0f);
            // Perceptual dB compression (pow 0.62) so both quiet acoustic passages and loud drums read clearly
            rawNorm = std::pow(std::clamp(rawBands[i] / normPeak, 0.0f, 1.25f), 0.62f);
            targetAmp = std::clamp(0.06f + rawNorm * 0.94f * eqScale * volFactor, 0.06f, 1.0f);
        }
        // Real studio RTA ballistics: fast attack (0.72) for kicks/snares, smooth release (0.28)
        float coeff = (targetAmp > m_LiveWaveSmoothed[i]) ? 0.72f : 0.28f;
        m_LiveWaveSmoothed[i] += (targetAmp - m_LiveWaveSmoothed[i]) * coeff;
        m_MusicLiveWaveModel->set_row_data(i, m_LiveWaveSmoothed[i]);

        if (i < 3)      rawLow  += rawNorm;
        else if (i < 8) rawMid  += rawNorm;
        else            rawHigh += rawNorm;
    }

    // EQ dinámico: media móvil de la energía cruda por zona (graves/medios/agudos).
    if (m_Main->get_music_dynamic_eq() && hasRealSpectrum) {
        m_DynLowEma  += (rawLow  / 3.0f - m_DynLowEma)  * 0.08f;
        m_DynMidEma  += (rawMid  / 5.0f - m_DynMidEma)  * 0.08f;
        m_DynHighEma += (rawHigh / 4.0f - m_DynHighEma) * 0.08f;
    }

    // Controlador continuo (cada ~0.4 s): corrige el balance espectral y compensa la sonoridad
    // en pasajes suaves; la intensidad (0–100 %) escala toda la corrección.
    if (m_Main->get_music_dynamic_eq() && hasRealSpectrum && (++m_DynEqTickCounter >= 12)) {
        m_DynEqTickCounter = 0;
        const float eps       = 0.02f;
        const float intensity = std::clamp(m_Main->get_music_dynamic_eq_intensity() / 100.0f, 0.0f, 1.0f);
        const float lowAvg = m_DynLowEma, midAvg = m_DynMidEma, highAvg = m_DynHighEma;
        const float totalE = (lowAvg + midAvg + highAvg) / 3.0f;

        const float lowDev   = std::log2((lowAvg + eps)  / (midAvg * 1.05f + eps));  // >0: graves cargados
        const float highDev  = std::log2((highAvg + eps) / (midAvg * 0.80f + eps));  // <0: falta brillo
        const float presDev  = std::clamp(std::log2((midAvg + eps) / (lowAvg + eps)), 0.0f, 1.0f);
        const float quiet    = std::clamp((0.40f - totalE) / 0.40f, 0.0f, 1.0f);     // pasaje suave
        const float loud     = std::clamp((totalE - 0.55f) / 0.45f, 0.0f, 1.0f);     // pasaje fuerte

        float target[5];
        target[0] = std::clamp(-lowDev * 1.8f, -2.5f, 2.5f) + quiet * 2.4f;
        target[1] = std::clamp(-lowDev * 0.8f, -1.2f, 1.2f) + quiet * 1.2f;
        target[2] = std::clamp( lowDev * 0.5f, -0.8f, 0.8f);
        target[3] = -presDev * loud * 2.4f + quiet * 1.4f;
        target[4] = std::clamp(-highDev * 1.2f, -1.5f, 2.0f) + quiet * 2.0f;

        std::string mode;
        if (quiet > 0.30f)                  mode = Tr("Realce íntimo");
        else if (presDev * loud > 0.25f)    mode = Tr("Control de presencia");
        else if (lowDev > 0.5f)             mode = Tr("Control de graves");
        else if (highDev < -0.5f)           mode = Tr("Abriendo brillo");
        else                                mode = Tr("Balance estable");

        for (int b = 0; b < 5; ++b) {
            const float want = target[b] * intensity;
            // Variación máxima por actualización: sin saltos audibles al cambiar de pasaje.
            m_DynEqOffsets[b] += std::clamp((want - m_DynEqOffsets[b]) * 0.45f, -0.6f, 0.6f);
            m_DynEqOffsetsModel->set_row_data(b, m_DynEqOffsets[b]);
        }
        if (mode != m_DynEqMode) {
            m_DynEqMode = mode;
            m_Main->set_music_dynamic_eq_status(slint::SharedString(Tr("EQ Dinámica • ") + mode));
        }
        ApplyMusicEqualizer(false);
    }
}

void SlintApp::ApplyMusicEffects() {
    m_MusicPlayer.SetMusicEffects(
        static_cast<int>(m_Main->get_music_fx_reverb()),
        m_Main->get_music_fx_room(),
        static_cast<int>(m_Main->get_music_fx_echo()),
        static_cast<int>(m_Main->get_music_fx_wide()));
}

void SlintApp::RefreshMusicModel() {
    m_MusicTracksModel->clear();
    for (int i = 0; i < static_cast<int>(m_MusicEntries.size()); ++i) {
        MusicTrackItem item;
        item.title    = slint::SharedString(m_MusicEntries[i].title);
        item.subtitle = slint::SharedString(Tr(std::string(m_MusicEntries[i].subtitle).c_str()));
        item.path     = slint::SharedString(m_MusicEntries[i].path);
        item.playing  = (i == m_CurrentMusicIdx && m_Main->get_music_playing());
        slint::Image cov;
        item.has_cover = ExtractMusicCoverArt(m_MusicEntries[i].path, cov);
        if (item.has_cover) item.cover = cov;
        m_MusicTracksModel->push_back(item);
    }
    RebuildMusicGridRows();
}

void SlintApp::RebuildMusicGridRows() {
    m_MusicGridRowsModel->clear();
    constexpr int kCols = 4;
    // Buscador de Música: filtra la cuadrícula; cell.index sigue siendo el índice real.
    const std::string needle = FoldKey(std::string(m_Main->get_music_search()));
    std::vector<int> visible;
    for (int i = 0; i < static_cast<int>(m_MusicTracksModel->row_count()); ++i) {
        if (!needle.empty() && i < static_cast<int>(m_MusicEntries.size()) &&
            FoldKey(m_MusicEntries[i].title).find(needle) == std::string::npos &&
            FoldKey(m_MusicEntries[i].subtitle).find(needle) == std::string::npos) continue;
        visible.push_back(i);
    }
    m_Main->set_music_visible_count(static_cast<int>(visible.size()));
    m_MusicVisible = visible;
    const int total = static_cast<int>(visible.size());
    for (int i = 0; i < total; i += kCols) {
        auto cells = std::make_shared<slint::VectorModel<MusicGridCell>>();
        for (int c = 0; c < kCols; ++c) {
            MusicGridCell cell;
            int vIdx = i + c;
            if (vIdx < total) {
                const int idx = visible[vIdx];
                if (auto trk = m_MusicTracksModel->row_data(idx)) {
                    cell.index     = idx;
                    cell.title     = trk->title;
                    cell.subtitle  = trk->subtitle;
                    cell.path      = trk->path;
                    cell.playing   = trk->playing;
                    cell.cover     = trk->cover;
                    cell.has_cover = trk->has_cover;
                    cell.valid     = true;
                }
            } else {
                cell.index = -1;
                cell.valid = false;
            }
            cells->push_back(cell);
        }
        MusicGridRow row;
        row.cells = cells;
        m_MusicGridRowsModel->push_back(row);
    }
}

void SlintApp::RefreshMusicScanFoldersModel() {
    m_MusicScanFoldersModel->clear();
    for (const auto& dir : m_MusicScanFolders) {
        m_MusicScanFoldersModel->push_back(slint::SharedString(dir));
    }
}

void SlintApp::AddMusicScanFolder(const std::string& rawPath) {
    std::string p = rawPath;
    while (!p.empty() && (p.back() == '\n' || p.back() == '\r' || p.back() == ' ')) p.pop_back();
    while (!p.empty() && p.front() == ' ') p.erase(p.begin());
    if (p.empty()) return;
    std::error_code ec;
    if (!fs::exists(p, ec) || !fs::is_directory(p, ec)) return;
    if (std::find(m_MusicScanFolders.begin(), m_MusicScanFolders.end(), p) == m_MusicScanFolders.end()) {
        m_MusicScanFolders.push_back(p);
        RefreshMusicScanFoldersModel();
        SavePersistedState();
        ScanMusicTracks();
        if (m_ActiveTab == 13) RefreshLibraryHub();
        AppendDebugLog("Carpeta de música agregada: " + p);
    }
}

void SlintApp::RemoveMusicScanFolder(int idx) {
    if (idx < 0 || idx >= static_cast<int>(m_MusicScanFolders.size())) return;
    m_MusicScanFolders.erase(m_MusicScanFolders.begin() + idx);
    RefreshMusicScanFoldersModel();
    SavePersistedState();
    ScanMusicTracks();
    if (m_ActiveTab == 13) RefreshLibraryHub();
}

void SlintApp::BrowseMusicFolderAsync() {
    SpawnTracked([this, alive_ = m_AppAliveFlag]() {
        std::string selectedDir;
#ifdef _WIN32
        char cmd[] = "powershell -NoProfile -Command \"Add-Type -AssemblyName System.Windows.Forms; "
                     "$d = New-Object System.Windows.Forms.FolderBrowserDialog; "
                     "$d.Description = 'Selecciona una carpeta de música para ProyecThor'; "
                     "if($d.ShowDialog() -eq 'OK'){ Write-Output $d.SelectedPath }\"";
        selectedDir = RunCommandCapture(cmd);
#elif defined(__APPLE__)
        selectedDir = RunCommandCapture(
            "osascript -e 'POSIX path of (choose folder with prompt \"Selecciona una carpeta de música para ProyecThor\")' 2>/dev/null");
#else
        selectedDir = RunNativeDialog(true, false, Tr("Seleccionar carpeta de música"));
#endif
        while (!selectedDir.empty() && (selectedDir.back() == '\n' || selectedDir.back() == '\r')) {
            selectedDir.pop_back();
        }
        if (selectedDir.empty()) return;
        slint::invoke_from_event_loop([this, alive_, selectedDir]() {
            if (!alive_->load(std::memory_order_acquire)) return;
            AddMusicScanFolder(selectedDir);
        });
    });
}

// ── Generic custom scan folders (Letras / Multimedia / Backgrounds) ──────────
// One implementation keyed by category replaces four near-identical copies of
// the music folder logic. Each category points at its own vector + model and
// knows how to re-scan and refresh the relevant views after a change.
const char* SlintApp::ScanFolderCategoryLabel(ScanFolderCategory cat) {
    switch (cat) {
        case ScanFolderCategory::Song:       return Tr("Letras");
        case ScanFolderCategory::Media:      return Tr("Multimedia");
        case ScanFolderCategory::Background: return "Backgrounds";
    }
    return "";
}

void SlintApp::RefreshScanFoldersModel(ScanFolderCategory cat) {
    std::vector<std::string>* folders = nullptr;
    std::shared_ptr<slint::VectorModel<slint::SharedString>> model;
    switch (cat) {
        case ScanFolderCategory::Song:       folders = &m_SongScanFolders;  model = m_SongScanFoldersModel;  break;
        case ScanFolderCategory::Media:      folders = &m_MediaScanFolders; model = m_MediaScanFoldersModel; break;
        case ScanFolderCategory::Background: folders = &m_BgScanFolders;    model = m_BgScanFoldersModel;    break;
    }
    if (!folders || !model) return;
    model->clear();
    for (const auto& dir : *folders) {
        model->push_back(slint::SharedString(dir));
    }
}

// Re-scan the libraries affected by the given category and refresh the views.
void SlintApp::ApplyScanFolderChange(ScanFolderCategory cat) {
    switch (cat) {
        case ScanFolderCategory::Song:
            m_CachedTabEntries.erase(0);
            if (m_ActiveTab == 0) LoadTabData(0);
            break;
        case ScanFolderCategory::Media:
            m_CachedTabEntries.erase(2);
            if (m_ActiveTab == 2) LoadTabData(2);
            break;
        case ScanFolderCategory::Background:
            RefreshBgDock();
            break;
    }
    if (m_ActiveTab == 13) RefreshLibraryHub();
}

void SlintApp::AddScanFolder(ScanFolderCategory cat, const std::string& rawPath) {
    std::vector<std::string>* folders = nullptr;
    switch (cat) {
        case ScanFolderCategory::Song:       folders = &m_SongScanFolders;  break;
        case ScanFolderCategory::Media:      folders = &m_MediaScanFolders; break;
        case ScanFolderCategory::Background: folders = &m_BgScanFolders;    break;
    }
    if (!folders) return;

    std::string p = rawPath;
    while (!p.empty() && (p.back() == '\n' || p.back() == '\r' || p.back() == ' ')) p.pop_back();
    while (!p.empty() && p.front() == ' ') p.erase(p.begin());
    if (p.empty()) return;
    std::error_code ec;
    if (!fs::exists(p, ec) || !fs::is_directory(p, ec)) return;
    if (std::find(folders->begin(), folders->end(), p) == folders->end()) {
        folders->push_back(p);
        RefreshScanFoldersModel(cat);
        SavePersistedState();
        ApplyScanFolderChange(cat);
        AppendDebugLog(std::string("Carpeta de ") + ScanFolderCategoryLabel(cat) + " agregada: " + p);
    }
}

void SlintApp::RemoveScanFolder(ScanFolderCategory cat, int idx) {
    std::vector<std::string>* folders = nullptr;
    switch (cat) {
        case ScanFolderCategory::Song:       folders = &m_SongScanFolders;  break;
        case ScanFolderCategory::Media:      folders = &m_MediaScanFolders; break;
        case ScanFolderCategory::Background: folders = &m_BgScanFolders;    break;
    }
    if (!folders) return;
    if (idx < 0 || idx >= static_cast<int>(folders->size())) return;
    folders->erase(folders->begin() + idx);
    RefreshScanFoldersModel(cat);
    SavePersistedState();
    ApplyScanFolderChange(cat);
}

void SlintApp::BrowseScanFolderAsync(ScanFolderCategory cat) {
    std::string promptTitle = std::string(Tr("Seleccionar carpeta de ")) + ScanFolderCategoryLabel(cat);
    SpawnTracked([this, alive_ = m_AppAliveFlag, cat, promptTitle]() {
        std::string selectedDir;
#ifdef _WIN32
        std::string psCmd = "powershell -NoProfile -Command \"Add-Type -AssemblyName System.Windows.Forms; "
                            "$d = New-Object System.Windows.Forms.FolderBrowserDialog; "
                            "$d.Description = '" + promptTitle + " para ProyecThor'; "
                            "if($d.ShowDialog() -eq 'OK'){ Write-Output $d.SelectedPath }\"";
        selectedDir = RunCommandCapture(psCmd.c_str());
#elif defined(__APPLE__)
        std::string osaCmd = "osascript -e 'POSIX path of (choose folder with prompt \"" + promptTitle +
                             " para ProyecThor\")' 2>/dev/null";
        selectedDir = RunCommandCapture(osaCmd.c_str());
#else
        selectedDir = RunNativeDialog(true, false, promptTitle);
#endif
        while (!selectedDir.empty() && (selectedDir.back() == '\n' || selectedDir.back() == '\r')) {
            selectedDir.pop_back();
        }
        if (selectedDir.empty()) return;
        slint::invoke_from_event_loop([this, alive_, cat, selectedDir]() {
            if (!alive_->load(std::memory_order_acquire)) return;
            AddScanFolder(cat, selectedDir);
        });
    });
}

void SlintApp::RefreshLibraryHub() {
    LoadHubFavorites();

    // Ensure lightweight caches exist for Songs (0), Media (2), Documents (10), Music (9), Bibles (1)
    auto ensureTab = [this](int tab) -> const std::vector<MediaEntry>& {
        auto it = m_CachedTabEntries.find(tab);
        if (it == m_CachedTabEntries.end()) {
            std::vector<MediaEntry> saved = std::move(m_AllEntries);
            m_AllEntries.clear();
            if (tab == 0)       ScanSongs();
            else if (tab == 2)  ScanMedia(false);
            else if (tab == 10) ScanDocuments();
            m_CachedTabEntries[tab] = std::move(m_AllEntries);  // sin copia profunda
            m_AllEntries = std::move(saved);
            it = m_CachedTabEntries.find(tab);
        }
        return it->second;
    };

    const auto& songs = ensureTab(0);
    const auto& media = ensureTab(2);
    const auto& docs  = ensureTab(10);
    if (!m_MusicScanned) ScanMusicTracks();

    // Count Bible XML files cheaply without parsing
    int bibleCount = static_cast<int>(m_BiblePaths.size());
    if (bibleCount == 0) {
        std::vector<fs::path> bDirs = { ProyecThor::BiblesPath(), fs::path("assets/bibles") };
        std::vector<std::string> bSeen;
        for (const auto& d : bDirs) {
            std::error_code ec;
            if (!fs::exists(d, ec) || !fs::is_directory(d, ec)) continue;
            for (const auto& e : fs::directory_iterator(d, ec)) {
                if (e.is_regular_file(ec) && HasExtension(e.path(), { ".xml" })) {
                    std::string s = PathToUtf8(e.path().filename());
                    if (std::find(bSeen.begin(), bSeen.end(), s) == bSeen.end()) bSeen.push_back(s);
                }
            }
        }
        bibleCount = static_cast<int>(bSeen.size());
    }

    // ── Unified record list across every content source ──
    // kind: 0=Canción, 1=Video/Imagen, 2=Documento/Web, 3=Música, 4=Biblia
    struct HubRecord {
        int         kind = 0;
        std::string title;
        std::string subtitle;
        std::string meta;
        std::string path;
        std::string badge;
        bool        isVideo = false;
        bool        isImage = false;
        int64_t     mtime = 0;   // última modificación (para "Recientes")
        bool        playing = false;
        const MediaEntry* song = nullptr;  // canción: estrofas en minúsculas cacheadas
    };

    auto fileMtime = [](const std::string& p) -> int64_t {
        std::error_code ec;
        fs::path fp = Utf8ToFsPath(p);
        auto t = fs::last_write_time(fp, ec);
        if (ec) return 0;
        return static_cast<int64_t>(t.time_since_epoch().count());
    };

    std::vector<HubRecord> all;
    all.reserve(songs.size() + media.size() + docs.size() + m_MusicEntries.size());

    for (const auto& e : songs) {
        HubRecord r;
        r.kind = 0;
        r.title = e.title;
        r.subtitle = e.subtitle.empty() ? "Letra" : e.subtitle;
        r.meta = e.author;
        r.path = e.path;
        r.badge = "CANCIÓN";
        r.mtime = e.mtime >= 0 ? e.mtime : fileMtime(e.path);
        r.song  = &e;
        all.push_back(std::move(r));
    }
    for (const auto& e : media) {
        HubRecord r;
        r.kind = 1;
        r.title = e.title;
        r.isVideo = e.isVideo;
        r.isImage = e.isImage;
        r.subtitle = e.isVideo ? "Video" : (e.isImage ? "Imagen" : e.subtitle);
        r.path = e.path;
        r.badge = e.isVideo ? "VIDEO" : "IMG";
        r.mtime = e.mtime >= 0 ? e.mtime : fileMtime(e.path);
        all.push_back(std::move(r));
    }
    for (const auto& e : docs) {
        HubRecord r;
        r.kind = 2;
        r.title = e.title;
        r.subtitle = e.subtitle;
        r.path = e.path;
        bool isPdf = HasExtension(Utf8ToFsPath(e.path), { ".pdf" });
        r.badge = e.isWeb ? "WEB" : (isPdf ? "PDF" : "IMG");
        r.mtime = (e.path.rfind("bookmark://", 0) == 0) ? 0
                : (e.mtime >= 0 ? e.mtime : fileMtime(e.path));
        all.push_back(std::move(r));
    }
    for (int i = 0; i < static_cast<int>(m_MusicEntries.size()); ++i) {
        const auto& e = m_MusicEntries[i];
        HubRecord r;
        r.kind = 3;
        r.title = e.title;
        r.subtitle = e.subtitle;
        std::string ext = PathToUtf8(Utf8ToFsPath(e.path).extension());
        if (!ext.empty() && ext[0] == '.') ext = ext.substr(1);
        std::transform(ext.begin(), ext.end(), ext.begin(), ::toupper);
        r.meta = ext;
        r.path = e.path;
        r.badge = "AUDIO";
        r.mtime = e.mtime >= 0 ? e.mtime : fileMtime(e.path);
        r.playing = (m_CurrentMusicIdx == i && m_MusicPlayer.IsPlaying());
        all.push_back(std::move(r));
    }

    int favCount = 0;
    for (const auto& r : all) if (IsHubFavorite(r.kind, r.path)) favCount++;

    // ── Counters + collections ──
    m_Main->set_hub_songs_count(static_cast<int>(songs.size()));
    m_Main->set_hub_media_count(static_cast<int>(media.size()));
    m_Main->set_hub_music_count(static_cast<int>(m_MusicEntries.size()));
    m_Main->set_hub_docs_count(static_cast<int>(docs.size()));
    m_Main->set_hub_bibles_count(bibleCount);
    m_Main->set_hub_total_count(static_cast<int>(all.size()));
    m_Main->set_hub_favorites_count(favCount);
    m_Main->set_hub_recent_count(std::min<int>(30, static_cast<int>(all.size())));

    m_HubCollectionsModel->clear();
    auto pushCol = [this](int id, const char* label, int count, slint::Color accent) {
        HubCollection c;
        c.id = id;
        c.label = slint::SharedString(label);
        c.count = count;
        c.accent = accent;
        m_HubCollectionsModel->push_back(c);
    };
    pushCol(-1, Tr("Recientes"),        std::min<int>(30, static_cast<int>(all.size())), slint::Color::from_rgb_uint8(0x38, 0xbd, 0xf8));
    pushCol(-2, Tr("Favoritos"),        favCount,                                        slint::Color::from_rgb_uint8(0xfb, 0xbf, 0x24));
    pushCol(-3, Tr("Todo"),             static_cast<int>(all.size()),                    slint::Color::from_rgb_uint8(0xa1, 0xa1, 0xaa));
    pushCol(0,  Tr("Canciones"),        static_cast<int>(songs.size()),                  slint::Color::from_rgb_uint8(0x38, 0xbd, 0xf8));
    pushCol(1,  Tr("Multimedia"),       static_cast<int>(media.size()),                  slint::Color::from_rgb_uint8(0xec, 0x48, 0x99));
    pushCol(3,  Tr("Música"),           static_cast<int>(m_MusicEntries.size()),         slint::Color::from_rgb_uint8(0x22, 0xc5, 0x5e));
    pushCol(2,  Tr("Documentos & Web"), static_cast<int>(docs.size()),                   slint::Color::from_rgb_uint8(0xa7, 0x8b, 0xfa));
    pushCol(4,  Tr("Biblia"),           bibleCount,                                      slint::Color::from_rgb_uint8(0xfb, 0xbf, 0x24));

    // ── Filter + search → ordered result set ──
    std::string needle = FoldKey(m_HubSearch);
    std::vector<const HubRecord*> filtered;
    filtered.reserve(all.size());
    for (const auto& r : all) {
        // Category filter
        if (m_HubFilter == -2) { if (!IsHubFavorite(r.kind, r.path)) continue; }
        else if (m_HubFilter >= 0) { if (r.kind != m_HubFilter) continue; }
        // -1 (Recientes), -3 (Todo): no category restriction

        if (!needle.empty()) {
            bool match = FoldKey(r.title).find(needle) != std::string::npos ||
                         FoldKey(r.subtitle).find(needle) != std::string::npos ||
                         FoldKey(r.meta).find(needle) != std::string::npos;
            // Deep search inside song lyrics
            if (!match && r.kind == 0) {
                if (r.song && r.song->stanzasCached) {
                    for (const auto& st : r.song->lowerStanzas) {
                        if (st.find(needle) != std::string::npos) { match = true; break; }
                    }
                } else {
                    for (const auto& st : ParseSongStanzas(r.path)) {
                        if (FoldKey(st).find(needle) != std::string::npos) { match = true; break; }
                    }
                }
            }
            if (!match) continue;
        }
        filtered.push_back(&r);
    }

    // Ordering: Recientes/Todo/Favoritos by mtime desc; per-category alphabetical.
    bool byRecent = (m_HubFilter == -1 || m_HubFilter == -3 || m_HubFilter == -2);
    if (!needle.empty()) byRecent = true; // most relevant-recent first during search
    if (byRecent) {
        std::sort(filtered.begin(), filtered.end(),
                  [](const HubRecord* a, const HubRecord* b) { return a->mtime > b->mtime; });
    } else {
        std::sort(filtered.begin(), filtered.end(),
                  [](const HubRecord* a, const HubRecord* b) { return FoldKey(a->title) < FoldKey(b->title); });
    }

    // Recientes caps the list so the landing view stays "what did we use recently".
    size_t limit = (m_HubFilter == -1 && needle.empty()) ? 30 : filtered.size();

    m_HubResultsModel->clear();
    for (size_t i = 0; i < filtered.size() && i < limit; ++i) {
        const HubRecord& r = *filtered[i];
        HubItem item;
        item.kind     = r.kind;
        item.title    = slint::SharedString(r.title);
        item.subtitle = slint::SharedString(Tr(std::string(r.subtitle).c_str()));
        item.meta     = slint::SharedString(r.meta);
        item.path     = slint::SharedString(r.path);
        item.badge    = slint::SharedString(r.badge);
        item.playing  = r.playing;
        item.favorite = IsHubFavorite(r.kind, r.path);
        item.has_thumbnail = false;
        // Las miniaturas salen de la caché en disco; si faltan se generan en segundo plano.
        if (r.kind == 1 && (r.isImage || r.isVideo)) {
            slint::Image thumb;
            if (LoadOrCreateThumbnail(r.path, r.isVideo, thumb)) {
                item.thumbnail     = thumb;
                item.has_thumbnail = true;
            }
        }
        m_HubResultsModel->push_back(item);
    }

    // Keep legacy models empty (no longer rendered) to avoid stale duplicate rows.
    m_HubSongsModel->clear();
    m_HubMediaModel->clear();
    m_HubDocsModel->clear();
    m_HubMusicModel->clear();

    m_Main->set_hub_scanning(false);
    m_Main->set_hub_scan_status(slint::SharedString(
        Tr("Biblioteca sincronizada — ") + std::to_string(static_cast<int>(all.size())) + " elementos"));
}

void SlintApp::HubApplyFilter(int filter) {
    // Biblia no vive en la lista unificada: abre su módulo dedicado directamente.
    if (filter == 4) {
        m_Main->set_hub_filter(m_HubFilter); // keep previous highlight
        m_ActiveTab = 1;
        m_Main->set_active_tab(1);
        LoadTabData(1);
        return;
    }
    m_HubFilter = filter;
    m_Main->set_hub_filter(filter);
    RefreshLibraryHub();
}

void SlintApp::HubSetSearch(const std::string& q) {
    m_HubSearch = q;
    RefreshLibraryHub();
}

// ── Favoritos / Fijados del Dashboard (persistidos en assets/hub_favorites.json) ──
void SlintApp::LoadHubFavorites() {
    if (m_HubFavoritesLoaded) return;
    m_HubFavoritesLoaded = true;
    std::error_code ec;
    fs::path f = fs::path(ProyecThor::GetAssetsPath()) / "hub_favorites.json";
    if (!fs::exists(f, ec)) return;
    std::ifstream in(f);
    auto arr = nlohmann::json::parse(in, nullptr, false);
    if (arr.is_array()) {
        for (const auto& v : arr) {
            if (v.is_string()) m_HubFavorites.insert(v.get<std::string>());
        }
    }
}

void SlintApp::SaveHubFavorites() {
    std::error_code ec;
    fs::path dir = fs::path(ProyecThor::GetAssetsPath());
    fs::create_directories(dir, ec);
    fs::path f = dir / "hub_favorites.json";
    nlohmann::json arr = nlohmann::json::array();
    for (const auto& k : m_HubFavorites) arr.push_back(k);
    WriteTextAtomic(f, arr.dump(2, ' ', false, nlohmann::json::error_handler_t::replace));
}

bool SlintApp::IsHubFavorite(int kind, const std::string& path) const {
    return m_HubFavorites.count(std::to_string(kind) + "|" + path) > 0;
}

void SlintApp::ToggleHubFavorite(int kind, const std::string& path) {
    LoadHubFavorites();
    std::string key = std::to_string(kind) + "|" + path;
    if (m_HubFavorites.count(key)) m_HubFavorites.erase(key);
    else m_HubFavorites.insert(key);
    SaveHubFavorites();
    RefreshLibraryHub();
}

// Clic simple en el dashboard: navega al módulo del elemento (preview), sin proyectar en vivo.
void SlintApp::HandleItemOpenFromHub(int kind, const std::string& path) {
    if (path.empty()) return;
    auto selectInTab = [this, &path](int tab) {
        m_ActiveTab = tab;
        m_Main->set_active_tab(tab);
        LoadTabData(tab);
        for (int i = 0; i < static_cast<int>(m_FilteredIndices.size()); ++i) {
            if (m_AllEntries[m_FilteredIndices[i]].path == path) {
                m_Main->set_selected_library_index(i);
                SelectLibraryItem(i);
                break;
            }
        }
    };
    if (kind == 0) {
        selectInTab(0);
    } else if (kind == 1) {
        selectInTab(2);
    } else if (kind == 2) {
        bool isWebTarget = (path.rfind("bookmark://", 0) == 0) ||
                           HasExtension(Utf8ToFsPath(path), { ".html", ".htm" });
        m_DocSubtab = isWebTarget ? 1 : 0;
        m_Main->set_doc_subtab(m_DocSubtab);
        selectInTab(10);
    } else if (kind == 3) {
        if (!m_MusicScanned) ScanMusicTracks();
        m_ActiveTab = 9;
        m_Main->set_active_tab(9);
        for (int i = 0; i < static_cast<int>(m_MusicEntries.size()); ++i) {
            if (m_MusicEntries[i].path == path) { PlayMusicTrack(i); break; }
        }
    }
}

// ── Documents (Tab 10 - PDF & Images + Navegador HTML/HTTPS) ─────────────────
void SlintApp::ScanDocuments() {
    std::error_code ec;
    fs::path docDir = Utf8ToFsPath(ProyecThor::DocumentsPath());
    fs::path webDir = Utf8ToFsPath(ProyecThor::WebPath());
    fs::create_directories(docDir, ec);
    fs::create_directories(webDir, ec);

    const std::vector<std::string> docExts = { ".pdf", ".png", ".jpg", ".jpeg", ".webp", ".html", ".htm" };
    const std::vector<std::string> htmlExts = { ".html", ".htm" };

    std::unordered_set<std::string> seen;
    for (const auto& dir : { docDir, webDir }) {
        // skip_permission_denied + increment(ec): una carpeta sin permiso no aborta el escaneo.
        std::error_code itEc;
        for (fs::recursive_directory_iterator rit(dir, fs::directory_options::skip_permission_denied, itEc), ritEnd;
             !itEc && rit != ritEnd; rit.increment(itEc)) {
            const auto& entry = *rit;
            if (!entry.is_regular_file(ec)) continue;
            if (!HasExtension(entry.path(), docExts)) continue;
            std::string fullPath = PathToUtf8(entry.path());
            if (!seen.insert(fullPath).second) continue;

            bool isHtml = HasExtension(entry.path(), htmlExts);
            MediaEntry m;
            m.title      = PathToUtf8(entry.path().stem());
            m.subtitle   = isHtml ? "HTML Local" : (HasExtension(entry.path(), { ".pdf" }) ? "Documento PDF" : "Diapositiva Imagen");
            m.path       = fullPath;
            m.isDocument = true;
            m.mtime      = EntryMtime(entry);
            m.isWeb      = isHtml;
            m.isImage    = !isHtml && !HasExtension(entry.path(), { ".pdf" });
            if (isHtml) {
                m.webUrl = SlintWebEngine::LocalFileToFileUrl(fullPath);
            }
            m_AllEntries.push_back(std::move(m));
        }
    }

    // Marcadores Web HTTPS guardados en assets/web/bookmarks.json
    fs::path bmFile = webDir / "bookmarks.json";
    if (fs::exists(bmFile, ec)) {
        std::ifstream in(bmFile);
        auto arr = nlohmann::json::parse(in, nullptr, false);
        if (arr.is_array()) {
            for (const auto& item : arr) {
                if (!item.is_object()) continue;
                std::string url   = item.value("url", "");
                std::string title = item.value("title", "");
                if (url.empty()) continue;
                MediaEntry m;
                m.title      = title.empty() ? url : title;
                m.subtitle   = "Web HTTPS";
                m.path       = "bookmark://" + url;
                m.webUrl     = url;
                m.isDocument = true;
                m.isWeb      = true;
                m_AllEntries.push_back(std::move(m));
            }
        }
    }

    SortEntriesByTitle(m_AllEntries);
}

void SlintApp::NavigateWebAsync(const std::string& urlOrPath, bool alsoProject) {
    if (urlOrPath.empty()) return;
    int outW = 1920, outH = 1080;
    GetOutputResolution(outW, outH);

    m_Main->set_web_status(Tr("Iniciando Navegador y cargando página..."));
    if (alsoProject) {
        m_WebLiveActive = true;
        m_WebProjectFirstFrame = true;
        m_Main->set_web_live_active(true);
    }

    auto aliveFlag = m_AppAliveFlag;
    SpawnTracked([this, aliveFlag, urlOrPath, outW, outH]() {
        if (!aliveFlag || !aliveFlag->load(std::memory_order_acquire)) return;
        std::lock_guard<std::mutex> lk(m_WebNavMutex);
        m_WebEngine.SetViewportSize(outW, outH);
        m_WebEngine.Navigate(urlOrPath);
    });
}

void SlintApp::ProjectWebFrameToScreens(const slint::Image& frameImg, const std::string& title) {
    if (!m_HasWebFrame) return;
    m_CurrentBgPath.clear();
    m_HasStaticImage = true;
    const std::string label = title.empty() ? Tr("Navegador Web") : title;

    for (int i = 0; i < static_cast<int>(m_Screens.size()); ++i) {
        if (!IsScreenTargeted(i)) continue;
        m_Screens[i].bgName     = label;
        m_Screens[i].bgPath     = "web://live";
        m_Screens[i].hasBgImage = true;
        m_Screens[i].bgIsStatic = true;
        m_Screens[i].bgIsVideo  = false;
        m_Screens[i].bgImage    = frameImg;
        m_Screens[i].hasBgThumb = true;
        m_Screens[i].bgThumb    = frameImg;
    }
    bool anyVid = false;
    for (const auto& sc : m_Screens) if (sc.bgIsVideo) { anyVid = true; break; }
    if (!anyVid) { m_Player.Stop(); m_HasVideoBg = false; }
    if (IsScreenTargeted(1) && IsLanRunning()) UpdateLanStaticFrame(frameImg);
    SyncScreenOutputs();
}

void SlintApp::SaveWebBookmark(const std::string& rawUrl) {
    std::string url = SlintWebEngine::NormalizeInputToUrl(rawUrl);
    if (url.empty() || url == "https://") return;

    std::error_code ec;
    fs::path webDir = Utf8ToFsPath(ProyecThor::WebPath());
    fs::create_directories(webDir, ec);
    fs::path bmFile = webDir / "bookmarks.json";

    nlohmann::json arr = nlohmann::json::array();
    if (fs::exists(bmFile, ec)) {
        std::ifstream in(bmFile);
        auto parsed = nlohmann::json::parse(in, nullptr, false);
        if (parsed.is_array()) arr = std::move(parsed);
    }

    std::string title = m_WebCurrentTitle;
    if (title.empty()) {
        // Extraer dominio legible como título por defecto
        title = url;
        size_t pos = title.find("://");
        if (pos != std::string::npos) title = title.substr(pos + 3);
        size_t slash = title.find('/');
        if (slash != std::string::npos && slash > 0) title = title.substr(0, slash);
    }

    bool updated = false;
    for (auto& item : arr) {
        if (item.is_object() && item.value("url", "") == url) {
            item["title"] = title;
            updated = true;
            break;
        }
    }
    if (!updated) {
        arr.push_back({ {"title", title}, {"url", url} });
    }

    WriteTextAtomic(bmFile, arr.dump(2, ' ', false, nlohmann::json::error_handler_t::replace));

    m_CachedTabEntries.erase(10);
    if (m_ActiveTab == 10 && m_DocSubtab == 1) {
        LoadTabData(10);
    }
    m_Main->set_web_status(slint::SharedString(Tr("Marcador guardado: ") + title));
}

void SlintApp::RemoveWebBookmark(const std::string& urlOrPath) {
    std::string url = urlOrPath;
    const std::string prefix = "bookmark://";
    if (url.rfind(prefix, 0) == 0) {
        url = url.substr(prefix.size());
    }
    std::error_code ec;
    fs::path bmFile = Utf8ToFsPath(ProyecThor::WebPath()) / "bookmarks.json";
    if (!fs::exists(bmFile, ec)) return;

    nlohmann::json arr = nlohmann::json::array();
    {
        std::ifstream in(bmFile);
        auto parsed = nlohmann::json::parse(in, nullptr, false);
        if (!parsed.is_array()) return;
        for (const auto& item : parsed) {
            if (item.is_object() && item.value("url", "") == url) continue;
            arr.push_back(item);
        }
    }
    WriteTextAtomic(bmFile, arr.dump(2, ' ', false, nlohmann::json::error_handler_t::replace));
}

void SlintApp::OpenDocumentAsync(const std::string& path, bool autoProjectFirst) {
    const uint64_t gen = ++m_DocOpenGen;
    m_DocPagePaths.clear();
    m_DocPagesModel->clear();
    m_ActiveDocPageIdx = -1;
    m_Main->set_active_doc_page_idx(-1);
    m_Main->set_doc_title(slint::SharedString(PathToUtf8(Utf8ToFsPath(path).stem())));

    if (!HasExtension(Utf8ToFsPath(path), { ".pdf" })) {
        m_DocPagePaths.push_back(path);
        DocPageItem pg;
        pg.number      = 1;
        if (!LoadImageDownscaled(path, 240, pg.preview))   // miniatura; la proyección decodifica aparte
            pg.preview = slint::Image::load_from_path(slint::SharedString(path));
        pg.has_preview = true;
        m_DocPagesModel->push_back(pg);
        m_Main->set_doc_status(Tr("1 página lista. Haz clic para proyectar."));
        if (autoProjectFirst) {
            ProjectDocPage(0);
        }
        return;
    }

    m_Main->set_doc_status(Tr("Renderizando páginas PDF con pdftoppm..."));
    SpawnTracked([this, alive_ = m_AppAliveFlag, path, autoProjectFirst, gen]() {
        // Clave = ruta + tamaño + fecha: si el PDF cambia (o se reemplaza), se re-renderiza.
        std::string key = ThumbKeyFor(path);
        if (key.empty()) key = std::to_string(std::hash<std::string>{}(path));
        fs::path outDir = Utf8ToFsPath(ProyecThor::GetAssetsPath()) / "thumbnails" / "docs" / Utf8ToFsPath(key);
        const fs::path doneMark = outDir / ".done";
        std::error_code ec;
        // Un render interrumpido deja páginas a medias: sin marca, se rehace.
        if (!fs::exists(doneMark, ec)) fs::remove_all(outDir, ec);
        fs::create_directories(outDir, ec);

        std::vector<std::string> pages;
        for (const auto& e : fs::directory_iterator(outDir, ec)) {
            if (e.is_regular_file(ec) && HasExtension(e.path(), { ".png" })) {
                pages.push_back(PathToUtf8(e.path()));
            }
        }
        if (pages.empty()) {
            std::string prefix = PathToUtf8(outDir / "page");
            const std::string pdftoppmBin = ResolveToolCommand("pdftoppm");
#ifdef _WIN32
            std::string cmd = pdftoppmBin + " -png -r 140 " + ShellArg(path) + " " + ShellArg(prefix) + " 2>nul";
#else
            std::string cmd = pdftoppmBin + " -png -r 140 " + ShellArg(path) + " " + ShellArg(prefix) + " >/dev/null 2>&1";
#endif
            const int rc = RunCommandHiddenStatus(cmd);
            for (const auto& e : fs::directory_iterator(outDir, ec)) {
                if (e.is_regular_file(ec) && HasExtension(e.path(), { ".png" })) {
                    pages.push_back(PathToUtf8(e.path()));
                }
            }
            if (rc == 0 && !pages.empty()) std::ofstream(doneMark).put('1');
        }
        std::sort(pages.begin(), pages.end());

        // Miniaturas ≤240 px decodificadas aquí (hilo de trabajo): la página completa
        // (~7,6 MB RGBA) solo se decodifica al proyectarla (RenderScaledStaticImage).
        std::vector<slint::SharedPixelBuffer<slint::Rgba8Pixel>> previews(pages.size());
        for (size_t i = 0; i < pages.size(); ++i) {
            if (gen != m_DocOpenGen.load()) return;   // se abrió otro documento: abandonar
            LoadPixelsDownscaled(pages[i], 240, previews[i]);
        }

        slint::invoke_from_event_loop([this, alive_, pages = std::move(pages), previews = std::move(previews),
                                       autoProjectFirst, gen]() mutable {
            if (!alive_->load(std::memory_order_acquire)) return;
            // Otro documento se abrió mientras se renderizaba este: no pisarlo.
            if (gen != m_DocOpenGen) return;
            m_DocPagePaths = std::move(pages);
            m_DocPagesModel->clear();
            for (size_t i = 0; i < m_DocPagePaths.size(); ++i) {
                DocPageItem pg;
                pg.number      = static_cast<int>(i + 1);
                if (previews[i].width() > 0) {
                    pg.preview     = slint::Image(previews[i]);
                    pg.has_preview = true;
                } else {
                    pg.preview     = slint::Image::load_from_path(slint::SharedString(m_DocPagePaths[i]));
                    pg.has_preview = true;
                }
                m_DocPagesModel->push_back(pg);
            }
            if (m_DocPagePaths.empty()) {
                m_Main->set_doc_status(Tr("No se pudo renderizar el PDF (instala poppler/pdftoppm)."));
            } else {
                m_Main->set_doc_status(slint::SharedString(
                    std::to_string(m_DocPagePaths.size()) + Tr(" página(s) lista(s). Haz clic para proyectar.")));
                if (autoProjectFirst) {
                    ProjectDocPage(0);
                }
            }
        });
    });
}

void SlintApp::ProjectDocPage(int pageIdx) {
    if (OutputLockBlocks()) return;
    if (pageIdx < 0 || pageIdx >= static_cast<int>(m_DocPagePaths.size())) return;
    m_WebLiveActive = false;
    m_Main->set_web_live_active(false);
    m_ActiveDocPageIdx = pageIdx;
    // "EN VIVO" se marca aquí, tras comprobar el bloqueo de salida.
    m_Main->set_active_doc_page_idx(pageIdx);
    const std::string& p = m_DocPagePaths[pageIdx];

    m_CurrentBgPath  = p;
    slint::Image img, thumb;
    RenderScaledStaticImage(p, img);
    bool hasThumb = LoadOrCreateThumbnail(p, false, thumb);

    for (int i = 0; i < static_cast<int>(m_Screens.size()); ++i) {
        if (!IsScreenTargeted(i)) continue;
        m_Screens[i].bgName     = "Doc Pág. " + std::to_string(pageIdx + 1);
        m_Screens[i].bgPath     = p;
        m_Screens[i].hasBgImage = true;
        m_Screens[i].bgIsStatic = true;
        m_Screens[i].bgIsVideo  = false;
        m_Screens[i].bgImage    = img;
        m_Screens[i].hasBgThumb = hasThumb;
        if (hasThumb) m_Screens[i].bgThumb = thumb;
    }
    bool anyVid = false;
    for (const auto& sc : m_Screens) if (sc.bgIsVideo) { anyVid = true; break; }
    if (!anyVid) { m_Player.Stop(); m_HasVideoBg = false; }
    m_HasStaticImage = m_Screens[0].bgIsStatic;
    if (IsScreenTargeted(1) && IsLanRunning()) UpdateLanStaticFrame(img);
    SyncScreenOutputs();
}

// ── Unified Library File Management (Play/Screen, Queue, Rename, Delete) ────
void SlintApp::HandleItemPlay(int kind, const std::string& path) {
    if (path.empty()) return;
    if (kind != 3 && OutputLockBlocks()) return;  // la música no cambia la salida visual
    const auto& videoExts = VideoExtensions();
    const auto& imageExts = ImageExtensions();

    if (kind == 0) {
        // Canción: abrir y proyectar la primera estrofa inmediatamente
        m_ActiveTab = 0;
        m_Main->set_active_tab(0);
        LoadTabData(0);
        for (int i = 0; i < static_cast<int>(m_FilteredIndices.size()); ++i) {
            if (m_AllEntries[m_FilteredIndices[i]].path == path) {
                m_Main->set_selected_library_index(i);
                SelectLibraryItem(i);
                if (m_SlidesModel->row_count() > 0) {
                    m_Main->set_active_slide_index(0);
                    ProjectSlide(0);
                }
                break;
            }
        }
    } else if (kind == 1) {
        // Multimedia (Video o Imagen): proyectar directamente en la(s) pantalla(s) destino
        fs::path fp = Utf8ToFsPath(path);
        MediaEntry entry;
        entry.title    = PathToUtf8(fp.stem());
        entry.path     = path;
        entry.isVideo  = HasExtension(fp, videoExts);
        entry.isImage  = HasExtension(fp, imageExts);
        entry.subtitle = entry.isVideo ? "Video" : "Imagen";
        m_SelectedPreviewEntry    = entry;
        m_HasSelectedPreviewEntry = true;
        ProjectSelectedMedia();
    } else if (kind == 2) {
        // Documento (PDF, Imagen o HTML/Web de Navegador)
        bool isWebTarget = (path.rfind("bookmark://", 0) == 0) ||
                           HasExtension(Utf8ToFsPath(path), { ".html", ".htm" });
        m_ActiveTab = 10;
        m_Main->set_active_tab(10);
        m_DocSubtab = isWebTarget ? 1 : 0;
        m_Main->set_doc_subtab(m_DocSubtab);
        LoadTabData(10);
        std::string targetUrl = path;
        for (int i = 0; i < static_cast<int>(m_FilteredIndices.size()); ++i) {
            const auto& ent = m_AllEntries[m_FilteredIndices[i]];
            if (ent.path == path) {
                m_Main->set_selected_library_index(i);
                m_Main->set_selected_library_path(slint::SharedString(path));
                if (!ent.webUrl.empty()) targetUrl = ent.webUrl;
                break;
            }
        }
        if (isWebTarget) {
            if (targetUrl.rfind("bookmark://", 0) == 0) targetUrl = targetUrl.substr(11);
            m_Main->set_web_url_input(slint::SharedString(targetUrl));
            NavigateWebAsync(targetUrl, true);
        } else {
            OpenDocumentAsync(path, true);
        }
    } else if (kind == 3) {
        // Música (Audio independiente)
        if (!m_MusicScanned) ScanMusicTracks();
        for (int i = 0; i < static_cast<int>(m_MusicEntries.size()); ++i) {
            if (m_MusicEntries[i].path == path) {
                PlayMusicTrack(i);
                break;
            }
        }
    } else if (kind == 4) {
        // Fondo en Bucle
        for (int i = 0; i < static_cast<int>(m_BgDockEntries.size()); ++i) {
            if (m_BgDockEntries[i].path == path) {
                SelectDockBackground(i);
                return;
            }
        }
        fs::path fp = Utf8ToFsPath(path);
        MediaEntry entry;
        entry.title   = PathToUtf8(fp.stem());
        entry.path    = path;
        entry.isVideo = HasExtension(fp, videoExts);
        entry.isImage = HasExtension(fp, imageExts);
        m_SelectedPreviewEntry    = entry;
        m_HasSelectedPreviewEntry = true;
        ProjectSelectedMedia();
    } else if (kind == 5) {
        // Overlay PNG
        for (int i = 0; i < static_cast<int>(m_OverlayLayerEntries.size()); ++i) {
            if (m_OverlayLayerEntries[i].path == path) {
                SelectOverlayLayer(i);
                return;
            }
        }
    }
}

void SlintApp::HandleItemQueue(int kind, const std::string& path) {
    if (path.empty()) return;
    fs::path fp = Utf8ToFsPath(path);
    const auto& imageExts = ImageExtensions();

    if (kind == 0) {
        std::string title, author;
        ReadSongMeta(path, title, author);
        pcore::QueueItem q = NewLibraryQueueItem(0);
        q.path  = path;
        q.kind  = "CANCIÓN";
        q.title = title;
        const bool dup = QueueHasLibraryPath(path);
        ShowToast((dup ? Tr("Añadido otra vez a la cola (ya estaba): ") : Tr("Añadido a la cola: ")) + title, dup ? 0 : 1, 1800);
        m_ServiceQueue.Add(std::move(q));
        m_Main->set_queue_category(0);
        RefreshQueueModel();
    } else if (kind == 1 || kind == 4) {
        bool isImg = HasExtension(fp, imageExts);
        pcore::QueueItem e;
        e.category = pcore::QueueCategory::Videos;
        e.title   = PathToUtf8(fp.stem());
        e.path    = path;
        e.kind    = isImg ? "Imagen" : (kind == 4 ? "Fondo" : "Video");
        e.isImage = isImg;
        const bool dup = FindQueueItemByPath(m_ServiceQueue, pcore::QueueCategory::Videos, path) != nullptr;
        ShowToast((dup ? Tr("Añadido otra vez a la cola de vídeos (ya estaba): ") : Tr("Añadido a la cola de vídeos: ")) + e.title, dup ? 0 : 1, 1800);
        m_ServiceQueue.Add(std::move(e));
        m_Main->set_queue_category(1);
        RefreshVideoQueueModel();
    } else if (kind == 2) {
        pcore::QueueItem q = NewLibraryQueueItem(10);
        q.path  = path;
        q.kind  = "DOC";
        // Título visible (marcadores: el del marcador, no "bookmark://...").
        const std::vector<MediaEntry>* docs = nullptr;
        if (auto it = m_CachedTabEntries.find(10); it != m_CachedTabEntries.end()) docs = &it->second;
        else if (m_ActiveTab == 10) docs = &m_AllEntries;
        if (docs) for (const auto& d : *docs) if (d.path == path) { q.title = d.title; break; }
        if (q.title.empty()) {
            q.title = path.rfind("bookmark://", 0) == 0 ? path.substr(std::string("bookmark://").size())
                                                         : PathToUtf8(fp.stem());
        }
        if (path.rfind("bookmark://", 0) == 0 || HasExtension(fp, { ".html", ".htm" })) q.kind = "WEB";
        const bool dup = QueueHasLibraryPath(path);
        ShowToast((dup ? Tr("Añadido otra vez a la cola (ya estaba): ") : Tr("Añadido a la cola: ")) + q.title, dup ? 0 : 1, 1800);
        m_ServiceQueue.Add(std::move(q));
        m_Main->set_queue_category(0);
        RefreshQueueModel();
    } else if (kind == 3) {
        pcore::QueueItem q = NewLibraryQueueItem(9);
        q.path  = path;
        q.kind  = "MÚSICA";
        q.title = PathToUtf8(fp.stem());
        const bool dup = QueueHasLibraryPath(path);
        ShowToast((dup ? Tr("Añadido otra vez a la cola (ya estaba): ") : Tr("Añadido a la cola: ")) + q.title, dup ? 0 : 1, 1800);
        m_ServiceQueue.Add(std::move(q));
        m_Main->set_queue_category(0);
        RefreshQueueModel();
    } else if (kind == 5) {
        pcore::QueueItem oq;
        oq.category = pcore::QueueCategory::Overlays;
        oq.title    = PathToUtf8(fp.stem());
        oq.path     = path;
        oq.isCustom = HasExtension(fp, { ".ptoverlay" });
        const bool dup = FindQueueItemByPath(m_ServiceQueue, pcore::QueueCategory::Overlays, path) != nullptr;
        ShowToast((dup ? Tr("Añadido otra vez a la cola de overlays (ya estaba): ") : Tr("Añadido a la cola de overlays: ")) + oq.title, dup ? 0 : 1, 1800);
        m_ServiceQueue.Add(std::move(oq));
        m_Main->set_queue_category(2);
        RefreshOverlayQueueModel();
    }
}

void SlintApp::HandleItemRename(int kind, const std::string& path, const std::string& rawNewName) {
    if (path.empty()) return;
    std::string displayTitle = rawNewName;
    while (!displayTitle.empty() && displayTitle.front() == ' ') displayTitle.erase(displayTitle.begin());
    while (!displayTitle.empty() && displayTitle.back() == ' ')  displayTitle.pop_back();
    if (displayTitle.empty()) return;

    // Favoritos del Dashboard: la clave "kind|ruta" sigue al archivo renombrado.
    auto migrateFavorite = [this, &path](const std::string& newPath) {
        if (newPath == path) return;
        LoadHubFavorites();
        std::vector<std::string> moved;
        for (auto it = m_HubFavorites.begin(); it != m_HubFavorites.end();) {
            const auto bar = it->find('|');
            if (bar != std::string::npos && it->compare(bar + 1, std::string::npos, path) == 0) {
                moved.push_back(it->substr(0, bar + 1) + newPath);
                it = m_HubFavorites.erase(it);
            } else {
                ++it;
            }
        }
        if (!moved.empty()) {
            m_HubFavorites.insert(moved.begin(), moved.end());
            SaveHubFavorites();
        }
    };

    // Marcador web (bookmark://url): solo cambia su título en bookmarks.json.
    if (path.rfind("bookmark://", 0) == 0) {
        const std::string url = path.substr(std::string("bookmark://").size());
        fs::path bmFile = Utf8ToFsPath(ProyecThor::WebPath()) / "bookmarks.json";
        bool done = false;
        {
            std::ifstream in(bmFile);
            auto arr = nlohmann::json::parse(in, nullptr, false);
            if (arr.is_array()) {
                for (auto& item : arr) {
                    if (item.is_object() && item.value("url", "") == url) { item["title"] = displayTitle; done = true; }
                }
                if (done) done = WriteTextAtomic(bmFile, arr.dump(2, ' ', false, nlohmann::json::error_handler_t::replace));
            }
        }
        if (!done) {
            ShowToast(Tr("No se pudo renombrar el marcador."), 3, 4000);
            return;
        }
        QueueRepath(path, path, displayTitle);   // marcador: misma ruta, nuevo título
        RefreshQueueModel();
        m_CachedTabEntries.erase(10);
        RefreshAllLibraryViewsAfterMutation(kind, path);
        return;
    }

    fs::path oldFs = Utf8ToFsPath(path);
    std::error_code ec;
    if (!fs::exists(oldFs, ec)) {
        ShowToast(Tr("No se encontró el archivo para renombrar."), 3, 4000);
        return;
    }

    std::string oldTitle, oldAuthor;
    if (kind == 0) {
        ReadSongMeta(path, oldTitle, oldAuthor);
    }

    std::string safeStem = SanitizeFilename(displayTitle);
    std::string ext      = PathToUtf8(oldFs.extension());
    fs::path newFs       = oldFs.parent_path() / Utf8ToFsPath(safeStem + ext);

    bool wasPlayingVideo = false;
    bool wasVideoLoop    = m_Main->get_media_loop();
    bool wasVideoMuted   = m_Main->get_media_muted();
    bool wasPlayingMusic = false;

    if (m_HoverVideoPath == path) {
        StopHoverVideoPreview();
    }

    if (newFs != oldFs) {
        if (fs::exists(newFs, ec)) {
            for (int n = 1; n < 1000; ++n) {
                fs::path candidate = oldFs.parent_path() / Utf8ToFsPath(safeStem + "_" + std::to_string(n) + ext);
                if (!fs::exists(candidate, ec)) {
                    newFs = candidate;
                    break;
                }
            }
        }
        if (m_HasVideoBg && m_CurrentBgPath == path) {
            wasPlayingVideo = true;
            m_Player.Stop();
        }
        if (m_CurrentMusicIdx >= 0 && m_CurrentMusicIdx < static_cast<int>(m_MusicEntries.size()) &&
            m_MusicEntries[m_CurrentMusicIdx].path == path && m_Main->get_music_playing()) {
            wasPlayingMusic = true;
            m_MusicPlayer.Stop();
        }

        fs::rename(oldFs, newFs, ec);
        if (ec) {
            AppendDebugLog("Error al renombrar archivo: " + ec.message());
            ShowToast(Tr("No se pudo renombrar: ") + ec.message(), 3, 5000);
            // Reanudar lo que se detuvo para liberar el archivo.
            if (wasPlayingVideo) { m_Player.Play(path, wasVideoLoop, wasVideoMuted); ApplyShaders(); }
            if (wasPlayingMusic) m_MusicPlayer.Play(path, m_Main->get_music_loop(), false);
            return;
        }
    }

    std::string newPath  = PathToUtf8(newFs);
    std::string newTitle = (kind == 0) ? displayTitle : PathToUtf8(newFs.stem());
    migrateFavorite(newPath);

    // Update song metadata sidecar and playlists
    if (kind == 0) {
        if (newPath != path) {
            std::string oldMetaName = PathToUtf8(oldFs.filename());
            for (char& ch : oldMetaName) { if (ch == ':') ch = '_'; }
            fs::path oldMetaPath = Utf8ToFsPath(ProyecThor::GetAssetsPath()) / "songs_meta" / Utf8ToFsPath(oldMetaName + ".json");
            fs::remove(oldMetaPath, ec);
        }
        WriteSongMeta(newPath, displayTitle, oldAuthor);

        bool plChanged = false;
        for (auto& pl : m_SongPlaylists) {
            for (auto& sp : pl.songPaths) {
                if (sp == path) { sp = newPath; plChanged = true; }
            }
        }
        if (plChanged) SaveSongPlaylists();
        if (m_EditingSongPath == path) {
            m_EditingSongPath = newPath;
            m_Main->set_editor_song_title(slint::SharedString(displayTitle));
        }
    }

    // Update queues, live screens, thumbnails and preview references
    QueueRepath(path, newPath, newTitle);
    for (auto& sc : m_Screens) {
        if (sc.bgPath == path)      { sc.bgPath = newPath;      sc.bgName = newTitle; }
        if (sc.overlayPath == path) { sc.overlayPath = newPath; sc.overlayName = newTitle; }
        if (sc.hasCustomOverlay && sc.customOverlay.path == path) {
            sc.customOverlay.path = newPath;
            sc.customOverlay.name = displayTitle;
        }
    }
    if (kind == 5 && HasExtension(newFs, { ".ptoverlay" })) {
        for (auto& cov : m_CustomOverlays) {
            if (cov.path == path) {
                cov.path = newPath;
                cov.name = displayTitle;
                SaveCustomOverlayToDisk(cov);
                newTitle = displayTitle;
            }
        }
        if (m_OverlayEditorOpen && m_EditingOverlay.path == path) {
            m_EditingOverlay.path = newPath;
            m_EditingOverlay.name = displayTitle;
            m_Main->set_ov_ed_name(slint::SharedString(displayTitle));
        }
    }
    if (m_CurrentBgPath == path)     m_CurrentBgPath = newPath;
    if (m_ActiveOverlayPath == path) m_ActiveOverlayPath = newPath;
    if (m_StaticSrcPath == path)     m_StaticSrcPath = newPath;
    if (m_HasSelectedPreviewEntry && m_SelectedPreviewEntry.path == path) {
        m_SelectedPreviewEntry.path  = newPath;
        m_SelectedPreviewEntry.title = newTitle;
        m_Main->set_selected_item_title(slint::SharedString(newTitle));
        m_Main->set_selected_library_path(slint::SharedString(newPath));
        m_Main->set_selected_media_info(slint::SharedString(
            m_SelectedPreviewEntry.subtitle + " • " + PathToUtf8(newFs.filename())));
    }
    auto thIt = m_ThumbCache.find(path);
    if (thIt != m_ThumbCache.end()) {
        slint::Image img = thIt->second;
        m_ThumbCache.erase(thIt);
        m_ThumbCache[newPath] = img;
    }

    if (wasPlayingVideo) {
        m_Player.Play(newPath, wasVideoLoop, wasVideoMuted);
        ApplyShaders();
    }
    if (wasPlayingMusic) {
        if (m_CurrentMusicIdx >= 0 && m_CurrentMusicIdx < static_cast<int>(m_MusicEntries.size())) {
            m_MusicEntries[m_CurrentMusicIdx].path  = newPath;
            m_MusicEntries[m_CurrentMusicIdx].title = newTitle;
        }
        m_MusicPlayer.Play(newPath, m_Main->get_music_loop(), false);
        m_Main->set_music_now_playing(slint::SharedString(newTitle));
        ApplyMusicEqualizer(true);
    }

    RefreshAllLibraryViewsAfterMutation(kind, newPath);
    AppendDebugLog("Renombrado: " + PathToUtf8(oldFs.filename()) + " -> " + PathToUtf8(newFs.filename()));
}

void SlintApp::HandleItemDelete(int kind, const std::string& path) {
    if (path.empty()) return;
    fs::path targetFs = Utf8ToFsPath(path);

    if (m_HoverVideoPath == path) {
        StopHoverVideoPreview();
    }

    // Stop & clear live layers referencing this file
    for (int i = 0; i < static_cast<int>(m_Screens.size()); ++i) {
        if (m_Screens[i].bgPath == path)      RemoveLayerOnScreen(i, "bg");
        if (m_Screens[i].overlayPath == path) RemoveLayerOnScreen(i, "overlay");
        if (m_Screens[i].hasCustomOverlay && m_Screens[i].customOverlay.path == path) {
            RemoveLayerOnScreen(i, "clock");
        }
    }
    if (m_CurrentBgPath == path) {
        m_Player.Stop();
        m_HasVideoBg     = false;
        m_HasStaticImage = false;
        m_CurrentBgPath.clear();
    }
    if (m_ActiveOverlayPath == path) {
        m_ActiveOverlayPath.clear();
    }
    if (m_CurrentMusicIdx >= 0 && m_CurrentMusicIdx < static_cast<int>(m_MusicEntries.size()) &&
        m_MusicEntries[m_CurrentMusicIdx].path == path) {
        RemoveLayerOnScreen(0, "music");
    }
    if (m_HasSelectedPreviewEntry && m_SelectedPreviewEntry.path == path) {
        m_HasSelectedPreviewEntry = false;
        m_Main->set_has_selected_media_preview(false);
        m_Main->set_selected_media_info("");
    }
    if (m_EditingSongPath == path) {
        m_EditingSongPath.clear();
        m_Main->set_song_editor_open(false);
    }
    if (kind == 2 && std::string(m_Main->get_selected_library_path()) == path) {
        m_DocPagePaths.clear();
        m_DocPagesModel->clear();
        m_ActiveDocPageIdx = -1;
        m_Main->set_active_doc_page_idx(-1);
        m_Main->set_doc_title(Tr("Documentos — Selecciona un PDF o imagen"));
        m_Main->set_doc_status("");
    }

    // Delete bookmark or file on disk
    std::error_code ec;
    if (path.rfind("bookmark://", 0) == 0) {
        RemoveWebBookmark(path);
    } else {
        fs::remove(targetFs, ec);
        if (ec) {
            AppendDebugLog("Error al eliminar " + PathToUtf8(targetFs.filename()) + ": " + ec.message());
            // El archivo sigue ahí: no se quita de colas ni playlists.
            ShowToast(Tr("No se pudo eliminar ") + PathToUtf8(targetFs.filename()) + ": " + ec.message(), 3, 5000);
            return;
        }
    }

    // Remove song metadata & playlist links
    if (kind == 0) {
        std::string fname = PathToUtf8(targetFs.filename());
        for (char& ch : fname) { if (ch == ':') ch = '_'; }
        fs::path metaPath = Utf8ToFsPath(ProyecThor::GetAssetsPath()) / "songs_meta" / Utf8ToFsPath(fname + ".json");
        fs::remove(metaPath, ec);

        bool plChanged = false;
        for (auto& pl : m_SongPlaylists) {
            auto oldSz = pl.songPaths.size();
            pl.songPaths.erase(std::remove(pl.songPaths.begin(), pl.songPaths.end(), path), pl.songPaths.end());
            if (pl.songPaths.size() != oldSz) plChanged = true;
        }
        if (plChanged) {
            SaveSongPlaylists();
            RefreshSongPlaylistsModel();
        }
    }

    // Remove from all queues and thumbnail cache
    QueueRemoveByPath(path);
    m_ThumbCache.erase(path);

    RefreshAllLibraryViewsAfterMutation(kind, "");
    AppendDebugLog("Archivo eliminado: " + PathToUtf8(targetFs.filename()));
}

void SlintApp::RefreshAllLibraryViewsAfterMutation(int kind, const std::string& selectPathAfter) {
    if (kind == 0)      m_CachedTabEntries.erase(0);
    else if (kind == 1) m_CachedTabEntries.erase(2);
    else if (kind == 2) m_CachedTabEntries.erase(10);

    if (kind == 4) RefreshBgDock();
    if (kind == 5) {
        LoadCustomOverlaysFromDisk();
        RefreshOverlayLayers();
        RefreshOverlayQueueModel();
    }
    if (kind == 3) {
        std::string playingPath;
        if (m_CurrentMusicIdx >= 0 && m_CurrentMusicIdx < static_cast<int>(m_MusicEntries.size())) {
            playingPath = m_MusicEntries[m_CurrentMusicIdx].path;
        }
        ScanMusicTracks();
        m_CurrentMusicIdx = -1;
        if (!playingPath.empty() && m_Main->get_music_playing()) {
            for (int i = 0; i < static_cast<int>(m_MusicEntries.size()); ++i) {
                if (m_MusicEntries[i].path == playingPath) {
                    m_CurrentMusicIdx = i;
                    break;
                }
            }
            RefreshMusicModel();
        }
    }

    if ((kind == 0 && m_ActiveTab == 0) ||
        (kind == 1 && m_ActiveTab == 2) ||
        (kind == 2 && m_ActiveTab == 10)) {
        LoadTabData(m_ActiveTab);
        if (!selectPathAfter.empty()) {
            for (int i = 0; i < static_cast<int>(m_FilteredIndices.size()); ++i) {
                if (m_AllEntries[m_FilteredIndices[i]].path == selectPathAfter) {
                    m_Main->set_selected_library_index(i);
                    SelectLibraryItem(i);
                    break;
                }
            }
        }
    }

    RefreshQueueModel();
    RefreshVideoQueueModel();
    RefreshOverlayQueueModel();
    RefreshLibraryHub();
    SyncScreenOutputs();
}

// ── Changelog, Debug & Wi-Fi Firewall Diagnostics ────────────────────────────
void SlintApp::LoadChangelogText() {
    std::vector<NoteLine> lines;
    const auto& reg = ProyecThor::UI::GetPatchNotesRegistry();
    const bool en = (m_UiLanguage == "en");
    for (size_t i = 0; i < std::min<size_t>(5, reg.size()); ++i) {
        const bool hasEn = en && reg[i].summaryEn[0] != '\0';
        NoteLine title;
        title.kind = 0;
        title.text = slint::SharedString(hasEn ? reg[i].modalBadgeEn : reg[i].modalBadge);
        lines.push_back(title);
        AppendNoteLines(hasEn ? reg[i].summaryEn : reg[i].summary, lines);
    }
    m_Main->set_changelog_lines(std::make_shared<slint::VectorModel<NoteLine>>(std::move(lines)));
}

void SlintApp::AppendDebugLog(const std::string& msg) {
    auto now = std::chrono::system_clock::now();
    std::time_t tt = std::chrono::system_clock::to_time_t(now);
    std::tm lt{};
#ifdef _WIN32
    localtime_s(&lt, &tt);
#else
    localtime_r(&tt, &lt);
#endif
    char ts[16];
    std::strftime(ts, sizeof(ts), "%H:%M:%S", &lt);
    m_DebugLogLines.push_back(std::string("[") + ts + "] " + msg);
    if (m_DebugLogLines.size() > 120) m_DebugLogLines.erase(m_DebugLogLines.begin());

    // Solo se publica el texto si la pestaña de depuración está visible; al abrirla,
    // RefreshDebugInfo() lo publica (evita reconstruir 120 líneas en cada mensaje).
    if (m_ActiveTab == 12 || m_ActiveTab == 7) PublishDebugLog();
}

void SlintApp::PublishDebugLog() {
    std::ostringstream oss;
    for (size_t i = 0; i < m_DebugLogLines.size(); ++i) {
        if (i > 0) oss << "\n";
        oss << m_DebugLogLines[i];
    }
    m_Main->set_debug_log(slint::SharedString(oss.str()));
}

void SlintApp::SampleAppTelemetry() {
    auto now = std::chrono::steady_clock::now();
    if (m_PerfLastSampleTime.time_since_epoch().count() == 0) {
        m_PerfLastSampleTime = now;
#ifdef _WIN32
        FILETIME ftC, ftE, ftK, ftU;
        if (GetProcessTimes(GetCurrentProcess(), &ftC, &ftE, &ftK, &ftU)) {
            ULARGE_INTEGER k, u;
            k.LowPart = ftK.dwLowDateTime; k.HighPart = ftK.dwHighDateTime;
            u.LowPart = ftU.dwLowDateTime; u.HighPart = ftU.dwHighDateTime;
            m_PerfLastCpuNs = (k.QuadPart + u.QuadPart) * 100ULL;
        }
#elif defined(__APPLE__)
        rusage ru{};
        if (getrusage(RUSAGE_SELF, &ru) == 0) {
            uint64_t userNs = static_cast<uint64_t>(ru.ru_utime.tv_sec) * 1000000000ULL +
                              static_cast<uint64_t>(ru.ru_utime.tv_usec) * 1000ULL;
            uint64_t sysNs  = static_cast<uint64_t>(ru.ru_stime.tv_sec) * 1000000000ULL +
                              static_cast<uint64_t>(ru.ru_stime.tv_usec) * 1000ULL;
            m_PerfLastCpuNs = userNs + sysNs;
        }
#else
        std::ifstream statF("/proc/self/stat");
        std::string line;
        if (std::getline(statF, line)) {
            auto rparen = line.rfind(')');
            if (rparen != std::string::npos) {
                std::istringstream iss(line.substr(rparen + 2));
                std::string tok;
                uint64_t utime = 0, stime = 0;
                for (int idx = 3; idx <= 15 && (iss >> tok); ++idx) {
                    if (idx == 14) utime = std::strtoull(tok.c_str(), nullptr, 10);
                    else if (idx == 15) stime = std::strtoull(tok.c_str(), nullptr, 10);
                }
                long clkTck = sysconf(_SC_CLK_TCK);
                if (clkTck > 0) {
                    m_PerfLastCpuNs = ((utime + stime) * 1000000000ULL) / static_cast<uint64_t>(clkTck);
                }
            }
        }
#endif
        return;
    }

    double elapsed = std::chrono::duration<double>(now - m_PerfLastSampleTime).count();
    // Solo la pestaña de depuración necesita 2 muestras/s; fuera de ella basta 1 cada 2 s
    // (evita abrir y parsear /proc/self/* con tanta frecuencia en reposo).
    if (elapsed < ((m_ActiveTab == 12 || m_ActiveTab == 7) ? 0.5 : 2.0)) return;

    m_PerfFps      = static_cast<double>(m_PerfTickFrames) / elapsed;
    m_PerfVideoFps = static_cast<double>(m_PerfVideoFrames) / elapsed;
    m_PerfTickFrames  = 0;
    m_PerfVideoFrames = 0;
    m_PerfLastSampleTime = now;

    unsigned int cores = std::max(1u, std::thread::hardware_concurrency());

#ifdef _WIN32
    FILETIME ftC, ftE, ftK, ftU;
    if (GetProcessTimes(GetCurrentProcess(), &ftC, &ftE, &ftK, &ftU)) {
        ULARGE_INTEGER k, u;
        k.LowPart = ftK.dwLowDateTime; k.HighPart = ftK.dwHighDateTime;
        u.LowPart = ftU.dwLowDateTime; u.HighPart = ftU.dwHighDateTime;
        uint64_t curNs = (k.QuadPart + u.QuadPart) * 100ULL;
        if (curNs >= m_PerfLastCpuNs) {
            double cpuSec = static_cast<double>(curNs - m_PerfLastCpuNs) / 1e9;
            m_PerfCpuPercent = std::clamp((cpuSec / (elapsed * cores)) * 100.0, 0.0, 100.0);
        }
        m_PerfLastCpuNs = curNs;
    }
    PROCESS_MEMORY_COUNTERS pmc{};
    if (K32GetProcessMemoryInfo(GetCurrentProcess(), &pmc, sizeof(pmc))) {
        m_PerfRamMb     = static_cast<double>(pmc.WorkingSetSize) / (1024.0 * 1024.0);
        m_PerfPeakRamMb = static_cast<double>(pmc.PeakWorkingSetSize) / (1024.0 * 1024.0);
    }
#elif defined(__APPLE__)
    rusage ru{};
    if (getrusage(RUSAGE_SELF, &ru) == 0) {
        uint64_t userNs = static_cast<uint64_t>(ru.ru_utime.tv_sec) * 1000000000ULL +
                          static_cast<uint64_t>(ru.ru_utime.tv_usec) * 1000ULL;
        uint64_t sysNs  = static_cast<uint64_t>(ru.ru_stime.tv_sec) * 1000000000ULL +
                          static_cast<uint64_t>(ru.ru_stime.tv_usec) * 1000ULL;
        uint64_t curNs  = userNs + sysNs;
        if (curNs >= m_PerfLastCpuNs) {
            double cpuSec = static_cast<double>(curNs - m_PerfLastCpuNs) / 1e9;
            m_PerfCpuPercent = std::clamp((cpuSec / (elapsed * cores)) * 100.0, 0.0, 100.0);
        }
        m_PerfLastCpuNs = curNs;
    }
    mach_task_basic_info_data_t info{};
    mach_msg_type_number_t count = MACH_TASK_BASIC_INFO_COUNT;
    if (task_info(mach_task_self(), MACH_TASK_BASIC_INFO,
                  reinterpret_cast<task_info_t>(&info), &count) == KERN_SUCCESS) {
        m_PerfRamMb     = static_cast<double>(info.resident_size) / (1024.0 * 1024.0);
        m_PerfPeakRamMb = static_cast<double>(info.resident_size_max) / (1024.0 * 1024.0);
    }
#else
    // CPU time from /proc/self/stat
    {
        std::ifstream statF("/proc/self/stat");
        std::string line;
        if (std::getline(statF, line)) {
            auto rparen = line.rfind(')');
            if (rparen != std::string::npos) {
                std::istringstream iss(line.substr(rparen + 2));
                std::string tok;
                uint64_t utime = 0, stime = 0;
                for (int idx = 3; idx <= 15 && (iss >> tok); ++idx) {
                    if (idx == 14) utime = std::strtoull(tok.c_str(), nullptr, 10);
                    else if (idx == 15) stime = std::strtoull(tok.c_str(), nullptr, 10);
                }
                long clkTck = sysconf(_SC_CLK_TCK);
                if (clkTck > 0) {
                    uint64_t curNs = ((utime + stime) * 1000000000ULL) / static_cast<uint64_t>(clkTck);
                    if (curNs >= m_PerfLastCpuNs) {
                        double cpuSec = static_cast<double>(curNs - m_PerfLastCpuNs) / 1e9;
                        m_PerfCpuPercent = std::clamp((cpuSec / (elapsed * cores)) * 100.0, 0.0, 100.0);
                    }
                    m_PerfLastCpuNs = curNs;
                }
            }
        }
    }
    // RAM & Threads from /proc/self/status
    {
        std::ifstream statusF("/proc/self/status");
        std::string line;
        while (std::getline(statusF, line)) {
            if (line.rfind("VmRSS:", 0) == 0) {
                double kb = std::strtod(line.c_str() + 6, nullptr);
                m_PerfRamMb = kb / 1024.0;
            } else if (line.rfind("VmHWM:", 0) == 0) {
                double kb = std::strtod(line.c_str() + 6, nullptr);
                m_PerfPeakRamMb = kb / 1024.0;
            } else if (line.rfind("Threads:", 0) == 0) {
                m_PerfThreads = static_cast<int>(std::strtol(line.c_str() + 8, nullptr, 10));
            }
        }
    }
#endif

    if (m_ActiveTab == 12 || m_ActiveTab == 7) {
        RefreshDebugInfo();
    }
}

void SlintApp::RefreshDebugInfo() {
    PublishDebugLog();
    static const char* kScaleNames[] = { "Recortar (Cover)", "Estirar (Fill)", "Original (Contain)" };
    static const char* kUpNames[]    = { "Off (Bilineal)", "AMD FSR 1.0", "FidelityFX CAS+", "NVIDIA NIS", "LanczosHQ 4K" };

    // Show real rendered video FPS when video is active (event-driven 30/60/120 FPS), or idle tick FPS otherwise
    const double primaryFps = (m_HasVideoBg && m_Player.IsPlaying() && !m_Player.IsPaused())
        ? m_PerfVideoFps
        : m_PerfFps;
    const double srcFps = m_Player.GetSourceFps();
    const std::string activeHw = m_Player.GetActiveHwdec();

    std::ostringstream fpsStr, vidSubStr, cpuStr, ramStr, peakStr;
    fpsStr  << std::fixed << std::setprecision(1) << primaryFps;
    cpuStr  << std::fixed << std::setprecision(1) << m_PerfCpuPercent << "%";
    ramStr  << std::fixed << std::setprecision(1) << m_PerfRamMb << " MB";
    peakStr << std::fixed << std::setprecision(1) << m_PerfPeakRamMb << " MB";

    if (m_HasVideoBg && m_Player.IsPlaying()) {
        vidSubStr << "UI " << static_cast<int>(std::round(m_PerfFps)) << Tr(" • Límite ") << m_TargetFps;
        if (srcFps > 0.1) {
            vidSubStr << " • Clip " << static_cast<int>(std::round(srcFps)) << "fps";
        }
    } else {
        vidSubStr << Tr("UI • Límite ") << m_TargetFps;
    }

    m_Main->set_debug_fps_text(slint::SharedString(fpsStr.str()));
    m_Main->set_debug_video_fps_text(slint::SharedString(vidSubStr.str()));
    m_Main->set_debug_cpu_text(slint::SharedString(cpuStr.str()));
    m_Main->set_debug_ram_text(slint::SharedString(ramStr.str()));
    m_Main->set_debug_peak_ram_text(slint::SharedString(
        m_PerfThreads > 0 ? ("Pico " + peakStr.str() + " • " + std::to_string(m_PerfThreads) + " hilos")
                          : ("Pico " + peakStr.str())));

    const char* platTag =
#if defined(__APPLE__) && (defined(__aarch64__) || defined(__arm64__))
        "macOS Apple Silicon (arm64 • Metal)";
#elif defined(__APPLE__)
        "macOS Intel (x86_64 • Metal)";
#elif defined(_WIN32) && (defined(_M_ARM64) || defined(__aarch64__))
        "Windows ARM64 (Direct3D)";
#elif defined(_WIN32)
        "Windows x64";
#elif defined(__aarch64__)
        "Linux ARM64";
#else
        "Linux x86_64";
#endif
    std::ostringstream st;
    st << Tr("Versión: v") << PROYECTHOR_VERSION_STRING << " (" << platTag << " • Slint 1.19 + Async libmpv)  |  "
       << "FPS: " << fpsStr.str() << " (" << vidSubStr.str() << ")  |  CPU: " << cpuStr.str()
       << "  |  RAM: " << ramStr.str() << " (Pico " << peakStr.str() << ")\n"
       << "GPU: " << m_DetectedGpuName << Tr("  |  HWDec Activo: ") << activeHw
       << "  |  NVENC: " << (m_NvencEnabled ? (m_NvencAvailable ? "ON" : "Fallback") : "OFF") << "\n"
       << Tr("Reescalado: ") << kUpNames[std::clamp(m_UpscalerMode, 0, 4)]
       << " (" << static_cast<int>(std::round(m_UpscalerSharpness * 100.0f)) << "%)"
       << Tr("  |  Escalado: ") << kScaleNames[std::clamp(m_BgScaleMode, 0, 2)]
       << "  |  24→60 FPS: " << (m_SmoothMotion60 ? "ON" : "OFF") << "\n"
       << Tr("Público: ") << (m_ProjectorVisible ? Tr("ACTIVO") : "OFF") << "  |  "
       << "Freeze: " << (AudienceFrozen() ? Tr("CONGELADO") : "NO")
       << "  |  Modo Ultra-Ligero: " << (m_Main->get_performance_mode() ? "ON" : "OFF") << "\n"
       << "Video LAN (8080): " << (IsLanRunning() ? m_LanServer->GetBaseURL() : "OFF")
       << "  |  Chat LAN (8082): " << (m_ChatServer.IsRunning() ? "ON" : "OFF")
       << "  |  Celular (8090): " << (m_MobileServer.IsRunning() ? "ON" : "OFF") << "\n"
       << "Reproductor Video: " << (m_Player.IsPlaying() ? "PLAYING" : "IDLE")
       << Tr("  |  Reproductor Música: ") << (m_MusicPlayer.IsPlaying() ? "PLAYING" : "IDLE")
       << Tr("  |  Miniaturas en RAM: ") << m_ThumbCache.size();
    m_Main->set_debug_stats(slint::SharedString(st.str()));

    std::ostringstream p;
    p << "AppData: " << ProyecThor::GetAppDataRoot() << "\n"
      << "Songs: " << ProyecThor::SongsPath() << "  |  Bibles: " << ProyecThor::BiblesPath() << "\n"
      << "Videos: " << ProyecThor::VideosPath() << "  |  Documents: " << ProyecThor::DocumentsPath();
    m_Main->set_debug_paths(slint::SharedString(p.str()));
}

void SlintApp::CheckFirewallStatusAsync() {
    SpawnTracked([this, alive_ = m_AppAliveFlag]() {
        bool warn = false;
        std::string msg;
#ifdef _WIN32
        msg = Tr("Windows: Si otros dispositivos en Wi-Fi no pueden abrir la URL LAN, pulsa 'Abrir Puertos' para crear la regla en Windows Defender Firewall.");
        warn = false;
#elif defined(__APPLE__)
        msg = Tr("macOS: Si activaste el Firewall de macOS, permite conexiones entrantes para ProyecThor en Configuración del Sistema → Red → Firewall.");
        warn = false;
#else
        std::string ufwState = RunCommandCapture("systemctl is-active ufw 2>/dev/null");
        while (!ufwState.empty() && (ufwState.back() == '\n' || ufwState.back() == '\r')) ufwState.pop_back();
        if (ufwState == "active") {
            warn = true;
            msg = Tr("ATENCIÓN: El firewall UFW está ACTIVO en este Linux y por defecto bloquea el acceso desde otros dispositivos Wi-Fi/Smart TV a los puertos 8080, 8082 y 8090. Pulsa 'Abrir Puertos' para permitirlos.");
        } else {
            msg = Tr("Firewall UFW inactivo — los puertos 8080, 8082 y 8090 están accesibles en tu red local Wi-Fi.");
        }
#endif
        slint::invoke_from_event_loop([this, alive_, warn, msg]() {
            if (!alive_->load(std::memory_order_acquire)) return;
            m_Main->set_lan_firewall_warning(warn);
            m_Main->set_lan_firewall_status(slint::SharedString(msg));
        });
    });
}

void SlintApp::OpenFirewallPortsAsync() {
    m_Main->set_lan_firewall_status(Tr("Solicitando permiso para abrir puertos 8080, 8082, 8090 (TCP) y 47990 (UDP)..."));
    SpawnTracked([this, alive_ = m_AppAliveFlag]() {
#ifdef _WIN32
        std::system("netsh advfirewall firewall add rule name=\"ProyecThor LAN\" dir=in action=allow protocol=TCP localport=8080,8082,8090");
        std::system("netsh advfirewall firewall add rule name=\"ProyecThor UDP\" dir=in action=allow protocol=UDP localport=47990");
        int rc = 0;
#elif defined(__APPLE__)
        int rc = std::system("open 'x-apple.systempreferences:com.apple.Network-Settings.extension' >/dev/null 2>&1");
#else
        int rc = std::system("pkexec sh -c \"ufw allow 8080/tcp && ufw allow 8082/tcp && ufw allow 8090/tcp && ufw allow 47990/udp\"");
#endif
        slint::invoke_from_event_loop([this, alive_, rc]() {
            if (!alive_->load(std::memory_order_acquire)) return;
            if (rc == 0) {
                m_Main->set_lan_firewall_warning(false);
                m_Main->set_lan_firewall_status(Tr("¡Puertos 8080, 8082, 8090 (TCP) y 47990 (UDP) abiertos correctamente! Ya puedes acceder desde otros dispositivos en Wi-Fi."));
                AppendDebugLog("Puertos de firewall abiertos (8080, 8082, 8090, 47990).");
            } else {
                m_Main->set_lan_firewall_status(Tr("No se pudieron abrir los puertos automáticamente. Ejecuta en tu terminal: sudo ufw allow 8080,8082,8090/tcp && sudo ufw allow 47990/udp"));
            }
        });
    });
}

// ── Multi-Screen / Multi-Room Matrix & Photoshop-Style Real Active Layers ────
void SlintApp::InitMultiScreens() {
    // Registro nuevo: Público(0), LAN(1), Stage(2, letra 40). Las salas las crea el usuario.
    m_Registry = proyecthor::core::ScreenRegistry();
    m_Registry.setTargetAll();
    m_Registry.inspect(proyecthor::core::toInt(proyecthor::core::ScreenId::Public));
    m_Screens.clear();
    SyncScreensToRegistry();

    m_StyleTargetMode    = 0;
    m_Main->set_output_target_mode(0);
    m_Main->set_inspected_screen_idx(0);
    m_Main->set_inspected_screen_name(Tr("Público"));
    m_Main->set_style_target_mode(0);
    m_Main->set_style_target_label(Tr("Todas las pantallas"));
}

// ── Monitores físicos: detección + selección de pantallas de salida ──────────
void SlintApp::RefreshMonitorList() {
    m_Monitors = EnumerateMonitors();

    std::vector<slint::SharedString> labels;
    std::vector<MonitorDisplayItem>  items;
    labels.reserve(m_Monitors.size());
    items.reserve(m_Monitors.size());

    for (size_t i = 0; i < m_Monitors.size(); ++i) {
        const auto& m = m_Monitors[i];
        std::string shortLbl = Tr("Pantalla ") + std::to_string(i + 1);
        std::string resStr   = (m.width > 0 && m.height > 0)
            ? (std::to_string(m.width) + "×" + std::to_string(m.height))
            : "";
        std::string detail   = FormatMonitorDetail(m);
        std::string fullLbl  = shortLbl + (resStr.empty() ? "" : (" — " + resStr));
        if (m.isPrimary) fullLbl += Tr(" (Principal)");
        labels.emplace_back(fullLbl);

        MonitorDisplayItem item;
        item.index      = static_cast<int>(i);
        item.label      = slint::SharedString(shortLbl);
        item.detail     = slint::SharedString(detail.empty() ? resStr : detail);
        item.resolution = slint::SharedString(resStr);
        item.connector  = slint::SharedString(m.name);
        item.is_primary = m.isPrimary;
        item.width      = m.width;
        item.height     = m.height;
        items.push_back(std::move(item));
    }

    m_Main->set_monitor_names(std::make_shared<slint::VectorModel<slint::SharedString>>(labels));
    m_Main->set_monitor_items(std::make_shared<slint::VectorModel<MonitorDisplayItem>>(items));

    ResolveSelectedMonitors();
}

void SlintApp::ResolveSelectedMonitors() {
    // 1. Pantalla Público: si el usuario eligió un monitor manualmente, intenta
    //    reencontrarlo primero por nombre de conector y luego por índice.
    //    Por defecto (o si ya no está conectado), prioriza siempre la pantalla
    //    secundaria del usuario.
    int resolvedProj = -1;
    if (m_ProjectionMonitorUserChosen && !m_Monitors.empty()) {
        if (!m_ProjectionMonitorName.empty()) {
            for (size_t i = 0; i < m_Monitors.size(); ++i) {
                if (m_Monitors[i].name == m_ProjectionMonitorName) {
                    resolvedProj = static_cast<int>(i);
                    break;
                }
            }
        }
        if (resolvedProj < 0 &&
            m_ProjectionMonitorIdx >= 0 &&
            m_ProjectionMonitorIdx < static_cast<int>(m_Monitors.size())) {
            resolvedProj = m_ProjectionMonitorIdx;
        }
    }
    if (resolvedProj < 0) {
        resolvedProj = DefaultProjectionMonitorIndex(m_Monitors);
    }
    m_ProjectionMonitorIdx = resolvedProj;

    // 2. Pantalla Stage Display (Escenario): respeta selección manual o elige
    //    un monitor libre distinto al de Público (3er monitor si existe).
    int resolvedStage = -1;
    if (m_StageMonitorUserChosen && !m_Monitors.empty()) {
        if (!m_StageMonitorName.empty()) {
            for (size_t i = 0; i < m_Monitors.size(); ++i) {
                if (m_Monitors[i].name == m_StageMonitorName) {
                    resolvedStage = static_cast<int>(i);
                    break;
                }
            }
        }
        if (resolvedStage < 0 &&
            m_StageMonitorIdx >= 0 &&
            m_StageMonitorIdx < static_cast<int>(m_Monitors.size())) {
            resolvedStage = m_StageMonitorIdx;
        }
    }
    if (resolvedStage < 0) {
        resolvedStage = DefaultStageMonitorIndex(m_Monitors, m_ProjectionMonitorIdx);
    }
    m_StageMonitorIdx = resolvedStage;

    m_Main->set_projection_monitor_idx(m_ProjectionMonitorIdx);
    m_Main->set_stage_monitor_idx(m_StageMonitorIdx);
    m_Main->set_projection_monitor_auto(!m_ProjectionMonitorUserChosen);
    m_Main->set_stage_monitor_auto(!m_StageMonitorUserChosen);
    RefreshPanelScreens();
}

bool SlintApp::PositionProjectorOnSelectedMonitor(bool wantFullscreen) {
    if (m_ProjectionMonitorIdx < 0 ||
        m_ProjectionMonitorIdx >= static_cast<int>(m_Monitors.size())) {
        return false; // sin info de monitores: deja que el compositor decida
    }
    const auto& m = m_Monitors[m_ProjectionMonitorIdx];
    const int offset = wantFullscreen ? 0 : 40;
    // Primero el movimiento nativo (Hyprland IPC / Win32). Si funcionó, NO se llama a
    // set_position: Slint lo aplica diferido y podría devolver la ventana a unas
    // coordenadas viejas (virtualizadas por DPI en Windows).
    if (MoveWindowToMonitorNative(std::string(m_Projector->get_window_title()), m, offset)) {
        return true;
    }
    m_Projector->window().set_position(
        slint::PhysicalPosition(slint::Point<int32_t>{ m.x + offset, m.y + offset }));
    return false;
}

bool SlintApp::PositionStageOnSelectedMonitor(bool wantFullscreen) {
    if (m_StageMonitorIdx < 0 ||
        m_StageMonitorIdx >= static_cast<int>(m_Monitors.size())) {
        return false;
    }
    const auto& m = m_Monitors[m_StageMonitorIdx];
    const int offset = wantFullscreen ? 0 : 40;
    if (MoveWindowToMonitorNative(std::string(m_Stage->get_window_title()), m, offset)) {
        return true;
    }
    m_Stage->window().set_position(
        slint::PhysicalPosition(slint::Point<int32_t>{ m.x + offset, m.y + offset }));
    return false;
}

void SlintApp::MoveProjectorToSelectedMonitorLive() {
    if (!m_ProjectorVisible) return;
    PlaceOutputWindow(false, m_Main->get_fullscreen_output());
}

void SlintApp::MoveStageToSelectedMonitorLive() {
    if (!m_StageVisible) return;
    PlaceOutputWindow(true, m_Main->get_stage_fullscreen());
}

void SlintApp::PlaceOutputWindow(bool stage, bool wantFullscreen) {
    const uint64_t gen = stage ? ++m_StagePlaceGen : ++m_ProjectorPlaceGen;
    // Sale de pantalla completa antes de mover: un fullscreen previo quedaría
    // anclado al monitor anterior (normalmente el principal).
    if (stage) m_Stage->window().set_fullscreen(false);
    else       m_Projector->window().set_fullscreen(false);
    PlacementStep(stage, wantFullscreen, gen, 0);
}

void SlintApp::PlacementStep(bool stage, bool wantFullscreen, uint64_t gen, int attempt) {
    if ((stage ? m_StagePlaceGen : m_ProjectorPlaceGen) != gen) return; // reemplazado por otro
    if (!(stage ? m_StageVisible : m_ProjectorVisible)) return;

    const int  monIdx     = stage ? m_StageMonitorIdx : m_ProjectionMonitorIdx;
    const bool hasMonitor = monIdx >= 0 && monIdx < static_cast<int>(m_Monitors.size());
    const bool placed     = stage ? PositionStageOnSelectedMonitor(wantFullscreen)
                                  : PositionProjectorOnSelectedMonitor(wantFullscreen);

    // En Hyprland/Windows solo sabemos que la ventana está en su sitio cuando el
    // movimiento nativo la encuentra. Mientras no esté mapeada, reintenta cada 50 ms
    // (máx. ~2 s) sin pedir fullscreen: hacerlo antes la fija en el monitor principal.
    constexpr int kMaxAttempts = 40;
    auto aliveFlag = m_AppAliveFlag;
    if (hasMonitor && !placed && PlacementNeedsNativeMove() && attempt < kMaxAttempts) {
        slint::Timer::single_shot(std::chrono::milliseconds(50),
            [this, aliveFlag, stage, wantFullscreen, gen, attempt]() {
                if (!aliveFlag || !aliveFlag->load(std::memory_order_acquire)) return;
                PlacementStep(stage, wantFullscreen, gen, attempt + 1);
            });
        return;
    }

    // Deja que el compositor/SO procese el movimiento antes de pedir fullscreen.
    slint::Timer::single_shot(std::chrono::milliseconds(80),
        [this, aliveFlag, stage, wantFullscreen, gen]() {
            if (!aliveFlag || !aliveFlag->load(std::memory_order_acquire)) return;
            if ((stage ? m_StagePlaceGen : m_ProjectorPlaceGen) != gen) return;
            if (stage) {
                if (!m_StageVisible) return;
                if (wantFullscreen) m_Stage->window().set_fullscreen(true);
                m_Stage->invoke_focus_window();
            } else {
                if (!m_ProjectorVisible) return;
                if (wantFullscreen) m_Projector->window().set_fullscreen(true);
                m_Projector->invoke_focus_window();
            }
        });
}

bool SlintApp::IsScreenTargeted(int screenIdx) const {
    if (screenIdx < 0 || screenIdx >= static_cast<int>(m_Screens.size())) return false;
    return m_Registry.isTargeted(m_Registry.idAt(screenIdx)); // la decisión de destino es del registro
}

std::string SlintApp::GetActiveClockOverlayString() const {
    if (!m_Screens.empty()) {
        int idx = std::clamp(InspectedScreenIdx(), 0, static_cast<int>(m_Screens.size()) - 1);
        if (m_Screens[idx].hasCustomOverlay && m_Screens[idx].customOverlay.showClock) {
            return FormatOverlayClockText(m_Screens[idx].customOverlay);
        }
    }
    CustomOverlayConfig def;
    return FormatOverlayClockText(def);
}

void SlintApp::SyncClockOverlay() {
    auto now = std::chrono::system_clock::now();
    std::time_t tt = std::chrono::system_clock::to_time_t(now);
    std::tm localTm{};
#ifdef _WIN32
    localtime_s(&localTm, &tt);
#else
    localtime_r(&tt, &localTm);
#endif
    char buf[16];
    std::strftime(buf, sizeof(buf), "%H:%M:%S", &localTm);
    std::string nowStr(buf);

    if (m_OverlayEditorOpen) {
        m_Main->set_ov_ed_clock_preview(slint::SharedString(FormatOverlayClockText(m_EditingOverlay)));
    }

    if (!m_Screens.empty() && !AudienceFrozen()) {
        const auto& pub = m_Screens[0];
        m_Projector->set_show_custom_overlay(pub.hasCustomOverlay);
        m_Projector->set_ov_show_clock(pub.customOverlay.showClock);
        m_Projector->set_ov_clock_text(slint::SharedString(FormatOverlayClockText(pub.customOverlay)));
    }
    if (m_Screens.size() > 2) {
        m_Stage->set_clock_text(slint::SharedString(nowStr));
        const auto& stg = m_Screens[2];
        bool showStgTimer = stg.hasCustomOverlay && stg.customOverlay.showClock;
        m_Stage->set_timer_text(showStgTimer ? slint::SharedString(FormatOverlayClockText(stg.customOverlay)) : "");
    }
    if (InspectedScreenIdx() >= 0 && InspectedScreenIdx() < static_cast<int>(m_Screens.size())) {
        const auto& insp = m_Screens[InspectedScreenIdx()];
        std::string clk = FormatOverlayClockText(insp.customOverlay);
        m_Main->set_preview_ov_clock_text(slint::SharedString(clk));
        m_Main->set_preview_clock_text(slint::SharedString(clk));
        m_Main->set_preview_show_clock(insp.hasCustomOverlay && insp.customOverlay.showClock);
    }
    SyncRoomWindows();
    SyncLanFromScreenState();
}

void SlintApp::SyncLanFromScreenState() {
    if (m_Screens.size() <= 1) return;
    UpdateLanFeed(0, m_Screens[1]);
    RenderExactFrame(0, m_Screens[1]);
    for (const auto& [id, dest] : m_RoomDest) {
        const int idx = m_Registry.indexOf(id);
        if (dest < 0 && idx >= 0 && idx < static_cast<int>(m_Screens.size())) {
            UpdateLanFeed(id, m_Screens[idx]);
            RenderExactFrame(id, m_Screens[idx]);
        }
    }
    std::lock_guard<std::mutex> lk(m_LiveSnapMutex);
    ++m_StreamVersion;
}

void SlintApp::UpdateLanFeed(int key, const ScreenOutputState& lan) {

    std::string composedText;
    if (!lan.displayText.empty()) {
        composedText = lan.displayText;
    }

    static const int kFontWeights[] = { 400, 700, 900 };
    const auto& st = StyleOf(lan);
    std::string resolvedFont = ResolveStyleFontName(st, false);
    if (resolvedFont.empty()) resolvedFont = "Predeterminada";
                float w    = std::clamp(st.lyricsWidth, 0.15f, 1.0f);
    float h    = std::clamp(st.lyricsHeight, 0.08f, 1.0f);
    int   wt   = kFontWeights[std::clamp(st.fontWtIdx, 0, 2)];
    const std::string fontPath = ResolveFontFilePath(resolvedFont, wt);
    // Misma colocación que la salida: la caja se centra en (posX, posY) sin salirse de la pantalla.
    const float left = std::clamp(st.lyricsPosX - w * 0.5f, 0.0f, 1.0f - w);
    const float top  = std::clamp(st.lyricsPosY - h * 0.5f, 0.0f, 1.0f - h);
    const std::string refText = (st.indexEnabled && lan.isBible) ? lan.displayRef : std::string();
    const std::string alert = lan.alertText;

    ProyecThor::Core::OverlaySnapshot ovSnap;
    ovSnap.active = lan.hasCustomOverlay;
    if (lan.hasCustomOverlay) {
        const auto& cov = lan.customOverlay;
        ovSnap.showClock      = cov.showClock;
        ovSnap.clockText      = FormatOverlayClockText(cov);
        ovSnap.titleText      = cov.titleText;
        ovSnap.subText        = cov.subText;
        ovSnap.textColor[0]   = cov.textR / 255.0f;
        ovSnap.textColor[1]   = cov.textG / 255.0f;
        ovSnap.textColor[2]   = cov.textB / 255.0f;
        ovSnap.bgColor[0]     = cov.bgR / 255.0f;
        ovSnap.bgColor[1]     = cov.bgG / 255.0f;
        ovSnap.bgColor[2]     = cov.bgB / 255.0f;
        ovSnap.bgOpacity      = cov.bgOpacity;
        ovSnap.showBorder     = cov.showBorder;
        ovSnap.borderColor[0] = cov.borderR / 255.0f;
        ovSnap.borderColor[1] = cov.borderG / 255.0f;
        ovSnap.borderColor[2] = cov.borderB / 255.0f;
        ovSnap.fontSize       = cov.fontSize;
        ovSnap.borderRadius   = cov.borderRadius;
        ovSnap.boxPadding     = cov.boxPadding;
        ovSnap.minBoxWidth    = cov.minBoxWidth;
        ovSnap.posPreset      = cov.posPreset;
        ovSnap.posX           = cov.posX;
        ovSnap.posY           = cov.posY;
    }
    std::string nextPngPath = lan.hasOverlayImage ? lan.overlayPath : "";

    // Lo demás que dibuja la salida: fondo y filtros, overlay de lienzo y aviso.
    auto css = [](int r, int g, int b) { return "rgb(" + std::to_string(r) + "," + std::to_string(g) + "," + std::to_string(b) + ")"; };
    nlohmann::json look = nlohmann::json::object();
    const auto bg = lan.bgSolidColor;
    look["bg"]       = css(bg.red(), bg.green(), bg.blue());
    look["bgFit"]    = m_BgScaleMode;
    look["vignette"] = m_Projector->get_vignette_enabled();
    if (lan.bgIsStatic) {   // en vídeo los filtros ya vienen aplicados por libmpv
        static const char* kTint[] = { "", "rgba(249,115,22,0.157)", "rgba(2,132,199,0.169)", "rgba(9,9,11,0.47)",
                                       "rgba(146,64,14,0.267)", "rgba(0,0,0,0.22)" };
        look["tint"] = kTint[std::clamp(m_Projector->get_shader_preset(), 0, 5)];
        const float br = m_Projector->get_shader_brightness();
        if (br < -1.0f) look["dim"]   = std::clamp(-br / 65.0f, 0.0f, 0.78f);
        if (br > 1.0f)  look["light"] = std::clamp(br / 95.0f, 0.0f, 0.55f);
    }
    std::vector<std::string> assets;
    if (lan.hasCustomOverlay) {
        nlohmann::json els = nlohmann::json::array();
        for (const auto& e : lan.customOverlay.elements) {
            std::string text = e.text;
            if (e.type == 2) {
                CustomOverlayConfig tmp;
                tmp.showClock = true;          tmp.clockMode  = e.clockMode;
                tmp.timeFormat = e.timeFormat; tmp.initialSec = e.initialSec;
                tmp.currentSec = e.currentSec;
                text = FormatOverlayClockText(tmp);
            }
            nlohmann::json el = { {"type", e.type}, {"x", e.x}, {"y", e.y}, {"w", e.w}, {"h", e.h}, {"text", text},
                                  {"size", e.fontSize}, {"color", css(e.textR, e.textG, e.textB)}, {"align", std::clamp(e.align, 0, 2)},
                                  {"bold", e.bold}, {"opacity", e.opacity}, {"fit", e.imageFit} };
            if (e.type == 1) {
                if (e.imagePath.empty()) continue;
                el["src"] = "/asset?i=" + std::to_string(assets.size()) + "&room=" + std::to_string(key) + "&h=" + std::to_string(std::hash<std::string>{}(e.imagePath));
                assets.push_back(e.imagePath);
            }
            els.push_back(std::move(el));
        }
        look["canvas"] = std::move(els);
    }
    // La LAN principal manda su fondo fijo como fotograma; cada sala lo pide como archivo propio.
    if (key != 0 && lan.hasBgImage && lan.bgIsStatic && !lan.bgPath.empty()) {
        look["bgImage"] = "/asset?i=" + std::to_string(assets.size()) + "&room=" + std::to_string(key) + "&h="
                        + std::to_string(std::hash<std::string>{}(lan.bgPath));
        assets.push_back(lan.bgPath);
    }
    if (!lan.alertText.empty()) {
        static const char* kBg[]     = { "rgba(13,13,16,0.94)", "rgba(127,29,29,0.94)", "rgba(120,53,15,0.94)", "rgba(30,58,138,0.94)" };
        static const char* kAccent[] = { "#f4f4f5", "#ef4444", "#f59e0b", "#38bdf8" };
        const int theme = std::clamp(m_Main->get_alert_theme(), 0, 3);
        look["alert"] = { {"text", lan.alertText}, {"mode", m_Main->get_alert_anim_mode()},
                          {"top", m_Main->get_alert_position() == 1}, {"bg", kBg[theme]}, {"accent", kAccent[theme]} };
    }

    std::lock_guard<std::mutex> lk(m_LiveSnapMutex);
    LanFeed& feed = m_LanFeeds[key];
    ProyecThor::Core::StreamSnapshot& x = feed.snap;
    if (x.currentText != composedText || x.refText != refText) ++x.transitionTrigger;
    if (feed.fontName != resolvedFont || feed.fontPath != fontPath) {
        feed.fontName = resolvedFont;
        feed.fontPath = fontPath;
        ++x.fontVersion;
    }
    if (feed.pngPath != nextPngPath) {
        feed.pngPath = nextPngPath;
        ++x.overlayVersion;
    }
    feed.assets    = std::move(assets);
    feed.bgIsVideo = lan.bgIsVideo;

    x.overlay        = std::move(ovSnap);
    x.currentText    = composedText;
    x.showText       = !composedText.empty();
    x.showPngOverlay = !nextPngPath.empty();
    x.autoScale      = false;
    x.refW           = 1920;
    x.refH           = 1080;
    x.textSize       = st.textSize;
    x.textAlignment  = st.textAlign;
    x.vAlignment     = st.textValign;
    x.textColor[0]   = st.colorR / 255.0f;
    x.textColor[1]   = st.colorG / 255.0f;
    x.textColor[2]   = st.colorB / 255.0f;
    x.textColor[3]   = 1.0f;
    x.margins[0]     = left * 1920.0f;
    x.margins[1]     = top * 1080.0f;
    x.margins[2]     = (1.0f - left - w) * 1920.0f;
    x.margins[3]     = (1.0f - top - h) * 1080.0f;
    x.refText        = refText;
    x.refBox[0]      = st.indexPosX;  x.refBox[1] = st.indexPosY;
    x.refBox[2]      = st.indexWidth; x.refBox[3] = st.indexHeight;
    x.refSize        = st.indexSize;
    x.refAlign       = st.indexAlign;
    x.refColor[0]    = st.indexColorR / 255.0f;
    x.refColor[1]    = st.indexColorG / 255.0f;
    x.refColor[2]    = st.indexColorB / 255.0f;
    x.refShadow      = st.indexShadow;
    x.refBoxBg       = st.indexBoxBg;
    x.textFitMode    = st.textFitMode;
    x.lookJson       = look.dump(-1, ' ', false, nlohmann::json::error_handler_t::replace);
    x.fontFamily     = resolvedFont;
    x.fontWeight     = wt;
    x.textShadow     = st.shadow;
    x.textOutline    = st.outline;
    x.textGlow       = st.glow;
    x.textNeon       = st.neon;
    x.text3d         = st.text3d;
    x.textUnderline  = st.underline;
    x.textBoxBg      = st.boxBg;
    x.transitionType     = m_Main->get_transition_type();
    x.transitionDuration = m_Main->get_transition_duration_ms() / 1000.0f;
    x.bgColor[0]     = lan.bgSolidRgb[0];
    x.bgColor[1]     = lan.bgSolidRgb[1];
    x.bgColor[2]     = lan.bgSolidRgb[2];
    x.isProjecting   = !composedText.empty() || !alert.empty() || lan.hasBgImage || lan.bgIsVideo
                     || lan.hasCustomOverlay || lan.hasOverlayImage;
}

// Imagen idéntica a la salida para una página de red: la dibuja la misma escena que Público en una
// ventana oculta y solo cuando cambia el contenido. Con algo en movimiento (vídeo, reloj, aviso animado)
// o capas desactivadas en la red, la página sigue dibujando ella misma.
void SlintApp::RenderExactFrame(int key, const ScreenOutputState& screen) {
    if (!IsLanRunning()) return;
    const bool clock = screen.hasCustomOverlay
        && (screen.customOverlay.elements.empty()
                ? screen.customOverlay.showClock
                : std::any_of(screen.customOverlay.elements.begin(), screen.customOverlay.elements.end(),
                              [](const OverlayElement& e) { return e.type == 2; }));
    const int alertMode = m_Main->get_alert_anim_mode();
    const bool still = !screen.bgIsVideo && !clock && (screen.alertText.empty() || alertMode == 0 || alertMode == 2)
        && !m_LanConfig.transparentMode && m_LanConfig.sendBackground && m_LanConfig.sendText && m_LanConfig.sendOverlay;

    std::string content;
    uint64_t gen = 0;
    {
        std::lock_guard<std::mutex> lk(m_LiveSnapMutex);
        LanFeed& feed = m_LanFeeds[key];
        if (still) {
            ProyecThor::Core::StreamSnapshot probe = feed.snap;
            probe.version = 0;
            probe.exactVersion = 0;
            content = m_LanServer->SnapshotToJSON(probe) + screen.bgPath + "|" + feed.pngPath + "|"
                    + std::to_string(m_BgScaleMode) + std::to_string(screen.hasBgImage);
        }
        if (content == feed.exactKey) return;
        feed.exactKey = content;
        feed.exactPng.clear();
        feed.snap.exactVersion = 0;
        gen = feed.exactGen = ++m_ExactCounter;
    }
    if (!still) return;

    if (!m_ExactWindow) {
        m_ExactWindow  = ProjectorWindow::create();
        m_ExactOvModel = std::make_shared<slint::VectorModel<OverlayElementItem>>();
        (*m_ExactWindow)->global<OutputFont>().set_family(slint::SharedString(m_DefaultSansFont));
        (*m_ExactWindow)->window().set_size(slint::LogicalSize(slint::Size<float>{ 1920.0f, 1080.0f }));
    }
    ProjectorWindow& win = **m_ExactWindow;
    ApplyScreenToProjector(screen, win, m_ExactOvModel);
    CopyOutputSettings(win);
    const auto pixels = win.window().take_snapshot();
    if (!pixels) return;   // sin captura disponible: la página dibuja ella misma, como antes

    const int w = static_cast<int>(pixels->width());
    const int h = static_cast<int>(pixels->height());
    std::vector<uint8_t> rgb(static_cast<size_t>(w) * static_cast<size_t>(h) * 3);
    size_t o = 0;
    for (const auto* p = pixels->begin(); p != pixels->end(); ++p) {
        rgb[o++] = p->r;
        rgb[o++] = p->g;
        rgb[o++] = p->b;
    }
    m_ExactEncoder.Submit(key, std::move(rgb), w, h, [this, key, gen](std::vector<uint8_t> png) {
        std::lock_guard<std::mutex> lk(m_LiveSnapMutex);
        const auto it = m_LanFeeds.find(key);
        if (it == m_LanFeeds.end() || it->second.exactGen != gen || png.empty()) return;   // ya cambió
        it->second.exactPng = std::move(png);
        it->second.snap.exactVersion = gen;
        ++m_StreamVersion;
    });
}

void SlintApp::SyncLanStyleProperties() {
    if (m_Screens.size() <= 1) return;
    const auto& lan = m_Screens[1];
    const auto& lanSt = StyleOf(lan);
    std::string stName = lanSt.name.empty() ? Tr("Predeterminado") : lanSt.name;
    std::string summary = stName + " · " + std::to_string(static_cast<int>(lanSt.textSize)) + "px";
    m_Main->set_lan_own_style(ScreenLogic(lan).ownStyle);
    m_Main->set_lan_assigned_style_idx(AssignedStyleIdx(1));
    m_Main->set_lan_style_summary(slint::SharedString(summary));
}

// Salida bloqueada: impide cualquier cambio de lo proyectado y avisa al operador.
bool SlintApp::OutputLockBlocks() {
    if (!m_Main->get_output_locked()) return false;
    const std::string key = m_Shortcuts.DisplayFor("live.lock");
    m_Main->set_output_lock_hint(slint::SharedString(
        Tr("Salida bloqueada") + (key.empty() ? std::string() : " — " + key + Tr(" para desbloquear"))));
    ++m_LockHintGen;
    const int gen = m_LockHintGen;
    slint::Timer::single_shot(std::chrono::milliseconds(2200), [this, gen]() {
        if (gen == m_LockHintGen) m_Main->set_output_lock_hint("");
    });
    return true;
}

void SlintApp::UpdateLiveOutputGeometry() {
    float w = 0.0f, h = 0.0f;
    auto fromWindow = [&](const slint::Window& win) {
        if (!win.is_visible()) return false;
        const auto sz = win.size();
        const float sf = win.scale_factor();
        if (sz.width < 64 || sz.height < 64 || sf <= 0.0f) return false;
        w = static_cast<float>(sz.width) / sf;
        h = static_cast<float>(sz.height) / sf;
        return true;
    };
    const int idx = InspectedScreenIdx();
    bool ok = false;
    if (idx == 2)      ok = fromWindow(m_Stage->window());
    else if (idx != 1) ok = fromWindow(m_Projector->window());

    // Ventana aún no abierta: usar el monitor asignado (con la escala de la UI).
    if (!ok && idx != 1) {
        const int mi = (idx == 2) ? m_StageMonitorIdx : m_ProjectionMonitorIdx;
        if (mi >= 0 && mi < static_cast<int>(m_Monitors.size()) && m_Monitors[mi].width > 0) {
            const float sf = std::max(0.5f, m_Main->window().scale_factor());
            w = m_Monitors[mi].width / sf;
            h = m_Monitors[mi].height / sf;
            ok = true;
        }
    }
    if (!ok) {  // LAN / sin información: resolución de salida configurada
        int ow = 1920, oh = 1080;
        GetOutputResolution(ow, oh);
        w = static_cast<float>(ow);
        h = static_cast<float>(oh);
    }
    if (std::abs(m_Main->get_live_output_width() - w) > 0.5f)  m_Main->set_live_output_width(w);
    if (std::abs(m_Main->get_live_output_height() - h) > 0.5f) m_Main->set_live_output_height(h);
}

void SlintApp::SyncInspectedScreenToPreview() {
    UpdateLiveOutputGeometry();
    if (m_Screens.empty()) return;
    int idx = std::clamp(InspectedScreenIdx(), 0, static_cast<int>(m_Screens.size()) - 1);
    const auto& sc = m_Screens[idx];
    const auto& st = StyleOf(sc);
    static const int kFontWeights[] = { 400, 700, 900 };

    std::string shortName = (idx == 0) ? std::string(Tr("Público"))
                          : (idx == 1) ? "LAN"
                          : (idx == 2) ? "Stage"
                          : Tr(ScreenLogic(sc).name.c_str());
    m_Main->set_inspected_screen_name(slint::SharedString(shortName));
    m_Main->set_live_is_bible(sc.isBible);
    m_Main->set_live_text(slint::SharedString(sc.displayText));
    m_Main->set_live_ref(slint::SharedString(sc.displayRef));

    std::string styleLabel = st.name.empty() ? Tr("Predeterminado") : st.name;
    m_Main->set_preview_style_name(slint::SharedString(styleLabel));
    m_Main->set_preview_own_style(sc.id > 0 && ScreenLogic(sc).ownStyle);
    m_Main->set_preview_text_size(st.textSize);
    m_Main->set_preview_text_align(st.textAlign);
    m_Main->set_preview_text_valign(st.textValign);
    m_Main->set_preview_text_color(slint::Color::from_rgb_uint8(st.colorR, st.colorG, st.colorB));
    m_Main->set_preview_font_family_name(slint::SharedString(ResolveStyleFontName(st, false)));
    m_Main->set_preview_font_weight_val(kFontWeights[std::clamp(st.fontWtIdx, 0, 2)]);
    m_Main->set_preview_text_shadow(st.shadow);
    m_Main->set_preview_text_outline(st.outline);
    m_Main->set_preview_text_glow(st.glow);
    m_Main->set_preview_text_neon(st.neon);
    m_Main->set_preview_text_3d(st.text3d);
    m_Main->set_preview_text_underline(st.underline);
    m_Main->set_preview_text_box_bg(st.boxBg);
    m_Main->set_preview_text_fit_mode(st.textFitMode);
    m_Main->set_preview_lyrics_pos_x(st.lyricsPosX);
    m_Main->set_preview_lyrics_pos_y(st.lyricsPosY);
    m_Main->set_preview_lyrics_width(st.lyricsWidth);
    m_Main->set_preview_lyrics_height(st.lyricsHeight);
    m_Main->set_preview_index_box_enabled(st.indexEnabled);
    m_Main->set_preview_index_pos_x(st.indexPosX);
    m_Main->set_preview_index_pos_y(st.indexPosY);
    m_Main->set_preview_index_width(st.indexWidth);
    m_Main->set_preview_index_height(st.indexHeight);
    m_Main->set_preview_index_size(st.indexSize);
    m_Main->set_preview_index_align(st.indexAlign);
    m_Main->set_preview_index_color(slint::Color::from_rgb_uint8(st.indexColorR, st.indexColorG, st.indexColorB));
    m_Main->set_preview_index_font_family_name(slint::SharedString(ResolveStyleFontName(st, true)));
    m_Main->set_preview_index_font_weight_val(kFontWeights[std::clamp(st.indexFontWtIdx, 0, 2)]);
    m_Main->set_preview_index_shadow(st.indexShadow);
    m_Main->set_preview_index_outline(st.indexOutline);
    m_Main->set_preview_index_glow(st.indexGlow);
    m_Main->set_preview_index_box_bg(st.indexBoxBg);

    m_Main->set_live_bg_name(slint::SharedString(Tr(sc.bgName.c_str())));
    m_Main->set_live_bg_solid_color(sc.bgSolidColor);
    m_Main->set_bg_is_static_image(sc.bgIsStatic);
    m_Main->set_preview_has_video_bg(sc.bgIsVideo);
    m_Main->set_has_live_preview_image(sc.hasBgImage);
    if (sc.hasBgImage) {
        m_Main->set_live_preview_image(sc.bgImage);
    }

    m_Main->set_live_overlay_name(slint::SharedString(Tr(sc.overlayName.c_str())));
    m_Main->set_has_live_overlay_image(sc.hasOverlayImage);
    if (sc.hasOverlayImage) {
        m_Main->set_live_overlay_image(sc.overlayImage);
    }

    const auto& cov = sc.customOverlay;
    std::string clk = FormatOverlayClockText(cov);
    m_Main->set_preview_show_clock(sc.hasCustomOverlay && cov.showClock);
    m_Main->set_preview_clock_text(slint::SharedString(clk));

    m_Main->set_preview_ov_active(sc.hasCustomOverlay);
    static const CustomOverlayConfig kNoOverlay{};
    FillOvElementModel(m_PreviewOvCanvasModel, sc.hasCustomOverlay ? cov : kNoOverlay);
    m_Main->set_preview_ov_canvas_elements(m_PreviewOvCanvasModel);
    m_Main->set_preview_ov_show_clock(cov.showClock);
    m_Main->set_preview_ov_clock_text(slint::SharedString(clk));
    m_Main->set_preview_ov_title(slint::SharedString(cov.titleText));
    m_Main->set_preview_ov_sub(slint::SharedString(cov.subText));
    m_Main->set_preview_ov_text_color(slint::Color::from_rgb_uint8(cov.textR, cov.textG, cov.textB));
    m_Main->set_preview_ov_bg_color(slint::Color::from_rgb_uint8(cov.bgR, cov.bgG, cov.bgB));
    m_Main->set_preview_ov_bg_opacity(cov.bgOpacity);
    m_Main->set_preview_ov_show_border(cov.showBorder);
    m_Main->set_preview_ov_border_color(slint::Color::from_rgb_uint8(cov.borderR, cov.borderG, cov.borderB));
    m_Main->set_preview_ov_font_size(cov.fontSize);
    m_Main->set_preview_ov_radius(cov.borderRadius);
    m_Main->set_preview_ov_box_padding(cov.boxPadding);
    m_Main->set_preview_ov_min_width(cov.minBoxWidth);
    m_Main->set_preview_ov_pos_preset(cov.posPreset);
    m_Main->set_preview_ov_pos_x(cov.posX);
    m_Main->set_preview_ov_pos_y(cov.posY);

    m_Main->set_active_public_alert(slint::SharedString(sc.alertText));
}

void SlintApp::ApplyScreenToProjector(const ScreenOutputState& pub, ProjectorWindow& proj,
                                      std::shared_ptr<slint::VectorModel<OverlayElementItem>>& ovModel) {
    ApplyStyleToProjector(StyleOf(pub), proj);
    proj.set_live_is_bible(pub.isBible);
    proj.set_live_text(slint::SharedString(pub.displayText));
    proj.set_live_ref(slint::SharedString(pub.displayRef));
    proj.set_bg_solid_color(pub.bgSolidColor);
    proj.set_bg_is_static_image(pub.bgIsStatic);
    proj.set_has_bg_image(pub.hasBgImage);
    if (pub.hasBgImage) {
        proj.set_bg_image(pub.bgImage);
    }
    proj.set_has_overlay_image(pub.hasOverlayImage);
    if (pub.hasOverlayImage) {
        proj.set_overlay_image(pub.overlayImage);
    }
    proj.set_overlay_above_text(pub.overlayAboveText);
    const auto& cov = pub.customOverlay;
    // Overlay compositor (canvas): si el overlay público tiene elementos, se proyectan.
    FillOvElementModel(ovModel, cov);
    proj.set_overlay_canvas_elements(ovModel);
    proj.set_show_custom_overlay(pub.hasCustomOverlay);
    proj.set_ov_show_clock(cov.showClock);
    proj.set_ov_clock_text(slint::SharedString(FormatOverlayClockText(cov)));
    proj.set_ov_title(slint::SharedString(cov.titleText));
    proj.set_ov_sub(slint::SharedString(cov.subText));
    proj.set_ov_text_color(slint::Color::from_rgb_uint8(cov.textR, cov.textG, cov.textB));
    proj.set_ov_bg_color(slint::Color::from_rgb_uint8(cov.bgR, cov.bgG, cov.bgB));
    proj.set_ov_bg_opacity(cov.bgOpacity);
    proj.set_ov_show_border(cov.showBorder);
    proj.set_ov_border_color(slint::Color::from_rgb_uint8(cov.borderR, cov.borderG, cov.borderB));
    proj.set_ov_font_size(cov.fontSize);
    proj.set_ov_radius(cov.borderRadius);
    proj.set_ov_box_padding(cov.boxPadding);
    proj.set_ov_min_width(cov.minBoxWidth);
    proj.set_ov_pos_preset(cov.posPreset);
    proj.set_ov_pos_x(cov.posX);
    proj.set_ov_pos_y(cov.posY);
    proj.set_alert_text(slint::SharedString(pub.alertText));
}

void SlintApp::RefreshMonitorMirror() {
    if (m_Screens.empty() || !m_Main->get_live_preview_needed()) return;
    UpdateLiveOutputGeometry();
    const int idx = std::clamp(InspectedScreenIdx(), 0, static_cast<int>(m_Screens.size()) - 1);
    if (idx == 0) {
        MirrorOutputScene(*m_Projector);
    } else if (idx == 2) {
        MirrorStageScene(*m_Stage);
    } else {
        // LAN y salas no tienen ventana: se componen en una ventana oculta con el mismo código.
        if (!m_Shadow) {
            m_Shadow = ProjectorWindow::create();
            (*m_Shadow)->global<OutputFont>().set_family(slint::SharedString(m_DefaultSansFont));
        }
        ProjectorWindow& sh = **m_Shadow;
        ApplyScreenToProjector(m_Screens[idx], sh, m_ShadowOvCanvasModel);
        CopyOutputSettings(sh);
        MirrorOutputScene(sh);
    }
}

#include "MirrorScenes.inc"

void SlintApp::SyncScreenOutputs() {
    if (m_Screens.empty()) return;

    // 1. Screen 0 -> ProjectorWindow (Público Principal)
    if (!AudienceFrozen()) ApplyScreenToProjector(m_Screens[0], *m_Projector, m_ProjOvCanvasModel);

    SyncRoomWindows();

    // 2. Screen 1 -> NetworkStreamServer (LAN / Smart TV 8080) y salas en red
    SyncLanFromScreenState();

    // 3. Screen 2 -> StageWindow (Escenario)
    if (m_Screens.size() > 2) {
        static const int kFontWeights[] = { 400, 700, 900 };
        const auto& stg = m_Screens[2];
        const auto& st  = StyleOf(stg);
        m_Stage->set_live_text(slint::SharedString(stg.displayText));
        m_Stage->set_live_ref(slint::SharedString(stg.displayRef));
        m_Stage->set_stage_alert(slint::SharedString(stg.alertText));
        m_Stage->set_text_size(st.textSize);
        m_Stage->set_text_align(st.textAlign);
        m_Stage->set_text_color(slint::Color::from_rgb_uint8(st.colorR, st.colorG, st.colorB));
        m_Stage->set_font_family_name(slint::SharedString(ResolveStyleFontName(st, false)));
        m_Stage->set_font_weight_val(kFontWeights[std::clamp(st.fontWtIdx, 0, 2)]);
        bool showStgTimer = stg.hasCustomOverlay && stg.customOverlay.showClock;
        m_Stage->set_timer_text(showStgTimer ? slint::SharedString(FormatOverlayClockText(stg.customOverlay)) : "");
    }

    // 4. Inspected Screen -> Vista en Vivo + LAN Style Status + Capas Activas + Matriz Multi-Pantalla
    SyncLanStyleProperties();
    SyncInspectedScreenToPreview();
    RefreshActiveLayersModel();
    RefreshScreenMatrixModel();
    if (m_ParActive) SyncTilesState();
}

void SlintApp::RefreshActiveLayersModel() {
    m_ActiveLayersModel->clear();
    if (m_Screens.empty()) return;
    int idx = std::clamp(InspectedScreenIdx(), 0, static_cast<int>(m_Screens.size()) - 1);
    const auto& sc = m_Screens[idx];

    auto singleLine = [](const std::string& s) {
        std::string out;
        out.reserve(std::min<size_t>(s.size(), 64));
        for (char c : s) {
            if (c == '\n' || c == '\r') {
                if (!out.empty() && out.back() != ' ') out += " / ";
            } else {
                out += c;
            }
            if (out.size() >= 64) break;
        }
        return out;
    };

    // Layer 1 (Top): Custom Overlay (Clock / Countdown / Count-up / Lower-Third)
    if (sc.hasCustomOverlay) {
        ActiveLayerItem item;
        item.id       = "clock";
        item.kind     = sc.customOverlay.showClock ? "TIEMPO" : "PLECA";
        std::string clk = FormatOverlayClockText(sc.customOverlay);
        std::string lbl = sc.customOverlay.name.empty() ? "Overlay" : sc.customOverlay.name;
        if (!clk.empty()) lbl += ": " + clk;
        else if (!sc.customOverlay.titleText.empty()) lbl += " — " + sc.customOverlay.titleText;
        item.title    = slint::SharedString(lbl);
        item.subtitle = slint::SharedString(std::string(Tr("Overlay Personalizado • ")) + Tr(ScreenLogic(sc).name.c_str()));
        item.accent   = slint::Color::from_rgb_uint8(56, 189, 248);
        item.has_thumbnail = false;
        m_ActiveLayersModel->push_back(item);
    }

    // Layer 2: Alert / Letrero Animado
    if (!sc.alertText.empty()) {
        ActiveLayerItem item;
        item.id       = "alert";
        item.kind     = Tr("AVISO");
        item.title    = slint::SharedString(singleLine(sc.alertText));
        item.subtitle = slint::SharedString(std::string(Tr("Letrero en Pantalla • ")) + Tr(ScreenLogic(sc).name.c_str()));
        item.accent   = slint::Color::from_rgb_uint8(244, 63, 94);
        item.has_thumbnail = false;
        m_ActiveLayersModel->push_back(item);
    }

    // Layer 4: Overlay PNG Transparente
    if (sc.hasOverlayImage) {
        ActiveLayerItem item;
        item.id       = "overlay";
        item.kind     = Tr("OVERLAY");
        item.title    = slint::SharedString(Tr(sc.overlayName.c_str()));
        item.subtitle = slint::SharedString(std::string(Tr("Gráfico PNG Transparente • ")) +
                            (sc.overlayAboveText ? Tr("encima de letras • ") : Tr("debajo de letras • ")) + Tr(ScreenLogic(sc).name.c_str()));
        item.accent   = slint::Color::from_rgb_uint8(45, 212, 191);
        item.has_thumbnail = true;
        item.thumbnail     = sc.hasOverlayThumb ? sc.overlayThumb : sc.overlayImage;
        // Reordenable solo cuando hay texto con el cual intercambiar orden
        item.can_move_up   = !sc.displayText.empty() && !sc.overlayAboveText;
        item.can_move_down = !sc.displayText.empty() && sc.overlayAboveText;
        m_ActiveLayersModel->push_back(item);
    }

    // Layer 5: Lyrics / Bible Verse
    if (!sc.displayText.empty()) {
        ActiveLayerItem item;
        item.id       = "text";
        item.kind     = slint::SharedString(Tr(sc.isBible ? "BIBLIA" : "LETRAS"));
        item.title    = slint::SharedString(singleLine(sc.displayText));
        item.subtitle = slint::SharedString(sc.displayRef.empty() ? (std::string(Tr("Texto proyectado • ")) + Tr(ScreenLogic(sc).name.c_str())) : (sc.displayRef + " • " + Tr(ScreenLogic(sc).name.c_str())));
        item.accent   = slint::Color::from_rgb_uint8(34, 197, 94);
        item.has_thumbnail = false;
        // Si hay overlay PNG, el texto puede subir (por encima del PNG) o bajar (por debajo)
        item.can_move_up   = sc.hasOverlayImage && sc.overlayAboveText;
        item.can_move_down = sc.hasOverlayImage && !sc.overlayAboveText;
        m_ActiveLayersModel->push_back(item);
    }

    // Layer 6: Background (Video / Static Image / Custom Solid Color)
    if (sc.bgIsVideo || sc.bgIsStatic || sc.bgName != "Sin fondo") {
        ActiveLayerItem item;
        item.id       = "bg";
        item.kind     = slint::SharedString(Tr(sc.bgIsVideo ? "VIDEO" : (sc.bgIsStatic ? "IMAGEN" : "COLOR")));
        item.title    = slint::SharedString(Tr(sc.bgName.c_str()));
        item.subtitle = slint::SharedString(std::string(sc.bgIsVideo ? Tr("Fondo Video en Vivo • ") : Tr("Fondo Activo • ")) + Tr(ScreenLogic(sc).name.c_str()));
        item.accent   = slint::Color::from_rgb_uint8(245, 158, 11);
        item.has_thumbnail = sc.hasBgThumb || sc.hasBgImage;
        if (sc.hasBgThumb)      item.thumbnail = sc.bgThumb;
        else if (sc.hasBgImage) item.thumbnail = sc.bgImage;
        m_ActiveLayersModel->push_back(item);
    }

    // Layer 7: Independent Music Player (Global Audio Layer)
    if (m_Main->get_music_playing()) {
        ActiveLayerItem item;
        item.id       = "music";
        item.kind     = "MÚSICA";
        item.title    = m_Main->get_music_now_playing();
        item.subtitle = Tr("Reproductor de Audio Independiente");
        item.accent   = slint::Color::from_rgb_uint8(236, 72, 153);
        item.has_thumbnail = m_Main->get_has_music_now_cover();
        if (item.has_thumbnail) item.thumbnail = m_Main->get_music_now_cover();
        m_ActiveLayersModel->push_back(item);
    }
}

void SlintApp::RefreshScreenMatrixModel() {
    m_ScreenMatrixModel->clear();
    static const int kFontWeights[] = { 400, 700, 900 };

    for (int i = 0; i < static_cast<int>(m_Screens.size()); ++i) {
        const auto& sc = m_Screens[i];
        const auto& st = StyleOf(sc);
        const auto& cov = sc.customOverlay;
        std::string clk = FormatOverlayClockText(cov);
        ScreenMatrixItem item;
        item.id             = i;
        item.name           = slint::SharedString(Tr(ScreenLogic(sc).name.c_str()));
        item.role_badge     = slint::SharedString(ScreenLogic(sc).roleBadge);
        item.is_live        = (i == 0) ? m_ProjectorVisible
                            : (i == 1) ? IsLanRunning()
                            : (i == 2) ? m_StageVisible
                            : (!sc.displayText.empty() || sc.hasBgImage || sc.hasCustomOverlay || sc.hasOverlayImage || !sc.alertText.empty());
        item.is_targeted    = IsScreenTargeted(i);
        item.is_inspected   = (i == InspectedScreenIdx());
        item.is_custom_room = ScreenLogic(sc).isRoom();
        item.bg_color       = sc.bgSolidColor;
        item.has_bg_image   = sc.hasBgImage;
        if (sc.hasBgImage) item.bg_image = sc.bgImage;
        item.bg_name        = slint::SharedString(Tr(sc.bgName.c_str()));
        item.has_overlay_image = sc.hasOverlayImage;
        if (sc.hasOverlayImage) item.overlay_image = sc.overlayImage;
        item.overlay_name   = slint::SharedString(Tr(sc.overlayName.c_str()));
        item.live_text      = slint::SharedString(sc.displayText);
        item.live_ref       = slint::SharedString(sc.displayRef);
        item.live_is_bible  = sc.isBible;
        item.show_clock     = sc.hasCustomOverlay;
        item.clock_text     = slint::SharedString(!clk.empty() ? clk : cov.name);
        item.alert_text     = slint::SharedString(sc.alertText);
        item.ov_show_clock  = cov.showClock;
        item.ov_title       = slint::SharedString(cov.titleText);
        item.ov_sub         = slint::SharedString(cov.subText);
        item.ov_text_color  = slint::Color::from_rgb_uint8(cov.textR, cov.textG, cov.textB);
        item.ov_bg_color    = slint::Color::from_rgb_uint8(cov.bgR, cov.bgG, cov.bgB);
        item.ov_bg_opacity  = cov.bgOpacity;
        item.ov_show_border = cov.showBorder;
        item.ov_border_color = slint::Color::from_rgb_uint8(cov.borderR, cov.borderG, cov.borderB);
        item.ov_font_size   = cov.fontSize;
        item.ov_radius      = cov.borderRadius;
        item.ov_box_padding = cov.boxPadding;
        item.ov_min_width   = cov.minBoxWidth;
        item.ov_pos_preset  = cov.posPreset;
        item.ov_pos_x       = cov.posX;
        item.ov_pos_y       = cov.posY;

        std::string stName = st.name.empty() ? Tr("Predeterminado") : st.name;
        item.style_name         = slint::SharedString(stName);
        item.use_own_style      = ScreenLogic(sc).ownStyle;
        item.assigned_style_idx = AssignedStyleIdx(i);
        item.text_size        = st.textSize;
        item.text_align       = st.textAlign;
        item.text_valign      = st.textValign;
        item.text_color       = slint::Color::from_rgb_uint8(st.colorR, st.colorG, st.colorB);
        item.font_family_name = slint::SharedString(ResolveStyleFontName(st, false));
        item.font_weight_val  = kFontWeights[std::clamp(st.fontWtIdx, 0, 2)];
        item.text_shadow      = st.shadow;
        item.text_outline     = st.outline;
        item.text_glow        = st.glow;
        item.text_neon        = st.neon;
        item.text_3d          = st.text3d;
        item.text_underline   = st.underline;
        item.text_box_bg      = st.boxBg;
        item.lyrics_pos_x     = st.lyricsPosX;
        item.lyrics_pos_y     = st.lyricsPosY;
        item.lyrics_width     = st.lyricsWidth;
        item.lyrics_height    = st.lyricsHeight;

        int activeCount = 0;
        if (sc.hasCustomOverlay)   ++activeCount;
        if (!sc.displayText.empty()) ++activeCount;
        if (sc.bgName != "Sin fondo") ++activeCount;
        if (sc.hasOverlayImage)    ++activeCount;
        if (!sc.alertText.empty()) ++activeCount;
        item.queue_summary = slint::SharedString(
            std::to_string(activeCount) + " capa(s) • Estilo: " + stName + " (" +
            std::to_string(static_cast<int>(st.textSize)) + "px)");
        m_ScreenMatrixModel->push_back(item);
    }
    RefreshPanelScreens();
}

// El panel En Vivo enseña Público y lo que esté prendido (LAN, Stage, salas). Lo apagado se ofrece en el
// menú «+ Pantalla». Si desde «Pantallas» se elige ver o usar como destino una apagada, también aparece.
void SlintApp::RefreshPanelScreens() {
    if (m_Screens.empty()) return;
    auto isOn = [this](int i) {
        if (i == 0) return true;
        if (i == 1) return IsLanRunning();
        if (i == 2) return m_StageVisible;
        return m_RoomDest.count(m_Screens[i].id) > 0;
    };
    const int count = static_cast<int>(m_Screens.size());

    // Sin servidor no hay salas en red.
    if (!IsLanRunning())
        for (auto it = m_RoomDest.begin(); it != m_RoomDest.end();) it = it->second < 0 ? m_RoomDest.erase(it) : std::next(it);

    // Una pantalla que se acaba de apagar deja de ser la vista y el destino: si no, se enviaría a la nada.
    std::vector<int> onIds;
    for (int i = 0; i < count; ++i) if (isOn(i)) onIds.push_back(m_Screens[i].id);
    const std::vector<int> before = std::exchange(m_PanelOnIds, onIds);
    for (int i = 1; i < count; ++i) {
        const int id = m_Screens[i].id;
        const bool wasOn = std::find(before.begin(), before.end(), id) != before.end();
        if (!wasOn || isOn(i)) continue;
        if (OutputTargetMode() == i + 1) m_Main->invoke_select_output_target(0);
        if (InspectedScreenIdx() == i)   m_Main->invoke_inspect_screen(0);
    }

    std::vector<PanelScreen> shown, off;
    for (int i = 0; i < count; ++i) {
        PanelScreen p;
        p.id   = i;
        p.dest = -2;   // Público, LAN y Stage tienen un único destino
        p.on   = isOn(i);
        p.name = i == 0 ? slint::SharedString(Tr("Público"))
               : i == 1 ? slint::SharedString("LAN")
               : i == 2 ? slint::SharedString("Stage")
                        : slint::SharedString(Tr(ScreenLogic(m_Screens[i]).name.c_str()));
        if (p.on || InspectedScreenIdx() == i || OutputTargetMode() == i + 1) shown.push_back(p);
        if (p.on) continue;
        if (i == 1 || (i == 2 && m_ToolbarConfig.show_stage)) off.push_back(p);
        if (i < 3) continue;
        // Una sala apagada ofrece a dónde mandarla: cada monitor libre o la red local.
        const std::string name = ScreenLogic(m_Screens[i]).name;
        for (int mon = 0; mon < static_cast<int>(m_Monitors.size()); ++mon) {
            const bool taken = (m_ProjectorVisible && mon == m_ProjectionMonitorIdx) || (m_StageVisible && mon == m_StageMonitorIdx)
                || std::any_of(m_RoomDest.begin(), m_RoomDest.end(), [mon](const auto& r) { return r.second == mon; });
            if (taken) continue;
            p.dest = mon;
            p.name = slint::SharedString(name + " → Monitor " + std::to_string(mon + 1) + " (" + m_Monitors[mon].name + ")");
            off.push_back(p);
        }
        p.dest = -1;
        p.name = slint::SharedString(name + " → Red local");
        off.push_back(p);
    }
    // Sin cambios no se toca el modelo: recrear los botones cortaría un clic en curso.
    auto update = [](auto& model, std::vector<PanelScreen> rows) {
        bool same = model->row_count() == rows.size();
        for (size_t i = 0; same && i < rows.size(); ++i) same = *model->row_data(i) == rows[i];
        if (!same) model->set_vector(std::move(rows));
    };
    update(m_PanelScreensModel, std::move(shown));
    update(m_PanelOffModel, std::move(off));
}

void SlintApp::TogglePanelScreen(int screenIdx) {
    if (screenIdx < 0 || screenIdx >= static_cast<int>(m_Screens.size())) return;
    if (screenIdx == 0)      m_Main->invoke_toggle_audience();
    else if (screenIdx == 1) m_Main->invoke_toggle_lan_stream();
    else if (screenIdx == 2) m_Main->invoke_toggle_stage();
    else {
        const int id = m_Screens[screenIdx].id;
        if (m_RoomDest.count(id)) CloseRoomOutput(id);
        else OpenRoomOutput(screenIdx, -1);   // desde el botón de encendido: en red, que no tapa ningún monitor
    }
    RefreshPanelScreens();
}

// Proyectar letra, Biblia o fondo sin ninguna salida prendida prende Público. Con un solo monitor no:
// la salida a pantalla completa taparía los controles del operador.
void SlintApp::EnsureAudienceOutput() {
    if (m_ProjectorVisible || m_StageVisible || IsLanRunning() || !m_RoomWindows.empty()) return;
    if (m_Monitors.size() < 2 || !IsScreenTargeted(0)) return;
    if (const char* demo = std::getenv("PROYECTHOR_DEMO_SCENE"); demo && *demo) return; // las demos no abren salidas
    ToggleAudienceWindow();
}

// ── Salida de las salas: una ventana en un monitor, o su propia página en la red (/sala/<id>) ──
void SlintApp::OpenRoomOutput(int screenIdx, int dest) {
    if (screenIdx < 3 || screenIdx >= static_cast<int>(m_Screens.size())) return;
    const int id = m_Screens[screenIdx].id;
    CloseRoomOutput(id);

    if (dest < 0) {
        if (!IsLanRunning()) ToggleLanStream();
        if (!IsLanRunning()) return;   // el puerto está ocupado: ya se avisó
        m_RoomDest[id] = -1;
        SyncLanFromScreenState();
        const std::string url = m_LanServer->GetBaseURL() + "/sala/" + std::to_string(id);
        ShowToast(Tr("Sala en red: ") + url);
        AppendDebugLog("Sala en red: " + url);
    } else {
        if (dest >= static_cast<int>(m_Monitors.size())) return;
        m_RoomDest[id] = dest;
        RoomWindow room{ ProjectorWindow::create(), std::make_shared<slint::VectorModel<OverlayElementItem>>() };
        room.win->global<OutputFont>().set_family(slint::SharedString(m_DefaultSansFont));
        room.win->set_window_title(slint::SharedString(Tr("ProyecThor — Sala ") + std::to_string(id)));
        room.win->window().on_close_requested([this, id]() {
            // Se cierra en el siguiente ciclo: no se puede destruir la ventana desde su propio aviso.
            slint::Timer::single_shot(std::chrono::milliseconds(0), [this, id]() {
                CloseRoomOutput(id);
                RefreshPanelScreens();
            });
            return slint::CloseRequestResponse::HideWindow;
        });
        m_RoomWindows.emplace(id, std::move(room));
        SyncRoomWindows();
        m_RoomWindows.at(id).win->show();
        PlaceRoomWindow(id, 0);
    }
    RefreshPanelScreens();
}

void SlintApp::CloseRoomOutput(int roomId) {
    const auto it = m_RoomWindows.find(roomId);
    if (it != m_RoomWindows.end()) {
        it->second.win->hide();
        m_RoomWindows.erase(it);
    }
    m_RoomDest.erase(roomId);
    std::lock_guard<std::mutex> lk(m_LiveSnapMutex);
    m_LanFeeds.erase(roomId);
    ++m_StreamVersion;
}

// Igual que las demás salidas: se mueve al monitor (reintentando mientras la ventana no exista) y
// solo entonces se pone a pantalla completa.
void SlintApp::PlaceRoomWindow(int roomId, int attempt) {
    const auto it = m_RoomWindows.find(roomId);
    const auto dst = m_RoomDest.find(roomId);
    if (it == m_RoomWindows.end() || dst == m_RoomDest.end()) return;
    if (dst->second < 0 || dst->second >= static_cast<int>(m_Monitors.size())) return;
    const auto& mon = m_Monitors[dst->second];
    const bool placed = MoveWindowToMonitorNative(std::string(it->second.win->get_window_title()), mon, 0);
    if (!placed) it->second.win->window().set_position(slint::PhysicalPosition(slint::Point<int32_t>{ mon.x, mon.y }));
    auto alive = m_AppAliveFlag;
    const bool retry = !placed && PlacementNeedsNativeMove() && attempt < 40;
    slint::Timer::single_shot(std::chrono::milliseconds(retry ? 50 : 80), [this, alive, roomId, attempt, retry]() {
        if (!alive || !alive->load(std::memory_order_acquire)) return;
        if (retry) { PlaceRoomWindow(roomId, attempt + 1); return; }
        const auto w = m_RoomWindows.find(roomId);
        if (w != m_RoomWindows.end()) w->second.win->window().set_fullscreen(true);
    });
}

void SlintApp::SyncRoomWindows() {
    for (auto& [id, room] : m_RoomWindows) {
        const int idx = m_Registry.indexOf(id);
        if (idx < 0 || idx >= static_cast<int>(m_Screens.size())) continue;
        ProjectorWindow& win = *room.win;
        ApplyScreenToProjector(m_Screens[idx], win, room.ovModel);
        CopyOutputSettings(win);
    }
}

// Ajustes comunes a toda salida (no dependen de la pantalla): se copian de Público.
void SlintApp::CopyOutputSettings(ProjectorWindow& win) {
    win.set_bg_scale_mode(m_Projector->get_bg_scale_mode());
    win.set_vignette_enabled(m_Projector->get_vignette_enabled());
    win.set_shader_preset(m_Projector->get_shader_preset());
    win.set_shader_brightness(m_Projector->get_shader_brightness());
    win.set_alert_anim_mode(m_Projector->get_alert_anim_mode());
    win.set_alert_position(m_Projector->get_alert_position());
    win.set_alert_theme(m_Projector->get_alert_theme());
    win.set_alert_ticker_pos(m_Projector->get_alert_ticker_pos());
    win.set_alert_pulse_alpha(m_Projector->get_alert_pulse_alpha());
}

void SlintApp::RemoveLayerOnScreen(int screenIdx, const std::string& layerId) {
    if (layerId == "music") {
        m_MusicPlayer.Stop();
        m_CurrentMusicIdx = -1;
        m_Main->set_music_playing(false);
        m_Main->set_music_paused(false);
        m_Main->set_music_position(0.0f);
        m_Main->set_music_time_label("00:00 / 00:00");
        m_Main->set_music_now_playing(Tr("Sin pista en reproducción"));
        m_Main->set_has_music_now_cover(false);
        RefreshMusicModel();
        RefreshActiveLayersModel();
        return;
    }
    if (screenIdx < 0 || screenIdx >= static_cast<int>(m_Screens.size())) return;
    auto& sc = m_Screens[screenIdx];

    if (layerId == "clock" || layerId == "pleca") {
        sc.hasCustomOverlay = false;
        RefreshOverlayLayers();
        RefreshOverlayQueueModel();
    } else if (layerId == "alert") {
        sc.alertText.clear();
        if (screenIdx == 2) {
            m_Main->set_active_stage_alert("");
            m_Stage->set_stage_alert("");
        }
    } else if (layerId == "overlay") {
        sc.overlayName = "Sin overlay";
        sc.overlayPath.clear();
        sc.hasOverlayImage = false;
        sc.hasOverlayThumb = false;
        sc.overlayImage    = slint::Image();   // soltar píxeles retenidos
        sc.overlayThumb    = slint::Image();
        if (screenIdx == 0) m_ActiveOverlayPath.clear();
        RefreshOverlayQueueModel();
        RefreshOverlayLayers();
    } else if (layerId == "text") {
        sc.rawText.clear();
        sc.rawRef.clear();
        sc.displayText.clear();
        sc.displayRef.clear();
        sc.isBible = false;
        if (screenIdx == 0) {
            m_RawLiveText.clear();
            m_RawLiveRef.clear();
            m_LiveIsBible = false;
            m_Main->set_active_slide_index(-1);
        }
    } else if (layerId == "bg") {
        sc.bgName       = "Sin fondo";
        sc.bgPath.clear();
        sc.hasBgImage   = false;
        sc.bgIsStatic   = false;
        sc.bgIsVideo    = false;
        sc.hasBgThumb   = false;
        sc.bgImage      = slint::Image();      // soltar píxeles retenidos
        sc.bgThumb      = slint::Image();
        sc.bgSolidColor = slint::Color::from_rgb_uint8(3, 3, 4);
        sc.bgSolidRgb[0] = 0.0f;
        sc.bgSolidRgb[1] = 0.0f;
        sc.bgSolidRgb[2] = 0.0f;
        if (screenIdx == 1) ClearLanFrame();
        if (screenIdx == 0 && m_WebLiveActive) {
            m_WebLiveActive = false;
            m_Main->set_web_live_active(false);
        }
        ReleaseStaticSourceIfUnused();
    }

    bool anyVideoStillUsed = false;
    for (const auto& s : m_Screens) {
        if (s.bgIsVideo) { anyVideoStillUsed = true; break; }
    }
    if (!anyVideoStillUsed && m_HasVideoBg) {
        m_Player.Stop();
        m_CurrentBgPath.clear();
        m_HasStaticImage = false;
        m_HasVideoBg = false;
        m_Main->set_media_position(0.0f);
        m_Main->set_media_time_label("00:00 / 00:00");
    }
}

void SlintApp::ReleaseStaticSourceIfUnused() {
    for (const auto& s : m_Screens) {
        if (s.bgIsStatic) return;
    }
    m_StaticSrcPath.clear();
    m_StaticSrcRgba.clear();
    m_StaticSrcRgba.shrink_to_fit();
    m_StaticSrcW = 0;
    m_StaticSrcH = 0;
}

void SlintApp::RemoveActiveLayer(const std::string& layerId) {
    if (OutputLockBlocks()) return;
    if (layerId == "music") {
        RemoveLayerOnScreen(0, "music");
        return;
    }
    // If inspecting a specific screen (or targeting a specific screen), remove from that screen;
    // if in "Todas" mode and inspecting Público (0), remove from all screens.
    if (OutputTargetMode() == 0 && InspectedScreenIdx() == 0) {
        for (int i = 0; i < static_cast<int>(m_Screens.size()); ++i) {
            RemoveLayerOnScreen(i, layerId);
        }
    } else {
        RemoveLayerOnScreen(InspectedScreenIdx(), layerId);
    }
    SyncClockOverlay();
    SyncScreenOutputs();
}

void SlintApp::MoveActiveLayer(const std::string& layerId, int dir) {
    if (OutputLockBlocks()) return;
    // El único reordenamiento que cambia la salida es OVERLAY PNG ↔ LETRAS.
    // dir: -1 = subir (hacia el frente), +1 = bajar (hacia atrás).
    // "overlay" subir  -> PNG por encima del texto (overlayAboveText = true)
    // "overlay" bajar  -> PNG por debajo del texto (false)
    // "text"    subir  -> texto por encima del PNG  (overlayAboveText = false)
    // "text"    bajar  -> texto por debajo del PNG  (overlayAboveText = true)
    bool desiredAbove;
    if (layerId == "overlay") {
        desiredAbove = (dir < 0);
    } else if (layerId == "text") {
        desiredAbove = (dir > 0);
    } else {
        return; // otras capas no tienen reordenamiento con efecto en la salida
    }

    auto applyTo = [this, desiredAbove](int i) {
        if (i < 0 || i >= static_cast<int>(m_Screens.size())) return;
        auto& sc = m_Screens[i];
        if (sc.hasOverlayImage && !sc.displayText.empty()) {
            sc.overlayAboveText = desiredAbove;
        }
    };

    if (OutputTargetMode() == 0 && InspectedScreenIdx() == 0) {
        for (int i = 0; i < static_cast<int>(m_Screens.size()); ++i) applyTo(i);
    } else {
        applyTo(InspectedScreenIdx());
    }
    SyncScreenOutputs();
    RefreshActiveLayersModel();
}

// ══════════════════════════════════════════════════════════════════════════
//  Editor de Overlays Canvas (tab 15) — compositor tipo Photoshop/Canva
// ══════════════════════════════════════════════════════════════════════════
void SlintApp::FillOvElementModel(std::shared_ptr<slint::VectorModel<OverlayElementItem>>& model, const CustomOverlayConfig& cfg) {
    model->clear();
    for (const auto& e : cfg.elements) {
        OverlayElementItem it;
        it.type       = e.type;
        it.x = e.x; it.y = e.y; it.w = e.w; it.h = e.h;
        it.text       = slint::SharedString(e.text);
        it.font_size  = e.fontSize;
        it.text_color = slint::Color::from_rgb_uint8(e.textR, e.textG, e.textB);
        it.align      = e.align;
        it.bold       = e.bold;
        it.opacity    = e.opacity;
        it.image_fit  = e.imageFit;
        it.locked     = e.locked;
        it.has_image  = false;
        if (e.type == 1 && !e.imagePath.empty()) {
            it.image = slint::Image::load_from_path(slint::SharedString(e.imagePath));
            it.has_image = true;
        }
        if (e.type == 2) {
            CustomOverlayConfig tmp;
            tmp.showClock  = true;
            tmp.clockMode  = e.clockMode;
            tmp.timeFormat = e.timeFormat;
            tmp.initialSec = e.initialSec;
            tmp.currentSec = e.currentSec;
            it.clock_text  = slint::SharedString(FormatOverlayClockText(tmp));
        }
        model->push_back(it);
    }
}

void SlintApp::RefreshOvCanvasModel() {
    FillOvElementModel(m_OvCanvasModel, m_EditingOverlay);
    m_Main->set_ov_canvas_name(slint::SharedString(m_EditingOverlay.name));
    m_Main->set_ov_canvas_saved_count(static_cast<int>(m_CustomOverlays.size()));
    m_Main->set_ov_canvas_editing_idx(m_EditingOverlayIdx);
    m_Main->set_ov_canvas_can_undo(!m_OvUndo.empty());
    PushOvSelectedToUi();
}

// Instantánea para "Deshacer". Con clave, las ediciones seguidas de la misma propiedad
// (sliders, flechas del teclado) se agrupan en una sola entrada. Marca el overlay como modificado.
void SlintApp::OvPushUndo(const char* key) {
    const auto now = std::chrono::steady_clock::now();
    const bool coalesce = key && !m_OvUndoKey.empty() && m_OvUndoKey == key &&
                          (now - m_OvUndoTime) < std::chrono::milliseconds(900);
    m_OvUndoTime = now;
    m_OvUndoKey  = key ? key : "";
    if (!coalesce) {
        m_OvUndo.push_back(m_EditingOverlay.elements);
        if (m_OvUndo.size() > 50) m_OvUndo.erase(m_OvUndo.begin());
    }
    m_Main->set_ov_canvas_dirty(true);
    m_Main->set_ov_canvas_can_undo(true);
}

void SlintApp::OvCanvasUndo() {
    if (m_OvUndo.empty()) return;
    m_EditingOverlay.elements = std::move(m_OvUndo.back());
    m_OvUndo.pop_back();
    m_OvUndoKey.clear();
    int sel = m_Main->get_ov_canvas_selected();
    if (sel >= static_cast<int>(m_EditingOverlay.elements.size())) m_Main->set_ov_canvas_selected(-1);
    RefreshOvCanvasModel();
    m_Main->set_ov_canvas_dirty(true);
}

// Actualiza una sola fila del modelo del lienzo (no reconstruye ni recarga la imagen del disco).
void SlintApp::UpdateOvRow(int idx) {
    if (idx < 0 || idx >= static_cast<int>(m_EditingOverlay.elements.size())) return;
    if (idx >= static_cast<int>(m_OvCanvasModel->row_count())) return;
    auto row = m_OvCanvasModel->row_data(idx);
    if (!row) return;
    const auto& e = m_EditingOverlay.elements[idx];
    OverlayElementItem it = *row;
    it.type       = e.type;
    it.x = e.x; it.y = e.y; it.w = e.w; it.h = e.h;
    it.text       = slint::SharedString(e.text);
    it.font_size  = e.fontSize;
    it.text_color = slint::Color::from_rgb_uint8(e.textR, e.textG, e.textB);
    it.align      = e.align;
    it.bold       = e.bold;
    it.opacity    = e.opacity;
    it.image_fit  = e.imageFit;
    it.locked     = e.locked;
    if (e.type == 2) {
        CustomOverlayConfig tmp;
        tmp.showClock  = true;
        tmp.clockMode  = e.clockMode;
        tmp.timeFormat = e.timeFormat;
        tmp.initialSec = e.initialSec;
        tmp.currentSec = e.currentSec;
        it.clock_text  = slint::SharedString(FormatOverlayClockText(tmp));
    }
    m_OvCanvasModel->set_row_data(idx, it);
}

// Tick de 1 s: solo refresca el texto de los relojes del lienzo (sin tocar el resto de filas,
// para no interrumpir un arrastre en curso ni recargar imágenes).
void SlintApp::RefreshOvClockRows() {
    const int n = std::min(static_cast<int>(m_EditingOverlay.elements.size()),
                           static_cast<int>(m_OvCanvasModel->row_count()));
    for (int i = 0; i < n; ++i) {
        const auto& e = m_EditingOverlay.elements[i];
        if (e.type != 2) continue;
        auto row = m_OvCanvasModel->row_data(i);
        if (!row) continue;
        CustomOverlayConfig tmp;
        tmp.showClock  = true;
        tmp.clockMode  = e.clockMode;
        tmp.timeFormat = e.timeFormat;
        tmp.initialSec = e.initialSec;
        tmp.currentSec = e.currentSec;
        slint::SharedString txt(FormatOverlayClockText(tmp));
        if (row->clock_text == txt) continue;
        row->clock_text = txt;
        m_OvCanvasModel->set_row_data(i, *row);
    }
}

void SlintApp::PushOvSelectedToUi() {
    int i = m_Main->get_ov_canvas_selected();
    if (i < 0 || i >= static_cast<int>(m_EditingOverlay.elements.size())) {
        m_Main->set_ov_sel_type(-1);
        return;
    }
    const auto& e = m_EditingOverlay.elements[i];
    m_Main->set_ov_sel_type(e.type);
    m_Main->set_ov_sel_text(slint::SharedString(e.text));
    m_Main->set_ov_sel_font_size(e.fontSize);
    m_Main->set_ov_sel_align(e.align);
    m_Main->set_ov_sel_bold(e.bold);
    m_Main->set_ov_sel_opacity(e.opacity);
    m_Main->set_ov_sel_clock_mode(e.clockMode);
    m_Main->set_ov_sel_time_format(e.timeFormat);
    m_Main->set_ov_sel_initial_min(std::max(1, e.initialSec / 60));
    m_Main->set_ov_sel_fit(e.imageFit);
    m_Main->set_ov_sel_locked(e.locked);
    m_Main->set_ov_sel_color(slint::Color::from_rgb_uint8(e.textR, e.textG, e.textB));
    std::string imgName;
    if (e.type == 1 && !e.imagePath.empty()) {
        std::error_code ec;
        imgName = PathToUtf8(fs::path(e.imagePath).filename());
    }
    m_Main->set_ov_sel_image_name(slint::SharedString(imgName));
}

// Nombre único entre los overlays guardados ("Nombre", "Nombre (2)", ...).
std::string SlintApp::UniqueOverlayName(const std::string& base, int ignoreIdx) const {
    auto taken = [&](const std::string& n) {
        for (int i = 0; i < static_cast<int>(m_CustomOverlays.size()); ++i) {
            if (i == ignoreIdx) continue;
            if (m_CustomOverlays[i].name == n) return true;
        }
        return false;
    };
    if (!taken(base)) return base;
    for (int n = 2; n < 1000; ++n) {
        std::string cand = base + " (" + std::to_string(n) + ")";
        if (!taken(cand)) return cand;
    }
    return base;
}

void SlintApp::OvCanvasNew() {
    m_EditingOverlay = CustomOverlayConfig{};
    m_EditingOverlay.name = UniqueOverlayName("Nuevo Overlay", -1);
    m_EditingOverlay.path.clear();
    m_EditingOverlay.id.clear();
    m_EditingOverlay.elements.clear();
    m_EditingOverlay.showClock = false;   // lienzo vacío: sin reloj clásico implícito
    m_EditingOverlayIdx = -1;
    m_OvUndo.clear(); m_OvUndoKey.clear();
    m_Main->set_ov_canvas_selected(-1);
    m_Main->set_ov_canvas_dirty(false);
    RefreshOvCanvasModel();
}

void SlintApp::OvCanvasOpen(int overlayIdx) {
    if (overlayIdx < 0 || overlayIdx >= static_cast<int>(m_CustomOverlays.size())) return;
    m_EditingOverlay = m_CustomOverlays[overlayIdx];
    m_EditingOverlayIdx = overlayIdx;
    m_OvUndo.clear(); m_OvUndoKey.clear();
    if (m_EditingOverlay.elements.empty()) {
        if (m_EditingOverlay.showClock) {
            OverlayElement e;
            e.type = 2;
            e.x = m_EditingOverlay.posX; e.y = m_EditingOverlay.posY; e.w = 0.3f; e.h = 0.12f;
            e.clockMode = m_EditingOverlay.clockMode;
            e.timeFormat = m_EditingOverlay.timeFormat;
            e.initialSec = m_EditingOverlay.initialSec;
            e.currentSec = m_EditingOverlay.initialSec;
            e.timerRunning = m_EditingOverlay.timerRunning;
            e.fontSize = m_EditingOverlay.fontSize;
            e.textR = m_EditingOverlay.textR; e.textG = m_EditingOverlay.textG; e.textB = m_EditingOverlay.textB;
            m_EditingOverlay.elements.push_back(e);
        }
        if (!m_EditingOverlay.titleText.empty()) {
            OverlayElement e; e.type = 0; e.text = m_EditingOverlay.titleText;
            e.x = 0.5f; e.y = 0.2f; e.w = 0.6f; e.h = 0.12f; e.fontSize = m_EditingOverlay.fontSize * 0.5f;
            m_EditingOverlay.elements.push_back(e);
        }
    }
    m_Main->set_ov_canvas_selected(-1);
    m_Main->set_ov_canvas_dirty(false);
    RefreshOvCanvasModel();
}

void SlintApp::OvCanvasSave() {
    if (m_EditingOverlay.name.empty()) m_EditingOverlay.name = "Overlay Sin Título";
    // Nombre único: no dejar dos overlays guardados con el mismo nombre.
    m_EditingOverlay.name = UniqueOverlayName(m_EditingOverlay.name, m_EditingOverlayIdx);
    NormalizeCanvasOverlay(m_EditingOverlay);
    SaveCustomOverlayToDisk(m_EditingOverlay);
    if (m_EditingOverlayIdx >= 0 && m_EditingOverlayIdx < static_cast<int>(m_CustomOverlays.size())) {
        m_CustomOverlays[m_EditingOverlayIdx] = m_EditingOverlay;
    } else {
        m_CustomOverlays.push_back(m_EditingOverlay);
        m_EditingOverlayIdx = static_cast<int>(m_CustomOverlays.size()) - 1;
    }
    // Pantallas que ya proyectan este overlay: actualizar a la versión guardada.
    for (auto& sc : m_Screens) {
        if (sc.hasCustomOverlay && !m_EditingOverlay.path.empty() && sc.customOverlay.path == m_EditingOverlay.path)
            sc.customOverlay = m_EditingOverlay;
    }
    RefreshOverlayLayers();
    m_Main->set_ov_canvas_name(slint::SharedString(m_EditingOverlay.name));
    m_Main->set_ov_canvas_saved_count(static_cast<int>(m_CustomOverlays.size()));
    m_Main->set_ov_canvas_editing_idx(m_EditingOverlayIdx);
    m_Main->set_ov_canvas_dirty(false);
}

void SlintApp::OvCanvasAddText() {
    OvPushUndo(nullptr);
    OverlayElement e;
    e.type = 0;
    e.text = "Texto";
    e.x = 0.5f; e.y = 0.5f; e.w = 0.4f; e.h = 0.14f;
    e.fontSize = 64.0f;
    m_EditingOverlay.elements.push_back(e);
    m_Main->set_ov_canvas_selected(static_cast<int>(m_EditingOverlay.elements.size()) - 1);
    RefreshOvCanvasModel();
}

void SlintApp::OvCanvasAddClock() {
    OvPushUndo(nullptr);
    OverlayElement e;
    e.type = 2;
    e.x = 0.85f; e.y = 0.1f; e.w = 0.22f; e.h = 0.1f;
    e.fontSize = 48.0f;
    e.timerRunning = true;   // los modos cuenta regresiva/ascendente avanzan; hora en vivo lo ignora
    m_EditingOverlay.elements.push_back(e);
    m_Main->set_ov_canvas_selected(static_cast<int>(m_EditingOverlay.elements.size()) - 1);
    RefreshOvCanvasModel();
}

void SlintApp::OvCanvasAddImage() {
    auto aliveFlag = m_AppAliveFlag;
    SpawnTracked([this, aliveFlag]() {
        std::string sel;
#if defined(__APPLE__)
        sel = RunCommandCapture(
            "osascript -e 'POSIX path of (choose file with prompt \"Elegir imagen PNG\")' 2>/dev/null");
#elif !defined(_WIN32)
        sel = RunNativeDialog(false, false, Tr("Elegir imagen (PNG / JPG / WebP)"),
                              {{"Imagenes", "*.png *.webp *.jpg *.jpeg"}});
#endif
        while (!sel.empty() && (sel.back() == '\n' || sel.back() == '\r')) sel.pop_back();
        if (sel.empty()) return;
        if (!aliveFlag || !aliveFlag->load(std::memory_order_acquire)) return;
        std::string path = sel;
        slint::invoke_from_event_loop([this, aliveFlag, path]() {
            if (!aliveFlag || !aliveFlag->load(std::memory_order_acquire)) return;
            OvPushUndo(nullptr);
            OverlayElement e;
            e.type = 1;
            e.imagePath = path;
            e.x = 0.5f; e.y = 0.5f; e.w = 0.4f; e.h = 0.4f;
            // Caja con la proporción real de la imagen (el marco de selección coincide con la imagen).
            auto img = slint::Image::load_from_path(slint::SharedString(path));
            auto sz = img.size();
            if (sz.width > 0 && sz.height > 0) {
                const float ar = static_cast<float>(sz.width) / static_cast<float>(sz.height);   // ancho/alto en px
                const float k  = 16.0f / 9.0f;                                                    // lienzo 16:9
                e.w = std::min(0.4f, 0.6f * ar / k);
                e.h = e.w * k / ar;
            }
            m_EditingOverlay.elements.push_back(e);
            m_Main->set_ov_canvas_selected(static_cast<int>(m_EditingOverlay.elements.size()) - 1);
            RefreshOvCanvasModel();
        });
    });
}

void SlintApp::OvCanvasFitBoxToImage(int idx) {
    if (idx < 0 || idx >= static_cast<int>(m_EditingOverlay.elements.size())) return;
    auto& e = m_EditingOverlay.elements[idx];
    if (e.type != 1 || e.imagePath.empty()) return;
    auto img = slint::Image::load_from_path(slint::SharedString(e.imagePath));
    auto sz = img.size();
    if (sz.width <= 0 || sz.height <= 0) return;
    OvPushUndo(nullptr);
    const float ar = static_cast<float>(sz.width) / static_cast<float>(sz.height);
    const float k  = 16.0f / 9.0f;
    float w = e.w;
    float h = w * k / ar;
    if (h > 1.0f) { h = 1.0f; w = h * ar / k; }
    e.w = std::clamp(w, 0.02f, 1.0f);
    e.h = std::clamp(h, 0.02f, 1.0f);
    e.x = std::clamp(e.x, e.w * 0.5f, 1.0f - e.w * 0.5f);
    e.y = std::clamp(e.y, e.h * 0.5f, 1.0f - e.h * 0.5f);
    UpdateOvRow(idx);
}

void SlintApp::OvCanvasDeleteElement(int idx) {
    if (idx < 0 || idx >= static_cast<int>(m_EditingOverlay.elements.size())) return;
    OvPushUndo(nullptr);
    m_EditingOverlay.elements.erase(m_EditingOverlay.elements.begin() + idx);
    m_Main->set_ov_canvas_selected(-1);
    RefreshOvCanvasModel();
}

void SlintApp::OvCanvasDuplicateElement(int idx) {
    if (idx < 0 || idx >= static_cast<int>(m_EditingOverlay.elements.size())) return;
    OvPushUndo(nullptr);
    OverlayElement e = m_EditingOverlay.elements[idx];
    e.x = std::clamp(e.x + 0.03f, e.w * 0.5f, 1.0f - e.w * 0.5f);
    e.y = std::clamp(e.y + 0.03f, e.h * 0.5f, 1.0f - e.h * 0.5f);
    e.locked = false;
    m_EditingOverlay.elements.insert(m_EditingOverlay.elements.begin() + idx + 1, e);
    m_Main->set_ov_canvas_selected(idx + 1);
    RefreshOvCanvasModel();
}

void SlintApp::OvCanvasMoveElementZ(int idx, int dir) {
    int n = static_cast<int>(m_EditingOverlay.elements.size());
    if (idx < 0 || idx >= n) return;
    int target = (dir < 0) ? idx + 1 : idx - 1;
    if (target < 0 || target >= n) return;
    OvPushUndo(nullptr);
    std::swap(m_EditingOverlay.elements[idx], m_EditingOverlay.elements[target]);
    m_Main->set_ov_canvas_selected(target);
    RefreshOvCanvasModel();
}

// Traer al frente (último de la lista) / enviar al fondo (primero).
void SlintApp::OvCanvasSendToEdge(int idx, bool toFront) {
    int n = static_cast<int>(m_EditingOverlay.elements.size());
    if (idx < 0 || idx >= n) return;
    if ((toFront && idx == n - 1) || (!toFront && idx == 0)) return;
    OvPushUndo(nullptr);
    OverlayElement e = std::move(m_EditingOverlay.elements[idx]);
    m_EditingOverlay.elements.erase(m_EditingOverlay.elements.begin() + idx);
    int target = toFront ? n - 1 : 0;
    m_EditingOverlay.elements.insert(m_EditingOverlay.elements.begin() + target, std::move(e));
    m_Main->set_ov_canvas_selected(target);
    RefreshOvCanvasModel();
}

// Geometría normalizada: (x,y) = centro, (w,h) = tamaño. Se mantiene siempre dentro del lienzo.
void SlintApp::OvCanvasSetGeometry(int idx, float x, float y, float w, float h) {
    if (idx < 0 || idx >= static_cast<int>(m_EditingOverlay.elements.size())) return;
    auto& e = m_EditingOverlay.elements[idx];
    if (e.locked) { UpdateOvRow(idx); return; }
    const float nw = std::clamp(w, 0.02f, 1.0f);
    const float nh = std::clamp(h, 0.02f, 1.0f);
    const float nx = std::clamp(x, nw * 0.5f, 1.0f - nw * 0.5f);
    const float ny = std::clamp(y, nh * 0.5f, 1.0f - nh * 0.5f);
    if (std::fabs(nx - e.x) < 1e-5f && std::fabs(ny - e.y) < 1e-5f &&
        std::fabs(nw - e.w) < 1e-5f && std::fabs(nh - e.h) < 1e-5f) return;
    OvPushUndo("geo");
    e.x = nx; e.y = ny; e.w = nw; e.h = nh;
    UpdateOvRow(idx);   // solo la fila afectada
}

void SlintApp::OvCanvasProject() {
    if (OutputLockBlocks()) return;
    OvCanvasSave();
    if (!m_Screens.empty()) {
        auto applyTo = [this](int i) {
            if (i < 0 || i >= static_cast<int>(m_Screens.size())) return;
            m_Screens[i].customOverlay    = m_EditingOverlay;
            m_Screens[i].hasCustomOverlay = !m_EditingOverlay.elements.empty();
        };
        if (OutputTargetMode() == 0) {
            for (int i = 0; i < static_cast<int>(m_Screens.size()); ++i) applyTo(i);
        } else {
            applyTo(OutputTargetMode() - 1);
        }
        SyncScreenOutputs();
        RefreshActiveLayersModel();
    }
}

void SlintApp::ToggleLayerOnScreen(int screenIdx, const std::string& layerId) {
    if (OutputLockBlocks()) return;
    if (screenIdx < 0 || screenIdx >= static_cast<int>(m_Screens.size())) return;
    auto& sc = m_Screens[screenIdx];

    if (layerId == "clock") {
        if (sc.hasCustomOverlay) {
            sc.hasCustomOverlay = false;
        } else {
            sc.customOverlay = !m_CustomOverlays.empty() ? m_CustomOverlays.front() : CustomOverlayConfig{};
            sc.hasCustomOverlay = true;
        }
        RefreshOverlayLayers();
        RefreshOverlayQueueModel();
    } else if (layerId == "text") {
        if (!sc.displayText.empty()) {
            RemoveLayerOnScreen(screenIdx, "text");
        } else {
            int curSlide = m_Main->get_active_slide_index();
            if (curSlide >= 0 && curSlide < static_cast<int>(m_SlidesModel->row_count())) {
                if (auto s = m_SlidesModel->row_data(curSlide)) {
                    SetScreenLiveText(sc, std::string(s->body), std::string(s->ref_text), (m_ActiveTab == 1));
                }
            } else if (!m_Screens[0].displayText.empty()) {
                SetScreenLiveText(sc, m_Screens[0].rawText, m_Screens[0].rawRef, m_Screens[0].isBible);
            }
        }
    } else if (layerId == "bg") {
        if (sc.bgName != "Sin fondo") {
            RemoveLayerOnScreen(screenIdx, "bg");
        } else if (m_Screens[0].bgName != "Sin fondo") {
            sc.bgName     = m_Screens[0].bgName;
            sc.bgPath     = m_Screens[0].bgPath;
            sc.hasBgImage = m_Screens[0].hasBgImage;
            sc.bgIsStatic = m_Screens[0].bgIsStatic;
            sc.bgIsVideo  = m_Screens[0].bgIsVideo;
            sc.bgImage    = m_Screens[0].bgImage;
            sc.hasBgThumb = m_Screens[0].hasBgThumb;
            sc.bgThumb    = m_Screens[0].bgThumb;
            sc.bgSolidColor = m_Screens[0].bgSolidColor;
            for (int c = 0; c < 3; ++c) sc.bgSolidRgb[c] = m_Screens[0].bgSolidRgb[c];
            if (screenIdx == 1 && sc.bgIsStatic && sc.hasBgImage && IsLanRunning()) {
                UpdateLanStaticFrame(sc.bgImage);
            }
        }
    } else if (layerId == "alert") {
        if (!sc.alertText.empty()) {
            RemoveLayerOnScreen(screenIdx, "alert");
        } else {
            std::string inp = std::string(m_Main->get_alert_input());
            if (inp.empty() && !m_Screens[0].alertText.empty()) inp = m_Screens[0].alertText;
            if (inp.empty()) inp = "Aviso en " + ScreenLogic(sc).name;
            sc.alertText = inp;
            m_HasActivePublicAlert = true;
            RequestFastTick();
        }
    }
    SyncClockOverlay();
    SyncScreenOutputs();
}

void SlintApp::SendCurrentSelectionToScreen(int screenIdx) {
    if (OutputLockBlocks()) return;
    if (screenIdx < 0 || screenIdx >= static_cast<int>(m_Screens.size())) return;
    const int prevTarget    = OutputTargetMode();
    const int prevInspected = m_Registry.inspected();
    m_Registry.setTargetScreen(ScreenIdAt(screenIdx)); // Route exclusively to screenIdx
    m_Registry.inspect(prevInspected);                 // la inspección no cambia mientras se proyecta

    int curSlide = m_Main->get_active_slide_index();
    if ((m_ActiveTab == 0 || m_ActiveTab == 1) && curSlide >= 0 && curSlide < static_cast<int>(m_SlidesModel->row_count())) {
        ProjectSlide(curSlide);
    } else if ((m_ActiveTab == 2 || m_ActiveTab == 3) && m_HasSelectedPreviewEntry) {
        ProjectSelectedMedia();
    } else if (m_ActiveTab == 10 && m_ActiveDocPageIdx >= 0) {
        ProjectDocPage(m_ActiveDocPageIdx);
    } else if (!m_Screens[0].displayText.empty() || m_Screens[0].bgName != "Sin fondo") {
        ClonePublicToScreen(screenIdx);
    }

    RestoreOutputTarget(prevTarget);
    m_Registry.inspect(ScreenIdAt(screenIdx));
    m_Main->set_inspected_screen_idx(InspectedScreenIdx());
    SyncScreenOutputs();
}

void SlintApp::ClonePublicToScreen(int screenIdx) {
    if (screenIdx <= 0 || screenIdx >= static_cast<int>(m_Screens.size())) return;
    const auto& pub = m_Screens[0];
    auto& dst       = m_Screens[screenIdx];

    // Preserve dst's own style (en m_Registry) and re-apply its uppercase rules
    SetScreenLiveText(dst, pub.rawText, pub.rawRef, pub.isBible);
    dst.bgName          = pub.bgName;
    dst.bgPath          = pub.bgPath;
    dst.hasBgImage      = pub.hasBgImage;
    dst.bgIsStatic      = pub.bgIsStatic;
    dst.bgIsVideo       = pub.bgIsVideo;
    dst.bgImage         = pub.bgImage;
    dst.hasBgThumb      = pub.hasBgThumb;
    dst.bgThumb         = pub.bgThumb;
    dst.bgSolidColor    = pub.bgSolidColor;
    for (int c = 0; c < 3; ++c) dst.bgSolidRgb[c] = pub.bgSolidRgb[c];
    dst.overlayName      = pub.overlayName;
    dst.overlayPath      = pub.overlayPath;
    dst.hasOverlayImage  = pub.hasOverlayImage;
    dst.overlayImage     = pub.overlayImage;
    dst.hasOverlayThumb  = pub.hasOverlayThumb;
    dst.overlayThumb     = pub.overlayThumb;
    dst.hasCustomOverlay = pub.hasCustomOverlay;
    dst.customOverlay    = pub.customOverlay;
    dst.alertText        = pub.alertText;

    if (screenIdx == 1 && dst.bgIsStatic && dst.hasBgImage && IsLanRunning()) {
        UpdateLanStaticFrame(dst.bgImage);
    }
    SyncClockOverlay();
    SyncScreenOutputs();
}

void SlintApp::ClearAllOnScreen(int screenIdx) {
    if (OutputLockBlocks()) return;
    if (screenIdx < 0 || screenIdx >= static_cast<int>(m_Screens.size())) return;
    RemoveLayerOnScreen(screenIdx, "clock");
    RemoveLayerOnScreen(screenIdx, "alert");
    RemoveLayerOnScreen(screenIdx, "pleca");
    RemoveLayerOnScreen(screenIdx, "overlay");
    RemoveLayerOnScreen(screenIdx, "text");
    RemoveLayerOnScreen(screenIdx, "bg");
    SyncClockOverlay();
    SyncScreenOutputs();
}

void SlintApp::CreateExtraScreen(const std::string& rawName) {
    // El registro recorta/valida el nombre (único; vacío → "Sala N"), copia el estilo de Público (sin
    // estilo propio), inspecciona la sala y la deja como destino único.
    const int id = m_Registry.createRoom(rawName);
    SyncScreensToRegistry();
    const std::string finalName = ScreenLogic(ScreenIndexOf(id)).name;

    m_Main->set_inspected_screen_idx(InspectedScreenIdx());
    m_Main->set_output_target_mode(OutputTargetMode());
    SyncScreenOutputs();
    RefreshSavedStylesModel();
    SavePersistedState();
    AppendDebugLog("Nueva sala creada: " + finalName);
}

void SlintApp::DeleteExtraScreen(int screenIdx) {
    // Solo salas (id >= 3). Si era la inspeccionada vuelve a Público; si era el destino, a "Todas".
    const int roomId = ScreenIdAt(screenIdx);
    if (roomId >= 3) CloseRoomOutput(roomId);
    if (!m_Registry.deleteRoom(roomId)) return;
    SyncScreensToRegistry();
    // Los índices de las salas posteriores se desplazan: reenvía a la UI los códigos históricos.
    m_Main->set_inspected_screen_idx(InspectedScreenIdx());
    m_Main->set_output_target_mode(OutputTargetMode());
    if (m_StyleTargetMode > static_cast<int>(m_Screens.size())) {
        SelectStyleTarget(0);
    }
    SyncScreenOutputs();
    RefreshSavedStylesModel();
    SavePersistedState();
}

void SlintApp::SyncScreensToRegistry() {
    // Reconstruye m_Screens en el orden del registro, conservando el estado de render de las salidas
    // que ya existían (por id estable) y creando salidas vacías para las nuevas.
    std::vector<ScreenOutputState> aligned;
    aligned.reserve(m_Registry.size());
    for (const auto& ls : m_Registry.screens()) {
        auto it = std::find_if(m_Screens.begin(), m_Screens.end(),
                               [&](const ScreenOutputState& o) { return o.id == ls.id; });
        if (it != m_Screens.end()) {
            aligned.push_back(std::move(*it));
        } else {
            ScreenOutputState fresh;
            fresh.id = ls.id;
            aligned.push_back(std::move(fresh));
        }
    }
    m_Screens = std::move(aligned);
}

void SlintApp::RestoreOutputTarget(int legacyMode) {
    // setTargetFromLegacyMode también inspecciona la pantalla: se conserva la inspección actual.
    const int inspected = m_Registry.inspected();
    m_Registry.setTargetFromLegacyMode(legacyMode);
    m_Registry.inspect(inspected);
}

void SlintApp::RefreshScreenDisplay(ScreenOutputState& sc) {
    const auto& st = StyleOf(sc);
    if (!sc.rawText.empty()) sc.displayText = st.uppercase ? ToUpperUtf8(sc.rawText) : sc.rawText;
    if (!sc.rawRef.empty())  sc.displayRef  = (sc.isBible && st.indexUppercase) ? ToUpperUtf8(sc.rawRef) : sc.rawRef;
}

// ═════════════════════════════════════════════════════════════════════════════
//  PERSONALIZACIÓN DE LA BARRA SUPERIOR Y STREAMS
// ═════════════════════════════════════════════════════════════════════════════

ToolbarConfig SlintApp::DefaultToolbarConfig() {
    ToolbarConfig cfg{};
    cfg.show_hub        = true;
    cfg.show_songs      = true;
    cfg.show_bible      = true;
    cfg.show_media      = true;
    cfg.show_music      = true;
    cfg.show_docs       = true;
    cfg.show_capture    = true;
    cfg.show_design     = true;
    cfg.show_tiles      = true;
    cfg.show_network    = true;
    cfg.show_scan       = true;
    cfg.show_help       = true;
    cfg.show_debug      = true;
    cfg.show_kofi       = true;
    cfg.show_screens    = true;
    cfg.show_scale      = true;
    cfg.show_freeze     = true;
    cfg.show_stage      = true;
    return cfg;
}

void SlintApp::ApplyToolbarConfigToUi() {
    m_Main->set_toolbar_config(m_ToolbarConfig);
    RefreshPanelScreens();
}

void SlintApp::ToggleToolbarItem(const std::string& key, bool visible) {
    if      (key == "hub")        m_ToolbarConfig.show_hub        = visible;
    else if (key == "songs")      m_ToolbarConfig.show_songs      = visible;
    else if (key == "bible")      m_ToolbarConfig.show_bible      = visible;
    else if (key == "media")      m_ToolbarConfig.show_media      = visible;
    else if (key == "music")      m_ToolbarConfig.show_music      = visible;
    else if (key == "docs")       m_ToolbarConfig.show_docs       = visible;
    else if (key == "capture")    m_ToolbarConfig.show_capture    = visible;
    else if (key == "design")     m_ToolbarConfig.show_design     = visible;
    else if (key == "tiles")      m_ToolbarConfig.show_tiles      = visible;
    else if (key == "network")    m_ToolbarConfig.show_network    = visible;
    else if (key == "scan")       m_ToolbarConfig.show_scan       = visible;
    else if (key == "help")       m_ToolbarConfig.show_help       = visible;
    else if (key == "debug")      m_ToolbarConfig.show_debug      = visible;
    else if (key == "kofi")       m_ToolbarConfig.show_kofi       = visible;
    else if (key == "screens")    m_ToolbarConfig.show_screens    = visible;
    else if (key == "scale")      m_ToolbarConfig.show_scale      = visible;
    else if (key == "freeze")     m_ToolbarConfig.show_freeze     = visible;
    else if (key == "stage")      m_ToolbarConfig.show_stage      = visible;
    ApplyToolbarConfigToUi();
    SavePersistedState();
}

void SlintApp::ResetToolbarDefaults() {
    m_ToolbarConfig = DefaultToolbarConfig();
    ApplyToolbarConfigToUi();
    SavePersistedState();
}

void SlintApp::ProjectStreamUrl(const std::string& url, const std::string& displayName) {
    if (url.empty()) return;
    m_HasStaticImage = false;
    m_HasVideoBg     = true;
    RequestFastTick();
    m_CurrentBgPath  = url;
    for (int i = 0; i < static_cast<int>(m_Screens.size()); ++i) {
        if (!IsScreenTargeted(i)) continue;
        m_Screens[i].bgName     = displayName.empty() ? std::string("Stream") : displayName;
        m_Screens[i].bgPath     = url;
        m_Screens[i].bgIsStatic = false;
        m_Screens[i].bgIsVideo  = true;
    }
    m_Main->set_media_paused(false);
    m_Main->set_media_muted(false);
    m_Player.PlayLiveStream(url, false, true, false);
    SyncScreenOutputs();
    AppendDebugLog("Reproduciendo stream: " + url);
}

} // namespace ProyecThor::SlintUI

namespace ProyecThor::UI::BibleBooks {

const char* GetCanonicalBookName(int bookNum) {
    static const char* kBookNames[] = {
        "Génesis","Éxodo","Levítico","Números","Deuteronomio",
        "Josué","Jueces","Rut","1 Samuel","2 Samuel","1 Reyes","2 Reyes",
        "1 Crónicas","2 Crónicas","Esdras","Nehemías","Ester","Job","Salmos",
        "Proverbios","Eclesiastés","Cantares","Isaías","Jeremías","Lamentaciones",
        "Ezequiel","Daniel","Oseas","Joel","Amós","Abdías","Jonás","Miqueas",
        "Nahúm","Habacuc","Sofonías","Hageo","Zacarías","Malaquías",
        "Mateo","Marcos","Lucas","Juan",Tr("Hechos"),"Romanos","1 Corintios",
        "2 Corintios","Gálatas","Efesios","Filipenses","Colosenses","1 Tesalonicenses",
        "2 Tesalonicenses","1 Timoteo","2 Timoteo","Tito","Filemón","Hebreos",
        "Santiago","1 Pedro","2 Pedro","1 Juan","2 Juan","3 Juan","Judas","Apocalipsis"
    };
    if (bookNum < 1 || bookNum > 66) return nullptr;
    return kBookNames[bookNum - 1];
}

} // namespace ProyecThor::UI::BibleBooks
