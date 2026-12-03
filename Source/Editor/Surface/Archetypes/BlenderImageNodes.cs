// Copyright (c) Wojciech Figat. All rights reserved.
using FlaxEngine;
namespace FlaxEditor.Surface.Archetypes
{
    internal static class BlenderImageNodes
    {
        internal static NodeArchetype[] Definitions()=>new[]{
            TextureBakerNode.Definition,
            new NodeArchetype{TypeID=2075,Title="Image Texture",Flags=NodeFlags.MaterialGraph,Size=new Float2(290,245),DefaultValues=new object[]{System.Guid.Empty,0,0,0,0f},Description="Blender Image Texture. Uses UV0 by default; supports flat, box, sphere and tube projection, repeat/extend/clip/mirror and nearest/linear/cubic filtering. Colour space comes from the imported texture asset.",Elements=new[]{
                NodeElementArchetype.Factory.Asset(0,0,0,typeof(Texture)),
                NodeElementArchetype.Factory.ComboBox(80,0,190,1,new[]{"Linear","Closest","Cubic","Smart"}),
                NodeElementArchetype.Factory.ComboBox(0,80,130,2,new[]{"Flat","Box","Sphere","Tube"}),
                NodeElementArchetype.Factory.ComboBox(140,80,130,3,new[]{"Repeat","Extend","Clip","Mirror"}),
                NodeElementArchetype.Factory.Input(5,"Vector",true,typeof(Float3),0),
                NodeElementArchetype.Factory.Input(6,"Projection Blend",true,typeof(float),1,4),
                NodeElementArchetype.Factory.Output(5,"Color",typeof(Color),64),
                NodeElementArchetype.Factory.Output(6,"Alpha",typeof(float),65)}},
            new NodeArchetype{TypeID=2072,Title="Environment Texture",Flags=NodeFlags.MaterialGraph,Size=new Float2(290,215),DefaultValues=new object[]{System.Guid.Empty,0,0},Description="Blender Environment Texture using an HDR 2D image. Supports equirectangular and mirror-ball projections and nearest, linear and cubic filtering.",Elements=new[]{
                NodeElementArchetype.Factory.Asset(0,0,0,typeof(Texture)),
                NodeElementArchetype.Factory.ComboBox(80,0,190,1,new[]{"Linear","Closest","Cubic","Smart"}),
                NodeElementArchetype.Factory.ComboBox(0,80,270,2,new[]{"Equirectangular","Mirror Ball"}),
                NodeElementArchetype.Factory.Input(5,"Vector",true,typeof(Float3),0),
                NodeElementArchetype.Factory.Output(5,"Color",typeof(Color),64)}}
        };
    }
}
