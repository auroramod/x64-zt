#pragma once

#include "structs.hpp"

namespace zonetool::iw8
{
	enum GfxPixelFormat_164 : std::uint32_t
	{
		GFX_PF_164_R16G16B16A16 = 0xC,
		GFX_PF_164_R16_SNORM = 0xD,
		GFX_PF_164_UNKNOWN_E = 0xE,
		GFX_PF_164_UNKNOWN_F = 0xF,
		GFX_PF_164_R16F = 0x10,
		GFX_PF_164_R11G11B10F = 0x22,
		GFX_PF_164_BC1 = 0x23,
		GFX_PF_164_BC7_SRGB = 0x2F,
		GFX_PF_164_R8G8B8A8_SNORM = 0x30,
	};

	struct PhysicsFXShape_164
	{
		const char* name;
		unsigned int havokDataSize;
		char* havokData;
		const char* soundAlias;
		float soundMinImpulse;
		float soundMaxImpulse;
		float soundMinImpulseVolume;
		float soundMaxImpulseVolume;
		char __pad0[8];
	}; assert_sizeof(PhysicsFXShape_164, 0x38);

	struct XAnimParts_164
	{
		const char* name;
		scr_string_t* names;
		char* dataByte;
		short* dataShort;
		int* dataInt;
		short* randomDataShort;
		char* randomDataByte;
		int* randomDataInt;
		XAnimIndices indices;
		XAnimNotifyInfo* notify;
		XAnimNotifyInfo* extraNotify;
		XAnimDeltaPart* deltaPart;
		unsigned int randomDataShortCount;
		unsigned int randomDataByteCount;
		unsigned int indexCount;
		float framerate;
		float frequency;
		unsigned int dataByteCount;
		unsigned short dataShortCount;
		unsigned short dataIntCount;
		unsigned short randomDataIntCount;
		unsigned short numframes;
		unsigned char flags;
		unsigned char boneCount[10];
		unsigned char notifyCount;
		unsigned char extraNotifyCount;
		unsigned char assetType;
		unsigned char ikType;
		unsigned char fingerPoseType;
		unsigned short blendShapeWeightCount;
		scr_string_t* blendShapeWeightNames;
		unsigned short* blendShapeWeights;
	}; assert_sizeof(XAnimParts_164, 0xA8);

	struct XSurface_164
	{
		unsigned short flags;
		unsigned short vertCount;
		unsigned short triCount;
		unsigned short blendShapeTargetCount;
		unsigned char rigidVertListCount;
		unsigned char subdivLevelCount;
		unsigned short ugbID;
		unsigned int extra0C;
		unsigned int hash;
		unsigned short blendVertCounts[8];
		unsigned int blendVertSize;
		unsigned int sharedXyzDataOffset;
		unsigned int sharedSelfVisibilityDataOffset;
		unsigned int sharedTexCoordDataOffset;
		unsigned int sharedTangentFrameDataOffset;
		unsigned int sharedIndexDataOffset;
		unsigned int sharedTriClusterDataOffset;
		unsigned int sharedColorDataOffset;
		unsigned int sharedSecondUVDataOffset;
		unsigned int sharedNormalTransformDataOffset;
		unsigned int sharedTensionAccumTableOffset;
		unsigned int sharedTensionDataOffset;
		unsigned int __pad1;
		XSurfaceShared* shared;
		PackedLmapCoords* lmapCoords;
		XRigidVertList* rigidVertLists;
		unsigned short* blendVerts;
		XSurfaceSubdivInfo* subdiv;
		DObjPartBits partBits;
		Bounds surfBounds;
		Bounds* childBounds;
		BlendShapesPerVert* blendShapesPerVert;
		BlendShapesRecalcTangentFrameData* blendShapesRecalcTangentFrameData;
	}; assert_sizeof(XSurface_164, 0xD0);

	struct MaterialTechnique_164
	{
		const char* name;
		MaterialTechniqueType type;
		unsigned short flags;
		unsigned char pipelineStateInputLayoutCount;
		unsigned char vertexDeclInputLayout[16];
		char __pad0;
		Packed128* pipelineStates;
		char __pad1[0x20];
		MaterialInputLayout* inputLayout;
		MaterialVertexShader* vertexShader;
		MaterialHullShader* hullShader;
		MaterialDomainShader* domainShader;
		MaterialPixelShader* pixelShader;
		unsigned char perPrimArgCount;
		unsigned char perObjArgCount;
		unsigned char stableArgCount;
		unsigned char neverArgCount;
		unsigned short perPrimArgSize;
		unsigned short perObjArgSize;
		unsigned short stableArgSize;
		unsigned char colorRtCount;
		unsigned char renderTargetFormatCount;
		MaterialRenderTargetFormat* renderTargetFormats;
		unsigned __int64 customBufferFlags;
		unsigned int customSamplerFlags;
		unsigned char precompiledIndex;
		unsigned char stageConfig;
		GfxStateBits stateBits;
		MaterialShaderArgument* args;
	}; assert_sizeof(MaterialTechnique_164, 0xB0);

	struct SndAliasStrings_164
	{
		const char* aliasName;
		const char* secondaryAliasName;
		unsigned int id;
		unsigned int secondaryId;
		const char* subtitle;
		const char* extraString;
	}; assert_sizeof(SndAliasStrings_164, 0x28);

	struct SndAliasParams_164
	{
		unsigned int contextType;
		unsigned int contextValue;
		unsigned int context2Type;
		unsigned int context2Value;
		unsigned int duck;
		char stereoSpreadMaxAngle;
		char masterPriority;
		char __pad16[2];
		unsigned __int64 surfaceFlags;
		unsigned char body[0x84];
		float masterPercentage;
		float masterSlavePercentage;
		float masterThreshold;
	}; assert_sizeof(SndAliasParams_164, 0xB0);

	struct SndAlias_164
	{
		const char* assetFileName;
		unsigned int assetId;
		short maxDuration_dsec;
		short __pad0E;
		SndAliasStrings_164* strings;
		SndAliasParams_164* params;
	}; assert_sizeof(SndAlias_164, 0x20);

	struct SndMusicAsset_164
	{
		char data[0x7C];
	}; assert_sizeof(SndMusicAsset_164, 0x7C);

	struct SndMusicState_164
	{
		char name[64];
		unsigned int id;
		SndMusicAsset_164 intro;
		SndMusicAsset_164 exit;
		unsigned short loopCount;
		unsigned short __pad0;
		SndMusicAsset_164* loops;
		unsigned short* loopIndices;
		char tail[0x18];
	}; assert_sizeof(SndMusicState_164, 0x168);

	struct GfxWorldSurfaces_164
	{
		unsigned int count;
		unsigned int surfDataCount;
		unsigned int litOpaqueSurfsBegin;
		unsigned int litOpaqueSurfsEnd;
		unsigned int litDecalSurfsBegin;
		unsigned int litDecalSurfsEnd;
		unsigned int litTransSurfsBegin;
		unsigned int litTransSurfsEnd;
		unsigned int emissiveSurfsBegin;
		unsigned int emissiveSurfsEnd;
		unsigned int extraCount28;
		unsigned int extraCount2C;
		unsigned int extraCount30;
		unsigned int __pad34;
		GfxSurface* surfaces;
		unsigned short* extraShort40;
		Bounds* surfaceBounds;
		unsigned int* extraInt50;
		unsigned int* extraInt58;
		unsigned int* extraInt60;
		unsigned int* extraInt68;
		unsigned int* extraInt70;
		GfxDrawSurf* surfaceMaterials;
		GfxWorldSurfData* surfData;
		GfxWrappedBuffer surfDataBuffer;
	}; assert_sizeof(GfxWorldSurfaces_164, 0xC8);

	struct GfxPrecomputedSkyIllumination_164
	{
		GfxPrecomputedSkyIllumination base;
		char extra[0x20];
	}; assert_sizeof(GfxPrecomputedSkyIllumination_164, 0x80);

	struct GfxWorldExtraBlock_164
	{
		GfxImage* image;
		char extra[0x18];
	}; assert_sizeof(GfxWorldExtraBlock_164, 0x20);

