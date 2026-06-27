#pragma once
#include "../framework.h"
#include <map>
#include <numeric>
#include "../../FortInventory/Header/FortInventory.h"
namespace BuildingContainer
{
    template <typename T>
    static T* PickWeighted(TArray<T*>& Map, float (*RandFunc)(float), bool bCheckZero = true) {
        float TotalWeight = std::accumulate(Map.begin(), Map.end(), 0.0f, [&](float acc, T*& p) { return acc + p->Weight; });
        float RandomNumber = RandFunc(TotalWeight);

        for (auto& Element : Map)
        {
            float Weight = Element->Weight;
            if (bCheckZero && Weight == 0)
                continue;

            if (RandomNumber <= Weight) return Element;

            RandomNumber -= Weight;
        }

        return nullptr;
    }

    inline TArray<FFortLootTierData*> TierDataAllGroups;
    inline TArray<FFortLootPackageData*> LPGroupsAll;

    inline void SetupLDSForPackage(TArray<FFortItemEntry>& LootDrops, SDK::FName Package, int i, FName TierGroup, int WorldLevel = ((AFortGameStateAthena*)UWorld::GetWorld()->GameState)->WorldLevel) {
        TArray<FFortLootPackageData*> LPGroups;
        for (auto const& Val : LPGroupsAll)
        {
            if (!Val)
                continue;

            if (Val->LootPackageID != Package)
                continue;
            if (i != -1 && Val->LootPackageCategory != i)
                continue;
            if (WorldLevel >= 0) {
                if (Val->MaxWorldLevel >= 0 && WorldLevel > Val->MaxWorldLevel)
                    continue;
                if (Val->MinWorldLevel >= 0 && WorldLevel < Val->MinWorldLevel)
                    continue;
            }

            LPGroups.Add(Val);
        }
        if (LPGroups.Num() == 0)
            return;

        auto LootPackage = PickWeighted(LPGroups, [](float Total) { return ((float)rand() / 32767.f) * Total; });
        if (!LootPackage)
            return;

        if (LootPackage->LootPackageCall.Num() > 1)
        {
            for (int i = 0; i < LootPackage->Count; i++)
                SetupLDSForPackage(LootDrops, UKismetStringLibrary::Conv_StringToName(LootPackage->LootPackageCall), 0, TierGroup);

            return;
        }

        auto ItemDefinition = Runtime::Cast<UFortWorldItemDefinition>(LootPackage->ItemDefinition.NewGet());
        if (!ItemDefinition)
            return;

        bool found = false;
        for (auto& LootDrop : LootDrops) {
            if (LootDrop.ItemDefinition == ItemDefinition) {
                LootDrop.Count += LootPackage->Count;
                if (LootDrop.Count > ItemDefinition->MaxStackSize.Value) {
                    auto OGCount = LootDrop.Count;
                    LootDrop.Count = ItemDefinition->MaxStackSize.Value;

                    if (FortInventory::GetQuickbar(LootDrop.ItemDefinition) == EFortQuickBars::Secondary) LootDrops.Add(FortInventory::MakeItemEntry(ItemDefinition, OGCount - ItemDefinition->MaxStackSize.Value, std::clamp(FortInventory::GetLevel(ItemDefinition->LootLevelData), ItemDefinition->MinLevel, ItemDefinition->MaxLevel)));
                }
                if (FortInventory::GetQuickbar(LootDrop.ItemDefinition) == EFortQuickBars::Secondary) found = true;
            }
        }

        if (!found && LootPackage->Count > 0) {
            LootDrops.Add(FortInventory::MakeItemEntry(ItemDefinition, LootPackage->Count, std::clamp(FortInventory::GetLevel(ItemDefinition->LootLevelData), ItemDefinition->MinLevel, ItemDefinition->MaxLevel)));
        }
    }

