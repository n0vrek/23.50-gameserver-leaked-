#include "pch.h"
#include "../Header/NetDriver.h"

#include "../../../Config.h"
#include "../../../FortniteGame/FortAthenaAI/Header/FortAthenaAI.h"

__forceinline float FRand()
{
	constexpr int32 RandMax = 0x00ffffff < RAND_MAX ? 0x00ffffff : RAND_MAX;
	return (rand() & RandMax) / (float)RandMax;
}

int32 NetDriver::ServerReplicateActors_PrepConnections(UNetDriver* NetDriver, float DeltaSeconds)
{
	int32 NumClientsToTick = NetDriver->ClientConnections.Num();

	bool bFoundReadyConnection = false;

	for (int32 ConnIdx = 0; ConnIdx < NetDriver->ClientConnections.Num(); ConnIdx++)
	{
		UNetConnection* Connection = NetDriver->ClientConnections[ConnIdx];
		check(Connection);

		if (Connection->GetConnectionState() != USOCK_Pending && Connection->GetConnectionState() != USOCK_Open && Connection->GetConnectionState() != USOCK_Closed)
			continue;

		if (NetDriver->GetElapsedTime() - Connection->LastReceiveTime > 1.5f)
			continue;
		
		AActor* OwningActor = Connection->OwningActor;
		if (OwningActor != NULL && Connection->GetConnectionState() == USOCK_Open && (Connection->Driver->GetElapsedTime() - Connection->LastReceiveTime < 1.5))
		{
			bFoundReadyConnection = true;

			AActor *DesiredViewTarget = OwningActor;
			if (Connection->PlayerController)
			{
				if (AActor *ViewTarget = Connection->PlayerController->GetViewTarget())
				{
					DesiredViewTarget = ViewTarget;
				}
			}
			Connection->ViewTarget = DesiredViewTarget;

			for (int32 ChildIdx = 0; ChildIdx < Connection->Children.Num(); ChildIdx++)
			{
				UNetConnection* Child = Connection->Children[ChildIdx];
				APlayerController* ChildPlayerController = Child->PlayerController;
				AActor* DesiredChildViewTarget = Child->OwningActor;

				if (ChildPlayerController)
				{
					AActor* ChildViewTarget = ChildPlayerController->GetViewTarget();

					if (ChildViewTarget)
					{
						DesiredChildViewTarget = ChildViewTarget;
					}
				}

				Child->ViewTarget = DesiredChildViewTarget;
			}
		}
		else
		{
			Connection->ViewTarget = NULL;
			for (int32 ChildIdx = 0; ChildIdx < Connection->Children.Num(); ChildIdx++)
			{
				Connection->Children[ChildIdx]->ViewTarget = NULL;
			}
		}
	}

	return bFoundReadyConnection ? NumClientsToTick : 0;
}

void NetDriver::ServerReplicateActors_BuildConsiderList(UNetDriver* Driver, TArray<FNetworkObjectInfo*>& OutConsiderList, const float ServerTickTime)
{
	const float TimeSeconds = Driver->World->GetTimeSeconds();
	const double ElapsedTime = Driver->GetElapsedTime();

	TArray<AActor *> ActorsToRemove;

	for (const TSharedPtr<FNetworkObjectInfo> &ObjectInfo : Driver->GetNetworkObjectList().ActiveNetworkObjects)
	{
		FNetworkObjectInfo *ActorInfo = ObjectInfo.Get();
		
		AActor *Actor = ActorInfo->Actor;

		if (Actor->IsPendingKillPending())
		{
			ActorsToRemove.Add(Actor);
			continue;
		}
		
		if (Actor->GetRemoteRole() == ENetRole::ROLE_None)
		{
			ActorsToRemove.Add(Actor);
			continue;
		}

		if (Actor->NetDriverName != Driver->NetDriverName)
		{
			continue;
		}

		if (Actor->NetDormancy == ENetDormancy::DORM_Initial) continue;

		ULevel* Level = ULevel::GetLevel(Actor);
		if (!Level || Level == Level->OwningWorld->CurrentLevelPendingVisibility || Level == Level->OwningWorld->CurrentLevelPendingInvisibility)
		{
			continue;
		}

		if (!ActorInfo->bPendingNetUpdate)
		{
			const float NextUpdateDelta = 1.0f / Actor->NetUpdateFrequency;

			ActorInfo->NextUpdateTime = TimeSeconds + FRand() * ServerTickTime + NextUpdateDelta;
			ActorInfo->LastNetUpdateTimestamp = ElapsedTime;
		} 

		ActorInfo->bPendingNetUpdate = false;
        
		OutConsiderList.Add(ActorInfo);
		Actor->CallPreReplication(Driver);
	}

	for (AActor *Actor : ActorsToRemove)
	{
		RemoveNetworkActor(Driver, Actor);
	}
}

