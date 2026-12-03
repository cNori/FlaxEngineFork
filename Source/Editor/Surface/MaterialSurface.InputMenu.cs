// Copyright (c) Wojciech Figat. All rights reserved.
using System;
using System.Collections.Generic;
using MaterialMenu = FlaxEditor.GUI.ContextMenu.ContextMenu;
using FlaxEngine;

namespace FlaxEditor.Surface
{
    public partial class MaterialSurface
    {
        private MaterialMenu _materialAddMenu;

        /// <inheritdoc />
        public override bool IsPrimaryMenuOpened => (_materialAddMenu != null && _materialAddMenu.Visible) || base.IsPrimaryMenuOpened;

        /// <inheritdoc />
        public override void ShowPrimaryMenu(Float2 location, bool moveSurface = false, string input = null)
        {
            // The searchable connection-aware menu is retained for typing and dragged sockets.
            if (IsConnecting || !string.IsNullOrEmpty(input))
            {
                _materialAddMenu?.Hide();
                base.ShowPrimaryMenu(location, moveSurface, input);
                return;
            }
            if (!CanEdit)
                return;
            _materialAddMenu?.Dispose();
            _materialAddMenu = BuildMaterialAddMenu(location);
            _materialAddMenu.Show(this, location + new Float2(5));
        }

        private MaterialMenu BuildMaterialAddMenu(Float2 location)
        {
            var root = new MaterialMenu { MaximumItemsInViewCount = 28 };
            root.AddButton("Searchâ€¦", () => base.ShowPrimaryMenu(location));
            root.AddSeparator();
            var menus = new Dictionary<string, MaterialMenu>();
            foreach (var group in NodeArchetypes)
            {
                foreach (var archetype in group.Archetypes)
                {
                    if ((archetype.Flags & NodeFlags.NoSpawnViaGUI) != 0 || !CanUseNodeType(group, archetype))
                        continue;
                    var menu = root;
                    string path = string.Empty;
                    foreach (var part in group.Name.Split('/'))
                    {
                        var name = part.Trim();
                        path += "/" + name;
                        if (!menus.TryGetValue(path, out var child))
                        {
                            child = menu.AddChildMenu(name).ContextMenu;
                            child.MaximumItemsInViewCount = 28;
                            menus.Add(path, child);
                        }
                        menu = child;
                    }
                    var capturedGroup = group;
                    var capturedArchetype = archetype;
                    menu.AddButton(archetype.Title, () =>
                    {
                        if (!CanEdit)
                            return;
                        var node = Context.SpawnNode(capturedGroup, capturedArchetype, _rootControl.PointFromParent(location));
                        if (node != null)
                            Select(node);
                    }).TooltipText = archetype.Description;
                }
            }
            return root;
        }

        /// <inheritdoc />
        public override void OnDestroy()
        {
            _materialAddMenu?.Dispose();
            _materialAddMenu = null;
            base.OnDestroy();
        }
    }
}
