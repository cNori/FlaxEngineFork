// Copyright (c) Wojciech Figat. All rights reserved.
#include "TextureTools.h"
#include "Engine/Content/Assets/Texture.h"
#include "Engine/Content/Content.h"
#include "Engine/Content/Assets/Model.h"
#include "Engine/Content/Assets/MaterialBase.h"
#include "Engine/Graphics/Textures/TextureData.h"
#include "Engine/Tools/TextureTool/TextureTool.h"
#include "Engine/Graphics/GPUContext.h"
#include "Engine/Graphics/GPUDevice.h"
#include "Engine/Graphics/GPUPipelineState.h"
#include "Engine/Graphics/Shaders/GPUShader.h"
#include "Engine/Graphics/Shaders/GPUVertexLayout.h"
#include "Engine/Graphics/RenderContext.h"
#include "Engine/Renderer/RenderList.h"
#include "Engine/Renderer/DrawCall.h"

bool TextureTools::ReadRGBA(Texture* texture, Array<byte>& pixels)
{
    pixels.Clear();
    if (!texture || texture->WaitForLoaded()) return true;
    TextureData data, converted;
    if (texture->GetTextureData(data) || data.Items.IsEmpty() || data.Depth != 1 || data.GetArraySize() != 1) return true;
    const TextureData* rgba = &data;
    if (data.Format != PixelFormat::R8G8B8A8_UNorm)
    {
        if (TextureTool::Convert(converted, data, PixelFormat::R8G8B8A8_UNorm)) return true;
        rgba = &converted;
    }
    auto* mip = rgba->GetData(0, 0);
    pixels.Resize(data.Width * data.Height * 4);
    for (int32 y = 0; y < data.Height; y++)
        Platform::MemoryCopy(pixels.Get() + y * data.Width * 4, mip->Data.Get() + y * mip->RowPitch, data.Width * 4);
    return false;
}

bool TextureTools::ReadBakeRGBA(GPUContext* gpu, GPUTexture* target, Array<byte>& pixels)
{
    pixels.Clear();
    if (!gpu || !target || target->Format() != PixelFormat::R8G8B8A8_UNorm) return true;
    auto* staging = target->ToStagingReadback();
    if (!staging) return true;
    gpu->CopyResource(staging, target);
    TextureMipData mip;
    const bool failed = staging->GetData(0, 0, mip);
    if (!failed)
    {
        pixels.Resize(target->Width() * target->Height() * 4);
        for (int32 y = 0; y < target->Height(); y++)
            Platform::MemoryCopy(pixels.Get() + y * target->Width() * 4, mip.Data.Get() + y * mip.RowPitch, target->Width() * 4);
    }
    staging->DeleteObject();
    return failed;
}

bool TextureTools::SaveRGBA(Texture* texture, const String& path, int32 width, int32 height, const Array<byte>& pixels)
{
    if (!texture || width < 1 || height < 1 || width > 8192 || height > 8192 || pixels.Count() != width * height * 4) return true;
    TextureBase::InitData data;
    data.Format = PixelFormat::R8G8B8A8_UNorm;
    data.Width = width;
    data.Height = height;
    data.ArraySize = 1;
    data.Mips.Resize(1);
    auto& mip = data.Mips[0];
    mip.RowPitch = width * 4;
    mip.SlicePitch = width * height * 4;
    mip.Data.Copy(pixels.Get(), pixels.Count());
    const int32 count = Math::FloorToInt(Math::Log2((float)Math::Max(width, height))) + 1;
    data.Mips.Resize(count);
    for (int32 i = 1; i < count; i++)
        if (data.GenerateMip(i, true)) return true;
    auto* editable = Content::CreateVirtualAsset<Texture>();
    const bool failed = editable->Init(MoveTemp(data)) || editable->Save(path);
    editable->DeleteObject();
    if (!failed && !texture->IsVirtual()) texture->Reload();
    return failed;
}

