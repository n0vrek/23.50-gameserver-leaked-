#pragma once
#include "../framework.h"

namespace FortSafeZone
{
    inline TArray<FFortSafeZonePhaseInfo> Phases;
    
    void StartNewSafeZonePhase(AFortGameModeAthena* GameMode, int a2);
    DefHookOg(void, InitialSafeZone, AFortGameModeAthena* GameMode);
    DefHookOg(void, UpdateNewSafeZonePhase, AFortGameModeAthena* GameMode);
    
    void Init();
}