// Copyright (c) Wojciech Figat. All rights reserved.
using System;
using System.Collections.Generic;
using System.Linq;
using FlaxEditor.CustomEditors;
using FlaxEditor.GUI.Dialogs;
using FlaxEditor.Scripting;
using FlaxEditor.Surface.Elements;
using FlaxEditor.Surface.Undo;
using FlaxEngine;
using FlaxEngine.GUI;
using Layout = FlaxEditor.Surface.Constants;
using JsonSerializer = FlaxEngine.Json.JsonSerializer;

namespace FlaxEditor.Surface.Archetypes
{
    internal sealed class BlenderUtilityInterfaceNode : SurfaceNode
    {
        internal enum SocketKind { Float = 0, Integer = 1, Boolean = 2, Vector = 3, Color = 4, Shader = 6, Bundle = 7, Closure = 8, Enum = 9 }
        internal enum SocketDirection { Input, Output, InputOutput }
        [Serializable] internal sealed class Item
        {
            [HideInEditor] public int Slot = -1;
            [HideInEditor] public int Generation;
            public string Name = "Value";
            public int EnumValue = int.MinValue;
            public SocketKind Type;
            public SocketDirection Direction = SocketDirection.InputOutput;
        }
        [Serializable] private sealed class Signature { public Item[] Items = new Item[0]; }
        private readonly Dictionary<int,int> _generations = new Dictionary<int,int>();
        private bool _updating;
        private bool _syncing;
        private Button _edit;
        private Button _add;
        private FlaxEditor.GUI.ComboBox _choice;
        private readonly Dictionary<FlaxEditor.GUI.ComboBox, int> _typeEditors = new Dictionary<FlaxEditor.GUI.ComboBox, int>();
        private static readonly int[] SupportedTypes = { 0, 1, 2, 3, 4, 6, 7, 8, 9 };
        private int Kind => (int)(Type & 0xffff);
        private bool Dynamic => !string.IsNullOrEmpty((Archetype.Tag as BlenderUtilityContract)?.DynamicLayout);
        private bool Paired => Kind >= 2208 && Kind <= 2211;
        private bool InputSide => Kind == 2208 || Kind == 2210;
        private BlenderUtilityInterfaceNode Partner => Paired && Values[3] is int id && id != 0 ? Context.FindNode((uint)id) as BlenderUtilityInterfaceNode : null;

        internal BlenderUtilityInterfaceNode(uint id, VisjectSurfaceContext context, NodeArchetype arch, GroupArchetype group)
            : base(id, context, arch, group) { }

