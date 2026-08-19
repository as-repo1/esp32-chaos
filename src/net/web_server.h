#pragma once
namespace WebServer {
    void begin();
    void loop();   // call periodically (WebSocket cleanup)
    void broadcastSensorData();  // push to all WS clients
}
