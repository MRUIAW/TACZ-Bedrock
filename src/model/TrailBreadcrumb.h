#pragma once

#include <array>
#include <cstdint>

namespace tacz::model::trailbreadcrumb {
inline constexpr unsigned Maximum=12;
enum class Phase : unsigned { Capture, Observed };
// Process lifetime, never reset on world/reload. Independent bounded route and
// pre-identification capture samples cannot spend the twelve submission slots.
class Window {
    struct Request { uint32_t token=0; unsigned phases=0; };
    std::array<Request,Maximum> requests{};
    unsigned routes=0,submissions=0,attempts=0;
    static unsigned take(unsigned& count) { return count<Maximum ? ++count : 0; }
public:
    unsigned route() { return take(routes); }
    unsigned submit() { return take(submissions); }
    unsigned captureAttempt() { return take(attempts); }
    void bind(unsigned sample,uint32_t token) {
        if (sample && sample<=submissions && token) requests[sample-1].token=token;
    }
    unsigned claim(uint32_t token,Phase phase) {
        if (!token) return 0;
        auto mask=1u<<unsigned(phase);
        for (unsigned i=0;i<submissions;++i) if (requests[i].token==token) {
            if (requests[i].phases&mask) return 0;
            requests[i].phases|=mask; return i+1;
        }
        return 0;
    }
};
} // namespace tacz::model::trailbreadcrumb
