    // --- PanelUvEditor.cpp (tools/i18n/coverage.py) ---
    {"UV Editor", "UV 编辑器"},
    {"Open the UV Editor: the Part's UV layout in 2D over the UDIM tiles. Select vertices, edges, faces or islands "
     "(here or on the model), move, rotate and scale them, mark seams, unwrap, pack, set texel density and lay "
     "islands into trim sheet strips. Stretch and texel density show live on the model while you edit.",
     "打开 UV 编辑器：在 UDIM 图块上以 2D 显示部件的 UV 布局。可选择顶点、边、面或岛（在此或在模型上），移动、旋转与"
     "缩放，标记接缝、展开、打包、设置纹素密度，并将岛放入装饰贴图的条带。编辑时，拉伸与纹素密度会实时显示在模型上。"},
    {"Select UV vertices, edges, faces or whole islands (1-4 while the pointer is over the UV view). The selection "
     "converts when you switch.",
     "选择 UV 顶点、边、面或整个岛（指针在 UV 视图上时按 1-4）。切换时选择范围会跟着转换。"},
    {"Unwrap", "展开"},
    {"Unwrap with the chosen method: the selected faces (fitted where they were), or the whole Part (packed). Least "
     "Stretch keeps angles and lengths along the marked seams; Conformal keeps angles; By Face Groups cuts along the "
     "face group borders too; Planar projects each piece; Unfold flattens the current islands again in place, "
     "keeping pins; Auto Seams finds its own. Closed pieces get cut automatically. Runs in the background (Cancel "
     "under the view stops it).",
     "以所选方法展开：所选的面（在原位拟合），或整个部件（并打包）。Least Stretch 沿标记的接缝保留角度与长度"
     "；Conformal 保留角度；By Face Groups 也沿面组边界切割；Planar 投影每个区块；Unfold 在原位重新摊平当前岛并保留"
     "固定；Auto Seams 自行找出接缝。封闭的区块会自动切开。在后台运行（视图下方的取消可停止）。"},
    {"Pack", "打包"},
    {"Pack the selected islands (or all) as large as they fit into the 0-1 tile, or across the Columns x Rows grid of "
     "UDIM tiles: turned to their smallest box, scaled to one texel density, with the margin between them. "
     "Runs in the background (Cancel under the view stops it).",
     "将所选的岛（或全部）以能放下的最大尺寸打包到 0-1 图块，或打包到列数 x 行数的 UDIM 图块格中：旋转到最小包围框，缩"
     "放到相同纹素密度，并保留其间的边距。在后台运行（视图下方的取消可停止）。"},
    {"Packing...", "正在打包..."},
    {"Packing: %d%%", "正在打包：%d%%"},
    {"Unwrapping...", "正在展开..."},
    {"Unwrapping: %d%%", "正在展开：%d%%"},
    {"Stop the Unwrap or Pack that is running; the UVs stay as they are.", "停止正在运行的展开或打包；UV 维持原样。"},
    {"Mark Seam", "标记接缝"},
    {"Mark the selected edges (or the border of the selected faces) as seams: Unwrap cuts there.",
     "将所选的边（或所选面的边界）标记为接缝：展开时会在此切开。"},
    {"Clear Seam", "清除接缝"},
    {"Clear the seams on the selected edges (or the border of the selected faces).",
     "清除所选边（或所选面的边界）上的接缝。"},
    {"Mark every face group border as a seam.", "将每个面组边界标记为接缝。"},
    {"Island Borders", "岛边界"},
    {"Mark every current UV island border as a seam (keeps an imported layout's cuts for Unwrap).",
     "将当前每个 UV 岛的边界标记为接缝（为展开保留导入布局的切口）。"},
    {"Sharp Edges", "锐利边"},
    {"Mark every edge sharper than the angle as a seam (hard-surface models).",
     "将比该角度更锐利的每条边标记为接缝（硬表面模型）。"},
    {"Clear All", "全部清除"},
    {"Clear every marked seam.", "清除所有标记的接缝。"},
    {"Seam Tool", "接缝工具"},
    {"Draw seams on the model: drag along the edges you want cut (each stretch follows the shortest edge path); "
     "Alt+drag clears them. Seams show in red on the model while the UV Editor is open.",
     "在模型上绘制接缝：沿你要切开的边拖动（每段会沿最短的边路径）；Alt+拖动可清除。UV 编辑器打开时，接缝会以红色显示"
     "在模型上。"},
    {"Select in 3D", "在 3D 中选择"},
    {"Select on the model: click or drag over it to select faces, islands, vertices or edges (the UV Editor's mode); "
     "Alt removes. The selection shows in both views.",
     "在模型上选择：在模型上单击或拖动即可选择面、岛、顶点或边（按 UV 编辑器的模式）；Alt 取消选择。选择范围会同时"
     "显示在两个视图中。"},
    {"Pin", "固定"},
    {"Pin the selected UVs: Unfold and Unwrap keep them where they are (P over the UV view).",
     "固定所选的 UV：Unfold 与展开会让它们维持原位（在 UV 视图上按 P）。"},
    {"Unpin", "取消固定"},
    {"Unpin the selected UVs (Alt+P over the UV view).", "取消固定所选的 UV（在 UV 视图上按 Alt+P）。"},
    {"Weld", "焊接"},
    {"Weld the selected vertices: where they meet across a seam they become one UV each (the seam goes). W over the "
     "UV view.",
     "焊接所选顶点：在接缝两侧相接处各自合为一个 UV（接缝消失）。在 UV 视图上按 W。"},
    {"Split", "分离"},
    {"Split the selection off: the selected edges, or the border of the selected faces, become seams so the faces "
     "move on their own (Y over the UV view).",
     "分离选择范围：所选的边或所选面的边界会成为接缝，让这些面可以独立移动（在 UV 视图上按 Y）。"},
    {"Straighten", "拉直"},
    {"Line the selected vertices up on one horizontal or vertical line (an edge loop, a border).",
     "将所选顶点排成一条水平或垂直线（边环、边界）。"},
    {"Flip U", "翻转 U"},
    {"Mirror the selected islands (or all) left to right.", "将所选的岛（或全部）左右镜像。"},
    {"Flip V", "翻转 V"},
    {"Mirror the selected islands (or all) top to bottom.", "将所选的岛（或全部）上下镜像。"},
    {"Rotate 90", "旋转 90"},
    {"Turn the selection (or everything) a quarter turn counter-clockwise.",
     "将选择范围（或全部）逆时针旋转四分之一圈。"},
    {"Set", "设置"},
    {"Scale the selected islands (or all) to the target texel density.", "将所选的岛（或全部）缩放到目标纹素密度。"},
    {"Match", "统一"},
    {"Give the selected islands (or all) one texel density: their mean, so their sizes match on the surface.",
     "让所选的岛（或全部）使用相同的纹素密度：取其平均值，使它们在表面上的大小一致。"},
    {"Pick", "拾取"},
    {"Take the target texel density from the selected islands (or the whole Part).",
     "从所选的岛（或整个部件）获取目标纹素密度。"},
    {"Pack at Density", "按密度打包"},
    {"Pack at exactly the target texel density, using as many UDIM tiles as it takes (1001, 1002, ..., Columns wide, "
     "then the next row up): every island keeps the same texels per unit across the tiles.",
     "精确按目标纹素密度打包，使用所需数量的 UDIM 图块（1001、1002、...，宽度为列数，然后往上一行）：每个岛在所有图块"
     "上保持相同的每单位纹素数。"},
    {"Assign to Strip", "分配到条带"},
    {"Lay the selected islands into the chosen trim sheet strip: turned lengthwise, scaled to the strip's height and "
     "lined up along u. The texture stays put, so the islands pick up the strip's look.",
     "将所选的岛放入所选的装饰贴图条带：沿长边转向，缩放到条带的高度并沿 u 对齐。贴图不动，因此岛会呈现该条带的外观。"},
    {"Fit the selection (or the whole layout) in the UV view (F over it).",
     "将选择范围（或整个布局）置入 UV 视图（在其上按 F）。"},
    {"What the faces show, here and on the model: Islands (a colour each), Stretch (green: true to the surface; "
     "yellow to red: stretched or squashed; magenta: folded over), Density (texel density; blue: fewer texels than "
     "the mean, red: more) or Plain.",
     "面所显示的内容（此处与模型上）：岛（每个一种颜色）、拉伸（绿色：与表面一致；黄到红：拉伸或挤压；洋红：翻折）、"
     "密度（纹素密度；蓝色：低于平均，红色：高于平均）或单色。"},
    {"Behind the layout: nothing, a checker, or the painted texture (tile 1001).",
     "布局后方：无、棋盘格或绘制的贴图（图块 1001）。"},
    {"Colours on the model", "在模型上显示色彩"},
    {"Show the same colours on the model (islands, stretch, density and the selection), live while you edit.",
     "在模型上显示相同的色彩（岛、拉伸、密度与选择范围），编辑时实时更新。"},
    {"Checker", "棋盘格"},
    {"Checker on the model", "模型上的棋盘格"},
    {"A checker on the model's UVs (tinted per UDIM tile): squares that stay square mean no stretch.",
     "模型 UV 上的棋盘格（按 UDIM 图块着色）：方格保持方正表示没有拉伸。"},
    {"Click to select (Shift adds, Ctrl removes), drag a box; drag the box handles to move, scale (corners) or rotate "
     "(the knob). Keys over the view: 1-4 modes, A all, Alt+A none, Ctrl+I invert, G / R / S move, rotate, scale (X "
     "/ Y lock an axis, Ctrl snaps), F frame, P / Alt+P pin, W weld, Y split. Wheel zooms, right or middle drag pans.",
     "单击即可选择（Shift 加选，Ctrl 减选），拖动出方框；拖动方框控制点可移动、缩放（角落）或旋转（旋钮）。视图上的按"
     "键：1-4 模式，A 全选，Alt+A 全不选，Ctrl+I 反转，G／R／S 移动、旋转、缩放（X／Y 锁定轴，Ctrl 贴齐），F 置入视图"
     "，P／Alt+P 固定，W 焊接，Y 分离。滚轮缩放，右键或中键拖动平移。"},
    {"Least Stretch: angles and lengths, along the marked seams (the default). Conformal (LSCM): angles only. By Face "
     "Groups: also cuts along the face group borders. Planar: each piece projected flat. Unfold Islands: the current "
     "islands flattened again where they are, keeping pins. Auto Seams: finds its own seams.",
     "Least Stretch：沿标记的接缝保留角度与长度（默认）。Conformal (LSCM)：只保留角度。By Face Groups：也沿面组边界"
     "切割。Planar：每个区块投影摊平。Unfold Islands：在原位重新摊平当前岛，并保留固定。Auto Seams：自行找出接缝。"},
    {"Refine %.0f", "精修 %.0f"},
    {"Refine", "精修"},
    {"Least-stretch steps after the conformal start: more keeps lengths better (0 = conformal).",
     "在 Conformal 起始之后的最小拉伸步数：越多越能保持长度（0 = Conformal）。"},
    {"%.0f deg", "%.0f 度"},
    {"Sharp angle", "锐利角度"},
    {"Sharp Edges marks the edges whose faces meet at more than this angle.",
     "“锐利边”会标记两侧面以超过此角度相接的边。"},
    {"Margin %.0f px", "边距 %.0f px"},
    {"Margin", "边距"},
    {"Texels kept free between islands (half of it at the tile borders), at the texture's size.",
     "岛之间保留的空白纹素（图块边缘为一半），以贴图大小计算。"},
    {"Columns %.0f", "列数 %.0f"},
    {"Columns", "列数"},
    {"UDIM tiles across (along u, 1001 onwards; ten make a full UDIM row). Packing fills Columns x Rows tiles and "
     "never goes wider, also when it packs at a fixed texel density.",
     "横向的 UDIM 图块数（沿 u，从 1001 开始；十个为完整的一行 UDIM）。打包会填满列数 x 行数个图块，绝不会更宽，以固"
     "定纹素密度打包时也是如此。"},
    {"UDIM rows up (along v: 1011 sits above 1001). 10 Columns x 2 Rows fills 1001-1020; more tiles, more texels per "
     "island.",
     "往上的 UDIM 行数（沿 v：1011 位于 1001 上方）。10 列 x 2 行会填满 1001-1020；图块越多，每个岛的纹素越多。"},
    {"Turn islands to their smallest box and allow quarter turns, so more fit.",
     "将岛旋转到最小包围框并允许四分之一圈旋转，以放入更多岛。"},
    {"Equal density", "相同密度"},
    {"Scale the islands to one texel density before packing (off: they keep their sizes relative to each other).",
     "打包前将岛缩放到相同的纹素密度（关闭：保持彼此的相对大小）。"},
    {"The texture size densities and margins are measured at (the Part's texture's when it has one).",
     "用来计算密度与边距的贴图大小（部件有贴图时使用其大小）。"},
    {"Target density", "目标密度"},
    {"Texels per unit of surface length that Set and Pack at Density give the islands.",
     "“设置”与“按密度打包”为岛设置的每单位表面长度纹素数。"},
    {"Strips", "条带"},
    {"The sheet's horizontal strips: a count (4 equal strips), heights from the top (0.5,0.25,0.25), or v ranges "
     "(0-0.5;0.5-1). They show over tile 1001.",
     "贴图上的水平条带：数量（4 条等宽条带）、从上方起算的高度 (0.5,0.25,0.25)，或 v 范围 (0-0.5;0.5-1)。显示在图块 "
     "1001 上。"},
    {"Fit width", "符合宽度"},
    {"Squeeze or stretch the row to fill u 0-1 exactly; off keeps the islands' proportions (trims repeat in u).",
     "压缩或拉伸该行以刚好填满 u 0-1；关闭时保持岛的比例（装饰在 u 方向重复）。"},
    {"Checker %.0f per tile", "每个图块 %.0f 格棋盘"},
    {"Paint stays on the model", "绘制保留在模型上"},
    {"When the Part has a painted texture, every UV edit moves the paint with it (re-projected onto the new layout in "
     "the same undo step), so the model looks the same. Off: the texture stays put and the model shows the UVs' new "
     "place on it (what trim sheets want).",
     "部件有绘制贴图时，每次编辑 UV 都会连同绘制一起移动（在同一个撤销步骤中重新投影到新布局），让模型外观不变。关闭"
     "：贴图不动，模型会显示 UV 在贴图上的新位置（装饰贴图需要这样）。"},
