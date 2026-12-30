#include "DestructibleTerrain.h"

#include "Components/DynamicMeshComponent.h"
#include "DynamicMesh/DynamicMesh3.h"
#include "Engine/CollisionProfile.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GeometryScript/MeshAssetFunctions.h"
#include "GeometryScript/MeshTransformFunctions.h"
#include "Materials/Material.h"
#include "Materials/MaterialInterface.h"
#include "Net/UnrealNetwork.h"
#include "TerrainMesh.h"
#include "UDynamicMesh.h"

namespace
{
	/** The mesh is oriented to the world and only follows the actor's position, so craters stay round however the actor is scaled. */
	void SetUpMeshComponent(UDynamicMeshComponent& Component)
	{
		Component.SetUsingAbsoluteRotation(true);
		Component.SetUsingAbsoluteScale(true);
		Component.SetMobility(EComponentMobility::Static);
		Component.SetTangentsType(EDynamicMeshComponentTangentsMode::AutoCalculated);
		Component.SetCollisionProfileName(UCollisionProfile::BlockAll_ProfileName);
		Component.bEnableComplexCollision = true;
		Component.CollisionType = ECollisionTraceFlag::CTF_UseComplexAsSimple;
	}

	/** Everything a crater can touch, including its uneven rim. */
	FBox GetReach(const FTerrainCrater& Crater)
	{
		return FBox::BuildAABB(Crater.Location, FVector(FMath::Max(Crater.Radius * 1.25f, Crater.Depth * 1.4f)));
	}
}

ADestructibleTerrain::ADestructibleTerrain()
{
	bReplicates = true;
	bAlwaysRelevant = true;

	USceneComponent* Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	Root->SetMobility(EComponentMobility::Static);
	SetRootComponent(Root);

	Solid = CreateDefaultSubobject<UDynamicMeshComponent>(TEXT("Solid"));
	Solid->SetupAttachment(Root);
	SetUpMeshComponent(*Solid);
}

void ADestructibleTerrain::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(ADestructibleTerrain, Craters);
}

void ADestructibleTerrain::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);

	// Moving it does not change the shape, but turning it changes which hollows the camera can see into.
	if (Mesh != BuiltMesh || !Transform.GetRotation().Equals(BuiltRotation) || !Transform.GetScale3D().Equals(BuiltScale))
	{
		RebuildFromMesh();
	}
	Solid->ConfigureMaterialSet(GetMaterials());
}

void ADestructibleTerrain::SetMesh(UStaticMesh* NewMesh)
{
	Mesh = NewMesh;
	RebuildFromMesh();
	Solid->ConfigureMaterialSet(GetMaterials());
}

void ADestructibleTerrain::RebuildFromMesh()
{
	BuiltMesh = Mesh;
	BuiltRotation = GetActorQuat();
	BuiltScale = GetActorScale3D();

	UDynamicMesh* Shape = Solid->GetDynamicMesh();
	Shape->Reset();
	if (!Mesh)
	{
		return;
	}

	EGeometryScriptOutcomePins Outcome = EGeometryScriptOutcomePins::Failure;
	UGeometryScriptLibrary_StaticMeshFunctions::CopyMeshFromStaticMeshV2(
		Mesh, Shape, FGeometryScriptCopyMeshFromAssetOptions(), FGeometryScriptMeshReadLOD(), Outcome, false);
	UGeometryScriptLibrary_MeshTransformFunctions::TransformMesh(Shape, FTransform(BuiltRotation, FVector::ZeroVector, BuiltScale));

	if (Outcome != EGeometryScriptOutcomePins::Success || !TerrainMesh::MakeSolid(*Shape))
	{
		UE_LOG(LogTemp, Warning, TEXT("%s: %s cannot be used as terrain, because it has no volume or could not be read"), *GetName(), *Mesh->GetName());
	}
	Solid->UpdateCollision(false);
}

TArray<UMaterialInterface*> ADestructibleTerrain::GetMaterials() const
{
	TArray<UMaterialInterface*> Materials;
	if (Mesh)
	{
		TArray<FName> SlotNames;
		UGeometryScriptLibrary_StaticMeshFunctions::GetMaterialListFromStaticMesh(Mesh, Materials, SlotNames);
	}
	Materials.Add(InsideMaterial ? InsideMaterial.Get() : UMaterial::GetDefaultMaterial(MD_Surface));
	return Materials;
}

int32 ADestructibleTerrain::GetInsideMaterialId() const
{
	return Mesh ? Mesh->GetStaticMaterials().Num() : 0;
}

