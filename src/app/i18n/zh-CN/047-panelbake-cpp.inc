    // --- PanelBake.cpp (tools/i18n/coverage.py) ---
    {"Bake the chosen maps from the source Part(s), or this Part's own top subdivision or micro level, onto its UVs, "
     "in the background. Maps are saved as PNGs (displacement also as a 32-bit EXR, position as a 16-bit PNG) in the "
     "output folder, one set per UDIM tile when the UVs use them, and the normal map shows on the model.",
     "在后台将所选贴图从来源部件，或此部件自己的最高细分层级或微细分层级，烘焙到其 UV 上。贴图以 PNG 保存在输出文件"
     "夹（位移另存为 32 位 EXR，位置为 16 位 PNG），UV 使用 UDIM 时每个图块一组，法线贴图会显示在模型上。"},
    {"Stop the bake that is running. Nothing is written.", "停止运行中的烘焙。不会写入任何文件。"},
    {"Show the baked tangent-space normal map on the low-poly in the viewport (decoded with the same MikkTSpace "
     "tangents a game engine uses), to check it against the high-poly. Turn it off to see the bare low-poly.",
     "在视口中将烘焙好的切线空间法线贴图显示在低模上（使用与游戏引擎相同的 MikkTSpace 切线解码），以便与高模比对。关"
     "闭即可看到原始低模。"},
    {"Open the folder the last bake wrote its maps to.", "打开上次烘焙写入贴图的文件夹。"},
    {"Choose the folder baked maps are written to. Empty: beside your last export, else the project's folder, else "
     "Bakes in your library folder.",
     "选择烘焙贴图的写入文件夹。留空：上次导出的位置旁，否则为项目文件夹，再否则为资源库文件夹中的 Bakes。"},
    {"Maps are baked onto the active Part's UVs: make the low-poly active (it needs UVs from import or from Auto UV "
     "in Tool > Texture Image), and keep the high-poly Part(s) visible.",
     "贴图会烘焙到当前部件的 UV 上：将低模设为当前（需要导入时的 UV，或工具 > 纹理图像中的自动 UV），并让高模部件保持可"
     "见。"},
    {"The high-poly to bake from: one Part, or every visible Part except the active one (the low-poly), or this "
     "Part's own top subdivision level baked onto its lowest level, or its micro level baked onto its base. Hidden "
     "faces of the source are ignored. UVs outside 0..1 bake as UDIM tiles (name.1001.png, ...).",
     "要烘焙的高模来源：单一部件，或除当前部件（低模）外的所有可见部件，或将此部件的最高细分层级烘焙到最低层级，或将"
     "其微细分层级烘焙到基底。来源的隐藏面会被忽略。0..1 以外的 UV 会烘焙为 UDIM 图块（name.1001.png, ...）。"},
    {"Width and height of the maps: 1K, 2K (the default), 4K or 8K. Bake time and memory grow with the area (an 8K "
     "bake holds about 200 MB per map while it runs).",
     "贴图的宽度与高度：1K、2K（默认）、4K 或 8K。烘焙时间与内存随面积增加（8K 烘焙运行时每张贴图约占 200 MB）。"},
    {"AA %.0fx", "抗锯齿 %.0fx"},
    {"Supersampling: n x n rays per texel, averaged. 1 is fastest; 2 (the default) gives clean edges; 4 costs 16 rays "
     "per texel.",
     "超采样：每个纹素 n x n 条光线取平均。1 最快；2（默认）边缘干净；4 每个纹素需 16 条光线。"},
    {"Measure how far the high-poly lies in front of and behind the low-poly before baking, and cast rays just that "
     "far. Turn it off to set Front and Rear yourself (e.g. when rays hit a nearby part).",
     "烘焙前先测量高模位于低模前后的距离，并只投影到该距离。关闭即可自行设置前方与后方（例如光线碰到附近的部件时）。"},
    {"How far in front of the low-poly rays start, as a percentage of the model's size (its bounding-box diagonal). "
     "Raise it when details that stick out come out flat or missing.",
     "光线从低模前方多远开始，以模型大小（其边界框对角线）的百分比表示。凸出的细节变平或遗失时请调高。"},
    {"How far behind the low-poly rays look, as a percentage of the model's size. Raise it when carved detail is "
     "missing; lower it when rays reach the far side of thin parts.",
     "光线往低模后方看多远，以模型大小的百分比表示。雕刻凹陷的细节遗失时请调高；光线碰到薄部件另一侧时请调低。"},
    {"Texels filled around each UV island with the island's edge colours, so seams don't show once the maps are "
     "mipmapped in an engine. 8 is plenty for 2K; use more for 4K and 8K.",
     "以 UV 岛边缘色彩填满每个岛周围的纹素，让贴图在引擎中生成 mipmap 后不会露出接缝。2K 用 8 就够；4K 与 8K 请用更多"
     "。"},
    {"OpenGL (green up) suits Blender, Unity, Godot and Substance. DirectX (green down) is Unreal's native "
     "convention; Send to Unreal flips an OpenGL map on import, so either works there.",
     "OpenGL（绿色朝上）适用于 Blender、Unity、Godot 与 Substance。DirectX（绿色朝下）是 Unreal 的原生惯例；“发送至 "
     "Unreal”会在导入时翻转 OpenGL 贴图，所以两者在那里都可用。"},
    {"Rays per texel for ambient occlusion: more is smoother and slower.",
     "环境光屏蔽每个纹素的光线数：越多越平滑也越慢。"},
    {"How far away geometry still occludes, as a percentage of the model's size. Short: only creases darken. Long: "
     "whole cavities and the insides of shapes darken too.",
     "多远的几何仍会生成屏蔽，以模型大小的百分比表示。短：只有折痕变暗。长：整个凹洞与形体内侧也会变暗。"},
    {"Where the maps are written, as <Part>_normal.png, _ao.png, _displacement.png (+ .exr) and so on. Empty: beside "
     "your last export, else the project's folder, else Bakes in your library folder.",
     "贴图的写入位置，文件名如 <Part>_normal.png、_ao.png、_displacement.png（+ .exr）等。留空：上次导出的位置旁，否则"
     "为项目文件夹，再否则为资源库文件夹中的 Bakes。"},
    {"Also write the displacement as a 32-bit float OpenEXR in world units (for renderers that take real distances). "
     "The 16-bit PNG is always written.",
     "另将位移以世界单位写成 32 位浮点 OpenEXR（适用于使用实际距离的渲染器）。16 位 PNG 始终会写入。"},
    {"Baking on every core in the background; you can keep working.", "正在后台使用所有核心烘焙；你可以继续工作。"},
