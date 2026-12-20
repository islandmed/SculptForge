    // --- PanelFace.cpp (tools/i18n/coverage.py) ---
    {"Give the active Part (a humanoid head, looking down +Z in the front view) the 52 Apple ARKit blend shapes as "
     "sculpt layers: eyeBlinkLeft, jawOpen, mouthSmileRight and the rest, fitted to this head's proportions. Then "
     "fix any of them by sculpting into its layer (Tool > Layers), test them with the presets below, export them as "
     "morph targets (GLB, USD, FBX, Blender) or drive them live from your phone. The landmarks you placed (at least "
     "3) guide the fit; otherwise it finds the face by itself. Eyes, teeth and tongue Parts (by name) and Parts on "
     "the face get the shapes they need. Running it again replaces the 52 layers (undo brings back the old ones and "
     "the fixes sculpted into them).",
     "활성 파트(정면 뷰에서 +Z를 바라보는 휴머노이드 두상)에 해당 두상의 비율에 맞게 피팅된 52개의 Apple ARKit 블렌드 셰이프(eyeBlinkLeft, "
     "jawOpen, mouthSmileRight 등)를 조각 레이어로 지정합니다. 그런 다음 해당 레이어에 직접 조각하여 수정하거나(Tool > Layers), 아래 "
     "프리셋으로 테스트하거나, 모프 타깃(GLB, USD, FBX, Blender)으로 내보내거나, 휴대폰에서 실시간으로 구동할 수 있습니다. 배치한 랜드마크(최소 3개)를 "
     "기준으로 피팅되며, 없는 경우 자체적으로 얼굴을 찾습니다. 눈, 치아 및 혀 파트(이름 기준)와 얼굴의 파트에 필요한 셰이프가 적용됩니다. 다시 실행하면 52개 레이어가 "
     "교체됩니다(실행 취소 시 이전 레이어 및 조각된 수정 사항 복원)."},
    {"Guide the fit for heads it gets wrong (stylised proportions, a turned head, a bust with big shoulders): click "
     "the eye corners, the nose tip, the mouth corners and the chin on the sculpt, in the order the canvas asks. "
     "Right and left are the character's own (its right eye is on your left in the front view). Click a dot again "
     "later to move it. 3 are enough to start; all 8 fit best. Auto places them all for you to check.",
     "잘못 맞춰진 머리(양식화된 비율, 돌아간 머리, 어깨가 큰 흉상)의 피팅을 안내합니다: 캔버스가 요청하는 순서대로 스컬프트의 눈꼬리, 코끝, 입꼬리, 턱을 클릭하세요. "
     "좌우는 캐릭터 기준입니다(정면 뷰에서는 캐릭터의 오른쪽 눈이 사용자의 왼쪽에 위치합니다). 나중에 점을 다시 클릭하여 이동할 수 있습니다. 3개로도 시작할 수 있으며, "
     "8개를 모두 지정하면 가장 잘 맞습니다. Auto를 사용하면 확인을 위해 모든 점을 자동으로 배치합니다."},
    {"Find the landmarks automatically (the same fit Generate makes without landmarks) and show them, so you can "
     "check where the eye and mouth corners landed and move any that are off before generating.",
     "랜드마크를 자동으로 찾아(랜드마크 없이 Generate가 수행하는 것과 동일한 맞춤) 표시하므로, 눈과 입꼬리가 어디에 위치했는지 확인하고 생성하기 전에 어긋난 위치를 "
     "이동할 수 있습니다."},
    {"Remove the landmarks: Generate then finds the face by itself.",
     "랜드마크 제거: 이후 Generate가 얼굴을 자동으로 찾습니다."},
    {"Play a recorded face take on the facial shapes: the JSON frames the phone link records ({\"type\":\"face\", "
     "\"t\":ms, \"weights\":{...}} as an array, {\"frames\":[...]} or JSON Lines).",
     "녹화된 얼굴 테이크를 페이셜 셰이프에 재생합니다: 폰 링크가 녹화하는 JSON 프레임(배열로서의 {\"type\":\"face\", \"t\":ms, "
     "\"weights\":{...}}, {\"frames\":[...]} 또는 JSON Lines)."},
    {"Play or pause the loaded take (it loops while Loop is on).",
     "로드된 테이크를 재생하거나 일시정지합니다(Loop가 켜져 있으면 반복 재생됩니다)."},
    {"Bake the loaded take into keyframes at 30 fps: Export GLB writes them as a glTF animation of the morph target "
     "weights, Export USD as time samples (Blender, Maya, Unreal, Omniverse play them). Saved with the project.",
     "로드된 테이크를 30 fps의 키프레임으로 베이크합니다: Export GLB는 이를 모프 타깃 가중치의 glTF 애니메이션으로 기록하고, Export USD는 타임 샘플로 "
     "기록합니다(Blender, Maya, Unreal, Omniverse에서 재생 가능). 프로젝트와 함께 저장됩니다."},
    {"Remove the baked take, so exports are a still pose again.",
     "베이크된 테이크를 제거하여 내보내기가 다시 정지 포즈가 되도록 합니다."},
    {"Auto: Left and Right shapes are made exact mirror images when the sculpt is symmetric about X = 0. On: always "
     "(asymmetric spots take the average). Off: each side as fitted.",
     "Auto: 스컬프트가 X = 0을 기준으로 대칭일 때 Left 및 Right 셰이프가 정확한 대칭 이미지가 됩니다. On: 항상(비대칭 영역은 평균값을 취함). Off: "
     "각 측면을 맞춰진 그대로 둡니다."},
    {"Eyes (Parts named Eye...) turn for the eyeLook shapes, Teeth / Tongue follow the jaw below the bite (and "
     "tongueOut), and other Parts on the face (brows, lashes, a beard) follow the skin.",
     "눈(Eye...로 명명된 파트)은 eyeLook 셰이프에 맞게 회전하고, Teeth / Tongue은 교합 아래의 턱을 따르며(tongueOut 포함), 얼굴의 다른 "
     "파트(눈썹, 속눈썹, 수염)는 피부를 따릅니다."},
    {"How strongly the presets above are applied (click a preset again to see it).",
     "위의 프리셋이 얼마나 강하게 적용될지 설정합니다(프리셋을 다시 클릭하여 확인)."},
    {"This ARKit shape's weight (it drives the same-named layer on every Part). To fix the shape, select its layer in "
     "Tool > Layers, set the weight to 1 and sculpt.",
     "이 ARKit 셰이프의 가중치(모든 파트의 동일한 이름의 레이어를 구동합니다). 셰이프를 수정하려면 Tool > Layers에서 해당 레이어를 선택하고 가중치를 1로 "
     "설정한 다음 스컬프팅하세요."},
    {"Play the take again from the start when it ends.",
     "테이크가 끝나면 처음부터 다시 재생합니다."},
