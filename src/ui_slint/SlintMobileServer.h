#pragma once

#include <atomic>
#include <chrono>
#include <functional>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <unordered_map>

#include <slint.h>

namespace httplib { class Server; struct Request; struct Response; }

namespace ProyecThor::SlintUI {

// Comparación de cadenas en tiempo constante (PIN): no filtra por timing dónde difieren.
bool ConstantTimeEquals(const std::string& a, const std::string& b);

// Limitador de intentos fallidos de PIN por IP (compartido por los servidores LAN).
// Tras kMaxFails fallos dentro de kWindow la IP queda bloqueada hasta que expira la ventana.
class PinRateLimiter {
public:
    static constexpr int kMaxFails = 5;
    static constexpr std::chrono::seconds kWindow{60};

    // true si la IP está bloqueada; retryAfterSec = segundos hasta poder reintentar.
    bool IsBlocked(const std::string& ip, int& retryAfterSec);
    void RegisterFailure(const std::string& ip);
    void RegisterSuccess(const std::string& ip);

private:
    struct Entry { int fails = 0; std::chrono::steady_clock::time_point first; };
    std::mutex                           m_Mutex;
    std::unordered_map<std::string, Entry> m_Map;
};

// Instancia única: el móvil y la Biblia comparten PIN, así que comparten intentos.
PinRateLimiter& SharedPinLimiter();

// Autoriza una petición contra el PIN esperado: 429 si la IP está bloqueada por exceso de
// fallos, 503 si no hay PIN configurado (nunca queda abierto), 401 si falta o es incorrecto.
// Rellena `res` y devuelve false cuando no se autoriza.
bool AuthorizePin(const std::string& expectedPin, const httplib::Request& req, httplib::Response& res);

// Generates a crisp black-on-white QR code image for any URL or pairing URI.
slint::Image GenerateQrImage(const std::string& text, int scale = 6, int border = 2);

// Rasterizes a QR of `text` to a square PNG at `outPath`. Returns true on success.
bool SaveQrPng(const std::string& text, const std::string& outPath, int scale = 12, int border = 4);

// Detects local LAN IPv4 address (e.g. 192.168.x.x).
std::string DetectLanIPv4();

// Lightweight HTTP + UDP Discovery server for ProyecThor Mobile (port 8090 + UDP 47990).
class SlintMobileServer {
public:
    struct RemoteCallbacks {
        std::function<void()> onNextSlide;
        std::function<void()> onPrevSlide;
        std::function<void()> onClearText;
        std::function<void()> onClearAll;
        std::function<void()> onToggleAudience;
        std::function<std::string()> getLiveStateJson;
    };

    SlintMobileServer();
    ~SlintMobileServer();

    void SetRootDir(const std::string& dir);
    void SetPairingPin(const std::string& pin);
    std::string GetPairingPin() const;
    void SetCallbacks(RemoteCallbacks cb);

    // Enlaza el puerto de forma síncrona. Devuelve false (y GetLastError()) si falla.
    // Idempotente: si ya está en marcha devuelve true.
    bool Start(int port = 8090);
    // Seguro llamarlo varias veces, antes/después de Start o desde el destructor.
    void Stop();
    std::string GetLastError() const;

    bool        IsRunning() const { return m_Running.load(); }
    int         GetPort()   const { return m_Port; }
    std::string GetBaseURL() const { return m_BaseURL; }
    std::string GetPairingURI() const;

private:
    void HttpThreadFunc();
    void DiscoveryThreadFunc();
    void SetupRoutes(httplib::Server& svr);
    void StopLocked();

    std::atomic<bool> m_Running{false};
    int               m_Port = 8090;
    std::string       m_BaseURL;

    mutable std::mutex m_Mutex;
    std::string        m_RootDir;
    std::string        m_Pin;
    RemoteCallbacks    m_Callbacks;

    std::mutex                       m_LifecycleMutex; // serializa Start/Stop
    std::string                      m_LastError;
    std::thread                      m_HttpThread;
    std::thread                      m_DiscoveryThread;
    std::unique_ptr<httplib::Server> m_Server;       // creado y enlazado en Start
    std::atomic<bool>                m_HttpDone{true}; // el hilo HTTP terminó (listen retornó)
};

} // namespace ProyecThor::SlintUI
