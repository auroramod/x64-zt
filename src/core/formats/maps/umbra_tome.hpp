#pragma once

namespace umbra_tome
{
	struct UmbraTomeHeader
	{
		unsigned int version;
		unsigned int checksum;
		unsigned int size;
		float lodBaseDistance;
		unsigned int flags;
		float boundsMin[3];
		float boundsMax[3];
		unsigned int nodeCountAndMapWidth;
		unsigned int topTree;
		unsigned int topMap;
		unsigned int splitValueCount;
		unsigned int splitValues;
		unsigned int objectCount;
		unsigned int objectBounds;
		unsigned int objectDistances;
		unsigned int userIDStarts;
		unsigned int userIDs;
		unsigned int listWidths;
		unsigned int objectLists;
		unsigned int objectListSize;
		unsigned int clusterLists;
		unsigned int clusterListSize;
		unsigned int gateCount;
		unsigned int gateIndexMap;
		unsigned int gateVertices;
		unsigned int gateVertexFloatCount;
		unsigned int gateIndices;
		unsigned int clusterCount;
		unsigned int clusters;
		unsigned int clusterPortals;
		unsigned int cellStarts;
		unsigned int leafTileCount;
		unsigned int tileCount;
		unsigned int bitsPerSlotPath;
		unsigned int slotPaths;
		unsigned int tileLodLevels;
		unsigned int tileOffsets;
		unsigned int tileMatchingData;
		unsigned int matchingTrees;
		unsigned int matchingTreeCount;
		unsigned int tomeCount;
		unsigned int tomeClusterStarts;
		unsigned int tomeClusterPortalStarts;
		char computationString[128];
		unsigned int objectDepthmaps;
		unsigned int depthmapFaces;
		unsigned int depthmapPalettes;
		unsigned int depthmapFaceCount;
		unsigned int tilePortalExpands;
		float rootBoundsMin[3];
		float rootBoundsMax[3];
		float tileScale;
		unsigned int pad;
	}; assert_sizeof(UmbraTomeHeader, 0x170);
	assert_offsetof(UmbraTomeHeader, lodBaseDistance, 0x0C);
	assert_offsetof(UmbraTomeHeader, boundsMin, 0x14);
	assert_offsetof(UmbraTomeHeader, nodeCountAndMapWidth, 0x2C);
	assert_offsetof(UmbraTomeHeader, objectCount, 0x40);
	assert_offsetof(UmbraTomeHeader, userIDs, 0x50);
	assert_offsetof(UmbraTomeHeader, objectLists, 0x58);
	assert_offsetof(UmbraTomeHeader, gateCount, 0x68);
	assert_offsetof(UmbraTomeHeader, clusters, 0x80);
	assert_offsetof(UmbraTomeHeader, cellStarts, 0x88);
	assert_offsetof(UmbraTomeHeader, tileLodLevels, 0x9C);
	assert_offsetof(UmbraTomeHeader, tileOffsets, 0xA0);
	assert_offsetof(UmbraTomeHeader, computationString, 0xBC);
	assert_offsetof(UmbraTomeHeader, objectDepthmaps, 0x13C);
	assert_offsetof(UmbraTomeHeader, tilePortalExpands, 0x14C);
	assert_offsetof(UmbraTomeHeader, rootBoundsMin, 0x150);
	assert_offsetof(UmbraTomeHeader, tileScale, 0x168);

	struct UmbraTomeTile
	{
		float boundsMin[3];
		float boundsMax[3];
		unsigned int nodeCountAndMapWidth;
		unsigned int tree;
		unsigned int map;
		unsigned int splitValueCount;
		unsigned int splitValues;
		unsigned int sizeAndFlags;
		float portalExpand;
		unsigned int cellAndClusterCount;
		unsigned int cell;
		unsigned int portals;
		unsigned int cellIndices;
		float scale;
		float inverseScale;
		unsigned short quantizedBounds[3][2];
		unsigned int pad[2];
	}; assert_sizeof(UmbraTomeTile, 0x60);
	assert_offsetof(UmbraTomeTile, nodeCountAndMapWidth, 0x18);
	assert_offsetof(UmbraTomeTile, sizeAndFlags, 0x2C);
	assert_offsetof(UmbraTomeTile, cell, 0x38);
	assert_offsetof(UmbraTomeTile, cellIndices, 0x40);
	assert_offsetof(UmbraTomeTile, scale, 0x44);
	assert_offsetof(UmbraTomeTile, quantizedBounds, 0x4C);

	struct UmbraTomeCell
	{
		unsigned int portalIndex;
		unsigned int portalCount;
		unsigned int objectIndex;
		unsigned int objectCount;
		unsigned int clusterIndex;
		unsigned int portalExpandAndFlags;
		unsigned int packedBounds[3];
	}; assert_sizeof(UmbraTomeCell, 0x24);
	assert_offsetof(UmbraTomeCell, objectCount, 0x0C);

	struct object
	{
		unsigned int user_id;
		float minimum[3];
		float maximum[3];
	};

	std::vector<unsigned char> build_single_cell(const float minimum[3], const float maximum[3], const std::vector<object>& objects);
}
