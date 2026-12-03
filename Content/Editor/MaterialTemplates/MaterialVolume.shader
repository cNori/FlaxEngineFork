// Copyright (c) Wojciech Figat. All rights reserved.
// Bounds limit the ray interval. The signed distance field defines the medium;
// no mesh triangles are rasterized or accumulated into the volume grid.
#include "./Flax/Lighting/VolumetricFog.hlsl"
#include "./Flax/Math/Matrix.hlsl"

META_CB_BEGIN(3, MaterialVolumeData)
float4x4 VolumeInverseViewProjection;
float4x4 VolumeWorldToLocal;
float3 VolumeGridSize;
uint VolumeFirstSlice;
float4 VolumeSliceParameters;
float3 VolumeLocalMinimum;
uint VolumeLastSlice;
float3 VolumeLocalSize;
uint VolumeSamples;
float3 VolumeFieldMul;
float VolumeFieldDistanceScale;
float3 VolumeFieldAdd;
uint VolumeFieldType;
float4 VolumeViewUV;
float4x4 VolumeParticleWorld;
uint VolumeParticleStride;
uint VolumeParticleIndex;
uint VolumeParticleCount;
uint VolumeParticlePositionOffset;
uint VolumeParticleRotationOffset;
uint VolumeParticleScaleOffset;
uint VolumeParticleRecordOffset;
uint VolumeParticleTreeOffset;
float VolumeParticleBlendRadius;
uint VolumeParticleTreeNodes;
uint VolumeParticleMaterialContributors;
float VolumeBasePhaseG;
float4x4 VolumeParticleWorldInverse;
float4x4 VolumeParticleMaterialWorld;
float4x4 VolumeParticleMaterialWorldInverse;
float3 VolumeParticleMeshMinimum;
uint VolumeParticleMeshType;
float3 VolumeParticleMeshSize;
uint VolumeParticleMeshPadding;
float3 VolumeParticleGroupCenter;
uint VolumeParticleGroupPadding;
META_CB_END

#if defined(_PS_MaterialVolumeParticle)
ByteAddressBuffer VolumeParticles : register(t1);
Texture3D<float> VolumeParticleMeshField : register(t2);
#else
Texture3D<float> VolumeField : register(t1);
#endif

#if MATERIAL_VOLUME_PARTICLES
uint GetParticleUint(uint particleIndex, int offset)
{
#if defined(_PS_MaterialVolumeParticle)
    return offset >= 0 && VolumeParticleStride >= 4 && (uint)offset <= VolumeParticleStride-4 && particleIndex < VolumeParticleCount ? VolumeParticles.Load(particleIndex*VolumeParticleStride+offset) : 0;
#else
    return 0;
#endif
}
int GetParticleInt(uint particleIndex, int offset) { return asint(GetParticleUint(particleIndex,offset)); }
float GetParticleFloat(uint particleIndex, int offset) { return asfloat(GetParticleUint(particleIndex,offset)); }
float2 GetParticleVec2(uint particleIndex, int offset) { return offset < 0 ? 0 : float2(GetParticleFloat(particleIndex,offset),GetParticleFloat(particleIndex,offset+4)); }
float3 GetParticleVec3(uint particleIndex, int offset) { return offset < 0 ? 0 : float3(GetParticleFloat(particleIndex,offset),GetParticleFloat(particleIndex,offset+4),GetParticleFloat(particleIndex,offset+8)); }
float4 GetParticleVec4(uint particleIndex, int offset) { return offset < 0 ? 0 : float4(GetParticleFloat(particleIndex,offset),GetParticleFloat(particleIndex,offset+4),GetParticleFloat(particleIndex,offset+8),GetParticleFloat(particleIndex,offset+12)); }
float3 TransformParticlePosition(float3 position) { return mul(float4(position,1),VolumeParticleWorld).xyz; }
float3 TransformParticleVector(float3 direction) { return mul(float4(direction,0),VolumeParticleWorld).xyz; }
#endif

struct MaterialVolumeVertex
{
    float4 Position : SV_Position;
    uint Slice : TEXCOORD0;
};
struct MaterialVolumePixel
{
    float4 Position : SV_Position;
    uint Slice : SV_RenderTargetArrayIndex;
};

META_VS(true, FEATURE_LEVEL_SM5)
MaterialVolumeVertex VS_MaterialVolume(uint vertex : SV_VertexID, uint instance : SV_InstanceID)
{
    MaterialVolumeVertex result;
    float2 uv = float2((vertex << 1) & 2, vertex & 2);
    result.Position = float4(uv * float2(2,-2) + float2(-1,1), 0.5, 1);
    result.Slice = VolumeFirstSlice + instance;
    return result;
}

META_GS(true, FEATURE_LEVEL_SM5)
[maxvertexcount(3)]
void GS_MaterialVolume(triangle MaterialVolumeVertex vertices[3], inout TriangleStream<MaterialVolumePixel> stream)
{
    [unroll] for (uint i = 0; i < 3; i++)
    {
        MaterialVolumePixel result;
        result.Position = vertices[i].Position;
        result.Slice = vertices[0].Slice;
        stream.Append(result);
    }
}

