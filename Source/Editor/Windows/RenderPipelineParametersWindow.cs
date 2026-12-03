// Copyright (c) Wojciech Figat. All rights reserved.
using System;
using FlaxEditor.CustomEditors;
using FlaxEngine;
using FlaxEngine.GUI;

namespace FlaxEditor.Windows
{
    /// <summary>Edits the control declarations that become compositor parameter pins.</summary>
    internal sealed class RenderPipelineParametersWindow : EditorWindow
    {
        private sealed class Settings
        {
            public RenderPipelineCompositorParameterGroup[] Groups;
            public RenderPipelineCompositorParameter[] Parameters;
        }
        public RenderPipelineParametersWindow(Editor editor,RenderPipelineCompositorGraph graph,
            Action<RenderPipelineCompositorParameterGroup[],RenderPipelineCompositorParameter[]> save)
            : base(editor,false,ScrollBars.Vertical)
        {
            Title=graph.Name+" Parameters";
            var settings=new Settings {
                Groups=(RenderPipelineCompositorParameterGroup[])(graph.ParameterGroups?.Clone() ?? Array.Empty<RenderPipelineCompositorParameterGroup>()),
                Parameters=(RenderPipelineCompositorParameter[])(graph.Parameters?.Clone() ?? Array.Empty<RenderPipelineCompositorParameter>())
            };
            var presenter=new CustomEditorPresenter(null);
            presenter.Panel.Parent=this;
            presenter.Panel.AnchorPreset=AnchorPresets.StretchAll;
            presenter.Panel.Offsets=Margin.Zero;
            presenter.Select(settings);
            presenter.Modified+=()=> {
                bool rebuild=false;
                for (int i=0;i<(settings.Parameters?.Length??0);i++)
                {
                    var parameter=settings.Parameters[i];
                    object value;
                    try {
                        value=parameter.Type==RenderPipelineParameterType.Boolean ? (object)Convert.ToBoolean(parameter.DefaultValue) :
                              parameter.Type==RenderPipelineParameterType.Float ? (object)Convert.ToSingle(parameter.DefaultValue) : Convert.ToInt32(parameter.DefaultValue);
                    }
                    catch { value=parameter.Type==RenderPipelineParameterType.Boolean ? (object)false : parameter.Type==RenderPipelineParameterType.Float ? (object)0f : 0; }
                    if (parameter.DefaultValue?.GetType()!=value.GetType()) rebuild=true;
                    parameter.DefaultValue=value; settings.Parameters[i]=parameter;
                }
                if (rebuild) presenter.BuildLayoutOnUpdate();
                save(settings.Groups,settings.Parameters);
            };
        }
    }
}
