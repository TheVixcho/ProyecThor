#pragma once

#include <atomic>
#include <chrono>
#include <functional>
#include <map>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <utility>
#include <vector>

#include <slint.h>

namespace httplib { class Server; struct Request; struct Response; }

namespace ProyecThor::SlintUI {

// Generates a crisp black-on-white QR code image for any URL or pairing URI.
slint::Image GenerateQrImage(const std::string& text, int scale = 6, int border = 2);

// Rasterizes a QR of `text` to a square PNG at `outPath`. Returns true on success.
bool SaveQrPng(const std::string& text, const std::string& outPath, int scale = 12, int border = 4);

// Detects local LAN IPv4 address (e.g. 192.168.x.x).
std::string DetectLanIPv4();

// Respuesta de la API remota (la resuelve SlintApp en el hilo de UI).
struct ApiReply { int status = 200; std::string body = "{}"; };
using ApiParams = std::map<std::string, std::string>;

// Celular emparejado: el token sustituye al PIN tras el primer emparejamiento.
struct PairedPhone { std::string token; std::string name; };

// Servidor HTTP + descubrimiento UDP para ProyecThor Mobile (8090 + UDP 47990).
// Emparejamiento: POST /pair/request muestra un PIN temporal en el PC y
// POST /pair/confirm lo cambia por un token permanente (cabecera X-Sync-Token).
class SlintMobileServer {
public:
    struct Callbacks {
        // Se llaman desde hilos del servidor, nunca desde el de UI.
        std::function<void(std::string pin, std::string device, int seconds)> onPairingStarted;
        std::function<void(bool paired, std::string device)> onPairingEnded;
        std::function<ApiReply(std::string method, std::string route, ApiParams params)> onApi;
    };

    SlintMobileServer();
    ~SlintMobileServer();

    void SetCallbacks(Callbacks cb);
    void SetPairedPhones(std::vector<PairedPhone> phones);
    std::vector<PairedPhone> GetPairedPhones() const;
    void ForgetPairedPhones();
    void CancelPairing(); // el operador cierra la isla del PIN

    // Enlaza el puerto de forma síncrona. Devuelve false (y GetLastError()) si falla.
    bool Start(int port = 8090);
    void Stop();
    std::string GetLastError() const;
    bool IsRunning() const { return m_Running.load(); }

private:
    static constexpr int kPinSeconds  = 120;
    static constexpr int kPinAttempts = 5;
    static constexpr size_t kMaxPhones = 20;

    struct Pending {
        std::string id, pin, ip, device;
        int attempts = 0;
        std::chrono::steady_clock::time_point expires;
    };

    void HttpThreadFunc();
    void DiscoveryThreadFunc();
    void SetupRoutes(httplib::Server& svr);
    void StopLocked();
    bool Authorized(const httplib::Request& req) const;

    std::atomic<bool> m_Running{false};
    int               m_Port = 8090;

    mutable std::mutex       m_Mutex;
    Callbacks                m_Callbacks;
    std::vector<PairedPhone> m_Phones;
    Pending                  m_Pending;          // id vacío = sin emparejamiento en curso
    std::map<std::string, std::pair<int, std::chrono::steady_clock::time_point>> m_Requests; // por IP

    std::mutex                       m_LifecycleMutex; // serializa Start/Stop
    std::string                      m_LastError;
    std::thread                      m_HttpThread;
    std::thread                      m_DiscoveryThread;
    std::unique_ptr<httplib::Server> m_Server;
    std::atomic<bool>                m_HttpDone{true};
};

} // namespace ProyecThor::SlintUI
