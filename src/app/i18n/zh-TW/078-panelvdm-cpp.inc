    // --- PanelVdm.cpp (tools/i18n/coverage.py) ---
    {"Load a vector displacement map for the VDM brush: a 32- or 16-bit OpenEXR from Blender's VDM Brush Baker (or "
     "any EXR whose RGB are X right, Y up, Z out of the surface, in brush radii) or a .sfvdm. It is kept in your "
     "brush library. You can also drop an .exr on the window.",
     "為 VDM 筆刷載入向量位移貼圖：Blender 的 VDM Brush Baker 產生的 32 或 16 位元 OpenEXR（或任何 RGB 為 X 向右、Y "
     "向上、Z 朝表面外、以筆刷半徑為單位的 EXR），或 .sfvdm。會保存在筆刷資源庫中。也可以將 .exr 拖放到視窗中。"},
    {"Add a flat VDM plane to sculpt a new brush on: seen from the top, its border masked so it stays put; the other "
     "Parts are hidden. Sculpt anything (overhangs welcome), then Create VDM.",
     "新增平坦的 VDM 平面以雕刻新筆刷：從頂部觀看，邊界已遮罩以保持不動；其他部件會被隱藏。雕刻任何形狀（歡迎懸垂結構"
     "），再按「建立 VDM」。"},
    {"Turn the sculpted VDM plane into a vector displacement brush: how far every point moved from the flat grid "
     "becomes the map, saved in your brush library and picked as the VDM brush's map Needs the VDM plane (its UVs "
     "record where each point started).",
     "將雕刻好的 VDM 平面轉為向量位移筆刷：每個點相對平坦網格的位移成為貼圖，儲存在筆刷資源庫中，並設為 VDM 筆刷的貼"
     "圖。需要 VDM 平面（其 UV 記錄每個點的起始位置）。"},
    {"Save the VDM brush's map as a 32-bit float OpenEXR, for Blender: add it as the texture of a Draw brush with "
     "Area Plane mapping and Vector Displacement on (Help > User Guide > Sculpting > Vector displacement brushes).",
     "將 VDM 筆刷的貼圖儲存為 32 位元浮點 OpenEXR，供 Blender 使用：將其設為 Draw 筆刷的貼圖，使用 Area Plane 映射並"
     "開啟 Vector Displacement（說明 > 使用指南 > Sculpting > Vector displacement brushes）。"},
    {"For maps that store the surface normal in G instead of B (Y-up apps). Blender's maps and ours need nothing; "
     "maps from other apps depend on how they were exported, so try this if a stamp comes out lying on its side.",
     "適用於將表面法線存在 G 而非 B 的貼圖（Y 軸朝上的軟體）。Blender 與我們的貼圖不需要；其他軟體的貼圖取決於匯出方"
     "式，若印章側躺請試試此選項。"},
    {"Mirror the map's sideways (R) channel when loading: for a stamp that comes out mirrored.",
     "載入時鏡像貼圖的側向 (R) 通道：用於印章左右相反時。"},
    {"Mirror the map's up (G) channel when loading: for a stamp that leans the wrong way.",
     "載入時鏡像貼圖的向上 (G) 通道：用於印章傾向錯誤方向時。"},
    {"Negate the map's height (B) when loading: for a map that digs in where it should rise.",
     "載入時反轉貼圖的高度 (B)：用於該隆起卻凹陷的貼圖。"},
    {"Multiply a loaded map's vectors: for maps saved in other units than the brush radius (1 = as stored).",
     "將已載入貼圖的向量相乘：用於以筆刷半徑以外單位儲存的貼圖（1 = 依原樣）。"},
    {"Quads per side of a new VDM plane. 256 is a good start; divide it (Ctrl+D) for finer detail.",
     "新 VDM 平面每邊的四邊面數。256 是不錯的起點；細分 (Ctrl+D) 可得到更細的細節。"},
    {"What Create VDM calls the new map (a map of the same name is replaced).",
     "「建立 VDM」為新貼圖取的名稱（同名貼圖會被取代）。"},
    {"Pixels a side of the map Create VDM makes. 256 holds most shapes; 512 for fine detail (Blender suggests 512 or "
     "less).",
     "「建立 VDM」所產生貼圖每邊的像素數。256 足以應付大多數形狀；細節用 512（Blender 建議 512 以下）。"},
