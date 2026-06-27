#include "pch.h"
#include "../Header/BuildingSMActor.h"

#include "../../FortInventory/Header/FortInventory.h"

void BuildingSMActor::ServerCreateBuildingActor(AFortPlayerController* PlayerController, FCreateBuildingActorData CreateBuildingData)
{
    if (!PlayerController)
        return;

    UClass* BuildingClass = CreateBuildingData.BuildingClassData.BuildingClass.Get();
    if (!BuildingClass)
    {
        AFortPlayerControllerAthena* PlayerControllerAthena = Runtime::Cast<AFortPlayerControllerAthena>(PlayerController);
        if (PlayerControllerAthena && PlayerControllerAthena->BroadcastRemoteClientInfo)
        {
            UClass* RemoteBuildableClass = PlayerControllerAthena->BroadcastRemoteClientInfo->RemoteBuildableClass;
            if (RemoteBuildableClass)
            {
                TSubclassOf<ABuildingActor> SubBuildingClass = RemoteBuildableClass;
                CreateBuildingData.BuildingClassData.BuildingClass = SubBuildingClass;
                BuildingClass = CreateBuildingData.BuildingClassData.BuildingClass.Get();
            }
        }
    }

    if (!BuildingClass)
        return;

    AFortPlayerPawn* PlayerPawn = PlayerController->MyFortPawn;
    if (!PlayerPawn || PlayerPawn->bIsDBNO)
        return;

    UObject* BuildingClassDefault = BuildingClass->DefaultObject;
    if (!BuildingClassDefault->IsA(ABuildingActor::StaticClass()))
        return;

    AFortGameStateAthena* GameState = Runtime::Cast<AFortGameStateAthena>(UWorld::GetWorld()->GameState);
    if (!BuildingClass || !GameState)
        return;

    TArray<TSubclassOf<ABuildingActor>> BuildingActorClasses = GameState->BuildingActorClasses;
    bool bIsBuildable = false;

    if (BuildingActorClasses.IsValid())
    {
        for (int32 i = 0; i < BuildingActorClasses.Num(); i++)
        {
            TSubclassOf<ABuildingActor> BuildingActorClass = BuildingActorClasses[i];
            if (!BuildingActorClass.Get()) continue;

            if (BuildingActorClass.Get() == BuildingClass)
            {
                bIsBuildable = true;
                break;
            }
        }
    }

    if (!bIsBuildable)
        return;

    TArray<AActor*> ExistingBuildings;
    char PlacementResultFlag;
    static auto CantBuild = (__int64 (*)(UWorld*, UObject*, FVector, FRotator, bool, TArray<AActor*>*, char*))(IMAGEBASE + 0x8A361D0);
    
    if (CantBuild(UWorld::GetWorld(), 
                BuildingClass, 
                CreateBuildingData.BuildLoc, 
                CreateBuildingData.BuildRot, 
                CreateBuildingData.bMirrored, 
                &ExistingBuildings, 
                &PlacementResultFlag))
    {
        return;
    }

    auto Resource = UFortKismetLibrary::K2_GetResourceItemDefinition(
        ((ABuildingSMActor*)BuildingClass->DefaultObject)->ResourceType
    );
    
    auto ItemEntry = PlayerController->WorldInventory->Inventory.ReplicatedEntries.Search(
        [&](FFortItemEntry& entry) { 
            return entry.ItemDefinition == Resource; 
        }
    );
    
    if (!ItemEntry || ItemEntry->Count < 10)
    {
        return;
    }

    if (!PlayerController->bBuildFree) {
        ItemEntry->Count -= 10;
        
        if (ItemEntry->Count <= 0) {
            FortInventory::Remove(PlayerController, ItemEntry->ItemGuid);
        }
        
        FortInventory::ReplaceEntry(
            (AFortPlayerControllerAthena*)PlayerController, 
            *ItemEntry
        );
    }

    for (AActor* ExistingBuilding : ExistingBuildings)
    {
        if (ExistingBuilding)
            ExistingBuilding->K2_DestroyActor();
    }

    AActor* BuildingActor = Runtime::SpawnActor(
        BuildingClass, 
        CreateBuildingData.BuildLoc, 
        CreateBuildingData.BuildRot,
        PlayerController
    );

    ABuildingSMActor* BuildingSMActor = BuildingActor->Cast<ABuildingSMActor>();
    
    if (!BuildingSMActor)
        return;

    BuildingSMActor->CurrentBuildingLevel = CreateBuildingData.BuildingClassData.UpgradeLevel;
    BuildingSMActor->InitializeKismetSpawnedBuildingActor(BuildingSMActor, PlayerController, true, nullptr);
    BuildingSMActor->bPlayerPlaced = true;

    if (AFortPlayerStateAthena* PlayerStateAthena = Runtime::Cast<AFortPlayerStateAthena>(PlayerController->PlayerState))
    {
        BuildingSMActor->PlacedByPlayer(PlayerStateAthena);
        BuildingSMActor->SetTeam(PlayerStateAthena->TeamIndex);
        BuildingSMActor->OnRep_Team();
    }

    if (ExistingBuildings.IsValid())
        ExistingBuildings.Free();

    if (auto PlayerControllerAthena = PlayerController->Cast<AFortPlayerControllerAthena>()) {
        PlayerControllerAthena->BuildingsCreated++;
    }
}

