    // --- PanelFace.cpp (tools/i18n/coverage.py) ---
    {"Give the active Part (a humanoid head, looking down +Z in the front view) the 52 Apple ARKit blend shapes as "
     "sculpt layers: eyeBlinkLeft, jawOpen, mouthSmileRight and the rest, fitted to this head's proportions. Then "
     "fix any of them by sculpting into its layer (Tool > Layers), test them with the presets below, export them as "
     "morph targets (GLB, USD, FBX, Blender) or drive them live from your phone. The landmarks you placed (at least "
     "3) guide the fit; otherwise it finds the face by itself. Eyes, teeth and tongue Parts (by name) and Parts on "
     "the face get the shapes they need. Running it again replaces the 52 layers (undo brings back the old ones and "
     "the fixes sculpted into them).",
     "Добавить активной Части (голова гуманоида, направленная по оси +Z на виде спереди) 52 формы "
     "смешивания Apple ARKit в виде слоев скульптинга: eyeBlinkLeft, jawOpen, mouthSmileRight и "
     "остальные, подогнанные под пропорции этой головы. Затем исправьте любую из них скульптованием в "
     "соответствующем слое (Инструмент > Layers), протестируйте с помощью предустановок ниже, "
     "экспортируйте как цели морфинга (GLB, USD, FBX, Blender) или управляйте ими в реальном времени "
     "с телефона. Расставленные вами ориентиры (минимум 3) направляют подгонку; в противном случае "
     "лицо определяется автоматически. Части глаз, зубов и языка (по имени) и Части на лице получают "
     "необходимые им формы. Повторный запуск заменяет эти 52 слоя (отмена возвращает старые слои и "
     "вылепленные в них исправления)."},
    {"Guide the fit for heads it gets wrong (stylised proportions, a turned head, a bust with big shoulders): click "
     "the eye corners, the nose tip, the mouth corners and the chin on the sculpt, in the order the canvas asks. "
     "Right and left are the character's own (its right eye is on your left in the front view). Click a dot again "
     "later to move it. 3 are enough to start; all 8 fit best. Auto places them all for you to check.",
     "Задайте ориентиры для нестандартных голов (стилизованные пропорции, повернутая голова, бюст с "
     "широкими плечами): укажите на скульпте углы глаз, кончик носа, углы рта и подбородок в порядке, "
     "указанном на холсте. Стороны («лево» и «право») относятся к персонажу (его правый глаз "
     "находится слева от вас при виде спереди). Повторный щелчок по точке позволяет переместить ее. "
     "Для начала достаточно 3; все 8 дают наилучшую посадку. «Авто» расставит все точки для проверки."},
    {"Find the landmarks automatically (the same fit Generate makes without landmarks) and show them, so you can "
     "check where the eye and mouth corners landed and move any that are off before generating.",
     "Найти ориентиры автоматически (то же приближение, что «Сгенерировать» создает без ориентиров) и "
     "показать их, чтобы проверить положение углов глаз и рта и скорректировать неточные перед "
     "генерацией."},
    {"Remove the landmarks: Generate then finds the face by itself.",
     "Удалить ориентиры: в этом случае «Сгенерировать» находит лицо самостоятельно."},
    {"Play a recorded face take on the facial shapes: the JSON frames the phone link records ({\"type\":\"face\", "
     "\"t\":ms, \"weights\":{...}} as an array, {\"frames\":[...]} or JSON Lines).",
     "Воспроизвести записанный дубль лица на формах лица: кадры JSON, записанные через подключение "
     "телефона ({\"type\":\"face\", \"t\":ms, \"weights\":{...}} в виде массива, {\"frames\":[...]} "
     "или JSON Lines)."},
    {"Play or pause the loaded take (it loops while Loop is on).",
     "Воспроизвести или приостановить загруженный дубль (зацикливается при включенном «Повтор»)."},
    {"Bake the loaded take into keyframes at 30 fps: Export GLB writes them as a glTF animation of the morph target "
     "weights, Export USD as time samples (Blender, Maya, Unreal, Omniverse play them). Saved with the project.",
     "Запечь загруженный дубль в ключевые кадры при 30 кадр/с: «Экспорт GLB» сохраняет их как "
     "анимацию glTF весов целей морфинга, «Экспорт USD» - как временные выборки (Blender, Maya, "
     "Unreal, Omniverse воспроизводят их). Сохраняется в проекте."},
    {"Remove the baked take, so exports are a still pose again.",
     "Удалить запеченный дубль, чтобы при экспорте снова выводилась статичная поза."},
    {"Auto: Left and Right shapes are made exact mirror images when the sculpt is symmetric about X = 0. On: always "
     "(asymmetric spots take the average). Off: each side as fitted.",
     "Авто: левые и правые формы становятся точными зеркальными копиями, если скульпт симметричен "
     "относительно X = 0. Вкл: всегда (для асимметричных участков берется среднее). Выкл: каждая "
     "сторона подгоняется отдельно."},
    {"Eyes (Parts named Eye...) turn for the eyeLook shapes, Teeth / Tongue follow the jaw below the bite (and "
     "tongueOut), and other Parts on the face (brows, lashes, a beard) follow the skin.",
     "Глаза (Части с именем Eye...) поворачиваются для форм eyeLook, Teeth / Tongue следуют за "
     "челюстью ниже прикуса (и tongueOut), а прочие Части на лице (брови, ресницы, борода) следуют за "
     "кожей."},
    {"How strongly the presets above are applied (click a preset again to see it).",
     "Степень применения указанных выше пресетов (щелкните по пресету еще раз, чтобы просмотреть его)."},
    {"This ARKit shape's weight (it drives the same-named layer on every Part). To fix the shape, select its layer in "
     "Tool > Layers, set the weight to 1 and sculpt.",
     "Вес этой формы ARKit (управляет одноименным слоем на каждой Части). Чтобы исправить форму, "
     "выберите ее слой в меню Инструмент > Слои, установите вес на 1 и выполните лепку."},
    {"Play the take again from the start when it ends.",
     "Воспроизводить дубль заново с начала после завершения."},