	struct GfxWorld_164
	{
		char headerBeforeSurfaces[offsetof(GfxWorld, surfaces)];
		GfxWorldSurfaces_164 surfaces;
		GfxWorldStaticModels smodels;
		GfxWorldExtraBlock_164 extra688;
		char middleBlock[offsetof(GfxWorld, precomputedSkyIllumination) - offsetof(GfxWorld, draw)];
		GfxPrecomputedSkyIllumination_164 precomputedSkyIllumination;
		char tailBlock[sizeof(GfxWorld) - (offsetof(GfxWorld, precomputedSkyIllumination) + sizeof(GfxPrecomputedSkyIllumination))];
	}; assert_sizeof(GfxWorld_164, 0x4610);

	struct ClientTriggers_164
	{
		ClientMapTriggers trigger;
		unsigned int triggerStringLength;
		char* triggerString;
		short* visionSetTriggers;
		unsigned short* triggerType;
		vec3_t* origins;
		float* scriptDelay;
		float* priority;
		short* audioTriggers;
		short* blendLookup;
		short* npcTriggers;
		short* audioStateIds;
		SndBankTransient** detailSoundBank;
		CTAudRvbPanInfo* audioRvbPanInfo;
		unsigned int* extraAudio98;
		short* parent;
		ClientEntityLinkToDef** linkTo;
		SpatialPartition_Tree* spatialTree;
	}; assert_sizeof(ClientTriggers_164, 0xB8);

	struct SpawnGroupPoint_164
	{
		char data[0x14];
	}; assert_sizeof(SpawnGroupPoint_164, 0x14);

	struct SpawnGroupNameEntry_164
	{
		const char* name;
		char data[0x30];
	}; assert_sizeof(SpawnGroupNameEntry_164, 0x38);

	struct SpawnGroupCluster_164
	{
		unsigned char count;
		char __pad0[7];
		short* points;
	}; assert_sizeof(SpawnGroupCluster_164, 0x10);

	struct SpawnGroupSubZone_164
	{
		unsigned short __unk0;
		unsigned short countA;
		unsigned int __pad1;
		short* arrayA;
		unsigned short countB;
		char __pad2[6];
		short* arrayB;
	}; assert_sizeof(SpawnGroupSubZone_164, 0x20);

	struct SpawnGroupZone_164
	{
		const char* name;
		char data[0x1C];
		unsigned char subCount;
		char __pad0[3];
		SpawnGroupSubZone_164* subZones;
	}; assert_sizeof(SpawnGroupZone_164, 0x30);

	struct SpawnGroupTail_164
	{
		const char* name;
		char __pad0[8];
		char* bytes;
		char __pad1[8];
	}; assert_sizeof(SpawnGroupTail_164, 0x20);

	struct SpawnGroup_164
	{
		unsigned char nameEntryCount;
		char __pad0[7];
		SpawnGroupNameEntry_164* nameEntries;
		unsigned short pointCount;
		char __pad1[6];
		SpawnGroupPoint_164* points;
		unsigned short clusterCount;
		char __pad2[6];
		SpawnGroupCluster_164* clusters;
		unsigned short zoneCount;
		char __pad3[6];
		SpawnGroupZone_164* zones;
		unsigned short tailCount;
		char __pad4[6];
		SpawnGroupTail_164* tails;
	}; assert_sizeof(SpawnGroup_164, 0x50);

	struct ClientSideSoundExtra58_164
	{
		char __pad0[0x18];
		SndAliasLookup effectSound;
		SndAliasList* aliasList;
		char __pad1[0x10];
	}; assert_sizeof(ClientSideSoundExtra58_164, 0x38);

	struct ClientSideSoundExtra68_164
	{
		char __pad0[0x18];
		SndAliasLookup effectSound;
		SndAliasList* aliasList;
		char __pad1[0x198];
	}; assert_sizeof(ClientSideSoundExtra68_164, 0x1C0);

	struct ClientSideExtra98_164
	{
		scr_string_t strA;
		scr_string_t strB;
		char data[0x1C];
	}; assert_sizeof(ClientSideExtra98_164, 0x24);

	struct ClientSideEffects_164
	{
		unsigned int oneshotEffectCount;
		ClientOneshotEffectDef* oneshotEffects;
		SpatialPartition_Tree* oneshotEffectsTree;
		unsigned int oneshotSoundCount;
		unsigned int* oneshotSoundIndices;
		unsigned int exploderCount;
		ClientExploderDef* exploders;
		unsigned int intervalSoundCount;
		ClientIntervalSoundDef* intervalSounds;
		unsigned int loopSoundCount;
		ClientLoopSoundDef* loopSounds;
		unsigned int extra58Count;
		ClientSideSoundExtra58_164* extra58;
		unsigned int extra68Count;
		ClientSideSoundExtra68_164* extra68;
		SpatialPartition_Tree* soundsSpatialTree;
		unsigned int reactiveEntCount;
		ClientReactiveEntDef* reactiveEnts;
		SpatialPartition_Tree* reactiveSpatialTree;
		unsigned int extra98Count;
		ClientSideExtra98_164* extra98;
		unsigned int extraA8Count;
		short* extraA8;
	}; assert_sizeof(ClientSideEffects_164, 0xB8);

	struct MapEnts_164
	{
		char beforeClientTrigger[offsetof(MapEnts, clientTrigger)];
		ClientTriggers_164 clientTrigger;
		char betweenClientTriggerAndSpawnGroup[offsetof(MapEnts, spawnGroupLoot) - (offsetof(MapEnts, clientTrigger) + sizeof(ClientTriggers))];
		SpawnGroup_164 spawnGroupLoot;
		ClientSideEffects_164 clientSideEffects;
		char tail[sizeof(MapEnts) - (offsetof(MapEnts, clientSideEffects) + sizeof(ClientSideEffects))];
	}; assert_sizeof(MapEnts_164, 0x470);

	struct ParticleSystemDef_164
	{
		const char* name;
		ParticleEmitterDef* emitterDefs;
		ParticleScriptedInputNodeDef* scriptedInputNodeDefs;
		int version;
		int numEmitters;
		int numScriptedInputNodes;
		unsigned int flags;
		int occlusionOverrideEmitterIndex;
		ParticlePhaseOptions phaseOptions;
		float drawFrustumCullRadius;
		float updateFrustumCullRadius;
		float sunDistance;
		int preRollMSec;
	}; assert_sizeof(ParticleSystemDef_164, 0x40);

	struct StClutterBlock_164
	{
		StreamKey* streamKey;
		unsigned int tileCount;
		unsigned int __pad0;
		unsigned int* tileInstanceCounts;
		unsigned int* tileBitmaskAddresses;
		GfxWrappedBuffer bufferA;
		unsigned int wordCount;
		unsigned int __pad1;
		unsigned int* bitmask;
		GfxWrappedBuffer bufferB;
		char tail[0x80];
	}; assert_sizeof(StClutterBlock_164, 0x130);

	struct StTerrainGrid_164
	{
		StTerrainGrid grid;
		unsigned int streamKeyCount;
		unsigned int __pad14;
		StreamKey** streamKeys;
	}; assert_sizeof(StTerrainGrid_164, 0x20);

	struct StTerrainClutterLayer_164
	{
		unsigned int sampleOffset;
		unsigned int tileCount[2];
		vec2_t tileSizeUV;
		vec2_t layerSize;
		vec3_t angleMin;
		vec3_t angleMax;
		vec2_t zOffsetMinMax;
		vec2_t scaleMinMax;
		unsigned int maxInstanceCount;
		unsigned int tileInstanceCountOffset;
		unsigned int useSurfaceNormal;
	}; assert_sizeof(StTerrainClutterLayer_164, 0x50);

	struct StDiskTerrainSurface_164
	{
		char prefixA[offsetof(StDiskTerrainSurface, grid)];
		StTerrainGrid_164 grid;
		char mid[offsetof(StDiskTerrainSurface, layerMaterialsCount) - (offsetof(StDiskTerrainSurface, grid) + sizeof(StTerrainGrid))];
		char prefixB[offsetof(StDiskTerrainSurface, clutterSampleBitmask) - offsetof(StDiskTerrainSurface, layerMaterialsCount)];
		StClutterBlock_164 clutterBlock;
		unsigned int layerMaskMapIdxsCount;
		unsigned short* layerMaskMapIdxs;
		GfxImage* heightMap;
		GfxImage* heightMapMip1;
		GfxImage* cutoutMap;
		GfxImage* combinedAlbedoMap;
		GfxImage* combinedNogMap;
		float combinedMapStreamRadiusInvSq;
		unsigned int unknown28C;
		unsigned int lightmapIndex;
		char tail[4];
	}; assert_sizeof(StDiskTerrainSurface_164, 0x298);
	assert_offsetof(StDiskTerrainSurface_164, lightmapIndex, 0x290);
	assert_offsetof(StDiskTerrainSurface_164, grid, 0x30);
	assert_offsetof(StDiskTerrainSurface_164, prefixB, 0xB0);
	assert_offsetof(StDiskTerrainSurface_164, clutterBlock, 0x120);
	assert_offsetof(StDiskTerrainSurface_164, layerMaskMapIdxsCount, 0x250);
	assert_offsetof(StDiskTerrainSurface_164, heightMap, 0x260);
	assert_offsetof(StDiskTerrainSurface_164, combinedNogMap, 0x280);

