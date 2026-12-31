#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Components/StaticMeshComponent.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "HealthComponent.h"
#include "Kismet/GameplayStatics.h"
#include "ProjectileBase.h"
#include "RoomSettings.h"
#include "TankPawn.h"
#include "Tests/AutomationCommon.h"
#include "WeaponComponent.h"

namespace
{
	/** Every vehicle in the room settings, one after another: what its stats do to damage, driving and its shells. */
	class FCheckVehicles : public IAutomationLatentCommand
	{
	public:
		explicit FCheckVehicles(FAutomationTestBase& InTest) : Test(InTest) {}

		virtual bool Update() override
		{
			UWorld* World = AutomationCommon::GetAnyGameWorld();
			if (!World || !World->HasBegunPlay())
			{
				return false;
			}
			for (const FRoomVehicle& Vehicle : GetDefault<URoomSettings>()->Vehicles)
			{
				Check(*World, Vehicle);
			}
			return true;
		}

	private:
		void Check(UWorld& World, const FRoomVehicle& Vehicle)
		{
			const FString Name = Vehicle.Name.ToString();
			UClass* Class = Vehicle.Vehicle.LoadSynchronous();
			FActorSpawnParameters Params;
			Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
			ATankPawn* Tank = Class ? World.SpawnActor<ATankPawn>(Class, FVector(0.0, 0.0, 3000.0), FRotator::ZeroRotator, Params) : nullptr;
			if (!Test.TestNotNull(Name + TEXT(" can be spawned"), Tank))
			{
				return;
			}
			const FVehicleStats& Stats = Tank->GetBlueprintStats();

			TInlineComponentArray<UStaticMeshComponent*> Meshes(Tank);
			for (const UStaticMeshComponent* Mesh : Meshes)
			{
				Test.TestNotNull(Name + TEXT(" has a mesh for ") + Mesh->GetName(), Mesh->GetStaticMesh().Get());
			}

			constexpr float Damage = 20.0f;
			UGameplayStatics::ApplyDamage(Tank, Damage, nullptr, nullptr, nullptr);
			const float Lost = Tank->GetHealth()->GetMaxHealth() - Tank->GetHealth()->GetHealth();
			Test.TestEqual(Name + TEXT(": armor divides the damage"), Lost, Damage / Stats.Armor, 0.01f);

			Tank->StartTurn();
			Test.TestEqual(Name + TEXT(": a new turn fills the movement bar"), Tank->GetMoveFraction(), 1.0f);
			// Nobody controls this tank and it is in the air, but only the driving speed matters here.
			UCharacterMovementComponent* Movement = Tank->GetCharacterMovement();
			Movement->SetMovementMode(MOVE_Walking);
			Test.TestEqual(Name + TEXT(": speed changes how fast it drives"), Movement->GetMaxSpeed(), Movement->MaxWalkSpeed * Stats.Speed, 0.01f);

			// Fired for real, so the test fails if the weapon forgets to pass the stats on.
			TWeakObjectPtr<AProjectileBase> Shell;
			Tank->GetWeapon()->OnShotFired.AddLambda([&Shell, this](AProjectileBase& Fired, FOnProjectileFinished* Second)
			{
				Test.TestNull(TEXT("A normal shot has no second shell"), Second);
				Shell = &Fired;
			});
			Tank->GetWeapon()->StartCharge();
			Tank->GetWeapon()->ReleaseCharge();
			if (Test.TestTrue(Name + TEXT(" fires"), Shell.IsValid()))
			{
				const AProjectileBase* Standard = Shell->GetClass()->GetDefaultObject<AProjectileBase>();
				Test.TestEqual(Name + TEXT(": attack changes the damage"), Shell->GetMaxDamage(), Standard->GetMaxDamage() * Stats.Attack, 0.01f);
				Test.TestEqual(Name + TEXT(": digging changes the crater's radius"), Shell->GetCraterRadius(), Standard->GetCraterRadius() * Stats.Digging, 0.01f);
				Test.TestEqual(Name + TEXT(": digging changes the crater's depth"), Shell->GetCraterDepth(), Standard->GetCraterDepth() * Stats.Digging, 0.01f);
				Shell->Destroy();
			}
			Tank->Destroy();
		}

		FAutomationTestBase& Test;
	};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FVehicleStatsTest, "Artillery.Vehicles.Stats",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FVehicleStatsTest::RunTest(const FString& Parameters)
{
	AutomationOpenMap(TEXT("/Game/Artillery/Maps/Lvl_PlayerVsBot"), true);
	ADD_LATENT_AUTOMATION_COMMAND(FCheckVehicles(*this));
	return true;
}

#endif