int32 NetDriver::ServerReplicateActors(UNetDriver* NetDriver, float DeltaSeconds)
{
	++NetDriver->ReplicationFrame();
	const int32 NumClientsToTick = ServerReplicateActors_PrepConnections(NetDriver, DeltaSeconds);
	if (NumClientsToTick == 0) return 0;
   
	static float (*GetMaxTickRate)(UGameEngine*, float DeltaSeconds) = decltype(GetMaxTickRate)(IMAGEBASE + 0xF8C334);
	static void (*SendClientAdjustment)(APlayerController*) = decltype(SendClientAdjustment)(IMAGEBASE + 0x9FA03E0);
   
	TArray<FNetworkObjectInfo*> ConsiderList;
	TArray<APlayerController*> ControllersToAdjust;
	TArray<UNetConnection*> ConnectionsToClose;
	
	ConsiderList.Clear();
	ControllersToAdjust.Clear();
   
	const float ServerTickTime = 1.0f / GetMaxTickRate(UFortEngine::GetEngine(), DeltaSeconds);
	ServerReplicateActors_BuildConsiderList(NetDriver, ConsiderList, ServerTickTime);

	for (int32 i = 0; i < NetDriver->ClientConnections.Num(); i++) {
		UNetConnection* Connection = NetDriver->ClientConnections[i];
		if (!Connection || !Connection->ViewTarget || !Connection->PlayerController) continue;
       
		ControllersToAdjust.Add(Connection->PlayerController);
		ServerReplicateActors_ProcessActors(NetDriver, Connection, ConsiderList);

		if (i >= NumClientsToTick)
		{
			for (int32 ConsiderIdx = 0; ConsiderIdx < ConsiderList.Num(); ConsiderIdx++)
			{
				AActor* Actor = ConsiderList[ConsiderIdx]->Actor;
				if (Actor && !ConsiderList[ConsiderIdx]->bPendingNetUpdate)
				{
					UActorChannel* Channel = FindActorChannelRef(Connection, ConsiderList[ConsiderIdx]->Actor);
					if (Channel && Channel->GetLastUpdateTime() < ConsiderList[ConsiderIdx]->LastNetUpdateTimestamp)
					{
						ConsiderList[ConsiderIdx]->bPendingNetUpdate = true;
					}
				}
			}
		} else if (Connection->ViewTarget) {
			Connection->GetLastProcessedFrame() = NetDriver->ReplicationFrame();
			
			if (Connection->GetPendingCloseDueToReplicationFailure())
			{
				ConnectionsToClose.Add(Connection);
			}
		}
	}
   
	for (APlayerController* Controller : ControllersToAdjust) SendClientAdjustment(Controller);
	
	for (UNetConnection* Connection : ConnectionsToClose) Connection->Close();

	return 420;
}

int32 NetDriver::ServerReplicateActors_ProcessActors(UNetDriver* Driver, UNetConnection* Connection, TArray<FNetworkObjectInfo*>& Actors) 
{
    if (!Connection) {
        return 0;
    }
    
    TArray<FNetViewer> ConnectionViewers;
    ConnectionViewers.Reserve(1 + Connection->Children.Num());
    ConnectionViewers.Add(FNetViewer(Connection, Connection->PlayerController, Connection->ViewTarget));
	
    const int32 ChildCount = Connection->Children.Num();
    for (int32 ChildIdx = 0; ChildIdx < ChildCount; ChildIdx++) {
        UNetConnection* ChildConnection = Connection->Children[ChildIdx];
        if (ChildConnection) {
        	ConnectionViewers.Add(FNetViewer(ChildConnection, ChildConnection->PlayerController, ChildConnection->ViewTarget));
        }
    }
    
    int32 FinalActors = 0;
    const int32 Count = Actors.Num();
	FNetworkObjectInfo* const* Data = Actors.GetData();
    
    for (int32 i = 0; i < Count; i++) {
    	bool bLevelInitializedForActor = false;

    	FNetworkObjectInfo* ActorInfo = Data[i];
        AActor* Actor = ActorInfo->Actor;
        if (!Actor) {
            continue;
        }

    	UActorChannel *Channel = FindActorChannelRef(Connection, Actor);
    	
        bool bHasNullViewTarget = false;
        UNetConnection* OwningConnection = Actor->IsActorOwnedByAndRelevantToConnection(ConnectionViewers, bHasNullViewTarget);
        
        if (OwningConnection) {
            ReplicateToClient(Driver, Actor, OwningConnection);
            ++FinalActors; 
        }
        else if (Actor->IsActorRelevantToConnection(ConnectionViewers)) {
            ReplicateToClient(Driver, Actor, Connection);
            ++FinalActors;
        }
    }

    return FinalActors;
}

