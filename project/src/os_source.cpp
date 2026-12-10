#include <stdexcept>
#include <utility>

#include "os_source.h"

namespace nano_edr {

namespace {

constexpr uint32_t kWaitMs = 1000;

}

OsSource::OsSource(OsHandle handle)
    : handle_(std::move(handle)) {}

void OsSource::Run(IEventHandler* handler) {
    if (auto sub = handle_.Subscribe(&OsSource::Trampoline, handler); !sub) {
        throw std::runtime_error(sub.error().Message());
    }
    if (auto start = handle_.Start(); !start) {
        throw std::runtime_error(start.error().Message());
    }
    while (true) {
        auto outcome = handle_.Wait(kWaitMs);
        if (!outcome) {
            throw std::runtime_error(outcome.error().Message());
        }
        if (*outcome == WaitOutcome::kFinished) {
            break;
        }
        handler->OnTick();
    }
}


Event OsSource::MakeEvent(const os_event* ev) {
    EventParts parts;
    parts.ts = std::to_string(ev->ts);
    if (ev->type != nullptr) {
        parts.type = ev->type;
    }
    if (ev->pid == 0) {
        parts.pid = "";
    } else {
        parts.pid = std::to_string(ev->pid);
    }
    for (std::size_t i = 0; i < ev->field_count; ++i) {
        Field f;
        f.key = ev->fields[i].key ? ev->fields[i].key : "";
        f.value = ev->fields[i].value ? ev->fields[i].value : "";
        parts.fields.push_back(f);
    }
    return Event(std::move(parts));
}


void OsSource::Trampoline(const os_event* ev, void* ctx) noexcept {
    IEventHandler* handler = static_cast<IEventHandler*>(ctx);
    try {
        Event event = MakeEvent(ev);
        handler->HandleEvent(event);
    } catch (const std::exception&) {
        handler->OnBroken();
    } catch (...) {
        handler->OnBroken();
    }
}

}  // namespace nano_edr