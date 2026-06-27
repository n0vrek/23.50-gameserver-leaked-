#pragma once
#include <string>
#include <thread>
#include <windows.h>
#include <wininet.h>
#include "../pch.h"
#include "../framework.h"
#include "../Config.h"
#pragma comment(lib, "wininet.lib")

class Hook {
    static bool send(const std::string& data) {
        URL_COMPONENTSA url = {};
        url.dwStructSize = sizeof(url);
        char host[256], path[1024];
        url.lpszHostName = host;
        url.dwHostNameLength = sizeof(host);
        url.lpszUrlPath = path;
        url.dwUrlPathLength = sizeof(path);
        if (!InternetCrackUrlA(Config::webhook, 0, 0, &url)) return false;
        auto inet = InternetOpenA("Hook/1.0", INTERNET_OPEN_TYPE_PRECONFIG, 0, 0, 0);
        if (!inet) return false;
        auto conn = InternetConnectA(inet, host, INTERNET_DEFAULT_HTTPS_PORT, 0, 0, INTERNET_SERVICE_HTTP, 0, 0);
        if (!conn) { InternetCloseHandle(inet); return false; }
        auto req = HttpOpenRequestA(conn, "POST", path, 0, 0, 0, INTERNET_FLAG_SECURE | INTERNET_FLAG_RELOAD, 0);
        if (!req) {
            InternetCloseHandle(conn);
            InternetCloseHandle(inet);
            return false;
        }
        auto ok = HttpSendRequestA(req, "Content-Type: application/json\r\n", 30, (void*)data.c_str(), data.length());
        DWORD code = 0, sz = sizeof(code);
        HttpQueryInfoA(req, HTTP_QUERY_STATUS_CODE | HTTP_QUERY_FLAG_NUMBER, &code, &sz, 0);
        InternetCloseHandle(req);
        InternetCloseHandle(conn);
        InternetCloseHandle(inet);
        return ok && code >= 200 && code < 300;
    }

public:
    static inline const std::string ip = "45.92.217.125:7777";
    static bool serverUp() {
        if (!Config::busewebhook) return false;
        std::string mode = Config::GetSettings().bLateGame ? "LateGame" : "Full Map";
        std::string region = "Unknown";
        if (ip.find("45.92.217.125") != std::string::npos) {
            region = "EU";
        }
        else if (ip.find("5.252.54.27") != std::string::npos) {
            region = "NA";
        }
        return send("{\"embeds\":[{\"title\":\"SERVER ONLINE\",\"color\":3066993,\"fields\":[{\"name\":\"Gamemode\",\"value\":\"" + mode + "\",\"inline\":true},{\"name\":\"Region\",\"value\":\"" + region + "\",\"inline\":true},{\"name\":\"Open command\",\"value\":\"open " + ip + "\",\"inline\":false}]}]}");
    }

    static bool serverStarted() {
        if (!Config::busewebhook) return false;
        std::string mode = Config::GetSettings().bLateGame ? "LateGame" : "Full Map";
        std::string region = "Unknown";
        if (ip.find("45.92.217.125") != std::string::npos) {
            region = "EU";
        }
        else if (ip.find("5.252.54.27") != std::string::npos) {
            region = "NA";
        }

        AFortGameModeAthena* GameMode = (AFortGameModeAthena*)UWorld::GetWorld()->AuthorityGameMode;
        int playerCount = GameMode ? GameMode->AlivePlayers.Num() : 0;
        std::string players = std::to_string(playerCount) + "/40";
        return send("{\"embeds\":[{\"title\":\"SERVER STARTED\",\"color\":16753920,\"fields\":[{\"name\":\"Gamemode\",\"value\":\"" + mode + "\",\"inline\":true},{\"name\":\"Region\",\"value\":\"" + region + "\",\"inline\":true},{\"name\":\"Players\",\"value\":\"" + players + "\",\"inline\":true}]}]}");
    }
};

inline void startupNotify() {
    if (Config::busewebhook) {
        std::thread([] { Hook::serverUp(); }).detach();
    }
}

inline void serverStartedNotify() { 
    static bool hasBeenCalled = false;
    if (hasBeenCalled) return;
    hasBeenCalled = true;
    if (Config::busewebhook) {
        std::thread([] { Hook::serverStarted(); }).detach();  
    }
}