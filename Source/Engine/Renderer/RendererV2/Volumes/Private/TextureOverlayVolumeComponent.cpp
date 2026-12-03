// Copyright (c) Wojciech Figat. All rights reserved.

#include "../TextureOverlayVolumeComponent.h"
#include "Engine/Content/Assets/Texture.h"
#include "Engine/Graphics/GPUContext.h"
#include "Engine/Graphics/GPUDevice.h"
#include "Engine/Graphics/GPUPipelineState.h"
#include "Engine/Graphics/Shaders/GPUShader.h"
#include "Engine/Graphics/Shaders/GPUConstantBuffer.h"
#include "Engine/Graphics/Textures/GPUTexture.h"
#include <cmath>

TextureOverlayVolumeComponent::TextureOverlayVolumeComponent(const SpawnParams& params)
    : VolumeComponent(params)
{
}

TextureOverlayVolumeComponent::~TextureOverlayVolumeComponent()
{
    SAFE_DELETE_GPU_RESOURCE(State);
}

void TextureOverlayVolumeComponent::Reset(const PostProcessSettings&)
{
    Settings = TextureOverlaySettings();
    Settings.Opacity = 0;
}

void TextureOverlayVolumeComponent::Override(VolumeComponent* other, float weight)
{
    auto* source = dynamic_cast<TextureOverlayVolumeComponent*>(other);
    if (!source)
        return;
    if (EnumHasAnyFlags(source->Settings.OverrideFlags, TextureOverlaySettingsOverride::Texture))
        Settings.Texture = source->Settings.Texture;
    if (EnumHasAnyFlags(source->Settings.OverrideFlags, TextureOverlaySettingsOverride::Opacity))
        Settings.Opacity = Math::Lerp(Settings.Opacity, source->Settings.Opacity, weight);
    if (EnumHasAnyFlags(source->Settings.OverrideFlags, TextureOverlaySettingsOverride::Rectangle))
        Settings.Rectangle = Float4::Lerp(Settings.Rectangle, source->Settings.Rectangle, weight);
}

void TextureOverlayVolumeComponent::Render(GPUContext* gpu, RenderContext&, GPUTexture* input, GPUTexture* output)
{
    gpu->ResetRenderTarget();
    gpu->ResetSR();
    gpu->ResetUA();
    gpu->SetViewportAndScissors((float)output->Width(), (float)output->Height());
    gpu->Draw(output, input);

    auto* source = Settings.Texture.Get();
    auto* texture = source && source->IsLoaded() ? source->GetTexture() : nullptr;
    const auto rect = Settings.Rectangle;
    for (float value : rect.Raw)
        if (!std::isfinite(value))
            return;
    if (!texture || !texture->IsAllocated() || rect.Z <= 0 || rect.W <= 0)
        return;

    auto* shader = GPUDevice::Instance->QuadShader;
    if (!State)
        State = GPUDevice::Instance->CreatePipelineState();
    if (!State->IsValid())
    {
        auto description = GPUPipelineState::Description::DefaultFullscreenTriangle;
        description.BlendMode = BlendingMode::AlphaBlend;
        description.PS = shader->GetPS("PS_TextureComposite");
        if (!description.PS || State->Init(description))
            return;
    }
    const Float4 color(Math::Saturate(Settings.Opacity), 0, 0, 0);
    gpu->ResetRenderTarget();
    gpu->ResetSR();
    gpu->SetViewportAndScissors((float)output->Width(), (float)output->Height());
    gpu->SetRenderTarget(output->View());
    gpu->UpdateCB(shader->GetCB(0), &color);
    gpu->BindCB(0, shader->GetCB(0));
    gpu->UpdateCB(shader->GetCB(2), &rect);
    gpu->BindCB(2, shader->GetCB(2));
    gpu->BindSR(0, texture);
    gpu->SetState(State);
    gpu->DrawFullscreenTriangle();
    gpu->ResetRenderTarget();
    gpu->ResetSR();
}
