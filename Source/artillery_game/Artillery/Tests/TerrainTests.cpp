#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Blueprint/WidgetBlueprintLibrary.h"
#include "Components/Button.h"
#include "Components/DynamicMeshComponent.h"
#include "GameHUDWidget.h"
#include "DestructibleTerrain.h"
#include "DynamicMesh/DynamicMesh3.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Controller.h"
#include "GameFramework/PlayerController.h"
#include "InputKeyEventArgs.h"
#include "Engine/StaticMesh.h"
#include "GameFramework/WorldSettings.h"
#include "GeometryScript/MeshBooleanFunctions.h"
#include "GeometryScript/MeshPrimitiveFunctions.h"
#include "GeometryScript/MeshQueryFunctions.h"
#include "TankPawn.h"
#include "ArtilleryGameState.h"
#include "SceneController.h"
#include "TerrainMesh.h"
#include "Tests/AutomationCommon.h"
#include "UDynamicMesh.h"

namespace
{
	constexpr float CraterRadius = 130.0f;
	constexpr float CraterDepth = 45.0f;

	constexpr EAutomationTestFlags TerrainTestFlags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter;

	// Keep the test surface clear of the stage and its spawn points.
	constexpr double TestX = 14400.0;

	bool SpawnTestIsland(UWorld& World)
	{
		UStaticMesh* Mesh = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Artillery/Terrain/SM_Island.SM_Island"));
		if (!Mesh)
		{
			return false;
		}
		const FTransform Transform(FVector(TestX, 0.0, -450.0));
		ADestructibleTerrain* Island = World.SpawnActorDeferred<ADestructibleTerrain>(ADestructibleTerrain::StaticClass(), Transform);
		if (!Island)
		{
			return false;
		}
		Island->SetMesh(Mesh);
		Island->FinishSpawning(Transform);
		return true;
	}

	float GetVolume(UDynamicMesh* Mesh)
	{
		float Area = 0.0f;
		float Volume = 0.0f;
		UGeometryScriptLibrary_MeshQueryFunctions::GetMeshVolumeArea(Mesh, Area, Volume);
		return Volume;
	}

	void AddCylinder(UDynamicMesh* Mesh, const FQuat& Rotation, float Radius, float Height, bool bCapped)
	{
		UGeometryScriptLibrary_MeshPrimitiveFunctions::AppendCylinder(Mesh, FGeometryScriptPrimitiveOptions(), FTransform(Rotation),
			Radius, Height, 64, 0, bCapped, EGeometryScriptPrimitiveOriginMode::Center);
	}

	double GetVolume(const ADestructibleTerrain& Terrain)
	{
		double Volume = 0.0;
		for (UDynamicMeshComponent* Chunk : Terrain.GetChunks())
		{
			Volume += GetVolume(Chunk->GetDynamicMesh());
		}
		return Volume;
	}

	/** Bombs every terrain in the open map, checking the collision at each hole, digs the ground away under a tank, then drops it off the map. */
	class FBombTerrain : public IAutomationLatentCommand
	{
	public:
		explicit FBombTerrain(FAutomationTestBase& InTest) : Test(InTest) {}

		virtual bool Update() override
		{
			UWorld* World = AutomationCommon::GetAnyGameWorld();
			if (!Tank.IsValid() && !Driver.IsValid())
			{
				for (TActorIterator<ATankPawn> It(World); It; ++It)
				{
					Tank = *It;
				}
				if (Tank.IsValid())
				{
					if (!Test.TestTrue(TEXT("Test island spawned"), SpawnTestIsland(*World)))
					{
						return true;
					}
					Tank->SetActorLocation(FVector(TestX, 0.0, 200.0), false, nullptr, ETeleportType::TeleportPhysics);
				}
				StartTime = World->GetTimeSeconds();
				return false;
			}
			// Let the tank land first.
			const double Elapsed = World->GetTimeSeconds() - StartTime;
			if (Elapsed < 2.0)
			{
				return false;
			}
			if (!bBombed)
			{
				bBombed = true;
				TankHeight = Tank->GetActorLocation().Z;
				FHitResult Ground;
				Trace(*World, Tank->GetActorLocation(), Tank->GetActorLocation() - FVector(0.0, 0.0, 200.0), Ground);
				ADestructibleTerrain::Explode(*World, Ground, CraterRadius, CraterDepth);
				CheckShape(*World);
				BombSurfaces(*World);
				return false;
			}
			if (Elapsed < 4.0)
			{
				return false;
			}
			if (!Driver.IsValid())
			{
				Test.TestTrue(TEXT("The tank dropped into the hole under it"), Tank->GetActorLocation().Z < TankHeight - CraterDepth * 0.5);
				Driver = Tank->GetController();
				Tank->SetActorLocation(FVector(0.0, 0.0, World->GetWorldSettings()->KillZ - 100.0));
				return false;
			}
			if (Elapsed < 5.0)
			{
				return false;
			}
			Test.TestTrue(TEXT("A tank that fell off the map is back"), Driver->GetPawn() && Driver->GetPawn() != Tank.Get());
			return true;
		}

