    // --- Shell.cpp (tools/i18n/coverage.py) ---
    {"Brushes change the shape. Turn on Rgb to paint colour at the same time.",
     "Кисти изменяют форму. Включите Rgb, чтобы одновременно наносить цвет."},
    {"Paint colour without sculpting. Alt paints back to white, Shift still smooths.",
     "Наносить цвет без лепки. Alt возвращает белый цвет, Shift по-прежнему сглаживает."},
    {"Brushes add to the surface. Hold Alt to subtract for one stroke.",
     "Кисти добавляют объем к поверхности. Удерживайте Alt, чтобы вычесть объем на один мазок."},
    {"Sub", "Sub"},
    {"Brushes subtract from the surface. Hold Alt to add for one stroke.",
     "Кисти вычитают объем из поверхности. Удерживайте Alt, чтобы добавить объем на один мазок."},
    {"Dynamic topology: brushes add triangles where they need detail and remove them where they don't, so you can "
     "pull out horns or fingers without stretching. Detail sets how small the triangles get; zoom in or shrink the "
     "brush for finer ones. Needs a mesh without subdivision levels; quads under the brush become triangles; UVs and the "
     "painted texture are kept.",
     "Динамическая топология: кисти добавляют треугольники там, где нужна детализация, и удаляют там, "
     "где она не нужна, позволяя вытягивать рога или пальцы без растяжения. Detail задает минимальный "
     "размер треугольников; приблизьте вид или уменьшите кисть для более мелких деталей. Требуется "
     "сетка без уровней подразделения; четырехугольники под кистью превращаются в треугольники; UV и "
     "нарисованная текстура сохраняются."},
    {"Lit Sphere shading (the default): the chosen material sphere or the studio lights, made for reading forms while "
     "sculpting.",
     "Затенение Lit Sphere (по умолчанию): выбранная сфера материала или студийные источники света, "
     "предназначенные для восприятия формы во время лепки."},
    {"PBR shading: the texture's material channels (base colour, roughness, metallic, normal, height, AO, emissive) "
     "lit by an environment, as a game engine or renderer shows them. Meshes without a material use the roughness "
     "and metallic set here.",
     "Затенение PBR: каналы материала текстуры (базовый цвет, шероховатость, металличность, нормали, "
     "высота, AO, свечение), освещенные окружением так, как их отображает игровой движок или "
     "рендерер. Сетки без материала используют заданные здесь значения шероховатости и металличности."},
    {"Smooth", "Сгладить"},
    {"Smooth shading (the default): normals blend across polygons, so the surface reads as one form.",
     "Гладкое затенение (по умолчанию): нормали сглаживаются между полигонами, благодаря чему "
     "поверхность воспринимается единой формой."},
    {"Flat shading: every polygon shows its own face, so the mesh's structure and each stroke's effect on it read "
     "clearly. Parts set to Smooth or Flat keep their own. A preference, saved automatically.",
     "Плоское затенение: каждый полигон отображает собственную грань, поэтому структура сетки и "
     "влияние каждого мазка на нее хорошо различимы. Части с настройкой Smooth или Flat сохраняют "
     "свои параметры. Настройка, сохраняется автоматически."},
    {"The view's background is the charcoal radial gradient (the default).",
     "Фон вида представляет собой радиальный градиент цвета древесного угля (по умолчанию)."},
    {"The view's background is one solid colour (pick it below), without the gradient. A preference, saved "
     "automatically; projects keep their own.",
     "Фон вида представляет собой один сплошной цвет (выберите ниже) без градиента. Настройка, "
     "сохраняется автоматически; в проектах сохраняются собственные параметры."},
    {"Fill the screen with SculptForge (again: back to a window).",
     "Развернуть SculptForge на весь экран (повторно: возврат в окно)."},
    {"Show the Gaussian splat capture.", "Показать захват Gaussian splat."},
    {"Show only the active Part (again: show the others).",
     "Показать только активную Часть (повторно: показать остальные)."},
    {"Drag on this button to pan the view (or Alt+drag the background).",
     "Перетащите эту кнопку для панорамирования вида (или Alt+перетаскивание по фону)."},
    {"Drag up and down on this button to zoom (or use the mouse wheel).",
     "Перетащите эту кнопку вверх или вниз для масштабирования (или используйте колесо мыши)."},
    {"Drag on this button to orbit the view (or drag the background).",
     "Перетащите эту кнопку для вращения вида (или перетащите по фону)."},
    {"Add a model file as a new Part.", "Добавить файл модели как новую Часть."},
    {"Save the visible Parts as Wavefront OBJ.", "Сохранить видимые Части как Wavefront OBJ."},
    {"One GLB per level of detail.", "Один GLB на каждый уровень детализации."},
    {"OpenUSD for Apple, Omniverse and film pipelines.", "OpenUSD для Apple, Omniverse и процессов кинопроизводства."},
    {"FBX sized and named for Unreal Engine, with LODs.", "FBX с размерами и именами для Unreal Engine, с LOD."},
    {"Save the visible Parts as a plain FBX: UVs, layers as blend shapes, the painted texture beside it; no LODs.",
     "Сохраняет видимые Parts как обычный FBX: UV, слои как blend shapes, нарисованная текстура рядом; без LOD."},
    {"Save the Gaussian splats (PLY, glTF or USD).", "Сохранить Gaussian splats (PLY, glTF или USD)."},
    {"Close SculptForge (asks to save changes first).", "Закрыть SculptForge (сначала запрашивает сохранение изменений)."},
    {"Rebuild as an even surface: merges parts, fixes scans and generated models. Gaps under about a voxel close; wider gaps stay open, so run Fill Holes first (Solidify for a flat shell).",
     "Перестроить в равномерную поверхность: объединяет части, исправляет сканы и сгенерированные модели. Зазоры меньше примерно одного вокселя закрываются; более широкие остаются открытыми, поэтому сначала выполните «Заполнить отверстия» (Solidify для плоской оболочки)."},
    {"Remesh the active Part at the Voxel Remesh resolution, in the background (on by default in the SculptForge layout, off in Classic; Tool > Remesh > Quick Remesh switches it).",
     "Перестроить сетку активной Части с разрешением Voxel Remesh в фоновом режиме (по умолчанию включено в раскладке SculptForge, выключено в Classic; переключается через Tool > Remesh > Quick Remesh)."},
    {"Quick Remesh (hold and drag)", "Quick Remesh (удерживайте и перетащите)"},
    {"Hold this key and click or drag on the background to remesh the active Part; hold it and drag on the model to refresh only the stretched triangles under the brush at the Part's detail (on by default in the SculptForge layout, off in Classic; Tool > Remesh > Quick Remesh switches it).",
     "Удерживайте эту клавишу и кликните или перетащите по фону, чтобы перестроить сетку активной Части; удерживайте ее и перетащите по модели, чтобы обновить только растянутые треугольники под кистью с детализацией Части (по умолчанию включено в раскладке SculptForge, выключено в Classic; переключается через Tool > Remesh > Quick Remesh)."},
    {"Turn the sculpt into Gaussian splats.", "Преобразовать скульпт в Gaussian splats."},
    {"Tap or click the model to take its colour as the paint colour, then go on with the same brush. Works with touch, pen and mouse. With a mouse, C over the model does the same without the button.",
     "Коснитесь модели или щёлкните по ней, чтобы взять её цвет как цвет рисования, и продолжайте той же кистью. Работает с касанием, пером и мышью. С мышью клавиша C над моделью делает то же самое без кнопки."},
    {"Fill the unmasked area with the colour.", "Залить немаскированную область цветом."},
    {"Hide or show the shelves and trays around the canvas.",
     "Скрыть или показать полки и панели вокруг холста."},
    {"Clean view", "Чистый вид"},
    {"Fullscreen with only the 3D view: no menu bar, shelves, trays or status bar (again, or Esc: back).",
     "Полноэкранный режим только с 3D-видом: без строки меню, полок, панелей или строки состояния "
     "(повторно или Esc: назад)."},
    {"Press %s to leave Clean view", "Нажмите %s, чтобы выйти из режима «Чистый вид»"},
    {"Hide all panels",
     "Скрыть все панели"},
    {"Show all panels",
     "Показать все панели"},
    {"Press %s to bring the panels back",
     "Нажмите %s, чтобы вернуть панели"},
    {"Hide every shelf, tray and edge grabber for a clean workspace; the menu bar stays. The same key (or View > Show all panels) brings them back as they were.",
     "Скрывает все полки, панели и края-ручки для чистого рабочего пространства; строка меню остаётся. Та же клавиша (или Вид > Показать все панели) возвращает их как были."},
    {"Bring every shelf, tray and edge grabber back as they were (Shift+Tab does the same).",
     "Возвращает все полки, панели и края-ручки как были (Shift+Tab делает то же самое)."},
    {"Tap with four fingers to leave Clean view", "Коснитесь четырьмя пальцами, чтобы выйти из режима «Чистый вид»"},
    {"Show or hide the palette bar under the title.", "Показать или скрыть панель палитр под заголовком."},
    {"Open or close the left tray (or click its divider).",
     "Открыть или закрыть левую панель (или нажмите на ее разделитель)."},
    {"Open or close the right tray (or click its divider).",
     "Открыть или закрыть правую панель (или нажмите на ее разделитель)."},
    {"Menus by task (File, Edit, Sculpt, Paint, Mesh, View, Render, Help), a status bar and a one-row tool shelf.",
     "Меню по задачам (File, Edit, Sculpt, Paint, Mesh, View, Render, Help), строка состояния и "
     "однорядная полка инструментов."},
    {"The alphabetical palette bar and the two-row top shelf, as experienced sculptors expect.",
     "Алфавитная панель палитр и двухрядная верхняя полка, привычные опытным скульпторам."},
    {"Palettes", "Палитры"},
