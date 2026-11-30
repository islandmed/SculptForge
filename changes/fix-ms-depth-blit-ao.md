---
changed: UI test harness (src/app/UiTestRender.cpp, tests/render_matrix): a render matrix cell turns the view's ambient occlusion and shadows on at 4x multisample and measures how many pixels they darken (a driver whose multisample depth reads empty would darken none).
---
Test-only; measured OK on Mesa (laptop M1, PC D3D12, CI llvmpipe).
