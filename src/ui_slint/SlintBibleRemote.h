#pragma once

#include <atomic>
#include <functional>
#include <mutex>
#include <string>
#include <thread>

namespace httplib { class Server; }

namespace ProyecThor::SlintUI {

// Control remoto web (LAN) solo para la Biblia: pensado para el navegador del celular.
// Sirve una página móvil en "/" y una API JSON en "/api/<acción>" protegida por PIN.
// Las acciones se ejecutan en el hilo de UI (invoke_from_event_loop) con timeout, así
// el hilo HTTP nunca toca el estado de la app ni puede bloquear la UI.
class SlintBibleRemote {
public:
    // Se ejecuta en el hilo de UI. args = JSON con los parámetros. Devuelve JSON.
    using Handler = std::function<std::string(const std::string& action, const std::string& argsJson)>;

    SlintBibleRemote() = default;
    ~SlintBibleRemote();

    void SetHandler(Handler h);
    void SetPinProvider(std::function<std::string()> fn);

    bool Start(int port = 8091);
    void Stop();

    bool        IsRunning()  const { return m_Running.load(); }
    int         GetPort()    const { return m_Port; }
    std::string GetBaseURL() const { return m_BaseURL; }

private:
    void HttpThreadFunc(int port);
    void SetupRoutes(httplib::Server& svr);
    void StopLocked();
    std::string RunOnUiThread(const std::string& action, const std::string& argsJson, bool& ok);

    std::atomic<bool> m_Running{false};
    int               m_Port = 8091;
    std::string       m_BaseURL;

    std::mutex                    m_LifecycleMutex; // serializa Start/Stop
    std::atomic<bool>             m_HttpDone{true};
    mutable std::mutex            m_Mutex;
    Handler                       m_Handler;
    std::function<std::string()>  m_PinFn;

    std::thread m_HttpThread;
    void*       m_ServerPtr = nullptr; // httplib::Server*
};

} // namespace ProyecThor::SlintUI
