#include "TerrainMesh.h"

#include "DynamicMesh/DynamicMesh3.h"
#include "DynamicMesh/DynamicMeshAABBTree3.h"
#include "DynamicMeshEditor.h"
#include "GeometryScript/MeshBooleanFunctions.h"
#include "GeometryScript/MeshMaterialFunctions.h"
#include "GeometryScript/MeshNormalsFunctions.h"
#include "GeometryScript/MeshQueryFunctions.h"
#include "GeometryScript/MeshRepairFunctions.h"
#include "GeometryScript/MeshUVFunctions.h"
#include "UDynamicMesh.h"

using namespace UE::Geometry;

namespace
{
	constexpr int32 CraterSides = 28;
	constexpr int32 CraterBowlRings = 5;
	constexpr int32 CraterTopRings = 2;
	constexpr double CutTextureSize = 200.0;

	/**
	 * Whether a point is inside a hollow that the side camera cannot see into, such as the inside of a pipe.
	 * An open dip in the ground does not count: it has a floor, but nothing above it.
	 */
	bool IsInHollow(const FDynamicMeshAABBTree3& Tree, const FVector3d& Point)
	{
		const auto IsBlocked = [&Tree, &Point](const FVector3d& Direction)
		{
			return Tree.FindNearestHitTriangle(FRay3d(Point, Direction)) != FDynamicMesh3::InvalidID;
		};
		if (!IsBlocked(FVector3d::UnitY()) || !IsBlocked(-FVector3d::UnitY()))
		{
			return false;
		}
		const bool bAbove = IsBlocked(FVector3d::UnitZ());
		const bool bBelow = IsBlocked(-FVector3d::UnitZ());
		const bool bUprightPipe = !bAbove && !bBelow && IsBlocked(FVector3d::UnitX()) && IsBlocked(-FVector3d::UnitX());
		return (bAbove && bBelow) || bUprightPipe;
	}

	/** Uneven values around a circle, roughly between -1 and 1, that join up smoothly after a full turn. */
	class FRingNoise
	{
	public:
		FRingNoise(FRandomStream& Random, std::initializer_list<int32> InWaves)
		{
			for (const int32 Wave : InWaves)
			{
				Waves.Add({ Wave, static_cast<float>(Random.FRandRange(0.0f, UE_TWO_PI)), static_cast<float>(Random.FRandRange(0.5f, 1.0f) / InWaves.size()) });
			}
		}

		float Get(float Angle) const
		{
			float Sum = 0.0f;
			for (const FWave& Wave : Waves)
			{
				Sum += Wave.Strength * FMath::Sin(Wave.Count * Angle + Wave.Offset);
			}
			return Sum;
		}

	private:
		struct FWave
		{
			int32 Count;
			float Offset;
			float Strength;
		};
		TArray<FWave> Waves;
	};

	void RemoveInnerWalls(UDynamicMesh& Mesh)
	{
		Mesh.EditMesh([](FDynamicMesh3& EditMesh)
		{
			const FDynamicMeshAABBTree3 Tree(&EditMesh);
			TArray<int> InnerWalls;
			for (const int Triangle : EditMesh.TriangleIndicesItr())
			{
				// Sample just in front of the surface, on the side it faces.
				if (IsInHollow(Tree, EditMesh.GetTriCentroid(Triangle) + EditMesh.GetTriNormal(Triangle) * 0.5))
				{
					InnerWalls.Add(Triangle);
				}
			}
			FDynamicMeshEditor(&EditMesh).RemoveTriangles(InnerWalls, true);
		});
	}
}

bool TerrainMesh::MakeSolid(UDynamicMesh& Mesh)
{
	UGeometryScriptLibrary_MeshRepairFunctions::WeldMeshEdges(&Mesh, FGeometryScriptWeldEdgesOptions());
	RemoveInnerWalls(Mesh);

	int32 Filled = 0;
	int32 Failed = 0;
	UGeometryScriptLibrary_MeshRepairFunctions::FillAllMeshHoles(&Mesh, FGeometryScriptFillHolesOptions(), Filled, Failed);
	if (Failed > 0 || UGeometryScriptLibrary_MeshQueryFunctions::GetNumConnectedComponents(&Mesh) > 1)
	{
		UGeometryScriptLibrary_MeshBooleanFunctions::ApplyMeshSelfUnion(&Mesh, FGeometryScriptMeshSelfUnionOptions());
	}

	float Area = 0.0f;
	float Volume = 0.0f;
	UGeometryScriptLibrary_MeshQueryFunctions::GetMeshVolumeArea(&Mesh, Area, Volume);
	return Volume > 1.0f;
}

void TerrainMesh::KeepInside(UDynamicMesh& Mesh, const FBox2D& Box, int32 CutMaterialId)
{
	FGeometryScriptMeshPlaneCutOptions Options;
	Options.HoleFillMaterialID = CutMaterialId;
	Options.UVWorldDimension = CutTextureSize;

	const auto RemoveBeyond = [&Mesh, &Options](const FVector& Point, const FVector& Outwards)
	{
		if (!Mesh.IsEmpty())
		{
			UGeometryScriptLibrary_MeshBooleanFunctions::ApplyMeshPlaneCut(&Mesh, FTransform(FRotationMatrix::MakeFromZ(Outwards).ToQuat(), Point), Options);
		}
	};
	const FVector Min(Box.Min.X, 0.0, Box.Min.Y);
	const FVector Max(Box.Max.X, 0.0, Box.Max.Y);
	RemoveBeyond(Min, -FVector::XAxisVector);
	RemoveBeyond(Max, FVector::XAxisVector);
	RemoveBeyond(Min, -FVector::ZAxisVector);
	RemoveBeyond(Max, FVector::ZAxisVector);
}

