#include "pch.h"
#include "../Header/FortAthenaAI.h"

#include "../../FortGameModeAthena/Header/FortGameModeAthena.h"
#include "../../FortInventory/Header/FortInventory.h"
#include <map>

#include "../../AbilitySystemComponent/Header/AbilitySystemComponent.h"

void FortAthenaAI::CreateAndConfigureNavigationSystem(UAthenaNavSystemConfig* ModuleConfig, UWorld *World)
{
    ModuleConfig->bPrioritizeNavigationAroundSpawners = true;
    ModuleConfig->bAutoSpawnMissingNavData = true;
    ModuleConfig->bSpawnNavDataInNavBoundsLevel = true;
    return CreateAndConfigureNavigationSystemOG(ModuleConfig, World);
}

void FortAthenaAI::InitializeMMRInfos()
{
    UAthenaAIServicePlayerBots* AIServicePlayerBots = UAthenaAIBlueprintLibrary::GetAIServicePlayerBots(UWorld::GetWorld());
    AIServicePlayerBots->DefaultBotAISpawnerData = Runtime::StaticLoadObject<UClass>("/Game/Athena/AI/Phoebe/BP_AISpawnerData_Phoebe.BP_AISpawnerData_Phoebe_C");
    
    FMMRSpawningInfo NewSpawningInfo{};
    NewSpawningInfo.BotSpawningDataInfoTargetELO = 1000.f;
    NewSpawningInfo.BotSpawningDataInfoWeight = 100.f;
    NewSpawningInfo.NumBotsToSpawn = 55;
    NewSpawningInfo.AISpawnerData = AIServicePlayerBots->DefaultBotAISpawnerData;

    AIServicePlayerBots->DefaultAISpawnerDataComponentList = UFortAthenaAISpawnerData::CreateComponentListFromClass(AIServicePlayerBots->DefaultBotAISpawnerData, UWorld::GetWorld());
    AIServicePlayerBots->CachedMMRSpawningInfo.SpawningInfos.Add(NewSpawningInfo);
    AIServicePlayerBots->GamePhaseToStartSpawning = EAthenaGamePhase::Warmup;
}

FFortItemEntry& GiveItem(AFortAthenaAIBotController* Controller, FItemAndCount ItemAndCount)
{
    UFortWorldItem* Item = (UFortWorldItem*)ItemAndCount.Item->CreateTemporaryItemInstanceBP(ItemAndCount.Count, -1);
    if (auto Weapon = ItemAndCount.Item->Cast<UFortWeaponItemDefinition>())
    {
        if (auto Stats = FortInventory::GetStats(Weapon))
        {
            Item->ItemEntry.LoadedAmmo = Stats->ClipSize;
        }
    }

    auto& ItemEntry = Controller->Inventory->Inventory.ReplicatedEntries.Add(Item->ItemEntry);
    auto ItemInstance = Controller->Inventory->Inventory.ItemInstances.Add(Item);

    Controller->Inventory->Inventory.MarkItemDirty(Item->ItemEntry);
    Controller->Inventory->HandleInventoryLocalUpdate();
    if (ItemAndCount.Item->Cast<UFortWeaponRangedItemDefinition>())
    {
        Controller->EquipWeapon(Item);
    }
    return ItemEntry;
}

void FortAthenaAI::InventoryOnSpawned(UFortAthenaAISpawnerDataComponent_InventoryBase* InventoryBase, AFortAIPawn* Pawn)
{
    auto Controller = (AFortAthenaAIBotController*)Pawn->Controller;

    if (!Controller->Inventory)
    {
        Controller->Inventory = Runtime::SpawnActor<AFortInventory>(FVector{}, {});

        if (Controller->Inventory)
        {
            Controller->Inventory->Owner = Controller;
            Controller->Inventory->OnRep_Owner();
        }
    }
    
    for (auto& Item : InventoryBase->Items)
    {
        if (!Item.Item) continue;
        if (Item.Item->GetName().contains("Pickaxe_Athena_C_T01"))
        {
            UAthenaPickaxeItemDefinition* RandomPickaxe = FortGameModeAthena::Pickaxes[UKismetMathLibrary::RandomIntegerInRange(0, FortGameModeAthena::Pickaxes.Num() - 1)];
            FItemAndCount ItemAndCount;
            ItemAndCount.Item = RandomPickaxe->WeaponDefinition;
            ItemAndCount.Count = Item.Count;
            
            GiveItem(Controller, ItemAndCount);
            continue;
        }
        printf("Giving item: %s, Count: %d\n", Item.Item->GetName().c_str(), Item.Count);
        GiveItem(Controller, Item);
    }
}

void FortAthenaAI::AIBotBehaviorOnSpawned(UFortAthenaAISpawnerDataComponent_BehaviorBase* AIBotBehavior, AFortAIPawn* Pawn)
{
    printf("AIBotBehaviorOnSpawned called for Pawn: %s\n", Pawn->GetName().c_str());
    auto Controller = (AFortAthenaAIBotController*) Pawn->Controller;
    *(bool*)((uintptr_t)(Controller->CachedAIServicePlayerBots) + 0x810) = true;
    if (!Controller->BrainComponent || !Controller->BrainComponent->IsA<UBehaviorTreeComponent>())
    {
        Controller->BrainComponent = (UBrainComponent*)UGameplayStatics::SpawnObject(UBehaviorTreeComponent::StaticClass(), Controller);
        auto RegisterComponent = (void (*)(UActorComponent*, UWorld*, void*)) (IMAGEBASE + 0xF015E0);
        RegisterComponent(Controller->BrainComponent, UWorld::GetWorld(), nullptr);

        Controller->RunBehaviorTree(Controller->BehaviorTree);
        Controller->Blackboard->BrainComp->StartLogic();
    }

    return AIBotBehaviorOnSpawnedOG(AIBotBehavior, Pawn);
}

void FortAthenaAI::OnSpawned(UFortAthenaAISpawnerDataComponent_AIBotCosmeticBase* Base, AFortAIPawn* Pawn)
{
    OnSpawnedOG(Base, Pawn);
}

bool FortAthenaAI::IsBotStuck(AFortAthenaAIBotController* BotController, AFortPlayerPawnAthena* BotPawn)
{
    if (!BotController || !BotPawn) return false;
    
    FVector CurrentPosition = BotPawn->K2_GetActorLocation();
    float CurrentTime = UGameplayStatics::GetTimeSeconds(UWorld::GetWorld());
    
    auto lastPosIt = BotLastPositions.find(BotController);
    if (lastPosIt == BotLastPositions.end())
    {
        BotLastPositions[BotController] = CurrentPosition;
        BotStuckTimers[BotController] = CurrentTime;
        return false;
    }
    
    FVector LastPosition = lastPosIt->second;
    FVector Velocity = BotPawn->GetVelocity();
    FVector Diff = CurrentPosition - LastPosition;
    float DistanceSquared = Diff.X * Diff.X + Diff.Y * Diff.Y + Diff.Z * Diff.Z;
    float SpeedSquared = Velocity.X * Velocity.X + Velocity.Y * Velocity.Y + Velocity.Z * Velocity.Z;
    
    if (DistanceSquared < 10000.0f && SpeedSquared < 2500.0f) 
    {
        auto timerIt = BotStuckTimers.find(BotController);
        if (timerIt != BotStuckTimers.end() && CurrentTime - timerIt->second > 2.0f)
        {
            return true;
        }
    }
    else
    {
        BotLastPositions[BotController] = CurrentPosition;
        BotStuckTimers[BotController] = CurrentTime;
    }
    
    return false;
}

