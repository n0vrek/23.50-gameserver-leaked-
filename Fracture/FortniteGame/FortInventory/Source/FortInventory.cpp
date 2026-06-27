#include "pch.h"
#include "../Header/FortInventory.h"

UFortWorldItem* FortInventory::GiveItem(AFortPlayerController* PlayerController, UFortItemDefinition* Definition, int Count, int LoadedAmmo, int Level)
{
    if (Count == 0 || !PlayerController || !Definition) return nullptr;

    UFortWorldItem* WorldItem = Definition->CreateTemporaryItemInstanceBP(Count, Level)->Cast<UFortWorldItem>();
    if (!WorldItem) return nullptr;

    WorldItem->SetOwningControllerForTemporaryItem(PlayerController);
    WorldItem->ItemEntry.Count = Count;
    auto Stats = GetStats(Runtime::Cast<UFortWeaponItemDefinition>(Definition));
    WorldItem->ItemEntry.LoadedAmmo = Stats ? Stats->ClipSize : 0;
    WorldItem->ItemEntry.ItemDefinition = Definition;
    WorldItem->ItemEntry.Level = Level;
    AFortInventory* Inventory = nullptr;

    if (auto Controller = Runtime::Cast<AFortAthenaAIBotController>(PlayerController))
    {
        Inventory = Controller->Inventory;
        WorldItem->ItemEntry.LoadedAmmo = 9999;
    }

    if (!Inventory) Inventory = PlayerController->WorldInventory;
    if (!Inventory) return nullptr;

    Inventory->Inventory.ItemInstances.Add(WorldItem);
    Inventory->Inventory.ReplicatedEntries.Add(WorldItem->ItemEntry);
    Inventory->bRequiresLocalUpdate = true;
    Inventory->HandleInventoryLocalUpdate();
    Inventory->Inventory.MarkItemDirty(WorldItem->ItemEntry);
    Inventory->Inventory.MarkArrayDirty();
}

void FortInventory::ServerExecuteInventoryItem(AFortPlayerControllerAthena* PlayerController, FGuid ItemGuid)
{
    if (!PlayerController || !PlayerController->MyFortPawn || PlayerController->IsInAircraft()) return;

    FFortItemEntry* Entry = nullptr;
    for (UFortWorldItem* ItemInstance : PlayerController->WorldInventory->Inventory.ItemInstances) {
        if (ItemInstance->ItemEntry.ItemGuid == ItemGuid) {
            Entry = &ItemInstance->ItemEntry;
            break;
        }
    }

    if (!Entry) return;

    if (PlayerController->MyFortPawn && Entry->ItemDefinition->IsA(UFortWeaponItemDefinition::StaticClass())) {
       PlayerController->MyFortPawn->EquipWeaponDefinition(Entry->ItemDefinition->Cast<UFortWeaponItemDefinition>(), ItemGuid, Entry->TrackerGuid, false);
    }

    if (PlayerController->MyFortPawn && Entry->ItemDefinition->IsA(UFortDecoItemDefinition::StaticClass()))
    {
        PlayerController->MyFortPawn->PickUpActor(nullptr, Entry->ItemDefinition->Cast<UFortDecoItemDefinition>());
        PlayerController->MyFortPawn->CurrentWeapon->ItemEntryGuid = ItemGuid;

        if (PlayerController->MyFortPawn->CurrentWeapon->IsA(AFortDecoTool_ContextTrap::StaticClass())) {
            PlayerController->MyFortPawn->CurrentWeapon->Cast<AFortDecoTool_ContextTrap>()->SetContextTrapItemDefinition(Entry->ItemDefinition->Cast<UFortContextTrapItemDefinition>());
        }
    }
}

