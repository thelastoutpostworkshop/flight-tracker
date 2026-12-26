#pragma once

class WebServer;
namespace tracker::portal::ota {
bool available();
void routes(WebServer& server, const char* session);
void close();
bool advance();  // true once on a successful switch to the inactive app slot
} // namespace tracker::portal::ota
