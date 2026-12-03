// Copyright (c) Wojciech Figat. All rights reserved.
#include "../TextureCompositeStage.h"
#include "../../RenderPipeline.h"
#include "Engine/Graphics/GPUContext.h"
#include "Engine/Graphics/GPUBuffer.h"
#include "Engine/Graphics/GPUDevice.h"
#include "Engine/Graphics/GPUPipelineState.h"
#include "Engine/Graphics/RenderTargetPool.h"
#include "Engine/Graphics/Shaders/GPUShader.h"
#include "Engine/Graphics/Shaders/GPUConstantBuffer.h"
#include "Engine/Graphics/Textures/GPUTexture.h"
#include "Engine/Serialization/JsonTools.h"
#include <cmath>

TextureCompositeStage::TextureCompositeStage(const SpawnParams& params) : RenderPipelineStage(params) {}
TextureCompositeStage::~TextureCompositeStage()
{
    SAFE_DELETE_GPU_RESOURCE(CopyState);
    SAFE_DELETE_GPU_RESOURCE(BlendState);
    SAFE_DELETE_GPU_RESOURCE(ArrayBlendState);
    for (auto& view : Views)
        if (view.Color)
            RenderTargetPool::Release(view.Color);
}
void TextureCompositeStage::Configure(const String& settings)
{
    if (settings.IsEmpty())
        return;
    JsonTools::Document document;
    document.Parse(StringAnsi(settings).Get());
    if (document.HasParseError() || !document.IsObject())
        return;
    OverlayX = JsonTools::GetFloat(document, "OverlayX", OverlayX);
    OverlayY = JsonTools::GetFloat(document, "OverlayY", OverlayY);
    OverlayWidth = JsonTools::GetFloat(document, "OverlayWidth", OverlayWidth);
    OverlayHeight = JsonTools::GetFloat(document, "OverlayHeight", OverlayHeight);
    Opacity = JsonTools::GetFloat(document, "Opacity", Opacity);
    PreserveAspect = JsonTools::GetBool(document, "PreserveAspect", PreserveAspect);
    PointSampling = JsonTools::GetBool(document, "PointSampling", PointSampling);
    OverlaySlice = JsonTools::GetInt(document, "OverlaySlice", OverlaySlice);
}
void TextureCompositeStage::Init()
{
    AddInput(TEXT("Overlay X"),RenderGraphResourceType::Float,TEXT("Composite.OverlayX"));
    AddInput(TEXT("Overlay Y"),RenderGraphResourceType::Float,TEXT("Composite.OverlayY"));
    AddInput(TEXT("Overlay Width"),RenderGraphResourceType::Float,TEXT("Composite.OverlayWidth"));
    AddInput(TEXT("Overlay Height"),RenderGraphResourceType::Float,TEXT("Composite.OverlayHeight"));
    AddInput(TEXT("Opacity"),RenderGraphResourceType::Float,TEXT("Composite.Opacity"));
    AddInput(TEXT("Opaque Overlay"),RenderGraphResourceType::Boolean,TEXT("Composite.OpaqueOverlay"));

    AddInput(TEXT("Background"), RenderGraphResourceType::RenderTarget, TEXT("Lighting.Color"));
    AddInput(TEXT("Overlay"), RenderGraphResourceType::RenderTarget, TEXT("Shadows.Atlas"));
    AddInput(TEXT("Overlay Mask"), RenderGraphResourceType::Buffer, TEXT("Shadows.AllocationMask"));
    AddOutput(TEXT("Color"), RenderGraphResourceType::RenderTarget, TEXT("Composite.Color"));
}
void TextureCompositeStage::OnBeginFrame(RenderPipeline* pipeline)
{
    for (auto& view : Views)
    {
        view.Valid = false;
        view.Output = nullptr;
    }
}
StageResult TextureCompositeStage::Render(RenderPipeline* pipeline)
{
    if (!pipeline || !GPUDevice::Instance)
        return StageResult::Failed;
    const float overlayX=(float)GetInputValue(pipeline,TEXT("Overlay X"),Variant(OverlayX));
    const float overlayY=(float)GetInputValue(pipeline,TEXT("Overlay Y"),Variant(OverlayY));
    const float overlayWidth=(float)GetInputValue(pipeline,TEXT("Overlay Width"),Variant(OverlayWidth));
    const float overlayHeight=(float)GetInputValue(pipeline,TEXT("Overlay Height"),Variant(OverlayHeight));
    const float opacity=(float)GetInputValue(pipeline,TEXT("Opacity"),Variant(Opacity));
    auto* background = dynamic_cast<GPUTexture*>(GetInputResource(pipeline, TEXT("Background")));
    auto* overlay = dynamic_cast<GPUTexture*>(GetInputResource(pipeline, TEXT("Overlay")));
    auto* mask = dynamic_cast<GPUBuffer*>(GetInputResource(pipeline, TEXT("Overlay Mask")));
    const auto valid = [](GPUTexture* texture) {
        return texture && texture->IsAllocated() && texture->Depth() == 1 && texture->ArraySize() >= 1 &&
               EnumHasAnyFlags(texture->Flags(), GPUTextureFlags::ShaderResource);
    };
    const int32 index = pipeline->ActiveViewpointIndex;
    if (index < 0)
        return StageResult::Failed;
    if (index >= Views.Count())
        Views.Resize(index + 1);
    auto& view = Views[index];
    view.Valid = false;
    view.Output = nullptr;
    // A removed/inactive path has no image. Preserve the other path verbatim, including depth/array resources.
    if (!background || !overlay)
    {
        auto* remaining = background ? background : overlay;
        if (!remaining)
            return StageResult::Skipped;
        if (!valid(remaining))
            return StageResult::Failed;
        view.Output = remaining;
        view.Valid = true;
        return StageResult::Completed;
    }
    if (!valid(background) || background->ArraySize() != 1 || (overlay && !valid(overlay)) || !std::isfinite(overlayX) ||
        !std::isfinite(overlayY) || !std::isfinite(overlayWidth) || !std::isfinite(overlayHeight) || !std::isfinite(opacity) ||
        overlayWidth < 0 || overlayHeight < 0)
        return StageResult::Failed;
    auto* shader = GPUDevice::Instance->QuadShader;
    if (!shader || !shader->GetPS("PS_TextureComposite") || !shader->GetPS("PS_TextureCompositeArray"))
        return StageResult::Failed;
    if (!CopyState)
        CopyState = GPUDevice::Instance->CreatePipelineState();
    if (!BlendState)
        BlendState = GPUDevice::Instance->CreatePipelineState();
    if (!ArrayBlendState)
        ArrayBlendState = GPUDevice::Instance->CreatePipelineState();
    if (!CopyState->IsValid() || !BlendState->IsValid() || !ArrayBlendState->IsValid())
    {
        auto description = GPUPipelineState::Description::DefaultFullscreenTriangle;
        description.PS = shader->GetPS("PS_TextureComposite");
        if (!CopyState->IsValid() && CopyState->Init(description))
            return StageResult::Failed;
        description.BlendMode = BlendingMode::AlphaBlend;
        if (!BlendState->IsValid() && BlendState->Init(description))
            return StageResult::Failed;
        description.PS = shader->GetPS("PS_TextureCompositeArray");
        if (!ArrayBlendState->IsValid() && ArrayBlendState->Init(description))
            return StageResult::Failed;
    }
    auto* cb = shader->GetCB(0);
    auto* rectCB = shader->GetCB(2);
    auto* arrayCB = shader->GetCB(3);
    if (!cb || cb->GetSize() != sizeof(Float4) || !rectCB || rectCB->GetSize() != sizeof(Float4) || !arrayCB ||
        arrayCB->GetSize() != sizeof(Float4) * 2)
        return StageResult::Failed;
    if (!view.Color || view.Color->Width() != background->Width() || view.Color->Height() != background->Height())
    {
        if (view.Color)
            RenderTargetPool::Release(view.Color);
        view.Color =
            RenderTargetPool::Get(GPUTextureDescription::New2D(background->Width(), background->Height(), PixelFormat::R16G16B16A16_Float));
    }
    if (!view.Color || !view.Color->IsAllocated())
        return StageResult::Failed;
    auto* context = GPUDevice::Instance->GetMainContext();
    const float width = (float)background->Width(), height = (float)background->Height();
    const auto draw = [&](GPUTexture* texture, GPUPipelineState* state, const Viewport& viewport, float opacity, bool opaque, bool point) {
        const float left = Math::Max(viewport.X, 0.0f), top = Math::Max(viewport.Y, 0.0f);
        const float right = Math::Min(viewport.X + viewport.Width, width), bottom = Math::Min(viewport.Y + viewport.Height, height);
        if (left >= right || top >= bottom)
            return;
        // Clip with scissors and remap UVs rather than issuing invalid oversized/negative GPU viewports.
        context->SetScissor(
            Rectangle(Math::Floor(left), Math::Floor(top), Math::Ceil(right) - Math::Floor(left), Math::Ceil(bottom) - Math::Floor(top)));
        const Float4 rect(viewport.X / width, viewport.Y / height, viewport.Width / width, viewport.Height / height);
        context->UpdateCB(rectCB, &rect);
        context->BindCB(2, rectCB);
        const Float4 data(opacity, texture->IsDepthStencil() ? 1.0f : 0.0f, point ? 1.0f : 0.0f, opaque ? 1.0f : 0.0f);
        context->UpdateCB(cb, &data);
        context->BindCB(0, cb);
        if (texture->ArraySize() > 1)
        {
            const Float4 info[2] = {Float4((float)OverlaySlice, mask && mask->IsAllocated() ? 1.0f : 0.0f, 0, 0), Float4::Zero};
            context->UpdateCB(arrayCB, info);
            context->BindCB(3, arrayCB);
            context->BindSR(0, texture->ViewArray());
            context->BindSR(1, mask ? mask->View() : nullptr);
        }
        else
            context->BindSR(0, texture);
        context->SetState(state);
        context->DrawFullscreenTriangle();
    };
    context->ResetRenderTarget();
    context->ResetSR();
    context->SetViewportAndScissors(Viewport(0, 0, width, height));
    context->SetRenderTarget(view.Color->View());
    draw(background, CopyState, Viewport(0, 0, width, height), 1, true, false);
    float w = Math::Min(overlayWidth, 16.0f) * width, h = Math::Min(overlayHeight, 16.0f) * height;
    float x = Math::Clamp(overlayX, -16.0f, 16.0f) * width, y = Math::Clamp(overlayY, -16.0f, 16.0f) * height;
    if (overlay && PreserveAspect && w > 0 && h > 0)
    {
        float sourceWidth = (float)overlay->Width(), sourceHeight = (float)overlay->Height();
        if (overlay->ArraySize() > 1 && OverlaySlice < 0)
        {
            const float columns = Math::Ceil(Math::Sqrt((float)overlay->ArraySize()));
            sourceWidth *= columns;
            sourceHeight *= Math::Ceil(overlay->ArraySize() / columns);
        }
        const float scale = Math::Min(w / sourceWidth, h / sourceHeight);
        const float fittedWidth = sourceWidth * scale, fittedHeight = sourceHeight * scale;
        x += (w - fittedWidth) * 0.5f;
        y += (h - fittedHeight) * 0.5f;
        w = fittedWidth;
        h = fittedHeight;
    }
    if (overlay && w > 0 && h > 0 && opacity > 0)
        draw(overlay, overlay->ArraySize() > 1 ? ArrayBlendState : BlendState, Viewport(x, y, w, h), Math::Saturate(opacity),
             (bool)GetInputValue(pipeline, TEXT("Opaque Overlay"), Variant(false)), PointSampling);
    context->ResetRenderTarget();
    context->ResetSR();
    view.Output = view.Color;
    view.Valid = true;
    return StageResult::Completed;
}
GPUResource* TextureCompositeStage::GetOutputGPUResource(const String& name, int32 viewpointIndex) const
{
    return name == TEXT("Color") && viewpointIndex >= 0 && viewpointIndex < Views.Count() && Views[viewpointIndex].Valid
               ? Views[viewpointIndex].Output
               : nullptr;
}