bool TextureTools::Bake(GPUContext* gpu, GPUTexture* target, MaterialBase* material, Model* model, const Transform& transform, int32 uvChannel, int32 materialSlot)
{
    if (!gpu || !target || !target->IsAllocated() || !material || !material->IsReady() || !material->IsSurface() || uvChannel < -1 || uvChannel > 3 || (uvChannel >= 0 && (!model || !model->IsLoaded() || !model->CanBeRendered()))) return true;
    if (uvChannel >= 0)
        for (auto& mesh : model->LODs[0].Meshes)
            if ((materialSlot < 0 || mesh.GetMaterialSlotIndex() == materialSlot) && mesh.GetVertexLayout()->FindElement((VertexElement::Types)((int32)VertexElement::Types::TexCoord0 + uvChannel)).Format == PixelFormat::Unknown) return true;
    const bool wireframeNode=EnumHasAnyFlags(material->GetInfo().FeaturesFlags,MaterialFeaturesFlags::WireframeNode);
    if(wireframeNode&&uvChannel<0)return true;
    auto* shader = material->GetShader();
    auto* vs = shader->GetVS(uvChannel < 0 ? "VS_TextureBakeFlat" : "VS_TextureBake");
    auto* ps = shader->GetPS("PS_TextureBake");
    if (!vs || !ps) return true;
    auto* state = GPUDevice::Instance->CreatePipelineState();
    auto desc = GPUPipelineState::Description::Default;
    desc.VS = vs;
    desc.PS = ps;
    if(wireframeNode)desc.GS=shader->GetGS("GS_MaterialWireframe");
    desc.DepthEnable = false;
    desc.DepthWriteEnable = false;
    desc.CullMode = CullMode::TwoSided;
    if (state->Init(desc)) { state->DeleteObject(); return true; }
    RenderContext context;
    context.List = RenderList::GetFromPool();
    context.View.Pass = DrawPass::GBuffer;
    context.View.SetUp(Matrix::Identity, Matrix::Identity);
    context.View.ViewInfo.W = (float)Math::Max(uvChannel, 0);
    context.View.ScreenSize = Float4((float)target->Width(), (float)target->Height(), 1.f / target->Width(), 1.f / target->Height());
    DrawCall draw = {};
    draw.Material = material;
    transform.GetWorld(draw.World);
    draw.Surface.PrevWorld = draw.World;
    draw.Surface.GeometrySize = model ? (Float3)model->GetBox().GetSize() : Float3::One;
    draw.ObjectPosition = transform.Translation;
    draw.ObjectRadius = 1;
    IMaterial::BindParameters bind(gpu, context, draw);
    bind.BindViewData();
    bind.BindDrawData();
    material->Bind(bind);
    gpu->ResetRenderTarget();
    gpu->SetRenderTarget(nullptr, target->View());
    gpu->Clear(target->View(), Color::Transparent);
    gpu->SetViewportAndScissors((float)target->Width(), (float)target->Height());
    gpu->SetState(state);
    if (uvChannel < 0)
        gpu->DrawInstanced(3, 1);
    else
        for (auto& mesh : model->LODs[0].Meshes)
        {
            if (materialSlot >= 0 && mesh.GetMaterialSlotIndex() != materialSlot) continue;
            GPUBuffer* buffers[] = {mesh.GetVertexBuffer(0), mesh.GetVertexBuffer(1), mesh.GetVertexBuffer(2)};
            gpu->BindVB(Span<GPUBuffer*>(buffers, 3), nullptr, mesh.GetVertexLayout());
            gpu->BindIB(mesh.GetIndexBuffer());
            gpu->DrawIndexedInstanced(mesh.GetTriangleCount() * 3, 1);
        }
    gpu->ResetRenderTarget();
    gpu->ResetSR();
    RenderList::ReturnToPool(context.List);
    state->DeleteObject();
    return false;
}
