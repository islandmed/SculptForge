    // --- Gizmo.cpp (tools/i18n/coverage.py) ---
    {"Draw mode: brushes sculpt and paint (leaves the Gizmo).", "绘制模式：笔刷进行雕刻与绘制（离开操纵器）。"},
    {"Gizmo, Move: drag an arrow to move along an axis, a square to move in a plane, the centre to move in the view. "
     "Masked parts stay; Shift snaps to the grid; Alt+drag moves only the gizmo. W again: back to Draw.",
     "操纵器，移动：拖动箭头沿轴移动，拖动方块在平面上移动，拖动中心在视图中移动。遮罩部分保持不动；Shift 贴齐格线；"
     "Alt+拖动只移动操纵器。再按 W：回到绘制。"},
    {"Gizmo, Scale: drag a ball to stretch along an axis or the centre to scale evenly (right or up: bigger). Shift "
     "snaps to 10% steps. E again: back to Draw.",
     "操纵器，缩放：拖动小球沿轴拉伸，拖动中心等比例缩放（向右或向上：放大）。Shift 以 10% 为一级贴齐。再按 E：回到绘"
     "制。"},
    {"Gizmo, All: move, rotate and scale handles at once. Arrows and squares move, the centre moves in the view, "
     "rings turn, the ball on each axis stretches along it and the four outer tabs scale evenly. Shift snaps. "
     "Shift+W again: back to Draw.",
     "操纵器，全部：同时提供移动、旋转和缩放控制点。箭头和方块用于移动，中心在视图中移动，圆环用于旋转，每个轴上的小球沿"
     "该轴拉伸，外侧四个标签等比缩放。Shift 贴齐。再按 Shift+W：回到绘制。"},
    {"Gizmo, Rotate: drag a ring to turn about that axis, the outer ring to turn in the view. Mask the body and put "
     "the pivot at a joint to pose a limb. Shift snaps to 15 degrees. R again: back to Draw.",
     "操纵器，旋转：拖动圆环绕该轴旋转，拖动外环在视图中旋转。遮罩身体并将枢轴点放在关节上即可摆出肢体姿势。Shift 以 "
     "15 度贴齐。再按 R：回到绘制。"},
    {"Put the gizmo back at the centre of what moves (the Part, or its unmasked part) with world axes.",
     "将操纵器放回移动对象（部件或其未遮罩部分）的中心，并使用世界轴。"},
    {"Put the pivot on the surface: click this, then click the model (or Alt+click the model at any time). With "
     "Surface orientation the axes follow the surface there (Y along the normal).",
     "将枢轴点放到表面上：单击此处，再单击模型（或随时 Alt+单击模型）。使用“表面”方向时，轴会跟随该处的表面（"
     "Y 沿法线）。"},
    {"The gizmo's axes are the world's X, Y and Z.", "操纵器的轴为世界的 X、Y 与 Z。"},
    {"The gizmo's axes follow the surface where the pivot was snapped (Y along the normal) and turn with your "
     "rotations, for moving a part along itself.",
     "操纵器的轴会跟随枢轴点贴齐处的表面（Y 沿法线），并随你的旋转而转动，方便沿部件本身移动。"},
    {"Masked parts stay where they are and partly masked parts move partly (on by default). Off: the whole Part moves "
     "whatever the mask.",
     "遮罩部分维持原位，部分遮罩的区域则部分移动（默认打开）。关闭：无论遮罩如何，整个部件都会移动。"},
    {"Folder", "文件夹"},
    {"Hide its Parts", "隐藏其中的部件"},
    {"Show its Parts", "显示其中的部件"},
    {"Move with the gizmo", "用操纵器移动"},
    {"New folder", "新建文件夹"},
    {"New folder with the active Part (drag Parts onto a folder to add them)", "用当前部件新建文件夹（把部件拖到文件夹上即可加入）"},
    {"Out of the folder", "移出文件夹"},
    {"Remove folder (keep its Parts)", "删除文件夹（保留其中的部件）"},
    {"Click to open, double-click to rename, drag Parts onto it", "单击展开，双击重命名，可把部件拖到这里"},
    {"Click to fold, double-click to rename, drag Parts onto it", "单击折叠，双击重命名，可把部件拖到这里"},
    {"Transform the visible Parts in the active Part's folder together (Parts list folders). Each Part gets its own undo step.", "一起变换当前部件所在文件夹中的可见部件（部件列表中的文件夹）。每个部件各有自己的撤销步骤。"},
    {"Transform every visible Part together. Each Part gets its own undo step.",
     "一起变换所有可见部件。每个部件各有自己的撤销步骤。"},
    {"Where the gizmo sits: rotation and scaling turn about this point. It follows the centre of what moves until you "
     "place it: Alt+drag the gizmo, Alt+click the model, To Surface, or type here.",
     "操纵器所在的位置：旋转与缩放以此点为中心。在你放置它之前，它会跟随移动对象的中心：Alt+拖动操纵器、Alt+单击模"
     "型、“到表面”，或在此输入。"},
    {"A soft joint for posing: the movement eases in over this distance from the masked part (a share of the Part's "
     "size), so a hard mask edge bends smoothly instead of creasing. It reaches at most half of each free area, so a"
     " small one still moves fully in its middle. 0: the mask as it is.",
     "摆姿势用的柔和关节：移动会在距遮罩部分这段距离内逐渐生效（以部件大小的比例表示），让生硬的"
     "遮罩边缘平顺弯曲而不生成折痕。它最多延伸至每个未遮罩区域的一半，因此较小的区域在其中心仍能"
     "完全移动。0：维持遮罩原样。"},
    {"Distance to move along X, Y and Z (the gizmo's axes) when you press Apply.",
     "按“应用”时沿 X、Y、Z（操纵器的轴）移动的距离。"},
    {"Degrees to turn about X, then Y, then Z (the gizmo's axes, through the pivot) when you press Apply.",
     "按“应用”时按序绕 X、Y、Z（操纵器的轴，通过枢轴点）旋转的角度。"},
    {"Size to scale to about the pivot when you press Apply (100% = unchanged).",
     "按“应用”时以枢轴点为中心缩放到的大小（100% = 不变）。"},
    {"Move, rotate and scale by the numbers above, about the pivot, as one undo step (the transform command). Masked "
     "parts stay; with symmetry on, a masked transform is mirrored.",
     "按上方数值以枢轴点为中心移动、旋转与缩放，作为单一撤销步骤（transform 命令）。遮罩部分保持不动；打开对称时，遮"
     "罩变换会镜像。"},
    {"Set Move and Rotate back to 0 and Scale to 100%.", "将移动与旋转设回 0，比例设回 100%。"},
