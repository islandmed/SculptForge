    // --- PanelUvEditor.cpp (tools/i18n/coverage.py) ---
    {"UV Editor", "UV Editor"},
    {"Open the UV Editor: the Part's UV layout in 2D over the UDIM tiles. Select vertices, edges, faces or islands "
     "(here or on the model), move, rotate and scale them, mark seams, unwrap, pack, set texel density and lay "
     "islands into trim sheet strips. Stretch and texel density show live on the model while you edit.",
     "UV Editor 열기: UDIM 타일 위에 2D로 표시되는 파트의 UV 레이아웃입니다. 버텍스, 엣지, 페이스 또는 아일랜드를 선택(여기서 또는 모델에서)하여 이동, "
     "회전, 크기 조절하고, 심을 표시하고, 언랩, 팩, 텍셀 밀도를 설정하며 아일랜드를 트림 시트 스트립에 배치합니다. 편집하는 동안 모델에 스트레치와 텍셀 밀도가 실시간으로 "
     "표시됩니다."},
    {"Select UV vertices, edges, faces or whole islands (1-4 while the pointer is over the UV view). The selection "
     "converts when you switch.",
     "UV 버텍스, 엣지, 페이스 또는 전체 아일랜드를 선택합니다(포인터가 UV 뷰 위에 있을 때 1-4). 전환 시 선택 영역이 변환됩니다."},
    {"Unwrap", "언랩"},
    {"Unwrap with the chosen method: the selected faces (fitted where they were), or the whole Part (packed). Least "
     "Stretch keeps angles and lengths along the marked seams; Conformal keeps angles; By Face Groups cuts along the "
     "face group borders too; Planar projects each piece; Unfold flattens the current islands again in place, "
     "keeping pins; Auto Seams finds its own. Closed pieces get cut automatically. Runs in the background (Cancel "
     "under the view stops it).",
     "선택한 방법으로 언랩합니다: 선택한 페이스(원래 위치에 맞춤) 또는 전체 파트(팩됨). Least Stretch는 표시된 심을 따라 각도와 길이를 유지하고, "
     "Conformal은 각도를 유지하며, By Face Groups는 페이스 그룹 경계를 따라서도 자르고, Planar는 각 조각을 평면 투영하며, Unfold는 고정 핀을 "
     "유지하면서 현재 아일랜드를 제자리에서 다시 평평하게 펴고, Auto Seams는 자체적으로 심을 찾습니다. 닫힌 조각은 자동으로 잘립니다. 백그라운드에서 실행됩니다(뷰 "
     "아래의 취소로 중지)."},
    {"Pack", "팩"},
    {"Pack the selected islands (or all) as large as they fit into the 0-1 tile, or across the Columns x Rows grid of "
     "UDIM tiles: turned to their smallest box, scaled to one texel density, with the margin between them. "
     "Runs in the background (Cancel under the view stops it).",
     "선택한 아일랜드(또는 전체)를 0-1 타일 또는 UDIM 타일의 Columns x Rows 그리드에 맞게 가능한 한 크게 팩합니다: 가장 작은 상자에 맞게 회전되고 동일한 "
     "텍셀 밀도로 스케일되며 사이에 여백이 적용됩니다. 백그라운드에서 실행됩니다(뷰 아래의 취소로 중지)."},
    {"Packing...", "팩 중..."},
    {"Packing: %d%%", "팩 중: %d%%"},
    {"Unwrapping...", "언랩 중..."},
    {"Unwrapping: %d%%", "언랩 중: %d%%"},
    {"Stop the Unwrap or Pack that is running; the UVs stay as they are.", "실행 중인 언랩 또는 팩을 중지합니다. UV는 현재 상태로 유지됩니다."},
    {"Mark Seam", "심 표시"},
    {"Mark the selected edges (or the border of the selected faces) as seams: Unwrap cuts there.",
     "선택한 엣지(또는 선택한 페이스의 경계)를 심으로 표시합니다: 언랩 시 그 위치를 자릅니다."},
    {"Clear Seam", "심 지우기"},
    {"Clear the seams on the selected edges (or the border of the selected faces).",
     "선택한 엣지(또는 선택한 페이스의 경계)의 심을 지웁니다."},
    {"Mark every face group border as a seam.", "모든 페이스 그룹 경계를 심으로 표시합니다."},
    {"Island Borders", "아일랜드 경계"},
    {"Mark every current UV island border as a seam (keeps an imported layout's cuts for Unwrap).",
     "현재의 모든 UV 아일랜드 경계를 심으로 표시합니다(가져온 레이아웃의 절단선을 언랩용으로 유지)."},
    {"Sharp Edges", "날카로운 엣지"},
    {"Mark every edge sharper than the angle as a seam (hard-surface models).",
     "각도보다 더 날카로운 모든 엣지를 심으로 표시합니다(하드 서피스 모델)."},
    {"Clear All", "모두 지우기"},
    {"Clear every marked seam.", "표시된 모든 심을 지웁니다."},
    {"Seam Tool", "심 도구"},
    {"Draw seams on the model: drag along the edges you want cut (each stretch follows the shortest edge path); "
     "Alt+drag clears them. Seams show in red on the model while the UV Editor is open.",
     "모델에 심 그리기: 자를 엣지를 따라 드래그합니다(각 구간은 최단 엣지 경로를 따름). Alt+드래그하면 지워집니다. UV Editor가 열려 있는 동안 심이 모델에 "
     "빨간색으로 표시됩니다."},
    {"Select in 3D", "3D에서 선택"},
    {"Select on the model: click or drag over it to select faces, islands, vertices or edges (the UV Editor's mode); "
     "Alt removes. The selection shows in both views.",
     "모델에서 선택: 클릭하거나 드래그하여 페이스, 아일랜드, 버텍스 또는 엣지를 선택합니다(UV Editor 모드). Alt는 제거합니다. 선택 영역이 두 뷰에 모두 표시됩니다."},
    {"Pin", "핀 고정"},
    {"Pin the selected UVs: Unfold and Unwrap keep them where they are (P over the UV view).",
     "선택한 UV 고정: Unfold 및 언랩 시 제자리에 유지됩니다(UV 뷰 위에서 P)."},
    {"Unpin", "핀 고정 해제"},
    {"Unpin the selected UVs (Alt+P over the UV view).", "선택한 UV 고정 해제(UV 뷰 위에서 Alt+P)."},
    {"Weld", "용접"},
    {"Weld the selected vertices: where they meet across a seam they become one UV each (the seam goes). W over the "
     "UV view.",
     "선택한 버텍스 용접: 심을 가로질러 만나는 위치에서 각각 하나의 UV가 됩니다(심이 제거됨). UV 뷰 위에서 W."},
    {"Split", "분할"},
    {"Split the selection off: the selected edges, or the border of the selected faces, become seams so the faces "
     "move on their own (Y over the UV view).",
     "선택 영역 분할: 선택한 엣지 또는 선택한 페이스의 경계가 심이 되어 페이스가 독립적으로 이동합니다(UV 뷰 위에서 Y)."},
    {"Straighten", "직선화"},
    {"Line the selected vertices up on one horizontal or vertical line (an edge loop, a border).",
     "선택한 버텍스를 하나의 수평선 또는 수직선에 정렬합니다(엣지 루프, 경계)."},
    {"Flip U", "U 뒤집기"},
    {"Mirror the selected islands (or all) left to right.",
     "선택한 아일랜드(또는 전체)를 좌우로 대칭 반전합니다."},
    {"Flip V", "V 뒤집기"},
    {"Mirror the selected islands (or all) top to bottom.",
     "선택한 아일랜드(또는 전체)를 상하로 대칭 반전합니다."},
    {"Rotate 90", "90도 회전"},
    {"Turn the selection (or everything) a quarter turn counter-clockwise.",
     "선택 항목(또는 전체)을 시계 반대 방향으로 90도 회전합니다."},
    {"Set", "설정"},
    {"Scale the selected islands (or all) to the target texel density.",
     "선택한 아일랜드(또는 전체)의 크기를 목표 텍셀 밀도에 맞게 조절합니다."},
    {"Match", "일치"},
    {"Give the selected islands (or all) one texel density: their mean, so their sizes match on the surface.",
     "선택한 아일랜드(또는 전체)에 동일한 텍셀 밀도(평균값)를 부여하여 표면에서의 크기가 일치하도록 합니다."},
    {"Pick", "스포이트"},
    {"Take the target texel density from the selected islands (or the whole Part).",
     "선택한 아일랜드(또는 전체 파트)에서 목표 텍셀 밀도를 가져옵니다."},
    {"Pack at Density", "밀도에 맞춰 팩"},
    {"Pack at exactly the target texel density, using as many UDIM tiles as it takes (1001, 1002, ..., Columns wide, "
     "then the next row up): every island keeps the same texels per unit across the tiles.",
     "필요한 만큼의 UDIM 타일(1001, 1002, ..., Columns 너비, 그 다음 윗 행)을 사용하여 정확히 목표 텍셀 밀도로 팩합니다: 모든 아일랜드가 여러 "
     "타일에 걸쳐 단위당 동일한 텍셀 수를 유지합니다."},
    {"Assign to Strip", "스트립에 할당"},
    {"Lay the selected islands into the chosen trim sheet strip: turned lengthwise, scaled to the strip's height and "
     "lined up along u. The texture stays put, so the islands pick up the strip's look.",
     "선택한 아일랜드를 지정된 트림 시트 스트립에 배치합니다: 세로 방향으로 회전하고 스트립 높이에 맞춰 스케일되며 u를 따라 정렬됩니다. 텍스처는 유지되므로 아일랜드가 "
     "스트립의 모양을 따르게 됩니다."},
    {"Fit the selection (or the whole layout) in the UV view (F over it).",
     "선택 영역(또는 전체 레이아웃)을 UV 뷰에 맞춥니다(뷰 위에서 F)."},
    {"What the faces show, here and on the model: Islands (a colour each), Stretch (green: true to the surface; "
     "yellow to red: stretched or squashed; magenta: folded over), Density (texel density; blue: fewer texels than "
     "the mean, red: more) or Plain.",
     "여기와 모델에서 페이스가 표시하는 내용: Islands(각각 다른 색상), Stretch(녹색: 표면에 정확함, 노란색-빨간색: 늘어나거나 찌그러짐, 마젠타: 겹쳐 "
     "접힘), Density(텍셀 밀도, 파란색: 평균보다 적은 텍셀, 빨간색: 더 많음) 또는 Plain."},
    {"Behind the layout: nothing, a checker, or the painted texture (tile 1001).",
     "레이아웃 뒤 배경: 없음, 체크무늬 또는 페인팅된 텍스처(타일 1001)."},
    {"Colours on the model", "모델의 색상"},
    {"Show the same colours on the model (islands, stretch, density and the selection), live while you edit.",
     "편집하는 동안 동일한 색상(아일랜드, 스트레치, 밀도 및 선택 영역)을 모델에 실시간으로 표시합니다."},
    {"Checker", "체크무늬"},
    {"Checker on the model", "모델의 체크무늬"},
    {"A checker on the model's UVs (tinted per UDIM tile): squares that stay square mean no stretch.",
     "모델의 UV에 표시되는 체크무늬(UDIM 타일별로 색조 적용): 정사각형이 유지되면 왜곡이 없음을 의미합니다."},
    {"Click to select (Shift adds, Ctrl removes), drag a box; drag the box handles to move, scale (corners) or rotate "
     "(the knob). Keys over the view: 1-4 modes, A all, Alt+A none, Ctrl+I invert, G / R / S move, rotate, scale (X "
     "/ Y lock an axis, Ctrl snaps), F frame, P / Alt+P pin, W weld, Y split. Wheel zooms, right or middle drag pans.",
     "클릭하여 선택(Shift 추가, Ctrl 제거), 상자 드래그, 상자 핸들을 드래그하여 이동, 스케일(모서리) 또는 회전(노브). 뷰 위 단축키: 1-4 모드, A 전체, "
     "Alt+A 없음, Ctrl+I 반전, G / R / S 이동, 회전, 스케일(X / Y 축 잠금, Ctrl 스냅), F 프레임, P / Alt+P 핀 고정, W 용접, Y "
     "분할. 휠 줌, 우클릭 또는 가운데 드래그 팬."},
    {"Least Stretch: angles and lengths, along the marked seams (the default). Conformal (LSCM): angles only. By Face "
     "Groups: also cuts along the face group borders. Planar: each piece projected flat. Unfold Islands: the current "
     "islands flattened again where they are, keeping pins. Auto Seams: finds its own seams.",
     "Least Stretch: 표시된 심을 따르는 각도와 길이(기본값). Conformal (LSCM): 각도만. By Face Groups: 페이스 그룹 경계를 따라서도 "
     "절단. Planar: 각 조각을 평면 투영. Unfold Islands: 고정 핀을 유지하며 현재 아일랜드를 제자리에서 다시 평평하게 폄. Auto Seams: 자체적으로 "
     "심을 찾음."},
    {"Refine %.0f", "미세 조정 %.0f"},
    {"Refine", "미세 조정"},
    {"Least-stretch steps after the conformal start: more keeps lengths better (0 = conformal).",
     "conformal 시작 후 least-stretch 단계: 단계가 많을수록 길이를 더 잘 유지합니다(0 = conformal)."},
    {"%.0f deg", "%.0f deg"},
    {"Sharp angle", "날카로운 각도"},
    {"Sharp Edges marks the edges whose faces meet at more than this angle.",
     "Sharp Edges는 페이스가 이 각도 이상으로 만나는 엣지를 표시합니다."},
    {"Margin %.0f px", "여백 %.0f px"},
    {"Margin", "여백"},
    {"Texels kept free between islands (half of it at the tile borders), at the texture's size.",
     "텍스처 크기 기준, 아일랜드 사이에 유지되는 여유 텍셀 수(타일 경계에서는 그 절반)."},
    {"Columns %.0f", "열 %.0f"},
    {"Columns", "열"},
    {"UDIM tiles across (along u, 1001 onwards; ten make a full UDIM row). Packing fills Columns x Rows tiles and "
     "never goes wider, also when it packs at a fixed texel density.",
     "가로 UDIM 타일 수(u 축을 따라 1001부터 시작, 10개가 완전한 UDIM 행을 이룸). 팩은 Columns x Rows 타일을 채우며 고정 텍셀 밀도로 팩할 때도 "
     "더 넓어지지 않습니다."},
    {"UDIM rows up (along v: 1011 sits above 1001). 10 Columns x 2 Rows fills 1001-1020; more tiles, more texels per "
     "island.",
     "세로 UDIM 행 수(v 축을 따라: 1011은 1001 위에 위치). 10 Columns x 2 Rows는 1001-1020을 채웁니다. 타일이 많을수록 아일랜드당 텍셀 "
     "수가 늘어납니다."},
    {"Turn islands to their smallest box and allow quarter turns, so more fit.",
     "더 많이 배치할 수 있도록 아일랜드를 가장 작은 상자에 맞게 돌리고 90도 회전을 허용합니다."},
    {"Equal density", "동일 밀도"},
    {"Scale the islands to one texel density before packing (off: they keep their sizes relative to each other).",
     "팩하기 전에 아일랜드를 동일한 텍셀 밀도로 조절합니다(끔: 서로에 대한 상대적 크기 유지)."},
    {"The texture size densities and margins are measured at (the Part's texture's when it has one).",
     "밀도와 여백이 측정되는 텍스처 크기(파트에 텍스처가 있는 경우 파트의 텍스처 기준)."},
    {"Target density", "목표 밀도"},
    {"Texels per unit of surface length that Set and Pack at Density give the islands.",
     "Set 및 Pack at Density가 아일랜드에 적용하는 표면 단위 길이당 텍셀 수입니다."},
    {"Strips", "스트립"},
    {"The sheet's horizontal strips: a count (4 equal strips), heights from the top (0.5,0.25,0.25), or v ranges "
     "(0-0.5;0.5-1). They show over tile 1001.",
     "시트의 수평 스트립: 개수(동일한 4개 스트립), 상단 기준 높이(0.5,0.25,0.25) 또는 v 범위(0-0.5;0.5-1). 타일 1001 위에 표시됩니다."},
    {"Fit width", "너비 맞춤"},
    {"Squeeze or stretch the row to fill u 0-1 exactly; off keeps the islands' proportions (trims repeat in u).",
     "행을 압축하거나 늘려 u 0-1을 정확하게 채웁니다. 끔 상태에서는 아일랜드의 비율을 유지합니다(트림이 u 방향으로 반복됨)."},
    {"Checker %.0f per tile", "타일당 체크무늬 %.0f"},
    {"Paint stays on the model", "페인트 모델 유지"},
    {"When the Part has a painted texture, every UV edit moves the paint with it (re-projected onto the new layout in "
     "the same undo step), so the model looks the same. Off: the texture stays put and the model shows the UVs' new "
     "place on it (what trim sheets want).",
     "파트에 페인팅된 텍스처가 있는 경우, 모든 UV 편집 시 페인트가 함께 이동하여(동일한 실행 취소 단계에서 새 레이아웃에 재투영됨) 모델이 동일하게 보입니다. 끔: "
     "텍스처가 고정되고 모델에 UV의 새 위치가 표시됩니다(트림 시트에 필요한 방식)."},