void ADestructibleTerrain::BeginPlay()
{
	Super::BeginPlay();
	BuildChunks();
	CutNewCraters();
}

void ADestructibleTerrain::BuildChunks()
{
	CraterShape = NewObject<UDynamicMesh>(this);
	bChunksReady = true;

	const FBox Bounds = Solid->GetDynamicMesh()->GetMeshRef().GetBounds().IsEmpty()
		? FBox(ForceInit) : FBox(Solid->GetDynamicMesh()->GetMeshRef().GetBounds());
	if (!Bounds.IsValid)
	{
		return;
	}
	const TArray<UMaterialInterface*> Materials = GetMaterials();
	const FVector2D Size(Bounds.GetSize().X, Bounds.GetSize().Z);
	const FVector2D Corner(Bounds.Min.X, Bounds.Min.Z);
	const FIntPoint Count(FMath::Max(1, FMath::RoundToInt(Size.X / ChunkSize)), FMath::Max(1, FMath::RoundToInt(Size.Y / ChunkSize)));
	const FVector2D Step(Size.X / Count.X, Size.Y / Count.Y);

	// A margin on the outer edges, so that only cuts between chunks touch the mesh.
	const auto GetEdge = [&Corner, &Step, &Count](int32 X, int32 Z)
	{
		const FVector2D Margin(X == 0 ? -100.0 : X == Count.X ? 100.0 : 0.0, Z == 0 ? -100.0 : Z == Count.Y ? 100.0 : 0.0);
		return Corner + Step * FVector2D(X, Z) + Margin;
	};

	UDynamicMesh* Column = NewObject<UDynamicMesh>(this);
	for (int32 X = 0; X < Count.X; ++X)
	{
		Column->SetMesh(Solid->GetDynamicMesh()->GetMeshRef());
		TerrainMesh::KeepInside(*Column, FBox2D(GetEdge(X, 0), GetEdge(X + 1, Count.Y)), GetInsideMaterialId());

		for (int32 Z = 0; Z < Count.Y && !Column->IsEmpty(); ++Z)
		{
			// The same name on every machine, so a tank standing on a chunk can refer to it over the network.
			UDynamicMeshComponent* Chunk = NewObject<UDynamicMeshComponent>(this, *FString::Printf(TEXT("Chunk_%d_%d"), X, Z));
			Chunk->SetNetAddressable();
			SetUpMeshComponent(*Chunk);
			Chunk->SetDeferredCollisionUpdatesEnabled(true, false);
			Chunk->GetDynamicMesh()->SetMesh(Column->GetMeshRef());
			TerrainMesh::KeepInside(*Chunk->GetDynamicMesh(), FBox2D(GetEdge(X, Z), GetEdge(X + 1, Z + 1)), GetInsideMaterialId());
			if (Chunk->GetDynamicMesh()->IsEmpty())
			{
				continue;
			}
			Chunk->ConfigureMaterialSet(Materials);
			Chunk->SetupAttachment(GetRootComponent());
			Chunk->RegisterComponent();
			Chunk->UpdateCollision(false);
			Chunks.Add(Chunk);
		}
	}

	Solid->SetVisibility(false);
	Solid->SetCollisionEnabled(ECollisionEnabled::NoCollision);
}

void ADestructibleTerrain::SetCutaway(TOptional<double> PlaneY)
{
	if (!bChunksReady || CutawayY == PlaneY)
	{
		return;
	}
	CutawayY = PlaneY;
	if (PlaneY.IsSet() && !FMath::IsNearlyEqual(CachedPlaneY, PlaneY.GetValue()))
	{
		for (const auto& Pair : BackHalves)
		{
			Pair.Value->DestroyComponent();
		}
		BackHalves.Reset();
		CachedPlaneY = PlaneY.GetValue();
	}
	for (UDynamicMeshComponent* Chunk : Chunks)
	{
		RefreshCutaway(*Chunk);
	}
}