void BuildingSMActor::OnDamageServer(ABuildingSMActor* Actor, float Damage, FGameplayTagContainer DamageTags, FVector Momentum, FHitResult HitInfo, AFortPlayerControllerAthena* InstigatedBy, AActor* DamageCauser, FGameplayEffectContextHandle EffectContext)
{
    auto GameState = static_cast<AFortGameStateAthena*>(UWorld::GetWorld()->GameState);

    if (!Actor || !InstigatedBy || !GameState)
        return OnDamageServerOG(Actor, Damage, DamageTags, Momentum, HitInfo, InstigatedBy, DamageCauser, EffectContext);

    if (Actor->bPlayerPlaced || Actor->GetHealth() <= 1.0f ||
        Actor->IsA(UObject::FindClassFast("B_Athena_VendingMachine_C")) ||
        Actor->IsA(GameState->MapInfo->LlamaClass)) {
        return OnDamageServerOG(Actor, Damage, DamageTags, Momentum, HitInfo, InstigatedBy, DamageCauser, EffectContext);
    }

    if (!DamageCauser || 
        !DamageCauser->IsA<AFortWeapon>() || 
        !static_cast<AFortWeapon*>(DamageCauser)->WeaponData->IsA<UFortWeaponMeleeItemDefinition>()) {
        return OnDamageServerOG(Actor, Damage, DamageTags, Momentum, HitInfo, InstigatedBy, DamageCauser, EffectContext);
        }

    static FName PickaxeTag = UKismetStringLibrary::Conv_StringToName(FString(L"Weapon.Melee.Impact.Pickaxe"));

    auto DamageTagEntry = DamageTags.GameplayTags.Search([](const FGameplayTag& entry) {
        return entry.TagName.ComparisonIndex == PickaxeTag.ComparisonIndex;
    });

    if (!DamageTagEntry) {
        return OnDamageServerOG(Actor, Damage, DamageTags, Momentum, HitInfo, InstigatedBy, DamageCauser, EffectContext);
    }

    auto ResourceDefinition = UFortKismetLibrary::K2_GetResourceItemDefinition(Actor->ResourceType);
    if (!ResourceDefinition) {
        return OnDamageServerOG(Actor, Damage, DamageTags, Momentum, HitInfo, InstigatedBy, DamageCauser, EffectContext);
    }

    const int MaxStackSize = ResourceDefinition->MaxStackSize.Value;
    int ResourceAmount = 0;

    if (Actor->BuildingResourceAmountOverride.RowName.ComparisonIndex > 0) {
        static UCurveTable* ResourceCurveTable = Runtime::StaticFindObject<UCurveTable>(
            GameState->CurrentPlaylistInfo.BasePlaylist->ResourceRates.ObjectID.AssetPath.AssetName.ToString().c_str());
    
        if (!ResourceCurveTable) {
            ResourceCurveTable = Runtime::StaticFindObject<UCurveTable>(
                "/Game/Athena/Balance/DataTables/AthenaResourceRates.AthenaResourceRates");
        }
    
        float BaseResourceValue = 0.0f;
        UDataTableFunctionLibrary::EvaluateCurveTableRow(
            ResourceCurveTable, 
            Actor->BuildingResourceAmountOverride.RowName, 
            0.0f, 
            nullptr, 
            &BaseResourceValue, 
            FString()
        );
    
        ResourceAmount = static_cast<int>(round(BaseResourceValue * (Damage / Actor->GetMaxHealth())));
    }

    const FVector PlayerLocation = InstigatedBy->Pawn->K2_GetActorLocation();
    
    AFortInventory* Inventory = nullptr;

    if (auto Controller = Runtime::Cast<AFortAthenaAIBotController>(InstigatedBy))
    {
        Inventory = Controller->Inventory;
    }

    if (!Inventory) Inventory = InstigatedBy->WorldInventory;

    if (!Inventory)
    {
        return; 
    }

    auto InventoryEntry = Inventory->Inventory.ReplicatedEntries.Search(
        [&](const FFortItemEntry& Entry) {
            return Entry.ItemDefinition == ResourceDefinition;
        }
    );
    
    if (InventoryEntry != nullptr) {
        InventoryEntry->Count += ResourceAmount;
    
        if (InventoryEntry->Count > MaxStackSize) {
            FortInventory::SpawnPickup(
                PlayerLocation, 
                ResourceDefinition, 
                InventoryEntry->Count - MaxStackSize, 
                0,
                EFortPickupSourceTypeFlag::Tossed, 
                EFortPickupSpawnSource::Unset,
                InstigatedBy->MyFortPawn
            );
        
            InventoryEntry->Count = MaxStackSize;
        }
    
        FortInventory::ReplaceEntry(InstigatedBy, *InventoryEntry);
    } else if (ResourceAmount > 0) {
        if (ResourceAmount > MaxStackSize) {
            FortInventory::SpawnPickup(
                PlayerLocation, 
                ResourceDefinition, 
                ResourceAmount - MaxStackSize, 
                0,
                EFortPickupSourceTypeFlag::Tossed, 
                EFortPickupSpawnSource::Unset,
                InstigatedBy->MyFortPawn
            );
        
            ResourceAmount = MaxStackSize;
        }
    
        FortInventory::GiveItem(InstigatedBy, ResourceDefinition, ResourceAmount, 0, 0);
    }

    if (auto Controller = Runtime::Cast<AFortAthenaAIBotController>(InstigatedBy))
    {
        // do nun!
    } else
    {
        InstigatedBy->ClientReportDamagedResourceBuilding(
            Actor, 
            Actor->ResourceType, 
            ResourceAmount, 
            false, 
            Damage == 100.0f
        );
    }
    return OnDamageServerOG(Actor, Damage, DamageTags, Momentum, HitInfo, InstigatedBy, DamageCauser, EffectContext);
}