void TerrainMesh::KeepBack(UDynamicMesh& Mesh, double PlaneY, int32 CutMaterialId)
{
	FGeometryScriptMeshPlaneCutOptions Options;
	Options.HoleFillMaterialID = CutMaterialId;
	Options.UVWorldDimension = CutTextureSize;
	const FTransform Plane(FRotationMatrix::MakeFromZ(FVector::YAxisVector).ToQuat(), FVector(0.0, PlaneY, 0.0));
	UGeometryScriptLibrary_MeshBooleanFunctions::ApplyMeshPlaneCut(&Mesh, Plane, Options);
}

void TerrainMesh::BuildCrater(UDynamicMesh& OutMesh, float Radius, float Depth, int32 Seed, int32 CutMaterialId)
{
	FRandomStream Random(Seed);
	const FRingNoise Rim(Random, { 2, 3, 5, 9 });
	const FRingNoise Ridges(Random, { 5, 8, 11 });

	OutMesh.Reset();
	OutMesh.EditMesh([&](FDynamicMesh3& EditMesh)
	{
		// Rings from the bottom of the bowl, out to the rim, and back in to the top.
		constexpr int32 NumRings = CraterBowlRings + CraterTopRings - 1;
		const int32 Bottom = EditMesh.AppendVertex(FVector3d(0.0, 0.0, -Depth));
		for (int32 Ring = 1; Ring <= NumRings; ++Ring)
		{
			const bool bBowl = Ring <= CraterBowlRings;
			const float Out = bBowl
				? static_cast<float>(Ring) / CraterBowlRings
				: 1.0f - static_cast<float>(Ring - CraterBowlRings) / CraterTopRings;
			for (int32 Side = 0; Side < CraterSides; ++Side)
			{
				const float Angle = UE_TWO_PI * Side / CraterSides;
				const float Distance = Radius * Out * (1.0f + 0.2f * Rim.Get(Angle) * Out);
				// Ridges run down the walls and fade out at the rim and well before the middle.
				const float Ridge = 0.35f * Ridges.Get(Angle) * FMath::Square(Out) * (1.0f - Out) * 6.75f;
				const float Height = bBowl ? -Depth * (1.0f - Out * Out) * (1.0f + Ridge) : Radius * (1.0f - Out * Out);
				EditMesh.AppendVertex(FVector3d(FMath::Cos(Angle) * Distance, FMath::Sin(Angle) * Distance, Height));
			}
		}
		const int32 Top = EditMesh.AppendVertex(FVector3d(0.0, 0.0, Radius));

		const auto GetVertex = [Bottom](int32 Ring, int32 Side) { return Bottom + 1 + (Ring - 1) * CraterSides + Side % CraterSides; };
		for (int32 Side = 0; Side < CraterSides; ++Side)
		{
			EditMesh.AppendTriangle(Bottom, GetVertex(1, Side), GetVertex(1, Side + 1));
			for (int32 Ring = 1; Ring < NumRings; ++Ring)
			{
				EditMesh.AppendTriangle(GetVertex(Ring, Side), GetVertex(Ring + 1, Side), GetVertex(Ring + 1, Side + 1));
				EditMesh.AppendTriangle(GetVertex(Ring, Side), GetVertex(Ring + 1, Side + 1), GetVertex(Ring, Side + 1));
			}
			EditMesh.AppendTriangle(Top, GetVertex(NumRings, Side + 1), GetVertex(NumRings, Side));
		}
		EditMesh.EnableAttributes();
	});

	FGeometryScriptSplitNormalsOptions SplitOptions;
	SplitOptions.OpeningAngleDeg = 80.0f;
	UGeometryScriptLibrary_MeshNormalsFunctions::ComputeSplitNormals(&OutMesh, SplitOptions, FGeometryScriptCalculateNormalsOptions());
	UGeometryScriptLibrary_MeshUVFunctions::SetMeshUVsFromBoxProjection(&OutMesh, 0, FTransform(FQuat::Identity, FVector::ZeroVector, FVector(CutTextureSize)), FGeometryScriptMeshSelection());
	UGeometryScriptLibrary_MeshMaterialFunctions::ClearMaterialIDs(&OutMesh, CutMaterialId);
}

void TerrainMesh::Subtract(UDynamicMesh& Mesh, UDynamicMesh& Crater, const FTransform& Transform)
{
	FGeometryScriptMeshBooleanOptions Options;
	Options.bAllowEmptyResult = true;
	UGeometryScriptLibrary_MeshBooleanFunctions::ApplyMeshBoolean(
		&Mesh, FTransform::Identity, &Crater, Transform, EGeometryScriptBooleanOperation::Subtract, Options);
}
