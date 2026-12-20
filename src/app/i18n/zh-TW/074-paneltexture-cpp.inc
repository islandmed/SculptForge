    // --- PanelTexture.cpp (tools/i18n/coverage.py) ---
    {"Paint into the vertices (vertex paint): the colour resolution is the mesh's. Shown when the Part has a texture "
     "(Tool > Texture Image).",
     "繪製到頂點（頂點繪製）：色彩解析度取決於網格。部件有貼圖時顯示（工具 > 紋理影像）。"},
    {"Paint into the Part's texture: the colour resolution comes from the texture, not the mesh. The Paint brush, Rgb "
     "sculpting, fills and Paint Layers all work on it.",
     "繪製到部件的貼圖：色彩解析度來自貼圖而非網格。Paint 筆刷、Rgb 雕刻、填滿與繪製圖層都作用於貼圖。"},
    {"Start texture painting: give the Part a texture (the size chosen in Tool > Texture Image, 2K by default) so paint "
     "goes into texels instead of vertices, and the detail comes from the texture, not the mesh. Without UVs, Auto "
     "UV unwraps the model first (in the background, with its progress in the status bar).",
     "開始貼圖繪製：為部件加上貼圖（大小在工具 > 紋理影像中選擇，預設 2K），讓繪製寫入紋素而非頂點，細節來自貼圖而非網格"
     "。沒有 UV 時，自動 UV 會先展開模型（在背景中進行，進度顯示在狀態列）。"},
    {"Show the painted texture on the model (multiplied over the material, like vertex paint).",
     "在模型上顯示繪製的貼圖（以色彩增值疊在材質上，與頂點繪製相同）。"},
    {"Unwrap the Part automatically: cut it into UV islands and pack them, so any sculpt can carry a texture. "
     "Replaces existing UVs (undoable). Runs in the background; big meshes can take a minute or more.",
     "自動展開部件：切割成 UV 島並排列，讓任何雕刻都能帶有貼圖。會取代現有的 UV（可復原）。在背景中執行；大型網格可能"
     "需要一分鐘以上。"},
    {"Give the Part a texture of the chosen size to paint into (white). Needs UVs: Auto UV makes them. Replaces an "
     "existing texture (undoable).",
     "為部件加上所選大小的貼圖以供繪製（白色）。需要 UV：自動 UV 可產生。會取代現有貼圖（可復原）。"},
    {"Show the texture with the UV layout drawn over it, below these buttons.",
     "在這些按鈕下方顯示疊有 UV 佈局的貼圖。"},
    {"Bake the vertex paint (all paint layers) into the active texture layer. Makes a 2K texture if there is none.",
     "將頂點繪製（所有繪製圖層）烘焙到目前的貼圖圖層。若沒有貼圖會建立 2K 貼圖。"},
    {"Copy the texture into the vertex paint of every vertex (detail finer than the mesh is lost).",
     "將貼圖複製到每個頂點的頂點繪製（比網格更細的細節會遺失）。"},
    {"Save the texture (every visible layer composited) as a PNG image.",
     "將貼圖（合成所有可見圖層）儲存為 PNG 影像。"},
    {"Load an image as the Part's texture (replacing its layers; undoable).",
     "載入影像作為部件的貼圖（取代其圖層；可復原）。"},
    {"Remove the Part's texture (undoable). Painting goes back to the vertices.",
     "移除部件的貼圖（可復原）。繪製會回到頂點。"},
    {"Voxel Remesh and Quad Remesh keep a painted texture: the new mesh gets Auto UVs and the texture (every layer) "
     "is projected onto it from the old surface, in the same undo step. Off: the texture is dropped. Merging Parts "
     "keeps textures too. Shown under Remesh and Quad Remesh when the Part has a texture.",
     "體素重新網格化與 Quad Remesh 會保留繪製貼圖：新網格會自動 UV，貼圖（所有圖層）會從舊表面投射上去，屬於同一個復"
     "原步驟。關閉：捨棄貼圖。合併部件也會保留貼圖。部件有貼圖時顯示於重新網格化與 Quad Remesh 下方。"},
    {"Keep the painted texture: the new mesh gets Auto UVs and the texture (every layer) is projected onto it from "
     "the old surface, in the same undo step (it adds the Auto UV time). Off: the texture is dropped. Scripts: "
     "keep_texture=false.",
     "保留繪製貼圖：新網格會自動 UV，貼圖（所有圖層）會從舊表面投射上去，屬於同一個復原步驟（會增加自動 UV 的時間）。"
     "關閉：捨棄貼圖。指令碼：keep_texture=false。"},
    {"Unwrapping the Part in the background; you can keep working.", "正在背景中展開部件；你可以繼續工作。"},
    {"Size of a new texture: 1K, 2K (the default), 4K or 8K texels square. Bigger holds finer paint and uses more "
     "memory (8K: 256 MB per layer).",
     "新貼圖的大小：邊長 1K、2K（預設）、4K 或 8K 紋素。越大可容納越細的繪製，也使用越多記憶體（8K：每個圖層 256 MB）"
     "。"},
    {"The texture with the Part's UV layout over it (island borders on big meshes). Paint on the model; the texture "
     "fills in here.",
     "疊有部件 UV 佈局的貼圖（大型網格只顯示島邊界）。在模型上繪製；貼圖會在此處填入。"},