	struct ScriptableEventModel_164
	{
		ScriptableEventModelDef base;
		const char* extraStr20;
	};

	struct ScriptableEventObjective_164
	{
		ScriptableEventBaseDef* base;
		char settings[0x30];
		const char* description;
		const char* icon;
		const char* label;
		GfxImage* iconImage;
	}; assert_sizeof(ScriptableEventObjective_164, 0x58);

	struct ScriptableEvent2C_164
	{
		ScriptableEventBaseDef* base;
		const char* str08;
		scr_string_t scr10;
	};

	struct ScriptableEvent2E_164
	{
		ScriptableEventBaseDef* base;
		const char* str08;
		FxCombinedDef fx10;
	};

	struct ScriptableEvent2F_164
	{
		ScriptableEventBaseDef* base;
		const char* str08;
		const char* str10;
		unsigned int countA;
		unsigned int __pad1C;
		ScriptableEventDef* eventsA;
		unsigned int countB;
		unsigned int __pad2C;
		ScriptableEventDef* eventsB;
	};

	struct ScriptableEvent30_164
	{
		ScriptableEventBaseDef* base;
		char pad08[8];
		const char* str10;
	};

	struct ScriptableEvent31_164
	{
		ScriptableEventBaseDef* base;
		unsigned int __unk08;
		unsigned int countA;
		ScriptableEventDef* eventsA;
		unsigned int countB;
		unsigned int __pad1C;
		ScriptableEventDef* eventsB;
	};

	struct ScriptableDef_164
	{
		const char* name;
		ScriptableDef* nextScriptableDef;
		int flags;
		unsigned int numParts;
		ScriptablePartDef* parts;
		unsigned int maxNumDynEntsRequired;
		unsigned int partCount;
		unsigned int serverInstancedPartCount;
		unsigned int serverControlledPartCount;
		unsigned int maxNumDynEntPartsBase;
		unsigned int maxNumDynEntPartsForSpawning;
		unsigned short eventStreamSizeRequiredServer;
		unsigned short eventStreamSizeRequiredClient;
		unsigned int usablePartCount;
		unsigned int ffMemCost;
		scr_string_t animationTreeName;
		XAnim_s** animationTreeDef;
		float viewRadius;
		bool networkLODRangeOverride;
		float networkLODRangeOverrideDistance;
		unsigned int numXModels;
		XModel** models;
		unsigned char spatialActivationMode;
	}; assert_sizeof(ScriptableDef_164, 0x70);

	struct WeaponAnimPackageStateTimers_164
	{
		char data[0x20A];
	}; assert_sizeof(WeaponAnimPackageStateTimers_164, 0x20A);

	struct WeaponSFXPackageSounds_164
	{
		const char* name;
		SndAliasLookup sounds[100];
	}; assert_sizeof(WeaponSFXPackageSounds_164, 0x328);

	struct CameraDef_164
	{
		CameraDef base;
		char extra[0x10];
	}; assert_sizeof(CameraDef_164, 0x188);

	struct BulletPenetration_164
	{
		const char* name;
		float depthTable[7][64];
	}; assert_sizeof(BulletPenetration_164, 0x708);

	struct Camo_164
	{
		Camo base;
		char mid[0x100 - sizeof(Camo)];
		FxCombinedDef fxA;
		unsigned int __pad108;
		scr_string_t extraStrings[4];
		unsigned int __pad11C;
		FxCombinedDef fxB;
	}; assert_sizeof(Camo_164, 0x128);

	struct TriggerEffect_164
	{
		const char* name;
		SndAliasLookup sound;
		char extra[8];
	}; assert_sizeof(TriggerEffect_164, 0x18);

	struct WeaponTrigger_164
	{
		const char* name;
		char pad0[0x10];
		RumbleInfo* rumbleA;
		RumbleInfo* rumbleB;
		char pad1[0x10];
	}; assert_sizeof(WeaponTrigger_164, 0x38);

	struct DWIDataSub1_164
	{
		unsigned short countA;
		unsigned short countB;
		unsigned short countC;
		unsigned short countD;
		char* arrayA;
		float* arrayB;
		float* arrayC;
		float* arrayD;
	}; assert_sizeof(DWIDataSub1_164, 0x28);

	struct DWIDataSub2Entry_164
	{
		unsigned int __unk0;
		unsigned short count;
		unsigned short __pad0;
		unsigned short* items;
	}; assert_sizeof(DWIDataSub2Entry_164, 0x10);

	struct DWIDataSub2_164
	{
		unsigned short countA;
		unsigned short countB;
		unsigned short countC;
		unsigned short countD;
		DWIDataSub2Entry_164* arrayA;
		unsigned int* arrayB;
		float* arrayC;
		float* arrayD;
	}; assert_sizeof(DWIDataSub2_164, 0x28);

	struct DWIData_164
	{
		const char* name;
		DWIDataSub1_164 sub1;
		DWIDataSub2_164 sub2;
	}; assert_sizeof(DWIData_164, 0x58);

	struct AddonMapEnts_164
	{
		const char* name;
		char* entityString;
		int numEntityChars;
		unsigned int __pad14;
		MapTriggers trigger;
		unsigned int havokEntsShapeDataSize;
		unsigned int __pad6C;
		char* havokEntsShapeData;
		unsigned int numSubModels;
		unsigned int __pad7C;
		cmodel_t* cmodels;
		GfxBrushModel* models;
	}; assert_sizeof(AddonMapEnts_164, 0x90);

	struct PlayerAnimScript_164
	{
		const char* name;
		unsigned int count08;
		unsigned int count0C;
		unsigned int count10;
		unsigned int count14;
		unsigned int count18;
		unsigned int count1C;
		unsigned int count20;
		unsigned int count24;
		unsigned int count28;
		unsigned int count2C;
		char* items30;
		char* items38;
		char* items40;
		char* items48;
		char* items50;
		char* items58;
		char* items60;
		char* items68;
		char* items70;
		short* items78;
		short* items80;
		short* items88;
		short* items90;
		XAnimParts** anims98;
		unsigned int animCountA0;
		unsigned int __padA4;
	}; assert_sizeof(PlayerAnimScript_164, 0xA8);

	struct DDLStruct_164
	{
		char head[8];
		int memberCount;
		int __padC;
		char* members;
		DDLHashTable hashTableUpper;
		DDLHashTable hashTableLower;
	}; assert_sizeof(DDLStruct_164, 0x38);

	struct DDLEnum_164
	{
		int __unk0;
		int memberCount;
		unsigned short* members;
		DDLHashTable hashTable;
	}; assert_sizeof(DDLEnum_164, 0x20);

	struct DDLStructEnumList_164
	{
		int structCount;
		int enumCount;
		DDLStruct_164* structList;
		DDLEnum_164* enumList;
	}; assert_sizeof(DDLStructEnumList_164, 0x18);

	struct DDLByteBuffer_164
	{
		int byteCount;
		char __pad0[0xC];
		char* data;
	}; assert_sizeof(DDLByteBuffer_164, 0x18);

	struct DDLStringTable_164
	{
		int stringCount;
		int __pad0;
		const char** strings;
	}; assert_sizeof(DDLStringTable_164, 0x10);

	struct DDLDef_164
	{
		const char* name;
		char head[0x20];
		DDLStructEnumList_164* structEnumList;
		DDLByteBuffer_164* byteBuffer;
		DDLStringTable_164* stringTable;
		DDLDef_164* next;
		char tail[0x10];
	}; assert_sizeof(DDLDef_164, 0x58);

	struct ASM_Function_164
	{
		int m_FuncID;
		int m_NumParams;
		ASM_Function_Param* m_Params;
		char __pad0[8];
	}; assert_sizeof(ASM_Function_164, 0x18);