void FortAthenaAI::Tick()
{
    static UWorld* CachedWorld = nullptr;
    static AFortGameModeAthena* CachedGameMode = nullptr;
    static AFortGameStateAthena* CachedGameState = nullptr;
    if (!bTick) return;
    float CurrentTime = UGameplayStatics::GetTimeSeconds(UWorld::GetWorld());
    
    if (!CachedWorld)
    {
        CachedWorld = UWorld::GetWorld();
        if (!CachedWorld) return;
        
        CachedGameMode = CachedWorld->AuthorityGameMode->Cast<AFortGameModeAthena>();
        CachedGameState = CachedWorld->GameState->Cast<AFortGameStateAthena>();
    }
    
    if (!CachedGameMode || !CachedGameState) return;
    
    EAthenaGamePhase CurrentPhase = CachedGameState->GamePhase;
    
    for (int32 i = BotControllers.Num() - 1; i >= 0; i--)
    {
        AFortAthenaAIBotController* BotController = BotControllers[i];
        if (!BotController || !BotController->Pawn)
        {
            BotControllers.Remove(i);
            continue;
        }

        AFortPlayerPawnAthena* BotPawn = BotController->Pawn->Cast<AFortPlayerPawnAthena>();
        if (!BotPawn || BotPawn->IsDead())
        {
            BotStuckTimers.erase(BotController);
            BotLastPositions.erase(BotController);
            BotPreviousWeapons.erase(BotController);
            BotIsBreakingObstacle.erase(BotController);
            BotControllers.Remove(i);
            continue;
        }

        FVector BotLocation = BotPawn->K2_GetActorLocation();
        bool bIsSkydiving = BotPawn->IsSkydiving();
        bool bIsMovingOnGround = BotPawn->GetMovementComponent()->IsMovingOnGround();
        
        auto breakingIt = BotIsBreakingObstacle.find(BotController);
        bool bIsBreaking = (breakingIt != BotIsBreakingObstacle.end() && breakingIt->second);
        
        if (!bIsBreaking && !IsBotStuck(BotController, BotPawn))
        {

        }
        else
        {
            static TArray<AActor*> CachedBuildings;
            if (CachedBuildings.Num() == 0)
            {
                UGameplayStatics::GetAllActorsOfClass(CachedWorld, ABuildingActor::StaticClass(), &CachedBuildings);
            }
            
            ABuildingActor* NearestBuilding = nullptr;
            float NearestDistanceSquared = 2500.0f;
            
            for (AActor* Building : CachedBuildings)
            {
                if (!Building || Building->Cast<ABuildingActor>()->GetHealth() <= 0) continue;
                
                FVector Diff = Building->K2_GetActorLocation() - BotLocation;
                float DistanceSquared = Diff.X * Diff.X + Diff.Y * Diff.Y + Diff.Z * Diff.Z;
                if (DistanceSquared < NearestDistanceSquared)
                {
                    NearestDistanceSquared = DistanceSquared;
                    NearestBuilding = Building->Cast<ABuildingActor>();
                }
            }
            
            if (!NearestBuilding)
            {
                if (bIsBreaking)
                {
                    BotIsBreakingObstacle.erase(BotController);
                    BotPawn->PawnStopFire(0);
                }
    
                if (UKismetMathLibrary::RandomBoolWithWeight(0.5f)) BotPawn->Jump();
    
                FVector ForwardVector = BotPawn->GetActorForwardVector();
                FVector RightVector = BotPawn->GetActorRightVector();
                float SideVariation = UKismetMathLibrary::RandomFloatInRange(-0.2f, 0.2f);
                FVector MovementDirection = (ForwardVector + (RightVector * SideVariation)).GetNormalized();
                MovementDirection.Z = 0.0f;
                BotPawn->AddMovementInput(MovementDirection, 1.0f, true);
    
                BotStuckTimers.erase(BotController);
                BotLastPositions.erase(BotController);
                continue;
            }
            
            if (!bIsBreaking)
            {
                if (BotPawn->CurrentWeapon && BotPawn->CurrentWeapon->WeaponData && 
                    !BotPawn->CurrentWeapon->WeaponData->IsA<UFortWeaponMeleeItemDefinition>())
                {
                    for (auto ItemInstance : BotController->Inventory->Inventory.ItemInstances)
                    {
                        if (ItemInstance && ItemInstance->ItemEntry.ItemDefinition == BotPawn->CurrentWeapon->WeaponData)
                        {
                            BotPreviousWeapons[BotController] = ItemInstance;
                            break;
                        }
                    }
                }
                
                for (auto ItemInstance : BotController->Inventory->Inventory.ItemInstances)
                {
                    if (ItemInstance && ItemInstance->ItemEntry.ItemDefinition && 
                        ItemInstance->ItemEntry.ItemDefinition->IsA<UFortWeaponMeleeItemDefinition>())
                    {
                        BotController->EquipWeapon(ItemInstance);
                        BotIsBreakingObstacle[BotController] = true;
                        break;
                    }
                }
            }
            
            if (bIsBreaking)
            {
                FVector BuildingLocation = NearestBuilding->K2_GetActorLocation();
                FVector DirectionToBuilding = (BuildingLocation - BotLocation).GetNormalized();
                
                BotPawn->K2_SetActorRotation(FRotator(
                    BotPawn->K2_GetActorRotation().Pitch,
                    UKismetMathLibrary::FindLookAtRotation(BotLocation, BuildingLocation).Yaw,
                    BotPawn->K2_GetActorRotation().Roll
                ), true);
                
                float DistanceToBuilding = BotPawn->GetDistanceTo(NearestBuilding);
                
                if (DistanceToBuilding > 250.0f)
                {
                    BotController->MoveToActor(NearestBuilding, 200.0f, true, false, true, nullptr, true);
                }
                else
                {
                    BotController->StopMovement();
                    if (BotPawn->CurrentWeapon && BotPawn->CurrentWeapon->WeaponData && 
                        BotPawn->CurrentWeapon->WeaponData->IsA<UFortWeaponMeleeItemDefinition>())
                    {
                        BotPawn->PawnStartFire(0);
                        BotPawn->AddMovementInput(DirectionToBuilding, 1.0f, true);
                    }
                }
                
                if (NearestBuilding->GetHealth() <= 0 || !IsBotStuck(BotController, BotPawn))
                {
                    BotPawn->PawnStopFire(0);
                    auto prevWeaponIt = BotPreviousWeapons.find(BotController);
                    if (prevWeaponIt != BotPreviousWeapons.end() && prevWeaponIt->second)
                    {
                        BotController->EquipWeapon(prevWeaponIt->second);
                        BotPreviousWeapons.erase(prevWeaponIt);
                    }
                    
                    BotIsBreakingObstacle.erase(BotController);
                    BotStuckTimers.erase(BotController);
                    BotLastPositions.erase(BotController);
                }
            }
            continue; 
        }

        switch (CurrentPhase)
        {
        case EAthenaGamePhase::Warmup:
            {
                BotPawn->AddMovementInput(BotPawn->GetActorForwardVector(), 1.0f, true);
                if (UKismetMathLibrary::RandomBoolWithWeight(0.04f)) BotPawn->Jump();
                
                FVector Velocity = BotPawn->GetVelocity();
                float SpeedSquared = Velocity.X * Velocity.X + Velocity.Y * Velocity.Y + Velocity.Z * Velocity.Z;
                
                if (SpeedSquared < 25.0f) 
                {
                    BotPawn->PawnStartFire(0);
                    if (UKismetMathLibrary::RandomBoolWithWeight(0.3f)) BotPawn->Jump();
                    
                    FVector ForwardVector = BotPawn->GetActorForwardVector();
                    FVector RightVector = BotPawn->GetActorRightVector();
                    float RandomSide = UKismetMathLibrary::RandomFloatInRange(-0.5f, 0.5f);
                    FVector MovementDirection = (ForwardVector + (RightVector * RandomSide)).GetNormalized();
                    MovementDirection.Z = 0;
                    BotPawn->AddMovementInput(MovementDirection, 1.0f, true);
                }
                else
                {
                    BotPawn->PawnStopFire(0);
                }
            }
            break;
            
        case EAthenaGamePhase::Aircraft:
            if (UKismetMathLibrary::RandomBoolWithWeight(0.05f)) BotController->ThankBusDriver();
            break;
            
        case EAthenaGamePhase::SafeZones:
            {
                AFortPlayerPawnAthena* NearestPlayer = nullptr;
                float NearestPlayerDistanceSquared = FLT_MAX;
                
                for (auto Player : CachedGameMode->AlivePlayers)
                {
                    if (Player->Pawn)
                    {
                        FVector Diff = Player->Pawn->K2_GetActorLocation() - BotLocation;
                        float DistanceSquared = Diff.X * Diff.X + Diff.Y * Diff.Y + Diff.Z * Diff.Z;
                        if (DistanceSquared < NearestPlayerDistanceSquared)
                        {
                            NearestPlayerDistanceSquared = DistanceSquared;
                            NearestPlayer = Player->Pawn->Cast<AFortPlayerPawnAthena>();
                        }
                    }
                }
                
                for (auto Bot : CachedGameMode->AliveBots)
                {
                    if (Bot->Pawn != BotPawn && Bot->Pawn)
                    {
                        FVector Diff = Bot->Pawn->K2_GetActorLocation() - BotLocation;
                        float DistanceSquared = Diff.X * Diff.X + Diff.Y * Diff.Y + Diff.Z * Diff.Z;
                        if (DistanceSquared < NearestPlayerDistanceSquared)
                        {
                            NearestPlayerDistanceSquared = DistanceSquared;
                            NearestPlayer = Bot->Pawn->Cast<AFortPlayerPawnAthena>();
                        }
                    }
                }
                
                bool bEnemyNearby = (NearestPlayer && NearestPlayerDistanceSquared < 2250000.0f); 
                
                bool bHasGun = false;
                for (const auto& Entry : BotController->Inventory->Inventory.ReplicatedEntries)
                {
                    if (Entry.ItemDefinition && !Entry.ItemDefinition->IsA(UFortWeaponMeleeItemDefinition::StaticClass()))
                    {
                        bHasGun = true;
                        break;
                    }
                }
                
                if (bEnemyNearby && bHasGun)
                {
                    float DistanceToTarget = sqrtf(NearestPlayerDistanceSquared);
                    
                    if (DistanceToTarget > 2000.0f)
                    {
                        BotController->MoveToActor(NearestPlayer, 1500.0f, true, false, true, nullptr, true);
                        BotPawn->PawnStopFire(0);
                        BotPawn->UnCrouch(false);
                        break;
                    }
                    
                    FVector AimLocation = NearestPlayer->K2_GetActorLocation();
                    int32 MaxOffset = 125;
                    AimLocation.X += UKismetMathLibrary::RandomIntegerInRange(-MaxOffset, MaxOffset);
                    AimLocation.Y += UKismetMathLibrary::RandomIntegerInRange(-MaxOffset, MaxOffset);
                    AimLocation.Z += UKismetMathLibrary::RandomIntegerInRange(-MaxOffset, MaxOffset);
                    BotController->K2_SetFocalPoint(AimLocation);
                    
                    if (NearestPlayer->IsDead() || NearestPlayer->GetHealth() <= 1)
                    {
                        BotController->StopMovement();
                        BotPawn->PawnStopFire(0);
                        BotPawn->UnCrouch(false);
                        break;
                    }
                    
                    if (DistanceToTarget > 1500.0f)
                    {
                        BotController->MoveToActor(NearestPlayer, 800.0f, true, false, true, nullptr, true);
                        BotPawn->UnCrouch(false);
                        BotPawn->PawnStopFire(0);
                    }
                    else if (BotController->LineOfSightTo(NearestPlayer, FVector{}, true))
                    {
                        FVector Velocity = BotPawn->GetVelocity();
                        float SpeedSquared = Velocity.X * Velocity.X + Velocity.Y * Velocity.Y + Velocity.Z * Velocity.Z;
                        
                        if (DistanceToTarget <= 500.0f && SpeedSquared < 2500.0f)
                        {
                            if (UKismetMathLibrary::RandomBoolWithWeight(0.3f)) BotPawn->Crouch(false);
                            else BotPawn->UnCrouch(false);
                        }
                        else BotPawn->UnCrouch(false);
                        
                        bool bIsGunEquipped = false;
                        if (BotPawn->CurrentWeapon && BotPawn->CurrentWeapon->WeaponData)
                        {
                            bIsGunEquipped = !BotPawn->CurrentWeapon->WeaponData->IsA(UFortWeaponMeleeItemDefinition::StaticClass());
                        }
                        
                        if (bIsGunEquipped)
                        {
                            if (DistanceToTarget > 500.0f) BotController->MoveToActor(NearestPlayer, 400.0f, true, false, true, nullptr, true);
                            else BotController->StopMovement();
                            
                            if (UKismetMathLibrary::RandomBoolWithWeight(0.75f)) BotPawn->PawnStartFire(0);
                            else BotPawn->PawnStopFire(0);
                        }
                        else
                        {
                            BotPawn->PawnStopFire(0);
                            BotController->MoveToActor(NearestPlayer, 200.0f, true, false, true, nullptr, true);
                        }
                    }
                    else
                    {
                        BotController->MoveToActor(NearestPlayer, 200.0f, true, false, true, nullptr, true);
                        BotPawn->PawnStopFire(0);
                        BotPawn->UnCrouch(false);
                    }
                }
                else if (CachedGameState->SafeZoneIndicator)
                {
                    FVector SafeZoneCenter = CachedGameState->SafeZoneIndicator->NextCenter;
                    float SafeZoneRadius = CachedGameState->SafeZoneIndicator->NextRadius;
                    FVector Diff = BotLocation - SafeZoneCenter;
                    float DistanceToSafeZone = sqrtf(Diff.X * Diff.X + Diff.Y * Diff.Y + Diff.Z * Diff.Z);
                    
                    if (DistanceToSafeZone > SafeZoneRadius)
                    {
                        BotController->MoveToLocation(SafeZoneCenter, SafeZoneRadius, true, false, false, true, nullptr, true);
                    }
                }
            }
            break;
            
        default:
            break;
        }

        if (!bIsSkydiving && bIsMovingOnGround)
        {
            static TArray<AActor*> PickupArray;
            static TArray<AActor*> ChestArray;
            static auto ChestClass = Runtime::StaticLoadObject<UClass>("/Game/Building/ActorBlueprints/Containers/Tiered_Chest_Athena.Tiered_Chest_Athena_C");
            
            if (PickupArray.Num() == 0)
            {
                UGameplayStatics::GetDefaultObj()->GetAllActorsOfClass(CachedWorld, AFortPickupAthena::StaticClass(), &PickupArray);
            }
            
            if (ChestArray.Num() == 0)
            {
                UGameplayStatics::GetDefaultObj()->GetAllActorsOfClass(CachedWorld, ChestClass, &ChestArray);
            }
            
            AFortPickupAthena* NearestPickup = nullptr;
            ABuildingActor* NearestChest = nullptr;
            float NearestPickupDistanceSquared = FLT_MAX;
            float NearestChestDistanceSquared = FLT_MAX;
            
            for (AActor* Actor : PickupArray)
            {
                FVector Diff = Actor->K2_GetActorLocation() - BotLocation;
                float DistanceSquared = Diff.X * Diff.X + Diff.Y * Diff.Y + Diff.Z * Diff.Z;
                if (DistanceSquared < NearestPickupDistanceSquared)
                {
                    NearestPickupDistanceSquared = DistanceSquared;
                    NearestPickup = Actor->Cast<AFortPickupAthena>();
                }
            }
            
            for (AActor* Actor : ChestArray)
            {
                FVector Diff = Actor->K2_GetActorLocation() - BotLocation;
                float DistanceSquared = Diff.X * Diff.X + Diff.Y * Diff.Y + Diff.Z * Diff.Z;
                if (DistanceSquared < NearestChestDistanceSquared)
                {
                    NearestChestDistanceSquared = DistanceSquared;
                    NearestChest = Actor->Cast<ABuildingActor>();
                }
            }
            
            if (NearestPickup && (!NearestChest || NearestPickupDistanceSquared < NearestChestDistanceSquared))
            {
                float DistanceToPickup = sqrtf(NearestPickupDistanceSquared);
                
                if (DistanceToPickup <= 200.0f)
                {
                    bool bIsWeaponPickup = false;
                    if (NearestPickup->PrimaryPickupItemEntry.ItemDefinition)
                    {
                        bIsWeaponPickup = NearestPickup->PrimaryPickupItemEntry.ItemDefinition->IsA<UFortWeaponItemDefinition>();
                    }
                    
                    BotPawn->ServerHandlePickup(NearestPickup, 0.4f, FVector{}, true);
                    
                    if (bIsWeaponPickup)
                    {
                        for (int32 j = BotController->Inventory->Inventory.ItemInstances.Num() - 1; j >= 0; j--)
                        {
                            auto ItemInstance = BotController->Inventory->Inventory.ItemInstances[j];
                            if (ItemInstance && ItemInstance->ItemEntry.ItemDefinition && 
                                !ItemInstance->ItemEntry.ItemDefinition->IsA(UFortWeaponMeleeItemDefinition::StaticClass()))
                            {
                                BotController->EquipWeapon(ItemInstance);
                                break;
                            }
                        }
                    }
                }
                else
                {
                    BotController->MoveToActor(NearestPickup, 0, true, false, true, nullptr, true);
                    FVector Velocity = BotPawn->GetVelocity();
                    float SpeedSquared = Velocity.X * Velocity.X + Velocity.Y * Velocity.Y + Velocity.Z * Velocity.Z;
                    if (SpeedSquared < 25.0f) 
                    {
                        FVector ForwardDirection = BotPawn->GetActorForwardVector();
                        ForwardDirection.Z = 0.0f;
                        ForwardDirection = ForwardDirection.GetNormalized();
                        BotPawn->AddMovementInput(ForwardDirection, 1.0f, true);
                    }
                }
            }
 else if (NearestChest)
            {
                ABuildingContainer* Container = NearestChest->Cast<ABuildingContainer>();
                if (Container && !Container->bAlreadySearched && NearestChest->GetHealth() > 0)
                {
                    float DistanceToChest = sqrtf(NearestChestDistanceSquared);
                    
                    if (DistanceToChest <= 300.0f)
                    {
                        BotController->StopMovement();
                        BotPawn->PawnStopFire(0);
                        
                        auto interactionIt = BotInteractionTimes.find(BotController);
                        if (interactionIt == BotInteractionTimes.end())
                        {
                            BotPawn->bStartedInteractSearch = true;
                            BotPawn->OnRep_StartedInteractSearch();
                            Container->bAlreadySearched = true;
                            Container->OnRep_bAlreadySearched();
                            BotInteractionTimes[BotController] = CurrentTime;
                            BotTargetChests[BotController] = NearestChest;
                        }
                        else
                        {
                            float InteractionDuration = CurrentTime - interactionIt->second;
                            if (InteractionDuration >= 1.5f)
                            {
                                BotPawn->bStartedInteractSearch = false;
                                BotPawn->OnRep_StartedInteractSearch();
                                BotInteractionTimes.erase(interactionIt);
                                BotTargetChests.erase(BotController);
                            }
                        }
                    }
                    else
                    {
                        auto interactionIt = BotInteractionTimes.find(BotController);
                        if (interactionIt != BotInteractionTimes.end())
                        {
                            BotPawn->bStartedInteractSearch = false;
                            BotPawn->OnRep_StartedInteractSearch();
                            BotInteractionTimes.erase(interactionIt);
                        }
                        
                        BotController->MoveToActor(NearestChest, 250.0f, true, false, true, nullptr, true);
                        BotPawn->PawnStopFire(0);
                        BotTargetChests[BotController] = NearestChest;
                    }
                }
            }
        }
    }
}

