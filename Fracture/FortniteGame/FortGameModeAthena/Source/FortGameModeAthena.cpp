#include "pch.h"

#include "../Header/FortGameModeAthena.h"

#include "../../../Config.h"
#include "../../AbilitySystemComponent/Header/AbilitySystemComponent.h"
#include "../../FortInventory/Header/FortInventory.h"
#include "../../BuildingContainer/Header/BuildingContainer.h"
#include "../../Vehicles/Header/Vehicles.h"
#include "../../../include/discord.h"
#include "../../../Nexa/Nexa.h"
#include "../../../Nexa/NexaAuth.h"
#include "../../FortAthenaAI/Header/FortAthenaAI.h"

inline vector<string> split(string s, string delimiter) {
	size_t pos_start = 0, pos_end, delim_len = delimiter.length();
	string token;
	vector<string> res;

	while ((pos_end = s.find(delimiter, pos_start)) != string::npos) {
		token = s.substr(pos_start, pos_end - pos_start);
		pos_start = pos_end + delim_len;
		res.push_back(token);
	}

	res.push_back(s.substr(pos_start));
	return res;
}

bool bSetPlaylist = !Config::bUseGameSessions;
bool FortGameModeAthena::ReadyToStartMatch(AFortGameModeAthena* GameMode)
{
	GameMode->bWorldIsReady = true;
	
	AFortGameStateAthena* GameState = Runtime::Cast<AFortGameStateAthena>(GameMode->GameState);
	if (!GameState) return false;

	auto SetPlaylist = [GameMode, GameState](UFortPlaylistAthena* Playlist)
	{
		GameMode->WarmupRequiredPlayerCount = 1;
		GameState->CurrentPlaylistInfo.BasePlaylist = Playlist;
		GameState->CurrentPlaylistInfo.OverridePlaylist = Playlist;
		GameState->CurrentPlaylistInfo.PlaylistReplicationKey++;
		GameState->CurrentPlaylistInfo.MarkArrayDirty();
		GameState->OnRep_CurrentPlaylistInfo();
		GameState->CurrentPlaylistId = Playlist->PlaylistId;
		GameState->OnRep_CurrentPlaylistId();

		GameMode->CurrentPlaylistName = Playlist->PlaylistName;
		GameMode->CurrentPlaylistId = Playlist->PlaylistId;
		GameMode->GameSession->MaxPlayers = Playlist->MaxPlayers;
		GameMode->MaxPlayerCount = Playlist->MaxPlayers;

		GameState->CachedSafeZoneStartUp = Playlist->SafeZoneStartUp;
		GameState->AirCraftBehavior = Playlist->AirCraftBehavior;
	};

	if (!bSetPlaylist && GameMode->CurrentBucketId.IsValid())
	{
		auto BucketParts = split(GameMode->CurrentBucketId.ToString(), ":");
		if (BucketParts.size() > 5)
		{
			std::string PlaylistName = BucketParts[5];
			auto PathParts = split(PlaylistName, "_");
			if (PathParts.size() < 2)
				return false;

			std::string PathPart = PathParts[1];
			if (PathPart == "showdownalt")
				PathPart = "showdown";

			std::string Path = "/Game/Athena/Playlists/";
			if (!PathPart.starts_with("default"))
				Path += PathPart + "/";
			Path += PlaylistName + "." + PlaylistName;

			if (PathPart == "showdown")
			{
				Config::SetConfig(Config::GetSettings().bLateGame, true);
			}

			static UFortPlaylistAthena* Playlist = Runtime::StaticFindObject<UFortPlaylistAthena>(Path);
			if (!Playlist)
			{
				printf("Failed to find PlaylistName: %s\n", PlaylistName.c_str());
				Playlist = UObject::FindObject<UFortPlaylistAthena>("FortPlaylistAthena Playlist_DefaultSolo.Playlist_DefaultSolo");
			}
			Playlist->RespawnType = Config::GetSettings().bRespawning ? EAthenaRespawnType::InfiniteRespawn : EAthenaRespawnType::None;

			SetPlaylist(Playlist);

			GameMode->bDBNOEnabled = true;
			GameState->bDBNOEnabledForGameMode = true;
			GameState->bDBNODeathEnabled = true;
			GameMode->bAllowSpectateAfterDeath = true;
			GameMode->MaxPlayerCount = 17;
			GameMode->GameSession->MaxPlayers = 17;
			
			FPlaylistData PlaylistData{};
			PlaylistData.PlaylistName = Playlist->PlaylistName;
			if (Playlist->UIDisplayName.ToString().find("Arena") != std::string::npos)
			{
				PlaylistData.EventWindowId = L"LG_ARENA_S23";
				PlaylistData.TournamentId = L"eventTemplate_LG_ARENA_S23";
			}
			
			Nexa::SetPlaylistData(PlaylistData);
			
			bSetPlaylist = true;
		}
	}
	
	if (GameMode->CurrentPlaylistId == -1)
	{
		UFortPlaylistAthena* Playlist = UObject::FindObject<UFortPlaylistAthena>("FortPlaylistAthena Playlist_DefaultSolo.Playlist_DefaultSolo");

		Playlist->RespawnType = Config::GetSettings().bRespawning ? EAthenaRespawnType::InfiniteRespawn : EAthenaRespawnType::None;
		
		GameState->CurrentPlaylistInfo.BasePlaylist = Playlist;
		GameState->CurrentPlaylistInfo.OverridePlaylist = Playlist;
		GameState->CurrentPlaylistInfo.PlaylistReplicationKey++;
		GameState->CurrentPlaylistInfo.MarkArrayDirty();

		GameMode->CurrentPlaylistId = Playlist->PlaylistId;
		GameMode->CurrentPlaylistName = Playlist->PlaylistName;
		GameState->CurrentPlaylistId = Playlist->PlaylistId;

		GameMode->bAllowSpectateAfterDeath = true;
		GameState->AirCraftBehavior = Playlist->AirCraftBehavior;
		GameState->CachedSafeZoneStartUp = Playlist->SafeZoneStartUp;
		GameMode->MaxPlayerCount = 17;
		GameMode->GameSession->MaxPlayers = 17;

		GameState->OnRep_CurrentPlaylistId();
		GameState->OnRep_CurrentPlaylistInfo();

		void (*LoadBuiltInGameFeaturePlugins)(UFortGameFeaturePluginManager*, bool) = decltype(LoadBuiltInGameFeaturePlugins)(IMAGEBASE + 0x19EB9E8);
                
		UFortGameFeaturePluginManager* PluginManager = nullptr;
		for (int i = 0; i < UObject::GObjects->Num(); i++)
		{
			auto Object = UObject::GObjects->GetByIndex(i);
			if (Object && !Object->IsDefaultObject() && Object->Class == UFortGameFeaturePluginManager::StaticClass())
			{
				PluginManager = (UFortGameFeaturePluginManager*)Object;
				break;
			}
		}

		LoadBuiltInGameFeaturePlugins(PluginManager, true);
		
		GameMode->WarmupRequiredPlayerCount = 1;
		GameMode->DefaultPawnClass = APlayerPawn_Athena_C::StaticClass();
		printf("PLAYLISTPTR: %p", Playlist);
		GameState->DefaultParachuteDeployTraceForGroundDistance = 5500.f;

		for (auto& AdditionalLevel : Playlist->AdditionalLevels) {
			ULevelStreamingDynamic::LoadLevelInstanceBySoftObjectPtr(UWorld::GetWorld(), AdditionalLevel, {}, {}, nullptr, {}, {}, false);
			FAdditionalLevelStreamed LevelStreamed{};
			std::string Levelname = AdditionalLevel.ObjectID.AssetPath.AssetName.ToString();
			printf("Additional Level: %s", Levelname.c_str());
			LevelStreamed.LevelName = AdditionalLevel.ObjectID.AssetPath.AssetName;
			LevelStreamed.bIsServerOnly = false;
			GameState->AdditionalPlaylistLevelsStreamed.Add(LevelStreamed);
		}
		for (auto& AdditionalLevel : Playlist->AdditionalLevelsServerOnly) {
			ULevelStreamingDynamic::LoadLevelInstanceBySoftObjectPtr(UWorld::GetWorld(), AdditionalLevel, {}, {}, nullptr, {}, {}, false);
			FAdditionalLevelStreamed LevelStreamed{};
			std::string Levelname = AdditionalLevel.ObjectID.AssetPath.AssetName.ToString();
			printf("Additional LevelServer: %s", Levelname.c_str());
			LevelStreamed.LevelName = AdditionalLevel.ObjectID.AssetPath.AssetName;
			LevelStreamed.bIsServerOnly = true;
			GameState->AdditionalPlaylistLevelsStreamed.Add(LevelStreamed);
		}

		GameState->MaxTotalAI = 40;

		UAthenaAISettings* AISettingsInstance = nullptr;
		for (int i = 0; i < UObject::GObjects->Num(); i++)
		{
			auto Object = UObject::GObjects->GetByIndex(i);
			if (Object && Object->Class == UAthenaAISettings::StaticClass())
			{
				AISettingsInstance = (UAthenaAISettings*)Object;
				break;
			}
		}

		if (AISettingsInstance) {
			GameMode->AISettings = AISettingsInstance;
    
			GameMode->AISettings->AIServices.Free();
			GameMode->AISettings->AIServices.Add(Runtime::StaticLoadObject<UClass>("/Game/Athena/AI/Phoebe/AIServices/BP_Phoebe_AIService_Loot.BP_Phoebe_AIService_Loot_C"));
			GameMode->AISettings->AIServices.Add(UAthenaAIServicePlayerBots::StaticClass());
			GameMode->AISettings->AIServices.Add(UAthenaAIServiceVehicle::StaticClass());
			GameMode->AISettings->AIServices.Add(UAthenaAIServiceGroup::StaticClass());
			GameMode->AISettings->AIServices.Add(UAthenaAIServiceZoneManager::StaticClass());
			GameMode->AISettings->AIServices.Add(Runtime::StaticLoadObject<UClass>("/Game/Athena/AI/Phoebe/AIServices/BP_Phoebe_AIService_Cover.BP_Phoebe_AIService_Cover_C"));
    
			GameMode->AISettings->bAllowAIGoalManager = true;
			GameMode->AISettings->MaxFootstepHearingRange = 3000.0f;
			GameMode->AISettings->ReducedDeAggroRange = 3500.0f;
		} else {
			GameMode->AISettings = Playlist->AISettings.Get();
		}
		
		GameState->OnFinishedStreamingAdditionalPlaylistLevel();
		GameState->OnRep_AdditionalPlaylistLevelsStreamed();
		GameState->bIsUsingDownloadOnDemand = false;
	}

	if (!GameState->MapInfo) return false;
	if (GameState->Teams.Num() == 0) return false;

	static bool bCheckOnActorsDone = false;
	if (!bCheckOnActorsDone)
	{
		int Num = 0;

		auto Array = Runtime::GetObjectsOfClass<AFortPlayerStartWarmup>();

		Num = Array.size();

		if (Num == 0)
			return false;
		bCheckOnActorsDone = true; 
	}
	
	static bool bFirst = false;
	if (!bFirst)
	{
		FName GameNetDriver = SDK::UKismetStringLibrary::Conv_StringToName(L"GameNetDriver");
		if (!Config::bUseGameSessions)
		{
			static void* (*GetWorldContextFromObject)(UEngine*, UWorld*) = decltype(GetWorldContextFromObject)(IMAGEBASE + 0xE1FF14);
			void* WorldContext = GetWorldContextFromObject(UEngine::GetEngine(), UWorld::GetWorld());
			static UNetDriver* (*CreateNetDriver_Local)(UEngine*, void*, FName) = decltype(CreateNetDriver_Local)(IMAGEBASE + 0x1AE8DD8);
			UWorld::GetWorld()->NetDriver = CreateNetDriver_Local(UEngine::GetEngine(), WorldContext, GameNetDriver);
		}
		
		if (UWorld::GetWorld()->NetDriver)
		{
			if (!Config::bUseGameSessions)
			{
				UWorld::GetWorld()->NetDriver->NetDriverName = GameNetDriver;
				UWorld::GetWorld()->NetDriver->World = UWorld::GetWorld();
				FURL URL{};
				URL.Port = 7777;
				static bool (*InitListen)(UNetDriver*, UWorld*, FURL, bool, FString) = decltype(InitListen)(IMAGEBASE + 0x70510AC);
				InitListen(UWorld::GetWorld()->NetDriver, UWorld::GetWorld(), URL, false, {});
				static void (*SetWorld)(UNetDriver*, UWorld*) = decltype(SetWorld)(IMAGEBASE + 0x1AEAC94);
				SetWorld(UWorld::GetWorld()->NetDriver, UWorld::GetWorld());
				for (int i = 0; i < UWorld::GetWorld()->LevelCollections.Num(); i++)
				{
					UWorld::GetWorld()->LevelCollections[i].NetDriver = UWorld::GetWorld()->NetDriver;
				}

				char buffer[100];
				time_t now = time(nullptr);
				tm localTime;
				localtime_s(&localTime, &now);
				strftime(buffer, sizeof(buffer), "Fracture | Listening on Port: 7777 | Compiled at: %I:%M:%S %p", &localTime);
				SetConsoleTitleA(buffer);
			}
		
			GameMode->WarmupCountdownDuration = 40.f;
			TArray<AActor*> VehicleSpawners;
			UGameplayStatics::GetAllActorsOfClass(UWorld::GetWorld(), AFortAthenaVehicleSpawner::StaticClass(), &VehicleSpawners);
			for (auto& VehicleSpawner : VehicleSpawners)
			{
				auto Spawner = (AFortAthenaVehicleSpawner*)VehicleSpawner;
				FTransform Transform = Spawner->GetTransform();
				Runtime::SpawnActor<AFortAthenaVehicle>(Spawner->GetVehicleClass(), Transform, Spawner);
				printf("Vehicle: %s ", Spawner->GetVehicleClass()->GetName().c_str());
			}

			Vehicles::Init();
			startupNotify();

			if (Characters.Num() == 0)
			{
				Characters = GetAllObjectsOfClass<UAthenaCharacterItemDefinition>();
				Dances = GetAllObjectsOfClass<UAthenaDanceItemDefinition>();
				Pickaxes = GetAllObjectsOfClass<UAthenaPickaxeItemDefinition>();
			}

			UBlueprintGeneratedClass* PetrolPickupClass = Runtime::StaticLoadObject<UBlueprintGeneratedClass>("/Game/Athena/Items/Weapons/Prototype/PetrolPump/B_ActorSpawner_BGA_Petrol_Pickup.B_ActorSpawner_BGA_Petrol_Pickup_C");

			if (PetrolPickupClass)
			{
				TArray<AActor*> PetrolPickupActors;
				UGameplayStatics::GetAllActorsOfClass(UWorld::GetWorld(), PetrolPickupClass, &PetrolPickupActors);
				for (auto& PetrolPickupActor : PetrolPickupActors)
				{
					PetrolPickupActor->K2_DestroyActor();
				}
			}
			
			TArray<AActor*> WarmupActors;
			UClass* WarmupClass = Runtime::StaticLoadObject<UClass>("/Game/Athena/Environments/Blueprints/Tiered_Athena_FloorLoot_Warmup.Tiered_Athena_FloorLoot_Warmup_C");
			UGameplayStatics::GetAllActorsOfClass(UWorld::GetWorld(), WarmupClass, &WarmupActors);

			for (auto& WarmupActor : WarmupActors)
			{
				auto Container = (ABuildingContainer*)WarmupActor;

				Container->BP_SpawnLoot(nullptr);

				Container->K2_DestroyActor();
			}
			WarmupActors.Free();

			WarmupClass = Runtime::StaticLoadObject<UClass>("/Game/Athena/Environments/Blueprints/Tiered_Athena_FloorLoot_01.Tiered_Athena_FloorLoot_01_C");
			UGameplayStatics::GetAllActorsOfClass(UWorld::GetWorld(), WarmupClass, &WarmupActors);

			for (auto& WarmupActor : WarmupActors)
			{
				auto Container = (ABuildingContainer*)WarmupActor;

				Container->BP_SpawnLoot(nullptr);

				Container->K2_DestroyActor();
			}
			WarmupActors.Free();
		}
		
		bFirst = true;
	}

	return GameMode->bWorldIsReady && GameMode->AlivePlayers.Num() >= GameMode->WarmupRequiredPlayerCount;
}

