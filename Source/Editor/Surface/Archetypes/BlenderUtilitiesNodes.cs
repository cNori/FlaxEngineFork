// Copyright (c) Wojciech Figat. All rights reserved.
using System;
using System.Collections.Generic;
using System.Linq;
using FlaxEngine;

namespace FlaxEditor.Surface.Archetypes
{
    /// <summary>Legacy serialized choice type. Current enum sockets use integer values.</summary>
    public struct MaterialGraphChoice { }
    /// <summary>A named collection of graph values.</summary>
    public struct MaterialGraphBundle { }
    /// <summary>A callable graph value, separate from a surface shader and execution flow.</summary>
    public struct MaterialGraphClosure { }

    internal sealed class BlenderUtilityContract
    {
        internal readonly string Identifier;
        internal readonly string DynamicLayout;
        internal BlenderUtilityContract(string identifier, string layout) { Identifier=identifier; DynamicLayout=layout; }
    }

    internal static class BlenderUtilitiesNodes
    {
        internal static readonly string[] ValueTypes = { "Float", "Integer", "Boolean", "Vector", "Color", "Shader", "Bundle", "Closure", "Enum" };
        internal static readonly NodeArchetype[] Nodes =
        {
            new NodeArchetype
            {
                TypeID=2200, Title="Boolean Math", SubTitle="Blender 5.3", Flags=NodeFlags.MaterialGraph,
                Description="Blender Utilities implementation for portable material shaders.", Tag=new BlenderUtilityContract("FunctionNodeBooleanMath", ""),
                DefaultValues=new object[] { 0, "{\"Items\":[]}", 0, 0, 0, 0, false, false }, Size=new Float2(294, 120),
                Create=(id,context,arch,group)=>new BlenderUtilityInterfaceNode(id,context,arch,group),
                Elements=new NodeElementArchetype[]
                {
                    NodeElementArchetype.Factory.ComboBox(0, 0, 274, 0, new[] {"And","Or","Not","Not And","Nor","Equal","Not Equal","Imply","Subtract"}),
                    NodeElementArchetype.Factory.Input(1, "Boolean", true, typeof(bool), 0, 6),
                    NodeElementArchetype.Factory.Input(2, "Boolean", true, typeof(bool), 1, 7),
                    NodeElementArchetype.Factory.Output(1, "Boolean", typeof(bool), 64),
                }
            },
            new NodeArchetype
            {
                TypeID=2201, Title="Integer Math", SubTitle="Blender 5.3", Flags=NodeFlags.MaterialGraph,
                Description="Blender Utilities implementation for portable material shaders.", Tag=new BlenderUtilityContract("FunctionNodeIntegerMath", ""),
                DefaultValues=new object[] { 0, "{\"Items\":[]}", 0, 0, 0, 0, 0, 0, 0 }, Size=new Float2(294, 144),
                Create=(id,context,arch,group)=>new BlenderUtilityInterfaceNode(id,context,arch,group),
                Elements=new NodeElementArchetype[]
                {
                    NodeElementArchetype.Factory.ComboBox(0, 0, 274, 0, new[] {"Add","Subtract","Multiply","Divide","Multiply Add","Absolute","Negate","Power","Minimum","Maximum","Sign","Divide Round","Divide Floor","Divide Ceiling","Floored Modulo","Modulo","Greatest Common Divisor","Least Common Multiple"}),
                    NodeElementArchetype.Factory.Input(1, "Value", true, typeof(int), 0, 6),
                    NodeElementArchetype.Factory.Input(2, "Value", true, typeof(int), 1, 7),
                    NodeElementArchetype.Factory.Input(3, "Value", true, typeof(int), 2, 8),
                    NodeElementArchetype.Factory.Output(1, "Value", typeof(int), 64),
                }
            },
            new NodeArchetype
            {
                TypeID=2202, Title="Get Vector Component", SubTitle="Blender 5.3", Flags=NodeFlags.MaterialGraph,
                Description="Blender Utilities implementation for portable material shaders.", Tag=new BlenderUtilityContract("FunctionNodeGetVectorComponent", ""),
                DefaultValues=new object[] { 0, "{\"Items\":[]}", 0, 0, 0, 0, new Float3(0.0f, 0.0f, 0.0f), 0 }, Size=new Float2(294, 120),
                Create=(id,context,arch,group)=>new BlenderUtilityInterfaceNode(id,context,arch,group),
                Elements=new NodeElementArchetype[]
                {
                    NodeElementArchetype.Factory.Input(1, "Vector", true, typeof(Float3), 0, 6),
                    NodeElementArchetype.Factory.Input(2, "Index", true, typeof(int), 1, 7),
                    NodeElementArchetype.Factory.Output(1, "Value", typeof(float), 64),
                }
            },
            new NodeArchetype
            {
                TypeID=2203, Title="Radial Tiling", SubTitle="Blender 5.3", Flags=NodeFlags.MaterialGraph,
                Description="Blender Utilities implementation for portable material shaders.", Tag=new BlenderUtilityContract("ShaderNodeRadialTiling", ""),
                DefaultValues=new object[] { false, "{\"Items\":[]}", 0, 0, 0, 0, new Float3(0.0f, 0.0f, 0.0f), 5.0f, 0.0f }, Size=new Float2(294, 168),
                Create=(id,context,arch,group)=>new BlenderUtilityInterfaceNode(id,context,arch,group),
                Elements=new NodeElementArchetype[]
                {
                    NodeElementArchetype.Factory.Bool(0, 0, 0),
                    NodeElementArchetype.Factory.Text(24, 0, "Normalize"),
                    NodeElementArchetype.Factory.Input(1, "Vector", true, typeof(Float3), 0, 6),
                    NodeElementArchetype.Factory.Input(2, "Sides", true, typeof(float), 1, 7),
                    NodeElementArchetype.Factory.Input(3, "Roundness", true, typeof(float), 2, 8),
                    NodeElementArchetype.Factory.Output(1, "Segment Coordinates", typeof(Float3), 64),
                    NodeElementArchetype.Factory.Output(2, "Segment ID", typeof(float), 65),
                    NodeElementArchetype.Factory.Output(3, "Segment Width", typeof(float), 66),
                    NodeElementArchetype.Factory.Output(4, "Segment Rotation", typeof(float), 67),
                }
            },
            new NodeArchetype
            {
                TypeID=2204, Title="Implicit Conversion", SubTitle="Blender 5.3", Flags=NodeFlags.MaterialGraph,
                Description="Blender Utilities implementation for portable material shaders. Compile Time switches accept constant integer/Boolean selectors and Platform; Enum Switch cases have explicit integer values.", Tag=new BlenderUtilityContract("NodeImplicitConversion", ""),
                DefaultValues=new object[] { 0, 0, 0, 0, 0, 0, 0.0f }, Size=new Float2(294, 120),
                Create=(id,context,arch,group)=>new BlenderUtilityInterfaceNode(id,context,arch,group),
                Elements=new NodeElementArchetype[]
                {
                    NodeElementArchetype.Factory.ComboBox(0, 0, 274),
                    NodeElementArchetype.Factory.ComboBox(0, 26, 274),
                    NodeElementArchetype.Factory.Input(2, "Input", true, typeof(float), 0, 6),
                    NodeElementArchetype.Factory.Output(2, "Output", typeof(float), 64),
                }
            },
            new NodeArchetype
            {
                TypeID=2205, Title="Index Switch", SubTitle="Blender 5.3", Flags=NodeFlags.MaterialGraph,
                Description="Blender Utilities implementation for portable material shaders. Compile Time switches accept constant integer/Boolean selectors and Platform; Enum Switch cases have explicit integer values.", Tag=new BlenderUtilityContract("GeometryNodeIndexSwitch", "IndexSwitch"),
                DefaultValues=new object[] { 0, "{\"Items\":[{\"Slot\":0,\"Name\":\"A\"},{\"Slot\":1,\"Name\":\"B\"}]}", 0, 0, 0, false, 0, 0f, 0f, 0f, 0f, 0f, 0f, 0f, 0f, 0f, 0f, 0f, 0f, 0f, 0f, 0f, 0f, 0f, 0f, 0f, 0f, 0f, 0f, 0f, 0f, 0f }, Size=new Float2(294, 120),
                Create=(id,context,arch,group)=>new BlenderUtilityInterfaceNode(id,context,arch,group),
                Elements=new NodeElementArchetype[]
                {
                    NodeElementArchetype.Factory.Bool(0, 26, 5),
                    NodeElementArchetype.Factory.Text(24, 26, "Compile Time"),
                    NodeElementArchetype.Factory.ComboBox(0, 0, 274),
                    NodeElementArchetype.Factory.Input(3, "Index", true, typeof(int), 0, 6),
                    NodeElementArchetype.Factory.Output(3, "Output", typeof(float), 64),
                }
            },
            new NodeArchetype
            {
                TypeID=2206, Title="Enum Switch", SubTitle="Blender 5.3", Flags=NodeFlags.MaterialGraph,
                Description="Blender Utilities implementation for portable material shaders. Compile Time switches accept constant integer/Boolean selectors and Platform; Enum Switch cases have explicit integer values.", Tag=new BlenderUtilityContract("GeometryNodeMenuSwitch", "MenuSwitch"),
                DefaultValues=new object[] { 0, "{\"Items\":[{\"Slot\":0,\"Name\":\"A\"},{\"Slot\":1,\"Name\":\"B\"}]}", 0, 0, 0, false, 0, 0f, 0f, 0f, 0f, 0f, 0f, 0f, 0f, 0f, 0f, 0f, 0f, 0f, 0f, 0f, 0f, 0f, 0f, 0f, 0f, 0f, 0f, 0f, 0f, 0f }, Size=new Float2(294, 144),
                Create=(id,context,arch,group)=>new BlenderUtilityInterfaceNode(id,context,arch,group),
                Elements=new NodeElementArchetype[]
                {
                    NodeElementArchetype.Factory.Bool(0, 26, 5),
                    NodeElementArchetype.Factory.Text(24, 26, "Compile Time"),
                    NodeElementArchetype.Factory.ComboBox(0, 0, 274),
                    NodeElementArchetype.Factory.Input(4, "Enum", true, typeof(int), 0, -1),
                    NodeElementArchetype.Factory.Output(4, "Output", typeof(float), 64),
                }
            },
            new NodeArchetype
            {
                TypeID=2207, Title="Switch", SubTitle="Blender 5.3", Flags=NodeFlags.MaterialGraph,
                Description="Blender Utilities implementation for portable material shaders. Compile Time switches accept constant integer/Boolean selectors and Platform; Enum Switch cases have explicit integer values.", Tag=new BlenderUtilityContract("GeometryNodeSwitch", ""),
                DefaultValues=new object[] { 0, "{\"Items\":[]}", 0, 0, 0, false, false, 0.0f, 0.0f }, Size=new Float2(294, 144),
                Create=(id,context,arch,group)=>new BlenderUtilityInterfaceNode(id,context,arch,group),
                Elements=new NodeElementArchetype[]
                {
                    NodeElementArchetype.Factory.Bool(0, 26, 5),
                    NodeElementArchetype.Factory.Text(24, 26, "Compile Time"),
                    NodeElementArchetype.Factory.ComboBox(0, 0, 274),
                    NodeElementArchetype.Factory.Input(2, "Switch", true, typeof(bool), 0, 6),
                    NodeElementArchetype.Factory.Input(3, "False", true, typeof(float), 1, 7),
                    NodeElementArchetype.Factory.Input(4, "True", true, typeof(float), 2, 8),
                    NodeElementArchetype.Factory.Output(2, "Output", typeof(float), 64),
                }
            },
            new NodeArchetype
            {
                TypeID=2208, Title="Repeat", SubTitle="Blender 5.3", Flags=NodeFlags.MaterialGraph,
                Description="Repeat loop with shared named numeric, vector, colour and Boolean state. Iteration and current values are scoped to the loop body; completed values come from the paired Repeat Output. Supports zero iterations and nested loops.", Tag=new BlenderUtilityContract("GeometryNodeRepeatInput", "RepeatInput"),
                DefaultValues=new object[] { 0, "{\"Items\":[]}", 0, 0, 0, 0, 1, 0f, 0f, 0f, 0f, 0f, 0f, 0f, 0f, 0f, 0f, 0f, 0f, 0f, 0f, 0f, 0f, 0f, 0f, 0f, 0f, 0f, 0f, 0f, 0f, 0f }, Size=new Float2(294, 120),
                Create=(id,context,arch,group)=>new BlenderUtilityInterfaceNode(id,context,arch,group),
                Elements=new NodeElementArchetype[]
                {
                    NodeElementArchetype.Factory.Input(2, "Iterations", true, typeof(int), 0, 6),
                    NodeElementArchetype.Factory.Output(2, "Iteration", typeof(int), 64),
                }
            },
            new NodeArchetype
            {
                TypeID=2209, Title="Repeat Output", SubTitle="Blender 5.3", Flags=NodeFlags.MaterialGraph | NodeFlags.NoSpawnViaGUI,
                Description="Repeat loop with shared named numeric, vector, colour and Boolean state. Iteration and current values are scoped to the loop body; completed values come from the paired Repeat Output. Supports zero iterations and nested loops.", Tag=new BlenderUtilityContract("GeometryNodeRepeatOutput", "RepeatOutput"),
                DefaultValues=new object[] { 0, "{\"Items\":[]}", 0, 0, 0, 0, 0f, 0f, 0f, 0f, 0f, 0f, 0f, 0f, 0f, 0f, 0f, 0f, 0f, 0f, 0f, 0f, 0f, 0f, 0f, 0f, 0f, 0f, 0f, 0f, 0f, 0f }, Size=new Float2(294, 120),
                Create=(id,context,arch,group)=>new BlenderUtilityInterfaceNode(id,context,arch,group),
                Elements=new NodeElementArchetype[]
                {
                    
                }
            },
            new NodeArchetype
            {
                TypeID=2210, Title="Closure", SubTitle="Blender 5.3", Flags=NodeFlags.MaterialGraph,
                Description="Blender Utilities implementation for portable material shaders.", Tag=new BlenderUtilityContract("NodeClosureInput", "ClosureInput"),
                DefaultValues=new object[] { 0, "{\"Items\":[]}", 0, 0, 0, 0, 0f, 0f, 0f, 0f, 0f, 0f, 0f, 0f, 0f, 0f, 0f, 0f, 0f, 0f, 0f, 0f, 0f, 0f, 0f, 0f, 0f, 0f, 0f, 0f, 0f, 0f }, Size=new Float2(294, 120),
                Create=(id,context,arch,group)=>new BlenderUtilityInterfaceNode(id,context,arch,group),
                Elements=new NodeElementArchetype[]
                {
                    
                }
            },
            new NodeArchetype
            {
                TypeID=2211, Title="Closure Output", SubTitle="Blender 5.3", Flags=NodeFlags.MaterialGraph | NodeFlags.NoSpawnViaGUI,
                Description="Blender Utilities implementation for portable material shaders.", Tag=new BlenderUtilityContract("NodeClosureOutput", "ClosureOutput"),
                DefaultValues=new object[] { 0, "{\"Items\":[]}", 0, 0, 0, 0, 0f, 0f, 0f, 0f, 0f, 0f, 0f, 0f, 0f, 0f, 0f, 0f, 0f, 0f, 0f, 0f, 0f, 0f, 0f, 0f, 0f, 0f, 0f, 0f, 0f, 0f }, Size=new Float2(294, 120),
                Create=(id,context,arch,group)=>new BlenderUtilityInterfaceNode(id,context,arch,group),
                Elements=new NodeElementArchetype[]
                {
                    NodeElementArchetype.Factory.Output(2, "Closure", typeof(MaterialGraphClosure), 64),
                }
            },
            new NodeArchetype
            {
                TypeID=2212, Title="Evaluate Closure", SubTitle="Blender 5.3", Flags=NodeFlags.MaterialGraph,
                Description="Blender Utilities implementation for portable material shaders.", Tag=new BlenderUtilityContract("NodeEvaluateClosure", "EvaluateClosure"),
                DefaultValues=new object[] { 0, "{\"Items\":[]}", 0, 0, 0, 0, 0, 0f, 0f, 0f, 0f, 0f, 0f, 0f, 0f, 0f, 0f, 0f, 0f, 0f, 0f, 0f, 0f, 0f, 0f, 0f, 0f, 0f, 0f, 0f, 0f, 0f }, Size=new Float2(294, 120),
                Create=(id,context,arch,group)=>new BlenderUtilityInterfaceNode(id,context,arch,group),
                Elements=new NodeElementArchetype[]
                {
                    NodeElementArchetype.Factory.Input(2, "Closure", true, typeof(MaterialGraphClosure), 0, -1),
                }
            },
            new NodeArchetype
            {
                TypeID=2213, Title="Combine Bundle", SubTitle="Blender 5.3", Flags=NodeFlags.MaterialGraph,
                Description="Blender Utilities implementation for portable material shaders.", Tag=new BlenderUtilityContract("NodeCombineBundle", "CombineBundle"),
                DefaultValues=new object[] { 0, "{\"Items\":[]}", 0, 0, 0, 0, 0f, 0f, 0f, 0f, 0f, 0f, 0f, 0f, 0f, 0f, 0f, 0f, 0f, 0f, 0f, 0f, 0f, 0f, 0f, 0f, 0f, 0f, 0f, 0f, 0f, 0f }, Size=new Float2(294, 120),
                Create=(id,context,arch,group)=>new BlenderUtilityInterfaceNode(id,context,arch,group),
                Elements=new NodeElementArchetype[]
                {
                    NodeElementArchetype.Factory.Output(2, "Bundle", typeof(MaterialGraphBundle), 64),
                }
            },
            new NodeArchetype
            {
                TypeID=2214, Title="Join Bundle", SubTitle="Blender 5.3", Flags=NodeFlags.MaterialGraph,
                Description="Blender Utilities implementation for portable material shaders.", Tag=new BlenderUtilityContract("NodeJoinBundle", ""),
                DefaultValues=new object[] { 0, "{\"Items\":[]}", 0, 0, 0, 0, 0 }, Size=new Float2(294, 120),
                Create=(id,context,arch,group)=>new BlenderUtilityInterfaceNode(id,context,arch,group),
                Elements=new NodeElementArchetype[]
                {
                    NodeElementArchetype.Factory.Input(1, "Bundle", false, typeof(MaterialGraphBundle), 0, -1),
                    NodeElementArchetype.Factory.Output(1, "Bundle", typeof(MaterialGraphBundle), 64),
                }
            },
            new NodeArchetype
            {
                TypeID=2215, Title="Separate Bundle", SubTitle="Blender 5.3", Flags=NodeFlags.MaterialGraph,
                Description="Blender Utilities implementation for portable material shaders.", Tag=new BlenderUtilityContract("NodeSeparateBundle", "SeparateBundle"),
                DefaultValues=new object[] { 0, "{\"Items\":[]}", 0, 0, 0, 0, 0, 0f, 0f, 0f, 0f, 0f, 0f, 0f, 0f, 0f, 0f, 0f, 0f, 0f, 0f, 0f, 0f, 0f, 0f, 0f, 0f, 0f, 0f, 0f, 0f, 0f }, Size=new Float2(294, 120),
                Create=(id,context,arch,group)=>new BlenderUtilityInterfaceNode(id,context,arch,group),
                Elements=new NodeElementArchetype[]
                {
                    NodeElementArchetype.Factory.Input(2, "Bundle", true, typeof(MaterialGraphBundle), 0, -1),
                }
            },
        };

