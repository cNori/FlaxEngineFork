// Copyright (c) Wojciech Figat. All rights reserved.
using System;
using System.Collections.Generic;
using System.Reflection;
namespace FlaxEngine
{
    /// <summary>Base for independently overridden parameters in user-defined volume components.</summary>
    [Serializable]
    public abstract class VolumeParameter
    {
        public bool OverrideState;
        internal abstract object Capture();
        internal abstract void Restore(object value);
        internal abstract void Interpolate(VolumeParameter source, float weight);
    }
    /// <summary>A typed volume value. Discrete values choose the contributing source when its weight is positive.</summary>
    [Serializable]
    public class VolumeParameter<T> : VolumeParameter
    {
        public T Value;
        public VolumeParameter()
        {
        }
        public VolumeParameter(T value, bool overrideState = false)
        {
            Value = value;
            OverrideState = overrideState;
        }
        protected virtual T Interp(T from, T to, float weight) => weight > 0 ? to : from;
        internal override object Capture() => Value;
        internal override void Restore(object value)
        {
            Value = (T)value;
            OverrideState = false;
        }
        internal override void Interpolate(VolumeParameter source, float weight)
        {
            if (source is VolumeParameter<T> typed && typed.OverrideState)
            {
                Value = Interp(Value, typed.Value, weight);
                OverrideState = true;
            }
        }
    }
    [Serializable]
    public class FloatVolumeParameter : VolumeParameter<float>
    {
        public FloatVolumeParameter()
        {
        }
        public FloatVolumeParameter(float value, bool state = false) : base(value, state) { }
        protected override float Interp(float from, float to, float weight) => Mathf.Lerp(from, to, weight);
    }
    [Serializable]
    public class BoolVolumeParameter : VolumeParameter<bool>
    {
        public BoolVolumeParameter()
        {
        }
        public BoolVolumeParameter(bool value, bool state = false) : base(value, state) { }
    }
    [Serializable]
    public class IntVolumeParameter : VolumeParameter<int>
    {
        public IntVolumeParameter()
        {
        }
        public IntVolumeParameter(int value, bool state = false) : base(value, state) { }
        protected override int Interp(int from, int to, float weight) => (int)Math.Round((double)from + ((double)to - from) * weight);
    }
    [Serializable]
    public class ColorVolumeParameter : VolumeParameter<Color>
    {
        public ColorVolumeParameter()
        {
        }
        public ColorVolumeParameter(Color value, bool state = false) : base(value, state) { }
        protected override Color Interp(Color from, Color to, float weight) => Color.Lerp(from, to, weight);
    }
    [Serializable]
    public class Float2VolumeParameter : VolumeParameter<Float2>
    {
        public Float2VolumeParameter()
        {
        }
        public Float2VolumeParameter(Float2 value, bool state = false) : base(value, state) { }
        protected override Float2 Interp(Float2 from, Float2 to, float weight) => Float2.Lerp(from, to, weight);
    }
    [Serializable]
    public class Float3VolumeParameter : VolumeParameter<Float3>
    {
        public Float3VolumeParameter()
        {
        }
        public Float3VolumeParameter(Float3 value, bool state = false) : base(value, state) { }
        protected override Float3 Interp(Float3 from, Float3 to, float weight) => Float3.Lerp(from, to, weight);
    }
    [Serializable]
    public class Float4VolumeParameter : VolumeParameter<Float4>
    {
        public Float4VolumeParameter()
        {
        }
        public Float4VolumeParameter(Float4 value, bool state = false) : base(value, state) { }
        protected override Float4 Interp(Float4 from, Float4 to, float weight) => Float4.Lerp(from, to, weight);
    }
    /// <summary>Managed component with automatic parameter reset and interpolation. Override Render for an image effect, or Apply for settings.</summary>
    public abstract class VolumeEffectComponent : VolumeComponent
    {
        private static readonly Dictionary<Type, FieldInfo[]> Bindings = new Dictionary<Type, FieldInfo[]>();
        private FieldInfo[] _fields;
        private object[] _defaults;
        private void InitializeParameters()
        {
            if (_fields != null)
                return;
            var type = GetType();
            lock (Bindings)
            {
                if (!Bindings.TryGetValue(type, out _fields))
                {
                    var fields = new List<FieldInfo>();
                    for (var current = type; current != null && current != typeof(VolumeEffectComponent); current = current.BaseType)
                        foreach (var field in current.GetFields(BindingFlags.Instance | BindingFlags.Public | BindingFlags.NonPublic | BindingFlags.DeclaredOnly))
                            if (typeof(VolumeParameter).IsAssignableFrom(field.FieldType))
                                fields.Add(field);
                    _fields = fields.ToArray();
                    Bindings[type] = _fields;
                }
            }
            _defaults = new object[_fields.Length];
            for (int i = 0; i < _fields.Length; i++)
                _defaults[i] = (_fields[i].GetValue(this) as VolumeParameter)?.Capture();
        }
        public override void Reset(ref PostProcessSettings defaults)
        {
            InitializeParameters();
            for (int i = 0; i < _fields.Length; i++)
            if (_fields[i].GetValue(this) is VolumeParameter parameter)
                parameter.Restore(_defaults[i]);
        }
        public override void Override(VolumeComponent source, float weight)
        {
            InitializeParameters();
            if (source == null || source.GetType() != GetType())
                return;
            for (int i = 0; i < _fields.Length; i++)
                if (_fields[i].GetValue(this) is VolumeParameter target && _fields[i].GetValue(source) is VolumeParameter other)
                    target.Interpolate(other, weight);
        }
    }
}
