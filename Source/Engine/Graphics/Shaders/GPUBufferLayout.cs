// Copyright (c) Wojciech Figat. All rights reserved.
using System;
using System.Collections.Generic;

namespace FlaxEngine
{
    partial struct GPUBufferLayoutField
    {
        /// <summary>Field size in bytes. Boolean fields occupy four bytes.</summary>
        public int Size => (uint)Type <= 7 ? ((int)Type % 4 + 1) * 4 : (uint)Type <= 9 ? 4 : 0;
    }

    partial struct GPUBufferLayout
    {
        private static bool IsIdentifier(string name)
        {
            if (string.IsNullOrEmpty(name) || name.Length > 128) return false;
            for (int i = 0; i < name.Length; i++)
            {
                char c = name[i];
                if (!(c >= 'a' && c <= 'z' || c >= 'A' && c <= 'Z' || c == '_' || i > 0 && c >= '0' && c <= '9')) return false;
            }
            switch (name)
            {
            case "struct": case "float": case "float2": case "float3": case "float4": case "int": case "uint": case "bool": case "void": case "if": case "for": case "while": case "return": case "Material": return false;
            default: return true;
            }
        }

        /// <summary>Returns an empty string for a valid layout, or explains the invalid field/stride.</summary>
        public string GetValidationError()
        {
            if (!IsIdentifier(Name)) return "Layout name must be an HLSL identifier.";
            if (Stride <= 0 || Stride > 1048576 || Stride % 4 != 0) return "Stride must be a positive multiple of 4 bytes, no larger than 1 MB.";
            if (Fields == null || Fields.Length == 0 || Fields.Length > 64) return "Define between 1 and 64 fields.";
            var names = new HashSet<string>();
            for (int i = 0; i < Fields.Length; i++)
            {
                var field = Fields[i];
                if (!IsIdentifier(field.Name) || !names.Add(field.Name)) return "Field names must be unique HLSL identifiers.";
                if (field.Size == 0 || field.Offset < 0 || field.Offset % 4 != 0 || field.Offset > Stride - field.Size) return "Field offset/type exceeds the record stride or is not 4-byte aligned.";
                for (int j = 0; j < i; j++)
                    if (field.Offset < Fields[j].Offset + Fields[j].Size && Fields[j].Offset < field.Offset + field.Size) return "Buffer fields overlap.";
            }
            return string.Empty;
        }

        /// <summary>Checks raw shader-resource flags and complete records.</summary>
        public bool IsCompatible(GPUBufferDescription description) => string.IsNullOrEmpty(GetValidationError()) &&
            (description.Flags & (GPUBufferFlags.RawBuffer | GPUBufferFlags.ShaderResource)) == (GPUBufferFlags.RawBuffer | GPUBufferFlags.ShaderResource) &&
            description.Size >= Stride && description.Size % Stride == 0;

        /// <summary>Creates a raw shader-resource buffer description, or an empty description for invalid input.</summary>
        public GPUBufferDescription CreateBufferDescription(int elementCount) => elementCount > 0 && string.IsNullOrEmpty(GetValidationError()) && elementCount <= int.MaxValue / Stride
            ? GPUBufferDescription.Raw(Stride * elementCount, GPUBufferFlags.ShaderResource) : new GPUBufferDescription();
    }
}
