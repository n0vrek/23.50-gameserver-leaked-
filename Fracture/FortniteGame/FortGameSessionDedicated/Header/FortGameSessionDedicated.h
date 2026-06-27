#pragma once
#include "../framework.h"
#include "../Runtime/Runtime.h"

struct FServicePermissionsMcp {
public:
    char Unk_0[0x10];
    class FString Id;
};

namespace FortGameSessionDedicated
{
    UClass** GetGameSessionClass(AFortGameModeAthena* GameMode, UClass** ClassRet);
    inline const wchar_t* (*GetOG)();
    const wchar_t* Get();
    bool UWorld_Listen();
    FServicePermissionsMcp* MatchmakingServicePerms(int64, int64);
    inline void (*PauseBeaconRequestsOG)(AOnlineBeaconHost* Beacon, bool);
    void PauseBeaconRequests(AOnlineBeaconHost* Beacon, bool bPause);
    void Restart(void*);
}