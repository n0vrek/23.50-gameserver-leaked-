#pragma once
#include "../framework.h"

namespace FortGameModeAthena
{
    bool ReadyToStartMatch(AFortGameModeAthena* GameMode); // should only get called till the first player joins
    APawn* SpawnDefaultPawnFor(AFortGameModeAthena* GameMode, AFortPlayerControllerAthena* NewPlayer, AActor* StartSpot);
    DefHookOg(void, StartAircraftPhase, AFortGameModeAthena* GameMode, char a2);
    inline TArray<UAthenaCharacterItemDefinition*> Characters;
    inline TArray<UAthenaDanceItemDefinition*> Dances;
    inline TArray<UAthenaPickaxeItemDefinition*> Pickaxes;
    DefHookOg(void, HandleMatchHasStarted, AFortGameModeAthena* GameMode);
    DefHookOg(void, OnAircraftExitedDropZone, AFortGameModeAthena*, AFortAthenaAircraft*);
    
    void Init();
}