// Copyright (c) Wojciech Figat. All rights reserved.
using System;
using System.Linq;
using FlaxEditor.Surface.Archetypes;
using FlaxEditor.Surface.Elements;
using FlaxEngine;

namespace FlaxEditor.Surface
{
    public partial class MaterialSurface
    {
        /// <inheritdoc />
        protected override void DrawConnections(ref Float2 mousePosition)
        {
            foreach(var input in Nodes.OfType<BlenderUtilityInterfaceNode>().Where(n=>n.IsZoneInput))
            {
                var output=input.ZoneOutput;
                if(output==null)continue;
                var body=input.ZoneBody();
                var left=input.Bounds; var right=output.Bounds;
                var a=new Float2(left.Left+30,left.Top-24);
                var b=new Float2(right.Right-30,right.Top-24);
                var c=new Float2(right.Right-30,right.Bottom+24);
                var d=new Float2(left.Left+30,left.Bottom+24);
                foreach(var node in body.Where(n=>n!=input&&n!=output))
                {
                    a.Y=Mathf.Min(a.Y,node.Top-24); b.Y=Mathf.Min(b.Y,node.Top-24);
                    c.Y=Mathf.Max(c.Y,node.Bottom+24); d.Y=Mathf.Max(d.Y,node.Bottom+24);
                    a.X=Mathf.Min(a.X,node.Left-24); d.X=a.X;
                    b.X=Mathf.Max(b.X,node.Right+24); c.X=b.X;
                }
                var colour=(input.Type&0xffff)==2208?new Color(.65f,.34f,.09f,1):new Color(.4f,.22f,.65f,1);
                Render2D.FillTriangles(new[]{a,b,c,a,c,d},colour.AlphaMultiplied(.18f));
                Render2D.DrawLine(a,b,colour);Render2D.DrawLine(b,c,colour);Render2D.DrawLine(c,d,colour);Render2D.DrawLine(d,a,colour);
            }
            base.DrawConnections(ref mousePosition);
            foreach(var input in Nodes.OfType<BlenderUtilityInterfaceNode>().Where(n=>n.IsZoneInput))
            {
                var body=input.ZoneBody();
                foreach(var node in body.Where(n=>n!=input.ZoneOutput))
                    foreach(var box in node.GetBoxes().Where(b=>b.IsOutput))
                        foreach(var target in box.Connections.Where(b=>!body.Contains(b.ParentNode)))
                        {
                            var start=box.ConnectionOrigin; var end=target.ConnectionOrigin; var red=Color.Red;
                            OutputBox.DrawConnection(Style,ref start,ref end,ref red,2.5f);
                        }
            }
        }
    }
}
