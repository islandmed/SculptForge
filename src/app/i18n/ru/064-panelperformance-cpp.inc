    // --- PanelPerformance.cpp (tools/i18n/coverage.py) ---
    {"While you rotate, pan or zoom a big scene (over the hardware profile's motion proxy threshold, which the frame "
     "governor adjusts; 10 million triangles without a profile), draw a lighter version without antialiasing, so the "
     "view keeps up; it is full detail again as soon as the view stops.",
     "При вращении, панорамировании или масштабировании большой сцены (превышающей порог прокси "
     "движения аппаратного профиля, регулируемый регулятором кадров; 10 млн треугольников без "
     "профиля) отображается упрощенная версия без сглаживания для поддержания плавности; полная "
     "детализация возвращается сразу после остановки камеры."},
    {"Run brushes, normal and BVH updates and project saving on every core. Turn it off only to compare speeds or "
     "rule it out when troubleshooting: the results are the same either way.",
     "Использовать все ядра процессора для работы кистей, обновления нормалей и BVH, а также "
     "сохранения проекта. Отключайте только для сравнения скорости или при поиске неполадок: "
     "результат в обоих случаях одинаков."},
    {"Sculpt strokes work out the brush on their own thread while the view keeps drawing at full speed, and show the "
     "dabs still being worked out as a preview on the surface, with the cursor and the stroke's head drawn where the "
     "pen is about to be. On a heavy mesh the surface moves under the pen at once and lifting the pen is instant. "
     "The finished sculpt is exactly the same either way.",
     "Мазки лепки вычисляют воздействие кисти в отдельном потоке без снижения частоты кадров вида и "
     "отображают рассчитываемые оттиски как предпросмотр на поверхности, при этом курсор и начало "
     "мазка отображаются там, где окажется перо. На тяжелой сетке поверхность реагирует на перо без "
     "задержки, а отрыв пера происходит мгновенно. Итоговый результат лепки абсолютно одинаков в "
     "обоих случаях."},
    {"Experimental. The Move brush's drag is drawn by the graphics card from where the surface started, so it follows "
     "the pen at the view's frame rate whatever the mesh size; the move itself is applied once, exactly, when you "
     "lift the pen. Big drags on meshes of a million vertices or more always move this way; this turns it on for every mesh and size. Not "
     "with masks, hidden parts, sculpt layers, micro levels, Connected Only or View falloff (Move works as before "
     "there).",
     "Экспериментально. Перемещение кистью Move отрисовывается видеокартой из исходного положения "
     "поверхности, поэтому следует за пером с частотой кадров вида независимо от размера сетки; само "
     "перемещение точно применяется один раз при отрыве пера. Значительные деформации на сетках от "
     "миллиона вершин всегда работают так; данный параметр включает такой режим для любых сеток и "
     "размеров. Не работает с масками, скрытыми частями, слоями лепки, микроуровнями, Connected Only "
     "или спадом View (там Move работает как раньше)."},
    {"Experimental. On meshes of 2 million vertices or more, big brushes are worked out on their own thread; with "
     "this on, the dabs still being worked out are shown as a preview on the surface (as Predictive Strokes does), "
     "so the stroke stays under the pen. The finished sculpt is exactly the same either way.",
     "Экспериментально. На сетках от 2 млн вершин крупные кисти рассчитываются в отдельном потоке; "
     "при включении рассчитываемые оттиски отображаются в виде предпросмотра на поверхности (как в "
     "Predictive Strokes), поэтому мазок не отстает от пера. Итоговый результат лепки абсолютно "
     "одинаков в обоих случаях."},
    {"Experimental. While you sculpt, the changed part of the mesh goes to the graphics card through memory both can "
     "see, and the card copies it into place itself, instead of the driver copying it during the frame. The sculpt "
     "and the view are exactly the same either way; needs a driver with buffer storage (OpenGL 4.4).",
     "Экспериментально. Во время лепки измененная часть сетки передается видеокарте через общую "
     "память, и видеокарта сама копирует ее на место вместо копирования драйвером во время кадра. "
     "Результат лепки и вид абсолютно идентичны; требуется драйвер с поддержкой buffer storage "
     "(OpenGL 4.4)."},
    {"With Predictive Strokes: while you sculpt, the brush only moves the surface and shades the moved part from its "
     "facets; the smooth shading, the cavities and the rest are worked out once when you lift the pen. Lighter on "
     "laptops and on battery: the hardware profile turns it on there by itself (its Draft brushes setting); this "
     "turns it on everywhere. Brushes that follow the surface's direction (Inflate, the plane brushes) use its "
     "direction from the stroke's start, so the result can differ slightly from a full stroke.",
     "С функцией Predictive Strokes: во время лепки кисть только деформирует поверхность и затеняет "
     "смещенный участок по его граням; гладкое затенение, впадины и прочее вычисляются один раз при "
     "отрыве пера. Снижает нагрузку на ноутбуках и при работе от батареи: аппаратный профиль включает "
     "ее автоматически (параметр Draft brushes); эта опция включает режим везде. Кисти, следующие "
     "направлению поверхности (Inflate, плоские кисти), используют направление от начала мазка, "
     "поэтому результат может незначительно отличаться от обычного мазка."},
    {"Fast Big Brushes (Experimental)", "Быстрые крупные кисти (экспериментально)"},
    {"Experimental. Big brushes on dense meshes: a dab that reaches more than 150,000 vertices finds its plane from a "
     "sample of them and turns the shading along with the move it makes, and the dabs waiting for a frame are placed "
     "together in one pass. Every vertex still moves by the brush itself; the exact shading follows behind the brush "
     "and when you lift the pen. Small brushes, Smooth, Layer, Inflate, Nudge, Clay Block, alphas and masked areas "
     "are placed dab by dab as before. Try it on a heavy mesh and tell us how it feels.",
     "Экспериментально. Крупные кисти на плотных сетках: оттиск, затрагивающий более 150 000 вершин, "
     "определяет свою плоскость по их выборке и ориентирует затенение по направлению движения, а "
     "ожидающие кадра оттиски наносятся вместе за один проход. Каждая вершина по-прежнему смещается "
     "самой кистью; точное затенение обновляется вслед за кистью и при отрыве пера. Маленькие кисти, "
     "Smooth, Layer, Inflate, Nudge, Clay Block, альфа-карты и замаскированные области наносятся "
     "оттиск за оттиском, как раньше. Опробуйте на тяжелой сетке и поделитесь впечатлениями."},
    {"Samples per pixel in the 3D view: more smooths edges, fewer is faster on huge meshes.",
     "Выборок на пиксель в 3D-виде: большее значение сглаживает края, меньшее работает быстрее на "
     "огромных сетках."},
    {"Draw the 3D view at a share of the window's resolution and scale it up: 75% draws about half the pixels, 50% a "
     "quarter. For slow or integrated GPUs and big screens; Save Render stays sharp (#80).",
     "Отрисовывать 3D-вид в пониженном разрешении окна с последующим масштабированием: 75% "
     "отрисовывает примерно половину пикселей, 50% - четверть. Для медленных или встроенных видеокарт "
     "и больших экранов; «Сохранить рендер» сохраняет четкость (#80)."},
    {"What the last brush stroke cost, per dab (one step of the brush, all symmetry sides): finding and moving the "
     "vertices, updating their normals and the BVH (the picking structure), and sending the change to the GPU (per "
     "frame). Under 16 ms keeps up with a 60 Hz display.",
     "Затраты времени на последний мазок кисти на один оттиск (один шаг кисти, все стороны "
     "симметрии): поиск и перемещение вершин, обновление их нормалей и BVH (структуры выборки), а "
     "также отправка изменений на видеокарту (за кадр). Значение менее 16 мс укладывается в частоту "
     "обновления экрана 60 Гц."},
    {"What the scene holds: the meshes with their topology, the BVHs, the subdivision levels kept for stepping "
     "between them, the undo history (Edit keeps as much as free memory allows, dropping the oldest steps), painted textures with their "
     "layers and material channels (only painted 64x64 tiles of a channel use memory), and the GPU buffers of the "
     "visible Parts.",
     "Содержимое сцены: сетки с их топологией, структуры BVH, сохраненные уровни подразделения для "
     "переключения между ними, история отмены («Правка» хранит столько шагов, сколько позволяет "
     "свободная память, удаляя самые старые), нарисованные текстуры со слоями и каналами материалов "
     "(память занимают только окрашенные тайлы канала 64x64) и буферы видеокарты для видимых Частей."},
