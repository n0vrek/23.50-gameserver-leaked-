#include "pch.h"
#include "../../../framework.h"
#include "../Header/FortPlayerController.h"
#include "../../../Engine/FItemAndCount/Header/ItemAndCount.h"
#include "../../../Config.h"
#include "../../FortInventory/Header/FortInventory.h"
#include <map>

#include "../../../Engine/NetDriver/Header/NetDriver.h"
#include "../../../include/discord.h"
#include "../../../Nexa/Nexa.h"
#include "../../../Nexa/BroadcastMatchResults/BroadcastMatchResults.h"
#include "../../../Nexa/Game/NexaGame.h"
#include "../../FortQuestObjective/Header/FortQuestObjective.h"

void FortPlayerController::ServerAttemptAircraftJump(UFortControllerComponent_Aircraft* Comp, FRotator Rotation)
{
	serverStartedNotify(); // works for now ig
	auto PlayerController = (AFortPlayerController*)Comp->GetOwner();
	auto GameMode = (AFortGameModeAthena*)UWorld::GetWorld()->AuthorityGameMode;
	auto GameState = (AFortGameStateAthena*)UWorld::GetWorld()->GameState;

	if (PlayerController && PlayerController->WorldInventory)
	{
		for (int i = PlayerController->WorldInventory->Inventory.ItemInstances.Num() - 1; i >= 0; --i) {
			PlayerController->WorldInventory->Inventory.ItemInstances.Remove(i);
		}
		for (int i = PlayerController->WorldInventory->Inventory.ReplicatedEntries.Num() - 1; i >= 0; --i) {
			PlayerController->WorldInventory->Inventory.ReplicatedEntries.Remove(i);
		}
	}

	if (!Config::GetSettings().bLateGame)
	{
		GameMode->RestartPlayer(PlayerController);
		PlayerController->ControlRotation = Rotation;
	}
	else
	{
		auto Transform = GameState->Aircrafts[0]->GetTransform();
		Transform.Translation.Z -= UKismetMathLibrary::RandomIntegerInRange(370, 1000);
		Transform.Translation.X += UKismetMathLibrary::RandomIntegerInRange(200, 1000);
		Transform.Translation.Y -= UKismetMathLibrary::RandomIntegerInRange(200, 1000);

		GameMode->RestartPlayerAtTransform(PlayerController, Transform);
	}

	Nexa::SetStartingPlayers(GameMode->AlivePlayers.Num());

	if (PlayerController->MyFortPawn)
	{
		PlayerController->MyFortPawn->BeginSkydiving(true);
		PlayerController->MyFortPawn->SetHealth(100);

		if (Config::GetSettings().bLateGame)
		{
			PlayerController->MyFortPawn->SetHealth(100);
			PlayerController->MyFortPawn->SetShield(100);

			FortInventory::GiveItem(PlayerController, ItemAndCount::GetResource(EFortResourceType::Wood), 999);
			FortInventory::GiveItem(PlayerController, ItemAndCount::GetResource(EFortResourceType::Stone), 999);
			FortInventory::GiveItem(PlayerController, ItemAndCount::GetResource(EFortResourceType::Metal), 999);

			const std::map<EAmmoType, int> Ammo = {
				{EAmmoType::Assault, 250},
				{EAmmoType::Shotgun, 50},
				{EAmmoType::Submachine, 400},
				{EAmmoType::Rocket, 6},
				{EAmmoType::Sniper, 20}
			};

			for (const auto& [Type, Count] : Ammo) {
				FortInventory::GiveItem(PlayerController, ItemAndCount::GetAmmo(Type), Count);
			}

			FItemAndCount Shotgun;
			do {
				Shotgun = ItemAndCount::GetShotguns();
			} while (!Shotgun.Item);

			FItemAndCount AssaultRifle;
			do {
				AssaultRifle = ItemAndCount::GetAssaultRifles();
			} while (!AssaultRifle.Item);

			FItemAndCount Sniper;
			do {
				Sniper = ItemAndCount::GetSnipers();
			} while (!Sniper.Item);

			FItemAndCount Heal;
			do {
				Heal = ItemAndCount::GetHeals();
			} while (!Heal.Item);

			FItemAndCount HealSlot2;
			do {
				HealSlot2 = ItemAndCount::GetHeals();
			} while (!HealSlot2.Item || HealSlot2.Item == Heal.Item);

			int ShotgunClipSize = FortInventory::GetStats((UFortWeaponItemDefinition*)Shotgun.Item)->ClipSize;
			int AssaultRifleClipSize = FortInventory::GetStats((UFortWeaponItemDefinition*)AssaultRifle.Item)->ClipSize;
			int SniperClipSize = FortInventory::GetStats((UFortWeaponItemDefinition*)Sniper.Item)->ClipSize;
			int HealClipSize = Heal.Item->IsA<UFortWeaponItemDefinition>() ? FortInventory::GetStats((UFortWeaponItemDefinition*)Heal.Item)->ClipSize : 0;
			int HealSlot2ClipSize = HealSlot2.Item->IsA<UFortWeaponItemDefinition>() ? FortInventory::GetStats((UFortWeaponItemDefinition*)HealSlot2.Item)->ClipSize : 0;

			FortInventory::GiveItem(PlayerController, AssaultRifle.Item, AssaultRifle.Count, AssaultRifleClipSize);
			FortInventory::GiveItem(PlayerController, Shotgun.Item, Shotgun.Count, ShotgunClipSize);
			FortInventory::GiveItem(PlayerController, Sniper.Item, Sniper.Count, SniperClipSize);
			FortInventory::GiveItem(PlayerController, Heal.Item, Heal.Count, HealClipSize);
			FortInventory::GiveItem(PlayerController, HealSlot2.Item, HealSlot2.Count, HealSlot2ClipSize);

			for (auto& StartingItem : GameMode->StartingItems)
			{
				if (StartingItem.Item && StartingItem.Item->GetName().find("Smart") == std::string::npos)
				{
					FortInventory::GiveItem(PlayerController, StartingItem.Item, StartingItem.Count);
				}
			}

			if (PlayerController->CosmeticLoadoutPC.Pickaxe && PlayerController->CosmeticLoadoutPC.Pickaxe->WeaponDefinition)
			{
				FortInventory::GiveItem(PlayerController, PlayerController->CosmeticLoadoutPC.Pickaxe->WeaponDefinition);
			}
		}

		static bool bFirst = false;
		if (Config::GetSettings().bLateGame && !bFirst)
		{
			bFirst = true;
			for (auto& Player : GameMode->AlivePlayers)
			{
				if (Player->IsInAircraft())
				{
					Player->GetAircraftComponent()->ServerAttemptAircraftJump({});
				}
			}

			GameState->SafeZonesStartTime = 0.0001f;
			GameState->GamePhase = EAthenaGamePhase::SafeZones;
			GameState->GamePhaseStep = EAthenaGamePhaseStep::StormForming;
			GameState->OnRep_GamePhase(EAthenaGamePhase::Aircraft);
		}
	}
}

