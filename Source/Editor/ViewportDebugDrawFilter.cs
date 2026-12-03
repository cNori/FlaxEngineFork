// Copyright (c) Wojciech Figat. All rights reserved.

using System;
using System.Collections.Generic;
using System.Linq;
using FlaxEditor.GUI.ContextMenu;
using FlaxEditor.GUI.Input;
using FlaxEditor.Scripting;
using FlaxEngine;
using FlaxEngine.GUI;
using JsonSerializer = FlaxEngine.Json.JsonSerializer;

namespace FlaxEditor
{
    /// <summary>Per-viewport visibility of exact actor and script debug callback types.</summary>
    [HideInEditor]
    public sealed class ViewportDebugDrawFilter : IDisposable
    {
        private readonly SceneRenderTask _task;
        private readonly HashSet<string> _actors = new HashSet<string>(StringComparer.Ordinal);
        private readonly HashSet<string> _scripts = new HashSet<string>(StringComparer.Ordinal);
        private bool _actorsVisible = true, _scriptsVisible = true;
        private IntPtr _native;

        internal ViewportDebugDrawFilter(SceneRenderTask task)
        {
            _task = task;
        }

        /// <summary>Gets whether callbacks for the exact type are visible. Actor and script switches are independent.</summary>
        public bool IsTypeVisible(string typeName, bool script)
        {
            return (script ? _scriptsVisible : _actorsVisible) != (script ? _scripts : _actors).Contains(typeName);
        }

        /// <summary>Changes visibility for one exact type, without changing derived types or attached scripts.</summary>
        public void SetTypeVisible(string typeName, bool script, bool visible)
        {
            if (string.IsNullOrEmpty(typeName))
                throw new ArgumentException("A full type name is required.", nameof(typeName));
            var overrides = script ? _scripts : _actors;
            bool changed = visible == (script ? _scriptsVisible : _actorsVisible) ? overrides.Remove(typeName) : overrides.Add(typeName);
            if (changed)
                Apply();
        }

        /// <summary>Shows or hides all actor or script callback types, including types loaded later.</summary>
        public void SetAllVisible(bool script, bool visible)
        {
            if (script)
            {
                _scriptsVisible = visible;
                _scripts.Clear();
            }
            else
            {
                _actorsVisible = visible;
                _actors.Clear();
            }
            Apply();
        }

        /// <summary>Restores all actor and script debug callback types.</summary>
        public void Reset()
        {
            _actorsVisible = _scriptsVisible = true;
            _actors.Clear();
            _scripts.Clear();
            Apply();
        }

        private void Apply()
        {
            if (!_task)
                return;
            if (_native == IntPtr.Zero)
                _native = DebugDraw.AllocateTypeFilter();
            DebugDraw.ConfigureTypeFilter(_native, _actorsVisible, _scriptsVisible, _actors.ToArray(), _scripts.ToArray());
            _task.DebugDrawTypeFilter = _native;
        }

        private sealed class Settings
        {
            public bool ActorsVisible = true;
            public bool ScriptsVisible = true;
            public string[] Actors = Array.Empty<string>();
            public string[] Scripts = Array.Empty<string>();
        }

        /// <summary>Serializes names and visibility for editor layout persistence.</summary>
        public string Serialize()
        {
            return JsonSerializer.Serialize(new Settings
            {
                ActorsVisible = _actorsVisible, ScriptsVisible = _scriptsVisible,
                Actors = _actors.OrderBy(x => x, StringComparer.Ordinal).ToArray(),
                Scripts = _scripts.OrderBy(x => x, StringComparer.Ordinal).ToArray(),
            });
        }

        /// <summary>Restores an editor layout filter without retaining scripting type references.</summary>
        public void Deserialize(string data)
        {
            if (string.IsNullOrEmpty(data))
                return;
            var settings = JsonSerializer.Deserialize<Settings>(data);
            if (settings == null)
                return;
            _actorsVisible = settings.ActorsVisible;
            _scriptsVisible = settings.ScriptsVisible;
            _actors.Clear();
            _scripts.Clear();
            foreach (string name in settings.Actors ?? Array.Empty<string>())
                if (!string.IsNullOrEmpty(name)) _actors.Add(name);
            foreach (string name in settings.Scripts ?? Array.Empty<string>())
                if (!string.IsNullOrEmpty(name)) _scripts.Add(name);
            Apply();
        }

        private sealed class SearchItem : ContextMenuItem
        {
            public readonly SearchBox Search;

            public SearchItem(ContextMenu menu) : base(menu, 300, 28)
            {
                Parent = menu.ItemsContainer;
                Search = new SearchBox(false, 4, 3, 285) { Parent = this, TooltipText = "Search debug types by name or namespace." };
            }
        }

        internal void BuildMenu(ContextMenu menu)
        {
            var actors = menu.AddChildMenu("Actor types").ContextMenu;
            var scripts = menu.AddChildMenu("Script types").ContextMenu;
            BuildTypeMenu(actors, false, Editor.Instance.CodeEditing.Actors.Get());
            BuildTypeMenu(scripts, true, Editor.Instance.CodeEditing.Scripts.Get());
        }

        private void BuildTypeMenu(ContextMenu menu, bool script, List<ScriptType> available)
        {
            // Copy names only. Cached ScriptType instances can be invalidated by hot reload.
            var names = new SortedSet<string>(available.Select(t => t.TypeName), StringComparer.Ordinal);
            names.Add(script ? typeof(Script).FullName : typeof(Actor).FullName);
            names.UnionWith(script ? _scripts : _actors);
            var buttons = new List<(string Name, ContextMenuButton Button)>();
            void RefreshChecks()
            {
                foreach (var entry in buttons)
                    entry.Button.Icon = IsTypeVisible(entry.Name, script) ? Style.Current.CheckBoxTick : SpriteHandle.Invalid;
            }
            var show = menu.AddButton("Show all", () => { SetAllVisible(script, true); RefreshChecks(); });
            var hide = menu.AddButton("Hide all", () => { SetAllVisible(script, false); RefreshChecks(); });
            show.CloseMenuOnClick = hide.CloseMenuOnClick = false;
            menu.AddSeparator();
            var search = new SearchItem(menu).Search;
            foreach (string name in names.OrderBy(n => n.Substring(n.LastIndexOf('.') + 1), StringComparer.OrdinalIgnoreCase))
            {
                string label = name.Substring(name.LastIndexOf('.') + 1);
                var button = menu.AddButton(label);
                button.TooltipText = name + "\nControls this exact type. Attached scripts have separate switches.";
                button.CloseMenuOnClick = false;
                button.Clicked += () =>
                {
                    SetTypeVisible(name, script, !IsTypeVisible(name, script));
                    RefreshChecks();
                };
                buttons.Add((name, button));
            }
            RefreshChecks();
            search.TextChanged += () =>
            {
                foreach (var entry in buttons)
                    entry.Button.Visible = entry.Name.IndexOf(search.Text, StringComparison.OrdinalIgnoreCase) >= 0;
                menu.PerformLayout();
            };
        }

        /// <inheritdoc />
        public void Dispose()
        {
            if (_native == IntPtr.Zero)
                return;
            if (_task && _task.DebugDrawTypeFilter == _native)
                _task.DebugDrawTypeFilter = IntPtr.Zero;
            DebugDraw.FreeTypeFilter(_native);
            _native = IntPtr.Zero;
        }
    }
}