void FortAthenaAI::ApplyGCPatches() {
    auto patchBytes = [&](uintptr_t start, size_t count) {
        for (size_t i = 0; i < count; i++) {
            Runtime::Patch(IMAGEBASE + start + i, 0x90);
        }
    };
    
    Runtime::Patch(IMAGEBASE + 0x60BDE22, 0xEB);
    Runtime::Patch(IMAGEBASE + 0x60AE84E, 0x90);
    Runtime::Patch(IMAGEBASE + 0x60AE86D, 0x90);
    Runtime::Patch(IMAGEBASE + 0x60AE881, 0x90);
    Runtime::Patch(IMAGEBASE + 0x60AE8A0, 0x90);
    patchBytes(0x60AE8A8, 4);
    patchBytes(0x60AE8B0, 4);
    patchBytes(0x60AE8B8, 2);
    patchBytes(0x60AE920, 7);
    patchBytes(0x60AE92A, 2);
    Runtime::Patch(IMAGEBASE + 0x60AE93C, 0x90);
    patchBytes(0x60AE9B5, 3);
    patchBytes(0x60AE950, 32); 
    patchBytes(0x60AE99C, 10); 
    patchBytes(0x60AE9A6, 10);
    patchBytes(0x60AE9B0, 5);  
    patchBytes(0x60AE999, 6);
    patchBytes(0x60AE970, 20); 
    patchBytes(0x60AE984, 15);
    patchBytes(0x60AE93E, 8);  
    patchBytes(0x60AE968, 8);  
    patchBytes(0x60AE977, 10); 
    patchBytes(0x60AE980, 15); 
    patchBytes(0x60AEA00, 50); 
    patchBytes(0x60AE99C, 10);
    patchBytes(0x60AE8CC, 20);
    patchBytes(0x60AE8E0, 40);
    patchBytes(0x60AE907, 20);
    patchBytes(0x60AE914, 12);
    Runtime::Patch(IMAGEBASE + 0x60AE914, 0x90); 
    Runtime::Patch(IMAGEBASE + 0x60AE915, 0x90);
    Runtime::Patch(IMAGEBASE + 0x60AE916, 0x90);
    patchBytes(0x60AE927, 20);
    patchBytes(0x60AE93B, 15);
    patchBytes(0x60ae993, 20);
    patchBytes(0x60AE9B5, 20);
    patchBytes(0x60ae9c9, 20);
    patchBytes(0x60ae9df, 30);
    patchBytes(0x60ae9fd, 25);
    patchBytes(0x60AEA30, 25);
    patchBytes(0x60AEA49, 25);
    patchBytes(0x60AEA66, 25);
    patchBytes(0x60AE9DD, 25);
    Runtime::Patch(IMAGEBASE + 0x60A2660, 0xC3);
    Runtime::Patch(IMAGEBASE + 0x60AB390, 0xC3);
    Runtime::Patch(IMAGEBASE + 0x60BDAE0, 0xC3);
    Runtime::Patch(IMAGEBASE + 0x12FAEAC, 0xC3);
}