    inline void SetupLootGroups(AFortGameStateAthena* GameState)
    {
        if (!GameState) return;

        if (LPGroupsAll.Num() > 0 && TierDataAllGroups.Num() > 0) {
            return;
        }

        static UDataTable* LootPackages = nullptr;
        static UDataTable* LootTierData = nullptr;

        if (!LootPackages || !LootTierData) {
            LootPackages = GameState->CurrentPlaylistInfo.BasePlaylist->LootPackages.NewGet();
            LootTierData = GameState->CurrentPlaylistInfo.BasePlaylist->LootTierData.NewGet();

            if (!LootPackages || !LootTierData)
            {
                LootPackages = Runtime::StaticLoadObject<UDataTable>("/Game/Items/DataTables/AthenaLootTierData_Client.AthenaLootTierData_Client");
                LootTierData = Runtime::StaticLoadObject<UDataTable>("/Game/Items/DataTables/AthenaLootPackages_Client.AthenaLootPackages_Client");
            }
        }

        if (LootPackages)
        {
            for (auto& [Key, Val] : (TMap<FName, FFortLootPackageData*>)LootPackages->RowMap) {
                LPGroupsAll.Add(Val);
            }
            UCompositeDataTable* CompTable = Runtime::Cast<UCompositeDataTable>(LootPackages);
            if (CompTable) {
                for (auto& PT : CompTable->ParentTables) {
                    for (auto& [Key, Val] : (TMap<FName, FFortLootPackageData*>) PT->RowMap) {
                        LPGroupsAll.Add(Val);
                    }
                }
            }
        }
        if (LootTierData) {
            if (auto CompositeTable = Runtime::Cast<UCompositeDataTable>(LootTierData)) {
                for (auto& ParentTable : CompositeTable->ParentTables) {
                    for (auto& [Key, Val] : (TMap<FName, FFortLootTierData*>) ParentTable->RowMap) {
                        if (!Val) continue;
                        TierDataAllGroups.Add(Val);
                    }
                }
            }
            for (auto& [Key, Val] : (TMap<FName, FFortLootTierData*>) LootTierData->RowMap) {
                if (!Val) continue;
                TierDataAllGroups.Add(Val);
            }
        }

        auto GameFeatureDataArray = GetObjectsOfClass<UFortGameFeatureData>();

        for (const auto& GameFeatureData : GameFeatureDataArray) {
            auto LootTableData = GameFeatureData->DefaultLootTableData;
            if (auto LootPackageData = LootTableData.LootPackageData.NewGet())
            {
                for (auto& [Key, Val] : (TMap<FName, FFortLootPackageData*>)LootPackageData->RowMap) {
                    LPGroupsAll.Add(Val);
                }
                UCompositeDataTable* CompTable = Runtime::Cast<UCompositeDataTable>(LootPackageData);
                if (CompTable) {
                    for (auto& PT : CompTable->ParentTables) {
                        for (auto& [Key, Val] : (TMap<FName, FFortLootPackageData*>) PT->RowMap) {
                            LPGroupsAll.Add(Val);
                        }
                    }
                }
            }
            if (auto LootTierDataTable = LootTableData.LootTierData.NewGet()) {
                if (auto CompositeTable = Runtime::Cast<UCompositeDataTable>(LootTierDataTable)) {
                    for (auto& ParentTable : CompositeTable->ParentTables) {
                        for (auto& [Key, Val] : (TMap<FName, FFortLootTierData*>) ParentTable->RowMap) {
                            if (!Val) continue;
                            TierDataAllGroups.Add(Val);
                        }
                    }
                }
                for (auto& [Key, Val] : (TMap<FName, FFortLootTierData*>) LootTierDataTable->RowMap) {
                    if (!Val) continue;
                    TierDataAllGroups.Add(Val);
                }
            }
        }
    }