	private:
		static bool Trace(const UWorld& World, const FVector& Start, const FVector& End, FHitResult& OutHit)
		{
			return World.LineTraceSingleByObjectType(OutHit, Start, End, FCollisionObjectQueryParams(ECC_WorldStatic));
		}

		/** The crater must be round in every direction, with untouched ground beyond the rim on all sides. */
		void CheckShape(UWorld& World)
		{
			const auto GetGround = [&World](const FVector& Middle, float Angle, float Distance)
			{
				const FVector Point = Middle + FVector(FMath::Cos(Angle), FMath::Sin(Angle), 0.0) * Distance;
				FHitResult Hit;
				return Trace(World, Point + FVector(0.0, 0.0, 300.0), Point - FVector(0.0, 0.0, 600.0), Hit) ? Hit.ImpactPoint.Z : -UE_BIG_NUMBER;
			};
			// The level island is wide enough here, and nothing else is in the way.
			FHitResult Ground;
			Trace(World, FVector(TestX + 2900.0, 0.0, 400.0), FVector(TestX + 2900.0, 0.0, -400.0), Ground);
			constexpr int32 Sides = 16;
			double Inside[Sides];
			double Outside[Sides];
			for (int32 Side = 0; Side < Sides; ++Side)
			{
				const float Angle = UE_TWO_PI * Side / Sides;
				Inside[Side] = GetGround(Ground.ImpactPoint, Angle, CraterRadius * 0.6f);
				Outside[Side] = GetGround(Ground.ImpactPoint, Angle, CraterRadius * 1.3f);
			}
			ADestructibleTerrain::Explode(World, Ground, CraterRadius, CraterDepth);
			for (int32 Side = 0; Side < Sides; ++Side)
			{
				const float Angle = UE_TWO_PI * Side / Sides;
				Test.TestTrue(TEXT("The ground is dug out inside the radius"), GetGround(Ground.ImpactPoint, Angle, CraterRadius * 0.6f) < Inside[Side] - CraterDepth * 0.2);
				Test.TestNearlyEqual(TEXT("The ground beyond the rim is untouched"), GetGround(Ground.ImpactPoint, Angle, CraterRadius * 1.3f), Outside[Side], 0.5);
			}
		}

		void BombSurfaces(UWorld& World)
		{
			TArray<ADestructibleTerrain*> Terrains;
			for (TActorIterator<ADestructibleTerrain> It(&World); It; ++It)
			{
				Terrains.Add(*It);
			}
			Test.TestTrue(TEXT("The map has terrain"), Terrains.Num() > 0);

			FRandomStream Random(7);
			int32 Holes = 0;
			int32 WrongCollision = 0;
			double Slowest = 0.0;
			double Total = 0.0;
			for (int32 Shot = 0; Shot < 100 * Terrains.Num(); ++Shot)
			{
				ADestructibleTerrain* Terrain = Terrains[Shot % Terrains.Num()];
				const FBox Bounds = Terrain->GetComponentsBoundingBox(true);
				FVector Top(Random.FRandRange(Bounds.Min.X, Bounds.Max.X), 0.0, Bounds.Max.Z + 500.0);
				FHitResult Before;
				if (!Trace(World, Top, Top - FVector(0.0, 0.0, 10000.0), Before) || Before.GetActor() != Terrain)
				{
					continue;
				}
				const FVector Center = Before.ImpactPoint;
				const double VolumeBefore = GetVolume(*Terrain);
				const double Start = FPlatformTime::Seconds();
				ADestructibleTerrain::Explode(World, Before, CraterRadius, CraterDepth);
				const double Milliseconds = (FPlatformTime::Seconds() - Start) * 1000.0;
				Slowest = FMath::Max(Slowest, Milliseconds);
				Total += Milliseconds;
				++Holes;

				// Nothing may be left to hit where the hole is, and the ground below must be further down.
				FHitResult After;
				const bool bHit = Trace(World, Top, Top - FVector(0.0, 0.0, 10000.0), After);
				if ((bHit && After.ImpactPoint.Z > Center.Z - CraterDepth * 0.8) || GetVolume(*Terrain) >= VolumeBefore)
				{
					++WrongCollision;
				}
			}
			Test.AddInfo(FString::Printf(TEXT("%d holes in %d terrains, %.1f ms each on average, %.1f ms at most"), Holes, Terrains.Num(), Total / FMath::Max(Holes, 1), Slowest));
			Test.TestTrue(TEXT("Enough holes were made"), Holes >= 100);
			Test.TestEqual(TEXT("Holes with collision left in them"), WrongCollision, 0);
		}

