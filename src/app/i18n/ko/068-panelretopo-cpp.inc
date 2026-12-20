    // --- PanelRetopo.cpp (tools/i18n/coverage.py) ---
    {"Automatic quad retopology: rebuilds the Part as clean, all-quad topology whose edge loops follow the forms, close to Target Quads. Runs in the background (Cancel stops it); undoable. Then divide it and use Part > Project > Project Detail to bring the detail back.", "자동 쿼드 리토폴로지: 엣지 루프가 형태를 따르는 깔끔한 올쿼드 토폴로지로 파트를 다시 구성하며, Target Quads에 근접하게 맞춥니다. 백그라운드에서 "
     "실행되며(취소로 중단 가능), 실행 취소할 수 있습니다. 그 후 세분화하고 Part > Project > Project Detail을 사용하여 디테일을 다시 가져오세요."},
    {"The Quad Remesh Guides brush: drag on the model to draw a curve for Quad Remesh's edge loops to follow, around "
     "an eye, the mouth or a joint. A curve that ends where it started becomes a loop. Symmetry mirrors it; "
     "Alt+click a curve to delete it. Pick any brush to sculpt again.",
     "Quad Remesh Guides 브러시: 모델 위를 드래그하여 눈, 입 또는 관절 주변 등 Quad Remesh의 엣지 루프가 따라갈 곡선을 그립니다. 시작 지점에서 "
     "끝나는 곡선은 루프가 됩니다. 대칭은 이를 미러링합니다. 곡선을 Alt+클릭하면 삭제됩니다. 다시 스컬프팅하려면 아무 브러시나 선택하세요."},
    {"Delete the last Quad Remesh guide curve drawn (with its mirror copies).",
     "마지막으로 그린 Quad Remesh 가이드 곡선(및 미러 복사본)을 삭제합니다."},
    {"Delete every Quad Remesh guide curve of this Part.", "이 파트의 모든 Quad Remesh 가이드 곡선을 삭제합니다."},
    {"Project the shape and vertex paint of every other visible Part onto this one: each vertex moves along its "
     "normal to the nearest surface within Dist. The mask holds vertices back. Typical use: Quad Remesh a copy, "
     "divide it a few times, show the original, Project Detail.",
     "보이는 다른 모든 파트의 형상과 버텍스 페인트를 이 파트에 투영합니다: 각 버텍스가 노멀을 따라 Dist 내의 가장 가까운 표면으로 이동합니다. 마스크는 버텍스를 "
     "고정합니다. 일반적인 사용법: 복사본을 Quad Remesh하고, 몇 번 세분화한 뒤, 원본을 표시하고 Project Detail을 실행합니다."},
    {"After a stroke that stretched the surface (edges pulled to more than 1.6 times their length), the active Part is remeshed at the Resolution above in the background. Sculpting never waits: a stroke made meanwhile remeshes again. Each remesh is one undo step. A Part with subdivision levels asks first (Freeze Levels and Proceed); a painted texture is carried over (Keep Texture); not on a Part with sculpt layers.",
     "표면이 늘어난 스트로크(엣지가 원래 길이의 1.6배 이상 늘어남) 후에 활성 파트는 백그라운드에서 위의 Resolution으로 리메시됩니다. 스컬프팅은 대기하지 않습니다: 그동안 수행된 스트로크는 다시 리메시를 실행합니다. 각 리메시는 하나의 실행 취소 단계입니다. 세분화 레벨이 있는 파트는 먼저 묻습니다 (레벨 동결 후 계속); 페인팅된 텍스처는 유지됩니다 (텍스처 유지); 스컬프트 레이어가 있는 파트에는 적용되지 않습니다."},
    {"Remeshing in the background. The result replaces the Part when it's done.",
     "백그라운드에서 리메시 중입니다. 완료되면 결과가 파트를 대체합니다."},
    {"Stop Quad Remesh; the Part stays as it is.", "Quad Remesh를 중지합니다. 파트는 그대로 유지됩니다."},
    {"Quad Remesh 2 (default): a curvature-aligned layout solved as one integer grid over the whole model, so poles "
     "appear only where the form needs them and edge loops run unbroken; open guide curves become exact edge loops. "
     "Legacy: the method of SculptForge 0.9 (more poles, a split look).",
     "Quad Remesh 2(기본값): 전체 모델에 걸쳐 하나의 정수 그리드로 계산된 곡률 정렬 레이아웃으로, 형태상 꼭 필요한 위치에만 폴이 생성되고 엣지 루프가 끊김 없이 "
     "이어집니다. 열린 가이드 곡선은 정확한 엣지 루프가 됩니다. Legacy: SculptForge 0.9의 방식(더 많은 폴, 갈라진 외관)."},
    {"About how many quads Quad Remesh makes (Ctrl+click to type a number). 50% / 100% / 200% set it from the Part's current polygon count.", "Quad Remesh가 생성할 대략적인 쿼드 수(Ctrl+클릭하여 숫자 입력). 50% / 100% / 200%는 파트의 현재 폴리곤 수를 기준으로 설정합니다."},
    {"Target half the Part's current polygon count.", "파트의 현재 폴리곤 수의 절반을 목표로 설정합니다."},
    {"Target the Part's current polygon count (to clean up topology without changing its density).",
     "파트의 현재 폴리곤 수를 목표로 설정합니다(밀도를 변경하지 않고 토폴로지 정리)."},
    {"Target twice the Part's current polygon count.", "파트의 현재 폴리곤 수의 2배를 목표로 설정합니다."},
    {"0: quads all about the same size. Higher: smaller quads where the surface curves, bigger ones on flat areas "
     "(the count stays near the target).",
     "0: 쿼드 크기가 모두 거의 동일합니다. 높을수록: 표면이 휘어진 곳은 작은 쿼드, 평평한 영역은 더 큰 쿼드가 배치됩니다(총 개수는 목표치 근처로 유지됨)."},
    {"Edge loops follow the face group borders exactly and the result keeps the face groups. Paint groups where you "
     "want loops (around the eyes, the mouth) to guide the flow.",
     "엣지 루프가 페이스 그룹 경계를 정확하게 따르며 결과물에 페이스 그룹이 유지됩니다. 흐름을 유도하기 위해 루프를 원하는 위치(눈, 입 주변)에 그룹을 칠하세요."},
    {"Hard edges get an edge loop, so they stay sharp (Quad Remesh 2: faces meeting at more than about 60 degrees "
     "along a line at least a few quads long; legacy: more than 50 degrees).",
     "하드 엣지에 엣지 루프가 배치되어 날카롭게 유지됩니다(Quad Remesh 2: 최소 몇 개 쿼드 길이의 선을 따라 약 60도 이상으로 만나는 페이스, legacy: "
     "50도 이상)."},
    {"Paint where you want density: red areas get up to 4 times the quads, blue areas down to a quarter, white is "
     "unchanged.",
     "밀도를 원하는 위치에 페인팅하세요: 빨간색 영역은 쿼드가 최대 4배 증가하고, 파란색 영역은 1/4로 감소하며, 흰색은 변경되지 않습니다."},
    {"Keep the Part as it was, hidden, right below the new one (\"<name> Original\"), ready to Project Detail its "
     "detail back. Off: replace it (undo brings it back).",
     "파트를 새 파트 바로 아래에 숨김 상태(\"<name> Original\")로 기존 그대로 유지하여 디테일을 Project Detail로 다시 가져올 수 있도록 "
     "준비합니다. 끄면 대체됩니다(실행 취소로 복원 가능)."},
    {"How clean the new topology is: poles are vertices with other than four edges (fewer is cleaner), corners off "
     "square measure how far quad corners are from 90 degrees, and the distance is how far the new surface strays "
     "from the sculpt (as a percentage of its size; Project Detail brings fine detail back).",
     "새 토폴로지의 깔끔한 정도: 폴은 4개 이외의 엣지를 가진 버텍스이며(적을수록 더 깔끔함), 직각에서 벗어난 모서리는 쿼드 모서리가 90도에서 얼마나 벗어났는지를 "
     "측정하고, 거리는 새 표면이 스컬프트에서 얼마나 벗어났는지를 나타냅니다(크기 대비 백분율, Project Detail로 미세 디테일 복원 가능)."},
    {"How far around each guide curve the edge flow follows it: 0 = only the edge loop on the curve, 100 = about six "
     "quads to each side. The loop on the curve is always made.",
     "각 가이드 곡선 주변으로 엣지 흐름이 얼마나 따를지 설정합니다: 0 = 곡선 상의 엣지 루프만 생성, 100 = 양쪽으로 약 6개의 쿼드까지 따름. 곡선 상의 루프는 항상 "
     "생성됩니다."},
    {"How far each vertex looks for the source surface, along its normal, as a fraction of the Part's size. Raise it "
     "if parts don't pick up the detail; lower it where surfaces are close together.",
     "각 버텍스가 파트 크기의 비율로서 노멀을 따라 원본 표면을 탐색하는 거리입니다. 디테일을 가져오지 못하는 부분이 있으면 값을 올리고, 표면들이 서로 가까운 곳에서는 값을 낮추세요."},
    {"Smooth the projected result this many times (softens noise from the source).",
     "투영된 결과를 이 횟수만큼 스무스합니다(원본의 노이즈 완화)."},
    {"Where the source is found on both sides of a vertex, settle halfway between instead of on the nearest.",
     "버텍스의 양쪽에서 원본이 발견되는 경우, 가장 가까운 쪽 대신 중간 지점에 배치합니다."},
    {"Project the shape (into the active sculpt layer).", "형상 투영(활성 스컬프트 레이어로)."},
    {"Vertex Paint", "버텍스 페인트"},
    {"Project the vertex paint (into the active paint layer) when a source has any.",
     "원본에 버텍스 페인트가 있는 경우 이를 투영합니다(활성 페인트 레이어로)."},
