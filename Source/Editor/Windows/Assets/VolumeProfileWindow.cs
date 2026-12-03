// Copyright (c) Wojciech Figat. All rights reserved.
using FlaxEditor.Content;
using FlaxEditor.CustomEditors.GUI;
using FlaxEditor.GUI;
using FlaxEngine;
using FlaxEngine.GUI;

namespace FlaxEditor.Windows.Assets
{
    /// <summary>Edits a reusable profile using the same component inspector as volumes.</summary>
    public sealed class VolumeProfileWindow : AssetEditorWindowBase<JsonAsset>
    {
        private readonly Undo _undo = new Undo();
        private readonly ToolStripButton _save;
        private readonly Panel _panel;
        private VolumeProfileControl _control;
        private VolumeProfile _profile;
        public VolumeProfile Instance => _profile;

        public VolumeProfileWindow(Editor editor, AssetItem item) : base(editor, item)
        {
            var input = editor.Options.Options.Input;
            _save = _toolstrip.AddButton(editor.Icons.Generic_Save, Save).LinkTooltip("Save", ref input.Save);
            _toolstrip.AddButton(editor.Icons.Generic_Undo, Undo).LinkTooltip("Undo", ref input.Undo);
            _toolstrip.AddButton(editor.Icons.Generic_Redo, Redo).LinkTooltip("Redo", ref input.Redo);
            _panel = new Panel { AnchorPreset = AnchorPresets.StretchAll, Offsets = new Margin(0, 0, _toolstrip.Bottom, 0), ScrollBars = ScrollBars.Vertical, Parent = this };
            InputActions.Add(o => o.Undo, Undo);
            InputActions.Add(o => o.Redo, Redo);
        }

        public void Add(string typeName) => _control.Add(typeName);
        public void Remove(int index) => _control.Remove(index);
        private void Undo() => _undo.PerformUndo();
        private void Redo() => _undo.PerformRedo();

        protected override void OnAssetLoaded()
        {
            _control?.Dispose();
            _profile = Asset.Instance as VolumeProfile;
            _control = new VolumeProfileControl { Parent = _panel, AnchorPreset = AnchorPresets.HorizontalStretchTop, Offsets = Margin.Zero };
            _control.Bind(_profile, _undo, MarkAsEdited);
            _undo.Clear();
            ClearEditedFlag();
            base.OnAssetLoaded();
        }

        public override void Save()
        {
            if (_profile == null || Asset.WaitForLoaded())
                return;
            _control.SyncComponents();
            if (Editor.SaveJsonAsset(_item.Path, _profile))
            {
                Editor.LogError("Cannot save volume profile.");
                return;
            }
            ClearEditedFlag();
        }

        protected override void UpdateToolstrip()
        {
            _save.Enabled = IsEdited;
            base.UpdateToolstrip();
        }
        protected override void OnScriptsReloadBegin() => Close(ClosingReason.ScriptsReload);
        protected override void DiscardChanges()
        {
            _control?.Dispose();
            _control = null;
            Asset?.ClearInstance();
            _profile = null;
            base.DiscardChanges();
        }
        public override void OnDestroy()
        {
            if (IsDisposing)
                return;
            _control?.Dispose();
            _control = null;
            _profile = null;
            _undo.Dispose();
            base.OnDestroy();
        }
    }
}
