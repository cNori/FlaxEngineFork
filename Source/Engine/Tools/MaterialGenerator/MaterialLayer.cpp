// Copyright (c) Wojciech Figat. All rights reserved.

#if COMPILE_WITH_MATERIAL_GRAPH

#include "MaterialLayer.h"
#include "MaterialGenerator.h"

MaterialLayer::MaterialLayer(const Guid& id)
    : ID(id)
    , Root(nullptr)
    , FeaturesFlags(MaterialFeaturesFlags::None)
    , UsageFlags(MaterialUsageFlags::None)
    , Domain(MaterialDomain::Surface)
    , BlendMode(MaterialBlendMode::Opaque)
    , ShadingModel(MaterialShadingModel::Lit)
    , MaskThreshold(0.3f)
    , OpacityThreshold(0.12f)
{
    ASSERT(ID.IsValid());
}

void MaterialLayer::ClearCache()
{
    for (int32 i = 0; i < Graph.Nodes.Count(); i++)
    {
        auto& node = Graph.Nodes[i];
        for (int32 j = 0; j < node.Boxes.Count(); j++)
        {
            node.Boxes[j].Cache.Clear();
        }
    }
    for (int32 i = 0; i < ARRAY_COUNT(Usage); i++)
    {
        Usage[i].VarName.Clear();
        Usage[i].Hint = nullptr;
    }
}

namespace
{
// The authoring graph has one canonical output with a selectable kind:
// 0 Material, 1 World, 2 Light. Legacy dedicated output types are migrated on load.
void PrepareWorldOutput(MaterialLayer& layer)
{
    layer.UpgradeMainOutput();
    auto* root=layer.Root;
    if(!root||root->Type!=MATERIAL_OUTPUT_NODE_TYPE)return;
    int kind=root->Values.Count()>2?(int32)root->Values[2]:0;
    if(kind==0)return;
    layer.Domain=MaterialDomain::Surface;
    layer.FeaturesFlags|=kind==1?MaterialFeaturesFlags::WorldOutput:MaterialFeaturesFlags::LightProfile;
    // Geometry belongs to Material Output. Hidden wires are retained in the
    // author's graph and ignored only in this compiler-owned graph copy.
    for(int id:{11,12,13,kind==2?15:-1})
        if(auto* box=root->TryGetBox(id))
        {
            for(auto* other:box->Connections)other->Connections.Remove(box);
            box->Connections.Clear();
        }
}

}
void MaterialLayer::Prepare()
{
    PrepareWorldOutput(*this);
    // Clear cached data
    ClearCache();

    // Ensure to have root node set
    if (Root == nullptr)
    {
        for (int32 i = 0; i < Graph.Nodes.Count(); i++)
        {
            const auto node = &Graph.Nodes[i];
            if ((node->Type == ROOT_NODE_TYPE || node->Type == MATERIAL_OUTPUT_NODE_TYPE))
            {
                Root = node;
                break;
            }
        }
        if (Root == nullptr)
        {
            // Ensure to have root node
            createRootNode();
        }
    }
}

Guid MaterialLayer::GetMappedParamId(const Guid& id)
{
    // TODO: test ParamIdsMappings using Dictionary. will performance change? maybe we don't wont to allocate too much memory

    for (int32 i = 0; i < ParamIdsMappings.Count(); i++)
    {
        if (ParamIdsMappings[i].SrcId == id)
            return ParamIdsMappings[i].DstId;
    }

    return Guid::Empty;
}

String& MaterialLayer::GetVariableName(void* hint)
{
    if (hint == nullptr)
    {
        return Usage[0].VarName;
    }

    for (int32 i = 1; i < ARRAY_COUNT(Usage); i++)
    {
        if (Usage[i].Hint == nullptr)
        {
            Usage[i].Hint = hint;
        }

        if (Usage[i].Hint == hint)
        {
            return Usage[i].VarName;
        }
    }

    LOG(Error, "Too many layer samples per material! Layer {0}", ID);
    return Usage[0].VarName;
}

bool MaterialLayer::HasAnyVariableName()
{
    for (int32 i = 1; i < ARRAY_COUNT(Usage); i++)
    {
        if (Usage[i].Hint || Usage[i].VarName.HasChars())
        {
            return true;
        }
    }

    return false;
}