    inline TArray<FFortItemEntry> PickLootDrops(FName TierGroup, int LootTier = -1, int WorldLevel = ((AFortGameStateAthena*)UWorld::GetWorld()->GameState)->WorldLevel) {

        SetupLootGroups(((AFortGameStateAthena*)UWorld::GetWorld()->GameState));

        if (!TierDataAllGroups.Num())
        {
            printf("NO TIER DATAT ALL GHROUPSASF\n");
        }

        TArray<FFortLootTierData*> TierDataGroups;
        for (auto const& Val : TierDataAllGroups) {
            if (Val->TierGroup == TierGroup && (LootTier == -1 ? true : LootTier == Val->LootTier))
                TierDataGroups.Add(Val);
        }
        auto LootTierData = PickWeighted(TierDataGroups, [](float Total) { return ((float)rand() / 32767.f) * Total; });
        if (!LootTierData)
            return {};

        float DropCount = 0;
        if (LootTierData->NumLootPackageDrops > 0) {
            DropCount = LootTierData->NumLootPackageDrops < 1 ? 1 : (float)((int)((LootTierData->NumLootPackageDrops * 2) - .5f) >> 1);

            if (LootTierData->NumLootPackageDrops > 1) {
                float idk = LootTierData->NumLootPackageDrops - DropCount;

                if (idk > 0.0000099999997f)
                    DropCount += idk >= ((float)rand() / 32767);
            }
        }

        float AmountOfLootDrops = 0;
        float MinLootDrops = 0;

        for (auto& Min : LootTierData->LootPackageCategoryMinArray)
            AmountOfLootDrops += Min;

        int SumWeights = 0;

        for (int i = 0; i < LootTierData->LootPackageCategoryWeightArray.Num(); ++i)
            if (LootTierData->LootPackageCategoryWeightArray[i] > 0 && LootTierData->LootPackageCategoryMaxArray[i] != 0)
                SumWeights += LootTierData->LootPackageCategoryWeightArray[i];

        while (SumWeights > 0)
        {
            AmountOfLootDrops++;

            if (AmountOfLootDrops >= LootTierData->NumLootPackageDrops) {
                AmountOfLootDrops = AmountOfLootDrops;
                break;
            }

            SumWeights--;
        }

        if (!AmountOfLootDrops)
            AmountOfLootDrops = AmountOfLootDrops;
        
        TArray<FFortItemEntry> LootDrops;

        for (int i = 0; i < AmountOfLootDrops && i < LootTierData->LootPackageCategoryMinArray.Num(); i++)
            for (int j = 0; j < LootTierData->LootPackageCategoryMinArray[i] && LootTierData->LootPackageCategoryMinArray[i] >= 1; j++)
                SetupLDSForPackage(LootDrops, LootTierData->LootPackage, i, TierGroup, WorldLevel);

        std::map<UFortWorldItemDefinition*, int32> AmmoMap;
        for (auto& Item : LootDrops)
            if (Item.ItemDefinition->IsA<UFortWeaponRangedItemDefinition>() && !Item.ItemDefinition->IsStackable() && ((UFortWorldItemDefinition*)Item.ItemDefinition)->GetAmmoWorldItemDefinition_BP())
            {
                auto AmmoDefinition = ((UFortWorldItemDefinition*)Item.ItemDefinition)->GetAmmoWorldItemDefinition_BP();
                int i = 0;
                auto AmmoEntry = LootDrops.Search([&](FFortItemEntry& Entry)
                    {
                        if (AmmoMap[AmmoDefinition] > 0 && i < AmmoMap[AmmoDefinition])
                        {
                            i++;
                            return false;
                        }
                        AmmoMap[AmmoDefinition]++;
                        return Entry.ItemDefinition == AmmoDefinition;
                    });

                if (AmmoEntry)
                    continue;

                FFortLootPackageData* Group = nullptr;
                static auto AmmoSmall = UKismetStringLibrary::Conv_StringToName(L"WorldList.AthenaAmmoSmall");
                for (auto const& Val : LPGroupsAll)
                    if (Val->LootPackageID == AmmoSmall && Val->ItemDefinition.NewGet() == AmmoDefinition)
                    {
                        Group = Val;
                        break;
                    }

                if (Group)
                    LootDrops.Add(FortInventory::MakeItemEntry(AmmoDefinition, Group->Count, 0));
            }

        return LootDrops;
    }

    inline bool SpawnLoot(ABuildingContainer* Container) {
        auto GameState = Runtime::Cast<AFortGameStateAthena>(UWorld::GetWorld()->GameState);
        auto GameMode = Runtime::Cast<AFortGameModeAthena>(UWorld::GetWorld()->AuthorityGameMode);
        if (!GameState || !GameMode || !Container || Container->bAlreadySearched)
            return false;

        FName LootTierGroupToUse = Container->SearchLootTierGroup;

        for (auto& [SupportTierGroup, Redirect] : GameMode->RedirectAthenaLootTierGroups) {
            if (LootTierGroupToUse == SupportTierGroup) {
                LootTierGroupToUse = Redirect;
                break;
            }
        }

        FVector BaseLocation = Container->K2_GetActorLocation();
        FVector OffsetLocation = BaseLocation + (Container->GetActorForwardVector() * Container->LootSpawnLocation_Athena.X) + (Container->GetActorRightVector() * Container->LootSpawnLocation_Athena.Y) + (Container->GetActorUpVector() * Container->LootSpawnLocation_Athena.Z);
        for (const FFortItemEntry& Entry : PickLootDrops(LootTierGroupToUse)) {
            if (!Entry.ItemDefinition)
                continue;
            FortInventory::SpawnPickup(OffsetLocation, Entry, EFortPickupSourceTypeFlag::Container, EFortPickupSpawnSource::Unset);
        }

        Container->bAlreadySearched = true;
        Container->OnRep_bAlreadySearched();
        Container->SearchBounceData.SearchAnimationCount++;
        Container->BounceContainer();

        return Container;
    }
}