	struct ASM_Transition_164
	{
		char head[8];
		ASM_Function_164 m_FuncName;
		char tail[8];
	}; assert_sizeof(ASM_Transition_164, 0x28);

	struct ASM_LogicGroup_164
	{
		char head[8];
		ASM_Function_164 m_InitFunc;
		ASM_Function_164 m_TerminateFunc;
	}; assert_sizeof(ASM_LogicGroup_164, 0x38);

	struct ASM_PlayerState_164
	{
		ASM_Function_164 m_UpdateFunc;
		int __pad18;
		int m_ScriptedAnimNumParams;
		ASM_Function_Param* m_ScriptedAnimParams;
	}; assert_sizeof(ASM_PlayerState_164, 0x28);

	struct ASM_AIState_164
	{
		int __unk0;
		int m_PowerDownNumParams;
		ASM_Function_Param* m_PowerDownParams;
		scr_string_t m_AnimMode;
		scr_string_t m_OrientMode;
		scr_string_t m_AnimModeMP;
		scr_string_t m_OrientModeMP;
	}; assert_sizeof(ASM_AIState_164, 0x20);

	struct ASM_State_164
	{
		ASM_Transition_164* m_Transitions;
		int m_NumTransitions;
		scr_string_t m_Name;
		char __pad10[0x18];
		scr_string_t* m_Subtrees;
		int m_NumSubtrees;
		int __pad34;
		ASM_Function_164 m_PlayAnim;
		ASM_Function_164 m_PlayAnimNoteHandler;
		ASM_Function_164 m_ChooseAnimFunc;
		ASM_Function_164 m_TerminateFunc;
		scr_string_t m_ExitNotify;
		scr_string_t m_FacialState;
		int __padA0;
		int m_DeathNumParams;
		ASM_Function_Param* m_DeathParams;
		int __padB0;
		int m_PainNumParams;
		ASM_Function_Param* m_PainParams;
		int __padC0;
		int m_ExecutionNumParams;
		ASM_Function_Param* m_ExecutionParams;
		union
		{
			ASM_AIState_164* m_AIState;
			ASM_PlayerState_164* m_PlayerState;
		} u;
	}; assert_sizeof(ASM_State_164, 0xD8);

	struct ASM_AIExtra_164
	{
		int* data0;
		int count8;
		int __padC;
		int* runtime10;
	}; assert_sizeof(ASM_AIExtra_164, 0x18);

	struct AnimsetBlendtreeAlias_164
	{
		scr_string_t name;
		scr_string_t graftNode;
		scr_string_t blendtreeName;
		unsigned int numFuncs;
		ASM_Function_164* funcs;
		void* runtime18;
		void* runtime20;
		char tail[8];
	}; assert_sizeof(AnimsetBlendtreeAlias_164, 0x30);

	struct PlayerAnimsetAliasPatch_164
	{
		unsigned int __unk0;
		unsigned int numStrings;
		scr_string_t* strings;
	}; assert_sizeof(PlayerAnimsetAliasPatch_164, 0x10);

	struct PlayerAnimsetAlias_164
	{
		char head[0x38];
		scr_string_t aimState;
		scr_string_t aimAlias;
		scr_string_t moveTurnState;
		scr_string_t moveTurnAlias;
		char mid[0x14];
		unsigned int numAliasAddons;
		PlayerAnimsetAddonEntry* aliasAddons;
		PlayerAnimsetAliasPatch_164 patchInfo;
	}; assert_sizeof(PlayerAnimsetAlias_164, 0x78);

	struct AnimsetAlias_164
	{
		scr_string_t name;
		scr_string_t animAlias;
		unsigned int numAnims;
		unsigned int numFuncs;
		AnimsetAnim* anims;
		ASM_Function_164* funcs;
		scr_string_t* addons;
		unsigned int numAddons;
		char __pad2C[8];
		scr_string_t curveName;
		union
		{
			AIAnimsetAlias* m_AIAnimsetAlias;
			PlayerAnimsetAlias_164* m_PlayerAnimsetAlias;
		} u;
	}; assert_sizeof(AnimsetAlias_164, 0x40);

	struct PlayerAnimsetState_164
	{
		char head[0x55];
		unsigned char numConditionTypes;
		unsigned short __pad56;
		PlayerAnimsetState_BakedAliasesPerConditionType* aliasesPerConditionType;
	}; assert_sizeof(PlayerAnimsetState_164, 0x60);

	struct AnimsetState_164
	{
		scr_string_t name;
		scr_string_t notify;
		scr_string_t aimsetTarget;
		scr_string_t aimsetRoot;
		unsigned int numAnimAliases;
		unsigned int numBlendtreeAliases;
		unsigned int numAnims;
		unsigned int __pad1C;
		AnimsetAlias_164* animAliases;
		AnimsetBlendtreeAlias_164* blendtreeAliases;
		void* runtime30;
		unsigned int* animEntryMap;
		char mid[0x20];
		union
		{
			char* m_AIAnimsetState;
			PlayerAnimsetState_164* m_PlayerAnimsetState;
		} u;
	}; assert_sizeof(AnimsetState_164, 0x68);

	struct PlayerAnimset_164
	{
		unsigned short* packMap;
		unsigned short numPackMapEntries;
		char __pad0A[6];
		unsigned short* unpackMap;
		unsigned short numUnpackMapEntries;
		unsigned short __pad1A;
		scr_string_t patchName;
		char tail[8];
	}; assert_sizeof(PlayerAnimset_164, 0x28);

