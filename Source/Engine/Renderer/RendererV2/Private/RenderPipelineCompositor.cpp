// Copyright (c) Wojciech Figat. All rights reserved.

#include "../RenderPipeline.h"
#include "../Stages/FilterStage.h"
#include "../Stages/ZSortingStage.h"
#include "Engine/Scripting/Scripting.h"

RenderPipelineCompositorGraph::RenderPipelineCompositorGraph() = default;

namespace
{
    const RenderStageResource* FindResource(const Array<RenderStageResource>& ports, const String& name)
    {
        for (const auto& port : ports)
            if (port.Name == name)
                return &port;
        return nullptr;
    }

    // Flatten editor routing controls once, before port validation and scheduling.
    // The saved graph retains them; the executable graph contains only stages.
    bool ResolveReroutes(const RenderPipelineCompositorGraph& graph, Array<RenderPipelineGraphLink>& links)
    {
        Array<uint32> routes;
        Dictionary<uint32, const RenderPipelineGraphLink*> inputs;
        for (const auto& route : graph.RerouteNodes)
        {
            if (route.Id <= 2 || route.Id == 0x7fffffff || routes.Contains(route.Id))
                return false;
            for (const auto& stage : graph.StageNodes)
                if (stage.Id == route.Id) return false;
            routes.Add(route.Id);
        }
        for (const auto& link : graph.Links)
        {
            if (routes.Contains(link.Source) && link.SourcePort != TEXT("Value")) return false;
            if (routes.Contains(link.Target))
            {
                if (link.TargetPort != TEXT("Value") || inputs.ContainsKey(link.Target)) return false;
                inputs.Add(link.Target, &link);
            }
        }
        // Reject cycles even when they do not feed a render stage.
        for (uint32 id : routes)
        {
            Array<uint32> visited;
            while (routes.Contains(id))
            {
                if (visited.Contains(id)) return false;
                visited.Add(id);
                const auto* input = inputs.TryGet(id);
                if (!input) break;
                id = (*input)->Source;
            }
        }
        links.Clear();
        links.EnsureCapacity(graph.Links.Count());
        for (const auto& link : graph.Links)
        {
            if (routes.Contains(link.Target)) continue;
            auto resolved = link;
            bool connected = true;
            while (routes.Contains(resolved.Source))
            {
                const auto* input = inputs.TryGet(resolved.Source);
                if (!input) { connected = false; break; }
                resolved.Source = (*input)->Source;
                resolved.SourcePort = (*input)->SourcePort;
            }
            // A loose routing wire is equivalent to an unconnected input.
            if (connected) links.Add(resolved);
        }
        return true;
    }

    void UpgradeMaterialShading(RenderPipelineCompositorGraph& graph)
    {
        // Closure shading needs shadows but shadow preparation can depend on the
        // opaque depth. Add a separate, depth-tested shading stage instead of
        // introducing a backwards dependency into GBufferStage.
        if(graph.MaterialNodeVersion<2)
        {
            Array<RenderPipelineGraphStage> stages=graph.StageNodes;
            uint32 next=3;for(const auto& stage:stages)next=Math::Max(next,stage.Id+1);
            for(const auto& stage:stages)
            {
                if(stage.TypeName!=TEXT("FlaxEngine.GBufferStage"))continue;
                const RenderPipelineGraphStage* lighting=nullptr;
                // Match each lighting branch to its own GBuffer, including reroutes
                // and stages which forward the GBuffer resource unchanged.
                Array<RenderPipelineGraphLink> resolved;
                if (!ResolveReroutes(graph, resolved)) return;
                const RenderPipelineGraphStage* onlyLighting = nullptr;
                int lightingCount = 0;
                for (const auto& candidate : stages)
                {
                    if (candidate.TypeName != TEXT("FlaxEngine.LightingStage")) continue;
                    onlyLighting = &candidate;
                    lightingCount++;
                    Array<uint32> pending, visited;
                    pending.Add(candidate.Id);
                    while (pending.HasItems())
                    {
                        auto id = pending.Pop();
                        if (visited.Contains(id)) continue;
                        visited.Add(id);
                        if (id == stage.Id) { lighting = &candidate; break; }
                        for (const auto& link : resolved)
                            if (link.Target == id && link.TargetPort == TEXT("GBuffer"))
                                pending.Add(link.Source);
                    }
                    if (lighting) break;
                }
                if (!lighting && lightingCount == 1) lighting = onlyLighting;
                if(!lighting)continue;
                RenderPipelineGraphStage shading;shading.Id=next++;shading.TypeName=TEXT("FlaxEngine.MaterialShadingStage");shading.Position=stage.Position+Float2(240,160);
                Array<RenderPipelineGraphLink> additions;
                for(const auto& link:graph.Links)
                {
                    if(link.Target==stage.Id&&link.TargetPort!=TEXT("Lights")&&link.TargetPort!=TEXT("Shadows")&&link.TargetPort!=TEXT("Color"))
                    {auto copy=link;copy.Target=shading.Id;additions.Add(copy);}
                    if(link.Target==lighting->Id&&(link.TargetPort==TEXT("Lights")||link.TargetPort==TEXT("Shadows")||link.TargetPort==TEXT("Color")||link.TargetPort==TEXT("Sky")||link.TargetPort==TEXT("Visibility")))
                    {auto copy=link;copy.Target=shading.Id;additions.Add(copy);}
                }
                bool probesConnected = false;
                for (const auto& reflections : stages)
                {
                    if (probesConnected || reflections.TypeName != TEXT("FlaxEngine.ReflectionsStage")) continue;
                    for (const auto& link : graph.Links)
                        if (link.Target == reflections.Id && link.TargetPort == TEXT("Probes"))
                        {
                            auto copy = link;
                            copy.Target = shading.Id;
                            additions.Add(copy);
                            probesConnected = true;
                            break;
                        }
                }
                // Preserve explicit first-pass inputs except the obsolete migrated shadow dependency.
                if(graph.MaterialNodeVersion==1)for(int i=graph.Links.Count()-1;i>=0;i--)if(graph.Links[i].Target==stage.Id&&(graph.Links[i].TargetPort==TEXT("Lights")||graph.Links[i].TargetPort==TEXT("Shadows")))graph.Links.RemoveAt(i);
                for(auto& link:graph.Links)if(link.Target==lighting->Id&&link.TargetPort==TEXT("Color")){link.Source=shading.Id;link.SourcePort=TEXT("Color");}
                graph.StageNodes.Add(shading);graph.Links.Add(additions);
            }
            graph.MaterialNodeVersion=2;
        }
    }

