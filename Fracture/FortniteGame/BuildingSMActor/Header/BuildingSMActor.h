#pragma once
#include "../framework.h"

namespace BuildingSMActor
{
    DefHookOg(void, ServerCreateBuildingActor, AFortPlayerController* PlayerController, FCreateBuildingActorData CreateBuildingData);
    DefHookOg(void, OnDamageServer, ABuildingSMActor*, float, FGameplayTagContainer, FVector, FHitResult, AFortPlayerControllerAthena*, AActor*, FGameplayEffectContextHandle);
    DefHookOg(void, ServerRepairBuildingActor, AFortPlayerController* PlayerController, ABuildingSMActor* Building);
    DefHookOg(void, ServerBeginEditingBuildingActor,AFortPlayerController* PlayerController,  ABuildingSMActor*);
    DefHookOg(void, ServerEditBuildingActor, AFortPlayerController* PlayerController, ABuildingSMActor* Building, TSubclassOf<ABuildingSMActor> BuildingClass, uint8 Rot, bool Mirrored)
    DefHookOg(void, ServerEndEditingBuildingActor, AFortPlayerController* PlayerController,  ABuildingSMActor*);
    
    void Init();
}