		FAutomationTestBase& Test;
		TWeakObjectPtr<ATankPawn> Tank;
		TWeakObjectPtr<AController> Driver;
		double StartTime = 0.0;
		double TankHeight = 0.0;
		bool bBombed = false;
	};

	/** Drive out in one direction per run so every attempt starts on fresh ground. */
	class FDriveOutOfCraters : public IAutomationLatentCommand
	{
	public:
		FDriveOutOfCraters(FAutomationTestBase& InTest, int32 InCraters, float InDirection)
			: Test(InTest), Direction(InDirection), Craters(InCraters) {}

		virtual bool Update() override
		{
			UWorld* World = AutomationCommon::GetAnyGameWorld();
			TActorIterator<ATankPawn> Tank(World);
			if (!Tank)
			{
				return false;
			}
			if (Places.IsEmpty())
			{
				if (!Test.TestTrue(TEXT("Test island spawned"), SpawnTestIsland(*World)))
				{
					return true;
				}
				for (double X : { -3700.0, -3200.0, -2600.0, -2000.0, 2000.0, 2600.0, 3200.0, 3700.0 })
				{
					Places.Add(FVector(TestX + X, 0.0, 200.0));
				}
			}
			const double Now = World->GetTimeSeconds();
			const double Elapsed = Now - StepTime;
			switch (Step)
			{
			case EStep::Place:
				Tank->SetActorLocation(Places[Attempt], false, nullptr, ETeleportType::TeleportPhysics);
				Tank->StartTurn();
				Dug = 0;
				Next(EStep::Dig, Now);
				break;
			case EStep::Dig:
				if (Elapsed < 1.0)
				{
					break;
				}
				if (Dug < Craters)
				{
					FHitResult Ground;
					const FVector Location = Tank->GetActorLocation();
					World->LineTraceSingleByObjectType(Ground, Location, Location - FVector(0.0, 0.0, 200.0), FCollisionObjectQueryParams(ECC_WorldStatic));
					ADestructibleTerrain::Explode(*World, Ground, CraterRadius, CraterDepth);
					++Dug;
					Next(EStep::Dig, Now);
					break;
				}
				StartX = Tank->GetActorLocation().X;
				if (IsCovered(*World, **Tank))
				{
					++Covered;
				}
				Next(EStep::Drive, Now);
				break;
			case EStep::Drive:
				Tank->Drive(Direction);
				const double Driven = (Tank->GetActorLocation().X - StartX) * Direction;
				if (Driven < CraterRadius * 1.5 && Elapsed < 3.0)
				{
					break;
				}
				const bool bEscaped = Driven >= CraterRadius * 1.5;
				Escapes += bEscaped ? 1 : 0;
				if (!bEscaped)
				{
					Test.AddInfo(FString::Printf(TEXT("%d deep: stuck at x=%.0f going %s after %.0f cm"), Craters, StartX, Direction > 0.0f ? TEXT("right") : TEXT("left"), Driven));
				}
				Next(EStep::Place, Now);
				if (++Attempt == Places.Num())
				{
					Test.AddInfo(FString::Printf(TEXT("%d deep: %d of %d escapes, %d covered"), Craters, Escapes, Attempt, Covered));
					Test.TestEqual(TEXT("Tanks with ground above them"), Covered, 0);
					if (Craters == 1)
					{
						Test.TestEqual(TEXT("Escapes from a single crater"), Escapes, Attempt);
					}
					return true;
				}
				break;
			}
			return false;
		}

