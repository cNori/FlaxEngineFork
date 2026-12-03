// Copyright (c) Wojciech Figat. All rights reserved.
// Socket names, defaults and operation identifiers match Blender 4.2.
// Implementations are independent; saved compatibility nodes keep their IDs.
using System;
using System.Collections.Generic;
using System.Linq;
using FlaxEngine;
namespace FlaxEditor.Surface.Archetypes
{
    internal static class BlenderNodes
    {
        internal static readonly NodeArchetype[] Nodes = {
            new NodeArchetype
            {
                TypeID=2048, Title="Brightness/Contrast", SubTitle="Blender", Flags=NodeFlags.MaterialGraph,
                Description="Blender 4.2 Brightness/Contrast. Numeric socket defaults support live preview without recompilation.",
                Size=new Float2(290,120), DefaultValues=new object[] { 0,0,0,0,0,0,new Color(1.0f,1.0f,1.0f,1.0f),0.0f,0.0f },
                Create=(id,context,archetype,group)=>new BlenderUtilityNode(id,context,archetype,group),
                Elements=new[] { NodeElementArchetype.Factory.Input(1,"Color",true,typeof(Color),0,6),NodeElementArchetype.Factory.Input(2,"Bright",true,typeof(float),1,7),NodeElementArchetype.Factory.Input(3,"Contrast",true,typeof(float),2,8),NodeElementArchetype.Factory.Output(1,"Color",typeof(Color),64), }
            },
            new NodeArchetype
            {
                TypeID=2049, Title="Gamma", SubTitle="Blender", Flags=NodeFlags.MaterialGraph,
                Description="Blender 4.2 Gamma. Numeric socket defaults support live preview without recompilation.",
                Size=new Float2(290,96), DefaultValues=new object[] { 0,0,0,0,0,0,new Color(1.0f,1.0f,1.0f,1.0f),1.0f },
                Create=(id,context,archetype,group)=>new BlenderUtilityNode(id,context,archetype,group),
                Elements=new[] { NodeElementArchetype.Factory.Input(1,"Color",true,typeof(Color),0,6),NodeElementArchetype.Factory.Input(2,"Gamma",true,typeof(float),1,7),NodeElementArchetype.Factory.Output(1,"Color",typeof(Color),64), }
            },
            new NodeArchetype
            {
                TypeID=2050, Title="Hue/Saturation/Value", SubTitle="Blender", Flags=NodeFlags.MaterialGraph,
                Description="Blender 4.2 Hue/Saturation/Value. Numeric socket defaults support live preview without recompilation.",
                Size=new Float2(290,168), DefaultValues=new object[] { 0,0,0,0,0,0,0.5f,1.0f,1.0f,1.0f,new Color(0.800000011920929f,0.800000011920929f,0.800000011920929f,1.0f) },
                Create=(id,context,archetype,group)=>new BlenderUtilityNode(id,context,archetype,group),
                Elements=new[] { NodeElementArchetype.Factory.Input(1,"Hue",true,typeof(float),0,6),NodeElementArchetype.Factory.Input(2,"Saturation",true,typeof(float),1,7),NodeElementArchetype.Factory.Input(3,"Value",true,typeof(float),2,8),NodeElementArchetype.Factory.Input(4,"Fac",true,typeof(float),3,9),NodeElementArchetype.Factory.Input(5,"Color",true,typeof(Color),4,10),NodeElementArchetype.Factory.Output(1,"Color",typeof(Color),64), }
            },
            new NodeArchetype
            {
                TypeID=2051, Title="Invert Color", SubTitle="Blender", Flags=NodeFlags.MaterialGraph,
                Description="Blender 4.2 Invert Color. Numeric socket defaults support live preview without recompilation.",
                Size=new Float2(290,96), DefaultValues=new object[] { 0,0,0,0,0,0,1.0f,new Color(0.0f,0.0f,0.0f,1.0f) },
                Create=(id,context,archetype,group)=>new BlenderUtilityNode(id,context,archetype,group),
                Elements=new[] { NodeElementArchetype.Factory.Input(1,"Fac",true,typeof(float),0,6),NodeElementArchetype.Factory.Input(2,"Color",true,typeof(Color),1,7),NodeElementArchetype.Factory.Output(1,"Color",typeof(Color),64), }
            },
            new NodeArchetype
            {
                TypeID=2053, Title="Mix", SubTitle="Blender", Flags=NodeFlags.MaterialGraph,
                Description="Blender 4.2 Mix. Numeric socket defaults support live preview without recompilation.",
                Size=new Float2(290,408), DefaultValues=new object[] { 2,0,0,true,false,0,0.5f,new Float3(0.5f,0.5f,0.5f),0.0f,0.0f,new Float3(0.0f,0.0f,0.0f),new Float3(0.0f,0.0f,0.0f),new Color(0.5f,0.5f,0.5f,1.0f),new Color(0.5f,0.5f,0.5f,1.0f),new Float3(0.0f,0.0f,0.0f),new Float3(0.0f,0.0f,0.0f) },
                Create=(id,context,archetype,group)=>new BlenderUtilityNode(id,context,archetype,group),
                Elements=new[] { NodeElementArchetype.Factory.Text(0,0,"Data type"),NodeElementArchetype.Factory.ComboBox(105,0,165,0,new[] {"Float","Vector","Rgba","Rotation"}),NodeElementArchetype.Factory.Text(0,26,"Factor mode"),NodeElementArchetype.Factory.ComboBox(105,26,165,1,new[] {"Uniform","Non Uniform"}),NodeElementArchetype.Factory.Text(0,52,"Blend type"),NodeElementArchetype.Factory.ComboBox(105,52,165,2,new[] {"Mix","Darken","Multiply","Burn","Lighten","Screen","Dodge","Add","Overlay","Soft Light","Linear Light","Difference","Exclusion","Subtract","Divide","Hue","Saturation","Color","Value"}),NodeElementArchetype.Factory.Bool(0,78,3),NodeElementArchetype.Factory.Text(24,78,"Clamp factor"),NodeElementArchetype.Factory.Bool(0,104,4),NodeElementArchetype.Factory.Text(24,104,"Clamp result"),NodeElementArchetype.Factory.Input(6,"Factor",true,typeof(float),0,6),NodeElementArchetype.Factory.Input(7,"Factor",true,typeof(Float3),1,7),NodeElementArchetype.Factory.Input(8,"A",true,typeof(float),2,8),NodeElementArchetype.Factory.Input(9,"B",true,typeof(float),3,9),NodeElementArchetype.Factory.Input(10,"A",true,typeof(Float3),4,10),NodeElementArchetype.Factory.Input(11,"B",true,typeof(Float3),5,11),NodeElementArchetype.Factory.Input(12,"A",true,typeof(Color),6,12),NodeElementArchetype.Factory.Input(13,"B",true,typeof(Color),7,13),NodeElementArchetype.Factory.Input(14,"A",true,typeof(Float3),8,14),NodeElementArchetype.Factory.Input(15,"B",true,typeof(Float3),9,15),NodeElementArchetype.Factory.Output(6,"Result",typeof(float),64),NodeElementArchetype.Factory.Output(7,"Result",typeof(Float3),65),NodeElementArchetype.Factory.Output(8,"Result",typeof(Color),66),NodeElementArchetype.Factory.Output(9,"Result",typeof(Float3),67), }
            },
            new NodeArchetype
            {
                TypeID=2055, Title="Blackbody", SubTitle="Blender", Flags=NodeFlags.MaterialGraph,
                Description="Blender 4.2 Blackbody. Numeric socket defaults support live preview without recompilation.",
                Size=new Float2(290,72), DefaultValues=new object[] { 0,0,0,0,0,0,1500.0f },
                Create=(id,context,archetype,group)=>new BlenderUtilityNode(id,context,archetype,group),
                Elements=new[] { NodeElementArchetype.Factory.Input(1,"Temperature",true,typeof(float),0,6),NodeElementArchetype.Factory.Output(1,"Color",typeof(Color),64), }
            },
            new NodeArchetype
            {
                TypeID=2056, Title="Clamp", SubTitle="Blender", Flags=NodeFlags.MaterialGraph,
                Description="Blender 4.2 Clamp. Numeric socket defaults support live preview without recompilation.",
                Size=new Float2(290,144), DefaultValues=new object[] { 0,0,0,0,0,0,1.0f,0.0f,1.0f },
                Create=(id,context,archetype,group)=>new BlenderUtilityNode(id,context,archetype,group),
                Elements=new[] { NodeElementArchetype.Factory.Text(0,0,"Clamp type"),NodeElementArchetype.Factory.ComboBox(105,0,165,0,new[] {"Minmax","Range"}),NodeElementArchetype.Factory.Input(2,"Value",true,typeof(float),0,6),NodeElementArchetype.Factory.Input(3,"Min",true,typeof(float),1,7),NodeElementArchetype.Factory.Input(4,"Max",true,typeof(float),2,8),NodeElementArchetype.Factory.Output(2,"Result",typeof(float),64), }
            },
            new NodeArchetype
            {
                TypeID=2058, Title="Combine Color", SubTitle="Blender", Flags=NodeFlags.MaterialGraph,
                Description="Blender 4.2 Combine Color. Numeric socket defaults support live preview without recompilation.",
                Size=new Float2(290,144), DefaultValues=new object[] { 0,0,0,0,0,0,0.0f,0.0f,0.0f },
                Create=(id,context,archetype,group)=>new BlenderUtilityNode(id,context,archetype,group),
                Elements=new[] { NodeElementArchetype.Factory.Text(0,0,"Mode"),NodeElementArchetype.Factory.ComboBox(105,0,165,0,new[] {"Rgb","Hsv","Hsl"}),NodeElementArchetype.Factory.Input(2,"Red",true,typeof(float),0,6),NodeElementArchetype.Factory.Input(3,"Green",true,typeof(float),1,7),NodeElementArchetype.Factory.Input(4,"Blue",true,typeof(float),2,8),NodeElementArchetype.Factory.Output(2,"Color",typeof(Color),64), }
            },
            new NodeArchetype
            {
                TypeID=2059, Title="Combine XYZ", SubTitle="Blender", Flags=NodeFlags.MaterialGraph,
                Description="Blender 4.2 Combine XYZ. Numeric socket defaults support live preview without recompilation.",
                Size=new Float2(290,120), DefaultValues=new object[] { 0,0,0,0,0,0,0.0f,0.0f,0.0f },
                Create=(id,context,archetype,group)=>new BlenderUtilityNode(id,context,archetype,group),
                Elements=new[] { NodeElementArchetype.Factory.Input(1,"X",true,typeof(float),0,6),NodeElementArchetype.Factory.Input(2,"Y",true,typeof(float),1,7),NodeElementArchetype.Factory.Input(3,"Z",true,typeof(float),2,8),NodeElementArchetype.Factory.Output(1,"Vector",typeof(Float3),64), }
            },
            new NodeArchetype
            {
                TypeID=2061, Title="Map Range", SubTitle="Blender", Flags=NodeFlags.MaterialGraph,
                Description="Blender 4.2 Map Range. Numeric socket defaults support live preview without recompilation.",
                Size=new Float2(290,408), DefaultValues=new object[] { 0,0,true,0,0,0,1.0f,0.0f,1.0f,0.0f,1.0f,4.0f,new Float3(0.0f,0.0f,0.0f),new Float3(0.0f,0.0f,0.0f),new Float3(1.0f,1.0f,1.0f),new Float3(0.0f,0.0f,0.0f),new Float3(1.0f,1.0f,1.0f),new Float3(4.0f,4.0f,4.0f) },
                Create=(id,context,archetype,group)=>new BlenderUtilityNode(id,context,archetype,group),
                Elements=new[] { NodeElementArchetype.Factory.Text(0,0,"Interpolation type"),NodeElementArchetype.Factory.ComboBox(105,0,165,0,new[] {"Linear","Stepped","Smoothstep","Smootherstep"}),NodeElementArchetype.Factory.Text(0,26,"Data type"),NodeElementArchetype.Factory.ComboBox(105,26,165,1,new[] {"Float","Float Vector"}),NodeElementArchetype.Factory.Bool(0,52,2),NodeElementArchetype.Factory.Text(24,52,"Clamp"),NodeElementArchetype.Factory.Input(4,"Value",true,typeof(float),0,6),NodeElementArchetype.Factory.Input(5,"From Min",true,typeof(float),1,7),NodeElementArchetype.Factory.Input(6,"From Max",true,typeof(float),2,8),NodeElementArchetype.Factory.Input(7,"To Min",true,typeof(float),3,9),NodeElementArchetype.Factory.Input(8,"To Max",true,typeof(float),4,10),NodeElementArchetype.Factory.Input(9,"Steps",true,typeof(float),5,11),NodeElementArchetype.Factory.Input(10,"Vector",true,typeof(Float3),6,12),NodeElementArchetype.Factory.Input(11,"From Min",true,typeof(Float3),7,13),NodeElementArchetype.Factory.Input(12,"From Max",true,typeof(Float3),8,14),NodeElementArchetype.Factory.Input(13,"To Min",true,typeof(Float3),9,15),NodeElementArchetype.Factory.Input(14,"To Max",true,typeof(Float3),10,16),NodeElementArchetype.Factory.Input(15,"Steps",true,typeof(Float3),11,17),NodeElementArchetype.Factory.Output(4,"Result",typeof(float),64),NodeElementArchetype.Factory.Output(5,"Vector",typeof(Float3),65), }
            },
            new NodeArchetype
            {
                TypeID=2062, Title="Math", SubTitle="Blender", Flags=NodeFlags.MaterialGraph,
                Description="Blender 4.2 Math. Numeric socket defaults support live preview without recompilation.",
                Size=new Float2(290,168), DefaultValues=new object[] { 0,false,0,0,0,0,0.5f,0.5f,0.5f },
                Create=(id,context,archetype,group)=>new BlenderUtilityNode(id,context,archetype,group),
                Elements=new[] { NodeElementArchetype.Factory.Text(0,0,"Operation"),NodeElementArchetype.Factory.ComboBox(105,0,165,0,new[] {"Add","Subtract","Multiply","Divide","Multiply Add","Power","Logarithm","Sqrt","Inverse Sqrt","Absolute","Exponent","Minimum","Maximum","Less Than","Greater Than","Sign","Compare","Smooth Min","Smooth Max","Round","Floor","Ceil","Trunc","Fract","Modulo","Floored Modulo","Wrap","Snap","Pingpong","Sine","Cosine","Tangent","Arcsine","Arccosine","Arctangent","Arctan2","Sinh","Cosh","Tanh","Radians","Degrees"}),NodeElementArchetype.Factory.Bool(0,26,1),NodeElementArchetype.Factory.Text(24,26,"Use clamp"),NodeElementArchetype.Factory.Input(3,"Value",true,typeof(float),0,6),NodeElementArchetype.Factory.Input(4,"Value",true,typeof(float),1,7),NodeElementArchetype.Factory.Input(5,"Value",true,typeof(float),2,8),NodeElementArchetype.Factory.Output(3,"Value",typeof(float),64), }
            },
            new NodeArchetype
            {
                TypeID=2064, Title="RGB to BW", SubTitle="Blender", Flags=NodeFlags.MaterialGraph,
                Description="Blender 4.2 RGB to BW. Numeric socket defaults support live preview without recompilation.",
                Size=new Float2(290,72), DefaultValues=new object[] { 0,0,0,0,0,0,new Color(0.5f,0.5f,0.5f,1.0f) },
                Create=(id,context,archetype,group)=>new BlenderUtilityNode(id,context,archetype,group),
                Elements=new[] { NodeElementArchetype.Factory.Input(1,"Color",true,typeof(Color),0,6),NodeElementArchetype.Factory.Output(1,"Val",typeof(float),64), }
            },
            new NodeArchetype
            {
                TypeID=2065, Title="Separate Color", SubTitle="Blender", Flags=NodeFlags.MaterialGraph,
                Description="Blender 4.2 Separate Color. Numeric socket defaults support live preview without recompilation.",
                Size=new Float2(290,144), DefaultValues=new object[] { 0,0,0,0,0,0,new Color(0.800000011920929f,0.800000011920929f,0.800000011920929f,1.0f) },
                Create=(id,context,archetype,group)=>new BlenderUtilityNode(id,context,archetype,group),
                Elements=new[] { NodeElementArchetype.Factory.Text(0,0,"Mode"),NodeElementArchetype.Factory.ComboBox(105,0,165,0,new[] {"Rgb","Hsv","Hsl"}),NodeElementArchetype.Factory.Input(2,"Color",true,typeof(Color),0,6),NodeElementArchetype.Factory.Output(2,"Red",typeof(float),64),NodeElementArchetype.Factory.Output(3,"Green",typeof(float),65),NodeElementArchetype.Factory.Output(4,"Blue",typeof(float),66), }
            },
            new NodeArchetype
            {
                TypeID=2066, Title="Separate XYZ", SubTitle="Blender", Flags=NodeFlags.MaterialGraph,
                Description="Blender 4.2 Separate XYZ. Numeric socket defaults support live preview without recompilation.",
                Size=new Float2(290,120), DefaultValues=new object[] { 0,0,0,0,0,0,new Float3(0.0f,0.0f,0.0f) },
                Create=(id,context,archetype,group)=>new BlenderUtilityNode(id,context,archetype,group),
                Elements=new[] { NodeElementArchetype.Factory.Input(1,"Vector",true,typeof(Float3),0,6),NodeElementArchetype.Factory.Output(1,"X",typeof(float),64),NodeElementArchetype.Factory.Output(2,"Y",typeof(float),65),NodeElementArchetype.Factory.Output(3,"Z",typeof(float),66), }
            },
            new NodeArchetype
            {
                TypeID=2068, Title="Vector Math", SubTitle="Blender", Flags=NodeFlags.MaterialGraph,
                Description="Blender 4.2 Vector Math. Numeric socket defaults support live preview without recompilation.",
                Size=new Float2(290,168), DefaultValues=new object[] { 0,0,0,0,0,0,new Float3(0.0f,0.0f,0.0f),new Float3(0.0f,0.0f,0.0f),new Float3(0.0f,0.0f,0.0f),1.0f },
                Create=(id,context,archetype,group)=>new BlenderUtilityNode(id,context,archetype,group),
                Elements=new[] { NodeElementArchetype.Factory.Text(0,0,"Operation"),NodeElementArchetype.Factory.ComboBox(105,0,165,0,new[] {"Add","Subtract","Multiply","Divide","Multiply Add","Cross Product","Project","Reflect","Refract","Faceforward","Dot Product","Distance","Length","Scale","Normalize","Absolute","Minimum","Maximum","Floor","Ceil","Fraction","Modulo","Wrap","Snap","Sine","Cosine","Tangent"}),NodeElementArchetype.Factory.Input(2,"Vector",true,typeof(Float3),0,6),NodeElementArchetype.Factory.Input(3,"Vector",true,typeof(Float3),1,7),NodeElementArchetype.Factory.Input(4,"Vector",true,typeof(Float3),2,8),NodeElementArchetype.Factory.Input(5,"Scale",true,typeof(float),3,9),NodeElementArchetype.Factory.Output(2,"Vector",typeof(Float3),64),NodeElementArchetype.Factory.Output(3,"Value",typeof(float),65), }
            },
            new NodeArchetype
            {
                TypeID=2069, Title="Wavelength", SubTitle="Blender", Flags=NodeFlags.MaterialGraph,
                Description="Blender 4.2 Wavelength. Numeric socket defaults support live preview without recompilation.",
                Size=new Float2(290,72), DefaultValues=new object[] { 0,0,0,0,0,0,500.0f },
                Create=(id,context,archetype,group)=>new BlenderUtilityNode(id,context,archetype,group),
                Elements=new[] { NodeElementArchetype.Factory.Input(1,"Wavelength",true,typeof(float),0,6),NodeElementArchetype.Factory.Output(1,"Color",typeof(Color),64), }
            },
            new NodeArchetype
            {
                TypeID=2070, Title="Brick Texture", SubTitle="Blender", Flags=NodeFlags.MaterialGraph,
                Description="Blender 4.2 Brick Texture. Numeric socket defaults support live preview without recompilation.",
                Size=new Float2(290,384), DefaultValues=new object[] { 0.5f,2,1.0f,2,0,0,new Float3(0.0f,0.0f,0.0f),new Color(0.800000011920929f,0.800000011920929f,0.800000011920929f,1.0f),new Color(0.20000000298023224f,0.20000000298023224f,0.20000000298023224f,1.0f),new Color(0.0f,0.0f,0.0f,1.0f),5.0f,0.019999999552965164f,0.10000000149011612f,0.0f,0.5f,0.25f },
                Create=(id,context,archetype,group)=>new BlenderUtilityNode(id,context,archetype,group),
                Elements=new[] { NodeElementArchetype.Factory.Text(0,0,"Offset"),NodeElementArchetype.Factory.Float(120,0,0),NodeElementArchetype.Factory.Input(0,"Offset",true,typeof(float),32,0),NodeElementArchetype.Factory.Text(0,26,"Offset frequency"),NodeElementArchetype.Factory.Integer(120,26,1),NodeElementArchetype.Factory.Input(0,"Offset frequency",true,typeof(int),33,1),NodeElementArchetype.Factory.Text(0,52,"Squash"),NodeElementArchetype.Factory.Float(120,52,2),NodeElementArchetype.Factory.Input(0,"Squash",true,typeof(float),34,2),NodeElementArchetype.Factory.Text(0,78,"Squash frequency"),NodeElementArchetype.Factory.Integer(120,78,3),NodeElementArchetype.Factory.Input(0,"Squash frequency",true,typeof(int),35,3),NodeElementArchetype.Factory.Input(5,"Vector",true,typeof(Float3),0,-1),NodeElementArchetype.Factory.Input(6,"Color1",true,typeof(Color),1,7),NodeElementArchetype.Factory.Input(7,"Color2",true,typeof(Color),2,8),NodeElementArchetype.Factory.Input(8,"Mortar",true,typeof(Color),3,9),NodeElementArchetype.Factory.Input(9,"Scale",true,typeof(float),4,10),NodeElementArchetype.Factory.Input(10,"Mortar Size",true,typeof(float),5,11),NodeElementArchetype.Factory.Input(11,"Mortar Smooth",true,typeof(float),6,12),NodeElementArchetype.Factory.Input(12,"Bias",true,typeof(float),7,13),NodeElementArchetype.Factory.Input(13,"Brick Width",true,typeof(float),8,14),NodeElementArchetype.Factory.Input(14,"Row Height",true,typeof(float),9,15),NodeElementArchetype.Factory.Output(5,"Color",typeof(Color),64),NodeElementArchetype.Factory.Output(6,"Fac",typeof(float),65), }
            },
            new NodeArchetype
            {
                TypeID=2071, Title="Checker Texture", SubTitle="Blender", Flags=NodeFlags.MaterialGraph,
                Description="Blender 4.2 Checker Texture. Numeric socket defaults support live preview without recompilation.",
                Size=new Float2(290,144), DefaultValues=new object[] { 0,0,0,0,0,0,new Float3(0.0f,0.0f,0.0f),new Color(0.800000011920929f,0.800000011920929f,0.800000011920929f,1.0f),new Color(0.20000000298023224f,0.20000000298023224f,0.20000000298023224f,1.0f),5.0f },
                Create=(id,context,archetype,group)=>new BlenderUtilityNode(id,context,archetype,group),
                Elements=new[] { NodeElementArchetype.Factory.Input(1,"Vector",true,typeof(Float3),0,-1),NodeElementArchetype.Factory.Input(2,"Color1",true,typeof(Color),1,7),NodeElementArchetype.Factory.Input(3,"Color2",true,typeof(Color),2,8),NodeElementArchetype.Factory.Input(4,"Scale",true,typeof(float),3,9),NodeElementArchetype.Factory.Output(1,"Color",typeof(Color),64),NodeElementArchetype.Factory.Output(2,"Fac",typeof(float),65), }
            },
            new NodeArchetype
            {
                TypeID=2073, Title="Gradient Texture", SubTitle="Blender", Flags=NodeFlags.MaterialGraph,
                Description="Blender 4.2 Gradient Texture. Numeric socket defaults support live preview without recompilation.",
                Size=new Float2(290,120), DefaultValues=new object[] { 0,0,0,0,0,0,new Float3(0.0f,0.0f,0.0f) },
                Create=(id,context,archetype,group)=>new BlenderUtilityNode(id,context,archetype,group),
                Elements=new[] { NodeElementArchetype.Factory.Text(0,0,"Gradient type"),NodeElementArchetype.Factory.ComboBox(105,0,165,0,new[] {"Linear","Quadratic","Easing","Diagonal","Spherical","Quadratic Sphere","Radial"}),NodeElementArchetype.Factory.Input(2,"Vector",true,typeof(Float3),0,-1),NodeElementArchetype.Factory.Output(2,"Color",typeof(Color),64),NodeElementArchetype.Factory.Output(3,"Fac",typeof(float),65), }
            },
            new NodeArchetype
            {
                TypeID=2076, Title="Magic Texture", SubTitle="Blender", Flags=NodeFlags.MaterialGraph,
                Description="Blender 4.2 Magic Texture. Numeric socket defaults support live preview without recompilation.",
                Size=new Float2(290,144), DefaultValues=new object[] { 2,0,0,0,0,0,new Float3(0.0f,0.0f,0.0f),5.0f,1.0f },
                Create=(id,context,archetype,group)=>new BlenderUtilityNode(id,context,archetype,group),
                Elements=new[] { NodeElementArchetype.Factory.Text(0,0,"Depth"),NodeElementArchetype.Factory.ComboBox(105,0,165,0,new[] {"0","1","2","3","4","5","6","7","8","9","10"}),NodeElementArchetype.Factory.Input(2,"Vector",true,typeof(Float3),0,-1),NodeElementArchetype.Factory.Input(3,"Scale",true,typeof(float),1,7),NodeElementArchetype.Factory.Input(4,"Distortion",true,typeof(float),2,8),NodeElementArchetype.Factory.Output(2,"Color",typeof(Color),64),NodeElementArchetype.Factory.Output(3,"Fac",typeof(float),65), }
            },
            new NodeArchetype
            {
                TypeID=2077, Title="Noise Texture", SubTitle="Blender", Flags=NodeFlags.MaterialGraph,
                Description="Blender 4.2 Noise Texture. Numeric socket defaults support live preview without recompilation.",
                Size=new Float2(290,336), DefaultValues=new object[] { 2,3,true,0,0,0,new Float3(0.0f,0.0f,0.0f),0.0f,5.0f,2.0f,0.5f,2.0f,0.0f,1.0f,0.0f },
                Create=(id,context,archetype,group)=>new BlenderUtilityNode(id,context,archetype,group),
                Elements=new[] { NodeElementArchetype.Factory.Text(0,0,"Noise dimensions"),NodeElementArchetype.Factory.ComboBox(105,0,165,0,new[] {"1D","2D","3D","4D"}),NodeElementArchetype.Factory.Text(0,26,"Noise type"),NodeElementArchetype.Factory.ComboBox(105,26,165,1,new[] {"Multifractal","Ridged Multifractal","Hybrid Multifractal","Fbm","Hetero Terrain"}),NodeElementArchetype.Factory.Bool(0,52,2),NodeElementArchetype.Factory.Text(24,52,"Normalize"),NodeElementArchetype.Factory.Input(4,"Vector",true,typeof(Float3),0,-1),NodeElementArchetype.Factory.Input(5,"W",true,typeof(float),1,7),NodeElementArchetype.Factory.Input(6,"Scale",true,typeof(float),2,8),NodeElementArchetype.Factory.Input(7,"Detail",true,typeof(float),3,9),NodeElementArchetype.Factory.Input(8,"Roughness",true,typeof(float),4,10),NodeElementArchetype.Factory.Input(9,"Lacunarity",true,typeof(float),5,11),NodeElementArchetype.Factory.Input(10,"Offset",true,typeof(float),6,12),NodeElementArchetype.Factory.Input(11,"Gain",true,typeof(float),7,13),NodeElementArchetype.Factory.Input(12,"Distortion",true,typeof(float),8,14),NodeElementArchetype.Factory.Output(4,"Fac",typeof(float),64),NodeElementArchetype.Factory.Output(5,"Color",typeof(Color),65), }
            },
            new NodeArchetype
            {
                TypeID=2080, Title="Voronoi Texture", SubTitle="Blender", Flags=NodeFlags.MaterialGraph,
                Description="Blender 4.2 Voronoi Texture. Numeric socket defaults support live preview without recompilation.",
                Size=new Float2(290,360), DefaultValues=new object[] { 2,0,0,false,0,0,new Float3(0.0f,0.0f,0.0f),0.0f,5.0f,0.0f,0.5f,2.0f,1.0f,0.5f,1.0f },
                Create=(id,context,archetype,group)=>new BlenderUtilityNode(id,context,archetype,group),
                Elements=new[] { NodeElementArchetype.Factory.Text(0,0,"Voronoi dimensions"),NodeElementArchetype.Factory.ComboBox(105,0,165,0,new[] {"1D","2D","3D","4D"}),NodeElementArchetype.Factory.Text(0,26,"Distance"),NodeElementArchetype.Factory.ComboBox(105,26,165,1,new[] {"Euclidean","Manhattan","Chebychev","Minkowski"}),NodeElementArchetype.Factory.Text(0,52,"Feature"),NodeElementArchetype.Factory.ComboBox(105,52,165,2,new[] {"F1","F2","Smooth F1","Distance To Edge","N Sphere Radius"}),NodeElementArchetype.Factory.Bool(0,78,3),NodeElementArchetype.Factory.Text(24,78,"Normalize"),NodeElementArchetype.Factory.Input(5,"Vector",true,typeof(Float3),0,-1),NodeElementArchetype.Factory.Input(6,"W",true,typeof(float),1,7),NodeElementArchetype.Factory.Input(7,"Scale",true,typeof(float),2,8),NodeElementArchetype.Factory.Input(8,"Detail",true,typeof(float),3,9),NodeElementArchetype.Factory.Input(9,"Roughness",true,typeof(float),4,10),NodeElementArchetype.Factory.Input(10,"Lacunarity",true,typeof(float),5,11),NodeElementArchetype.Factory.Input(11,"Smoothness",true,typeof(float),6,12),NodeElementArchetype.Factory.Input(12,"Exponent",true,typeof(float),7,13),NodeElementArchetype.Factory.Input(13,"Randomness",true,typeof(float),8,14),NodeElementArchetype.Factory.Output(5,"Distance",typeof(float),64),NodeElementArchetype.Factory.Output(6,"Color",typeof(Color),65),NodeElementArchetype.Factory.Output(7,"Position",typeof(Float3),66),NodeElementArchetype.Factory.Output(8,"W",typeof(float),67),NodeElementArchetype.Factory.Output(9,"Radius",typeof(float),68), }
            },
            new NodeArchetype
            {
                TypeID=2081, Title="Wave Texture", SubTitle="Blender", Flags=NodeFlags.MaterialGraph,
                Description="Blender 4.2 Wave Texture. Numeric socket defaults support live preview without recompilation.",
                Size=new Float2(290,312), DefaultValues=new object[] { 0,0,0,0,0,0,new Float3(0.0f,0.0f,0.0f),5.0f,0.0f,2.0f,1.0f,0.5f,0.0f },
                Create=(id,context,archetype,group)=>new BlenderUtilityNode(id,context,archetype,group),
                Elements=new[] { NodeElementArchetype.Factory.Text(0,0,"Wave type"),NodeElementArchetype.Factory.ComboBox(105,0,165,0,new[] {"Bands","Rings"}),NodeElementArchetype.Factory.Text(0,26,"Bands direction"),NodeElementArchetype.Factory.ComboBox(105,26,165,1,new[] {"X","Y","Z","Diagonal"}),NodeElementArchetype.Factory.Text(0,52,"Rings direction"),NodeElementArchetype.Factory.ComboBox(105,52,165,2,new[] {"X","Y","Z","Spherical"}),NodeElementArchetype.Factory.Text(0,78,"Wave profile"),NodeElementArchetype.Factory.ComboBox(105,78,165,3,new[] {"Sin","Saw","Tri"}),NodeElementArchetype.Factory.Input(5,"Vector",true,typeof(Float3),0,-1),NodeElementArchetype.Factory.Input(6,"Scale",true,typeof(float),1,7),NodeElementArchetype.Factory.Input(7,"Distortion",true,typeof(float),2,8),NodeElementArchetype.Factory.Input(8,"Detail",true,typeof(float),3,9),NodeElementArchetype.Factory.Input(9,"Detail Scale",true,typeof(float),4,10),NodeElementArchetype.Factory.Input(10,"Detail Roughness",true,typeof(float),5,11),NodeElementArchetype.Factory.Input(11,"Phase Offset",true,typeof(float),6,12),NodeElementArchetype.Factory.Output(5,"Color",typeof(Color),64),NodeElementArchetype.Factory.Output(6,"Fac",typeof(float),65), }
            },
            new NodeArchetype
            {
                TypeID=2082, Title="White Noise Texture", SubTitle="Blender", Flags=NodeFlags.MaterialGraph,
                Description="Blender 4.2 White Noise Texture. Numeric socket defaults support live preview without recompilation.",
                Size=new Float2(290,120), DefaultValues=new object[] { 2,0,0,0,0,0,new Float3(0.0f,0.0f,0.0f),0.0f },
                Create=(id,context,archetype,group)=>new BlenderUtilityNode(id,context,archetype,group),
                Elements=new[] { NodeElementArchetype.Factory.Text(0,0,"Noise dimensions"),NodeElementArchetype.Factory.ComboBox(105,0,165,0,new[] {"1D","2D","3D","4D"}),NodeElementArchetype.Factory.Input(2,"Vector",true,typeof(Float3),0,-1),NodeElementArchetype.Factory.Input(3,"W",true,typeof(float),1,7),NodeElementArchetype.Factory.Output(2,"Value",typeof(float),64),NodeElementArchetype.Factory.Output(3,"Color",typeof(Color),65), }
            },
            new NodeArchetype
            {
                TypeID=2083, Title="Bump", SubTitle="Blender", Flags=NodeFlags.MaterialGraph,
                Description="Blender 4.2 Bump. Numeric socket defaults support live preview without recompilation.",
                Size=new Float2(290,168), DefaultValues=new object[] { false,0,0,0,0,0,1.0f,1.0f,1.0f,new Float3(0.0f,0.0f,0.0f) },
                Create=(id,context,archetype,group)=>new BlenderUtilityNode(id,context,archetype,group),
                Elements=new[] { NodeElementArchetype.Factory.Bool(0,0,0),NodeElementArchetype.Factory.Text(24,0,"Invert"),NodeElementArchetype.Factory.Input(2,"Strength",true,typeof(float),0,6),NodeElementArchetype.Factory.Input(3,"Distance",true,typeof(float),1,7),NodeElementArchetype.Factory.Input(4,"Height",true,typeof(float),2,8),NodeElementArchetype.Factory.Input(5,"Normal",true,typeof(Float3),3,-1),NodeElementArchetype.Factory.Output(2,"Normal",typeof(Float3),64), }
            },
            new NodeArchetype
            {
                TypeID=2084, Title="Displacement", SubTitle="Blender", Flags=NodeFlags.MaterialGraph,
                Description="Blender 4.2 Displacement. Numeric socket defaults support live preview without recompilation.",
                Size=new Float2(290,168), DefaultValues=new object[] { 0,0,0,0,0,0,0.0f,0.5f,1.0f,new Float3(0.0f,0.0f,0.0f) },
                Create=(id,context,archetype,group)=>new BlenderUtilityNode(id,context,archetype,group),
                Elements=new[] { NodeElementArchetype.Factory.Text(0,0,"Space"),NodeElementArchetype.Factory.ComboBox(105,0,165,0,new[] {"Object","World"}),NodeElementArchetype.Factory.Input(2,"Height",true,typeof(float),0,6),NodeElementArchetype.Factory.Input(3,"Midlevel",true,typeof(float),1,7),NodeElementArchetype.Factory.Input(4,"Scale",true,typeof(float),2,8),NodeElementArchetype.Factory.Input(5,"Normal",true,typeof(Float3),3,-1),NodeElementArchetype.Factory.Output(2,"Displacement",typeof(Float3),64), }
            },
            new NodeArchetype
            {
                TypeID=2085, Title="Mapping", SubTitle="Blender", Flags=NodeFlags.MaterialGraph,
                Description="Blender 4.2 Mapping. Numeric socket defaults support live preview without recompilation.",
                Size=new Float2(290,168), DefaultValues=new object[] { 0,0,0,0,0,0,new Float3(0.0f,0.0f,0.0f),new Float3(0.0f,0.0f,0.0f),new Float3(0.0f,0.0f,0.0f),new Float3(1.0f,1.0f,1.0f) },
                Create=(id,context,archetype,group)=>new BlenderUtilityNode(id,context,archetype,group),
                Elements=new[] { NodeElementArchetype.Factory.Text(0,0,"Vector type"),NodeElementArchetype.Factory.ComboBox(105,0,165,0,new[] {"Point","Texture","Vector","Normal"}),NodeElementArchetype.Factory.Input(2,"Vector",true,typeof(Float3),0,6),NodeElementArchetype.Factory.Input(3,"Location",true,typeof(Float3),1,7),NodeElementArchetype.Factory.Input(4,"Rotation",true,typeof(Float3),2,8),NodeElementArchetype.Factory.Input(5,"Scale",true,typeof(Float3),3,9),NodeElementArchetype.Factory.Output(2,"Vector",typeof(Float3),64), }
            },
            new NodeArchetype
            {
                TypeID=2086, Title="Normal", SubTitle="Blender", Flags=NodeFlags.MaterialGraph,
                Description="Blender 4.2 Normal. Numeric socket defaults support live preview without recompilation.",
                Size=new Float2(290,96), DefaultValues=new object[] { 0,0,0,0,0,0,new Float3(0.0f,0.0f,1.0f),new Float3(0.0f,0.0f,1.0f) },
                Create=(id,context,archetype,group)=>new BlenderUtilityNode(id,context,archetype,group),
                Elements=new[] { NodeElementArchetype.Factory.Input(1,"Normal",true,typeof(Float3),0,6),NodeElementArchetype.Factory.Input(2,"Direction",true,typeof(Float3),1,7),NodeElementArchetype.Factory.Vector_X(0,0,7),NodeElementArchetype.Factory.Vector_Y(70,0,7),NodeElementArchetype.Factory.Vector_Z(140,0,7),NodeElementArchetype.Factory.Output(1,"Normal",typeof(Float3),64),NodeElementArchetype.Factory.Output(2,"Dot",typeof(float),65), }
            },
            new NodeArchetype
            {
                TypeID=2087, Title="Normal Map", SubTitle="Blender", Flags=NodeFlags.MaterialGraph,
                Description="Blender 4.2 Normal Map. Numeric socket defaults support live preview without recompilation.",
                Size=new Float2(290,120), DefaultValues=new object[] { 0,0,0,0,0,0,1.0f,new Color(0.5f,0.5f,1.0f,1.0f) },
                Create=(id,context,archetype,group)=>new BlenderUtilityNode(id,context,archetype,group),
                Elements=new[] { NodeElementArchetype.Factory.Text(0,0,"Space"),NodeElementArchetype.Factory.ComboBox(105,0,165,0,new[] {"Tangent","Object","World","Blender Object","Blender World"}),NodeElementArchetype.Factory.Input(2,"Strength",true,typeof(float),0,6),NodeElementArchetype.Factory.Input(3,"Color",true,typeof(Color),1,7),NodeElementArchetype.Factory.Output(2,"Normal",typeof(Float3),64), }
            },
            new NodeArchetype
            {
                TypeID=2089, Title="Vector Displacement", SubTitle="Blender", Flags=NodeFlags.MaterialGraph,
                Description="Blender 4.2 Vector Displacement. Numeric socket defaults support live preview without recompilation.",
                Size=new Float2(290,144), DefaultValues=new object[] { 0,0,0,0,0,0,new Color(0.800000011920929f,0.800000011920929f,0.800000011920929f,1.0f),0.0f,1.0f },
                Create=(id,context,archetype,group)=>new BlenderUtilityNode(id,context,archetype,group),
                Elements=new[] { NodeElementArchetype.Factory.Text(0,0,"Space"),NodeElementArchetype.Factory.ComboBox(105,0,165,0,new[] {"Tangent","Object","World"}),NodeElementArchetype.Factory.Input(2,"Vector",true,typeof(Color),0,6),NodeElementArchetype.Factory.Input(3,"Midlevel",true,typeof(float),1,7),NodeElementArchetype.Factory.Input(4,"Scale",true,typeof(float),2,8),NodeElementArchetype.Factory.Output(2,"Displacement",typeof(Float3),64), }
            },
            new NodeArchetype
            {
                TypeID=2090, Title="Vector Rotate", SubTitle="Blender", Flags=NodeFlags.MaterialGraph,
                Description="Blender 4.2 Vector Rotate. Numeric socket defaults support live preview without recompilation.",
                Size=new Float2(290,216), DefaultValues=new object[] { 0,false,0,0,0,0,new Float3(0.0f,0.0f,0.0f),new Float3(0.0f,0.0f,0.0f),new Float3(0.0f,0.0f,1.0f),0.0f,new Float3(0.0f,0.0f,0.0f) },
                Create=(id,context,archetype,group)=>new BlenderUtilityNode(id,context,archetype,group),
                Elements=new[] { NodeElementArchetype.Factory.Text(0,0,"Rotation type"),NodeElementArchetype.Factory.ComboBox(105,0,165,0,new[] {"Axis Angle","X Axis","Y Axis","Z Axis","Euler Xyz"}),NodeElementArchetype.Factory.Bool(0,26,1),NodeElementArchetype.Factory.Text(24,26,"Invert"),NodeElementArchetype.Factory.Input(3,"Vector",true,typeof(Float3),0,6),NodeElementArchetype.Factory.Input(4,"Center",true,typeof(Float3),1,7),NodeElementArchetype.Factory.Input(5,"Axis",true,typeof(Float3),2,8),NodeElementArchetype.Factory.Input(6,"Angle",true,typeof(float),3,9),NodeElementArchetype.Factory.Input(7,"Rotation",true,typeof(Float3),4,10),NodeElementArchetype.Factory.Output(3,"Vector",typeof(Float3),64), }
            },
            new NodeArchetype
            {
                TypeID=2091, Title="Vector Transform", SubTitle="Blender", Flags=NodeFlags.MaterialGraph,
                Description="Blender 4.2 Vector Transform. Numeric socket defaults support live preview without recompilation.",
                Size=new Float2(290,144), DefaultValues=new object[] { 1,0,1,0,0,0,new Float3(0.5f,0.5f,0.5f) },
                Create=(id,context,archetype,group)=>new BlenderUtilityNode(id,context,archetype,group),
                Elements=new[] { NodeElementArchetype.Factory.Text(0,0,"Vector type"),NodeElementArchetype.Factory.ComboBox(105,0,165,0,new[] {"Point","Vector","Normal"}),NodeElementArchetype.Factory.Text(0,26,"Convert from"),NodeElementArchetype.Factory.ComboBox(105,26,165,1,new[] {"World","Object","Camera"}),NodeElementArchetype.Factory.Text(0,52,"Convert to"),NodeElementArchetype.Factory.ComboBox(105,52,165,2,new[] {"World","Object","Camera"}),NodeElementArchetype.Factory.Input(4,"Vector",true,typeof(Float3),0,6),NodeElementArchetype.Factory.Output(4,"Vector",typeof(Float3),64), }
            },
            new NodeArchetype
            {
                TypeID=2063, Title="Mix", SubTitle="Blender", Flags=NodeFlags.MaterialGraph,
                Description="Blender 4.2 Mix. Numeric socket defaults support live preview without recompilation.",
                Size=new Float2(290,408), DefaultValues=new object[] { 0,0,0,true,false,0,0.5f,new Float3(0.5f,0.5f,0.5f),0.0f,0.0f,new Float3(0.0f,0.0f,0.0f),new Float3(0.0f,0.0f,0.0f),new Color(0.5f,0.5f,0.5f,1.0f),new Color(0.5f,0.5f,0.5f,1.0f),new Float3(0.0f,0.0f,0.0f),new Float3(0.0f,0.0f,0.0f) },
                Create=(id,context,archetype,group)=>new BlenderUtilityNode(id,context,archetype,group),
                Elements=new[] { NodeElementArchetype.Factory.Text(0,0,"Data type"),NodeElementArchetype.Factory.ComboBox(105,0,165,0,new[] {"Float","Vector","Rgba","Rotation"}),NodeElementArchetype.Factory.Text(0,26,"Factor mode"),NodeElementArchetype.Factory.ComboBox(105,26,165,1,new[] {"Uniform","Non Uniform"}),NodeElementArchetype.Factory.Text(0,52,"Blend type"),NodeElementArchetype.Factory.ComboBox(105,52,165,2,new[] {"Mix","Darken","Multiply","Burn","Lighten","Screen","Dodge","Add","Overlay","Soft Light","Linear Light","Difference","Exclusion","Subtract","Divide","Hue","Saturation","Color","Value"}),NodeElementArchetype.Factory.Bool(0,78,3),NodeElementArchetype.Factory.Text(24,78,"Clamp factor"),NodeElementArchetype.Factory.Bool(0,104,4),NodeElementArchetype.Factory.Text(24,104,"Clamp result"),NodeElementArchetype.Factory.Input(6,"Factor",true,typeof(float),0,6),NodeElementArchetype.Factory.Input(7,"Factor",true,typeof(Float3),1,7),NodeElementArchetype.Factory.Input(8,"A",true,typeof(float),2,8),NodeElementArchetype.Factory.Input(9,"B",true,typeof(float),3,9),NodeElementArchetype.Factory.Input(10,"A",true,typeof(Float3),4,10),NodeElementArchetype.Factory.Input(11,"B",true,typeof(Float3),5,11),NodeElementArchetype.Factory.Input(12,"A",true,typeof(Color),6,12),NodeElementArchetype.Factory.Input(13,"B",true,typeof(Color),7,13),NodeElementArchetype.Factory.Input(14,"A",true,typeof(Float3),8,14),NodeElementArchetype.Factory.Input(15,"B",true,typeof(Float3),9,15),NodeElementArchetype.Factory.Output(6,"Result",typeof(float),64),NodeElementArchetype.Factory.Output(7,"Result",typeof(Float3),65),NodeElementArchetype.Factory.Output(8,"Result",typeof(Color),66),NodeElementArchetype.Factory.Output(9,"Result",typeof(Float3),67), }
            },
        };
        internal static List<GroupArchetype> CreateGroups()
        {
            var groups=new List<GroupArchetype>();
            foreach(var group in NodeFactory.DefaultGroups)
            {
                var existing=group.Archetypes;
                void Expose(string name, params ushort[] ids)
                {
                    groups.Add(new GroupArchetype {GroupID=group.GroupID,Name=name,Color=group.Color,
                        Archetypes=existing.Where(n=>ids.Contains(n.TypeID)).ToArray()});
                    existing=existing.Where(n=>!ids.Contains(n.TypeID)).ToArray();
                }
                if(group.GroupID==1)
                {
                    Expose("Output",55);
                    Expose("Shader",59,60,61,62,63,64,65);
                    Expose("Execution",56);
                    Expose("Script",1090);
                    Expose("Group",24);
                    Expose("Input / Volume",66);
                }
                if(group.GroupID==7)
                {
                    Expose("Execution",35,37,38,39,42);
                    Expose("Input / Buffer",41);
                    Expose("Layout",11,29);
                }
                // Retain every serialized type without offering legacy Flax nodes
                // in either add menu. Clone so other graph editors are unaffected.
                if(group.GroupID==6)existing=existing.Where(n=>n.TypeID!=1).ToArray(); // Attribute below owns this ID.
                groups.Add(new GroupArchetype {GroupID=group.GroupID,Name="Compatibility",Color=group.Color,Tag=group.Tag,
                    Archetypes=existing.Select(n=>
                    {
                        var hidden=(NodeArchetype)n.Clone();
                        hidden.Flags|=NodeFlags.NoSpawnViaGUI;
                        return hidden;
                    }).ToArray()});
            }
            groups.AddRange(BlenderInputNodes.CreateGroups());
            groups.Add(new GroupArchetype {GroupID=1,Name="Texture",Color=new Color(65,105,145),Archetypes=Nodes.Where(n=>new ushort[]{2070,2071,2073,2076,2077,2080,2081,2082}.Contains(n.TypeID)).Concat(BlenderImageNodes.Definitions())});
            groups.Add(new GroupArchetype {GroupID=1,Name="Color",Color=new Color(65,105,145),Archetypes=Nodes.Where(n=>new ushort[]{2048,2049,2050,2051,2053,2055,2058,2064,2065,2069}.Contains(n.TypeID)).Concat(BlenderCurveNode.Definitions().Where(n=>n.TypeID==2054||n.TypeID==2057))});
            groups.Add(new GroupArchetype {GroupID=1,Name="Displacement",Color=new Color(65,105,145),Archetypes=Nodes.Where(n=>new ushort[]{2083,2084,2087,2089}.Contains(n.TypeID))});
            groups.AddRange(BlenderUtilitiesNodes.CreateGroups(Nodes));
            groups.AddRange(BlenderExtendedNodes.Groups());
            var contentLayout = new NodeContentLayout();
            foreach (var group in groups.Where(g => !g.Name.StartsWith("Custom")))
            {
                group.Archetypes = group.Archetypes.ToArray();
                if (group.GroupID == 1)
                    foreach (var node in group.Archetypes.Where(n => n.TypeID >= 2000))
                        node.ContentLayout = contentLayout;
            }
            return groups;
        }
    }
}