bool CanBePlacedByPlayer(UClass* BuildClass) {
    return ((AFortGameStateAthena *) UWorld::GetWorld()->GameState)->AllPlayerBuildableClasses.Search([BuildClass](UClass* Class) { return Class == BuildClass; });
}

void BuildingSMActor::ServerBeginEditingBuildingActor(AFortPlayerController* PlayerController, ABuildingSMActor* Building)
{
    if (!Building)
        return;

    AFortPlayerPawn* PlayerPawn = PlayerController->MyFortPawn;
    if (!PlayerPawn) return;

    AFortPlayerStateZone* PlayerStateZone = PlayerController->PlayerState->Cast<AFortPlayerStateZone>();
    if (!PlayerStateZone) return;

    Building->EditingPlayer = PlayerStateZone;
    Building->OnRep_EditingPlayer();
        
    UFortGameData* GameData = nullptr;
    UFortAssetManager* AssetManager = UEngine::GetEngine()->AssetManager->Cast<UFortAssetManager>();

    if (AssetManager)
    {
        GameData = AssetManager->GameDataCommon;
    }
        
    UFortEditToolItemDefinition* EditToolItemDefinition = GameData->EditToolItem.Get();

    if (!EditToolItemDefinition)
    {
        const FString& AssetPathName = UKismetStringLibrary::Conv_NameToString(GameData->EditToolItem.ObjectID.AssetPath.AssetName);
        EditToolItemDefinition = Runtime::Find<UFortEditToolItemDefinition>(AssetPathName.ToString().c_str());
    }

    auto ItemEntry = PlayerController->WorldInventory->Inventory.ReplicatedEntries.Search([](FFortItemEntry& entry)
    {
        return entry.ItemDefinition->IsA<UFortEditToolItemDefinition>();
    });
    
    if (!ItemEntry) return;
        
    if (ItemEntry && 
        EditToolItemDefinition && PlayerController->MyFortPawn->EquipWeaponDefinition(ItemEntry->ItemDefinition->Cast<UFortWeaponItemDefinition>(), ItemEntry->ItemGuid, ItemEntry->TrackerGuid,  PlayerController))
    {
        AFortWeap_EditingTool* EditingTool = PlayerPawn->CurrentWeapon->Cast<AFortWeap_EditingTool>();

        if (EditingTool)
        {
            EditingTool->EditActor = Building;
            EditingTool->OnRep_EditActor();
        }
    }
}

void BuildingSMActor::ServerEditBuildingActor(AFortPlayerController* PlayerController, ABuildingSMActor* Building, TSubclassOf<ABuildingSMActor> BuildingClass, uint8 Rot, bool Mirrored)
{
    if (!PlayerController || !Building || !Building || !Building->IsA<ABuildingSMActor>() || !CanBePlacedByPlayer(BuildingClass) || Building->TeamIndex !=PlayerController->PlayerState->Cast<AFortPlayerStateAthena>()->TeamIndex)
        return;

    Building->SetNetDormancy(ENetDormancy::DORM_DormantAll);
    Building->EditingPlayer = nullptr;

    static auto ReplaceBuildingActor = (ABuildingSMActor * (*)(ABuildingSMActor*, unsigned int, UObject*, unsigned int, int, bool, AFortPlayerController*))(IMAGEBASE + 0x8747CE0);

    ABuildingSMActor* NewBuild = ReplaceBuildingActor(Building, 1, BuildingClass, Building->CurrentBuildingLevel, Rot, Mirrored, PlayerController);

    if (NewBuild) NewBuild->bPlayerPlaced = true;
}