APawn* FortGameModeAthena::SpawnDefaultPawnFor(AFortGameModeAthena* GameMode, AFortPlayerControllerAthena* NewPlayer, AActor* StartSpot)
{
	std::cout << __FUNCTION__ << std::endl;
	auto Pawn = (AFortPlayerPawnAthena*)GameMode->SpawnDefaultPawnAtTransform(NewPlayer, StartSpot->GetTransform());

	if (Pawn)
	{
		std::cout << Pawn->GetFullName() << std::endl;
	}

	auto PlayerState = Runtime::Cast<AFortPlayerStateAthena>(NewPlayer->PlayerState);
	auto GameState = UWorld::GetWorld()->GameState->Cast<AFortGameStateAthena>();

	static UFortAbilitySet* NormalSet = Runtime::StaticFindObject<UFortAbilitySet>("/Game/Abilities/Player/Generic/Traits/DefaultPlayer/GAS_AthenaPlayer.GAS_AthenaPlayer");
	static UFortAbilitySet* tacticalsprint = Runtime::StaticFindObject<UFortAbilitySet>("/TacticalSprintGame/Gameplay/AS_TacticalSprint.AS_TacticalSprint");
	static UFortAbilitySet* zipsfix = Runtime::StaticFindObject<UFortAbilitySet>("/Ascender/Gameplay/Ascender/AS_Ascender.AS_Ascender");
	AbilitySystemComponent::GiveAbilitySet(PlayerState->AbilitySystemComponent, NormalSet);
	AbilitySystemComponent::GiveAbilitySet(PlayerState->AbilitySystemComponent, tacticalsprint);
	AbilitySystemComponent::GiveAbilitySet(PlayerState->AbilitySystemComponent, zipsfix);
	
	for (int i = 0; i < UObject::GObjects->Num(); i++)
	{
		auto Object = UObject::GObjects->GetByIndex(i);

		if (!Object || !Object->Class || Object->IsDefaultObject())
			continue;

		if (auto GameFeatureData = Object->Cast<UFortGameFeatureData>())
		{
			/*auto LTDFeatureData = LootTableData.LootTierData.Get();
			auto AbilitySet = GameFeatureData->PlayerAbilitySet.Get();
			auto LootPackageData = LootTableData.LootPackageData.Get();*/
		}
	}

	for (auto& StartingItem : GameMode->StartingItems)
	{
		if (StartingItem.Item->GetName().contains("Smart"))
			continue; 

		FortInventory::GiveItem(NewPlayer, StartingItem.Item, StartingItem.Count);
	}
	FortInventory::GiveItem(NewPlayer, NewPlayer->CosmeticLoadoutPC.Pickaxe->WeaponDefinition);
	
	static bool bFirst = false;
	if (!bFirst)
	{
		bFirst = true;
		if (UCurveTable* AthenaGameDataTable = GameMode->GameState->Cast<AFortGameStateAthena>()->AthenaGameDataTable)
		{
			static FName DefaultSafeZoneDamageName = UKismetStringLibrary::Conv_StringToName(FString(L"Default.SafeZone.Damage"));

			for (const auto& [RowName, RowPtr] : ((UDataTable*)AthenaGameDataTable)->RowMap) 
			{
				if (RowName != DefaultSafeZoneDamageName)
					continue;

				FSimpleCurve* Row = (FSimpleCurve*)RowPtr;

				if (!Row)
					continue;

				for (auto& Key : Row->Keys)
				{
					FSimpleCurveKey* KeyPtr = &Key;

					if (KeyPtr->Time == 0.f)
					{
						KeyPtr->Value = 0.f;
					}
				}
			} 
		}

	/*	TArray<AActor*> WarmupActors;
		static UClass* WarmupClass = Runtime::StaticLoadObject<UClass>("/Game/Athena/Environments/Blueprints/Tiered_Athena_FloorLoot_Warmup.Tiered_Athena_FloorLoot_Warmup_C");
		UGameplayStatics::GetAllActorsOfClass(UWorld::GetWorld(), WarmupClass, &WarmupActors);

		for (auto& WarmupActor : WarmupActors)
		{
			auto Container = (ABuildingContainer*)WarmupActor;

			TArray<FFortItemEntry> Entries;
			BuildingContainer::PickLootDrops(UWorld::GetWorld(), &Entries, Container->SearchLootTierGroup, GameState->WorldLevel);

			FVector Location = Container->K2_GetActorLocation();
			Location.Z += 20;
			for (const FFortItemEntry& Entry : Entries) {
				FortInventory::SpawnPickup(Location, Entry.ItemDefinition, Entry.Count, 0, EFortPickupSourceTypeFlag::Container, EFortPickupSpawnSource::Unset);
			}

			Container->K2_DestroyActor();
		}
		WarmupActors.Free();*/
		FortAthenaAI::ApplyGCPatches();
	}

	if (!NewPlayer->MatchReport)
	{
		std::cout << __FUNCTION__ << " - MatchReport is null, spawning new one." << std::endl;
		NewPlayer->MatchReport = (UAthenaPlayerMatchReport*)UGameplayStatics::SpawnObject(UAthenaPlayerMatchReport::StaticClass(), NewPlayer);
	}
    
	PlayerState->SeasonLevelUIDisplay = NewPlayer->XPComponent->CurrentLevel;
	PlayerState->OnRep_SeasonLevelUIDisplay();
	
	PlayerState->SquadId = PlayerState->TeamIndex - 3;
	PlayerState->OnRep_SquadId();

	FGameMemberInfo Member;
	Member.MostRecentArrayReplicationKey = -1;
	Member.ReplicationID = -1;
	Member.ReplicationKey = -1;
	Member.TeamIndex = PlayerState->TeamIndex;
	Member.SquadId = PlayerState->SquadId;
	Member.MemberUniqueId = PlayerState->UniqueId;

	GameState->GameMemberInfoArray.Members.Add(Member);
	GameState->GameMemberInfoArray.MarkItemDirty(Member);

	if (NexaAuth::NexaAuthToken.empty() || NexaAuth::NexaAuthToken == "")
	{
		NexaAuth::SetAuthToken();
	}

	return Pawn;
}