void FortAthenaAI::OnPawnAISpawned(long long controllermayb, AFortAIPawn* Pawn)
{
    static bool bFirst = false;
    if (!bFirst)
    {
        ApplyGCPatches();
        bFirst = true;
    }
    
    bTick = true;
    auto PlayerController = Pawn->Controller->Cast<AFortAthenaAIBotController>();
    if (!PlayerController || !Pawn) return;
    BotControllers.Add(PlayerController);
    TArray<AActor*> PlayerStarts;
    static TArray<AActor*> VehicleStarts;
    
    for (size_t i = 0; i < FortGameModeAthena::Dances.Num(); i++)
    {
        PlayerController->CosmeticLoadoutBC.Dances.Add(FortGameModeAthena::Dances[i]);
    }
    
    if (PlayerStarts.Num() == 0) {
        UGameplayStatics::GetAllActorsOfClass(UWorld::GetWorld(), AFortAthenaLivingWorldStaticPointProvider::StaticClass(), &PlayerStarts);
    }
    
    if (VehicleStarts.Num() == 0) {
        UGameplayStatics::GetAllActorsOfClass(UWorld::GetWorld(), AFortAthenaVehicleSpawner::StaticClass(), &VehicleStarts);
    }
    
    AActor* SpawnLocator = nullptr;
    FVector NewLocation;
    int32 MaxAttempts = 10;
    int32 Attempts = 0;
    bool bFoundValidLocation = false;
    
    TArray<AActor*>* CurrentSpawnArray = &PlayerStarts;
    
    while (!bFoundValidLocation && Attempts < MaxAttempts) {
        if (CurrentSpawnArray->Num() == 0) {
            if (CurrentSpawnArray == &PlayerStarts && VehicleStarts.Num() > 0) {
                CurrentSpawnArray = &VehicleStarts;
                continue;
            } else {
                break;
            }
        }
        
        SpawnLocator = (*CurrentSpawnArray)[UKismetMathLibrary::RandomIntegerInRange(0, CurrentSpawnArray->Num() - 1)];
        NewLocation = SpawnLocator->K2_GetActorLocation();
        NewLocation.Z += 250;
        
        bool bLocationUsed = false;
        for (const FVector& UsedLocation : AILocations) {
            FVector Diff = UsedLocation - NewLocation;
            float Distance = sqrtf(Diff.X * Diff.X + Diff.Y * Diff.Y + Diff.Z * Diff.Z);
            if (Distance < 100.0f) {
                bLocationUsed = true;
                break;
            }
        }
        
        if (!bLocationUsed) {
            bFoundValidLocation = true;
        } else {
            Attempts++;
            
            if (Attempts >= PlayerStarts.Num() && CurrentSpawnArray == &PlayerStarts && VehicleStarts.Num() > 0) {
                CurrentSpawnArray = &VehicleStarts;
                Attempts = 0;
            }
            else if (Attempts >= (PlayerStarts.Num() + VehicleStarts.Num())) {
                AILocations.Clear();
                Attempts = 0;
                CurrentSpawnArray = &PlayerStarts;
            }
        }
    }
    
    if (!bFoundValidLocation) {
        if (PlayerStarts.Num() > 0) {
            SpawnLocator = PlayerStarts[UKismetMathLibrary::RandomIntegerInRange(0, PlayerStarts.Num() - 1)];
        } else if (VehicleStarts.Num() > 0) {
            SpawnLocator = VehicleStarts[UKismetMathLibrary::RandomIntegerInRange(0, VehicleStarts.Num() - 1)];
        }
        
        if (SpawnLocator) {
            NewLocation = SpawnLocator->K2_GetActorLocation();
            NewLocation.Z += 250;
            NewLocation.Y += 1350;
            NewLocation.X += 1350;
        }
    }

const std::vector<const wchar_t*> RandomNames = { L"darkBeast&", L"007Витек", L"0mn1v0r378", L"1337Sk1lz", L"1Forest120", L"1eyedInvent0r", L"1Такой", L"240KMH", L"25_wütende_Affen", L"2Xtrouble13", L"2joãozinho_bh2", L"2sweaty23", L"360NoScoper29718", L"360walkaway", L"404Zurco", L"42Wow47", L"44Sedano44", L"4Regionals", L"4tnite4ever15", L"5HoleSniper", L"5boysindahouse", L"5p4cc07u770", L"688.Hitman", L"8BallWasHere", L"9000Hippos", L"90cranker7", L"90sRunner", L"9Яков", L"A Sweaty Dog", L"ADudeNamedPhil", L"AGenuineHuman", L"AGoodOmen", L"ALLCAPS67", L"APeelySmoothie", L"A_Juke9", L"Abaddon74", L"AbraKadaver01", L"ActivateFail", L"Afuegonski71563", L"AggroHamster59", L"Agoraphone-8", L"Agua_Cat", L"Ahat4aMouse", L"Aim Like Idaho", L"AlbaThor300", L"Albacore6", L"AleXandre2k1", L"AligatorPear", L"AllTheCandy", L"Allsmyles:D", L"AlmaPura95", L"AlpacaDaSorte", L"AlphaPlayer34517", L"Alternative74", L"Alvaritooooh", L"AlwaysOnTime38", L"Amanda9938643", L"Ambrosia0", L"AmpleBlindspot", L"AngelEye30", L"Angrification", L"AngryDuck51", L"AngryMiau", L"AngryRabbit9", L"AngryRoommate10", L"Anonymutt", L"AplastaBravas", L"Aplastafritas", L"Apricot661", L"Archibard11", L"Arclite28", L"ArcticAndroid", L"Arczi80408", L"Argathus", L"Armstrong78", L"Arrigoni347", L"Asi_Portakal", L"AtTheBeach321", L"AthenaOrApollo", L"Atomizer5", L"AttackOLantern", L"Avlry", L"AyeBall23", L"Ayıdoğan_19", L"BLTZ_Edgadot", L"BONES_GT4-42", L"BabySeahorse81", L"Back2Work61", L"BadKahuna94", L"Baethal", L"Bag0Hammers", L"BagelBoy82", L"Bagigio_99", L"BaguettePower75", L"BaguetteWarrior11485", L"Balefire81", L"BananaPastrami", L"Banandana82", L"Barktooth81", L"Bartolone811", L"BatTacos", L"BattleHammer7", L"BeRooted", L"BearPuns55", L"BeeHive7", L"Beebitme", L"BeefSupreme35", L"BeepGoesBeep", L"BehindYou60", L"Belltop", L"BellyFlop40", L"Beneventoale", L"BertIsNice", L"BestDoggo83", L"BestRegards81", L"Best_Llama_Ever", L"BetaChampion", L"BewareTheGOAT", L"BigBuddy15", L"BillyBrilliant23", L"BillysMom17", L"BioDragoon", L"BitOJoy", L"BitterSecret", L"BlackCat61", L"Blackboy03", L"Blackjack31", L"BlackkDW", L"Blastan000000bz", L"BlaukrautbleibtBlaukraut", L"BlindCat47", L"BlinkImGone44", L"BlipBlap53", L"Blizzardbeard77", L"Blueberry1002", L"BoatRider10", L"BoatingIsLife", L"BobDobaleena", L"BobsUrUncle71", L"Bobtimus", L"Bohun15", L"BoldPrediction", L"Bongodrum010", L"BonyHumans", L"BoogieKing85", L"Boomstick59", L"BootThisUp256", L"BootifulSnow", L"BorisBqn07", L"BorisTheGreat37", L"BossBoi20", L"Boss_princess_10", L"BotheredBud1", L"Bottellonssio89", L"Botterino55", L"BowenCactus", L"BoxOfGoblins", L"BraddleRoyale80", L"BrainInvader", L"Brainshocked0", L"Brajanek61598", L"BrandNew47", L"BraunyBanana", L"BravasHazard", L"BreadSandwich42", L"BreakerBreaker58", L"BridgeBuilder87", L"Bro2Max", L"BroSincerely", L"BrokenRecord26", L"Brometheus52", L"Bronson66", L"Bronwyn82199", L"Brotato3131313", L"Brummibernd", L"Brun01567996", L"BrutalNoodle91", L"Brutalis42", L"BubbleDragons", L"BubbleHunter22", L"Bubbles41", L"BubblyFalcon", L"BuddyGuy9518", L"Buffering5", L"BumbleB3ar", L"Bundledbats", L"Buongiorno Rega", L"BurgerGuy1011", L"BushCamper2477", L"BusinessJoe", L"ButchSquire", L"Butinator6582", L"ButterKid24", L"ButternutQuash", L"C O L F Z Y", L"C-Block54", L"CGCMcasone", L"CKiLeLionMtnt", L"CactusDad80", L"CafeDave58", L"Camion4493015", L"CandyPlumber", L"Cannonball86", L"CannotDo42", L"CantHearYou3", L"CantTouchMe67", L"CapivaraCuritibana", L"CaplassTigreBianca38287", L"CaptainKiernan", L"CaptainSakapusse", L"Carcrusher94", L"CarnavalPop", L"CarneAsideOf", L"CarpMedley", L"Carroarmato92", L"Caspian79", L"Cathode57", L"CatsClause", L"Caveman59", L"Centice49", L"Ces87Lasagna", L"Ch0cOpaup", L"Ch0pp3r66", L"ChArter52", L"Channel2659", L"CharmedImSure85", L"Chaseml2012", L"Cheese10128", L"Chef86413", L"CherubTree", L"ChestOfFault", L"Chickaboom64324", L"ChickenFarmer17", L"ChiliDog87", L"ChillMono", L"Chimuelopr0", L"Chipper70", L"Chorizo1337", L"Chronicled5", L"Chronolink24", L"Chug_Brigade", L"Cihy_PL", L"ClaudiusCamillus", L"Cleopatra30", L"CleverPanda91", L"CleverPun92", L"CliffyPrawn2431", L"CocoMarySRL", L"CoffeeFueled84", L"ColonelChugJug", L"ColonelFox41", L"ColorfulCoyote", L"ComingForYou19", L"ConstantThorn", L"CopperBottom43", L"CopyKat58", L"Corrosion86", L"Cory jones7897", L"CounterMantra", L"CovertClown95", L"CowJuice92", L"CrabInMyShoe", L"CrabbyBaby71", L"CrazyAlpaca98", L"CrazyJet83", L"CrazyPea96", L"CrepeSalad", L"Crestfallen64", L"CrocodileBard", L"CruiseOn", L"CrumbBum91", L"Crypt1c60", L"CryptoDancer", L"CtrlAltDeleted94", L"Curveball20", L"CyberWolf26", L"CyborgMelon", L"CyborgWalrus6", L"D0mb1l1P4nd4", L"D34THBR1NG3R12", L"D3m0nk3y56", L"DJHoneybun", L"DJLightning85", L"Damarus83", L"DanIsHere50", L"DangerLeopard", L"DangerZero32", L"DanglingKeys", L"DarioAvaro", L"DarkTarget12", L"DarlingSnail", L"Dawson201", L"Deadly_Sparkles", L"DeepStealth", L"DefiantGerbil", L"DekesNdangles", L"DeluxeDino18", L"DemonOnWheels", L"DerBallermann01", L"DerUnglaublicheJustin", L"Der_Eismann12", L"Dessloch52", L"Destrukteur03", L"DestruyeBravas", L"DestruyenFritas", L"Dialect4538", L"DiamondQuartz78", L"DickeWumme01", L"Dimitra66", L"Dinosaur4Hire", L"DiplomasızDoktor", L"DisIsMatt", L"Disconnect21", L"Divisor78", L"DoUeven84", L"Docker13000", L"DoctorGungHo", L"DoctorLobby92", L"Doilies4Days", L"Dominator25", L"DoomCrow74", L"Dos-pasitos", L"DoubleBlitz52", L"DoubleDaring", L"DoubleDuel75", L"DoublePinpoint", L"DoublePumpkin78", L"DoubleRainbow96", L"Doyourdishes33", L"DrPlanet", L"DrPlants40", L"DrQuikMaths", L"Drachenfeuer63", L"Draconis_Sanguinis", L"DramaAlert5", L"DreamDog18", L"Dreamdunker", L"Drekorig97", L"Drimacus7", L"DrumGunnar", L"Drölf01", L"Dunkball96", L"DzielnyPacjent_", L"Dziubas324", L"Döner-macht-schöner", L"EarOfCorn1010", L"EdgeGoose", L"Eggwithnosalt", L"El-duende-Samez87", L"ElMata6698", L"ElPitchoune2005", L"ElPollo85", L"El_Pr098", L"El_mejor_de_casa", L"Elbain89355", L"ElderFly13", L"ElectricKitten12", L"ElegantBeast39", L"ElfiDiCastagna", L"Elftastic", L"Emlich1Postich", L"EndlessMike52", L"ErGabbedano95", L"ErdbeertörtchenxD", L"Erraatic27", L"Eubanker555", L"EvilJonesy12", L"Exhale34", L"Extrupicio3", L"F1veFruits", L"FacelessPanda56", L"Fall3nSlasher", L"FallingInStyle86", L"FanatykKaszanki", L"FancyFingers87", L"FancyPumpkin87", L"FantasyCruz98", L"Faraleth90", L"Fausto771", L"FauxFeathers", L"FavoriteFlavor45", L"Faze_ZANY4", L"Fearmaster62", L"FeasibleWeasel80", L"Fen0Men02", L"FenderBlender7", L"FickleKnight20", L"Fictionpoint", L"FightinFishBoy", L"FinlessShark", L"Finreah43721", L"FireCheeks56", L"FireDynasty68", L"Firewall4", L"FishWithLungs27", L"FishermanJoe86", L"FishingEvryDay", L"FlamingoGuru", L"FlankTheTank", L"FlavorCapitan", L"FlawlessGame", L"FlimsyGoat", L"FlossPatrol82", L"Fluffy12229", L"FluffyMuffin8", L"FluffySardine", L"Flyingfender", L"FootBarn", L"FootballDay", L"Forbidden60", L"ForeverCacciucco", L"Forge62018", L"ForkAndKnife17", L"ForkSpoonKnife42", L"ForksNSporks", L"ForlornMorning", L"ForsakenVoyage", L"FortGoodNite43", L"Fortifiable", L"FortniteKid34558", L"Frediculous20", L"FreeCookies", L"FreeMinded49", L"Freefire63", L"FreshFish71", L"Freylis21", L"FriendlySniper27", L"FrogSpawn42", L"FrogTheCat18", L"FromageSauvage15026", L"Frostbitten86", L"FroyoLicker", L"Frutilla_80", L"FunSized86", L"FunkLogic17", L"FunkyFresh1349", L"FuriousBug50", L"FusilliTime", L"FuzzyPickl3s", L"Fußballfreak2003", L"G3rard0_313", L"Gaargod55", L"GalaxyBrain77", L"GameWinnerz87", L"GamerGreat30", L"Gandolfoilbianco", L"Gangsta_Boi01", L"GardenDolphin", L"Gatordile81", L"Gearhead46", L"Geckolord1234", L"GeoForts", L"Gerard2par289828", L"GerbilTrapeze", L"GermoglioDiSole", L"GetScoped92", L"GhostChicken12", L"GhostColour6", L"GiaPuppy", L"GiantDaisy", L"GigaWatt10k", L"Gigabyte51", L"GimmeCrisps", L"GimmeMoar", L"Giuseppina71", L"GiusyLove212", L"Gizmoblock", L"Gkublok13", L"Glamour67", L"GlassCannister", L"GlitterMantis", L"GloatingEmu", L"Glopazoid", L"Gloriainfinita", L"GlowBeetle41", L"GnomeOverlord", L"GnomeRider16", L"GoblinSelfie", L"Going4Gold17", L"GoldenCardamom", L"GoldenMage12", L"GoldenManatee6", L"GoldenOctopus0", L"Goldie971", L"GolfVoid", L"GoneFishin15", L"GoodDawg13", L"GoodIRL", L"GoodRobin6", L"Gooddoggo80", L"Goosezilla13", L"GotHeartburn", L"GradedOnACurve", L"GranManzo", L"Grandma40", L"GrannyGunner3", L"GreasyGoal82", L"GreatGriffin28", L"Greeble49703", L"Greedy33", L"GreenGag52", L"Gregbibiche7", L"Gridl0cked", L"GrimRanger72", L"GrumbleofPugs6", L"Guacamoldy7", L"GuardianHeart4", L"Guasón-de-la-Noche94", L"GuessWhat23", L"GunGoesPewPew38", L"GunShowTickets", L"Gurshwunner", L"Gwen_A_Du", L"H1pC0c0nut", L"HAFkotten", L"HaHaHeeHee73", L"HaaalpMe", L"HakerBonzo66831", L"HalfEatenPizza82", L"HamsterTaxi", L"HandsomeLemon34", L"HangryBuddy", L"Happy2Bhere39", L"HappyMelon50", L"HashTagonistic", L"Hashbrown31", L"HashtagToad57", L"Haszczak32", L"HawkWrath74", L"HazardousPaste", L"HeavyGionny", L"Heavygatto", L"Hekka_tombe", L"HeliumHog", L"Helix1_1", L"HelloMyDude54", L"HelloPapaguena", L"Here4Dancing", L"HermitCrab26", L"HeroicHealer71", L"Herz-und-Seele", L"Hevymeddle", L"HeyThereFriend81", L"HippoMagician", L"Hiveminder97", L"HogHog28", L"HollowBrick5", L"Hollywood70", L"HomeSkillet95", L"Hoodwinked12", L"HoorayBeets", L"HopOnDown20", L"HoraCurka53891", L"Horse4227", L"HotelBlankets", L"HowAreMy90s", L"Howitzer98", L"HubcapDonuts", L"Hydrohawk7", L"HyenaBrigade", L"IAmW4t3r", L"IGotSticks85", L"IGottaGoToBed", L"IHateBacon35", L"IHaveFullBrick", L"IHaveFullMetal", L"ISeeCiabatta", L"IamPizza5", L"IceFork43", L"IchKannNichLesen", L"Ichthys25", L"IckyWombat", L"IhaveAGoodElo", L"ImFam0us24", L"ImGonnaWin2234", L"ImReallyADog76", L"ImmortalMango66", L"Inaffidabile222", L"InfinityPigeon66", L"InflatedCouch", L"Initialize0", L"InnoScent24", L"InsideAgent", L"IntoTheOcean", L"InverseUnicorn95", L"IronBoss86", L"IronHype58", L"IronMade20", L"Irontide57", L"IrritatedIris", L"IsBruceHome", L"IsOnlyGame12", L"IvanDude0001", L"J005ek1", L"JackalViper", L"Jacqueline_die_Queen", L"JaiFaimJaiSoif", L"JakeTheSnake7770", L"JanSerce67", L"JasioKlucha", L"JasonPWright", L"JebidiahSparks", L"JellyBeats81", L"JestemHardkorem31515", L"JewelOfWisdom", L"JimmyIsOnFire97", L"Joelemarsouin", L"JokeFountain", L"Jokeman258", L"Joker8926", L"JollyGoat46", L"JonesyForever35", L"JonesyWannabe46", L"JonnyTheKid52", L"JoyRJ6420", L"JoyxxxRJ", L"João_SP", L"JumpyMcJump64", L"JungleProwler25", L"JustABitEpic", L"JustAnotherPro42", L"JustBuster73", L"JustSugar85", L"JusteUnBrieDoux28266", L"Juxtapose48", L"KafadanHeadshot1", L"KarpZMilicza", L"Kartoffel_skillz", L"KatKat200239", L"Katil Kene01", L"KeepScrolling95", L"KenCrunch", L"Keviiinn075", L"KeyFlamingo", L"KeyboardKing32", L"KimchiFighter13", L"KingFlexor", L"KingHitttt222", L"KingKevin01234", L"KingKoala82", L"KingOfFudge", L"KingToucan2", L"KittyCat80", L"Klu3ツ", L"Knowaguy", L"Kokoreç_Kafa", L"KowalskiDariusz2", L"Kragoth93", L"KralKobra12312433", L"KralKobra1235", L"Krasser_Babo", L"Kregore73", L"KroissantFatal", L"Krzychhh", L"Käsestulle27", L"Kıllı ÖrümJack", L"L4mboZ3ta", L"LaCorsaDellaFoglia", L"LacasadeBangkok", L"LadyLuck75", L"LadyMarinaite", L"LadyValentina79947", L"LaidBackBeats", L"Lallamaquellama1", L"Lallamaquellama2", L"LambFury", L"Landsnail80", L"Lapinou65194", L"LarsTheKid25", L"Laserfrog44", L"LavaHound68", L"LazyLlama7", L"LeTueurDesBois7", L"LeetGamer87", L"LegolasAmoreMio", L"LeonLP78511", L"Leoz1n61577", L"LetsBePals23", L"LewtGoblin7", L"Lexington90", L"Lh@amaLhoc@", L"Liftoff36", L"Lightsp33d79", L"LilBandit94", L"LilGrande56", L"LilJ_GONA_KillU", L"LilMeowMeow50", L"LittlePidgeon", L"Lizardfish49", L"LlamaSpecialist0", L"LobbyBound43", L"LootTrooper51", L"LordHamburguesa1", L"LordHamburguesa2", L"LostYeti57", L"LousyCentaur", L"LovelyLemur", L"LuckyLadybug65", L"LuckyNumber4279", L"Lulabyebye", L"M0arMinutes", L"M1st3r0wn3r", L"M_I_E_T_3_K", L"Machinist2004", L"Maciek11PL", L"Maczetaaa30552", L"MadBrad50", L"Mad_Eagle01", L"MadameIrma", L"MagicJackie8", L"MagicQuail", L"Magnolia62888", L"MaicolWin1", L"MaisVoyonsDont", L"MajesticMutant", L"MajorProdigy51", L"MajorYeeter", L"Makasatarrr", L"Makreth4", L"MalaMonni", L"Malakai96", L"Mandible13", L"MangeDlaPoutine", L"MangeurDePommes13", L"MangolinoPilo", L"ManiacMeerkat49", L"Mannara2000", L"Manwell65", L"Marasma800", L"MarathonWalker", L"Marchewa3203", L"Marco200033274", L"MarineDog54", L"Marionette84", L"MarlotAzur", L"MarrulleroHD", L"Martittaaa95541", L"Mascot2458", L"Mati9915429", L"MatiaZ 60 ping", L"MatteBest99", L"Max_MouskeTer", L"Maximum1897", L"MaximumBro3", L"MaximumMad53", L"MaximusIon59", L"MaybeNot40", L"Mayonnaise48", L"MayorMVP", L"McCucumber71", L"McLawnmower91", L"MeLlamoJefe76", L"MeanSardine", L"MegaYeet98", L"Megacrash21", L"MemoryGobbler", L"Memphis31", L"MeowMeow38", L"Merida-the-Brave", L"Mery91Raul", L"Meshdaddy85", L"Meshuncle", L"MesserePanettone", L"MettwurstMeister12", L"MidnightScar26", L"MightyMonkfish", L"MightySobek", L"MilesRomero", L"Mimipariche", L"Minionistheway", L"MintElephant26", L"MissK921", L"MissedJumpshot", L"Mission1536", L"MisterAngus000", L"MisterMosquito0", L"MisterTaboo", L"MistikMaymun1", L"MistrzDrugiegoPL", L"MitDemMesser", L"MoaLaFrite", L"Moa_Samoa123", L"MondayMourning82", L"MongLason", L"Monkeyking17", L"MonkyBanan2002", L"Monolith95", L"MoonWizard76", L"MooseRampage", L"MorderczaKaszanka", L"MoreOfTheSame", L"MorninWaffles", L"Morszczyn53033", L"Mountain83", L"Mouthful95", L"MrBurgers39", L"MrDupont3090", L"MrKompetenz24728", L"MrPatatafrita", L"MrPiumPium", L"MsFroggy123", L"MuddyBoots7", L"MutantGecko7", L"Muzonun Kabuğu", L"MyNameIsHelga15", L"MysteryMan79", L"MysterySad", L"MánuMázinha", L"Mánu_Mázinha", L"N0nDa1ry", L"N0sc0pe1337", L"NAJLEPSZYW2018", L"Naibaf981", L"NameWarVergeben2", L"Nanochunks", L"NarEşkisi1", L"Nashtyboy67", L"NatMat33300", L"NavyQuail", L"NegativeNight7", L"NeoDynamic", L"NeoHero4", L"NeonSalmon", L"Nickolai62", L"Nocturne9964", L"NocturnePatrol", L"NomnomCarver", L"NonCarbon8", L"NoodleSoup83", L"NotAPalindrome38", L"NotDefaultPlayer", L"NotMyLasagna18", L"Notatest22", L"NullAndVoid58", L"Number141", L"Numbers789", L"NumeroDos28", L"Nuotare_Via", L"OblongWidget", L"OddComplex85", L"Odile2Ray8510", L"OgniomistrzJan", L"OldWaterBottle28", L"OleReliable78", L"Olliethelandlord", L"OmeletteDuFromage", L"OneGlimpse87", L"OneMillion17", L"OneMillionAnts24", L"OnetrickWonder64", L"OnlyMust4rd", L"OpenSeason23", L"OpenShutCase", L"Ophelia66", L"Oracle_panda", L"OrangeTango33", L"OrganikFasulye", L"Othello54", L"Ouboudah25", L"Overtime46", L"OxfordCommas", L"PLZST0P75", L"PaLyANChO", L"PaTaTeS_KaFa3", L"PaccaBoy8000", L"PanFarfocel", L"PandinoSuperstar", L"PanicButton47", L"Panzabirra98", L"PapaJimbo9", L"PapaParadise82", L"Paracord", L"ParanoidCactus", L"ParmesanPeyniri1", L"ParmesanPeyniri24147", L"Patapouf_Boss", L"PatatasHazard", L"PatatasScope", L"PatatinoSalvahe", L"PebbleSpider", L"PeelyDeservedBetter", L"Pembe_Örümcek", L"PepperTaxi", L"PerpleXed79", L"Pescatore_2", L"PeskyInfant", L"PeterUnlustig55089", L"Petrarca_aveva_ragione", L"Phorgas", L"PickaxeUAQ", L"Pickles60", L"PierluigiCoiSoldi", L"Pinnacle6", L"Pippettoloscherzetto", L"PirateWizard22", L"PizzaKetchupAnanas", L"PizzaUnic0rn", L"PlasticBullets62", L"PlatinumPony", L"PlayOnRepeat", L"Playmaker365", L"PlzBeNiceToMe", L"PoachedPepper", L"PopNLock7", L"PopcornSalt3", L"PortaSniper", L"PortableOx", L"PositiveFeels", L"PotatoCupid", L"PotsNPans39", L"Poule_d0", L"PowerFlank", L"Pr0K1ller07", L"Pr0K1ller08", L"PrancingPwnee", L"PrimeSystem", L"Primefall44", L"Primetime71", L"PrinceWombat", L"PrincessImp", L"Principessa9832888", L"Prisoner19A", L"ProdigioLatino", L"Przemek2302", L"PsyonicOx", L"PumpkinKnight83", L"PuppyDance9", L"PureBacon94", L"PureSneak92", L"PurpleCrayon85", L"PurpleRocks99", L"QWERTYb0ss", L"Quack4Bread", L"QuadAlex13", L"QuantumFig", L"QuartetUltra", L"QueenBeet74", L"R00kMine6", L"R0ckStar5", L"RabbitKicks", L"Racoon808", L"RafaleNextGen", L"RagePower81", L"Railatan65466", L"RainbowZebra36", L"Rainmaker67", L"RamarroMarrone11528", L"Ramp4ge71", L"Ramsbottle", L"RandoDog73", L"RandomTyp28162", L"RareOrange", L"RatherBFishin0", L"RavensRevenge13", L"Reach4TheSky54", L"RealMisfortune", L"Reaper1487", L"RedFox ϟ", L"RedOrange2240", L"ReginaldoMaccaroni", L"Reinedugaming65094", L"RelaxOkay", L"Renegade53", L"Represent82", L"Reyloveslillyann", L"Rhett5408", L"Riboflavin52", L"Riftmage54", L"Riinos72451", L"RiskyDigits", L"RoarTiger24", L"Robak1lls", L"RocketBoi87", L"Rocking7614", L"Roundhouse47", L"RoyaleCorral", L"RoyaleKing60953", L"Rrrrumba98", L"RudeAwaken1ngz", L"RumbayCumbia", L"RustyShine93", L"RzeliPapom", L"SLUGshot65", L"SMGsRdaBest", L"SPAL_2019", L"SaberPhoenix75", L"Sabretooth67", L"SadTroll94", L"Salamander8910", L"SalemSquid", L"Salocinu", L"SalsaPants36", L"SalsaVerde50", L"SaltySandwich81", L"SandSpider2000", L"Sandra6000", L"Sandwitch90", L"Sapphire59", L"SappyPirate", L"Sarabat92790", L"Sarı_Kavun", L"SassyJazzhands", L"SaucisseMarteau", L"ScaltritiSuperScaltro", L"Schabolub", L"Schali4Lyfe", L"SchockerZocker01", L"Scorpio62", L"ScorpionOne50", L"Scream4Poutine", L"ScrubbyRandall", L"SeagullTamer", L"Seba129107", L"SeeUFriday", L"SeguraMeuHeadshot", L"SergeantSummer", L"SeriousSteve35", L"Sevarog3", L"Seven8Nine93", L"SeñorFiesta60631", L"Shadow74739", L"ShadowArrow58", L"Sharkboy61", L"Shepard52", L"ShieldHorse63", L"ShiniestBovine", L"ShoTTy4Life48", L"ShogunGiraffe", L"Shoot2Thrill25", L"ShootyMcGee40", L"Shotdrop87", L"Shotty2thebody66", L"ShottyBOI1", L"ShrimpHeaven74", L"Shrimpz62", L"SickPapaya", L"SilentBanana17", L"SilentRogue98", L"SilverBear89", L"SilverySliver", L"SimoneSpakky", L"SimplyKraken", L"SimplyTheBest97", L"SirChimera83", L"SirSkillaLot10694", L"SirTricksALot21", L"SixesAndSevens65", L"SizzlinChamp", L"SkarpetMistrz", L"SkeletonMonkey14", L"Skelettosaure5", L"Skyfire85", L"Slammie9", L"SleepyPete56", L"SlickElephant", L"SlothLife16", L"SlurpItUp93", L"SlurpMaster650", L"Sm4tt0", L"Smellwonk", L"SmittenKitten4", L"Smoothie66", L"SmugglerPL", L"Sn00tyMagician", L"Sn1pzChugsmilk", L"SnappedBinkie71", L"SneakyBush9898", L"Sniper36094", L"SniperCharlie92", L"SnipersDelight50", L"SniperzX18623", L"Snowday95", L"SoFastMan", L"SoSweaty63", L"SoggyCookie26", L"SoloSpy86", L"Solocamper8", L"SomethingFishy3", L"SonicComet37", L"SoulIntellect", L"SoulSpecter", L"Soundthealarm18", L"Soytupadre87202", L"Soytuprofe34783", L"SpaceChimp18", L"SpaceLight13", L"SpaceRivers", L"SpaghettiCode77", L"SpaghettiSquad25356", L"SpectrumKnight13", L"SpeedSparrow47", L"SpeedyTheCat98", L"SpiderMitten", L"Splut16159", L"SpokenWard", L"SpookyLeader21", L"SporkMaster20", L"SpringChicken10", L"SquadMaster22", L"SquadUp98", L"Squar3R00t5", L"StaleGrapes", L"StarWarden80", L"StarryGolds", L"StayHydrated41", L"Steeeve89002", L"SteelGoose18", L"Stellardente", L"StepBroZach", L"StickyFingers60", L"Stinger85", L"StoicAlmond", L"StoneDragon61", L"StrangePlant87", L"Street_Machine_d", L"Strider0728", L"StringCheese15", L"SublimeCactus24", L"Subversa39", L"Sugartech", L"Sundown57", L"SuperCandyGurl77", L"SuperDogCat43", L"SuperMati58047", L"SuperPoshGrape", L"SuperWygar", L"SurfRider10146", L"Swabbie23", L"SwampJackal", L"SwampRhino", L"SweetPenguin16", L"SydneyCinderellaSmart", L"Syrupmancer", L"TAgYOuRIt9", L"TKN_GAMER_22", L"TLDR4life", L"TPB HEISENBERG", L"TaNiWhAHaRd", L"TacoArmada", L"TacoHands33", L"Tacocat60", L"TacticalFish64", L"Tait .", L"TallestAnt4", L"TamKafadannn", L"Tamerlan30", L"TankBro85", L"TaterTots6789", L"Taxxou_82", L"TearCollector18", L"Telepwn78", L"Telltool", L"TepidPorridge", L"TermiteMuscles", L"Thannis80", L"ThatHURTS30", L"TheBe$t", L"TheBestThereIs45", L"TheFlopperKing", L"TheFreezer21", L"TheMônia1", L"TheMônia43133", L"ThermalDragon39", L"Thimonnyer14", L"ThisSideUp87", L"ThreeJabLad", L"ThroneBlade47", L"ThumerDino", L"ThunderKarma33", L"Thwack51957", L"Thx4DaLoot14", L"TickTickBoom57", L"TigerDreads", L"TigerSmash3", L"Tigertooth91", L"Time2Go80", L"TimeSplat", L"TinyMcLarge", L"TinyMoose50", L"Titi_Parisien75561", L"TooManyBeets", L"TopDanger28", L"TotallyJeff", L"Tou 么", L"ToxicTropic", L"Toxic_bot_Lpmm_1", L"Tr0pp0Tr4pp0", L"TreesapBetty", L"Triangulated86", L"TrinkGenugWasser_", L"TroubledTaco45", L"TryAgain49", L"TrzymamKredens", L"TuBrzoza9336", L"TurtleUp12", L"TwoHitWonder97", L"TwoWeeks18", L"TwojStary72546", L"UFOlubny", L"UMnieDziaua", L"UltimatePr0Play", L"UltimateSteve26", L"UltimateZenith14", L"UltraDavid26", L"UltraMolise", L"UltraMom83", L"UndeadBadger", L"UnderwaterSpy77", L"Uniqе", L"Untouchable92", L"User-7c54f27ba6", L"Usta_Bambi", L"V3rnichter", L"V3xy YT", L"VagrantSaladMan", L"Valley6789", L"VangeurMaskay", L"Vazkor_AN", L"Vectron29", L"VeggieBurger24", L"VerticalSlice", L"Vertigo70", L"VeryMuchGG", L"ViciousPie44", L"VisionRunner18", L"VitinhoVarejo", L"Vunderκɪɴɢ", L"WHATSTHECRACKLA", L"WaffleDoctor", L"WalkInThePark66", L"WalkTheDog80", L"WalterPPK1", L"WanderAgent", L"Warning1496", L"Warsiren14", L"Waschbrettbauch01", L"Wdar71353", L"WeekendWarrior81", L"Wenawenaaaa", L"WhimsicalChair", L"Whitman40", L"WickedWasp10", L"WifeEmailer9", L"WiggleShark28", L"WigglyCow", L"WildCactusBob", L"WildfireWizard", L"Wildonkey", L"WillyWaller200654425", L"WindedCrusader", L"WodnaBestia", L"WolfPhantom46", L"Wondertail", L"WonszRzeczny81351", L"WowerZower", L"WrathofKnight", L"WujHeniek", L"XXXluis_98XXX", L"XXplosiv00", L"XbonusX70059", L"XenoBotanist27", L"XsniperzX1", L"XxBenEfsaneimxX", L"XxBonemealxX", L"XxCoolNamexX63", L"XxR3AP3RxX64", L"XxRaffiBombxX", L"Xx_OG_TJ_xX", L"XxdivadaskllxX", L"YNWStompy", L"YaMamazWanga", L"Yaramaz Yarasa", L"Yarley0001", L"YeetLife35", L"Yeetman57", L"YellowSauce80", L"YourBestFriend63", L"YoureNotYour", L"YﾝﾈﾆﾇￕﾦﾟﾎﾏﾝYﾙ", L"Z0nK4", L"ZeroHamburgesa", L"ZeroM4nqueke", L"ZeroOverDrive", L"ZombieZven", L"Zouki3971", L"_DerBeschte_", L"`tigredoagreste`", L"aClassyGamer94", L"aaaaaaaaalbert", L"aaaaaleeex", L"airplanelegs", L"aklınızı_alırım", L"amicaFrida", L"amygdallama", L"anton1_51", L"arno_le_gamer", L"asdruval_18", L"b4mb1r31s", L"benidarLAMA", L"besiktas_1903-ca", L"bezsensu44", L"biceps_1", L"biel~30", L"bombeleXXX", L"boohay2", L"brun026", L"burlaosquad99", L"butfirstCOFFEE67", L"capivara16", L"carbonarapower", L"carniceir00", L"cauê_sp_97", L"chinela_voadora1", L"chtimarin_2008", L"churrryy_", L"crazycharly992", L"crazycharly993", L"d0m3dw3ll3r", L"d0nmuss0s1s", L"dani_gato1", L"dante_killer12", L"dante_killer13", L"dead_docks", L"deli_koala", L"detrasdeti777", L"detrasdeti888", L"disloka01996", L"dönerci_MeMo", L"egphoebe624", L"egphoebe891", L"egphoebe911", L"egphoebe913", L"egphoebe914", L"egphoebe915", L"egphoebe917", L"egphoebe918", L"elektrogitar_", L"eliteIt4li4", L"filipinh0sp", L"fioletowa22", L"furtuna52MB", L"g0tmy3Y3onU", L"ginga871", L"ginga872", L"gingerbunny125", L"gonnagetcha15", L"hyperespace184", L"iAteMySpacebar", L"iHazHighGround", L"ifyougotem", L"ilGattopardo7387", L"ilMirino", L"illomenuohersot", L"iltuoRomeo", L"jer0loki007", L"jogadorsemnome05", L"jositoamnesio", L"julianoÍÍÍBR", L"k1íí3R", L"kajakkrzysztof1", L"kawanaczczo", L"kolektorrr", L"kostropaty1", L"krecik17", L"krokmonsieur12", L"kt1r0_100", L"kubecky1", L"kunoヸ", L"kutа", L"l4hm4cun1", L"l4hm4cun90563", L"lamakafa1", L"lambrates85", L"latuaGiulietta", L"lek_rj_br", L"leoz1nnn1", L"lepszyodciebie1", L"liroj_drzemkins", L"loco^das^lhamas", L"locodelcoco8836", L"lojalnajola1", L"loukas2803", L"lubiegrzyby1", L"majorOOF49", L"marcãoBA_BR", L"mariusz125", L"misiubysiu", L"mojamama6", L"mr_crockersindo", L"mr_jonjon", L"mrhm_19", L"nabbo8940456", L"ombre_malfesente", L"ostrouchy_", L"pAnDoRa10", L"palomaPalma_1991", L"pamancotu", L"panpankracy1", L"paprikalost1252", L"papyonlupenguen19", L"papyonlupenguen9", L"paulcastor53", L"pedrileanguile", L"pepinovski92", L"pestka16", L"pierogizkapusto", L"pifpaftrup99843", L"pimpmypizza", L"pineappleghost777", L"pleaseletmewin10", L"ptitbeurre59", L"pulgaPG07", L"qelebeqq54", L"roi_priam_ultra", L"royaleking15", L"samourai84240", L"sasasasa24", L"sebixx6503", L"segura_meu_HS", L"señorsentin", L"simp_de_andreaツ", L"sleepingmantis47", L"superkuba14", L"svangatutto", L"swobodny6", L"sztygar261", L"szwagier_sąsiada", L"the_1tercepteur", L"tligtlig", L"topzer@@@", L"torpekills", L"tuparlifrancese", L"turbojonny-andre", L"uwu_T_T", L"voitodiego", L"wakacje2019", L"wektor77", L"wektorxyz", L"widze_cie_", L"x0baiacubolad0x", L"xKastagnettEx", L"xX360NoScopeXx28", L"xXAnonymousXx30", L"xXMariAnnieXx", L"xX_KopfSchuss_Xx", L"xXxdark_tonixXx", L"xXxjmarcinxXx", L"xXxwodzuxXx", L"zRAGE_Flupp", L"zawszewgrze", L"zbigniewb89757", L"zorkhalil", L"zzPAPAICHEGOUzz" };

    const int32 NameCount = sizeof(RandomNames) / sizeof(RandomNames[0]);

    if (PlayerController) {
        AFortPlayerControllerAthena* FortPC = Runtime::Cast<AFortPlayerControllerAthena>(PlayerController);
        if (FortPC) {
            int32 RandomIndex = UKismetMathLibrary::RandomIntegerInRange(0, NameCount- 1);
            FortPC->ServerChangeName(RandomNames[RandomIndex]);
            PlayerController->BotPlayerName = RandomNames[RandomIndex];
            UWorld::GetWorld()->AuthorityGameMode->Cast<AFortGameModeAthena>()->ChangeName(PlayerController, RandomNames[RandomIndex], true);
            PlayerController->PlayerState->OnRep_PlayerName();
            PlayerController->PlayerState->PlayerNamePrivate = RandomNames[RandomIndex];
        }
    }
    
    if (SpawnLocator) {
        Pawn->K2_SetActorLocation(NewLocation, false, nullptr, true);
        Pawn->K2_SetActorRotation(SpawnLocator->K2_GetActorRotation(), true);
        AILocations.Add(NewLocation);
    }
    
    for (size_t i = 0; i < PlayerController->BotSkillSetClasses.Num(); i++)
    {
        if (PlayerController->BotSkillSetClasses[i]->IsA(UFortAthenaAIBotAimingDigestedSkillSet::StaticClass()))
        {
            PlayerController->CacheAimingDigestedSkillSet = PlayerController->BotSkillSetClasses[i]->Cast<UFortAthenaAIBotAimingDigestedSkillSet>();
        }
    
        if (PlayerController->BotSkillSetClasses[i]->IsA(UFortAthenaAIBotHarvestDigestedSkillSet::StaticClass()))
        {
            PlayerController->CacheHarvestDigestedSkillSet = PlayerController->BotSkillSetClasses[i]->Cast<UFortAthenaAIBotHarvestDigestedSkillSet>();
        }

        if (PlayerController->BotSkillSetClasses[i]->IsA(UFortAthenaAIBotInventoryDigestedSkillSet::StaticClass()))
        {
            PlayerController->CacheInventoryDigestedSkillSet = PlayerController->BotSkillSetClasses[i]->Cast<UFortAthenaAIBotInventoryDigestedSkillSet>();
        }

        if (PlayerController->BotSkillSetClasses[i]->IsA(UFortAthenaAIBotLootingDigestedSkillSet::StaticClass()))
        {
            PlayerController->CacheLootingSkillSet = PlayerController->BotSkillSetClasses[i]->Cast<UFortAthenaAIBotLootingDigestedSkillSet>();
        }

        if (PlayerController->BotSkillSetClasses[i]->IsA(UFortAthenaAIBotMovementDigestedSkillSet::StaticClass()))
        {
            PlayerController->CacheMovementSkillSet = PlayerController->BotSkillSetClasses[i]->Cast<UFortAthenaAIBotMovementDigestedSkillSet>();
        }

        if (PlayerController->BotSkillSetClasses[i]->IsA(UFortAthenaAIBotPerceptionDigestedSkillSet::StaticClass()))
        {
            PlayerController->CachePerceptionDigestedSkillSet = PlayerController->BotSkillSetClasses[i]->Cast<UFortAthenaAIBotPerceptionDigestedSkillSet>();
        }

        if (PlayerController->BotSkillSetClasses[i]->IsA(UFortAthenaAIBotPlayStyleDigestedSkillSet::StaticClass()))
        {
            PlayerController->CachePlayStyleSkillSet = PlayerController->BotSkillSetClasses[i]->Cast<UFortAthenaAIBotPlayStyleDigestedSkillSet>();
        }
    }
        
    Pawn->CapsuleComponent->SetGenerateOverlapEvents(true);
    
    OnPawnAISpawnedOG(controllermayb, Pawn);
}

