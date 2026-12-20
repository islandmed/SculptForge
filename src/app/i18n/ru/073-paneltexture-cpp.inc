    // --- PanelTexture.cpp (tools/i18n/coverage.py) ---
    {"Paint into the vertices (vertex paint): the colour resolution is the mesh's. Shown when the Part has a texture "
     "(Tool > Texture Image).",
     "Рисовать по вершинам (покраска вершин): разрешение цвета определяется сеткой. Отображается, "
     "когда у Части есть текстура (Инструмент > Texture Image)."},
    {"Paint into the Part's texture: the colour resolution comes from the texture, not the mesh. The Paint brush, Rgb "
     "sculpting, fills and Paint Layers all work on it.",
     "Рисовать в текстуру Части: разрешение цвета берется из текстуры, а не из сетки. Кисть Paint, "
     "Rgb-скульптинг, заливки и Paint Layers работают с ней."},
    {"Start texture painting: give the Part a texture (the size chosen in Tool > Texture Image, 2K by default) so paint "
     "goes into texels instead of vertices, and the detail comes from the texture, not the mesh. Without UVs, Auto "
     "UV unwraps the model first (in the background, with its progress in the status bar).",
     "Начать рисование по текстуре: назначить Части текстуру (размер выбирается в Инструмент > "
     "Texture Image, по умолчанию 2K), чтобы краска наносилась на тексели, а не на вершины, и "
     "детализация шла от текстуры, а не от сетки. Если UV отсутствуют, Auto UV сначала развернет "
     "модель (в фоновом режиме, с отображением прогресса в строке состояния)."},
    {"Show the painted texture on the model (multiplied over the material, like vertex paint).",
     "Показать нарисованную текстуру на модели (умножается на материал, как покраска вершин)."},
    {"Unwrap the Part automatically: cut it into UV islands and pack them, so any sculpt can carry a texture. "
     "Replaces existing UVs (undoable). Runs in the background; big meshes can take a minute or more.",
     "Развернуть Часть автоматически: разрезать ее на UV-островки и упаковать их, чтобы любой скульпт "
     "мог содержать текстуру. Заменяет существующие UV (можно отменить). Выполняется в фоне; для "
     "больших сеток может потребоваться минута или больше."},
    {"Give the Part a texture of the chosen size to paint into (white). Needs UVs: Auto UV makes them. Replaces an "
     "existing texture (undoable).",
     "Назначить Части текстуру выбранного размера для рисования (белую). Требуются UV: Auto UV "
     "создаст их. Заменяет существующую текстуру (можно отменить)."},
    {"Show the texture with the UV layout drawn over it, below these buttons.",
     "Показать текстуру с наложенной UV-разверткой под этими кнопками."},
    {"Bake the vertex paint (all paint layers) into the active texture layer. Makes a 2K texture if there is none.",
     "Запечь покраску вершин (все слои краски) в активный слой текстуры. Создает текстуру 2K, если ее нет."},
    {"Copy the texture into the vertex paint of every vertex (detail finer than the mesh is lost).",
     "Скопировать текстуру в покраску вершин каждой вершины (детали мельче шага сетки теряются)."},
    {"Save the texture (every visible layer composited) as a PNG image.",
     "Сохранить текстуру (композиция всех видимых слоев) как изображение PNG."},
    {"Load an image as the Part's texture (replacing its layers; undoable).",
     "Загрузить изображение как текстуру Части (с заменой ее слоев; можно отменить)."},
    {"Remove the Part's texture (undoable). Painting goes back to the vertices.",
     "Удалить текстуру Части (можно отменить). Рисование вернется к вершинам."},
    {"Voxel Remesh and Quad Remesh keep a painted texture: the new mesh gets Auto UVs and the texture (every layer) "
     "is projected onto it from the old surface, in the same undo step. Off: the texture is dropped. Merging Parts "
     "keeps textures too. Shown under Remesh and Quad Remesh when the Part has a texture.",
     "Voxel Remesh и Quad Remesh сохраняют нарисованную текстуру: новая сетка получает Auto UV, и "
     "текстура (все слои) проецируется на нее со старой поверхности в том же шаге отмены. Откл.: "
     "текстура сбрасывается. Слияние Частей также сохраняет текстуры. Отображается под Remesh и Quad "
     "Remesh, когда у Части есть текстура."},
    {"Keep the painted texture: the new mesh gets Auto UVs and the texture (every layer) is projected onto it from "
     "the old surface, in the same undo step (it adds the Auto UV time). Off: the texture is dropped. Scripts: "
     "keep_texture=false.",
     "Сохранять нарисованную текстуру: новая сетка получает Auto UV, и текстура (все слои) "
     "проецируется на нее со старой поверхности в том же шаге отмены (добавляет время на Auto UV). "
     "Откл.: текстура сбрасывается. Скрипты: keep_texture=false."},
    {"Unwrapping the Part in the background; you can keep working.",
     "Развертка Части в фоновом режиме; вы можете продолжать работу."},
    {"Size of a new texture: 1K, 2K (the default), 4K or 8K texels square. Bigger holds finer paint and uses more "
     "memory (8K: 256 MB per layer).",
     "Размер новой текстуры: 1K, 2K (по умолчанию), 4K или 8K квадратных текселей. Больший размер "
     "вмещает более тонкий рисунок и использует больше памяти (8K: 256 MB на слой)."},
    {"The texture with the Part's UV layout over it (island borders on big meshes). Paint on the model; the texture "
     "fills in here.",
     "Текстура с наложенной UV-разверткой Части (границы островков на больших сетках). Рисуйте на "
     "модели; текстура заполняется здесь."},