        public override void OnLoading(SurfaceNodeActions action)
        {
            NormalizeDefaults();
            base.OnLoading(action);
        }
        public override void OnLoaded(SurfaceNodeActions action) { base.OnLoaded(action); UpdateLayout(); }
        public override void OnSurfaceLoaded(SurfaceNodeActions action)
        {
            base.OnSurfaceLoaded(action);
            if (Kind >= 2204 && Kind <= 2207 && _typeEditors.Count == 0)
            {
                int index = 0;
                foreach (var editor in Children.OfType<ComboBoxElement>().OrderBy(c => c.Y))
                {
                    int property = index++;
                    _typeEditors.Add(editor, property);
                    editor.AddItems(SupportedTypes.Select(t => ((SocketKind)t).ToString()));
                    editor.SelectedIndexChanged += combo =>
                    {
                        if (!_updating && combo.SelectedIndex >= 0)
                            SetValue(property, SupportedTypes[combo.SelectedIndex]);
                    };
                }
            }
            if (Dynamic && _edit == null)
            {
                int y = Kind == 2206 ? 78 : Kind == 2205 ? 52 : 0;
                _edit = new Button(8, Layout.NodeHeaderHeight + Layout.NodeMarginY + y, 278, 22) { Text="Edit interface...", Parent=this };
                _edit.Clicked += EditInterface;
                _add = new Button(8,Height-26,32,22){Text="+",Parent=this,TooltipText="Add a named value to this interface"};
                _add.Clicked += AddInterfaceValue;
            }
            if (Kind == 2206 && _choice == null)
            {
                _choice = new FlaxEditor.GUI.ComboBox(8, Layout.NodeHeaderHeight + Layout.NodeMarginY + 52, 278) { Parent=this };
                _choice.SelectedIndexChanged += box =>
                {
                    if (_updating || box.SelectedIndex < 0) return;
                    var items = ReadSignature().Items;
                    if (box.SelectedIndex < items.Length) SetValue(2, items[box.SelectedIndex].Slot);
                };
            }
            UpdateLayout();
        }
        public override void OnSpawned(SurfaceNodeActions action)
        {
            base.OnSpawned(action);
            EnsurePair();
        }
        private void EnsurePair()
        {
            if (!InputSide || Partner != null) return;
            var mate = Context.SpawnNode(1, (ushort)(Kind + 1), Location + new Float2(620,0)) as BlenderUtilityInterfaceNode;
            if (mate == null) return;
            SetValue(3, unchecked((int)mate.ID));
            mate.SetValue(3, unchecked((int)ID));
            mate.SetValue(1, Values[1]);
        }
        public override SurfaceNode[] SealedNodes => InputSide && Partner != null ? new SurfaceNode[] { Partner } : null;
        public override void OnPasted(Dictionary<uint,uint> mapping)
        {
            base.OnPasted(mapping);
            if (!Paired) return;
            var old = unchecked((uint)(int)Values[3]);
            Values[3] = mapping.TryGetValue(old, out uint id) ? unchecked((int)id) : 0;
            EnsurePair();
        }
        public override void OnValuesChanged()
        {
            var oldSlots = new HashSet<int>(_generations.Keys);
            NormalizeDefaults();
            base.OnValuesChanged();
            UpdateLayout();
            if (!_syncing && Partner is BlenderUtilityInterfaceNode mate && !Equals(mate.Values[1], Values[1]))
            {
                mate._syncing = true;
                try { mate.SetValue(1, Values[1]); }
                finally { mate._syncing = false; }
            }
            if (!_syncing && Kind == 2208 && Partner is BlenderUtilityInterfaceNode output)
            {
                foreach (var item in ReadSignature().Items.Where(i=>!oldSlots.Contains(i.Slot)))
                {
                    var source=GetBox(96+item.Slot); var target=output.GetBox(16+item.Slot);
                    if(source!=null && target!=null && !target.HasAnyConnection)source.Connect(target);
                }
            }
        }
        public override void ConnectionTick(Box box) { base.ConnectionTick(box); UpdateLayout(); }

        internal static Type DataType(int kind)
        {
            switch ((SocketKind)kind)
            {
            case SocketKind.Integer: return typeof(int);
            case SocketKind.Boolean: return typeof(bool);
            case SocketKind.Vector: return typeof(Float3);
            case SocketKind.Color: return typeof(Color);
            case SocketKind.Shader: return typeof(void);
            case SocketKind.Bundle: return typeof(MaterialGraphBundle);
            case SocketKind.Closure: return typeof(MaterialGraphClosure);
            case SocketKind.Enum: return typeof(int);
            // Legacy saved text sockets remain identifiable so compilation rejects them.
            case (SocketKind)5: return typeof(string);
            default: return typeof(float);
            }
        }
        private static bool HasDefault(Type t) => t == typeof(float) || t == typeof(int) || t == typeof(bool) || t == typeof(Float3) || t == typeof(Color) || t == typeof(string);
        private void Default(int index, Type type)
        {
            if (index >= Values.Length || !HasDefault(type) || Values[index]?.GetType() == type) return;
            Values[index] = type == typeof(string) ? string.Empty : type == typeof(Color) ? (object)Color.Black : Activator.CreateInstance(type);
        }
        private void NormalizeDefaults()
        {
            if (Values == null || Values.Length < 6) return;
            if (Kind == 2204) Default(6, DataType((int)Values[0]));
            if (Kind == 2207) { Default(7, DataType((int)Values[0])); Default(8, DataType((int)Values[0])); }
            if (Dynamic)
                foreach (var item in ReadSignature().Items)
                    if (item != null && item.Slot >= 0 && item.Slot < 24)
                        Default(8 + item.Slot, DataType(Kind == 2205 || Kind == 2206 ? (int)Values[0] : (int)item.Type));
        }
        private Signature ReadSignature()
        {
            try { return JsonSerializer.Deserialize<Signature>((string)Values[1]) ?? new Signature(); }
            catch { return new Signature(); }
        }