void ADestructibleTerrain::RefreshCutaway(UDynamicMeshComponent& Chunk)
{
	const auto Bounds = Chunk.GetDynamicMesh()->GetMeshRef().GetBounds();
	const double LocalY = CachedPlaneY - GetActorLocation().Y;
	const bool bFull = !CutawayY.IsSet() || Bounds.IsEmpty() || Bounds.Max.Y <= LocalY;
	const bool bSlice = !bFull && Bounds.Min.Y < LocalY;
	UDynamicMeshComponent* Back = BackHalves.FindRef(&Chunk);
	if (bSlice && !Back)
	{
		Back = NewObject<UDynamicMeshComponent>(this);
		SetUpMeshComponent(*Back);
		Back->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Back->SetCanEverAffectNavigation(false);
		Back->SetDeferredCollisionUpdatesEnabled(true, false);
		Back->ConfigureMaterialSet(GetMaterials());
		Back->SetupAttachment(GetRootComponent());
		Back->GetDynamicMesh()->SetMesh(Chunk.GetDynamicMesh()->GetMeshRef());
		TerrainMesh::KeepBack(*Back->GetDynamicMesh(), LocalY, GetInsideMaterialId());
		Back->RegisterComponent();
		BackHalves.Add(&Chunk, Back);
	}
	Chunk.SetVisibility(bFull);
	if (Back)
	{
		Back->SetVisibility(bSlice);
	}
}

void ADestructibleTerrain::Explode(UWorld& World, const FHitResult& Hit, float Radius, float Depth)
{
	if (Radius <= 0.0f || Depth <= 0.0f)
	{
		return;
	}
	FHitResult Ground = Hit;
	if (!Cast<ADestructibleTerrain>(Hit.GetActor()))
	{
		const FVector End = Hit.ImpactPoint - FVector(0.0, 0.0, Radius);
		if (!World.LineTraceSingleByObjectType(Ground, Hit.ImpactPoint, End, FCollisionObjectQueryParams(ECC_WorldStatic)))
		{
			return;
		}
	}

	const auto Round = [](const FVector& Value)
	{
		return FVector(FMath::RoundToDouble(Value.X), FMath::RoundToDouble(Value.Y), FMath::RoundToDouble(Value.Z));
	};
	FTerrainCrater Crater;
	Crater.Location = Round(Ground.ImpactPoint);
	Crater.Normal = Round(Ground.ImpactNormal * 100.0);
	Crater.Radius = Radius;
	Crater.Depth = Depth;
	for (TActorIterator<ADestructibleTerrain> It(&World); It; ++It)
	{
		It->AddCrater(Crater);
	}
}

void ADestructibleTerrain::AddCrater(const FTerrainCrater& Crater)
{
	const FBox Reach = GetReach(Crater);
	if (!HasAuthority() || !Chunks.ContainsByPredicate([&Reach](const UDynamicMeshComponent* Chunk) { return Reach.Intersect(Chunk->Bounds.GetBox()); }))
	{
		return;
	}
	Craters.Add(Crater);
	CutNewCraters();
	ForceNetUpdate();
}

void ADestructibleTerrain::OnRep_Craters()
{
	CutNewCraters();
}

void ADestructibleTerrain::CutNewCraters()
{
	// Craters can arrive before play begins. BeginPlay cuts those.
	if (!bChunksReady)
	{
		return;
	}
	TSet<UDynamicMeshComponent*> Changed;
	for (; NumCratersCut < Craters.Num(); ++NumCratersCut)
	{
		const FTerrainCrater& Crater = Craters[NumCratersCut];
		const FBox Reach = GetReach(Crater).ShiftBy(-GetActorLocation());
		const FTransform Place(FRotationMatrix::MakeFromZ(Crater.Normal).ToQuat(), Crater.Location - GetActorLocation());
		const int32 Seed = HashCombineFast(FMath::RoundToInt32(Crater.Location.X), FMath::RoundToInt32(Crater.Location.Z));
		bool bShapeBuilt = false;

		for (UDynamicMeshComponent* Chunk : Chunks)
		{
			UDynamicMesh& ChunkMesh = *Chunk->GetDynamicMesh();
			if (ChunkMesh.IsEmpty() || !Reach.Intersect(FBox(ChunkMesh.GetMeshRef().GetBounds())))
			{
				continue;
			}
			if (!bShapeBuilt)
			{
				TerrainMesh::BuildCrater(*CraterShape, Crater.Radius, Crater.Depth, Seed, GetInsideMaterialId());
				bShapeBuilt = true;
			}
			TerrainMesh::Subtract(ChunkMesh, *CraterShape, Place);
			Changed.Add(Chunk);
		}
	}
	for (UDynamicMeshComponent* Chunk : Changed)
	{
		Chunk->UpdateCollision(false);
		if (UDynamicMeshComponent* Back = BackHalves.FindRef(Chunk))
		{
			BackHalves.Remove(Chunk);
			Back->DestroyComponent();
		}
		if (CutawayY.IsSet())
		{
			RefreshCutaway(*Chunk);
		}
	}
}
