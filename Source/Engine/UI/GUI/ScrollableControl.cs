// Copyright (c) Wojciech Figat. All rights reserved.

namespace FlaxEngine.GUI
{
    /// <summary>
    /// Base class for container controls that can offset controls in a view (eg. scroll panels).
    /// </summary>
    /// <seealso cref="FlaxEngine.GUI.ContainerControl" />
    public class ScrollableControl : ContainerControl
    {
        /// <summary>
        /// The view offset. Useful to offset contents of the container (used by the scrollbars and drop panels).
        /// </summary>
        protected Float2 _viewOffset;

        /// <summary>
        /// Gets current view offset for all the controls (used by the scroll bars).
        /// </summary>
        [HideInEditor, NoSerialize]
        public Float2 ViewOffset
        {
            get => _viewOffset;
            set => SetViewOffset(ref value);
        }

        /// <summary>
        /// Sets the view offset.
        /// </summary>
        /// <param name="value">The value.</param>
        protected virtual void SetViewOffset(ref Float2 value)
        {
            _viewOffset = value;
            OnViewOffsetChanged();
        }

        /// <summary>
        /// Called when view offset gets changed.
        /// </summary>
        protected virtual void OnViewOffsetChanged()
        {
        }

        /// <inheritdoc />
        protected override void DrawChildren()
        {
            // Draw all visible child controls
            bool hasViewOffset = !_viewOffset.IsZero;
            bool cull = CullChildren;
            Rectangle clipping = default;
            Matrix3x3 global = default;
            if (cull)
            {
                Render2D.PeekClip(out clipping);
                Render2D.PeekTransform(out global);
            }
            for (int i = 0; i < _children.Count; i++)
            {
                var child = _children[i];

                if (child.Visible)
                {
                    Matrix3x3 transform = child._cachedTransform;
                    if (hasViewOffset && child.IsScrollable)
                    {
                        transform.M31 += _viewOffset.X;
                        transform.M32 += _viewOffset.Y;
                    }

                    if (cull)
                    {
                        Matrix3x3.Multiply(ref transform, ref global, out var world);
                        // Include both axes so rotated and negatively scaled controls remain conservative.
                        float wx = child.Width * world.M11, hx = child.Height * world.M21;
                        float wy = child.Width * world.M12, hy = child.Height * world.M22;
                        var bounds = new Rectangle(world.M31 + Mathf.Min(0, wx) + Mathf.Min(0, hx), world.M32 + Mathf.Min(0, wy) + Mathf.Min(0, hy), Mathf.Abs(wx) + Mathf.Abs(hx), Mathf.Abs(wy) + Mathf.Abs(hy));
                        if (!ShouldDrawChild(child, ref bounds, ref clipping))
                            continue;
                    }
                    Render2D.PushTransform(ref transform);
                    child.Draw();
                    Render2D.PopTransform();
                }
            }
        }

        /// <summary>Tests a child's screen-space bounds against the current draw clip.</summary>
        protected virtual bool ShouldDrawChild(Control child, ref Rectangle bounds, ref Rectangle clipping)
        {
            return clipping.Intersects(ref bounds);
        }

        /// <inheritdoc />
        public override bool IntersectsChildContent(Control child, Float2 location, out Float2 childSpaceLocation)
        {
            // Apply offset on scrollable controls
            if (child.IsScrollable)
                location -= _viewOffset;

            return child.IntersectsContent(ref location, out childSpaceLocation);
        }

        /// <inheritdoc />
        public override bool IntersectsContent(ref Float2 locationParent, out Float2 location)
        {
            // Little workaround to prevent applying offset when performing intersection test with this scrollable control.
            // Note that overriden PointFromParent applies view offset.
            location = base.PointFromParent(ref locationParent);
            return ContainsPoint(ref location);
        }

        /// <inheritdoc />
        public override Float2 PointToParent(ref Float2 location)
        {
            return base.PointToParent(ref location) + _viewOffset;
        }

        /// <inheritdoc />
        public override Float2 PointFromParent(ref Float2 location)
        {
            return base.PointFromParent(ref location) - _viewOffset;
        }
    }
}
