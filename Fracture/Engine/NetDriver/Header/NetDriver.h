#pragma once
#include "../framework.h"

static TSet<FName>* GetClientVisibleLevelNames(UNetConnection* NetConnection)
{
	return (TSet<FName>*)(__int64(NetConnection) + 0x336C8);
}

enum class EChannelCreateFlags : uint32_t
{
	None = (1 << 0),
	OpenedLocally = (1 << 1)
};

static UActorChannel* FindActorChannelRef(UNetConnection* Connection, AActor* Actor) {
	UActorChannel* (*FindActorChannelRef)(UNetConnection*, const TWeakObjectPtr<AActor>&) = decltype(FindActorChannelRef)(IMAGEBASE + 0x9DDE4CC);
	return FindActorChannelRef(Connection, TWeakObjectPtr<AActor>(Actor));
}

static bool ReplicateToClient(UNetDriver* Driver, AActor* Actor, UNetConnection* Client) {
	if (!Client || !Actor) {
		return false;
	}
	if (Actor->IsA(APlayerController::StaticClass()) && Client->PlayerController && Actor != Client->PlayerController) {
		return false;
	}
 
	bool (*DemoReplicateActor)(UNetDriver *, AActor *, UNetConnection *, bool) = decltype(DemoReplicateActor)(IMAGEBASE + 0x9FBF3BC);
	DemoReplicateActor(Driver, Actor, Client, false);
	
	return true;
}


enum class ESetChannelActorFlags : uint32
{
	None					= 0,
	SkipReplicatorCreation	= (1 << 0),
	SkipMarkActive			= (1 << 1),
};
static int32 TruncToInt(float F) { return (int32)F; }

#define CLOSEPROXIMITY					500.
#define NEARSIGHTTHRESHOLD				2000.
#define MEDSIGHTTHRESHOLD				3162.
#define FARSIGHTTHRESHOLD				8000.
#define CLOSEPROXIMITYSQUARED			(CLOSEPROXIMITY*CLOSEPROXIMITY)
#define NEARSIGHTTHRESHOLDSQUARED		(NEARSIGHTTHRESHOLD*NEARSIGHTTHRESHOLD)
#define MEDSIGHTTHRESHOLDSQUARED		(MEDSIGHTTHRESHOLD*MEDSIGHTTHRESHOLD)
#define FARSIGHTTHRESHOLDSQUARED		(FARSIGHTTHRESHOLD*FARSIGHTTHRESHOLD)

struct FActorPriority
{
	int32 Priority;

	FNetworkObjectInfo* ActorInfo;
	UActorChannel* Channel;

	FActorDestructionInfo* DestructionInfo;

	FActorPriority() :
		Priority(0), ActorInfo(NULL), Channel(NULL), DestructionInfo(NULL)
	{
	}

	FActorPriority(UNetConnection* InConnection, UActorChannel* InChannel, FNetworkObjectInfo* InActorInfo, const TArray<FNetViewer>& Viewers)
		: ActorInfo(InActorInfo), Channel(InChannel), DestructionInfo(NULL)
	{
		const auto Time = float(Channel ? (*(double*)(__int64(InConnection->Driver) + 0x218) - *(double*)(__int64(InChannel) + 0x84)) : InConnection->Driver->SpawnPrioritySeconds);

		Priority = 0;
		for (int32 i = 0; i < Viewers.Num(); i++)
		{
			float (*GetNetPriority)(AActor*, const FVector&, const FVector&, class AActor*, AActor*, UActorChannel*, float, bool) = decltype(GetNetPriority)(ActorInfo->Actor->VTable[0x85]);

			Priority = max(Priority, (int32)round(65536.0f * GetNetPriority(ActorInfo->Actor, Viewers[i].ViewLocation, Viewers[i].ViewDir, Viewers[i].InViewer, Viewers[i].ViewTarget, InChannel, Time, false)));
		}
	}

	FActorPriority(UNetConnection* InConnection, FActorDestructionInfo* DestructInfo, const TArray<FNetViewer>& Viewers)
		: ActorInfo(NULL), Channel(NULL), DestructionInfo(DestructInfo)
	{
		Priority = 0;

		for (int32 i = 0; i < Viewers.Num(); i++)
		{
			float Time = InConnection->Driver->SpawnPrioritySeconds;

			FVector Dir = DestructionInfo->DestroyedPosition - Viewers[i].ViewLocation;
			double DistSq = Dir.SizeSquared();

			if ((Viewers[i].ViewDir | Dir) < 0.f)
			{
				if (DistSq > NEARSIGHTTHRESHOLDSQUARED)
					Time *= 0.2f;
				else if (DistSq > CLOSEPROXIMITYSQUARED)
					Time *= 0.4f;
			}
			else if (DistSq > MEDSIGHTTHRESHOLDSQUARED)
				Time *= 0.4f;

			Priority = max(Priority, int32(65536.0f * Time));
		}
	}

	bool operator>(FActorPriority& _Rhs) {
		return Priority > _Rhs.Priority;
	}
};

namespace NetDriver
{
	static void (*RemoveNetworkActor)(UNetDriver*, AActor*) = decltype(RemoveNetworkActor)(IMAGEBASE + 0x10AD474);
	
	int32 ServerReplicateActors_ProcessActors(UNetDriver*, UNetConnection* Connection, TArray<FNetworkObjectInfo*>& Actors);
	void ServerReplicateActors_BuildConsiderList(UNetDriver* Driver, TArray<FNetworkObjectInfo*>& OutConsiderList, const float ServerTickTime);
	int32 ServerReplicateActors_PrepConnections(UNetDriver*, float DeltaSeconds);
	int32 ServerReplicateActors(UNetDriver* NetDriver, float DeltaSeconds);

	inline void (*TickFlushOriginal)(UNetDriver*, float DeltaSeconds);
	void TickFlush(UNetDriver* NetDriver, float DeltaSeconds);
	float GetMaxTickRate(UEngine* Engine, float DeltaTime, bool bAllowFrameRateSmoothing);
	
	DefHookOg(void, ProcessEvent, const UObject* Object, void* pFunction, void* Parms);
	
	void Init();
}