        private void UpdateLayout()
        {
            if (_updating || Values == null || Values.Length < 6) return;
            _updating = true;
            try
            {
                foreach (var editor in _typeEditors)
                    editor.Key.SelectedIndex = Array.IndexOf(SupportedTypes, (int)Values[editor.Value]);
                int op = Values[0] is int i ? i : 0;
                foreach (var box in GetBoxes())
                {
                    bool visible = true;
                    if (Kind == 2200 && box.ID == 1) visible = op != 2;
                    if (Kind == 2201)
                    {
                        if (box.ID == 1) visible = op != 5 && op != 6 && op != 10;
                        if (box.ID == 2) visible = op == 4;
                        if (box.ID == 0) box.Text = op == 7 ? "Base" : "Value";
                        if (box.ID == 1) box.Text = op == 7 ? "Exponent" : op == 4 ? "Multiplier" : "Value";
                        if (box.ID == 2) box.Text = "Addend";
                    }
                    box.Visible = visible;
                    if (box is InputBox input && input.DefaultValueEditor != null) input.DefaultValueEditor.Visible = visible && !input.HasAnyConnection;
                }
                void Change(int id, Type type) { var b=GetBox(id); if(b!=null)b.CurrentType=new ScriptType(type); }
                if (Kind == 2204) { Change(0, DataType(op)); Change(64, DataType((int)Values[1])); }
                if (Kind == 2206) Change(0, typeof(int));
                if (Kind == 2205 || Kind == 2206 || Kind == 2207) Change(64, DataType(op));
                if (Kind == 2207) { Change(1, DataType(op)); Change(2, DataType(op)); }
                if (Dynamic) UpdateSignature();
                Archetype.ContentLayout?.Arrange(this);
            }
            finally { _updating=false; }
        }

        private void UpdateSignature()
        {
            var keep=new HashSet<int>(); int row=8;
            var items=ReadSignature().Items.Where(i=>i!=null && i.Slot>=0 && i.Slot<24).ToArray();
            foreach(var item in items)
            {
                int input=16+item.Slot, output=96+item.Slot;
                if (_generations.TryGetValue(item.Slot,out int gen) && gen!=item.Generation)
                { RemoveElement(GetBox(input)); RemoveElement(GetBox(output)); }
                _generations[item.Slot]=item.Generation;
                Type type=DataType(Kind==2205||Kind==2206 ? (int)Values[0] : (int)item.Type);
                bool hasIn=Kind==2205||Kind==2206||Kind==2208||Kind==2209||Kind==2213||Kind==2211&&item.Direction!=SocketDirection.Input||Kind==2212&&item.Direction!=SocketDirection.Output;
                bool hasOut=Kind==2206||Kind==2208||Kind==2209||Kind==2215||Kind==2210&&item.Direction!=SocketDirection.Output||Kind==2212&&item.Direction!=SocketDirection.Input;
                if(hasIn)
                {
                    keep.Add(input);
                    AddBox(false,input,row,item.Name,new ScriptType(type),true,HasDefault(type)?8+item.Slot:-1);
                }
                if(hasOut)
                {
                    keep.Add(output);
                    AddBox(true,output,row,item.Name,new ScriptType(Kind==2206?typeof(bool):type),false);
                }
                row++;
            }
            foreach(var box in GetBoxes().Where(b=>b.ID>=16&&b.ID<64||b.ID>=96).ToArray())
                if(!keep.Contains(box.ID))RemoveElement(box);
            foreach(int slot in _generations.Keys.Where(s=>!items.Any(i=>i.Slot==s)).ToArray())_generations.Remove(slot);
            if (_choice!=null)
            {
                _choice.ClearItems();
                foreach(var item in items)_choice.AddItem(item.Name);
                _choice.SelectedIndex=Array.FindIndex(items,i=>i.Slot==(int)Values[2]);
            }
            Resize(294, System.Math.Max(8,row+3)*Layout.LayoutOffsetY);
            Archetype.ContentLayout?.Arrange(this);
        }