void FortPlayerController::ServerPlayEmoteItem(AFortPlayerController* PlayerController, UFortMontageItemDefinitionBase* Asset)
{
    if (!PlayerController || !PlayerController->PlayerState || !PlayerController->MyFortPawn || !Asset)
        return;

    auto PlayerStateAthena = PlayerController->PlayerState->Cast<AFortPlayerStateAthena>();
    if (!PlayerStateAthena)
        return;

    auto* AbilitySystemComponent = PlayerStateAthena->AbilitySystemComponent;
    if (!AbilitySystemComponent)
        return;

    UObject* Ability = nullptr;

    if (auto* SprayItem = Asset->Cast<UAthenaSprayItemDefinition>())
    {
        Ability = UGAB_Spray_Generic_C::GetDefaultObj();
    }
    else if (auto* ToyItem = Asset->Cast<UAthenaToyItemDefinition>())
    {
        // Not supported yet; skip
    }
    else if (auto* DanceItem = Asset->Cast<UAthenaDanceItemDefinition>())
    {
        const auto& CustomDanceAbility = DanceItem->CustomDanceAbility;

        if (!CustomDanceAbility.ObjectID.AssetPath.AssetName.ToString().empty() &&
            CustomDanceAbility.ObjectID.AssetPath.AssetName.ToString() != "None")
        {
            auto* FoundClass = (UGameplayAbility*)Runtime::StaticFindObject<UClass>(
                CustomDanceAbility.ObjectID.AssetPath.AssetName.ToString().c_str());

            if (FoundClass)
                Ability = FoundClass->GetDefaultObj();
        }
        else
        {
            Ability = UGAB_Emote_Generic_C::GetDefaultObj();
        }

        PlayerController->MyFortPawn->bMovingEmote = DanceItem->bMovingEmote;
        PlayerController->MyFortPawn->bMovingEmoteForwardOnly = DanceItem->bMoveForwardOnly;
        PlayerController->MyFortPawn->bMovingEmoteFollowingOnly = DanceItem->bMoveFollowingOnly;
        PlayerController->MyFortPawn->EmoteWalkSpeed = DanceItem->WalkForwardSpeed;
        static auto EmoteAbilityClass = Runtime::StaticFindObject<UBlueprintGeneratedClass>("/Game/Abilities/Emotes/GAB_Emote_Generic.GAB_Emote_Generic_C");
        Ability = DanceItem->CustomDanceAbility->Size ? DanceItem->CustomDanceAbility->DefaultObject : EmoteAbilityClass->DefaultObject;
    }

    if (Ability)
    {
        FGameplayAbilitySpec NewSpec;
        ((void(*)(FGameplayAbilitySpec*, UObject*, int, int, UObject*))
            uint64_t(IMAGEBASE + 0x6D0EE0C))(&NewSpec, Ability, 1, -1, Asset);

        FGameplayAbilitySpecHandle SpecHandle;
        ((void(*)(UFortAbilitySystemComponent*, FGameplayAbilitySpecHandle*, FGameplayAbilitySpec*, void*))
            uint64_t(IMAGEBASE + 0x6D20A90))(AbilitySystemComponent->Cast<UFortAbilitySystemComponent>(), &SpecHandle, &NewSpec, nullptr);
    }
}

void FortPlayerController::GetPlayerViewPoint(AFortPlayerControllerAthena* PC, FVector& Location, FRotator& Rotation)
{
	if (PC && PC->StateName == UKismetStringLibrary::Conv_StringToName(L"Spectating"))
	{
		Location = PC->LastSpectatorSyncLocation;
		Rotation = PC->LastSpectatorSyncRotation;
	}
	else if (PC) {
		Location = PC->GetViewTarget()->K2_GetActorLocation();
		Rotation = PC->GetControlRotation();
	}
	else {
		return GetPlayerViewPointOG(PC, Location, Rotation);
	}
}