    bool Compatible(const RenderStageResource& output, const RenderStageResource& input)
    {
        return output.Type == input.Type && (output.TypeTag == input.TypeTag
            || (input.Type == RenderGraphResourceType::DataProxies && (input.TypeTag.IsEmpty() || output.TypeTag.IsEmpty())));
    }
}

void RenderPipeline::ReleaseCompositor(RenderPipelineCompositor& compositor)
{
    if (compositor.OwnsStages)
    {
        for (auto* stage : compositor.Stages)
        {
            for (const auto& output : stage->GetOutputs())
                SharedResources.Remove(output.SharedResourceName);
            stage->DeleteObjectNow();
        }
    }
    compositor.Stages.Clear();
    compositor.StageStates.Clear();
    compositor.Dependencies.Clear();
    compositor.OutputBinding.Clear();
    compositor.Valid = false;
    compositor.OwnsStages = false;
}

bool RenderPipeline::IsOutputAvailable(const RenderPipelineStage* stage) const
{
    for (const auto& compositor : Compositors)
    {
        for (int32 i = 0; i < compositor.Stages.Count(); i++)
        {
            if (compositor.Stages[i] == stage)
                return i >= compositor.StageStates.Count() || compositor.StageStates[i].Completed;
        }
    }
    return false;
}

bool RenderPipeline::CompileCompositors()
{
    GraphsDirty = false;
    for (auto& compositor : Compositors)
        ReleaseCompositor(compositor);
    if (Compositors.IsEmpty())
    {
        SelectedCompositorIndex = 0;
        return true;
    }
    SelectedCompositorIndex = Math::Clamp(SelectedCompositorIndex, 0, Compositors.Count() - 1);
    if (!CompileCompositor(SelectedCompositorIndex))
    {
        LOG(Error, "Cannot compile render compositor '{0}'.", Compositors[SelectedCompositorIndex].Graph.Name);
        return false;
    }
    return true;
}

