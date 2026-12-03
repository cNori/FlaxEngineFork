// Copyright (c) Wojciech Figat. All rights reserved.
using FlaxEditor.Windows;
using FlaxEditor.Windows.Assets;
using FlaxEngine;
namespace FlaxEditor.Content
{
    /// <summary>Dedicated editor for reusable renderer volume profiles.</summary>
    public sealed class VolumeProfileProxy : JsonAssetProxy
    {
        public override string Name=>"Volume Profile";
        public override string TypeName=>typeof(VolumeProfile).FullName;
        public override bool IsProxyFor(ContentItem item)=>item is JsonAssetItem json && json.TypeName==TypeName;
        public override EditorWindow Open(Editor editor,ContentItem item)=>new VolumeProfileWindow(editor,(AssetItem)item);
    }
}
