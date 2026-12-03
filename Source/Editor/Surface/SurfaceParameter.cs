// Copyright (c) Wojciech Figat. All rights reserved.

using System;
using FlaxEditor.Scripting;
using FlaxEngine;

namespace FlaxEditor.Surface
{
    /// <summary>
    /// Represents parameter in the Surface.
    /// </summary>
    [HideInEditor]
    public class SurfaceParameter
    {
        /// <summary>
        /// The default prefix for drag data used for <see cref="FlaxEditor.Surface.SurfaceParameter"/>.
        /// </summary>
        public const string DragPrefix = "SURFPARAM!?";

        /// <summary>
        /// Parameter type
        /// </summary>
        [NoSerialize, HideInEditor]
        public ScriptType Type;

        /// <summary>
        /// Parameter unique ID
        /// </summary>
        public Guid ID = Guid.Empty;

        /// <summary>
        /// Parameter name
        /// </summary>
        public string Name;

        /// <summary>
        /// True if is exposed outside
        /// </summary>
        public bool IsPublic;

        /// <summary>
        /// Parameter value
        /// </summary>
        public object Value;

        /// <summary>
        /// The metadata.
        /// </summary>
        [NoSerialize, HideInEditor]
        public readonly SurfaceMeta Meta = new SurfaceMeta();

        /// <summary>The GPU buffer record declaration serialized with this parameter.</summary>
        [NoSerialize, HideInEditor]
        public string BufferLayoutJson
        {
            get
            {
                var data=Meta.GetEntry(SurfaceMeta.GPUBufferLayoutMetaTypeID).Data;
                return data==null?null:System.Text.Encoding.UTF8.GetString(data);
            }
            set
            {
                if(string.IsNullOrEmpty(value))Meta.RemoveEntry(SurfaceMeta.GPUBufferLayoutMetaTypeID);
                else Meta.AddEntry(SurfaceMeta.GPUBufferLayoutMetaTypeID,System.Text.Encoding.UTF8.GetBytes(value));
            }
        }

        /// <summary>Structured record type for a GPUBuffer parameter.</summary>
        [NoSerialize, HideInEditor]
        public GPUBufferLayout BufferLayout
        {
            get => Archetypes.ShaderBufferNodes.Parse(BufferLayoutJson ?? Archetypes.ShaderBufferNodes.DefaultLayout);
            set => BufferLayoutJson=Archetypes.ShaderBufferNodes.Serialize(value);
        }

        /// <inheritdoc />
        public override string ToString()
        {
            return $"{Type} {Name} = {Value?.ToString() ?? "null"}";
        }
    }
}
