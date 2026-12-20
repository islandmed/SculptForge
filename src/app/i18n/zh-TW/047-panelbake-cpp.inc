    // --- PanelBake.cpp (tools/i18n/coverage.py) ---
    {"Bake the chosen maps from the source Part(s), or this Part's own top subdivision or micro level, onto its UVs, "
     "in the background. Maps are saved as PNGs (displacement also as a 32-bit EXR, position as a 16-bit PNG) in the "
     "output folder, one set per UDIM tile when the UVs use them, and the normal map shows on the model.",
     "在背景中將所選貼圖從來源部件，或此部件自己的最高細分層級或微細分層級，烘焙到其 UV 上。貼圖以 PNG 儲存在輸出資料"
     "夾（位移另存為 32 位元 EXR，位置為 16 位元 PNG），UV 使用 UDIM 時每個圖塊一組，法線貼圖會顯示在模型上。"},
    {"Stop the bake that is running. Nothing is written.", "停止執行中的烘焙。不會寫入任何檔案。"},
    {"Show the baked tangent-space normal map on the low-poly in the viewport (decoded with the same MikkTSpace "
     "tangents a game engine uses), to check it against the high-poly. Turn it off to see the bare low-poly.",
     "在視埠中將烘焙好的切線空間法線貼圖顯示在低模上（使用與遊戲引擎相同的 MikkTSpace 切線解碼），以便與高模比對。關"
     "閉即可看到原始低模。"},
    {"Open the folder the last bake wrote its maps to.", "開啟上次烘焙寫入貼圖的資料夾。"},
    {"Choose the folder baked maps are written to. Empty: beside your last export, else the project's folder, else "
     "Bakes in your library folder.",
     "選擇烘焙貼圖的寫入資料夾。留空：上次匯出的位置旁，否則為專案資料夾，再否則為資源庫資料夾中的 Bakes。"},
    {"Maps are baked onto the active Part's UVs: make the low-poly active (it needs UVs from import or from Auto UV "
     "in Tool > Texture Image), and keep the high-poly Part(s) visible.",
     "貼圖會烘焙到目前部件的 UV 上：將低模設為作用中（需要匯入時的 UV，或工具 > 紋理影像中的自動 UV），並讓高模部件保持可"
     "見。"},
    {"The high-poly to bake from: one Part, or every visible Part except the active one (the low-poly), or this "
     "Part's own top subdivision level baked onto its lowest level, or its micro level baked onto its base. Hidden "
     "faces of the source are ignored. UVs outside 0..1 bake as UDIM tiles (name.1001.png, ...).",
     "要烘焙的高模來源：單一部件，或除作用中部件（低模）外的所有可見部件，或將此部件的最高細分層級烘焙到最低層級，或"
     "將其微細分層級烘焙到基底。來源的隱藏面會被忽略。0..1 以外的 UV 會烘焙為 UDIM 圖塊（name.1001.png, ...）。"},
    {"Width and height of the maps: 1K, 2K (the default), 4K or 8K. Bake time and memory grow with the area (an 8K "
     "bake holds about 200 MB per map while it runs).",
     "貼圖的寬度與高度：1K、2K（預設）、4K 或 8K。烘焙時間與記憶體隨面積增加（8K 烘焙執行時每張貼圖約佔 200 MB）。"},
    {"AA %.0fx", "抗鋸齒 %.0fx"},
    {"Supersampling: n x n rays per texel, averaged. 1 is fastest; 2 (the default) gives clean edges; 4 costs 16 rays "
     "per texel.",
     "超取樣：每個紋素 n x n 條光線取平均。1 最快；2（預設）邊緣乾淨；4 每個紋素需 16 條光線。"},
    {"Measure how far the high-poly lies in front of and behind the low-poly before baking, and cast rays just that "
     "far. Turn it off to set Front and Rear yourself (e.g. when rays hit a nearby part).",
     "烘焙前先測量高模位於低模前後的距離，並只投射到該距離。關閉即可自行設定前方與後方（例如光線碰到附近的部件時）。"},
    {"How far in front of the low-poly rays start, as a percentage of the model's size (its bounding-box diagonal). "
     "Raise it when details that stick out come out flat or missing.",
     "光線從低模前方多遠開始，以模型大小（其邊界框對角線）的百分比表示。凸出的細節變平或遺失時請調高。"},
    {"How far behind the low-poly rays look, as a percentage of the model's size. Raise it when carved detail is "
     "missing; lower it when rays reach the far side of thin parts.",
     "光線往低模後方看多遠，以模型大小的百分比表示。雕刻凹陷的細節遺失時請調高；光線碰到薄部件另一側時請調低。"},
    {"Texels filled around each UV island with the island's edge colours, so seams don't show once the maps are "
     "mipmapped in an engine. 8 is plenty for 2K; use more for 4K and 8K.",
     "以 UV 島邊緣色彩填滿每個島周圍的紋素，讓貼圖在引擎中產生 mipmap 後不會露出接縫。2K 用 8 就夠；4K 與 8K 請用更多"
     "。"},
    {"OpenGL (green up) suits Blender, Unity, Godot and Substance. DirectX (green down) is Unreal's native "
     "convention; Send to Unreal flips an OpenGL map on import, so either works there.",
     "OpenGL（綠色朝上）適用於 Blender、Unity、Godot 與 Substance。DirectX（綠色朝下）是 Unreal 的原生慣例；「傳送至 "
     "Unreal」會在匯入時翻轉 OpenGL 貼圖，所以兩者在那裡都可用。"},
    {"Rays per texel for ambient occlusion: more is smoother and slower.",
     "環境光遮蔽每個紋素的光線數：越多越平滑也越慢。"},
    {"How far away geometry still occludes, as a percentage of the model's size. Short: only creases darken. Long: "
     "whole cavities and the insides of shapes darken too.",
     "多遠的幾何仍會產生遮蔽，以模型大小的百分比表示。短：只有摺痕變暗。長：整個凹洞與形體內側也會變暗。"},
    {"Where the maps are written, as <Part>_normal.png, _ao.png, _displacement.png (+ .exr) and so on. Empty: beside "
     "your last export, else the project's folder, else Bakes in your library folder.",
     "貼圖的寫入位置，檔名如 <Part>_normal.png、_ao.png、_displacement.png（+ .exr）等。留空：上次匯出的位置旁，否則"
     "為專案資料夾，再否則為資源庫資料夾中的 Bakes。"},
    {"Also write the displacement as a 32-bit float OpenEXR in world units (for renderers that take real distances). "
     "The 16-bit PNG is always written.",
     "另將位移以世界單位寫成 32 位元浮點 OpenEXR（適用於使用實際距離的算繪器）。16 位元 PNG 一律會寫入。"},
    {"Baking on every core in the background; you can keep working.", "正在背景中使用所有核心烘焙；你可以繼續工作。"},
