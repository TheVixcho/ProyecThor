#pragma once
// Codifica a PNG (sin pérdida) en un hilo aparte: a 1080p cuesta decenas de ms y no puede ir en el de UI.
// Por cada clave solo importa el último trabajo pendiente.
#include "stb_image_write.h"

#include <condition_variable>
#include <cstdint>
#include <functional>
#include <map>
#include <mutex>
#include <thread>
#include <vector>

namespace ProyecThor::Core {

class PngEncodeWorker {
public:
    using Done = std::function<void(std::vector<uint8_t> png)>;

    PngEncodeWorker() : thread_([this] { Run(); }) {}
    ~PngEncodeWorker() {
        { std::lock_guard<std::mutex> lk(mutex_); quit_ = true; }
        wake_.notify_one();
        thread_.join();
    }

    void Submit(int key, std::vector<uint8_t> rgb, int w, int h, Done done) {
        { std::lock_guard<std::mutex> lk(mutex_); jobs_[key] = Job{ std::move(rgb), w, h, std::move(done) }; }
        wake_.notify_one();
    }

private:
    struct Job { std::vector<uint8_t> rgb; int w = 0, h = 0; Done done; };

    void Run() {
        for (;;) {
            Job job;
            {
                std::unique_lock<std::mutex> lk(mutex_);
                wake_.wait(lk, [this] { return quit_ || !jobs_.empty(); });
                if (quit_) return;
                job = std::move(jobs_.begin()->second);
                jobs_.erase(jobs_.begin());
            }
            std::vector<uint8_t> png;
            stbi_write_png_to_func(
                [](void* ctx, void* data, int size) {
                    auto* out = static_cast<std::vector<uint8_t>*>(ctx);
                    const auto* bytes = static_cast<const uint8_t*>(data);
                    out->insert(out->end(), bytes, bytes + size);
                },
                &png, job.w, job.h, 3, job.rgb.data(), job.w * 3);
            if (job.done) job.done(std::move(png));
        }
    }

    std::mutex              mutex_;
    std::condition_variable wake_;
    std::map<int, Job>      jobs_;
    bool                    quit_ = false;
    std::thread             thread_;   // el último: arranca con todo lo demás ya construido
};

} // namespace ProyecThor::Core
