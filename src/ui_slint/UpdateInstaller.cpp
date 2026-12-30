#include "UiStrings.h"   // Tr()
#include "UpdateInstaller.h"

#include <algorithm>
#include <cctype>
#include <chrono>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <thread>
#include <vector>

#ifdef _WIN32
#include <windows.h>
#else
#include <csignal>
#include <cstring>
#include <fcntl.h>
#include <spawn.h>
#include <sys/wait.h>
#include <unistd.h>
extern char** environ;
#ifdef __APPLE__
#include <mach-o/dyld.h>
#endif
#endif

namespace fs = std::filesystem;

namespace ProyecThor::Update {
namespace {

constexpr const char* kDownloadPrefix =
    "https://github.com/TheVixcho/ProyecThor/releases/download/";

#ifdef _WIN32
std::wstring Widen(const std::string& s) {
    const int len = MultiByteToWideChar(CP_UTF8, 0, s.c_str(), -1, nullptr, 0);
    if (len <= 1) return {};
    std::wstring w(static_cast<size_t>(len), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, s.c_str(), -1, w.data(), len);
    w.pop_back();
    return w;
}
#endif

fs::path FromUtf8(const std::string& s) {
#ifdef _WIN32
    return fs::path(Widen(s));
#else
    return fs::path(s);
#endif
}

std::string ToUtf8(const fs::path& p) {
#ifdef _WIN32
    const auto u8 = p.u8string();
    return std::string(u8.begin(), u8.end());
#else
    return p.string();
#endif
}

std::string Env(const char* name) {
    const char* v = std::getenv(name);
    return v ? v : "";
}

// Ejecuta un programa sin consola ni shell. `tick` se llama mientras corre; si
// devuelve false se mata el proceso. `outFile` recibe la salida estándar.
int Run(const std::vector<std::string>& args, const std::function<bool()>& tick,
        const std::string& outFile = "") {
#ifdef _WIN32
    std::wstring cmd;
    for (const auto& a : args) {
        if (!cmd.empty()) cmd += L' ';
        cmd += L'"' + Widen(a) + L'"';   // ningún argumento lleva comillas
    }
    STARTUPINFOW si = {};
    si.cb = sizeof(si);
    HANDLE out = INVALID_HANDLE_VALUE;
    if (!outFile.empty()) {
        SECURITY_ATTRIBUTES sa = { sizeof(sa), nullptr, TRUE };
        out = CreateFileW(Widen(outFile).c_str(), GENERIC_WRITE, 0, &sa,
                          CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
        if (out == INVALID_HANDLE_VALUE) return -1;
        si.dwFlags    = STARTF_USESTDHANDLES;
        si.hStdOutput = out;
        si.hStdError  = out;
    }
    PROCESS_INFORMATION pi = {};
    const BOOL ok = CreateProcessW(nullptr, cmd.data(), nullptr, nullptr,
                                   out != INVALID_HANDLE_VALUE, CREATE_NO_WINDOW,
                                   nullptr, nullptr, &si, &pi);
    if (out != INVALID_HANDLE_VALUE) CloseHandle(out);
    if (!ok) return -1;
    while (WaitForSingleObject(pi.hProcess, 200) == WAIT_TIMEOUT) {
        if (tick && !tick()) {
            TerminateProcess(pi.hProcess, 1);
            WaitForSingleObject(pi.hProcess, 5000);
            break;
        }
    }
    DWORD code = 1;
    GetExitCodeProcess(pi.hProcess, &code);
    CloseHandle(pi.hThread);
    CloseHandle(pi.hProcess);
    return static_cast<int>(code);
#else
    std::vector<char*> argv;
    for (const auto& a : args) argv.push_back(const_cast<char*>(a.c_str()));
    argv.push_back(nullptr);

    // Dentro del AppImage, las librerías empaquetadas pueden romper curl del sistema.
    const bool appImage = !Env("APPIMAGE").empty();
    std::vector<char*> envp;
    for (char** e = environ; *e; ++e) {
        if (appImage && std::strncmp(*e, "LD_LIBRARY_PATH=", 16) == 0) continue;
        envp.push_back(*e);
    }
    envp.push_back(nullptr);

    posix_spawn_file_actions_t actions;
    posix_spawn_file_actions_init(&actions);
    if (!outFile.empty()) {
        posix_spawn_file_actions_addopen(&actions, STDOUT_FILENO, outFile.c_str(),
                                         O_WRONLY | O_CREAT | O_TRUNC, 0600);
    }
    pid_t pid = 0;
    const int rc = posix_spawnp(&pid, argv[0], &actions, nullptr, argv.data(), envp.data());
    posix_spawn_file_actions_destroy(&actions);
    if (rc != 0) return -1;

    int status = 0;
    while (waitpid(pid, &status, WNOHANG) == 0) {
        if (tick && !tick()) {
            kill(pid, SIGTERM);
            waitpid(pid, &status, 0);
            break;
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(200));
    }
    return WIFEXITED(status) ? WEXITSTATUS(status) : -1;
#endif
}

fs::path WorkDir() {
    std::error_code ec;
#ifdef _WIN32
    fs::path base = fs::temp_directory_path(ec);        // ya es por usuario
#elif defined(__APPLE__)
    fs::path base = fs::path(Env("HOME")) / "Library/Caches";
#else
    fs::path base = Env("XDG_CACHE_HOME").empty() ? fs::path(Env("HOME")) / ".cache"
                                                  : fs::path(Env("XDG_CACHE_HOME"));
#endif
    return base / "ProyecThor-update";
}

fs::path ExecutablePath() {
#ifdef _WIN32
    wchar_t buf[MAX_PATH * 4] = {};
    const DWORD n = GetModuleFileNameW(nullptr, buf, MAX_PATH * 4);
    return fs::path(std::wstring(buf, n));
#elif defined(__APPLE__)
    uint32_t len = 0;
    _NSGetExecutablePath(nullptr, &len);
    std::vector<char> buf(len + 1, '\0');
    if (_NSGetExecutablePath(buf.data(), &len) != 0) return {};
    std::error_code ec;
    return fs::weakly_canonical(buf.data(), ec);
#else
    std::error_code ec;
    return fs::read_symlink("/proc/self/exe", ec);
#endif
}

std::string Sha256(const fs::path& file) {
    const std::string out = ToUtf8(WorkDir() / "sha256.txt");
#ifdef _WIN32
    const int rc = Run({"certutil", "-hashfile", ToUtf8(file), "SHA256"}, {}, out);
#elif defined(__APPLE__)
    const int rc = Run({"shasum", "-a", "256", ToUtf8(file)}, {}, out);
#else
    const int rc = Run({"sha256sum", ToUtf8(file)}, {}, out);
#endif
    if (rc != 0) return "";
    std::ifstream f(FromUtf8(out));
    std::string line;
    while (std::getline(f, line)) {
        std::string hex;
        for (unsigned char c : line) {
            if (std::isxdigit(c)) hex += static_cast<char>(std::tolower(c));
            else if (c != ' ' && c != '\r') break;
            if (hex.size() == 64) return hex;
        }
    }
    return "";
}

#ifdef __APPLE__
fs::path BundlePath() {
    const fs::path app = ExecutablePath().parent_path().parent_path().parent_path();
    return app.extension() == ".app" ? app : fs::path();
}
#endif

#ifdef _WIN32
std::string PsQuote(const std::string& s) {
    std::string out = "'";
    for (char c : s) { out += c; if (c == '\'') out += '\''; }
    return out + "'";
}
#else
bool SpawnDetached(const std::vector<std::string>& args) {
    std::vector<char*> argv;
    for (const auto& a : args) argv.push_back(const_cast<char*>(a.c_str()));
    argv.push_back(nullptr);

    posix_spawnattr_t attr;
    posix_spawnattr_init(&attr);
    posix_spawnattr_setflags(&attr, POSIX_SPAWN_SETPGROUP);
    posix_spawnattr_setpgroup(&attr, 0);
    pid_t pid = 0;
    const int rc = posix_spawn(&pid, argv[0], nullptr, &attr, argv.data(), environ);
    posix_spawnattr_destroy(&attr);
    return rc == 0;
}
#endif

} // namespace

bool CanSelfInstall() {
#ifdef _WIN32
    return true;
#elif defined(__APPLE__)
    return !BundlePath().empty();
#elif defined(__x86_64__)
    return !Env("APPIMAGE").empty();
#else
    return false;
#endif
}

bool IsAssetForThisPlatform(const std::string& name) {
    auto endsWith = [&name](const std::string& s) {
        return name.size() >= s.size() && name.compare(name.size() - s.size(), s.size(), s) == 0;
    };
    if (name.rfind("ProyecThor", 0) != 0) return false;
#if defined(_WIN32) && (defined(_M_ARM64) || defined(__aarch64__))
    return endsWith("_arm64.exe");
#elif defined(_WIN32)
    return endsWith(".exe") && !endsWith("_arm64.exe");
#elif defined(__APPLE__)
    return endsWith("-macos-arm64.dmg");
#else
    return endsWith("-x86_64.AppImage");
#endif
}

bool FetchFile(const std::string& url, const std::string& sha256, std::uint64_t size,
               const std::string& dest, const std::function<bool(float)>& progress) {
    std::error_code ec;
    fs::create_directories(WorkDir(), ec);   // Sha256() escribe ahí
    const fs::path file = FromUtf8(dest), part = FromUtf8(dest + ".part");
    fs::create_directories(file.parent_path(), ec);
    const int rc = Run({"curl", "-fsSL", "--proto", "=https", "--proto-redir", "=https",
                        "--retry", "3", "--connect-timeout", "15", "--max-time", "3600",
                        "--max-filesize", std::to_string(size + 1024),
                        "--speed-limit", "1024", "--speed-time", "60",
                        "-A", "ProyecThor", "-o", ToUtf8(part), "--", url},
        [&]() {
            std::error_code sizeEc;
            const auto done = fs::file_size(part, sizeEc);
            return !progress || progress(sizeEc ? 0.f : std::min(1.f, static_cast<float>(done) / static_cast<float>(size)));
        });
    const bool ok = rc == 0 && Sha256(part) == sha256;
    if (ok) fs::rename(part, file, ec);
    if (!ok || ec) { fs::remove(part, ec); return false; }
    return true;
}

bool ExtractArchive(const std::string& archive, const std::string& dir) {
    std::error_code ec;
    fs::create_directories(FromUtf8(dir), ec);
#ifdef _WIN32
    // El de Windows (bsdtar) entiende zip; uno de Git/MSYS en el PATH, no.
    const std::string tar = Env("SystemRoot") + "\\System32\\tar.exe";
#else
    const std::string tar = "tar";
#endif
    return Run({tar, "-xf", archive, "-C", dir}, {}) == 0;
}

std::string Download(const Asset& asset, const std::function<bool(float)>& progress,
                     std::string& error) {
    error.clear();
    // El nombre termina en una ruta local y la URL viene de la red: validar ambos.
    const bool safeName = !asset.name.empty() && asset.name[0] != '.' &&
        std::all_of(asset.name.begin(), asset.name.end(), [](unsigned char c) {
            return std::isalnum(c) || c == '.' || c == '-' || c == '_' || c == '+';
        });
    if (!safeName || !IsAssetForThisPlatform(asset.name) ||
        asset.url.rfind(kDownloadPrefix, 0) != 0 ||
        asset.url.find_first_of("\" \r\n\\") != std::string::npos ||
        asset.url.find("..") != std::string::npos || asset.size == 0) {
        error = Tr("La publicación no tiene un archivo válido para este sistema.");
        return "";
    }
    // El SHA-256 es obligatorio: sin él no hay forma de verificar lo que se va a ejecutar.
    std::string expectedSha = asset.sha256;
    std::transform(expectedSha.begin(), expectedSha.end(), expectedSha.begin(),
                   [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    if (expectedSha.size() != 64 ||
        !std::all_of(expectedSha.begin(), expectedSha.end(),
                     [](unsigned char c) { return std::isxdigit(c) != 0; })) {
        error = Tr("La publicación no incluye un SHA-256 verificable; descárgala manualmente desde la página de versiones.");
        return "";
    }

    std::error_code ec;
    const fs::path dir = WorkDir();
    fs::remove_all(dir, ec);          // restos de intentos anteriores
    fs::create_directories(dir, ec);
    const fs::path file = dir / asset.name;

    bool cancelled = false;
    // Solo HTTPS (también en redirecciones), tope de tamaño y de tiempo total.
    const int rc = Run({"curl", "-fsSL", "--proto", "=https", "--proto-redir", "=https",
                        "--retry", "3", "--connect-timeout", "15", "--max-time", "3600",
                        "--max-filesize", std::to_string(asset.size + 1024),
                        "--speed-limit", "1024", "--speed-time", "60",
                        "-A", "ProyecThor", "-o", ToUtf8(file), "--", asset.url},
        [&]() {
            std::error_code sizeEc;
            const auto done = fs::file_size(file, sizeEc);
            const float p = sizeEc ? 0.f
                : std::min(1.f, static_cast<float>(done) / static_cast<float>(asset.size));
            cancelled = progress && !progress(p);
            return !cancelled;
        });

    if (cancelled) {
        fs::remove_all(dir, ec);
        return "";
    }
    if (rc != 0) {
        error = Tr("No se pudo descargar (curl código ") + std::to_string(rc) + Tr("). Revisa la conexión.");
    } else if (fs::file_size(file, ec) != asset.size || ec) {
        error = Tr("La descarga quedó incompleta.");
    } else if (Sha256(file) != expectedSha) {
        error = Tr("El archivo descargado no coincide con el publicado (SHA-256).");
    }
    if (!error.empty()) {
        fs::remove_all(dir, ec);
        return "";
    }
    return ToUtf8(file);
}

bool LaunchInstaller(const std::string& file, std::string& error) {
    error.clear();
#ifdef _WIN32
    const fs::path exe = ExecutablePath();
    std::error_code ec;
    // Solo una copia instalada se actualiza en silencio; una portable abre el asistente.
    const bool installed = fs::exists(exe.parent_path() / L"Uninstall.exe", ec);

    const fs::path script = WorkDir() / "install.ps1";
    std::ofstream s(script, std::ios::binary);
    s << "\xEF\xBB\xBF"   // BOM: PowerShell 5 necesita UTF-8 explícito para los acentos
      << "Wait-Process -Id " << GetCurrentProcessId() << " -Timeout 30 -ErrorAction SilentlyContinue\r\n";
    if (installed) {
        s << "Add-Type -AssemblyName System.Windows.Forms\r\n"
          << "$f = New-Object Windows.Forms.Form\r\n"
          << "$f.Text = 'ProyecThor'; $f.Width = 420; $f.Height = 130; $f.ControlBox = $false\r\n"
          << "$f.StartPosition = 'CenterScreen'; $f.FormBorderStyle = 'FixedDialog'; $f.TopMost = $true\r\n"
          << "$l = New-Object Windows.Forms.Label\r\n"
          << "$l.Text = 'Instalando la nueva versión de ProyecThor...'; $l.SetBounds(20, 18, 370, 20)\r\n"
          << "$b = New-Object Windows.Forms.ProgressBar\r\n"
          << "$b.Style = 'Marquee'; $b.SetBounds(20, 46, 365, 20)\r\n"
          << "$f.Controls.AddRange(@($l, $b)); $f.Show()\r\n"
          << "$p = Start-Process -FilePath " << PsQuote(file) << " -ArgumentList '/S' -PassThru\r\n"
          << "$null = $p.Handle\r\n"   // sin esto ExitCode llega vacío
          << "while (-not $p.HasExited) { [Windows.Forms.Application]::DoEvents(); Start-Sleep -Milliseconds 50 }\r\n"
          << "$f.Close()\r\n"
          << "if ($p.ExitCode -ne 0) { [void][Windows.Forms.MessageBox]::Show('No se pudo instalar la actualización. Se abrirá el instalador.', 'ProyecThor'); "
          << "Start-Process -FilePath " << PsQuote(file) << " }\r\n"
          << "else { Start-Process -FilePath " << PsQuote(ToUtf8(exe))
          << " -WorkingDirectory " << PsQuote(ToUtf8(exe.parent_path())) << " }\r\n";
    } else {
        s << "Start-Process -FilePath " << PsQuote(file) << "\r\n";
    }
    s.close();
    if (!s) { error = Tr("No se pudo preparar la instalación."); return false; }

    std::wstring cmd = L"powershell.exe -NoProfile -ExecutionPolicy Bypass -WindowStyle Hidden -File \""
                       + script.wstring() + L"\"";
    STARTUPINFOW si = {};
    si.cb = sizeof(si);
    PROCESS_INFORMATION pi = {};
    if (!CreateProcessW(nullptr, cmd.data(), nullptr, nullptr, FALSE, CREATE_NO_WINDOW,
                        nullptr, nullptr, &si, &pi)) {
        error = Tr("No se pudo iniciar el instalador.");
        return false;
    }
    CloseHandle(pi.hThread);
    CloseHandle(pi.hProcess);
    return true;
#else
    const std::string pid = std::to_string(getpid());
#ifdef __APPLE__
    const fs::path app = BundlePath();
    if (app.empty() || access(app.parent_path().c_str(), W_OK) != 0) {
        SpawnDetached({"/usr/bin/open", file});   // sin permisos: instalación manual
        error = Tr("Sin permiso para reemplazar la app. Arrastra ProyecThor a Aplicaciones desde el .dmg abierto.");
        return false;
    }
    // $1=pid  $2=dmg  $3=ProyecThor.app instalada
    const std::string script =
        "while kill -0 \"$1\" 2>/dev/null; do sleep 0.2; done\n"
        "osascript -e 'display notification \"Instalando la nueva versión…\" with title \"ProyecThor\"'\n"
        "m=$(mktemp -d)\n"
        "if hdiutil attach -nobrowse -noautoopen -quiet -mountpoint \"$m\" \"$2\"; then\n"
        "  if ditto \"$m/ProyecThor.app\" \"$3.new\" && mv \"$3\" \"$3.old\"; then\n"
        "    if mv \"$3.new\" \"$3\"; then rm -rf \"$3.old\"; else mv \"$3.old\" \"$3\"; fi\n"
        "  fi\n"
        "  rm -rf \"$3.new\"\n"
        "  hdiutil detach -quiet \"$m\"\n"
        "fi\n"
        "open \"$3\"\n";
    const std::string target = app.string();
#else
    const std::string target = Env("APPIMAGE");
    if (target.empty()) { error = Tr("Esta instalación no se puede actualizar sola."); return false; }
    // Copiar junto al original y renombrar: el cambio es atómico y la app abierta sigue válida.
    const fs::path staged = fs::path(target + ".new");
    std::error_code ec;
    fs::copy_file(file, staged, fs::copy_options::overwrite_existing, ec);
    if (!ec) fs::permissions(staged, fs::perms::owner_all | fs::perms::group_read |
                             fs::perms::group_exec | fs::perms::others_read |
                             fs::perms::others_exec, ec);
    if (!ec) fs::rename(staged, target, ec);
    if (ec) {
        std::error_code rmEc;
        fs::remove(staged, rmEc);
        error = Tr("No se pudo reemplazar ") + target + ": " + ec.message();
        return false;
    }
    // $1=pid  $3=AppImage. Sin APPDIR/APPIMAGE heredados, que apuntan al montaje viejo.
    const std::string script =
        "while kill -0 \"$1\" 2>/dev/null; do sleep 0.2; done\n"
        "unset APPDIR APPIMAGE LD_LIBRARY_PATH\n"
        "exec \"$3\"\n";
#endif
    if (!SpawnDetached({"/bin/sh", "-c", script, "proyecthor-update", pid, file, target})) {
        error = Tr("No se pudo iniciar el instalador.");
        return false;
    }
    return true;
#endif
}

} // namespace ProyecThor::Update
