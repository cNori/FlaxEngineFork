// Copyright (c) Wojciech Figat. All rights reserved.
using System;
using System.IO;
using System.Collections.Generic;
using FlaxEditor.Scripting;
using FlaxEditor.Content.Settings;
using FlaxEditor.CustomEditors.Editors;
using FlaxEditor.CustomEditors.GUI;
using FlaxEngine;

namespace FlaxEditor.CustomEditors.Dedicated
{
    internal static class VolumeProfileInspector
    {
        public static void Draw(LayoutElementsContainer layout, JsonAsset asset, object owner, Undo undo, Action<JsonAsset> assign, Action rebuild)
        {
            var group = layout.Group("Volume Overrides");
            if (!asset)
            {
                group.Label("No profile: this volume contributes no effects.");
                group.Button("Create Profile").Button.Clicked += () =>
                {
                    string directory = Path.Combine(Globals.ProjectContentFolder, "Volume Profiles");
                    Directory.CreateDirectory(directory);
                    string path = Path.Combine(directory, "Volume Profile.json");
                    for (int i = 1; File.Exists(path); i++)
                        path = Path.Combine(directory, $"Volume Profile {i}.json");
                    var profile = new VolumeProfile();
                    bool failed = Editor.SaveJsonAsset(path, profile);
                    FlaxEngine.Object.DestroyNow(profile);
                    if (failed)
                    {
                        Editor.LogError("Cannot create volume profile.");
                        return;
                    }
                    var created = FlaxEngine.Content.Load<JsonAsset>(path);
                    if (!created || created.WaitForLoaded())
                        return;
                    using (new UndoBlock(undo, owner, "Assign Volume Profile"))
                        assign(created);
                    rebuild();
                };
                return;
            }
            if (!(asset.Instance is VolumeProfile source))
            {
                group.Label("Loading volume profile...");
                return;
            }
            group.Button("Open Profile").Button.Clicked += () => Editor.Instance.Windows.ContentWin.Open(Editor.Instance.ContentDatabase.FindAsset(asset.ID));
            var control = group.Custom<VolumeProfileControl>().CustomControl;
            control.Bind(source, undo, () =>
            {
                if (Editor.SaveJsonAsset(asset.Path, source))
                    Editor.LogError("Cannot save volume profile.");
            });
        }
    }

    [CustomEditor(typeof(PostFxVolume)), DefaultEditor]
    internal sealed class PostFxVolumeEditor : ActorEditor
    {
        private JsonAsset _asset;
        private VolumeProfile _instance;
        public override void Initialize(LayoutElementsContainer layout)
        {
            base.Initialize(layout);
            if (Values.Count != 1 || !(Values[0] is PostFxVolume volume))
                return;
            _asset = volume.Profile;
            _instance = _asset?.Instance as VolumeProfile;
            VolumeProfileInspector.Draw(layout, _asset, volume, Presenter.Undo, value =>
            {
                volume.Profile = value;
                if (volume.Scene != null)
                    Editor.Instance.Scene.MarkSceneEdited(volume.Scene);
            }, RebuildLayoutOnRefresh);
        }
        public override void Refresh()
        {
            base.Refresh();
            if (Values.Count == 1 && Values[0] is PostFxVolume volume &&
                (_asset != volume.Profile || _instance != (_asset?.Instance as VolumeProfile)))
                RebuildLayoutOnRefresh();
        }
    }

    // Global values apply directly; they do not have volume override checkboxes.
    internal sealed class GlobalGISettingsEditor : GenericEditor
    {
        public override DisplayStyle Style => DisplayStyle.InlineIntoParent;
        protected override List<ItemInfo> GetItemsForType(ScriptType type)
        {
            var items = GetItemsForType(type, true, true);
            items.RemoveAll(item => item.Info.Name == "Reflections");
            return items;
        }
    }

    [CustomEditor(typeof(GraphicsSettings)), DefaultEditor]
    internal sealed class GraphicsSettingsEditor : GenericEditor
    {
        private JsonAsset _asset;
        private VolumeProfile _instance;
        public override void Initialize(LayoutElementsContainer layout)
        {
            base.Initialize(layout);
            if (Values.Count != 1 || !(Values[0] is GraphicsSettings settings))
                return;
            _asset = settings.DefaultVolumeProfile;
            _instance = _asset?.Instance as VolumeProfile;
            VolumeProfileInspector.Draw(layout, _asset, settings, Presenter.Undo, value =>
            {
                settings.DefaultVolumeProfile = value;
                Graphics.DefaultVolumeProfile = value;
            }, RebuildLayoutOnRefresh);
        }
        public override void Refresh()
        {
            base.Refresh();
            if (Values.Count == 1 && Values[0] is GraphicsSettings settings &&
                (_asset != settings.DefaultVolumeProfile || _instance != (_asset?.Instance as VolumeProfile)))
                RebuildLayoutOnRefresh();
        }
    }
}
