    // --- PanelFace.cpp (tools/i18n/coverage.py) ---
    {"Give the active Part (a humanoid head, looking down +Z in the front view) the 52 Apple ARKit blend shapes as "
     "sculpt layers: eyeBlinkLeft, jawOpen, mouthSmileRight and the rest, fitted to this head's proportions. Then "
     "fix any of them by sculpting into its layer (Tool > Layers), test them with the presets below, export them as "
     "morph targets (GLB, USD, FBX, Blender) or drive them live from your phone. The landmarks you placed (at least "
     "3) guide the fit; otherwise it finds the face by itself. Eyes, teeth and tongue Parts (by name) and Parts on "
     "the face get the shapes they need. Running it again replaces the 52 layers (undo brings back the old ones and "
     "the fixes sculpted into them).",
     "為目前的部件（人形頭部，在正視圖中朝向 +Z）加入 52 個 Apple ARKit 混合形狀作為雕刻圖層：eyeBlinkLeft、jawOpen、"
     "mouthSmileRight 等，並依此頭部的比例擬合。之後可在其圖層中雕刻修正任何形狀（工具 > 圖層），用下方的預設測試，匯"
     "出為 morph target（GLB、USD、FBX、Blender），或用手機即時驅動。你放置的特徵點（至少 3 個）會引導擬合；否則會自"
     "動找出臉部。眼睛、牙齒與舌頭部件（依名稱）以及臉上的部件會得到所需的形狀。再次執行會取代這 52 個圖層（復原可找"
     "回舊圖層及其中雕刻的修正）。"},
    {"Guide the fit for heads it gets wrong (stylised proportions, a turned head, a bust with big shoulders): click "
     "the eye corners, the nose tip, the mouth corners and the chin on the sculpt, in the order the canvas asks. "
     "Right and left are the character's own (its right eye is on your left in the front view). Click a dot again "
     "later to move it. 3 are enough to start; all 8 fit best. Auto places them all for you to check.",
     "為擬合失準的頭部提供引導（風格化比例、轉向的頭、肩膀寬大的半身像）：依畫布要求的順序，在雕刻上按一下眼角、鼻尖"
     "、嘴角與下巴。左右以角色本身為準（正視圖中角色的右眼在你的左邊）。之後再按一下圓點即可移動。3 個就能開始；8 個"
     "全放擬合最佳。「自動」會替你全部放好供你檢查。"},
    {"Find the landmarks automatically (the same fit Generate makes without landmarks) and show them, so you can "
     "check where the eye and mouth corners landed and move any that are off before generating.",
     "自動找出特徵點（與沒有特徵點時「產生」所做的擬合相同）並顯示，讓你在產生前檢查眼角與嘴角的位置，並移動偏離的點"
     "。"},
    {"Remove the landmarks: Generate then finds the face by itself.", "移除特徵點：之後「產生」會自動找出臉部。"},
    {"Play a recorded face take on the facial shapes: the JSON frames the phone link records ({\"type\":\"face\", "
     "\"t\":ms, \"weights\":{...}} as an array, {\"frames\":[...]} or JSON Lines).",
     "在臉部形狀上播放錄製的臉部動作：手機連結錄製的 JSON 影格（{\"type\":\"face\", \"t\":ms, \"weights\":{...}} 陣列"
     "、{\"frames\":[...]} 或 JSON Lines）。"},
    {"Play or pause the loaded take (it loops while Loop is on).",
     "播放或暫停已載入的動作（開啟「循環」時會重複播放）。"},
    {"Bake the loaded take into keyframes at 30 fps: Export GLB writes them as a glTF animation of the morph target "
     "weights, Export USD as time samples (Blender, Maya, Unreal, Omniverse play them). Saved with the project.",
     "將已載入的動作以 30 fps 烘焙為關鍵影格：「匯出 GLB」會寫成 morph target 權重的 glTF 動畫，「匯出 USD」則寫成時"
     "間取樣（Blender、Maya、Unreal、Omniverse 可播放）。隨專案儲存。"},
    {"Remove the baked take, so exports are a still pose again.", "移除已烘焙的動作，讓匯出再次成為靜態姿勢。"},
    {"Auto: Left and Right shapes are made exact mirror images when the sculpt is symmetric about X = 0. On: always "
     "(asymmetric spots take the average). Off: each side as fitted.",
     "自動：雕刻相對 X = 0 對稱時，Left 與 Right 形狀會成為完全鏡像。開啟：一律如此（不對稱處取平均）。關閉：每側維持"
     "擬合結果。"},
    {"Eyes (Parts named Eye...) turn for the eyeLook shapes, Teeth / Tongue follow the jaw below the bite (and "
     "tongueOut), and other Parts on the face (brows, lashes, a beard) follow the skin.",
     "眼睛（名為 Eye... 的部件）會隨 eyeLook 形狀轉動，Teeth／Tongue 會在咬合線下方跟隨下顎（以及 tongueOut），臉上的"
     "其他部件（眉毛、睫毛、鬍子）會跟隨皮膚。"},
    {"How strongly the presets above are applied (click a preset again to see it).",
     "上方預設套用的強度（再按一下預設即可查看）。"},
    {"This ARKit shape's weight (it drives the same-named layer on every Part). To fix the shape, select its layer in "
     "Tool > Layers, set the weight to 1 and sculpt.",
     "此 ARKit 形狀的權重（驅動每個部件上同名的圖層）。若要修正形狀，請在工具 > 圖層中選取其圖層，將權重設為 1 後雕刻"
     "。"},
    {"Play the take again from the start when it ends.", "動作結束時從頭再播放一次。"},