void BuildingSMActor::ServerEndEditingBuildingActor(AFortPlayerController* PlayerController, ABuildingSMActor* Building)
{
    if (!PlayerController || !PlayerController->MyFortPawn || !Building || Building->EditingPlayer != (AFortPlayerStateZone*)PlayerController->PlayerState || Building->TeamIndex != PlayerController->PlayerState->Cast<AFortPlayerStateAthena>()->TeamIndex) return;
    Building->SetNetDormancy(ENetDormancy::DORM_DormantAll);
    Building->EditingPlayer = nullptr;

    AFortPlayerPawn* PlayerPawn = PlayerController->MyFortPawn;
    if (!PlayerPawn) return;
    
    UFortGameData* GameData = nullptr;
    UFortAssetManager* AssetManager = UEngine::GetEngine()->AssetManager->Cast<UFortAssetManager>();

    if (AssetManager)
    {
        GameData = AssetManager->GameDataCommon;
    }
        
    UFortEditToolItemDefinition* EditToolItemDefinition = GameData->EditToolItem.Get();

    if (!EditToolItemDefinition)
    {
        const FString& AssetPathName = UKismetStringLibrary::Conv_NameToString(GameData->EditToolItem.ObjectID.AssetPath.AssetName);
        EditToolItemDefinition = Runtime::Find<UFortEditToolItemDefinition>(AssetPathName.ToString().c_str());
    }

    auto ItemEntry = PlayerController->WorldInventory->Inventory.ReplicatedEntries.Search([](FFortItemEntry& entry)
    {
        return entry.ItemDefinition->IsA<UFortEditToolItemDefinition>();
    });
    
    if (!ItemEntry) return;
        
    if (ItemEntry && EditToolItemDefinition)
    {
        AFortWeap_EditingTool* EditingTool = PlayerPawn->CurrentWeapon->Cast<AFortWeap_EditingTool>();

        if (EditingTool)
        {
            EditingTool->bEditConfirmed = true;
            EditingTool->EditActor = nullptr;
            EditingTool->OnRep_EditActor();
        }
    }

    if (auto ControllerAthena = PlayerController->Cast<AFortPlayerControllerAthena>()) ControllerAthena->BuildingsEdited++;
}

void BuildingSMActor::ServerRepairBuildingActor(AFortPlayerController* PlayerController, ABuildingSMActor* Building)
{
    if (!PlayerController) return;

    auto Price = (int32)std::floor((10.f * (1.f - Building->GetHealthPercent())) * 0.75f);
    auto res = UFortKismetLibrary::K2_GetResourceItemDefinition(Building->ResourceType);
    auto itemEntry = PlayerController->WorldInventory->Inventory.ReplicatedEntries.Search([res](FFortItemEntry& entry)
        { return entry.ItemDefinition == res; });
    itemEntry->Count -= Price;
    if (itemEntry->Count <= 0) FortInventory::Remove(PlayerController, itemEntry->ItemGuid); else FortInventory::ReplaceEntry(PlayerController, *itemEntry);

    Building->RepairBuilding(PlayerController, Price);

    if (auto ControllerAthena = PlayerController->Cast<AFortPlayerControllerAthena>()) ControllerAthena->BuildingsRepaired++;
}


void BuildingSMActor::Init()
{
    Runtime::ExecVFT<AFortPlayerControllerAthena>("/Script/FortniteGame.FortPlayerController.ServerCreateBuildingActor", BuildingSMActor::ServerCreateBuildingActor, BuildingSMActor::ServerCreateBuildingActorOG);
    Runtime::Hook(IMAGEBASE + 0x86D771C, 
                  BuildingSMActor::OnDamageServer, 
                  (void**)&BuildingSMActor::OnDamageServerOG);
    Runtime::ExecVFT<AFortPlayerControllerAthena>("/Script/FortniteGame.FortPlayerController.ServerRepairBuildingActor", BuildingSMActor::ServerRepairBuildingActor);
    Runtime::VFTHook(AFortPlayerControllerAthena::GetDefaultObj()->VTable, 0x253, BuildingSMActor::ServerBeginEditingBuildingActor);
    Runtime::VFTHook(AFortPlayerControllerAthena::GetDefaultObj()->VTable, 0x24E, BuildingSMActor::ServerEditBuildingActor);
    Runtime::VFTHook(AFortPlayerControllerAthena::GetDefaultObj()->VTable, 0x251, BuildingSMActor::ServerEndEditingBuildingActor);
}