void NetDriver::TickFlush(UNetDriver* NetDriver, float DeltaSeconds)
{
	if (NetDriver->ClientConnections.Num() > 0)
	{
		ServerReplicateActors(NetDriver, DeltaSeconds);
		
		if (Config::bAIS) {
			FortAthenaAI::bShouldProcessAI.store(true);
		}
	}
	
    if (GetAsyncKeyState(VK_F5) & 0x1) {
       UKismetSystemLibrary::ExecuteConsoleCommand(UWorld::GetWorld(), L"startaircraft", nullptr);
       Sleep(400);
    }
    
    if (GetAsyncKeyState(VK_F6) & 0x1) {
       for (auto& ClientConnection : NetDriver->ClientConnections)
       {
          if (ClientConnection->PlayerController && ClientConnection->PlayerController->Pawn)
          {
             FRotator Rot = FRotator();
             int RandomIndex = rand() % FortAthenaAI::AILocations.Num();
             ClientConnection->PlayerController->K2_SetActorLocation(FortAthenaAI::AILocations[RandomIndex], false, nullptr, true);
             ClientConnection->PlayerController->Pawn->K2_SetActorRotation(Rot, true);
             ClientConnection->PlayerController->Pawn->K2_TeleportTo(FortAthenaAI::AILocations[RandomIndex], Rot);
          }
       }
    }

    if (GetAsyncKeyState(VK_F8) & 0x1) {
		Config::SetConfig(Config::GetSettings().bRespawning, !Config::GetSettings().bRespawning);
    }
    
    return NetDriver::TickFlushOriginal(NetDriver, DeltaSeconds);
}


float NetDriver::GetMaxTickRate(UEngine* Engine, float DeltaTime, bool bAllowFrameRateSmoothing) {
	if (DeltaTime <= 0.0f || !std::isfinite(DeltaTime)) return 120.0f; 
    
	const float MinDeltaTime = 1.0f / 120.0f; 
	const float MaxDeltaTime = 1.0f / 30.0f;  
	const float ClampedDeltaTime = Clamp(DeltaTime, MinDeltaTime, MaxDeltaTime);
	float BaseTickRate = 1.0f / ClampedDeltaTime;
    
	if (bAllowFrameRateSmoothing) {
		static float PreviousTickRate = 120.0f;
		const float SmoothingFactor = 0.2f;
		BaseTickRate = PreviousTickRate + (BaseTickRate - PreviousTickRate) * SmoothingFactor;
		PreviousTickRate = BaseTickRate;
	}
    
	int32 AlivePlayerCount = 0;
	if (Engine && UWorld::GetWorld()->AuthorityGameMode->Cast<AFortGameModeAthena>()) AlivePlayerCount = UWorld::GetWorld()->AuthorityGameMode->Cast<AFortGameModeAthena>()->AlivePlayers.Num();

	float MinNetTickRate = 30.0f;
	float MaxNetTickRate = 120.0f;
	
	if (AlivePlayerCount >= 4) {
		const float MaxPlayersForReduction = 15.0f; 
		const float MinReducedTickRate = 45.0f;   
		float PlayerRatio = Clamp((AlivePlayerCount - 4) / (MaxPlayersForReduction - 4), 0.0f, 1.0f);

		MaxNetTickRate = Lerp(120.0f, MinReducedTickRate, PlayerRatio);
		if (AlivePlayerCount > 15) {
			MaxNetTickRate = Max(30.0f, MaxNetTickRate * 0.8f);
		}
	}
    
	return Clamp(BaseTickRate, MinNetTickRate, MaxNetTickRate); 
}

void NetDriver::Init()
{
	Runtime::Hook(IMAGEBASE + 0xE4A49C, NetDriver::TickFlush, (void**)&NetDriver::TickFlushOriginal);
	Runtime::Hook(IMAGEBASE + 0xF8C334, NetDriver::GetMaxTickRate);
}