void MaterialLayer::UpdateFeaturesFlags()
{
    ASSERT(Root);

    // Gather the material features usage
    UsageFlags = MaterialUsageFlags::None;
// Material Output stores shader inputs on the BSDF node. Its old per-property
    // sockets are intentionally absent after saving through the graph editor.
#define CHECK_BOX_AS_FEATURE(box, feature) \
    if (const auto* featureBox = Root->TryGetBox(static_cast<int32>(MaterialGraphBoxes::box))) \
        if (featureBox->HasConnection()) UsageFlags |= MaterialUsageFlags::feature;
    CHECK_BOX_AS_FEATURE(Emissive, UseEmissive);
    CHECK_BOX_AS_FEATURE(Normal, UseNormal);
    CHECK_BOX_AS_FEATURE(Mask, UseMask);
    CHECK_BOX_AS_FEATURE(PositionOffset, UsePositionOffset);
    CHECK_BOX_AS_FEATURE(WorldDisplacement, UseDisplacement);
    CHECK_BOX_AS_FEATURE(Refraction, UseRefraction);
#undef CHECK_BOX_AS_FEATURE
}

MaterialLayer* MaterialLayer::CreateDefault(const Guid& id, bool legacy)
{
    // Create new layer object
    auto layer = New<MaterialLayer>(id);

    // Create default root node
    layer->createRootNode(legacy);

    return layer;
}

MaterialLayer* MaterialLayer::Load(const Guid& id, ReadStream* graphData, const MaterialInfo& info, const String& caller, bool loadMeta)
{
    // Create new layer object
    auto layer = New<MaterialLayer>(id);

    // Load graph
    if (layer->Graph.Load(graphData, loadMeta))
    {
        LOG(Warning, "Cannot load graph '{0}'.", caller);
    }

    // Find root node
    for (int32 i = 0; i < layer->Graph.Nodes.Count(); i++)
    {
        if ((layer->Graph.Nodes[i].Type == ROOT_NODE_TYPE || layer->Graph.Nodes[i].Type == MATERIAL_OUTPUT_NODE_TYPE || layer->Graph.Nodes[i].Type == GRAPH_NODE_MAKE_TYPE(1,2426) || layer->Graph.Nodes[i].Type == GRAPH_NODE_MAKE_TYPE(1,2428)))
        {
            layer->Root = &layer->Graph.Nodes[i];
            break;
        }
    }

    // Ensure to have root node
    if (layer->Root == nullptr)
    {
        LOG(Warning, "Missing root node in '{0}'.", caller);
        layer->createRootNode();
    }
    // UpgradeLegacyOutput repairs legacy sockets after capturing connections.
    // Resizing them here would invalidate incoming links before that capture.

    // Convert literal count loops to the Start/End form without changing their
    // range. Dynamic count expressions keep their legacy node representation.
    bool upgradedLoop = false;
    for (auto& node : layer->Graph.Nodes)
        if (node.Type == GRAPH_NODE_MAKE_TYPE(7, 36) && node.Values.Count() >= 2 &&
            node.Values[0].Type == VariantType::Int && node.Values[1].Type == VariantType::Int)
        {
            auto* start = node.TryGetBox(1);
            auto* count = node.TryGetBox(2);
            const int64 end = (int64)(int32)node.Values[0] + Math::Max((int32)node.Values[1], 0);
            if (start && count && !start->HasConnection() && !count->HasConnection() && end <= MAX_int32)
            {
                node.Type = GRAPH_NODE_MAKE_TYPE(7, 42);
                node.Values[1] = (int32)end;
                node.Values.Resize(2);
                upgradedLoop = true;
            }
        }

    // Setup
    layer->FeaturesFlags = info.FeaturesFlags;
    layer->UsageFlags = info.UsageFlags;
    layer->Domain = info.Domain;
    layer->BlendMode = info.BlendMode;
    layer->ShadingModel = info.ShadingModel;
    layer->MaskThreshold = info.MaskThreshold;
    layer->OpacityThreshold = info.OpacityThreshold;
    layer->UpgradedOutput = layer->UpgradeLegacyOutput() || upgradedLoop;
    layer->UpgradedOutput = layer->UpgradeMainOutput() || layer->UpgradedOutput;

    return layer;
}