	private:
		enum class EStep { Place, Dig, Drive };

		/** Whether ground hangs over the tank, or the tank is inside it. */
		static bool IsCovered(const UWorld& World, const ATankPawn& Tank)
		{
			FHitResult Hit;
			const FVector Location = Tank.GetActorLocation();
			return World.LineTraceSingleByObjectType(Hit, Location + FVector(0.0, 0.0, 250.0), Location, FCollisionObjectQueryParams(ECC_WorldStatic));
		}

		void Next(EStep NewStep, double Now)
		{
			Step = NewStep;
			StepTime = Now;
		}

		FAutomationTestBase& Test;
		TArray<FVector> Places;
		float Direction;
		EStep Step = EStep::Place;
		double StepTime = 0.0;
		double StartX = 0.0;
		int32 Craters = 1;
		int32 Dug = 0;
		int32 Attempt = 0;
		int32 Escapes = 0;
		int32 Covered = 0;
	};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTerrainSolidTest, "Artillery.Terrain.Solid", TerrainTestFlags)

bool FTerrainSolidTest::RunTest(const FString& Parameters)
{
	constexpr float Radius = 100.0f;
	constexpr float Length = 1000.0f;
	const float FullVolume = UE_PI * Radius * Radius * Length;

	const TPair<const TCHAR*, FQuat> Directions[] = {
		{ TEXT("level"), FQuat(FVector::YAxisVector, UE_HALF_PI) },
		{ TEXT("sloped"), FQuat(FVector::YAxisVector, UE_PI / 4.0) },
		{ TEXT("upright"), FQuat::Identity }
	};
	for (const TPair<const TCHAR*, FQuat>& Direction : Directions)
	{
		// A pipe with thick walls, open at both ends.
		UDynamicMesh* Pipe = NewObject<UDynamicMesh>();
		UDynamicMesh* Bore = NewObject<UDynamicMesh>();
		AddCylinder(Pipe, Direction.Value, Radius, Length, true);
		AddCylinder(Bore, Direction.Value, Radius * 0.8f, Length * 1.2f, true);
		UGeometryScriptLibrary_MeshBooleanFunctions::ApplyMeshBoolean(Pipe, FTransform::Identity, Bore, FTransform::Identity, EGeometryScriptBooleanOperation::Subtract, FGeometryScriptMeshBooleanOptions());
		TestTrue(TEXT("The test pipe starts hollow"), GetVolume(Pipe) < FullVolume * 0.5f);
		TestTrue(TEXT("A pipe can be made solid"), TerrainMesh::MakeSolid(*Pipe));
		TestNearlyEqual(FString::Printf(TEXT("Volume of a %s pipe"), Direction.Key), GetVolume(Pipe) / FullVolume, 1.0f, 0.01f);

		// A single surface with no wall thickness.
		UDynamicMesh* Shell = NewObject<UDynamicMesh>();
		AddCylinder(Shell, Direction.Value, Radius, Length, false);
		TestTrue(TEXT("An open shell can be made solid"), TerrainMesh::MakeSolid(*Shell));
		TestNearlyEqual(FString::Printf(TEXT("Volume of a %s shell"), Direction.Key), GetVolume(Shell) / FullVolume, 1.0f, 0.01f);
	}
	return true;
}

IMPLEMENT_COMPLEX_AUTOMATION_TEST(FTerrainCutawayTest, "Artillery.Terrain.Cutaway", TerrainTestFlags)

void FTerrainCutawayTest::GetTests(TArray<FString>& Names, TArray<FString>& Commands) const
{
	for (const TCHAR* Map : { TEXT("Forest"), TEXT("Frost"), TEXT("Mesa") })
	{
		Names.Add(Map);
		Commands.Add(Map);
	}
}

class FCheckTerrainCutaway : public IAutomationLatentCommand
{
public:
	explicit FCheckTerrainCutaway(FAutomationTestBase* InTest) : Test(InTest) {}
	virtual bool Update() override;

private:
	FAutomationTestBase* Test;
	TWeakObjectPtr<ADestructibleTerrain> TestBlock;
	int32 OriginalCount = 0;
	TArray<TWeakObjectPtr<AActor>> Ornaments;
	TWeakObjectPtr<AActor> AlreadyHidden;
	int32 Step = 0;
};

