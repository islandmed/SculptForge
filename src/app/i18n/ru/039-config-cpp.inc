    // --- Config.cpp (tools/i18n/coverage.py) ---
    {"Fill Holes", "Заполнить отверстия"},
    {"Cap every open boundary of the active Part (a hole, an open bottom, the rim of an extracted shell) with a new "
     "patch sized like the polygons around it, so remeshing and sculpting see a closed surface. The rest of the Part "
     "stays as it is; the patches get a face group of their own (#103).",
     "Закрыть каждую открытую границу активной Части (отверстие, открытый низ, край извлеченной "
     "оболочки) новой заплатой с полигонами под размер окружающих, чтобы ремешинг и скульптинг видели "
     "замкнутую поверхность. В остальном Часть остается неизменной; заплаты получают собственную "
     "группу граней (#103)."},
    {"Add a subdivision level: four times the polygons, and the lower levels are kept, so you can step down to shape big forms and back up to the detail. Quads stay quads (Catmull-Clark). Smooth off divides without smoothing.", "Добавить уровень подразделения: полигонов в четыре раза больше, а нижние уровни сохраняются, "
     "поэтому можно спускаться вниз для формирования крупных форм и возвращаться вверх к деталям. "
     "Четырехугольники остаются четырехугольниками (Catmull-Clark). При выключенном Smooth "
     "подразделяет без сглаживания."},
    {"Smooth the next new level (on by default). Off: the new level keeps the hard edges and flat faces of the one below.", "Сглаживать следующий новый уровень (включено по умолчанию). Выкл.: новый уровень сохраняет "
     "жесткие ребра и плоские грани уровня ниже."},
    {"Step one subdivision level down (fewer polygons, for big forms). The detail of the higher levels is kept.",
     "Перейти на один уровень подразделения вниз (меньше полигонов, для крупных форм). Детализация "
     "более высоких уровней сохраняется."},
    {"Step one subdivision level up (more polygons, for detail). Edits made below carry the detail along.",
     "Перейти на один уровень подразделения вверх (больше полигонов, для деталей). Правки, сделанные "
     "ниже, переносят детализацию за собой."},
    {"Store the surface above the highest level as micro displacements: hundreds of millions of sculptable triangles "
     "in a fraction of the memory (300M take about 0.4 GB). The Micro slider sets how fine.",
     "Сохранять поверхность выше наивысшего уровня как микросмещения: сотни миллионов доступных для "
     "скульптинга треугольников при малой доле памяти (300M занимают около 0.4 GB). Ползунок Micro "
     "определяет степень детализации."},
    {"Turn the micro level into a regular mesh in a new Part (for export or tools that need real geometry).",
     "Превратить микроуровень в обычную сетку в новой Части (для экспорта или инструментов, которым "
     "требуется реальная геометрия)."},
    {"Write the micro level as a 32-bit EXR displacement map over the base UVs (next to the project).",
     "Записать микроуровень как 32-битную карту смещения EXR поверх базовых UV (рядом с проектом)."},
    {"Sculpting: %s", "Скульптинг: %s"},
    {"No Part under the cursor", "Под курсором нет Части"},
    {"Sculpt the Part under the cursor", "Лепить Часть под курсором"},
    {"Make the Part under the pointer the one you sculpt, without moving the view (each Part keeps its mask). "
     "The same key as Blender's; Preferences > Hotkeys changes it.",
     "Сделать Часть под указателем активной для лепки без перемещения вида (каждая Часть сохраняет "
     "свою маску). Та же клавиша, что и в Blender; можно изменить в Настройки > Hotkeys."},
    {"Duplicate folder", "Дублировать папку"},
    {"Duplicate on drag", "Дублировать при перетаскивании"},
    {"Duplicate together", "Дублировать вместе"},
    {"Each drag of a handle copies the unmasked part inside the Part first (a new face group; the original stays where it was, masked) and moves the copy. Ctrl+drag a handle does the same once, without this switch.", "Каждое перетаскивание маркера сначала копирует незамаскированную часть внутри Части (новая группа граней; оригинал остается на месте, замаскированным) и перемещает копию. Ctrl+перетаскивание маркера делает то же один раз, без этого переключателя."},
    {"Grow visible", "Расширить"},
    {"Shrink visible", "Сузить"},
    {"Show one more ring of faces around the shown part (Ctrl+]); press again to keep walking outwards. With symmetry on, the mirrored side grows too. One undo step.", "Показывает ещё одно кольцо граней вокруг видимой части (Ctrl+]); нажмите снова, чтобы продолжать наружу. При включённой симметрии зеркальная сторона тоже растёт. Один шаг отмены."},
    {"Hide the outermost ring of faces of the shown part (Ctrl+[); press again to keep walking inwards (takes back what Grow visible added). With symmetry on, the mirrored side shrinks too. One undo step.", "Скрывает внешнее кольцо граней видимой части (Ctrl+[); нажмите снова, чтобы продолжать внутрь (отменяет то, что добавило «Расширить»). При включённой симметрии зеркальная сторона тоже сужается. Один шаг отмены."},
    {"Grow by groups", "Расширить по группам"},
    {"Shrink by groups", "Сузить по группам"},
    {"Show the whole face groups next to the shown part, one ring a press (isolate a group, then grow to its neighbours). One undo step.", "Показывает целиком группы граней рядом с видимой частью, по одному кольцу за нажатие (изолируйте группу, затем расширяйте до соседей). Один шаг отмены."},
    {"Hide the shown face groups that touch the hidden part, one ring a press (takes back what Grow by groups added). One undo step.", "Скрывает видимые группы граней, касающиеся скрытой части, по одному кольцу за нажатие (отменяет то, что добавило «Расширить по группам»). Один шаг отмены."},
    {"Duplicate Part", "Дублировать Часть"},
    {"Copy the active Part, with its layers and attributes, and make the copy active (also in the Parts list's "
     "right-click menu).",
     "Скопировать активную Часть с ее слоями и атрибутами и сделать копию активной (также в "
     "контекстном меню списка Частей)."},
    {"Make a shell from the masked part of the Part (a helmet, a strap, clothing), shown as a preview below it. "
     "Change Thickness, Edge Smooth, Both Sides, Corners or Border and it updates; Accept keeps it as a new Part.",
     "Создать оболочку из маскированной области Части (шлем, ремень, одежда), отображаемую в виде "
     "предпросмотра под ней. При изменении параметров Thickness, Edge Smooth, Both Sides, Corners или "
     "Border она обновляется; «Accept» сохраняет ее как новую Часть."},
    {"Keep the Extract preview as a new Part below this one. Ctrl+Z takes it away again.",
     "Сохранить предпросмотр Extract как новую Часть под этой. Ctrl+Z снова убирает ее."},
    {"Grow the extracted shell both inward and outward from the surface, instead of outward only.",
     "Наращивать извлеченную оболочку как внутрь, так и наружу от поверхности вместо направления "
     "только наружу."},
    {"Triangle corners: where the extracted edge turns sharply, the rim is made of triangles instead of quads.",
     "Треугольные углы: там, где извлеченное ребро резко поворачивает, обод состоит из треугольников "
     "вместо четырехугольников."},
    {"Triangle border: the whole rim of the extracted shell is made of triangles instead of quads.",
     "Треугольная граница: весь обод извлеченной оболочки состоит из треугольников вместо "
     "четырехугольников."},
    {"Mirror the + side of the Part onto the - side across the chosen axis and weld the seam into one watertight "
     "mesh. Face Groups and vertex paint come along. To keep the other side, Symmetry > Mirror first.",
     "Отразить сторону + Части на сторону - относительно выбранной оси и сшить шов в единую "
     "герметичную сетку. Группы граней и покраска вершин переносятся вместе с ней. Чтобы сохранить "
     "другую сторону, сначала выберите Симметрия > Mirror."},
    {"+ to -",
     "+ в -"},
    {"- to +",
     "- в +"},
    {"Copies the side you sculpted last onto the other.",
     "Копирует сторону, которую вы лепили последней, на другую."},
    {"Make Symmetric copies the + side onto the - side (X: the model's left onto its right).",
     "Make Symmetric копирует сторону + на сторону - (X: левую сторону модели на правую)."},
    {"Make Symmetric copies the - side onto the + side (X: the model's right onto its left).",
     "Make Symmetric копирует сторону - на сторону + (X: правую сторону модели на левую)."},
    {"Make Symmetric keeps the side you sculpted last and copies it onto the other. Until you have sculpted this Part, the + side is used.",
     "Make Symmetric оставляет сторону, которую вы лепили последней, и копирует её на другую. Пока эта Часть не вылеплена, берётся сторона +."},
    {"Mirror one side of the Part onto the other across the chosen axis and weld the seam into one watertight mesh. The arrows beside it pick which side is copied: + to -, - to +, or the side you sculpted last. Face Groups and vertex paint come along.",
     "Отражает одну сторону Части на другую через выбранную ось и сваривает шов в водонепроницаемую сетку. Кнопки рядом выбирают копируемую сторону: + в -, - в + или последнюю вылепленную. Группы граней и покраска вершин сохраняются."},
    {"Sculpt this Part once: until then + is copied onto -.",
     "Вылепите эту Часть один раз: до тех пор + копируется на -."},
    {"Visible Parts", "Видимые Части"},
    {"Mirror flips only this Part, or every visible Part about the same plane so the Eyes follow the head.",
     "Отражение переворачивает только эту Часть или все видимые Части относительно одной плоскости, чтобы глаза следовали за головой."},
    {"Other Parts go with this one (Eyes, linked copies): pick Visible Parts to mirror them too.",
     "Другие Части связаны с этой (глаза, связанные копии): выберите «Видимые Части», чтобы отразить и их."},
    {"Flip the Part across the chosen axis, through the origin (the plane symmetry and Make Symmetric use).", "Отразить Часть относительно выбранной оси через начало координат (плоскость, которую используют "
     "симметрия и Make Symmetric)."},
    {"An axis Make Symmetric mirrors across (several: one after the other).", "Ось, относительно которой функция Make Symmetric выполняет отражение (если несколько: одну за "
     "другой)."},
    {"An axis Mirror flips along (several: one after the other).",
     "Ось, вдоль которой инструмент Mirror выполняет отражение (если несколько: одну за другой)."},
    {"New from Starter Mesh...", "Создать из начальной сетки..."},
    {"Start from a base mesh: human head, bust, full body, hand, foot, ear, eye, stylised and creature heads, torso, "
     "or a bevelled box, cylinder, capsule or ring (Library > Tool > Starter meshes).",
     "Начать с базовой сетки: голова человека, бюст, тело целиком, рука, стопа, ухо, глаз, "
     "стилизованные головы и головы существ, торс или коробка со скошенными ребрами, цилиндр, капсула "
     "или кольцо (Библиотека > Инструмент > Starter meshes)."},
    {"Open a project (.sfproj), a model (.obj, .glb, .fbx, .stl, .ply, .usd ...) or splats.",
     "Открыть проект (.sfproj), модель (.obj, .glb, .fbx, .stl, .ply, .usd ...) или splats."},
    {"Save the project (.sfproj: every Part, layer, brush and setting). Asks for a name the first time.",
     "Сохранить проект (.sfproj: каждая Часть, слой, кисть и параметр). При первом сохранении "
     "запрашивает имя."},
    {"Save the project under a new name.", "Сохранить проект под новым именем."},
    {"Save Visible Parts As...", "Сохранить видимые Части как..."},
    {"Save a copy of the project (.sfproj) with only the visible Parts, and their materials and layers. The open project stays as it is.",
     "Сохранить копию проекта (.sfproj) только с видимыми Частями, а также их материалами и слоями. "
     "Открытый проект останется без изменений."},
    {"Export the model as glTF binary, with sculpt layers as blend shapes (morph targets).",
     "Экспортировать модель в двоичный формат glTF со слоями скульптинга в виде форм смешивания "
     "(морф-мишеней)."},
    {"Save the visible Parts as one binary STL, for 3D printing.",
     "Сохранить видимые Части в один двоичный файл STL для 3D-печати."},
    {"Export a game-ready FBX and import it into the running Unreal Editor (Python remote execution).",
     "Экспортировать готовый для игр FBX и импортировать его в работающий Unreal Editor (удаленное "
     "выполнение Python)."},
    {"Send the visible Parts back to Blender (the SculptForge add-on): objects that came from Blender update in "
     "place, keeping their transform, materials and modifiers; new Parts become new objects.",
     "Отправить видимые Части обратно в Blender (аддон SculptForge): объекты, поступившие из Blender, "
     "обновляются на месте с сохранением трансформаций, материалов и модификаторов; новые Части "
     "становятся новыми объектами."},
    {"Load what Blender last sent with the add-on's Send to SculptForge. Each object updates its Part (undoable) or "
     "becomes a new one; this happens by itself while Receive automatically is on.",
     "Загрузить данные, отправленные из Blender в последний раз через Send to SculptForge в аддоне. "
     "Каждый объект обновляет свою Часть (можно отменить) или становится новой; это происходит "
     "автоматически при включенной функции «Receive automatically»."},
    {"Send to Maya", "Отправить в Maya"},
    {"Send the visible Parts to Maya (OBJ with quads and UVs) through the exchange folder you chose; Get from "
     "SculptForge on Maya's SculptForge shelf loads them, replacing the objects they came from by name.",
     "Отправить видимые Части в Maya (OBJ с четырехугольниками и UV) через выбранную папку обмена; "
     "команда Get from SculptForge на полке SculptForge в Maya загружает их, заменяя исходные объекты "
     "по имени."},
    {"Get from Maya", "Получить из Maya"},
    {"Load what Maya last sent with the shelf's Send to SculptForge. Each object replaces the Part with its name "
     "(undoable) or becomes a new one.",
     "Загрузить данные, отправленные из Maya в последний раз через Send to SculptForge на полке. "
     "Каждый объект заменяет Часть со своим именем (можно отменить) или становится новой."},
    {"Exchange folder...", "Папка обмена..."},
    {"Choose the folder SculptForge and Maya exchange meshes through (pick the same one in Maya's shelf script). "
     "SculptForge reads and writes only there: when you send or get, and when Maya sends while Get automatically is on.",
     "Выберите папку, через которую SculptForge и Maya обмениваются сетками (укажите ту же папку в "
     "скрипте полки Maya). SculptForge читает и записывает данные только там: при отправке или "
     "получении, а также когда Maya выполняет отправку при включенной функции «Get automatically»."},
    {"Add the brush on the clipboard: a brush code someone shared, or the text of a .sfbrush file.",
     "Добавить кисть из буфера обмена: код кисти, которым поделились, или текст файла .sfbrush."},
    {"Every brush keeps its own Size, Intensity, Falloff, Colour intensity, stroke and alpha while you work. This "
     "saves the current brush's, so it starts with them every time SculptForge opens.",
     "Каждая кисть сохраняет свои собственные Размер, Интенсивность, Спад, Интенсивность цвета, мазок "
     "и альфу во время работы. Это сохраняет параметры текущей кисти, и SculptForge начинает работу с "
     "ними при каждом запуске."},
    {"Put the current brush's Size, Intensity, Falloff, Colour intensity, stroke and alpha back to the values "
     "SculptForge ships with, and forget what Save Brush Settings stored for it.",
     "Вернуть Размер, Интенсивность, Спад, Интенсивность цвета, мазок и альфу текущей кисти к "
     "исходным значениям SculptForge и сбросить то, что было сохранено через Save Brush Settings."},
    {"On: Size and Intensity stay as they are when you pick another brush (as before 0.10.8); Falloff, Colour "
     "intensity, the stroke and the alpha still follow each brush. Off (the default): every brush keeps its own.",
     "Вкл.: Размер и Интенсивность сохраняются при выборе другой кисти (как до 0.10.8); Спад, "
     "Интенсивность цвета, мазок и альфа по-прежнему привязаны к каждой кисти. Выкл. (по умолчанию): "
     "каждая кисть сохраняет свои значения."},
    {"Make the brush 10% smaller (hold to repeat; Shift+[ steps one pixel).",
     "Уменьшить кисть на 10% (удерживайте для повтора; Shift+[ с шагом в один пиксель)."},
    {"Make the brush 10% larger (hold to repeat; Shift+] steps one pixel).",
     "Увеличить кисть на 10% (удерживайте для повтора; Shift+] с шагом в один пиксель)."},
    {"Mirror strokes across the X axis (left / right).", "Отражать мазки относительно оси X (слева / справа)."},
    {"Show the mesh's polygons (quads and triangles) over the surface.",
     "Показывать полигоны сетки (четырехугольники и треугольники) поверх поверхности."},
    {"Fit the whole model in the view.", "Вместить всю модель в вид."},
    {"Center on origin", "Центрировать в начале координат"},
    {"Drop to floor", "Опустить на пол"},
    {"Fit every visible Part in the view (bind a key to it: F frames the active Part on the Classic sculpting keys).", "Вместить каждую видимую Часть в вид (назначьте для этого клавишу: F кадрирует активную Часть в "
     "классической раскладке для скульптинга)."},
    {"Fit the whole model in the view. Classic sculpting keys, with several Parts: F frames the active Part, F twice quickly frames the whole scene.", "Вместить всю модель в вид. В классической раскладке для скульптинга при наличии нескольких "
     "Частей: F кадрирует активную Часть, быстрое двойное нажатие F кадрирует всю сцену."},
    {"Frame double-tap", "Двойное нажатие кадрирования"},
    {"Frame double-tap %.0f ms", "Двойное нажатие кадрирования %.0f ms"},
    {"Frame scene", "Кадрировать сцену"},
    {"Move the Part so the centre of its bounding box sits at the world origin 0,0,0, as one undo step (with All Parts: every visible Part together, keeping how they sit to each other).", "Переместить Часть так, чтобы центр ее габаритного контейнера находился в начале мировых "
     "координат 0,0,0 (один шаг отмены; при All Parts: все видимые Части вместе с сохранением "
     "взаимного расположения)."},
    {"Move the Part straight down (or up) until its lowest point rests on the floor, Y = 0, as one undo step (with All Parts: every visible Part together).", "Переместить Часть строго вниз (или вверх), пока ее нижняя точка не коснется пола, Y = 0 (один "
     "шаг отмены; при All Parts: все видимые Части вместе)."},
    {"With several Parts, F frames the active Part and F twice within this time frames the whole scene. 0: F always frames the whole scene.", "При наличии нескольких Частей F кадрирует активную Часть, а двойное нажатие F за это время "
     "кадрирует всю сцену. 0: F всегда кадрирует всю сцену."},
    {"Take the paint colour from the model under the cursor.", "Взять цвет краски с модели под курсором."},
    {"Every shortcut and mouse gesture, generated from the commands themselves.",
     "Все горячие клавиши и жесты мыши, сформированные из самих команд."},
    {"The SculptForge user guide: every tool explained, with search. Hold Ctrl over a control and press F1 to open "
     "the chapter about it.",
     "Руководство пользователя SculptForge: описание каждого инструмента и поиск. Наведите курсор на "
     "элемент управления, удерживая Ctrl, и нажмите F1, чтобы открыть соответствующую главу."},
    {"Your first sculpt (10 min)", "Ваша первая скульптура (10 мин)"},
    {"A step-by-step lesson for complete beginners: a cute owl head from the default sphere, painted and rendered, in "
     "about ten minutes.",
     "Пошаговый урок для начинающих: симпатичная голова совы из стандартной сферы, раскрашенная и "
     "отрендеренная примерно за десять минут."},
    {"Quick tour", "Краткий обзор"},
    {"Short slides for sculptors who know another app: where remeshing, dynamic topology, Parts, posing, texturing and rendering are, each with a Show me button.",
     "Короткие слайды для скульпторов, знакомых с другим приложением: где находятся ремешинг, динамическая топология, Части, позирование, текстурирование и рендеринг, каждый с кнопкой Показать."},
    {"What changed in this version and the ones before it (opens once by itself after an update).",
     "Что изменилось в этой и предыдущих версиях (открывается автоматически один раз после обновления)."},
    {"Ask the SculptForge website whether a newer version is out. SculptForge also checks by itself once a day "
     "(Preferences > Updates).",
     "Проверить на сайте S"},
    {"Version, licence and the open-source components SculptForge is built with.",
     "Version, licence and the open-source components SculptForge is built with."},
    {"SculptForge is free and stays free. A membership adds each release about two weeks early, starting with SculptForge 2027, Member Requests (one request a month, built first and credited to you), a vote on what we build next and your name in the credits: opens sculptforge.app/support.html in your browser. Nothing in the app changes either way.",
     "SculptForge бесплатен и останется бесплатным. Членство добавляет каждый релиз примерно на две недели раньше, начиная со SculptForge 2027, Member Requests (один запрос в месяц, реализуется первым и с указанием вашего имени), голос за то, что мы сделаем дальше, и ваше имя в титрах: открывает sculptforge.app/support.html в вашем браузере. В приложении в любом случае ничего не меняется."},
    {"The official SculptForge community on Discord: questions, tips and work in progress. Opens the invite in your "
     "browser. Bugs still go to Report a problem (GitHub issues).",
     "The official SculptForge community on Discord: questions, tips and work in progress. Opens the "
     "invite in your browser. Bugs still go to Report a problem (GitHub issues)."},
    {"The welcome note shown the first time SculptForge starts.",
     "The welcome note shown the first time SculptForge starts."},
    {"Open the SculptForge website and user guide in your browser.",
     "Open the SculptForge website and user guide in your browser."},
    {"Open the issue tracker in your browser.", "Open the issue tracker in your browser."},
    {"Copies the last 60 lines of sculptforge.log, so you can paste them into a problem report where a file can't be "
     "attached or found.",
     "Copies the last 60 lines of sculptforge.log, so you can paste them into a problem report where "
     "a file can't be attached or found."},
    {"Open the folder with sculptforge.log: what SculptForge did and, after a crash, what crashed. "
     "sculptforge-previous.log beside it is the last session's. Attach both to a problem report.",
     "Open the folder with sculptforge.log: what SculptForge did and, after a crash, what crashed. "
     "sculptforge-previous.log beside it is the last session's. Attach both to a problem report."},
    {"While on, sculptforge-trace.log in the log folder records what makes SculptForge slow: every frame over 33 ms "
     "with where its time went, strokes, uploads to the GPU, remeshes and other background jobs, the mesh size and "
     "levels, and the GPU and driver. Turn it on, do what is slow, turn it off and attach the file to your report. A "
     "small file on this computer only; off by default and costs nothing when off.",
     "While on, sculptforge-trace.log in the log folder records what makes SculptForge slow: every "
     "frame over 33 ms with where its time went, strokes, uploads to the GPU, remeshes and other "
     "background jobs, the mesh size and levels, and the GPU and driver. Turn it on, do what is slow, "
     "turn it off and attach the file to your report. A small file on this computer only; off by "
     "default and costs nothing when off."},
    {"Submit a request for a fix or a suggestion: opens the bug report and feature request forms in your browser.",
     "Submit a request for a fix or a suggestion: opens the bug report and feature request forms in "
     "your browser."},
    {"Search every command, brush and setting by name and run it. Commands that need parameters open in the console.",
     "Search every command, brush and setting by name and run it. Commands that need parameters open "
     "in the console."},
    {"The script console: every command you run appears as a script line, and you can type commands yourself.",
     "The script console: every command you run appears as a script line, and you can type commands "
     "yourself."},
    {"Run a text file of script statements, one per line (# starts a comment).",
     "Run a text file of script statements, one per line (# starts a comment)."},
    {"Put every command run this session on the clipboard as a script, ready to replay (a macro recorder).",
     "Put every command run this session on the clipboard as a script, ready to replay (a macro recorder)."},
    {"Empty the console log (the session script is kept).",
     "Empty the console log (the session script is kept)."},
    {"Make the current layout (shelves, trays, open palettes) the one Revert to Saved Layout returns to. The layout, preferences and shortcuts also save themselves.",
     "Make the current layout (shelves, trays, open palettes) the one Revert to Saved Layout returns "
     "to. The layout, preferences and shortcuts also save themselves."},
    {"Write the preferences and shortcuts to disk now. Not needed: they save themselves a moment after every change.",
     "Write the preferences and shortcuts to disk now. Not needed: they save themselves a moment "
     "after every change."},
    {"Go back to the built-in layout, shortcuts and radial menus. They save themselves; Revert to Saved Layout still returns to the layout Save Layout kept.",
     "Go back to the built-in layout, shortcuts and radial menus. They save themselves; Revert to "
     "Saved Layout still returns to the layout Save Layout kept."},
    {"Go back to the layout the last Save Layout kept (the layout in use saves itself, so this is the way back to it).",
     "Go back to the layout the last Save Layout kept (the layout in use saves itself, so this is the "
     "way back to it)."},
    {"Load a layout and shortcuts file someone shared (or you saved with Export Interface).",
     "Load a layout and shortcuts file someone shared (or you saved with Export Interface)."},
    {"Save the layout, shortcuts and interface preferences to a file you can share.",
     "Save the layout, shortcuts and interface preferences to a file you can share."},
    {"Rearrange the shelves: Ctrl+Alt+drag any button onto a shelf to add or move it, or off the shelves to remove it. (At any time, Customize off too, hold Alt and drag any button, checkbox, slider or choice from a palette onto a shelf.)",
     "Rearrange the shelves: Ctrl+Alt+drag any button onto a shelf to add or move it, or off the "
     "shelves to remove it. (At any time, Customize off too, hold Alt and drag any button, checkbox, "
     "slider or choice from a palette onto a shelf.)"},
    {"The short notes SculptForge shows over the 3D view (a mode that is on, the next step of a tool). Off hides them "
     "all; each also has its own Don't show again.",
     "The short notes SculptForge shows over the 3D view (a mode that is on, the next step of a "
     "tool). Off hides them all; each also has its own Don't show again."},
    {"Hover and focus highlights change colour only: no easing, and tiles don't lift or grow.",
     "Hover and focus highlights change colour only: no easing, and tiles don't lift or grow."},
    {"Off: File and Edit come first in the palette bar and Help last, the rest A to Z. On: every palette A to Z.",
     "Off: File and Edit come first in the palette bar and Help last, the rest A to Z. On: every "
     "palette A to Z."},
    {"Follow the display the window is on (Windows: Settings > Display > Scale, per monitor; macOS and Wayland: the "
     "display's scaling; X11: the desktop's font DPI). Untick, or move the slider, to choose a size.",
     "Follow the display the window is on (Windows: Settings > Display > Scale, per monitor; macOS "
     "and Wayland: the display's scaling; X11: the desktop's font DPI). Untick, or move the slider, "
     "to choose a size."},
    {"Size of text and controls, 70% to 300%, applied when you let the slider go (double-click it to type a value). "
     "Below 100% the buttons keep a little more room around their text, so they stay easy to hit. The size is "
     "remembered for the monitor the window is on, so a laptop screen and a 4K monitor can each have their own.",
     "Size of text and controls, 70% to 300%, applied when you let the slider go (double-click it to "
     "type a value). Below 100% the buttons keep a little more room around their text, so they stay "
     "easy to hit. The size is remembered for the monitor the window is on, so a laptop screen and a "
     "4K monitor can each have their own."},
    {"Aa Bb 123", "Aa Bb 123"},
    {"Free: dragging turns the model about the screen's axes and can roll it over the top; press Shift while rotating "
     "to snap to the nearest front, side, top or bottom view. Turntable: the model stays upright and turns about its "
     "vertical axis, as in Blender or Maya. X axis, Z axis: it turns about that world axis only (View > Orbit lock).",
     "Free: dragging turns the model about the screen's axes and can roll it over the top; press "
     "Shift while rotating to snap to the nearest front, side, top or bottom view. Turntable: the "
     "model stays upright and turns about its vertical axis, as in Blender or Maya. X axis, Z axis: "
     "it turns about that world axis only (View > Orbit lock)."},
    {"Keeps the interface below the camera notch of MacBooks (and other laptops) when SculptForge fills the screen. "
     "Automatic asks the system (macOS) or recognises a notched MacBook display (Linux).",
     "Keeps the interface below the camera notch of MacBooks (and other laptops) when SculptForge "
     "fills the screen. Automatic asks the system (macOS) or recognises a notched MacBook display "
     "(Linux)."},
    {"Click, then press the new key. Esc cancels, Backspace clears. Orange: changed from the default.",
     "Click, then press the new key. Esc cancels, Backspace clears. Orange: changed from the default."},
    {"Undo every shortcut change.", "Undo every shortcut change."},
    {"Open Library on the Project tab when SculptForge starts.",
     "Открывать Библиотеку на вкладке «Проект» при запуске SculptForge."},
    {"How many rows of thumbnails the Library strip shows.",
     "Количество рядов миниатюр на ленте Библиотеки."},
    {"Library opens along the top edge of the canvas.", "Библиотека открывается вдоль верхнего края холста."},
    {"Library opens above the bottom shelf.", "Библиотека открывается над нижней полкой."},
    {"Where your projects, tools, brushes, alphas, images, splats and Snapshots live. Library shows it as User.",
     "Где хранятся ваши проекты, инструменты, кисти, Alpha, изображения, Splats и Snapshots. В "
     "Библиотеке отображается как User."},
    {"Colours", "Цвета"},
    {"Forge Terminal's colour scheme, from well-known open-source terminal themes.",
     "Цветовая схема Forge Terminal на основе известных открытых тем терминала."},
    {"Uses your Omarchy theme's colours when Omarchy is installed (read from its theme folder; SculptForge never "
     "changes it). After switching themes, toggle this to pick up the new colours.",
     "Использовать цвета вашей темы Omarchy, если Omarchy установлена (считываются из папки темы; "
     "SculptForge никогда не меняет ее). После смены темы переключите эту опцию, чтобы применить "
     "новые цвета."},
    {"Faint scanlines and a glow around the focused panel, on the interface only (never on the 3D view). Off by "
     "default.",
     "Едва заметные строки сканирования и свечение вокруг активной панели, только в интерфейсе (не в "
     "3D-виде). По умолчанию отключено."},
    {"The borders around the panels in Forge Terminal, Phosphor and Blueprint. Subtle (the default): faint, and "
     "nothing lights up under the pointer. Off: no borders, the gaps alone separate the panels. On: clear borders, "
     "the panel under the pointer a faint step lighter.",
     "Границы вокруг панелей в Forge Terminal, Phosphor и Blueprint. Едва заметные (по умолчанию): "
     "блеклые, под курсором ничего не подсвечивается. Выкл.: без границ, панели разделены только "
     "зазорами. Вкл.: четкие границы, панель под курсором чуть светлее."},
    {"How strong the panel borders are (0-100%), on top of Outlines: 100% draws them as Subtle or On does, lower "
     "fades them into the panels (#98). Ctrl+click to type.",
     "Яркость границ панелей (0-100%) поверх Outlines: при 100% они отображаются как при «Едва "
     "заметные» или «Вкл.», меньшие значения делают их менее заметными на фоне панелей (#98). "
     "Ctrl+клик для ввода."},
    {"SculptForge layout", "Раскладка SculptForge"},
    {"Menus by task (File, Edit, Sculpt, Paint, Mesh, View, Render, Help), a status bar and a one-row tool shelf. "
     "Every palette is a section of one menu, and F3 finds them all.",
     "Меню по задачам (Файл, Правка, Скульптинг, Рисование, Сетка, Вид, Рендер, Справка), строка "
     "состояния и однорядная полка инструментов. Каждая палитра - раздел одного меню, а F3 находит их "
     "все."},
    {"Classic layout", "Классическая раскладка"},
    {"The alphabetical palette bar and the two-row top shelf.",
     "Алфавитная панель палитр и двухрядная верхняя полка."},