void MaterialLayer::createRootNode(bool legacy)
{
    // Create node
    Graph.Nodes.EnsureCapacity(Graph.Nodes.Count() + 2);
    auto& rootNode = Graph.Nodes.AddOne();
    rootNode.ID = 1;
    rootNode.Type = legacy ? ROOT_NODE_TYPE : MATERIAL_OUTPUT_NODE_TYPE;
    rootNode.Boxes.Resize(legacy ? static_cast<int32>(MaterialGraphBoxes::MAX) : 16);
#define INIT_BOX(type, valueType) rootNode.Boxes[static_cast<int32>(MaterialGraphBoxes::type)] = MaterialGraphBox(&rootNode, static_cast<int32>(MaterialGraphBoxes::type), VariantType::valueType)
    INIT_BOX(Layer, Void);
    INIT_BOX(Color, Float3);
    INIT_BOX(Mask, Float);
    INIT_BOX(Emissive, Float3);
    INIT_BOX(Metalness, Float);
    INIT_BOX(Specular, Float);
    INIT_BOX(Roughness, Float);
    INIT_BOX(AmbientOcclusion, Float);
    INIT_BOX(Normal, Float3);
    INIT_BOX(Opacity, Float);
    INIT_BOX(Refraction, Float);
    INIT_BOX(PositionOffset, Float3);
    INIT_BOX(TessellationMultiplier, Float);
    INIT_BOX(WorldDisplacement, Float3);
    INIT_BOX(SubsurfaceColor, Float3);
    static_assert(static_cast<int32>(MaterialGraphBoxes::MAX) == 15, "Invalid amount of boxes created for root node. Please update the code above");
#undef INIT_BOX

    if (!legacy)
    {
        rootNode.Values.Add(true);
        rootNode.Values.Add(false);
        rootNode.Boxes[15] = MaterialGraphBox(&rootNode, 15, VariantType::Void);
        auto& surface = Graph.Nodes.AddOne();
        surface.ID = 2;
        surface.Type = GRAPH_NODE_MAKE_TYPE(1, 60);
        surface.Boxes.Resize(16);
        for (int32 i = 0; i < (int32)MaterialGraphBoxes::MAX; i++)
            surface.Boxes[i] = MaterialGraphBox(&surface, i, rootNode.Boxes[i].Type);
        surface.Boxes[15] = MaterialGraphBox(&surface, 15, VariantType(VariantType::Enum, "FlaxEngine.MaterialExecutionFlow"));
        surface.Values.Add(Variant(Float3(0.8f)));
        surface.Values.Add(1); // Opaque.
        surface.Values.Add((int32)MaterialShadingModel::Lit);
        surface.Values.Add(0.0f); // Metallic.
        surface.Values.Add(0.5f); // Specular.
        surface.Values.Add(0.5f); // Roughness.
        surface.Values.Add(1.0f); // Ambient occlusion.
        surface.Values.Add(Variant(Float3(0, 0, 1))); // Tangent normal.
        surface.Values.Add(1.0f); // Alpha.
        surface.Values.Add(Variant(Float3::Zero)); // Emission.
        surface.Values.Add(1.0f); // Mask.
        surface.Values.Add(1.0f); // Refraction.
        surface.Values.Add(Variant(Float3::Zero)); // Subsurface color.
        rootNode.Boxes[0].Connections.Add(&surface.Boxes[0]);
        surface.Boxes[0].Connections.Add(&rootNode.Boxes[0]);
        struct PositionMeta { Float2 Position; bool Selected; };
        PositionMeta outputPosition = {Float2(320, 0), false}, surfacePosition = {Float2::Zero, false};
        rootNode.Meta.AddEntry(11, (byte*)&outputPosition, sizeof(outputPosition));
        surface.Meta.AddEntry(11, (byte*)&surfacePosition, sizeof(surfacePosition));
    }
    // Mark as root
    Root = &rootNode;
}