void FortGameModeAthena::StartAircraftPhase(AFortGameModeAthena* GameMode, char a2)
{
	if (!GameMode) return(StartAircraftPhaseOG(GameMode, a2));
	StartAircraftPhaseOG(GameMode, a2);
	
	if (Config::GetSettings().bLateGame)
	{
		auto GameState = UWorld::GetWorld()->GameState->Cast<AFortGameStateAthena>();
		if (!GameState || GameState->Aircrafts.Num() == 0)
			return;

		auto LocalAircraft = GameState->Aircrafts[0];
		FRotator AircraftRotation = LocalAircraft->K2_GetActorRotation();

		float Pitch = AircraftRotation.Pitch * (3.14159265359f / 180.0f);
		float Yaw = AircraftRotation.Yaw * (3.14159265359f / 180.0f);

		FVector AircraftForward{};
		AircraftForward.X = cos(Yaw) * cos(Pitch);
		AircraftForward.Y = sin(Yaw) * cos(Pitch);
		AircraftForward.Z = sin(Pitch);

		float Length = sqrt(AircraftForward.X * AircraftForward.X +
			AircraftForward.Y * AircraftForward.Y +
			AircraftForward.Z * AircraftForward.Z);

		if (Length > 0.0f) {
			AircraftForward.X /= Length;
			AircraftForward.Y /= Length;
			AircraftForward.Z /= Length;
		}

		FVector SafeZoneCenter = GameMode->SafeZoneLocations[4];
		SafeZoneCenter.Z += 15000.f;

		const FVector NewLocation = SafeZoneCenter - AircraftForward * 32000.f;
		LocalAircraft->K2_SetActorLocation(NewLocation, false, nullptr, true);

		auto MapInfo = GameState->MapInfo;
		if (!MapInfo)
			return;

		for (auto& FlightInfo : MapInfo->FlightInfos)
		{
			FlightInfo.FlightStartLocation = FVector_NetQuantize100(NewLocation);
			FlightInfo.FlightSpeed = 2000;
			FlightInfo.TimeTillFlightEnd = 8.25f;
			FlightInfo.TimeTillDropEnd = 8.25f;
			FlightInfo.TimeTillDropStart = 0.0f;

			const float CurrentTime = UGameplayStatics::GetTimeSeconds(UWorld::GetWorld());
			LocalAircraft->FlightStartTime = CurrentTime;
			LocalAircraft->FlightEndTime = CurrentTime + 8.25f;
			LocalAircraft->FlightInfo = FlightInfo;

			GameState->bGameModeWillSkipAircraft = true;
			MapInfo->AircraftDesiredDoorOpenTime.Value = 1;

			GameState->bAircraftIsLocked = true;
			GameState->SafeZonesStartTime = 0;

			GameState->OnRep_MapInfo();
		}
	}
}

void FortGameModeAthena::OnAircraftExitedDropZone(AFortGameModeAthena* GameMode, AFortAthenaAircraft* Aircraft)
{
	if (Config::GetSettings().bLateGame)
	{
		for (auto& Player : GameMode->AlivePlayers)
		{
			if (Player->IsInAircraft())
			{
				Player->GetAircraftComponent()->ServerAttemptAircraftJump({});
			}
		}
	}

	return OnAircraftExitedDropZoneOG(GameMode, Aircraft);
}

void FortGameModeAthena::Init()
{
	Runtime::Hook(IMAGEBASE + 0x8495458, ReadyToStartMatch);
	Runtime::Hook(IMAGEBASE + 0x849A508, SpawnDefaultPawnFor);
	Runtime::Hook(IMAGEBASE + 0x849B024, StartAircraftPhase, (void**)&StartAircraftPhaseOG);
	Runtime::Hook(IMAGEBASE + 0x8491C48, OnAircraftExitedDropZone, (void**)&OnAircraftExitedDropZoneOG);
	//	HookVFT(AFortGameModeAthena::GetDefaultObj()->VTable, 0x11C, ReadyToStartMatch);
}