        internal static IEnumerable<GroupArchetype> CreateGroups(NodeArchetype[] existing)
        {
            IEnumerable<NodeArchetype> Pick(params ushort[] ids) => ids.Select(id=>existing.First(n=>n.TypeID==id));
            var math = Pick(2056,2061,2062,2063).Concat(BlenderCurveNode.Definitions().Where(n=>n.TypeID==2060));
            var vector = Pick(2059,2066,2085,2086,2068,2090,2091).Concat(BlenderCurveNode.Definitions().Where(n=>n.TypeID==2088));
            NodeArchetype Preset(ushort id, ushort source, string title, int property, int value)
            {
                var n=(NodeArchetype)existing.First(x=>x.TypeID==source).Clone();
                n.TypeID=id; n.Title=title; n.SubTitle="Blender 5.3"; n.DefaultValues[property]=value;
                return n;
            }
            vector=vector.Concat(new[]{Preset(2216,2061,"Map Range (Vector)",1,1),Preset(2217,2063,"Mix Vector",0,1)});
            yield return new GroupArchetype {GroupID=1,Name="Utilities / Math",Color=new Color(65,105,145),Archetypes=Nodes.Where(n=>n.TypeID==2200||n.TypeID==2201).Concat(math)};
            yield return new GroupArchetype {GroupID=1,Name="Utilities / Vector",Color=new Color(65,105,145),Archetypes=Nodes.Where(n=>n.TypeID==2202||n.TypeID==2203).Concat(vector)};
            yield return new GroupArchetype {GroupID=1,Name="Utilities",Color=new Color(65,105,145),Archetypes=Nodes.Where(n=>n.TypeID>=2204&&n.TypeID<=2215)};
        }
    }
}