#if defined(_PS_MaterialVolumeParticle)
float ParticleSurfaceDistance(float3 world, uint particle)
{
    uint address = VolumeParticleRecordOffset + particle * 96;
    float4x4 inverse = float4x4(asfloat(VolumeParticles.Load4(address)),asfloat(VolumeParticles.Load4(address+16)),asfloat(VolumeParticles.Load4(address+32)),float4(asfloat(VolumeParticles.Load3(address+48)),1));
    float scale = asfloat(VolumeParticles.Load(address+60));
    if (!(scale > 0)) return 1e20;
    float3 local = mul(float4(world,1),inverse).xyz;
    float distance;
    if (VolumeParticleMeshType == 2)
    {
        float3 q = abs(local - (VolumeParticleMeshMinimum + VolumeParticleMeshSize*.5)) - VolumeParticleMeshSize*.5;
        distance = length(max(q,0)) + min(max(q.x,max(q.y,q.z)),0);
    }
    else
    {
        float3 uv = local * VolumeFieldMul + VolumeFieldAdd;
        float3 clamped = saturate(uv);
        distance = (VolumeParticleMeshField.SampleLevel(SamplerLinearClamp,clamped,0)*2-1)*VolumeFieldDistanceScale;
        if (any(uv != clamped)) distance = max(distance,0) + length(local-(clamped-VolumeFieldAdd)/VolumeFieldMul);
    }
    return distance * scale;
}

struct ParticleBoundsSample
{
    float Distance;
    float BlendSum;
    float Nearest;
    float Second;
    uint Index;
    uint Other;
    float4 Rank0;
    float4 Rank1;
    float Rank8;
};
ParticleBoundsSample EmptyParticleSample()
{
    ParticleBoundsSample s;
    s.Distance=s.Nearest=s.Second=1e20;s.BlendSum=0;
    s.Index=s.Other=0xffffffff;
    s.Rank0=s.Rank1=1e20;s.Rank8=1e20;
    return s;
}
void AccumulateParticle(float3 world,uint particle,inout ParticleBoundsSample s)
{
    float d=ParticleSurfaceDistance(world,particle);
#if !MATERIAL_VOLUME_INSTANCE_INVARIANT
    if(VolumeParticleMaterialContributors>0)
    {
        // Fixed-size insertion network; no dynamically indexed per-pixel array.
        float value=d,previous;
        previous=s.Rank0.x;s.Rank0.x=min(previous,value);value=max(previous,value);
        previous=s.Rank0.y;s.Rank0.y=min(previous,value);value=max(previous,value);
        previous=s.Rank0.z;s.Rank0.z=min(previous,value);value=max(previous,value);
        previous=s.Rank0.w;s.Rank0.w=min(previous,value);value=max(previous,value);
        previous=s.Rank1.x;s.Rank1.x=min(previous,value);value=max(previous,value);
        previous=s.Rank1.y;s.Rank1.y=min(previous,value);value=max(previous,value);
        previous=s.Rank1.z;s.Rank1.z=min(previous,value);value=max(previous,value);
        previous=s.Rank1.w;s.Rank1.w=min(previous,value);value=max(previous,value);
        s.Rank8=min(s.Rank8,value);
    }
#endif
    if(d<s.Nearest || (d==s.Nearest && particle<s.Index))
    {s.Second=s.Nearest;s.Other=s.Index;s.Nearest=d;s.Index=particle;}
    else if(d<s.Second || (d==s.Second && particle<s.Other)){s.Second=d;s.Other=particle;}
    s.Distance=min(s.Distance,d);
    if(VolumeParticleBlendRadius>0)
    {
        float influence=max(1-d/VolumeParticleBlendRadius,0);
        s.BlendSum+=influence*influence;
    }
}
ParticleBoundsSample FinishParticleSample(ParticleBoundsSample s)
{
    // Compact-support, order-independent smooth union. Tree refits cannot
    // reorder a chain of non-associative smooth-min operations and make it pop.
    if(VolumeParticleBlendRadius>0 && s.BlendSum>0)
        s.Distance=min(s.Distance,VolumeParticleBlendRadius*(1-sqrt(s.BlendSum)));
    return s;
}
float ParticleNodeLowerBound(float3 world,uint node)
{
    uint address=VolumeParticleTreeOffset+node*32;
    float3 lower=asfloat(VolumeParticles.Load3(address));
    float3 upper=asfloat(VolumeParticles.Load3(address+16));
    float3 q=max(lower-world,world-upper);
    // Signed box distance also rejects interior branches once a deeper solid
    // has been found. An unsigned bound is zero throughout dense overlaps.
    return length(max(q,0))+min(max(q.x,max(q.y,q.z)),0);
}
ParticleBoundsSample SampleParticleTreeFallback(float3 world)
{
    ParticleBoundsSample s=EmptyParticleSample();
    uint node=0;
    [loop] while(node<VolumeParticleTreeNodes)
    {
        uint address=VolumeParticleTreeOffset+node*32;
        float limit=VolumeParticleBlendRadius>0?max(s.Nearest,VolumeParticleBlendRadius):s.Nearest;
        if(ParticleNodeLowerBound(world,node)>limit)
        {node=VolumeParticles.Load(address+12);continue;}
        uint particle=VolumeParticles.Load(address+28);
        if(particle!=0xffffffff)AccumulateParticle(world,particle,s);
        node++;
    }
    return FinishParticleSample(s);
}
ParticleBoundsSample SampleParticleTree(float3 world)
{
    ParticleBoundsSample s=EmptyParticleSample();
    uint pending[32],count=0,node=0;
    [loop] while(node<VolumeParticleTreeNodes)
    {
        float limit=VolumeParticleBlendRadius>0?max(s.Nearest,VolumeParticleBlendRadius):s.Nearest;
        if(ParticleNodeLowerBound(world,node)<=limit)
        {
            uint address=VolumeParticleTreeOffset+node*32;
            uint particle=VolumeParticles.Load(address+28);
            if(particle!=0xffffffff)AccumulateParticle(world,particle,s);
            else
            {
                uint left=node+1;
                uint right=VolumeParticles.Load(VolumeParticleTreeOffset+left*32+12);
                float leftBound=ParticleNodeLowerBound(world,left);
                float rightBound=ParticleNodeLowerBound(world,right);
                uint first=leftBound<=rightBound?left:right;
                uint second=leftBound<=rightBound?right:left;
                if(max(leftBound,rightBound)<=limit)
                {
                    // The CPU tree is balanced; retain a complete fallback for
                    // unexpected depth rather than dropping any contributors.
                    if(count==32)return SampleParticleTreeFallback(world);
                    pending[count++]=second;
                }
                node=first;continue;
            }
        }
        if(count==0)break;
        node=pending[--count];
    }
    return FinishParticleSample(s);
}