bool RenderPipeline::CompileCompositor(int32 compositorIndex)
{
    auto& compositor = Compositors[compositorIndex];
    compositor.OwnsStages = true;
    auto& graph = compositor.Graph;
    UpgradeMaterialShading(graph);
    Array<RenderPipelineGraphLink> links;
    if (!ResolveReroutes(graph, links))
    {
        LOG(Error, "Invalid routing controls in compositor '{0}'.", graph.Name);
        return false;
    }
    const auto parameterPorts = GetParameterResourceTypes(compositorIndex);
    Array<String> parameterNames;
    for (const auto& parameter : graph.Parameters)
    {
        if (parameter.Name.IsEmpty() || parameterNames.Contains(parameter.Name) || parameterPorts.Count()!=graph.Parameters.Count())
        {
            LOG(Error,"Invalid or duplicate compositor parameter in '{0}'.",graph.Name);
            return false;
        }
        parameterNames.Add(parameter.Name);
    }
    Array<uint32> ids;
    for (const auto& node : graph.StageNodes)
    {
        if (node.Id <= 2 || node.Id == 0x7fffffff || ids.Contains(node.Id))
        {
            LOG(Error, "Duplicate or reserved render stage ID {0}.", node.Id);
            return false;
        }
        const auto type = Scripting::FindScriptingType(StringAnsi(node.TypeName));
        if (!type || !RenderPipelineStage::TypeInitializer.IsAssignableFrom(type))
        {
            LOG(Error, "Unknown render stage type '{0}'.", node.TypeName);
            return false;
        }
        auto* stage = dynamic_cast<RenderPipelineStage*>(Scripting::NewObject(type));
        if (!stage)
            return false;
        compositor.Stages.Add(stage);
        ids.Add(node.Id);
        stage->NameTag = node.TypeName;
        stage->Configure(node.Settings);
        stage->Init();
        if (auto* filter = dynamic_cast<FilterStage*>(stage))
            filter->TypeID = node.ProxyTypeID;
        if (auto* sort = dynamic_cast<ZSortingStage*>(stage))
            sort->BackToFront = node.SortBackToFront;
        // Every stage output has its own binding, including repeated stage types and compositors.
        for (auto& output : stage->Outputs)
            output.SharedResourceName = String::Format(TEXT("Compositor.{0}.{1}.{2}"), compositorIndex, node.Id, output.Name);
        for (auto& input : stage->Inputs)
            input.SharedResourceName.Clear();
    }
    compositor.StageStates.Resize(compositor.Stages.Count());
    for (int32 i = 0; i < ids.Count(); i++)
        compositor.StageStates[i].NodeID = ids[i];
    const auto world = GetResourceTypes();
    const auto editorWorld = GetEditorResourceTypes();
    const auto parameters = GetParameterResourceTypes(compositorIndex);
    for (const auto& link : links)
    {
        const int32 sourceIndex = ids.Find(link.Source);
        const int32 targetIndex = ids.Find(link.Target);
        const auto* source = link.Source == 0x7fffffff ? FindResource(parameters, link.SourcePort)
            : link.Source == 0 ? FindResource(editorWorld, link.SourcePort)
            : link.Source == 1 ? FindResource(world, link.SourcePort)
            : sourceIndex >= 0 ? FindResource(compositor.Stages[sourceIndex]->Outputs, link.SourcePort) : nullptr;
        if (!source)
        {
            LOG(Error, "Missing source port '{0}' on node {1}.", link.SourcePort, link.Source);
            return false;
        }
        if (link.Target == 2)
        {
            if (compositor.OutputBinding.HasChars() || static_cast<uint32>(source->Type) > static_cast<uint32>(RenderGraphResourceType::Buffer))
                return false;
            compositor.OutputBinding = source->SharedResourceName;
            continue;
        }
        if (targetIndex < 0 || sourceIndex == targetIndex)
            return false;
        auto* target = const_cast<RenderStageResource*>(FindResource(compositor.Stages[targetIndex]->Inputs, link.TargetPort));
        if (!target || !Compatible(*source, *target) || target->SharedResourceName.HasChars())
        {
            LOG(Error, "Invalid or duplicate input '{0}' on node {1}.", link.TargetPort, link.Target);
            return false;
        }
        target->SharedResourceName = source->SharedResourceName;
        // The actual producer's tag follows the collection through generic filter/combine ports.
        if (target->Type == RenderGraphResourceType::DataProxies && source->TypeTag.HasChars())
            target->TypeTag = source->TypeTag;
        if (sourceIndex >= 0)
        {
            auto& edge = compositor.Dependencies.AddOne();
            edge.Source = sourceIndex;
            edge.Target = targetIndex;
            edge.Optional = compositor.Stages[targetIndex]->IsInputOptional(link.TargetPort);
        }
        else if (link.Source <= 1 && !compositor.Stages[targetIndex]->IsInputOptional(link.TargetPort))
            compositor.StageStates[targetIndex].Sources |= link.Source == 0 ? 2 : 1;
    }
    if (graph.OutputResource.HasChars() && compositor.OutputBinding.IsEmpty())
    {
        const auto* legacy = FindResource(world, graph.OutputResource);
        if (!legacy || static_cast<uint32>(legacy->Type) > static_cast<uint32>(RenderGraphResourceType::Buffer))
            return false;
        compositor.OutputBinding = legacy->SharedResourceName;
    }
    // Stable topological ordering. Node positions and their saved array order do not control execution.
    Array<int32> order;
    Array<int32> remap;
    remap.Resize(ids.Count());
    while (order.Count() < ids.Count())
    {
        const int32 before = order.Count();
        for (int32 i = 0; i < ids.Count(); i++)
        {
            if (order.Contains(i))
                continue;
            bool ready = true;
            for (const auto& edge : compositor.Dependencies)
                if (edge.Target == i && !order.Contains(edge.Source))
                    ready = false;
            if (ready)
            {
                remap[i] = order.Count();
                order.Add(i);
            }
        }
        if (order.Count() == before)
        {
            LOG(Error, "Cycle in render compositor '{0}'.", graph.Name);
            return false;
        }
    }
    const auto unsorted = compositor.Stages;
    const auto unsortedStates = compositor.StageStates;
    for (int32 i = 0; i < order.Count(); i++)
    {
        compositor.Stages[i] = unsorted[order[i]];
        compositor.StageStates[i] = unsortedStates[order[i]];
    }
    for (auto& edge : compositor.Dependencies)
    {
        edge.Source = remap[edge.Source];
        edge.Target = remap[edge.Target];
    }
    for (int32 i = 0; i < compositor.Stages.Count(); i++)
    {
        auto* stage = compositor.Stages[i];
        auto& state = compositor.StageStates[i];
        for (const auto& edge : compositor.Dependencies)
            if (edge.Target == i && !edge.Optional)
                state.Sources |= compositor.StageStates[edge.Source].Sources;
        for (const auto& input : stage->Inputs)
            if (input.Type == RenderGraphResourceType::Viewpoint)
                state.PerView = true;
        for (const auto& edge : compositor.Dependencies)
            if (edge.Target == i && (compositor.StageStates[edge.Source].PerView
                || compositor.Stages[edge.Source]->GetViewpointCount() >= 0))
                state.PerView = true;
        if (state.PerView && stage->GetViewpointCount() >= 0)
        {
            LOG(Error, "View dispatcher '{0}' depends on per-view work.", stage->GetNameTag());
            return false;
        }
    }
    compositor.Valid = true;
    return true;
}

