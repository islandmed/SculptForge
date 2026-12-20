    // --- PanelRetopo.cpp (tools/i18n/coverage.py) ---
    {"Automatic quad retopology: rebuilds the Part as clean, all-quad topology whose edge loops follow the forms, close to Target Quads. Runs in the background (Cancel stops it); undoable. Then divide it and use Part > Project > Project Detail to bring the detail back.", "自动四边面重新拓扑：将部件重建为干净、全四边面的拓扑，其边环顺着形体走，面数接近目标四边面数。在后台运行（“取消”可停止）；可撤销。之后细分它，再用部件 > 投影 > Project Detail 找回细节。"},
    {"The Quad Remesh Guides brush: drag on the model to draw a curve for Quad Remesh's edge loops to follow, around "
     "an eye, the mouth or a joint. A curve that ends where it started becomes a loop. Symmetry mirrors it; "
     "Alt+click a curve to delete it. Pick any brush to sculpt again.",
     "Quad Remesh Guides 笔刷：在模型上拖动画出曲线，让 Quad Remesh 的边环沿着它走，例如眼睛、嘴巴或关节周围。终点"
     "回到起点的曲线会成为环。对称会镜像它；Alt+单击曲线即可删除。选择任何笔刷即可继续雕刻。"},
    {"Delete the last Quad Remesh guide curve drawn (with its mirror copies).",
     "删除最后画的 Quad Remesh 导引曲线（含其镜像副本）。"},
    {"Delete every Quad Remesh guide curve of this Part.", "删除此部件的所有 Quad Remesh 导引曲线。"},
    {"Project Detail", "Project Detail"},
    {"Project the shape and vertex paint of every other visible Part onto this one: each vertex moves along its "
     "normal to the nearest surface within Dist. The mask holds vertices back. Typical use: Quad Remesh a copy, "
     "divide it a few times, show the original, Project Detail.",
     "将所有其他可见部件的形状与顶点绘制投影到此部件上：每个顶点沿法线移动到距离范围内最近的表面。遮罩可固定顶点。典"
     "型用法：对副本运行 Quad Remesh，细分几次，显示原始模型，再 Project Detail。"},
    {"Quick Remesh", "Quick Remesh"},
    {"Remesh after each stroke", "每笔触后重新网格化"},
    {"Remesh after each stroke: skipped, this Part has subdivision levels (a remesh would remove them). %s",
     "每笔触后重新网格化：已跳过，此部件有细分层级（重新网格化会移除它们）。%s"},
    {"Remesh after each stroke: skipped, this Part has sculpt layers (a remesh would remove them). %s",
     "每笔触后重新网格化：已跳过，此部件有雕刻图层（重新网格化会移除它们）。%s"},
    {"%s remeshes it anyway.",
     "按 %s 仍可重新网格化。"},
    {"Tool > Remesh > Remesh remeshes it anyway.",
     "按“工具 > 重新网格化 > 重新网格化”仍可重新网格化。"},
    {"After a stroke that stretched the surface (edges pulled to more than 1.6 times their length), the active Part is remeshed at the Resolution above in the background. Sculpting never waits: a stroke made meanwhile remeshes again. Each remesh is one undo step. A Part with subdivision levels asks first (Freeze Levels and Proceed); a painted texture is carried over (Keep Texture); not on a Part with sculpt layers.",
     "笔触拉伸表面后（边被拉长到原长的 1.6 倍以上），当前部件会在后台以上方的分辨率重新网格化。雕刻不需要等待：期间进行的笔触会再次重新网格化。每次重新网格化为一个撤销步骤。有细分层级的部件会先询问（固定层级并继续）；绘制贴图会保留（保留纹理）；不适用于有雕刻图层的部件。"},
    {"Remeshing in the background. The result replaces the Part when it's done.",
     "正在后台重新网格化。完成后结果会替换部件。"},
    {"Stop Quad Remesh; the Part stays as it is.", "停止 Quad Remesh；部件维持原样。"},
    {"Quad Remesh 2 (default): a curvature-aligned layout solved as one integer grid over the whole model, so poles "
     "appear only where the form needs them and edge loops run unbroken; open guide curves become exact edge loops. "
     "Legacy: the method of SculptForge 0.9 (more poles, a split look).",
     "Quad Remesh 2（默认）：以整个模型为单一整数网格求解的曲率对齐布线，极点只出现在形体需要之处，边环不中断；开放的"
     "导引曲线会成为精确的边环。旧版：SculptForge 0.9 的方法（极点较多，看起来较零碎）。"},
    {"About how many quads Quad Remesh makes (Ctrl+click to type a number). 100% sets it to the Part's current polygon count; 50% and 200% halve and double the Target, click after click.",
     "Quad Remesh 大约生成的四边面数量（按住 Ctrl 并单击可输入数字）。100%设为部件当前的多边形数量；50%和200%会把目标减半或加倍，可连续点击。"},
    {"Halve the target: each click halves Target Quads (the first click starts from the Part's current polygon count).",
     "目标减半：每点一次，目标四边面数 减半（第一次点击从部件当前的多边形数量开始）。"},
    {"Target the Part's current polygon count (to clean up topology without changing its density).",
     "目标为部件当前多边形数量（在不改变密度的情况下整理拓扑）。"},
    {"Double the target: each click doubles Target Quads (the first click starts from the Part's current polygon count).",
     "目标加倍：每点一次，目标四边面数 加倍（第一次点击从部件当前的多边形数量开始）。"},
    {"0: quads all about the same size. Higher: smaller quads where the surface curves, bigger ones on flat areas "
     "(the count stays near the target).",
     "0：四边面大小大致相同。较高：表面弯曲处四边面较小，平坦处较大（数量维持在目标附近）。"},
    {"Edge loops follow the face group borders exactly and the result keeps the face groups. Paint groups where you "
     "want loops (around the eyes, the mouth) to guide the flow.",
     "边环会精确沿着面组边界，结果也会保留面组。在你想要边环的地方（眼睛、嘴巴周围）绘制组，即可引导布线。"},
    {"Hard edges get an edge loop, so they stay sharp (Quad Remesh 2: faces meeting at more than about 60 degrees "
     "along a line at least a few quads long; legacy: more than 50 degrees).",
     "硬边会得到一条边环，因此保持锐利（Quad Remesh 2：沿着至少数个四边面长的线，以超过约 60 度相接的面；旧版：超过 "
     "50 度）。"},
    {"Paint where you want density: red areas get up to 4 times the quads, blue areas down to a quarter, white is "
     "unchanged.",
     "在你想要密度的地方绘制：红色区域最多 4 倍四边面，蓝色区域最少四分之一，白色不变。"},
    {"Keep the Part as it was, hidden, right below the new one (\"<name> Original\"), ready to Project Detail its "
     "detail back. Off: replace it (undo brings it back).",
     "将原部件隐藏保留在新部件正下方（“<name> Original”），随时可用 Project Detail 找回细节。关闭：直接替换（可撤销"
     "恢复）。"},
    {"How clean the new topology is: poles are vertices with other than four edges (fewer is cleaner), corners off "
     "square measure how far quad corners are from 90 degrees, and the distance is how far the new surface strays "
     "from the sculpt (as a percentage of its size; Project Detail brings fine detail back).",
     "新拓扑的干净程度：极点是边数不为四的顶点（越少越干净），非直角角落衡量四边面角落偏离 90 度的程度，距离则是新表"
     "面偏离雕刻的程度（以其大小的百分比表示；Project Detail 可找回细部细节）。"},
    {"How far around each guide curve the edge flow follows it: 0 = only the edge loop on the curve, 100 = about six "
     "quads to each side. The loop on the curve is always made.",
     "布线在每条导引曲线周围跟随的范围：0 = 只有曲线上的边环，100 = 每侧约六个四边面。曲线上的边环一定会创建。"},
    {"How far each vertex looks for the source surface, along its normal, as a fraction of the Part's size. Raise it "
     "if parts don't pick up the detail; lower it where surfaces are close together.",
     "每个顶点沿法线查找来源表面的距离，以部件大小的比例表示。若有部分没获取细节请调高；表面彼此靠近处请调低。"},
    {"Smooth the projected result this many times (softens noise from the source).",
     "将投影结果平滑这么多次（减轻来源的噪波）。"},
    {"Where the source is found on both sides of a vertex, settle halfway between instead of on the nearest.",
     "当来源位于顶点两侧时，停在中间而非最近的一侧。"},
    {"Project the shape (into the active sculpt layer).", "投影形状（到当前雕刻图层）。"},
    {"Vertex Paint", "顶点绘制"},
    {"Project the vertex paint (into the active paint layer) when a source has any.",
     "来源有顶点绘制时将其投影（到当前绘制图层）。"},