bool ParticleBoundsInterval(float3 origin,float3 slope,float3 lower,float3 upper,inout float entry,inout float exit)
{
    [unroll] for(uint axis=0;axis<3;axis++)
    {
        if(abs(slope[axis])<1e-8)
        {if(origin[axis]<lower[axis]||origin[axis]>upper[axis])return false;}
        else
        {
            float a=(lower[axis]-origin[axis])/slope[axis],b=(upper[axis]-origin[axis])/slope[axis];
            entry=max(entry,min(a,b));exit=min(exit,max(a,b));
        }
    }
    return exit>entry;
}
// Gather candidates once for this ray slab; overflow uses the hierarchy,
// never a truncated list or a scan through unrelated particles.
bool ParticleRayCandidates(float3 origin,float3 slope,float3 padding,inout float begin,inout float end,out uint ids[16],out uint count,out bool overflow)
{
    count=0;overflow=false;
    [unroll] for(uint i=0;i<16;i++)ids[i]=0;
    uint node=0;float first=end,last=begin;
    [loop] while(node<VolumeParticleTreeNodes)
    {
        uint address=VolumeParticleTreeOffset+node*32;
        float3 lower=asfloat(VolumeParticles.Load3(address))-padding;
        float3 upper=asfloat(VolumeParticles.Load3(address+16))+padding;
        float entry=begin,exit=end;
        if(!ParticleBoundsInterval(origin,slope,lower,upper,entry,exit))
        {node=VolumeParticles.Load(address+12);continue;}
        uint particle=VolumeParticles.Load(address+28);
        if(particle!=0xffffffff)
        {
            first=min(first,entry);last=max(last,exit);
            if(count<16)ids[count++]=particle;else overflow=true;
        }
        node++;
    }
    begin=first;end=last;
    return last>first;
}
ParticleBoundsSample SampleParticleCandidates(float3 world,uint ids[16],uint count,bool overflow)
{
    if(overflow)return SampleParticleTree(world);
    ParticleBoundsSample s=EmptyParticleSample();
    [loop] for(uint i=0;i<count;i++)AccumulateParticle(world,ids[i],s);
    return FinishParticleSample(s);
}
#endif
float ParticleUnionDistance(float3 local)
{
#if defined(_PS_MaterialVolumeParticle)
    return SampleParticleTree(local+VolumeParticleGroupCenter).Distance;
#else
    return 1;
#endif
}
#if defined(_CS_PrepareParticleVolume)
RWByteAddressBuffer ParticleFieldOutput : register(u0);
float3 ParticleRawVector(uint address) { return asfloat(ParticleFieldOutput.Load3(address)); }
uint ParticleRecord(uint index) { return VolumeParticleRecordOffset + index * 96; }
#endif
META_CS(true, FEATURE_LEVEL_SM5)
[numthreads(64,1,1)]
void CS_PrepareParticleVolume(uint particle : SV_DispatchThreadID)
{
#if defined(_CS_PrepareParticleVolume)
    if (particle >= VolumeParticleCount) return;
    uint input = particle * VolumeParticleStride;
    float3 position = ParticleRawVector(input + VolumeParticlePositionOffset);
    float3 scale = ParticleRawVector(input + VolumeParticleScaleOffset);
    float3 rotation = ParticleRawVector(input + VolumeParticleRotationOffset);
    uint output = ParticleRecord(particle);
    // Match Quaternion::Euler and the row-vector mesh transform used by scene geometry.
    float3x3 r = transpose(EulerMatrix(radians(rotation)));
    bool valid = all(isfinite(position)) && all(isfinite(rotation)) && all(isfinite(scale)) && all(abs(scale) > .00001);
    float3 invScale = valid ? rcp(scale) : 0;
    float3 x = mul(mul(float3(1,0,0),(float3x3)VolumeParticleWorldInverse),transpose(r)) * invScale;
    float3 y = mul(mul(float3(0,1,0),(float3x3)VolumeParticleWorldInverse),transpose(r)) * invScale;
    float3 z = mul(mul(float3(0,0,1),(float3x3)VolumeParticleWorldInverse),transpose(r)) * invScale;
    float3 t = mul(mul(float4(0,0,0,1),VolumeParticleWorldInverse).xyz-position,transpose(r)) * invScale;
    float3 emitterScale = float3(length(VolumeParticleWorld[0].xyz),length(VolumeParticleWorld[1].xyz),length(VolumeParticleWorld[2].xyz));
    float minimumScale = valid ? min(abs(scale.x),min(abs(scale.y),abs(scale.z))) * min(emitterScale.x,min(emitterScale.y,emitterScale.z)) : 0;
    ParticleFieldOutput.Store4(output,asuint(float4(x,0)));
    ParticleFieldOutput.Store4(output+16,asuint(float4(y,0)));
    ParticleFieldOutput.Store4(output+32,asuint(float4(z,0)));
    ParticleFieldOutput.Store4(output+48,asuint(float4(t,minimumScale)));
    float3 lower = 1e20, upper = -1e20;
    [unroll] for (uint corner=0; corner<8; corner++)
    {
        float3 p = VolumeParticleMeshMinimum + VolumeParticleMeshSize * float3(corner&1,(corner>>1)&1,(corner>>2)&1);
        p = mul(float4(mul(p*scale,r)+position,1),VolumeParticleWorld).xyz;
        if (valid) { lower=min(lower,p);upper=max(upper,p); }
    }
    ParticleFieldOutput.Store4(output+64,asuint(float4(lower,0)));
    ParticleFieldOutput.Store4(output+80,asuint(float4(upper,0)));
#endif
}