        private void AddInterfaceValue()
        {
            if(Kind==2205||Kind==2206){AddInterfaceValue((SocketKind)(int)Values[0]);return;}
            var menu=new FlaxEditor.GUI.ContextMenu.ContextMenu();
            foreach(SocketKind type in System.Enum.GetValues(typeof(SocketKind)))
            {
                var captured=type;
                menu.AddButton(type.ToString(),()=>AddInterfaceValue(captured));
            }
            menu.Show(_add,new Float2(0,_add.Height));
        }
        private void AddInterfaceValue(SocketKind type)
        {
            var signature=ReadSignature();
            if(signature.Items.Length>=24)return;
            var slot=Enumerable.Range(0,24).First(s=>!signature.Items.Any(i=>i.Slot==s));
            var values=(object[])Values.Clone();
            int generation=System.Math.Max((int)Values[4],signature.Items.Select(i=>i.Generation).DefaultIfEmpty().Max())+1;
            var item=new Item{Slot=slot,Name=type.ToString(),Type=type,Generation=generation,EnumValue=slot};
            signature.Items=signature.Items.Concat(new[]{item}).ToArray();
            values[1]=JsonSerializer.Serialize(signature);values[4]=generation;
            SetValues(values);
        }

        internal bool IsZoneInput => InputSide;
        internal BlenderUtilityInterfaceNode ZoneOutput => Partner;
        internal HashSet<SurfaceNode> ZoneBody()
        {
            var result=new HashSet<SurfaceNode>();
            var output=Partner;
            if(!InputSide||output==null)return result;
            var queue=new Stack<SurfaceNode>(); queue.Push(output);
            while(queue.Count>0)
            {
                var node=queue.Pop();
                if(!result.Add(node)||node==this)continue;
                foreach(var box in node.GetBoxes().Where(b=>!b.IsOutput))
                    foreach(var connection in box.Connections)queue.Push(connection.ParentNode);
            }
            // External parameters/constants may feed the body without belonging
            // to the loop. A body node lies on a path from the zone input to its output.
            var forward=new HashSet<SurfaceNode>(); queue.Push(this);
            while(queue.Count>0)
            {
                var node=queue.Pop();
                if(!forward.Add(node)||node==output)continue;
                foreach(var box in node.GetBoxes().Where(b=>b.IsOutput))
                    foreach(var connection in box.Connections)queue.Push(connection.ParentNode);
            }
            result.IntersectWith(forward);
            result.Add(this);
            result.Add(output);
            return result;
        }

        private void EditInterface()
        {
            new InterfaceDialog(ReadSignature(), edited =>
            {
                var items=edited.Items ?? new Item[0];
                if(items.Length>24)return "This graph format supports 24 named values per Utilities node.";
                if(items.Any(i=>i==null))return "Remove empty interface entries before applying.";
                var used=new HashSet<int>();
                foreach(var item in items)
                    if(item.Slot<0||item.Slot>=24||!used.Add(item.Slot))item.Slot=-1;
                var values=(object[])Values.Clone();
                int generation=System.Math.Max((int)Values[4],ReadSignature().Items.Select(i=>i.Generation).DefaultIfEmpty().Max());
                foreach(var item in items)
                    if(item.Slot<0)
                    {
                        item.Slot=Enumerable.Range(0,24).First(s=>!used.Contains(s)); used.Add(item.Slot); item.Generation=++generation;
                    }
                values[1]=JsonSerializer.Serialize(edited); values[4]=generation;
                SetValues(values);
                return null;
            }).Show(this);
        }