void FortAthenaAI::OnPossessedPawnDied(AFortAthenaAIBotController* thisPtr, AActor *DamagedActor, double Damage, AController *InstigatedBy, AActor *DamageCauser)
{
    if (!thisPtr || !DamagedActor || !InstigatedBy || !DamageCauser)
    {
        return OnPossessedPawnDiedOG(thisPtr, DamagedActor, Damage, InstigatedBy, DamageCauser);
    }

    AFortPlayerStateAthena* PlayerState = thisPtr->PlayerState->Cast<AFortPlayerStateAthena>();
    AFortPlayerStateAthena* KillerPlayerState = InstigatedBy->PlayerState->Cast<AFortPlayerStateAthena>();

    FDeathInfo& DeathInfo = PlayerState->DeathInfo;
		
    DeathInfo.bDBNO = thisPtr->Pawn->Cast<AFortPlayerPawnAthena>()->bWasDBNOOnDeath;
    DeathInfo.bInitialized = true;
    DeathInfo.DeathLocation = thisPtr->Pawn->K2_GetActorLocation();
    DeathInfo.Downer = KillerPlayerState;
    DeathInfo.Distance = (KillerPlayerState->GetCurrentPawn() ? KillerPlayerState->GetCurrentPawn()->GetDistanceTo(thisPtr->Pawn) : ((AFortPlayerPawnAthena*)thisPtr->Pawn)->LastFallDistance);
    DeathInfo.FinisherOrDowner = KillerPlayerState;
    DeathInfo.DeathCause = PlayerState->ToDeathCause(DeathInfo.DeathTags, DeathInfo.bDBNO);
    PlayerState->OnRep_DeathInfo();

    if (KillerPlayerState)
    {
        KillerPlayerState->KillScore++;
        KillerPlayerState->OnRep_Kills();
        KillerPlayerState->TeamKillScore++;
        KillerPlayerState->OnRep_TeamKillScore();

        KillerPlayerState->ClientReportKill(PlayerState);
        KillerPlayerState->ClientReportTeamKill(KillerPlayerState->TeamKillScore);
		
        if (auto PlayerController = KillerPlayerState->GetPlayerController()->Cast<AFortPlayerControllerAthena>())
        {
            if (PlayerController->MatchReport)
            {
                PlayerController->MatchReport->MatchStats.Stats[3] = KillerPlayerState->KillScore;
            }
        }
    }
    
    return OnPossessedPawnDiedOG(thisPtr, DamagedActor, Damage, InstigatedBy, DamageCauser);
}

