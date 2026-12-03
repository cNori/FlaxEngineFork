// Copyright (c) Wojciech Figat. All rights reserved.
#include "../FlaxActorDataProxies.h"
#include "../RenderPipelineActorVisibility.h"
#include "../IRenderPipelineSkyDataProxy.h"
#include "Engine/Level/Actors/Sky.h"
#include "Engine/Level/Actors/Skybox.h"
#include "Engine/Graphics/RenderContext.h"
#include "Engine/Graphics/RenderTask.h"
#include "Engine/Renderer/RenderList.h"
#include <type_traits>
namespace
{
    template<class T> class SkyProxy final : public IRenderPipelineSkyDataProxy
    {
        ScriptingObjectReference<T> Source;
    public:
        explicit SkyProxy(T* actor) : Source(actor) {}
        bool IsVisible(const SceneRenderTask* task) const override
        {
            return IsRenderPipelineActorVisible(Source.Get(), task, false) && (!task || EnumHasAnyFlags(task->View.Flags, ViewFlags::Sky));
        }
        ISkyRenderer* PrepareSky(RenderContext& context) override
        {
            if (!IsVisible(context.Task)) return nullptr;
            RenderContextBatch batch(context); batch.EnableAsync = false;
            Source->Draw(batch); batch.FlushWaitLabels();
            return context.List->Sky == Source.Get() ? context.List->Sky : nullptr;
        }
        Guid GetSkyID() const override { return Source ? Source->GetID() : Guid::Empty; }
        bool UseFrustumBounds() const override { return std::is_same<T, Sky>::value; }
    };
}
IRenderPipelineDataProxy* CreateRenderPipelineSkyProxy(Sky* actor) { return New<SkyProxy<Sky>>(actor); }
IRenderPipelineDataProxy* CreateRenderPipelineSkyProxy(Skybox* actor) { return New<SkyProxy<Skybox>>(actor); }