float VolumeDistance(float3 samplePosition)
{
    if (VolumeFieldType == 4)
        return ParticleUnionDistance(samplePosition);
    if (VolumeFieldType == 3)
        return length(samplePosition-(VolumeLocalMinimum+VolumeLocalSize*0.5))-VolumeLocalSize.x*0.5;
    if (VolumeFieldType == 2)
    {
        // Exact analytic SDF for the engine's known box primitive only.
        float3 q = abs(samplePosition - (VolumeLocalMinimum + VolumeLocalSize*0.5)) - VolumeLocalSize*0.5;
        return length(max(q,0)) + min(max(q.x,max(q.y,q.z)),0);
    }
#if defined(_PS_MaterialVolumeParticle)
    return 1;
#else
    float3 uvw = samplePosition * VolumeFieldMul + VolumeFieldAdd;
    float3 clamped = saturate(uvw);
    float distance = (VolumeField.SampleLevel(SamplerLinearClamp,clamped,0).r*2-1)*VolumeFieldDistanceScale;
    if (any(uvw != clamped))
        distance = max(distance,0) + length(samplePosition-(clamped-VolumeFieldAdd)/VolumeFieldMul);
    return distance;
#endif
}

#if MATERIAL_VOLUME_BOUNDARY
float VolumeBoundaryDistance(float3 local, float distance)
{
    float3x3 inverse = (float3x3)VolumeWorldToLocal;
    float3 inverseAxisLengths = float3(length(mul(inverse, float3(1,0,0))),
                                       length(mul(inverse, float3(0,1,0))),
                                       length(mul(inverse, float3(0,0,1))));
    inverseAxisLengths = max(inverseAxisLengths, 0.00000001f);
    if (VolumeFieldType == 2)
    {
        // Inside a transformed box, distance to the nearest of its six world
        // planes is exact, including rotation, mirroring and unequal scales.
        float3 faces = min(local-VolumeLocalMinimum, VolumeLocalMinimum+VolumeLocalSize-local) / inverseAxisLengths;
        return -min(faces.x, min(faces.y, faces.z));
    }
    float maximumInverseScale = max(inverseAxisLengths.x, max(inverseAxisLengths.y, inverseAxisLengths.z));
    float minimumInverseScale = min(inverseAxisLengths.x, min(inverseAxisLengths.y, inverseAxisLengths.z));
    if (maximumInverseScale-minimumInverseScale < maximumInverseScale*0.0001f)
        return distance / maximumInverseScale;

    // A mesh SDF stores local units. Use its gradient to convert the band
    // around the boundary into world centimetres under non-uniform scaling.
    uint width = 64, height = 64, depth = 64;
#if !defined(_PS_MaterialVolumeParticle)
    VolumeField.GetDimensions(width, height, depth);
#endif
    float3 h = max(rcp(abs(VolumeFieldMul)*float3(width,height,depth)), 0.000001f);
    float3 gradient = float3(
        VolumeDistance(local+float3(h.x,0,0))-VolumeDistance(local-float3(h.x,0,0)),
        VolumeDistance(local+float3(0,h.y,0))-VolumeDistance(local-float3(0,h.y,0)),
        VolumeDistance(local+float3(0,0,h.z))-VolumeDistance(local-float3(0,0,h.z))) / (2*h);
    float inverseNormalScale = length(mul(inverse, gradient));
    // Flat/clamped field interiors have no reliable gradient. A conservative
    // scale keeps them finite without inventing a boundary in an empty cavity.
    if (inverseNormalScale < maximumInverseScale*0.0001f)
        inverseNormalScale = maximumInverseScale;
    return distance / inverseNormalScale;
}
#endif

