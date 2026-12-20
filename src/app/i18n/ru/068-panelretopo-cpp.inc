    // --- PanelRetopo.cpp (tools/i18n/coverage.py) ---
    {"Automatic quad retopology: rebuilds the Part as clean, all-quad topology whose edge loops follow the forms, close to Target Quads. Runs in the background (Cancel stops it); undoable. Then divide it and use Part > Project > Project Detail to bring the detail back.", "Автоматическая четырехугольная ретопология: перестраивает Часть в чистую сетку исключительно из "
     "четырехугольников, петли ребер которой повторяют формы, приближаясь к «Целевые "
     "четырехугольники». Выполняется в фоновом режиме (кнопка «Отмена» останавливает процесс); "
     "действие можно отменить. Затем подразделите ее и выберите Часть > Проецирование > Project "
     "Detail, чтобы вернуть детализацию."},
    {"The Quad Remesh Guides brush: drag on the model to draw a curve for Quad Remesh's edge loops to follow, around "
     "an eye, the mouth or a joint. A curve that ends where it started becomes a loop. Symmetry mirrors it; "
     "Alt+click a curve to delete it. Pick any brush to sculpt again.",
     "Кисть Quad Remesh Guides: проведите по модели, чтобы нарисовать направляющую кривую для петель "
     "ребер Quad Remesh вокруг глаза, рта или сустава. Замкнутая кривая образует петлю. Симметрия "
     "зеркально отражает ее; Alt+щелчок по кривой удаляет ее. Выберите любую кисть для возврата к "
     "лепке."},
    {"Delete the last Quad Remesh guide curve drawn (with its mirror copies).",
     "Удалить последнюю нарисованную направляющую кривую Quad Remesh (вместе с зеркальными копиями)."},
    {"Delete every Quad Remesh guide curve of this Part.", "Удалить все направляющие кривые Quad Remesh этой Части."},
    {"Project the shape and vertex paint of every other visible Part onto this one: each vertex moves along its "
     "normal to the nearest surface within Dist. The mask holds vertices back. Typical use: Quad Remesh a copy, "
     "divide it a few times, show the original, Project Detail.",
     "Спроецировать форму и покраску вершин всех остальных видимых Частей на данную: каждая вершина "
     "смещается вдоль своей нормали к ближайшей поверхности в пределах расстояния Dist. Маска "
     "удерживает вершины. Типичное использование: применить Quad Remesh к копии, подразделить ее "
     "несколько раз, показать оригинал и применить Project Detail."},
    {"After a stroke that stretched the surface (edges pulled to more than 1.6 times their length), the active Part is remeshed at the Resolution above in the background. Sculpting never waits: a stroke made meanwhile remeshes again. Each remesh is one undo step. A Part with subdivision levels asks first (Freeze Levels and Proceed); a painted texture is carried over (Keep Texture); not on a Part with sculpt layers.",
     "После мазка, растянувшего поверхность (ребра удлинились более чем в 1.6 раза), активная Часть перестраивается в фоновом режиме с указанным выше разрешением. Лепка не блокируется: мазок, сделанный во время перестроения, запускает новый ремеш. Каждое перестроение - отдельный шаг отмены. Часть с уровнями подразделения сначала запрашивает подтверждение (Freeze Levels и продолжить); нарисованная текстура переносится (Сохранять текстуру); не применяется к Части со слоями лепки."},
    {"Remeshing in the background. The result replaces the Part when it's done.",
     "Ретопология в фоновом режиме. Результат заменит Часть по завершении."},
    {"Stop Quad Remesh; the Part stays as it is.", "Остановить Quad Remesh; Часть останется без изменений."},
    {"Quad Remesh 2 (default): a curvature-aligned layout solved as one integer grid over the whole model, so poles "
     "appear only where the form needs them and edge loops run unbroken; open guide curves become exact edge loops. "
     "Legacy: the method of SculptForge 0.9 (more poles, a split look).",
     "Quad Remesh 2 (по умолчанию): разметка с выравниванием по кривизне, рассчитываемая как единая "
     "целочисленная сетка на всей модели, благодаря чему полюса появляются только там, где требует "
     "форма, а петли ребер непрерывны; разомкнутые направляющие становятся точными петлями ребер. "
     "Устаревший: метод SculptForge 0.9 (больше полюсов, фрагментированный вид)."},
    {"About how many quads Quad Remesh makes (Ctrl+click to type a number). 50% / 100% / 200% set it from the Part's current polygon count.", "Приблизительное количество четырехугольников, создаваемых Quad Remesh (Ctrl+щелчок для ввода "
     "числа). Кнопки 50% / 100% / 200% задают значение от текущего числа полигонов Части."},
    {"Target half the Part's current polygon count.", "Задать половину текущего числа полигонов Части."},
    {"Target the Part's current polygon count (to clean up topology without changing its density).",
     "Задать текущее число полигонов Части (для очистки топологии без изменения плотности)."},
    {"Target twice the Part's current polygon count.", "Задать удвоенное число полигонов Части."},
    {"0: quads all about the same size. Higher: smaller quads where the surface curves, bigger ones on flat areas "
     "(the count stays near the target).",
     "0: четырехугольники примерно одинакового размера. Выше: четырехугольники меньше на изгибах "
     "поверхности и больше на плоских участках (общее количество близко к целевому)."},
    {"Edge loops follow the face group borders exactly and the result keeps the face groups. Paint groups where you "
     "want loops (around the eyes, the mouth) to guide the flow.",
     "Петли ребер точно повторяют границы групп граней, а результат сохраняет группы граней. "
     "Нарисуйте группы в местах прохождения петель (вокруг глаз, рта), чтобы направить поток сетки."},
    {"Hard edges get an edge loop, so they stay sharp (Quad Remesh 2: faces meeting at more than about 60 degrees "
     "along a line at least a few quads long; legacy: more than 50 degrees).",
     "Острые ребра получают петлю ребер для сохранения четкости (Quad Remesh 2: грани сходятся под "
     "углом более 60 градусов вдоль линии длиной не менее нескольких четырехугольников; устаревший "
     "метод: более 50 градусов)."},
    {"Paint where you want density: red areas get up to 4 times the quads, blue areas down to a quarter, white is "
     "unchanged.",
     "Обозначьте цветом желаемую плотность: красные области получают до 4 раз больше "
     "четырехугольников, синие - до четырех раз меньше, белые остаются без изменений."},
    {"Keep the Part as it was, hidden, right below the new one (\"<name> Original\"), ready to Project Detail its "
     "detail back. Off: replace it (undo brings it back).",
     "Сохранить исходную Часть скрытой прямо под новой («<name> Original») для последующего возврата "
     "деталей через Project Detail. Если выключено: заменить ее (действие можно отменить)."},
    {"How clean the new topology is: poles are vertices with other than four edges (fewer is cleaner), corners off "
     "square measure how far quad corners are from 90 degrees, and the distance is how far the new surface strays "
     "from the sculpt (as a percentage of its size; Project Detail brings fine detail back).",
     "Степень чистоты новой топологии: полюса - это вершины с числом ребер, отличным от четырех (чем "
     "меньше, тем чище), отклонение углов показывает отличие углов четырехугольников от 90 градусов, "
     "а расстояние - насколько новая поверхность отклоняется от скульпта (в процентах от размера; "
     "Project Detail возвращает мелкие детали)."},
    {"How far around each guide curve the edge flow follows it: 0 = only the edge loop on the curve, 100 = about six "
     "quads to each side. The loop on the curve is always made.",
     "Зона влияния направляющей кривой на поток ребер: 0 = только петля ребер на самой кривой, 100 = "
     "примерно по шесть четырехугольников в каждую сторону. Петля на кривой создается всегда."},
    {"How far each vertex looks for the source surface, along its normal, as a fraction of the Part's size. Raise it "
     "if parts don't pick up the detail; lower it where surfaces are close together.",
     "Расстояние поиска исходной поверхности для каждой вершины вдоль ее нормали в долях размера "
     "Части. Увеличьте, если детали не переносятся; уменьшите в местах близкого расположения "
     "поверхностей."},
    {"Smooth the projected result this many times (softens noise from the source).",
     "Количество итераций сглаживания спроецированного результата (смягчает шум исходника)."},
    {"Where the source is found on both sides of a vertex, settle halfway between instead of on the nearest.",
     "Если исходная поверхность обнаружена с обеих сторон вершины, расположить посередине между ними, "
     "а не на ближайшей."},
    {"Project the shape (into the active sculpt layer).", "Спроецировать форму (в активный слой лепки)."},
    {"Vertex Paint", "Покраска вершин"},
    {"Project the vertex paint (into the active paint layer) when a source has any.",
     "Спроецировать покраску вершин (в активный слой рисования) при наличии на источнике."},
