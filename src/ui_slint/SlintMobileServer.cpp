#include "UiStrings.h"   // Tr()
#include "SlintMobileServer.h"

#include "qrcodegen.hpp"
#include "stb_image_write.h"
#include <httplib.h>
#include <nlohmann/json.hpp>

#include <chrono>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <memory>
#include <random>
#include <sstream>
#include <vector>

#ifdef _WIN32
#include <winsock2.h>
#include <ws2tcpip.h>
#else
#include <arpa/inet.h>
#include <ifaddrs.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <unistd.h>
#endif

namespace fs = std::filesystem;

namespace ProyecThor::SlintUI {

slint::Image GenerateQrImage(const std::string& text, int scale, int border) {
    using qrcodegen::QrCode;
    if (text.empty()) return {};

    QrCode qr = QrCode::encodeText(text.c_str(), QrCode::Ecc::MEDIUM);
    int size = qr.getSize();
    int totalModules = size + border * 2;
    int pxSize = totalModules * scale;

    slint::SharedPixelBuffer<slint::Rgba8Pixel> buf(
        static_cast<uint32_t>(pxSize), static_cast<uint32_t>(pxSize));
    auto* pixels = buf.begin();

    for (int y = 0; y < pxSize; ++y) {
        int my = (y / scale) - border;
        for (int x = 0; x < pxSize; ++x) {
            int mx = (x / scale) - border;
            bool dark = (mx >= 0 && mx < size && my >= 0 && my < size) && qr.getModule(mx, my);
            uint8_t c = dark ? 14 : 250;
            pixels[y * pxSize + x] = { c, c, c, 255 };
        }
    }
    return slint::Image(buf);
}

bool SaveQrPng(const std::string& text, const std::string& outPath, int scale, int border) {
    using qrcodegen::QrCode;
    if (text.empty()) return false;

    try {
        QrCode qr   = QrCode::encodeText(text.c_str(), QrCode::Ecc::MEDIUM);
        int    size = qr.getSize();
        int    dim  = (size + border * 2) * scale;

        std::vector<unsigned char> img(static_cast<size_t>(dim) * dim * 3, 255);
        for (int y = 0; y < size; ++y) {
            for (int x = 0; x < size; ++x) {
                if (!qr.getModule(x, y)) continue;
                int px0 = (x + border) * scale;
                int py0 = (y + border) * scale;
                for (int dy = 0; dy < scale; ++dy) {
                    for (int dx = 0; dx < scale; ++dx) {
                        size_t idx = (static_cast<size_t>(py0 + dy) * dim + (px0 + dx)) * 3;
                        img[idx + 0] = 14;
                        img[idx + 1] = 14;
                        img[idx + 2] = 14;
                    }
                }
            }
        }

        fs::path p(outPath);
        std::error_code ec;
        fs::create_directories(p.parent_path(), ec);
        return stbi_write_png(outPath.c_str(), dim, dim, 3, img.data(), dim * 3) != 0;
    } catch (...) {
        return false;
    }
}

std::string DetectLanIPv4() {
#ifdef _WIN32
    char host[256] = {};
    if (gethostname(host, sizeof(host)) == 0) {
        addrinfo hints{}, *res = nullptr;
        hints.ai_family = AF_INET;
        if (getaddrinfo(host, nullptr, &hints, &res) == 0 && res) {
            for (addrinfo* p = res; p; p = p->ai_next) {
                auto* sin = reinterpret_cast<sockaddr_in*>(p->ai_addr);
                char ip[INET_ADDRSTRLEN] = {};
                inet_ntop(AF_INET, &sin->sin_addr, ip, sizeof(ip));
                if (std::strncmp(ip, "127.", 4) != 0) {
                    freeaddrinfo(res);
                    return ip;
                }
            }
            freeaddrinfo(res);
        }
    }
    return "127.0.0.1";
#else
    ifaddrs* ifaddr = nullptr;
    std::string fallback = "127.0.0.1";
    if (getifaddrs(&ifaddr) == 0 && ifaddr) {
        for (ifaddrs* ifa = ifaddr; ifa != nullptr; ifa = ifa->ifa_next) {
            if (!ifa->ifa_addr || ifa->ifa_addr->sa_family != AF_INET) continue;
            auto* sin = reinterpret_cast<sockaddr_in*>(ifa->ifa_addr);
            char ip[INET_ADDRSTRLEN] = {};
            inet_ntop(AF_INET, &sin->sin_addr, ip, sizeof(ip));
            if (std::strncmp(ip, "127.", 4) == 0) continue;
            if (std::strncmp(ip, "192.168.", 8) == 0 || std::strncmp(ip, "10.", 3) == 0) {
                freeifaddrs(ifaddr);
                return ip;
            }
            fallback = ip;
        }
        freeifaddrs(ifaddr);
    }
    return fallback;
#endif
}

namespace {
std::string RandomString(const char* alphabet, int alphabetSize, int length) {
    std::random_device rd;
    std::uniform_int_distribution<int> dist(0, alphabetSize - 1);
    std::string out;
    for (int i = 0; i < length; ++i) out += alphabet[dist(rd)];
    return out;
}
std::string RandomHex(int length)   { return RandomString("0123456789abcdef", 16, length); }
std::string RandomDigits(int length){ return RandomString("0123456789", 10, length); }

// Comparación en tiempo constante: no filtra por timing dónde difieren.
bool ConstantTimeEquals(const std::string& a, const std::string& b) {
    const size_t n = a.size() > b.size() ? a.size() : b.size();
    unsigned diff = static_cast<unsigned>(a.size() ^ b.size());
    for (size_t i = 0; i < n; ++i) {
        const unsigned ca = i < a.size() ? static_cast<unsigned char>(a[i]) : 0u;
        const unsigned cb = i < b.size() ? static_cast<unsigned char>(b[i]) : 0u;
        diff |= ca ^ cb;
    }
    return diff == 0;
}

std::string HostName() {
    char host[256] = {};
    return gethostname(host, sizeof(host) - 1) == 0 && host[0] ? std::string(host) : std::string("ProyecThor");
}

void SendJson(httplib::Response& res, int status, const nlohmann::json& j) {
    res.status = status;
    res.set_content(j.dump(-1, ' ', false, nlohmann::json::error_handler_t::replace), "application/json");
}
} // namespace

SlintMobileServer::SlintMobileServer() = default;

SlintMobileServer::~SlintMobileServer() {
    Stop();
}

void SlintMobileServer::SetCallbacks(Callbacks cb) {
    std::lock_guard<std::mutex> lk(m_Mutex);
    m_Callbacks = std::move(cb);
}

void SlintMobileServer::SetPairedPhones(std::vector<PairedPhone> phones) {
    std::lock_guard<std::mutex> lk(m_Mutex);
    m_Phones = std::move(phones);
}

std::vector<PairedPhone> SlintMobileServer::GetPairedPhones() const {
    std::lock_guard<std::mutex> lk(m_Mutex);
    return m_Phones;
}

void SlintMobileServer::ForgetPairedPhones() {
    std::lock_guard<std::mutex> lk(m_Mutex);
    m_Phones.clear();
}

void SlintMobileServer::CancelPairing() {
    std::lock_guard<std::mutex> lk(m_Mutex);
    m_Pending = {};
}

bool SlintMobileServer::Authorized(const httplib::Request& req) const {
    const std::string token = req.get_header_value("X-Sync-Token");
    if (token.empty()) return false;
    std::lock_guard<std::mutex> lk(m_Mutex);
    bool found = false;
    for (const auto& p : m_Phones) found |= ConstantTimeEquals(token, p.token);
    return found;
}

std::string SlintMobileServer::GetLastError() const {
    std::lock_guard<std::mutex> lk(m_Mutex);
    return m_LastError;
}

bool SlintMobileServer::Start(int port) {
    std::lock_guard<std::mutex> life(m_LifecycleMutex);
    // Idempotente: ya en marcha (hilo vivo) -> nada que hacer.
    if (m_Running.load() && m_HttpThread.joinable() && !m_HttpDone.load()) return true;
    StopLocked(); // limpia restos de un hilo que terminó solo (listen falló) antes de reasignar

    auto svr = std::make_unique<httplib::Server>();
    // Límites: los endpoints no reciben cuerpos grandes; evita leer ~100 MB antes de autenticar.
    svr->set_payload_max_length(64 * 1024);
    svr->set_read_timeout(5, 0);
    svr->set_write_timeout(5, 0);
    svr->set_idle_interval(0, 100000);
    svr->set_keep_alive_max_count(20);
    SetupRoutes(*svr);

    // Bind síncrono: así Start devuelve el resultado real (puerto ocupado -> false).
    if (!svr->bind_to_port("0.0.0.0", port)) {
        std::lock_guard<std::mutex> lk(m_Mutex);
        m_LastError = Tr("No se pudo abrir el puerto ") + std::to_string(port) + Tr(" (¿ocupado?)");
        return false;
    }
    {
        std::lock_guard<std::mutex> lk(m_Mutex);
        m_LastError.clear();
    }
    m_Port    = port;
    m_Server  = std::move(svr);
    m_HttpDone.store(false);
    m_Running.store(true);

    m_HttpThread      = std::thread(&SlintMobileServer::HttpThreadFunc, this);
    m_DiscoveryThread = std::thread(&SlintMobileServer::DiscoveryThreadFunc, this);
    return true;
}

void SlintMobileServer::Stop() {
    std::lock_guard<std::mutex> life(m_LifecycleMutex);
    StopLocked();
}

void SlintMobileServer::StopLocked() {
    m_Running.store(false); // el hilo de descubrimiento sale por esta señal
    // stop() solo surte efecto cuando listen ya está activo; reintentamos hasta que el
    // hilo termine para no perder la carrera "Stop antes de listen".
    if (m_Server) {
        while (m_HttpThread.joinable() && !m_HttpDone.load()) {
            m_Server->stop();
            std::this_thread::sleep_for(std::chrono::milliseconds(5));
        }
    }
    // Siempre join si es joinable (aunque el hilo haya acabado solo): evita std::terminate.
    if (m_HttpThread.joinable())      m_HttpThread.join();
    if (m_DiscoveryThread.joinable()) m_DiscoveryThread.join();
    m_Server.reset();
}

void SlintMobileServer::HttpThreadFunc() {
    try {
        if (m_Server) m_Server->listen_after_bind();
    } catch (...) {
    }
    m_Running.store(false);
    m_HttpDone.store(true);
}

void SlintMobileServer::SetupRoutes(httplib::Server& svr) {
    svr.Post("/pair/request", [this](const httplib::Request& req, httplib::Response& res) {
        std::string device = req.get_param_value("name").substr(0, 40);
        if (device.empty()) device = "Celular";
        const auto now = std::chrono::steady_clock::now();
        std::string id, pin;
        std::function<void(std::string, std::string, int)> started;
        {
            std::lock_guard<std::mutex> lk(m_Mutex);
            // Máximo 5 solicitudes por minuto e IP: cada una abre una ventana en el PC.
            if (m_Requests.size() > 256) m_Requests.clear();
            auto& r = m_Requests[req.remote_addr];
            if (now - r.second > std::chrono::seconds(60)) r = {0, now};
            if (++r.first > 5) return SendJson(res, 429, {{"error", Tr("Demasiados intentos, espera un minuto")}});
            if (!m_Pending.id.empty() && now < m_Pending.expires && m_Pending.ip != req.remote_addr)
                return SendJson(res, 409, {{"error", Tr("El PC está emparejando otro celular")}});
            m_Pending = {RandomHex(16), RandomDigits(6), req.remote_addr, device, 0,
                         now + std::chrono::seconds(kPinSeconds)};
            id = m_Pending.id;
            pin = m_Pending.pin;
            started = m_Callbacks.onPairingStarted;
        }
        if (started) started(pin, device, kPinSeconds);
        SendJson(res, 200, {{"id", id}, {"expiresIn", kPinSeconds}});
    });

    svr.Post("/pair/confirm", [this](const httplib::Request& req, httplib::Response& res) {
        std::function<void(bool, std::string)> ended;
        std::string device, token;
        int left = 0;
        {
            std::lock_guard<std::mutex> lk(m_Mutex);
            if (m_Pending.id.empty() || req.get_param_value("id") != m_Pending.id ||
                std::chrono::steady_clock::now() >= m_Pending.expires)
                return SendJson(res, 410, {{"error", Tr("El PIN caducó, vuelve a intentarlo")}});
            device = m_Pending.device;
            ended = m_Callbacks.onPairingEnded;
            if (ConstantTimeEquals(req.get_param_value("pin"), m_Pending.pin)) {
                token = RandomHex(48);
                if (m_Phones.size() >= kMaxPhones) m_Phones.erase(m_Phones.begin());
                m_Phones.push_back({token, device});
                m_Pending = {};
            } else {
                left = kPinAttempts - ++m_Pending.attempts;
                if (left <= 0) m_Pending = {};
            }
        }
        if (token.empty()) {
            if (left <= 0 && ended) ended(false, device);
            return SendJson(res, 401, {{"error", "PIN incorrecto"}, {"attemptsLeft", left}});
        }
        if (ended) ended(true, device);
        SendJson(res, 200, {{"token", token}, {"name", HostName()}});
    });

    svr.Get("/sync/hello", [this](const httplib::Request& req, httplib::Response& res) {
        if (!Authorized(req)) return SendJson(res, 401, {{"error", Tr("Celular no emparejado")}});
        SendJson(res, 200, {{"app", "ProyecThor"}, {"status", "ok"}, {"name", HostName()}});
    });

    auto api = [this](const httplib::Request& req, httplib::Response& res) {
        if (!Authorized(req)) return SendJson(res, 401, {{"error", Tr("Celular no emparejado")}});
        std::function<ApiReply(std::string, std::string, ApiParams)> fn;
        { std::lock_guard<std::mutex> lk(m_Mutex); fn = m_Callbacks.onApi; }
        if (!fn) return SendJson(res, 503, {{"error", Tr("No disponible")}});
        ApiParams params;
        for (const auto& [k, v] : req.params) params[k] = v;
        const ApiReply reply = fn(req.method, req.matches[1].str(), std::move(params));
        res.status = reply.status;
        res.set_content(reply.body, "application/json");
    };
    svr.Get(R"(/remote/(.+))", api);
    svr.Post(R"(/remote/(.+))", api);
}

void SlintMobileServer::DiscoveryThreadFunc() {
    // En Windows httplib ya inicializa Winsock al cargar.
    const auto sock = socket(AF_INET, SOCK_DGRAM, 0);
#ifdef _WIN32
    if (sock == INVALID_SOCKET) return;
    const DWORD timeout = 300;
#else
    if (sock < 0) return;
    const timeval timeout{0, 300000};
#endif
    const int reuse = 1;
    setsockopt(sock, SOL_SOCKET, SO_REUSEADDR, reinterpret_cast<const char*>(&reuse), sizeof(reuse));
    setsockopt(sock, SOL_SOCKET, SO_RCVTIMEO, reinterpret_cast<const char*>(&timeout), sizeof(timeout));

    sockaddr_in addr{};
    addr.sin_family = AF_INET;
    addr.sin_port = htons(47990);
    addr.sin_addr.s_addr = htonl(INADDR_ANY);

    if (bind(sock, reinterpret_cast<sockaddr*>(&addr), sizeof(addr)) == 0) {
        const std::string reply = nlohmann::json{{"app", "ProyecThor"}, {"port", m_Port}, {"name", HostName()}}
                                      .dump(-1, ' ', false, nlohmann::json::error_handler_t::replace);
        char buf[256];
        while (m_Running.load()) {
            sockaddr_in from{};
            socklen_t fromLen = sizeof(from);
            const auto n = recvfrom(sock, buf, sizeof(buf) - 1, 0, reinterpret_cast<sockaddr*>(&from), &fromLen);
            if (n <= 0) continue;
            buf[n] = '\0';
            if (std::strcmp(buf, "PROYECTHOR_SYNC_DISCOVER_V1") != 0) continue;
            sendto(sock, reply.data(), static_cast<int>(reply.size()), 0,
                   reinterpret_cast<sockaddr*>(&from), fromLen);
        }
    }
#ifdef _WIN32
    closesocket(sock);
#else
    close(sock);
#endif
}

} // namespace ProyecThor::SlintUI