void FortPlayerController::ServerClientIsReadyToRespawn(AFortPlayerControllerAthena* PlayerController)
{
	if (!PlayerController) return;
	auto GameMode = (AFortGameModeAthena*)UWorld::GetWorld()->AuthorityGameMode;
	auto GameState = (AFortGameStateAthena*)GameMode->GameState;
	auto PlayerState = (AFortPlayerStateAthena*)PlayerController->PlayerState;
	bool bRespawningAllowed = GameState && PlayerState ? GameState->IsRespawningAllowed(PlayerState) : false;
	
	if (bRespawningAllowed && Config::GetSettings().bRespawning)
	{
		PlayerState->RespawnData.bClientIsReady = true;
		if (!GameState->SafeZoneIndicator) return;
		FVector SafeZoneCenter = GameMode->SafeZoneLocations[GameState->SafeZoneIndicator->CurrentPhase];
		SafeZoneCenter.Z += 15000.f;
		
		FTransform SpawnTransform{};
		SpawnTransform.Translation = SafeZoneCenter;
		SpawnTransform.Rotation = FRotator(PlayerState->RespawnData.RespawnRotation.Pitch, PlayerState->RespawnData.RespawnRotation.Yaw, PlayerState->RespawnData.RespawnRotation.Roll);
		SpawnTransform.Scale3D = FVector(1, 1, 1); 

		AFortPlayerPawn* Pawn = GameMode->SpawnDefaultPawnAtTransform(PlayerController, SpawnTransform)->Cast<AFortPlayerPawn>();
		if (!Pawn) return;

		PlayerController->Possess(Pawn);
		Pawn->SetHealth(100);
		Pawn->SetMaxHealth(100);
		if (Config::GetSettings().bLateGame)
		{
			Pawn->SetShield(100);
			Pawn->SetMaxShield(100);
			TArray<FGuid> RemoveThese;

			for (auto& Entry : PlayerController->WorldInventory->Inventory.ReplicatedEntries) {
				RemoveThese.Add(Entry.ItemGuid);
			}

			for (auto& Entry : PlayerController->WorldInventory->Inventory.ItemInstances) {
				RemoveThese.Add(Entry->ItemEntry.ItemGuid);
			}

			for (auto& Guid : RemoveThese) {
				FortInventory::Remove(PlayerController, Guid);
			}

			PlayerController->WorldInventory->Inventory.ReplicatedEntries.Clear();
			PlayerController->WorldInventory->Inventory.ItemInstances.Clear();

			for (auto& StartingItem : ((AFortGameModeAthena*)UWorld::GetWorld()->AuthorityGameMode)->StartingItems)
			{
				if (StartingItem.Item->GetName().contains("Smart"))
					continue;
				
				if (StartingItem.Count)
					FortInventory::GiveItem(PlayerController, StartingItem.Item, StartingItem.Count);
			}

			FortInventory::GiveItem(PlayerController, PlayerController->CosmeticLoadoutPC.Pickaxe->WeaponDefinition);
			
			FortInventory::GiveItem(PlayerController, ItemAndCount::GetResource(EFortResourceType::Wood), 999);
			FortInventory::GiveItem(PlayerController, ItemAndCount::GetResource(EFortResourceType::Stone), 999);
			FortInventory::GiveItem(PlayerController, ItemAndCount::GetResource(EFortResourceType::Metal), 999);

			const std::map<EAmmoType, int> Ammo = {
				{EAmmoType::Assault, 250},
				{EAmmoType::Shotgun, 50},
				{EAmmoType::Submachine, 400},
				{EAmmoType::Rocket, 6},
				{EAmmoType::Sniper, 20}
			};

			for (const auto& [Type, Count] : Ammo) {
				FortInventory::GiveItem(PlayerController, ItemAndCount::GetAmmo(Type), Count);
			}

			FItemAndCount Shotgun;
			do {
				Shotgun = ItemAndCount::GetShotguns();
			} while (!Shotgun.Item);

			FItemAndCount AssaultRifle;
			do {
				AssaultRifle = ItemAndCount::GetAssaultRifles();
			} while (!AssaultRifle.Item);

			FItemAndCount Sniper;
			do {
				Sniper = ItemAndCount::GetSnipers();
			} while (!Sniper.Item);

			FItemAndCount Heal;
			do {
				Heal = ItemAndCount::GetHeals();
			} while (!Heal.Item);

			FItemAndCount HealSlot2;
			do {
				HealSlot2 = ItemAndCount::GetHeals();
				if (HealSlot2.Item == Heal.Item) {
					HealSlot2 = ItemAndCount::GetHeals();
				}
			} while (!HealSlot2.Item);

			int ShotgunClipSize = FortInventory::GetStats((UFortWeaponItemDefinition*)Shotgun.Item)->ClipSize;
			int AssaultRifleClipSize = FortInventory::GetStats((UFortWeaponItemDefinition*)AssaultRifle.Item)->ClipSize;
			int SniperClipSize = FortInventory::GetStats((UFortWeaponItemDefinition*)Sniper.Item)->ClipSize;
			int HealClipSize = Heal.Item->IsA<UFortWeaponItemDefinition>() ? FortInventory::GetStats((UFortWeaponItemDefinition*)Heal.Item)->ClipSize : 0;
			int HealSlot2ClipSize = HealSlot2.Item->IsA<UFortWeaponItemDefinition>() ? FortInventory::GetStats((UFortWeaponItemDefinition*)HealSlot2.Item)->ClipSize : 0;

			FortInventory::GiveItem(PlayerController, AssaultRifle.Item, AssaultRifle.Count, AssaultRifleClipSize);
			FortInventory::GiveItem(PlayerController, Shotgun.Item, Shotgun.Count, ShotgunClipSize);
			FortInventory::GiveItem(PlayerController, Sniper.Item, Sniper.Count, SniperClipSize);
			FortInventory::GiveItem(PlayerController, Heal.Item, Heal.Count, HealClipSize);
			FortInventory::GiveItem(PlayerController, HealSlot2.Item, HealSlot2.Count, HealSlot2ClipSize);
		}

		PlayerController->RespawnPlayerAfterDeath(true);

		Pawn->BeginSkydiving(true);
		Pawn->bIsRespawning = false;
		PlayerState->RespawnData.bRespawnDataAvailable = false;
	}
}