void FortInventory::ReplaceEntry(AFortPlayerController* PlayerController, FFortItemEntry& Entry)
{
    if (!PlayerController) return;

    AFortInventory* Inventory = nullptr;

    if (auto Controller = Runtime::Cast<AFortAthenaAIBotController>(PlayerController))
    {
        Inventory = Controller->Inventory;
    }

    if (!Inventory) Inventory = PlayerController->WorldInventory;
    
    auto entry = Inventory->Inventory.ItemInstances.Search([&](UFortWorldItem* item) { return item->ItemEntry.ItemGuid == Entry.ItemGuid; });
	
    if (entry) (*entry)->ItemEntry = Entry;
    
    Inventory->bRequiresLocalUpdate = true;
    Inventory->HandleInventoryLocalUpdate();
    Inventory->Inventory.MarkItemDirty(Entry);
    Inventory->Inventory.MarkArrayDirty();
}

void FortInventory::Remove(AFortPlayerController* PlayerController, FGuid Guid, int AmountToRemove)
{
    if (!PlayerController || !PlayerController->WorldInventory)
        return;

    AFortInventory* Inventory = nullptr;
    if (auto Controller = Runtime::Cast<AFortAthenaAIBotController>(PlayerController))
    {
        Inventory = Controller->Inventory;
    }

    if (!Inventory) Inventory = PlayerController->WorldInventory;
    
    bool bFullyRemove = AmountToRemove == -1;

    int ReplicatedIdx = Inventory->Inventory.ReplicatedEntries.SearchIndex([&](FFortItemEntry& Entry) {
        return Entry.ItemGuid == Guid;
        });

    if (ReplicatedIdx != -1)
    {
        if (bFullyRemove || Inventory->Inventory.ReplicatedEntries[ReplicatedIdx].Count <= AmountToRemove)
        {
            Inventory->Inventory.ReplicatedEntries.Remove(ReplicatedIdx);
        }
        else
        {
            Inventory->Inventory.ReplicatedEntries[ReplicatedIdx].Count -= AmountToRemove;
        }
    }

    int InstanceIdx = Inventory->Inventory.ItemInstances.SearchIndex([&](UFortWorldItem* Item) {
        return Item && Item->ItemEntry.ItemGuid == Guid;
        });

    if (InstanceIdx != -1)
    {
        auto* Item = Inventory->Inventory.ItemInstances[InstanceIdx];
        if (bFullyRemove || Item->ItemEntry.Count <= AmountToRemove)
        {
            Inventory->Inventory.ItemInstances.Remove(InstanceIdx);
        }
        else
        {
            Item->ItemEntry.Count -= AmountToRemove;
        }
    }

    Inventory->bRequiresLocalUpdate = true;
    Inventory->HandleInventoryLocalUpdate();
    Inventory->Inventory.MarkArrayDirty();
}

EFortQuickBars FortInventory::GetQuickbar(UFortItemDefinition* ItemDefinition)
{
    if (!ItemDefinition) return EFortQuickBars::Max_None;
    return ItemDefinition->IsA<UFortWeaponMeleeItemDefinition>() || ItemDefinition->IsA<UFortResourceItemDefinition>() || ItemDefinition->IsA<UFortAmmoItemDefinition>() || ItemDefinition->IsA<UFortTrapItemDefinition>() || ItemDefinition->IsA<UFortBuildingItemDefinition>() || ItemDefinition->IsA<UFortEditToolItemDefinition>() || ((UFortWorldItemDefinition*)ItemDefinition)->bForceIntoOverflow ? EFortQuickBars::Secondary : EFortQuickBars::Primary;
}


FFortRangedWeaponStats* FortInventory::GetStats(UFortWeaponItemDefinition* Def)
{
    if (!Def || !Def->WeaponStatHandle.DataTable)
        return nullptr;

    if (!Def->IsA<UFortWeaponRangedItemDefinition>()) return nullptr;

    auto Val = Def->WeaponStatHandle.DataTable->RowMap.Search([Def](FName& Key, uint8_t* Value)
        { return Def->WeaponStatHandle.RowName == Key && Value; });

    return Val ? *(FFortRangedWeaponStats**)Val : nullptr;
}

