#pragma once

#include "CoreMinimal.h"

class UDynamicMesh;

/** Mesh operations for destructible terrain. Meshes are oriented to the world: X is right on screen, Y is towards the camera, Z is up. */
namespace TerrainMesh
{
	/**
	 * Makes a mesh solid all the way through, so that cutting it never shows an empty inside.
	 * Hollow parts the camera cannot see into are filled, open ends are closed and overlapping parts are joined.
	 * Returns false if the mesh has no volume to cut, such as a flat plane.
	 */
	bool MakeSolid(UDynamicMesh& Mesh);

	/** Keeps only what is inside the box, seen from the side. The cut faces are closed with the given material. */
	void KeepInside(UDynamicMesh& Mesh, const FBox2D& Box, int32 CutMaterialId);

	/** Cuts away everything closer to the camera than the gameplay plane. */
	void KeepBack(UDynamicMesh& Mesh, double PlaneY, int32 CutMaterialId);

	/**
	 * Builds the shape a crater removes: a round bowl with an uneven rim and ridged walls. The ground is at the origin and Z points out of it.
	 * It also reaches above the ground, to remove bumps inside the rim. The same seed always gives the same shape.
	 */
	void BuildCrater(UDynamicMesh& OutMesh, float Radius, float Depth, int32 Seed, int32 CutMaterialId);

	void Subtract(UDynamicMesh& Mesh, UDynamicMesh& Crater, const FTransform& Transform);
}
