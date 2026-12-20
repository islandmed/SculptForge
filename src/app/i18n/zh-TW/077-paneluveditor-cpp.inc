    // --- PanelUvEditor.cpp (tools/i18n/coverage.py) ---
    {"UV Editor", "UV 編輯器"},
    {"Open the UV Editor: the Part's UV layout in 2D over the UDIM tiles. Select vertices, edges, faces or islands "
     "(here or on the model), move, rotate and scale them, mark seams, unwrap, pack, set texel density and lay "
     "islands into trim sheet strips. Stretch and texel density show live on the model while you edit.",
     "開啟 UV 編輯器：在 UDIM 圖塊上以 2D 顯示部件的 UV 佈局。可選取頂點、邊、面或島（在此或在模型上），移動、旋轉與"
     "縮放，標記接縫、展開、排列、設定紋素密度，並將島放入裝飾貼圖的條帶。編輯時，拉伸與紋素密度會即時顯示在模型上。"},
    {"Select UV vertices, edges, faces or whole islands (1-4 while the pointer is over the UV view). The selection "
     "converts when you switch.",
     "選取 UV 頂點、邊、面或整個島（指標在 UV 檢視上時按 1-4）。切換時選取範圍會跟著轉換。"},
    {"Unwrap", "展開"},
    {"Unwrap with the chosen method: the selected faces (fitted where they were), or the whole Part (packed). Least "
     "Stretch keeps angles and lengths along the marked seams; Conformal keeps angles; By Face Groups cuts along the "
     "face group borders too; Planar projects each piece; Unfold flattens the current islands again in place, "
     "keeping pins; Auto Seams finds its own. Closed pieces get cut automatically. Runs in the background (Cancel "
     "under the view stops it).",
     "以所選方法展開：所選的面（在原位擬合），或整個部件（並排列）。Least Stretch 沿標記的接縫保留角度與長度；"
     "Conformal 保留角度；By Face Groups 也沿面群組邊界切割；Planar 投射每個區塊；Unfold 在原位重新攤平目前的島並保留"
     "釘選；Auto Seams 自行找出接縫。封閉的區塊會自動切開。在背景中執行（檢視下方的取消可停止）。"},
    {"Pack", "排列"},
    {"Pack the selected islands (or all) as large as they fit into the 0-1 tile, or across the Columns x Rows grid of "
     "UDIM tiles: turned to their smallest box, scaled to one texel density, with the margin between them. "
     "Runs in the background (Cancel under the view stops it).",
     "將所選的島（或全部）以能放下的最大尺寸排列到 0-1 圖塊，或排列到欄數 x 列數的 UDIM 圖塊格中：旋轉到最小外框，縮"
     "放到相同紋素密度，並保留其間的邊距。在背景中執行（檢視下方的取消可停止）。"},
    {"Packing...", "正在排列..."},
    {"Packing: %d%%", "正在排列：%d%%"},
    {"Unwrapping...", "正在展開..."},
    {"Unwrapping: %d%%", "正在展開：%d%%"},
    {"Stop the Unwrap or Pack that is running; the UVs stay as they are.", "停止正在執行的展開或排列；UV 維持原樣。"},
    {"Mark Seam", "標記接縫"},
    {"Mark the selected edges (or the border of the selected faces) as seams: Unwrap cuts there.",
     "將所選的邊（或所選面的邊界）標記為接縫：展開時會在此切開。"},
    {"Clear Seam", "清除接縫"},
    {"Clear the seams on the selected edges (or the border of the selected faces).",
     "清除所選邊（或所選面的邊界）上的接縫。"},
    {"Mark every face group border as a seam.", "將每個面群組邊界標記為接縫。"},
    {"Island Borders", "島邊界"},
    {"Mark every current UV island border as a seam (keeps an imported layout's cuts for Unwrap).",
     "將目前每個 UV 島的邊界標記為接縫（為展開保留匯入佈局的切口）。"},
    {"Sharp Edges", "銳利邊"},
    {"Mark every edge sharper than the angle as a seam (hard-surface models).",
     "將比該角度更銳利的每條邊標記為接縫（硬表面模型）。"},
    {"Clear All", "全部清除"},
    {"Clear every marked seam.", "清除所有標記的接縫。"},
    {"Seam Tool", "接縫工具"},
    {"Draw seams on the model: drag along the edges you want cut (each stretch follows the shortest edge path); "
     "Alt+drag clears them. Seams show in red on the model while the UV Editor is open.",
     "在模型上繪製接縫：沿你要切開的邊拖曳（每段會沿最短的邊路徑）；Alt+拖曳可清除。UV 編輯器開啟時，接縫會以紅色顯示"
     "在模型上。"},
    {"Select in 3D", "在 3D 中選取"},
    {"Select on the model: click or drag over it to select faces, islands, vertices or edges (the UV Editor's mode); "
     "Alt removes. The selection shows in both views.",
     "在模型上選取：在模型上按一下或拖曳即可選取面、島、頂點或邊（依 UV 編輯器的模式）；Alt 取消選取。選取範圍會同時"
     "顯示在兩個檢視中。"},
    {"Pin", "釘選"},
    {"Pin the selected UVs: Unfold and Unwrap keep them where they are (P over the UV view).",
     "釘選所選的 UV：Unfold 與展開會讓它們維持原位（在 UV 檢視上按 P）。"},
    {"Unpin", "取消釘選"},
    {"Unpin the selected UVs (Alt+P over the UV view).", "取消釘選所選的 UV（在 UV 檢視上按 Alt+P）。"},
    {"Weld", "焊接"},
    {"Weld the selected vertices: where they meet across a seam they become one UV each (the seam goes). W over the "
     "UV view.",
     "焊接所選頂點：在接縫兩側相接處各自合為一個 UV（接縫消失）。在 UV 檢視上按 W。"},
    {"Split", "分離"},
    {"Split the selection off: the selected edges, or the border of the selected faces, become seams so the faces "
     "move on their own (Y over the UV view).",
     "分離選取範圍：所選的邊或所選面的邊界會成為接縫，讓這些面可以獨立移動（在 UV 檢視上按 Y）。"},
    {"Straighten", "拉直"},
    {"Line the selected vertices up on one horizontal or vertical line (an edge loop, a border).",
     "將所選頂點排成一條水平或垂直線（邊環、邊界）。"},
    {"Flip U", "翻轉 U"},
    {"Mirror the selected islands (or all) left to right.", "將所選的島（或全部）左右鏡像。"},
    {"Flip V", "翻轉 V"},
    {"Mirror the selected islands (or all) top to bottom.", "將所選的島（或全部）上下鏡像。"},
    {"Rotate 90", "旋轉 90"},
    {"Turn the selection (or everything) a quarter turn counter-clockwise.",
     "將選取範圍（或全部）逆時針旋轉四分之一圈。"},
    {"Set", "設定"},
    {"Scale the selected islands (or all) to the target texel density.", "將所選的島（或全部）縮放到目標紋素密度。"},
    {"Match", "統一"},
    {"Give the selected islands (or all) one texel density: their mean, so their sizes match on the surface.",
     "讓所選的島（或全部）使用相同的紋素密度：取其平均值，使它們在表面上的大小一致。"},
    {"Pick", "擷取"},
    {"Take the target texel density from the selected islands (or the whole Part).",
     "從所選的島（或整個部件）取得目標紋素密度。"},
    {"Pack at Density", "依密度排列"},
    {"Pack at exactly the target texel density, using as many UDIM tiles as it takes (1001, 1002, ..., Columns wide, "
     "then the next row up): every island keeps the same texels per unit across the tiles.",
     "精確依目標紋素密度排列，使用所需數量的 UDIM 圖塊（1001、1002、...，寬度為欄數，然後往上一列）：每個島在所有圖塊"
     "上保持相同的每單位紋素數。"},
    {"Assign to Strip", "指派到條帶"},
    {"Lay the selected islands into the chosen trim sheet strip: turned lengthwise, scaled to the strip's height and "
     "lined up along u. The texture stays put, so the islands pick up the strip's look.",
     "將所選的島放入所選的裝飾貼圖條帶：沿長邊轉向，縮放到條帶的高度並沿 u 對齊。貼圖不動，因此島會呈現該條帶的外觀。"},
    {"Fit the selection (or the whole layout) in the UV view (F over it).",
     "將選取範圍（或整個佈局）置入 UV 檢視（在其上按 F）。"},
    {"What the faces show, here and on the model: Islands (a colour each), Stretch (green: true to the surface; "
     "yellow to red: stretched or squashed; magenta: folded over), Density (texel density; blue: fewer texels than "
     "the mean, red: more) or Plain.",
     "面所顯示的內容（此處與模型上）：島（每個一種顏色）、拉伸（綠色：與表面一致；黃到紅：拉伸或擠壓；洋紅：翻折）、"
     "密度（紋素密度；藍色：低於平均，紅色：高於平均）或單色。"},
    {"Behind the layout: nothing, a checker, or the painted texture (tile 1001).",
     "佈局後方：無、棋盤格或繪製的貼圖（圖塊 1001）。"},
    {"Colours on the model", "在模型上顯示色彩"},
    {"Show the same colours on the model (islands, stretch, density and the selection), live while you edit.",
     "在模型上顯示相同的色彩（島、拉伸、密度與選取範圍），編輯時即時更新。"},
    {"Checker", "棋盤格"},
    {"Checker on the model", "模型上的棋盤格"},
    {"A checker on the model's UVs (tinted per UDIM tile): squares that stay square mean no stretch.",
     "模型 UV 上的棋盤格（依 UDIM 圖塊著色）：方格保持方正表示沒有拉伸。"},
    {"Click to select (Shift adds, Ctrl removes), drag a box; drag the box handles to move, scale (corners) or rotate "
     "(the knob). Keys over the view: 1-4 modes, A all, Alt+A none, Ctrl+I invert, G / R / S move, rotate, scale (X "
     "/ Y lock an axis, Ctrl snaps), F frame, P / Alt+P pin, W weld, Y split. Wheel zooms, right or middle drag pans.",
     "按一下即可選取（Shift 加選，Ctrl 減選），拖曳出方框；拖曳方框控制點可移動、縮放（角落）或旋轉（旋鈕）。檢視上的"
     "按鍵：1-4 模式，A 全選，Alt+A 全不選，Ctrl+I 反轉，G／R／S 移動、旋轉、縮放（X／Y 鎖定軸，Ctrl 貼齊），F 置入檢"
     "視，P／Alt+P 釘選，W 焊接，Y 分離。滾輪縮放，右鍵或中鍵拖曳平移。"},
    {"Least Stretch: angles and lengths, along the marked seams (the default). Conformal (LSCM): angles only. By Face "
     "Groups: also cuts along the face group borders. Planar: each piece projected flat. Unfold Islands: the current "
     "islands flattened again where they are, keeping pins. Auto Seams: finds its own seams.",
     "Least Stretch：沿標記的接縫保留角度與長度（預設）。Conformal (LSCM)：只保留角度。By Face Groups：也沿面群組邊界"
     "切割。Planar：每個區塊投射攤平。Unfold Islands：在原位重新攤平目前的島，並保留釘選。Auto Seams：自行找出接縫。"},
    {"Refine %.0f", "精修 %.0f"},
    {"Refine", "精修"},
    {"Least-stretch steps after the conformal start: more keeps lengths better (0 = conformal).",
     "在 Conformal 起始之後的最小拉伸步數：越多越能保持長度（0 = Conformal）。"},
    {"%.0f deg", "%.0f 度"},
    {"Sharp angle", "銳利角度"},
    {"Sharp Edges marks the edges whose faces meet at more than this angle.",
     "「銳利邊」會標記兩側面以超過此角度相接的邊。"},
    {"Margin %.0f px", "邊距 %.0f px"},
    {"Margin", "邊距"},
    {"Texels kept free between islands (half of it at the tile borders), at the texture's size.",
     "島之間保留的空白紋素（圖塊邊緣為一半），以貼圖大小計算。"},
    {"Columns %.0f", "欄數 %.0f"},
    {"Columns", "欄數"},
    {"UDIM tiles across (along u, 1001 onwards; ten make a full UDIM row). Packing fills Columns x Rows tiles and "
     "never goes wider, also when it packs at a fixed texel density.",
     "橫向的 UDIM 圖塊數（沿 u，從 1001 開始；十個為完整的一列 UDIM）。排列會填滿欄數 x 列數個圖塊，絕不會更寬，以固"
     "定紋素密度排列時也是如此。"},
    {"UDIM rows up (along v: 1011 sits above 1001). 10 Columns x 2 Rows fills 1001-1020; more tiles, more texels per "
     "island.",
     "往上的 UDIM 列數（沿 v：1011 位於 1001 上方）。10 欄 x 2 列會填滿 1001-1020；圖塊越多，每個島的紋素越多。"},
    {"Turn islands to their smallest box and allow quarter turns, so more fit.",
     "將島旋轉到最小外框並允許四分之一圈旋轉，以放入更多島。"},
    {"Equal density", "相同密度"},
    {"Scale the islands to one texel density before packing (off: they keep their sizes relative to each other).",
     "排列前將島縮放到相同的紋素密度（關閉：保持彼此的相對大小）。"},
    {"The texture size densities and margins are measured at (the Part's texture's when it has one).",
     "用來計算密度與邊距的貼圖大小（部件有貼圖時使用其大小）。"},
    {"Target density", "目標密度"},
    {"Texels per unit of surface length that Set and Pack at Density give the islands.",
     "「設定」與「依密度排列」為島設定的每單位表面長度紋素數。"},
    {"Strips", "條帶"},
    {"The sheet's horizontal strips: a count (4 equal strips), heights from the top (0.5,0.25,0.25), or v ranges "
     "(0-0.5;0.5-1). They show over tile 1001.",
     "貼圖上的水平條帶：數量（4 條等寬條帶）、從上方起算的高度 (0.5,0.25,0.25)，或 v 範圍 (0-0.5;0.5-1)。顯示在圖塊 "
     "1001 上。"},
    {"Fit width", "符合寬度"},
    {"Squeeze or stretch the row to fill u 0-1 exactly; off keeps the islands' proportions (trims repeat in u).",
     "壓縮或拉伸該列以剛好填滿 u 0-1；關閉時保持島的比例（裝飾在 u 方向重複）。"},
    {"Checker %.0f per tile", "每個圖塊 %.0f 格棋盤"},
    {"Paint stays on the model", "繪製保留在模型上"},
    {"When the Part has a painted texture, every UV edit moves the paint with it (re-projected onto the new layout in "
     "the same undo step), so the model looks the same. Off: the texture stays put and the model shows the UVs' new "
     "place on it (what trim sheets want).",
     "部件有繪製貼圖時，每次編輯 UV 都會連同繪製一起移動（在同一個復原步驟中重新投射到新佈局），讓模型外觀不變。關閉"
     "：貼圖不動，模型會顯示 UV 在貼圖上的新位置（裝飾貼圖需要這樣）。"},