void FortPlayerController::ClientOnPawnDied(AFortPlayerControllerAthena* PlayerController, FFortPlayerDeathReport& DeathReport)
{
	static auto SFName = UKismetStringLibrary::Conv_StringToName(L"Spectating");
	if (!PlayerController)
		return ClientOnPawnDiedOG(PlayerController, DeathReport);

	auto GameMode = (AFortGameModeAthena*)UWorld::GetWorld()->AuthorityGameMode;
	auto GameState = (AFortGameStateAthena*)UWorld::GetWorld()->GameState;
	auto PlayerState = (AFortPlayerStateAthena*)PlayerController->PlayerState;
	
	if (!PlayerState || !GameState || !GameMode) return;

	auto KillerPlayerState = (AFortPlayerStateAthena*)DeathReport.KillerPlayerState;
	auto KillerPawn = DeathReport.KillerPawn->Cast<AFortPlayerPawnAthena>();
	auto VictimPawn = (AFortPlayerPawnAthena*)PlayerController->MyFortPawn;
	
	FVector DeathLocation = VictimPawn ? VictimPawn->K2_GetActorLocation() : FVector{0,0,0};

	if (!KillerPlayerState && VictimPawn)
		KillerPlayerState = VictimPawn->Controller->Cast<AFortPlayerControllerAthena>()->PlayerState->Cast<AFortPlayerStateAthena>();
	
	PlayerState->PawnDeathLocation = DeathLocation;
	PlayerState->DeathInfo.bDBNO = false;
	PlayerState->DeathInfo.DeathLocation = DeathLocation;
	PlayerState->DeathInfo.DeathTags = DeathReport.Tags;
	PlayerState->DeathInfo.DeathCause = AFortPlayerStateAthena::ToDeathCause(DeathReport.Tags, false);
	PlayerState->DeathInfo.Downer = KillerPlayerState;
	PlayerState->DeathInfo.FinisherOrDowner = KillerPlayerState;
	
	if (VictimPawn) {
		PlayerState->DeathInfo.Distance = (PlayerState->DeathInfo.DeathCause != EDeathCause::FallDamage) 
			? (KillerPawn && KillerPawn->Class->GetFunction("Actor", "GetDistanceTo") ? KillerPawn->GetDistanceTo(VictimPawn) : 0.0f)
			: VictimPawn->LastFallDistance;
	}
	
	PlayerState->DeathInfo.bInitialized = true;
	PlayerState->OnRep_DeathInfo();
	PlayerController->MyFortPawn->SetPawnVisibility(false, false);
	PlayerController->MyFortPawn->SetActorHiddenInGame(true);
	PlayerController->MyFortPawn->bHideBodyOnDeathRequested = true;
	PlayerController->MyFortPawn->HideBodyOnDeath(true);
	PlayerController->MyFortPawn->bHidden = true;
	bool bRespawningAllowed = GameState && PlayerState ? GameState->IsRespawningAllowed(PlayerState) : false;

	if ((!bRespawningAllowed && !Config::GetSettings().bRespawning) && 
		PlayerController->WorldInventory && PlayerController->MyFortPawn) {
		
		static UClass* Types[] = {
			UFortResourceItemDefinition::StaticClass(),
			UFortWeaponRangedItemDefinition::StaticClass(),
			UFortConsumableItemDefinition::StaticClass(),
			UFortAmmoItemDefinition::StaticClass()
		};
		
		auto Location = PlayerController->MyFortPawn->K2_GetActorLocation();
		bool bFoundMats = false;
		
		for (auto& entry : PlayerController->WorldInventory->Inventory.ReplicatedEntries) {
			auto ItemDef = entry.ItemDefinition;
			if (ItemDef->IsA<UFortWeaponMeleeItemDefinition>()) continue;
			
			bool bAllowedType = false;
			for (auto Type : Types) {
				if (ItemDef->IsA(Type)) {
					bAllowedType = true;
					if (!bFoundMats && Type == UFortResourceItemDefinition::StaticClass())
						bFoundMats = true;
					break;
				}
			}
			
			if (bAllowedType) {
				FortInventory::SpawnPickup(Location, entry, EFortPickupSourceTypeFlag::Player, EFortPickupSpawnSource::PlayerElimination, PlayerController->MyFortPawn);
			}
		}
		
		if (!bFoundMats) {
			static auto Wood = Runtime::StaticFindObject<UFortWorldItemDefinition>("/Game/Items/ResourcePickups/WoodItemData.WoodItemData");
			static auto Stone = Runtime::StaticFindObject<UFortWorldItemDefinition>("/Game/Items/ResourcePickups/StoneItemData.StoneItemData");
			static auto Metal = Runtime::StaticFindObject<UFortWorldItemDefinition>("/Game/Items/ResourcePickups/MetalItemData.MetalItemData");
			
			FortInventory::SpawnPickup(Location, FortInventory::MakeItemEntry(Wood, 50, 0), EFortPickupSourceTypeFlag::Player, EFortPickupSpawnSource::PlayerElimination, PlayerController->MyFortPawn);
			FortInventory::SpawnPickup(Location, FortInventory::MakeItemEntry(Stone, 50, 0), EFortPickupSourceTypeFlag::Player, EFortPickupSpawnSource::PlayerElimination, PlayerController->MyFortPawn);
			FortInventory::SpawnPickup(Location, FortInventory::MakeItemEntry(Metal, 50, 0), EFortPickupSourceTypeFlag::Player, EFortPickupSpawnSource::PlayerElimination, PlayerController->MyFortPawn);
		}
		}

	if (PlayerState->PlayerTeam->TeamMembers.Num() > 1 && PlayerState->DeathInfo.bDBNO) {
		for (auto& Member : PlayerState->PlayerTeam->TeamMembers) {
			auto MemberController = (AFortPlayerControllerAthena*)Member;
			if (MemberController != PlayerController && !MemberController->bMarkedAlive) {
				((void (*)(AFortGameModeAthena*, AFortPlayerController*, APlayerState*, AFortPawn*, UFortWeaponItemDefinition*, EDeathCause, char))(IMAGEBASE + 0x8495BE0))
					(GameMode, PlayerController, KillerPlayerState, KillerPawn, 
					 DeathReport.DamageCauser.ObjectIndex ? DeathReport.DamageCauser->Cast<AFortWeapon>()->WeaponData : nullptr, 
					 PlayerState->DeathInfo.DeathCause, 0);
				PlayerController->bMarkedAlive = false;
				return ClientOnPawnDiedOG(PlayerController, DeathReport);
			}
		}
	}

	if (!KillerPlayerState) KillerPlayerState = PlayerState;
	if (!KillerPawn) KillerPawn = PlayerController->MyFortPawn ? PlayerController->MyFortPawn->Cast<AFortPlayerPawnAthena>() : nullptr;

	if (KillerPlayerState && KillerPawn && KillerPawn->Controller && KillerPawn->Controller != PlayerController) {
		KillerPlayerState->KillScore++;
		KillerPlayerState->OnRep_Kills();
		KillerPlayerState->TeamKillScore++;
		KillerPlayerState->OnRep_TeamKillScore();
		KillerPlayerState->ClientReportTeamKill(KillerPlayerState->TeamKillScore);

		FortQuestObjective::SendStatEvent((AFortPlayerControllerAthena*)KillerPlayerState->GetPlayerController(), EFortQuestObjectiveStatEvent::Kill);
		FortQuestObjective::SendStatEvent((AFortPlayerControllerAthena*)KillerPlayerState->GetPlayerController(), EFortQuestObjectiveStatEvent::Finish);
		FortQuestObjective::SendStatEvent((AFortPlayerControllerAthena*)KillerPlayerState->GetPlayerController(), EFortQuestObjectiveStatEvent::DownOrElim);

		for (auto Member : ((AFortPlayerStateAthena*)KillerPlayerState)->PlayerTeam->TeamMembers) {
			if ((AFortPlayerStateAthena*)Member->PlayerState != KillerPlayerState) {
				FortQuestObjective::SendStatEvent((AFortPlayerControllerAthena*)Member->PlayerState, EFortQuestObjectiveStatEvent::Finish);
				FortQuestObjective::SendStatEvent((AFortPlayerControllerAthena*)Member->PlayerState, EFortQuestObjectiveStatEvent::KillContribution);
				FortQuestObjective::SendStatEvent((AFortPlayerControllerAthena*)Member->PlayerState, EFortQuestObjectiveStatEvent::DownOrElim);
				((AFortPlayerStateAthena*)Member->PlayerState)->TeamKillScore++;
				((AFortPlayerStateAthena*)Member->PlayerState)->OnRep_TeamKillScore();
				((AFortPlayerStateAthena*)Member->PlayerState)->ClientReportTeamKill(((AFortPlayerStateAthena*)Member->PlayerState)->TeamKillScore);
			}
		}
		
		KillerPlayerState->ClientReportKill(PlayerState);
		if (auto CPlayerController = KillerPlayerState->GetPlayerController()->Cast<AFortPlayerControllerAthena>()) {
			if (CPlayerController->MatchReport)
				CPlayerController->MatchReport->MatchStats.Stats[3] = KillerPlayerState->KillScore;
		}
		
		if (Config::GetSettings().bLateGame && KillerPawn && KillerPawn != PlayerController->MyFortPawn) {
			auto Handle = KillerPlayerState->AbilitySystemComponent->MakeEffectContext();
			FGameplayTag Tag;
			static auto Cue = UKismetStringLibrary::Conv_StringToName(L"GameplayCue.Shield.PotionConsumed");
			Tag.TagName = Cue;
			KillerPlayerState->AbilitySystemComponent->NetMulticast_InvokeGameplayCueAdded(Tag, FPredictionKey(), Handle);
			KillerPlayerState->AbilitySystemComponent->NetMulticast_InvokeGameplayCueExecuted(Tag, FPredictionKey(), Handle);
			
			auto Health = KillerPlayerState->GetCurrentPawn()->GetHealth();
			auto Shield = KillerPlayerState->GetCurrentPawn()->GetShield();

			if (Health == 100) {
				Shield += Shield + 50;
			} else if (Health + 50 > 100) {
				Health = 100;
				Shield += (Health + 50) - 100;
			} else {
				Health += 50;
			}
			
			KillerPlayerState->GetCurrentPawn()->SetHealth(Health);
			KillerPlayerState->GetCurrentPawn()->SetShield(Shield);
		}
	}

	static std::unordered_map<AFortPlayerController*, AFortPlayerController*> SpectatorMap;
	
	if ((!bRespawningAllowed && !Config::GetSettings().bRespawning) && 
		(PlayerController->MyFortPawn ? !PlayerController->MyFortPawn->IsDBNO() : true))
	{
		((void (*)(AFortGameModeAthena*, AFortPlayerController*, APlayerState*, AFortPawn*, UFortWeaponItemDefinition*, EDeathCause, char))(IMAGEBASE + 0x8495BE0))
			(GameMode, PlayerController, KillerPlayerState, KillerPawn, 
			 DeathReport.DamageCauser.ObjectIndex ? DeathReport.DamageCauser->Cast<AFortWeapon>()->WeaponData : nullptr, 
			 PlayerState->DeathInfo.DeathCause, 0);

		AFortPlayerController* SpectatorTarget = nullptr;

		if (KillerPawn && KillerPlayerState->GetPlayerController() && 
			KillerPlayerState->GetPlayerController() != PlayerController &&
			KillerPlayerState->GetPlayerController()->IsA<AFortPlayerController>()) {
      
			AFortPlayerController* KillerPC = Runtime::Cast<AFortPlayerController>(KillerPawn->Controller);
			if (KillerPC && KillerPC->MyFortPawn && !KillerPC->MyFortPawn->IsDBNO()) {
				SpectatorTarget = KillerPC;
				PlayerController->SetViewTargetWithBlend(KillerPawn, 0.3f, EViewTargetBlendFunction::VTBlend_Linear, 0.0f, false);
			}
			}

		if (!SpectatorTarget && GameMode && GameMode->AlivePlayers.Num() != 0) {
			for (auto& AlivePC : GameMode->AlivePlayers) {
				if (AlivePC && AlivePC != PlayerController && 
					AlivePC->MyFortPawn && !AlivePC->MyFortPawn->IsDBNO()) {
					SpectatorTarget = AlivePC;
					PlayerController->SetViewTargetWithBlend(AlivePC->MyFortPawn, 0.3f, EViewTargetBlendFunction::VTBlend_Linear, 0.0f, false);
					break;
					}
			}
		}

		if (SpectatorTarget) {
			SpectatorMap[PlayerController] = SpectatorTarget;
		}

		PlayerController->StateName = SFName;
		PlayerController->UnPossess();
		PlayerController->Pawn = nullptr;
		PlayerController->MyFortPawn = nullptr;

		AFortPlayerController* DyingPlayerAsTarget = Runtime::Cast<AFortPlayerController>(PlayerState->Owner);
		std::vector<AFortPlayerController*> SpectatorsToUpdate;

		for (auto& [SpectatorPC, WatchedPC] : SpectatorMap) {
			if (WatchedPC == DyingPlayerAsTarget) {
				SpectatorsToUpdate.push_back(SpectatorPC);
			}
		}

		for (auto& SpectatorPC : SpectatorsToUpdate) {
			AFortPlayerController* NewTarget = nullptr;
        
			if (KillerPawn && KillerPawn->Controller && 
				KillerPawn->Controller != SpectatorPC &&
				KillerPawn->Controller->IsA<AFortPlayerController>()) {
            
				AFortPlayerController* KillerPC = Runtime::Cast<AFortPlayerController>(KillerPawn->Controller);
				if (KillerPC && KillerPC->MyFortPawn && !KillerPC->MyFortPawn->IsDBNO()) {
					NewTarget = KillerPC;
					SpectatorPC->SetViewTargetWithBlend(KillerPawn, 0.3f, EViewTargetBlendFunction::VTBlend_Linear, 0.0f, false);
				}
				}
        
			if (!NewTarget) {
				for (auto& AlivePC : GameMode->AlivePlayers) {
					if (AlivePC && AlivePC != SpectatorPC && 
						AlivePC->MyFortPawn && !AlivePC->MyFortPawn->IsDBNO()) {
						NewTarget = AlivePC;
						SpectatorPC->SetViewTargetWithBlend(AlivePC->MyFortPawn, 0.3f, EViewTargetBlendFunction::VTBlend_Linear, 0.0f, false);
						break;
						}
				}
			}
        
			if (NewTarget) {
				SpectatorMap[SpectatorPC] = NewTarget;
			} else {
				SpectatorMap.erase(SpectatorPC);
			}
		}
		
		SpectatorMap.erase(DyingPlayerAsTarget);

		FAthenaRewardResult KResult = PlayerController->MatchReport->EndOfMatchResults;
		KResult.TotalBookXpGained = PlayerController->XPComponent->TotalXpEarned;
		KResult.TotalSeasonXpGained = PlayerController->XPComponent->TotalXpEarned;
		PlayerController->MatchReport->EndOfMatchResults = KResult;
		PlayerController->ClientSendEndBattleRoyaleMatchForPlayer(true, PlayerController->MatchReport->EndOfMatchResults);

		PlayerState->Place = GameState->PlayersLeft;
		PlayerState->OnRep_Place();

		FAthenaMatchStats& Stats = PlayerController->MatchReport->MatchStats;
		FAthenaMatchTeamStats& TeamStats = PlayerController->MatchReport->TeamStats;

		if (PlayerState && PlayerState->KillScore && PlayerState->SquadId) {
			Stats.Stats[3] = PlayerState->KillScore;
			Stats.Stats[8] = PlayerState->SquadId;
			PlayerController->ClientSendMatchStatsForPlayer(Stats);
		}

		TeamStats.Place = PlayerState->Place;
		TeamStats.TotalPlayers = GameState->TotalPlayers;
		PlayerController->ClientSendTeamStatsForPlayer(TeamStats);

		int AlivePlayersCount = 0;
		AFortPlayerControllerAthena* LastAliveController = nullptr;

		for (auto& AlivePC : GameMode->AlivePlayers) {
			if (AlivePC && AlivePC != PlayerController && AlivePC->MyFortPawn && !AlivePC->MyFortPawn->IsDBNO()) {
				AlivePlayersCount++;
				LastAliveController = AlivePC;
			}
		}

		if (AlivePlayersCount == 1 && LastAliveController) {
			AFortPlayerStateAthena* WinnerPlayerState = (AFortPlayerStateAthena*)LastAliveController->PlayerState;
			AFortPlayerPawn* WinnerPawn = LastAliveController->MyFortPawn;
        
			if (WinnerPlayerState && WinnerPawn) {
				WinnerPlayerState->Place = 1;
				WinnerPlayerState->OnRep_Place();

				auto WinnerWeapon = DeathReport.DamageCauser.ObjectIndex ? DeathReport.DamageCauser->Cast<AFortWeapon>()->WeaponData : nullptr;
            
				LastAliveController->PlayWinEffects(WinnerPawn, WinnerWeapon, PlayerState->DeathInfo.DeathCause, false);
				LastAliveController->ClientNotifyWon(WinnerPawn, WinnerWeapon, PlayerState->DeathInfo.DeathCause);
				LastAliveController->ClientNotifyTeamWon(WinnerPawn, WinnerWeapon, PlayerState->DeathInfo.DeathCause);
            
				KResult.TotalBookXpGained = LastAliveController->XPComponent->TotalXpEarned;
				KResult.TotalSeasonXpGained = LastAliveController->XPComponent->TotalXpEarned;
				LastAliveController->MatchReport->EndOfMatchResults = KResult;
				LastAliveController->ClientSendEndBattleRoyaleMatchForPlayer(true, LastAliveController->MatchReport->EndOfMatchResults);

				FAthenaMatchStats& WinnerStats = LastAliveController->MatchReport->MatchStats;
				FAthenaMatchTeamStats& WinnerTeamStats = LastAliveController->MatchReport->TeamStats;

				WinnerStats.Stats[3] = WinnerPlayerState->KillScore;
				WinnerStats.Stats[8] = WinnerPlayerState->SquadId;
				LastAliveController->ClientSendMatchStatsForPlayer(WinnerStats);

				WinnerTeamStats.Place = WinnerPlayerState->Place;
				WinnerTeamStats.TotalPlayers = GameState->TotalPlayers;
				LastAliveController->ClientSendTeamStatsForPlayer(WinnerTeamStats);

				GameState->WinningTeam = WinnerPlayerState->TeamIndex;
				GameState->OnRep_WinningTeam();
				GameState->WinningPlayerState = WinnerPlayerState;
				GameState->OnRep_WinningPlayerState();
			}
		}

		if (Config::bUseGameSessions) {
			Nexa::BroadcastMatchResults(PlayerController, PlayerState, Nexa::PlaylistData, GameMode);
			NexaGame::TriggerPlacementUpdate();
		}
	}
	
	if (GameState->PlayersLeft == 0)
		TerminateProcess(GetCurrentProcess(), 1);
	
	if (bRespawningAllowed && Config::GetSettings().bRespawning)
		PlayerController->ServerClientIsReadyToRespawn();
	
	ClientOnPawnDiedOG(PlayerController, DeathReport);
}

