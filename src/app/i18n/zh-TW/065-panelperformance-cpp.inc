    // --- PanelPerformance.cpp (tools/i18n/coverage.py) ---
    {"While you rotate, pan or zoom a big scene (over the hardware profile's motion proxy threshold, which the frame "
     "governor adjusts; 10 million triangles without a profile), draw a lighter version without antialiasing, so the "
     "view keeps up; it is full detail again as soon as the view stops.",
     "旋轉、平移或縮放大型場景時（超過硬體設定檔的運動代理門檻，由影格調節器調整；沒有設定檔時為 1000 萬個三角面），"
     "繪製不含抗鋸齒的較輕版本，讓視圖保持流暢；視圖一停止就恢復完整細節。"},
    {"Run brushes, normal and BVH updates and project saving on every core. Turn it off only to compare speeds or "
     "rule it out when troubleshooting: the results are the same either way.",
     "在所有核心上執行筆刷、法線與 BVH 更新及專案儲存。只在比較速度或排除問題時關閉：兩種方式結果都相同。"},
    {"Sculpt strokes work out the brush on their own thread while the view keeps drawing at full speed, and show the "
     "dabs still being worked out as a preview on the surface, with the cursor and the stroke's head drawn where the "
     "pen is about to be. On a heavy mesh the surface moves under the pen at once and lifting the pen is instant. "
     "The finished sculpt is exactly the same either way.",
     "雕刻筆畫在獨立執行緒上計算筆刷，視圖則持續全速繪製，並將仍在計算中的筆觸以預覽方式顯示在表面上，游標與筆畫前端"
     "會畫在筆即將到達的位置。在大型網格上，表面會立即在筆下移動，抬筆也是即時的。兩種方式最終的雕刻結果完全相同。"},
    {"Live Move (Experimental)", "即時移動（實驗性）"},
    {"Experimental. The Move brush's drag is drawn by the graphics card from where the surface started, so it follows "
     "the pen at the view's frame rate whatever the mesh size; the move itself is applied once, exactly, when you "
     "lift the pen. Big drags on meshes of a million vertices or more always move this way; this turns it on for every mesh and size. Not "
     "with masks, hidden parts, sculpt layers, micro levels, Connected Only or View falloff (Move works as before "
     "there).",
     "實驗性功能。Move 筆刷的拖曳由顯示卡從表面起始狀態繪製，因此無論網格多大，都能以視圖的影格率跟上筆；實際移動會在"
     "抬筆時精確套用一次。一百萬個頂點以上的網格上，大幅拖曳一律以此方式移動；開啟此選項則套用於所有網格與大小。不適用於遮罩、隱藏部分、雕刻圖層、微細分層級、僅限相連或檢視衰減（這些情況下 Move 與以往相"
     "同）。"},
    {"Background Preview (Experimental)", "背景預覽（實驗性）"},
    {"Experimental. On meshes of 2 million vertices or more, big brushes are worked out on their own thread; with "
     "this on, the dabs still being worked out are shown as a preview on the surface (as Predictive Strokes does), "
     "so the stroke stays under the pen. The finished sculpt is exactly the same either way.",
     "實驗性功能。在 200 萬個頂點以上的網格上，大筆刷會在獨立執行緒上計算；開啟此選項時，仍在計算中的筆觸會以預覽方式"
     "顯示在表面上（如同預測筆畫），讓筆畫保持在筆下。兩種方式最終的雕刻結果完全相同。"},
    {"Fast Upload (Experimental)", "快速上傳（實驗性）"},
    {"Experimental. While you sculpt, the changed part of the mesh goes to the graphics card through memory both can "
     "see, and the card copies it into place itself, instead of the driver copying it during the frame. The sculpt "
     "and the view are exactly the same either way; needs a driver with buffer storage (OpenGL 4.4).",
     "實驗性功能。雕刻時，網格中變更的部分會透過雙方都能存取的記憶體傳到顯示卡，由顯示卡自行複製到位，而不是在影格中"
     "由驅動程式複製。兩種方式的雕刻與視圖完全相同；需要支援 buffer storage 的驅動程式 (OpenGL 4.4)。"},
    {"With Predictive Strokes: while you sculpt, the brush only moves the surface and shades the moved part from its "
     "facets; the smooth shading, the cavities and the rest are worked out once when you lift the pen. Lighter on "
     "laptops and on battery: the hardware profile turns it on there by itself (its Draft brushes setting); this "
     "turns it on everywhere. Brushes that follow the surface's direction (Inflate, the plane brushes) use its "
     "direction from the stroke's start, so the result can differ slightly from a full stroke.",
     "搭配預測筆畫：雕刻時筆刷只移動表面，並以其面片為移動部分著色；平滑著色、凹陷等其餘部分會在抬筆時計算一次。在筆"
     "電與使用電池時較省資源：硬體設定檔會在這些情況自動開啟（其草稿筆刷設定）；此選項則在所有情況開啟。跟隨表面方向"
     "的筆刷（Inflate、平面類筆刷）使用筆畫起點的方向，因此結果可能與完整筆畫略有不同。"},
    {"Fast Big Brushes (Experimental)", "快速大筆刷（實驗性）"},
    {"Experimental. Big brushes on dense meshes: a dab that reaches more than 150,000 vertices finds its plane from a "
     "sample of them and turns the shading along with the move it makes, and the dabs waiting for a frame are placed "
     "together in one pass. Every vertex still moves by the brush itself; the exact shading follows behind the brush "
     "and when you lift the pen. Small brushes, Smooth, Layer, Inflate, Nudge, Clay Block, alphas and masked areas "
     "are placed dab by dab as before. Try it on a heavy mesh and tell us how it feels.",
     "實驗性功能。高密度網格上的大筆刷：影響超過 150,000 個頂點的筆觸會從取樣的頂點求出平面，並隨其移動一併旋轉著色，"
     "等待影格的筆觸會在一次處理中一起放置。每個頂點仍由筆刷本身移動；精確著色會在筆刷之後及抬筆時跟上。小筆刷、"
     "Smooth、Layer、Inflate、Nudge、Clay Block、Alpha 與遮罩區域仍與以往一樣逐筆放置。請在大型網格上試試，並告訴我們"
     "感覺如何。"},
    {"Samples per pixel in the 3D view: more smooths edges, fewer is faster on huge meshes.",
     "3D 視圖中每個像素的取樣數：較多邊緣較平滑，較少在超大網格上較快。"},
    {"Draw the 3D view at a share of the window's resolution and scale it up: 75% draws about half the pixels, 50% a "
     "quarter. For slow or integrated GPUs and big screens; Save Render stays sharp (#80).",
     "以視窗解析度的一部分繪製 3D 視圖再放大：75% 約繪製一半的像素，50% 約四分之一。適用於較慢或內建的 GPU 與大螢幕；"
     "「儲存算繪」仍保持清晰 (#80)。"},
    {"What the last brush stroke cost, per dab (one step of the brush, all symmetry sides): finding and moving the "
     "vertices, updating their normals and the BVH (the picking structure), and sending the change to the GPU (per "
     "frame). Under 16 ms keeps up with a 60 Hz display.",
     "上一筆畫每個筆觸（筆刷的一步，含所有對稱側）的耗時：尋找並移動頂點、更新其法線與 BVH（選取結構），以及將變更傳"
     "送到 GPU（每影格）。低於 16 ms 即可跟上 60 Hz 顯示器。"},
    {"What the scene holds: the meshes with their topology, the BVHs, the subdivision levels kept for stepping "
     "between them, the undo history (Edit keeps as much as free memory allows, dropping the oldest steps), painted textures with their "
     "layers and material channels (only painted 64x64 tiles of a channel use memory), and the GPU buffers of the "
     "visible Parts.",
     "場景包含的內容：網格與其拓樸、BVH、為了切換而保留的細分層級、復原記錄（編輯依可用記憶體保留，會捨棄最舊的步驟）、"
     "含圖層與材質通道的繪製貼圖（通道中只有繪製過的 64x64 圖塊會佔用記憶體），以及可見部件的 GPU 緩衝區。"},