	struct VehiclePhysicsDef_164
	{
		int physicsEnabled;
		VehiclePhysicsNetcodeType physics_netcodeType;
		unsigned char physics_gameProfile;
		VehiclePhysicsAnimProfile physics_animProfile;
		int physics_numWheels;
		bool physics_axleRigidBodies;
		float physics_axleBodyPadding;
		int physics_axleBodySides;
		scr_string_t physics_wheelBones[12];
		float physics_wheelRadius;
		float physics_suspStiffness;
		float physics_suspDamping;
		float physics_suspNoiseAmp;
		float physics_frontalSuspension;
		float physics_ackermannRatio;
		vec3_t physics_hardPointOffset;
		vec3_t physics_comOffset;
		vec4_t physics_massFactorContact;
		vec4_t physics_inertiaDiagonal;
		vec3_t unknown0A0;
		float physics_extraGravityFactor;
		float physics_extraGravityFactorAir;
		float physics_camFovDelta;
		float physics_camPitchBase;
		float physics_camPitchDynamic;
		float physics_camRangeAdd;
		float physics_steeringFactor;
		float physics_steeringForce;
		float physics_steeringMaxYawSpeed;
		float physics_steeringOffsetPoint;
		float physics_steeringOffsetPointUp;
		float physics_steeringReturnSpeed;
		float physics_steeringChangeDirSpeed;
		float physics_steeringHandbrake;
		float physics_steeringSpeed;
		float physics_steeringSpeedIncrease;
		float physics_engineOffsetPoint;
		float physics_engineReductionOnHB;
		float physics_rollingFriction;
		float physics_lateralFriction;
		float physics_frictionBase;
		float physics_frictionRecoverSpeedTgt;
		float physics_frictionFwRedirect;
		float physics_frictionLost;
		float physics_frictionHandbrake;
		float physics_frictionSpeedToBlock;
		float unknown114[30];
		float physics_decel;
		float physics_minSpeed;
		bool unknown194;
		bool physics_stabilizeRoll;
		bool physics_stabilizePitch;
		bool physics_contentsAsMissile;
		bool physics_pitchInversion;
		unsigned int physics_controlMode;
		float physics_timeAfterColl;
		int physics_cycleCamButton;
		int physics_boostButton;
		float physics_boostSpeed;
		float physics_rcpBoostAccel;
		float physics_rcpBoostDecel;
		bool physics_holdToBoost;
		SndAliasLookup physics_rcpBoostSound;
		vec3_t physics_rcpBoostShakeCam;
		bool physics_rcpUseChangeDirLogic;
		bool physics_rcpUseChangeDirLogicPitch;
		bool physics_rcpUseRollForYawSpeed;
		float physics_rcpOvershootProtection;
		float physics_rcpPitchTurnSpeed;
		float physics_rcpPitchChangeDirFactor;
		float physics_rcpPitchLerpSpeed;
		float physics_rcpPitchLerpSpeedChangeDir;
		float physics_rcpPitchLerpSpeedReturning;
		float physics_rcpPitchMaxAngle;
		float physics_rcpYawTurnSpeed;
		float physics_rcpYawChangeDirFactor;
		float physics_rcpYawLerpSpeed;
		float physics_rcpYawLerpSpeedChangeDir;
		float physics_rcpYawLerpSpeedReturning;
		float physics_rcpRollTurnSpeed;
		float physics_rcpRollLerpSpeedSteering;
		float physics_rcpRollLerpSpeedChangeDir;
		float physics_rcpRollLerpSpeedReturning;
		float physics_rcpRollMaxAngle;
		float physics_rcpAccelGoingDown;
		float physics_rcpDecelGoingUp;
		float physics_rcpTraceAhead;
		bool physics_rcpCam1stAttachToTagPlayer;
		vec2_t physics_rcpCam1stNoiseScale;
		float physics_rcpCam1stRollSpeed;
		float physics_rcpCam1stRollPercentage;
		float physics_comAdjustThreshold;
		float physics_comAdjustVertDisp;
		float physics_playersWeightFactor;
		float physics_timeToAcceptInputOnStart;
		float physics_viewDirectionHelp;
		float physics_stabilizePitchSpeed;
		float physics_stabilizeRollSpeed;
		VehicleWheelSpinBoneType spinWheelBones;
		float unknown25C[2];
		float spinWheelAngleOffset;
		int treads_enabled;
		int treads_boneCount;
		scr_string_t treads_firstBones[2];
		float frictionBraking;
		float suspensionTravel;
		float maxSteeringAngle;
		float steeringLerp;
		float minSteeringScale;
		float minSteeringSpeed;
		int disableWheelsTurning;
		int disableWheelsSpinning;
		float minimumWheelCastFraction;
		float handbrakeThreshold;
		float minimumJoltForNotify;
		float pathConstraintStrengthFwd;
		float pathConstraintStrengthSide;
		float pathConstraintDampFwd;
		float pathConstraintDampSide;
		float crashPointOffsetFwd;
		float crashPointOffsetUp;
		float crashImpulseSide;
		float crashImpulseUp;
		float wreckedMassScale;
		VehiclePhysicsSoundGroup sndImpactHard;
		float sndImpactExp;
		VehiclePhysicsSoundGroup sndImpactLight;
		VehiclePhysicsSoundGroup sndDrivingFast;
		VehiclePhysicsSoundGroup sndDrivingSlow;
		VehiclePhysicsSoundGroup sndSuspension;
		VehiclePhysicsSoundGroup sndBrakingHard;
		VehiclePhysicsSoundGroup sndBrakingLight;
		VehiclePhysicsSoundGroup sndDrifting;
		VehiclePhysicsSoundGroup sndSkidding;
		VehiclePhysicsSoundGroup sndDlc1;
		VehiclePhysicsSoundGroup sndDlc2;
		VehiclePhysicsSoundGroup sndDlc3;
		VehiclePhysicsSoundGroup sndDlc4;
		VehiclePhysicsVfxGroup vfxImpactHard;
		VehiclePhysicsVfxGroup vfxImpactLight;
		VehiclePhysicsVfxGroup vfxDrivingFast;
		VehiclePhysicsVfxGroup vfxDrivingSlow;
		VehiclePhysicsVfxGroup vfxBrakingHard;
		VehiclePhysicsVfxGroup vfxBrakingLight;
		VehiclePhysicsVfxGroup vfxDrifting;
		VehiclePhysicsVfxGroup vfxSkidding;
		VehiclePhysicsVfxGroup vfxDrivingFlatFast;
		VehiclePhysicsVfxGroup vfxDrivingFlatSlow;
		VehiclePhysicsVfxGroup vfxDlc3;
		VehiclePhysicsVfxGroup vfxDlc4;
	}; assert_sizeof(VehiclePhysicsDef_164, 0x590);
	assert_offsetof(VehiclePhysicsDef_164, physics_rcpBoostSound, 0x1C0);
	assert_offsetof(VehiclePhysicsDef_164, physics_decel, 0x18C);
	assert_offsetof(VehiclePhysicsDef_164, physics_stabilizeRoll, 0x195);
	assert_offsetof(VehiclePhysicsDef_164, physics_controlMode, 0x19C);
	assert_offsetof(VehiclePhysicsDef_164, treads_firstBones, 0x270);
	assert_offsetof(VehiclePhysicsDef_164, sndImpactHard, 0x2C8);
	assert_offsetof(VehiclePhysicsDef_164, sndImpactLight, 0x2F0);
	assert_offsetof(VehiclePhysicsDef_164, vfxImpactHard, 0x470);