bool MaterialLayer::UpgradeMainOutput()
{
    int selected=-1,legacyConnected=0,canonicalConnected=0,total=0;
    for(int i=0;i<Graph.Nodes.Count();i++)
    {
        auto& node=Graph.Nodes[i];
        bool canonical=node.Type==MATERIAL_OUTPUT_NODE_TYPE;
        bool light=node.Type==GRAPH_NODE_MAKE_TYPE(1,2426),world=node.Type==GRAPH_NODE_MAKE_TYPE(1,2428);
        if(!canonical&&!light&&!world)continue;
        total++;
        bool connected=(node.TryGetBox(0)&&node.GetBox(0)->HasConnection())||
            (node.TryGetBox(canonical?15:1)&&node.GetBox(canonical?15:1)->HasConnection());
        if(canonical)
        {
            if(connected)canonicalConnected++;
            if(selected<0)selected=i;
        }
        else if(connected){legacyConnected++;selected=i;}
    }
    // Ambiguous authored graphs must produce a diagnostic, never lose wires.
    if(legacyConnected>1||(legacyConnected==0&&canonicalConnected>1)||selected<0)return false;
    auto& chosen=Graph.Nodes[selected];
    bool legacy=chosen.Type!=MATERIAL_OUTPUT_NODE_TYPE;
    bool changed=legacy||total>1||chosen.Values.Count()<3;
    if(!changed){Root=&chosen;return false;}
    const uint32 rootID=chosen.ID;
    const int kind=legacy?(chosen.Type==GRAPH_NODE_MAKE_TYPE(1,2428)?1:2):chosen.Values.Count()>2?(int32)chosen.Values[2]:0;
    struct Link{uint32 Node,Other;int Box,OtherBox;};Array<Link> links;
    for(auto& node:Graph.Nodes)for(auto& box:node.Boxes)for(auto* other:box.Connections)
        links.Add({node.ID,other->GetParent<MaterialGraph::Node>()->ID,box.ID,other->ID});
    for(int i=Graph.Nodes.Count()-1;i>=0;i--)
    {
        auto& node=Graph.Nodes[i];
        if(node.ID!=rootID&&(node.Type==MATERIAL_OUTPUT_NODE_TYPE||node.Type==GRAPH_NODE_MAKE_TYPE(1,2426)||node.Type==GRAPH_NODE_MAKE_TYPE(1,2428)))Graph.Nodes.RemoveAt(i);
    }
    Root=nullptr;
    for(auto& node:Graph.Nodes)if(node.ID==rootID){Root=&node;break;}
    ASSERT(Root);
    Root->Type=MATERIAL_OUTPUT_NODE_TYPE;
    if(legacy){Root->Values.Clear();Root->Values.Add(true);Root->Values.Add(false);}
    if(Root->Values.Count()<3)Root->Values.Add(kind);
    Root->Boxes.Resize(16);
    for(int i=0;i<16;i++)Root->Boxes[i]=MaterialGraphBox(Root,i,i==0||i==15?VariantType(VariantType::Void):VariantType(MaterialGenerator::GetMaterialRootNodeBox((MaterialGraphBoxes)i).DefaultValue.Type));
    for(auto& node:Graph.Nodes)for(auto& box:node.Boxes){box.Parent=&node;box.Connections.Clear();}
    for(auto link:links)
    {
        if(legacy&&kind==1){if(link.Node==rootID&&link.Box==1)link.Box=15;if(link.Other==rootID&&link.OtherBox==1)link.OtherBox=15;}
        MaterialGraph::Node* a=nullptr;MaterialGraph::Node* b=nullptr;
        for(auto& node:Graph.Nodes){if(node.ID==link.Node)a=&node;if(node.ID==link.Other)b=&node;}
        auto* ab=a?a->TryGetBox(link.Box):nullptr;auto* bb=b?b->TryGetBox(link.OtherBox):nullptr;
        if(ab&&bb)ab->Connections.Add(bb);
    }
    return true;
}

