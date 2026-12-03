// Copyright (c) Wojciech Figat. All rights reserved.
using System;
using System.Linq;
using FlaxEditor.CustomEditors;
using FlaxEditor.GUI.Dialogs;
using FlaxEngine;
using FlaxEngine.GUI;
using JsonSerializer=FlaxEngine.Json.JsonSerializer;
namespace FlaxEditor.Surface.Archetypes
{
    /// <summary>Serializable control points, independent of the legacy seven-key curve limit.</summary>
    internal sealed class BlenderCurveNode : SurfaceNode
    {
        [Serializable] internal sealed class Stop {public float Position;public Color Color=Color.White;}
        [Serializable] internal sealed class Point
        {
            public Float2 Position;
            public Float2 Left;
            public Float2 Right;
        }
        [Serializable] internal sealed class Curve {public Point[] Points=Identity();}
        [Serializable] internal sealed class CurveData {public Curve[] Curves={new Curve(),new Curve(),new Curve(),new Curve()};public bool Extrapolate=true;}
        [Serializable] internal sealed class RampData {public Stop[] Stops={new Stop{Position=0,Color=Color.Black},new Stop{Position=1,Color=Color.White}};}
        private static Point[] Identity()=>new[]{new Point{Position=Float2.Zero,Left=new Float2(-1f/3,-1f/3),Right=new Float2(1f/3,1f/3)},new Point{Position=Float2.One,Left=new Float2(2f/3,2f/3),Right=new Float2(4f/3,4f/3)}};
        private ColorRampEditor _ramp;
        internal BlenderCurveNode(uint id,VisjectSurfaceContext context,NodeArchetype arch,GroupArchetype group):base(id,context,arch,group){}
        public override void OnSurfaceLoaded(SurfaceNodeActions action)
        {
            base.OnSurfaceLoaded(action);
            if((Type&0xffff)==2057)
            {
                _ramp=new ColorRampEditor(json=>{if(!IsDisposing)SetValue(0,json);}){Parent=this};
                UpdateRamp();
                _ramp.SetCanEdit(Surface.CanEdit);
            }
            else new Button(8,48,274,24){Text="Edit curves and handles",Parent=this}.Clicked+=Edit;
            Archetype.ContentLayout?.Arrange(this);
        }
        public override void OnValuesChanged()
        {
            base.OnValuesChanged();
            UpdateRamp();
        }
        public override void OnSurfaceCanEditChanged(bool canEdit)
        {
            base.OnSurfaceCanEditChanged(canEdit);
            _ramp?.SetCanEdit(canEdit);
        }
        private void UpdateRamp()
        {
            if(_ramp==null||Values==null||Values.Length<4)return;
            _ramp.Load((string)Values[0],(int)Values[1],(int)Values[2],(int)Values[3]);
            foreach(var element in Elements)
                if(element.Archetype.ValueIndex==3&&element is Control control)control.Visible=(int)Values[2]!=0;
            Archetype.ContentLayout?.Arrange(this);
        }
        private void Edit()
        {
            object data=(Type&0xffff)==2057?(object)JsonSerializer.Deserialize<RampData>((string)Values[0]):JsonSerializer.Deserialize<CurveData>((string)Values[0]);
            new EditDialog(data,x=>SetValue(0,JsonSerializer.Serialize(x))).Show(this);
        }
        private sealed class EditDialog:Dialog
        {
            private readonly CustomEditorPresenter _presenter;
            internal EditDialog(object value,Action<object> apply):base("Control Points")
            {
                _dialogSize=Size=new Float2(620,560);
                var panel=new Panel{Parent=this,Bounds=new Rectangle(8,8,604,500),ScrollBars=ScrollBars.Vertical};
                _presenter=new CustomEditorPresenter(null);_presenter.Panel.Parent=panel;_presenter.Select(value);
                new Button(420,524,88,24){Text="Apply",Parent=this}.Clicked+=()=>{apply(_presenter.Selection[0]);Close(DialogResult.OK);};
                new Button(516,524,88,24){Text="Cancel",Parent=this}.Clicked+=()=>Close(DialogResult.Cancel);
            }
        }
        internal static NodeArchetype[] Definitions()
        {
            var ramp=new NodeArchetype{TypeID=2057,Title="Color Ramp",Flags=NodeFlags.MaterialGraph,Size=new Float2(336,270),DefaultValues=new object[]{JsonSerializer.Serialize(new RampData()),0,0,0,.5f},Create=Create,
                Description="Colour ramp with draggable stops, colour/alpha editing, RGB/HSV/HSL, interpolation and hue direction. Click the gradient to add; double-click a handle for colour; Delete removes a stop.",Elements=new[]{
                    NodeElementArchetype.Factory.ComboBox(0,0,270,1,new[]{"Linear","Constant","Ease","Cardinal","B-Spline"}),
                    NodeElementArchetype.Factory.ComboBox(0,26,135,2,new[]{"RGB","HSV","HSL"}),
                    NodeElementArchetype.Factory.ComboBox(140,26,130,3,new[]{"Near","Far","Clockwise","Counterclockwise"}),
                    NodeElementArchetype.Factory.Input(3,"Fac",true,typeof(float),0,4),
                    NodeElementArchetype.Factory.Output(3,"Color",typeof(Color),64),NodeElementArchetype.Factory.Output(4,"Alpha",typeof(float),65)}};
            NodeArchetype Curve(ushort id,string title,Type type,object initial)=>new NodeArchetype{TypeID=id,Title=title,Flags=NodeFlags.MaterialGraph,Size=new Float2(290,155),DefaultValues=new object[]{JsonSerializer.Serialize(new CurveData{Curves=Enumerable.Range(0,type==typeof(float)?1:type==typeof(Float3)?3:4).Select(_=>new Curve()).ToArray()}),1f,initial},Create=Create,
                Description="Blender curves. Each point stores its position and free left/right Bezier handles. The shared curve is applied after per-channel RGB curves.",Elements=new[]{NodeElementArchetype.Factory.Input(0,"Fac",true,typeof(float),0,1),NodeElementArchetype.Factory.Input(1,type==typeof(float)?"Value":type==typeof(Color)?"Color":"Vector",true,type,1,2),NodeElementArchetype.Factory.Output(0,title=="Float Curve"?"Value":type==typeof(Color)?"Color":"Vector",type,64)}};
            return new[]{ramp,Curve(2054,"RGB Curves",typeof(Color),Color.White),Curve(2060,"Float Curve",typeof(float),1f),Curve(2088,"Vector Curves",typeof(Float3),Float3.Zero)};
        }
        private static SurfaceNode Create(uint id,VisjectSurfaceContext context,NodeArchetype arch,GroupArchetype group)=>new BlenderCurveNode(id,context,arch,group);
    }
}
