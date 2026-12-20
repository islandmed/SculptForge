    // --- Config.cpp (tools/i18n/coverage.py) ---
    {"Fill Holes", "填补孔洞"},
    {"Cap every open boundary of the active Part (a hole, an open bottom, the rim of an extracted shell) with a new "
     "patch sized like the polygons around it, so remeshing and sculpting see a closed surface. The rest of the Part "
     "stays as it is; the patches get a face group of their own (#103).",
     "以新的面片封闭当前部件的每个开放边界（孔洞、开放的底部、提取外壳的边缘），面片大小与周围多边形相近，让重新网"
     "格化与雕刻看到封闭的表面。部件的其余部分保持不变；面片会有自己的面组 (#103)。"},
    {"Add a subdivision level: four times the polygons, and the lower levels are kept, so you can step down to shape big forms and back up to the detail. Quads stay quads (Catmull-Clark). Smooth off divides without smoothing.", "添加一个细分层级：多边形变为四倍，并保留较低层级，让你能回到低层级塑造大形，再回到细节。四边面维持四边面 (Catmull-Clark)。关闭“平滑” 时细分不会平滑。"},
    {"Smooth the next new level (on by default). Off: the new level keeps the hard edges and flat faces of the one below.", "平滑下一个新层级（默认打开）。关闭：新层级保留下层的硬边与平面。"},
    {"Lower Level", "降低层级"},
    {"Step one subdivision level down (fewer polygons, for big forms). The detail of the higher levels is kept.",
     "降低一个细分层级（较少多边形，用于大形）。较高层级的细节会保留。"},
    {"Higher Level", "提高层级"},
    {"Step one subdivision level up (more polygons, for detail). Edits made below carry the detail along.",
     "提高一个细分层级（较多多边形，用于细节）。在下层所做的编辑会带着细节一起变化。"},
    {"Remove Below", "移除较低层级"},
    {"Remove Above", "移除较高层级"},
    {"Store the surface above the highest level as micro displacements: hundreds of millions of sculptable triangles "
     "in a fraction of the memory (300M take about 0.4 GB). The Micro slider sets how fine.",
     "将最高层级之上的表面保存为微细分位移：数亿个可雕刻三角面，只占一小部分内存（3 亿个约 0.4 GB）。“微细分”滑块"
     "设置精细程度。"},
    {"Turn the micro level into a regular mesh in a new Part (for export or tools that need real geometry).",
     "将微细分层级转为新部件中的普通网格（用于导出或需要真实几何的工具）。"},
    {"Write the micro level as a 32-bit EXR displacement map over the base UVs (next to the project).",
     "将微细分层级写成基底 UV 上的 32 位 EXR 位移贴图（放在项目旁）。"},
    {"Sculpting: %s", "正在雕刻：%s"},
    {"No Part under the cursor", "光标下没有部件"},
    {"Sculpt the Part under the cursor", "雕刻光标下的部件"},
    {"Make the Part under the pointer the one you sculpt, without moving the view (each Part keeps its mask). "
     "The same key as Blender's; Preferences > Hotkeys changes it.",
     "将指针下的部件设为当前雕刻的部件，视图不动（每个部件保留各自的遮罩）。与 Blender 的按键相同；可在“偏好设置 > 快捷键”中更改。"},
    {"Duplicate folder", "复制文件夹"},
    {"Duplicate on drag", "拖动时复制"},
    {"Duplicate together", "一并复制"},
    {"Each drag of a handle copies the unmasked part inside the Part first (a new face group; the original stays where it was, masked) and moves the copy. Ctrl+drag a handle does the same once, without this switch.", "每次拖动控制点时，先在部件内复制未遮罩的部分（新的面组；原件留在原处并被遮罩），再移动副本。按住 Ctrl 拖动控制点可只做一次，不需要此开关。"},
    {"Grow visible", "扩大可见部分"},
    {"Shrink visible", "缩小可见部分"},
    {"Show one more ring of faces around the shown part (Ctrl+]); press again to keep walking outwards. With symmetry on, the mirrored side grows too. One undo step.", "在可见部分周围多显示一圈面（Ctrl+]）；再按一次继续向外。开启对称时，镜像一侧也会同样扩大。算一个撤销步骤。"},
    {"Hide the outermost ring of faces of the shown part (Ctrl+[); press again to keep walking inwards (takes back what Grow visible added). With symmetry on, the mirrored side shrinks too. One undo step.", "隐藏可见部分最外面的一圈面（Ctrl+[）；再按一次继续向内（还原“扩大可见部分”加入的部分）。开启对称时，镜像一侧也会同样缩小。算一个撤销步骤。"},
    {"Grow by groups", "按组扩大"},
    {"Shrink by groups", "按组缩小"},
    {"Show the whole face groups next to the shown part, one ring a press (isolate a group, then grow to its neighbours). One undo step.", "显示与可见部分相邻的完整面组，每按一次扩大一圈（先单独显示一个组，再向邻近组扩大）。算一个撤销步骤。"},
    {"Hide the shown face groups that touch the hidden part, one ring a press (takes back what Grow by groups added). One undo step.", "隐藏与隐藏部分相接的可见面组，每按一次缩小一圈（还原“按组扩大”加入的部分）。算一个撤销步骤。"},
    {"Duplicate Part", "复制部件"},
    {"Copy the active Part, with its layers and attributes, and make the copy active (also in the Parts list's "
     "right-click menu).",
     "复制当前部件及其图层与属性，并将副本设为当前（部件列表的右键菜单中也有）。"},
    {"Make a shell from the masked part of the Part (a helmet, a strap, clothing), shown as a preview below it. "
     "Change Thickness, Edge Smooth, Both Sides, Corners or Border and it updates; Accept keeps it as a new Part.",
     "从部件的遮罩区域创建外壳（头盔、带子、衣物），并在下方显示预览。更改厚度、边缘平滑、两侧、角落或边框时会实时更新；按“接受”"
     "即保留为新部件。"},
    {"Keep the Extract preview as a new Part below this one. Ctrl+Z takes it away again.",
     "将提取预览保留为此部件下方的新部件。按 Ctrl+Z 可再移除。"},
    {"Grow the extracted shell both inward and outward from the surface, instead of outward only.",
     "让提取的外壳从表面同时向内与向外长出，而不只是向外。"},
    {"Triangle corners: where the extracted edge turns sharply, the rim is made of triangles instead of quads.",
     "三角形角落：提取边缘急转之处，边缘改用三角面而非四边面。"},
    {"Triangle border: the whole rim of the extracted shell is made of triangles instead of quads.",
     "三角形边缘：提取外壳的整圈边缘都改用三角面而非四边面。"},
    {"Mirror the + side of the Part onto the - side across the chosen axis and weld the seam into one watertight "
     "mesh. Face Groups and vertex paint come along. To keep the other side, Symmetry > Mirror first.",
     "沿所选轴将部件的 + 侧镜像到 - 侧，并将接缝焊接成一个封闭网格。面组与顶点绘制也会一并处理。若要保留另一侧，请"
     "先使用对称 > 镜像。"},
    {"+ to -",
     "+ 到 -"},
    {"- to +",
     "- 到 +"},
    {"Copies the side you sculpted last onto the other.",
     "把最后雕刻的一侧复制到另一侧。"},
    {"Make Symmetric copies the + side onto the - side (X: the model's left onto its right).",
     "Make Symmetric 把 + 侧复制到 - 侧(X:模型的左侧复制到右侧)。"},
    {"Make Symmetric copies the - side onto the + side (X: the model's right onto its left).",
     "Make Symmetric 把 - 侧复制到 + 侧(X:模型的右侧复制到左侧)。"},
    {"Make Symmetric keeps the side you sculpted last and copies it onto the other. Until you have sculpted this Part, the + side is used.",
     "Make Symmetric 保留最后雕刻的一侧并复制到另一侧。在这个部件被雕刻之前,使用 + 侧。"},
    {"Mirror one side of the Part onto the other across the chosen axis and weld the seam into one watertight mesh. The arrows beside it pick which side is copied: + to -, - to +, or the side you sculpted last. Face Groups and vertex paint come along.",
     "沿所选轴把部件的一侧镜像到另一侧,并把接缝焊接成一个封闭网格。旁边的选项决定复制哪一侧:+ 到 -、- 到 +,或最后雕刻的一侧。面组和顶点绘画会保留。"},
    {"Sculpt this Part once: until then + is copied onto -.",
     "请先雕刻一次这个部件:在此之前,+ 会被复制到 -。"},
    {"Visible Parts", "可见部件"},
    {"Mirror flips only this Part, or every visible Part about the same plane so the Eyes follow the head.",
     "镜像只翻转此部件，或将所有可见部件沿同一平面一起翻转，让眼睛跟着头部。"},
    {"Other Parts go with this one (Eyes, linked copies): pick Visible Parts to mirror them too.",
     "其他部件与此部件相关（眼睛、链接副本）：选择“可见部件”可一并镜像。"},
    {"Flip the Part across the chosen axis, through the origin (the plane symmetry and Make Symmetric use).", "沿所选轴经由原点翻转部件（对称与使对称所用的平面）。"},
    {"An axis Make Symmetric mirrors across (several: one after the other).", "使对称所沿的轴（多个时：按序处理）。"},
    {"An axis Mirror flips along (several: one after the other).", "镜像翻转所沿的轴（多个时：按序处理）。"},
    {"New from Starter Mesh...", "从起始网格添加..."},
    {"Start from a base mesh: human head, bust, full body, hand, foot, ear, eye, stylised and creature heads, torso, "
     "or a bevelled box, cylinder, capsule or ring (Library > Tool > Starter meshes).",
     "从基础网格开始：人头、半身像、全身、手、脚、耳朵、眼睛、风格化与生物头部、躯干，或倒角方块、圆柱、胶囊或圆环（"
     "资源库 > 工具 > 起始网格）。"},
    {"Open a project (.sfproj), a model (.obj, .glb, .fbx, .stl, .ply, .usd ...) or splats.",
     "打开项目 (.sfproj)、模型 (.obj、.glb、.fbx、.stl、.ply、.usd ...) 或 Splat。"},
    {"Save the project (.sfproj: every Part, layer, brush and setting). Asks for a name the first time.",
     "保存项目（.sfproj：每个部件、图层、笔刷与设置）。第一次会询问名称。"},
    {"Save the project under a new name.", "以新名称保存项目。"},
    {"Save Visible Parts As...", "另存可见部件…"},
    {"Save a copy of the project (.sfproj) with only the visible Parts, and their materials and layers. The open project stays as it is.",
     "保存仅含可见部件及其材质与图层的项目副本 (.sfproj)。当前项目保持不变。"},
    {"Export the model as glTF binary, with sculpt layers as blend shapes (morph targets).",
     "将模型导出为二进位 glTF，雕刻图层会成为混合形状 (morph target)。"},
    {"Save the visible Parts as one binary STL, for 3D printing.", "将可见部件保存为单一二进位 STL，用于 3D 打印。"},
    {"Export a game-ready FBX and import it into the running Unreal Editor (Python remote execution).",
     "导出适用于游戏的 FBX，并导入运行中的 Unreal Editor（Python 远程运行）。"},
    {"Send the visible Parts back to Blender (the SculptForge add-on): objects that came from Blender update in "
     "place, keeping their transform, materials and modifiers; new Parts become new objects.",
     "将可见部件送回 Blender（SculptForge 插件）：来自 Blender 的对象会就地更新，保留其变换、材质与修改器；新部件"
     "则成为新对象。"},
    {"Load what Blender last sent with the add-on's Send to SculptForge. Each object updates its Part (undoable) or "
     "becomes a new one; this happens by itself while Receive automatically is on.",
     "加载 Blender 最后通过插件的 Send to SculptForge 发送的内容。每个对象会更新对应的部件（可撤销）或成为新部件"
     "；打开“自动接收”时会自动进行。"},
    {"Send to Maya", "发送到 Maya"},
    {"Send the visible Parts to Maya (OBJ with quads and UVs) through the exchange folder you chose; Get from "
     "SculptForge on Maya's SculptForge shelf loads them, replacing the objects they came from by name.",
     "通过你选择的交换文件夹将可见部件发送到 Maya（含四边面与 UV 的 OBJ）；Maya 的 SculptForge 工具架上的 Get from "
     "SculptForge 会加载它们，并按名称替换原本的对象。"},
    {"Get from Maya", "从 Maya 获取"},
    {"Load what Maya last sent with the shelf's Send to SculptForge. Each object replaces the Part with its name "
     "(undoable) or becomes a new one.",
     "加载 Maya 最后通过工具架的 Send to SculptForge 发送的内容。每个对象会替换同名的部件（可撤销）或成为新部件。"},
    {"Exchange folder...", "交换文件夹..."},
    {"Choose the folder SculptForge and Maya exchange meshes through (pick the same one in Maya's shelf script). "
     "SculptForge reads and writes only there: when you send or get, and when Maya sends while Get automatically is on.",
     "选择 SculptForge 与 Maya 交换网格的文件夹（在 Maya 的工具架脚本中选同一个）。SculptForge 只在该处读写：在"
     "你发送或获取时，以及开启“自动获取”后 Maya 发送时。"},
    {"Add the brush on the clipboard: a brush code someone shared, or the text of a .sfbrush file.",
     "加入剪贴板中的笔刷：别人分享的笔刷代码，或 .sfbrush 文件的文本。"},
    {"Every brush keeps its own Size, Intensity, Falloff, Colour intensity, stroke and alpha while you work. This "
     "saves the current brush's, so it starts with them every time SculptForge opens.",
     "工作时每个笔刷都保有自己的大小、强度、衰减、色彩强度、笔触与 Alpha。此功能会保存当前笔刷的设置，让它在每次打开 "
     "SculptForge 时都以此开始。"},
    {"Put the current brush's Size, Intensity, Falloff, Colour intensity, stroke and alpha back to the values "
     "SculptForge ships with, and forget what Save Brush Settings stored for it.",
     "将当前笔刷的大小、强度、衰减、色彩强度、笔触与 Alpha 还原为 SculptForge 的默认值，并丢弃“保存笔刷设置”为它保"
     "存的内容。"},
    {"On: Size and Intensity stay as they are when you pick another brush (as before 0.10.8); Falloff, Colour "
     "intensity, the stroke and the alpha still follow each brush. Off (the default): every brush keeps its own.",
     "开启：切换到其他笔刷时大小与强度维持不变（与 0.10.8 之前相同）；衰减、色彩强度、笔触与 Alpha 仍跟随各笔刷。关闭"
     "（默认）：每个笔刷保有自己的设置。"},
    {"Make the brush 10% smaller (hold to repeat; Shift+[ steps one pixel).",
     "将笔刷缩小 10%（按住可重复；Shift+[ 每次一个像素）。"},
    {"Make the brush 10% larger (hold to repeat; Shift+] steps one pixel).",
     "将笔刷放大 10%（按住可重复；Shift+] 每次一个像素）。"},
    {"Mirror strokes across the X axis (left / right).", "沿 X 轴镜像笔触（左／右）。"},
    {"Show the mesh's polygons (quads and triangles) over the surface.",
     "在表面上显示网格的多边形（四边面与三角面）。"},
    {"Fit the whole model in the view.", "将整个模型置入视图。"},
    {"Center on origin", "置于原点中心"},
    {"Drop to floor", "落到地面"},
    {"Fit every visible Part in the view (bind a key to it: F frames the active Part on the Classic sculpting keys).", "将所有可见部件置入视图（可指定快捷键；经典雕刻按键下 F 为框选当前部件）。"},
    {"Fit the whole model in the view. Classic sculpting keys, with several Parts: F frames the active Part, F twice quickly frames the whole scene.", "将整个模型置入视图。经典雕刻按键且有多个部件时，按一次 F 框选当前部件，快速按两次 F 框选整个场景。"},
    {"Frame double-tap", "框选连按"},
    {"Frame double-tap %.0f ms", "框选连按 %.0f 毫秒"},
    {"Frame scene", "框选场景"},
    {"Move the Part so the centre of its bounding box sits at the world origin 0,0,0, as one undo step (with All Parts: every visible Part together, keeping how they sit to each other).", "移动部件，使其边界框中心位于世界原点 0,0,0，为单个撤销步骤（开启所有部件时：所有可见部件一起移动，保持彼此的相对位置）。"},
    {"Move the Part straight down (or up) until its lowest point rests on the floor, Y = 0, as one undo step (with All Parts: every visible Part together).", "将部件垂直下移（或上移），直到最低点落在地面 Y = 0，为单个撤销步骤（开启所有部件时：所有可见部件一起移动）。"},
    {"With several Parts, F frames the active Part and F twice within this time frames the whole scene. 0: F always frames the whole scene.", "有多个部件时，按一次 F 框选当前部件，在此时间内连按两次 F 框选整个场景。0：F 始终框选整个场景。"},
    {"Take the paint colour from the model under the cursor.", "从光标下的模型取用绘制色彩。"},
    {"Every shortcut and mouse gesture, generated from the commands themselves.",
     "所有快捷键与鼠标手势，直接由命令本身生成。"},
    {"The SculptForge user guide: every tool explained, with search. Hold Ctrl over a control and press F1 to open "
     "the chapter about it.",
     "SculptForge 使用指南：说明每项工具，并可搜索。按住 Ctrl 停在控件上再按 F1，即可打开相关章节。"},
    {"Your first sculpt (10 min)", "你的第一个雕刻作品（10 分钟）"},
    {"A step-by-step lesson for complete beginners: a cute owl head from the default sphere, painted and rendered, in "
     "about ten minutes.",
     "给完全新手的分步教程：从默认球体做出可爱的猫头鹰头部，上色并渲染，约十分钟完成。"},
    {"Quick tour", "快速导览"},
    {"Short slides for sculptors who know another app: where remeshing, dynamic topology, Parts, posing, texturing and rendering are, each with a Show me button.",
     "面向熟悉其他应用的雕刻师的简短幻灯片：重构网格、动态拓扑、部件、摆姿、纹理绘制和渲染的位置，每页均配有演示给我看按钮。"},
    {"What changed in this version and the ones before it (opens once by itself after an update).",
     "此版本与先前版本的更改（更新后会自动打开一次）。"},
    {"Ask the SculptForge website whether a newer version is out. SculptForge also checks by itself once a day "
     "(Preferences > Updates).",
     "向 SculptForge 网站确认是否有新版本。SculptForge 每天也会自动检查一次（偏好设置 > 更新）。"},
    {"Version, licence and the open-source components SculptForge is built with.",
     "版本、许可，以及 SculptForge 所使用的开源组件。"},
    {"SculptForge is free and stays free. A membership adds each release about two weeks early, starting with SculptForge 2027, Member Requests (one request a month, built first and credited to you), a vote on what we build next and your name in the credits: opens sculptforge.app/support.html in your browser. Nothing in the app changes either way.",
     "SculptForge 免费，且将一直免费。会员权益包含从 SculptForge 2027 开始提前约两周获取每个版本、Member Requests（每月一次请求，优先实现并署名致谢）、下一步开发内容的投票权，以及在致谢名单中列出你的名字：在浏览器中打开 sculptforge.app/support.html 页面。无论是否成为会员，应用本身都不会有任何变化。"},
    {"The official SculptForge community on Discord: questions, tips and work in progress. Opens the invite in your "
     "browser. Bugs still go to Report a problem (GitHub issues).",
     "SculptForge 官方 Discord 社区：提问、技巧与进行中的作品。会在浏览器中打开邀请链接。错误报告仍请使用“报告问题”"
     "(GitHub issues)。"},
    {"The welcome note shown the first time SculptForge starts.", "第一次启动 SculptForge 时显示的欢迎消息。"},
    {"Open the SculptForge website and user guide in your browser.", "在浏览器中打开 SculptForge 网站与使用指南。"},
    {"Open the issue tracker in your browser.", "在浏览器中打开问题追踪系统。"},
    {"Copies the last 60 lines of sculptforge.log, so you can paste them into a problem report where a file can't be "
     "attached or found.",
     "复制 sculptforge.log 的最后 60 行，方便在无法附加或找不到文件时粘贴到问题报告中。"},
    {"Open the folder with sculptforge.log: what SculptForge did and, after a crash, what crashed. "
     "sculptforge-previous.log beside it is the last session's. Attach both to a problem report.",
     "打开含 sculptforge.log 的文件夹：记录 SculptForge 做了什么，崩溃后则记录是什么崩溃。旁边的"
     " sculptforge-previous.log 是上一次会话的记录。报告问题时请附上这两个文件。"},
    {"Record a performance trace", "录制性能追踪"},
    {"While on, sculptforge-trace.log in the log folder records what makes SculptForge slow: every frame over 33 ms "
     "with where its time went, strokes, uploads to the GPU, remeshes and other background jobs, the mesh size and "
     "levels, and the GPU and driver. Turn it on, do what is slow, turn it off and attach the file to your report. A "
     "small file on this computer only; off by default and costs nothing when off.",
     "开启时，日志文件夹中的 sculptforge-trace.log 会记录让 SculptForge 变慢的原因：每个超过 33 ms 的帧及其时间花在哪"
     "里、笔触、上传到 GPU、重新网格化与其他背景工作、网格大小与层级，以及 GPU 与驱动程序。打开它、运行变慢的操作、关"
     "闭后将文件附加到报告中。文件很小且只存在这台电脑；默认关闭，关闭时不会有任何负担。"},
    {"Submit a request for a fix or a suggestion: opens the bug report and feature request forms in your browser.",
     "提交修正请求或建议：会在浏览器中打开错误报告与功能请求表单。"},
    {"Search every command, brush and setting by name and run it. Commands that need parameters open in the console.",
     "按名称搜索任何命令、笔刷与设置并运行。需要参数的命令会在控制台中打开。"},
    {"The script console: every command you run appears as a script line, and you can type commands yourself.",
     "脚本控制台：你运行的每个命令都会以一行脚本显示，你也可以自行输入命令。"},
    {"Run a text file of script statements, one per line (# starts a comment).",
     "运行包含脚本语句的文本文件，每行一个（# 开头为注释）。"},
    {"Put every command run this session on the clipboard as a script, ready to replay (a macro recorder).",
     "将本次会话运行过的所有命令以脚本形式放到剪贴板，可直接重播（宏录制器）。"},
    {"Empty the console log (the session script is kept).", "清空控制台日志（保留会话脚本）。"},
    {"Save Preferences Now", "立即保存偏好设置"},
    {"Write the preferences and shortcuts to disk now. Not needed: they save themselves a moment after every change.",
     "立即将偏好设置与快捷键写入磁盘。通常不需要：每次更改后它们会在片刻后自动保存。"},
    {"Put back on the shelf: ", "放回工具架: "},
    {"Save the layout, shortcuts and interface preferences to a file you can share.",
     "将布局、快捷键与界面偏好设置保存为可分享的文件。"},
    {"Rearrange the shelves: Ctrl+Alt+drag any button onto a shelf to add or move it, or off the shelves to remove it. (At any time, Customize off too, hold Alt and drag any button, checkbox, slider or choice from a palette onto a shelf.)",
     "重新排列工具栏：按住 Ctrl+Alt 将任何按钮拖到工具栏上即可添加或移动，拖出工具栏即可移除。（随时，自定义关闭时也一样，按住 Alt 将任意面板中的按钮、复选框、滑块或选项拖到工具栏上。）"},
    {"The short notes SculptForge shows over the 3D view (a mode that is on, the next step of a tool). Off hides them "
     "all; each also has its own Don't show again.",
     "SculptForge 在 3D 视图上显示的简短提示（已打开的模式、工具的下一步）。关闭会全部隐藏；每则提示也各有“不再显示"
     "”。"},
    {"Customize Shelves", "自定义工具栏"},
    {"The language of menus, palettes, shelves and messages. Brush and tool names (Quad Remesh, Forge Spheres, Clay "
     "Block...) stay as they are.",
     "菜单、调色板、工具栏与消息所使用的语言。笔刷与工命名称（Quad Remesh、Forge Spheres、Clay Block...）保持原样。"},
    {"Ask before dropping subdivision levels", "丢弃细分级别前先询问"},
    {"Subdivide, Voxel and Quad Remesh, Decimate, Delete Masked or Hidden, Split, Mirror, Make Symmetric and Merge by Distance remove the subdivision levels of a Part that has them. On: they ask first (Ctrl+Z brings the levels back). Off: they go straight through.",
     "细分、体素和四边形重拓扑、减面、删除遮罩或隐藏部分、拆分、镜像、对称化和按距离合并，会移除带细分级别的部件的细分级别。开启：先询问（Ctrl+Z 可恢复级别）。关闭：直接运行。"},
    {"Ctrl+hover help", "Ctrl+悬停帮助"},
    {"Help box opacity %.2f", "帮助框不透明度 %.2f"},
    {"Help box opacity", "帮助框不透明度"},
    {"How solid the Ctrl-help box is.", "Ctrl 帮助框的不透明程度。"},
    {"Hover and focus highlights change colour only: no easing, and tiles don't lift or grow.",
     "停留与焦点的醒目提示只改变颜色：没有缓动，图块也不会浮起或放大。"},
    {"Off: File and Edit come first in the palette bar and Help last, the rest A to Z. On: every palette A to Z.",
     "关闭：调色板栏中“文件”与“编辑”在最前、“帮助”在最后，其余按 A 至 Z 排列。开启：所有调色板按 A 至 Z 排列。"},
    {"Follow the display the window is on (Windows: Settings > Display > Scale, per monitor; macOS and Wayland: the "
     "display's scaling; X11: the desktop's font DPI). Untick, or move the slider, to choose a size.",
     "跟随窗口所在的显示器（Windows：设置 > 显示器 > 缩放，按各显示器；macOS 和 Wayland：显示器的缩放；X11：桌面的字体 DPI）。取消勾选，或移动滑块，以选择大小。"},
    {"Size of text and controls, 70% to 300%, applied when you let the slider go (double-click it to type a value). "
     "Below 100% the buttons keep a little more room around their text, so they stay easy to hit. The size is "
     "remembered for the monitor the window is on, so a laptop screen and a 4K monitor can each have their own.",
     "文本与控件的大小，70% 至 300%，在释放滑块时应用（双击可输入数值）。低于 100% 时，按钮文本周围会保留稍多的空间，以便于点击。大小会按窗口所在的显示器记住，因此笔记本屏幕和 4K "
     "显示器可以各有自己的大小。"},
    {"Aa Bb 123", "Aa 文字 123"},
    {"Free: dragging turns the model about the screen's axes and can roll it over the top; press Shift while rotating "
     "to snap to the nearest front, side, top or bottom view. Turntable: the model stays upright and turns about its "
     "vertical axis, as in Blender or Maya. X axis, Z axis: it turns about that world axis only (View > Orbit lock).",
     "自由：拖动会以屏幕的轴旋转模型，并可从上方翻转；旋转时按住 Shift 可贴齐最近的正面、侧面、顶部或底部视图。转盘："
     "模型保持直立并绕垂直轴旋转，如同 Blender 或 Maya。X 轴、Z 轴：模型只绕该世界轴旋转（视图 > 轨道锁定）。"},
    {"Keeps the interface below the camera notch of MacBooks (and other laptops) when SculptForge fills the screen. "
     "Automatic asks the system (macOS) or recognises a notched MacBook display (Linux).",
     "SculptForge 全屏时，让界面保持在 MacBook（及其他笔电）相机刘海下方。“自动”会询问系统 (macOS) 或辨识有刘海的"
     " MacBook 屏幕 (Linux)。"},
    {"Click, then press the new key. Esc cancels, Backspace clears. Orange: changed from the default.",
     "单击，再按下新的按键。Esc 取消，Backspace 清除。橘色：已与默认值不同。"},
    {"Undo every shortcut change.", "撤销所有快捷键更改。"},
    {"Open Library on the Project tab when SculptForge starts.", "启动 SculptForge 时在“项目”选项卡打开资源库。"},
    {"How many rows of thumbnails the Library strip shows.", "资源库条显示几行缩略图。"},
    {"Library opens along the top edge of the canvas.", "资源库沿画布上缘打开。"},
    {"Library opens above the bottom shelf.", "资源库在底部工具栏上方打开。"},
    {"Where your projects, tools, brushes, alphas, images, splats and Snapshots live. Library shows it as User.",
     "你的项目、工具、笔刷、Alpha、图像、Splat 与快照存放的位置。资源库中显示为“用户”。"},
    {"Colours", "色彩"},
    {"Forge Terminal's colour scheme, from well-known open-source terminal themes.",
     "Forge Terminal 的配色，取自知名的开源终端机主题。"},
    {"Uses your Omarchy theme's colours when Omarchy is installed (read from its theme folder; SculptForge never "
     "changes it). After switching themes, toggle this to pick up the new colours.",
     "安装 Omarchy 时使用你的 Omarchy 主题色彩（从其主题文件夹读取；SculptForge 不会修改它）。切换主题后，"
     "重新切换此选项即可应用新色彩。"},
    {"Faint scanlines and a glow around the focused panel, on the interface only (never on the 3D view). Off by "
     "default.",
     "淡淡的扫描线与焦点面板周围的光晕，只应用于界面（不会出现在 3D 视图）。默认关闭。"},
    {"The borders around the panels in Forge Terminal, Phosphor and Blueprint. Subtle (the default): faint, and "
     "nothing lights up under the pointer. Off: no borders, the gaps alone separate the panels. On: clear borders, "
     "the panel under the pointer a faint step lighter.",
     "Forge Terminal、Phosphor 与 Blueprint 中面板周围的边框。细微（默认）：淡淡的，指针下不会亮起。关闭：没有边框，"
     "仅以间隙分隔面板。开启：清楚的边框，指针下的面板略亮一阶。"},
    {"How strong the panel borders are (0-100%), on top of Outlines: 100% draws them as Subtle or On does, lower "
     "fades them into the panels (#98). Ctrl+click to type.",
     "面板边框的强度 (0-100%)，以“轮廓线”为基础：100% 会以细微或打开的样子绘制，较低则淡入面板 (#98)。按住 Ctrl "
     "并单击即可输入。"},
    {"SculptForge layout", "SculptForge 布局"},
    {"Menus by task (File, Edit, Sculpt, Paint, Mesh, View, Render, Help), a status bar and a one-row tool shelf. "
     "Every palette is a section of one menu, and F3 finds them all.",
     "按工作分类的菜单（文件、编辑、雕刻、绘制、网格、视图、渲染、帮助）、状态栏与单行工具栏。每个调色板都是某个菜单"
     "中的一节，按 F3 可找到全部。"},
    {"Classic", "经典"},
    {"Classic layout", "经典布局"},
    {"The alphabetical palette bar and the two-row top shelf.", "按字母排列的调色板栏与双行顶部工具栏。"},
