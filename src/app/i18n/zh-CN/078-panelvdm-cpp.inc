    // --- PanelVdm.cpp (tools/i18n/coverage.py) ---
    {"Load a vector displacement map for the VDM brush: a 32- or 16-bit OpenEXR from Blender's VDM Brush Baker (or "
     "any EXR whose RGB are X right, Y up, Z out of the surface, in brush radii) or a .sfvdm. It is kept in your "
     "brush library. You can also drop an .exr on the window.",
     "为 VDM 笔刷加载矢量位移贴图：Blender 的 VDM Brush Baker 生成的 32 或 16 位 OpenEXR（或任何 RGB 为 X 向右、Y "
     "向上、Z 朝表面外、以笔刷半径为单位的 EXR），或 .sfvdm。会保存在笔刷资源库中。也可以将 .exr 拖放到窗口中。"},
    {"Add a flat VDM plane to sculpt a new brush on: seen from the top, its border masked so it stays put; the other "
     "Parts are hidden. Sculpt anything (overhangs welcome), then Create VDM.",
     "添加平坦的 VDM 平面以雕刻新笔刷：从顶部观看，边界已遮罩以保持不动；其他部件会被隐藏。雕刻任何形状（欢迎悬垂结构"
     "），再按“创建 VDM”。"},
    {"Turn the sculpted VDM plane into a vector displacement brush: how far every point moved from the flat grid "
     "becomes the map, saved in your brush library and picked as the VDM brush's map Needs the VDM plane (its UVs "
     "record where each point started).",
     "将雕刻好的 VDM 平面转为矢量位移笔刷：每个点相对平坦网格的位移成为贴图，保存在笔刷资源库中，并设为 VDM 笔刷的贴"
     "图。需要 VDM 平面（其 UV 记录每个点的起始位置）。"},
    {"Save the VDM brush's map as a 32-bit float OpenEXR, for Blender: add it as the texture of a Draw brush with "
     "Area Plane mapping and Vector Displacement on (Help > User Guide > Sculpting > Vector displacement brushes).",
     "将 VDM 笔刷的贴图保存为 32 位浮点 OpenEXR，供 Blender 使用：将其设为 Draw 笔刷的贴图，使用 Area Plane 映射并"
     "打开 Vector Displacement（帮助 > 使用指南 > Sculpting > Vector displacement brushes）。"},
    {"For maps that store the surface normal in G instead of B (Y-up apps). Blender's maps and ours need nothing; "
     "maps from other apps depend on how they were exported, so try this if a stamp comes out lying on its side.",
     "适用于将表面法线存在 G 而非 B 的贴图（Y 轴朝上的软件）。Blender 与我们的贴图不需要；其他软件的贴图取决于导出方"
     "式，若印章侧躺请试试此选项。"},
    {"Mirror the map's sideways (R) channel when loading: for a stamp that comes out mirrored.",
     "加载时镜像贴图的侧向 (R) 通道：用于印章左右相反时。"},
    {"Mirror the map's up (G) channel when loading: for a stamp that leans the wrong way.",
     "加载时镜像贴图的向上 (G) 通道：用于印章倾向错误方向时。"},
    {"Negate the map's height (B) when loading: for a map that digs in where it should rise.",
     "加载时反转贴图的高度 (B)：用于该隆起却凹陷的贴图。"},
    {"Multiply a loaded map's vectors: for maps saved in other units than the brush radius (1 = as stored).",
     "将已加载贴图的矢量相乘：用于以笔刷半径以外单位保存的贴图（1 = 按原样）。"},
    {"Quads per side of a new VDM plane. 256 is a good start; divide it (Ctrl+D) for finer detail.",
     "新 VDM 平面每边的四边面数。256 是不错的起点；细分 (Ctrl+D) 可得到更细的细节。"},
    {"What Create VDM calls the new map (a map of the same name is replaced).",
     "“创建 VDM”为新贴图取的名称（同名贴图会被替换）。"},
    {"Pixels a side of the map Create VDM makes. 256 holds most shapes; 512 for fine detail (Blender suggests 512 or "
     "less).",
     "“创建 VDM”所生成贴图每边的像素数。256 足以应付大多数形状；细节用 512（Blender 建议 512 以下）。"},
