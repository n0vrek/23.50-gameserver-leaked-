#pragma once
#include "../framework.h"

namespace FortPlayerPawn
{
    DefHookOg(void, ServerAcknowledgePossesion, AFortPlayerControllerAthena*, APawn*);
    DefHookOg(void, ServerSendZiplineState, AFortPlayerPawnAthena* Pawn, FZiplinePawnState State);
	DefHookOg(void, TeleportPlayerPawnHook, UObject* Context, FFrame& Stack, void* Ret);
    DefHookOg(void, MovingEmoteStopped, AFortPawn* Pawn);
    void ServerHandlePickupInfo(AFortPlayerPawn* Pawn, AFortPickup* Pickup, FFortPickupRequestInfo Params);
    DefHookOg(bool, CompletePickupAnimation, AFortPickup*);
    static void InternalPickup(AFortPlayerControllerAthena*, FFortItemEntry);
    DefHookOg(void, NetMulticast_Athena_BatchedDamageCues, AFortPlayerPawnAthena*, FAthenaBatchedDamageGameplayCues_Shared, FAthenaBatchedDamageGameplayCues_NonShared);

    void Init();
}
