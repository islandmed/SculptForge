    // --- Palettes.cpp (tools/i18n/coverage.py) ---
    {"Brushes subtract instead of add. Holding Alt flips it for one stroke.",
     "笔刷改为减去而非增加。按住 Alt 可在单一笔触中反转。"},
    {"Accumulate", "累积"},
    {"This brush's own switch. Off: within one stroke a point moves at most as far as a single dab moves it, so a crossing or a second pass over the same spot leaves what one dab would, and a single pass is shallower too (its own dabs overlap): raise Intensity to make up for it. On (the default): strokes pile up as before. Only for the brushes that build on the surface.",
     "此笔刷自带的开关。关闭：在单次笔画内，点的移动距离最多不超过单个笔印所移动的距离，因此在同一位置交叉或重复划过只会保留单个笔印的效果，且单次划过也更浅（其自身的笔印相互重叠）：调高强度以进行弥补。开启（默认值）：笔画像以前一样叠加。仅适用于在表面构建体积的笔刷。"},
    {"Connected only", "仅限相连"},
    {"Lock plane", "锁定平面"},
    {"Crisp edge", "锐利边缘"},
    {"Stop at mesh depth", "在网格深度停止"},
    {"A pinching cut stops deepening and tightening once the mesh can't hold its groove (about a brush radius deep): repeated passes no longer saw the walls into teeth. Untick it, or turn on Dynamic, to cut on.", "收缩刻划在网格撑不住沟槽时（约一个笔刷半径深）就停止加深与收紧：重复描绘不再把沟壁锯成锯齿。取消勾选，或开启 Dynamic，即可继续刻深。"},
    {"Keep the plane the stroke starts on for the whole stroke.", "整个笔触都保持笔触起点的平面。"},
    {"A hard, clean tip edge and a full plane pull, for hard-surface planes.", "硬而干净的笔尖边缘并完全压平，用于硬表面平面。"},
    {"View falloff", "视图衰减"},
    {"Visible surface only", "仅可见表面"},
    {"A brush moves only the surface you can see: what the model covers along the view (the inside of an eye, the mouth behind the lips, the far wall of a deep fold) stays as it is. Off (the default): brushes reach everything inside the brush. Saved with the preferences, the project and brush files.",
     "笔刷只移动你能看到的表面:视图中被模型遮挡的部分(眼睛内侧、嘴唇后面的口腔、深褶皱的远侧壁)保持不变。关闭(默认)时,笔刷会触及笔刷范围内的一切。随偏好设置、项目和笔刷文件一起保存。"},
    {"Contact facing", "接触面朝向"},
    {"Facing angle %.0f", "朝向角度 %.0f"},
    {"The surface under the cursor decides what moves: the falloff is measured along the surface, so the far wall of a narrow slot or the other side of a fold stays as it is while the rim under the cursor follows. Facing angle (180 at first) also fades surface turned away from it: full strength up to half of it, none past it. Smooth forms move as without it. Move and Grab still reach everything. Saved with the preferences and the project.",
     "光标下的表面决定移动的部分：衰减沿着表面测量，因此细槽的对面墙壁或折痕的另一侧保持不动，而光标下的边缘跟着移动。朝向角度（默认 180）也会降低朝向其他方向的表面：角度一半以内为全强度，超过则无作用。平滑的形体移动方式与未开启时相同。移动与抓取仍可触及所有部分。随偏好设置与项目一并保存。"},
    {"The Smooth brush (and Shift) removes bumps without shrinking the form, instead of the plain smooth that also "
     "flattens it. Either way, let go of Shift while still pressing a Shift-smooth stroke to switch to the other "
     "smooth for the rest of the stroke.",
     "Smooth 笔刷（与 Shift）会去除凹凸而不使形体缩小，而非同时压平形体的普通平滑。无论哪种，在 Shift 平滑笔触进行中"
     "放开 Shift，笔触剩余部分就会切换为另一种平滑。"},
    {"The Smooth brush (and Shift) straightens the borders between face groups and leaves everything else alone: a "
     "jagged clothing edge, a cuff or a panel line becomes a clean line along the surface. Corners where three "
     "groups meet stay where they are.",
     "Smooth 笔刷（与 Shift）会拉直面组之间的边界，其余部分不变：锯齿状的衣物边缘、袖口或面板线会变成沿表面的干净"
     "线条。三个组交会的角落保持原位。"},
    {"Brush radius in screen pixels (0.5 to 800), and in mm on the surface under the cursor. [ and ] change it by "
     "10%, Shift+[ and Shift+] by 1 px; Ctrl+Shift+right-drag scrubs it finely.",
     "以屏幕像素表示的笔刷半径（0.5 到 800），以及光标下表面上的 mm。[ 与 ] 每次调整 10%，Shift+[ 与 Shift+] 每次 1 "
     "px；Ctrl+Shift+右键拖动可细微调整。"},
    {"The brush falloff: below 0 a broad, hard tip, above 0 a soft point. The brush cursor's inner ring shows where "
     "the brush works at half strength.",
     "笔刷衰减：低于 0 为宽而硬的笔尖，高于 0 为柔和的尖端。笔刷光标的内环显示笔刷以一半强度作用的位置。"},
    {"Off (the default): the triangle size follows the brush size on screen, as in Dynamic Topology. On: one size for "
     "the whole mesh, set by Detail. A preference (saved automatically).",
     "关闭（默认）：三角面大小跟随屏幕上的笔刷大小，如同动态拓扑。开启：整个网格使用单一大小，由“细节”设置。这是偏"
     "好设置（自动保存）。"},
    {"Smooth remesh", "平滑时重新网格化"},
    {"How much Smooth (Shift) changes the topology while Dynamic is on. 100 (the default): it also simplifies, "
     "merging triangles toward twice the size. Lower: it remeshes less. 0: Smooth only smooths and the triangles "
     "stay as they are. A preference (saved automatically).",
     "打开“动态”时，Smooth (Shift) 改变拓扑的程度。100（默认）：也会简化，将三角面合并至约两倍大小。较低：重新网格"
     "化较少。0：Smooth 只平滑，三角面保持不变。这是偏好设置（自动保存）。"},
    {"The viewport's lens, as on a full-frame camera: short (15-35 mm) exaggerates perspective, long (85-300 mm) "
     "flattens it, which helps judge proportions. Saved with the project; Ctrl+click to type.",
     "视口的镜头，如同全片幅相机：短焦 (15-35 mm) 会夸大透视，长焦 (85-300 mm) 则压平透视，有助于判断比例。随项目保"
     "存；按住 Ctrl 并单击即可输入。"},
    {"Show the X / Y / Z directions in the corner of the canvas.", "在画布角落显示 X／Y／Z 方向。"},
    {"View Figure", "视图人偶"},
    {"Show a small shaded head in the corner of the canvas that turns with the view. Click it to look from the "
     "nearest side (front, back, left, right, top or bottom).",
     "在画布角落显示随视图转动的小型着色头部。单击即可从最近的一侧观看（正面、背面、左、右、上或下）。"},
    // Split view (SplitView.cpp)
    {"Split view", "分割视图"},
    {"Beside", "并排"},
    {"Below", "上下"},
    {"Swap views", "交换视图"},
    {"Single view", "单一视图"},
    {"Upper view", "上方视图"},
    {"Lower view", "下方视图"},
    {"One view, the whole canvas.", "一个视图，占满整个画布。"},
    {"Two views side by side: left and right.", "两个视图左右并排。"},
    {"Two views one above the other.", "两个视图上下排列。"},
    {"The two views trade places.", "两个视图互换位置。"},
    {"This view's direction: Free turns like any view; Front, Right and Top hold that side (orthographic), pan and zoom still work. The view under the pointer is the one you sculpt and turn in.", "此视图的方向：“自由”可像任何视图一样转动；“正面”、“右侧”、“顶部”固定该面（正交），仍可平移与缩放。光标所在的视图就是你雕刻与转动的视图。"},
    {"A second live view of the scene beside this one (View > Split view: beside or below, and each view's direction). The view under the pointer is the one you sculpt and turn in; the other follows every stroke. Again: one view.", "在此视图旁再显示一个场景的实时视图（视图 > 分割视图：并排或上下，以及每个视图的方向）。光标所在的视图就是你雕刻与转动的视图；另一个视图会跟随每一笔。再按一次：回到单一视图。"},
    {"Gizmo size", "操纵器大小"},
    {"AI features are off (Preferences > AI): Relief, Inflate and Stamp work offline.",
     "AI 功能已关闭（偏好设置 > AI）：浮雕、膨胀与压印可脱机使用。"},
    {"A sketch, concept, logo, photo or height map (or drop one on the window).",
     "草图、概念图、标志、照片或高度图（或拖放到窗口中）。"},
    {"Light areas rise: logos, coins, emblems, height maps.", "亮部会隆起：标志、硬币、徽章、高度图。"},
    {"Inflates the outline into a rounded blockout.", "将轮廓膨胀成圆润的粗模。"},
    {"Projects the image onto the model from this view as surface detail.",
     "从此视角将图像投影到模型上，成为表面细节。"},
    {"Integrations", "集成"},
    {"Support", "支持"},
    {"X-Ray", "X 光"},
    {"See-through %.0f%%", "透视 %.0f%%"},
    {"See-through", "透视"},
    {"How much X-Ray lets through, 0 (solid) to 100 (a faint ghost); 70 is the usual X-Ray look. Only changes the view, never the Part or an export, and sculpting works on the visible front surface as always. Saved with the project; Ctrl+click to type.",
     "X 光透视的程度:0(实体)到 100(淡淡的虚影);70 为常见的 X 光效果。只改变视图,不影响部件或导出,雕刻仍作用于可见的正面。随项目保存;Ctrl+点击可输入数值。"},
    {"View resolution", "视图分辨率"},
    {"Decimate leaves masked vertices where they are, so masked areas keep their triangles exactly; the rest is "
     "decimated around them.",
     "减面会让遮罩顶点维持原位，因此遮罩区域完整保留其三角面；其余部分则在其周围减面。"},
    {"Remeshing in the background (with a painted texture: Auto UV of the new surface, then the texture projected "
     "onto it). The result replaces the Part when it's done.",
     "正在后台重新网格化（有绘制贴图时：先为新表面自动 UV，再将贴图投影上去）。完成后结果会替换部件。"},
    {"Tool > Remesh", "工具 > 重新网格化"},
    {"Cut", "切割"},
    {"Selection Sets", "选择集"},
    {"Floor grid", "地面网格"},
    {"A faint grid on the floor the model stands on (its lowest point, Y up), fading into the distance: a "
     "reference for perspective and lining up Parts; the red and blue lines are the X and Z axes. It moves when "
     "a stroke or a move ends (Floor grid at Y=0 keeps it still). Off by default; saved automatically.",
     "模型所站立地面上的淡淡网格（位于模型最低点，Y 轴向上），向远处渐隐：用作透视和对齐部件的参考；红线和蓝线是 X 轴和 "
     "Z 轴。笔触或移动结束时更新位置（“Y=0 处的地面网格”可使其保持静止）。默认关闭；自动保存。"},
    {"Show symmetry line", "显示对称线"},
    {"Draw the line where each Symmetry plane (X, Y or Z; with Local, the Part's own) cuts the active Part, so you see where strokes mirror. Seen from the side a plane is a line. Off by default; saved automatically.",
     "在每个对称平面（X、Y 或 Z；启用区域时为部件自己的平面）切过当前部件之处画出线条，让你看到笔触在哪里镜像。从侧面看，平面就是一条线。默认关闭；自动保存。"},
    {"Floor grid at Y=0", "Y=0 处的地面网格"},
    {"Keep the floor grid at world height zero (Y=0) instead of under the lowest point of the visible Parts: a "
     "fixed reference while you move Parts up and down or work on a base. Off by default (the grid follows the "
     "model); saved automatically.",
     "将地面网格保持在世界坐标高度零（Y=0），而非可见部件的最低点下方：上下移动部件或制作模型底部时的固定参考。默认关闭（网格跟随模型）；自动保存。"},
    {"Centre view on the pointer", "将视图居中于光标"},
    {"Slide the view so the point under the pointer is in the middle, keeping the zoom and the angle; the view then "
     "turns about that point. Alt+middle click on the canvas does it in every key style (a drag still pans); this "
     "action does the same at the pointer when you press its key (no key by default: bind one in Preferences > Hotkeys).",
     "平移视图，使光标下方的点位于中心，同时保持缩放和角度；之后视图会围绕该点旋转。在画布上 Alt+中键单击可在所有按键风格下生效（拖动仍为平移）；按下此操作的按键时，会在光标处执行相同操作（默认无按键：请在偏好设置 > 快捷键中指定）。"},
    {"Backface culling", "背面剔除"},
    {"Don't draw the back faces of the model: faster on dense meshes, and you see through the openings of open meshes "
     "(a scan, a garment) instead of their inside. Brushes then work only on faces you can see. Off by default; "
     "saved automatically, projects keep their own.",
     "不绘制模型的背面：在高密度网格上更快，且能通过开放网格（扫描、衣物）的开口看出去，而不是看到其内部。此时笔刷只"
     "作用于看得到的面。默认关闭；自动保存，项目会保有自己的设置。"},
    {"Radial Copies %d", "放射副本 %d"},
    {"Radial Copies", "放射副本"},
    {"How many copies radial symmetry makes of every stroke, turned evenly around the axis (2 to 64). With X, Y or Z "
     "on too, each mirror image gets its copies.",
     "放射对称为每一笔触创建的副本数量，平均分布在轴周围（2 到 64）。同时打开 X、Y 或 Z 时，每个镜像也会有自己的副本"
     "。"},
