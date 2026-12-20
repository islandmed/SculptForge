    // --- Palettes.cpp (tools/i18n/coverage.py) ---
    {"Brushes subtract instead of add. Holding Alt flips it for one stroke.",
     "브러시가 추가하는 대신 깎아냅니다. Alt를 누르고 있으면 단일 스트로크 동안 반전됩니다."},
    {"Accumulate", "누적"},
    {"This brush's own switch. Off: within one stroke a point moves at most as far as a single dab moves it, so a crossing or a second pass over the same spot leaves what one dab would, and a single pass is shallower too (its own dabs overlap): raise Intensity to make up for it. On (the default): strokes pile up as before. Only for the brushes that build on the surface.",
     "이 브러시 자체의 스위치. 꺼짐: 단일 스트로크 내에서 점은 단일 댑이 이동시키는 거리만큼만 이동하므로, 같은 지점을 교차하거나 두 번 지나가도 단일 댑의 효과만 남으며, 단일 패스 또한 더 얕아집니다(자체의 댑들이 겹침): 이를 보완하려면 강도를 높이세요. 켜짐(기본값): 이전처럼 스트로크가 쌓입니다. 표면 위에 형태를 만드는 브러시에만 적용됩니다."},
    {"Connected only", "연결된 부분만"},
    {"Lock plane", "평면 잠금"},
    {"Crisp edge", "선명한 가장자리"},
    {"Stop at mesh depth", "메시 깊이에서 정지"},
    {"A pinching cut stops deepening and tightening once the mesh can't hold its groove (about a brush radius deep): repeated passes no longer saw the walls into teeth. Untick it, or turn on Dynamic, to cut on.", "핀칭 컷은 메시가 홈을 더 이상 유지할 수 없게 되면(약 브러시 반경 깊이) 더 깊어지거나 조여지는 것을 멈춥니다. 여러 번 지나가도 벽이 톱니 모양으로 깎이지 않습니다. "
     "체크를 해제하거나 Dynamic을 켜면 계속 자릅니다."},
    {"Keep the plane the stroke starts on for the whole stroke.", "스트로크가 시작된 평면을 전체 스트로크 동안 유지합니다."},
    {"A hard, clean tip edge and a full plane pull, for hard-surface planes.", "단단하고 깔끔한 팁 가장자리와 완전한 평면 당김을 제공하여 하드 서피스 평면 작업에 적합합니다."},
    {"View falloff", "뷰 폴오프"},
    {"Visible surface only", "보이는 표면만"},
    {"A brush moves only the surface you can see: what the model covers along the view (the inside of an eye, the mouth behind the lips, the far wall of a deep fold) stays as it is. Off (the default): brushes reach everything inside the brush. Saved with the preferences, the project and brush files.",
     "브러시는 눈에 보이는 표면만 움직입니다. 시점에서 모델에 가려진 부분(눈의 안쪽, 입술 뒤의 입안, 깊은 주름의 먼 쪽 벽)은 그대로 둡니다. 끄면(기본값) 브러시는 브러시 안의 모든 것에 닿습니다. 환경설정, 프로젝트, 브러시 파일과 함께 저장됩니다."},
    {"Contact facing", "접촉면 방향"},
    {"Facing angle %.0f", "대면 각도 %.0f"},
    {"The surface under the cursor decides what moves: the falloff is measured along the surface, so the far wall of a narrow slot or the other side of a fold stays as it is while the rim under the cursor follows. Facing angle (180 at first) also fades surface turned away from it: full strength up to half of it, none past it. Smooth forms move as without it. Move and Grab still reach everything. Saved with the preferences and the project.",
     "커서 아래의 표면이 이동 대상을 결정합니다. 폴오프가 표면을 따라 측정되므로 좁은 슬롯의 먼 벽이나 접힌 부분의 반대쪽은 그대로 유지되고 커서 아래의 림만 따라옵니다. "
     "대면 각도(초기값 180)는 반대 방향을 향한 표면도 점차 감쇠합니다: 절반까지는 최대 강도, 그 이후는 적용되지 않음. 매끄러운 형태는 이 기능이 없을 때와 동일하게 "
     "이동합니다. Move 및 Grab은 여전히 모든 영역에 도달합니다. 환경설정 및 프로젝트와 함께 저장됩니다."},
    {"The Smooth brush (and Shift) removes bumps without shrinking the form, instead of the plain smooth that also "
     "flattens it. Either way, let go of Shift while still pressing a Shift-smooth stroke to switch to the other "
     "smooth for the rest of the stroke.",
     "Smooth 브러시(및 Shift)는 형태를 수축시키는 일반 스무스와 달리 형태 수축 없이 돌기를 제거합니다. 어느 방식이든 Shift-스무스 스트로크를 누른 상태에서 "
     "Shift를 놓으면 스트로크의 남은 부분 동안 다른 스무스로 전환됩니다."},
    {"The Smooth brush (and Shift) straightens the borders between face groups and leaves everything else alone: a "
     "jagged clothing edge, a cuff or a panel line becomes a clean line along the surface. Corners where three "
     "groups meet stay where they are.",
     "Smooth 브러시(및 Shift)는 페이스 그룹 간의 경계를 곧게 펴고 다른 모든 영역은 그대로 둡니다. 톱니 모양의 옷 가장자리, 소매 커프 또는 패널 라인이 표면을 "
     "따라 깔끔한 선이 됩니다. 세 그룹이 만나는 모서리는 제자리에 유지됩니다."},
    {"Brush radius in screen pixels (0.5 to 800), and in mm on the surface under the cursor. [ and ] change it by "
     "10%, Shift+[ and Shift+] by 1 px; Ctrl+Shift+right-drag scrubs it finely.",
     "화면 픽셀 단위(0.5 ~ 800) 및 커서 아래 표면에서의 mm 단위 브러시 반경입니다. [ 및 ] 키로 10%씩, Shift+[ 및 Shift+] 키로 1 px씩 "
     "변경할 수 있으며, Ctrl+Shift+오른쪽 드래그로 미세 조절합니다."},
    {"The brush falloff: below 0 a broad, hard tip, above 0 a soft point. The brush cursor's inner ring shows where "
     "the brush works at half strength.",
     "브러시 폴오프: 0 미만은 넓고 단단한 팁, 0 초과는 부드러운 포인트입니다. 브러시 커서의 내부 링은 브러시가 절반 강도로 작동하는 위치를 보여줍니다."},
    {"Off (the default): the triangle size follows the brush size on screen, as in Dynamic Topology. On: one size for "
     "the whole mesh, set by Detail. A preference (saved automatically).",
     "끄기(기본값): Dynamic Topology와 마찬가지로 삼각형 크기가 화면의 브러시 크기를 따릅니다. 켜기: Detail에 의해 설정된 전체 메시에 대한 단일 "
     "크기입니다. 환경설정(자동 저장됨)."},
    {"Smooth remesh", "스무스 리메시"},
    {"How much Smooth (Shift) changes the topology while Dynamic is on. 100 (the default): it also simplifies, "
     "merging triangles toward twice the size. Lower: it remeshes less. 0: Smooth only smooths and the triangles "
     "stay as they are. A preference (saved automatically).",
     "Dynamic이 켜져 있는 동안 Smooth(Shift)가 토폴로지를 변경하는 정도입니다. 100(기본값): 삼각형을 2배 크기로 병합하여 단순화도 함께 수행합니다. "
     "낮을수록 리메시가 적게 일어납니다. 0: Smooth가 스무스 작업만 수행하고 삼각형은 그대로 유지됩니다. 환경설정(자동 저장됨)."},
    {"The viewport's lens, as on a full-frame camera: short (15-35 mm) exaggerates perspective, long (85-300 mm) "
     "flattens it, which helps judge proportions. Saved with the project; Ctrl+click to type.",
     "풀프레임 카메라와 동일한 뷰포트 렌즈: 짧은 렌즈(15-35 mm)는 원근감을 과장하고 긴 렌즈(85-300 mm)는 원근감을 평탄화하여 비율을 판단하는 데 도움이 "
     "됩니다. 프로젝트와 함께 저장됩니다. Ctrl+클릭하여 입력하세요."},
    {"Show the X / Y / Z directions in the corner of the canvas.",
     "캔버스 모서리에 X / Y / Z 방향을 표시합니다."},
    {"View Figure", "뷰 피겨"},
    {"Show a small shaded head in the corner of the canvas that turns with the view. Click it to look from the "
     "nearest side (front, back, left, right, top or bottom).",
     "캔버스 모서리에 뷰와 함께 회전하는 작은 셰이딩된 두상을 표시합니다. 클릭하면 가장 가까운 방향(앞, 뒤, 좌, 우, 위 또는 아래)에서 볼 수 있습니다."},
    // Split view (SplitView.cpp)
    {"Split view", "뷰 분할"},
    {"Beside", "나란히"},
    {"Below", "아래로"},
    {"Swap views", "뷰 전환"},
    {"Single view", "단일 뷰"},
    {"Upper view", "상단 뷰"},
    {"Lower view", "하단 뷰"},
    {"One view, the whole canvas.", "전체 캔버스에 하나의 뷰."},
    {"Two views side by side: left and right.", "두 개의 뷰를 나란히 배치: 좌측 및 우측."},
    {"Two views one above the other.", "두 개의 뷰를 위아래로 배치."},
    {"The two views trade places.", "두 뷰의 위치를 맞바꿉니다."},
    {"This view's direction: Free turns like any view; Front, Right and Top hold that side (orthographic), pan and zoom still work. The view under the pointer is the one you sculpt and turn in.", "이 뷰의 방향: Free는 일반 뷰처럼 회전하며, Front, Right 및 Top은 해당 측면을 고정하고(직교), 팬 및 줌은 여전히 작동합니다. 포인터 아래의 뷰가 "
     "조각하고 회전하는 뷰가 됩니다."},
    {"A second live view of the scene beside this one (View > Split view: beside or below, and each view's direction). The view under the pointer is the one you sculpt and turn in; the other follows every stroke. Again: one view.", "이 뷰 옆에 표시되는 씬의 두 번째 실시간 뷰(View > Split view: 나란히 또는 아래로, 각 뷰의 방향 설정). 포인터 아래의 뷰가 조각하고 회전하는 뷰가 "
     "되며, 다른 뷰는 모든 스트로크를 따라갑니다. 다시 누르면 하나의 뷰로 돌아갑니다."},
    {"Gizmo size", "기즈모 크기"},
    {"AI features are off (Preferences > AI): Relief, Inflate and Stamp work offline.",
     "AI 기능이 꺼져 있습니다(Preferences > AI): Relief, Inflate 및 Stamp는 오프라인으로 작동합니다."},
    {"A sketch, concept, logo, photo or height map (or drop one on the window).",
     "스케치, 콘셉트, 로고, 사진 또는 높이 맵(또는 창에 드롭)."},
    {"Light areas rise: logos, coins, emblems, height maps.",
     "밝은 영역이 융기됩니다: 로고, 동전, 엠블럼, 높이 맵."},
    {"Inflates the outline into a rounded blockout.", "외곽선을 둥근 블록아웃 형태로 부풀립니다."},
    {"Projects the image onto the model from this view as surface detail.",
     "이 뷰에서 이미지를 표면 디테일로 모델에 투영합니다."},
    {"Integrations", "연동"},
    {"Support", "지원"},
    {"X-Ray", "X-Ray"},
    {"View resolution", "뷰 해상도"},
    {"Decimate leaves masked vertices where they are, so masked areas keep their triangles exactly; the rest is "
     "decimated around them.",
     "Decimate 시 마스크된 버텍스를 제자리에 유지하므로 마스크된 영역의 삼각형이 정확하게 유지되고, 나머지 영역만 주변에서 데시메이트됩니다."},
    {"Remeshing in the background (with a painted texture: Auto UV of the new surface, then the texture projected "
     "onto it). The result replaces the Part when it's done.",
     "백그라운드에서 리메시 수행 중(페인트된 텍스처 포함: 새 표면의 Auto UV 후 텍스처 투영). 완료되면 결과물이 파트를 대체합니다."},
    {"Tool > Remesh", "Tool > Remesh"},
    {"Cut", "잘라내기"},
    {"Selection Sets", "선택 세트"},
    {"Floor grid", "바닥 그리드"},
    {"A faint grid on the floor the model stands on (its lowest point, Y up), fading into the distance: a "
     "reference for perspective and lining up Parts; the red and blue lines are the X and Z axes. It moves when "
     "a stroke or a move ends (Floor grid at Y=0 keeps it still). Off by default; saved automatically.",
     "모델이 서 있는 바닥(가장 낮은 지점, Y 상향)에 멀어질수록 흐려지는 희미한 그리드: 원근감 및 파트 정렬을 위한 기준선이며, 빨간색과 파란색 선은 X축과 Z축입니다. "
     "스트로크나 이동이 끝나면 이동합니다(Y=0에서 바닥 그리드는 고정 상태 유지). 기본적으로 꺼져 있음, 자동 저장됨."},
    {"Show symmetry line", "대칭선 표시"},
    {"Draw the line where each Symmetry plane (X, Y or Z; with Local, the Part's own) cuts the active Part, so you see where strokes mirror. Seen from the side a plane is a line. Off by default; saved automatically.",
     "각 대칭 평면(X, Y, Z. 로컬일 때는 파트 자체의 평면)이 활성 파트를 가르는 곳에 선을 그려 스트로크가 어디에 대칭되는지 보여 줍니다. 옆에서 보면 평면은 선입니다. 기본값은 꺼짐이며 자동으로 저장됩니다."},
    {"Floor grid at Y=0", "Y=0에서 바닥 그리드"},
    {"Keep the floor grid at world height zero (Y=0) instead of under the lowest point of the visible Parts: a "
     "fixed reference while you move Parts up and down or work on a base. Off by default (the grid follows the "
     "model); saved automatically.",
     "보이는 파트의 가장 낮은 지점 아래 대신 월드 높이 0(Y=0)에 바닥 그리드를 유지합니다. 파트를 위아래로 이동하거나 받침대 작업 시 고정된 기준이 됩니다. 기본적으로 "
     "꺼져 있음(그리드가 모델을 따름), 자동 저장됨."},
    {"Centre view on the pointer", "포인터에 뷰 맞춤"},
    {"Slide the view so the point under the pointer is in the middle, keeping the zoom and the angle; the view then "
     "turns about that point. Alt+middle click on the canvas does it in every key style (a drag still pans); this "
     "action does the same at the pointer when you press its key (no key by default: bind one in Preferences > Hotkeys).",
     "확대/축소 비율과 각도를 유지한 채 포인터 아래 지점이 중앙에 오도록 뷰를 슬라이드합니다. 이후 뷰는 해당 지점을 중심으로 회전합니다. 모든 키 스타일에서 캔버스를 "
     "Alt+가운데 클릭하면 실행되며(드래그 시 여전히 팬), 이 동작은 단축키를 눌렀을 때 포인터 위치에서 동일하게 수행합니다(기본 단축키 없음: Preferences > "
     "Hotkeys에서 지정)."},
    {"Backface culling", "백페이스 컬링"},
    {"Don't draw the back faces of the model: faster on dense meshes, and you see through the openings of open meshes "
     "(a scan, a garment) instead of their inside. Brushes then work only on faces you can see. Off by default; "
     "saved automatically, projects keep their own.",
     "모델의 뒷면 페이스를 그리지 않습니다. 고밀도 메시에서 속도가 향상되며 열린 메시(스캔, 의복)의 내부 대신 개구부를 통해 투과해 볼 수 있습니다. 브러시는 눈에 보이는 "
     "페이스에만 적용됩니다. 기본적으로 꺼져 있음, 자동 저장되며 프로젝트마다 고유 설정이 유지됩니다."},
    {"Radial Copies", "방사형 복사본"},
    {"How many copies radial symmetry makes of every stroke, turned evenly around the axis (2 to 64). With X, Y or Z "
     "on too, each mirror image gets its copies.",
     "방사형 대칭이 모든 스트로크에 대해 축을 중심으로 균등하게 회전하여 만드는 복사본 수입니다(2 ~ 64). X, Y, Z도 함께 켜져 있으면 각 미러 이미지에 복사본이 생성됩니다."},