	struct VehicleDef_164
	{
		const char* name;
		unsigned char type;
		const char* useHintString;
		int health;
		int inputBindingSet;
		int hitClientScriptables;
		int hitRemoteControllers;
		int accurateShapeOverlap;
		int numDoors;
		float maxDoorAngle;
		scr_string_t doorBones[4];
		CameraDef* cameraDef;
		CameraDef* killCamDef;
		float texScrollScale;
		float topSpeed;
		float accel;
		float rotRate;
		float rotAccel;
		float maxBodyPitch;
		float maxBodyRoll;
		float rangeForBoneControllers;
		float fakeBodyAccelPitch;
		float fakeBodyAccelRoll;
		float fakeBodyVelPitch;
		float fakeBodyVelRoll;
		float fakeBodySideVelPitch;
		float fakeBodyPitchStrength;
		float fakeBodyRollStrength;
		float fakeBodyPitchDampening;
		float fakeBodyRollDampening;
		float fakeBodyBoatRockingAmplitude;
		float fakeBodyBoatRockingPeriod;
		float fakeBodyBoatRockingRotationPeriod;
		float fakeBodyBoatRockingFadeoutSpeed;
		float boatBouncingMinForce;
		float boatBouncingMaxForce;
		float boatBouncingRate;
		float boatBouncingFadeinSpeed;
		float boatBouncingFadeoutSteeringAngle;
		float collisionDamage;
		float collisionSpeed;
		bool collisionDamageIgnoresImpactAngle;
		vec3_t killcamOffset;
		int playerProtected;
		int bulletDamage;
		int armorPiercingDamage;
		int grenadeDamage;
		int projectileDamage;
		int projectileSplashDamage;
		int heavyExplosiveDamage;
		VehiclePhysicsDef_164 vehiclePhysicsDef;
		int vehHelicopterLockAltitude;
		int vehHelicopterOffsetFromMesh;
		float vehHelicopterAltitudeOffset;
		float vehHelicopterPitchOffset;
		float vehHelicopterBoundsRadius;
		float vehHelicopterMaxSpeed;
		float vehHelicopterMaxSpeedVertical;
		float vehHelicopterMaxAccel;
		float vehHelicopterMaxAccelVertical;
		float vehHelicopterDecelerationFwd;
		float vehHelicopterDecelerationSide;
		float vehHelicopterDecelerationUp;
		float vehHelicopterMaxYawRate;
		float vehHelicopterMaxYawAccel;
		float vehHelicopterTiltFromVelocity;
		float vehHelicopterTiltFromControllerAxes;
		float vehHelicopterTiltFromAcceleration;
		float vehHelicopterTiltFromDeceleration;
		float vehHelicopterTiltFromFwdAndYaw_VelAtMaxTilt;
		float vehHelicopterTiltFromFwdAndYaw;
		float vehHelicopterTiltMomentum;
		float vehHelicopterTiltSpeed;
		float vehHelicopterMaxPitch;
		float vehHelicopterMaxRoll;
		float vehHelicopterHoverSpeedThreshold;
		float vehHelicopterJitterJerkyness;
		float vehHelicopterLookaheadTime;
		int vehHelicopterSoftCollisions;
		int vehHelicopterUseGroundFX;
		FxCombinedDef vehHelicopterGroundFx;
		FxCombinedDef vehHelicopterGroundWaterFx;
		float vehHelicopterGroundFxDefaultRepeatRate;
		float vehHelicopterGroundFxSlowestRepeatRate;
		float vehHelicopterGroundFxFastestRepeatRate;
		float vehHelicopterGroundFxMinGroundDist;
		float vehHelicopterGroundFxMaxGroundDist;
		float vehRotorMaxVelocity;
		float vehRotorMaxAccel;
		float vehRotorAccelTiltBlend;
		float vehRotorMaxVehicleSpin;
		float vehRotorMaxAngle;
		float vehRotorSpinSpeed;
		float vehRotorSpinVerticalSpeedThreshold;
		float vehRotorMaxSpinAddition;
		float ssWeaponSwitchDelaySeconds;
		float ssWeaponRaiseDelaySeconds;
		vec3_t ssFlyMaxSpeedMph;
		vec3_t ssFlyMaxAccelerationMphps;
		vec3_t ssFlyMaxCounterAccelerationMphps;
		vec3_t ssFlyFrictionMphps;
		vec3_t ssFlyJukeSpeedMph;
		vec3_t ssHoverMaxSpeedMph;
		vec3_t ssHoverMaxAccelerationMphps;
		vec3_t ssHoverMaxCounterAccelerationMphps;
		vec3_t ssHoverFrictionMphps;
		vec3_t ssHoverJukeSpeedMph;
		float ssFlyJukeRampTime;
		float ssHoverJukeRampTime;
		float ssBrakingFrictionMphps;
		float ssFlyRedirectVelocityScale;
		float ssFlySlowRedirectVelocityScale;
		float ssHoverRedirectVelocityScale;
		float ssFlyMinSpeedRatio;
		bool ssProjectVelocityDesiresToXY;
		bool ssEnforceMinGroundClearance;
		float ssMinGroundClearanceHeight;
		float ssMinGroundClearanceLiftForce;
		bool ssTerrainModeMovement;
		float ssTerrainModeGravity;
		float ssTerrainModeFlyTime;
		vec2_t ssAimOffsetClampDeg;
		vec2_t ssPitchUpSoftLimitDeg;
		vec2_t ssPitchDownSoftLimitDeg;
		float ssClutchPitchSpeedScale;
		vec2_t ssFlyAimSpeedDps;
		vec2_t ssFlySlowAimSpeedDps;
		vec2_t ssHoverAimSpeedDps;
		vec2_t ssFlyAimDriftScale;
		vec2_t ssFlySlowAimDriftScale;
		vec2_t ssHoverAimDriftScale;
		float ssMinSpringOscillation;
		float ssMaxSpringOscillation;
		float ssMinSpringStrength;
		float ssMaxSpringStrength;
		float ssMinSpringAngSpeed;
		float ssMaxSpringAngSpeed;
		float ssSpringControllerContribution;
		float ssTiltSpringOscillation;
		float ssTiltSpringStrength;
		float ssTiltSpringAngleContribution;
		int ssADSToLockOn;
		float ssLockOnMinAngle;
		float ssLockOnMaxAngle;
		float ssPilotAssistNoLockAimScale;
		float ssPilotAssistNoLockMinAngle;
		float ssPilotAssistNoLockMaxAngle;
		float ssPilotAssistAimScale;
		float ssPilotAssistMinAngle;
		float ssPilotAssistMaxAngle;
		vec2_t ssAutoLevelStrengthHover;
		vec2_t ssAutoLevelStrengthFly;
		bool ssIsRollRightStick;
		float ssRollMaxSpeedDps;
		float ssBoostSpeedScale;
		float ssBoostThrustScale;
		bool ssEnableBoostToFly;
		float ssBoostTime;
		float ssBoostRegenTime;
		float ssBoostRegenStallTime;
		float ssBoostMinThresholdRatio;
		float ssCollisionRadiusI;
		float ssCylinderHeightI;
		bool ssUseCylinder;
		bool ssUsePlayerClip;
		float ssCollisionOffsetI;
		float ssCollisionHardThresholdMph;
		float ssFOVFlyOffsetDeg;
		float ssFOVFlyBoostOffsetDeg;
		float ssFOVHoverOffsetDeg;
		float ssZoomBlendSpeedDps;
		float ssZoomMaxAngle;
		float ssZoomMinDistI;
		float ssZoomIdealDistI;
		float ssZoomMaxDistI;
		bool ssShowPilotViewmodel;
		float ssCameraAnimScale;
		vec2_t ssFlyTiltShipAngles;
		float ssFlyTiltCameraScale;
		vec2_t ssHoverTiltShipAngles;
		float ssHoverTiltCameraScale;
		float ssMotionIdleRateMinSpeed;
		float ssMotionIdleRateMaxSpeed;
		float ssMotionIdleMinRate;
		float ssMotionIdleMaxRate;
		scr_string_t ssAnimTree;
		SpaceshipAnimParts ssAnimParts[33];
		FxCombinedDef ssThrustFxLoop;
		FxCombinedDef ssJukeFx;
		RumbleInfo* ssIdleRumble;
		RumbleInfo* ssSmallRumble;
		RumbleInfo* ssMedRumble;
		RumbleInfo* ssLargeRumble;
		SndAliasLookup rattleLoop;
		float rattleLoopMinVolume;
		float rattleLoopMaxVolume;
		SndAliasLookup airLoop;
		float airLoopMinVolume;
		float airLoopMaxVolume;
		SndAliasLookup engineLoop;
		float engineLoopMinVolume;
		float engineLoopMaxVolume;
		float engineLoopMinPitch;
		float engineLoopMaxPitch;
		SndAliasLookup hoverLoop;
		float hoverLoopMinVolume;
		float hoverLoopMaxVolume;
		float hoverLoopMinPitch;
		float hoverLoopMaxPitch;
		SndAliasLookup boostLoop;
		float boostLoopMaxVolume;
		float boostLoopMaxPitch;
		SndAliasLookup ssThrustLoop;
		float ssThrustLoopMaxVolume;
		float ssThrustLoopMaxPitch;
		SndAliasLookup boostStart;
		SndAliasLookup boostStop;
		SndAliasLookup boostDepleted;
		SndAliasLookup boostUnavailable;
		SndAliasLookup jukeLeft;
		SndAliasLookup jukeRight;
		SndAliasLookup jukeUpDown;
		SndAliasLookup jukeBack;
		SndAliasLookup jukeFront;
		SndAliasLookup flightOn;
		SndAliasLookup flightOff;
		float flightOnTimer;
		float flightOffTimer;
		SndAliasLookup hardCollision;
		SndAliasLookup softCollision;
		int camLookEnabled;
		int camRelativeControl;
		int camRemoteDrive;
		float camLerp;
		float camHeight;
		float camRadius;
		float camPitchInfluence;
		float camYawInfluence;
		float camRollInfluence;
		float camFovIncrease;
		float camFovOffset;
		float camFovSpeed;
		float camReturnSpeed;
		float camReturnLerp;
		float camVehicleAnglePitchRate;
		float camVehicleAngleYawRate;
		float camVehicleAngleRollRate;
		int vehCam_UseGDT;
		float vehCam_anglesPitch;
		float vehCam_anglesYaw;
		float vehCam_anglesRoll;
		float vehCam_offsetX;
		float vehCam_offsetY;
		float vehCam_offsetZ;
		float vehCam_radius;
		float vehCam_speedInfluence;
		float vehCam_pitchTurnRate;
		float vehCam_pitchClamp;
		float vehCam_yawTurnRate;
		float vehCam_yawClamp;
		VehCamZOffsetMode vehCam_zOffsetMode;
		float vehCam_anglesPitch3P;
		float vehCam_anglesYaw3P;
		float vehCam_anglesRoll3P;
		float vehCam_offsetX3P;
		float vehCam_offsetY3P;
		float vehCam_offsetZ3P;
		float vehCam_radius3P;
		float vehCam_speedInfluence3P;
		float vehCam_pitchTurnRate3P;
		float vehCam_pitchClamp3P;
		float vehCam_yawTurnRate3P;
		float vehCam_yawClamp3P;
		VehCamZOffsetMode vehCam_zOffsetMode3P;
		const char* turretWeaponName;
		WeaponCompleteDef* turretWeapon;
		float turretHorizSpanLeft;
		float turretHorizSpanRight;
		float turretVertSpanUp;
		float turretVertSpanDown;
		float turretHorizResistLeft;
		float turretHorizResistRight;
		float turretVertResistUp;
		float turretVertResistDown;
		float turretRotRate;
		VehicleTurretFireType turretFireType;
		SndAliasLookup turretSpinSnd;
		SndAliasLookup turretStopSnd;
		int trophyEnabled;
		float trophyRadius;
		float trophyInactiveRadius;
		int trophyAmmoCount;
		float trophyReloadTime;
		scr_string_t trophyTags[4];
		FxCombinedDef trophyExplodeFx;
		FxCombinedDef trophyFlashFx;
		Material* compassFriendlyIcon;
		Material* compassEnemyIcon;
		Material* compassFriendlyAltIcon;
		Material* compassEnemyAltIcon;
		int compassIconWidth;
		int compassIconHeight;
		SndBankTransient* detailSoundBankNPC;
		SndBankTransient* detailSoundBankPlayer;
		SndAliasLookup idleLowSnd;
		SndAliasLookup idleHighSnd;
		SndAliasLookup engineLowSnd;
		SndAliasLookup engineHighSnd;
		SndAliasLookup fallbackIdleLowSnd;
		SndAliasLookup fallbackIdleHighSnd;
		SndAliasLookup fallbackEngineLowSnd;
		SndAliasLookup fallbackEngineHighSnd;
		float engineSndSpeed;
		scr_string_t audioOriginTag;
		SndAliasLookup mainRotorLowRpmSnd;
		SndAliasLookup mainRotorOperatingRpmSnd;
		SndAliasLookup mainRotorOperatingEffortSnd;
		SndAliasLookup tailRotorLowRpmSnd;
		SndAliasLookup tailRotorOperatingRpmSnd;
		SndAliasLookup tailRotorOperatingEffortSndLeft;
		SndAliasLookup tailRotorOperatingEffortSndRight;
		SndAliasLookup physicsHeliStartup;
		SndAliasLookup physicsHeliShutdown;
		SndAliasLookup turbineLowRpmSnd;
		SndAliasLookup turbineOperatingRpmSnd;
		SndAliasLookup unknownE58[13];
		float unknownEC0;
		bool unknownEC4;
		bool useRevAudioSettings;
		SndAliasLookup revLowFidelityMod;
		SndAliasLookup revHighFidelityMod;
		float revPlayerPriority;
		VehiclePhysicsRevModifier revModifier;
		int unknownF0C[12];
		SndAliasLookup engineStartUpSnd;
		int engineStartUpLength;
		SndAliasLookup engineShutdownSnd;
		SndAliasLookup engineIdleSnd;
		SndAliasLookup engineSustainSnd;
		SndAliasLookup engineRampUpSnd;
		int engineRampUpLength;
		SndAliasLookup engineRampDownSnd;
		int engineRampDownLength;
		SndAliasLookup suspensionSoftSnd;
		float suspensionSoftCompression;
		SndAliasLookup suspensionHardSnd;
		float suspensionHardCompression;
		SndAliasLookup collisionSnd;
		float collisionBlendSpeed;
		SndAliasLookup speedSnd;
		float speedSndBlendSpeed;
		const char* surfaceSndName;
		float surfaceSndBlendSpeed;
		float slideVolume;
		float slideBlendSpeed;
		float inAirPitch;
		const char* soundTriggerOverrideZone;
		bool soundTriggerOverrideReverb;
		bool soundTriggerOverrideMix;
		bool soundTriggerOverrideFilter;
		bool soundTriggerOverrideOcclusion;
		bool soundTriggerOverrideAmbient;
		bool soundTriggerOverrideAmbientEvents;
		bool soundTriggerOverrideADSR;
		int visionBlendTime;
		const char* globalVisionSettings;
		const char* mapVisionSettings;
		const char* luiCrosshairWidget;
		float dlcFloat[8];
	}; assert_sizeof(VehicleDef_164, 0x1030);
	assert_offsetof(VehicleDef_164, vehiclePhysicsDef, 0xF8);
	assert_offsetof(VehicleDef_164, ssAnimParts, 0x930);
	assert_offsetof(VehicleDef_164, turretWeapon, 0xD08);
	assert_offsetof(VehicleDef_164, audioOriginTag, 0xDFC);
	assert_offsetof(VehicleDef_164, useRevAudioSettings, 0xEC5);
	assert_offsetof(VehicleDef_164, revLowFidelityMod, 0xEC8);
	assert_offsetof(VehicleDef_164, engineStartUpSnd, 0xF40);
	assert_offsetof(VehicleDef_164, surfaceSndName, 0xFC8);
	assert_offsetof(VehicleDef_164, luiCrosshairWidget, 0x1008);