void FortPlayerController::ServerReturnToMainMenu(AFortPlayerController* PlayerController)
{
	if (!PlayerController)
		return;

	if (PlayerController->Pawn)
		PlayerController->ServerSuicide();

	PlayerController->ClientTravel(L"/Game/Maps/Frontend", ETravelType::TRAVEL_Absolute, false, FGuid());

	ServerReturnToMainMenuOG(PlayerController);
}

void FortPlayerController::ReloadWeapon(AFortWeapon* Weapon, int AmmoToRemove)
{
	AFortPlayerControllerAthena* PC = (AFortPlayerControllerAthena*)((AFortPlayerPawnAthena*)Weapon->Owner)->Controller;
	AFortInventory* Inventory = nullptr;

	if (auto Controller = Runtime::Cast<AFortAthenaAIBotController>(PC))
	{
		Inventory = Controller->Inventory;
	}

	if (!Inventory) Inventory = PC->WorldInventory;

	if (!PC || !Inventory || !Weapon)
		return;

	auto Ammo = Weapon->WeaponData->GetAmmoWorldItemDefinition_BP();
	auto ent = Inventory->Inventory.ReplicatedEntries.Search([&](FFortItemEntry& entry)
		{ return Weapon->WeaponData == Ammo ? entry.ItemGuid == Weapon->ItemEntryGuid : entry.ItemDefinition == Ammo; });
	auto WeaponEnt = Inventory->Inventory.ReplicatedEntries.Search([&](FFortItemEntry& entry)
		{ return entry.ItemGuid == Weapon->ItemEntryGuid; });

	if (!WeaponEnt)
		return;

	if (ent)
	{
		ent->Count -= AmmoToRemove;
		if (ent->Count <= 0)
			FortInventory::Remove(PC, ent->ItemGuid);
		else
			FortInventory::ReplaceEntry(PC, *ent);
	}

	WeaponEnt->LoadedAmmo += AmmoToRemove;
	FortInventory::ReplaceEntry(PC, *WeaponEnt);
}

