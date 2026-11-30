#include "benchmark.hpp"

#include <SDL3/SDL.h>

#include <algorithm>

Benchmark::Result Benchmark::recordFrame(Clock::time_point presentationTime, int viewportWidth, int viewportHeight,
    double skinningMs, const char* skinningPath)
{
    using namespace std::chrono_literals;
    if (viewportWidth_ == 0)
    {
        viewportWidth_ = viewportWidth;
        viewportHeight_ = viewportHeight;
        warmupStart_ = presentationTime;
        SDL_Log("Benchmark: viewport %d x %d px; aquecimento de 5 s", viewportWidth_, viewportHeight_);
        return Result::Running;
    }
    if (viewportWidth != viewportWidth_ || viewportHeight != viewportHeight_)
    {
        SDL_LogError(SDL_LOG_CATEGORY_APPLICATION, "Benchmark interrompido: a resolução da viewport mudou");
        return Result::Failed;
    }

    if (!sampling_)
    {
        if (presentationTime - warmupStart_ >= 5s)
        {
            sampleStart_ = previousFrame_ = presentationTime;
            sampling_ = true;
            SDL_Log("Benchmark: amostragem de 30 s");
        }
        return Result::Running;
    }

    // Mede de uma apresentação à seguinte, incluindo toda a sequência do frame.
    frameTimesMs_.push_back(
        std::chrono::duration<double, std::milli>(presentationTime - previousFrame_).count());
    totalSkinningMs_ += skinningMs;
    previousFrame_ = presentationTime;
    const auto sampleLength = presentationTime - sampleStart_;
    if (sampleLength < 30s)
    {
        return Result::Running;
    }

    const std::size_t frameCount = frameTimesMs_.size();
    const std::size_t p95Index = (frameCount * 95 + 99) / 100 - 1;
    const auto p95 = frameTimesMs_.begin() + p95Index;
    std::nth_element(frameTimesMs_.begin(), p95, frameTimesMs_.end());
    const double sampleSeconds = std::chrono::duration<double>(sampleLength).count();
    const double averageFps = static_cast<double>(frameCount) / sampleSeconds;
    SDL_Log("Benchmark: viewport %d x %d px | VSync desligado | %.3f s | %zu frames | FPS médio %.2f | p95 %.2f ms",
        viewportWidth_, viewportHeight_, sampleSeconds, frameCount, averageFps, *p95);
    if (skinningPath)
    {
        SDL_Log("Skinning %s: %.4f ms médios por frame (CPU, sem upload)",
            skinningPath, totalSkinningMs_ / static_cast<double>(frameCount));
    }
    if (averageFps <= 60.0)
    {
        SDL_LogError(SDL_LOG_CATEGORY_APPLICATION, "Meta do marco: acima de 60 FPS médios");
        return Result::Failed;
    }
    return Result::Passed;
}
