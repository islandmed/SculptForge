    // --- Config.cpp (tools/i18n/coverage.py) ---
    {"Fill Holes", "구멍 채우기"},
    {"Cap every open boundary of the active Part (a hole, an open bottom, the rim of an extracted shell) with a new "
     "patch sized like the polygons around it, so remeshing and sculpting see a closed surface. The rest of the Part "
     "stays as it is; the patches get a face group of their own (#103).",
     "리메시와 조각에서 닫힌 표면으로 인식하도록 활성 파트의 모든 열린 경계(구멍, 열린 바닥, 추출된 셸의 테두리)를 주변 폴리곤 크기의 새 패치로 닫습니다. 파트의 나머지 "
     "부분은 그대로 유지되며, 패치는 자체 페이스 그룹(#103)을 갖습니다."},
    {"Add a subdivision level: four times the polygons, and the lower levels are kept, so you can step down to shape big forms and back up to the detail. Quads stay quads (Catmull-Clark). Smooth off divides without smoothing.", "세분화 레벨 추가: 폴리곤 수가 4배가 되며 하위 레벨이 유지되므로, 아래로 내려가 큰 형태를 잡고 다시 위로 올라가 디테일을 작업할 수 있습니다. 쿼드는 쿼드로 "
     "유지됩니다(Catmull-Clark). 스무스를 끄면 스무딩 없이 분할됩니다."},
    {"Smooth the next new level (on by default). Off: the new level keeps the hard edges and flat faces of the one below.", "다음 새 레벨에 스무스 적용(기본적으로 켜짐). 끔: 새 레벨이 바로 아래 레벨의 하드 엣지와 평평한 페이스를 유지합니다."},
    {"Step one subdivision level down (fewer polygons, for big forms). The detail of the higher levels is kept.",
     "세분화 레벨 한 단계 아래로(폴리곤 수 감소, 큰 형태용). 상위 레벨의 디테일은 유지됩니다."},
    {"Step one subdivision level up (more polygons, for detail). Edits made below carry the detail along.",
     "세분화 레벨 한 단계 위로(폴리곤 수 증가, 디테일용). 하위 레벨에서의 편집 내용이 디테일과 함께 반영됩니다."},
    {"Store the surface above the highest level as micro displacements: hundreds of millions of sculptable triangles "
     "in a fraction of the memory (300M take about 0.4 GB). The Micro slider sets how fine.",
     "최고 레벨 위의 표면을 마이크로 디스플레이스먼트로 저장합니다: 극히 적은 메모리로 수억 개의 조각 가능한 트라이앵글을 구현합니다(300M 기준 약 0.4 GB 사용). "
     "Micro 슬라이더로 정밀도를 설정합니다."},
    {"Turn the micro level into a regular mesh in a new Part (for export or tools that need real geometry).",
     "마이크로 레벨을 새 파트의 일반 메시로 변환합니다(내보내기나 실제 지오메트리가 필요한 도구용)."},
    {"Write the micro level as a 32-bit EXR displacement map over the base UVs (next to the project).",
     "마이크로 레벨을 기본 UV 기준 32비트 EXR 디스플레이스먼트 맵으로 기록합니다(프로젝트 옆에 저장)."},
    {"Sculpting: %s", "조각 중: %s"},
    {"No Part under the cursor", "커서 아래에 파트 없음"},
    {"Sculpt the Part under the cursor", "커서 아래의 파트 조각"},
    {"Make the Part under the pointer the one you sculpt, without moving the view (each Part keeps its mask). "
     "The same key as Blender's; Preferences > Hotkeys changes it.",
     "뷰를 이동하지 않고 포인터 아래의 파트를 조각 대상으로 설정합니다(각 파트는 자체 마스크를 유지). Blender와 동일한 키이며, 환경설정 > 단축키에서 변경할 수 있습니다."},
    {"Duplicate folder", "폴더 복제"},
    {"Duplicate on drag", "드래그로 복제"},
    {"Duplicate together", "함께 복제"},
    {"Each drag of a handle copies the unmasked part inside the Part first (a new face group; the original stays where it was, masked) and moves the copy. Ctrl+drag a handle does the same once, without this switch.", "핸들을 드래그할 때마다 마스크되지 않은 부분을 파트 안에 먼저 복사하고(새 페이스 그룹, 원본은 제자리에 마스크된 채로 남음) 복사본을 이동합니다. Ctrl+핸들 드래그는 이 스위치 없이 한 번만 같은 동작을 합니다."},
    {"Grow visible", "보이는 영역 확장"},
    {"Shrink visible", "보이는 영역 축소"},
    {"Show one more ring of faces around the shown part (Ctrl+]); press again to keep walking outwards. With symmetry on, the mirrored side grows too. One undo step.", "보이는 부분 둘레에 면 한 겹을 더 표시합니다(Ctrl+]). 다시 누르면 계속 바깥쪽으로 진행합니다. 대칭이 켜져 있으면 반대쪽도 함께 확장됩니다. 실행 취소 1단계."},
    {"Hide the outermost ring of faces of the shown part (Ctrl+[); press again to keep walking inwards (takes back what Grow visible added). With symmetry on, the mirrored side shrinks too. One undo step.", "보이는 부분의 가장 바깥쪽 면 한 겹을 숨깁니다(Ctrl+[). 다시 누르면 계속 안쪽으로 진행합니다(「보이는 영역 확장」이 더한 부분을 되돌립니다). 대칭이 켜져 있으면 반대쪽도 함께 축소됩니다. 실행 취소 1단계."},
    {"Grow by groups", "그룹 단위로 확장"},
    {"Shrink by groups", "그룹 단위로 축소"},
    {"Show the whole face groups next to the shown part, one ring a press (isolate a group, then grow to its neighbours). One undo step.", "보이는 부분과 맞닿은 페이스 그룹을 통째로 보여 줍니다. 누를 때마다 한 겹씩(그룹 하나를 분리한 뒤 이웃으로 넓힘). 실행 취소 한 단계."},
    {"Hide the shown face groups that touch the hidden part, one ring a press (takes back what Grow by groups added). One undo step.", "숨겨진 부분과 맞닿은 보이는 페이스 그룹을 숨깁니다. 누를 때마다 한 겹씩('그룹 단위로 확장'이 더한 것을 되돌림). 실행 취소 한 단계."},
    {"Duplicate Part", "파트 복제"},
    {"Copy the active Part, with its layers and attributes, and make the copy active (also in the Parts list's "
     "right-click menu).",
     "활성 파트를 레이어 및 속성과 함께 복사하고 사본을 활성화합니다(파트 목록의 우클릭 메뉴에도 있음)."},
    {"Make a shell from the masked part of the Part (a helmet, a strap, clothing), shown as a preview below it. "
     "Change Thickness, Edge Smooth, Both Sides, Corners or Border and it updates; Accept keeps it as a new Part.",
     "파트의 마스크된 부분에서 셸을 만들어(헬멧, 스트랩, 의복) 아래에 미리보기로 표시합니다. 두께, 엣지 스무스, 양면, 코너 또는 테두리를 변경하면 업데이트되며, 수락을 "
     "누르면 새 파트로 유지됩니다."},
    {"Keep the Extract preview as a new Part below this one. Ctrl+Z takes it away again.",
     "Extract 미리보기를 이 파트 아래에 새 파트로 유지합니다. Ctrl+Z를 누르면 다시 제거됩니다."},
    {"Grow the extracted shell both inward and outward from the surface, instead of outward only.",
     "추출된 셸을 바깥쪽으로만 확장하는 대신 표면 안팎으로 모두 확장합니다."},
    {"Triangle corners: where the extracted edge turns sharply, the rim is made of triangles instead of quads.",
     "트라이앵글 코너: 추출된 엣지가 급격하게 꺾이는 곳에서 테두리가 쿼드 대신 트라이앵글로 만들어집니다."},
    {"Triangle border: the whole rim of the extracted shell is made of triangles instead of quads.",
     "트라이앵글 테두리: 추출된 셸의 전체 테두리가 쿼드 대신 트라이앵글로 만들어집니다."},
    {"Mirror the + side of the Part onto the - side across the chosen axis and weld the seam into one watertight "
     "mesh. Face Groups and vertex paint come along. To keep the other side, Symmetry > Mirror first.",
     "선택한 축을 기준으로 파트의 + 쪽을 - 쪽으로 미러링하고 솔기를 웰드하여 하나의 닫힌 메시로 만듭니다. 페이스 그룹과 버텍스 페인트도 함께 반영됩니다. 반대쪽을 "
     "유지하려면 먼저 대칭 > Mirror를 사용하세요."},
    {"+ to -",
     "+에서 -"},
    {"- to +",
     "-에서 +"},
    {"Copies the side you sculpted last onto the other.",
     "마지막으로 스컬프트한 쪽을 반대쪽에 복사합니다."},
    {"Make Symmetric copies the + side onto the - side (X: the model's left onto its right).",
     "Make Symmetric이 + 쪽을 - 쪽에 복사합니다 (X: 모델의 왼쪽을 오른쪽에)."},
    {"Make Symmetric copies the - side onto the + side (X: the model's right onto its left).",
     "Make Symmetric이 - 쪽을 + 쪽에 복사합니다 (X: 모델의 오른쪽을 왼쪽에)."},
    {"Make Symmetric keeps the side you sculpted last and copies it onto the other. Until you have sculpted this Part, the + side is used.",
     "Make Symmetric이 마지막으로 스컬프트한 쪽을 남기고 반대쪽에 복사합니다. 이 파트를 아직 스컬프트하지 않았다면 + 쪽을 씁니다."},
    {"Mirror one side of the Part onto the other across the chosen axis and weld the seam into one watertight mesh. The arrows beside it pick which side is copied: + to -, - to +, or the side you sculpted last. Face Groups and vertex paint come along.",
     "선택한 축을 기준으로 파트의 한쪽을 반대쪽에 미러링하고 이음새를 용접해 하나의 밀폐된 메시로 만듭니다. 옆의 선택지로 복사할 쪽을 고릅니다: +에서 -, -에서 +, 또는 마지막으로 스컬프트한 쪽. 페이스 그룹과 버텍스 페인트는 유지됩니다."},
    {"Sculpt this Part once: until then + is copied onto -.",
     "이 파트를 한 번 스컬프트하세요. 그 전에는 +가 -에 복사됩니다."},
    {"Visible Parts", "표시된 파트"},
    {"Mirror flips only this Part, or every visible Part about the same plane so the Eyes follow the head.",
     "미러는 이 파트만 뒤집거나, 표시된 모든 파트를 같은 평면 기준으로 뒤집어 눈이 머리를 따라가게 합니다."},
    {"Other Parts go with this one (Eyes, linked copies): pick Visible Parts to mirror them too.",
     "이 파트와 함께 움직이는 다른 파트(눈, 연결된 복사본)가 있습니다. '표시된 파트'를 선택하면 함께 미러합니다."},
    {"Flip the Part across the chosen axis, through the origin (the plane symmetry and Make Symmetric use).", "원점을 통과하는 선택한 축을 기준으로 파트를 뒤집습니다(대칭 평면 및 Make Symmetric이 사용하는 평면)."},
    {"An axis Make Symmetric mirrors across (several: one after the other).", "Make Symmetric이 대칭 복사할 기준 축(여러 개: 순차적으로 적용)."},
    {"An axis Mirror flips along (several: one after the other).",
     "Mirror가 뒤집을 기준 축(여러 개: 순차적으로 적용)."},
    {"New from Starter Mesh...", "스타터 메시에서 새로 만들기..."},
    {"Start from a base mesh: human head, bust, full body, hand, foot, ear, eye, stylised and creature heads, torso, "
     "or a bevelled box, cylinder, capsule or ring (Library > Tool > Starter meshes).",
     "베이스 메시에서 시작: 인간 머리, 흉상, 전신, 손, 발, 귀, 눈, 양식화된 머리 및 크리처 머리, 몸통 또는 베벨된 박스, 실린더, 캡슐, 링(라이브러리 > 도구 > "
     "Starter meshes)."},
    {"Open a project (.sfproj), a model (.obj, .glb, .fbx, .stl, .ply, .usd ...) or splats.",
     "프로젝트(.sfproj), 모델(.obj, .glb, .fbx, .stl, .ply, .usd ...) 또는 스플랫을 엽니다."},
    {"Save the project (.sfproj: every Part, layer, brush and setting). Asks for a name the first time.",
     "프로젝트를 저장합니다(.sfproj: 모든 파트, 레이어, 브러시 및 설정). 처음에는 이름을 묻습니다."},
    {"Save the project under a new name.", "프로젝트를 다른 이름으로 저장합니다."},
    {"Save Visible Parts As...", "표시된 파트를 다른 이름으로 저장..."},
    {"Save a copy of the project (.sfproj) with only the visible Parts, and their materials and layers. The open project stays as it is.",
     "표시된 파트와 해당 머티리얼 및 레이어만 포함된 프로젝트(.sfproj) 사본을 저장합니다. 열려 있는 프로젝트는 그대로 유지됩니다."},
    {"Export the model as glTF binary, with sculpt layers as blend shapes (morph targets).",
     "sculpt 레이어를 블렌드 셰이프(모프 타깃)로 포함하여 모델을 glTF 바이너리로 내보냅니다."},
    {"Save the visible Parts as one binary STL, for 3D printing.",
     "3D 프린팅을 위해 표시된 파트를 하나의 바이너리 STL로 저장합니다."},
    {"Export a game-ready FBX and import it into the running Unreal Editor (Python remote execution).",
     "게임용 FBX를 내보내고 실행 중인 Unreal Editor로 가져옵니다(Python 원격 실행)."},
    {"Send the visible Parts back to Blender (the SculptForge add-on): objects that came from Blender update in "
     "place, keeping their transform, materials and modifiers; new Parts become new objects.",
     "표시된 파트를 Blender로 다시 보냅니다(SculptForge 애드온): Blender에서 가져온 오브젝트는 트랜스폼, 머티리얼 및 모디파이어를 유지하면서 제자리에서 "
     "업데이트되고, 새 파트는 새 오브젝트가 됩니다."},
    {"Load what Blender last sent with the add-on's Send to SculptForge. Each object updates its Part (undoable) or "
     "becomes a new one; this happens by itself while Receive automatically is on.",
     "애드온의 Send to SculptForge로 Blender가 마지막으로 보낸 내용을 불러옵니다. 각 오브젝트는 해당 파트를 업데이트하거나(실행 취소 가능) 새 파트가 "
     "됩니다; 자동으로 받기가 켜져 있으면 자동으로 수행됩니다."},
    {"Send to Maya", "Maya로 보내기"},
    {"Send the visible Parts to Maya (OBJ with quads and UVs) through the exchange folder you chose; Get from "
     "SculptForge on Maya's SculptForge shelf loads them, replacing the objects they came from by name.",
     "선택한 교환 폴더를 통해 표시된 파트를 Maya(쿼드 및 UV가 포함된 OBJ)로 보냅니다; Maya의 SculptForge 셸프에 있는 Get from "
     "SculptForge에서 이를 불러와 원본 오브젝트를 이름 기준으로 교체합니다."},
    {"Get from Maya", "Maya에서 가져오기"},
    {"Load what Maya last sent with the shelf's Send to SculptForge. Each object replaces the Part with its name "
     "(undoable) or becomes a new one.",
     "셸프의 Send to SculptForge로 Maya가 마지막으로 보낸 내용을 불러옵니다. 각 오브젝트는 파트를 해당 이름으로 교체하거나(실행 취소 가능) 새 파트가 됩니다."},
    {"Exchange folder...", "교환 폴더..."},
    {"Choose the folder SculptForge and Maya exchange meshes through (pick the same one in Maya's shelf script). "
     "SculptForge reads and writes only there: when you send or get, and when Maya sends while Get automatically is on.",
     "SculptForge와 Maya가 메시를 교환할 폴더를 선택하세요(Maya의 셸프 스크립트에서도 동일한 폴더 선택). SculptForge는 보내거나 가져올 때, 그리고 "
     "자동으로 가져오기가 켜진 상태에서 Maya가 보낼 때만 해당 폴더를 읽고 씁니다."},
    {"Add the brush on the clipboard: a brush code someone shared, or the text of a .sfbrush file.",
     "클립보드의 브러시 추가: 공유된 브러시 코드 또는 .sfbrush 파일의 텍스트."},
    {"Every brush keeps its own Size, Intensity, Falloff, Colour intensity, stroke and alpha while you work. This "
     "saves the current brush's, so it starts with them every time SculptForge opens.",
     "모든 브러시는 작업하는 동안 자체 크기, 강도, 폴오프, 색상 강도, 스트로크 및 알파를 유지합니다. 현재 브러시 설정을 저장하여 SculptForge가 열릴 때마다 해당 "
     "설정으로 시작하도록 합니다."},
    {"Put the current brush's Size, Intensity, Falloff, Colour intensity, stroke and alpha back to the values "
     "SculptForge ships with, and forget what Save Brush Settings stored for it.",
     "현재 브러시의 크기, 강도, 폴오프, 색상 강도, 스트로크 및 알파를 SculptForge 기본값으로 되돌리고 브러시 설정 저장에 저장된 내용을 지웁니다."},
    {"On: Size and Intensity stay as they are when you pick another brush (as before 0.10.8); Falloff, Colour "
     "intensity, the stroke and the alpha still follow each brush. Off (the default): every brush keeps its own.",
     "켬: 다른 브러시를 선택해도 크기와 강도가 그대로 유지됩니다(0.10.8 이전과 동일); 폴오프, 색상 강도, 스트로크 및 알파는 각 브러시의 설정을 따릅니다. "
     "끔(기본값): 각 브러시가 자체 설정을 유지합니다."},
    {"Make the brush 10% smaller (hold to repeat; Shift+[ steps one pixel).",
     "브러시를 10% 작게 만듭니다(누르고 있으면 반복; Shift+[는 1픽셀 단위)."},
    {"Make the brush 10% larger (hold to repeat; Shift+] steps one pixel).",
     "브러시를 10% 크게 만듭니다(누르고 있으면 반복; Shift+]는 1픽셀 단위)."},
    {"Mirror strokes across the X axis (left / right).", "X축을 기준으로 스트로크를 대칭 복사합니다(좌 / 우)."},
    {"Show the mesh's polygons (quads and triangles) over the surface.",
     "표면 위에 메시의 폴리곤(쿼드 및 트라이앵글)을 표시합니다."},
    {"Fit the whole model in the view.", "전체 모델을 뷰에 맞춥니다."},
    {"Center on origin", "원점에 맞춤"},
    {"Drop to floor", "바닥으로 내리기"},
    {"Fit every visible Part in the view (bind a key to it: F frames the active Part on the Classic sculpting keys).", "표시된 모든 파트를 뷰에 맞춥니다(단축키 지정: 클래식 조각 키에서 F는 활성 파트를 화면에 맞춤)."},
    {"Fit the whole model in the view. Classic sculpting keys, with several Parts: F frames the active Part, F twice quickly frames the whole scene.", "전체 모델을 뷰에 맞춥니다. 여러 파트가 있는 클래식 조각 키: F는 활성 파트를 맞추고, F를 빠르게 두 번 누르면 전체 씬을 맞춥니다."},
    {"Frame double-tap", "화면 맞춤 두 번 탭"},
    {"Frame double-tap %.0f ms", "화면 맞춤 두 번 탭 %.0f ms"},
    {"Frame scene", "씬 화면에 맞춤"},
    {"Move the Part so the centre of its bounding box sits at the world origin 0,0,0, as one undo step (with All Parts: every visible Part together, keeping how they sit to each other).", "바운딩 박스의 중심이 월드 원점 0,0,0에 위치하도록 파트를 이동합니다 (실행 취소 1단계, 모든 파트 포함 시: 모든 표시된 파트가 상대적 위치를 유지하며 함께 이동)."},
    {"Move the Part straight down (or up) until its lowest point rests on the floor, Y = 0, as one undo step (with All Parts: every visible Part together).", "가장 낮은 지점이 바닥(Y = 0)에 닿을 때까지 파트를 수직으로 아래(또는 위)로 이동합니다 (실행 취소 1단계, 모든 파트 포함 시: 모든 표시된 파트가 함께 이동)."},
    {"With several Parts, F frames the active Part and F twice within this time frames the whole scene. 0: F always frames the whole scene.", "여러 파트가 있을 때 F는 활성 파트를 화면에 맞추고, 이 시간 내에 F를 두 번 누르면 전체 씬을 화면에 맞춥니다. 0: F가 항상 전체 씬을 화면에 맞춥니다."},
    {"Take the paint colour from the model under the cursor.", "커서 아래의 모델에서 페인트 색상을 추출합니다."},
    {"Every shortcut and mouse gesture, generated from the commands themselves.",
     "명령 자체에서 생성된 모든 단축키 및 마우스 제스처."},
    {"The SculptForge user guide: every tool explained, with search. Hold Ctrl over a control and press F1 to open "
     "the chapter about it.",
     "SculptForge 사용자 가이드: 검색 기능을 갖춘 모든 도구 설명. 컨트롤 위에 마우스를 올린 상태에서 Ctrl을 누르고 F1을 누르면 관련 챕터가 열립니다."},
    {"Your first sculpt (10 min)", "첫 번째 조각 (10분)"},
    {"A step-by-step lesson for complete beginners: a cute owl head from the default sphere, painted and rendered, in "
     "about ten minutes.",
     "완전 초보자를 위한 단계별 강의: 기본 구체에서 귀여운 올빼미 머리를 만들어 페인팅하고 렌더링하기까지 약 10분 소요."},
    {"Quick tour", "퀵 투어"},
    {"Short slides for sculptors who know another app: where remeshing, dynamic topology, Parts, posing, texturing and rendering are, each with a Show me button.",
     "다른 앱에 익숙한 스컬프터를 위한 짧은 슬라이드: 리메시, 다이내믹 토폴로지, 파트, 포징, 텍스처링, 렌더링의 위치, 각각 확인하기 버튼 포함."},
    {"What changed in this version and the ones before it (opens once by itself after an update).",
     "이번 버전 및 이전 버전의 변경 사항(업데이트 후 한 번 자동으로 열림)."},
    {"Ask the SculptForge website whether a newer version is out. SculptForge also checks by itself once a day "
     "(Preferences > Updates).",
     "SculptForge 웹사이트에서 최신 버전이 있는지 확인합니다. SculptForge는 하루에 한 번 자동으로 확인하기도 합니다(환경설정 > 업데이트)."},
    {"Version, licence and the open-source components SculptForge is built with.",
     "버전, 라이선스 및 SculptForge를 구성하는 오픈 소스 구성 요소."},
    {"SculptForge is free and stays free. A membership adds each release about two weeks early, starting with SculptForge 2027, Member Requests (one request a month, built first and credited to you), a vote on what we build next and your name in the credits: opens sculptforge.app/support.html in your browser. Nothing in the app changes either way.",
     "SculptForge는 무료이며 앞으로도 무료입니다. 멤버십에는 SculptForge 2027부터 각 릴리스 약 2주 선행 제공, Member Requests(월 1회 요청, 우선 구현 및 크레딧 표기), 다음에 만들 기능에 대한 투표권, 크레딧에 이름 등재가 추가됩니다: 브라우저에서 sculptforge.app/support.html 페이지를 엽니다. 어느 쪽이든 앱 내에서는 아무것도 달라지지 않습니다."},
    {"The official SculptForge community on Discord: questions, tips and work in progress. Opens the invite in your "
     "browser. Bugs still go to Report a problem (GitHub issues).",
     "Discord의 공식 SculptForge 커뮤니티: 질문, 팁 및 작업 중인 작품 공유. 브라우저에서 초대 링크를 엽니다. 버그는 계속 문제 보고(GitHub 이슈)로 "
     "접수해주세요."},
    {"The welcome note shown the first time SculptForge starts.",
     "SculptForge를 처음 시작할 때 표시되는 시작 안내."},
    {"Open the SculptForge website and user guide in your browser.",
     "브라우저에서 SculptForge 웹사이트 및 사용자 가이드를 엽니다."},
    {"Open the issue tracker in your browser.", "브라우저에서 이슈 트래커를 엽니다."},
    {"Copies the last 60 lines of sculptforge.log, so you can paste them into a problem report where a file can't be "
     "attached or found.",
     "sculptforge.log의 마지막 60줄을 복사하여 파일을 첨부하거나 찾을 수 없는 경우 문제 보고서에 붙여넣을 수 있도록 합니다."},
    {"Open the folder with sculptforge.log: what SculptForge did and, after a crash, what crashed. "
     "sculptforge-previous.log beside it is the last session's. Attach both to a problem report.",
     "sculptforge.log가 있는 폴더 열기: SculptForge가 수행한 작업과 충돌 발생 시 충돌 원인이 기록됩니다. 옆에 있는 "
     "sculptforge-previous.log는 이전 세션의 로그입니다. 문제 보고서에 둘 다 첨부하세요."},
    {"While on, sculptforge-trace.log in the log folder records what makes SculptForge slow: every frame over 33 ms "
     "with where its time went, strokes, uploads to the GPU, remeshes and other background jobs, the mesh size and "
     "levels, and the GPU and driver. Turn it on, do what is slow, turn it off and attach the file to your report. A "
     "small file on this computer only; off by default and costs nothing when off.",
     "켜져 있는 동안 로그 폴더의 sculptforge-trace.log에 SculptForge의 성능 저하 원인이 기록됩니다: 33 ms를 초과하는 모든 프레임과 시간 소모 "
     "내역, 스트로크, GPU 업로드, 리메시 및 기타 백그라운드 작업, 메시 크기 및 레벨, GPU와 드라이버 정보가 포함됩니다. 이 기능을 켜고 느려지는 작업을 수행한 다음 "
     "끄고 보고서에 해당 파일을 첨부하세요. 이 컴퓨터에만 저장되는 작은 파일이며; 기본적으로 꺼져 있고 꺼져 있을 때는 리소스를 소모하지 않습니다."},
    {"Submit a request for a fix or a suggestion: opens the bug report and feature request forms in your browser.",
     "수정 요청 또는 제안 제출: 브라우저에서 버그 보고 및 기능 요청 양식을 엽니다."},
    {"Search every command, brush and setting by name and run it. Commands that need parameters open in the console.",
     "모든 명령, 브러시 및 설정을 이름으로 검색하고 실행합니다. 매개변수가 필요한 명령은 콘솔에서 열립니다."},
    {"The script console: every command you run appears as a script line, and you can type commands yourself.",
     "스크립트 콘솔: 실행하는 모든 명령이 스크립트 줄로 표시되며, 명령을 직접 입력할 수도 있습니다."},
    {"Run a text file of script statements, one per line (# starts a comment).",
     "줄당 하나씩 스크립트 문이 포함된 텍스트 파일을 실행합니다(#으로 시작하면 주석)."},
    {"Put every command run this session on the clipboard as a script, ready to replay (a macro recorder).",
     "이번 세션에서 실행된 모든 명령을 다시 재생할 수 있는 스크립트 형태로 클립보드에 복사합니다(매크로 레코더)."},
    {"Empty the console log (the session script is kept).",
     "콘솔 로그 비우기(세션 스크립트는 유지됨)."},
    {"Make the current layout (shelves, trays, open palettes) the one Revert to Saved Layout returns to. The layout, preferences and shortcuts also save themselves.",
     "현재 레이아웃(셸프, 트레이, 열린 팔레트)을 저장된 레이아웃으로 되돌리기를 실행했을 때 복원될 레이아웃으로 설정합니다. 레이아웃, 환경설정 및 단축키도 자동으로 저장됩니다."},
    {"Write the preferences and shortcuts to disk now. Not needed: they save themselves a moment after every change.",
     "지금 환경설정과 단축키를 디스크에 저장합니다. 필요하지 않음: 변경 후 잠시 뒤 자동으로 저장됩니다."},
    {"Go back to the built-in layout, shortcuts and radial menus. They save themselves; Revert to Saved Layout still returns to the layout Save Layout kept.",
     "내장 레이아웃, 단축키 및 방사형 메뉴로 돌아갑니다. 이 항목들은 자동으로 저장되며; 저장된 레이아웃으로 되돌리기를 사용하면 레이아웃 저장으로 보관된 레이아웃으로 계속 "
     "돌아갈 수 있습니다."},
    {"Go back to the layout the last Save Layout kept (the layout in use saves itself, so this is the way back to it).",
     "마지막으로 레이아웃 저장을 통해 보관한 레이아웃으로 돌아갑니다(사용 중인 레이아웃은 자동으로 저장되므로 이 방법으로 되돌릴 수 있습니다)."},
    {"Load a layout and shortcuts file someone shared (or you saved with Export Interface).",
     "다른 사람이 공유한(또는 인터페이스 내보내기로 저장한) 레이아웃 및 단축키 파일을 불러옵니다."},
    {"Save the layout, shortcuts and interface preferences to a file you can share.",
     "공유할 수 있는 파일로 레이아웃, 단축키 및 인터페이스 환경설정을 저장합니다."},
    {"Rearrange the shelves: Ctrl+Alt+drag any button onto a shelf to add or move it, or off the shelves to remove it. (At any time, Customize off too, hold Alt and drag any button, checkbox, slider or choice from a palette onto a shelf.)",
     "셸프 재배치: 버튼을 Ctrl+Alt+드래그하여 셸프에 추가하거나 이동하고, 셸프 밖으로 드래그하여 제거합니다. (언제든지 사용자 지정이 꺼져 있어도 Alt를 누른 "
     "상태에서 팔레트의 버튼, 체크박스, 슬라이더 또는 선택 항목을 셸프 위로 드래그할 수 있습니다.)"},
    {"The short notes SculptForge shows over the 3D view (a mode that is on, the next step of a tool). Off hides them "
     "all; each also has its own Don't show again.",
     "SculptForge가 3D 뷰 위에 표시하는 짧은 알림(활성화된 모드, 도구의 다음 단계). 끔은 모두 숨기며; 각각 자체 '다시 표시하지 않음' 옵션도 있습니다."},
    {"Hover and focus highlights change colour only: no easing, and tiles don't lift or grow.",
     "마우스 오버 및 포커스 강조 표시는 색상만 변경됩니다: 감속/가속이 없으며, 타일이 들리거나 커지지 않습니다."},
    {"Off: File and Edit come first in the palette bar and Help last, the rest A to Z. On: every palette A to Z.",
     "끔: 팔레트 바에서 파일과 편집이 맨 앞에 오고 도움이 맨 뒤에 오며, 나머지는 A-Z순으로 정렬됩니다. 켬: 모든 팔레트가 A-Z순으로 정렬됩니다."},
    {"Follow the display the window is on (Windows: Settings > Display > Scale, per monitor; macOS and Wayland: the "
     "display's scaling; X11: the desktop's font DPI). Untick, or move the slider, to choose a size.",
     "창이 위치한 디스플레이 설정을 따릅니다(Windows: 모니터별 설정 > 디스플레이 > 배율; macOS 및 Wayland: 디스플레이의 배율; X11: 데스크톱의 글꼴 "
     "DPI). 크기를 선택하려면 체크를 해제하거나 슬라이더를 이동하세요."},
    {"Size of text and controls, 70% to 300%, applied when you let the slider go (double-click it to type a value). "
     "Below 100% the buttons keep a little more room around their text, so they stay easy to hit. The size is "
     "remembered for the monitor the window is on, so a laptop screen and a 4K monitor can each have their own.",
     "텍스트 및 컨트롤 크기, 70%에서 300%, 슬라이더를 놓을 때 적용됩니다(더블 클릭하여 값 입력). 100% 미만에서는 버튼 텍스트 주위에 여백을 조금 더 유지하여 "
     "클릭하기 쉽게 유지합니다. 창이 위치한 모니터별로 크기가 기억되므로 노트북 화면과 4K 모니터가 각각 고유한 설정을 가질 수 있습니다."},
    {"Aa Bb 123", "Aa Bb 123"},
    {"Free: dragging turns the model about the screen's axes and can roll it over the top; press Shift while rotating "
     "to snap to the nearest front, side, top or bottom view. Turntable: the model stays upright and turns about its "
     "vertical axis, as in Blender or Maya. X axis, Z axis: it turns about that world axis only (View > Orbit lock).",
     "자유: 드래그하면 모델이 화면 축을 중심으로 회전하며 위아래로 회전할 수 있습니다; 회전하는 동안 Shift를 누르면 가장 가까운 전면, 측면, 상단 또는 하단 뷰로 "
     "스냅됩니다. 턴테이블: Blender나 Maya처럼 모델이 똑바로 선 상태를 유지하며 수직 축을 중심으로 회전합니다. X축, Z축: 해당 월드 축을 중심으로만 "
     "회전합니다(보기 > 궤도 고정)."},
    {"Keeps the interface below the camera notch of MacBooks (and other laptops) when SculptForge fills the screen. "
     "Automatic asks the system (macOS) or recognises a notched MacBook display (Linux).",
     "SculptForge가 화면을 채울 때 인터페이스를 MacBook(및 기타 노트북)의 카메라 노치 아래에 유지합니다. 자동은 시스템(macOS)에 요청하거나 노치가 있는 "
     "MacBook 디스플레이(Linux)를 인식합니다."},
    {"Click, then press the new key. Esc cancels, Backspace clears. Orange: changed from the default.",
     "클릭한 다음 새 키를 누르세요. Esc는 취소, Backspace는 지우기입니다. 주황색: 기본값에서 변경됨."},
    {"Undo every shortcut change.", "모든 단축키 변경 사항을 실행 취소합니다."},
    {"Open Library on the Project tab when SculptForge starts.",
     "SculptForge 시작 시 Project 탭에서 라이브러리를 엽니다."},
    {"How many rows of thumbnails the Library strip shows.",
     "라이브러리 스트립에 표시되는 썸네일 행 수입니다."},
    {"Library opens along the top edge of the canvas.", "캔버스 상단 가장자리를 따라 라이브러리를 엽니다."},
    {"Library opens above the bottom shelf.", "하단 셸프 위에 라이브러리를 엽니다."},
    {"Where your projects, tools, brushes, alphas, images, splats and Snapshots live. Library shows it as User.",
     "프로젝트, 도구, 브러시, Alpha, 이미지, Splats 및 Snapshots가 저장되는 위치입니다. 라이브러리에는 User로 표시됩니다."},
    {"Colours", "색상"},
    {"Forge Terminal's colour scheme, from well-known open-source terminal themes.",
     "잘 알려진 오픈 소스 터미널 테마 기반의 Forge Terminal 색상 구성표입니다."},
    {"Uses your Omarchy theme's colours when Omarchy is installed (read from its theme folder; SculptForge never "
     "changes it). After switching themes, toggle this to pick up the new colours.",
     "Omarchy가 설치되어 있을 때 Omarchy 테마 색상을 사용합니다(테마 폴더에서 읽으며, SculptForge는 이를 변경하지 않습니다). 테마를 전환한 후 이 "
     "설정을 전환하여 새 색상을 적용하세요."},
    {"Faint scanlines and a glow around the focused panel, on the interface only (never on the 3D view). Off by "
     "default.",
     "포커스된 패널 주변의 희미한 스캔라인과 글루 효과로, 인터페이스에만 적용됩니다(3D 뷰에는 절대 적용되지 않음). 기본적으로 꺼져 있습니다."},
    {"The borders around the panels in Forge Terminal, Phosphor and Blueprint. Subtle (the default): faint, and "
     "nothing lights up under the pointer. Off: no borders, the gaps alone separate the panels. On: clear borders, "
     "the panel under the pointer a faint step lighter.",
     "Forge Terminal, Phosphor 및 Blueprint의 패널 주변 테두리입니다. 미세하게(기본값): 희미하며 포인터 아래에서 아무것도 켜지지 않습니다. 끄기: "
     "테두리가 없으며 간격만으로 패널을 구분합니다. 켜기: 테두리가 선명하며 포인터 아래의 패널이 한 단계 약간 밝아집니다."},
    {"How strong the panel borders are (0-100%), on top of Outlines: 100% draws them as Subtle or On does, lower "
     "fades them into the panels (#98). Ctrl+click to type.",
     "외곽선 상단에 표시되는 패널 테두리의 강도(0-100%)입니다. 100%는 미세하게 또는 켜기와 동일하게 표시되며, 낮을수록 패널 안으로 흐려집니다(#98). "
     "Ctrl+클릭하여 입력하세요."},
    {"SculptForge layout", "SculptForge 레이아웃"},
    {"Menus by task (File, Edit, Sculpt, Paint, Mesh, View, Render, Help), a status bar and a one-row tool shelf. "
     "Every palette is a section of one menu, and F3 finds them all.",
     "작업별 메뉴(File, Edit, Sculpt, Paint, Mesh, View, Render, Help), 상태 표시줄 및 한 행의 도구 셸프입니다. 모든 팔레트는 단일 "
     "메뉴의 섹션이며, F3으로 모두 찾을 수 있습니다."},
    {"Classic layout", "클래식 레이아웃"},
    {"The alphabetical palette bar and the two-row top shelf.",
     "알파벳순 팔레트 바와 두 행의 상단 셸프입니다."},