void FortPlayerController::ServerAttemptInventoryDrop(AFortPlayerController* Controller, const struct FGuid& ItemGuid, int32 Count, bool bTrash)
{
    auto PlayerController = (AFortPlayerControllerAthena*)Controller;
    if (!PlayerController || !PlayerController->Pawn)
        return;
    auto ItemEntry = PlayerController->WorldInventory->Inventory.ReplicatedEntries.Search([&](FFortItemEntry& entry)
		{ return entry.ItemGuid == ItemGuid; });

    if (!ItemEntry || (ItemEntry->Count - Count) < 0)
        return;

    ItemEntry->Count -= Count;
    FVector DropLocation = FVector(0, 0, 0);
    if (PlayerController->Pawn)
    {
        DropLocation = PlayerController->Pawn->K2_GetActorLocation() + PlayerController->Pawn->GetActorForwardVector() * 70.f + FVector(0, 0, 50);
    }

    FortInventory::SpawnPickup(DropLocation, *ItemEntry, EFortPickupSourceTypeFlag::Player, EFortPickupSpawnSource::Unset, PlayerController->MyFortPawn, Count);

    if (ItemEntry->Count == 0)
        FortInventory::Remove(PlayerController, ItemGuid);
    else
        FortInventory::ReplaceEntry(PlayerController, *ItemEntry);
}