	struct WeaponDef_164
	{
		const char* szOverlayName;
		char* extraData08;
		XModel* models[17];
		WeaponAnimPackage* szXAnims;
		WeaponAnimPackage* szXAnimsRightHanded;
		WeaponAnimPackage* szXAnimsLeftHanded;
		XAnimParts* turretRaiseAnim;
		XAnimParts* turretIdleAnim;
		XAnimParts* turretFireAnim;
		XAnimParts* extraTurretAnims[4];
		char pad0E8[0xD0];
		const char* szModeName;
		scr_string_t* notetrackRumbleMapKeys;
		scr_string_t* notetrackRumbleMapValues;
		scr_string_t* notetrackFXMapKeys;
		FxCombinedDef* notetrackFXMapValues;
		scr_string_t* notetrackFXMapTagValues;
		FxCombinedDef* extraNotetrackFXValues;
		scr_string_t* extraNotetrackFXTags;
		char pad1F8[0x80];
		WeaponVFXPackage* vfxPackage;
		WeaponSFXPackage* sfxPackage;
		char pad288[0x10];
		Material* reticleCenter;
		Material* reticleSide;
		Material* reticleOnePiece;
		char pad2B0[0x120];
		XModel* worldClipModel;
		XModel* rocketModel;
		GfxImage* hudIcon;
		GfxImage* pickupIcon;
		GfxImage* dangerIconImg;
		GfxImage* throwBackIconImg;
		Material* dangerIconMat;
		Material* throwBackIconMat;
		char pad410[0x18];
		const char* szAmmoName;
		char pad430[0x08];
		const char* szSharedAmmoCapName;
		char pad440[0x68];
		ADSOverlay overlay;
		char pad518[0xC0];
		SwaySettings swaySettings;
		char pad6D8[0xC0];
		XModel* projectileModel;
		char pad7A0[0x08];
		FxCombinedDef projExplosionEffect;
		FxCombinedDef projDudEffect;
		FxCombinedDef projTimeoutEffect;
		char pad7C0[0x30];
		float* parallelBounce;
		float* perpendicularBounce;
		FxCombinedDef vmProjBodyEffect;
		FxCombinedDef projBodyEffect;
		FxCombinedDef projTrailEffect;
		FxCombinedDef projBeaconEffect;
		char pad820[0x18];
		FxCombinedDef projIgnitionEffect;
		char pad840[0x5B0];
		int numWeaponOffsetPatterns;
		int __padDF4;
		WeaponOffsetPatternDescription* weaponOffsetPatterns;
		int numWeaponOffsetPatternsKickOrSnapDecay;
		int __padE04;
		WeaponOffsetPatternDescription** weaponOffsetPatternsKickOrSnapDecay;
		char padE10[0x08];
		const char* accuracyGraphName[2];
		vec2_t* originalAccuracyGraphKnots[2];
		char padE38[0x68];
		const char* szUseHintString;
		const char* dropHintString;
		char padEB0[0x28];
		const char* szScript;
		char padEE0[0x48];
		float* locationDamageMultipliers;
		float* extraLocationDamageMultipliers;
		unsigned char* hitLocPriorityMap;
		unsigned char* extraHitLocPriorityMap;
		char padF48[0x20];
		RumbleInfo* fireRumble;
		RumbleInfo* meleeImpactRumble;
		TriggerEffect_164* triggerEffectA;
		TriggerEffect_164* triggerEffectB;
		char padF88[0x18];
		TracerDef* tracerType;
		TracerDef* overchargeTracerType;
		LaserDef* laserTypeViewModel;
		LaserDef* laserTypeViewModelAlt;
		LaserDef* laserTypeFriendly;
		LaserDef* laserTypeEnemy;
		char padFD0[0x20];
		SndAliasLookup turretOverheatSound;
		FxCombinedDef turretOverheatEffect;
		RumbleInfo* turretBarrelSpinRumble;
		char pad1008[0x10];
		SndAliasLookup turretBarrelSpinMaxSnd;
		SndAliasLookup turretBarrelSpinUpSnd[4];
		SndAliasLookup turretBarrelSpinDownSnd[4];
		SndAliasLookup missileConeSoundAlias;
		SndAliasLookup missileConeSoundAliasAtBase;
		char pad1070[0x78];
		Gesture* shieldGestures[5];
		FxCombinedDef shieldMeleeFx;
		char pad1118[0x10];
		RumbleInfo* shieldHitRumble;
		char pad1130[0x10];
		RumbleInfo* shieldMissRumble;
		char pad1148[0xA0];
		XModel* detonatorWorldModel;
		char pad11F0[0xD8];
		Gesture* gestureAnimation;
		char pad12D0[0x08];
		Gesture* gesturePullback;
		Gesture* gesturePullbackAlt;
		char pad12E8[0x10];
		Gesture* gestureThrow;
		Gesture* gestureThrowAlt;
		char pad1308[0x08];
		Gesture* gestureDetonate;
		Gesture* gestureDetonateAlt;
		char pad1320[0x08];
		FxCombinedDef cameraFireEffect;
		char pad1330[0x38];
		FxCombinedDef chargeMeterEffect;
		SndAliasLookup chargeSounds[10];
		char pad13C0[0x08];
		RumbleInfo* chargeRumble;
		scr_string_t stowTag;
		int __pad13D4;
		XModel* stowOffsetModel;
		scr_string_t stowOffsetAttachTag;
		char pad13E4[0x6C];
		FxCombinedDef deployEffect;
		char pad1458[0x10];
		unsigned int numAnimOverrides;
		int __pad146C;
		AnimOverride* animOverrides;
		CarryAnimOverride carryAnimOverrides[5];
		unsigned int numSfxOverrides;
		int __pad14F4;
		SFXOverride* sfxOverrides;
		unsigned int numVfxOverrides;
		int __pad1504;
		VFXOverride* vfxOverrides;
		char pad1510[0x98];
		RumbleInfo* mountRumble;
		WeaponOffsetPatternScaleInfo mountWeaponOffsetPatternScaleInfo;
		char pad15C0[0xB8];
		WeaponOffsetPatternScaleInfo crouchedWeaponOffsetPatternScaleInfo;
		WeaponOffsetPatternScaleInfo proneWeaponOffsetPatternScaleInfo;
		BallisticInfo ballisticInfo;
		BallisticInfo extraBallisticInfo;
		char pad16E8[0x10];
		WeaponEntityNotify* notifyTypes[2];
		char pad1708[0x28];
		const char* extraString1730;
		WeaponTrigger_164* weaponTrigger;
	}; assert_sizeof(WeaponDef_164, 0x1740);