#if USE_EDITOR
bool RenderPipeline::StripEditorWorld(RenderPipelineCompositorGraph& graph)
{
    UpgradeMaterialShading(graph);
    Array<RenderPipelineGraphLink> links;
    if (!ResolveReroutes(graph, links)) return false;
    graph.Links = MoveTemp(links);
    graph.RerouteNodes.Clear();
    // Query input contracts without initializing GPU state or touching the live pipeline.
    Dictionary<uint32, RenderPipelineStage*> stages;
    Array<uint32> removed;
    removed.Add(0); // EditorWorld source
    bool valid = true;
    for (const auto& node : graph.StageNodes)
    {
        const auto type = Scripting::FindScriptingType(StringAnsi(node.TypeName));
        auto* stage = type && RenderPipelineStage::TypeInitializer.IsAssignableFrom(type)
            ? dynamic_cast<RenderPipelineStage*>(Scripting::NewObject(type)) : nullptr;
        if (!stage || stages.ContainsKey(node.Id))
        {
            if (stage) stage->DeleteObjectNow();
            valid = false;
            break;
        }
        stages.Add(node.Id, stage);
    }
    bool changed;
    do
    {
        changed = false;
        for (const auto& link : graph.Links)
        {
            auto* target = stages.TryGet(link.Target);
            if (removed.Contains(link.Source) && !removed.Contains(link.Target) && target && !(*target)->IsInputOptional(link.TargetPort))
            {
                removed.Add(link.Target);
                changed = true;
            }
        }
    } while (changed);
    for (const auto& entry : stages)
        entry.Value->DeleteObjectNow();
    if (!valid)
        return false;
    for (int32 i = graph.StageNodes.Count() - 1; i >= 0; i--)
        if (removed.Contains(graph.StageNodes[i].Id))
            graph.StageNodes.RemoveAt(i);
    for (int32 i = graph.Links.Count() - 1; i >= 0; i--)
        if (removed.Contains(graph.Links[i].Source) || removed.Contains(graph.Links[i].Target))
            graph.Links.RemoveAt(i);
    graph.EditorWorldPosition = Float2::Zero;
    return true;
}
bool RenderPipeline::GetCookedCompositorGraphs(Array<RenderPipelineCompositorGraph>& graphs) const
{
    graphs=GetCompositorGraphs();
    for (int32 i=graphs.Count()-1;i>=0;i--)
        if (graphs[i].Name==EditorCompositor && EditorCompositor!=GameCompositor)
            graphs.RemoveAt(i);
    for (auto& graph : graphs)
        if (!StripEditorWorld(graph)) return false;
    return true;
}
#endif
