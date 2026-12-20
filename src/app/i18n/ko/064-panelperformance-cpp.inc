    // --- PanelPerformance.cpp (tools/i18n/coverage.py) ---
    {"While you rotate, pan or zoom a big scene (over the hardware profile's motion proxy threshold, which the frame "
     "governor adjusts; 10 million triangles without a profile), draw a lighter version without antialiasing, so the "
     "view keeps up; it is full detail again as soon as the view stops.",
     "대규모 씬(하드웨어 프로필의 모션 프록시 임계값 초과, 프레임 거버너가 조절, 프로필 없는 경우 1000만 개 삼각형)을 회전, 팬 또는 줌하는 동안 안티에일리어싱 없이 "
     "더 가벼운 버전을 그려 뷰가 원활하게 따라오도록 합니다. 뷰 조작이 멈추면 즉시 전체 디테일로 복원됩니다."},
    {"Run brushes, normal and BVH updates and project saving on every core. Turn it off only to compare speeds or "
     "rule it out when troubleshooting: the results are the same either way.",
     "모든 코어에서 브러시, 노멀 및 BVH 업데이트, 프로젝트 저장을 실행합니다. 속도를 비교하거나 문제를 해결할 때 원인에서 배제하기 위한 경우에만 끄세요. 결과는 어느 "
     "쪽이든 동일합니다."},
    {"Sculpt strokes work out the brush on their own thread while the view keeps drawing at full speed, and show the "
     "dabs still being worked out as a preview on the surface, with the cursor and the stroke's head drawn where the "
     "pen is about to be. On a heavy mesh the surface moves under the pen at once and lifting the pen is instant. "
     "The finished sculpt is exactly the same either way.",
     "뷰가 최고 속도로 계속 그려지는 동안 스컬프트 스트로크는 별도의 스레드에서 브러시를 계산하며, 계산 중인 댑을 표면에 미리보기로 표시하고 펜이 향할 위치에 커서와 스트로크 "
     "헤드를 그립니다. 무거운 메시에서도 펜 아래의 표면이 즉시 움직이며 펜을 떼는 동작도 지연이 없습니다. 완성된 스컬프트 결과는 어느 쪽이든 완전히 동일합니다."},
    {"Experimental. The Move brush's drag is drawn by the graphics card from where the surface started, so it follows "
     "the pen at the view's frame rate whatever the mesh size; the move itself is applied once, exactly, when you "
     "lift the pen. Big drags on meshes of a million vertices or more always move this way; this turns it on for every mesh and size. Not "
     "with masks, hidden parts, sculpt layers, micro levels, Connected Only or View falloff (Move works as before "
     "there).",
     "실험적 기능. Move 브러시의 드래그가 표면이 시작된 위치부터 그래픽 카드에 의해 그려지므로, 메시 크기에 상관없이 뷰의 프레임 레이트로 펜을 따라갑니다. 이동 자체는 "
     "펜을 뗄 때 정확하게 한 번 적용됩니다. 100만 개 이상의 버텍스를 가진 메시에서 큰 드래그는 항상 이런 방식으로 이동하며, 이 옵션은 모든 메시와 크기에 적용합니다. "
     "마스크, 숨겨진 파트, 스컬프트 레이어, 마이크로 레벨, Connected Only 또는 View falloff가 있는 경우에는 적용되지 않습니다(해당 경우에는 이전처럼 "
     "작동함)."},
    {"Experimental. On meshes of 2 million vertices or more, big brushes are worked out on their own thread; with "
     "this on, the dabs still being worked out are shown as a preview on the surface (as Predictive Strokes does), "
     "so the stroke stays under the pen. The finished sculpt is exactly the same either way.",
     "실험적 기능. 200만 개 이상의 버텍스를 가진 메시에서 대형 브러시는 별도의 스레드에서 계산됩니다. 이 기능을 켜면 계산 중인 댑이 표면에 미리보기로 "
     "표시되어(Predictive Strokes처럼) 스트로크가 펜 아래에 유지됩니다. 완성된 스컬프트 결과는 어느 쪽이든 완전히 동일합니다."},
    {"Experimental. While you sculpt, the changed part of the mesh goes to the graphics card through memory both can "
     "see, and the card copies it into place itself, instead of the driver copying it during the frame. The sculpt "
     "and the view are exactly the same either way; needs a driver with buffer storage (OpenGL 4.4).",
     "실험적 기능. 스컬프팅하는 동안 메시의 변경된 부분이 양쪽 모두 접근 가능한 메모리를 통해 그래픽 카드로 전달되며, 드라이버가 프레임 중에 복사하는 대신 그래픽 카드가 "
     "직접 제자리에 복사합니다. 스컬프트와 뷰는 어느 쪽이든 완전히 동일합니다. 버퍼 스토리지를 지원하는 드라이버(OpenGL 4.4)가 필요합니다."},
    {"With Predictive Strokes: while you sculpt, the brush only moves the surface and shades the moved part from its "
     "facets; the smooth shading, the cavities and the rest are worked out once when you lift the pen. Lighter on "
     "laptops and on battery: the hardware profile turns it on there by itself (its Draft brushes setting); this "
     "turns it on everywhere. Brushes that follow the surface's direction (Inflate, the plane brushes) use its "
     "direction from the stroke's start, so the result can differ slightly from a full stroke.",
     "Predictive Strokes 사용 시: 스컬프팅하는 동안 브러시는 표면만 이동시키고 면을 기준으로 이동된 부분에 음영을 적용합니다. 스무스 셰이딩, 캐비티 등은 펜을 "
     "뗄 때 한 번에 계산됩니다. 노트북이나 배터리 사용 시 부담이 적습니다. 하드웨어 프로필이 자동으로 켜며(Draft brushes 설정), 이 옵션은 어디서나 켜도록 "
     "합니다. 표면 방향을 따르는 브러시(Inflate, 평면 브러시 등)는 스트로크 시작 시점의 표면 방향을 사용하므로 전체 스트로크와 결과가 약간 다를 수 있습니다."},
    {"Fast Big Brushes (Experimental)", "Fast Big Brushes(실험적 기능)"},
    {"Experimental. Big brushes on dense meshes: a dab that reaches more than 150,000 vertices finds its plane from a "
     "sample of them and turns the shading along with the move it makes, and the dabs waiting for a frame are placed "
     "together in one pass. Every vertex still moves by the brush itself; the exact shading follows behind the brush "
     "and when you lift the pen. Small brushes, Smooth, Layer, Inflate, Nudge, Clay Block, alphas and masked areas "
     "are placed dab by dab as before. Try it on a heavy mesh and tell us how it feels.",
     "실험적 기능. 고밀도 메시에서의 대형 브러시: 15만 개 이상의 버텍스에 도달하는 댑은 샘플에서 평면을 찾아 이동에 맞춰 음영을 회전하며, 프레임을 기다리는 댑은 한 번의 "
     "패스로 함께 배치됩니다. 모든 버텍스는 여전히 브러시 자체에 의해 이동합니다. 정확한 음영 처리는 브러시 뒤를 따라오며 펜을 뗄 때 완료됩니다. 작은 브러시, "
     "Smooth, Layer, Inflate, Nudge, Clay Block, Alpha 및 마스크된 영역은 이전처럼 댑 단위로 배치됩니다. 무거운 메시에서 사용해 보고 "
     "피드백을 알려주세요."},
    {"Samples per pixel in the 3D view: more smooths edges, fewer is faster on huge meshes.",
     "3D 뷰의 픽셀당 샘플 수: 값이 클수록 가장자리가 부드러워지고, 작을수록 거대한 메시에서 속도가 빨라집니다."},
    {"Draw the 3D view at a share of the window's resolution and scale it up: 75% draws about half the pixels, 50% a "
     "quarter. For slow or integrated GPUs and big screens; Save Render stays sharp (#80).",
     "3D 뷰를 창 해상도의 일정 비율로 렌더링한 후 업스케일합니다: 75%는 약 절반의 픽셀을, 50%는 1/4을 렌더링합니다. 속도가 느리거나 내장된 GPU 및 대형 "
     "화면용입니다. Save Render는 선명하게 유지됩니다(#80)."},
    {"What the last brush stroke cost, per dab (one step of the brush, all symmetry sides): finding and moving the "
     "vertices, updating their normals and the BVH (the picking structure), and sending the change to the GPU (per "
     "frame). Under 16 ms keeps up with a 60 Hz display.",
     "마지막 브러시 스트로크의 댑당 비용(브러시 한 스텝, 모든 대칭 측면): 버텍스를 찾고 이동하기, 노멀 및 BVH(피킹 구조) 업데이트하기, GPU로 변경 사항 "
     "전송하기(프레임당). 16 ms 미만이면 60 Hz 디스플레이를 원활하게 따라갑니다."},
    {"What the scene holds: the meshes with their topology, the BVHs, the subdivision levels kept for stepping "
     "between them, the undo history (Edit keeps as much as free memory allows, dropping the oldest steps), painted textures with their "
     "layers and material channels (only painted 64x64 tiles of a channel use memory), and the GPU buffers of the "
     "visible Parts.",
     "씬에 포함된 데이터: 토폴로지가 포함된 메시, BVH, 레벨 간 전환을 위해 유지되는 세분화 레벨, 실행 취소 기록(여유 메모리가 허용하는 만큼 Edit가 유지하며 가장 "
     "오래된 단계를 삭제함), 레이어와 머티리얼 채널이 있는 페인팅된 텍스처(채널 중 페인팅된 64x64 타일만 메모리 사용), 보이는 파트의 GPU 버퍼."},