void FortAthenaAI::CosmeticLoadoutOnSpawned(UFortAthenaAISpawnerDataComponent_CosmeticLoadout* CosmeticLoadout, AFortAIPawn* Pawn)
{
 /*   for (size_t i = 0; i < FortGameModeAthena::Dances.Num(); i++)
    {
        CosmeticLoadout->CosmeticLoadout.Dances.Add(FortGameModeAthena::Dances[i]);
    }

    UAthenaCharacterItemDefinition* RandomCharacter = FortGameModeAthena::Characters[UKismetMathLibrary::RandomIntegerInRange(0, FortGameModeAthena::Characters.Num() - 1)];

    CosmeticLoadout->CosmeticLoadout.Character = RandomCharacter; */
}

void FortAthenaAI::GetDances(UFortAthenaAISpawnerDataComponent_AIBotCosmeticBase* thisPtr, TArray<UAthenaDanceItemDefinition*>* Dances, const AFortAthenaAIBotController* Controller)
{
    for (size_t i = 0; i < FortGameModeAthena::Dances.Num(); i++)
    {
   //    Dances->Add(FortGameModeAthena::Dances[i]);
    }
}

void FortAthenaAI::GetLoadout(UFortAthenaAISpawnerDataComponent_AIBotCosmeticBase* thisPtr, FFortAthenaLoadout* OutLoadout)
{
  /*  OutLoadout->Character = FortGameModeAthena::Characters[UKismetMathLibrary::RandomIntegerInRange(0, FortGameModeAthena::Characters.Num() - 1)];
    for (size_t i = 0; i < FortGameModeAthena::Dances.Num(); i++)
    {
        OutLoadout->Dances.Add(FortGameModeAthena::Dances[i]);
    }

    OutLoadout->Pickaxe = FortGameModeAthena::Pickaxes[UKismetMathLibrary::RandomIntegerInRange(0, FortGameModeAthena::Pickaxes.Num() - 1)]; */
}

