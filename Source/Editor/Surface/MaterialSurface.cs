// Copyright (c) Wojciech Figat. All rights reserved.

using System;
using System.Collections.Generic;
using FlaxEditor.Content;
using FlaxEditor.Scripting;
using FlaxEngine;

namespace FlaxEditor.Surface
{
    /// <summary>
    /// The Visject Surface implementation for the materials editor.
    /// </summary>
    /// <seealso cref="FlaxEditor.Surface.VisjectSurface" />
    [HideInEditor]
    public partial class MaterialSurface : VisjectSurface
    {
        /// <inheritdoc />
        public MaterialSurface(IVisjectSurfaceOwner owner, Action onSave = null, FlaxEditor.Undo undo = null)
        : base(owner, onSave, undo, CreateMaterialStyle(), Archetypes.BlenderNodes.CreateGroups())
        {
        }

        private static SurfaceStyle CreateMaterialStyle()
        {
            var style = SurfaceStyle.CreateStyleHandler(Editor.Instance);
            // Void carries a material/BSDF value here, not an execution impulse.
            style.IsExecutionType = type => type.Type == typeof(MaterialExecutionFlow);
            return style;
        }

        /// <inheritdoc />
        public override bool CanLivePreviewValueChanges => true;

        /// <inheritdoc />
        public override bool UseContextMenuDescriptionPanel => true;

        /// <inheritdoc />
        public override string GetTypeName(ScriptType type)
        {
            if (type.Type == typeof(GPUBufferLayout)) return "Buffer Layout";
            if (type.Type == typeof(MaterialExecutionFlow)) return "Execution";
            if (type.Type == typeof(void))
                return "Material";
            if (type.Type == typeof(FlaxEngine.Object))
                return "Texture";
            return base.GetTypeName(type);
        }

        /// <inheritdoc />
        public override bool CanUseNodeType(GroupArchetype groupArchetype, NodeArchetype nodeArchetype)
        {
            // The protected main Output node switches between Material/World/Light.
            if (groupArchetype.GroupID == 1 && (nodeArchetype.TypeID == 2426 || nodeArchetype.TypeID == 2428)) return false;
            if (groupArchetype.GroupID == 1 && nodeArchetype.TypeID == 55 && Context != null)
                foreach (var node in Context.Nodes)
                    if (node.GroupArchetype.GroupID == 1 && node.Archetype.TypeID == 55) return false;
            return (nodeArchetype.Flags & NodeFlags.MaterialGraph) != 0 && base.CanUseNodeType(groupArchetype, nodeArchetype);
        }

        /// <inheritdoc />
        protected override void OnShowSecondaryContextMenu(FlaxEditor.GUI.ContextMenu.ContextMenu menu, SurfaceControl controlUnderMouse)
        {
            base.OnShowSecondaryContextMenu(menu, controlUnderMouse);
            if (!(Owner is FlaxEditor.Windows.Assets.MaterialWindow window) || !(controlUnderMouse is SurfaceNode node))
                return;
            FlaxEditor.GUI.ContextMenu.ContextMenu outputs = null;
            foreach (var box in node.GetBoxes())
            {
                if (!box.IsOutput || Style.IsExecutionType(box.CurrentType) || !MaterialNodePreviewType(box.CurrentType.Type))
                    continue;
                if (outputs == null)
                {
                    menu.AddSeparator();
                    outputs = menu.AddChildMenu("Node preview").ContextMenu;
                }
                var id = box.ID;
                outputs.AddButton(string.IsNullOrEmpty(box.Text) ? "Output" : box.Text, () => window.ToggleNodePreview(node, id)).Checked = window.IsNodePreviewEnabled(node, id);
            }
        }

        private static bool MaterialNodePreviewType(Type type)
        {
            return type == typeof(void) || type == typeof(float) || type == typeof(int) || type == typeof(bool) ||
                   type == typeof(Float2) || type == typeof(Float3) || type == typeof(Float4) || type == typeof(Color);
        }

        /// <inheritdoc />
        protected internal override NodeArchetype GetParameterGetterNodeArchetype(out ushort groupId)
        {
            groupId = 6;
            if (NodeFactory.GetArchetype(NodeArchetypes, groupId, 1, out _, out var attribute)) return attribute;
            return base.GetParameterGetterNodeArchetype(out groupId);
        }

        /// <inheritdoc />
        protected override bool ValidateDragItem(AssetItem assetItem)
        {
            if (assetItem.IsOfType<Texture>())
                return true;
            if (assetItem.IsOfType<MaterialFunction>())
                return true;
            return base.ValidateDragItem(assetItem);
        }

        /// <inheritdoc />
        protected override void HandleDragDropAssets(List<AssetItem> objects, DragDropEventArgs args)
        {
            for (int i = 0; i < objects.Count; i++)
            {
                var assetItem = objects[i];
                SurfaceNode node = null;

                if (assetItem.IsOfType<Texture>())
                {
                    node = Context.SpawnNode(1,2075,args.SurfaceLocation,new object[] {assetItem.ID,0,0,0,0f});
                }
                else if (assetItem.IsOfType<MaterialFunction>())
                {
                    node = Context.SpawnNode(1, 24, args.SurfaceLocation, new object[] { assetItem.ID });
                }

                if (node != null)
                {
                    args.SurfaceLocation.Y += node.Height + 10;
                }
            }

            base.HandleDragDropAssets(objects, args);
        }
    }
}
