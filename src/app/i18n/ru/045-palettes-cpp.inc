    // --- Palettes.cpp (tools/i18n/coverage.py) ---
    {"Brushes subtract instead of add. Holding Alt flips it for one stroke.",
     "Кисти вычитают вместо добавления. Удерживание Alt инвертирует действие на один мазок."},
    {"Accumulate", "Накапливать"},
    {"This brush's own switch. Off: within one stroke a point moves at most as far as a single dab moves it, so a crossing or a second pass over the same spot leaves what one dab would, and a single pass is shallower too (its own dabs overlap): raise Intensity to make up for it. On (the default): strokes pile up as before. Only for the brushes that build on the surface.",
     "Собственный переключатель этой кисти. Выкл.: в пределах одного мазка точка смещается максимум настолько, насколько ее смещает один оттиск, поэтому пересечение или повторный проход по тому же месту оставляет то же, что и один оттиск, а одиночный проход также получается мельче (его собственные оттиски перекрываются): увеличьте Интенсивность, чтобы компенсировать это. Вкл. (по умолчанию): мазки наслаиваются, как и раньше. Только для кистей, наращивающих объем на поверхности."},
    {"Connected only", "Только связные"},
    {"Lock plane", "Блокировать плоскость"},
    {"Crisp edge", "Четкое ребро"},
    {"Stop at mesh depth", "Ограничивать глубиной сетки"},
    {"A pinching cut stops deepening and tightening once the mesh can't hold its groove (about a brush radius deep): repeated passes no longer saw the walls into teeth. Untick it, or turn on Dynamic, to cut on.", "Защипывающий рез перестает углубляться и сужаться, когда сетка больше не может удерживать "
     "канавку (на глубине около радиуса кисти): повторные проходы больше не превращают стенки в "
     "зубцы. Снимите флажок или включите Dynamic, чтобы продолжить резание."},
    {"Keep the plane the stroke starts on for the whole stroke.", "Сохранять плоскость начала мазка на протяжении всего мазка."},
    {"A hard, clean tip edge and a full plane pull, for hard-surface planes.", "Жесткий, четкий край кончика и вытягивание всей плоскости для твердотельных поверхностей."},
    {"View falloff", "Спад вида"},
    {"Visible surface only", "Только видимая поверхность"},
    {"A brush moves only the surface you can see: what the model covers along the view (the inside of an eye, the mouth behind the lips, the far wall of a deep fold) stays as it is. Off (the default): brushes reach everything inside the brush. Saved with the preferences, the project and brush files.",
     "Кисть двигает только ту поверхность, которую вы видите: то, что модель закрывает по направлению взгляда (внутренняя часть глаза, рот за губами, дальняя стенка глубокой складки), остаётся как есть. Выключено (по умолчанию): кисти достают всё внутри кисти. Сохраняется вместе с настройками, проектом и файлами кистей."},
    {"Contact facing", "Ориентация контакта"},
    {"Facing angle %.0f", "Угол ориентации %.0f"},
    {"The surface under the cursor decides what moves: the falloff is measured along the surface, so the far wall of a narrow slot or the other side of a fold stays as it is while the rim under the cursor follows. Facing angle (180 at first) also fades surface turned away from it: full strength up to half of it, none past it. Smooth forms move as without it. Move and Grab still reach everything. Saved with the preferences and the project.",
     "Поверхность под курсором определяет область перемещения: спад измеряется вдоль поверхности, "
     "поэтому дальняя стенка узкого паза или противоположная сторона складки остаются на месте, пока "
     "край под курсором смещается. Facing angle (изначально 180) также ослабляет влияние на "
     "отвернутые поверхности: полная сила до половины угла, за его пределами - нулевая. Гладкие формы "
     "перемещаются так же, как и без него. Move и Grab по-прежнему действуют на все. Сохраняется в "
     "настройках и в проекте."},
    {"The Smooth brush (and Shift) removes bumps without shrinking the form, instead of the plain smooth that also "
     "flattens it. Either way, let go of Shift while still pressing a Shift-smooth stroke to switch to the other "
     "smooth for the rest of the stroke.",
     "Кисть Smooth (и Shift) удаляет неровности без усадки формы в отличие от обычного сглаживания, "
     "которое также уплощает форму. В любом случае отпустите Shift во время сглаживающего мазка с "
     "Shift, чтобы переключиться на другой тип сглаживания до конца мазка."},
    {"The Smooth brush (and Shift) straightens the borders between face groups and leaves everything else alone: a "
     "jagged clothing edge, a cuff or a panel line becomes a clean line along the surface. Corners where three "
     "groups meet stay where they are.",
     "Кисть Smooth (и Shift) выпрямляет границы между группами граней, не затрагивая остальное: "
     "неровный край одежды, манжета или линия стыка панелей становятся аккуратной линией вдоль "
     "поверхности. Углы схождения трех групп остаются на месте."},
    {"Brush radius in screen pixels (0.5 to 800), and in mm on the surface under the cursor. [ and ] change it by "
     "10%, Shift+[ and Shift+] by 1 px; Ctrl+Shift+right-drag scrubs it finely.",
     "Радиус кисти в экранных пикселях (от 0.5 до 800) и в мм на поверхности под курсором. [ и ] "
     "меняют его на 10%, Shift+[ и Shift+] на 1 px; Ctrl+Shift+перетаскивание правой кнопкой плавно "
     "регулирует его."},
    {"The brush falloff: below 0 a broad, hard tip, above 0 a soft point. The brush cursor's inner ring shows where "
     "the brush works at half strength.",
     "Спад кисти: меньше 0 - широкий жесткий кончик, больше 0 - мягкая точка. Внутреннее кольцо "
     "курсора кисти показывает область половинной силы воздействия."},
    {"Off (the default): the triangle size follows the brush size on screen, as in Dynamic Topology. On: one size for "
     "the whole mesh, set by Detail. A preference (saved automatically).",
     "Выкл. (по умолчанию): размер треугольников зависит от размера кисти на экране, как в Dynamic "
     "Topology. Вкл.: единый размер для всей сетки, задаваемый параметром Detail. Настройка "
     "(сохраняется автоматически)."},
    {"Smooth remesh", "Smooth remesh"},
    {"How much Smooth (Shift) changes the topology while Dynamic is on. 100 (the default): it also simplifies, "
     "merging triangles toward twice the size. Lower: it remeshes less. 0: Smooth only smooths and the triangles "
     "stay as they are. A preference (saved automatically).",
     "Насколько кисть Smooth (Shift) меняет топологию при включенном режиме Dynamic. 100 (по "
     "умолчанию): также упрощает сетку, укрупняя треугольники почти вдвое. Меньшие значения: "
     "перестраивает меньше. 0: Smooth только сглаживает, а треугольники остаются без изменений. "
     "Настройка (сохраняется автоматически)."},
    {"The viewport's lens, as on a full-frame camera: short (15-35 mm) exaggerates perspective, long (85-300 mm) "
     "flattens it, which helps judge proportions. Saved with the project; Ctrl+click to type.",
     "Фокусное расстояние окна просмотра, как на полнокадровой камере: короткое (15-35 мм) усиливает "
     "перспективу, длинное (85-300 мм) уплощает ее, помогая оценивать пропорции. Сохраняется с "
     "проектом; Ctrl+клик для ввода."},
    {"Show the X / Y / Z directions in the corner of the canvas.",
     "Показывать направления X / Y / Z в углу холста."},
    {"View Figure", "View Figure"},
    {"Show a small shaded head in the corner of the canvas that turns with the view. Click it to look from the "
     "nearest side (front, back, left, right, top or bottom).",
     "Показывать в углу холста небольшую затененную голову, вращающуюся вместе с видом. Кликните по "
     "ней, чтобы взглянуть с ближайшей стороны (спереди, сзади, слева, справа, сверху или снизу)."},
    // Split view (SplitView.cpp)
    {"Split view", "Разделить вид"},
    {"Beside", "Рядом"},
    {"Below", "Снизу"},
    {"Swap views", "Поменять виды местами"},
    {"Single view", "Один вид"},
    {"Upper view", "Верхний вид"},
    {"Lower view", "Нижний вид"},
    {"One view, the whole canvas.", "Один вид на весь холст."},
    {"Two views side by side: left and right.", "Два вида рядом: слева и справа."},
    {"Two views one above the other.", "Два вида один над другим."},
    {"The two views trade places.", "Два вида меняются местами."},
    {"This view's direction: Free turns like any view; Front, Right and Top hold that side (orthographic), pan and zoom still work. The view under the pointer is the one you sculpt and turn in.", "Направление этого вида: Free вращается как обычный вид; Front, Right и Top фиксируют проекцию "
     "(ортогонально), панорамирование и зумирование продолжают работать. Вид под указателем - тот, в "
     "котором вы лепите и вращаете сцену."},
    {"A second live view of the scene beside this one (View > Split view: beside or below, and each view's direction). The view under the pointer is the one you sculpt and turn in; the other follows every stroke. Again: one view.", "Второй интерактивный вид сцены рядом с текущим (Вид > Split view: рядом или снизу, а также "
     "направление каждого вида). Вид под указателем - тот, в котором вы лепите и вращаете сцену; "
     "второй повторяет каждый мазок. Повторно: один вид."},
    {"Gizmo size", "Размер гизмо"},
    {"AI features are off (Preferences > AI): Relief, Inflate and Stamp work offline.",
     "Функции ИИ отключены (Настройки > AI): Relief, Inflate и Stamp работают автономно."},
    {"A sketch, concept, logo, photo or height map (or drop one on the window).",
     "Эскиз, концепт, логотип, фото или карта высот (или перетащите файл в окно)."},
    {"Light areas rise: logos, coins, emblems, height maps.",
     "Светлые участки выдавливаются: логотипы, монеты, эмблемы, карты высот."},
    {"Inflates the outline into a rounded blockout.", "Надувает контур в скругленную болванку."},
    {"Projects the image onto the model from this view as surface detail.",
     "Проецирует изображение на модель из этого вида как детализацию поверхности."},
    {"Integrations", "Интеграции"},
    {"Support", "Поддержка"},
    {"X-Ray", "X-Ray"},
    {"View resolution", "Разрешение вида"},
    {"Decimate leaves masked vertices where they are, so masked areas keep their triangles exactly; the rest is "
     "decimated around them.",
     "Decimate оставляет замаскированные вершины на месте, точно сохраняя треугольники в "
     "маскированных областях; остальная сетка упрощается вокруг них."},
    {"Remeshing in the background (with a painted texture: Auto UV of the new surface, then the texture projected "
     "onto it). The result replaces the Part when it's done.",
     "Перестроение сетки в фоновом режиме (с раскрашенной текстурой: Auto UV для новой поверхности, "
     "затем проецирование текстуры на нее). Результат заменяет Часть по завершении."},
    {"Tool > Remesh", "Инструмент > Remesh"},
    {"Cut", "Вырезать"},
    {"Selection Sets", "Наборы выделения"},
    {"Floor grid", "Сетка пола"},
    {"A faint grid on the floor the model stands on (its lowest point, Y up), fading into the distance: a "
     "reference for perspective and lining up Parts; the red and blue lines are the X and Z axes. It moves when "
     "a stroke or a move ends (Floor grid at Y=0 keeps it still). Off by default; saved automatically.",
     "Блеклая сетка на полу, на котором стоит модель (ее нижняя точка, Y вверх), растворяющаяся "
     "вдали: ориентир для перспективы и выравнивания Частей; красная и синяя линии - оси X и Z. "
     "Смещается по завершении мазка или перемещения (Floor grid at Y=0 оставляет ее неподвижной). По "
     "умолчанию выключено; сохраняется автоматически."},
    {"Show symmetry line", "Показывать линию симметрии"},
    {"Draw the line where each Symmetry plane (X, Y or Z; with Local, the Part's own) cuts the active Part, so you see where strokes mirror. Seen from the side a plane is a line. Off by default; saved automatically.",
     "Рисует линию, где каждая плоскость симметрии (X, Y или Z; при режиме «Локально»: плоскость самой Части) пересекает активную Часть, чтобы было видно, где отражаются мазки. Сбоку плоскость выглядит как линия. По умолчанию выключено; сохраняется автоматически."},
    {"Floor grid at Y=0", "Сетка пола на Y=0"},
    {"Keep the floor grid at world height zero (Y=0) instead of under the lowest point of the visible Parts: a "
     "fixed reference while you move Parts up and down or work on a base. Off by default (the grid follows the "
     "model); saved automatically.",
     "Удерживать сетку пола на нулевой мировой высоте (Y=0) вместо нижней точки видимых Частей: "
     "фиксированный ориентир при перемещении Частей вверх-вниз или работе над основанием. По "
     "умолчанию выключено (сетка следует за моделью); сохраняется автоматически."},
    {"Centre view on the pointer", "Центрировать вид по указателю"},
    {"Slide the view so the point under the pointer is in the middle, keeping the zoom and the angle; the view then "
     "turns about that point. Alt+middle click on the canvas does it in every key style (a drag still pans); this "
     "action does the same at the pointer when you press its key (no key by default: bind one in Preferences > Hotkeys).",
     "Сместить вид так, чтобы точка под указателем оказалась в центре, сохраняя зум и угол обзора; "
     "затем вид вращается вокруг этой точки. Alt+клик средней кнопкой на холсте выполняет это во всех "
     "стилях клавиш (перетаскивание по-прежнему панорамирует); это действие делает то же самое в "
     "позиции указателя при нажатии горячей клавиши (по умолчанию не назначена: настройте в Настройки "
     "> Hotkeys)."},
    {"Backface culling", "Отсечение нелицевых граней"},
    {"Don't draw the back faces of the model: faster on dense meshes, and you see through the openings of open meshes "
     "(a scan, a garment) instead of their inside. Brushes then work only on faces you can see. Off by default; "
     "saved automatically, projects keep their own.",
     "Не отображать обратные грани модели: ускоряет работу на плотных сетках и позволяет видеть "
     "сквозь отверстия открытых сеток (скан, одежда), а не их внутреннюю сторону. Кисти при этом "
     "действуют только на видимые грани. По умолчанию выключено; сохраняется автоматически, в "
     "проектах сохраняется собственное значение."},
    {"Radial Copies", "Радиальные копии"},
    {"How many copies radial symmetry makes of every stroke, turned evenly around the axis (2 to 64). With X, Y or Z "
     "on too, each mirror image gets its copies.",
     "Количество копий, создаваемых радиальной симметрией для каждого мазка с равномерным "
     "распределением вокруг оси (от 2 до 64). При включенных X, Y или Z каждое зеркальное отражение "
     "также копируется."},
