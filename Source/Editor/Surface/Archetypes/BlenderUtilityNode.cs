// Copyright (c) Wojciech Figat. All rights reserved.
using System;
using FlaxEditor.Surface.Elements;
using FlaxEngine;
using LayoutConstants=FlaxEditor.Surface.Constants;
namespace FlaxEditor.Surface.Archetypes
{
    /// <summary>Keeps variant sockets serialized while displaying the active operation.</summary>
    internal sealed class BlenderUtilityNode : SurfaceNode
    {
        internal BlenderUtilityNode(uint id,VisjectSurfaceContext context,NodeArchetype archetype,GroupArchetype group):base(id,context,archetype,group) { }
        public override void OnSurfaceLoaded(SurfaceNodeActions action) {base.OnSurfaceLoaded(action);UpdateLayout();}
        public override void OnValuesChanged() {base.OnValuesChanged();UpdateLayout();}
        public override void ConnectionTick(Box box) {base.ConnectionTick(box);UpdateLayout();}
        private void UpdateLayout()
        {
            if(Values==null||Values.Length<6)return;
            int kind=(int)(Type&0xffff),op=Values[0] is int i?i:0;
            if(kind==2216)kind=2061;else if(kind==2217)kind=2063;
            int row=0;
            foreach(var element in Archetype.Elements)
                if(element.Type!=NodeElementType.Input&&element.Type!=NodeElementType.Output)row=System.Math.Max(row,(int)System.Math.Ceiling((element.Position.Y-LayoutConstants.NodeMarginY-LayoutConstants.NodeHeaderHeight+24)/24));
            foreach(var box in GetBoxes())
            {
                bool visible=true;
                if(kind==2062) // Math: unary, binary and ternary operations.
                {
                    bool unary=op==7||op==8||op==9||op==10||op==15||(op>=19&&op<=23)||(op>=29&&op!=35);
                    bool ternary=op==4||op==16||op==17||op==18||op==26;
                    visible=box.IsOutput||box.ID==0||box.ID==1&&!unary||box.ID==2&&ternary;
                }
                if(kind==2068)
                {
                    bool scalar=op>=10&&op<=12;
                    bool unary=op==12||op==14||op==15||op==18||op==19||op==20||op>=24;
                    visible=box.IsOutput?box.ID==(scalar?65:64):box.ID==0||box.ID==1&&!unary&&op!=13||box.ID==2&&(op==4||op==9||op==22)||box.ID==3&&(op==8||op==13);
                }
                if(kind==2061)
                {
                    bool vector=(int)Values[1]!=0;
                    visible=box.IsOutput?box.ID==(vector?65:64):vector?box.ID>=6:box.ID<6;
                    if(!box.IsOutput&&(box.ID==5||box.ID==11))visible&=op==1;
                }
                if(kind==2053||kind==2063)
                {
                    visible=box.IsOutput?box.ID==64+op:op==0?box.ID==0||box.ID==2||box.ID==3:op==1?(box.ID==0&&(int)Values[1]==0||box.ID==1&&(int)Values[1]!=0||box.ID==4||box.ID==5):op==2?box.ID==0||box.ID==6||box.ID==7:box.ID==0||box.ID==8||box.ID==9;
                }
                if(kind==2077)
                {
                    int fractal=(int)Values[1];
                    if(!box.IsOutput)visible=box.ID==0?op!=0:box.ID==1?op==0||op==3:box.ID==6?fractal!=0&&fractal!=3:box.ID==7?fractal==1||fractal==2:true;
                }
                if(kind==2082&&!box.IsOutput)visible=box.ID==0?op!=0:op==0||op==3;
                if(kind==2080)
                {
                    int feature=(int)Values[2];
                    if(box.IsOutput)visible=feature==4?box.ID==68:feature==3?box.ID==64:box.ID==64||box.ID==65||box.ID==66&&op!=0||box.ID==67&&(op==0||op==3);
                    else visible=box.ID==0?op!=0:box.ID==1?op==0||op==3:box.ID>=3&&box.ID<=5?feature!=4:box.ID==6?feature==2:box.ID==7?(int)Values[1]==3&&op!=0&&feature<3:true;
                }
                if(kind==2070&&box.ID>=32&&!box.IsOutput)visible=false;
                if((kind==2013||kind==2018)&&!box.IsOutput)visible=false;
                if(kind==2086&&!box.IsOutput&&box.ID==1)visible=false;
                box.Visible=visible;
                if(box is InputBox input&&input.DefaultValueEditor!=null)input.DefaultValueEditor.Visible=visible&&!input.HasAnyConnection;
                if(visible&&!box.IsOutput)box.Y=LayoutConstants.NodeMarginY+LayoutConstants.NodeHeaderHeight+row++*LayoutConstants.LayoutOffsetY;
            }
            Resize(290,System.Math.Max(row+1,4)*LayoutConstants.LayoutOffsetY);
        }
    }
}