void VolumeRay(float2 uv, out float3 origin, out float3 slope)
{
    float2 ndc = uv * float2(2,-2) + float2(-1,1);
    float4 a = mul(float4(ndc,0,1),VolumeInverseViewProjection);
    float4 b = mul(float4(ndc,1,1),VolumeInverseViewProjection);
    a.xyz /= a.w;
    b.xyz /= b.w;
    float za = mul(float4(a.xyz,1),ViewMatrix).z;
    float zb = mul(float4(b.xyz,1),ViewMatrix).z;
    slope = (b.xyz-a.xyz)/(zb-za);
    origin = a.xyz-slope*za;
}

bool VolumeInterval(float3 origin, float3 slope, float3 padding, inout float entry, inout float exit)
{
    float3 lower = VolumeLocalMinimum-padding;
    float3 upper = VolumeLocalMinimum+VolumeLocalSize+padding;
    [unroll] for (uint axis = 0; axis < 3; axis++)
    {
        if (abs(slope[axis]) < 0.00000001)
        {
            if (origin[axis] < lower[axis] || origin[axis] > upper[axis]) return false;
        }
        else
        {
            float a = (lower[axis]-origin[axis])/slope[axis];
            float b = (upper[axis]-origin[axis])/slope[axis];
            entry = max(entry,min(a,b));
            exit = min(exit,max(a,b));
        }
    }
    return exit > entry;
}

float VolumeOccupancy(float distance,float3 widths)
{
    float a = max(widths.x,max(widths.y,widths.z));
    float c = min(widths.x,min(widths.y,widths.z));
    float b = widths.x+widths.y+widths.z-a-c;
    if (distance <= -(a+b+c)*0.5) return 1;
    if (distance >= (a+b+c)*0.5) return 0;
    if (b < 0.000001 || b < a*0.001)
        return saturate(0.5-distance/max(a,0.000001));
    if (c >= 0.000001 && c >= a*0.001)
    {
        float k = (a+b+c)*0.5-distance;
        float4 p = max(float4(k,k-a,k-b,k-c),0);
        float4 n = max(float4(k-a-b,k-a-c,k-b-c,k-a-b-c),0);
        return saturate((dot(p*p*p,float4(1,-1,-1,-1))+dot(n*n*n,float4(1,1,1,-1)))/(6*a*b*c));
    }
    float k = (a+b)*0.5-distance;
    float4 v = max(float4(k,k-a,k-b,k-a-b),0);
    return saturate(dot(v*v,float4(1,-1,-1,1))/(2*a*b));
}

float FilteredVolumeOccupancy(float3 samplePosition, float3 dx, float3 dy, float distance, float depthWidth)
{
    // Box-filter a locally planar SDF over the cell footprint. The two ray
    // differentials provide stable edge coverage without triangle boundaries.
    float3 widths = float3(abs(VolumeDistance(samplePosition+dx)-distance),abs(VolumeDistance(samplePosition+dy)-distance),depthWidth);
    return VolumeOccupancy(distance,widths);
}

Material EvaluateVolume(float3 world, float3 local, float2 uv, float distance, uint particleIndex)
{
    MaterialInput input = (MaterialInput)0;
    input.WorldPosition = world;
#if MATERIAL_VOLUME_PARTICLES
    input.ParticleIndex = VolumeParticleIndex;
#if defined(_PS_MaterialVolumeParticle)
    if (VolumeFieldType == 4)
    {
        input.ParticleIndex = particleIndex;
    }
#endif
#endif
#if MATERIAL_VOLUME_BOUNDARY
    input.VolumeSignedDistance = VolumeBoundaryDistance(local, distance);
#endif
    input.ObjectIndex = DrawObjectIndex;
    input.Object = LoadObject(ObjectsBuffer,DrawObjectIndex);
    input.TwoSidedSign = 1;
    input.TBN = float3x3(float3(1,0,0),float3(0,1,0),float3(0,0,1));
    float3 materialLocal = local;
    float3 coordinates = (local-VolumeLocalMinimum)/max(VolumeLocalSize,0.00001);
#if defined(_PS_MaterialVolumeParticle)
    if (VolumeFieldType == 4 && particleIndex < VolumeParticleCount)
    {
        // A combined volume has one stable material space, owned by its
        // emitter. The particles deform the SDF; they do not each rerun a
        // translated copy of the same cloud noise graph.
        materialLocal = mul(float4(world,1),VolumeParticleMaterialWorldInverse).xyz;
        input.Object.WorldMatrix = VolumeParticleMaterialWorld;
        input.Object.PrevWorldMatrix = input.Object.WorldMatrix;
        input.Object.GeometrySize = VolumeParticleMeshSize;
        coordinates = (materialLocal-VolumeParticleMeshMinimum)/max(VolumeParticleMeshSize,0.00001);
    }
#endif
    [unroll] for (uint channel = 0; channel < MATERIAL_TEXCOORDS; channel++)
        input.TexCoords[channel] = coordinates.xy;
#if USE_VERTEX_COLOR
    input.VertexColor = 1;
#endif
    input.PreSkinnedPosition = materialLocal;
    input.SvPosition = float4(uv*ScreenSize.xy,0,1);
    return GetMaterialVolumePS(input);
}

