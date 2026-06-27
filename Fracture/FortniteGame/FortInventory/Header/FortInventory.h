#pragma once
#include "../framework.h"

namespace FortInventory
{
    UFortWorldItem* GiveItem(AFortPlayerController* PlayerController, UFortItemDefinition* Definition, int Count = 1, int LoadedAmmo = 0, int Level = 0);
    DefHookOg(void, ServerExecuteInventoryItem, AFortPlayerControllerAthena* PlayerController, FGuid ItemGuid);
    void ReplaceEntry(AFortPlayerController*, FFortItemEntry&);
    void Remove(AFortPlayerController* PlayerController, FGuid Guid, int AmountToRemove = -1);
    AFortPickupAthena* SpawnPickup(FVector, const FFortItemEntry&, EFortPickupSourceTypeFlag SourceTypeFlag = EFortPickupSourceTypeFlag::Tossed, EFortPickupSpawnSource SpawnSource = EFortPickupSpawnSource::Unset, AFortPlayerPawn* Pawn = nullptr, int OverrideCount = -1, bool Toss = true, bool RandomRotation = true, bool bCombine = true);
    AFortPickupAthena* SpawnPickup(FVector, UFortItemDefinition*, int, int, EFortPickupSourceTypeFlag SourceTypeFlag = EFortPickupSourceTypeFlag::Tossed, EFortPickupSpawnSource SpawnSource = EFortPickupSpawnSource::Unset, AFortPlayerPawn* Pawn = nullptr, bool Toss = true);
    FFortItemEntry MakeItemEntry(UFortItemDefinition*, int32, int32);
    FFortRangedWeaponStats* GetStats(UFortWeaponItemDefinition*);
    EFortQuickBars GetQuickbar(UFortItemDefinition* ItemDefinition);
	AFortPickup* K2_SpawnPickupInWorldHook(UObject* Context, FFrame& Stack, AFortPickup** Ret);
	inline AFortPickup* (*K2_SpawnPickupInWorldOriginal)(UObject* Context, FFrame& Stack, AFortPickup** Ret);


	inline int GetLevel(const FDataTableCategoryHandle& CategoryHandle)
	{
		auto GameMode = (AFortGameModeAthena*)UWorld::GetWorld()->AuthorityGameMode;
		auto GameState = (AFortGameStateAthena*)GameMode->GameState;

		if (!CategoryHandle.DataTable)
			return 0;

		if (!CategoryHandle.RowContents.ComparisonIndex)
			return 0;

		TArray<FFortLootLevelData*> LootLevelData;

		for (auto& LootLevelDataPair : CategoryHandle.DataTable->RowMap)
		{
			FFortLootLevelData* Value = reinterpret_cast<FFortLootLevelData*>(LootLevelDataPair.Value());
			if (Value->category != CategoryHandle.RowContents)
				continue;

			LootLevelData.Add(Value);
		}

		if (LootLevelData.Num() > 0)
		{
			int ind = -1;
			int ll = 0;

			for (int i = 0; i < LootLevelData.Num(); i++)
			{
				if (LootLevelData[i]->LootLevel <= GameState->WorldLevel && LootLevelData[i]->LootLevel > ll)
				{
					ll = LootLevelData[i]->LootLevel;
					ind = i;
				}
			}

			if (ind != -1)
			{
				auto subbed = LootLevelData[ind]->MaxItemLevel - LootLevelData[ind]->MinItemLevel;

				if (subbed <= -1)
					subbed = 0;
				else
				{
					auto calc = (int)(((float)rand() / 32767) * (float)(subbed + 1));
					if (calc <= subbed)
						subbed = calc;
				}

				return subbed + LootLevelData[ind]->MinItemLevel;
			}
		}

		return 0;
	}

    void Init();
}