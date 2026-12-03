// Copyright (c) Wojciech Figat. All rights reserved.
#include "../VolumeVisibilityQueries.h"
#include "../RenderPipelineViewpoint.h"
#include "Engine/Content/Content.h"
#include "Engine/Content/Assets/Shader.h"
#include "Engine/Graphics/GPUContext.h"
#include "Engine/Graphics/GPUDevice.h"
#include "Engine/Graphics/GPUPipelineState.h"
#include "Engine/Graphics/GPUPass.h"
#include "Engine/Graphics/Textures/GPUTexture.h"
#include "Engine/Graphics/Shaders/GPUShader.h"
#include "Engine/Graphics/Shaders/GPUVertexLayout.h"
#include "Engine/Renderer/Culling/OcclusionCullingTools.h"
VolumeVisibilityQueries::VolumeVisibilityQueries()
    : ShaderAsset(Content::LoadAsyncInternal<Shader>(TEXT("Shaders/Utils/Culling")))
    , Vertices(0, sizeof(Float3), TEXT("V2.VisibilityVolumes"), GPUVertexLayout::Get({{VertexElement::Types::Position, 0, 0, 0, PixelFormat::R32G32B32_Float}}))
{
#if COMPILE_WITH_DEV_ENV
    if (ShaderAsset) ShaderAsset->Reloading.Bind<VolumeVisibilityQueries, &VolumeVisibilityQueries::OnShaderReloading>(this);
#endif
}
VolumeVisibilityQueries::~VolumeVisibilityQueries()
{
    SAFE_DELETE_GPU_RESOURCE(Indices);
    SAFE_DELETE_GPU_RESOURCE(State);
#if COMPILE_WITH_DEV_ENV
    if (ShaderAsset) ShaderAsset->Reloading.Unbind<VolumeVisibilityQueries, &VolumeVisibilityQueries::OnShaderReloading>(this);
#endif
}
#if COMPILE_WITH_DEV_ENV
void VolumeVisibilityQueries::OnShaderReloading(Asset*) { SAFE_DELETE_GPU_RESOURCE(State); }
#endif
bool VolumeVisibilityQueries::Draw(GPUTexture* depth, const RenderPipelineViewpoint& view, const Array<BoundingBox>& boxes, Array<uint64>& queries)
{
    queries.Clear();
    if (!depth || !ShaderAsset || !ShaderAsset->IsLoaded() || !ShaderAsset->GPU) return false;
    auto* gpu = GPUDevice::Instance->GetMainContext();
    if (!gpu->SetDrawPredicate(0)) return false;
    auto*& state = State;
    if (!state)
    {
        auto desc = GPUPipelineState::Description::Default;
        desc.VS = ShaderAsset->GPU->GetVS("VS_HardwareOcclusionCulling");
        if (!desc.VS) return false;
        desc.DepthWriteEnable = false; desc.DepthEnable = true; desc.DepthClipEnable = false;
        desc.DepthFunc = ComparisonFunc::DefaultEqual; desc.StencilEnable = false; desc.CullMode = CullMode::TwoSided;
        desc.BlendMode.RenderTargetWriteMask = BlendingMode::ColorWrite::None;
        state = GPUDevice::Instance->CreatePipelineState();
        if (state->Init(desc)) { SAFE_DELETE_GPU_RESOURCE(state); return false; }
    }
    if (!Indices)
    {
        const uint16 indices[] = {0,2,3,0,3,1,4,5,7,4,7,6,0,1,5,0,5,4,2,6,7,2,7,3,0,4,6,0,6,2,1,3,7,1,7,5};
        Indices = GPUDevice::Instance->CreateBuffer(TEXT("V2.VisibilityVolumeIndices"));
        if (Indices->Init(GPUBufferDescription::Index(sizeof(uint16), ARRAY_COUNT(indices), indices))) { SAFE_DELETE_GPU_RESOURCE(Indices); return false; }
    }
    Vertices.Clear();
    for (const auto& box : boxes)
        for (int32 corner = 0; corner < 8; corner++)
            Vertices.Write(Float3(corner & 1 ? box.Maximum.X : box.Minimum.X, corner & 2 ? box.Maximum.Y : box.Minimum.Y, corner & 4 ? box.Maximum.Z : box.Minimum.Z));
    gpu->ResetRenderTarget(); gpu->ResetSR(); gpu->ResetUA();
    if (boxes.HasItems())
    {
        Vertices.Flush(gpu);
        auto* vb = Vertices.GetBuffer();
        gpu->BindIB(Indices); gpu->BindVB(Span<GPUBuffer*>(&vb, 1)); gpu->SetState(state);
        gpu->SetViewportAndScissors(view.Viewport);
        OcclusionCullingData data = {};
        Matrix::Transpose(view.View * view.Projection, data.ViewProjectionMatrix);
        auto* cb = ShaderAsset->GPU->GetCB(0);
        GPUDrawPass pass(gpu, depth->View(), Span<GPUTextureView*>());
        for (int32 i = 0; i < boxes.Count(); i++)
        {
            data.CullCount = i + 1;
            gpu->UpdateCB(cb, &data); gpu->BindCB(0, cb);
            const uint64 query = gpu->BeginQuery(GPUQueryType::BinaryOcclusion);
            queries.Add(query);
            gpu->DrawIndexedInstanced(36, 1, 0, i * 8, 0);
            gpu->EndQuery(query);
        }
    }
    gpu->ResetRenderTarget(); gpu->ResetSR(); gpu->ResetUA(); gpu->ResetCB();
    return true;
}