	struct WeaponCompleteDef_164
	{
		const char* szInternalName;
		WeaponDef_164* weapDef;
		int* runtime10;
		const char* szDisplayName;
		const char* szAltWeaponName;
		scr_string_t* hideTags;
		AttachmentList attachments[15];
		unsigned int numNotetrackSoundMappings;
		int __pad124;
		scr_string_t* notetrackSoundMapKeys;
		scr_string_t* notetrackSoundMapValues;
		unsigned int numNotetrackOverrides;
		int __pad13C;
		NoteTrackToSoundEntry* notetrackOverrides;
		unsigned int numNotetrackSuitEntries;
		int __pad14C;
		NoteTrackToSuitSoundEntry* notetrackSuitEntries;
		char pad158[0xA0];
		Material* killIconMat;
		Material* dpadIconMat;
		Material* dpadIconInactiveMat;
		GfxImage* killIconImg;
		GfxImage* dpadIconImg;
		GfxImage* dpadIconInactiveImg;
		char pad228[0x1C];
		unsigned short accuracyGraphKnotCount[2];
		vec2_t* accuracyGraphKnots[2];
		char pad258[0x08];
		const char* szAdsrName;
		const char* szWeapClassName;
		char pad270[0x08];
		const char* szXAnimName;
		const char* szLUICrosshairWidget;
		const char* extraString288;
	}; assert_sizeof(WeaponCompleteDef_164, 0x290);

	struct AttGeneral_164
	{
		char pad00[0x18];
		Material* reticleCenter;
		Material* reticleSide;
		Material* reticleOnePiece;
		char pad30[0x08];
		const char* szLUICrosshairWidget;
	}; assert_sizeof(AttGeneral_164, 0x40);

	struct AttProjectile_164
	{
		char pad00[0x40];
		XModel* projectileModel;
		char pad48[0x08];
		FxCombinedDef projExplosionEffect;
		char pad58[0x08];
		SndAliasLookup projExplosionSound;
		char pad68[0x08];
		FxCombinedDef projDudEffect;
		FxCombinedDef projTimeoutEffect;
		SndAliasLookup projDudSound;
		SndAliasLookup projTimeoutSound;
		char pad90[0x10];
		FxCombinedDef vmProjBodyEffect;
		FxCombinedDef projBodyEffect;
		FxCombinedDef projTrailEffect;
		FxCombinedDef projBeaconEffect;
		char padC0[0x08];
		FxCombinedDef projIgnitionEffect;
		SndAliasLookup projIgnitionSound;
		char padD8[0x30];
	}; assert_sizeof(AttProjectile_164, 0x108);

	struct AttCharged_164
	{
		char pad00[0x28];
		FxCombinedDef chargeMeterEffect;
		SndAliasLookup chargeSounds[10];
		char pad80[0x08];
		RumbleInfo* chargeRumble;
	}; assert_sizeof(AttCharged_164, 0x90);

	struct WeaponAttachment_164
	{
		const char* szInternalName;
		const char* szDisplayName;
		scr_string_t internalName;
		scr_string_t overrideCategoryName;
		char pad018[0x14];
		unsigned int numReticles;
		unsigned int numAltReticles;
		int __pad034;
		int* runtime38;
		XModel* fallbackWorldModel;
		XModel* fallbackViewModel;
		unsigned int numModelVariations;
		int __pad054;
		XModel** worldModelVariations;
		XModel** viewModelVariations;
		scr_string_t attachPoint;
		unsigned int numHideTags;
		scr_string_t* hideTags;
		unsigned int numHideTagsNonViewModel;
		int __pad07C;
		scr_string_t* hideTagsNonViewModel;
		unsigned int numShowTags;
		int __pad08C;
		scr_string_t* showTags;
		ReticleDef** reticles;
		ReticleDef** altReticles;
		char* podA8;
		AttAmmoType* ammotype;
		char* podB8;
		FxCombinedDef fxC0;
		char pad0C8[0x08];
		const char* dynamicAttachmentAnimateSeq;
		const char* dynamicAttachmentIcon;
		char pad0E0[0x08];
		AttAmmoTracer* tracer;
		char* podF0;
		char* podF8;
		char* pod100;
		char* pod108;
		char* pod110;
		AttLaser* laser;
		AttLaser* extraLaser120;
		char* pod128;
		AttGeneral_164* general;
		char* pod138;
		char* pod140;
		char* pod148;
		char* pod150;
		char* pod158;
		char* pod160;
		char* pod168;
		char* pod170;
		char* pod178;
		char* pod180;
		char* pod188;
		char* pod190;
		char* pod198;
		AttADSStanceScales* adsStanceScales;
		char* pod1A8;
		char* pod1B0;
		char* pod1B8;
		char* pod1C0;
		char* pod1C8;
		char* pod1D0;
		char* pod1D8;
		AttADSOverlay* adsOverlay;
		char* pod1E8;
		AttUI* ui;
		AttRumbles* rumbles;
		char pad200[0x08];
		AttProjectile_164* projectile;
		AttCharged_164* charged;
		char* pod218;
		char* pod220;
		char* pod228;
		char* pod230;
		char* pod238;
		char* pod240;
		char* pod248;
		char* pod250;
		char* pod258;
		BallisticInfo* ballisticInfo;
		char* pod268;
		SwaySettings* swaySettings;
		WeaponOffsetPatternScaleInfo* weaponOffsetPatternScaleInfo;
		char* pod280;
		char* pod288;
		SuitAnimPackage** suitAnimPackage;
		char* pod298;
		char* pod2A0;
		float* locationDamage;
		float* extraLocationDamage;
		char pad2B8[0x160];
		const char* szAltModeName;
		const char* szAltModeInactiveName;
		const char* szLUIWeaponInfoWidgetName;
		const char* szLUIWeaponInfoWidgetTag;
		GfxImage* altModeIcon;
		char* pod440;
		char* pod448;
		WeaponTrigger_164** weaponTrigger;
	}; assert_sizeof(WeaponAttachment_164, 0x458);
}
