    // --- PanelTexture.cpp (tools/i18n/coverage.py) ---
    {"Paint into the vertices (vertex paint): the colour resolution is the mesh's. Shown when the Part has a texture "
     "(Tool > Texture Image).",
     "버텍스에 페인팅(버텍스 페인트): 색상 해상도는 메시의 해상도를 따릅니다. 파트에 텍스처가 있을 때 표시됩니다 (도구 > Texture Image)."},
    {"Paint into the Part's texture: the colour resolution comes from the texture, not the mesh. The Paint brush, Rgb "
     "sculpting, fills and Paint Layers all work on it.",
     "파트의 텍스처에 페인팅: 색상 해상도는 메시가 아닌 텍스처에서 가져옵니다. Paint 브러시, Rgb 스컬프팅, 채우기 및 Paint Layers가 모두 작동합니다."},
    {"Start texture painting: give the Part a texture (the size chosen in Tool > Texture Image, 2K by default) so paint "
     "goes into texels instead of vertices, and the detail comes from the texture, not the mesh. Without UVs, Auto "
     "UV unwraps the model first (in the background, with its progress in the status bar).",
     "텍스처 페인팅 시작: 파트에 텍스처(도구 > Texture Image에서 선택한 크기, 기본값 2K)를 부여하여 버텍스 대신 텍셀에 페인팅되도록 하며, 디테일은 메시가 "
     "아닌 텍스처에서 나옵니다. UV가 없으면 Auto UV가 모델을 먼저 언랩합니다(백그라운드에서 실행되며 상태 표시줄에 진행률 표시)."},
    {"Show the painted texture on the model (multiplied over the material, like vertex paint).",
     "페인팅된 텍스처를 모델에 표시합니다(버텍스 페인트처럼 머티리얼 위에 곱해짐)."},
    {"Unwrap the Part automatically: cut it into UV islands and pack them, so any sculpt can carry a texture. "
     "Replaces existing UVs (undoable). Runs in the background; big meshes can take a minute or more.",
     "파트를 자동으로 언랩합니다: UV 아일랜드로 자르고 팩하여 모든 스컬프트가 텍스처를 가질 수 있도록 합니다. 기존 UV를 대체합니다(실행 취소 가능). 백그라운드에서 "
     "실행되며 큰 메시는 1분 이상 걸릴 수 있습니다."},
    {"Give the Part a texture of the chosen size to paint into (white). Needs UVs: Auto UV makes them. Replaces an "
     "existing texture (undoable).",
     "파트에 페인팅할 선택된 크기의 텍스처를 부여합니다(흰색). UV 필요: Auto UV가 생성합니다. 기존 텍스처를 대체합니다(실행 취소 가능)."},
    {"Show the texture with the UV layout drawn over it, below these buttons.",
     "이 버튼들 아래에 UV 레이아웃이 겹쳐 그려진 텍스처를 표시합니다."},
    {"Bake the vertex paint (all paint layers) into the active texture layer. Makes a 2K texture if there is none.",
     "버텍스 페인트(모든 페인트 레이어)를 활성 텍스처 레이어로 베이크합니다. 텍스처가 없으면 2K 텍스처를 만듭니다."},
    {"Copy the texture into the vertex paint of every vertex (detail finer than the mesh is lost).",
     "텍스처를 모든 버텍스의 버텍스 페인트로 복사합니다(메시보다 미세한 디테일은 손실됨)."},
    {"Save the texture (every visible layer composited) as a PNG image.",
     "텍스처(표시되는 모든 레이어가 합성됨)를 PNG 이미지로 저장합니다."},
    {"Load an image as the Part's texture (replacing its layers; undoable).",
     "이미지를 파트의 텍스처로 불러옵니다(레이어를 대체함, 실행 취소 가능)."},
    {"Remove the Part's texture (undoable). Painting goes back to the vertices.",
     "파트의 텍스처를 제거합니다(실행 취소 가능). 페인팅이 버텍스로 되돌아갑니다."},
    {"Voxel Remesh and Quad Remesh keep a painted texture: the new mesh gets Auto UVs and the texture (every layer) "
     "is projected onto it from the old surface, in the same undo step. Off: the texture is dropped. Merging Parts "
     "keeps textures too. Shown under Remesh and Quad Remesh when the Part has a texture.",
     "Voxel Remesh 및 Quad Remesh가 페인팅된 텍스처를 유지합니다: 새 메시는 Auto UV를 얻고 이전 표면의 텍스처(모든 레이어)가 동일한 실행 취소 "
     "단계에서 투영됩니다. 끔: 텍스처가 삭제됩니다. 파트를 병합할 때도 텍스처가 유지됩니다. 파트에 텍스처가 있을 때 Remesh 및 Quad Remesh 아래에 표시됩니다."},
    {"Keep the painted texture: the new mesh gets Auto UVs and the texture (every layer) is projected onto it from "
     "the old surface, in the same undo step (it adds the Auto UV time). Off: the texture is dropped. Scripts: "
     "keep_texture=false.",
     "페인팅된 텍스처 유지: 새 메시는 Auto UV를 얻고 이전 표면의 텍스처(모든 레이어)가 동일한 실행 취소 단계에서 투영됩니다(Auto UV 시간 추가). 끔: 텍스처가 "
     "삭제됩니다. 스크립트: keep_texture=false."},
    {"Unwrapping the Part in the background; you can keep working.",
     "백그라운드에서 파트를 언랩하는 중입니다. 계속 작업할 수 있습니다."},
    {"Size of a new texture: 1K, 2K (the default), 4K or 8K texels square. Bigger holds finer paint and uses more "
     "memory (8K: 256 MB per layer).",
     "새 텍스처의 크기: 1K, 2K(기본값), 4K 또는 8K 정사각 텍셀. 클수록 더 미세한 페인팅이 가능하며 메모리를 더 많이 사용합니다(8K: 레이어당 256 MB)."},
    {"The texture with the Part's UV layout over it (island borders on big meshes). Paint on the model; the texture "
     "fills in here.",
     "파트의 UV 레이아웃이 겹쳐진 텍스처(큰 메시의 경우 아일랜드 경계). 모델에 페인팅하면 텍스처가 여기에 채워집니다."},