void FortPlayerController::OnCapsuleBeginOverlap(UPrimitiveComponent* OverlappedComp, AActor* OtherActor, UPrimitiveComponent* OtherComp, int32 OtherBodyIndex, bool bFromSweep,const FHitResult& SweepResult)
{
	auto Pawn = Runtime::Cast<AFortPlayerPawnAthena>(OverlappedComp->GetOwner());
	if (!Pawn || !Pawn->Controller)
		return;

	if (Pawn->IsDBNO())
		return;

	auto Pickup = Runtime::Cast<AFortPickup>(OtherActor);
	if (!Pickup)
		return;

	if (Pickup->PawnWhoDroppedPickup == Pawn)
		return;

	auto* ItemDef = Pickup->PrimaryPickupItemEntry.ItemDefinition;
	if (!ItemDef)
		return;

	if (FortInventory::GetQuickbar(ItemDef) != EFortQuickBars::Primary)
	{
		Pawn->ServerHandlePickup(Pickup, 0.4f, FVector(), true);
	}
}

void FortPlayerController::ServerPlaySquadQuickChatMessage(AFortPlayerControllerAthena* PlayerController, const FAthenaQuickChatActiveEntry& Entry, const FUniqueNetIdRepl& Sender)
{
	AFortPlayerStateAthena* PlayerState = PlayerController->PlayerState->Cast<AFortPlayerStateAthena>();
	if (!PlayerState) return;

	static UAthenaEmojiItemDefinition* EmojiItem = Runtime::Find<UAthenaEmojiItemDefinition>("/Game/Athena/Items/Cosmetics/Dances/Emoji/Emoji_Comm.Emoji_Comm");
	if (!EmojiItem) return;

	static const std::map<int, ETeamMemberState> ChatMapping = {
		{0, ETeamMemberState::ChatBubble},
		{1, ETeamMemberState::EnemySpotted},
		{2, ETeamMemberState::NeedMaterials},
		{3, ETeamMemberState::NeedBandages},
		{4, ETeamMemberState::NeedShields},
		{5, ETeamMemberState::NeedAmmoHeavy},
		{6, ETeamMemberState::NeedAmmoLight},
		{7, ETeamMemberState::FIRST_CHAT_MESSAGE},
		{8, ETeamMemberState::NeedAmmoMedium},
		{9, ETeamMemberState::NeedAmmoShells}
	};

	PlayerState->TeamMemberState = ChatMapping.contains(Entry.Index) ? ChatMapping.at(Entry.Index) : ETeamMemberState::None;
	PlayerState->ReplicatedTeamMemberState = PlayerState->TeamMemberState;
	PlayerState->OnRep_ReplicatedTeamMemberState();

	PlayerController->ServerPlayEmoteItem(EmojiItem, 0.f);
}