FFortItemEntry FortInventory::MakeItemEntry(UFortItemDefinition* ItemDefinition, int32 Count, int32 Level) {
	FFortItemEntry IE{};

	IE.MostRecentArrayReplicationKey = -1;
	IE.ReplicationID = -1;
	IE.ReplicationKey = -1;

	IE.ItemDefinition = ItemDefinition;
	IE.Count = Count;
	IE.LoadedAmmo = ItemDefinition->IsA<UFortWeaponItemDefinition>() ? GetStats((UFortWeaponItemDefinition*)ItemDefinition)->ClipSize : 0;
	IE.Durability = 1.f;
	IE.GameplayAbilitySpecHandle = FGameplayAbilitySpecHandle(-1);
	IE.ParentInventory.ObjectIndex = -1;
	IE.Level = Level;

	return IE;
}

AFortPickupAthena* FortInventory::SpawnPickup(FVector Loc, const FFortItemEntry& Entry, EFortPickupSourceTypeFlag SourceTypeFlag, EFortPickupSpawnSource SpawnSource, AFortPlayerPawn* Pawn, int OverrideCount, bool Toss, bool RandomRotation, bool bCombine)
{
	if (OverrideCount != -1)
		printf("Count: %d\n", OverrideCount);
	AFortPickupAthena* NewPickup = Runtime::SpawnActor<AFortPickupAthena>(Loc, {});
    if (NewPickup != nullptr && Entry.ItemDefinition != nullptr)
	{
		NewPickup->bRandomRotation = RandomRotation;
		NewPickup->PrimaryPickupItemEntry.ItemDefinition = Entry.ItemDefinition;
		NewPickup->PrimaryPickupItemEntry.Count = OverrideCount != -1 ? OverrideCount : Entry.Count;
		NewPickup->OnRep_PrimaryPickupItemEntry();

		NewPickup->TossPickup(Loc, Pawn, -1, Toss, true, SourceTypeFlag, SpawnSource);
		NewPickup->bTossedFromContainer = SpawnSource == EFortPickupSpawnSource::Chest || SpawnSource == EFortPickupSpawnSource::AmmoBox;
		if (NewPickup->bTossedFromContainer) NewPickup->OnRep_TossedFromContainer();
	}

	return NewPickup;
}

AFortPickupAthena* FortInventory::SpawnPickup(FVector Loc, UFortItemDefinition* ItemDefinition, int Count, int LoadedAmmo, EFortPickupSourceTypeFlag SourceTypeFlag, EFortPickupSpawnSource SpawnSource, AFortPlayerPawn* Pawn, bool Toss)
{
	return SpawnPickup(Loc, MakeItemEntry(ItemDefinition, Count, 0), SourceTypeFlag, SpawnSource, Pawn, -1, Toss, true, true);
}

