/**
 * @file GpuTimer.hpp
 * @brief Non-nested asynchronous OpenGL GL_TIME_ELAPSED timer query ring.
 */
#pragma once

#include <array>
#include <cstddef>
#include <cstdint>

namespace horizon
{
    /// @brief Public enumeration GpuPass declared in GpuTimer.hpp.
    enum class GpuPass : std::size_t
    {
        Shadow = 0,
        Main = 1,
        Count = 2
    };

    // Non-blocking OpenGL 3.3 Core GL_TIME_ELAPSED query ring.
    // OpenGL allows only ONE active GL_TIME_ELAPSED query at a time, so Shadow and Main
    // passes are measured sequentially (never nested) and summed for total render GPU time.
    // Queries are polled exclusively via GL_QUERY_RESULT_AVAILABLE; never stalls the GPU
    // and never substitutes CPU time for GPU time.
    /// @brief Public class GpuTimerRing declared in GpuTimer.hpp.
    class GpuTimerRing
    {
    public:
        static constexpr std::size_t kRingSize = 4;

        GpuTimerRing() = default;
        ~GpuTimerRing();

        GpuTimerRing(const GpuTimerRing&) = delete;
        GpuTimerRing& operator=(const GpuTimerRing&) = delete;

        bool create();
        void destroy();
        void resetPending();

        bool isSupported() const noexcept { return supported; }
        bool isInitialized() const noexcept { return initialized; }

        // Polls completed query results without blocking.
        void pollResults();

        // Non-nested pass timing brackets.
        void beginPass(GpuPass pass);
        void endPass(GpuPass pass);

        double getPassMs(GpuPass pass) const noexcept;
        double getTotalMs() const noexcept;
        bool hasValidSample(GpuPass pass) const noexcept;
        bool hasAnyValidSample() const noexcept;

    private:
        struct PassRing
        {
            std::array<unsigned int, kRingSize> queries{};
            std::array<bool, kRingSize> pending{};
            std::size_t writeIdx = 0;
            bool active = false;
            bool hasSample = false;
            double lastMs = 0.0;
        };

        std::array<PassRing, static_cast<std::size_t>(GpuPass::Count)> rings{};
        bool initialized = false;
        bool supported = false;
        bool anyActive = false;
    };
}
