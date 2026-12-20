    // --- PanelPerformance.cpp (tools/i18n/coverage.py) ---
    {"While you rotate, pan or zoom a big scene (over the hardware profile's motion proxy threshold, which the frame "
     "governor adjusts; 10 million triangles without a profile), draw a lighter version without antialiasing, so the "
     "view keeps up; it is full detail again as soon as the view stops.",
     "旋转、平移或缩放大型场景时（超过硬件配置文件的运动代理阈值，由帧调节器调整；没有配置文件时为 1000 万个三角面），"
     "绘制不含抗锯齿的较轻版本，让视图保持流畅；视图一停止就恢复完整细节。"},
    {"Run brushes, normal and BVH updates and project saving on every core. Turn it off only to compare speeds or "
     "rule it out when troubleshooting: the results are the same either way.",
     "在所有核心上运行笔刷、法线与 BVH 更新及项目保存。只在比较速度或排除问题时关闭：两种方式结果都相同。"},
    {"Sculpt strokes work out the brush on their own thread while the view keeps drawing at full speed, and show the "
     "dabs still being worked out as a preview on the surface, with the cursor and the stroke's head drawn where the "
     "pen is about to be. On a heavy mesh the surface moves under the pen at once and lifting the pen is instant. "
     "The finished sculpt is exactly the same either way.",
     "雕刻笔触在独立线程上计算笔刷，视图则持续全速绘制，并将仍在计算中的笔触以预览方式显示在表面上，光标与笔触前端"
     "会画在笔即将到达的位置。在大型网格上，表面会立即在笔下移动，抬笔也是实时的。两种方式最终的雕刻结果完全相同。"},
    {"Live Move (Experimental)", "实时移动（实验性）"},
    {"Experimental. The Move brush's drag is drawn by the graphics card from where the surface started, so it follows "
     "the pen at the view's frame rate whatever the mesh size; the move itself is applied once, exactly, when you "
     "lift the pen. Big drags on meshes of a million vertices or more always move this way; this turns it on for every mesh and size. Not "
     "with masks, hidden parts, sculpt layers, micro levels, Connected Only or View falloff (Move works as before "
     "there).",
     "实验性功能。Move 笔刷的拖动由显卡从表面起始状态绘制，因此无论网格多大，都能以视图的帧率跟上笔；实际移动会在抬"
     "笔时精确应用一次。一百万个顶点以上的网格上，大幅拖动始终以此方式移动；开启此选项则用于所有网格和大小。不适用于遮罩、隐藏部分、雕刻图层、微细分层级、仅限相连或视图衰减（这些情况下 Move 与以往相"
     "同）。"},
    {"Background Preview (Experimental)", "背景预览（实验性）"},
    {"Experimental. On meshes of 2 million vertices or more, big brushes are worked out on their own thread; with "
     "this on, the dabs still being worked out are shown as a preview on the surface (as Predictive Strokes does), "
     "so the stroke stays under the pen. The finished sculpt is exactly the same either way.",
     "实验性功能。在 200 万个顶点以上的网格上，大笔刷会在独立线程上计算；打开此选项时，仍在计算中的笔触会以预览方式"
     "显示在表面上（如同预测笔触），让笔触保持在笔下。两种方式最终的雕刻结果完全相同。"},
    {"Fast Upload (Experimental)", "快速上传（实验性）"},
    {"Experimental. While you sculpt, the changed part of the mesh goes to the graphics card through memory both can "
     "see, and the card copies it into place itself, instead of the driver copying it during the frame. The sculpt "
     "and the view are exactly the same either way; needs a driver with buffer storage (OpenGL 4.4).",
     "实验性功能。雕刻时，网格中更改的部分会通过双方都能访问的内存传到显卡，由显卡自行复制到位，而不是在帧中由驱"
     "动程序复制。两种方式的雕刻与视图完全相同；需要支持 buffer storage 的驱动程序 (OpenGL 4.4)。"},
    {"With Predictive Strokes: while you sculpt, the brush only moves the surface and shades the moved part from its "
     "facets; the smooth shading, the cavities and the rest are worked out once when you lift the pen. Lighter on "
     "laptops and on battery: the hardware profile turns it on there by itself (its Draft brushes setting); this "
     "turns it on everywhere. Brushes that follow the surface's direction (Inflate, the plane brushes) use its "
     "direction from the stroke's start, so the result can differ slightly from a full stroke.",
     "搭配预测笔触：雕刻时笔刷只移动表面，并以其面片为移动部分着色；平滑着色、凹陷等其余部分会在抬笔时计算一次。在笔"
     "电与使用电池时较省资源：硬件配置文件会在这些情况自动打开（其草稿笔刷设置）；此选项则在所有情况打开。跟随表面方"
     "向的笔刷（Inflate、平面类笔刷）使用笔触起点的方向，因此结果可能与完整笔触略有不同。"},
    {"Fast Big Brushes (Experimental)", "快速大笔刷（实验性）"},
    {"Experimental. Big brushes on dense meshes: a dab that reaches more than 150,000 vertices finds its plane from a "
     "sample of them and turns the shading along with the move it makes, and the dabs waiting for a frame are placed "
     "together in one pass. Every vertex still moves by the brush itself; the exact shading follows behind the brush "
     "and when you lift the pen. Small brushes, Smooth, Layer, Inflate, Nudge, Clay Block, alphas and masked areas "
     "are placed dab by dab as before. Try it on a heavy mesh and tell us how it feels.",
     "实验性功能。高密度网格上的大笔刷：影响超过 150,000 个顶点的笔触会从采样的顶点求出平面，并随其移动一并旋转着色，"
     "等待帧的笔触会在一次处理中一起放置。每个顶点仍由笔刷本身移动；精确着色会在笔刷之后及抬笔时跟上。小笔刷、S"
     "mooth、Layer、Inflate、Nudge、Clay Block、Alpha 与遮罩区域仍与以往一样逐笔放置。请在大型网格上试试，并告诉我们感"
     "觉如何。"},
    {"Samples per pixel in the 3D view: more smooths edges, fewer is faster on huge meshes.",
     "3D 视图中每个像素的采样数：较多边缘较平滑，较少在超大网格上较快。"},
    {"Draw the 3D view at a share of the window's resolution and scale it up: 75% draws about half the pixels, 50% a "
     "quarter. For slow or integrated GPUs and big screens; Save Render stays sharp (#80).",
     "以窗口分辨率的一部分绘制 3D 视图再放大：75% 约绘制一半的像素，50% 约四分之一。适用于较慢或内置的 GPU 与大屏幕；"
     "“保存渲染”仍保持清晰 (#80)。"},
    {"What the last brush stroke cost, per dab (one step of the brush, all symmetry sides): finding and moving the "
     "vertices, updating their normals and the BVH (the picking structure), and sending the change to the GPU (per "
     "frame). Under 16 ms keeps up with a 60 Hz display.",
     "上一笔触每个笔触（笔刷的一步，含所有对称侧）的耗时：查找并移动顶点、更新其法线与 BVH（选择结构），以及将更改"
     "发送到 GPU（每帧）。低于 16 ms 即可跟上 60 Hz 显示器。"},
    {"What the scene holds: the meshes with their topology, the BVHs, the subdivision levels kept for stepping "
     "between them, the undo history (Edit keeps as much as free memory allows, dropping the oldest steps), painted textures with their "
     "layers and material channels (only painted 64x64 tiles of a channel use memory), and the GPU buffers of the "
     "visible Parts.",
     "场景包含的内容：网格与其拓扑、BVH、为了切换而保留的细分层级、撤销历史（编辑按可用内存保留，会丢弃最旧的步骤）"
     "、含图层与材质通道的绘制贴图（通道中只有绘制过的 64x64 图块会占用内存），以及可见部件的 GPU 缓冲区。"},
