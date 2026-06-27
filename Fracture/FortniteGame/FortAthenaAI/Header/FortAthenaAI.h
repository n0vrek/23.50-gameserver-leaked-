#pragma once
#include "../framework.h"
#include <map>

namespace FortAthenaAI
{
    inline std::thread AIThread;
    inline std::atomic<bool> bAIThreadRunning;
    inline std::atomic<bool> bShouldProcessAI;
    inline std::map<AFortAthenaAIBotController*, float> BotInteractionTimes;
    inline std::map<AFortAthenaAIBotController*, float> BotStuckTimers;
    inline std::map<AFortAthenaAIBotController*, FVector> BotLastPositions;
    inline std::map<AFortAthenaAIBotController*, UFortWorldItem*> BotPreviousWeapons;
    inline std::map<AFortAthenaAIBotController*, bool> BotIsBreakingObstacle;
    inline bool bTick = false;
    inline TArray<AFortAthenaAIBotController*> BotControllers;
    inline std::map<AFortAthenaAIBotController*, ABuildingActor*> BotTargetChests;
    
    DefHookOg(void, CreateAndConfigureNavigationSystem, UAthenaNavSystemConfig*, UWorld*);
    void InitializeMMRInfos();
    DefHookOg(void, OnPawnAISpawned, __int64, AFortAIPawn*);
    DefHookOg(void, OnSpawned, UFortAthenaAISpawnerDataComponent_AIBotCosmeticBase*, AFortAIPawn*);
    static void CosmeticLoadoutOnSpawned(UFortAthenaAISpawnerDataComponent_CosmeticLoadout*, AFortAIPawn*);
    DefHookOg(void, InventoryOnSpawned, UFortAthenaAISpawnerDataComponent_InventoryBase*, AFortAIPawn*);
    inline TArray<FVector> AILocations;
    DefHookOg(void, AIBotBehaviorOnSpawned, UFortAthenaAISpawnerDataComponent_BehaviorBase*, AFortAIPawn*);
    DefHookOg(void, OnPossessedPawnDied, AFortAthenaAIBotController*, AActor*, double, AController*, AActor*);
    void GetDances(UFortAthenaAISpawnerDataComponent_AIBotCosmeticBase* thisPtr, TArray<UAthenaDanceItemDefinition*>* Dances, const AFortAthenaAIBotController* Controller);
    void GetLoadout(UFortAthenaAISpawnerDataComponent_AIBotCosmeticBase* thisPtr, FFortAthenaLoadout* OutLoadout);
    bool IsBotStuck(AFortAthenaAIBotController* BotController, AFortPlayerPawnAthena* BotPawn);
    void Tick();
    void AIThreadWorker();
    void ApplyGCPatches();
    
    void Init();
}