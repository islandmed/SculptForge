    // --- PanelBake.cpp (tools/i18n/coverage.py) ---
    {"Bake the chosen maps from the source Part(s), or this Part's own top subdivision or micro level, onto its UVs, "
     "in the background. Maps are saved as PNGs (displacement also as a 32-bit EXR, position as a 16-bit PNG) in the "
     "output folder, one set per UDIM tile when the UVs use them, and the normal map shows on the model.",
     "소스 파트 또는 이 파트 자체의 최상위 세분화나 마이크로 레벨에서 선택한 맵을 백그라운드에서 해당 UV로 베이크합니다. 맵은 출력 폴더에 PNG(변위 맵은 32비트 "
     "EXR, 위치 맵은 16비트 PNG로도 저장)로 저장되며 UV가 UDIM 타일을 사용하는 경우 타일당 한 세트씩 저장되고 노멀 맵이 모델에 표시됩니다."},
    {"Stop the bake that is running. Nothing is written.", "실행 중인 베이크 작업을 중지합니다. 아무것도 기록되지 않습니다."},
    {"Show the baked tangent-space normal map on the low-poly in the viewport (decoded with the same MikkTSpace "
     "tangents a game engine uses), to check it against the high-poly. Turn it off to see the bare low-poly.",
     "게임 엔진에서 사용하는 것과 동일한 MikkTSpace 탄젠트로 디코딩된 베이크된 탄젠트 공간 노멀 맵을 뷰포트의 로우폴리에 표시하여 하이폴리와 대조 확인합니다. 순수 "
     "로우폴리를 보려면 끄세요."},
    {"Open the folder the last bake wrote its maps to.",
     "최근 베이크 작업에서 맵이 저장된 폴더를 엽니다."},
    {"Choose the folder baked maps are written to. Empty: beside your last export, else the project's folder, else "
     "Bakes in your library folder.",
     "베이크된 맵이 저장될 폴더를 선택합니다. 비어 있는 경우: 최근 내보내기 위치 옆, 그렇지 않으면 프로젝트 폴더, 그 외에는 라이브러리 폴더의 Bakes."},
    {"Maps are baked onto the active Part's UVs: make the low-poly active (it needs UVs from import or from Auto UV "
     "in Tool > Texture Image), and keep the high-poly Part(s) visible.",
     "맵은 활성 파트의 UV로 베이크됩니다: 로우폴리를 활성화하고(가져오기를 통하거나 Tool > Texture Image의 Auto UV로 생성된 UV 필요), 하이폴리 "
     "파트를 표시된 상태로 유지하세요."},
    {"The high-poly to bake from: one Part, or every visible Part except the active one (the low-poly), or this "
     "Part's own top subdivision level baked onto its lowest level, or its micro level baked onto its base. Hidden "
     "faces of the source are ignored. UVs outside 0..1 bake as UDIM tiles (name.1001.png, ...).",
     "베이크할 소스 하이폴리: 단일 파트, 활성 파트(로우폴리)를 제외한 보이는 모든 파트, 또는 이 파트 자체의 최상위 세분화 레벨을 최하위 레벨로 베이크, 또는 마이크로 "
     "레벨을 베이스로 베이크. 소스의 숨겨진 페이스는 무시됩니다. 0..1 범위를 벗어난 UV는 UDIM 타일(name.1001.png, ...)로 베이크됩니다."},
    {"Width and height of the maps: 1K, 2K (the default), 4K or 8K. Bake time and memory grow with the area (an 8K "
     "bake holds about 200 MB per map while it runs).",
     "맵의 너비 및 높이: 1K, 2K(기본값), 4K 또는 8K. 베이크 시간과 메모리는 면적에 비례하여 증가합니다(8K 베이크는 실행 중 맵당 약 200 MB 차지)."},
    {"AA %.0fx", "AA %.0fx"},
    {"Supersampling: n x n rays per texel, averaged. 1 is fastest; 2 (the default) gives clean edges; 4 costs 16 rays "
     "per texel.",
     "슈퍼샘플링: 텍셀당 n x n개의 광선을 투사하여 평균화합니다. 1이 가장 빠르고, 2(기본값)는 깔끔한 가장자리를 생성하며, 4는 텍셀당 16개의 광선이 소모됩니다."},
    {"Measure how far the high-poly lies in front of and behind the low-poly before baking, and cast rays just that "
     "far. Turn it off to set Front and Rear yourself (e.g. when rays hit a nearby part).",
     "베이크 전 하이폴리가 로우폴리의 앞뒤로 얼마나 떨어져 있는지 측정하고 딱 그 거리만큼만 광선을 투사합니다. 전면 및 후면을 직접 설정하려면 끄세요(예: 광선이 인접한 "
     "파트에 닿는 경우)."},
    {"How far in front of the low-poly rays start, as a percentage of the model's size (its bounding-box diagonal). "
     "Raise it when details that stick out come out flat or missing.",
     "모델 크기(바운딩 박스 대각선)의 백분율로 광선이 로우폴리 전면 어디에서 시작할지 지정합니다. 돌출된 디테일이 평평하게 나오거나 누락될 때 값을 올리세요."},
    {"How far behind the low-poly rays look, as a percentage of the model's size. Raise it when carved detail is "
     "missing; lower it when rays reach the far side of thin parts.",
     "모델 크기의 백분율로 광선이 로우폴리 후면 어느 깊이까지 탐색할지 지정합니다. 음각 디테일이 누락될 때 값을 올리고, 얇은 파트의 반대편까지 광선이 도달할 때 값을 낮추세요."},
    {"Texels filled around each UV island with the island's edge colours, so seams don't show once the maps are "
     "mipmapped in an engine. 8 is plenty for 2K; use more for 4K and 8K.",
     "엔진에서 맵이 밉맵 처리될 때 심이 보이지 않도록 각 UV 아일랜드 둘레에 아일랜드 가장자리 색상으로 채워지는 텍셀입니다. 2K에서는 8이면 충분하며, 4K 및 8K에서는 "
     "더 큰 값을 사용하세요."},
    {"OpenGL (green up) suits Blender, Unity, Godot and Substance. DirectX (green down) is Unreal's native "
     "convention; Send to Unreal flips an OpenGL map on import, so either works there.",
     "OpenGL(녹색 상향)은 Blender, Unity, Godot 및 Substance에 적합합니다. DirectX(녹색 하향)는 Unreal 고유의 규약입니다. Send "
     "to Unreal은 가져올 때 OpenGL 맵을 뒤집으므로 둘 다 호환됩니다."},
    {"Rays per texel for ambient occlusion: more is smoother and slower.",
     "앰비언트 오클루전을 위한 텍셀당 광선 수: 많을수록 부드럽고 느려집니다."},
    {"How far away geometry still occludes, as a percentage of the model's size. Short: only creases darken. Long: "
     "whole cavities and the insides of shapes darken too.",
     "모델 크기의 백분율로 지오메트리가 차폐를 일으키는 거리입니다. 짧음: 주름 부분만 어두워집니다. 긺: 전체 홈과 형태 내부까지 어두워집니다."},
    {"Where the maps are written, as <Part>_normal.png, _ao.png, _displacement.png (+ .exr) and so on. Empty: beside "
     "your last export, else the project's folder, else Bakes in your library folder.",
     "맵이 저장되는 위치로, <Part>_normal.png, _ao.png, _displacement.png (+ .exr) 등의 형식으로 저장됩니다. 비어 있는 경우: 최근 "
     "내보내기 위치 옆, 그렇지 않으면 프로젝트 폴더, 그 외에는 라이브러리 폴더의 Bakes."},
    {"Also write the displacement as a 32-bit float OpenEXR in world units (for renderers that take real distances). "
     "The 16-bit PNG is always written.",
     "실제 거리를 사용하는 렌더러를 위해 월드 단위의 32비트 부동소수점 OpenEXR로도 디스플레이스먼트를 기록합니다. 16비트 PNG는 항상 기록됩니다."},
    {"Baking on every core in the background; you can keep working.",
     "백그라운드에서 모든 코어를 사용하여 베이크 중입니다. 작업을 계속 진행할 수 있습니다."},
