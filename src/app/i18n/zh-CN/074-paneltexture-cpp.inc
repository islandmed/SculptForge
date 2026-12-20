    // --- PanelTexture.cpp (tools/i18n/coverage.py) ---
    {"Paint into the vertices (vertex paint): the colour resolution is the mesh's. Shown when the Part has a texture "
     "(Tool > Texture Image).",
     "绘制到顶点（顶点绘制）：色彩分辨率取决于网格。部件有贴图时显示（工具 > 纹理图像）。"},
    {"Paint into the Part's texture: the colour resolution comes from the texture, not the mesh. The Paint brush, Rgb "
     "sculpting, fills and Paint Layers all work on it.",
     "绘制到部件的贴图：色彩分辨率来自贴图而非网格。Paint 笔刷、Rgb 雕刻、填满与绘制图层都作用于贴图。"},
    {"Start texture painting: give the Part a texture (the size chosen in Tool > Texture Image, 2K by default) so paint "
     "goes into texels instead of vertices, and the detail comes from the texture, not the mesh. Without UVs, Auto "
     "UV unwraps the model first (in the background, with its progress in the status bar).",
     "开始贴图绘制：为部件加上贴图（大小在工具 > 纹理图像中选择，默认 2K），让绘制写入纹素而非顶点，细节来自贴图而非网"
     "格。没有 UV 时，自动 UV 会先展开模型（在后台进行，进度显示在状态栏）。"},
    {"Show the painted texture on the model (multiplied over the material, like vertex paint).",
     "在模型上显示绘制的贴图（以色彩增值叠在材质上，与顶点绘制相同）。"},
    {"Unwrap the Part automatically: cut it into UV islands and pack them, so any sculpt can carry a texture. "
     "Replaces existing UVs (undoable). Runs in the background; big meshes can take a minute or more.",
     "自动展开部件：切割成 UV 岛并打包，让任何雕刻都能带有贴图。会替换现有的 UV（可撤销）。在后台运行；大型网格可能"
     "需要一分钟以上。"},
    {"Give the Part a texture of the chosen size to paint into (white). Needs UVs: Auto UV makes them. Replaces an "
     "existing texture (undoable).",
     "为部件加上所选大小的贴图以供绘制（白色）。需要 UV：自动 UV 可生成。会替换现有贴图（可撤销）。"},
    {"Show the texture with the UV layout drawn over it, below these buttons.",
     "在这些按钮下方显示叠有 UV 布局的贴图。"},
    {"Bake the vertex paint (all paint layers) into the active texture layer. Makes a 2K texture if there is none.",
     "将顶点绘制（所有绘制图层）烘焙到当前贴图图层。若没有贴图会创建 2K 贴图。"},
    {"Copy the texture into the vertex paint of every vertex (detail finer than the mesh is lost).",
     "将贴图复制到每个顶点的顶点绘制（比网格更细的细节会遗失）。"},
    {"Save the texture (every visible layer composited) as a PNG image.",
     "将贴图（合成所有可见图层）保存为 PNG 图像。"},
    {"Load an image as the Part's texture (replacing its layers; undoable).",
     "加载图像作为部件的贴图（替换其图层；可撤销）。"},
    {"Remove the Part's texture (undoable). Painting goes back to the vertices.",
     "移除部件的贴图（可撤销）。绘制会回到顶点。"},
    {"Voxel Remesh and Quad Remesh keep a painted texture: the new mesh gets Auto UVs and the texture (every layer) "
     "is projected onto it from the old surface, in the same undo step. Off: the texture is dropped. Merging Parts "
     "keeps textures too. Shown under Remesh and Quad Remesh when the Part has a texture.",
     "体素重新网格化与 Quad Remesh 会保留绘制贴图：新网格会自动 UV，贴图（所有图层）会从旧表面投影上去，属于同一个撤"
     "销步骤。关闭：丢弃贴图。合并部件也会保留贴图。部件有贴图时显示于重新网格化与 Quad Remesh 下方。"},
    {"Keep the painted texture: the new mesh gets Auto UVs and the texture (every layer) is projected onto it from "
     "the old surface, in the same undo step (it adds the Auto UV time). Off: the texture is dropped. Scripts: "
     "keep_texture=false.",
     "保留绘制贴图：新网格会自动 UV，贴图（所有图层）会从旧表面投影上去，属于同一个撤销步骤（会增加自动 UV 的时间）"
     "。关闭：丢弃贴图。脚本：keep_texture=false。"},
    {"Unwrapping the Part in the background; you can keep working.", "正在后台展开部件；你可以继续工作。"},
    {"Size of a new texture: 1K, 2K (the default), 4K or 8K texels square. Bigger holds finer paint and uses more "
     "memory (8K: 256 MB per layer).",
     "新贴图的大小：边长 1K、2K（默认）、4K 或 8K 纹素。越大可容纳越细的绘制，也使用越多内存（8K：每个图层 256 MB）"
     "。"},
    {"The texture with the Part's UV layout over it (island borders on big meshes). Paint on the model; the texture "
     "fills in here.",
     "叠有部件 UV 布局的贴图（大型网格只显示岛边界）。在模型上绘制；贴图会在此处填入。"},
