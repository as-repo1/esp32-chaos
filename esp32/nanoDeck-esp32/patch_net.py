import sys

with open('src/net/network_manager.cpp', 'r') as f:
    content = f.read()

cfg_get_target = '            doc["pomBreak"]      = g_cfg.pomBreakMin;'
cfg_get_repl = '''            doc["pomBreak"]      = g_cfg.pomBreakMin;
            doc["appMask"]       = g_cfg.appVisibleMask;'''

if cfg_get_target in content:
    content = content.replace(cfg_get_target, cfg_get_repl)

cfg_post_target = '            if (doc["pomBreak"].is<uint16_t>()) g_cfg.pomBreakMin = doc["pomBreak"];'
cfg_post_repl = '''            if (doc["pomBreak"].is<uint16_t>()) g_cfg.pomBreakMin = doc["pomBreak"];
            if (doc["appMask"].is<uint16_t>()) g_cfg.appVisibleMask = doc["appMask"];'''

if cfg_post_target in content:
    content = content.replace(cfg_post_target, cfg_post_repl)

endpoints_target = '    _server.on("/api/control", HTTP_POST, [](AsyncWebServerRequest* req){}, nullptr, onControlBody);'
endpoints_repl = '''    _server.on("/api/control", HTTP_POST, [](AsyncWebServerRequest* req){}, nullptr, onControlBody);

    // REST: GET /api/quotes
    _server.on("/api/quotes", HTTP_GET, [](AsyncWebServerRequest* req) {
        if (!SPIFFS.exists("/quotes.json")) {
            req->send(200, "text/plain", "Focus on\\nprogress,\\nnot perfection.\\n\\nDone is better\\nthan perfect.");
            return;
        }
        File f = SPIFFS.open("/quotes.json", "r");
        req->send(f, "text/plain", f.size());
    });

    // REST: POST /api/quotes
    auto onQuotesBody = [](AsyncWebServerRequest* req, uint8_t* data, size_t len, size_t index, size_t total) {
        if (index == 0) {
            req->_tempFile = SPIFFS.open("/quotes.json", "w");
        }
        if (req->_tempFile) {
            req->_tempFile.write(data, len);
        }
        if (index + len == total) {
            if (req->_tempFile) req->_tempFile.close();
            req->send(200, "text/plain", "OK");
        }
    };
    _server.on("/api/quotes", HTTP_POST, [](AsyncWebServerRequest* req){}, nullptr, onQuotesBody);

    // REST: POST /api/upload
    _server.on("/api/upload", HTTP_POST, [](AsyncWebServerRequest* req){
        req->send(200, "text/plain", "Upload OK");
    }, [](AsyncWebServerRequest* req, const String& filename, size_t index, uint8_t* data, size_t len, bool final) {
        if (!index) {
            String path = "/" + filename;
            if(!path.startsWith("/note")) path = "/note.txt"; // enforce name
            req->_tempFile = SPIFFS.open(path, "w");
        }
        if (req->_tempFile) {
            req->_tempFile.write(data, len);
        }
        if (final) {
            if (req->_tempFile) req->_tempFile.close();
        }
    });'''

if endpoints_target in content:
    content = content.replace(endpoints_target, endpoints_repl)
    with open('src/net/network_manager.cpp', 'w') as f:
        f.write(content)
    print("Patched network_manager.cpp")
else:
    print("endpoints_target not found.")
