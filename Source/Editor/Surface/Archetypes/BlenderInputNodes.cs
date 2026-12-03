// Copyright (c) Wojciech Figat. All rights reserved.
// Interface facts from Blender 5.3; renderer implementations are separate.
using System;
using System.Collections.Generic;
using System.Linq;
using FlaxEngine;

namespace FlaxEditor.Surface.Archetypes
{
    /// <summary>Stable Blender identifier and renderer context required by an Input node.</summary>
    internal sealed class BlenderInputContract
    {
        internal readonly string Identifier;
        internal readonly string RendererContext;
        internal BlenderInputContract(string identifier, string context)
        {
            Identifier = identifier;
            RendererContext = context;
        }
    }

    internal static class BlenderInputNodes
    {
        internal static readonly NodeArchetype[] Nodes =
        {
            new NodeArchetype
            {
                TypeID=2000, Title="Ambient Occlusion", SubTitle="Blender 5.3", Flags=NodeFlags.MaterialGraph,
                Description="Blender 5.3 Ambient Occlusion. Renderer support: ambient occlusion queries. Unsupported inputs report a compilation diagnostic; no substitute values are emitted.", Tag=new BlenderInputContract("ShaderNodeAmbientOcclusion", "ambient occlusion queries"),
                Size=new Float2(294, 192), DefaultValues=new object[] { 16, false, false, 0, 0, 0, new Color(1.0f, 1.0f, 1.0f, 1.0f), 1.0f, Float3.Zero },
                Create=(id, context, arch, group)=>new BlenderInputNode(id, context, arch, group),
                Elements=new[]
                {
                    NodeElementArchetype.Factory.Text(0, 0, "Samples"),
                    NodeElementArchetype.Factory.Integer(110, 0, 0),
                    NodeElementArchetype.Factory.Bool(0, 26, 1),
                    NodeElementArchetype.Factory.Text(24, 26, "Inside"),
                    NodeElementArchetype.Factory.Bool(0, 52, 2),
                    NodeElementArchetype.Factory.Text(24, 52, "Only Local"),
                    NodeElementArchetype.Factory.Input(4, "Color", true, typeof(Color), 0, 6),
                    NodeElementArchetype.Factory.Input(5, "Distance", true, typeof(float), 1, 7),
                    NodeElementArchetype.Factory.Input(6, "Normal", true, typeof(Float3), 2, -1),
                    NodeElementArchetype.Factory.Output(4, "Color", typeof(Color), 64),
                    NodeElementArchetype.Factory.Output(5, "AO", typeof(float), 65),
                }
            },
            new NodeArchetype
            {
                TypeID=2002, Title="Bevel", SubTitle="Blender 5.3", Flags=NodeFlags.MaterialGraph,
                Description="Blender 5.3 Bevel. Renderer support: bevel normal queries. Unsupported inputs report a compilation diagnostic; no substitute values are emitted.", Tag=new BlenderInputContract("ShaderNodeBevel", "bevel normal queries"),
                Size=new Float2(294, 120), DefaultValues=new object[] { 4, 0, 0, 0, 0, 0, 0.05f, Float3.Zero },
                Create=(id, context, arch, group)=>new BlenderInputNode(id, context, arch, group),
                Elements=new[]
                {
                    NodeElementArchetype.Factory.Text(0, 0, "Samples"),
                    NodeElementArchetype.Factory.Integer(110, 0, 0),
                    NodeElementArchetype.Factory.Input(2, "Radius", true, typeof(float), 0, 6),
                    NodeElementArchetype.Factory.Input(3, "Normal", true, typeof(Float3), 1, -1),
                    NodeElementArchetype.Factory.Output(2, "Normal", typeof(Float3), 64),
                }
            },
            new NodeArchetype
            {
                TypeID=2003, Title="Camera Data", SubTitle="Blender 5.3", Flags=NodeFlags.MaterialGraph,
                Description="Blender 5.3 Camera Data.", Tag=new BlenderInputContract("ShaderNodeCameraData", ""),
                Size=new Float2(294, 120), DefaultValues=new object[] { 0, 0, 0, 0, 0, 0 },
                Create=(id, context, arch, group)=>new BlenderInputNode(id, context, arch, group),
                Elements=new[]
                {
                    NodeElementArchetype.Factory.Output(1, "View Vector", typeof(Float3), 64),
                    NodeElementArchetype.Factory.Output(2, "View Z Depth", typeof(float), 65),
                    NodeElementArchetype.Factory.Output(3, "View Distance", typeof(float), 66),
                }
            },
            new NodeArchetype
            {
                TypeID=2004, Title="Color Attribute", SubTitle="Blender 5.3", Flags=NodeFlags.MaterialGraph,
                Description="Blender 5.3 Color Attribute. Renderer support: named colour layers. Unsupported inputs report a compilation diagnostic; no substitute values are emitted.", Tag=new BlenderInputContract("ShaderNodeVertexColor", "named colour layers"),
                Size=new Float2(294, 120), DefaultValues=new object[] { "", 0, 0, 0, 0, 0 },
                Create=(id, context, arch, group)=>new BlenderInputNode(id, context, arch, group),
                Elements=new[]
                {
                    NodeElementArchetype.Factory.Text(0, 0, "Name"),
                    NodeElementArchetype.Factory.TextBox(72, 0, 202, 20, 0, false),
                    NodeElementArchetype.Factory.Output(2, "Color", typeof(Color), 64),
                    NodeElementArchetype.Factory.Output(3, "Alpha", typeof(float), 65),
                }
            },
            new NodeArchetype
            {
                TypeID=2005, Title="Curves Info", SubTitle="Blender 5.3", Flags=NodeFlags.MaterialGraph,
                Description="Blender 5.3 Curves Info. Renderer support: curve and strand data. Unsupported inputs report a compilation diagnostic; no substitute values are emitted.", Tag=new BlenderInputContract("ShaderNodeHairInfo", "curve and strand data"),
                Size=new Float2(294, 192), DefaultValues=new object[] { 0, 0, 0, 0, 0, 0 },
                Create=(id, context, arch, group)=>new BlenderInputNode(id, context, arch, group),
                Elements=new[]
                {
                    NodeElementArchetype.Factory.Output(1, "Is Strand", typeof(float), 64),
                    NodeElementArchetype.Factory.Output(2, "Intercept", typeof(float), 65),
                    NodeElementArchetype.Factory.Output(3, "Length", typeof(float), 66),
                    NodeElementArchetype.Factory.Output(4, "Thickness", typeof(float), 67),
                    NodeElementArchetype.Factory.Output(5, "Tangent Normal", typeof(Float3), 68),
                    NodeElementArchetype.Factory.Output(6, "Random", typeof(float), 69),
                }
            },
            new NodeArchetype
            {
                TypeID=2006, Title="Fresnel", SubTitle="Blender 5.3", Flags=NodeFlags.MaterialGraph,
                Description="Blender 5.3 Fresnel.", Tag=new BlenderInputContract("ShaderNodeFresnel", ""),
                Size=new Float2(294, 96), DefaultValues=new object[] { 0, 0, 0, 0, 0, 0, 1.5f, Float3.Zero },
                Create=(id, context, arch, group)=>new BlenderInputNode(id, context, arch, group),
                Elements=new[]
                {
                    NodeElementArchetype.Factory.Input(1, "IOR", true, typeof(float), 0, 6),
                    NodeElementArchetype.Factory.Input(2, "Normal", true, typeof(Float3), 1, -1),
                    NodeElementArchetype.Factory.Output(1, "Factor", typeof(float), 64),
                }
            },
            new NodeArchetype
            {
                TypeID=2007, Title="Geometry", SubTitle="Blender 5.3", Flags=NodeFlags.MaterialGraph,
                Description="Blender 5.3 Geometry. Renderer support: additional geometry attributes. Unsupported inputs report a compilation diagnostic; no substitute values are emitted.", Tag=new BlenderInputContract("ShaderNodeNewGeometry", "additional geometry attributes"),
                Size=new Float2(294, 264), DefaultValues=new object[] { 0, 0, 0, 0, 0, 0 },
                Create=(id, context, arch, group)=>new BlenderInputNode(id, context, arch, group),
                Elements=new[]
                {
                    NodeElementArchetype.Factory.Output(1, "Position", typeof(Float3), 64),
                    NodeElementArchetype.Factory.Output(2, "Normal", typeof(Float3), 65),
                    NodeElementArchetype.Factory.Output(3, "Tangent", typeof(Float3), 66),
                    NodeElementArchetype.Factory.Output(4, "True Normal", typeof(Float3), 67),
                    NodeElementArchetype.Factory.Output(5, "Incoming", typeof(Float3), 68),
                    NodeElementArchetype.Factory.Output(6, "Parametric", typeof(Float3), 69),
                    NodeElementArchetype.Factory.Output(7, "Backfacing", typeof(float), 70),
                    NodeElementArchetype.Factory.Output(8, "Pointiness", typeof(float), 71),
                    NodeElementArchetype.Factory.Output(9, "Random Per Island", typeof(float), 72),
                }
            },
            new NodeArchetype
            {
                TypeID=2008, Title="Layer Weight", SubTitle="Blender 5.3", Flags=NodeFlags.MaterialGraph,
                Description="Blender 5.3 Layer Weight.", Tag=new BlenderInputContract("ShaderNodeLayerWeight", ""),
                Size=new Float2(294, 96), DefaultValues=new object[] { 0, 0, 0, 0, 0, 0, 0.5f, Float3.Zero },
                Create=(id, context, arch, group)=>new BlenderInputNode(id, context, arch, group),
                Elements=new[]
                {
                    NodeElementArchetype.Factory.Input(1, "Blend", true, typeof(float), 0, 6),
                    NodeElementArchetype.Factory.Input(2, "Normal", true, typeof(Float3), 1, -1),
                    NodeElementArchetype.Factory.Output(1, "Fresnel", typeof(float), 64),
                    NodeElementArchetype.Factory.Output(2, "Facing", typeof(float), 65),
                }
            },
            new NodeArchetype
            {
                TypeID=2009, Title="Light Path", SubTitle="Blender 5.3", Flags=NodeFlags.MaterialGraph,
                Description="Blender 5.3 Light Path. Renderer support: ray path state. Unsupported inputs report a compilation diagnostic; no substitute values are emitted.", Tag=new BlenderInputContract("ShaderNodeLightPath", "ray path state"),
                Size=new Float2(294, 408), DefaultValues=new object[] { 0, 0, 0, 0, 0, 0 },
                Create=(id, context, arch, group)=>new BlenderInputNode(id, context, arch, group),
                Elements=new[]
                {
                    NodeElementArchetype.Factory.Output(1, "Is Camera Ray", typeof(float), 64),
                    NodeElementArchetype.Factory.Output(2, "Is Shadow Ray", typeof(float), 65),
                    NodeElementArchetype.Factory.Output(3, "Is Diffuse Ray", typeof(float), 66),
                    NodeElementArchetype.Factory.Output(4, "Is Glossy Ray", typeof(float), 67),
                    NodeElementArchetype.Factory.Output(5, "Is Singular Ray", typeof(float), 68),
                    NodeElementArchetype.Factory.Output(6, "Is Reflection Ray", typeof(float), 69),
                    NodeElementArchetype.Factory.Output(7, "Is Transmission Ray", typeof(float), 70),
                    NodeElementArchetype.Factory.Output(8, "Is Volume Scatter Ray", typeof(float), 71),
                    NodeElementArchetype.Factory.Output(9, "Ray Length", typeof(float), 72),
                    NodeElementArchetype.Factory.Output(10, "Ray Depth", typeof(float), 73),
                    NodeElementArchetype.Factory.Output(11, "Diffuse Depth", typeof(float), 74),
                    NodeElementArchetype.Factory.Output(12, "Glossy Depth", typeof(float), 75),
                    NodeElementArchetype.Factory.Output(13, "Transparent Depth", typeof(float), 76),
                    NodeElementArchetype.Factory.Output(14, "Transmission Depth", typeof(float), 77),
                    NodeElementArchetype.Factory.Output(15, "Portal Depth", typeof(float), 78),
                }
            },
            new NodeArchetype
            {
                TypeID=2106, Title="Light Evaluation", SubTitle="Blender 5.3", Flags=NodeFlags.MaterialGraph,
                Description="Blender 5.3 Light Evaluation. Renderer support: light accumulation context. Unsupported inputs report a compilation diagnostic; no substitute values are emitted.", Tag=new BlenderInputContract("ShaderNodeLightEvaluation", "light accumulation context"),
                Size=new Float2(294, 168), DefaultValues=new object[] { 0, 0, 0, 0, 0, 0, Float3.Zero, Float3.Zero, 0.5f },
                Create=(id, context, arch, group)=>new BlenderInputNode(id, context, arch, group),
                Elements=new[]
                {
                    NodeElementArchetype.Factory.ComboBox(0, 0, 274, 0, new[] {"Diffuse", "Glossy"}),
                    NodeElementArchetype.Factory.Input(2, "Position", true, typeof(Float3), 0, -1),
                    NodeElementArchetype.Factory.Input(3, "Normal", true, typeof(Float3), 1, -1),
                    NodeElementArchetype.Factory.Input(4, "Roughness", true, typeof(float), 2, 8),
                    NodeElementArchetype.Factory.Output(2, "Factor", typeof(float), 64),
                    NodeElementArchetype.Factory.Output(3, "Mask", typeof(float), 65),
                    NodeElementArchetype.Factory.Output(4, "Direction", typeof(Float3), 66),
                    NodeElementArchetype.Factory.Output(5, "Distance", typeof(float), 67),
                }
            },
            new NodeArchetype
            {
                TypeID=2107, Title="Light Info", SubTitle="Blender 5.3", Flags=NodeFlags.MaterialGraph,
                Description="Source light Color, Power and world Position. Available in Light Output graphs or branches feeding Light Accumulation.", Tag=new BlenderInputContract("ShaderNodeLightInfo", "light accumulation context"),
                Size=new Float2(294, 120), DefaultValues=new object[] { 0, 0, 0, 0, 0, 0 },
                Create=(id, context, arch, group)=>new BlenderInputNode(id, context, arch, group),
                Elements=new[]
                {
                    NodeElementArchetype.Factory.Output(1, "Color", typeof(Color), 64),
                    NodeElementArchetype.Factory.Output(2, "Power", typeof(float), 65),
                    NodeElementArchetype.Factory.Output(3, "Position", typeof(Float3), 66),
                }
            },
            new NodeArchetype
            {
                TypeID=2010, Title="Object Info", SubTitle="Blender 5.3", Flags=NodeFlags.MaterialGraph,
                Description="Blender 5.3 Object Info. Renderer support: object attributes and pass indices. Unsupported inputs report a compilation diagnostic; no substitute values are emitted.", Tag=new BlenderInputContract("ShaderNodeObjectInfo", "object attributes and pass indices"),
                Size=new Float2(294, 192), DefaultValues=new object[] { 0, 0, 0, 0, 0, 0 },
                Create=(id, context, arch, group)=>new BlenderInputNode(id, context, arch, group),
                Elements=new[]
                {
                    NodeElementArchetype.Factory.Output(1, "Location", typeof(Float3), 64),
                    NodeElementArchetype.Factory.Output(2, "Color", typeof(Color), 65),
                    NodeElementArchetype.Factory.Output(3, "Alpha", typeof(float), 66),
                    NodeElementArchetype.Factory.Output(4, "Object Index", typeof(float), 67),
                    NodeElementArchetype.Factory.Output(5, "Material Index", typeof(float), 68),
                    NodeElementArchetype.Factory.Output(6, "Random", typeof(float), 69),
                }
            },
            new NodeArchetype
            {
                TypeID=2011, Title="Particle Info", SubTitle="Blender 5.3", Flags=NodeFlags.MaterialGraph,
                Description="Per-particle identity, stable random, age and lifetime in seconds, world position and velocity, size and angular velocity. Particle render modules supply attributes from the emitter graph. Connecting this node selects the particle shader path.", Tag=new BlenderInputContract("ShaderNodeParticleInfo", "particle attributes"),
                Size=new Float2(294, 240), DefaultValues=new object[] { 0, 0, 0, 0, 0, 0 },
                Create=(id, context, arch, group)=>new BlenderInputNode(id, context, arch, group),
                Elements=new[]
                {
                    NodeElementArchetype.Factory.Output(1, "Index", typeof(float), 64),
                    NodeElementArchetype.Factory.Output(2, "Random", typeof(float), 65),
                    NodeElementArchetype.Factory.Output(3, "Age", typeof(float), 66),
                    NodeElementArchetype.Factory.Output(4, "Lifetime", typeof(float), 67),
                    NodeElementArchetype.Factory.Output(5, "Location", typeof(Float3), 68),
                    NodeElementArchetype.Factory.Output(6, "Size", typeof(float), 69),
                    NodeElementArchetype.Factory.Output(7, "Velocity", typeof(Float3), 70),
                    NodeElementArchetype.Factory.Output(8, "Angular Velocity", typeof(Float3), 71),
                }
            },
            new NodeArchetype
            {
                TypeID=2012, Title="Point Info", SubTitle="Blender 5.3", Flags=NodeFlags.MaterialGraph,
                Description="Blender 5.3 Point Info. Renderer support: point cloud attributes. Unsupported inputs report a compilation diagnostic; no substitute values are emitted.", Tag=new BlenderInputContract("ShaderNodePointInfo", "point cloud attributes"),
                Size=new Float2(294, 120), DefaultValues=new object[] { 0, 0, 0, 0, 0, 0 },
                Create=(id, context, arch, group)=>new BlenderInputNode(id, context, arch, group),
                Elements=new[]
                {
                    NodeElementArchetype.Factory.Output(1, "Position", typeof(Float3), 64),
                    NodeElementArchetype.Factory.Output(2, "Radius", typeof(float), 65),
                    NodeElementArchetype.Factory.Output(3, "Random", typeof(float), 66),
                }
            },
            new NodeArchetype
            {
                TypeID=2108, Title="Raycast", SubTitle="Blender 5.3", Flags=NodeFlags.MaterialGraph,
                Description="Blender 5.3 Raycast. Renderer support: ray intersection queries. Unsupported inputs report a compilation diagnostic; no substitute values are emitted.", Tag=new BlenderInputContract("ShaderNodeRaycast", "ray intersection queries"),
                Size=new Float2(294, 216), DefaultValues=new object[] { false, "[]", 0, 0, 0, 0, Float3.Zero, Float3.Zero, 1.0f, "", "", "", "", "", "", "", "", "", "", "", "", "", "", "", "", "", "", "", "", "", "", "" },
                Create=(id, context, arch, group)=>new BlenderInputNode(id, context, arch, group),
                Elements=new[]
                {
                    NodeElementArchetype.Factory.Bool(0, 0, 0),
                    NodeElementArchetype.Factory.Text(24, 0, "Only Local"),
                    NodeElementArchetype.Factory.Input(3, "Position", true, typeof(Float3), 0, -1),
                    NodeElementArchetype.Factory.Input(4, "Direction", true, typeof(Float3), 1, -1),
                    NodeElementArchetype.Factory.Input(5, "Length", true, typeof(float), 2, 8),
                    NodeElementArchetype.Factory.Output(3, "Is Hit", typeof(float), 64),
                    NodeElementArchetype.Factory.Output(4, "Self Hit", typeof(float), 65),
                    NodeElementArchetype.Factory.Output(5, "Hit Distance", typeof(float), 66),
                    NodeElementArchetype.Factory.Output(6, "Hit Position", typeof(Float3), 67),
                    NodeElementArchetype.Factory.Output(7, "Hit Normal", typeof(Float3), 68),
                }
            },
            new NodeArchetype
            {
                TypeID=2105, Title="Scene Time", SubTitle="Blender 5.3", Flags=NodeFlags.MaterialGraph,
                Description="Editor preview time while editing; scaled game time during play. Frame = Seconds times the render pipeline Scene Frame Rate (default 60, starting at zero). Play-mode pause and time scale are respected.", Tag=new BlenderInputContract("GeometryNodeInputSceneTime", "scene animation time"),
                Size=new Float2(294, 96), DefaultValues=new object[] { 0, 0, 0, 0, 0, 0 },
                Create=(id, context, arch, group)=>new BlenderInputNode(id, context, arch, group),
                Elements=new[]
                {
                    NodeElementArchetype.Factory.Output(1, "Seconds", typeof(float), 64),
                    NodeElementArchetype.Factory.Output(2, "Frame", typeof(float), 65),
                }
            },
            new NodeArchetype
            {
                TypeID=2109, Title="Shadow Raycast", SubTitle="Blender 5.3", Flags=NodeFlags.MaterialGraph,
                Description="Blender 5.3 Shadow Raycast. Renderer support: light accumulation and shadow queries. Unsupported inputs report a compilation diagnostic; no substitute values are emitted.", Tag=new BlenderInputContract("ShaderNodeShadowRaycast", "light accumulation and shadow queries"),
                Size=new Float2(294, 96), DefaultValues=new object[] { 0, 0, 0, 0, 0, 0, Float3.Zero, 1.0f },
                Create=(id, context, arch, group)=>new BlenderInputNode(id, context, arch, group),
                Elements=new[]
                {
                    NodeElementArchetype.Factory.Input(1, "Position", true, typeof(Float3), 0, -1),
                    NodeElementArchetype.Factory.Input(2, "Softness", true, typeof(float), 1, 7),
                    NodeElementArchetype.Factory.Output(1, "Color", typeof(Color), 64),
                }
            },
            new NodeArchetype
            {
                TypeID=2014, Title="Tangent", SubTitle="Blender 5.3", Flags=NodeFlags.MaterialGraph,
                Description="Surface tangent: authored UV0/UVMap, derivative tangents for UV1-UV3, or radial X/Y/Z directions. Other UV names require renderer support.", Tag=new BlenderInputContract("ShaderNodeTangent", "generated coordinates and named tangent layers"),
                Size=new Float2(294, 144), DefaultValues=new object[] { 0, 2, "", 0, 0, 0 },
                Create=(id, context, arch, group)=>new BlenderInputNode(id, context, arch, group),
                Elements=new[]
                {
                    NodeElementArchetype.Factory.ComboBox(0, 0, 274, 0, new[] {"Radial", "UV Map"}),
                    NodeElementArchetype.Factory.ComboBox(0, 26, 274, 1, new[] {"X", "Y", "Z"}),
                    NodeElementArchetype.Factory.Text(0, 52, "UV Map"),
                    NodeElementArchetype.Factory.TextBox(72, 52, 202, 20, 2, false),
                    NodeElementArchetype.Factory.Output(4, "Tangent", typeof(Float3), 64),
                }
            },
            new NodeArchetype
            {
                TypeID=2015, Title="Texture Coordinate", SubTitle="Blender 5.3", Flags=NodeFlags.MaterialGraph,
                Description="Blender 5.3 Texture Coordinate. Renderer support: object and instancer coordinate bindings. Unsupported inputs report a compilation diagnostic; no substitute values are emitted.", Tag=new BlenderInputContract("ShaderNodeTexCoord", "object and instancer coordinate bindings"),
                Size=new Float2(294, 264), DefaultValues=new object[] { Guid.Empty, false, 0, 0, 0, 0 },
                Create=(id, context, arch, group)=>new BlenderInputNode(id, context, arch, group),
                Elements=new[]
                {
                    NodeElementArchetype.Factory.Text(0, 0, "Object"),
                    NodeElementArchetype.Factory.Actor(72, 0, 0, typeof(Actor), 202),
                    NodeElementArchetype.Factory.Bool(0, 26, 1),
                    NodeElementArchetype.Factory.Text(24, 26, "From Instancer"),
                    NodeElementArchetype.Factory.Output(3, "Generated", typeof(Float3), 64),
                    NodeElementArchetype.Factory.Output(4, "Normal", typeof(Float3), 65),
                    NodeElementArchetype.Factory.Output(5, "UV", typeof(Float3), 66),
                    NodeElementArchetype.Factory.Output(6, "Object", typeof(Float3), 67),
                    NodeElementArchetype.Factory.Output(7, "Camera", typeof(Float3), 68),
                    NodeElementArchetype.Factory.Output(8, "Window", typeof(Float3), 69),
                    NodeElementArchetype.Factory.Output(9, "Reflection", typeof(Float3), 70),
                }
            },
            new NodeArchetype
            {
                TypeID=2017, Title="UV Map", SubTitle="Blender 5.3", Flags=NodeFlags.MaterialGraph,
                Description="Blender 5.3 UV Map. Renderer support: named UV and instancer bindings. Unsupported inputs report a compilation diagnostic; no substitute values are emitted.", Tag=new BlenderInputContract("ShaderNodeUVMap", "named UV and instancer bindings"),
                Size=new Float2(294, 120), DefaultValues=new object[] { false, "", 0, 0, 0, 0 },
                Create=(id, context, arch, group)=>new BlenderInputNode(id, context, arch, group),
                Elements=new[]
                {
                    NodeElementArchetype.Factory.Bool(0, 0, 0),
                    NodeElementArchetype.Factory.Text(24, 0, "From Instancer"),
                    NodeElementArchetype.Factory.Text(0, 26, "UV Map"),
                    NodeElementArchetype.Factory.TextBox(72, 26, 202, 20, 1, false),
                    NodeElementArchetype.Factory.Output(3, "UV", typeof(Float3), 64),
                }
            },
            new NodeArchetype
            {
                TypeID=2019, Title="Volume Info", SubTitle="Blender 5.3", Flags=NodeFlags.MaterialGraph,
                Description="Blender 5.3 Volume Info. Renderer support: volume grid attributes. Unsupported inputs report a compilation diagnostic; no substitute values are emitted.", Tag=new BlenderInputContract("ShaderNodeVolumeInfo", "volume grid attributes"),
                Size=new Float2(294, 144), DefaultValues=new object[] { 0, 0, 0, 0, 0, 0 },
                Create=(id, context, arch, group)=>new BlenderInputNode(id, context, arch, group),
                Elements=new[]
                {
                    NodeElementArchetype.Factory.Output(1, "Color", typeof(Color), 64),
                    NodeElementArchetype.Factory.Output(2, "Density", typeof(float), 65),
                    NodeElementArchetype.Factory.Output(3, "Flame", typeof(float), 66),
                    NodeElementArchetype.Factory.Output(4, "Temperature", typeof(float), 67),
                }
            },
            new NodeArchetype
            {
                TypeID=2020, Title="Wireframe", SubTitle="Blender 5.3", Flags=NodeFlags.MaterialGraph,
                Description="Antialiased triangle edges. Size is in screen pixels with Pixel Size enabled, otherwise world centimetres. Requires mesh surface rendering and geometry shader support.", Tag=new BlenderInputContract("ShaderNodeWireframe", "triangle barycentrics"),
                Size=new Float2(294, 96), DefaultValues=new object[] { false, 0, 0, 0, 0, 0, 0.01f },
                Create=(id, context, arch, group)=>new BlenderInputNode(id, context, arch, group),
                Elements=new[]
                {
                    NodeElementArchetype.Factory.Bool(0, 0, 0),
                    NodeElementArchetype.Factory.Text(24, 0, "Pixel Size"),
                    NodeElementArchetype.Factory.Input(2, "Size", true, typeof(float), 0, 6),
                    NodeElementArchetype.Factory.Output(2, "Factor", typeof(float), 64),
                }
            },
            new NodeArchetype
            {
                TypeID=2100, Title="Boolean", SubTitle="Blender 5.3", Flags=NodeFlags.MaterialGraph,
                Description="Blender 5.3 Boolean.", Tag=new BlenderInputContract("FunctionNodeInputBool", ""),
                Size=new Float2(294, 96), DefaultValues=new object[] { 0, 0, 0, 0, 0, 0, false },
                Create=(id, context, arch, group)=>new BlenderInputNode(id, context, arch, group),
                Elements=new[]
                {
                    NodeElementArchetype.Factory.Input(1, "Boolean", true, typeof(bool), 0, 6),
                    NodeElementArchetype.Factory.Bool(0, 0, 6),
                    NodeElementArchetype.Factory.Output(1, "Boolean", typeof(bool), 64),
                }
            },
            new NodeArchetype
            {
                TypeID=2013, Title="Color", SubTitle="Blender 5.3", Flags=NodeFlags.MaterialGraph,
                Description="Blender 5.3 Color.", Tag=new BlenderInputContract("ShaderNodeRGB", ""),
                Size=new Float2(294, 96), DefaultValues=new object[] { 0, 0, 0, 0, 0, 0, new Color(0.5f, 0.5f, 0.5f, 1.0f) },
                Create=(id, context, arch, group)=>new BlenderInputNode(id, context, arch, group),
                Elements=new[]
                {
                    NodeElementArchetype.Factory.Input(1, "Color", true, typeof(Color), 0, 6),
                    NodeElementArchetype.Factory.Color(0, 0, 6),
                    NodeElementArchetype.Factory.Output(1, "Color", typeof(Color), 64),
                }
            },
            new NodeArchetype
            {
                TypeID=2101, Title="Integer", SubTitle="Blender 5.3", Flags=NodeFlags.MaterialGraph,
                Description="Blender 5.3 Integer.", Tag=new BlenderInputContract("FunctionNodeInputInt", ""),
                Size=new Float2(294, 96), DefaultValues=new object[] { 0, 0, 0, 0, 0, 0, 0 },
                Create=(id, context, arch, group)=>new BlenderInputNode(id, context, arch, group),
                Elements=new[]
                {
                    NodeElementArchetype.Factory.Input(1, "Integer", true, typeof(int), 0, 6),
                    NodeElementArchetype.Factory.Integer(0, 0, 6),
                    NodeElementArchetype.Factory.Output(1, "Integer", typeof(int), 64),
                }
            },
            new NodeArchetype
            {
                TypeID=2018, Title="Value", SubTitle="Blender 5.3", Flags=NodeFlags.MaterialGraph,
                Description="Blender 5.3 Value.", Tag=new BlenderInputContract("ShaderNodeValue", ""),
                Size=new Float2(294, 96), DefaultValues=new object[] { 0, 0, 0, 0, 0, 0, 0.0f },
                Create=(id, context, arch, group)=>new BlenderInputNode(id, context, arch, group),
                Elements=new[]
                {
                    NodeElementArchetype.Factory.Input(1, "Value", true, typeof(float), 0, 6),
                    NodeElementArchetype.Factory.Float(0, 0, 6),
                    NodeElementArchetype.Factory.Output(1, "Value", typeof(float), 64),
                }
            },
            new NodeArchetype
            {
                TypeID=2104, Title="Vector", SubTitle="Blender 5.3", Flags=NodeFlags.MaterialGraph,
                Description="Blender 5.3 Vector.", Tag=new BlenderInputContract("FunctionNodeInputVector", ""),
                Size=new Float2(294, 96), DefaultValues=new object[] { 0, 0, 0, 0, 0, 0, new Float3(0.0f, 0.0f, 0.0f) },
                Create=(id, context, arch, group)=>new BlenderInputNode(id, context, arch, group),
                Elements=new[]
                {
                    NodeElementArchetype.Factory.Input(1, "Vector", true, typeof(Float3), 0, 6),
                    NodeElementArchetype.Factory.Vector_X(0, 0, 6),
                    NodeElementArchetype.Factory.Vector_Y(90, 0, 6),
                    NodeElementArchetype.Factory.Vector_Z(180, 0, 6),
                    NodeElementArchetype.Factory.Output(1, "Vector", typeof(Float3), 64),
                }
            },
            new NodeArchetype
            {
                TypeID=2110, Title="Platform", SubTitle="Renderer", Flags=NodeFlags.MaterialGraph,
                Create=(id,context,arch,group)=>new BlenderInputNode(id,context,arch,group),
                Description="Target platform enum used by Compile Time switches. Values follow FlaxEngine.PlatformType. Cooking uses the target platform, not the editor host.",
                Size=new Float2(294, 72), DefaultValues=new object[] { 0, 0, 0, 0, 0, 0 },
                Elements=new[] { NodeElementArchetype.Factory.Output(0, "Platform", typeof(int), 64) },
            },
        };

        internal static IEnumerable<GroupArchetype> CreateGroups()
        {
            var constants = new ushort[] { 2100, 2013, 2101, 2018, 2104 };
            yield return new GroupArchetype { GroupID=1, Name="Input / Constant", Color=new Color(145,65,90), Archetypes=Nodes.Where(n=>constants.Contains(n.TypeID)) };
            yield return new GroupArchetype { GroupID=1, Name="Input", Color=new Color(145,65,90), Archetypes=Nodes.Where(n=>!constants.Contains(n.TypeID)) };
            var attribute = (NodeArchetype)Parameters.Nodes.First(n=>n.TypeID==1).Clone();
            attribute.Title = "Attribute";
            attribute.SubTitle = "Material parameter";
            attribute.AlternativeTitles = new[] { "Get Parameter" };
            attribute.Description = "Read a material parameter. Select an existing parameter; sockets follow its declared type. Uses the existing parameter identity, bindings and rename/undo handling.";
            attribute.Tag = new BlenderInputContract("ShaderNodeAttribute", "");
            yield return new GroupArchetype { GroupID=6, Name="Input", Color=new Color(145,65,90), Archetypes=new[] { attribute } };
        }
    }
}