AFortPickup* FortInventory::K2_SpawnPickupInWorldHook(UObject* Context, FFrame& Stack, AFortPickup** Ret)
{
    UObject* WorldContextObject;                                       // (Parm, ZeroConstructor, IsPlainOldData, NoDestructor, HasGetValueTypeHash, NativeAccessSpecifierPublic)
    UFortWorldItemDefinition* ItemDefinition;                                           // (Parm, ZeroConstructor, IsPlainOldData, NoDestructor, HasGetValueTypeHash, NativeAccessSpecifierPublic)
    int                                                NumberToSpawn;                                            // (Parm, ZeroConstructor, IsPlainOldData, NoDestructor, HasGetValueTypeHash, NativeAccessSpecifierPublic)
    FVector                                     Position;                                                 // (Parm, ZeroConstructor, IsPlainOldData, NoDestructor, HasGetValueTypeHash, NativeAccessSpecifierPublic)
    FVector                                     Direction;                                                // (Parm, ZeroConstructor, IsPlainOldData, NoDestructor, HasGetValueTypeHash, NativeAccessSpecifierPublic)
    int                                                OverrideMaxStackCount;                                    // (Parm, ZeroConstructor, IsPlainOldData, NoDestructor, HasGetValueTypeHash, NativeAccessSpecifierPublic)
    bool                                               bToss;                                                    // (Parm, ZeroConstructor, IsPlainOldData, NoDestructor, HasGetValueTypeHash, NativeAccessSpecifierPublic)
    bool                                               bRandomRotation;                                          // (Parm, ZeroConstructor, IsPlainOldData, NoDestructor, HasGetValueTypeHash, NativeAccessSpecifierPublic)
    bool                                               bBlockedFromAutoPickup;                                   // (Parm, ZeroConstructor, IsPlainOldData, NoDestructor, HasGetValueTypeHash, NativeAccessSpecifierPublic)
    int                                                PickupInstigatorHandle;                                   // (Parm, ZeroConstructor, IsPlainOldData, NoDestructor, HasGetValueTypeHash, NativeAccessSpecifierPublic)
    uint8                          SourceType;                                               // (Parm, ZeroConstructor, IsPlainOldData, NoDestructor, HasGetValueTypeHash, NativeAccessSpecifierPublic)
    uint8                             Source;                                                   // (Parm, ZeroConstructor, IsPlainOldData, NoDestructor, HasGetValueTypeHash, NativeAccessSpecifierPublic)
    AFortPlayerController* OptionalOwnerPC;                                          // (Parm, ZeroConstructor, IsPlainOldData, NoDestructor, HasGetValueTypeHash, NativeAccessSpecifierPublic)
    bool                                               bPickupOnlyRelevantToOwner;                               // (Parm, ZeroConstructor, IsPlainOldData, NoDestructor, HasGetValueTypeHash, NativeAccessSpecifierPublic)

    Stack.StepCompiledIn(&WorldContextObject);
    Stack.StepCompiledIn(&ItemDefinition);
    Stack.StepCompiledIn(&NumberToSpawn);
    Stack.StepCompiledIn(&Position);
    Stack.StepCompiledIn(&Direction);
    Stack.StepCompiledIn(&OverrideMaxStackCount);
    Stack.StepCompiledIn(&bToss);
    Stack.StepCompiledIn(&bRandomRotation);
    Stack.StepCompiledIn(&bBlockedFromAutoPickup);
    Stack.StepCompiledIn(&PickupInstigatorHandle);
    Stack.StepCompiledIn(&SourceType);
    Stack.StepCompiledIn(&Source);
    Stack.StepCompiledIn(&OptionalOwnerPC);
    Stack.StepCompiledIn(&bPickupOnlyRelevantToOwner);

	printf("K2_SpawnPickupInWorldHook called with ItemDefinition: %s, NumberToSpawn: %d, Position: (%f, %f, %f)\n",
		ItemDefinition ? ItemDefinition->GetName().c_str() : "nullptr",
		NumberToSpawn,
		Position.X, Position.Y, Position.Z);

    auto Pawn = OptionalOwnerPC ? OptionalOwnerPC->MyFortPawn : nullptr;

    auto GameState = Runtime::Cast<AFortGameStateAthena>(UWorld::GetWorld()->GameState);

    auto NewPickup = FortInventory::SpawnPickup(Position, ItemDefinition, NumberToSpawn, 0);

    K2_SpawnPickupInWorldOriginal(Context, Stack, Ret);

    *Ret = NewPickup;
    return *Ret;
}

void FortInventory::Init()
{
    Runtime::ExecVFT<AFortPlayerControllerAthena>("/Script/FortniteGame.FortPlayerController.ServerExecuteInventoryItem", ServerExecuteInventoryItem, ServerExecuteInventoryItemOG);
	Runtime::Exec("/Script/FortniteGame.FortKismetLibrary.K2_SpawnPickupInWorld", K2_SpawnPickupInWorldHook, K2_SpawnPickupInWorldOriginal);
}
