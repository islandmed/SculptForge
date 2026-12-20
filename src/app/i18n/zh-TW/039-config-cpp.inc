    // --- Config.cpp (tools/i18n/coverage.py) ---
    {"Fill Holes", "填補孔洞"},
    {"Cap every open boundary of the active Part (a hole, an open bottom, the rim of an extracted shell) with a new "
     "patch sized like the polygons around it, so remeshing and sculpting see a closed surface. The rest of the Part "
     "stays as it is; the patches get a face group of their own (#103).",
     "以新的面片封閉目前部件的每個開放邊界（孔洞、開放的底部、擷取外殼的邊緣），面片大小與周圍多邊形相近，讓重新網格"
     "化與雕刻看到封閉的表面。部件的其餘部分保持不變；面片會有自己的面群組 (#103)。"},
    {"Add a subdivision level: four times the polygons, and the lower levels are kept, so you can step down to shape big forms and back up to the detail. Quads stay quads (Catmull-Clark). Smooth off divides without smoothing.", "新增一個細分層級：多邊形變為四倍，並保留較低層級，讓你能回到低層級塑造大形，再回到細節。四邊面維持四邊面 (Catmull-Clark)。關閉「平滑」 時細分不會平滑。"},
    {"Smooth the next new level (on by default). Off: the new level keeps the hard edges and flat faces of the one below.", "平滑下一個新層級（預設開啟）。關閉：新層級保留下層的硬邊與平面。"},
    {"Lower Level", "降低層級"},
    {"Step one subdivision level down (fewer polygons, for big forms). The detail of the higher levels is kept.",
     "降低一個細分層級（較少多邊形，用於大形）。較高層級的細節會保留。"},
    {"Higher Level", "提高層級"},
    {"Step one subdivision level up (more polygons, for detail). Edits made below carry the detail along.",
     "提高一個細分層級（較多多邊形，用於細節）。在下層所做的編輯會帶著細節一起變化。"},
    {"Remove Below", "移除較低層級"},
    {"Remove Above", "移除較高層級"},
    {"Store the surface above the highest level as micro displacements: hundreds of millions of sculptable triangles "
     "in a fraction of the memory (300M take about 0.4 GB). The Micro slider sets how fine.",
     "將最高層級之上的表面儲存為微細分位移：數億個可雕刻三角面，只佔一小部分記憶體（3 億個約 0.4 GB）。「微細分」滑桿"
     "設定精細程度。"},
    {"Turn the micro level into a regular mesh in a new Part (for export or tools that need real geometry).",
     "將微細分層級轉為新部件中的一般網格（用於匯出或需要真實幾何的工具）。"},
    {"Write the micro level as a 32-bit EXR displacement map over the base UVs (next to the project).",
     "將微細分層級寫成基底 UV 上的 32 位元 EXR 位移貼圖（放在專案旁）。"},
    {"Sculpting: %s", "正在雕刻：%s"},
    {"No Part under the cursor", "游標下沒有部件"},
    {"Sculpt the Part under the cursor", "雕刻游標下的部件"},
    {"Make the Part under the pointer the one you sculpt, without moving the view (each Part keeps its mask). "
     "The same key as Blender's; Preferences > Hotkeys changes it.",
     "將指標下的部件設為目前雕刻的部件，視圖不動（每個部件保留各自的遮罩）。與 Blender 的按鍵相同；可在「偏好設定 > 快速鍵」中變更。"},
    {"Duplicate folder", "複製資料夾"},
    {"Duplicate on drag", "拖曳時複製"},
    {"Duplicate together", "一併複製"},
    {"Each drag of a handle copies the unmasked part inside the Part first (a new face group; the original stays where it was, masked) and moves the copy. Ctrl+drag a handle does the same once, without this switch.", "每次拖曳控制點時，先在部件內複製未遮罩的部分（新的面群組；原件留在原處並被遮罩），再移動副本。按住 Ctrl 拖曳控制點可只做一次，不需要此開關。"},
    {"Grow visible", "擴大可見部分"},
    {"Shrink visible", "縮小可見部分"},
    {"Show one more ring of faces around the shown part (Ctrl+]); press again to keep walking outwards. With symmetry on, the mirrored side grows too. One undo step.", "在可見部分周圍多顯示一圈面（Ctrl+]）；再按一次繼續向外。開啟對稱時，鏡像一側也會同樣擴大。算一個復原步驟。"},
    {"Hide the outermost ring of faces of the shown part (Ctrl+[); press again to keep walking inwards (takes back what Grow visible added). With symmetry on, the mirrored side shrinks too. One undo step.", "隱藏可見部分最外面的一圈面（Ctrl+[）；再按一次繼續向內（還原「擴大可見部分」加入的部分）。開啟對稱時，鏡像一側也會同樣縮小。算一個復原步驟。"},
    {"Grow by groups", "依群組擴大"},
    {"Shrink by groups", "依群組縮小"},
    {"Show the whole face groups next to the shown part, one ring a press (isolate a group, then grow to its neighbours). One undo step.", "顯示與可見部分相鄰的完整面群組，每按一次擴大一圈（先單獨顯示一個群組，再向鄰近群組擴大）。算一個復原步驟。"},
    {"Hide the shown face groups that touch the hidden part, one ring a press (takes back what Grow by groups added). One undo step.", "隱藏與隱藏部分相接的可見面群組，每按一次縮小一圈（還原「依群組擴大」加入的部分）。算一個復原步驟。"},
    {"Duplicate Part", "複製部件"},
    {"Copy the active Part, with its layers and attributes, and make the copy active (also in the Parts list's "
     "right-click menu).",
     "複製目前的部件及其圖層與屬性，並將複本設為作用中（部件清單的右鍵選單中也有）。"},
    {"Make a shell from the masked part of the Part (a helmet, a strap, clothing), shown as a preview below it. "
     "Change Thickness, Edge Smooth, Both Sides, Corners or Border and it updates; Accept keeps it as a new Part.",
     "從部件的遮罩區域建立外殼（頭盔、帶子、衣物），並在下方顯示預覽。變更厚度、邊緣平滑、兩側、角落或邊框時會即時更新；按「接受」"
     "即保留為新部件。"},
    {"Keep the Extract preview as a new Part below this one. Ctrl+Z takes it away again.",
     "將擷取預覽保留為此部件下方的新部件。按 Ctrl+Z 可再移除。"},
    {"Grow the extracted shell both inward and outward from the surface, instead of outward only.",
     "讓擷取的外殼從表面同時向內與向外長出，而不只是向外。"},
    {"Triangle corners: where the extracted edge turns sharply, the rim is made of triangles instead of quads.",
     "三角形角落：擷取邊緣急轉之處，邊緣改用三角面而非四邊面。"},
    {"Triangle border: the whole rim of the extracted shell is made of triangles instead of quads.",
     "三角形邊緣：擷取外殼的整圈邊緣都改用三角面而非四邊面。"},
    {"Mirror the + side of the Part onto the - side across the chosen axis and weld the seam into one watertight "
     "mesh. Face Groups and vertex paint come along. To keep the other side, Symmetry > Mirror first.",
     "沿所選軸將部件的 + 側鏡像到 - 側，並將接縫焊接成一個封閉網格。面群組與頂點繪製也會一併處理。若要保留另一側，請"
     "先使用對稱 > 鏡像。"},
    {"+ to -",
     "+ 到 -"},
    {"- to +",
     "- 到 +"},
    {"Copies the side you sculpted last onto the other.",
     "把最後雕刻的一側複製到另一側。"},
    {"Make Symmetric copies the + side onto the - side (X: the model's left onto its right).",
     "Make Symmetric 把 + 側複製到 - 側(X:模型的左側複製到右側)。"},
    {"Make Symmetric copies the - side onto the + side (X: the model's right onto its left).",
     "Make Symmetric 把 - 側複製到 + 側(X:模型的右側複製到左側)。"},
    {"Make Symmetric keeps the side you sculpted last and copies it onto the other. Until you have sculpted this Part, the + side is used.",
     "Make Symmetric 保留最後雕刻的一側並複製到另一側。在這個部件被雕刻之前,使用 + 側。"},
    {"Mirror one side of the Part onto the other across the chosen axis and weld the seam into one watertight mesh. The arrows beside it pick which side is copied: + to -, - to +, or the side you sculpted last. Face Groups and vertex paint come along.",
     "沿所選軸把部件的一側鏡像到另一側,並把接縫焊接成一個封閉網格。旁邊的選項決定複製哪一側:+ 到 -、- 到 +,或最後雕刻的一側。面組和頂點繪畫會保留。"},
    {"Sculpt this Part once: until then + is copied onto -.",
     "請先雕刻一次這個部件:在此之前,+ 會被複製到 -。"},
    {"Visible Parts", "可見部件"},
    {"Mirror flips only this Part, or every visible Part about the same plane so the Eyes follow the head.",
     "鏡像只翻轉此部件，或將所有可見部件沿同一平面一起翻轉，讓眼睛跟著頭部。"},
    {"Other Parts go with this one (Eyes, linked copies): pick Visible Parts to mirror them too.",
     "其他部件與此部件相連（眼睛、連結複本）：選擇「可見部件」可一併鏡像。"},
    {"Flip the Part across the chosen axis, through the origin (the plane symmetry and Make Symmetric use).", "沿所選軸經由原點翻轉部件（對稱與使對稱所用的平面）。"},
    {"An axis Make Symmetric mirrors across (several: one after the other).", "使對稱所沿的軸（多個時：依序處理）。"},
    {"An axis Mirror flips along (several: one after the other).", "鏡像翻轉所沿的軸（多個時：依序處理）。"},
    {"New from Starter Mesh...", "從起始網格新增..."},
    {"Start from a base mesh: human head, bust, full body, hand, foot, ear, eye, stylised and creature heads, torso, "
     "or a bevelled box, cylinder, capsule or ring (Library > Tool > Starter meshes).",
     "從基礎網格開始：人頭、半身像、全身、手、腳、耳朵、眼睛、風格化與生物頭部、軀幹，或倒角方塊、圓柱、膠囊或圓環（"
     "資源庫 > 工具 > 起始網格）。"},
    {"Open a project (.sfproj), a model (.obj, .glb, .fbx, .stl, .ply, .usd ...) or splats.",
     "開啟專案 (.sfproj)、模型 (.obj、.glb、.fbx、.stl、.ply、.usd ...) 或 Splat。"},
    {"Save the project (.sfproj: every Part, layer, brush and setting). Asks for a name the first time.",
     "儲存專案（.sfproj：每個部件、圖層、筆刷與設定）。第一次會詢問名稱。"},
    {"Save the project under a new name.", "以新名稱儲存專案。"},
    {"Save Visible Parts As...", "另存可見部件…"},
    {"Save a copy of the project (.sfproj) with only the visible Parts, and their materials and layers. The open project stays as it is.",
     "儲存僅含可見部件及其材質與圖層的專案副本 (.sfproj)。目前專案維持不變。"},
    {"Export the model as glTF binary, with sculpt layers as blend shapes (morph targets).",
     "將模型匯出為二進位 glTF，雕刻圖層會成為混合形狀 (morph target)。"},
    {"Save the visible Parts as one binary STL, for 3D printing.", "將可見部件儲存為單一二進位 STL，用於 3D 列印。"},
    {"Export a game-ready FBX and import it into the running Unreal Editor (Python remote execution).",
     "匯出適用於遊戲的 FBX，並匯入執行中的 Unreal Editor（Python 遠端執行）。"},
    {"Send the visible Parts back to Blender (the SculptForge add-on): objects that came from Blender update in "
     "place, keeping their transform, materials and modifiers; new Parts become new objects.",
     "將可見部件送回 Blender（SculptForge 附加元件）：來自 Blender 的物件會就地更新，保留其變換、材質與修改器；新部件"
     "則成為新物件。"},
    {"Load what Blender last sent with the add-on's Send to SculptForge. Each object updates its Part (undoable) or "
     "becomes a new one; this happens by itself while Receive automatically is on.",
     "載入 Blender 最後透過附加元件的 Send to SculptForge 傳送的內容。每個物件會更新對應的部件（可復原）或成為新部件"
     "；開啟「自動接收」時會自動進行。"},
    {"Send to Maya", "傳送到 Maya"},
    {"Send the visible Parts to Maya (OBJ with quads and UVs) through the exchange folder you chose; Get from "
     "SculptForge on Maya's SculptForge shelf loads them, replacing the objects they came from by name.",
     "透過你選擇的交換資料夾將可見部件傳送到 Maya（含四邊面與 UV 的 OBJ）；Maya 的 SculptForge 工具架上的 Get from "
     "SculptForge 會載入它們，並依名稱取代原本的物件。"},
    {"Get from Maya", "從 Maya 取得"},
    {"Load what Maya last sent with the shelf's Send to SculptForge. Each object replaces the Part with its name "
     "(undoable) or becomes a new one.",
     "載入 Maya 最後透過工具架的 Send to SculptForge 傳送的內容。每個物件會取代同名的部件（可復原）或成為新部件。"},
    {"Exchange folder...", "交換資料夾..."},
    {"Choose the folder SculptForge and Maya exchange meshes through (pick the same one in Maya's shelf script). "
     "SculptForge reads and writes only there: when you send or get, and when Maya sends while Get automatically is on.",
     "選擇 SculptForge 與 Maya 交換網格的資料夾（在 Maya 的工具架指令碼中選同一個）。SculptForge 只在該處讀寫：在"
     "你傳送或取得時，以及開啟「自動取得」後 Maya 傳送時。"},
    {"Add the brush on the clipboard: a brush code someone shared, or the text of a .sfbrush file.",
     "加入剪貼簿中的筆刷：別人分享的筆刷代碼，或 .sfbrush 檔案的文字。"},
    {"Every brush keeps its own Size, Intensity, Falloff, Colour intensity, stroke and alpha while you work. This "
     "saves the current brush's, so it starts with them every time SculptForge opens.",
     "工作時每個筆刷都保有自己的大小、強度、衰減、色彩強度、筆畫與 Alpha。此功能會儲存目前筆刷的設定，讓它在每次開啟 "
     "SculptForge 時都以此開始。"},
    {"Put the current brush's Size, Intensity, Falloff, Colour intensity, stroke and alpha back to the values "
     "SculptForge ships with, and forget what Save Brush Settings stored for it.",
     "將目前筆刷的大小、強度、衰減、色彩強度、筆畫與 Alpha 還原為 SculptForge 的預設值，並捨棄「儲存筆刷設定」為它儲"
     "存的內容。"},
    {"On: Size and Intensity stay as they are when you pick another brush (as before 0.10.8); Falloff, Colour "
     "intensity, the stroke and the alpha still follow each brush. Off (the default): every brush keeps its own.",
     "開啟：切換到其他筆刷時大小與強度維持不變（與 0.10.8 之前相同）；衰減、色彩強度、筆畫與 Alpha 仍跟隨各筆刷。關閉"
     "（預設）：每個筆刷保有自己的設定。"},
    {"Make the brush 10% smaller (hold to repeat; Shift+[ steps one pixel).",
     "將筆刷縮小 10%（按住可重複；Shift+[ 每次一個像素）。"},
    {"Make the brush 10% larger (hold to repeat; Shift+] steps one pixel).",
     "將筆刷放大 10%（按住可重複；Shift+] 每次一個像素）。"},
    {"Mirror strokes across the X axis (left / right).", "沿 X 軸鏡像筆畫（左／右）。"},
    {"Show the mesh's polygons (quads and triangles) over the surface.",
     "在表面上顯示網格的多邊形（四邊面與三角面）。"},
    {"Fit the whole model in the view.", "將整個模型置入視圖。"},
    {"Center on origin", "置於原點中心"},
    {"Drop to floor", "落到地面"},
    {"Fit every visible Part in the view (bind a key to it: F frames the active Part on the Classic sculpting keys).", "將所有可見部件置入視圖（可指定按鍵；經典雕刻按鍵下 F 為框選目前部件）。"},
    {"Fit the whole model in the view. Classic sculpting keys, with several Parts: F frames the active Part, F twice quickly frames the whole scene.", "將整個模型置入視圖。經典雕刻按鍵且有多個部件時，按一次 F 框選目前部件，快速按兩次 F 框選整個場景。"},
    {"Frame double-tap", "框選連按"},
    {"Frame double-tap %.0f ms", "框選連按 %.0f 毫秒"},
    {"Frame scene", "框選場景"},
    {"Move the Part so the centre of its bounding box sits at the world origin 0,0,0, as one undo step (with All Parts: every visible Part together, keeping how they sit to each other).", "移動部件，使其邊界框中心位於世界原點 0,0,0，為單一復原步驟（開啟所有部件時：所有可見部件一起移動，保持彼此的相對位置）。"},
    {"Move the Part straight down (or up) until its lowest point rests on the floor, Y = 0, as one undo step (with All Parts: every visible Part together).", "將部件垂直下移（或上移），直到最低點落在地面 Y = 0，為單一復原步驟（開啟所有部件時：所有可見部件一起移動）。"},
    {"With several Parts, F frames the active Part and F twice within this time frames the whole scene. 0: F always frames the whole scene.", "有多個部件時，按一次 F 框選目前部件，在此時間內連按兩次 F 框選整個場景。0：F 一律框選整個場景。"},
    {"Take the paint colour from the model under the cursor.", "從游標下的模型取用繪製色彩。"},
    {"Every shortcut and mouse gesture, generated from the commands themselves.",
     "所有快速鍵與滑鼠手勢，直接由命令本身產生。"},
    {"The SculptForge user guide: every tool explained, with search. Hold Ctrl over a control and press F1 to open "
     "the chapter about it.",
     "SculptForge 使用指南：說明每項工具，並可搜尋。按住 Ctrl 停在控制項上再按 F1，即可開啟相關章節。"},
    {"Your first sculpt (10 min)", "你的第一件雕刻（10 分鐘）"},
    {"A step-by-step lesson for complete beginners: a cute owl head from the default sphere, painted and rendered, in "
     "about ten minutes.",
     "給完全新手的逐步教學：從預設球體做出可愛的貓頭鷹頭部，上色並算繪，約十分鐘完成。"},
    {"Quick tour", "快速導覽"},
    {"Short slides for sculptors who know another app: where remeshing, dynamic topology, Parts, posing, texturing and rendering are, each with a Show me button.",
     "給熟悉其他應用的雕刻師的簡短投影片：重構網格、動態拓撲、部件、擺姿、紋理繪製與渲染的位置，每頁均附有「示範給我看」按鈕。"},
    {"What changed in this version and the ones before it (opens once by itself after an update).",
     "此版本與先前版本的變更（更新後會自動開啟一次）。"},
    {"Ask the SculptForge website whether a newer version is out. SculptForge also checks by itself once a day "
     "(Preferences > Updates).",
     "向 SculptForge 網站確認是否有新版本。SculptForge 每天也會自動檢查一次（偏好設定 > 更新）。"},
    {"Version, licence and the open-source components SculptForge is built with.",
     "版本、授權，以及 SculptForge 所使用的開放原始碼元件。"},
    {"SculptForge is free and stays free. A membership adds each release about two weeks early, starting with SculptForge 2027, Member Requests (one request a month, built first and credited to you), a vote on what we build next and your name in the credits: opens sculptforge.app/support.html in your browser. Nothing in the app changes either way.",
     "SculptForge 免費，且將持續免費。會員資格包含從 SculptForge 2027 開始提前約兩週取得每個版本、Member Requests（每月一次請求，優先實作並署名致謝）、下一步開發內容的投票權，以及在致謝名單中列出你的名字：在瀏覽器中開啟 sculptforge.app/support.html 頁面。無論是否加入，應用程式本身都不會有任何改變。"},
    {"The official SculptForge community on Discord: questions, tips and work in progress. Opens the invite in your "
     "browser. Bugs still go to Report a problem (GitHub issues).",
     "SculptForge 官方 Discord 社群：提問、技巧與進行中的作品。會在瀏覽器中開啟邀請連結。錯誤回報仍請使用「回報問題」"
     "(GitHub issues)。"},
    {"The welcome note shown the first time SculptForge starts.", "第一次啟動 SculptForge 時顯示的歡迎訊息。"},
    {"Open the SculptForge website and user guide in your browser.", "在瀏覽器中開啟 SculptForge 網站與使用指南。"},
    {"Open the issue tracker in your browser.", "在瀏覽器中開啟問題追蹤系統。"},
    {"Copies the last 60 lines of sculptforge.log, so you can paste them into a problem report where a file can't be "
     "attached or found.",
     "複製 sculptforge.log 的最後 60 行，方便在無法附加或找不到檔案時貼到問題回報中。"},
    {"Open the folder with sculptforge.log: what SculptForge did and, after a crash, what crashed. "
     "sculptforge-previous.log beside it is the last session's. Attach both to a problem report.",
     "開啟含 sculptforge.log 的資料夾：記錄 SculptForge 做了什麼，當機後則記錄是什麼當機。旁邊的 "
     "sculptforge-previous.log 是上一次工作階段的記錄。回報問題時請附上這兩個檔案。"},
    {"Record a performance trace", "錄製效能追蹤"},
    {"While on, sculptforge-trace.log in the log folder records what makes SculptForge slow: every frame over 33 ms "
     "with where its time went, strokes, uploads to the GPU, remeshes and other background jobs, the mesh size and "
     "levels, and the GPU and driver. Turn it on, do what is slow, turn it off and attach the file to your report. A "
     "small file on this computer only; off by default and costs nothing when off.",
     "開啟時，記錄資料夾中的 sculptforge-trace.log 會記錄讓 SculptForge 變慢的原因：每個超過 33 ms 的影格及其時間花在"
     "哪裡、筆畫、上傳到 GPU、重新網格化與其他背景工作、網格大小與層級，以及 GPU 與驅動程式。開啟它、執行變慢的操作、"
     "關閉後將檔案附加到回報中。檔案很小且只存在這台電腦；預設關閉，關閉時不會有任何負擔。"},
    {"Submit a request for a fix or a suggestion: opens the bug report and feature request forms in your browser.",
     "提交修正請求或建議：會在瀏覽器中開啟錯誤回報與功能請求表單。"},
    {"Search every command, brush and setting by name and run it. Commands that need parameters open in the console.",
     "依名稱搜尋任何命令、筆刷與設定並執行。需要參數的命令會在主控台中開啟。"},
    {"The script console: every command you run appears as a script line, and you can type commands yourself.",
     "指令碼主控台：你執行的每個命令都會以一行指令碼顯示，你也可以自行輸入命令。"},
    {"Run a text file of script statements, one per line (# starts a comment).",
     "執行包含指令碼陳述式的文字檔，每行一個（# 開頭為註解）。"},
    {"Put every command run this session on the clipboard as a script, ready to replay (a macro recorder).",
     "將本次工作階段執行過的所有命令以指令碼形式放到剪貼簿，可直接重播（巨集錄製器）。"},
    {"Empty the console log (the session script is kept).", "清空主控台記錄（保留工作階段指令碼）。"},
    {"Save Preferences Now", "立即儲存偏好設定"},
    {"Write the preferences and shortcuts to disk now. Not needed: they save themselves a moment after every change.",
     "立即將偏好設定與快速鍵寫入磁碟。通常不需要：每次變更後它們會在片刻後自動儲存。"},
    {"Put back on the shelf: ", "放回工具架: "},
    {"Save the layout, shortcuts and interface preferences to a file you can share.",
     "將版面配置、快速鍵與界面偏好設定儲存為可分享的檔案。"},
    {"Rearrange the shelves: Ctrl+Alt+drag any button onto a shelf to add or move it, or off the shelves to remove it. (At any time, Customize off too, hold Alt and drag any button, checkbox, slider or choice from a palette onto a shelf.)",
     "重新排列工具列：按住 Ctrl+Alt 將任何按鈕拖到工具列上即可新增或移動，拖出工具列即可移除。（隨時，自訂關閉時也一樣，按住 Alt 將任何面板中的按鈕、核取方塊、滑桿或選項拖到工具列上。）"},
    {"The short notes SculptForge shows over the 3D view (a mode that is on, the next step of a tool). Off hides them "
     "all; each also has its own Don't show again.",
     "SculptForge 在 3D 視圖上顯示的簡短提示（已開啟的模式、工具的下一步）。關閉會全部隱藏；每則提示也各有「不再顯示"
     "」。"},
    {"Customize Shelves", "自訂工具列"},
    {"The language of menus, palettes, shelves and messages. Brush and tool names (Quad Remesh, Forge Spheres, Clay "
     "Block...) stay as they are.",
     "選單、調色盤、工具列與訊息所使用的語言。筆刷與工具名稱（Quad Remesh、Forge Spheres、Clay Block...）保持原樣。"},
    {"Ask before dropping subdivision levels", "捨棄細分層級前先詢問"},
    {"Subdivide, Voxel and Quad Remesh, Decimate, Delete Masked or Hidden, Split, Mirror, Make Symmetric and Merge by Distance remove the subdivision levels of a Part that has them. On: they ask first (Ctrl+Z brings the levels back). Off: they go straight through.",
     "細分、體素與四邊形重拓撲、減面、刪除遮罩或隱藏部分、拆分、鏡像、對稱化與依距離合併，會移除帶細分層級的部件的細分層級。開啟：先詢問（Ctrl+Z 可還原層級）。關閉：直接執行。"},
    {"Ctrl+hover help", "Ctrl+停留說明"},
    {"Help box opacity %.2f", "說明框不透明度 %.2f"},
    {"Help box opacity", "說明框不透明度"},
    {"How solid the Ctrl-help box is.", "Ctrl 說明框的不透明程度。"},
    {"Hover and focus highlights change colour only: no easing, and tiles don't lift or grow.",
     "停留與焦點的醒目提示只改變顏色：沒有緩動，圖塊也不會浮起或放大。"},
    {"Off: File and Edit come first in the palette bar and Help last, the rest A to Z. On: every palette A to Z.",
     "關閉：調色盤列中「檔案」與「編輯」在最前、「說明」在最後，其餘依 A 至 Z 排列。開啟：所有調色盤依 A 至 Z 排列。"},
    {"Follow the display the window is on (Windows: Settings > Display > Scale, per monitor; macOS and Wayland: the "
     "display's scaling; X11: the desktop's font DPI). Untick, or move the slider, to choose a size.",
     "跟隨視窗所在的顯示器（Windows：設定 > 顯示器 > 縮放，依各顯示器；macOS 與 Wayland：顯示器的縮放比例；X11：桌面的字型 DPI）。取消勾選，或移動滑桿，以選擇大小。"},
    {"Size of text and controls, 70% to 300%, applied when you let the slider go (double-click it to type a value). "
     "Below 100% the buttons keep a little more room around their text, so they stay easy to hit. The size is "
     "remembered for the monitor the window is on, so a laptop screen and a 4K monitor can each have their own.",
     "文字與控制項的大小，70% 至 300%，於放開滑桿時套用（按兩下可輸入數值）。低於 100% 時，按鈕文字周圍會保留稍多的空間，以保持易於點擊。大小會依視窗所在的顯示器記住，因此筆記型電腦的螢幕與 4K "
     "顯示器可以各自擁有自己的大小。"},
    {"Aa Bb 123", "Aa 文字 123"},
    {"Free: dragging turns the model about the screen's axes and can roll it over the top; press Shift while rotating "
     "to snap to the nearest front, side, top or bottom view. Turntable: the model stays upright and turns about its "
     "vertical axis, as in Blender or Maya. X axis, Z axis: it turns about that world axis only (View > Orbit lock).",
     "自由：拖曳會以螢幕的軸旋轉模型，並可從上方翻轉；旋轉時按住 Shift 可貼齊最近的正面、側面、頂部或底部視圖。轉盤："
     "模型保持直立並繞垂直軸旋轉，如同 Blender 或 Maya。X 軸、Z 軸：模型只繞該世界軸旋轉（檢視 > 軌道鎖定）。"},
    {"Keeps the interface below the camera notch of MacBooks (and other laptops) when SculptForge fills the screen. "
     "Automatic asks the system (macOS) or recognises a notched MacBook display (Linux).",
     "SculptForge 全螢幕時，讓界面保持在 MacBook（及其他筆電）相機瀏海下方。「自動」會詢問系統 (macOS) 或辨識有瀏海的"
     " MacBook 螢幕 (Linux)。"},
    {"Click, then press the new key. Esc cancels, Backspace clears. Orange: changed from the default.",
     "按一下，再按下新的按鍵。Esc 取消，Backspace 清除。橘色：已與預設值不同。"},
    {"Undo every shortcut change.", "復原所有快速鍵變更。"},
    {"Open Library on the Project tab when SculptForge starts.", "啟動 SculptForge 時在「專案」分頁開啟資源庫。"},
    {"How many rows of thumbnails the Library strip shows.", "資源庫列顯示幾列縮圖。"},
    {"Library opens along the top edge of the canvas.", "資源庫沿畫布上緣開啟。"},
    {"Library opens above the bottom shelf.", "資源庫在底部工具列上方開啟。"},
    {"Where your projects, tools, brushes, alphas, images, splats and Snapshots live. Library shows it as User.",
     "你的專案、工具、筆刷、Alpha、影像、Splat 與快照存放的位置。資源庫中顯示為「使用者」。"},
    {"Colours", "色彩"},
    {"Forge Terminal's colour scheme, from well-known open-source terminal themes.",
     "Forge Terminal 的配色，取自知名的開放原始碼終端機佈景主題。"},
    {"Uses your Omarchy theme's colours when Omarchy is installed (read from its theme folder; SculptForge never "
     "changes it). After switching themes, toggle this to pick up the new colours.",
     "安裝 Omarchy 時使用你的 Omarchy 佈景主題色彩（從其佈景主題資料夾讀取；SculptForge 不會修改它）。切換佈景主題後"
     "，重新切換此選項即可套用新色彩。"},
    {"Faint scanlines and a glow around the focused panel, on the interface only (never on the 3D view). Off by "
     "default.",
     "淡淡的掃描線與焦點面板周圍的光暈，只套用於界面（不會出現在 3D 視圖）。預設關閉。"},
    {"The borders around the panels in Forge Terminal, Phosphor and Blueprint. Subtle (the default): faint, and "
     "nothing lights up under the pointer. Off: no borders, the gaps alone separate the panels. On: clear borders, "
     "the panel under the pointer a faint step lighter.",
     "Forge Terminal、Phosphor 與 Blueprint 中面板周圍的邊框。細微（預設）：淡淡的，指標下不會亮起。關閉：沒有邊框，"
     "僅以間隙分隔面板。開啟：清楚的邊框，指標下的面板略亮一階。"},
    {"How strong the panel borders are (0-100%), on top of Outlines: 100% draws them as Subtle or On does, lower "
     "fades them into the panels (#98). Ctrl+click to type.",
     "面板邊框的強度 (0-100%)，以「輪廓線」為基礎：100% 會以細微或開啟的樣子繪製，較低則淡入面板 (#98)。按住 Ctrl 並"
     "按一下即可輸入。"},
    {"SculptForge layout", "SculptForge 版面配置"},
    {"Menus by task (File, Edit, Sculpt, Paint, Mesh, View, Render, Help), a status bar and a one-row tool shelf. "
     "Every palette is a section of one menu, and F3 finds them all.",
     "依工作分類的選單（檔案、編輯、雕刻、繪製、網格、檢視、算繪、說明）、狀態列與單列工具列。每個調色盤都是某個選單"
     "中的一節，按 F3 可找到全部。"},
    {"Classic", "經典"},
    {"Classic layout", "經典版面配置"},
    {"The alphabetical palette bar and the two-row top shelf.", "依字母排列的調色盤列與雙列頂部工具列。"},
