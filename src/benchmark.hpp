#pragma once

#include <chrono>
#include <vector>

class Benchmark
{
public:
    using Clock = std::chrono::steady_clock;

    enum class Result
    {
        Running,
        Passed,
        Failed,
    };

    Result recordFrame(Clock::time_point presentationTime, int viewportWidth, int viewportHeight,
        double skinningMs, const char* skinningPath);

private:
    int viewportWidth_ = 0;
    int viewportHeight_ = 0;
    Clock::time_point warmupStart_{};
    Clock::time_point sampleStart_{};
    Clock::time_point previousFrame_{};
    bool sampling_ = false;
    double totalSkinningMs_ = 0.0;
    std::vector<double> frameTimesMs_;
};