void GetVolumeTransport(Material material,out float3 scattering,out float3 emitted,out float extinction,out float4 chromatic)
{
    float mask=saturate(material.Mask)*.01;
    if(material.HasVolumeCoefficients!=0)
    {
        scattering=max(material.VolumeScattering,0)*mask;
        float3 absorption=max(material.VolumeAbsorption,0)*mask;
        emitted=max(material.VolumeEmission,0)*mask;
        extinction=Luminance(scattering+absorption);
        chromatic=float4(scattering+absorption-extinction,(material.VolumeAnisotropy-VolumeBasePhaseG)*Luminance(scattering));
    }
    else
    {
        extinction=max(material.Opacity,0)*mask;
        scattering=saturate(material.Color)*extinction;
        emitted=max(material.Emissive,0)*extinction;
        chromatic=0;
    }
}
#if defined(_PS_MaterialVolumeParticle)
void AccumulateVolumeTransport(float3 world,float2 uv,float distance,uint particle,float nearest,float kernel,inout float total,inout float3 scattering,inout float3 emitted,inout float extinction,inout float4 chromatic)
{
    float d=ParticleSurfaceDistance(world,particle);
    float influence=saturate(1-(d-nearest)/kernel);
    float weight=influence*influence;
    if(weight<=.000001)return;
    Material material=EvaluateVolume(world,world-VolumeParticleGroupCenter,uv,distance,particle);
    float e;float3 ss,ee;float4 cc;GetVolumeTransport(material,ss,ee,e,cc);
    scattering+=ss*weight;
    emitted+=ee*weight;chromatic+=cc*weight;
    extinction+=e*weight;total+=weight;
}
void BlendVolumeTransport(float3 world,float2 uv,ParticleBoundsSample sample,uint ids[16],uint count,bool overflow,out float3 scattering,out float3 emitted,out float extinction,out float4 chromatic)
{
    scattering=0;emitted=0;extinction=0;chromatic=0;float total=0;
    float kernel=VolumeParticleBlendRadius;
    if(VolumeParticleMaterialContributors>0)
    {
        float cutoff=VolumeParticleMaterialContributors==2?sample.Rank0.z:(VolumeParticleMaterialContributors==4?sample.Rank1.x:sample.Rank8);
        float width=cutoff-sample.Nearest;
        // Equal-distance contributors must all blend. Arbitrarily choosing a few
        // of a tied set would make coincident particles depend on buffer order.
        if(width>max(.0001,VolumeParticleBlendRadius*.0001))kernel=min(kernel,width);
    }
    if(!overflow)
    {
        [loop] for(uint i=0;i<count;i++)AccumulateVolumeTransport(world,uv,sample.Distance,ids[i],sample.Nearest,kernel,total,scattering,emitted,extinction,chromatic);
    }
    else
    {
        uint node=0;
        [loop] while(node<VolumeParticleTreeNodes)
        {
            uint address=VolumeParticleTreeOffset+node*32;
            float3 lower=asfloat(VolumeParticles.Load3(address)),upper=asfloat(VolumeParticles.Load3(address+16));
            float bound=length(max(max(lower-world,world-upper),0));
            if(bound>max(sample.Nearest+kernel,0))
            {node=VolumeParticles.Load(address+12);continue;}
            uint particle=VolumeParticles.Load(address+28);
            if(particle!=0xffffffff)AccumulateVolumeTransport(world,uv,sample.Distance,particle,sample.Nearest,kernel,total,scattering,emitted,extinction,chromatic);
            node++;
        }
    }
    float inverse=rcp(max(total,.000001));scattering*=inverse;emitted*=inverse;extinction*=inverse;chromatic*=inverse;
}
#endif

