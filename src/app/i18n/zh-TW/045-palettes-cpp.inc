    // --- Palettes.cpp (tools/i18n/coverage.py) ---
    {"Brushes subtract instead of add. Holding Alt flips it for one stroke.",
     "筆刷改為減去而非增加。按住 Alt 可在單一筆畫中反轉。"},
    {"Accumulate", "累積"},
    {"This brush's own switch. Off: within one stroke a point moves at most as far as a single dab moves it, so a crossing or a second pass over the same spot leaves what one dab would, and a single pass is shallower too (its own dabs overlap): raise Intensity to make up for it. On (the default): strokes pile up as before. Only for the brushes that build on the surface.",
     "此筆刷自帶的開關。關閉：在單次筆劃內，點的移動距離最多不超過單個筆印所移動的距離，因此在同一位置交叉或重複劃過只會保留單個筆印的效果，且單次劃過也更淺（其自身的筆印相互重疊）：調高強度以進行彌補。開啟（預設值）：筆劃像以前一樣疊加。僅適用於在表面構建體積的筆刷。"},
    {"Connected only", "僅限相連"},
    {"Lock plane", "鎖定平面"},
    {"Crisp edge", "銳利邊緣"},
    {"Stop at mesh depth", "在網格深度停止"},
    {"A pinching cut stops deepening and tightening once the mesh can't hold its groove (about a brush radius deep): repeated passes no longer saw the walls into teeth. Untick it, or turn on Dynamic, to cut on.", "收縮刻劃在網格撐不住溝槽時（約一個筆刷半徑深）就停止加深與收緊：重複描繪不再把溝壁鋸成鋸齒。取消勾選，或開啟 Dynamic，即可繼續刻深。"},
    {"Keep the plane the stroke starts on for the whole stroke.", "整個筆觸都保持筆觸起點的平面。"},
    {"A hard, clean tip edge and a full plane pull, for hard-surface planes.", "硬而乾淨的筆尖邊緣並完全壓平，用於硬表面平面。"},
    {"View falloff", "檢視衰減"},
    {"Visible surface only", "僅可見表面"},
    {"A brush moves only the surface you can see: what the model covers along the view (the inside of an eye, the mouth behind the lips, the far wall of a deep fold) stays as it is. Off (the default): brushes reach everything inside the brush. Saved with the preferences, the project and brush files.",
     "筆刷只移動你能看到的表面:視圖中被模型遮擋的部分(眼睛內側、嘴唇後面的口腔、深皺褶的遠側壁)保持不變。關閉(預設)時,筆刷會觸及筆刷範圍內的一切。隨偏好設定、專案和筆刷檔案一起儲存。"},
    {"Contact facing", "接觸面朝向"},
    {"Facing angle %.0f", "朝向角度 %.0f"},
    {"The surface under the cursor decides what moves: the falloff is measured along the surface, so the far wall of a narrow slot or the other side of a fold stays as it is while the rim under the cursor follows. Facing angle (180 at first) also fades surface turned away from it: full strength up to half of it, none past it. Smooth forms move as without it. Move and Grab still reach everything. Saved with the preferences and the project.",
     "游標下的表面決定移動的部分：衰減沿著表面測量，因此細槽的對面牆壁或摺痕的另一側保持不動，而游標下的邊緣跟著移動。朝向角度（預設 180）也會降低朝向其他方向的表面：角度一半以內為全強度，超過則無作用。平滑的形體移動方式與未開啟時相同。移動與抓取仍可觸及所有部分。隨偏好設定與專案一併儲存。"},
    {"The Smooth brush (and Shift) removes bumps without shrinking the form, instead of the plain smooth that also "
     "flattens it. Either way, let go of Shift while still pressing a Shift-smooth stroke to switch to the other "
     "smooth for the rest of the stroke.",
     "Smooth 筆刷（與 Shift）會去除凹凸而不使形體縮小，而非同時壓平形體的一般平滑。無論哪種，在 Shift 平滑筆畫進行中"
     "放開 Shift，筆畫剩餘部分就會切換為另一種平滑。"},
    {"The Smooth brush (and Shift) straightens the borders between face groups and leaves everything else alone: a "
     "jagged clothing edge, a cuff or a panel line becomes a clean line along the surface. Corners where three "
     "groups meet stay where they are.",
     "Smooth 筆刷（與 Shift）會拉直面群組之間的邊界，其餘部分不變：鋸齒狀的衣物邊緣、袖口或面板線會變成沿表面的乾淨線"
     "條。三個群組交會的角落保持原位。"},
    {"Brush radius in screen pixels (0.5 to 800), and in mm on the surface under the cursor. [ and ] change it by "
     "10%, Shift+[ and Shift+] by 1 px; Ctrl+Shift+right-drag scrubs it finely.",
     "以螢幕像素表示的筆刷半徑（0.5 到 800），以及游標下表面上的 mm。[ 與 ] 每次調整 10%，Shift+[ 與 Shift+] 每次 1 "
     "px；Ctrl+Shift+右鍵拖曳可細微調整。"},
    {"The brush falloff: below 0 a broad, hard tip, above 0 a soft point. The brush cursor's inner ring shows where "
     "the brush works at half strength.",
     "筆刷衰減：低於 0 為寬而硬的筆尖，高於 0 為柔和的尖端。筆刷游標的內環顯示筆刷以一半強度作用的位置。"},
    {"Off (the default): the triangle size follows the brush size on screen, as in Dynamic Topology. On: one size for "
     "the whole mesh, set by Detail. A preference (saved automatically).",
     "關閉（預設）：三角面大小跟隨螢幕上的筆刷大小，如同動態拓樸。開啟：整個網格使用單一大小，由「細節」設定。這是偏"
     "好設定（自動儲存）。"},
    {"Smooth remesh", "平滑時重新網格化"},
    {"How much Smooth (Shift) changes the topology while Dynamic is on. 100 (the default): it also simplifies, "
     "merging triangles toward twice the size. Lower: it remeshes less. 0: Smooth only smooths and the triangles "
     "stay as they are. A preference (saved automatically).",
     "開啟「動態」時，Smooth (Shift) 改變拓樸的程度。100（預設）：也會簡化，將三角面合併至約兩倍大小。較低：重新網格"
     "化較少。0：Smooth 只平滑，三角面保持不變。這是偏好設定（自動儲存）。"},
    {"The viewport's lens, as on a full-frame camera: short (15-35 mm) exaggerates perspective, long (85-300 mm) "
     "flattens it, which helps judge proportions. Saved with the project; Ctrl+click to type.",
     "視埠的鏡頭，如同全片幅相機：短焦 (15-35 mm) 會誇大透視，長焦 (85-300 mm) 則壓平透視，有助於判斷比例。隨專案儲存"
     "；按住 Ctrl 並按一下即可輸入。"},
    {"Show the X / Y / Z directions in the corner of the canvas.", "在畫布角落顯示 X／Y／Z 方向。"},
    {"View Figure", "視圖人偶"},
    {"Show a small shaded head in the corner of the canvas that turns with the view. Click it to look from the "
     "nearest side (front, back, left, right, top or bottom).",
     "在畫布角落顯示隨視圖轉動的小型著色頭部。按一下即可從最近的一側觀看（正面、背面、左、右、上或下）。"},
    // Split view (SplitView.cpp)
    {"Split view", "分割視圖"},
    {"Beside", "並排"},
    {"Below", "上下"},
    {"Swap views", "交換視圖"},
    {"Single view", "單一視圖"},
    {"Upper view", "上方視圖"},
    {"Lower view", "下方視圖"},
    {"One view, the whole canvas.", "一個視圖，佔滿整個畫布。"},
    {"Two views side by side: left and right.", "兩個視圖左右並排。"},
    {"Two views one above the other.", "兩個視圖上下排列。"},
    {"The two views trade places.", "兩個視圖互換位置。"},
    {"This view's direction: Free turns like any view; Front, Right and Top hold that side (orthographic), pan and zoom still work. The view under the pointer is the one you sculpt and turn in.", "此視圖的方向：「自由」可像任何視圖一樣轉動；「正面」、「右側」、「頂部」固定該面（正交），仍可平移與縮放。游標所在的視圖就是你雕刻與轉動的視圖。"},
    {"A second live view of the scene beside this one (View > Split view: beside or below, and each view's direction). The view under the pointer is the one you sculpt and turn in; the other follows every stroke. Again: one view.", "在此視圖旁再顯示一個場景的即時視圖（檢視 > 分割視圖：並排或上下，以及每個視圖的方向）。游標所在的視圖就是你雕刻與轉動的視圖；另一個視圖會跟隨每一筆。再按一次：回到單一視圖。"},
    {"Gizmo size", "操縱器大小"},
    {"AI features are off (Preferences > AI): Relief, Inflate and Stamp work offline.",
     "AI 功能已關閉（偏好設定 > AI）：浮雕、膨脹與壓印可離線使用。"},
    {"A sketch, concept, logo, photo or height map (or drop one on the window).",
     "草圖、概念圖、標誌、照片或高度圖（或拖放到視窗中）。"},
    {"Light areas rise: logos, coins, emblems, height maps.", "亮部會隆起：標誌、硬幣、徽章、高度圖。"},
    {"Inflates the outline into a rounded blockout.", "將輪廓膨脹成圓潤的粗胚。"},
    {"Projects the image onto the model from this view as surface detail.",
     "從此視角將影像投射到模型上，成為表面細節。"},
    {"Integrations", "整合"},
    {"Support", "支持"},
    {"X-Ray", "X 光"},
    {"See-through %.0f%%", "透視 %.0f%%"},
    {"See-through", "透視"},
    {"How much X-Ray lets through, 0 (solid) to 100 (a faint ghost); 70 is the usual X-Ray look. Only changes the view, never the Part or an export, and sculpting works on the visible front surface as always. Saved with the project; Ctrl+click to type.",
     "X 光透視的程度:0(實體)到 100(淡淡的虛影);70 為常見的 X 光效果。只改變檢視,不影響部件或匯出,雕刻仍作用於可見的正面。隨專案儲存;Ctrl+點擊可輸入數值。"},
    {"View resolution", "檢視解析度"},
    {"Decimate leaves masked vertices where they are, so masked areas keep their triangles exactly; the rest is "
     "decimated around them.",
     "減面會讓遮罩頂點維持原位，因此遮罩區域完整保留其三角面；其餘部分則在其周圍減面。"},
    {"Remeshing in the background (with a painted texture: Auto UV of the new surface, then the texture projected "
     "onto it). The result replaces the Part when it's done.",
     "正在背景中重新網格化（有繪製貼圖時：先為新表面自動 UV，再將貼圖投射上去）。完成後結果會取代部件。"},
    {"Tool > Remesh", "工具 > 重新網格化"},
    {"Cut", "切割"},
    {"Selection Sets", "選取集"},
    {"Floor grid", "地面網格"},
    {"A faint grid on the floor the model stands on (its lowest point, Y up), fading into the distance: a "
     "reference for perspective and lining up Parts; the red and blue lines are the X and Z axes. It moves when "
     "a stroke or a move ends (Floor grid at Y=0 keeps it still). Off by default; saved automatically.",
     "模型所站立地面上的淡淡網格（位於模型最低點，Y 軸向上），向遠處漸隱：用作透視和對齊部件的參考；紅線和藍線是 X 軸和 "
     "Z 軸。筆觸或移動結束時更新位置（「Y=0 處的地面網格」可使其保持靜止）。預設關閉；自動儲存。"},
    {"Show symmetry line", "顯示對稱線"},
    {"Draw the line where each Symmetry plane (X, Y or Z; with Local, the Part's own) cuts the active Part, so you see where strokes mirror. Seen from the side a plane is a line. Off by default; saved automatically.",
     "在每個對稱平面（X、Y 或 Z；啟用區域時為部件自己的平面）切過目前部件之處畫出線條，讓你看到筆觸在哪裡鏡射。從側面看，平面就是一條線。預設關閉；自動儲存。"},
    {"Floor grid at Y=0", "Y=0 處的地面網格"},
    {"Keep the floor grid at world height zero (Y=0) instead of under the lowest point of the visible Parts: a "
     "fixed reference while you move Parts up and down or work on a base. Off by default (the grid follows the "
     "model); saved automatically.",
     "將地面網格保持在世界座標高度零（Y=0），而非可見部件的最低點下方：上下移動部件或製作底座時的固定參考。預設關閉（網格跟隨模型）；自動儲存。"},
    {"Centre view on the pointer", "將視圖置中於游標"},
    {"Slide the view so the point under the pointer is in the middle, keeping the zoom and the angle; the view then "
     "turns about that point. Alt+middle click on the canvas does it in every key style (a drag still pans); this "
     "action does the same at the pointer when you press its key (no key by default: bind one in Preferences > Hotkeys).",
     "滑動視圖，使游標下方的點位於中心，同時保持縮放和角度；之後視圖會圍繞該點旋轉。在畫布上 Alt+中鍵點擊可在所有按鍵樣式下生效（拖曳仍為平移）；按下此動作的按鍵時，會在游標處執行相同動作（預設無按鍵：請在偏好設定 > 快速鍵中指定）。"},
    {"Backface culling", "背面剔除"},
    {"Don't draw the back faces of the model: faster on dense meshes, and you see through the openings of open meshes "
     "(a scan, a garment) instead of their inside. Brushes then work only on faces you can see. Off by default; "
     "saved automatically, projects keep their own.",
     "不繪製模型的背面：在高密度網格上更快，且能透過開放網格（掃描、衣物）的開口看出去，而不是看到其內部。此時筆刷只"
     "作用於看得到的面。預設關閉；自動儲存，專案會保有自己的設定。"},
    {"Radial Copies %d", "放射複本 %d"},
    {"Radial Copies", "放射複本"},
    {"How many copies radial symmetry makes of every stroke, turned evenly around the axis (2 to 64). With X, Y or Z "
     "on too, each mirror image gets its copies.",
     "放射對稱為每一筆畫建立的複本數量，平均分布在軸周圍（2 到 64）。同時開啟 X、Y 或 Z 時，每個鏡像也會有自己的複本"
     "。"},