bool FCheckTerrainCutaway::Update()
{
	UWorld* World = AutomationCommon::GetAnyGameWorld();
	APlayerController* Controller = World ? World->GetFirstPlayerController() : nullptr;
	if (!Controller || !Controller->GetPawn())
	{
		return false;
	}
	const AArtilleryGameState* State = World->GetGameState<AArtilleryGameState>();
	ASceneController* Scene = State ? State->SceneController.Get() : nullptr;
	if (!Test->TestNotNull(TEXT("Level registered a scene controller"), Scene))
	{
		return true;
	}
	const FVector Center(TestX, 0.0, 500.0);
	const auto Key = [Controller](EInputEvent Event)
	{
		Controller->InputKey(FInputKeyEventArgs::CreateSimulated(EKeys::T, Event, Event == IE_Pressed ? 1.0f : 0.0f));
	};
	if (Step == 0)
	{
		const FTransform Transform(FQuat::Identity, Center + FVector(0.0, 40.0, -250.0), FVector(3.0));
		TestBlock = World->SpawnActorDeferred<ADestructibleTerrain>(ADestructibleTerrain::StaticClass(), Transform);
		TestBlock->SetMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube")));
		TestBlock->FinishSpawning(Transform);
		if (!Test->TestEqual(TEXT("One solid block"), TestBlock->GetChunks().Num(), 1))
		{
			return true;
		}
		Test->TestTrue(TEXT("Full terrain by default"), TestBlock->GetChunks()[0]->IsVisible());
		OriginalCount = Scene->ActorsToHide.Num();
		int32 TerrainCount = 0;
		for (AActor* Actor : Scene->ActorsToHide)
		{
			if (!Test->TestTrue(TEXT("Valid scene reference"), IsValid(Actor)))
			{
				continue;
			}
			if (Actor->IsA<ADestructibleTerrain>())
			{
				++TerrainCount;
			}
			else
			{
				Ornaments.Add(Actor);
			}
		}
		Test->TestTrue(TEXT("Map has terrain to slice"), TerrainCount > 0);
		if (!Test->TestTrue(TEXT("Map has foreground ornaments"), !Ornaments.IsEmpty()))
		{
			TestBlock->Destroy();
			return true;
		}
		AlreadyHidden = World->SpawnActor<AActor>();
		Controller->HiddenActors.Add(AlreadyHidden.Get());
		Scene->ActorsToHide.Append({AlreadyHidden.Get(), nullptr, TestBlock.Get(), Ornaments[0].Get()});
		Key(IE_Pressed);
		++Step;
		return false;
	}
	ADestructibleTerrain* Block = TestBlock.Get();
	UDynamicMeshComponent* Full = Block->GetChunks()[0];
	const auto CheckOrnaments = [this, Controller](bool bHidden)
	{
		for (const TWeakObjectPtr<AActor>& Ornament : Ornaments)
		{
			Test->TestEqual(GetNameSafe(Ornament.Get()), Controller->HiddenActors.Contains(Ornament.Get()), bHidden);
		}
	};
	if (Step == 1)
	{
		Key(IE_Released);
		++Step;
		return false;
	}
	if (Step == 3)
	{
		Key(IE_Released);
		Test->TestTrue(TEXT("Second press restores full geometry"), Full->IsVisible());
		CheckOrnaments(false);
		Test->TestTrue(TEXT("Previously hidden actor stays hidden"), Controller->HiddenActors.Contains(AlreadyHidden.Get()));
		TArray<UUserWidget*> Screens;
		UWidgetBlueprintLibrary::GetAllWidgetsOfClass(World, Screens, UGameHUDWidget::StaticClass());
		if (Test->TestEqual(TEXT("One combat HUD"), Screens.Num(), 1))
		{
			auto* Button = Cast<UButton>(Screens[0]->GetWidgetFromName(TEXT("TerrainButton")));
			if (Test->TestNotNull(TEXT("Terrain view button"), Button))
			{
				Test->TestTrue(TEXT("HUD allows clicks on its children"),
					Screens[0]->GetRootWidget()->GetVisibility() == ESlateVisibility::SelfHitTestInvisible);
				Test->TestTrue(TEXT("Terrain button accepts clicks without taking keyboard focus"),
					Button->GetVisibility() == ESlateVisibility::Visible && !Button->GetIsFocusable());
				Button->OnClicked.Broadcast();
				Test->TestFalse(TEXT("Click hides the foreground"), Full->IsVisible());
				CheckOrnaments(true);
				Button->OnClicked.Broadcast();
				Test->TestTrue(TEXT("Next click restores the foreground"), Full->IsVisible());
				CheckOrnaments(false);
			}
		}
		Controller->HiddenActors.Remove(AlreadyHidden.Get());
		AlreadyHidden->Destroy();
		Scene->ActorsToHide.SetNum(OriginalCount);
		Block->Destroy();
		return true;
	}
	const FVector Camera = Center + FVector(0.0, 500.0, -500.0);
	CheckOrnaments(true);
	Test->TestFalse(TEXT("Terrain keeps its visible half"), Controller->HiddenActors.Contains(Block));
	Test->TestFalse(TEXT("Foreground stays hidden after releasing T"), Full->IsVisible());
	const auto VisibleVolume = [Block, Test = Test]()
	{
		double Volume = 0.0;
		for (UDynamicMeshComponent* Part : TInlineComponentArray<UDynamicMeshComponent*>(Block))
		{
			if (Part->IsVisible())
			{
				Test->TestFalse(TEXT("Cutaway has no collision"), Part->IsCollisionEnabled());
				Test->TestNearlyEqual(TEXT("Cut ends at world Y zero"), Part->GetDynamicMesh()->GetMeshRef().GetBounds().Max.Y + Block->GetActorLocation().Y, 0.0, 0.01);
				Volume += GetVolume(Part->GetDynamicMesh());
			}
		}
		return Volume;
	};
	const double Before = VisibleVolume();
	Test->TestTrue(TEXT("Back of block remains visible"), Before > 0.0);
	FHitResult Hit;
	World->LineTraceSingleByObjectType(Hit, Camera, Center, FCollisionObjectQueryParams(ECC_WorldStatic));
	Test->TestTrue(TEXT("Hidden front still blocks shots"), Hit.GetComponent() == Full && Hit.ImpactPoint.Y > 0.0);
	World->LineTraceSingleByObjectType(Hit, Center, Center - FVector(0.0, 0.0, 300.0), FCollisionObjectQueryParams(ECC_WorldStatic));
	ADestructibleTerrain::Explode(*World, Hit, 80.0f, 40.0f);
	const double After = VisibleVolume();
	Test->TestTrue(TEXT("Crater updates the visible back"), After > 0.0 && After < Before);
	Key(IE_Pressed);
	++Step;
	return false;
}

