// Copyright (c) Wojciech Figat. All rights reserved.
#ifndef FLAX_GI_STORAGE
#define FLAX_GI_STORAGE

// Match RendererV2/RendererTypes/GIStorage.h. SM5 uses SRV snapshots for
// read/modify/write kernels; normalized and multi-channel UAVs are write-only.
#if FEATURE_LEVEL >= FEATURE_LEVEL_SM6
#define GI_USE_TYPED_UAV_LOADS 1
#else
#define GI_USE_TYPED_UAV_LOADS 0
#endif

#endif
