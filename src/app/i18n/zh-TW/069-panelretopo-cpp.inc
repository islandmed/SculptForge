    // --- PanelRetopo.cpp (tools/i18n/coverage.py) ---
    {"Automatic quad retopology: rebuilds the Part as clean, all-quad topology whose edge loops follow the forms, close to Target Quads. Runs in the background (Cancel stops it); undoable. Then divide it and use Part > Project > Project Detail to bring the detail back.", "自動四邊面重新拓樸：將部件重建為乾淨、全四邊面的拓樸，其邊環順著形體走，面數接近目標四邊面數。在背景中執行（「取消」可停止）；可復原。之後細分它，再用部件 > 投射 > Project Detail 找回細節。"},
    {"The Quad Remesh Guides brush: drag on the model to draw a curve for Quad Remesh's edge loops to follow, around "
     "an eye, the mouth or a joint. A curve that ends where it started becomes a loop. Symmetry mirrors it; "
     "Alt+click a curve to delete it. Pick any brush to sculpt again.",
     "Quad Remesh Guides 筆刷：在模型上拖曳畫出曲線，讓 Quad Remesh 的邊環沿著它走，例如眼睛、嘴巴或關節周圍。終點回"
     "到起點的曲線會成為環。對稱會鏡像它；Alt+按一下曲線即可刪除。選取任何筆刷即可繼續雕刻。"},
    {"Delete the last Quad Remesh guide curve drawn (with its mirror copies).",
     "刪除最後畫的 Quad Remesh 導引曲線（含其鏡像複本）。"},
    {"Delete every Quad Remesh guide curve of this Part.", "刪除此部件的所有 Quad Remesh 導引曲線。"},
    {"Project Detail", "Project Detail"},
    {"Project the shape and vertex paint of every other visible Part onto this one: each vertex moves along its "
     "normal to the nearest surface within Dist. The mask holds vertices back. Typical use: Quad Remesh a copy, "
     "divide it a few times, show the original, Project Detail.",
     "將所有其他可見部件的形狀與頂點繪製投射到此部件上：每個頂點沿法線移動到距離範圍內最近的表面。遮罩可固定頂點。典"
     "型用法：對複本執行 Quad Remesh，細分幾次，顯示原始模型，再 Project Detail。"},
    {"Quick Remesh", "Quick Remesh"},
    {"Remesh after each stroke", "每筆畫後重新網格化"},
    {"Remesh after each stroke: skipped, this Part has subdivision levels (a remesh would remove them). %s",
     "每筆畫後重新網格化：已略過，此部件有細分層級（重新網格化會移除它們）。%s"},
    {"Remesh after each stroke: skipped, this Part has sculpt layers (a remesh would remove them). %s",
     "每筆畫後重新網格化：已略過，此部件有雕刻圖層（重新網格化會移除它們）。%s"},
    {"%s remeshes it anyway.",
     "按 %s 仍可重新網格化。"},
    {"Tool > Remesh > Remesh remeshes it anyway.",
     "按「工具 > 重新網格化 > 重新網格化」仍可重新網格化。"},
    {"After a stroke that stretched the surface (edges pulled to more than 1.6 times their length), the active Part is remeshed at the Resolution above in the background. Sculpting never waits: a stroke made meanwhile remeshes again. Each remesh is one undo step. A Part with subdivision levels asks first (Freeze Levels and Proceed); a painted texture is carried over (Keep Texture); not on a Part with sculpt layers.",
     "筆畫拉伸表面後（邊被拉長到原長的 1.6 倍以上），目前部件會在背景中以上方的解析度重新網格化。雕刻不需要等待：期間進行的筆畫會再次重新網格化。每次重新網格化為一個復原步驟。有細分層級的部件會先詢問（固定層級並繼續）；繪製貼圖會保留（保留紋理）；不適用於有雕刻圖層的部件。"},
    {"Remeshing in the background. The result replaces the Part when it's done.",
     "正在背景中重新網格化。完成後結果會取代部件。"},
    {"Stop Quad Remesh; the Part stays as it is.", "停止 Quad Remesh；部件維持原樣。"},
    {"Quad Remesh 2 (default): a curvature-aligned layout solved as one integer grid over the whole model, so poles "
     "appear only where the form needs them and edge loops run unbroken; open guide curves become exact edge loops. "
     "Legacy: the method of SculptForge 0.9 (more poles, a split look).",
     "Quad Remesh 2（預設）：以整個模型為單一整數網格求解的曲率對齊佈線，極點只出現在形體需要之處，邊環不中斷；開放的"
     "導引曲線會成為精確的邊環。舊版：SculptForge 0.9 的方法（極點較多，看起來較零碎）。"},
    {"About how many quads Quad Remesh makes (Ctrl+click to type a number). 100% sets it to the Part's current polygon count; 50% and 200% halve and double the Target, click after click.",
     "Quad Remesh 大約產生的四邊面數量（按住 Ctrl 並按一下可輸入數字）。100%設為部件目前的多邊形數量；50%和200%會把目標減半或加倍，可連續點擊。"},
    {"Halve the target: each click halves Target Quads (the first click starts from the Part's current polygon count).",
     "目標減半：每按一次，目標四邊面數 減半（第一次按下從部件目前的多邊形數量開始）。"},
    {"Target the Part's current polygon count (to clean up topology without changing its density).",
     "目標為部件目前的多邊形數量（在不改變密度的情況下整理拓樸）。"},
    {"Double the target: each click doubles Target Quads (the first click starts from the Part's current polygon count).",
     "目標加倍：每按一次，目標四邊面數 加倍（第一次按下從部件目前的多邊形數量開始）。"},
    {"0: quads all about the same size. Higher: smaller quads where the surface curves, bigger ones on flat areas "
     "(the count stays near the target).",
     "0：四邊面大小大致相同。較高：表面彎曲處四邊面較小，平坦處較大（數量維持在目標附近）。"},
    {"Edge loops follow the face group borders exactly and the result keeps the face groups. Paint groups where you "
     "want loops (around the eyes, the mouth) to guide the flow.",
     "邊環會精確沿著面群組邊界，結果也會保留面群組。在你想要邊環的地方（眼睛、嘴巴周圍）繪製群組，即可引導佈線。"},
    {"Hard edges get an edge loop, so they stay sharp (Quad Remesh 2: faces meeting at more than about 60 degrees "
     "along a line at least a few quads long; legacy: more than 50 degrees).",
     "硬邊會得到一條邊環，因此保持銳利（Quad Remesh 2：沿著至少數個四邊面長的線，以超過約 60 度相接的面；舊版：超過 "
     "50 度）。"},
    {"Paint where you want density: red areas get up to 4 times the quads, blue areas down to a quarter, white is "
     "unchanged.",
     "在你想要密度的地方繪製：紅色區域最多 4 倍四邊面，藍色區域最少四分之一，白色不變。"},
    {"Keep the Part as it was, hidden, right below the new one (\"<name> Original\"), ready to Project Detail its "
     "detail back. Off: replace it (undo brings it back).",
     "將原部件隱藏保留在新部件正下方（「<name> Original」），隨時可用 Project Detail 找回細節。關閉：直接取代（復原可"
     "找回）。"},
    {"How clean the new topology is: poles are vertices with other than four edges (fewer is cleaner), corners off "
     "square measure how far quad corners are from 90 degrees, and the distance is how far the new surface strays "
     "from the sculpt (as a percentage of its size; Project Detail brings fine detail back).",
     "新拓樸的乾淨程度：極點是邊數不為四的頂點（越少越乾淨），非直角角落衡量四邊面角落偏離 90 度的程度，距離則是新表"
     "面偏離雕刻的程度（以其大小的百分比表示；Project Detail 可找回細部細節）。"},
    {"How far around each guide curve the edge flow follows it: 0 = only the edge loop on the curve, 100 = about six "
     "quads to each side. The loop on the curve is always made.",
     "佈線在每條導引曲線周圍跟隨的範圍：0 = 只有曲線上的邊環，100 = 每側約六個四邊面。曲線上的邊環一定會建立。"},
    {"How far each vertex looks for the source surface, along its normal, as a fraction of the Part's size. Raise it "
     "if parts don't pick up the detail; lower it where surfaces are close together.",
     "每個頂點沿法線尋找來源表面的距離，以部件大小的比例表示。若有部分沒取得細節請調高；表面彼此靠近處請調低。"},
    {"Smooth the projected result this many times (softens noise from the source).",
     "將投射結果平滑這麼多次（減輕來源的雜訊）。"},
    {"Where the source is found on both sides of a vertex, settle halfway between instead of on the nearest.",
     "當來源位於頂點兩側時，停在中間而非最近的一側。"},
    {"Project the shape (into the active sculpt layer).", "投射形狀（到目前的雕刻圖層）。"},
    {"Vertex Paint", "頂點繪製"},
    {"Project the vertex paint (into the active paint layer) when a source has any.",
     "來源有頂點繪製時將其投射（到目前的繪製圖層）。"},