bool FTerrainCutawayTest::RunTest(const FString& Parameters)
{
	AutomationOpenMap(FString(TEXT("/Game/Artillery/Maps/Lvl_")) + Parameters, true);
	ADD_LATENT_AUTOMATION_COMMAND(FCheckTerrainCutaway(this));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTerrainCraterTest, "Artillery.Terrain.Craters", TerrainTestFlags)

bool FTerrainCraterTest::RunTest(const FString& Parameters)
{
	AutomationOpenMap(TEXT("/Game/Artillery/Maps/Lvl_Forest"), true);
	ADD_LATENT_AUTOMATION_COMMAND(FBombTerrain(*this));
	return true;
}

IMPLEMENT_COMPLEX_AUTOMATION_TEST(FTerrainDriveOutTest, "Artillery.Terrain.DriveOut", TerrainTestFlags)

void FTerrainDriveOutTest::GetTests(TArray<FString>& OutBeautifiedNames, TArray<FString>& OutTestCommands) const
{
	for (const int32 Depth : { 1, 2, 4 })
	{
		for (const TCHAR* Direction : { TEXT("Left"), TEXT("Right") })
		{
			const FString Case = FString::Printf(TEXT("%dDeep.%s"), Depth, Direction);
			OutBeautifiedNames.Add(Case);
			OutTestCommands.Add(Case);
		}
	}
}

bool FTerrainDriveOutTest::RunTest(const FString& Parameters)
{
	const int32 Depth = FCString::Atoi(*Parameters);
	const float Direction = Parameters.EndsWith(TEXT("Left")) ? -1.0f : 1.0f;
	AutomationOpenMap(TEXT("/Game/Artillery/Maps/Lvl_Forest"), true);
	ADD_LATENT_AUTOMATION_COMMAND(FDriveOutOfCraters(*this, Depth, Direction));
	return true;
}

#endif