#if defined(_PS_MaterialVolumeParticle)
void MarchParticleBounds(MaterialVolumePixel pixel,out float4 coefficients,out float4 emission,out float4 chromaticOutput)
{
    coefficients=0;emission=0;chromaticOutput=0;
    float2 uv=(floor(pixel.Position.xy)+.5)/VolumeGridSize.xy*VolumeViewUV.xy+VolumeViewUV.zw;
    float3 origin,slope,ox,sx,oy,sy;
    VolumeRay(uv,origin,slope);
    VolumeRay(uv+float2(VolumeViewUV.x/VolumeGridSize.x,0),ox,sx);
    VolumeRay(uv+float2(0,VolumeViewUV.y/VolumeGridSize.y),oy,sy);
    float nearDepth=GetDepthFromSlice(VolumeSliceParameters,pixel.Slice);
    float farDepth=GetDepthFromSlice(VolumeSliceParameters,pixel.Slice+1);
    float begin=nearDepth,end=farDepth;
    float3 padding=VolumeParticleBlendRadius+.5*(abs(ox-origin+(sx-slope)*end)+abs(oy-origin+(sy-slope)*end));
    uint ids[16],count;bool overflow;
    if(!ParticleRayCandidates(origin,slope,padding,begin,end,ids,count,overflow))return;
    // The sample spacing belongs to the view's ray slab, never the emitter AABB.
    // Extending a distant particle's bounds cannot stretch the visible samples.
    // One filtered sample covers a complete cell; extra subdivisions are
    // requested by the ray budget, not an unconditional per-cell minimum.
    uint samples=max(1u,(uint)ceil((float)VolumeSamples/VolumeGridSize.z));
    float step=(farDepth-nearDepth)/samples;
    float anchor=nearDepth;
    uint first=(uint)max(floor((begin-anchor)/step),0);
    [loop] for(uint index=first;index<samples;index++)
    {
        float start=max(anchor+index*step,begin),finish=min(anchor+(index+1)*step,end);
        if(finish<=start)continue;
        float depth=(start+finish)*.5;
        float3 world=origin+slope*depth,dx=ox-origin+(sx-slope)*depth,dy=oy-origin+(sy-slope)*depth;
        ParticleBoundsSample s=SampleParticleCandidates(world,ids,count,overflow);
        float footprint=length(dx)+length(dy)+length(slope)*(finish-start);
        if(s.Distance>footprint)continue;
        float occupancy=1;
        if(s.Distance>-footprint)
        {
            float before,after,x,y;
            if(VolumeParticleBlendRadius<=0)
            {
                // The minimum already identifies the boundary's local surface.
                // Filter that surface plane instead of repeating four complete
                // union searches for the same pixel footprint.
                before=ParticleSurfaceDistance(origin+slope*start,s.Index);
                after=ParticleSurfaceDistance(origin+slope*finish,s.Index);
                x=ParticleSurfaceDistance(world+dx,s.Index);
                y=ParticleSurfaceDistance(world+dy,s.Index);
            }
            else
            {
                // A smooth union also changes the gradient; preserve its full
                // field differentials rather than using one particle's normal.
                before=SampleParticleCandidates(origin+slope*start,ids,count,overflow).Distance;
                after=SampleParticleCandidates(origin+slope*finish,ids,count,overflow).Distance;
                x=SampleParticleCandidates(world+dx,ids,count,overflow).Distance;
                y=SampleParticleCandidates(world+dy,ids,count,overflow).Distance;
            }
            occupancy=VolumeOccupancy(s.Distance,float3(abs(x-s.Distance),abs(y-s.Distance),abs(after-before)));
        }
        if(occupancy<=0||s.Index==0xffffffff)continue;
        Material material=EvaluateVolume(world,world-VolumeParticleGroupCenter,uv,s.Distance,s.Index);
        float extinction;float3 scattering,emitted;float4 chromatic;GetVolumeTransport(material,scattering,emitted,extinction,chromatic);
        // Blend every contributing material, including overflow candidates.
        // Nearest-two selection creates ownership seams at three-way overlaps.
#if !MATERIAL_VOLUME_INSTANCE_INVARIANT
        if(VolumeParticleBlendRadius>0 && s.Other!=0xffffffff && s.Second-s.Nearest<VolumeParticleBlendRadius)
            BlendVolumeTransport(world,uv,s,ids,count,overflow,scattering,emitted,extinction,chromatic);
#endif
        float weight=occupancy*(finish-start)/(farDepth-nearDepth);
        coefficients+=float4(scattering,max(extinction-Luminance(scattering),0))*weight;
        emission+=float4(emitted,0)*weight;chromaticOutput+=chromatic*weight;
    }
}
#endif

