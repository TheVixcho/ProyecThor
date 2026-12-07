#include "MonitorInfo.h"

#include <algorithm>
#include <cctype>
#include <cstdint>
#include <cstdlib>
#include <cstring>

#if defined(_WIN32)
#   include <windows.h>
#elif defined(__APPLE__)
#   include <dlfcn.h>
#else
#   include <dlfcn.h>
#   include <sys/socket.h>
#   include <sys/time.h>
#   include <sys/un.h>
#   include <unistd.h>
#   include <nlohmann/json.hpp>
#endif

namespace ProyecThor::SlintUI {

namespace {

std::string TrimCopy(const std::string& s) {
    size_t a = 0;
    while (a < s.size() && std::isspace(static_cast<unsigned char>(s[a]))) ++a;
    size_t b = s.size();
    while (b > a && std::isspace(static_cast<unsigned char>(s[b - 1]))) --b;
    return s.substr(a, b - a);
}

void EnsurePrimaryAndSort(std::vector<MonitorInfo>& monitors) {
    if (monitors.empty()) return;

    bool hasPrimary = std::any_of(monitors.begin(), monitors.end(),
        [](const MonitorInfo& m) { return m.isPrimary; });
    if (!hasPrimary) {
        // Sin flag primario explícito: prioriza el monitor en el origen (0, 0),
        // o el primero reportado.
        size_t primIdx = 0;
        for (size_t i = 0; i < monitors.size(); ++i) {
            if (monitors[i].x == 0 && monitors[i].y == 0) {
                primIdx = i;
                break;
            }
        }
        monitors[primIdx].isPrimary = true;
    }

    // Primario siempre en índice 0; secundarios ordenados de izquierda a derecha / arriba a abajo.
    std::stable_sort(monitors.begin(), monitors.end(),
        [](const MonitorInfo& a, const MonitorInfo& b) {
            if (a.isPrimary != b.isPrimary) return a.isPrimary;
            if (a.x != b.x) return a.x < b.x;
            return a.y < b.y;
        });
}

std::string CleanDisplayDeviceName(const std::string& raw) {
    // En Windows, "\\.\DISPLAY1" -> "DISPLAY1" para mostrarlo limpio en la UI.
    const std::string winPrefix = "\\\\.\\";
    if (raw.rfind(winPrefix, 0) == 0) {
        return raw.substr(winPrefix.size());
    }
    return raw;
}

} // namespace

#if defined(_WIN32)

static BOOL CALLBACK MonitorEnumCb(HMONITOR hMon, HDC, LPRECT, LPARAM data) {
    auto* out = reinterpret_cast<std::vector<MonitorInfo>*>(data);
    MONITORINFOEXA mi{};
    mi.cbSize = sizeof(mi);
    if (GetMonitorInfoA(hMon, &mi)) {
        MonitorInfo m;
        m.x         = mi.rcMonitor.left;
        m.y         = mi.rcMonitor.top;
        m.width     = mi.rcMonitor.right - mi.rcMonitor.left;
        m.height    = mi.rcMonitor.bottom - mi.rcMonitor.top;
        m.isPrimary = (mi.dwFlags & MONITORINFOF_PRIMARY) != 0;
        m.name      = mi.szDevice;

        // Intenta leer un nombre amigable del monitor físico conectado a esta salida.
        DISPLAY_DEVICEA dd{};
        dd.cb = sizeof(dd);
        if (EnumDisplayDevicesA(mi.szDevice, 0, &dd, 0)) {
            std::string devStr = TrimCopy(dd.DeviceString);
            if (!devStr.empty() &&
                devStr != "Generic PnP Monitor" &&
                devStr != "Generic Non-PnP Monitor" &&
                devStr != "Monitor PnP genérico" &&
                devStr != "Monitor no PnP genérico") {
                m.friendlyName = devStr;
            }
        }
        out->push_back(std::move(m));
    }
    return TRUE;
}

std::vector<MonitorInfo> EnumerateMonitors() {
    std::vector<MonitorInfo> monitors;
    EnumDisplayMonitors(nullptr, nullptr, MonitorEnumCb,
                        reinterpret_cast<LPARAM>(&monitors));
    EnsurePrimaryAndSort(monitors);
    return monitors;
}

bool PlacementNeedsNativeMove() {
    return true;
}

namespace {

struct FindWindowCtx {
    DWORD        pid;
    std::wstring title;
    HWND         found = nullptr;
};

BOOL CALLBACK FindOwnWindowCb(HWND hwnd, LPARAM data) {
    auto* ctx = reinterpret_cast<FindWindowCtx*>(data);
    DWORD pid = 0;
    GetWindowThreadProcessId(hwnd, &pid);
    if (pid != ctx->pid || GetWindow(hwnd, GW_OWNER) != nullptr) return TRUE;
    wchar_t buf[512];
    int n = GetWindowTextW(hwnd, buf, 512);
    if (n > 0 && ctx->title == std::wstring(buf, static_cast<size_t>(n))) {
        ctx->found = hwnd;
        return FALSE;
    }
    return TRUE;
}

struct FindMonitorCtx {
    std::string device;
    HMONITOR    found = nullptr;
    RECT        rect{};
};

BOOL CALLBACK FindMonitorByNameCb(HMONITOR hMon, HDC, LPRECT, LPARAM data) {
    auto* ctx = reinterpret_cast<FindMonitorCtx*>(data);
    MONITORINFOEXA mi{};
    mi.cbSize = sizeof(mi);
    if (GetMonitorInfoA(hMon, &mi) && ctx->device == mi.szDevice) {
        ctx->found = hMon;
        ctx->rect  = mi.rcMonitor;
        return FALSE;
    }
    return TRUE;
}

} // namespace

bool MoveWindowToMonitorNative(const std::string& windowTitle,
                               const MonitorInfo& targetMonitor,
                               int offset) {
    if (windowTitle.empty()) return false;

    // El título viene en UTF-8 ("Salida Público"): conviértelo para comparar con la API W.
    int wlen = MultiByteToWideChar(CP_UTF8, 0, windowTitle.c_str(), -1, nullptr, 0);
    if (wlen <= 1) return false;
    FindWindowCtx wctx{ GetCurrentProcessId(), std::wstring(static_cast<size_t>(wlen - 1), L'\0') };
    MultiByteToWideChar(CP_UTF8, 0, windowTitle.c_str(), -1, wctx.title.data(), wlen);
    EnumWindows(FindOwnWindowCb, reinterpret_cast<LPARAM>(&wctx));
    HWND hwnd = wctx.found;
    if (!hwnd || !IsWindowVisible(hwnd)) return false; // aún no creada/mapeada

    // Re-consulta el rectángulo AHORA: la enumeración inicial pudo hacerse antes de que
    // el proceso fuera per-monitor DPI aware, con coordenadas virtualizadas.
    FindMonitorCtx mctx{ targetMonitor.name };
    EnumDisplayMonitors(nullptr, nullptr, FindMonitorByNameCb, reinterpret_cast<LPARAM>(&mctx));
    RECT mon = mctx.found ? mctx.rect
                          : RECT{ targetMonitor.x, targetMonitor.y,
                                  targetMonitor.x + targetMonitor.width,
                                  targetMonitor.y + targetMonitor.height };

    if (IsZoomed(hwnd)) ShowWindow(hwnd, SW_RESTORE);

    // Ajusta el tamaño si no cabe, para que la mayor parte de la ventana quede en el
    // monitor destino (Windows asigna el monitor por mayor intersección).
    RECT wr{};
    GetWindowRect(hwnd, &wr);
    const int monW = mon.right - mon.left - offset;
    const int monH = mon.bottom - mon.top - offset;
    int w = wr.right - wr.left;
    int h = wr.bottom - wr.top;
    UINT flags = SWP_NOZORDER | SWP_NOACTIVATE | SWP_NOOWNERZORDER;
    if (w > monW || h > monH) {
        w = (std::min)(w, monW);
        h = (std::min)(h, monH);
    } else {
        flags |= SWP_NOSIZE;
    }
    SetWindowPos(hwnd, nullptr, mon.left + offset, mon.top + offset, w, h, flags);

    if (!mctx.found) return true;
    return MonitorFromWindow(hwnd, MONITOR_DEFAULTTONULL) == mctx.found;
}

#elif defined(__APPLE__)

namespace {

struct CGPointMin { double x; double y; };
struct CGSizeMin  { double width; double height; };
struct CGRectMin  { CGPointMin origin; CGSizeMin size; };

} // namespace

std::vector<MonitorInfo> EnumerateMonitors() {
    std::vector<MonitorInfo> monitors;
    void* cg = dlopen("/System/Library/Frameworks/CoreGraphics.framework/CoreGraphics",
                      RTLD_LAZY | RTLD_LOCAL);
    if (!cg) return monitors;

    using CGDirectDisplayID     = uint32_t;
    using CGError               = int32_t;
    using CGGetActiveListFn     = CGError (*)(uint32_t, CGDirectDisplayID*, uint32_t*);
    using CGMainDisplayIDFn     = CGDirectDisplayID (*)();
    using CGDisplayBoundsFn     = CGRectMin (*)(CGDirectDisplayID);

    auto getActive = reinterpret_cast<CGGetActiveListFn>(dlsym(cg, "CGGetActiveDisplayList"));
    auto getMain   = reinterpret_cast<CGMainDisplayIDFn>(dlsym(cg, "CGMainDisplayID"));
    auto getBounds = reinterpret_cast<CGDisplayBoundsFn>(dlsym(cg, "CGDisplayBounds"));

    if (getActive && getMain && getBounds) {
        CGDirectDisplayID ids[16]{};
        uint32_t count = 0;
        if (getActive(16, ids, &count) == 0 && count > 0) {
            CGDirectDisplayID mainId = getMain();
            for (uint32_t i = 0; i < count; ++i) {
                CGRectMin r = getBounds(ids[i]);
                MonitorInfo m;
                m.x         = static_cast<int>(r.origin.x);
                m.y         = static_cast<int>(r.origin.y);
                m.width     = static_cast<int>(r.size.width);
                m.height    = static_cast<int>(r.size.height);
                m.isPrimary = (ids[i] == mainId);
                m.name      = "Display-" + std::to_string(ids[i]);
                monitors.push_back(std::move(m));
            }
        }
    }

    dlclose(cg);
    EnsurePrimaryAndSort(monitors);
    return monitors;
}

bool PlacementNeedsNativeMove() {
    return false;
}

bool MoveWindowToMonitorNative(const std::string&, const MonitorInfo&, int) {
    return false;
}

#else // Linux / BSD — Hyprland IPC (Wayland) + XRandR cargado dinámicamente

namespace {

// Tipos mínimos de Xlib/XRandR para no incluir cabeceras ni forzar -lX11 -lXrandr.
struct XDisplay;
using XWindow  = unsigned long;
using XAtom    = unsigned long;
using RROutput = unsigned long;

struct XRRMonitorInfoMin {
    XAtom     name;
    int       primary;
    int       automatic;
    int       noutput;
    int       x, y;
    int       width, height;
    int       mwidth, mheight;
    RROutput* outputs;
};

std::string FindHyprlandSocketPath() {
    const char* sig = std::getenv("HYPRLAND_INSTANCE_SIGNATURE");
    if (!sig || !*sig) return {};

    if (const char* xdg = std::getenv("XDG_RUNTIME_DIR"); xdg && *xdg) {
        std::string p = std::string(xdg) + "/hypr/" + sig + "/.socket.sock";
        if (::access(p.c_str(), R_OK | W_OK) == 0) return p;
    }
    std::string fallback = std::string("/tmp/hypr/") + sig + "/.socket.sock";
    if (::access(fallback.c_str(), R_OK | W_OK) == 0) return fallback;
    return {};
}

std::string QueryHyprlandIpc(const std::string& command) {
    std::string sockPath = FindHyprlandSocketPath();
    if (sockPath.empty()) return {};

    int fd = ::socket(AF_UNIX, SOCK_STREAM, 0);
    if (fd < 0) return {};

    timeval tv{};
    tv.tv_sec  = 0;
    tv.tv_usec = 350000; // 350 ms máximo para nunca bloquear la UI
    ::setsockopt(fd, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof(tv));
    ::setsockopt(fd, SOL_SOCKET, SO_SNDTIMEO, &tv, sizeof(tv));

    sockaddr_un addr{};
    addr.sun_family = AF_UNIX;
    if (sockPath.size() >= sizeof(addr.sun_path)) {
        ::close(fd);
        return {};
    }
    std::strncpy(addr.sun_path, sockPath.c_str(), sizeof(addr.sun_path) - 1);

    if (::connect(fd, reinterpret_cast<sockaddr*>(&addr), sizeof(addr)) != 0) {
        ::close(fd);
        return {};
    }

    size_t sent = 0;
    while (sent < command.size()) {
        ssize_t n = ::send(fd, command.data() + sent, command.size() - sent, 0);
        if (n <= 0) {
            ::close(fd);
            return {};
        }
        sent += static_cast<size_t>(n);
    }
    ::shutdown(fd, SHUT_WR);

    std::string response;
    char buf[4096];
    constexpr size_t kMaxResp = 2 * 1024 * 1024;
    while (response.size() < kMaxResp) {
        ssize_t n = ::recv(fd, buf, sizeof(buf), 0);
        if (n <= 0) break;
        response.append(buf, static_cast<size_t>(n));
    }
    ::close(fd);
    return response;
}

std::vector<MonitorInfo> EnumerateXRandRMonitors() {
    std::vector<MonitorInfo> monitors;

    void* xlib   = dlopen("libX11.so.6", RTLD_LAZY | RTLD_LOCAL);
    if (!xlib) xlib = dlopen("libX11.so", RTLD_LAZY | RTLD_LOCAL);
    void* xrandr = dlopen("libXrandr.so.2", RTLD_LAZY | RTLD_LOCAL);
    if (!xrandr) xrandr = dlopen("libXrandr.so", RTLD_LAZY | RTLD_LOCAL);
    if (!xlib || !xrandr) {
        if (xlib)   dlclose(xlib);
        if (xrandr) dlclose(xrandr);
        return monitors;
    }

    using XOpenDisplayFn       = XDisplay* (*)(const char*);
    using XCloseDisplayFn      = int (*)(XDisplay*);
    using XDefaultRootWindowFn = XWindow (*)(XDisplay*);
    using XGetAtomNameFn       = char* (*)(XDisplay*, XAtom);
    using XFreeFn              = int (*)(void*);
    using XRRGetMonitorsFn     = XRRMonitorInfoMin* (*)(XDisplay*, XWindow, int, int*);
    using XRRFreeMonitorsFn    = void (*)(XRRMonitorInfoMin*);

    auto XOpenDisplay       = reinterpret_cast<XOpenDisplayFn>(dlsym(xlib, "XOpenDisplay"));
    auto XCloseDisplay      = reinterpret_cast<XCloseDisplayFn>(dlsym(xlib, "XCloseDisplay"));
    auto XDefaultRootWindow = reinterpret_cast<XDefaultRootWindowFn>(dlsym(xlib, "XDefaultRootWindow"));
    auto XGetAtomName       = reinterpret_cast<XGetAtomNameFn>(dlsym(xlib, "XGetAtomName"));
    auto XFree              = reinterpret_cast<XFreeFn>(dlsym(xlib, "XFree"));
    auto XRRGetMonitors     = reinterpret_cast<XRRGetMonitorsFn>(dlsym(xrandr, "XRRGetMonitors"));
    auto XRRFreeMonitors    = reinterpret_cast<XRRFreeMonitorsFn>(dlsym(xrandr, "XRRFreeMonitors"));

    if (XOpenDisplay && XCloseDisplay && XDefaultRootWindow && XRRGetMonitors && XRRFreeMonitors) {
        if (XDisplay* dpy = XOpenDisplay(nullptr)) {
            XWindow root = XDefaultRootWindow(dpy);
            int count = 0;
            // get_active = 1 -> solo monitores conectados y activos.
            XRRMonitorInfoMin* mons = XRRGetMonitors(dpy, root, 1, &count);
            if (mons && count > 0) {
                for (int i = 0; i < count; ++i) {
                    MonitorInfo m;
                    m.x         = mons[i].x;
                    m.y         = mons[i].y;
                    m.width     = mons[i].width;
                    m.height    = mons[i].height;
                    m.isPrimary = mons[i].primary != 0;
                    if (XGetAtomName && XFree && mons[i].name != 0) {
                        if (char* atomName = XGetAtomName(dpy, mons[i].name)) {
                            m.name = TrimCopy(atomName);
                            XFree(atomName);
                        }
                    }
                    if (m.name.empty()) {
                        m.name = "Monitor " + std::to_string(i + 1);
                    }
                    monitors.push_back(std::move(m));
                }
                XRRFreeMonitors(mons);
            }
            XCloseDisplay(dpy);
        }
    }

    dlclose(xrandr);
    dlclose(xlib);
    return monitors;
}

std::string DetectXRandRPrimaryName() {
    auto xmons = EnumerateXRandRMonitors();
    for (const auto& m : xmons) {
        if (m.isPrimary && !m.name.empty()) return m.name;
    }
    return {};
}

std::vector<MonitorInfo> EnumerateHyprlandMonitors() {
    std::vector<MonitorInfo> monitors;
    std::string raw = QueryHyprlandIpc("j/monitors");
    if (raw.empty()) return monitors;

    auto j = nlohmann::json::parse(raw, nullptr, false);
    if (!j.is_array() || j.empty()) return monitors;

    // Si ya tenemos la ventana principal de ProyecThor mapeada en Hyprland,
    // ese monitor corresponde a la pantalla principal del operador.
    int mainWindowMonId = -1;
    std::string clientsRaw = QueryHyprlandIpc("j/clients");
    if (!clientsRaw.empty()) {
        auto cj = nlohmann::json::parse(clientsRaw, nullptr, false);
        if (cj.is_array()) {
            const int myPid = static_cast<int>(::getpid());
            for (const auto& c : cj) {
                if (!c.is_object()) continue;
                if (c.value("pid", -1) != myPid) continue;
                std::string t = c.value("title", "");
                if (t.find("Salida Público") != std::string::npos ||
                    t.find("Audience Output") != std::string::npos ||
                    t.find("Stage Display") != std::string::npos) {
                    continue;
                }
                if (c.contains("monitor") && c["monitor"].is_number_integer()) {
                    mainWindowMonId = c["monitor"].get<int>();
                    break;
                }
            }
        }
    }

    const std::string xrandrPrimary = DetectXRandRPrimaryName();

    struct HyprEntry {
        MonitorInfo info;
        int         hyprId = -1;
        bool        focused = false;
    };
    std::vector<HyprEntry> entries;

    for (const auto& item : j) {
        if (!item.is_object()) continue;
        if (item.value("disabled", false)) continue;

        HyprEntry e;
        e.hyprId      = item.value("id", -1);
        e.focused     = item.value("focused", false);
        e.info.x      = item.value("x", 0);
        e.info.y      = item.value("y", 0);
        e.info.width  = item.value("width", 0);
        e.info.height = item.value("height", 0);
        int transform = item.value("transform", 0);
        if ((transform % 2) == 1) {
            std::swap(e.info.width, e.info.height);
        }
        e.info.name         = TrimCopy(item.value("name", ""));
        e.info.friendlyName = TrimCopy(item.value("model", ""));
        if (e.info.friendlyName.empty()) {
            e.info.friendlyName = TrimCopy(item.value("description", ""));
        }
        if (item.contains("activeWorkspace") && item["activeWorkspace"].is_object()) {
            e.info.workspaceId = item["activeWorkspace"].value("id", -1);
        }
        if (e.info.name.empty()) {
            e.info.name = "Monitor " + std::to_string(entries.size() + 1);
        }
        entries.push_back(std::move(e));
    }

    if (entries.empty()) return monitors;

    // Determina el monitor principal:
    // 1) Primary explícito de XRandR (si coincide el conector)
    // 2) Monitor donde está abierta la ventana principal de ProyecThor
    // 3) Monitor con foco actual (desde donde el usuario abrió la app)
    // 4) EnsurePrimaryAndSort cae a (0,0) / índice 0
    bool assignedPrimary = false;
    if (!xrandrPrimary.empty()) {
        for (auto& e : entries) {
            if (e.info.name == xrandrPrimary) {
                e.info.isPrimary = true;
                assignedPrimary = true;
                break;
            }
        }
    }
    if (!assignedPrimary && mainWindowMonId >= 0) {
        for (auto& e : entries) {
            if (e.hyprId == mainWindowMonId) {
                e.info.isPrimary = true;
                assignedPrimary = true;
                break;
            }
        }
    }
    if (!assignedPrimary) {
        for (auto& e : entries) {
            if (e.focused) {
                e.info.isPrimary = true;
                assignedPrimary = true;
                break;
            }
        }
    }

    monitors.reserve(entries.size());
    for (auto& e : entries) {
        monitors.push_back(std::move(e.info));
    }
    return monitors;
}

} // namespace

std::vector<MonitorInfo> EnumerateMonitors() {
    std::vector<MonitorInfo> monitors = EnumerateHyprlandMonitors();
    if (monitors.empty()) {
        monitors = EnumerateXRandRMonitors();
    }
    EnsurePrimaryAndSort(monitors);
    return monitors;
}

bool PlacementNeedsNativeMove() {
    return !FindHyprlandSocketPath().empty();
}

bool MoveWindowToMonitorNative(const std::string& windowTitle,
                               const MonitorInfo& targetMonitor,
                               int /*offset*/) {
    if (windowTitle.empty() || targetMonitor.name.empty()) return false;
    if (FindHyprlandSocketPath().empty()) return false;

    // 1) Consulta el activeWorkspace actualizado del monitor destino.
    int targetWsId  = targetMonitor.workspaceId;
    int targetMonId = -1;
    if (std::string monsRaw = QueryHyprlandIpc("j/monitors"); !monsRaw.empty()) {
        auto mj = nlohmann::json::parse(monsRaw, nullptr, false);
        if (mj.is_array()) {
            for (const auto& m : mj) {
                if (!m.is_object()) continue;
                if (m.value("name", "") == targetMonitor.name) {
                    targetMonId = m.value("id", -1);
                    if (m.contains("activeWorkspace") && m["activeWorkspace"].is_object()) {
                        targetWsId = m["activeWorkspace"].value("id", targetWsId);
                    }
                    break;
                }
            }
        }
    }
    if (targetWsId < 0) return false;

    // 2) Localiza la ventana exacta de este proceso por PID + título.
    std::string clientsRaw = QueryHyprlandIpc("j/clients");
    if (clientsRaw.empty()) return false;
    auto cj = nlohmann::json::parse(clientsRaw, nullptr, false);
    if (!cj.is_array()) return false;

    const int myPid = static_cast<int>(::getpid());
    std::string addr;
    int currentMonId = -1;
    int currentWsId  = -1;
    for (const auto& c : cj) {
        if (!c.is_object()) continue;
        if (c.value("pid", -1) != myPid) continue;
        std::string title     = c.value("title", "");
        std::string initTitle = c.value("initialTitle", "");
        if (title == windowTitle || initTitle == windowTitle) {
            addr = c.value("address", "");
            currentMonId = c.value("monitor", -1);
            if (c.contains("workspace") && c["workspace"].is_object()) {
                currentWsId = c["workspace"].value("id", -1);
            }
            break;
        }
    }
    if (addr.empty()) return false;

    // Ya está en el monitor/workspace elegido: nada que mover.
    if (targetMonId >= 0 && currentMonId == targetMonId && currentWsId == targetWsId) {
        return true;
    }

    // Mueve la ventana al workspace activo del monitor destino sin robar el foco del operador.
    // Hyprland >= 0.55 (config Lua): "dispatch X" equivale a hl.dispatch(X) y la sintaxis
    // clásica devuelve un error de Lua. Se prueba la nueva y, si no responde "ok", la clásica.
    const std::string ws = std::to_string(targetWsId);
    auto isOk = [](const std::string& r) {
        return r.compare(0, 2, "ok") == 0;
    };
    if (isOk(QueryHyprlandIpc("dispatch hl.dsp.window.move({ workspace = " + ws +
                              ", window = \"address:" + addr + "\", follow = false })"))) {
        return true;
    }
    return isOk(QueryHyprlandIpc("dispatch movetoworkspacesilent " + ws + ",address:" + addr));
}

#endif

int DefaultProjectionMonitorIndex(const std::vector<MonitorInfo>& monitors) {
    if (monitors.size() <= 1) return 0;
    bool anyPrimary = std::any_of(monitors.begin(), monitors.end(),
        [](const MonitorInfo& m) { return m.isPrimary; });
    if (anyPrimary) {
        // Prioriza siempre el monitor secundario (primero que no sea el primario).
        for (size_t i = 0; i < monitors.size(); ++i) {
            if (!monitors[i].isPrimary) return static_cast<int>(i);
        }
    }
    // Si todos marcan primario o ninguno lo hace, el índice 0 es el principal y 1 el secundario.
    return 1;
}

int DefaultStageMonitorIndex(const std::vector<MonitorInfo>& monitors, int audienceMonitorIdx) {
    if (monitors.size() <= 1) return 0;
    // Con 3+ pantallas, prioriza una pantalla dedicada (ni principal ni la de Público).
    for (size_t i = 0; i < monitors.size(); ++i) {
        int idx = static_cast<int>(i);
        if (!monitors[i].isPrimary && idx != audienceMonitorIdx) return idx;
    }
    // Con 2 pantallas, elige la que NO está usando Público para no tapar la proyección.
    for (size_t i = 0; i < monitors.size(); ++i) {
        int idx = static_cast<int>(i);
        if (idx != audienceMonitorIdx) return idx;
    }
    return 0;
}

std::string FormatMonitorDetail(const MonitorInfo& m) {
    std::string out;
    std::string conn = CleanDisplayDeviceName(m.name);
    if (!conn.empty()) {
        out = conn;
        if (!m.friendlyName.empty() && m.friendlyName != conn) {
            std::string shortModel = m.friendlyName;
            if (shortModel.size() > 18) {
                size_t cut = 17;
                while (cut > 0 && (static_cast<unsigned char>(shortModel[cut]) & 0xC0) == 0x80) {
                    --cut;
                }
                shortModel = shortModel.substr(0, cut) + "…";
            }
            out += " (" + shortModel + ")";
        }
    } else if (!m.friendlyName.empty()) {
        out = m.friendlyName;
    }
    if (m.width > 0 && m.height > 0) {
        if (!out.empty()) out += " • ";
        out += std::to_string(m.width) + "×" + std::to_string(m.height);
    }
    return out;
}

} // namespace ProyecThor::SlintUI
