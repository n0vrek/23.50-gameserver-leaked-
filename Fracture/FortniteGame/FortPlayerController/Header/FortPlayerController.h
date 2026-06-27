#pragma once
#include "../framework.h"

namespace FortPlayerController
{
    DefHookOg(void, ServerAttemptAircraftJump, UFortControllerComponent_Aircraft* Comp, FRotator Rotation);
    DefHookOg(void, ServerPlayEmoteItem, AFortPlayerController* PlayerController, UFortMontageItemDefinitionBase* Asset);
	DefHookOg(void, ServerReturnToMainMenu, AFortPlayerController* PlayerController);
	DefHookOg(void, GetPlayerViewPoint, AFortPlayerControllerAthena* PlayerController, FVector& Location, FRotator& Rotation);
    DefHookOg(void, ReloadWeapon, AFortWeapon* Weapon, int AmmoToRemove);
    DefHookOg(void, ClientOnPawnDied, AFortPlayerControllerAthena*, FFortPlayerDeathReport&);
    void ServerAttemptInventoryDrop(AFortPlayerController* Controller, const FGuid& ItemGuid, int32 Count, bool bTrash);
    DefHookOg(void, OnCapsuleBeginOverlap, UPrimitiveComponent* OverlappedComp, AActor* OtherActor, UPrimitiveComponent* OtherComp, int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult);
    DefHookOg(void, ServerClientIsReadyToRespawn, AFortPlayerControllerAthena* PlayerController);
    void ServerPlaySquadQuickChatMessage(AFortPlayerControllerAthena*, const FAthenaQuickChatActiveEntry&, const FUniqueNetIdRepl&);
	DefHookOg(void, ServerChangeName, AFortPlayerControllerAthena* Controller, FString& Name);
	
    void Init();
}