void MarchMaterialVolume(MaterialVolumePixel pixel, out float4 coefficients, out float4 emission,out float4 chromaticOutput)
{
#if defined(_PS_MaterialVolumeParticle)
    if(VolumeFieldType==4){MarchParticleBounds(pixel,coefficients,emission,chromaticOutput);return;}
#endif
    coefficients = 0;
    emission = 0;
    chromaticOutput=0;
    float2 uv = (floor(pixel.Position.xy)+0.5)/VolumeGridSize.xy * VolumeViewUV.xy + VolumeViewUV.zw;
    float nearDepth = GetDepthFromSlice(VolumeSliceParameters,pixel.Slice);
    float farDepth = GetDepthFromSlice(VolumeSliceParameters,pixel.Slice+1);
    float3 origin, slope, ox, sx, oy, sy;
    VolumeRay(uv,origin,slope);
    VolumeRay(uv+float2(VolumeViewUV.x/VolumeGridSize.x,0),ox,sx);
    VolumeRay(uv+float2(0,VolumeViewUV.y/VolumeGridSize.y),oy,sy);
    if(VolumeFieldType==5)
    {
        // World volumes occupy each visible cell. Integrate procedural density
        // inside that cell instead of stretching it over camera-dependent bounds.
        float cellDepth=max(farDepth-nearDepth,1e-6);
        nearDepth=max(nearDepth,VolumeFieldAdd.y);farDepth=min(farDepth,VolumeFieldAdd.z);
        if(farDepth<=nearDepth)return;
        float cellWeight=(farDepth-nearDepth)/cellDepth;
        uint count=clamp((VolumeSamples+(uint)VolumeGridSize.z-1)/(uint)VolumeGridSize.z,1u,32u);
        [loop] for(uint i=0;i<count;i++)
        {
            float depth=lerp(nearDepth,farDepth,(i+.5)/count);
            float3 world=origin+slope*depth;
            float3 local=mul(float4(world,1),VolumeWorldToLocal).xyz;
            Material material=EvaluateVolume(world,local,uv,-1e10,0);
            float extinction;float3 scattering,emitted;float4 chromatic;
            GetVolumeTransport(material,scattering,emitted,extinction,chromatic);
            coefficients+=float4(scattering,max(extinction-Luminance(scattering),0))*(cellWeight/count);
            emission+=float4(emitted,0)*(cellWeight/count);chromaticOutput+=chromatic*(cellWeight/count);
        }
        return;
    }
    float3 localOrigin = mul(float4(origin,1),VolumeWorldToLocal).xyz;
    float3 localSlope = mul(float4(slope,0),VolumeWorldToLocal).xyz;
    float3 dxOrigin = mul(float4(ox-origin,0),VolumeWorldToLocal).xyz;
    float3 dxSlope = mul(float4(sx-slope,0),VolumeWorldToLocal).xyz;
    float3 dyOrigin = mul(float4(oy-origin,0),VolumeWorldToLocal).xyz;
    float3 dySlope = mul(float4(sy-slope,0),VolumeWorldToLocal).xyz;
    float limit = GetDepthFromSlice(VolumeSliceParameters,VolumeLastSlice+1);
    float3 padding = 0.5*(abs(dxOrigin+dxSlope*limit)+abs(dyOrigin+dySlope*limit));
    float entry = max(GetDepthFromSlice(VolumeSliceParameters,0),0);
    float exit = limit;
    if (!VolumeInterval(localOrigin,localSlope,padding,entry,exit)) discard;
    float begin = max(entry,nearDepth);
    float end = min(exit,farDepth);
    if (end <= begin) discard;

    // One sampling lattice across the entire AABB, shared by all its grid
    // layers. SDF distance skips empty intervals; samples integrate only the
    // portion of each interval that belongs to this layer.
    uint count = max(VolumeSamples,1);
    float step = max((exit-entry)/count,0.00001);
    uint first = min((uint)max(floor((begin-entry)/step),0),count-1);
    float localSpeed = max(length(localSlope),0.000001);
    [loop] for (uint index = first; index < count; index++)
    {
        float start = entry+index*step;
        if (start >= end) break;
        float finish = min(start+step,exit);
        float segment = max(min(finish,end)-max(start,begin),0);
        float depth = (start+finish)*0.5;
        float3 samplePosition = localOrigin+localSlope*depth;
        float3 dx = dxOrigin+dxSlope*depth;
        float3 dy = dyOrigin+dySlope*depth;
        float distance = VolumeDistance(samplePosition);
        float footprint = 0.5*(length(dx)+length(dy));
        if (distance > footprint+localSpeed*step)
        {
            uint skip = (uint)max(floor((distance-footprint)*0.8/(localSpeed*step))-1,0);
            index += min(skip,count-1-index);
            continue;
        }
        // SDF entry/exit across this interval contributes fractional path
        // length, rather than accepting or rejecting its midpoint wholesale.
        float before = VolumeDistance(localOrigin+localSlope*start);
        float after = VolumeDistance(localOrigin+localSlope*finish);
        float occupancy = FilteredVolumeOccupancy(samplePosition,dx,dy,distance,abs(after-before));
        if (occupancy <= 0) continue;
        Material material = EvaluateVolume(origin+slope*depth,samplePosition,uv,distance,VolumeParticleIndex);
        float extinction;float3 scattering,emitted;float4 chromatic;GetVolumeTransport(material,scattering,emitted,extinction,chromatic);
        float weight = occupancy*segment/(farDepth-nearDepth);
        coefficients += float4(scattering,max(extinction-Luminance(scattering),0))*weight;
        emission += float4(emitted,0)*weight;chromaticOutput+=chromatic*weight;
    }
}

META_PS(true, FEATURE_LEVEL_SM5)
void PS_MaterialVolume(MaterialVolumePixel pixel, out float4 coefficients : SV_Target0, out float4 emission : SV_Target1,out float4 chromaticOutput : SV_Target2)
{
    MarchMaterialVolume(pixel, coefficients, emission,chromaticOutput);
}

META_PS(true, FEATURE_LEVEL_SM5)
void PS_MaterialVolumeParticle(MaterialVolumePixel pixel, out float4 coefficients : SV_Target0, out float4 emission : SV_Target1,out float4 chromaticOutput : SV_Target2)
{
    MarchMaterialVolume(pixel, coefficients, emission,chromaticOutput);
}
