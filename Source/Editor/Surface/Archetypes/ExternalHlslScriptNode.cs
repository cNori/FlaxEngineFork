// Copyright (c) Wojciech Figat. All rights reserved.

using System;
using System.Collections.Generic;
using FlaxEditor.CustomEditors;
using FlaxEditor.GUI.Dialogs;
using FlaxEditor.Scripting;
using FlaxEditor.Surface.Elements;
using FlaxEngine;
using FlaxEngine.GUI;
using Newtonsoft.Json;

namespace FlaxEditor.Surface.Archetypes
{
    [HideInEditor]
    internal sealed class ExternalHlslScriptNode : SurfaceNode
    {
        internal enum PortType { Float, Float2, Float3, Float4, Int, Int2, Int3, Int4, Uint, Bool, Shader }
        [Serializable]
        internal sealed class Port { public string Name = "Value"; public PortType Type; }
        [Serializable]
        internal sealed class Signature
        {
            public Port[] Inputs = { new Port { Name = "Value", Type = PortType.Float3 } };
            public Port[] Outputs = { new Port { Name = "Color", Type = PortType.Float3 } };
        }
        internal const string DefaultSignature = "{\"Inputs\":[{\"Name\":\"Value\",\"Type\":2}],\"Outputs\":[{\"Name\":\"Color\",\"Type\":2}]}";
        private readonly List<ISurfaceNodeElement> _ports = new List<ISurfaceNodeElement>();
        private string _signature;
        private static readonly Type[] Types = { typeof(float),typeof(Float2),typeof(Float3),typeof(Float4),typeof(int),typeof(Int2),typeof(Int3),typeof(Int4),typeof(uint),typeof(bool),typeof(void) };

        internal ExternalHlslScriptNode(uint id, VisjectSurfaceContext context, NodeArchetype arch, GroupArchetype group) : base(id,context,arch,group) { }
        public override void OnSurfaceLoaded(SurfaceNodeActions action)
        {
            base.OnSurfaceLoaded(action);
            new Button(8,94,260,22) { Text = "Edit inputs and outputs", Parent = this }.Clicked += EditSignature;
            UpdatePorts();
        }
        public override void OnValuesChanged() { base.OnValuesChanged(); UpdatePorts(); }

        private void UpdatePorts()
        {
            if (Values == null || Values.Length < 3 || _signature == (string)Values[2]) return;
            Signature signature;
            try
            {
                signature = JsonConvert.DeserializeObject<Signature>((string)Values[2]);
                if (signature == null || signature.Inputs == null || signature.Outputs == null || signature.Inputs.Length > 16 || signature.Outputs.Length == 0 || signature.Outputs.Length > 16)
                    throw new ArgumentException("Define up to 16 inputs and between 1 and 16 outputs.");
                foreach (var port in signature.Inputs) if (port == null || (uint)port.Type >= Types.Length) throw new ArgumentException("Invalid input type.");
                foreach (var port in signature.Outputs) if (port == null || (uint)port.Type >= Types.Length) throw new ArgumentException("Invalid output type.");
            }
            catch (Exception ex) { TooltipText = ex.Message; return; }
            _signature = (string)Values[2];
            // Retain links by their stable socket IDs while the declaration is edited.
            var links = new Dictionary<int, Box[]>();
            foreach (var port in _ports) if (port is Box box) links[box.ID] = box.Connections.ToArray();
            foreach (var port in _ports) RemoveElement(port);
            _ports.Clear();
            for (int i=0;i<signature.Inputs.Length;i++)
            {
                var port=signature.Inputs[i];var type=Types[(int)port.Type];
                if (type != typeof(void) && (Values[4+i] == null || Values[4+i].GetType() != type)) Values[4+i]=Activator.CreateInstance(type);
                _ports.Add(AddElement(NodeElementArchetype.Factory.Input(5+i,port.Name,true,type,i,type==typeof(void)?-1:4+i)));
            }
            for (int i=0;i<signature.Outputs.Length;i++)
                _ports.Add(AddElement(NodeElementArchetype.Factory.Output(5+i,signature.Outputs[i].Name,Types[(int)signature.Outputs[i].Type],64+i)));
            foreach (var port in _ports) if (port is Box box && links.TryGetValue(box.ID,out var targets)) foreach (var target in targets) if (!target.IsDisposing) box.Connect(target);
            ResizeAuto();
        }

        private void EditSignature()
        {
            var signature=JsonConvert.DeserializeObject<Signature>((string)Values[2]);
            new SignatureDialog(signature, value => SetValue(2,JsonConvert.SerializeObject(value))).Show(this);
        }
        private sealed class SignatureDialog : Dialog
        {
            private readonly CustomEditorPresenter _presenter;
            internal SignatureDialog(Signature signature, Action<Signature> apply) : base("HLSL Script Inputs and Outputs")
            {
                _dialogSize = Size = new Float2(540,440);
                var panel = new Panel { Parent=this,Bounds=new Rectangle(8,8,524,380),ScrollBars=ScrollBars.Vertical };
                _presenter=new CustomEditorPresenter(null);_presenter.Panel.Parent=panel;_presenter.Select(signature);
                new Button(348,404,88,24) { Text="Apply",Parent=this }.Clicked += () => {apply((Signature)_presenter.Selection[0]);Close(DialogResult.OK);};
                new Button(444,404,88,24) { Text="Cancel",Parent=this }.Clicked += () => Close(DialogResult.Cancel);
            }
        }
        internal static NodeArchetype CreateArchetype()
        {
            var values=new object[20];values[0]="";values[1]="Evaluate";values[2]=DefaultSignature;values[3]=0;for(int i=4;i<values.Length;i++)values[i]=0.0f;
            return new NodeArchetype
            {
                TypeID=1090,Title="Script",Description="Calls a function in an external HLSL file. The function returns void and receives declared inputs followed by out parameters. File changes are tracked by the shader compiler.",
                Create=(id,context,arch,group)=>new ExternalHlslScriptNode(id,context,arch,group),Flags=NodeFlags.MaterialGraph,Size=new Float2(280,190),DefaultValues=values,
                Elements=new[]
                {
                    NodeElementArchetype.Factory.Input(0,"Execute (optional)",true,typeof(MaterialExecutionFlow),127),
                    NodeElementArchetype.Factory.Text(0,22,"HLSL file"),NodeElementArchetype.Factory.TextBox(70,20,190,20,0,false),
                    NodeElementArchetype.Factory.Text(0,48,"Function"),NodeElementArchetype.Factory.TextBox(70,46,190,20,1,false),
                },
            };
        }
    }
}
