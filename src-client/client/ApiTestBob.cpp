#include "client/ApiTestBob.h"

#include <atomic>
#include <cstdint>
#include <memory>
#include <mutex>
#include <string_view>
#include <utility>

#include "ll/api/event/EventBus.h"

#include "server/ApiTest.h"
#include "tacz/api/event/client/RenderItemInHandBobEvent.h"
#include "tacz/api/event/client/RenderLevelBobEvent.h"

namespace tacz::client::apitest {
namespace {

using api::event::client::RenderItemInHandBobEvent;
using api::event::client::RenderLevelBobEvent;
using HandBobView = RenderItemInHandBobEvent::BobView;

struct BobMonitor {
    std::atomic<bool>          cancel;
    std::atomic<std::uint64_t> count{0};

    explicit BobMonitor(bool cancelInitially) : cancel(cancelInitially) {}
};

std::mutex                  monitorMutex;
std::shared_ptr<BobMonitor> monitor;
ll::event::ListenerPtr      monitorListener;

template <class Event>
void checkRegistration(server::apitest::Report& r, std::string_view name, Event* sample = nullptr) {
    auto& bus = ll::event::EventBus::getInstance();
    bool const registered = bus.hasEvent(ll::event::getEventId<Event>);
    r.check(fmt::format("{} event ID", name), registered);
    if (!registered) return;

    auto listener = bus.emplaceListener<Event>(
        [sample](Event& event) {
            if (&event == sample) event.setCanceled(true);
        },
        ll::event::EventPriority::Highest
    );
    bool const added = listener && bus.hasListener<Event>(listener);
    if (sample && added) bus.publish(*sample);

    bool const removed = listener && bus.removeListener<Event>(listener) && !bus.hasListener<Event>(listener);
    r.check(fmt::format("{} listener add/remove", name), added && removed);
}

} // namespace

void bobChecks(server::apitest::Report& r) {
    checkRegistration<HandBobView>(r, "RenderItemInHandBobEvent::BobView");
    checkRegistration<RenderItemInHandBobEvent::BobHurt>(r, "RenderItemInHandBobEvent::BobHurt");
    checkRegistration<RenderLevelBobEvent::BobHurt>(r, "RenderLevelBobEvent::BobHurt");

    // Use the world event for the manual publish so it never contributes to the hand event count.
    RenderLevelBobEvent::BobView sample;
    bool const initiallyClear = !sample.isCancelled() && !sample.isCanceled();
    checkRegistration(r, "RenderLevelBobEvent::BobView", &sample);
    bool const cancelled = sample.isCancelled() && sample.isCanceled();
    sample.setCanceled(false);
    r.check("BobView cancellation aliases", initiallyClear && cancelled && !sample.isCancelled() && !sample.isCanceled());
    r.info(bobStatus());
}

void setCancelHandBobView(bool cancel) {
    std::lock_guard lock(monitorMutex);
    if (monitor) {
        monitor->cancel.store(cancel, std::memory_order_relaxed);
        return;
    }

    auto state = std::make_shared<BobMonitor>(cancel);
    monitorListener = ll::event::EventBus::getInstance().emplaceListener<HandBobView>(
        [state](HandBobView& event) {
            state->count.fetch_add(1, std::memory_order_relaxed);
            if (state->cancel.load(std::memory_order_relaxed)) event.cancel();
        },
        ll::event::EventPriority::Lowest
    );
    if (monitorListener) monitor = std::move(state);
}

std::string bobStatus() {
    std::lock_guard lock(monitorMutex);
    if (!monitor) return "Hand BobView monitor inactive, render events=0";

    return fmt::format(
        "Hand BobView cancel={}, render events={}",
        monitor->cancel.load(std::memory_order_relaxed) ? "on" : "off",
        monitor->count.load(std::memory_order_relaxed)
    );
}

void disableBobTest() {
    std::lock_guard lock(monitorMutex);
    if (!monitorListener) return;

    monitor->cancel.store(false, std::memory_order_relaxed);
    ll::event::EventBus::getInstance().removeListener<HandBobView>(monitorListener);
    monitorListener.reset();
    monitor.reset();
}

} // namespace tacz::client::apitest
