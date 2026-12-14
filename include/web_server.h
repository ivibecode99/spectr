#pragma once
#include <Arduino.h>

// WebUI + REST/WebSocket API. Serves the modular frontend from LittleFS
// (data/ directory, flashed as a separate filesystem image — see
// scripts/post_build.py and the GitHub Actions workflow) and exposes every
// backend capability over JSON so the SPA never needs a page reload.
namespace web_server {

void begin();
void loop();                 // services WebSocket cleanup, periodic pushes
void broadcastDashboard();   // push live counters to connected WS clients
void broadcastEvent(const String& eventJson);

} // namespace web_server
