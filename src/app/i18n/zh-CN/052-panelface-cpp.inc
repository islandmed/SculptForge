    // --- PanelFace.cpp (tools/i18n/coverage.py) ---
    {"Give the active Part (a humanoid head, looking down +Z in the front view) the 52 Apple ARKit blend shapes as "
     "sculpt layers: eyeBlinkLeft, jawOpen, mouthSmileRight and the rest, fitted to this head's proportions. Then "
     "fix any of them by sculpting into its layer (Tool > Layers), test them with the presets below, export them as "
     "morph targets (GLB, USD, FBX, Blender) or drive them live from your phone. The landmarks you placed (at least "
     "3) guide the fit; otherwise it finds the face by itself. Eyes, teeth and tongue Parts (by name) and Parts on "
     "the face get the shapes they need. Running it again replaces the 52 layers (undo brings back the old ones and "
     "the fixes sculpted into them).",
     "为当前部件（人形头部，在正视图中朝向 +Z）加入 52 个 Apple ARKit 混合形状作为雕刻图层：eyeBlinkLeft、jawOpen、m"
     "outhSmileRight 等，并按此头部的比例拟合。之后可在其图层中雕刻修正任何形状（工具 > 图层），用下方的预设测试，导出"
     "为 morph target（GLB、USD、FBX、Blender），或用手机实时驱动。你放置的特征点（至少 3 个）会引导拟合；否则会自动"
     "找出脸部。眼睛、牙齿与舌头部件（按名称）以及脸上的部件会得到所需的形状。再次运行会替换这 52 个图层（可撤销恢复"
     "旧图层及其中雕刻的修正）。"},
    {"Guide the fit for heads it gets wrong (stylised proportions, a turned head, a bust with big shoulders): click "
     "the eye corners, the nose tip, the mouth corners and the chin on the sculpt, in the order the canvas asks. "
     "Right and left are the character's own (its right eye is on your left in the front view). Click a dot again "
     "later to move it. 3 are enough to start; all 8 fit best. Auto places them all for you to check.",
     "为拟合失准的头部提供引导（风格化比例、转向的头、肩膀宽大的半身像）：按画布要求的顺序，在雕刻上单击眼角、鼻尖"
     "、嘴角与下巴。左右以角色本身为准（正视图中角色的右眼在你的左边）。之后再单击圆点即可移动。3 个就能开始；8 个"
     "全放拟合最佳。“自动”会替你全部放好供你检查。"},
    {"Find the landmarks automatically (the same fit Generate makes without landmarks) and show them, so you can "
     "check where the eye and mouth corners landed and move any that are off before generating.",
     "自动找出特征点（与没有特征点时“生成”所做的拟合相同）并显示，让你在生成前检查眼角与嘴角的位置，并移动偏离的点"
     "。"},
    {"Remove the landmarks: Generate then finds the face by itself.", "移除特征点：之后“生成”会自动找出脸部。"},
    {"Play a recorded face take on the facial shapes: the JSON frames the phone link records ({\"type\":\"face\", "
     "\"t\":ms, \"weights\":{...}} as an array, {\"frames\":[...]} or JSON Lines).",
     "在脸部形状上播放录制的脸部录制片段：手机链接录制的 JSON 帧（{\"type\":\"face\", \"t\":ms, \"weights\":{...}} 数组"
     "、{\"frames\":[...]} 或 JSON Lines）。"},
    {"Play or pause the loaded take (it loops while Loop is on).",
     "播放或暂停已加载的录制片段（打开“循环”时会重复播放）。"},
    {"Bake the loaded take into keyframes at 30 fps: Export GLB writes them as a glTF animation of the morph target "
     "weights, Export USD as time samples (Blender, Maya, Unreal, Omniverse play them). Saved with the project.",
     "将已加载的录制片段以 30 fps 烘焙为关键帧：“导出 GLB”会写成 morph target 权重的 glTF 动画，“导出 USD”则写成时"
     "间采样（Blender、Maya、Unreal、Omniverse 可播放）。随项目保存。"},
    {"Remove the baked take, so exports are a still pose again.", "移除已烘焙的录制片段，让导出再次成为静态姿势。"},
    {"Auto: Left and Right shapes are made exact mirror images when the sculpt is symmetric about X = 0. On: always "
     "(asymmetric spots take the average). Off: each side as fitted.",
     "自动：雕刻相对 X = 0 对称时，Left 与 Right 形状会成为完全镜像。开启：始终如此（不对称处取平均）。关闭：每侧维持"
     "拟合结果。"},
    {"Eyes (Parts named Eye...) turn for the eyeLook shapes, Teeth / Tongue follow the jaw below the bite (and "
     "tongueOut), and other Parts on the face (brows, lashes, a beard) follow the skin.",
     "眼睛（名为 Eye... 的部件）会随 eyeLook 形状转动，Teeth／Tongue 会在咬合线下方跟随下腭（以及 tongueOut），脸上的"
     "其他部件（眉毛、睫毛、胡子）会跟随皮肤。"},
    {"How strongly the presets above are applied (click a preset again to see it).",
     "上方预设应用的强度（再单击预设即可查看）。"},
    {"This ARKit shape's weight (it drives the same-named layer on every Part). To fix the shape, select its layer in "
     "Tool > Layers, set the weight to 1 and sculpt.",
     "此 ARKit 形状的权重（驱动每个部件上同名的图层）。若要修正形状，请在工具 > 图层中选择其图层，将权重置为 1 后雕刻"
     "。"},
    {"Play the take again from the start when it ends.", "录制片段结束时从头再播放一次。"},