void FortAthenaAI::AIThreadWorker()
{
    while (bAIThreadRunning.load())
    {
        if (bShouldProcessAI.load())
        {
            bShouldProcessAI.store(false);
            Tick();
        }
        
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
}

void FortAthenaAI::Init()
{
    Runtime::Hook(IMAGEBASE + 0x1A8A5B8, CreateAndConfigureNavigationSystem, (void**)&CreateAndConfigureNavigationSystemOG);
    Runtime::Patch(IMAGEBASE + 0xA449F64, 0xeb); 
    Runtime::ModifyInstruction(IMAGEBASE + 0xA446D65, IMAGEBASE + 0xA619F74);
    Runtime::Hook(IMAGEBASE + 0xA619F74, InitializeMMRInfos);
    Runtime::Hook(IMAGEBASE + 0xA309E88, OnPawnAISpawned, (void**)&OnPawnAISpawnedOG); 
    Runtime::Hook(IMAGEBASE + 0x1A33AE0, RetTrue);
    Runtime::Hook(IMAGEBASE + 0xA41075C, InventoryOnSpawned, (void**)&InventoryOnSpawnedOG);
    Runtime::Hook(IMAGEBASE + 0xA40D46C, OnSpawned, (void**)&OnSpawnedOG);
    Runtime::Hook(IMAGEBASE + 0xA30A738, OnPossessedPawnDied, (void**)&OnPossessedPawnDiedOG);
    Runtime::Hook(IMAGEBASE + 0xA40E0C8, AIBotBehaviorOnSpawned, (void**)&AIBotBehaviorOnSpawnedOG);
 /*   Runtime::Hook(IMAGEBASE + 0xA40EB30, CosmeticLoadoutOnSpawned);
    Runtime::Hook(IMAGEBASE + 0xA41743C, GetDances);
    Runtime::Hook(IMAGEBASE + 0xA417A20, GetLoadout); */
    
    UKismetSystemLibrary::ExecuteConsoleCommand(UWorld::GetWorld(), L"log LogAthenaAIServiceBots VeryVerbose", nullptr);
    UKismetSystemLibrary::ExecuteConsoleCommand(UWorld::GetWorld(), L"log LogAthenaBots VeryVerbose", nullptr);
    bAIThreadRunning.store(true);
    bShouldProcessAI.store(false);
    AIThread = std::thread(&FortAthenaAI::AIThreadWorker);
}
