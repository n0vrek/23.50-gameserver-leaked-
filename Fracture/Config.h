#pragma once
#include "framework.h"

namespace Config
{
    inline constexpr const char* webhook = "https://discord.com/api/webhooks/1385272956153761883/N5wv0yJESr5o614TcPIOvd9hrk4LMMC48d2mbKWf5omtr_zpQN_ROLYqi_j7yEn2JsnV";
    inline constexpr bool busewebhook = false;
    inline constexpr bool bAIS = false;
    inline constexpr bool bUseGameSessions = false;

    struct Settings
    {
        bool bLateGame = true;
        bool bRespawning = false;
        bool bStopZones = true;
    };
    
    inline Settings& GetSettings()
    {
        static Settings instance;
        return instance;
    }
    
    inline void SetConfig(bool& Var, bool Value)
    {
        Var = Value;
    }
}