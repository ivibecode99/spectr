#pragma once
#include <Arduino.h>
#include "device_record.h"

// Bounded ring buffer of security/system events. Backs the Logs tab, the
// dashboard "recent detections" list, and CSV/JSON export.
class EventManager {
public:
    void begin();
    uint32_t add(EventSeverity sev, RadioType radio, const char* summary, const char* detail = "");

    // Returns up to `max` most-recent events (newest first) starting at
    // `offset` events back from the head. Used by the paginated API.
    size_t getRecent(SecurityEvent* out, size_t max, size_t offset = 0) const;
    size_t count() const { return count_; }
    size_t totalEverLogged() const { return nextId_ - 1; }

    String toJson(size_t max = 50) const;
    String toCsv() const;

    void clear();

private:
    SecurityEvent buf_[MAX_EVENTS];
    size_t head_ = 0;     // next write index
    size_t count_ = 0;
    uint32_t nextId_ = 1;
};

extern EventManager g_events;
