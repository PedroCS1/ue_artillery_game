#pragma once

#include "CoreMinimal.h"
#include "Engine/NetSerialization.h"
#include "GameFramework/Actor.h"
#include "DestructibleTerrain.generated.h"

class UDynamicMesh;
class UDynamicMeshComponent;
class UMaterialInterface;
class UStaticMesh;

/** One crater. Clients cut the same craters in the same order, so their terrain matches the server's. */
USTRUCT()
struct FTerrainCrater
{
	GENERATED_BODY()

	/** Whole centimetres, so that both sides cut at exactly the same place. */
	UPROPERTY()
	FVector_NetQuantize Location = FVector::ZeroVector;

	/** Which way the ground faces, as whole hundredths, for the same reason. */
	UPROPERTY()
	FVector_NetQuantize Normal = FVector(0.0, 0.0, 100.0);

	UPROPERTY()
	float Radius = 0.0f;

	UPROPERTY()
	float Depth = 0.0f;
};

/**
 * Terrain made from any mesh, such as an island, a pipe or a ramp. Shells dig craters into it.
 * Pick a mesh, then place, turn and scale it like any other actor. Nothing falls down when it is cut loose.
 */
UCLASS()
class ADestructibleTerrain : public AActor
{
	GENERATED_BODY()

public:
	ADestructibleTerrain();

	/** Server only: digs a crater where a shell hit. A hit on something else, such as a tank, digs into the ground just below it. */
	static void Explode(UWorld& World, const FHitResult& Hit, float Radius, float Depth);

	/** Show only the terrain behind the given world Y, or restore the full view if unset. */
	void SetCutaway(TOptional<double> PlaneY);

	/** Picks the mesh from code. In the editor, set it in the details panel instead. */
	void SetMesh(UStaticMesh* NewMesh);

	/** Reads the mesh again, after the mesh asset itself was changed. */
	UFUNCTION(CallInEditor, Category = "Terrain")
	void RebuildFromMesh();

	/** The pieces the terrain is cut into during play. */
	const TArray<TObjectPtr<UDynamicMeshComponent>>& GetChunks() const { return Chunks; }

	int32 GetNumCraters() const { return Craters.Num(); }

	virtual void OnConstruction(const FTransform& Transform) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

protected:
	virtual void BeginPlay() override;

	/** Any mesh with a volume. Its hollow parts become solid. */
	UPROPERTY(EditAnywhere, Category = "Terrain")
	TObjectPtr<UStaticMesh> Mesh;

	/** Shown inside the craters. */
	UPROPERTY(EditAnywhere, Category = "Terrain")
	TObjectPtr<UMaterialInterface> InsideMaterial;

	/** The terrain is split into pieces of about this size, and a crater only rebuilds the pieces it touches. */
	UPROPERTY(EditAnywhere, Category = "Terrain", AdvancedDisplay, meta = (ClampMin = 200, Units = "cm"))
	float ChunkSize = 800.0f;

	/** The whole solid shape. It is saved with the level, already turned and scaled, and replaced by the chunks during play. */
	UPROPERTY(VisibleAnywhere, Category = "Terrain")
	TObjectPtr<UDynamicMeshComponent> Solid;

private:
	UFUNCTION()
	void OnRep_Craters();

	void AddCrater(const FTerrainCrater& Crater);

	/** Cuts the craters that are in the list but not in the mesh yet, then updates the collision. */
	void CutNewCraters();

	void BuildChunks();
	void RefreshCutaway(UDynamicMeshComponent& Chunk);
	TOptional<double> CutawayY;
	double CachedPlaneY = 0.0;

	/** Render-only copies, cached until their source chunk changes. */
	UPROPERTY(Transient)
	TMap<TObjectPtr<UDynamicMeshComponent>, TObjectPtr<UDynamicMeshComponent>> BackHalves;
	TArray<UMaterialInterface*> GetMaterials() const;
	int32 GetInsideMaterialId() const;

	UPROPERTY(ReplicatedUsing = OnRep_Craters)
	TArray<FTerrainCrater> Craters;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UDynamicMeshComponent>> Chunks;

	UPROPERTY(Transient)
	TObjectPtr<UDynamicMesh> CraterShape;

	int32 NumCratersCut = 0;
	bool bChunksReady = false;

	/** What the solid shape was built from. */
	UPROPERTY()
	TObjectPtr<UStaticMesh> BuiltMesh;

	UPROPERTY()
	FQuat BuiltRotation = FQuat::Identity;

	UPROPERTY()
	FVector BuiltScale = FVector::ZeroVector;
};
