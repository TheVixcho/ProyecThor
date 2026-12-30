#pragma once
// Escucha el escritorio o el micrófono en un hilo propio y dice por dónde va la
// canción (ver domain/AudioFollow.h). Hoy solo Linux (parec); en el resto Start() falla.
#include "domain/AudioFollow.h"

#include <mutex>
#include <string>
#include <thread>
#include <vector>

namespace ProyecThor::Core {

class LiveListener {
public:
    LiveListener() = default;
    ~LiveListener() { Stop(); }
    LiveListener(const LiveListener&) = delete;
    LiveListener& operator=(const LiveListener&) = delete;

    // `songs` vacío + keepFrames = solo grabar la huella.
    bool Start(bool microphone, std::vector<proyecthor::core::FollowSong> songs, bool keepFrames = false);
    void Stop();
    // Dispositivo de `parec`: el micrófono, o el monitor por donde suena el reproductor.
    static std::string CaptureDevice(bool microphone);
    bool Running() const { return m_Pid > 0; }

    proyecthor::core::FollowState State() const;
    std::vector<proyecthor::core::Chroma> TakeFrames();

private:
    void Run(bool keepFrames);

    std::thread                           m_Thread;
    mutable std::mutex                    m_Mutex;
    proyecthor::core::AudioFollower       m_Follower;   // solo lo toca el hilo
    proyecthor::core::FollowState         m_State;
    std::vector<proyecthor::core::Chroma> m_Frames;
    int m_Pid = -1;
    int m_Fd  = -1;
};

} // namespace ProyecThor::Core
