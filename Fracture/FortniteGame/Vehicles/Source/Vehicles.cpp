#include "pch.h"
#include "../../Vehicles/Header/Vehicles.h"
#include <map>

void Vehicles::Init()
{
	TArray<AActor*> VehicleSpawners;
	UGameplayStatics::GetAllActorsOfClass(UWorld::GetWorld(), AFortAthenaLivingWorldStaticPointProvider::StaticClass(), &VehicleSpawners);

	std::map<std::string, UClass*> VehicleClasses = {
		{"Athena.Vehicle.SpawnLocation.Motorcycle.Dirtbike", Runtime::StaticLoadObject<UClass>("/Dirtbike/Vehicle/Motorcycle_DirtBike_Vehicle.Motorcycle_DirtBike_Vehicle_C")},
		{"Athena.Vehicle.SpawnLocation.Motorcycle.Sportbike", Runtime::StaticLoadObject<UClass>("/Sportbike/Vehicle/Motorcycle_Sport_Vehicle.Motorcycle_Sport_Vehicle_C")},
		{"Athena.Vehicle.SpawnLocation.Valet.BasicCar.Taxi", Runtime::StaticLoadObject<UClass>("/Valet/TaxiCab/Valet_TaxiCab_Vehicle.Valet_TaxiCab_Vehicle_C")},
		{"Athena.Vehicle.SpawnLocation.Valet.BasicCar.Modded", Runtime::StaticLoadObject<UClass>("/ModdedBasicCar/Vehicle/Valet_BasicCar_Vehicle_SuperSedan.Valet_BasicCar_Vehicle_SuperSedan_C")},
		{"Athena.Vehicle.SpawnLocation.Valet.BasicTruck.Upgraded", Runtime::StaticLoadObject<UClass>("/Valet/BasicTruck/Valet_BasicTruck_Vehicle_Upgrade.Valet_BasicTruck_Vehicle_Upgrade_C")},
		{"Athena.Vehicle.SpawnLocation.Valet.BigRig.Upgraded", Runtime::StaticLoadObject<UClass>("/Valet/BigRig/Valet_BigRig_Vehicle_Upgrade.Valet_BigRig_Vehicle_Upgrade_C")},
		{"Athena.Vehicle.SpawnLocation.Valet.SportsCar.Upgraded", Runtime::StaticLoadObject<UClass>("/Valet/SportsCar/Valet_SportsCar_Vehicle_Upgrade.Valet_SportsCar_Vehicle_Upgrade_C")},
		{"Athena.Vehicle.SpawnLocation.Valet.BasicCar.Upgraded", Runtime::StaticLoadObject<UClass>("/Valet/BasicCar/Valet_BasicCar_Vehicle_Upgrade.Valet_BasicCar_Vehicle_Upgrade_C")}
	};

	for (auto& VehicleSpawnerActor : VehicleSpawners)
	{
		auto* Spawner = Runtime::Cast<AFortAthenaLivingWorldStaticPointProvider>(VehicleSpawnerActor);
		if (!Spawner) continue;

		UClass* VehicleClassToSpawn = nullptr;
		for (auto& Tag : Spawner->FiltersTags.GameplayTags)
		{
			auto it = VehicleClasses.find(Tag.TagName.ToString());
			if (it != VehicleClasses.end())
			{
				VehicleClassToSpawn = it->second;
				break;
			}
		}

		if (VehicleClassToSpawn)
		{
			FTransform Transform = Spawner->GetTransform();
			Runtime::SpawnActor<AFortAthenaVehicle>(VehicleClassToSpawn, Transform, Spawner);
		}
	}
}