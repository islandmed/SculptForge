    // --- PanelSculptable.cpp (tools/i18n/coverage.py) ---
    {"Turn the capture into a clean, sculptable Part with its colours, in one go: a watertight surface (floaters "
     "dropped, holes filled), quad topology at the chosen polygon budget with edge loops round the eyes and mouth "
     "when it is a face, and vertex paint or a texture. The splats stay (hidden). Runs in the background; Cancel "
     "stops it.",
     "一次將擷取轉為乾淨、可雕刻且帶有色彩的部件：封閉表面（去除浮點、填補孔洞）、依所選多邊形預算的四邊面拓樸（臉部"
     "時在眼睛與嘴巴周圍有邊環），以及頂點繪製或貼圖。Splat 會保留（隱藏）。在背景中執行；「取消」可停止。"},
    {"Quad Remesh the scan along the face guides you checked, then colour it: the sculptable Part appears next to the "
     "scan (which is hidden).",
     "依你檢查過的臉部導引對掃描執行 Quad Remesh，然後上色：可雕刻部件會出現在掃描旁（掃描會被隱藏）。"},
    {"Place the face landmarks yourself, one click each: the eye corners, the nose tip, the mouth corners and the "
     "chin (the panel says which is next). For faces the automatic search misses.",
     "自行放置臉部特徵點，每點按一下：眼角、鼻尖、嘴角與下巴（面板會告訴你下一個是哪個）。適用於自動搜尋找不到的臉。"},
    {"Only the splats inside the box count: drag the box's face handles in the viewport to cut away the ground, the "
     "background or a stand.",
     "只計算方塊內的 Splat：在視埠中拖曳方塊各面的控制點，即可裁掉地面、背景或支架。"},
    {"Working in the background; the new Part appears when it's done.", "正在背景中處理；完成後會出現新部件。"},
    {"Stop Make sculptable; nothing changes.", "停止「轉為可雕刻」；不會有任何變更。"},
    {"Leave the review without remeshing (the scan Part stays as it is).",
     "不重新網格化即離開檢視（掃描部件維持原樣）。"},
    {"Look for the face again from the current view (turn the view to face it first).",
     "從目前視圖重新尋找臉部（請先轉動視圖正對臉部）。"},
    {"How finely the surface follows the capture: voxels across the subject. Higher keeps thinner parts and more "
     "detail but takes longer (about 5 s at 384 for a million splats).",
     "表面貼合擷取的精細程度：橫跨主體的體素數。越高保留越細的部分與越多細節，但耗時較長（100 萬個 Splat 在 384 時約 "
     "5 秒）。"},
    {"When the capture is a head, find the eyes, nose, mouth and chin as seen from the current view and give Quad "
     "Remesh edge loops round the eyes and mouth and along the nasolabial folds, mirrored across the face (animation "
     "topology). Turn the view to face it first.",
     "擷取為頭部時，從目前視圖找出眼睛、鼻子、嘴巴與下巴，並為 Quad Remesh 提供眼睛與嘴巴周圍及沿法令紋的邊環，左右鏡"
     "像（動畫用拓樸）。請先轉動視圖正對臉部。"},
    {"Stop after the scan to check the face landmarks and the loops: drag a dot to move it, or place them by hand, "
     "then Finish.",
     "掃描後暫停，以檢查臉部特徵點與邊環：拖曳圓點即可移動，或手動放置，再按「完成」。"},
    {"The capture's colours go into the vertices (vertex paint): more polygons, more colour detail.",
     "擷取的色彩會寫入頂點（頂點繪製）：多邊形越多，色彩細節越多。"},
    {"Auto UV the result and bake the capture's colours into a 2K texture (sharp colour on a light mesh, for games "
     "and exports).",
     "為結果自動 UV，並將擷取的色彩烘焙到 2K 貼圖（輕量網格上的清晰色彩，適用於遊戲與匯出）。"},
    {"Keep the dense voxel surface as a hidden \"<name> Scan\" Part, to Project Detail more detail from later.",
     "將高密度體素表面保留為隱藏的「<name> Scan」部件，以便之後用 Project Detail 取得更多細節。"},
    {"Splats fainter than this are ignored (haze and floaters are usually faint).",
     "比此值更淡的 Splat 會被忽略（霧氣與浮點通常很淡）。"},
    {"Seal gaps up to this many voxels between splats.", "封閉 Splat 之間最多這麼多體素的間隙。"},
    {"Fill big holes such as the open bottom of a subject standing on a table (space boxed in on five sides counts as "
     "inside). Turn off for open cavities like a cup.",
     "填補大型孔洞，例如放在桌上的主體開放的底部（五面封閉的空間視為內部）。開放的凹洞（如杯子）請關閉。"},
    {"Keep every solid piece instead of only the largest (floaters come back too).",
     "保留每個實心區塊，而不只是最大的（浮點也會回來）。"},
