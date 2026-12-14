#include "event_manager.h"

EventManager g_events;

void EventManager::begin() {
    head_ = 0;
    count_ = 0;
    nextId_ = 1;
}

uint32_t EventManager::add(EventSeverity sev, RadioType radio, const char* summary, const char* detail) {
    SecurityEvent& e = buf_[head_];
    e.id = nextId_++;
    e.t = millis();
    e.sev = sev;
    e.radio = radio;
    strncpy(e.summary, summary, sizeof(e.summary) - 1);
    e.summary[sizeof(e.summary) - 1] = 0;
    strncpy(e.detail, detail, sizeof(e.detail) - 1);
    e.detail[sizeof(e.detail) - 1] = 0;

    head_ = (head_ + 1) % MAX_EVENTS;
    if (count_ < MAX_EVENTS) count_++;
    return e.id;
}

size_t EventManager::getRecent(SecurityEvent* out, size_t max, size_t offset) const {
    size_t n = 0;
    if (offset >= count_) return 0;
    size_t avail = count_ - offset;
    size_t take = min(max, avail);
    // head_ points to the next-write slot, i.e. one past the newest entry.
    for (size_t i = 0; i < take; i++) {
        size_t idx = (head_ + MAX_EVENTS - 1 - offset - i) % MAX_EVENTS;
        out[n++] = buf_[idx];
    }
    return n;
}

static const char* sevStr(EventSeverity s) {
    switch (s) {
        case EventSeverity::INFO: return "info";
        case EventSeverity::NOTICE: return "notice";
        case EventSeverity::WARNING: return "warning";
        case EventSeverity::ALERT: return "alert";
    }
    return "info";
}

String EventManager::toJson(size_t max) const {
    String out = "[";
    SecurityEvent tmp[64];
    size_t n = getRecent(tmp, min(max, (size_t)64));
    for (size_t i = 0; i < n; i++) {
        if (i) out += ",";
        out += "{\"id\":" + String(tmp[i].id);
        out += ",\"t\":" + String(tmp[i].t);
        out += ",\"sev\":\"" + String(sevStr(tmp[i].sev)) + "\"";
        out += ",\"radio\":\"" + String(tmp[i].radio == RadioType::RADIO_WIFI ? "wifi" : "ble") + "\"";
        out += ",\"summary\":\"" + String(tmp[i].summary) + "\"";
        out += ",\"detail\":\"" + String(tmp[i].detail) + "\"}";
    }
    out += "]";
    return out;
}

String EventManager::toCsv() const {
    String out = "id,millis,severity,radio,summary,detail\n";
    SecurityEvent tmp[MAX_EVENTS];
    size_t n = getRecent(tmp, MAX_EVENTS);
    for (size_t i = 0; i < n; i++) {
        out += String(tmp[i].id) + "," + String(tmp[i].t) + "," + sevStr(tmp[i].sev) + ",";
        out += (tmp[i].radio == RadioType::RADIO_WIFI ? "wifi" : "ble");
        out += ",\"" + String(tmp[i].summary) + "\",\"" + String(tmp[i].detail) + "\"\n";
    }
    return out;
}

void EventManager::clear() {
    head_ = 0;
    count_ = 0;
}