void FortPlayerController::ServerChangeName(AFortPlayerControllerAthena* Controller, FString& _Name)
{
	return Controller->ClientReturnToMainMenu(L"You are such a fucking loser, can you just go kill yourself?");
}

void FortPlayerController::Init()
{
	Runtime::VFTHook(AFortPlayerControllerAthena::GetDefaultObj()->VTable, 0x128, ServerChangeName, (void**)&ServerChangeNameOG);
	Runtime::ExecVFT<AFortPlayerControllerAthena>("/Script/FortniteGame.FortPlayerPawn.OnCapsuleBeginOverlap", OnCapsuleBeginOverlap, OnCapsuleBeginOverlapOG);
	Runtime::ExecVFT<AFortPlayerControllerAthena>("/Script/FortniteGame.FortPlayerController.ServerReturnToMainMenu", ServerReturnToMainMenu, ServerReturnToMainMenuOG);
    Runtime::ExecVFT<UFortControllerComponent_Aircraft>("/Script/FortniteGame.FortControllerComponent_Aircraft.ServerAttemptAircraftJump",  ServerAttemptAircraftJump,ServerAttemptAircraftJumpOG);
    Runtime::ExecVFT<AFortPlayerControllerAthena>("/Script/FortniteGame.FortPlayerController.ServerPlayEmoteItem", ServerPlayEmoteItem);
	Runtime::Hook(IMAGEBASE + 0xFD1378, GetPlayerViewPoint, (void**)&GetPlayerViewPointOG);
	Runtime::ExecVFT<AFortPlayerControllerAthena>("/Script/FortniteGame.FortPlayerController.ServerAttemptInventoryDrop", ServerAttemptInventoryDrop);
	Runtime::Hook(IMAGEBASE + 0x9134EB4, ReloadWeapon, (void**)&ReloadWeaponOG);
	Runtime::Hook(IMAGEBASE + 0x8E91634, ClientOnPawnDied,(void**)&ClientOnPawnDiedOG);
	Runtime::HookVFT(AFortPlayerControllerAthena::GetDefaultObj()->VTable, 0x55B, ServerClientIsReadyToRespawn);
	Runtime::ExecVFT<AFortPlayerControllerAthena>("/Script/FortniteGame.FortPlayerControllerAthena.ServerPlaySquadQuickChatMessage", ServerPlaySquadQuickChatMessage);
}