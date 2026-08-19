#pragma once
namespace HttpClient {
    void fetchSysStats();
    void fetchMediaInfo();
    void fetchDockerStatus();
    void fetchNetStats();
    // Generic POST for macros
    bool postMacro(const char* endpoint);
}