        public override void SetValue(int index,object value,bool graphEdited=true)
        {
            if(Dynamic && index==1 || index==0 && (Kind==2204||Kind==2207))
            {
                var values=(object[])Values.Clone(); values[index]=value; SetValues(values,graphEdited); return;
            }
            base.SetValue(index,value,graphEdited);
        }
        public override void SetValues(object[] values,bool graphEdited=true)
        {
            if(!Dynamic && Kind!=2204 && Kind!=2207)
            { base.SetValues(values,graphEdited); return; }
            if(_isDuringValuesEditing || !Surface.CanEdit)return;
            if(values==null||values.Length!=Values.Length)throw new ArgumentException(nameof(values));
            var action=new SignatureEdit(this);
            SetIsDuringValuesEditing(true);
            try { Array.Copy(values,Values,values.Length); OnValuesChanged(); Surface.MarkAsEdited(graphEdited); }
            finally { SetIsDuringValuesEditing(false); }
            action.End(this); Surface.AddBatchedUndoAction(action);
        }

        private sealed class SignatureEdit : IUndoAction
        {
            private VisjectSurface _surface;
            private readonly ContextHandle _context;
            private readonly uint _id;
            private readonly object[] _before;
            private object[] _after;
            private readonly (int,BoxHandle)[] _beforeWires;
            private (int,BoxHandle)[] _afterWires;
            internal SignatureEdit(BlenderUtilityInterfaceNode n)
            { _surface=n.Surface; _context=new ContextHandle(n.Context); _id=n.ID; _before=(object[])n.Values.Clone(); _beforeWires=Capture(n); }
            private static (int,BoxHandle)[] Capture(SurfaceNode n)=>n.GetBoxes().SelectMany(b=>b.Connections.Select(other=>(b.ID,new BoxHandle(other)))).ToArray();
            internal void End(BlenderUtilityInterfaceNode n) { _after=(object[])n.Values.Clone(); _afterWires=Capture(n); }
            public string ActionString=>"Edit Utilities interface";
            public void Do()=>Apply(_after,_afterWires);
            public void Undo()=>Apply(_before,_beforeWires);
            private void Apply(object[] values,(int,BoxHandle)[] wires)
            {
                var context=_context.Get(_surface); var n=(BlenderUtilityInterfaceNode)context.FindNode(_id);
                n.SetIsDuringValuesEditing(true); n._syncing=true;
                try
                {
                    n.RemoveConnections(); Array.Copy(values,n.Values,values.Length); n.OnValuesChanged();
                    foreach(var wire in wires)
                    {
                        var box=n.GetBox(wire.Item1); var other=wire.Item2.Get(context);
                        if(!box.Connections.Contains(other))box.Connections.Add(other);
                        if(!other.Connections.Contains(box))other.Connections.Add(box);
                        other.OnConnectionsChanged();
                    }
                    foreach(var box in n.GetBoxes())box.OnConnectionsChanged();
                    context.MarkAsModified();
                }
                finally {n._syncing=false;n.SetIsDuringValuesEditing(false);}
            }
            public void Dispose(){_surface=null;}
        }
        private sealed class InterfaceDialog : Dialog
        {
            private readonly CustomEditorPresenter _presenter;
            internal InterfaceDialog(Signature data,Func<Signature,string> apply):base("Utilities Interface")
            {
                _dialogSize=Size=new Float2(620,560);
                var panel=new Panel{Parent=this,Bounds=new Rectangle(8,8,604,470),ScrollBars=ScrollBars.Vertical};
                _presenter=new CustomEditorPresenter(null);_presenter.Panel.Parent=panel;_presenter.Select(data);
                var error=new Label(8,482,604,34){Parent=this};
                new Button(420,524,88,24){Text="Apply",Parent=this}.Clicked+=()=>
                {var reason=apply((Signature)_presenter.Selection[0]);if(reason==null)Close(DialogResult.OK);else error.Text=reason;};
                new Button(516,524,88,24){Text="Cancel",Parent=this}.Clicked+=()=>Close(DialogResult.Cancel);
            }
        }
    }
}
