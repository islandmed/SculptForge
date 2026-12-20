    // --- PanelVdm.cpp (tools/i18n/coverage.py) ---
    {"Load a vector displacement map for the VDM brush: a 32- or 16-bit OpenEXR from Blender's VDM Brush Baker (or "
     "any EXR whose RGB are X right, Y up, Z out of the surface, in brush radii) or a .sfvdm. It is kept in your "
     "brush library. You can also drop an .exr on the window.",
     "VDM 브러시용 벡터 변위 맵을 불러옵니다: Blender의 VDM Brush Baker에서 생성된 32비트 또는 16비트 OpenEXR(또는 RGB가 브러시 반경 단위로 "
     "X 오른쪽, Y 위쪽, Z 표면 바깥쪽인 모든 EXR) 또는 .sfvdm 파일입니다. 브러시 라이브러리에 보관됩니다. .exr 파일을 창에 드롭할 수도 있습니다."},
    {"Add a flat VDM plane to sculpt a new brush on: seen from the top, its border masked so it stays put; the other "
     "Parts are hidden. Sculpt anything (overhangs welcome), then Create VDM.",
     "새 브러시를 스컬프팅할 평평한 VDM 평면을 추가합니다: 위에서 바라보며 경계가 마스크되어 제자리에 고정되고 다른 파트는 숨겨집니다. 원하는 무엇이든 스컬프팅한(돌출부 "
     "환영) 후 Create VDM을 누르세요."},
    {"Turn the sculpted VDM plane into a vector displacement brush: how far every point moved from the flat grid "
     "becomes the map, saved in your brush library and picked as the VDM brush's map Needs the VDM plane (its UVs "
     "record where each point started).",
     "스컬프팅된 VDM 평면을 벡터 변위 브러시로 변환합니다: 평평한 그리드에서 각 점이 이동한 거리가 맵이 되어 브러시 라이브러리에 저장되고 VDM 브러시의 맵으로 "
     "선택됩니다. VDM 평면이 필요합니다(해당 UV가 각 점의 시작 위치를 기록함)."},
    {"Save the VDM brush's map as a 32-bit float OpenEXR, for Blender: add it as the texture of a Draw brush with "
     "Area Plane mapping and Vector Displacement on (Help > User Guide > Sculpting > Vector displacement brushes).",
     "Blender용으로 VDM 브러시의 맵을 32비트 float OpenEXR로 저장합니다: Area Plane 매핑과 Vector Displacement가 켜진 Draw "
     "브러시의 텍스처로 추가하세요(Help > User Guide > Sculpting > Vector displacement brushes)."},
    {"For maps that store the surface normal in G instead of B (Y-up apps). Blender's maps and ours need nothing; "
     "maps from other apps depend on how they were exported, so try this if a stamp comes out lying on its side.",
     "표면 노멀을 B 대신 G에 저장하는 맵용(Y-up 앱). Blender의 맵과 SculptForge의 맵은 설정이 필요 없습니다. 다른 앱의 맵은 내보내기 방식에 따라 "
     "다르므로 스탬프가 옆으로 누워 나오는 경우 이를 시도해 보세요."},
    {"Mirror the map's sideways (R) channel when loading: for a stamp that comes out mirrored.",
     "불러올 때 맵의 좌우(R) 채널 반전: 스탬프가 반전되어 나타나는 경우 사용합니다."},
    {"Mirror the map's up (G) channel when loading: for a stamp that leans the wrong way.",
     "불러올 때 맵의 상하(G) 채널 반전: 스탬프가 잘못된 방향으로 기울어지는 경우 사용합니다."},
    {"Negate the map's height (B) when loading: for a map that digs in where it should rise.",
     "불러올 때 맵의 높이(B) 반전: 솟아올라야 할 곳에 파고드는 맵의 경우 사용합니다."},
    {"Multiply a loaded map's vectors: for maps saved in other units than the brush radius (1 = as stored).",
     "불러온 맵의 벡터를 곱함: 브러시 반경 이외의 단위로 저장된 맵의 경우 사용합니다(1 = 저장된 상태)."},
    {"Quads per side of a new VDM plane. 256 is a good start; divide it (Ctrl+D) for finer detail.",
     "새 VDM 평면의 한 면당 쿼드 수. 256이 좋은 시작점입니다. 더 미세한 디테일을 위해 세분화(Ctrl+D)하세요."},
    {"What Create VDM calls the new map (a map of the same name is replaced).",
     "Create VDM이 새 맵에 부여할 이름(동일한 이름의 맵은 교체됨)."},
    {"Pixels a side of the map Create VDM makes. 256 holds most shapes; 512 for fine detail (Blender suggests 512 or "
     "less).",
     "Create VDM이 만드는 맵의 한 면당 픽셀 수. 256은 대부분의 형상을 담을 수 있고, 512는 미세한 디테일에 적합합니다(Blender에서는 512 이하를 권장)."},
