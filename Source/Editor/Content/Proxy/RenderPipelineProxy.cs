// Copyright (c) Wojciech Figat. All rights reserved.

using System;
using FlaxEditor.Scripting;
using FlaxEditor.Windows;
using FlaxEditor.Windows.Assets;
using FlaxEngine;
using FlaxEngine.Utilities;

namespace FlaxEditor.Content
{
    /// <summary>Opens render pipeline assets in their dedicated editor.</summary>
    public sealed class RenderPipelineProxy : JsonAssetProxy
    {
        /// <inheritdoc />
        public override string Name => "Render Pipeline";

        /// <inheritdoc />
        public override string TypeName => typeof(RenderPipeline).FullName;

        /// <inheritdoc />
        public override bool IsProxyFor(ContentItem item)
        {
            if (!(item is JsonAssetItem json))
                return false;
            return new ScriptType(typeof(RenderPipeline)).IsAssignableFrom(TypeUtils.GetType(json.TypeName));
        }

        /// <inheritdoc />
        public override EditorWindow Open(Editor editor, ContentItem item)
        {
            return new RenderPipelineWindow(editor, (AssetItem)item);
        }
    }
}
