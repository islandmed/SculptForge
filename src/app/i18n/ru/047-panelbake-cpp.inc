    // --- PanelBake.cpp (tools/i18n/coverage.py) ---
    {"Bake the chosen maps from the source Part(s), or this Part's own top subdivision or micro level, onto its UVs, "
     "in the background. Maps are saved as PNGs (displacement also as a 32-bit EXR, position as a 16-bit PNG) in the "
     "output folder, one set per UDIM tile when the UVs use them, and the normal map shows on the model.",
     "Запечь выбранные карты с исходных Частей или с верхнего уровня подразделения либо микроуровня "
     "этой Части на ее UV в фоновом режиме. Карты сохраняются в формате PNG (displacement также как "
     "32-битный EXR, position как 16-битный PNG) в папку вывода, по одному набору на каждый "
     "UDIM-тайл, если используются UV, а карта нормалей отображается на модели."},
    {"Stop the bake that is running. Nothing is written.", "Остановить текущее запекание. Ничего не записывается."},
    {"Show the baked tangent-space normal map on the low-poly in the viewport (decoded with the same MikkTSpace "
     "tangents a game engine uses), to check it against the high-poly. Turn it off to see the bare low-poly.",
     "Показать запеченную карту нормалей в касательном пространстве на low-poly в окне просмотра "
     "(декодированную с теми же касательными MikkTSpace, что и в игровом движке) для сравнения с "
     "high-poly. Отключите, чтобы видеть исходную low-poly."},
    {"Open the folder the last bake wrote its maps to.",
     "Открыть папку, в которую были сохранены карты последнего запекания."},
    {"Choose the folder baked maps are written to. Empty: beside your last export, else the project's folder, else "
     "Bakes in your library folder.",
     "Выберите папку для сохранения запеченных карт. Если не указана: рядом с последним экспортом, "
     "иначе в папку проекта, иначе в Bakes в папке библиотеки."},
    {"Maps are baked onto the active Part's UVs: make the low-poly active (it needs UVs from import or from Auto UV "
     "in Tool > Texture Image), and keep the high-poly Part(s) visible.",
     "Карты запекаются на UV активной Части: сделайте low-poly активной (требуются UV из импорта или "
     "Auto UV в Инструмент > Texture Image) и оставьте high-poly Части видимыми."},
    {"The high-poly to bake from: one Part, or every visible Part except the active one (the low-poly), or this "
     "Part's own top subdivision level baked onto its lowest level, or its micro level baked onto its base. Hidden "
     "faces of the source are ignored. UVs outside 0..1 bake as UDIM tiles (name.1001.png, ...).",
     "High-poly для запекания: одна Часть или все видимые Части, кроме активной (low-poly), либо "
     "запекание верхнего уровня подразделения этой Части на ее нижний уровень, либо ее микроуровня на "
     "базовый. Скрытые грани источника игнорируются. UV за пределами 0..1 запекаются как UDIM-тайлы "
     "(name.1001.png, ...)."},
    {"Width and height of the maps: 1K, 2K (the default), 4K or 8K. Bake time and memory grow with the area (an 8K "
     "bake holds about 200 MB per map while it runs).",
     "Ширина и высота карт: 1K, 2K (по умолчанию), 4K или 8K. Время запекания и расход памяти растут "
     "с площадью (при запекании 8K требуется около 200 МБ на карту во время работы)."},
    {"AA %.0fx", "AA %.0fx"},
    {"Supersampling: n x n rays per texel, averaged. 1 is fastest; 2 (the default) gives clean edges; 4 costs 16 rays "
     "per texel.",
     "Суперсэмплинг: n x n лучей на тексель, с усреднением. 1 - самый быстрый; 2 (по умолчанию) дает "
     "четкие края; 4 требует 16 лучей на тексель."},
    {"Measure how far the high-poly lies in front of and behind the low-poly before baking, and cast rays just that "
     "far. Turn it off to set Front and Rear yourself (e.g. when rays hit a nearby part).",
     "Измерить расстояние high-poly спереди и сзади low-poly перед запеканием и пускать лучи точно на "
     "эту глубину. Отключите, чтобы задать Front и Rear вручную (например, если лучи задевают "
     "соседнюю часть)."},
    {"How far in front of the low-poly rays start, as a percentage of the model's size (its bounding-box diagonal). "
     "Raise it when details that stick out come out flat or missing.",
     "Начальная точка пуска лучей перед low-poly в процентах от размера модели (диагонали габаритного "
     "контейнера). Увеличьте, если выступающие детали получаются плоскими или отсутствуют."},
    {"How far behind the low-poly rays look, as a percentage of the model's size. Raise it when carved detail is "
     "missing; lower it when rays reach the far side of thin parts.",
     "Глубина поиска лучей позади low-poly в процентах от размера модели. Увеличьте, если отсутствуют "
     "вырезанные детали; уменьшите, если лучи достают до противоположной стороны тонких деталей."},
    {"Texels filled around each UV island with the island's edge colours, so seams don't show once the maps are "
     "mipmapped in an engine. 8 is plenty for 2K; use more for 4K and 8K.",
     "Тексели вокруг каждого UV-острова, заполненные цветами его краев, чтобы швы не были видны при "
     "создании mip-уровней в движке. 8 вполне достаточно для 2K; используйте больше для 4K и 8K."},
    {"OpenGL (green up) suits Blender, Unity, Godot and Substance. DirectX (green down) is Unreal's native "
     "convention; Send to Unreal flips an OpenGL map on import, so either works there.",
     "OpenGL (зеленый вверх) подходит для Blender, Unity, Godot и Substance. DirectX (зеленый вниз) - "
     "стандарт для Unreal; функция Send to Unreal инвертирует карту OpenGL при импорте, поэтому "
     "подходят оба варианта."},
    {"Rays per texel for ambient occlusion: more is smoother and slower.",
     "Лучей на тексель для Ambient Occlusion: большее число дает более гладкий результат, но работает "
     "медленнее."},
    {"How far away geometry still occludes, as a percentage of the model's size. Short: only creases darken. Long: "
     "whole cavities and the insides of shapes darken too.",
     "Расстояние, на котором геометрия создает затенение, в процентах от размера модели. Малое: "
     "затемняются только складки. Большое: затемняются также целые впадины и внутренние части форм."},
    {"Where the maps are written, as <Part>_normal.png, _ao.png, _displacement.png (+ .exr) and so on. Empty: beside "
     "your last export, else the project's folder, else Bakes in your library folder.",
     "Куда сохраняются карты в виде <Part>_normal.png, _ao.png, _displacement.png (+ .exr) и т. д. "
     "Если пусто: рядом с последним экспортом, иначе в папку проекта, иначе в Bakes в папке "
     "библиотеки."},
    {"Also write the displacement as a 32-bit float OpenEXR in world units (for renderers that take real distances). "
     "The 16-bit PNG is always written.",
     "Также сохранять displacement как 32-битный OpenEXR с плавающей точкой в мировых единицах (для "
     "рендереров, принимающих реальные расстояния). 16-битный PNG записывается всегда."},
    {"Baking on every core in the background; you can keep working.",
     "Запекание на всех ядрах в фоновом режиме; вы можете продолжать работу."},
