// Copyright (c) Wojciech Figat. All rights reserved.
using System;
using System.Collections.Generic;
using FlaxEditor.CustomEditors.Editors;
using FlaxEditor.GUI.ContextMenu;
using FlaxEditor.Scripting;
using FlaxEngine;
using FlaxEngine.GUI;
using FlaxEngine.Utilities;

namespace FlaxEditor.CustomEditors.GUI
{
    /// <summary>Shared component-list inspector for a profile asset or a volume using it.</summary>
    public sealed class VolumeProfileControl : ContainerControl
    {
        private readonly CustomEditorPresenter _presenter = new CustomEditorPresenter(null);
        private VolumeProfile _profile;
        private Undo _undo;
        private Action _changed;
        private bool _synchronizing;

        public VolumeProfileControl()
        {
            _presenter.Panel.Parent = this;
            _presenter.Panel.AnchorPreset = AnchorPresets.HorizontalStretchTop;
            _presenter.Panel.Offsets = Margin.Zero;
            _presenter.AfterLayout += BuildComponents;
            _presenter.Modified += SyncComponents;
        }

        public void Bind(VolumeProfile profile, Undo undo, Action changed)
        {
            _profile = profile;
            _undo = undo;
            _changed = changed;
            if (_undo != null)
            {
                _undo.UndoDone += OnUndoRedo;
                _undo.RedoDone += OnUndoRedo;
            }
            _presenter.Select(profile);
        }

        private void BuildComponents(LayoutElementsContainer layout)
        {
            if (_profile == null)
                return;
            var entries = _profile.Components;
            for (int i = 0; i < entries.Length; i++)
            {
                int index = i;
                var component = _profile.GetComponent(i);
                var name = component != null ? FlaxEditor.Utilities.Utils.GetPropertyNameUI(component.GetType().Name.Replace("VolumeComponent", "")) : entries[i].TypeName + " (unavailable)";
                var group = layout.Group(name, true);
                if (component is GlobalIlluminationVolumeComponent || component is AntiAliasingVolumeComponent)
                    group.Label("Configured globally in Graphics Settings; this old override is ignored.");
                else if (component != null)
                {
                    var values = new CustomValueContainer(new ScriptType(component.GetType()), component, (_, __) => component);
                    group.Object(values, new GenericEditor());
                }
                else
                    group.Label("Component type is unavailable; its data is preserved.");
                group.Button("Remove Override").Button.Clicked += () => Remove(index);
            }
            var add = layout.Button("Add Override").Button;
            add.Tag = "AddVolumeOverride";
            add.Clicked += () => ShowAddMenu(add);
        }

        public void Add(string typeName)
        {
            _presenter.Select(null);
            using (new UndoBlock(_undo, _profile, "Add Volume Override"))
                _profile.AddComponent(typeName);
            _changed?.Invoke();
            _presenter.Select(_profile);
        }

        public void Remove(int index)
        {
            _presenter.Select(null);
            using (new UndoBlock(_undo, _profile, "Remove Volume Override"))
                _profile.RemoveComponent(index);
            _changed?.Invoke();
            _presenter.Select(_profile);
        }

        private void ShowAddMenu(Control anchor)
        {
            var types = new List<ScriptType>();
            TypeUtils.GetDerivedTypes(new ScriptType(typeof(VolumeComponent)), types);
            types.RemoveAll(t => !t.CanCreateInstance || t.IsAbstract ||
                t.Type == typeof(GlobalIlluminationVolumeComponent) || t.Type == typeof(AntiAliasingVolumeComponent));
            types.Sort((a, b) => string.CompareOrdinal(a.Name, b.Name));
            var menu = new ContextMenu();
            foreach (var type in types)
            {
                string name = type.TypeName;
                var button = menu.AddButton(FlaxEditor.Utilities.Utils.GetPropertyNameUI(type.Name.Replace("VolumeComponent", "")), () => Add(name));
                button.Enabled = !Array.Exists(_profile.Components, e => e.TypeName == name);
            }
            menu.Show(anchor, new Float2(0, anchor.Height));
        }

        public void SyncComponents()
        {
            if (_profile == null || _synchronizing)
                return;
            _synchronizing = true;
            try
            {
                var entries = _profile.Components;
                bool changed = false;
                for (int i = 0; i < entries.Length; i++)
                {
                    if (_profile.GetComponent(i) == null)
                        continue;
                    string data = _profile.GetComponentData(i);
                    if (entries[i].Data == data)
                        continue;
                    entries[i].Data = data;
                    changed = true;
                }
                if (changed)
                {
                    using (new UndoBlock(_undo, _profile, "Edit Volume Override"))
                        _profile.Components = entries;
                    _changed?.Invoke();
                }
            }
            finally { _synchronizing = false; }
        }

        private void OnUndoRedo(IUndoAction action)
        {
            _presenter.Select(null);
            _presenter.Select(_profile);
            _changed?.Invoke();
        }

        public override void Update(float deltaTime)
        {
            base.Update(deltaTime);
            Height = _presenter.Panel.Height;
        }

        public override void OnDestroy()
        {
            if (IsDisposing)
                return;
            if (_undo != null)
            {
                _undo.UndoDone -= OnUndoRedo;
                _undo.RedoDone -= OnUndoRedo;
            }
            _presenter.Select(null);
            _profile = null;
            _changed = null;
            base.OnDestroy();
        }
    }
}