bool MaterialLayer::UpgradeLegacyOutput()
{
    if (!Root) return false;
    if (Root->Type == MATERIAL_OUTPUT_NODE_TYPE)
    {
        auto* surface = Root->TryGetBox(0);
        auto* volume = Root->TryGetBox(15);
        if (Domain == MaterialDomain::VolumeParticle && Root->Values.Count() > 1 && (bool)Root->Values[1] &&
            surface && volume && surface->HasConnection() && !volume->HasConnection())
        {
            volume->Connections = surface->Connections;
            for (auto* other : volume->Connections)
                for (auto& connection : other->Connections)
                    if (connection == surface) connection = volume;
            surface->Connections.Clear();
            return true;
        }
        return false;
    }
    if (Root->Type != ROOT_NODE_TYPE) return false;
    const int32 rootIndex = (int32)(Root - Graph.Nodes.Get());
    const auto* layerInput = Root->TryGetBox(0);
    const auto* maskInput = Root->TryGetBox(2);
    const bool layered = layerInput && layerInput->HasConnection();
    const bool masked = maskInput && maskInput->HasConnection();
    struct Connection { int32 Node, Box, OtherNode, OtherBox; };
    Array<Connection> links;
    uint32 nextID = 1;
    for (int32 i = 0; i < Graph.Nodes.Count(); i++)
    {
        auto& node = Graph.Nodes[i]; nextID = Math::Max(nextID, node.ID + 1);
        for (const auto& box : node.Boxes)
            for (auto* other : box.Connections)
                links.Add({i, box.ID, (int32)(other->GetParent<MaterialGraph::Node>() - Graph.Nodes.Get()), other->ID});
    }
    // Both node-array growth and root-box growth can move memory. Rebuild every
    // connection from indices afterwards instead of retaining stale box pointers.
    Graph.Nodes.EnsureCapacity(Graph.Nodes.Count() + 1);
    const int32 shaderIndex = Graph.Nodes.Count();
    auto& shader = Graph.Nodes.AddOne(); shader.ID = nextID; shader.Type = GRAPH_NODE_MAKE_TYPE(1, 54);
    shader.Boxes.Resize(16);
    Root = &Graph.Nodes[rootIndex]; Root->Type = MATERIAL_OUTPUT_NODE_TYPE;
    Root->Boxes.Resize(16);
    // Node-array growth copies the nodes but does not rebind Box.Parent. Do not
    // call GetBox through those stale owners. Recreate root/shader sockets from
    // their schema, then restore the captured links against the final addresses.
    for (int32 i = 0; i < (int32)MaterialGraphBoxes::MAX; i++)
    {
        const auto type = i == 0 ? VariantType(VariantType::Void) :
            VariantType(MaterialGenerator::GetMaterialRootNodeBox((MaterialGraphBoxes)i).DefaultValue.Type);
        Root->Boxes[i] = MaterialGraphBox(Root, i, type);
        shader.Boxes[i] = MaterialGraphBox(&shader, i, type);
    }
    Root->Boxes[15] = MaterialGraphBox(Root, 15, VariantType::Void);
    Root->Values.Clear(); Root->Values.Add(!layered); Root->Values.Add(true); // Preserve legacy layer/geometry semantics.
    shader.Boxes[15] = MaterialGraphBox(&shader, 15, VariantType(VariantType::Enum, "FlaxEngine.MaterialExecutionFlow"));
    shader.Values.Add(Variant(Float3::Zero)); // Legacy unconnected base color was black.
    const int32 coverage = BlendMode == MaterialBlendMode::Transparent ? 3 : BlendMode == MaterialBlendMode::Additive ? 4 :
        BlendMode == MaterialBlendMode::Multiply ? 5 : masked ? 2 : 1;
    shader.Values.Add(coverage); shader.Values.Add(ShadingModel == MaterialShadingModel::CustomLit ? 4 : (int32)ShadingModel);
    for (auto& node : Graph.Nodes)
        for (auto& box : node.Boxes)
        {
            // Missing sockets in other nodes remain missing on save/reload.
            if (box.Parent) box.Parent = &node;
            box.Connections.Clear();
        }
    auto pixel = [](int32 box) { return (box >= 1 && box <= 10) || box == 14; };
    for (auto link : links)
    {
        if (link.Node == rootIndex && pixel(link.Box)) link.Node = shaderIndex;
        if (link.OtherNode == rootIndex && pixel(link.OtherBox)) link.OtherNode = shaderIndex;
        if (Domain == MaterialDomain::VolumeParticle)
        {
            if (link.Node == rootIndex && link.Box == 0) link.Box = 15;
            if (link.OtherNode == rootIndex && link.OtherBox == 0) link.OtherBox = 15;
        }
        auto* a = Graph.Nodes[link.Node].GetBox(link.Box);
        auto* b = Graph.Nodes[link.OtherNode].GetBox(link.OtherBox);
        a->Connections.Add(b);
    }
    if (!layered)
    {
        auto* output = Root->GetBox(Domain == MaterialDomain::VolumeParticle ? 15 : 0);
        output->Connections.Add(shader.GetBox(0));
        shader.GetBox(0)->Connections.Add(output);
    }
    struct PositionMeta { Float2 Position; bool Selected; };
    PositionMeta position = {Float2(-300, 0), false};
    if (const auto* entry = Root->Meta.GetEntry(11))
        if (entry->Data.Count() >= sizeof(PositionMeta))
        {
            Platform::MemoryCopy(&position, entry->Data.Get(), sizeof(position));
            position.Position.X -= 300; position.Selected = false;
        }
    shader.Meta.AddEntry(11, (byte*)&position, sizeof(position));
    return true;
}

#endif
