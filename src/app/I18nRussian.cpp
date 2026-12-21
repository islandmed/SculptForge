// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// The Russian interface (Русский). The English text is the key (I18n.h); a label without an entry stays in English.
// First pass machine-translated and critiqued, native review wanted: corrections welcome (a pull request or an issue).
//
// Conventions:
//   - Names of tools, brushes and products stay in English: Quad Remesh, Forge Spheres, Lit Sphere, Splats, Clay Block and
//     every other brush, VDM, Alpha, Bridge. Generic words are translated: Часть (Part), Библиотека (Library), Покраска
//     вершин (Vertex Paint), Группы граней (Face Groups), Настройки (Preferences), Отменить (undo), Мазок (stroke).
//   - Sentences and tooltips use the polite impersonal or "вы" imperative ("Выберите", "Перетащите"); buttons and labels are
//     short nouns or infinitives, sentence case like the English, no final period.
//   - The app cannot choose a plural form for a number, so a count is worded without agreement ("Частей: %d").
//   - ASCII quotes, hyphens and three dots; "е" for "ё"; Cyrillic comes from the bundled Inter (no extra font).
//   - printf conversions (%d, %.1f, %s, %%) stay in the same order: tests check every entry.
// Keep the entries in the Spanish table's order, one entry per English text.
#include "app/I18n.h"

#include <iterator>

namespace sf::i18n {

namespace {

constexpr Entry kRussian[] = {
    // --- Palettes (the palette bar) and their sub-palettes ---
    {"Alpha", "Alpha"},
    {"Brush", "Кисть"},
    {"Color", "Цвет"},
    {"Draw", "Рисование"},
    {"Edit", "Правка"},
    {"File", "Файл"},
    {"Generate", "Сгенерировать"},
    {"Help", "Справка"},
    {"Material", "Материал"},
    {"Preferences", "Настройки"},
    {"Render", "Рендер"},
    {"Script", "Скрипт"},
    {"Splats", "Splats"},
    {"Stroke", "Мазок"},
    {"Tool", "Инструмент"},
    {"Transform", "Трансформация"},
    // The SculptForge layout's task menus and their sections (Palettes.cpp taskMenus), Preferences > Interface > Look.
    {"Mesh", "Сетка"},
    {"View", "Вид"},
    {"Draw & Tablet", "Рисование и планшет"},
    {"Symmetry & Gizmo", "Симметрия и гизмо"},
    {"Vertex Paint & Color", "Покраска вершин и цвет"},
    {"Parts & Geometry", "Части и геометрия"},
    {"Materials", "Материалы"},
    {"Gaussian Splats", "Gaussian Splats"},
    {"Look", "Внешний вид"},
    {"Colours:", "Цвета:"},
    {"Monochrome", "Монохромный"},
    {"Grey only, no hue: the accent is white. Warnings and deletes keep their red.", "Только серый, без цветового тона: акцент белый. Предупреждения и удаление остаются красными."},
    {"Your own accent, panel and text colours in place of the look's scheme, in every look and both layouts. The other colours (borders, buttons, hovers) are worked out from the panel and the text.",
     "Собственные цвета акцента, панели и текста вместо схемы оформления, в любом оформлении и обеих раскладках. Остальные цвета (границы, кнопки, наведение) вычисляются из цветов панели и текста."},
    {"Custom colours", "Свои цвета"},
    {"Accent", "Акцент"},
    {"Panel", "Панель"},
    {"Text", "Текст"},
    {"Reset colours", "Сбросить цвета"},
    {"Text on the panel is below WCAG AA (4.5:1): small labels will be hard to read.", "Контраст текста на панели ниже WCAG AA (4.5:1): мелкие подписи будет трудно читать."},
    {"Accent on the panel is below WCAG AA (3:1): the current tool and focus will be hard to see.", "Контраст акцента на панели ниже WCAG AA (3:1): текущий инструмент и фокус будет трудно заметить."},
    {"Match my desktop theme", "Под тему рабочего стола"},
    {"Uses your Omarchy theme's colours when Omarchy is installed", "Использует цвета вашей темы Omarchy, если установлена Omarchy"},
    {"Green", "Зеленый"},
    {"Amber", "Янтарный"},
    {"Scanlines & glow", "Строки развертки и свечение"},
    {"Classic", "Классика"},
    {"AI brush provider", "Поставщик ИИ-кисти"},
    {"Autosave", "Автосохранение"},
    {"Bake", "Запечь"},
    {"Saving & Layouts", "Сохранение и раскладки"},
    {"Reshape", "Изменить форму"},
    {"Display", "Отображение"},
    {"Viewport Look", "Вид окна просмотра"},
    {"Make Shell", "Создать оболочку"},
    {"Export", "Экспорт"},
    {"Facial Shapes", "Формы лица"},
    {"Geometry", "Геометрия"},
    {"Hotkeys", "Горячие клавиши"},
    {"Input", "Ввод"},
    {"Interface", "Интерфейс"},
    {"Kelvinlet & Capture", "Kelvinlet и захват"},
    {"Layers", "Слои"},
    {"Library", "Библиотека"},
    {"Masking", "Маскирование"},
    {"Paint Layers", "Слои покраски"},
    {"Performance", "Производительность"},
    {"Face Groups", "Группы граней"},
    {"Remesh", "Ремеш"},
    {"Part", "Часть"},
    {"Parts", "Части"},
    {"Tablet", "Планшет"},
    {"Texture Image", "Изображение текстуры"},
    // --- Garments: Tool > Garments and the Pattern window (PanelGarments.cpp) ---
    {"%.1f x %.1f cm, %.0f cm2", "%.1f x %.1f см, %.0f см2"},
    {"%.1f, %.1f cm", "%.1f, %.1f см"},
    {"%.1f, %.1f cm   %s: %.1f cm (Alt+click adds a point, C curves it)", "%.1f, %.1f см   %s: %.1f см (Alt+клик добавляет точку, C скругляет ее)"},
    {"%s: %.1f cm", "%s: %.1f см"},
    {"%d panels, %d seams", "Панелей: %d, швов: %d"},
    {"A mirrored copy of the selected panel (the other sleeve) beside it, with no seams.", "Зеркальная копия выбранной панели (второй рукав) рядом без швов."},
    {"Add a 40 x 30 cm rectangle panel, ready to reshape.", "Добавить прямоугольную панель 40 x 30 см, готовую к изменению формы."},
    {"Add panels from an SVG: every closed shape, at the file's real size.", "Добавить панели из SVG: каждый замкнутый контур в реальном размере файла."},
    {"Copy the selected panel beside it (Ctrl+D over the window).", "Скопировать выбранную панель рядом (Ctrl+D над окном)."},
    {"Delete Panel", "Удалить панель"},
    {"Distance between the cloth's particles: smaller makes finer folds and drapes slower.", "Расстояние между частицами ткани: меньшее значение дает более мелкие складки и замедляет драпировку."},
    {"Drag points to reshape, Alt+click an edge to add one, Delete removes it", "Перетащите точки для изменения формы, Alt+клик по ребру добавляет точку, Delete удаляет ее"},
    {"Dragged points land on the 5 mm grid and on other panels' points. Ctrl drags freely.", "Перетаскиваемые точки привязываются к сетке 5 мм и точкам других панелей. Ctrl перемещает свободно."},
    {"Export DXF", "Экспорт DXF"},
    {"Export SVG", "Экспорт SVG"},
    {"Fit every panel in the view (F over it).", "Уместить все панели в виде (F над окном)."},
    {"Flip the selected panel left to right in place.", "Отразить выбранную панель слева направо на месте."},
    {"Garment fabric", "Ткань одежды"},
    {"Garments", "Одежда"},
    {"How the cloth stretches, bends and weighs.", "Растяжение, изгиб и вес ткани."},
    {"Import SVG", "Импорт SVG"},
    {"Mirror Copy", "Зеркальная копия"},
    {"A linked copy of the active Part standing as its mirror image across the X, Y or Z plane. Sculpt either and both change; move either and the other moves mirrored. Apply makes it real geometry.",
     "Связанная копия активной части, зеркальное отражение относительно плоскости X, Y или Z. Лепите любую, и меняются обе; двигайте любую, и другая двигается зеркально. Применить превращает её в настоящую геометрию."},
    {"World centre",
     "Центр мира"},
    {"Part centre",
     "Центр части"},
    {"Make this copy real geometry: its own mesh, mirrored, no longer following. It can't be undone as a step; Make Unique lets go but keeps the mirrored place.",
     "Делает копию настоящей геометрией: собственная сетка, отражённая, больше не следует за частью. Нельзя отменить как один шаг; Сделать отдельным отвязывает, но сохраняет зеркальное положение."},
    {"Mirror copy across the %s plane",
     "Зеркальная копия относительно плоскости %s"},
    {"%s plane",
     "Плоскость %s"},
    {"Mirrors %s",
     "Отражает %s"},
    {"Follow",
     "Следовать"},
    {"Re-mirror",
     "Переотразить"},
    {"Ticked: move or turn either Part and the other goes mirrored. Untick to pose the copy on its own; sculpting still changes both, and Symmetry > Local still mirrors about the Part's own centre and axes.",
     "Включено: при перемещении или повороте одной части другая движется зеркально. Снимите флажок, чтобы позиционировать копию отдельно; лепка по-прежнему меняет обе, а Симметрия > Локально всё так же отражает относительно собственного центра и осей части."},
    {"Snap the copy back to the mirrored place of its Part and follow it again. Ctrl+Z undoes it.",
     "Вернуть копию в зеркальное положение относительно её части и снова включить следование. Ctrl+Z отменяет действие."},
    {"Where the mirror plane goes: through the world's centre (0, 0, 0), or through the middle of this Part.",
     "Где проходит плоскость отражения: через центр мира (0, 0, 0) или через середину этой части."},
    {"No pattern yet", "Выкройки пока нет"},
    {"No pattern yet: start from a T-shirt, add a rectangle or import an SVG", "Выкройки пока нет: начните с футболки, добавьте прямоугольник или импортируйте SVG"},
    {"Open the Pattern window: the garment's panels flat at real size. Drag points and curve handles, sew edges together, import and export SVG.", "Открыть окно выкройки: плоские панели одежды в реальном размере. Перетаскивайте точки и "
     "манипуляторы кривых, сшивайте ребра, импортируйте и экспортируйте SVG."},
    {"Panels", "Панели"},
    {"Drape on the body", "Драпировать по телу"},
    {"Place panels", "Разместить панели"},
    {"Click the body for %s.", "Нажмите на тело для %s."},
    {"Place each panel slightly in front of the body at its widest point, from the view that faces it: a front panel on the front of the chest, the back from behind, a sleeve on the upper arm from its side.", "Разместите каждую панель чуть впереди тела в самой широкой точке с обращенного к ней вида: "
     "переднюю панель спереди на груди, спинку сзади, рукав сбоку на плече."},
    {"%s on the body:", "%s на теле:"},
    {"%d of %d panels placed", "Размещено панелей: %d из %d"},
    {"Convert to Part", "Преобразовать в Часть"},
    {"Click the body once for each panel: it sits a little in front of the click, facing you, its top up the screen. Place each panel slightly in front of the body at its widest point, from the view that faces it: a front panel on the front of the chest, the back from behind, a sleeve on the upper arm from its side. Cloth dropped from above settles behind overhangs like a chin or a beard.", "Нажмите на тело один раз для каждой панели: она расположится чуть впереди клика, лицом к вам, "
     "верхом вверх по экрану. Разместите каждую панель чуть впереди тела в самой широкой точке с "
     "обращенного к ней вида: переднюю панель спереди на груди, спинку сзади, рукав сбоку на плече. "
     "Опущенная сверху ткань оседает за выступами вроде подбородка или бороды."},
    {"Curls the panel back round the body: 0 flat, 360 a closed tube. A panel sewn to itself (a sleeve, a trouser leg) starts nearly closed, its own seam on the far side from your click.", "Сворачивает панель вокруг тела: 0 - плоская, 360 - замкнутая трубка. Панель, сшитая сама с "
     "собой (рукав, штанина), начинается почти замкнутой, со своим швом на противоположной от клика "
     "стороне."},
    {"Gap", "Зазор"},
    {"Gap %.0f mm", "Зазор %.0f мм"},
    {"Wrap", "Огибание"},
    {"Wrap %.0f°", "Огибание %.0f°"},
    {"How far in front of the click the panel starts. Keep it clear of the body.", "Насколько впереди точки клика начинается панель. Держите ее на расстоянии от тела."},
    {"Keeps the draped garment as a Part to sculpt: seams welded, UVs from the flat pattern, the pattern's thickness. One undo step.", "Сохраняет задрапированную одежду как часть для лепки: швы сварены, UV из плоской выкройки, "
     "толщина из выкройки. Один шаг отмены."},
    {"Sews the placed panels together and lets the garment settle on the visible Parts, live. Place every panel first.", "Сшивает размещенные панели и дает одежде лечь на видимые части в реальном времени. Сначала "
     "разместите все панели."},
    {"Turns the panel in the view's plane: a sleeve's top toward the shoulder.", "Поворачивает панель в плоскости вида: верх рукава к плечу."},
    {"Particles", "Частицы"},
    {"Particles %.0f mm", "Частицы %.0f мм"},
    {"Pattern", "Выкройка"},
    {"Rectangle", "Прямоугольник"},
    {"Redo it (Ctrl+Shift+Z over the window).", "Повторить (Ctrl+Shift+Z над окном)."},
    {"Remove the selected panel and its seams.", "Удалить выбранную панель и ее швы."},
    {"Save the outlines in millimetres for cutting machines.", "Сохранить контуры в миллиметрах для раскройных станков."},
    {"Save the panels at real size for printing and sewing: sewing and cutting lines, notches, grain lines.", "Сохранить панели в реальном размере для печати и пошива: линии швов и срезов, надсечки, долевые "
     "нити."},
    {"Seams", "Швы"},
    {"Sew", "Сшить"},
    {"Sew start to start: the fabric turns over along the seam (rarely wanted).", "Сшить начало к началу: ткань выворачивается вдоль шва (требуется редко)."},
    {"Sew two edges: click one, then the other. Their lengths show while you pick; Flip sews start to start.", "Сшить два ребра: нажмите на одно, затем на другое. Их длина отображается при выборе; «Flip» "
     "сшивает начало к началу."},
    {"Sewing %.1f cm to %.1f cm", "Сшивание %.1f см с %.1f см"},
    {"Sewing %.1f cm to...", "Сшивание %.1f см с..."},
    {"Simulation", "Симуляция"},
    {"Snap", "Привязка"},
    {"Start from a T-shirt pattern: front, back and two sleeves, sewn. Replaces the pattern.", "Начать с выкройки футболки: перед, спинка и два рукава, сшитые вместе. Заменяет выкройку."},
    {"Templates", "Шаблоны"},
    {"Start a garment from a template at your sizes: T-shirt, trousers, skirts, hoodie, dress, cloak, gloves. The size chart is saved in the project.", "Создать одежду по шаблону под ваши размеры: футболка, брюки, юбки, худи, платье, плащ, "
     "перчатки. Таблица размеров сохраняется в проекте."},
    {"Print", "Печать"},
    {"Print the pattern at home on A4 or Letter pages that tape together, at real size.", "Распечатать выкройку дома на листах A4 или Letter для склейки, в реальном размере."},
    {"Save PDF...", "Сохранить PDF..."},
    {"Every page in one PDF: trim lines, matching triangles, page names, the 50 mm square.", "Все страницы в одном PDF: линии обрезки, контрольные треугольники, названия страниц, "
     "контрольный квадрат 50 мм."},
    {"Save SVG pages...", "Сохранить страницы SVG..."},
    {"The same pages, one SVG file each (name-A1.svg, name-A2.svg, ...).", "Те же страницы, по одному файлу SVG на каждую (name-A1.svg, name-A2.svg, ...)."},
    {"Chest", "Грудь"},
    {"Waist", "Талия"},
    {"Hip", "Бедра"},
    {"Neck", "Шея"},
    {"Shoulder width", "Ширина плеч"},
    {"Arm length", "Длина руки"},
    {"Upper arm", "Обхват плеча"},
    {"Wrist", "Запястье"},
    {"Back length", "Длина спины"},
    {"Inseam", "Шаговый шов"},
    {"Rise", "Высота посадки"},
    {"Waist to knee", "От талии до колена"},
    {"Head", "Голова"},
    {"Hand girth", "Обхват кисти"},
    {"Hand length", "Длина кисти"},
    {"Round the fullest part of the chest", "По самой выступающей части груди"},
    {"Round the natural waist", "По естественной линии талии"},
    {"Round the fullest part of the hips", "По самой выступающей части бедер"},
    {"Round the base of the neck", "По основанию шеи"},
    {"Shoulder point to shoulder point, across the back", "От плечевой точки до плечевой точки по спине"},
    {"Shoulder point to wrist, arm hanging", "От плечевой точки до запястья при опущенной руке"},
    {"Round the fullest part of the upper arm", "По самой широкой части плеча"},
    {"Round the wrist", "По запястью"},
    {"The bone at the base of the neck down to the waist", "От выступающего позвонка у основания шеи до талии"},
    {"Crotch to the floor, or to where the trousers should end", "От промежности до пола или до низа брюк"},
    {"Sitting on a hard chair: waist down to the seat, at the side", "Сидя на жестком стуле: сбоку от талии до сиденья"},
    {"Waist to knee, down the side", "Сбоку от талии до колена"},
    {"Round the forehead and the back of the head", "Через лоб и затылок"},
    {"Round the knuckles, thumb out", "По костяшкам без учета большого пальца"},
    {"Wrist crease to the tip of the middle finger", "От складки запястья до кончика среднего пальца"},
    {"New garment at your sizes", "Новая одежда по вашим размерам"},
    {"Trousers", "Брюки"},
    {"Straight skirt", "Прямая юбка"},
    {"A-line skirt", "Юбка-трапеция"},
    {"Hoodie", "Худи"},
    {"Dress", "Платье"},
    {"Cloak", "Плащ"},
    {"Gloves", "Перчатки"},
    {"Add beside the pattern", "Добавить рядом с выкройкой"},
    {"Keep the pattern and add the new garment next to it (an outfit)", "Сохранить выкройку и добавить новую одежду рядом (комплект)"},
    {"Size chart (mm)", "Таблица размеров (мм)"},
    {"Default sizes", "Размеры по умолчанию"},
    {"Print at home, at real size", "Печать дома в реальном размере"},
    {"A4", "A4"},
    {"Letter", "Letter"},
    {"Landscape", "Альбомная"},
    {"%d pages", "Страниц: %d"},
    {"Print at 100% (no fit to page), then measure the 50 mm square on page A1.", "Печатайте в масштабе 100% (без подгонки по странице), затем измерьте квадрат 50 мм на странице A1."},
    {"T-Shirt", "Футболка"},
    {"The panel's name.", "Название панели."},
    {"Thickness of the Part the garment becomes (0: a single surface).", "Толщина части, в которую превратится одежда (0: единая поверхность)."},
    {"Undo the last pattern edit (Ctrl+Z over the window).", "Отменить последнее изменение выкройки (Ctrl+Z над окном)."},
    {"Unsew", "Распороть"},
    {"Updates", "Обновления"},
    {"Vector Displacement", "Vector Displacement"},
    {"Visibility", "Видимость"},
    {"Forge Spheres", "Forge Spheres"},
    {"Edit recipe", "Изменить рецепт"},

    // --- Palette paths in the Ctrl-help box ("Tool > Geometry") ---
    {"Bottom shelf", "Нижняя полка"},
    {"Left shelf", "Левая полка"},
    {"Right shelf", "Правая полка"},
    {"Top shelf", "Верхняя полка"},
    {"Title", "Название"},
    {"Layout", "Раскладка"},
    {"Dynamic topology", "Динамическая топология"},
    {"Camera", "Камера"},
    {"Import / Export", "Импорт / Экспорт"},
    {"From an image", "Из изображения"},
    {"From Image", "Из изображения"},
    {"Voxel Remesh", "Воксельный ремеш"},
    {"Quick Remesh", "Быстрый ремеш"},
    {"Game Ready", "Для игр"},
    {"Navigation", "Навигация"},

    // --- Title bar, status line, search ---
    {"Untitled", "Без названия"},
    {"Project", "Проект"},
    {"Search", "Поиск"},
    {"Minimize", "Свернуть"},
    {"Menus", "Меню"},
    {"More menus", "Еще меню"},
    {"The menus that don't fit in the window's width.", "Меню, не поместившиеся по ширине окна."},
    {"Snapshots", "Снимки"},
    {"Save Snapshot", "Сохранить снимок"},
    {"Base", "Базовый"},
    {"   Splats ", "   Splats "},
    {"Verts %s   Tris %s   Part %s (%d/%d)   Layer %s%s%s", "Вершин: %s   Треугольников: %s   Часть: %s (%d/%d)   Слой: %s%s%s"},
    {"Customize: Ctrl+Alt+drag to move or remove items", "Настройка: Ctrl+Alt+перетаскивание для перемещения или удаления элементов"},
    {"Customize off", "Настройка выкл."},
    {"Standard layout and shortcuts restored", "Стандартная раскладка и горячие клавиши восстановлены"},
    {"Saved layout restored", "Сохраненная раскладка восстановлена"},
    {"No saved layout yet - Save Layout first", "Сохраненной раскладки пока нет - сначала сохраните раскладку"},
    {"Layout saved", "Раскладка сохранена"},
    {"Preferences saved (they also save themselves)", "Настройки сохранены (они также сохраняются автоматически)"},
    {"Saved", "Сохранено"},
    {"Background: Flat Colour", "Фон: сплошной цвет"},
    {"Background: Gradient", "Фон: градиент"},

    // --- Command palette ---
    {"Recently used", "Недавние"},
    {"  No matching commands", "  Нет подходящих команд"},
    {" result", " результат"},
    {" results", " результатов"},
    {"select", "выбрать"},
    {"run", "запустить"},
    {"edit in console", "изменить в консоли"},
    {"close", "закрыть"},

    // --- Ctrl-help box ---
    {"No UVs yet: pick a method and Unwrap (or mark seams first)", "UV пока нет: выберите метод и разверните (или сначала отметьте швы)"},
    {"No mesh", "Сетки нет"},
    {"No description yet.", "Описания пока нет."},
    {"Not available right now.", "Сейчас недоступно."},
    {"Learn more: %s", "Подробнее: %s"},
    {"Back to the palette bar", "Назад к панели палитр"},
    {"Move to the tray", "Переместить на панель"},
    {"Take this palette out of the tray.", "Убрать эту палитру с панели."},
    {"Bevel",
     "Фаска"},
    {"Keep this palette in the right tray (Shift+click: left tray), or drag the icon onto a tray.",
     "Закрепить эту палитру на правой панели (Shift+клик: левая панель) или перетащить значок на панель."},
    {"Click to open or close. Opening one closes the others (Shift+click keeps them open; Preferences > Interface).",
     "Нажмите, чтобы открыть или закрыть. Открытие одной закрывает остальные (Shift+клик оставляет их "
     "открытыми; Настройки > Интерфейс)."},
    {"Click to save the project. * means it has unsaved changes.",
     "Нажмите, чтобы сохранить проект. * означает несохраненные изменения."},
    {"Find any command, brush or material by name and run it.",
     "Найдите любую команду, кисть или материал по названию и выполните ее."},
    {"Minimize the SculptForge window.", "Свернуть окно SculptForge."},
    {"Left tray", "Левая панель"},
    {"Right tray", "Правая панель"},
    {"Shortcut for", "Горячая клавиша для"},

    // --- Shelves ---
    {"Add a brush", "Добавить кисть"},
    {"Limit width",
     "Ограничить ширину"},
    {"New face group",
     "Новая группа граней"},
    {"Profile",
     "Профиль"},
    {"Put another brush (built-in or one of yours) on this shelf.",
     "Поместить другую кисть (встроенную или собственную) на эту полку."},
    {"One of your custom brushes.", "Одна из ваших пользовательских кистей."},
    {"Remove from shelf", "Удалить с полки"},
    {"Tile size", "Размер плитки"},
    {"Small", "Маленький"},
    {"Medium", "Средний"},
    {"Show panel",
     "Показать панель"},
    {"Hide panel",
     "Скрыть панель"},
    {"Brings this panel back: click it, or drag it toward the middle of the model.",
     "Возвращает эту панель: щёлкните по ней или перетащите к середине модели."},
    {"Folds this panel away to give the model more room. A Show panel button stays on the edge to bring it back.",
     "Сворачивает эту панель, чтобы у модели было больше места. На краю остаётся кнопка Показать панель, которая её возвращает."},
    {"Show tools",
     "Показать инструменты"},
    {"Show Tool panel",
     "Показать панель Инструмент"},
    {"Brings the Tool panel back: click it, or drag it toward the middle of the model.",
     "Возвращает панель Инструмент: щёлкните по ней или перетащите к середине модели."},
    {"Large", "Большой"},
    {"Segments",
     "Сегменты"},
    {"The active brush. Click for the brush picker; the bottom shelf holds favourites.",
     "Активная кисть. Нажмите для выбора кисти; на нижней полке находятся избранные."},
    {"How dabs follow the cursor: Dots, Drag Stamp, Slide Stamp, Spray or Lazy Stroke. Click to choose.",
     "Способ нанесения мазков за курсором: Dots, Drag Stamp, Slide Stamp, Spray или Lazy Stroke. "
     "Нажмите для выбора."},
    {"The VDM brush's vector displacement map. Click to pick another.",
     "Карта векторного смещения кисти VDM. Нажмите, чтобы выбрать другую."},
    {"The brush's stamp shape (white = full effect). Click for the alpha picker.",
     "Форма оттиска кисти (белый = полный эффект). Нажмите для выбора Alpha."},
    {"How the model is shaded in the view. Click for the material picker.",
     "Затенение модели в окне вида. Нажмите для выбора материала."},
    {"Brush radius in screen pixels. [ and ] change it by 10%; Ctrl+click to type.",
     "Радиус кисти в пикселях экрана. [ и ] меняют его на 10%; Ctrl+клик для ввода."},
    {"Brush radius in screen pixels. [ and ] change it by 10%.",
     "Радиус кисти в пикселях экрана. [ и ] меняют его на 10%."},
    {"ActiveTris / TotalTris", "ActiveTris / TotalTris"},
    {"Move", "Сдвиг"},
    {"Zoom", "Зум"},
    {"Rotate", "Вращение"},
    {"Scale", "Масштаб"},

    // --- Draw and the top shelf ---
    {"Size", "Размер"},
    {"Intensity", "Интенсивность"},
    {"Smooth Intensity", "Интенсивность сглаживания"},
    {"Blend", "Смешивание"},
    {"How painted colour mixes with the colour already there, with the paint layers' maths (Multiply, Screen, Overlay, ...); Erase paints back to white. Each brush keeps its own.",
     "Как краска смешивается с цветом, который уже есть, по тем же формулам, что у слоёв покраски (Multiply, Screen, Overlay, ...); Erase возвращает белый. У каждой кисти свой режим."},
    {"Colour intensity", "Интенсивность цвета"},
    {"Focal Length", "Фокусное расстояние"},
    {"Detail", "Детализация"},
    {"Sculpt", "Скульптинг"},
    {"Paint", "Покраска"},
    {"Dynamic", "Динамическая"},
    {"Constant detail", "Постоянная детализация"},
    {"Axes", "Оси"},
    {"No pen detected", "Перо не обнаружено"},
    {"Pen pressure", "Нажим пера"},
    {"Pressure > Size", "Нажим > Размер"},
    {"Pressure > Strength", "Нажим > Сила"},
    {"Front faces only", "Только лицевые грани"},
    {"Shift smooths the colour; Sculpt mode smooths the shape", "Shift сглаживает цвет; режим скульптинга сглаживает форму"},
    {"Front faces only is ON", "«Только лицевые грани» включено"},
    {"Turn off", "Выключить"},
    {"Brushes skip surfaces that face away from you: the hidden inside of a thin or Extract-made Part, and its far side. Smooth cannot reach spikes there. Untick Front faces only below to reach them.",
     "Кисти пропускают поверхности, обращенные от вас: скрытую внутреннюю сторону тонкой или "
     "созданной с помощью Extract Части и ее обратную сторону. Smooth не достает до выступов там. "
     "Снимите флажок «Только лицевые грани» ниже, чтобы воздействовать на них."},
    {"Ctrl+Shift+drag a Cut shape", "Перетащите форму Cut с Ctrl+Shift"},
    {"Depth %.2f", "Глубина %.2f"},
    {"Copy the active Part (%s)", "Копировать активную Часть (%s)"},
    {"Lasso Mask, Rectangle Mask and Circle Mask mask only what faces you: the far side and folds turned away stay as they are.", "Lasso Mask, Rectangle Mask и Circle Mask маскируют только то, что обращено к вам: обратная "
     "сторона и отвернутые складки остаются без изменений."},
    {"The Mask Pen masks only what faces you: the far side of a thin part stays as it is. Untick it to paint through.", "Mask Pen маскирует только то, что обращено к вам: обратная сторона тонкой части остаётся как есть. Снимите галочку, чтобы красить насквозь."},
    {"How deep Cut In goes, or how far Cut Add stands out, as a share of the Part's size.",
     "Глубина захода Cut In или высота выступа Cut Add в долях от размера Части."},
    {"Added to the top shelf", "Добавлено на верхнюю панель"},
    {"Added to the left shelf", "Добавлено на левую панель"},
    {"Added to the right shelf", "Добавлено на правую панель"},
    {"Added to the bottom shelf", "Добавлено на нижнюю панель"},
    {"Added to the right shelf, under its View button", "Добавлено на правую панель, под кнопкой «Вид»"},
    {"Added to the top shelf, under its Options button", "Добавлено на верхнюю панель, под кнопкой «Параметры»"},
    {"Added to the top shelf, under its More button", "Добавлено на верхнюю панель, под кнопкой «Еще»"},
    {"In this layout it is on the Stroke Dock: More has a star that puts it on the bar", "В этой раскладке элемент находится в Доке штриха: в «Еще» есть звёздочка, которая добавляет его на панель"},
    {"Added to the shelf: it shows when it applies", "Добавлено на панель: отображается, когда применимо"},
    {"Added to the shelf, which this layout does not show", "Добавлено на панель, которую эта раскладка не показывает"},
    {"Invert (Ctrl)", "Инвертировать (Ctrl)"},
    {"Brushes subtract instead of add. Holding Ctrl flips it for one stroke.", "Кисти вычитают вместо добавления. Удерживание Ctrl инвертирует режим на один штрих."},
    {"Brushes add to the surface. Hold Ctrl to subtract for one stroke.", "Кисти добавляют к поверхности. Удерживайте Ctrl для вычитания на один штрих."},
    {"Brushes subtract from the surface. Hold Ctrl to add for one stroke.", "Кисти вычитают из поверхности. Удерживайте Ctrl для добавления на один штрих."},
    {"Shift+click: hold Shift to use it instead of Smooth.", "Shift+клик: удерживайте Shift, чтобы использовать её вместо Smooth."},
    {"Added to the bottom shelf: it shows when the Tool panel is folded", "Добавлено на нижнюю панель: отображается, когда панель инструментов свёрнута"},
    {"Invert (Alt)", "Инвертировать (Alt)"},
    {"Invert", "Инверсия"},
    {"Smooth keeps volume", "Smooth сохраняет объем"},
    {"Smooth face group borders only", "Сглаживать только границы групп граней"},
    {"Symmetry X", "Симметрия X"},
    {"Local", "Локально"},
    {"X axis", "Ось X"},
    {"Y axis", "Ось Y"},
    {"Z axis", "Ось Z"},
    {"Radial Copies %d", "Радиальных копий: %d"},
    {"Timeline position", "Позиция на шкале времени"},
    {"Top of viewport", "Верх области просмотра"},
    {"How strongly painting colours the surface (1-100); Ctrl+click to type.",
     "Насколько сильно рисование окрашивает поверхность (1-100); Ctrl+клик для ввода."},
    {"This Part has subdivision levels, so strokes don't remesh it. Freeze Levels keeps the level shown as one plain "
     "mesh (Ctrl+Z brings the levels back).",
     "У этой Части есть уровни подразделения, поэтому мазки не перестраивают сетку. Freeze Levels "
     "сохраняет текущий уровень как одну обычную сетку (Ctrl+Z возвращает уровни)."},

    // --- Edit, File, Help ---
    {"Undo", "Отменить"},
    {"Redo", "Повторить"},
    {"Paste", "Вставить"},
    {"Paste brush", "Вставить кисть"},
    {"New Sphere", "Новая сфера"},
    {"New Plane", "Новая плоскость"},
    {"New Forge Sphere", "Новая Forge Sphere"},
    {"Open", "Открыть"},
    {"Open Recent", "Открыть недавние"},
    {"Save", "Сохранить"},
    {"Save As", "Сохранить как"},
    {"Import", "Импорт"},
    {"Export OBJ", "Экспорт OBJ"},
    {"Export STL", "Экспорт STL"},
    {"Export GLB", "Экспорт GLB"},
    {"Export LOD Chain", "Экспорт цепочки LOD"},
    {"Export USD / USDZ", "Экспорт USD / USDZ"},
    {"Export FBX for Unreal", "Экспорт FBX для Unreal"},
    {"Export FBX",
     "Экспорт FBX"},
    {"Export EXR", "Экспорт EXR"},
    {"Export Maps", "Экспорт карт"},
    {"Export Texture", "Экспорт текстуры"},
    {"Export Displacement", "Экспорт карты смещения"},
    {"Export timelapse", "Экспорт таймлапса"},
    {"Send to Unreal", "Отправить в Unreal"},
    {"Send to Blender", "Отправить в Blender"},
    {"Receive from Blender", "Получить из Blender"},
    {"Save Splats", "Сохранить Splats"},
    {"Capture from phone", "Захват с телефона"},
    {"Quit", "Выход"},
    {"Controls", "Управление"},
    {"User Guide", "Руководство пользователя"},
    {"What's New", "Что нового"},
    {"Check for updates", "Проверить обновления"},
    {"Command palette", "Палитра команд"},
    {"Website & documentation", "Сайт и документация"},
    {"Join the Discord", "Присоединиться к Discord"},
    {"Join the community on Discord", "Присоединиться к сообществу в Discord"},
    {"Report a problem", "Сообщить о проблеме"},
    {"Copy log to clipboard", "Копировать журнал в буфер обмена"},
    {"Open log folder", "Открыть папку журнала"},
    {"Record a performance trace", "Записать трассировку производительности"},
    {"Fixes & suggestions", "Исправления и предложения"},
    {"Benchmark (proof mode)", "Бенчмарк (режим проверки)"},
    {"Support SculptForge", "Поддержать SculptForge"},
    {"About SculptForge", "О программе SculptForge"},
    {"Welcome", "Добро пожаловать"},

    // --- Generate ---
    {"Generate 3D", "Создать 3D"},
    {"Choose image", "Выбрать изображение"},
    {"Change image", "Сменить изображение"},
    {"Relief", "Рельеф"},
    {"Inflate", "Inflate"},
    {"Stamp", "Штамп"},
    {"AI Brush", "AI Brush"},
    {"Image or text to a sculptable 3D model: Hugging Face (free), fal.ai, Meshy, your ComfyUI server, your own "
     "command, or an offline blockout.",
     "Изображение или текст в 3D-модель для скульптинга: Hugging Face (бесплатно), fal.ai, Meshy, ваш "
     "сервер ComfyUI, собственная команда или автономный блокаут."},

    // --- Render, Display, Material ---
    {"Wireframe", "Сетка"},
    {"Show Mesh", "Показать сетку"},
    {"Show Vertex Paint", "Показать покраску вершин"},
    {"Show Mask", "Показать маску"},
    {"Show Face Groups", "Показать группы граней"},
    {"Show Splats", "Показать Splats"},
    {"Show mesh", "Показать сетку"},
    {"Show mask", "Показать маску"},
    {"Faces", "Грани"},
    {"Touching", "Касание"},
    {"Centre inside", "Центр внутри"},
    {"Touching: the rectangle, lasso or circle takes every face it touches, even a corner of one.\nCentre inside: only faces whose centre is inside it (dense meshes look alike either way).",
     "Касание: прямоугольник, лассо или круг берут каждую грань, которой касаются, даже одним углом.\nЦентр внутри: только грани, центр которых внутри (на плотных сетках почти без разницы)."},
    {"Show face groups", "Показать группы граней"},
    {"Not shown with this device's graphics (OpenGL ES 3.0) yet.",
     "Пока не отображается графикой этого устройства (OpenGL ES 3.0)."},
    {"Face group colours and textures are not shown with this device's graphics (OpenGL ES 3.0) yet.",
     "Цвета групп граней и текстуры пока не отображаются графикой этого устройства (OpenGL ES 3.0)."},
    {"Show vertex paint", "Показать покраску вершин"},
    {"Colour tints the material", "Цвет тонирует материал"},
    {"Show texture", "Показать текстуру"},
    {"Show UVs", "Показать UV"},
    {"Mask", "Маска"},
    {"Groups", "Группы"},
    {"Material colour", "Цвет материала"},
    {"Colour of the Studio material (the clay colour).", "Цвет материала Studio (цвет глины)."},
    {"Frame model", "По размеру модели"},
    {"Frame Part", "По размеру Части"},
    {"Reset view", "Сбросить вид"},
    {"Wheel zooms toward the pointer", "Колесико приближает к указателю"},
    {"Orbit around the pointer", "Вращение вокруг указателя"},
    {"A rotation that starts over the model turns the view about the point under the pointer, and later zooms work at that depth. Started over the background, it turns about the middle of the view while that is on the model; when it is on empty space, it turns about where you last sculpted (if that is in view) or the middle of the model, so the model stays put. In every key style.",
     "Вращение, начатое над моделью, поворачивает вид вокруг точки под указателем, и последующие "
     "приближения работают на этой глубине. Начатое над фоном вращение поворачивает вид вокруг центра "
     "экрана, пока указатель над моделью; когда он над пустым пространством, поворот идет вокруг "
     "места последнего скульптинга (если оно в поле зрения) или центра модели, чтобы она оставалась "
     "на месте. Во всех стилях клавиш."},
    {"Frame last stroke", "К последнему мазку"},
    {"Move in on where you last sculpted (no key by default: bind one in Preferences > Hotkeys). The view keeps its angle; Frame fits the whole model.",
     "Приблизить к месту последнего скульптинга (по умолчанию клавиша не задана: назначьте ее в "
     "Настройки > Горячие клавиши). Угол обзора сохраняется; «По размеру модели» вмещает модель "
     "целиком."},
    {"Mouse orbit speed", "Скорость вращения мышью"},
    {"How far the view turns for each pixel a mouse or trackpad rotation drag moves, in every key style. 1x is the usual turn; lower it if the view spins too fast. The pen has its own View speed in Preferences > Tablet.", "На сколько поворачивается вид на каждый пиксель перемещения мыши или трекпада во всех стилях "
     "клавиш. 1x - стандартный поворот; уменьшите его, если вид вращается слишком быстро. Для пера "
     "есть отдельная скорость в Настройки > Планшет."},
    {"Fullscreen", "Полноэкранный режим"},
    {"Gradient", "Градиент"},
    {"Flat Colour", "Сплошной цвет"},
    {"Background colour", "Цвет фона"},
    {"Flat", "Плоский"},
    {"Load Lit Sphere", "Загрузить Lit Sphere"},
    {"Material picker", "Выбор материала"},
    {"Material swatches", "Образцы материалов"},
    {"Tick a channel to paint more than colour", "Включите канал, чтобы рисовать не только цветом"},
    {"Set the brush's colour, roughness and metallic at once, and make it paint those channels (adding roughness and metallic to the texture if it lacks them).", "Задайте цвет, шероховатость и металличность кисти одновременно, чтобы рисовать этими каналами "
     "(добавляя шероховатость и металличность в текстуру, если их нет)."},
    {"The greyed channels are not on the texture yet: tick one to add it and paint it. Tool > Texture Image > Material Channels lists them too, and is where a channel is taken off again.", "Неактивные каналы еще не добавлены в текстуру: отметьте канал, чтобы добавить его и рисовать "
     "им. Они также перечислены в Инструмент > Текстура > Каналы материала, где их можно снова "
     "отключить."},

    // --- Script ---
    {"Console", "Консоль"},
    {"Run script file", "Выполнить файл скрипта"},
    {"Copy session as script", "Копировать сеанс как скрипт"},
    {"Clear console", "Очистить консоль"},
    {"Close the console", "Закрыть консоль"},
    {"Every action is a script command: run them with --script \"subdivide; remesh resolution=200\" or the "
     "sculptforge-cli tool.",
     "Каждое действие - команда скрипта: запускайте их через --script \"subdivide; remesh "
     "resolution=200\" или утилиту sculptforge-cli."},

    // --- Stroke ---
    {"Continuous", "Непрерывно"},
    {"Stroke picker", "Выбор мазка"},
    {"Lazy radius", "Радиус сглаживания штриха"},

    // --- Tool: header, Parts ---
    {"tris", "треуг."},
    {"Append", "Добавить"},
    {"Append as Part", "Добавить как Часть"},
    {"Add a new Part beside the model", "Добавить новую Часть рядом с моделью"},
    {"Insert on the model", "Вставить на модель"},
    {"Duplicate", "Дублировать"},
    {"Rename", "Переименовать"},
    {"Delete", "Удалить"},
    {"Move up", "Переместить вверх"},
    {"Move down", "Переместить вниз"},
    {"Drag between rows to move it, onto a folder to put it inside", "Перетащите между строками, чтобы переместить, или на папку, чтобы поместить внутрь"},
    {"Move %s above %s", "Переместить %s выше %s"},
    {"Move %s below %s", "Переместить %s ниже %s"},
    {"Move %s into %s", "Переместить %s в %s"},
    {"Move up the list", "Вверх по списку"},
    {"Move down the list", "Вниз по списку"},
    {"Merge down", "Слить вниз"},
    {"Merge the active Part with the one below it", "Объединить активную Часть с расположенной ниже"},
    {"Merge visible", "Слить видимые"},
    {"Skeleton", "Скелет"},
    {"Pose joints", "Поза суставов"},
    {"Show joints", "Показать суставы"},
    {"Symmetry follows bind pose", "Симметрия следует за позой привязки"},
    {"While the Part is posed, a mirrored stroke lands where the other side is in the bind pose (the other arm, the other side of a leaning chest), not across the world plane", "Когда Часть находится в позе, зеркальный штрих ложится туда, где находится другая сторона в позе привязки (другая рука, другая сторона наклонённой грудной клетки), а не по другую сторону мировой плоскости"},
    {"Reset pose", "Сбросить позу"},
    {"Rest pose", "Поза покоя"},
    {"Save pose...", "Сохранить позу..."},
    {"Load pose...", "Загрузить позу..."},
    {"Apply as Part", "Применить как Часть"},
    {"Remove skeleton", "Удалить скелет"},
    {"Click a joint in the view and turn it with the gizmo's rings; X symmetry turns the other side too", "Нажмите на сустав в окне просмотра и поверните его кольцами гизмо; симметрия по X поворачивает и другую сторону"},
    {"Back to the bind pose the mesh was made in", "Возврат к позе привязки, в которой была создана сетка"},
    {"The rest pose the file gives the skeleton", "Поза покоя, заданная для скелета в файле"},
    {"A copy of the posed Part as a new Part; this one keeps its skeleton and pose", "Копия Части в текущей позе как новая Часть; эта сохраняет свой скелет и позу"},
    {"Take the skeleton off; the mesh stays as posed", "Убирает скелет; сетка остаётся в текущей позе"},
    {"The skeleton's weights fit another version of this mesh (before a remesh or at another level).", "Веса скелета соответствуют другой версии этой сетки (до ремеша или на другом уровне)."},
    {"Pose all Parts", "Поза для всех Частей"},
    {"A-pose", "A-поза"},
    {"Drag a joint to turn it about the joint it grows from: everything growing from it comes along and keeps its shape, and every link keeps its length. Shift+drag twists it about its link. Drag the root to move the whole figure (Shift: turn it). Symmetry poses the left and right twin together.", "Перетащите сустав, чтобы повернуть его вокруг родительского сустава: все, что отходит от него, движется вместе с ним и сохраняет форму, а каждое звено сохраняет длину. Shift+перетаскивание скручивает сустав вдоль его звена. Перетащите корень, чтобы переместить всю фигуру (Shift: повернуть). Симметрия ставит в позу левую и правую парные части одновременно."},
    {"Fist", "Кулак"},
    {"Insert a posable adult figure, 7.5 heads tall, between the male and female builds. Drag its joints in Pose mode, pick a starter pose, then Make Mesh to sculpt it.", "Вставить подвижную фигуру взрослого высотой 7.5 голов, среднего между мужским и женским телосложения. Перетаскивайте суставы в режиме Поза, выберите начальную позу, затем нажмите Make Mesh для скульптинга."},
    {"Insert a posable adult man, 7.75 heads tall, with broad shoulders and narrow hips.", "Вставить подвижную фигуру взрослого мужчины высотой 7.75 голов с широкими плечами и узкими бедрами."},
    {"Insert a posable adult woman, 7.25 heads tall, with wider hips and a narrower waist.", "Вставить подвижную фигуру взрослой женщины высотой 7.25 голов с более широкими бедрами и узкой талией."},
    {"Insert a posable four-legged animal: spine, neck, head, ears, a three-joint tail and four legs down to the paws.", "Вставить подвижное четвероногое животное: позвоночник, шея, голова, уши, хвост из трех суставов и четыре ноги до самых лап."},
    {"Insert a posable head on its neck: skull, brow, a jaw that opens, chin, nose and ears.", "Вставить подвижную голову на шее: череп, надбровье, открывающаяся челюсть, подбородок, нос и уши."},
    {"Insert a posable perching bird with folded wings, a tail and three toes forward and one back.", "Вставить подвижную сидящую птицу со сложенными крыльями, хвостом и лапами с тремя пальцами вперед и одним назад."},
    {"Insert a posable right hand: a wrist, a palm and three joints per finger and thumb (poses: Open, Fist, Point).", "Вставить подвижную правую руку: запястье, ладонь и по три сустава на каждом пальце и большом пальце (позы: Открытая, Кулак, Указать)."},
    {"Joint", "Сустав"},
    {"Mannequin: Adult Body (Female)", "Манекен: Тело взрослого (женское)"},
    {"Mannequin: Adult Body (Male)", "Манекен: Тело взрослого (мужское)"},
    {"Mannequin: Adult Body (Neutral)", "Манекен: Тело взрослого (нейтральное)"},
    {"Mannequin: Bird", "Манекен: Птица"},
    {"Mannequin: Four-legged Animal", "Манекен: Четвероногое животное"},
    {"Mannequin: Hand", "Манекен: Кисть"},
    {"Mannequin: Head", "Манекен: Голова"},
    {"Mannequins...", "Манекены..."},
    {"No poses yet: Save Pose adds one.", "Поз пока нет: Сохранить позу добавит новую."},
    {"Point", "Указать"},
    {"Pose", "Поза"},
    {"Pose list", "Список поз"},
    {"Pose mode turns any sphere about its parent. Mannequins also have named joints and poses.", "Режим Поза поворачивает любую сферу вокруг родителя. У манекенов также есть именованные суставы и позы."},
    {"Pose name", "Имя позы"},
    {"Put the figure in the pose picked beside it, as one undo step.", "Перевести фигуру в позу, выбранную рядом, одним шагом отмены."},
    {"Ready-made posable figures (adult bodies, a hand, a head, a four-legged animal, a bird) in the Library: double-click one to add it as a Forge Sphere Part, pose it, then Make Mesh.", "Готовые подвижные фигуры (тела взрослых, кисть, голова, четвероногое животное, птица) в Library: дважды щелкните нужную, чтобы добавить ее как деталь Forge Sphere, задайте позу, затем выполните Make Mesh."},
    {"Save Pose", "Сохранить позу"},
    {"Save the figure's pose under the name beside it, in the library's Poses folder. It shows in the pose list for this and every figure of the same kind.", "Сохранить позу фигуры под именем рядом в папке Poses в Library. Она появится в списке поз для этой и всех фигур того же типа."},
    {"Sitting", "Сидя"},
    {"Standing", "Стоя"},
    {"T-pose", "T-поза"},
    {"The starter poses for this figure, then the poses saved in the library's Poses folder. Apply turns every joint the pose names; link lengths stay, so a pose fits every figure of its kind.", "Начальные позы для этой фигуры, затем позы, сохраненные в папке Poses в Library. Применить поворачивает каждый сустав, указанный в позе; длины звеньев сохраняются, поэтому поза подходит для любой фигуры того же типа."},
    {"Walking", "Ходьба"},
    {"Apply Pose", "Применить позу"},
    {"Cancel Pose", "Отменить позу"},
    {"Keep posing", "Продолжить позу"},
    {"Drop the pose and show the Parts as they were. Ctrl+Z brings the pose back", "Отбросить позу и показать Части как были. Ctrl+Z возвращает позу"},
    {"Pose Mesh: up to %s triangles", "Pose Mesh: до %s треугольников"},
    {"Pose Mesh size", "Размер Pose Mesh"},
    {"The most triangles the Pose Mesh uses: fewer is lighter to pose, more keeps small Parts' detail. Parts smaller than their share keep their own.", "Максимум треугольников у Pose Mesh: меньше: легче позировать, больше: сохраняется детализация мелких Частей. Части меньше своей доли сохраняют свои треугольники."},
    {"Give every Part the Pose Mesh's moves at full resolution, as one undo step", "Перенести перемещения Pose Mesh на каждую Часть в полном разрешении одним действием отмены"},
    {"Give every Part the Pose Mesh's moves at full resolution, as one undo step, and remove the Pose Mesh.", "Перенести перемещения Pose Mesh на каждую Часть в полном разрешении одним действием отмены и "
     "удалить Pose Mesh."},
    {"Merge the visible Parts into one light Pose Mesh and pose it with the Gizmo and masks; Apply Pose gives every Part the pose at full resolution.", "Объединить видимые Части в одну облегченную Pose Mesh и позировать ее с помощью Gizmo и масок; "
     "«Применить позу» применит позу ко всем Частям в полном разрешении."},
    {"Pose the visible Parts together on one light Pose Mesh with the Gizmo and masks, then Apply Pose", "Позировать видимые Части вместе на одной облегченной Pose Mesh с помощью Gizmo и масок, затем "
     "применить позу"},
    {"Remove the Pose Mesh and show the Parts again; nothing changes.", "Удалить Pose Mesh и снова показать Части; без изменений."},
    {"Split parts", "Разделить части"},
    {"Split groups", "Разделить группы"},
    {"One Part per disconnected piece", "По одной Части на каждый отдельный элемент"},
    {"One Part per face group", "По одной Части на каждую группу граней"},
    {"Alt+click a Part to select it", "Alt+клик по Части для выбора"},
    {"Arrows outside", "Стрелки снаружи"},
    {"All mode: the move arrows' heads stand outside the rings, at the end of each axis, instead of inside them (off by default). Grabbing follows what is drawn.",
     "Режим «Все»: наконечники стрелок перемещения располагаются снаружи колец, на конце каждой оси, а не внутри (по умолчанию выключено). Захватывается то, что нарисовано."},
    {"All Parts", "Все Части"},
    {"Solo", "Изолировать"},
    {"Sphere", "Сфера"},
    {"Cube", "Куб"},
    {"Plane", "Плоскость"},
    {"From file", "Из файла"},
    {"Active Part's copy", "Копия активной Части"},
    {"Insert set from file...", "Вставить набор из файла..."},
    {"Insert set from folder...", "Вставить набор из папки..."},
    {"Insert", "Вставить"},
    {"Insert set...", "Вставить набор..."},
    {"Eyes", "Глаза"},
    {"Ears and fins", "Уши и плавники"},
    {"Hard-surface bits", "Твердотельные детали"},
    {"Original eyes to build on: round, slit, lidded, bulging and compound eyes and an eye on a stalk", "Оригинальные глаза как основа: круглые, щелевые, с веками, выпученные, фасеточные и глаз на стебельке"},
    {"Original ears and fins to build on: pointed, round, cat and bat ears, a frill and a dorsal fin", "Оригинальные уши и плавники как основа: заострённые, круглые, кошачьи и уши летучей мыши, воротник и спинной плавник"},
    {"Original hard-surface parts to kitbash with: hex bolt, rivet, gear, pipe elbow, vent and piston", "Оригинальные твердотельные детали для китбаша: шестигранный болт, заклёпка, шестерня, колено трубы, вентиляционная решётка и поршень"},
    {"Round eye", "Круглый глаз"},
    {"Slit eye", "Щелевой глаз"},
    {"Lidded eye", "Глаз с веками"},
    {"Eye stalk", "Глаз на стебельке"},
    {"Bulging eye", "Выпученный глаз"},
    {"Compound eye", "Фасеточный глаз"},
    {"Pointed ear", "Заострённое ухо"},
    {"Round ear", "Круглое ухо"},
    {"Cat ear", "Кошачье ухо"},
    {"Bat ear", "Ухо летучей мыши"},
    {"Frill", "Воротник"},
    {"Dorsal fin", "Спинной плавник"},
    {"Hex bolt", "Шестигранный болт"},
    {"Rivet", "Заклёпка"},
    {"Pipe elbow", "Колено трубы"},
    {"Vent", "Вентрешётка"},
    {"Piston", "Поршень"},
    {"Symmetry is on, but this Part is off the mirror plane, so strokes won't mirror where you expect.", "Симметрия включена, но эта Часть смещена относительно плоскости отражения, поэтому штрихи не будут отражаться там, где вы ожидаете."},
    {"A Part off the symmetry plane", "Часть вне плоскости симметрии"},
    {"Creature bones", "Кости существ"},
    {"Skull", "Череп"},
    {"Anvil", "Наковальня"},
    {"Hide View Figure", "Скрыть View Figure"},
    {"Show View Figure", "Показать View Figure"},
    {"Planar head", "Граненая голова"},
    {"View Figure: a head of flat planes, made in SculptForge.", "View Figure: голова из плоских граней, сделана в SculptForge."},
    {"View Figure: show the small head in the corner again.", "View Figure: снова показать маленькую голову в углу."},
    {"Jaw", "Челюсть"},
    {"Fang", "Клык"},
    {"Blade tooth", "Режущий зуб"},
    {"Swept horn", "Изогнутый рог"},
    {"Spiral horn", "Спиральный рог"},
    {"Claw", "Коготь"},
    {"Vertebra", "Позвонок"},
    {"Tail vertebrae", "Хвостовые позвонки"},
    {"Rib", "Ребро"},
    {"Limb bone", "Кость конечности"},
    {"Wing bone", "Кость крыла"},
    {"Wing finger", "Палец крыла"},
    {"Original creature bones to build on: skull, jaw, teeth, horns, spine, ribs, limb and wing bones, claws and tail", "Готовые кости существ для основы: череп, челюсть, зубы, рога, позвоночник, ребра, кости "
     "конечностей и крыльев, когти и хвост"},
    {"A model file with several objects: insert them one at a time", "Файл модели с несколькими объектами: вставляйте их по очереди"},
    {"A folder of .obj, .ply or .glb files: insert them one at a time", "Папка с файлами .obj, .ply или .glb: вставляйте их по очереди"},
    {"Insert set", "Вставить набор"},
    {"[ / ] previous / next   Esc stops", "[ / ] назад / вперед   Esc: отмена"},
    {"Oldest undo step removed to free memory", "Старейший шаг отмены удален для освобождения памяти"},
    {"Undo memory was full: the oldest steps were removed, and Ctrl+Z can't bring the last pose back any more", "Память отмены заполнена: самые старые шаги удалены, и Ctrl+Z больше не может вернуть последнюю позу"},
    {"Oldest %d undo steps removed to free memory", "Удалено старейших шагов отмены для освобождения памяти: %d"},
    {"The last step alone is over the undo budget, so it is kept", "Один лишь последний шаг превышает лимит отмены, поэтому он сохранен"},
    {"Not enough GPU memory to show every Part: hide some or step down a subdivision level.",
     "Недостаточно видеопамяти для отображения всех Частей: скройте часть из них или понизьте уровень "
     "подразделения."},
    {"%s\n%zu vertices, %zu triangles%s%s%s\nClick to select, double-click to rename",
     "%s\nВершин: %zu, треугольников: %zu%s%s%s\nКлик для выбора, двойной клик для переименования"},
    {"\nLinked: %d Parts share this mesh", "\nСвязано: используют эту сетку Частей: %d"},
    {"Linked Duplicate", "Связанный дубликат"},
    {"Make Unique", "Сделать отдельным"},
    {"A copy that shares the active Part's mesh, beside it: sculpt, paint or mask any of them and all change. Move each with the Gizmo; Make Unique gives one its own mesh again. Hundreds of copies cost about one mesh.",
     "Копия рядом с активной Частью с общей сеткой: скульптинг, покраска или маскирование любой из "
     "них меняет все. Перемещайте каждую с помощью Gizmo; «Сделать отдельным» снова дает Части "
     "собственную сетку. Сотни копий расходуют память как одна сетка."},
    {"Give the active linked Part its own copy of the mesh: it stays where it is and no longer changes with the others.",
     "Дать активной связанной Части собственную копию сетки: она останется на месте и больше не будет "
     "меняться вместе с остальными."},
    {"Extract", "Extract"},
    {"Accept", "Принять"},
    {"Double", "Двойной"},
    {"Thickness %.3f", "Толщина %.3f"},
    {"Both Sides", "Обе стороны"},
    {"Axis", "Ось"},
    {"The shape's axis: up (Y), or along X or Z", "Ось формы: вверх (Y) или вдоль X или Z"},
    {"Low-poly (Polygon mode)", "Низкополигональная (режим Polygon)"},
    {"Place at origin", "Разместить в начале координат"},
    {"New Parts land with the centre of their box on the world origin (0, 0, 0), so symmetry works at once; off: beside the visible model, on +X.",
     "Новые Части размещаются центром своего габаритного контейнера в начале координат мира (0, 0, 0), поэтому симметрия работает сразу; выкл.: рядом с видимой моделью, по +X."},
    {"Show hidden selection", "Показать скрытое выделение"},
    {"Draw the selected points, edges and faces on the far side of the model too, dimmer than the visible ones.",
     "Отображать выделенные точки, ребра и грани на дальней стороне модели более тускло, чем видимые."},
    {"New primitives come as a low-poly cage (12 segments, 1 ring, a 1-cell cube) for Polygon mode; off: the dense sculpting mesh. The settings stay editable below the list until you sculpt.", "Новые примитивы создаются как низкополигональный каркас (сегментов: 12, колец: 1, куб с 1 "
     "ячейкой) для режима Polygon; выкл: плотная сетка для скульптинга. Параметры остаются доступными "
     "под списком до начала скульптинга."},
    {"Primitive", "Примитив"},
    {"This Part is still the primitive Append made: change its segments, rings, caps, radius or height here and it is built again (one undo step each). Sculpting, remeshing or editing its faces turns it into an ordinary mesh and the settings go; undo brings them back. Moving it whole with the Gizmo keeps them.", "Эта Часть все еще остается примитивом, созданным через Append: измените количество сегментов, "
     "колец, крышек, радиус или высоту здесь, и она будет перестроена (по одному шагу отмены на "
     "каждое действие). Скульптинг, перестроение сетки или редактирование граней превращают ее в "
     "обычную сетку, и параметры пропадают; отмена возвращает их. Перемещение целиком с помощью Gizmo "
     "сохраняет их."},
    {"Dense", "Плотная"},
    {"The low-poly cage for Polygon mode", "Низкополигональный каркас для режима Polygon"},
    {"The dense mesh for sculpting", "Плотная сетка для скульптинга"},
    {"Segments %d", "Сегментов: %d"},
    {"Cells %d", "Ячеек: %d"},
    {"Subdivisions %d", "Подразделений: %d"},
    {"Rings %d", "Колец: %d"},
    {"Cap rings %d", "Колец крышки: %d"},
    {"0: open ends; 1: a fan; more: rings of quads, then a fan", "0: открытые концы; 1: веер; больше: кольца из четырехугольников, затем веер"},
    {"Quad caps", "Четырехугольные крышки"},
    {"Caps as an all-quad grid with no pole (segments become a multiple of 4)", "Крышки в виде сетки только из четырехугольников без полюса (число сегментов становится кратным 4)"},
    {"Radius %.2f", "Радиус %.2f"},
    {"Top radius %.2f", "Верхний радиус %.2f"},
    {"Tube radius %.2f", "Радиус трубы %.2f"},
    {"Inner radius %.2f", "Внутренний радиус %.2f"},
    {"1: a fan; more: rings of quads, then a fan", "1: веер; больше: кольца из квадов, затем веер"},
    {"Arch", "Арка"},
    {"Bevel steps %d", "Шаги фаски %d"},
    {"Bowl", "Чаша"},
    {"Capsule", "Капсула"},
    {"Chain Link", "Звено цепи"},
    {"L-Beam", "Уголок"},
    {"Top size %.2f", "Размер верха %.2f"},
    {"U-Channel", "Швеллер"},
    {"Coil", "Пружина"},
    {"Cone", "Конус"},
    {"Curves", "Кривые"},
    {"Cylinder", "Цилиндр"},
    {"Dome", "Купол"},
    {"Egg", "Яйцо"},
    {"Gear", "Шестерня"},
    {"Hard surface", "Твердотельное"},
    {"Hole %.2f", "Отверстие %.2f"},
    {"I-Beam", "Двутавр"},
    {"Icosphere", "Икосфера"},
    {"Knot", "Узел"},
    {"Legs %.2f", "Опоры %.2f"},
    {"Loops %d", "Петли %d"},
    {"Pipe", "Труба"},
    {"Prism", "Призма"},
    {"Quad Sphere", "Квад-сфера"},
    {"Rounded Box", "Скругленный куб"},
    {"Rounded Cylinder", "Скругленный цилиндр"},
    {"Sides %d", "Стороны %d"},
    {"Stairs", "Лестница"},
    {"Star", "Звезда"},
    {"Tapered Box", "Сужающийся куб"},
    {"Teeth %d", "Зубья %d"},
    {"Thread depth %.2f", "Глубина резьбы %.2f"},
    {"Threaded Rod", "Резьбовая шпилька"},
    {"Tooth depth %.2f", "Глубина зуба %.2f"},
    {"Torus", "Тор"},
    {"Turns %d", "Витки %d"},
    {"Twists %d", "Скручивания %d"},
    {"Wire radius %.2f", "Радиус проволоки %.2f"},
    {"Solidify", "Solidify"},
    {"Centred", "По центру"},
    {"Give a flat, single-sided Part thickness in place: a back pushed along the normals by Thickness, joined by a rim of quads along every open edge, one closed mesh. For a Plane, or an Extract made with Thickness 0.", "Придать плоской односторонней Части толщину на месте: задняя сторона смещается по нормалям на "
     "величину Thickness и соединяется полосой четырехугольников по каждому открытому ребру в единую "
     "замкнутую сетку. Для Plane или Extract с Thickness 0."},
    {"Solidify centres the thickness on the surface, half in front and half behind, instead of all behind it.", "Solidify центрирует толщину относительно поверхности (половина спереди и половина сзади), а не "
     "размещает ее полностью позади."},
    {"Thickness Solidify adds, as a fraction of the Part's size (0.03 is 3%). Positive grows behind the surface, negative in front of it.", "Толщина, добавляемая Solidify, в долях от размера Части (0.03 - это 3%). Положительное значение "
     "наращивает позади поверхности, отрицательное - спереди."},
    {"Project Detail", "Project Detail"},
    {"Dist", "Расст."},

    // --- Geometry ---
    {"Subdivide", "Подразделить"},
    {"Subdivide (removes levels)", "Подразделить (удаляет уровни)"},
    {"Symmetry", "Симметрия"},
    {"Levels", "Уровни"},
    {"Cleanup", "Очистка"},
    {"Resolution (no levels)", "Разрешение (без уровней)"},
    {"No subdivision levels - Add Level adds them", "Уровней нет: Добавить уровень"},
    {"Remove levels %d to %d and the detail sculpted on them?", "Удалить уровни с %d по %d и детализацию на них?"},
    {"Remove levels 1 to %d? Level %d becomes the base mesh.", "Удалить уровни с 1 по %d? Уровень %d станет базовой сеткой."},
    {"Add Level", "Добавить уровень"},
    {"Micro Detail", "Micro Detail"},
    {"Subdivide and Remove Levels", "Подразделить и удалить уровни"},
    {"Freeze Levels and Proceed", "Freeze Levels и продолжить"},
    {"%d levels frozen (detail kept)", "Заморожено уровней: %d (детали сохранены)"},
    {"With Freeze Levels and Proceed, the detail is kept: Unfreeze Levels puts it back on new levels afterwards.", "При выборе Freeze Levels и продолжить детализация сохраняется: Unfreeze Levels затем переносит её обратно на новые уровни."},
    {"Keep the sculpted detail aside and turn the level shown into a plain mesh (step to Level 1 for the base cage), so you can remesh it or edit its polygons. Unfreeze Levels then adds levels again and puts the detail back on them.", "Сохраняет детали скульптинга отдельно и преобразует показанный уровень в обычный меш (перейдите на Уровень 1 для базового каркаса), чтобы можно было выполнить ремеш или редактировать полигоны. Затем Unfreeze Levels снова добавит уровни и вернёт на них детали."},
    {"Freeze Levels", "Freeze Levels"},
    {"Unfreeze Levels", "Unfreeze Levels"},
    {"Proceed", "Продолжить"},
    {"This Part has %d subdivision level, and %s works on one plain mesh.", "У этой Части %d уровень подразделения, а %s работает с одной обычной сеткой."},
    {"This Part has %d subdivision levels, and %s works on one plain mesh.", "У этой Части несколько уровней подразделения (%d), а %s работает с одной обычной сеткой."},
    {"With Proceed, %s works on the level shown and the levels go (Undo brings them back).", "При выборе Продолжить %s работает на показанном уровне, а уровни удаляются (Отменить вернёт их)."},
    {"Add levels to the edited base until it is as fine as before Freeze Levels, and put the frozen detail back on them (the lower levels follow). New forms far from the old surface stay smooth.", "Добавить уровни к изменённой базе, пока она не станет такой же плотной, как до Freeze Levels, и вернуть на них замороженные детали (нижние уровни подстроятся). Новые формы вдали от старой поверхности останутся гладкими."},
    {"This drops %d subdivision level. %s keeps the level shown as one plain mesh.", "Будет удалено уровней подразделения: %d. %s сохраняет отображаемый уровень как одну обычную сетку."},
    {"This drops %d subdivision levels. %s keeps the level shown as one plain mesh.", "Будет удалено уровней подразделения: %d. %s сохраняет отображаемый уровень как одну обычную сетку."},
    {"Undo brings the levels back.", "«Отменить» возвращает уровни."},
    {"Lower Level", "Понизить уровень"},
    {"Higher Level", "Повысить уровень"},
    {"Remove Below", "Удалить нижние"},
    {"Remove Above", "Удалить верхние"},
    {"Rebuild Lower Levels", "Перестроить нижние уровни"},
    {"Add Micro", "Добавить Micro"},
    {"Delete Micro", "Удалить Micro"},
    {"Bake Micro", "Запечь Micro"},
    {"Micro Surface Noise", "Шум поверхности Micro"},
    {"Streamed: full detail loads where you look and sculpt", "Потоковая передача: полная детализация загружается там, где вы смотрите и лепите"},
    {"Focus Detail keeps this micro level in a .sfdetail file beside the project and loads full detail only where you look "
     "and sculpt. Keep the file with the project.",
     "Focus Detail хранит этот уровень micro в файле .sfdetail рядом с проектом и загружает полную "
     "детализацию только там, где вы смотрите и лепите. Храните файл вместе с проектом."},
    {"Micro", "Micro"},
    {"Level", "Уровень"},
    {"Decimate", "Упростить"},
    {"Keep", "Сохранять"},
    {"Keep Face Groups", "Сохранять группы граней"},
    {"Keep Masked", "Оставить маску"},
    {"Follow Face Groups", "Следовать группам граней"},
    {"Keep Original", "Оригинал"},
    {"Keep Texture", "Сохранять текстуру"},
    {"Reduce the triangle count while keeping the shape. Sculpt layers are kept.",
     "Уменьшает число треугольников с сохранением формы. Слои лепки сохраняются."},
    {"Fraction of the triangles Decimate keeps.", "Доля треугольников, сохраняемых действием Decimate."},
    {"Mirror", "Отразить"},
    {"Make Symmetric", "Сделать симметричным"},
    {"Close Gaps", "Закрыть зазоры"},
    {"Fill holes", "Заполнить отверстия"},
    {"Remove Hidden", "Удалить скрытое"},

    // --- Quad Remesh and Remesh ---
    {"Quad Remesh", "Quad Remesh"},
    {"Quad Remesh Guides", "Направляющие Quad Remesh"},
    {"Target Quads", "Целевое число четырехугольников"},
    {"Size Variation", "Вариация размера"},
    {"Guide Strength", "Сила направляющих"},
    {"Guides", "Направляющие"},
    {"Use Vertex Paint", "Vertex Paint"},
    {"Keep Hard Edges", "Сохранять острые ребра"},
    {"Fill Holes First", "Сначала заполнить отверстия"},
    {"Fills the Part's open holes before remeshing, so the quads come out clean and watertight. Cracks are sewn, doubled points merged and loose triangles removed; the status line says what stayed open. Ignored with Keep Masked.", "Заполняет открытые отверстия части перед ремешем, чтобы квады получились чистыми и герметичными. Трещины зашиваются, дублирующиеся точки объединяются, одиночные треугольники удаляются; строка состояния сообщает, что осталось открытым. Игнорируется при «Оставить маску»."},
    {"Fuse Overlapping Pieces", "Слить перекрытия"},
    {"Pieces that cross or sit inside one another (a kitbash of overlapping shapes) first become one closed surface, so one click gives clean quads with no faces left inside. Pieces that touch nothing stay separate. Off: each piece is remeshed on its own.", "Части, которые пересекаются или находятся внутри друг друга (китбаш из перекрывающихся форм), сначала объединяются в одну замкнутую поверхность, поэтому один клик дает чистые четырехугольники без внутренних граней. Не соприкасающиеся части остаются отдельными. Откл.: каждая часть ремешится отдельно."},
    {"%zu overlapping pieces fused into one surface", "%zu перекрывающихся частей объединены в одну поверхность"},
    {"Quality Report", "Отчет о качестве"},
    {"no curves", "нет кривых"},
    {"%zu curves (%zu loops)", "Кривых: %zu (петель: %zu)"},
    {"%zu polygons", "Полигонов: %zu"},
    {"%s: %zu quads in %.1f s", "%s: четырехугольников: %zu за %.1f s"},
    {"%zu piece(s) used the legacy method", "Использован устаревший метод (частей): %zu"},
    {"Corners off square: %.1f deg mean, %.0f deg worst 1%%",
     "Отклонение углов: среднее %.1f deg, худший %.0f deg (1%%)"},
    {"Poles: %zu  (3 edges %zu, 5 edges %zu, other %zu)", "Полюсов: %zu  (3 ребра: %zu, 5 ребер: %zu, прочих: %zu)"},
    {"Distance to the sculpt: %.3f%% mean, %.2f%% max", "Расстояние до скульптуры: среднее %.3f%%, макс. %.2f%%"},
    {"Resolution", "Разрешение"},
    {"Remeshing", "Ремешинг"},
    {"Remesh after each stroke", "Ремешинг после каждого мазка"},
    {"Remesh after each stroke: skipped, this Part has subdivision levels (a remesh would remove them). %s",
     "Ремешинг после каждого мазка: пропущено, у этой Части есть уровни подразделения (ремешинг "
     "удалит их). %s"},
    {"Remesh after each stroke: skipped, this Part has sculpt layers (a remesh would remove them). %s",
     "Ремешинг после каждого мазка: пропущено, у этой Части есть слои лепки (ремешинг удалит их). %s"},
    {"%s remeshes it anyway.",
     "%s все равно выполняет ремешинг."},
    {"Tool > Remesh > Remesh remeshes it anyway.",
     "Tool > Remesh > Remesh все равно выполняет ремешинг."},
    {"Cancel", "Отмена"},
    {"Stop the remesh; the Part stays as it is.", "Остановить ремешинг; Часть останется без изменений."},
    {"Remesh for sculpting", "Ремешинг для лепки"},

    // --- Masking ---
    {"Clear", "Очистить"},
    {"All", "Все"},
    {"Blur", "Размыть"},
    {"Sharpen", "Повысить резкость"},
    {"Grow", "Расширить"},
    {"Shrink", "Сузить"},
    {"By cavity", "По впадинам"},
    {"By face group", "По группе граней"},
    {"By peaks", "По пикам"},
    {"By colour", "По цвету"},
    {"By facing", "По направлению"},
    {"By border", "По границе"},
    {"Shapes", "Формы"},
    {"Mask by", "Маска по"},
    {"Adjust", "Настроить"},
    {"Mask by options", "Параметры маски по"},
    {"Face group %d", "Группа граней %d"},
    {"Passes", "Проходы"},
    {"Mask Strength", "Интенсивность маски"},
    {"Threshold", "Порог"},
    {"Clear Mask", "Очистить маску"},
    {"Invert Mask", "Инвертировать маску"},
    {"Mask All", "Замаскировать все"},
    {"Mask brush", "Кисть Mask"},
    {"Unmask everything (Mask Pen: Ctrl + drag background)", "Снять маску со всего (Mask Pen: Ctrl + перетаскивание фона)"},
    {"Ctrl + click background", "Ctrl + щелчок по фону"},
    {"Mask creases and folds (replaces the mask; uses the mask strength)",
     "Маскировать складки и заломы (заменяет маску; использует интенсивность маски)"},
    {"Mask one face group (replaces the mask)", "Маскировать одну группу граней (заменяет маску)"},

    // --- Face Groups and Visibility ---
    {"By normals", "По нормалям"},
    {"By pieces", "По частям"},
    {"From mask", "Из маски"},
    {"Clear groups", "Очистить группы"},
    {"Angle", "Угол"},
    {"Group from Mask", "Группа из маски"},
    {"Group by UVs", "Группировать по UV"},
    {"Masked triangles become a new group", "Замаскированные треугольники образуют новую группу"},
    {"New group wherever the surface turns more than the angle",
     "Новая группа везде, где поворот поверхности больше угла"},
    {"One group per disconnected piece", "По группе на каждый несвязанный фрагмент"},
    {"Visible face groups", "Видимые группы граней"},
    {"Hide face group under cursor", "Скрыть группу граней под курсором"},
    {"Isolate face group under cursor", "Изолировать группу граней под курсором"},
    {"Show only this", "Показать только эту"},
    {"Show all", "Показать все"},
    {"Unhide all", "Все"},
    {"Invert visible", "Инвертировать видимое"},
    {"Hide", "Скрыть"},
    {"Show", "Показ"},
    {"Ctrl+Shift+click a group to isolate it, +Alt to hide it, on the background to show all.\nCtrl+Shift+drag hides outside the rectangle, lasso or circle (Alt: inside).", "Ctrl+Shift+щелчок по группе изолирует ее, +Alt скрывает ее, по фону - показывает "
     "все.\nCtrl+Shift+перетаскивание скрывает вне прямоугольника, лассо или круга (Alt: внутри)."},

    // --- Layers, paint, texture ---
    {"New paint layer", "Новый слой рисования"},
    {"Delete layer", "Удалить слой"},
    {"Opacity", "Непрозр."},
    {"Blend mode", "Режим смешивания"},
    {"Texture", "Текстура"},
    {"New Texture", "Новая текстура"},
    {"Import Texture", "Импорт текстуры"},
    {"Delete Texture", "Удалить текстуру"},
    {"Ignore vertex colour", "Игнорировать цвет вершин"},
    {"Leave the Part's vertex colours out while it has a texture. They multiply the texture's colour otherwise, so a texture baked from the vertex paint (Vertex Paint > Texture) looks twice as dark with the vertex paint still on. Off: as before. Saved in the project.",
     "Не учитывать цвета вершин Части, пока у неё есть текстура. Иначе они умножаются на цвет текстуры, из-за чего текстура, запечённая из покраски вершин (Vertex Paint > Текстура), выглядит вдвое темнее при включённой покраске вершин. Выкл.: как раньше. Сохраняется в проекте."},
    {"Vertex Paint > Texture", "Vertex Paint > Текстура"},
    {"Texture > Vertex Paint", "Текстура > Vertex Paint"},
    {"Texture size", "Размер текстуры"},
    {"Auto UV", "Авто UV"},
    {"Eyedropper", "Пипетка"},
    {"Pick colour", "Выбрать цвет"},
    {"Switch Color", "Поменять цвета"},
    {"Main colour", "Основной цвет"},
    {"Second colour", "Второй цвет"},

    // --- Transform and the gizmo ---
    {"Gizmo", "Гизмо"},
    {"Front view", "Вид спереди"},
    {"Back view", "Вид сзади"},
    {"Left view", "Вид слева"},
    {"Right view", "Вид справа"},
    // The orientation widget's sides (Draw > Camera > Corner gizmo; Top, Bottom, Front and Rear have entries elsewhere)
    {"Right", "Справа"},
    {"Left", "Слева"},
    {"Corner gizmo", "Угловое гизмо"},
    {"Orientation", "Ориентация"},
    {"Corner gizmo: the X / Y / Z axes in the corner of the canvas. Click an end to look from that side, drag the disc "
     "to orbit.",
     "Угловое гизмо: оси X / Y / Z в углу холста. Щелкните по концу оси для вида с этой стороны, "
     "перетащите диск для вращения."},
    {"Corner gizmo: the orientation widget, the axes through a glass ball with a dot at each end. Click a dot to look from "
     "that side with a short move (the dot facing you again: the opposite side), drag it to orbit, double-click to frame "
     "the model.",
     "Угловое гизмо: виджет ориентации, оси внутри стеклянной сферы с точкой на каждом конце. "
     "Щелкните по точке для быстрого перехода к виду с этой стороны (точка снова перед вами: "
     "противоположная сторона), перетащите для вращения, дважды щелкните для центрирования модели."},
    {"Position", "Положение"},
    {"Top left", "Сверху слева"},
    {"Top right", "Сверху справа"},
    {"Position: the corner gizmo and the View Figure at the top left of the canvas.",
     "Положение: угловое гизмо и View Figure в верхнем левом углу холста."},
    {"Position: the corner gizmo and the View Figure at the top right of the canvas.",
     "Положение: угловое гизмо и View Figure в верхнем правом углу холста."},
    {"Corner gizmo: nothing in the corner of the canvas.", "Угловое гизмо: ничего в углу холста."},
    {"Top view", "Вид сверху"},
    {"Bottom view", "Вид снизу"},
    {"Opposite side", "Противоположная сторона"},
    {"Orbit left", "Вращать влево"},
    {"Orbit right", "Вращать вправо"},
    {"Orbit up", "Вращать вверх"},
    {"Orbit down", "Вращать вниз"},
    {"Zoom in", "Приблизить"},
    {"Zoom out", "Отдалить"},
    {"Orthographic", "Ортографический"},
    {"Larger brush", "Увеличить кисть"},
    {"Smaller brush", "Уменьшить кисть"},
    {"Pivot", "Опорная точка"},

    // --- Preferences > Saving & Layouts ---
    {"Customize Shelves", "Настроить полки"},
    {"Save Layout", "Сохранить раскладку"},
    {"Save Preferences Now", "Сохранить настройки сейчас"},
    {"Revert to Saved Layout", "Вернуться к сохраненной раскладке"},
    {"Reset Layout and Shortcuts", "Сбросить раскладку и горячие клавиши"},
    {"Reset Layout", "Сбросить раскладку"},
    {"Put back on the shelf: ", "Вернуть на полку: "},
    {"Back to the built-in shelves, trays and panels, with every panel in the main window. Shortcuts and preferences stay. Always works, whatever state the layout is in (a layout that can't be used: start with --reset-layout).",
     "Возврат к встроенным полкам и панелям со всеми панелями в главном окне. Горячие клавиши и "
     "настройки сохраняются. Работает всегда, независимо от состояния раскладки (если раскладку "
     "невозможно использовать: запустите с --reset-layout)."},
    {"Import Interface", "Импорт интерфейса"},
    {"Export Interface", "Экспорт интерфейса"},
    {"Preferences, shortcuts and the layout save themselves. Save Layout sets the layout Revert to Saved Layout returns to.",
     "Настройки, горячие клавиши и раскладка сохраняются автоматически. «Сохранить раскладку» задает "
     "раскладку, к которой возвращает «Вернуться к сохраненной раскладке»."},

    // --- Preferences > Interface ---
    {"Language", "Язык"},
    {"Language:", "Язык:"},
    {"Change", "Изменить"},
    {"SculptForge is in %s.", "Язык SculptForge: %s."},
    {"Units", "Единицы"},
    {"OBJ/PLY in", "OBJ/PLY в"},
    {"Part size", "Размер Части"},
    {"Export size", "Размер экспорта"},
    {"Active Part only", "Только активная часть"},
    {"Exports write only the active Part (even if it is hidden), not every visible Part.",
     "Экспорт записывает только активную Часть (даже скрытую), а не все видимые Части."},
    {"The unit sizes show in: the brush size, the Part size in Tool and the export size in File. SculptForge works in metres; this only changes how sizes read.", "Единицы измерения отображаются в: размере кисти, размере Части в Tool и размере экспорта в "
     "File. SculptForge работает в метрах; это меняет только отображение размеров."},
    {"OBJ and PLY files have no units. Their numbers are read in this unit (mm for most 3D printing files, m for Blender and game tools), and exporting OBJ or PLY writes them back in the unit they were opened with, so a part keeps its size. STL is always millimetres.", "Файлы OBJ и PLY не содержат единиц измерения. Их значения считываются в этих единицах (мм для "
     "большинства файлов 3D-печати, м для Blender и игровых инструментов), а экспорт OBJ или PLY "
     "записывает их обратно в единицах, в которых они были открыты, сохраняя размер части. STL - "
     "всегда в миллиметрах."},
    {"The active Part's width x height x depth (X, Y, Z). The unit is set in Preferences > Interface > Units; STL exports write it in millimetres.", "Ширина x высота x глубина активной Части (X, Y, Z). Единицы задаются в Preferences > Interface "
     "> Units; при экспорте в STL запись ведется в миллиметрах."},
    {"The language of menus, palettes, shelves and messages. Brush and tool names (Quad Remesh, Forge Spheres, "
     "Clay Block...) stay as they are.",
     "Язык меню, палитр, полок и сообщений. Имена кистей и инструментов (Quad Remesh, Forge Spheres, "
     "Clay Block...) остаются без изменений."},
    {"Ask before dropping subdivision levels", "Спрашивать до сброса уровней"},
    {"Subdivide, Voxel and Quad Remesh, Decimate, Delete Masked or Hidden, Split, Mirror, Make Symmetric and Merge by Distance remove the subdivision levels of a Part that has them. On: they ask first (Ctrl+Z brings the levels back). Off: they go straight through.",
     "Subdivide, Voxel и Quad Remesh, Decimate, Delete Masked or Hidden, Split, Mirror, Make "
     "Symmetric и Merge by Distance удаляют уровни подразделения Части, если они есть. Вкл: сначала "
     "запрашивается подтверждение (Ctrl+Z возвращает уровни). Выкл: выполняются сразу."},
    {"Ctrl+hover help", "Подсказка по Ctrl+наведению"},
    {"Help box opacity", "Непрозрачность окна справки"},
    {"Tooltip delay", "Задержка всплывающей подсказки"},
    {"One sub-palette open", "Одна открытая подпалитра"},
    {"Reduce motion", "Уменьшить движение"},
    {"Auto collapse left tray", "Автосворачивание левой панели"},
    {"Auto collapse right tray", "Автосворачивание правой панели"},
    {"Palettes strictly A-Z", "Палитры строго по алфавиту"},
    {"Left-handed layout", "Интерфейс для левшей"},
    {"Shelf tiles", "Плитки полок"},
    {"Interface size", "Размер интерфейса"},
    {"Smaller", "Меньше"},
    {"Larger", "Больше"},
    {"The size of text and buttons, the same as Preferences > Interface > UI scale.", "Размер текста и кнопок, то же, что Настройки > Интерфейс > Масштаб интерфейса."},
    {"Click to show the tools", "Щёлкните, чтобы показать инструменты"},
    {"Tap to show the tools", "Нажмите, чтобы показать инструменты"},
    {"Menu size", "Размер меню"},
    {"Menu size:", "Размер меню:"},
    {"Make the menus smaller or larger: Compact, Normal or Large (Preferences > Interface).",
     "Сделайте меню меньше или больше: Компактный, Обычный или Крупный (Настройки > Интерфейс)."},
    {"Makes the shelves, tiles, text and spacing of the menus smaller or larger together: Compact 85%, Normal 100%, Large 120% (a phone tops out at 110%). Applied when you let the slider go. It adds to the UI scale below.",
     "Вместе уменьшает или увеличивает панели, плитки, текст и отступы меню: Компактный 85%, Обычный 100%, Крупный 120% (на телефоне не более 110%). Применяется, когда вы отпускаете ползунок. Складывается с масштабом интерфейса ниже."},
    {"Swipe in from the edge to show the tools", "Проведите от края, чтобы показать инструменты"},
    {"UI scale", "Масштаб интерфейса"},
    {"Automatic", "Автоматически"},
    {"Rotation", "Вращение"},
    {"Free", "Свободное"},
    {"Orbit lock",
     "Блокировка вращения"},
    {"Y (turntable)",
     "Y (поворотный стол)"},
    {"Rotation drags turn the view about the screen's axes and can roll it over the top (the default). "
     "Saved with the preferences.",
     "Вращение перетаскиванием поворачивает вид вокруг осей экрана и может переворачивать его через "
     "верх (по умолчанию). Сохраняется в настройках."},
    {"Rotation drags turn the view like a turntable: the model stays upright and turns about its vertical "
     "(Y) axis. Saved with the preferences.",
     "Вращение перетаскиванием поворачивает вид как поворотный стол: модель остается вертикальной и "
     "поворачивается вокруг своей вертикальной оси (Y). Сохраняется в настройках."},
    {"Rotation drags turn the view about the world X axis only (red): from the front, an up or down drag "
     "tips the model towards you or away. Shift still snaps to a side view; the axis gizmo shows the "
     "lock. Saved with the preferences.",
     "Вращение перетаскиванием поворачивает вид только вокруг мировой оси X (красная): при виде "
     "спереди перетаскивание вверх или вниз наклоняет модель к вам или от вас. Shift по-прежнему "
     "привязывает к виду сбоку; гизмо осей показывает блокировку. Сохраняется в настройках."},
    {"Rotation drags turn the view about the world Z axis only (blue): from the front, a drag around the "
     "middle turns the model like a wheel. Shift still snaps to a side view; the axis gizmo shows the "
     "lock. Saved with the preferences.",
     "Вращение перетаскиванием поворачивает вид только вокруг мировой оси Z (синяя): при виде спереди "
     "перетаскивание вокруг центра вращает модель как колесо. Shift по-прежнему привязывает к виду "
     "сбоку; гизмо осей показывает блокировку. Сохраняется в настройках."},
    {"Turntable", "Поворотный стол"},
    {"Camera notch", "Ступень камеры"},
    {"Always reserve", "Всегда резервировать"},
    {"Off", "Выкл"},
    {"Hold Ctrl and point at any control to see what it does and its shortcut. Ctrl+Alt shows a command's scripting "
     "parameters.",
     "Удерживайте Ctrl и наведите курсор на любой элемент, чтобы увидеть его назначение и горячую "
     "клавишу. Ctrl+Alt показывает параметры команды для скриптов."},
    {"How solid the Ctrl-help box is.", "Степень непрозрачности окна справки по Ctrl."},
    {"How long to point at an icon-only button (or a clipped label) before its name appears.",
     "Время наведения на кнопку без текста (или сокращенную подпись) до появления ее названия."},
    {"Opening a sub-palette closes the others in that palette. Shift+click opens more than one.",
     "Открытие подпалитры закрывает остальные в этой палитре. Shift+щелчок открывает несколько."},
    {"Opening a palette in the left tray collapses the others when they would not fit.",
     "Открытие палитры в левой панели сворачивает остальные, если они не помещаются."},
    {"Opening a palette in the right tray collapses the others when they would not fit.",
     "Открытие палитры в правой панели сворачивает остальные, если они не помещаются."},
    {"Mirror the shelves and trays: tools on the left, navigation on the right.",
     "Зеркальное расположение полок и панелей: инструменты слева, навигация справа."},
    {"How big the brush tiles on the bottom shelf are. Small leaves the most room for the model.",
     "Размер плиток кистей на нижней полке. Маленький оставляет больше всего места для модели."},

    // --- Preferences > Input ---
    {"Style", "Стиль"},
    {"Classic sculpting keys", "Классические клавиши лепки"},
    {"Ctrl-drag on the background zooms while nothing is masked. Rectangle Mask (Tool > Masking) or the Classic sculpting keys (Preferences > Input) draw a mask rectangle.",
     "Перетаскивание с Ctrl по фону масштабирует вид, пока ничего не замаскировано. Rectangle Mask (Инструмент > Маскирование) или Классические клавиши лепки (Настройки > Ввод) рисуют прямоугольник маски."},
    {"Blender", "Blender"},
    {"Maya", "Maya"},
    {"SculptForge", "SculptForge"},
    {"Emulate Numpad", "Эмуляция Numpad"},
    {"Right click opens the Quick Menu", "Правый щелчок открывает Quick Menu"},
    {"Hold Space and drag to move the camera", "Удерживайте Space и перетаскивайте для перемещения камеры"},
    {"Start strokes off the model", "Начинать мазки вне модели"},
    {"Sculpt: drag on the model. Turn: drag beside it. Zoom: pinch. Move: two fingers. Undo: the Undo button.",
     "Лепка: тяните по модели. Поворот: тяните рядом. Зум: щипок. Сдвиг: два пальца. Отмена: кнопка «Отменить»."},
    {"Sculpt: drag on the model. Turn: middle-drag. Zoom: wheel. Move: Shift+middle-drag. Undo: Ctrl+Z.",
     "Лепка: тяните по модели. Поворот: перетаскивание средней кнопкой. Зум: колесо. Сдвиг: Shift+перетаскивание средней кнопкой. Отмена: Ctrl+Z."},
    {"Sculpt: drag on the model. Turn: Alt+left-drag. Zoom: wheel. Move: Alt+middle-drag. Undo: Ctrl+Z.",
     "Лепка: тяните по модели. Поворот: Alt+перетаскивание левой кнопкой. Зум: колесо. Сдвиг: Alt+перетаскивание средней кнопкой. Отмена: Ctrl+Z."},
    {"Sculpt: drag on the model. Turn: right-drag. Zoom: wheel. Move: Alt+drag. Undo: Ctrl+Z.",
     "Лепка: тяните по модели. Поворот: перетаскивание правой кнопкой. Зум: колесо. Сдвиг: Alt+перетаскивание. Отмена: Ctrl+Z."},
    {"How to turn, zoom and undo",
     "Как вращать, масштабировать и отменять"},
    {"Where are you starting from?",
     "С чего начнём?"},
    {"New to sculpting",
     "Я новичок в скульптинге"},
    {"I've sculpted before",
     "Я уже лепил(а)"},
    {"Use the keys you know?",
     "Использовать привычные клавиши?"},
    {"Blender keys",
     "Клавиши Blender"},
    {"Keep SculptForge keys",
     "Оставить клавиши SculptForge"},
    {"Keep the keys as they are. Preferences > Input changes them any time.",
     "Оставить клавиши как есть. Настройки > Ввод меняют их в любой момент."},
    {"Same as New to sculpting. The question is not asked again; Preferences > Interface > Starting point changes it.",
     "То же, что Я новичок в скульптинге. Вопрос больше не задаётся; Настройки > Интерфейс > С чего начать меняют ответ."},
    {"New here? Your first sculpt (10 min)",
     "Впервые здесь? Ваша первая скульптура (10 мин)"},
    {"Starting point",
     "С чего начать"},
    {"New to sculpting keeps the short how-to line over the 3D view (how to turn, zoom and undo); I've sculpted before hides it. Nothing is locked either way; Preferences > Hints and Preferences > Input change the rest.",
     "Я новичок в скульптинге оставляет короткую подсказку над 3D-видом (как вращать, масштабировать и отменять); Я уже лепил(а) скрывает её. Ничего не блокируется; остальное меняют Настройки > Подсказки и Настройки > Ввод."},
    {"Getting started",
     "Начало работы"},
    {"The lesson, the quick tour, a starter head, the language, the look and the keys, in one window.",
     "Урок, быстрый тур, стартовая голова, язык, оформление и клавиши в одном окне."},
    {"Strokes start off the model", "Мазки начинаются вне модели"},
    {"Toggle strokes off the model", "Переключить начало мазков вне модели"},
    {"Cursor follows surface", "Курсор следует за поверхностью"},
    {"The PBR view on and off: on shows the texture's material channels lit by an environment, off is the Lit Sphere shading again (the same as Material > Viewport Shading).",
     "Режим PBR включен и выключен: включенный показывает каналы материалов текстуры, освещенные окружением, выключенный - снова затенение Lit Sphere (то же самое, что и Материал > Затенение окна просмотра)."},
    {"The brush ring lies on the model under the pointer, turned to the form of the surface (on), or stays a flat circle on the screen (off): the same switch as Preferences > Cursor > Cursor follows surface.",
     "Кольцо кисти лежит на модели под указателем, повторяя форму поверхности (вкл), или остается плоским кругом на экране (выкл): тот же переключатель, что и Настройки > Курсор > Курсор следует за поверхностью."},
    {"Hide ring while stroking", "Скрывать кольцо во время мазка"},
    {"Outlines", "Контуры"},
    {"Don't show again", "Больше не показывать"},
    {"Hints", "Подсказки"},
    {"Show hints in the viewport", "Показывать подсказки во вьюпорте"},
    {"Show all hints again", "Показать все подсказки снова"},
    {"Previewing an LOD", "Предпросмотр LOD"},
    {"Face landmark steps", "Шаги ориентиров лица"},
    {"Subtle", "Слабо"},
    {"Outline opacity", "Непрозрачность контура"},
    {"Pop-up colours", "Цвет окон"},
    {"By role", "По роли"},
    {"Pop-up colours: by role", "Цвета всплывающих окон: по роли"},
    {"Pop-up colours: plain", "Цвета всплывающих окон: обычные"},
    {"Pop-ups in the panels' own colours, as before 0.12.15.", "Всплывающие окна в собственных цветах панелей, как до 0.12.15."},
    {"Pop-ups show what they are with a strip, an edge and an icon in one colour: tips and help blue, the welcome and the quick tour teal, What's New orange, warnings amber, deletes red. The default.", "Всплывающие окна показывают свой тип полосой, рамкой и значком одного цвета: советы и справка - "
     "синий, приветствие и краткий тур - бирюзовый, What's New - оранжевый, предупреждения - "
     "янтарный, удаление - красный. По умолчанию."},
    {"Viewport cursor", "Курсор во вьюпорте"},
    {"Crosshair", "Перекрестие"},
    {"Arrow", "Стрелка"},
    {"Import Blender keymap", "Импорт раскладки Blender"},
    {"Quick Menu", "Quick Menu"},

    // --- Preferences > Hotkeys ---
    {"Filter", "Фильтр"},
    {"press a key", "нажмите клавишу"},
    {"Default shortcuts", "Горячие клавиши по умолчанию"},

    // --- Preferences > Navigation (NavBindings.h, Config.cpp drawNavigationSection) ---
    {"%s and %s both use %s: %s wins. Change one of them.", "%s и %s используют %s: выбран %s. Измените один из них."},
    {"Hold to orbit", "Удерживать для вращения"},
    {"Hold to pan", "Удерживать для панорамирования"},
    {"Hold to zoom", "Удерживать для масштабирования"},
    {"No key by default. Hold the key you bind here and drag anywhere on the canvas, with any mouse button or the pen, to turn the view: it never sculpts while the key is down. Preferences > Navigation sets it beside the other camera keys.", "По умолчанию клавиша не назначена. Удерживайте назначенную здесь клавишу и перетаскивайте в "
     "любом месте холста любой кнопкой мыши или пером для поворота вида: лепка не выполняется, пока "
     "клавиша нажата. Preferences > Navigation задает ее рядом с другими клавишами камеры."},
    {"No key by default. Hold the key you bind here and drag anywhere on the canvas, with any mouse button or the pen, to pan the view: it never sculpts while the key is down. Preferences > Navigation sets it beside the other camera keys.", "По умолчанию клавиша не назначена. Удерживайте назначенную здесь клавишу и перетаскивайте в "
     "любом месте холста любой кнопкой мыши или пером для панорамирования вида: лепка не выполняется, "
     "пока клавиша нажата. Preferences > Navigation задает ее рядом с другими клавишами камеры."},
    {"No key by default. Hold the key you bind here and drag anywhere on the canvas, with any mouse button or the pen, to zoom: drag up to come closer, down to back away (the Classic sculpting keys the other way round). Preferences > Navigation sets it beside the other camera keys.", "По умолчанию клавиша не назначена. Удерживайте назначенную здесь клавишу и перетаскивайте в "
     "любом месте холста любой кнопкой мыши или пером для масштабирования: вверх - приблизить, вниз - "
     "отдалить (в схеме «Classic sculpting keys» - наоборот). Preferences > Navigation задает ее "
     "рядом с другими клавишами камеры."},
    {"Hold a key and drag with any button or the pen, or drag with a mouse button and Ctrl, Shift or Alt. Nothing is set until you choose it: the key style's own gestures stay.", "Удерживайте клавишу и перетаскивайте любой кнопкой или пером либо перетаскивайте кнопкой мыши с "
     "Ctrl, Shift или Alt. Ничего не назначено, пока вы не выберете действие: собственные жесты стиля "
     "клавиш сохраняются."},
    {"Hold key", "Клавиша удержания"},
    {"Drag gesture", "Жест перетаскивания"},
    {"The mouse button that drags this camera move, with the keys beside it held: Left needs Ctrl, Shift or Alt (a plain left drag sculpts). None: the key style's own gestures. A gesture set here comes first, before what the key style does with that button; the warning under the list says what it takes over.", "Кнопка мыши, выполняющая это перемещение камеры при удержании указанных рядом клавиш: для Left "
     "нужны Ctrl, Shift или Alt (простое перетаскивание с Left выполняет лепку). «Нет»: собственные "
     "жесты стиля клавиш. Жест, заданный здесь, имеет приоритет перед действием стиля клавиш для этой "
     "кнопки; предупреждение под списком сообщает, что именно переопределяется."},
    {"Hold this key with the button for the gesture. Orange: part of the gesture.", "Удерживайте эту клавишу вместе с кнопкой для выполнения жеста. Оранжевый: часть жеста."},
    {"Also bound to:", "Также назначено на:"},
    {"View keys", "Клавиши вида"},
    {"Pen buttons", "Кнопки пера"},
    {"Navigation defaults", "Настройки навигации по умолчанию"},
    {"The hold keys unbound, no drag gestures, the view keys above back to the key style's defaults, and the pen's side buttons as the Tablet defaults. Other shortcuts stay as they are.", "Клавиши удержания не назначены, жесты перетаскивания отключены, клавиши вида выше возвращены к "
     "значениям по умолчанию для стиля клавиш, а боковые кнопки пера настроены по умолчанию для "
     "Tablet. Остальные горячие клавиши сохраняются без изменений."},
    {"a plain left drag sculpts: add Ctrl, Shift or Alt", "простое перетаскивание с Left выполняет лепку: добавьте Ctrl, Shift или Alt"},
    {"is also", "также назначено на"},
    {"takes over", "переопределяет"},
    {"Orbit", "Вращение"},
    {"Pan", "Панорамирование"},
    {"Middle", "Средняя"},
    // --- Preferences > Display, Library, Tablet, Performance, Updates, Autosave ---
    {"Show at startup", "Показывать при запуске"},
    {"Fix triangle winding on import", "Исправлять ориентацию треугольников при импорте"},
    {"Opening a model file turns triangles wound against their neighbours, and closed pieces wound inside out, the right way (the status line says how many); otherwise such a file shows holes where back faces are hidden. Off: the file's windings stay as they are. Nothing is merged or deleted either way.",
     "При открытии файла модели треугольники, ориентированные против соседей, и замкнутые части, вывернутые наизнанку, разворачиваются правильно (в строке состояния указано сколько); иначе в таком файле видны дыры там, где скрыты задние грани. Выкл.: ориентация из файла остаётся как есть. В обоих случаях ничего не объединяется и не удаляется."},
    {"Show startup splash", "Показывать заставку при запуске"},
    {"Show the SculptForge logo for half a second or more at every start. Turn it off for an instant start. Applies at the next start.",
     "Показывать логотип SculptForge на полсекунды или дольше при каждом запуске. Отключите для "
     "мгновенного запуска. Применяется при следующем запуске."},
    {"Show Library at startup", "Показывать Библиотеку при запуске"},
    {"Placement", "Расположение"},
    {"Top", "Сверху"},
    {"Bottom", "Снизу"},
    {"Rows", "Строки"},
    {"Library folder", "Папка Библиотеки"},
    {"Use the default folder", "Использовать папку по умолчанию"},
    {"Mouse & pen", "Мышь и перо"},
    {"Ignore fingers while the pen is near", "Игнорировать пальцы при приближении пера"},
    {"Palm rejection", "Защита от касаний ладонью"},
    {"A hand resting on the screen while you draw is not a touch: fingers that land while the pen is in range, and for a moment after it leaves, do nothing. A trackpad is never ignored. On by default on Android.",
     "Рука, лежащая на экране во время рисования, не считается касанием: пальцы, коснувшиеся экрана, "
     "пока перо находится в рабочей зоне и короткое время после его отведения, игнорируются. Трекпад "
     "никогда не игнорируется. Включено по умолчанию на Android."},
    {"Mouse mode (relative)", "Режим мыши (относительный)"},
    {"Mouse mode", "Режим мыши"},
    {"View speed", "Скорость вида"},
    {"View speed %.2f", "Скорость вида %.2f"},
    {"How far the pen turns, pans and zooms the view, against the mouse's 1.00. A tablet spreads its whole area over "
     "the screen, so a short pen movement crosses many pixels: if the view spins too fast with the pen, turn this down.",
     "Насколько перо поворачивает, панорамирует и масштабирует вид по сравнению со значением 1.00 для "
     "мыши. Вся площадь планшета проецируется на экран, поэтому короткое движение пера покрывает "
     "много пикселей: если вид вращается слишком быстро при работе пером, уменьшите это значение."},
    {"Pressure curve", "Кривая нажима"},
    {"Pressure test", "Тест нажима"},
    {"Pressure meter", "Индикатор нажима"},
    {"Tablet defaults", "Параметры планшета по умолчанию"},
    {"Tilt  X %+.0f\xc2\xb0   Y %+.0f\xc2\xb0", "Наклон  X %+.0f°   Y %+.0f°"},
    {"Min", "Мин"},
    {"Max", "Макс"},
    {"Minimum", "Минимум"},
    {"Maximum", "Максимум"},
    {"Full at", "Максимум при"},
    {"Full pressure at", "Полный нажим при"},
    {"Curve", "Кривая"},
    {"Pen", "Перо"},
    {"Keyboard", "Клавиатура"},
    {"Bring the pen close to the tablet. Pressure works through the system's tablet driver.",
     "Поднесите перо близко к планшету. Нажим работает через системный драйвер планшета."},
    {"Bring the pen close to the tablet. Wacom: turn on \"Use Windows Ink\" in Wacom Tablet Properties > Mapping; "
     "Huion / XP-Pen: enable Windows Ink in the driver.",
     "Поднесите перо близко к планшету. Wacom: включите «Use Windows Ink» в Wacom Tablet Properties > "
     "Mapping; Huion / XP-Pen: включите Windows Ink в драйвере."},
    {"SpaceMouse (experimental)", "SpaceMouse (экспериментально)"},
    {"Use SpaceMouse", "Использовать SpaceMouse"},
    {"SpaceMouse speed", "Скорость SpaceMouse"},
    {"SpaceMouse defaults", "Параметры SpaceMouse по умолчанию"},
    {"Speed", "Скорость"},
    {"Dead zone", "Мертвая зона"},
    {"Dominant axis", "Доминирующая ось"},
    {"Lock rotation to turntable", "Блокировать вращение поворотным столом"},
    {"Flat shading", "Плоское затенение"},
    {"Flat shading (on): every polygon shows its own face. Off: smooth shading, the default. The same as Material > Smooth | Flat; Parts set to Smooth or Flat keep their own. A preference, saved automatically.", "Плоское затенение (вкл.): каждый полигон отображает свою грань. Выкл.: сглаженное затенение, по "
     "умолчанию. Аналогично Material > Smooth | Flat; Части со значением Smooth или Flat сохраняют "
     "собственное. Настройка, сохраняется автоматически."},
    {"Rotation drags turn the view like a turntable, the model upright (on), or freely about the screen's axes (off). The same as View > Orbit lock: Y (turntable) or Free. Saved with the preferences.", "Перетаскивание для вращения поворачивает вид как поворотный стол, удерживая модель вертикально "
     "(вкл.), либо свободно вокруг осей экрана (выкл.). Аналогично View > Orbit lock: Y (turntable) "
     "или Free. Сохраняется в настройках."},
    {"Plug it in. If 3DxWare is installed it may keep the device to itself: see the Navigation page of the guide.",
     "Подключите устройство. Если установлена 3DxWare, она может удерживать устройство: см. страницу "
     "«Навигация» в руководстве."},
    {"Push the cap: if the bars below stay still, another program (3DxWare, spacenavd) holds the SpaceMouse. See the "
     "Navigation page of the guide.",
     "Нажмите на джойстик: если полосы ниже неподвижны, другая программа (3DxWare, spacenavd) "
     "удерживает SpaceMouse. См. страницу «Навигация» в руководстве."},
    {"Opened, but no motion arrives while the 3Dconnexion driver runs: it keeps the cap's input "
     "to itself. Quit the driver (its menu bar or tray icon) while you sculpt here and start it "
     "again afterwards, or turn the view with the pen, mouse or trackpad.",
     "Открыто, но движения не поступают, пока работает драйвер 3Dconnexion: он забирает ввод с "
     "джойстика себе. Закройте драйвер (через значок в строке меню или трее), пока лепите здесь,"
     " и запустите его снова позже, или вращайте вид пером, мышью или трекпадом."},
    {"No joysticks or game controllers seen.", "Джойстики или игровые контроллеры не обнаружены."},
    {"Plug it in. SculptForge reads it as a joystick (/dev/input): you need read access to it, and spacenavd may hold "
     "it. See the Navigation page of the guide.",
     "Подключите устройство. SculptForge считывает его как джойстик (/dev/input): требуется доступ на "
     "чтение, кроме того, его может удерживать spacenavd. См. страницу «Навигация» в руководстве."},
    {"Antialiasing", "Сглаживание"},
    {"Anti-aliasing", "Сглаживание"},
    {"Fast Navigation", "Быстрая навигация"},
    {"Multithreading", "Многопоточность"},
    {"Predictive Strokes", "Предиктивные мазки"},
    {"Draft Strokes", "Черновые мазки"},
    {"Keep Strokes Editable (Experimental)", "Сохранять мазки редактируемыми (экспериментально)"},
    {"On a micro level, every stroke keeps the dabs it was made of, so it can be moved, changed or "
     "taken out later and the strokes over it follow exactly. Each stroke sculpts and undoes exactly "
     "as before. Strokes that move the base (big Standard, Clay and Inflate brushes, Move on the "
     "base) or use the Stencil fix the strokes they reach in place; so does a stroke once 20 others "
     "sit on it. Off when memory is low."
     " Experimental: a tester reports Move results can snap back with it on; we're checking.",
     "На микроуровне каждый мазок хранит отпечатки, из которых он состоит, поэтому его можно позже "
     "переместить, изменить или убрать, а мазки поверх него точно следуют за ним. Каждый мазок "
     "скульптится и отменяется точно так же, как раньше. Мазки, которые двигают основу (большие кисти "
     "Standard, Clay и Inflate, Move по основе) или используют Stencil, фиксируют затронутые ими "
     "мазки; так же и мазок, на который легло 20 других. Выключается при нехватке памяти. "
     "Экспериментально: тестировщик сообщает, что при включении результаты Move могут откатываться; "
     "мы проверяем."},
    {"Live Move (Experimental)", "Live Move (экспериментально)"},
    {"Background Preview (Experimental)", "Фоновый предпросмотр (экспериментально)"},
    {"Fast Upload (Experimental)", "Быстрая загрузка (экспериментально)"},
    {"%d threads", "Потоков: %d"},
    {"Memory", "Память"},
    {"Hardware profile", "Профиль оборудования"},
    {"Frame Governor", "Ограничитель частоты кадров"},
    {"Re-calibrate", "Перекалибровать"},
    {"Keep vertical sync on (frame rate capped at the display's)",
     "Держать вертикальную синхронизацию включенной (частота кадров ограничена частотой дисплея)"},
    {"Every %d min", "Каждые: %d мин"},
    {"Autosave off", "Автосохранение выкл."},
    {"Save a recovery copy this often (0 = off). Restored after a crash.",
     "Интервал сохранения резервной копии (0 = выкл.). Восстанавливается после сбоя."},

    // --- Library ---
    {"Image", "Изображение"},
    {"Recent", "Недавние"},
    {"Nothing here yet.", "Здесь пока ничего нет."},
    {"Nothing here yet. Projects you save (Ctrl+S) into the User folder show up here.",
     "Здесь пока ничего нет. Проекты, сохраненные (Ctrl+S) в папку пользователя, появятся здесь."},
    {"Nothing here yet. Save Snapshot keeps timestamped copies of your scene here.",
     "Здесь пока ничего нет. Функция «Сохранить снимок» сохраняет здесь копии вашей сцены с меткой "
     "времени."},
    {"Nothing here yet. Files you open show up here.", "Здесь пока ничего нет. Открытые вами файлы появятся здесь."},
    {"Nothing here yet. Put reference images in the User folder.",
     "Здесь пока ничего нет. Поместите референсные изображения в папку пользователя."},
    {"Nothing here yet. Put Gaussian splat captures (.ply, .splat) in the User folder.",
     "Здесь пока ничего нет. Поместите файлы захвата Gaussian splat (.ply, .splat) в папку пользователя."},
    {"Back", "Назад"},
    {"Forward", "Вперед"},
    {"Open folder", "Открыть папку"},
    {"Close Library", "Закрыть Библиотеку"},
    {"Relief from image", "Рельеф из изображения"},
    {"Inflate image", "Inflate по изображению"},
    {"Project onto model", "Спроецировать на модель"},
    {"Use as alpha", "Использовать как alpha"},
    {"Use as Alpha", "Использовать как Alpha"},
    {"Use as VDM", "Использовать как VDM"},
    {"Show in file manager", "Показать в файловом менеджере"},
    {"Refresh thumbnail", "Обновить миниатюру"},
    {"Regenerate thumbnail", "Пересоздать миниатюру"},
    {"Nothing here matches \"%s\".", "Ничего не соответствует «%s»."},
    {"Library rows", "Строки Библиотеки"},
    {"Library at the top", "Библиотека сверху"},
    {"Library at the bottom", "Библиотека снизу"},
    {"Show the items whose names contain this text.", "Показывать элементы, имена которых содержат этот текст."},
    {"Show only the items whose names contain this text.", "Показывать только элементы, имена которых содержат этот текст."},
    {"The previous tab or folder.", "Предыдущая вкладка или папка."},
    {"Forward again after going back.", "Вперед после перехода назад."},
    {"Hide the Library (comma toggles it).", "Скрыть Библиотеку (переключается запятой)."},
    {"How many rows of thumbnails the Library shows (1-4).", "Сколько строк миниатюр отображает Библиотека (1-4)."},
    {"Your projects (.sfproj) and recently opened projects.", "Ваши проекты (.sfproj) и недавно открытые проекты."},
    {"Models to start from or append as Parts: primitives and model files.",
     "Модели для начала работы или добавления как Части: примитивы и файлы моделей."},
    {"Every brush: built-in, custom and .sfbrush files in your library.",
     "Все кисти: встроенные, пользовательские и файлы .sfbrush в вашей библиотеке."},
    {"Brush alphas: built-in stamps and images in your Alphas folder.",
     "Alpha кистей: встроенные штампы и изображения в вашей папке Alphas."},
    {"Viewport materials: Studio and the Lit Spheres.", "Материалы области просмотра: Studio и Lit Spheres."},
    {"Reference images: generate 3D, relief, inflate, project onto the model or use as an alpha.",
     "Референсные изображения: генерация 3D, рельеф, inflate, проецирование на модель или "
     "использование в качестве alpha."},
    {"Gaussian splat captures (.ply, .splat) to sculpt against.",
     "Файлы захвата Gaussian splat (.ply, .splat) для скульптинга."},
    {"Snapshots and the autosave, newest first.", "Снимки и автосохранение, сначала новые."},
    {"Recently opened files of every kind.", "Недавно открытые файлы всех типов."},
    {"Add a folder of your own to the Library (shown at the root of every tab).",
     "Добавить собственную папку в Библиотеку (отображается в корне каждой вкладки)."},
    {"Browse projects, models, brushes, alphas, materials, images and splats. Double-click to load; Shift+double-click "
     "a model to append it as a Part; drag sideways to scrub.",
     "Просмотр проектов, моделей, кистей, alphas, материалов, изображений и splats. Двойной клик - "
     "загрузка; Shift+двойной клик по модели - добавить как Часть; перетащите в сторону для перемотки."},

    // --- Pickers and brushes ---
    {"Brush picker", "Выбор кисти"},
    {"Alpha picker", "Выбор Alpha"},
    {"Community brushes", "Кисти сообщества"},
    {"Save to Library", "Сохранить в Библиотеку"},
    {"Strength", "Сила"},
    {"Falloff", "Спад"},
    {"Name", "Имя"},

    // --- Common words and buttons ---
    {"Apply", "Применить"},
    {"Reset", "Сбросить"},
    {"Preview", "Предпросмотр"},
    {"Turntable, Orthographic, Floor grid, Flat shading and Unlit: the window is too short to show them as buttons here, so they wait in this list.", "Turntable, Orthographic, Floor grid, Flat shading и Unlit: окно слишком мало, чтобы показать их "
     "кнопками здесь, поэтому они находятся в этом списке."},
    {"Unlit", "Без освещения"},
    {"Unlit view (on): the base colour alone, with no lighting, Lit Sphere or PBR shading, so painted colour reads exactly as stored. Works with vertex paint, texture paint and PBR; the mask and wireframe still draw. Saved with the project.", "Вид без освещения (вкл.): только базовый цвет без освещения, Lit Sphere или затенения PBR, "
     "поэтому нанесенный цвет считывается точно в сохраненном виде. Работает с покраской вершин, "
     "текстур и PBR; маска и сетка продолжают отображаться. Сохраняется с проектом."},
    {"Preview detail", "Детализация предпросмотра"},
    {"Finish", "Завершить"},
    {"Close", "Закрыть"},
    {"OK", "ОК"},
    {"Yes", "Да"},
    {"No", "Нет"},
    {"Lock", "Заблокировать"},
    {"Live", "Интерактивно"},
    {"Mean", "Среднее"},
    {"Source", "Источник"},
    {"Method", "Метод"},
    {"Weight", "Вес"},
    {"Review", "Обзор"},
    {"Network", "Сеть"},
    {"Contents", "Содержимое"},
    {"Video", "Видео"},
    {"Surface", "Поверхность"},
    {"World", "Мир"},
    {"Vertex", "Вершина"},
    {"Front", "Спереди"},
    {"Rear", "Сзади"},
    {"Sharpness", "Резкость"},
    {"Padding", "Отступ"},
    {"Map size", "Размер карты"},
    {"Map Size", "Размер карты"},
    {"Output folder", "Папка вывода"},
    {"Output Folder", "Папка вывода"},
    {"Open in browser", "Открыть в браузере"},
    {"Open Folder", "Открыть папку"},

    // --- Project: unsaved changes, recovery, updates ---
    {"Clear Recent", "Очистить недавние"},
    {"Autosave (min)", "Автосохранение (мин)"},
    {"Save changes to %s before continuing?", "Сохранить изменения в %s перед продолжением?"},
    {"Your changes will be lost if you don't save them.", "Несохраненные изменения будут потеряны."},
    {"Don't Save", "Не сохранять"},
    {"SculptForge did not close normally last time.", "В прошлый раз работа SculptForge завершилась некорректно."},
    {"Restore the autosaved work?", "Восстановить автосохраненную работу?"},
    {"What happened is in sculptforge-previous.log (Help > Open log folder);",
     "Информация о случившемся записана в sculptforge-previous.log (Help > Open log folder);"},
    {"please attach it if you report the problem.", "пожалуйста, прикрепите его при сообщении об ошибке."},
    {"Restore", "Восстановить"},
    {"Discard", "Отклонить"},
    {"SculptForge %s is available", "Доступна SculptForge %s"},
    {"(you have %s)", "(у вас %s)"},
    {"What's new", "Что нового"},
    {"Download", "Скачать"},
    {"Later", "Позже"},
    {"Skip this version", "Пропустить эту версию"},
    {"Become a member", "Стать участником"},
    {"Insiders will get each release about two weeks early, starting with SculptForge 2027.",
     "Инсайдеры будут получать каждый релиз примерно на две недели раньше, начиная со SculptForge 2027."},
    {"Checking", "Проверка"},
    {"This build gets its updates from your package manager.",
     "Эта сборка получает обновления через ваш менеджер пакетов."},
    {"This app doesn't look for updates itself: new versions come from where you installed it.",
     "Это приложение само не проверяет обновления: новые версии приходят оттуда, откуда вы его установили."},

    // --- Sculpt Timeline ---
    {"Sculpt Timeline", "Sculpt Timeline"},
    {"Step %zu of %zu", "Шаг: %zu из %zu"},
    {"Step %d: %s", "Шаг %d: %s"},
    {"Save with project", "Сохранить с проектом"},
    {"Start of the history", "Начало истории"},
    {"Show the model here", "Показать модель здесь"},
    {"Sculpting from an earlier step starts a branch;\nthe later steps stay as a lane above.",
     "Скульптинг с более раннего шага создает ветку;\nпоследующие шаги остаются в виде дорожки выше."},
    {"The history of the active Part (%zu steps up to the cursor) played as a turntable.",
     "История активной Части (шагов до курсора: %zu), воспроизводимая как поворотный стол."},
    {"Length", "Длина"},
    {"Rendering timelapse", "Рендеринг таймлапса"},

    // --- Color, Vertex Paint, paint layers ---
    {"Fill", "Заливка"},
    {"Fill layer", "Слой заливки"},
    {"Fill masked", "Залить маскированное"},
    {"Line Gradient", "Линейный градиент"},
    {"End", "Конец"},
    {"Swap", "Поменять местами"},
    {"Drag a line across the model.", "Проведите линию по модели."},
    {"Drag its ends to adjust. Enter keeps it, Esc takes it back.", "Перетащите ее концы для настройки. Enter сохраняет, Esc отменяет."},
    {"Swap the paint colour and the End colour.", "Поменять местами цвет рисования и конечный цвет."},
    {"The colour at the end of the line. The start is the paint colour above.",
     "Цвет на конце линии. В начале используется цвет рисования выше."},
    {"Fade the paint colour out instead: the paint underneath shows through towards the end of the line.",
     "Либо уменьшите непрозрачность цвета рисования: нижний слой краски будет проступать ближе к "
     "концу линии."},
    {"Drag a line across the model: the paint colour at its start runs into the End colour (or fades to "
     "clear) at its end, in screen space, into vertex paint or the texture. Drag either end to adjust it; "
     "Enter keeps it, Esc takes it back. Respects the mask; one undo step.",
     "Проведите линию по модели: цвет рисования в ее начале переходит в цвет End (или растворяется до "
     "прозрачного) на ее конце, в экранном пространстве, в покраску вершин или текстуру. Перетащите "
     "любой из концов для настройки; Enter сохраняет, Esc отменяет. Учитывает маску; один шаг отмены."},
    {"Fill the unmasked area (the whole mesh if nothing is masked)",
     "Залить немаскированную область (всю сетку, если ничего не маскировано)"},
    {"Cavity", "Впадины"},
    {"Darken creases and cavities (respects the mask)", "Затемнить складки и впадины (учитывает маску)"},
    {"Background", "Фон"},
    {"Shading", "Затенение"},
    {"Scene", "Сцена"},
    {"Colour", "Цвет"},
    {"Base colour", "Базовый цвет"},
    {"Paint brush (P)", "Кисть рисования (P)"},
    {"Paint into", "Рисовать в"},
    {"Paint layer", "Слой рисования"},
    {"Painting on: %s", "Рисование на: %s"},
    {"Painting on: texture, %s", "Рисование на: текстура, %s"},
    {"Layer channel", "Канал слоя"},
    {"Channel view", "Просмотр канала"},
    {"RGB while sculpting", "RGB при скульптинге"},
    {"Sculpt brushes also paint the colour", "Скульптурные кисти также наносят цвет"},
    {"Min Opacity", "Мин. непрозрачность"},
    {"+ Add", "+ Добавить"},
    {"Group %d", "Группа %d"},
    {"Group", "Группа"},
    {"(Ctrl paints, Ctrl+Alt erases)", "(Ctrl - рисование, Ctrl+Alt - стирание)"},
    {"(Ctrl masks, Ctrl+Alt unmasks)", "(Ctrl - маскирование, Ctrl+Alt - снятие маски)"},

    // --- More actions (shelves, Quick Menu, palettes) ---
    {"Shelves", "Полки"},
    {"Frame", "Вписать"},
    {"Size at cursor", "Размер у курсора"},
    {"Intensity at cursor", "Интенсивность у курсора"},
    {"Colour intensity at cursor", "Интенсивность цвета у курсора"},
    {"Falloff at cursor", "Спад у курсора"},
    {"Last stroke", "Последний мазок"},
    {"Both sides (average)", "Обе стороны (среднее)"},
    {"Make Symmetric blends the two sides: each point moves halfway to where the other side mirrors it, then the result is copied across. Use it when neither side is the one to keep. The two sides may have different topology.", "«Сделать симметричным» смешивает обе стороны: каждая точка смещается на полпути к тому месту, куда её отражает другая сторона, затем результат копируется на другую сторону. Используйте, когда ни одну из сторон не нужно сохранять как есть. У сторон может быть разная топология."},
    {"To Surface", "На поверхность"},
    {"Crop Box", "Область обрезки"},
    {"Make Mesh", "Создать сетку"},
    {"Delete Last", "Удалить последний"},
    {"Make sculptable", "Подготовить к скульптингу"},
    {"Sculpt to Splats", "Скульптинг в Splats"},
    {"Preview Normal Map", "Предпросмотр карты нормалей"},
    {"AA Off", "Сглаживание выкл."},
    {"AA 2x", "AA 2x"},
    {"AA 4x", "AA 4x"},
    {"AA 8x", "AA 8x"},
    {"These settings save themselves.", "Эти параметры сохраняются автоматически."},
    {"Pan X", "Панорамирование X"},
    {"Pan Y", "Панорамирование Y"},
    {"Roll", "Крен"},
    {"Tilt", "Наклон"},
    {"Spin", "Вращение"},

    // --- Reshape > Stack (PanelDeform.cpp) ---
    {"Turn", "Поворот"},
    {"Bend", "Изгиб"},
    {"Twist", "Скручивание"},
    {"Taper", "Сужение"},
    {"Shear", "Сдвиг"},
    {"Round", "Скругление"},
    {"Box", "Куб"},
    {"Sag", "Провисание"},
    {"Some of this Part is hidden. %s works on all of it.",
     "Эта Часть частично скрыта. %s действует на всю Часть."},
    {"Unhide and continue", "Показать и продолжить"},
    {"Unhide everything first, so you see what changes. Undo brings it back.",
     "Сначала покажите все, чтобы видеть изменения. Действие «Отменить» вернет исходное состояние."},
    {"Masked only", "Только маскированное"},
    {"Merge only masked points, with each other; the rest of the Part stays as it is. Mask a seam or an area first. The points that would merge show on the model while you point at this or the distance.",
     "Объединять только маскированные точки друг с другом; остальная область Части остается без "
     "изменений. Сначала замаскируйте шов или область. Точки, которые будут объединены, "
     "подсвечиваются на модели при наведении на этот параметр или дистанцию."},
    {"Shape", "Форма"},
    {"Bend & Twist", "Изгиб и скручивание"},
    {"Stack", "Стек"},
    {"Add step", "Добавить шаг"},
    {"No steps yet: Add step", "Шагов пока нет: Добавить шаг"},
    {"Direction", "Направление"},
    {"Keep volume", "Сохранять объем"},
    {"Repeat", "Повторить"},
    {"Apply Selected", "Применить выбранное"},
    {"Add a deformation to the stack: Transform (Move, Turn, Scale, Squash), Bend & Twist (Bend, Twist, Taper, Shear), Shape (Round, Box, Flatten, Sag, Depth) or Surface (Polish, Relax, Smooth, Balloon). The steps run in order on the whole Part.",
     "Добавить деформацию в стек: Transform (Move, Turn, Scale, Squash), Bend & Twist (Bend, Twist, "
     "Taper, Shear), Shape (Round, Box, Flatten, Sag, Depth) или Surface (Polish, Relax, Smooth, "
     "Balloon). Шаги выполняются по порядку для всей Части."},
    {"Add the selected step again right after it (twice the twist, a second bend...).",
     "Добавить выбранный шаг еще раз сразу после него (двойное скручивание, второй изгиб...)."},
    {"An axis the selected step works along (several: one after the other, or together for Move, Scale, Round and Box).",
     "Ось, вдоль которой действует выбранный шаг (несколько: один за другим, или вместе для Move, "
     "Scale, Round и Box)."},
    {"Ease the step out toward the ends of the Part instead of an even change along it (a bend that curves most in the middle, a cut with a rounded edge).",
     "Ослаблять действие шага к концам Части вместо равномерного изменения вдоль нее (изгиб, наиболее "
     "выраженный в середине, срез со скругленным ребром)."},
    {"Keep only the selected step on the Part (one undo step) and take it off the stack; the rest stay to edit.",
     "Оставить на Части только выбранный шаг (один шаг отмены) и убрать его из стека; остальные "
     "останутся для редактирования."},
    {"Keep the stack's result on the Part (one undo step) and start a new stack. With Preview on, what you see is what stays.",
     "Оставить результат стека на Части (один шаг отмены) и начать новый стек. При включенном "
     "предпросмотре останется то, что вы видите."},
    {"Show the stack on the Part as you edit it. It is applied for real (one undo step), so it saves and exports like any change; Reset takes it back.",
     "Показывать стек на Части во время редактирования. Он применяется по-настоящему (один шаг "
     "отмены), поэтому сохраняется и экспортируется как любое изменение; «Сбросить» вернет все назад."},
    {"Take the preview back off the Part and empty the stack.", "Убрать предпросмотр с Части и очистить стек."},
    {"Take the selected step off the stack.", "Убрать выбранный шаг из стека."},
    {"Which way the step bends or leans, in degrees around its axis: 0 is toward +Y (toward +X for the Y axis).",
     "Направление изгиба или наклона шага в градусах вокруг своей оси: 0 направлен в сторону +Y (в "
     "сторону +X для оси Y)."},
    {"Uniform",
     "Равномерно"},
    {"Resizing one side resizes the others in proportion, keeping the Part's shape.",
     "Изменение размера одной стороны пропорционально меняет остальные, сохраняя форму Части."},
    {"The active Part's width (X), height (Y) and depth (Z) in scene units. Drag, or double-click and type an exact value: the Part resizes about its centre (one undo step). With Uniform, the other sides follow in proportion.",
     "Ширина (X), высота (Y) и глубина (Z) активной Части в единицах сцены. Перетащите или дважды "
     "щелкните и введите точное значение: размер Части изменится относительно ее центра (один шаг "
     "отмены). При «Равномерно» остальные стороны изменятся пропорционально."},
    // --- Extract, Project, Deformation ---
    {"Edge Smooth", "Сглаживание ребер"},
    {"Edge Smooth %.0f", "Сглаживание ребер %.0f"},
    {"Corners", "Углы"},
    {"Border", "Граница"},
    {"Parts too", "Части тоже"},
    {"This Part", "Эта Часть"},
    {"Move along normals", "Переместить вдоль нормалей"},
    {"Mirror left and right", "Отразить слева направо"},
    {"Flip X", "Отразить по X"},
    {"Flip Y", "Отразить по Y"},
    {"Flip Z", "Отразить по Z"},
    {"Swap Y/Z", "Поменять Y/Z"},
    {"Squash", "Сплющить"},
    {"Fit plane", "Подогнать плоскость"},
    {"Edge Fade", "Спад на краях"},
    {"Base Smoothing", "Базовое сглаживание"},
    {"All pieces", "Все элементы"},
    {"Face loops", "Петли граней"},
    {"Low-poly", "Low-poly"},
    {"Base mesh", "Базовая сетка"},

    // --- Bake ---
    {"Baking", "Запекание"},
    {"AO rays", "Лучи AO"},
    {"AO reach", "Охват AO"},
    {"Auto distance", "Авторасстояние"},
    {"Max Frontal Distance", "Макс. расстояние спереди"},
    {"Max Rear Distance", "Макс. расстояние сзади"},
    {"Normal map convention", "Формат карты нормалей"},
    {"Export preset", "Пресет экспорта"},
    {"EXR displacement", "Смещение EXR"},
    {"UV view", "Вид UV"},

    // --- Facial shapes, Make sculptable, phone, splats ---
    {"Generate Facial Shapes", "Создать формы лица"},
    {"Record face take", "Записать тейк лица"},
    {"Play Take", "Воспроизвести тейк"},
    {"Load Take", "Загрузить тейк"},
    {"Bake Take", "Запечь тейк"},
    {"Clear Baked Take", "Очистить запеченный тейк"},
    {"Cancel Bake", "Отменить запекание"},
    {"Take", "Тейк"},
    {"Live axes", "Интерактивные оси"},
    {"Landmarks", "Ориентиры"},
    {"Place Landmarks", "Разместить ориентиры"},
    {"Auto Landmarks", "Автоориентиры"},
    {"Clear Landmarks", "Очистить ориентиры"},
    {"Place by hand", "Разместить вручную"},
    {"Good enough - stop", "Достаточно - остановить"},
    {"Try a test head", "Попробовать тестовую голову"},
    {"Face test", "Тест лица"},
    {"From scan", "Из скана"},
    {"Keep scan", "Сохранить скан"},
    {"Generate from a photo at once", "Сразу создать по фото"},
    {"Capture from view", "Захват из вида"},
    {"Pairing code", "Код сопряжения"},
    {"QR code", "QR-код"},
    {"Unreal is on another computer", "Unreal находится на другом компьютере"},
    {"Receive automatically", "Получать автоматически"},
    {"Update after each stroke", "Обновлять после каждого мазка"},
    {"Record a video of the run (needs ffmpeg)", "Записать видео работы (требуется ffmpeg)"},
    {"Choose Brush", "Выбрать кисть"},
    {"Choose COLMAP", "Выбрать COLMAP"},
    {"Photos Folder", "Папка фото"},
    {"Find again", "Найти снова"},

    // --- VDM, Kelvinlet, brush editing ---
    {"Create VDM", "Создать VDM"},
    {"Load VDM", "Загрузить VDM"},
    {"New VDM Plane", "Новая плоскость VDM"},
    {"VDM name", "Имя VDM"},
    {"Plane Res", "Разрешение плоскости"},
    {"Normal tilt", "Наклон нормалей"},
    {"Detail Clone", "Клонирование деталей"},
    {"Clone Spacing", "Шаг клонирования"},
    {"Clone follows stroke", "Клон следует за мазком"},
    {"Drape", "Драпировка"},
    {"Cloth in one place: how the Cloth brush behaves while you sculpt, and dropping a whole Part as fabric.", "Все о ткани в одном месте: поведение кисти Cloth при лепке и опускание всей Части как ткани."},
    {"Cloth brush", "Кисть Cloth"},
    {"Fabric, gravity and folds for the brush on the shelf: drag, push or settle cloth by hand.", "Ткань, гравитация и складки для кисти на полке: перетаскивайте, толкайте или осаживайте ткань "
     "вручную."},
    {"Drape a Part", "Драпировать Часть"},
    {"Lets the active Part fall as cloth until it rests on the other Parts (a shirt on a body).", "Позволяет активной Части падать как ткань, пока она не ляжет на другие Части (рубашка на теле)."},
    {"Cloth settings...", "Параметры ткани..."},
    {"Opens Tool > Cloth: the Cloth brush settings and Drape together in one place.", "Открывает Инструмент > Cloth: параметры кисти Cloth и драпировка вместе в одном месте."},
    {"Quad Remesh is in Remesh",
     "Quad Remesh находится в Ремеш"},
    {"Open Remesh",
     "Открыть Ремеш"},
    {"Quad Remesh, its Target Quads and options and the Quad Remesh Guides brush are in Tool > Remesh, next to Voxel Remesh. This opens it.",
     "Quad Remesh, его Target Quads и параметры и кисть Quad Remesh Guides находятся в Инструмент > Remesh, рядом с Voxel Remesh. Эта кнопка открывает его."},
    {"Drops the active Part as cloth under gravity until it rests on the other Parts. It shows live; at rest the result is kept as one undo step.", "Опускает активную Часть как ткань под действием гравитации, пока она не ляжет на другие Части. "
     "Отображается в реальном времени; в состоянии покоя результат сохраняется как один шаг отмены."},
    {"How big the sculpt is in real life: 1 when it is modelled at real size (a SculptForge unit is a metre). A body 2 units tall that should be a 1.8 m person: 1.11. Cloth drapes by real size. The value was guessed from the size of the scene (centimetres above 20 units, millimetres above 600); move it to set it yourself.", "Размер скульптуры в реальной жизни: 1, если она смоделирована в реальном масштабе (единица "
     "SculptForge равна метру). Тело высотой 2 единицы для человека ростом 1.8 м: 1.11. Ткань "
     "драпируется по реальному размеру. Значение определено приблизительно по размеру сцены "
     "(сантиметры при более 20 единиц, миллиметры при более 600); переместите ползунок, чтобы задать "
     "его вручную."},
    {"How the cloth hangs: Silk flows into many fine folds, Cotton medium ones, Denim holds broad folds, Leather barely folds.", "Как свисает ткань: шелк образует множество мелких складок, хлопок - средние, деним держит "
     "широкие складки, кожа почти не сминается."},
    {"Masked areas hold still, like pins (a waistband, a collar).", "Маскированные области остаются неподвижными, как булавки (пояс, воротник)."},
    {"From view", "Из вида"},
    {"Gusts", "Порывы"},
    {"Gusts %.0f%%", "Порывы %.0f%%"},
    {"How hard the air blows on the cloth, in metres per second: 0 none, 3 a breeze, 8 makes flags fly, 15 is hard to walk in. It pushes on the cloth's face and skims along it. Change it while the simulation runs, too.", "Сила ветра, обдувающего ткань, в метрах в секунду: 0 - нет, 3 - легкий ветерок, 8 - развеваются "
     "флаги, 15 - трудно идти. Ветер давит на поверхность ткани и скользит вдоль нее. Можно изменять "
     "и во время симуляции."},
    {"How much the wind varies from place to place and moment to moment: the cloth ripples and flaps and never quite settles, so press Keep at the frame you like (it stops by itself after a minute).", "Насколько ветер меняется в пространстве и во времени: ткань колышется и развевается, не "
     "успокаиваясь до конца, поэтому нажмите «Оставить» на понравившемся кадре (симуляция остановится "
     "сама через минуту)."},
    {"Lift", "Подъем"},
    {"Lift %.0f deg", "Подъем %.0f deg"},
    {"Points the wind away from you: it blows from the camera toward the model (heading and lift).", "Направляет ветер от вас: он дует от камеры в сторону модели (курс и подъем)."},
    {"Tilts the wind up from level (a skirt lifts) or down, in degrees.", "Наклоняет ветер вверх от горизонтали (юбка поднимается) или вниз, в градусах."},
    {"Toward", "Направление"},
    {"Toward %.0f deg", "Направление %.0f deg"},
    {"Where the wind blows toward, as a heading: 0 is away from the front view, 90 to the right, 180 toward it.", "Куда дует ветер (в виде курса): 0 - от вида спереди, 90 - вправо, 180 - навстречу ему."},
    {"Wind", "Ветер"},
    {"Wind %.1f m/s", "Ветер %.1f m/s"},
    {"Pins from mask", "Булавки из маски"},
    {"Resume", "Возобновить"},
    {"Simulate", "Симулировать"},
    {"The cloth falls onto the other visible Parts and rests on them (a shirt on a body).", "Ткань падает на другие видимые Части и ложится на них (рубашка на теле)."},
    {"Units per metre", "Единиц на метр"},
    {"Units per metre %.2f", "Единиц на метр %.2f"},
    {"Cloth", "Cloth"},
    {"Cloth brush: pick it from the brush shelf. Masked areas hold still, like pins.", "Кисть Cloth: выберите ее на полке кистей. Маскированные области остаются неподвижными, как булавки."},
    {"Cloth mode", "Режим Cloth"},
    {"Collide with other Parts", "Столкновение с другими Частями"},
    {"Cotton", "Хлопок"},
    {"Denim", "Деним"},
    {"Drag", "Drag"},
    {"Drag: the surface under the brush follows the stroke as fabric, folding where it bunches up. Push: presses it in along the surface (Alt pulls it out) and the cloth around follows. Settle: only gravity, the surface under the brush sags and drapes over what is below it. Grab: the cloth where the stroke starts is held and follows the brush, the rest trails and folds. Expand and Pinch: spread the cloth out from the brush centre or gather it in (Alt swaps). Inflate: adds fabric under the brush so it balloons out and wrinkles (Alt takes fabric away).", "Drag: поверхность под кистью следует за мазком как ткань, собираясь в складки там, где "
     "сжимается. Push: вдавливает ее вдоль поверхности (Alt вытягивает наружу), и окружающая ткань "
     "следует за ней. Settle: только гравитация, поверхность под кистью провисает и драпируется "
     "поверх того, что под ней. Grab: ткань в начале мазка удерживается и следует за кистью, "
     "остальная тянется следом и образует складки. Expand и Pinch: растягивают ткань от центра кисти "
     "или собирают ее (Alt переключает). Inflate: добавляет ткань под кистью, заставляя ее "
     "раздуваться и сминаться (Alt убирает ткань)."},
    {"Fabric", "Ткань"},
    {"Gravity", "Гравитация"},
    {"Gravity %.0f", "Гравитация %.0f"},
    {"How much of the surface around the brush is simulated, in brush radii. Further out stays put. More reach lets folds travel further and costs more.", "Какая часть поверхности вокруг кисти симулируется, в радиусах кисти. Области за ее пределами "
     "остаются неподвижными. Больший охват позволяет складкам распространяться дальше и требует "
     "больше ресурсов."},
    {"How the cloth folds: Silk makes many fine folds, Cotton medium ones, Denim broad ones and Leather a few wide, stiff ones.", "Как складывается ткань: шелк образует множество мелких складок, хлопок - средние, деним - "
     "широкие, а кожа - несколько широких жестких складок."},
    {"Leather", "Кожа"},
    {"Pulls the simulated cloth down (world down) while you drag, so folds hang. 0 keeps Drag and Push in place; Settle always uses at least 50.", "Тянет симулируемую ткань вниз (вниз по мировым координатам) во время перетаскивания, чтобы "
     "складки свисали. 0 оставляет Drag и Push на месте; Settle всегда использует не менее 50."},
    {"Push", "Push"},
    {"Reach", "Охват"},
    {"Reach %.1f", "Охват %.1f"},
    {"Settle", "Settle"},
    {"Grab", "Grab"},
    {"Expand", "Expand"},
    {"Pinch", "Pinch"},
    {"Soft body", "Мягкое тело"},
    {"Soft body %.0f", "Мягкое тело %.0f"},
    {"Self-collision", "Самостолкновение"},
    {"0: the cloth stays where the brush leaves it. Higher: it springs back toward its shape at the start of the stroke, like a stuffed or elastic surface.", "0: ткань остается там, где ее оставляет кисть. Выше: она пружинит обратно к форме на момент "
     "начала мазка, как набивная или упругая поверхность."},
    {"Folds push against each other instead of passing through. A little slower on big regions.", "Складки упираются друг в друга вместо того, чтобы проходить насквозь. Немного медленнее на "
     "больших областях."},
    {"Silk", "Шелк"},
    {"Simulation steps per dab: more is softer and settles further, but slower.", "Шагов симуляции на отпечаток: больше - мягче и оседает сильнее, но медленнее."},
    {"Steps", "Шаги"},
    {"Steps %d", "Шагов: %d"},
    {"The cloth rests on the other visible Parts instead of passing through them (a shirt on a body).", "Ткань ложится на другие видимые Части вместо того, чтобы проходить сквозь них (рубашка на теле)."},
    {"Refine the selected brush", "Уточнить выбранную кисть"},
    {"Preset amount", "Количество пресета"},
    {"preset amount", "количество пресета"},
    {"Reset to 1", "Сбросить на 1"},
    {"Scatter", "Разброс"},
    {"Loop", "Зациклить"},
    {"Letter index", "Буквенный индекс"},
    {"Load image", "Загрузить изображение"},
    {"Invert loaded image", "Инвертировать загруженное изображение"},
    {"Dark is high", "Темное выше"},
    // --- App.cpp (tools/i18n/coverage.py) ---
    {"Strokes go into the base shape, not a layer.", "Мазки наносятся на базовую форму, а не на слой."},
    {"Select to sculpt into this layer. With subdivision levels, record at any level: a layer keeps its own detail on every level and follows Lower Level / Higher Level and Add Level.", "Выберите для лепки в этот слой. При наличии уровней подразделения записывайте на любом уровне: "
     "слой сохраняет собственную детализацию на каждом уровне и следует за Lower Level / Higher Level "
     "и Add Level."},
    {"Animate this blend shape 0 -> 1 -> 0 (Stop sets it back to 1).",
     "Анимировать эту форму смешивания 0 -> 1 -> 0 («Stop» возвращает значение на 1)."},
    {"Delete this layer on every subdivision level (undoable).",
     "Удалить этот слой на всех уровнях подразделения (можно отменить)."},
    {"How strongly the layer shows: 0 = off, 1 = as sculpted. One weight for every subdivision level.",
     "Степень проявления слоя: 0 = выкл., 1 = как вылеплено. Один вес для каждого уровня подразделения."},
    {"Add a sculpt layer with the name typed beside it; strokes go into it.",
     "Добавить слой скульптинга с указанным рядом именем; мазки наносятся в него."},
    {"Hugging Face token", "Токен Hugging Face"},
    {"Free at huggingface.co/settings/tokens (read access). Raises the free daily allowance in Generate 3D, and "
     "TRELLIS.2 needs it. Empty = the HF_TOKEN environment variable.",
     "Бесплатно на huggingface.co/settings/tokens (доступ для чтения). Увеличивает бесплатный "
     "ежедневный лимит в Generate 3D; также необходим для TRELLIS.2. Пусто = переменная окружения "
     "HF_TOKEN."},
    {"Load a built-in test capture (a stylised head as Gaussian splats, with a few floaters) to try Make sculptable "
     "without a scan of your own. splat_test_capture kind=object loads a mug instead.",
     "Загрузить встроенный тестовый захват (стилизованная голова в виде Gaussian splats с небольшим "
     "числом артефактов), чтобы попробовать Make sculptable без собственного скана. "
     "splat_test_capture kind=object загружает вместо этого кружку."},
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
    // --- Console.cpp (tools/i18n/coverage.py) ---
    {"Hide the console. The log and the session script are kept.",
     "Скрыть консоль. Журнал и скрипт сессии сохраняются."},
    {"Runs SculptForge script: one command per line or separated by ';', parameters as name=value (quote text with "
     "spaces). Tab completes, Up/Down recalls, help lists every command.",
     "Запуск скрипта SculptForge: по одной команде на строку или через «;», параметры в виде "
     "имя=значение (текст с пробелами берите в кавычки). Tab дополняет, Up/Down восстанавливает, help "
     "выводит список всех команд."},
    // --- Gizmo.cpp (tools/i18n/coverage.py) ---
    {"Draw mode: brushes sculpt and paint (leaves the Gizmo).",
     "Режим Draw: кисти лепят и красят (выход из Гизмо)."},
    {"Gizmo, Move: drag an arrow to move along an axis, a square to move in a plane, the centre to move in the view. "
     "Masked parts stay; Shift snaps to the grid; Alt+drag moves only the gizmo. W again: back to Draw.",
     "Гизмо, Move: потяните за стрелку для перемещения вдоль оси, за квадрат - для перемещения в "
     "плоскости, за центр - для перемещения в плоскости вида. Маскированные части остаются на месте; "
     "Shift привязывает к сетке; Alt+перетаскивание перемещает только гизмо. Повторное W: возврат в "
     "Draw."},
    {"Gizmo, Scale: drag a ball to stretch along an axis or the centre to scale evenly (right or up: bigger). Shift "
     "snaps to 10% steps. E again: back to Draw.",
     "Гизмо, Scale: потяните за сферу для масштабирования вдоль оси или за центр для равномерного "
     "масштабирования (вправо или вверх: увеличение). Shift привязывает с шагом 10%. Повторное E: "
     "возврат в Draw."},
    {"Gizmo, All: move, rotate and scale handles at once. Arrows and squares move, the centre moves in the view, "
     "rings turn, the ball on each axis stretches along it and the four outer tabs scale evenly. Shift snaps. "
     "Shift+W again: back to Draw.",
     "Гизмо, All: манипуляторы перемещения, вращения и масштабирования одновременно. Стрелки и "
     "квадраты перемещают, центр перемещает в плоскости вида, кольца вращают, сфера на каждой оси "
     "растягивает вдоль нее, а четыре внешних лепестка масштабируют равномерно. Shift включает "
     "привязку. Повторное Shift+W: возврат в Draw."},
    {"Gizmo, Rotate: drag a ring to turn about that axis, the outer ring to turn in the view. Mask the body and put "
     "the pivot at a joint to pose a limb. Shift snaps to 15 degrees. R again: back to Draw.",
     "Гизмо, Rotate: потяните за кольцо для вращения вокруг этой оси, за внешнее кольцо - для "
     "вращения в плоскости вида. Замаскируйте тело и поместите точку привязки в сустав, чтобы задать "
     "позу конечности. Shift привязывает с шагом 15 градусов. Повторное R: возврат в Draw."},
    {"Put the gizmo back at the centre of what moves (the Part, or its unmasked part) with world axes.",
     "Вернуть гизмо в центр перемещаемого объекта (Части или ее немаскированной части) с мировыми осями."},
    {"Put the pivot on the surface: click this, then click the model (or Alt+click the model at any time). With "
     "Surface orientation the axes follow the surface there (Y along the normal).",
     "Поместить точку привязки на поверхность: нажмите здесь, затем кликните по модели (или в любой "
     "момент используйте Alt+клик по модели). При ориентации Surface оси следуют за поверхностью в "
     "этой точке (Y вдоль нормали)."},
    {"The gizmo's axes are the world's X, Y and Z.", "Оси гизмо совпадают с мировыми X, Y и Z."},
    {"The gizmo's axes follow the surface where the pivot was snapped (Y along the normal) and turn with your "
     "rotations, for moving a part along itself.",
     "Оси гизмо следуют за поверхностью в точке привязки (Y вдоль нормали) и поворачиваются вместе с "
     "вашим вращением для перемещения части вдоль самой себя."},
    {"Masked parts stay where they are and partly masked parts move partly (on by default). Off: the whole Part moves "
     "whatever the mask.",
     "Маскированные части остаются на месте, а частично маскированные части перемещаются частично (по "
     "умолчанию включено). Выкл.: вся Часть перемещается независимо от маски."},
    {"Folder", "Папка"},
    {"Hide its Parts", "Скрыть ее Части"},
    {"Show its Parts", "Показать ее Части"},
    {"Move with the gizmo", "Переместить с помощью гизмо"},
    {"New folder", "Новая папка"},
    {"New folder with the active Part (drag Parts onto a folder to add them)", "Новая папка с активной Частью (перетащите Части на папку, чтобы добавить их)"},
    {"Out of the folder", "Из папки"},
    {"Remove folder (keep its Parts)", "Удалить папку (сохранить ее Части)"},
    {"Click to open, double-click to rename, drag Parts onto it", "Кликните, чтобы открыть, дважды кликните для переименования, перетащите Части на нее"},
    {"Click to fold, double-click to rename, drag Parts onto it", "Кликните, чтобы свернуть, дважды кликните для переименования, перетащите Части на нее"},
    {"Transform the visible Parts in the active Part's folder together (Parts list folders). Each Part gets its own undo step.", "Трансформировать видимые Части в папке активной Части вместе (папки списка Частей). Для каждой "
     "Части создается отдельный шаг отмены."},
    {"Transform every visible Part together. Each Part gets its own undo step.",
     "Трансформировать все видимые Части вместе. Для каждой Части создается отдельный шаг отмены."},
    {"Where the gizmo sits: rotation and scaling turn about this point. It follows the centre of what moves until you "
     "place it: Alt+drag the gizmo, Alt+click the model, To Surface, or type here.",
     "Положение гизмо: вращение и масштабирование происходят вокруг этой точки. Оно следует за "
     "центром перемещаемого объекта, пока вы не разместите его: Alt+перетаскивание гизмо, Alt+клик по "
     "модели, To Surface или ввод значений здесь."},
    {"A soft joint for posing: the movement eases in over this distance from the masked part (a share of the Part's "
     "size), so a hard mask edge bends smoothly instead of creasing. It reaches at most half of each free area, so a"
     " small one still moves fully in its middle. 0: the mask as it is.",
     "Мягкий сустав для позирования: движение плавно затухает на этом расстоянии от маскированной части (доля "
     "от размера Части), поэтому жесткий край маски плавно сгибается без складок. Оно распространяется максимум "
     "на половину каждой свободной области, поэтому маленькая область все равно полностью перемещается в своем "
     "центре. 0: маска как есть."},
    {"Distance to move along X, Y and Z (the gizmo's axes) when you press Apply.",
     "Расстояние перемещения вдоль X, Y и Z (осей гизмо) при нажатии кнопки «Применить»."},
    {"Degrees to turn about X, then Y, then Z (the gizmo's axes, through the pivot) when you press Apply.",
     "Угол поворота вокруг X, затем Y, затем Z (осей гизмо через точку привязки) при нажатии кнопки "
     "«Применить»."},
    {"Size to scale to about the pivot when you press Apply (100% = unchanged).",
     "Масштаб относительно точки привязки при нажатии кнопки «Применить» (100% = без изменений)."},
    {"Move, rotate and scale by the numbers above, about the pivot, as one undo step (the transform command). Masked "
     "parts stay; with symmetry on, a masked transform is mirrored.",
     "Перемещение, вращение и масштабирование по числовым значениям выше относительно точки привязки "
     "как один шаг отмены (команда трансформации). Маскированные части остаются на месте; при "
     "включенной симметрии трансформация маскированных областей зеркалируется."},
    {"Set Move and Rotate back to 0 and Scale to 100%.", "Сбросить Move и Rotate на 0, а Scale на 100%."},
    // --- Input.cpp (tools/i18n/coverage.py) ---
    {"An Intensity slider under the cursor: drag it, or type a number (1-100) and press Enter. Hold Shift (or pick "
     "Smooth) to set Smooth's own Intensity.",
     "Ползунок «Интенсивность» под курсором: перетащите его или введите число (1-100) и нажмите "
     "Enter. Удерживайте Shift (или выберите Smooth), чтобы настроить собственную Интенсивность кисти "
     "Smooth."},
    {"An Colour intensity slider under the cursor: how strongly painting colours the surface (1-100).",
     "Ползунок интенсивности цвета под курсором: насколько сильно рисование окрашивает поверхность "
     "(1-100)."},
    {"A Falloff slider under the cursor: below 0 a broad, hard brush tip, above 0 a soft point (-100..100). The inner "
     "ring of the brush cursor shows it.",
     "Ползунок «Спад» под курсором: меньше 0 - широкий жесткий кончик кисти, больше 0 - мягкая точка "
     "(-100..100). Внутреннее кольцо курсора кисти показывает его."},
    {"The Quick Menu under the cursor: brush, stroke, alpha, material, colour, Size, Falloff and the intensities. "
     "Hold Space and let go to close it, or tap Space to keep it open.",
     "Быстрое меню под курсором: кисть, мазок, Alpha, материал, цвет, Размер, Спад и интенсивности. "
     "Удерживайте и отпустите Space, чтобы закрыть его, или нажмите Space, чтобы оставить открытым."},
    {"Steady Stroke", "Steady Stroke"},
    {"Steady Stroke on or off, with every stroke type (Dots, Drag Stamp, Slide Stamp, Spray): the brush trails the "
     "cursor on a string and only moves once the string is taut, for steady lines without hand shake.",
     "Включение или отключение Steady Stroke для всех типов мазка (Dots, Drag Stamp, Slide Stamp, "
     "Spray): кисть тянется за курсором на нити и смещается только при ее натяжении для плавных линий "
     "без дрожания руки."},
    {"Catch up on release", "Доводить при отпускании"},
    {"Steady Stroke: when you let go, the line runs on to where the cursor is, instead of stopping a string's length "
     "behind it.",
     "Steady Stroke: при отпускании линия продлевается до положения курсора, а не останавливается "
     "позади него на длину нити."},
    {"Keep the brush size in model units (mm) instead of screen pixels: it stays the same on the surface as you zoom "
     "in and out, for pores, wrinkles and trims of an exact width.",
     "Сохранять размер кисти в единицах модели (мм) вместо экранных пикселей: он остается неизменным "
     "на поверхности при зумировании для пор, морщин и окантовок точной ширины."},
    {"Make the brush one pixel smaller (half a pixel below 2 px), down to 0.5 px.",
     "Уменьшить кисть на один пиксель (на полпикселя ниже 2 px), вплоть до 0.5 px."},
    {"Make the brush one pixel larger (half a pixel below 2 px).",
     "Увеличить кисть на один пиксель (на полпикселя ниже 2 px)."},
    {"Continuous on or off: while you hold the brush still on the model it keeps adding, 30 dabs a second (build up a "
     "bump without moving). Not for Move, Tendril or the drag strokes.",
     "Включение или отключение Continuous: пока кисть неподвижно удерживается на модели, добавление "
     "продолжается со скоростью 30 мазков в секунду (наращивание выпуклости без движения). Не "
     "применяется для Move, Tendril и протяжных мазков."},
    {"Swap the main and the secondary colour.", "Поменять местами основной и дополнительный цвета."},
    {"Left shelf width", "Ширина левой полки"},
    {"Drag to make the column wider or narrower (the colour field grows with it). Double-click for the default.",
     "Перетащите, чтобы сделать колонку шире или уже (поле цвета масштабируется вместе с ней). "
     "Двойной клик возвращает значение по умолчанию."},
    {"Show newer menu rows", "Показывать новые строки меню"},
    {"File > Render with..., and Preferences > Scripts and > Render bridge, came after 0.13.0. Off by default in the Classic layout, on in the SculptForge layout; a feature you already set up keeps its row either way.",
     "Файл > Render with..., а также Настройки > Scripts и > Render bridge появились после 0.13.0. По "
     "умолчанию отключено в раскладке Classic, включено в раскладке SculptForge; настроенная вами "
     "функция сохраняет свою строку в любом случае."},
    {"Mask the whole visible Part.", "Замаскировать всю видимую Часть."},
    {"Unmask everything (also: Ctrl+drag on the background, away from the model).",
     "Снять маску со всего (также: Ctrl+перетаскивание по фону в стороне от модели)."},
    {"Mask what is unmasked and unmask what is masked (also: Ctrl+click the background).",
     "Замаскировать немаскированное и снять маску с замаскированного (также: Ctrl+клик по фону)."},
    {"Turn the masked part into a new face group and clear the mask. With nothing masked, everything visible becomes "
     "one group (its own group when part of the mesh is hidden).",
     "Преобразовать замаскированную часть в новую группу граней и очистить маску. Если ничего не "
     "замаскировано, вся видимая область становится одной группой (отдельной группой, если часть "
     "сетки скрыта)."},
    {"One face group per UV island: triangles that touch without a UV seam share a group. Only the visible part is "
     "regrouped. Needs UVs (Tool > Texture Image > Auto UV makes some).",
     "По одной группе граней на UV-остров: соприкасающиеся треугольники без UV-шва объединяются в "
     "группу. Перегруппировывается только видимая часть. Требуются UV (их можно создать через "
     "Инструмент > Texture Image > Auto UV)."},
    {"The classic sculpting keys and gestures: I is Colour intensity, 9 saves a snapshot, the number keys don't pick "
     "brushes, and Ctrl+drag on the background only clears the mask.",
     "Классические клавиши и жесты скульптинга: I - интенсивность цвета, 9 сохраняет снимок, цифровые "
     "клавиши не выбирают кисти, а Ctrl+перетаскивание по фону только очищает маску."},
    {"SculptForge's own keys (the default): 1-9 and 0 pick the first ten brushes, I is Falloff (as is O), U "
     "Intensity, and Ctrl+drag on the background zooms when nothing is masked.",
     "Собственные клавиши SculptForge (по умолчанию): 1-9 и 0 выбирают первые десять кистей, I - Спад "
     "(как и O), U - Интенсивность, а Ctrl+перетаскивание по фону зумирует, когда ничего не "
     "замаскировано."},
    {"Blender's navigation and sculpt-mode keys: middle-drag orbits (Shift pans, Ctrl zooms), Alt+left-drag does the "
     "same for pens and trackpads, Ctrl inverts a stroke, Shift smooths, F / Shift+F set radius and strength, V S P "
     "I G C K pick brushes and M the mask brush, Home frames everything. Rotation switches to Turntable.",
     "Навигация и клавиши режима скульптинга Blender: перетаскивание средней кнопкой вращает вид "
     "(Shift - панорамирование, Ctrl - зумирование), Alt+перетаскивание левой кнопкой делает то же "
     "самое для пера и трекпадов, Ctrl инвертирует мазок, Shift сглаживает, F / Shift+F задают радиус "
     "и силу, V S P I G C K выбирают кисти, а M - кисть маски, Home кадрирует все. Вращение "
     "переключается на Turntable."},
    {"Maya's view controls: Alt+left-drag orbits, Alt+middle-drag pans, Alt+right-drag zooms, anywhere on the canvas; "
     "hold Alt, then add Ctrl, and a left drag rolls the view. Alt+F frames the Part, Alt+H resets the view, the "
     "wheel zooms toward the pointer. Ctrl inverts a stroke, Ctrl+Alt masks (Ctrl+Alt+drag on the background clears "
     "the mask), Shift smooths, Ctrl+Shift hides and shows. The Classic sculpting keys stay for everything else.",
     "Управление видом Maya: Alt+перетаскивание левой кнопкой вращает, Alt+перетаскивание средней "
     "кнопкой панорамирует, Alt+перетаскивание правой кнопкой зумирует в любой точке холста; зажмите "
     "Alt, затем добавьте Ctrl, и перетаскивание левой кнопкой кренит вид. Alt+F кадрирует Часть, "
     "Alt+H сбрасывает вид, колесо мыши зумирует к указателю. Ctrl инвертирует мазок, Ctrl+Alt "
     "маскирует (Ctrl+Alt+перетаскивание по фону снимает маску), Shift сглаживает, Ctrl+Shift "
     "скрывает и показывает. Для всего остального остаются классические клавиши скульптинга."},
    {"Blender style: the number keys above the letters work as the numpad (1 front, 3 right, 7 top, 5 "
     "orthographic...), for keyboards without one.",
     "В стиле Blender: цифровые клавиши над буквами работают как цифровой блок (1 спереди, 3 справа, "
     "7 сверху, 5 ортогонально...) для клавиатур без него."},
    {"A right click on the canvas, without dragging, opens the Quick Menu under the cursor (Space does too). A right "
     "drag still turns, pans or zooms the view. A pen button set to Right click works the same.",
     "Правый клик на холсте без перетаскивания открывает быстрое меню под курсором (как и Space). "
     "Перетаскивание правой кнопкой по-прежнему вращает, панорамирует или зумирует вид. Кнопка пера, "
     "настроенная на правый клик, работает так же."},
    {"While Space is held, a drag on the canvas moves the camera: left-drag turns it, right- or middle-drag pans, and "
     "with Ctrl held too a drag zooms (#43). Off by default: with the Classic sculpting keys, Space opens the Quick "
     "Menu (with this on, a right click still does). Typing a space in a text field is never taken.",
     "При удерживании Space перетаскивание по холсту перемещает камеру: перетаскивание левой кнопкой "
     "вращает ее, правой или средней кнопкой - панорамирует, а при удерживании также и Ctrl - "
     "зумирует (#43). По умолчанию выключено: с классическими клавишами скульптинга Space открывает "
     "быстрое меню (при включении этой опции правый клик по-прежнему открывает его). Ввод пробела в "
     "текстовом поле никогда не перехватывается."},
    {"Emulate 3 Button Mouse", "Emulate 3 Button Mouse"},
    {"Blender style: Alt+left-drag always turns the view (Shift pans, Ctrl zooms), as Blender's Emulate 3 Button "
     "Mouse preference does, for pens and trackpads. Off (as Blender's default keymap, 5.1 and later): Alt+left-drag "
     "on the model masks and Ctrl+Alt+left-drag unmasks; beside the model it still turns the view (#77).",
     "В стиле Blender: Alt+перетаскивание левой кнопкой всегда вращает вид (Shift - панорамирование, "
     "Ctrl - зумирование), как параметр Emulate 3 Button Mouse в Blender для пера и трекпадов. Выкл. "
     "(по умолчанию в Blender 5.1 и новее): Alt+перетаскивание левой кнопкой по модели маскирует, а "
     "Ctrl+Alt+перетаскивание левой кнопкой снимает маску; в стороне от модели по-прежнему вращает "
     "вид (#77)."},
    {"A left-drag that starts on the background begins a brush stroke instead of turning the view; the brush touches "
     "the model once the cursor reaches it (#62). Ctrl (mask) and Shift (smooth) work the same way, and a Ctrl+click "
     "on the background still inverts the mask. The view still turns with a right-drag or a pen button set to Right "
     "click, pans with Alt+drag or a middle-drag, and moves with Space held if Hold Space is on; with Maya keys, "
     "Alt+left-drag orbits, with Blender keys beside the model. Shift+L (View > Lock camera) turns it on and off.",
     "Перетаскивание левой кнопкой с фона начинает мазок кисти вместо вращения вида; кисть касается "
     "модели, как только курсор достигает ее (#62). Ctrl (маска) и Shift (сглаживание) работают "
     "аналогично, а Ctrl+клик по фону по-прежнему инвертирует маску. Вид по-прежнему вращается "
     "перетаскиванием правой кнопкой или кнопкой пера, настроенной на правый клик, панорамируется с "
     "помощью Alt+перетаскивания или средней кнопки, и перемещается при удержании Space, если опция "
     "Hold Space включена; с клавишами Maya Alt+перетаскивание левой кнопкой вращает вид, а с "
     "клавишами Blender - в стороне от модели. Shift+L (Вид > Lock camera) включает и выключает эту "
     "функцию."},
    {"Lock camera", "Блокировать камеру"},
    {"Lock the camera for left-drags: a drag that starts on the background sculpts once it reaches the model instead "
     "of turning the view (Preferences > Input > Start strokes off the model, #62). The status bar shows CAMERA "
     "LOCKED while it is on. Right-drag or Alt+drag still move the view. Shift+L turns it on and off.",
     "Блокировка камеры для перетаскивания левой кнопкой: перетаскивание с фона начинает скульптинг, "
     "как только достигает модели, вместо вращения вида (Настройки > Input > Start strokes off the "
     "model, #62). В строке состояния отображается CAMERA LOCKED, пока опция активна. Перетаскивание "
     "правой кнопкой или Alt+перетаскивание по-прежнему перемещают вид. Shift+L включает и выключает "
     "ее."},
    {"The brush ring lies on the model under the pointer: a circle at the brush's real size there, turned to the form "
     "of the surface (averaged over the brush, so fine bumps don't make it wobble), with a short line along the "
     "surface's direction. With symmetry on, a dot shows where each mirrored or radial copy lands. Off the model, "
     "and with this off, the ring is a flat circle on the screen.",
     "Кольцо кисти прилегает к модели под указателем: окружность реального размера кисти в этом месте "
     "ориентирована по форме поверхности (усредненной по области кисти, чтобы мелкие неровности не "
     "вызывали дрожания), с короткой линией вдоль направления поверхности. При включенной симметрии "
     "точка показывает, куда попадает каждая зеркальная или радиальная копия. Вне модели и при "
     "выключенной опции кольцо представляет собой плоскую окружность на экране."},
    {"Cursor", "Курсор"},
    {"While a stroke runs, show only the dot where the brush touches (and the symmetry dots), not the ring: nothing "
     "between you and the surface you are shaping. Off by default: the ring shows the brush size throughout.",
     "Во время мазка показывать только точку касания кисти (и точки симметрии) без кольца: ничто не "
     "заслоняет формируемую поверхность. По умолчанию выключено: кольцо постоянно отображает размер "
     "кисти."},
    {"Use the keys from a keymap you exported in Blender (Preferences > Keymap > Export, a .py file). Switches to the "
     "Blender style, then takes the navigation and sculpt keys SculptForge has an equivalent for. The file is only "
     "read, never run. Saved automatically.",
     "Использовать клавиши из раскладки, экспортированной из Blender (Настройки > Keymap > Export, "
     "файл .py). Переключается на стиль Blender, затем применяет клавиши навигации и скульптинга, для "
     "которых в SculptForge есть аналоги. Файл только считывается и никогда не выполняется. "
     "Сохраняется автоматически."},
    {"Paint the mask with a plain left drag, Ctrl+drag to unmask (Blender's Mask brush). Press it again, or pick "
     "another brush, to go back.",
     "Рисование маски простым перетаскиванием левой кнопкой, Ctrl+перетаскивание для снятия маски "
     "(кисть Mask в Blender). Нажмите еще раз или выберите другую кисть для возврата."},
    {"Hide the face group under the cursor (Blender: hide the face set).",
     "Скрыть группу граней под курсором (в Blender: скрыть face set)."},
    {"Show only the face group under the cursor; again, with it isolated, shows everything (Blender: toggle "
     "visibility).",
     "Показать только группу граней под курсором; повторное нажатие при изолированной группе "
     "показывает все (в Blender: переключение видимости)."},
    {"Permanently delete the hidden part of the mesh (one undo step). What stays keeps its mask, paint, face groups, UVs and sculpt layers.",
     "Безвозвратно удалить скрытую часть сетки (один шаг отмены). Оставшаяся часть сохраняет маску, "
     "покраску, группы граней, UV и слои скульптинга."},
    {"Show every hidden part of the mesh.", "Показать все скрытые части сетки."},
    {"Look at the model from the front (orthographic).", "Вид на модель спереди (ортогонально)."},
    {"Look at the model from behind (orthographic).", "Вид на модель сзади (ортогонально)."},
    {"Look at the model's right side (orthographic).", "Вид на модель справа (ортогонально)."},
    {"Look at the model's left side (orthographic).", "Вид на модель слева (ортогонально)."},
    {"Look down on the model (orthographic).", "Вид на модель сверху (ортогонально)."},
    {"Look up at the model from below (orthographic).", "Вид на модель снизу (ортогонально)."},
    {"Gizmo size: how big the X / Y / Z axes and the View Figure are in the corner of the canvas. Grows with the UI "
     "scale.",
     "Размер гизмо: размер осей X / Y / Z и View Figure в углу холста. Увеличивается вместе с "
     "масштабом интерфейса."},
    {"Switch between a perspective and an orthographic view (no foreshortening: sizes don't shrink with depth).",
     "Переключение между перспективным и ортогональным видом (без перспективного сокращения: размеры "
     "не уменьшаются с глубиной)."},
    {"Turn the view 15 degrees to the left around the model.",
     "Повернуть вид на 15 градусов влево вокруг модели."},
    {"Turn the view 15 degrees to the right around the model.",
     "Повернуть вид на 15 градусов вправо вокруг модели."},
    {"Turn the view 15 degrees up over the model.", "Повернуть вид на 15 градусов вверх над моделью."},
    {"Turn the view 15 degrees down under the model.", "Повернуть вид на 15 градусов вниз под моделью."},
    {"Look at the model from the other side.", "Взглянуть на модель с противоположной стороны."},
    {"Move the view closer.", "Приблизить вид."},
    {"Move the view back.", "Отдалить вид."},
    {"Fit the active Part in the view (Blender: View Selected; Maya keys: Alt+F).",
     "Подогнать активную Часть под размер вида (в Blender: View Selected; клавиши Maya: Alt+F)."},
    {"Back to the view a new model opens with: from the front, in perspective, the whole model in view (Maya keys: "
     "Alt+H).",
     "Возврат к исходному виду при открытии новой модели: спереди, в перспективе, вся модель в поле "
     "зрения (клавиши Maya: Alt+H)."},
    {"Zoom drag", "Зумирование перетаскиванием"},
    {"Sideways (Maya)", "По горизонтали (Maya)"},
    {"Up and down", "По вертикали"},
    {"Alt+right drag zooms. Sideways (the default, as Maya's own dolly): drag right to zoom in, left to zoom out. Up "
     "and down: drag up to zoom in, as the SculptForge style.",
     "Alt+перетаскивание правой кнопкой зумирует. По горизонтали (по умолчанию, как dolly в Maya): "
     "перетаскивание вправо приближает, влево - отдаляет. По вертикали: перетаскивание вверх "
     "приближает, как в стиле SculptForge."},
    {"Invert zoom", "Инвертировать зумирование"},
    {"Turn zoom drags around (the mouse wheel stays as it is).",
     "Инвертировать направление перетаскивания при зумировании (колесо мыши остается без изменений)."},
    {"Fingers navigate, pen sculpts", "Навигация пальцами, лепка пером"},
    {"On a touch screen with a pen: one finger turns the view, two fingers pan, pinch and twist it, a two-finger tap undoes, and fingers resting beside the pen are ignored. Only the pen sculpts. It starts on once a pen has been used on this computer (on Android a finger sculpts until you turn it on).", "На сенсорном экране с пером: один палец вращает вид, два пальца сдвигают, масштабируют и поворачивают его, касание двумя пальцами отменяет действие, а пальцы, опирающиеся рядом с пером, игнорируются. Лепит только перо. Включается по умолчанию, как только на этом компьютере использовалось перо (на Android палец лепит, пока вы не включите этот параметр)."},
    {"Touch gestures (over the 3D view)", "Сенсорные жесты (над 3D-видом)"},
    {"Two-finger tap undoes", "Касание двумя пальцами отменяет"},
    {"Three-finger tap redoes", "Касание тремя пальцами возвращает"},
    {"Four-finger tap toggles fullscreen", "Касание четырьмя пальцами переключает полноэкранный режим"},
    {"Tap the 3D view with two fingers at once, quickly and without moving them, to undo. Panning, pinching and twisting with two fingers still navigate. Touch screens only. On by default on Android.", "Коснитесь 3D-вида двумя пальцами одновременно, быстро и не сдвигая их, чтобы отменить действие. Панорамирование, масштабирование щепоткой и вращение двумя пальцами по-прежнему управляют навигацией. Только для сенсорных экранов. Включено по умолчанию на Android."},
    {"Tap the 3D view with three fingers at once, quickly and without moving them, to redo.", "Коснитесь 3D-вида тремя пальцами одновременно, быстро и не сдвигая их, чтобы повторить действие."},
    {"Tap the 3D view with four fingers at once, quickly and without moving them, to fill the screen (again: back to a window).", "Коснитесь 3D-вида четырьмя пальцами одновременно, быстро и не сдвигая их, чтобы развернуть во весь экран (повторно: возврат в окно)."},
    {"Drag three fingers up on the 3D view to make the brush bigger, down to make it smaller. The drag locks to up and down or to left and right once it starts, so it never changes both.", "Проведите тремя пальцами вверх по 3D-виду, чтобы увеличить кисть, вниз - чтобы уменьшить. Жест фиксируется по вертикали или по горизонтали сразу после начала, поэтому оба параметра одновременно не изменяются."},
    {"Drag three fingers right on the 3D view for a stronger brush, left for a weaker one.", "Проведите тремя пальцами вправо по 3D-виду для усиления кисти, влево - для ослабления."},
    {"Three fingers up/down: Size", "Три пальца вверх/вниз: Размер"},
    {"Three fingers left/right: Intensity", "Три пальца влево/вправо: Интенсивность"},
    {"Invert twist", "Инвертировать скручивание"},
    {"Roll the view against your fingers when you twist two fingers on a touch screen or trackpad. Off: the view rolls with them. A rotation lock (Turntable, X or Z axis) ignores the twist.",
     "Крен вида в противоположную сторону при скручивании двумя пальцами на сенсорном экране или "
     "трекпаде. Выкл.: вид кренится вслед за пальцами. Блокировка вращения (Turntable, оси X или Z) "
     "игнорирует скручивание."},
    {"The mouse wheel zooms toward the point of the model under the pointer, which stays under it, instead of the "
     "middle of the view. On with Maya keys (choosing a style sets it), off with the others.",
     "Колесо мыши зумирует к точке модели под указателем (она остается под ним), а не к центру вида. "
     "Включено при клавишах Maya (назначается выбором стиля), выключено при других."},
    {"Along the normal", "Вдоль нормали"},
    {"Shift", "Shift"},
    {"Ctrl", "Ctrl"},
    {"Alt", "Alt"},
    {"Slide Stamp rotates with", "Вращение Slide Stamp с помощью"},
    {"How dabs follow the cursor: Dots, Drag Stamp, Slide Stamp, Spray or Lazy Stroke. Click to choose. In Slide Stamp, hold Shift while dragging to turn the alpha toward the cursor (Preferences > Input).", "Способ следования отпечатков за курсором: Dots, Drag Stamp, Slide Stamp, Spray или Lazy Stroke. "
     "Нажмите для выбора. В Slide Stamp удерживайте Shift при перетаскивании, чтобы повернуть Alpha к "
     "курсору (Настройки > Input)."},
    {"With the Slide Stamp stroke, hold this key after the stroke has begun and the stamp stays where it is while its alpha turns toward the cursor; let go and it slides on with that turn. Held at the press it keeps its own meaning (Shift smooths, Ctrl masks, Alt inverts). The turn belongs to that stroke: the brush's Angle is not changed. Off: the key does nothing here.", "При мазке Slide Stamp удерживайте эту клавишу после начала мазка: штамп останется на месте, "
     "пока его Alpha поворачивается к курсору; отпустите, и он продолжит скользить с этим поворотом. "
     "Нажатие в начале сохраняет исходное действие клавиши (Shift сглаживает, Ctrl маскирует, Alt "
     "инвертирует). Поворот относится только к этому мазку: параметр Angle кисти не меняется. Выкл.: "
     "клавиша здесь не действует."},
    {"Always", "Всегда"},
    {"Never", "Никогда"},
    {"Move, Tendril, Elastic Tendril and KelvinGrab: with the invert key held as the stroke begins (Alt; Ctrl in the "
     "Blender and Maya styles), the surface moves along the average normal under the brush instead of across the "
     "screen, so it pulls straight out of the surface or pushes straight in. Always: every stroke of those brushes "
     "does; Never: the key does nothing for them.",
     "Move, Tendril, Elastic Tendril и KelvinGrab: если удерживать клавишу инверсии в начале мазка "
     "(Alt; Ctrl в стилях Blender и Maya), поверхность перемещается вдоль средней нормали под кистью, "
     "а не поперек экрана, выдавливаясь строго из поверхности или вдавливаясь внутрь. Всегда: "
     "действует для каждого мазка этих кистей; Никогда: клавиша для них не действует."},
    {"Share size and intensity across brushes", "Общие размер и сила кистей"},
    {"Free: the model turns about the screen's axes and can roll over the top. Turntable: it stays upright, as in "
     "Blender or Maya. X axis, Z axis: it turns about that world axis only (View > Orbit lock).",
     "Free: модель вращается вокруг экранных осей и может перевернуться через верх. Turntable: "
     "сохраняет вертикальное положение, как в Blender или Maya. X axis, Z axis: вращается только "
     "вокруг этой мировой оси (Вид > Orbit lock)."},
    {"The pointer over the 3D view: a crosshair (the default, as in most sculpting apps; it stays while the view "
     "turns) or the arrow. Panels, menus and popups always show the arrow (or their own resize and text cursors). "
     "Saved automatically.",
     "Указатель над 3D-видом: перекрестие (по умолчанию, как в большинстве программ для скульптинга; "
     "сохраняется при вращении вида) или стрелка. В панелях, меню и всплывающих окнах всегда "
     "отображается стрелка (или соответствующие курсоры изменения размера и текста). Сохраняется "
     "автоматически."},
    {"Brush radius in screen pixels (0.5 to 800), and in mm on the surface.",
     "Радиус кисти в экранных пикселях (от 0.5 до 800) и в мм на поверхности."},
    {"Below 0: a broad, hard tip. Above 0: a soft point.", "Меньше 0: широкий жесткий кончик. Больше 0: мягкая точка."},
    {"How strongly the brush changes the surface.", "Насколько сильно кисть изменяет поверхность."},
    {"How strongly painting colours the surface.", "Насколько сильно рисование окрашивает поверхность."},
    // --- LibraryBrowser.cpp (tools/i18n/coverage.py) ---
    {"Library tabs", "Вкладки Библиотеки"},
    {"What the Library shows: projects, models, brushes, alphas, materials, images, splats, snapshots, recent files "
     "and packs.",
     "Содержимое Библиотеки: проекты, модели, кисти, Alpha, материалы, изображения, Splats, снимки, "
     "недавние файлы и наборы."},
    {"Hide the Library (comma toggles it; Esc closes it).",
     "Скрыть Библиотеку (запятая переключает видимость; Esc закрывает)."},
    {"Open the Library on the Project tab when SculptForge starts.",
     "Открывать Библиотеку на вкладке «Проект» при запуске SculptForge."},
    {"Rows of thumbnails in the Library strip.", "Ряды миниатюр на ленте Библиотеки."},
    {"Show the Library along the top or the bottom of the canvas.", "Показывать Библиотеку вдоль верхнего или нижнего края холста."},
    {"Show or hide the Library: thumbnails of your projects, models, brushes, alphas, materials, images, splats and "
     "Snapshots along the top of the canvas. Double-click to load.",
     "Показать или скрыть Библиотеку: миниатюры ваших проектов, моделей, кистей, Alpha, материалов, "
     "изображений, Splats и Snapshots вдоль верхнего края холста. Двойной клик для загрузки."},
    {"Pop up every brush under the cursor. Type the first letter of a brush, then the orange letter on its tile (B S "
     "T = Standard).",
     "Открыть меню всех кистей под курсором. Введите первую букву кисти, затем оранжевую букву на ее "
     "плитке (B S T = Standard)."},
    {"Pop up the stroke types: Dots, Drag Stamp, Slide Stamp, Spray and Lazy Stroke.",
     "Открыть меню типов мазка: Dots, Drag Stamp, Slide Stamp, Spray и Lazy Stroke."},
    {"Pop up the brush alphas: built-in stamps and images from your library.",
     "Открыть меню Alpha кистей: встроенные штампы и изображения из вашей библиотеки."},
    {"Pop up the materials under the cursor. Hover one to preview it on the model; click to keep it.",
     "Открыть меню материалов под курсором. Наведите курсор для предпросмотра на модели; кликните, "
     "чтобы применить."},
    {"A Size slider under the cursor: drag it, or type a number and press Enter.",
     "Ползунок «Размер» под курсором: перетащите его или введите число и нажмите Enter."},
    {"Save a timestamped snapshot of the whole scene to your library (the last 10 are kept). Your project file is not "
     "changed. Find them in the Library's Snapshots tab.",
     "Сохранить снимок всей сцены с меткой времени в библиотеку (сохраняются последние 10). Файл "
     "проекта не изменяется. Их можно найти на вкладке Snapshots в Библиотеке."},
    {"Save Render", "Сохранить рендер"},
    {"Render the view (without the interface) to an image in your library: Library > Image lists it, and the status "
     "bar names the file. Material sets its size (twice the view by default), shape (the view's, 1:1, 16:9, 9:16, "
     "4:3) and format (PNG or JPG).",
     "Рендер вида (без интерфейса) в изображение в вашей библиотеке: отображается в Библиотека > "
     "Image, а имя файла выводится в строке состояния. В разделе «Материал» задаются размер (по "
     "умолчанию вдвое больше вида), пропорции (как у вида, 1:1, 16:9, 9:16, 4:3) и формат (PNG или "
     "JPG)."},
    // --- MemoryConfirm.cpp (tools/i18n/coverage.py) ---
    {"Not enough free memory", "Недостаточно свободной памяти"},
    {"If the computer runs out of memory it can stop responding and SculptForge may close without saving. Close other "
     "apps (or save first) before you go on.",
     "При нехватке памяти компьютер может перестать отвечать, а SculptForge может закрыться без "
     "сохранения. Закройте другие приложения (или сначала сохранитесь), прежде чем продолжить."},
    {"Continue anyway", "Все равно продолжить"},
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
    {"Blend across Parts", "Смешивать между Частями"},
    {"Smooth and Dynamic strokes blend the Part you sculpt into the shown Parts it overlaps. With Dynamic on, a stroke that starts where another Part crosses this one first merges the two into one Part (the originals are kept, hidden; Undo brings them back), so the seam remeshes and smooths away. With Dynamic off, Smooth rounds this Part into the other along the seam and keeps them apart. Off at first. Saved with the preferences and the project.",
     "Мазки кисти Сгладить и мазки с Динамической топологией плавно смешивают Часть, которую вы лепите, с видимыми Частями, с которыми она перекрывается. При включенной Динамической топологии мазок, начатый там, где другая Часть пересекает эту, сначала объединяет обе в одну Часть (исходные сохраняются скрытыми; Отмена возвращает их), чтобы сетка на стыке перестроилась и шов сгладился. При выключенной Динамической топологии кисть Сгладить скругляет эту Часть к другой вдоль стыка и оставляет их раздельными. Сначала выключено. Сохраняется в настройках и в проекте."},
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
    // --- PanelAi.cpp (tools/i18n/coverage.py) ---
    {"Enable AI features", "Включить функции ИИ"},
    {"Brush Lab: describe a brush in words and AI builds it; tweak the recipe with sliders.",
     "Brush Lab: опишите кисть словами, и ИИ создаст ее; настраивайте рецепт ползунками."},
    {"Turn an image or a description into a sculptable model (Hugging Face, fal.ai, Meshy, ComfyUI or offline).",
     "Превратить изображение или описание в модель для скульптинга (Hugging Face, fal.ai, Meshy, "
     "ComfyUI или автономно)."},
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
    // --- PanelBlender.cpp (tools/i18n/coverage.py) ---
    {"Load what Blender sends as soon as it arrives (checked once a second). Off: use Receive from Blender.",
     "Загружать данные из Blender сразу по прибытии (проверка раз в секунду). Выкл.: использовать "
     "команду Receive from Blender."},
    // --- PanelBrushes.cpp (tools/i18n/coverage.py) ---
    {"Follow stroke direction", "Следовать направлению мазка"},
    {"The alpha turns with the stroke: its top points the way you are drawing, for scales, stitches and hair that "
     "line up along the stroke. Small wobbles are smoothed out (the direction is taken every 20 pixels, as Blender's "
     "Rake does). Angle still adds its turn.",
     "Alpha поворачивается вместе с мазком: ее верх направлен в сторону движения для чешуи, стежков и "
     "волос, выстраивающихся вдоль мазка. Небольшие колебания сглаживаются (направление определяется "
     "каждые 20 пикселей, аналогично Rake в Blender). Параметр Angle по-прежнему добавляет свой "
     "поворот."},
    {"Turn the alpha by a fixed angle in degrees (counter-clockwise); Ctrl+click to type.",
     "Повернуть Alpha на фиксированный угол в градусах (против часовой стрелки); Ctrl+клик для ввода."},
    {"Angle jitter %.0f", "Дрожание угла %.0f"},
    {"The stamp turns with you: with Drag Stamp its top points the way you drag; in a dots stroke it turns along "
     "the stroke. Off, Drag Stamp only sets the size and the stamp keeps Angle's turn. Slide Stamp never turns "
     "while you slide it.",
     "Штамп поворачивается вместе с движением: в режиме Drag Stamp его верх направлен в сторону "
     "перетаскивания; в точечном мазке он поворачивается вдоль мазка. При выключении Drag Stamp "
     "задает только размер, а штамп сохраняет поворот из параметра Angle. Slide Stamp никогда не "
     "поворачивается при скольжении."},
    {"Angle jitter", "Дрожание угла"},
    {"Add to alpha pool", "Добавить в пул Alpha"},
    {"Alpha pool", "Пул Alpha"},
    {"Alpha pool: empty", "Пул Alpha: пусто"},
    {"Each dab and each Drag Stamp takes one of these alphas at random, ahead of the brush's own alpha. Clear puts the brush's own alpha back. Kept until you quit.", "Каждый отпечаток и каждый Drag Stamp берет одну из этих Alpha случайно вместо собственной Alpha "
     "кисти. Кнопка «Очистить» возвращает собственную Alpha кисти. Сохраняется до выхода."},
    {"Make each dab bigger or smaller by a random amount, up to this many percent either way: wood grain, pores and chips that are never the same size twice.", "Случайно увеличивать или уменьшать каждый отпечаток в пределах указанного процента в обе "
     "стороны: древесные волокна, поры и сколы, размер которых никогда не повторяется."},
    {"Move each dab off the cursor by a random amount, up to this many percent of the brush radius, so a line of stamps does not sit in a tidy row.", "Случайно смещать каждый отпечаток относительно курсора в пределах указанного процента радиуса "
     "кисти, чтобы линия штампов не ложилась ровным рядом."},
    {"Position jitter", "Дрожание позиции"},
    {"Position jitter %.0f%%", "Дрожание позиции %.0f%%"},
    {"Right-click an alpha in the Library or the alpha list and pick Add to alpha pool, or right-click a folder of images and pick Use folder as alpha pool. Then every dab takes one of them at random, so scanned planks or pores never repeat. Tile does not apply to pool alphas.", "Кликните правой кнопкой по Alpha в Библиотеке или списке Alpha и выберите «Добавить в пул "
     "Alpha», либо кликните правой кнопкой по папке изображений и выберите «Использовать папку как "
     "пул Alpha». Тогда каждый отпечаток будет случайно выбирать одну из них, исключая повторы "
     "сканированных досок или пор. К Alpha из пула параметр Tile не применяется."},
    {"Scale jitter", "Дрожание масштаба"},
    {"Scale jitter %.0f%%", "Дрожание масштаба %.0f%%"},
    {"Use folder as alpha pool", "Использовать папку как пул Alpha"},
    {"Turn each dab by a random angle, up to this many degrees either way: breaks up repeats in skin, rock and noise "
     "alphas.",
     "Поворачивать каждый отпечаток на случайный угол в пределах указанных градусов в обе стороны: "
     "устраняет повторяемость в текстурах кожи, камня и шума."},
    {"Tile across %.0f", "Повтор по горизонтали %.0f"},
    {"Tile across", "Повтор по горизонтали"},
    {"Repeat the alpha this many times across the brush (1 = once).",
     "Повторять Alpha указанное число раз по ширине кисти (1 = один раз)."},
    {"Tile down %.0f", "Повтор по вертикали %.0f"},
    {"Tile down", "Повтор по вертикали"},
    {"Repeat the alpha this many times down the brush (1 = once).",
     "Повторять Alpha указанное число раз по высоте кисти (1 = один раз)."},
    // --- PanelCut.cpp (tools/i18n/coverage.py) ---
    {"Depth", "Глубина"},
    // --- PanelExtract.cpp (tools/i18n/coverage.py) ---
    {"Smooths the extracted edge, which otherwise follows the mask's triangles in steps (0 = as masked).",
     "Сглаживает извлеченный край, который иначе ступенчато повторяет треугольники маски (0 = как в "
     "маске)."},
    {"Thickness of the shell, as a fraction of the Part's size (0.015 is 1.5%). Negative grows it inward; 0 makes a "
     "single-sided surface.",
     "Толщина оболочки как доля от размера Части (0.015 соответствует 1.5%). Отрицательные значения "
     "наращивают ее внутрь; 0 создает одностороннюю поверхность."},
    {"Reshape > Smooth smooths without shrinking the form (Taubin smoothing) instead of the plain smooth, which "
     "also shrinks it.",
     "Reshape > Smooth выполняет сглаживание без усадки формы (сглаживание Таубина) в отличие от "
     "обычного сглаживания, которое уменьшает объем."},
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
    // --- PanelFill.cpp (tools/i18n/coverage.py) ---
    {"Fill Layers", "Слои заливки"},
    {"New Fill Layer", "Новый слой заливки"},
    {"Add a Fill layer: a material over the whole Part through a mask you build from effects (Edge Wear, Dirt, "
     "Gradient, Thickness, Light Direction, Noise, a painted mask, Levels, Blur, Invert). Change it any time; it "
     "follows the sculpt.",
     "Добавить слой заливки: материал на всю Часть через маску, созданную из эффектов (Edge Wear, "
     "Dirt, Gradient, Thickness, Light Direction, Noise, нарисованная маска, Levels, Blur, Invert). "
     "Можно изменить в любое время; следует за скульптом."},
    {"Material Recipe", "Рецепт материала"},
    {"Lay a ready-made stack of Fill layers on the Part: Worn Metal, Painted Edges, Dirt and Dust, Rusted Iron, Wax, Oil Stain. They "
     "read the Part's Mesh Maps, so each model wears where it would. Undoable.",
     "Наложить готовый стек слоев заливки на Часть: Worn Metal, Painted Edges, Dirt and Dust, Rusted "
     "Iron, Wax, Oil Stain. Они считывают Mesh Maps Части, поэтому износ каждой модели рассчитывается "
     "корректно. Действие можно отменить."},
    {"Baking Mesh Maps...", "Запекание Mesh Maps..."},
    {"No Mesh Maps yet", "Mesh Maps отсутствуют"},
    {"Mesh Maps", "Mesh Maps"},
    {"Ambient occlusion, curvature, thickness, position, world normal and ID of the Part on its texture's UVs, which "
     "Fill layers read. Baked in the background when a Fill layer needs them; with Live on, the tiles near what you "
     "sculpt are baked again after each stroke.",
     "Затенение окружения, кривизна, толщина, позиция, мировая нормаль и ID Части на UV ее текстуры, "
     "считываемые слоями заливки. Запекаются в фоновом режиме, когда требуются слою заливки; при "
     "включенном режиме «В реальном времени» тайлы рядом с областью лепки перезапекаются после "
     "каждого мазка."},
    {"Fill colour", "Цвет заливки"},
    {"The base colour the Fill layer lays down.", "Базовый цвет, наносимый слоем заливки."},
    {"Paint on the model with this layer active (Alt erases)", "Рисовать на модели при активном слое (Alt стирает)"},
    {"Add mask effect", "Добавить эффект маски"},
    {"Add an effect to the bottom of the mask stack. Generators read the Mesh Maps: Edge Wear (convex edges), Dirt "
     "(crevices), Gradient, Thickness (thin parts), Light Direction (surfaces facing up). Noise is in 3D, so it has "
     "no UV seams. Paint lets you paint the mask with the Paint brush.",
     "Добавить эффект в нижнюю часть стека маски. Генераторы считывают Mesh Maps: Edge Wear (выпуклые "
     "ребра), Dirt (углубления), Gradient, Thickness (тонкие участки), Light Direction (поверхности, "
     "обращенные вверх). Noise рассчитывается в 3D, поэтому не образует швов UV. Paint позволяет "
     "рисовать маску кистью Paint."},
    // --- PanelForgeSpheres.cpp (tools/i18n/coverage.py) ---
    {"Add a Forge Sphere Part: one root sphere to block out a body, creature or plant from. Click a sphere to grow "
     "limbs from it, drag them into place and proportion, check the skin with Preview (A), then Make Mesh.",
     "Добавить Часть Forge Sphere: корневая сфера для создания болванки тела, существа или растения. "
     "Щелкните по сфере, чтобы вырастить из нее конечности, перетащите их для придания формы и "
     "пропорций, проверьте оболочку с помощью «Предпросмотр» (A), затем нажмите «Создать сетку»."},
    {"Build without switching modes: click a sphere to grow a new one from it, drag a sphere to move it, drag "
     "near its edge to resize it (the cursor shows which). Click a link between two spheres to add a joint "
     "there, and drag to place it. Alt+click a sphere to delete it.",
     "Моделируйте без переключения режимов: щелкните по сфере, чтобы создать новую, перетащите для "
     "перемещения, тяните возле края для изменения размера (курсор показывает режим). Щелкните по "
     "связи между сферами, чтобы добавить сочленение, и перетащите его на место. Alt+щелчок по сфере "
     "удаляет ее."},
    {"Drag a sphere to move it; the links stretch to follow. Symmetry moves its mirror twin too.",
     "Перетащите сферу для перемещения; связи растягиваются вслед за ней. Симметрия перемещает и ее "
     "зеркальную копию."},
    {"Drag a sphere up or right to make it bigger, down or left to make it smaller.",
     "Перетащите сферу вверх или вправо для увеличения, вниз или влево - для уменьшения."},
    {"Drag a sphere to move it; it stays under the pointer at its depth and the links stretch to follow. Hold Shift to swing it around the sphere it grows from (its link keeps its length). Symmetry moves its mirror twin too.",
     "Перетащите сферу для перемещения; она остается под курсором на своей глубине, а связи "
     "растягиваются следом. Удерживайте Shift, чтобы вращать ее вокруг родительской сферы (длина "
     "связи сохраняется). Симметрия перемещает и зеркальную копию."},
    {"Snap to Surface",
     "Привязка к поверхности"},
    {"Move Branch",
     "Переместить ветвь"},
    {"Moving a sphere puts its centre on the surface of the sphere under the pointer (off them, it moves at its depth as usual). Handy for seating a head or limb on the body.",
     "При перемещении центр сферы помещается на поверхность сферы под курсором (вне сфер перемещается "
     "на своей глубине, как обычно). Удобно для посадки головы или конечности на тело."},
    {"Moving a sphere carries everything that grows from it along, keeping its shape: drag a leg and the foot comes too, drag the body and the whole creature moves. Off, only the sphere moves and its links stretch.",
     "Перемещение сферы увлекает за собой все исходящие из нее элементы с сохранением формы: потяните "
     "ногу, и ступня последует за ней; потяните тело - переместится все существо. Если выключено, "
     "перемещается только сфера, а связи растягиваются."},
    {"Drag places child", "Перетаскивание создает потомка"},
    {"Child size", "Размер потомка"},
    {"Child size %.2f", "Размер потомка %.2f"},
    {"How big a new sphere is, in its parent's radii. A Draw click and Drag places child start from this size.",
     "Размер новой сферы в радиусах её родителя. Щелчок в режиме «Рисовать» и «Перетаскивание создает потомка» начинают с этого размера."},
    {"Draw: dragging on a sphere grows a new sphere and moves it away from it (one drag places a limb joint) "
     "instead of moving the sphere. Off, hold Ctrl while you drag for the same.",
     "Рисование: перетаскивание на сфере создает новую сферу и отводит ее в сторону (одно движение "
     "задает сустав конечности) вместо перемещения самой сферы. При выключении удерживайте Ctrl при "
     "перетаскивании для того же действия."},
    {"click: add  drag: move", "щелчок: добавить  перетаскивание: переместить"},
    {"drag: add", "перетаскивание: добавить"},
    {"drag: resize", "перетаскивание: изменить размер"},
    {"Delete Selected", "Удалить выбранное"},
    {"Delete the selected sphere (the one you last clicked or added, outlined in orange) and everything growing from "
     "it. The root stays.",
     "Удалить выбранную сферу (выделенную оранжевым контуром, по которой щелкнули или которую "
     "добавили последней) и все исходящие из нее элементы. Корневая сфера сохраняется."},
    {"Insert Between", "Вставить между"},
    {"Add a joint halfway along the link from the selected sphere to the one it grows from.",
     "Добавить сочленение посередине связи между выбранной сферой и родительской."},
    {"Set as Root", "Сделать корнем"},
    {"Make the selected sphere the root: the armature keeps its shape and grows from there (the links on the way turn "
     "around).",
     "Сделать выбранную сферу корневой: каркас сохраняет форму и растет от нее (направление "
     "промежуточных связей меняется на обратное)."},
    {"Show the skin Make Mesh would build instead of the spheres. Turn it off to edit the spheres again.",
     "Показать оболочку, создаваемую функцией «Создать сетку», вместо сфер. Отключите для возврата к "
     "редактированию сфер."},
    {"Build the skin as a new, sculptable Part right below (watertight quads, one face group per link), like Make "
     "Adaptive Skin. The Forge Sphere Part is hidden and kept: show it to change the proportions and make a new mesh.",
     "Создать оболочку как новую пригодную для лепки Часть уровнем ниже (герметичные "
     "четырехугольники, по одной группе граней на связь), аналогично Make Adaptive Skin. Часть Forge "
     "Sphere скрывается и сохраняется: отобразите ее, чтобы изменить пропорции и создать новую сетку."},
    {"How dense Make Mesh's skin is: cells across the model's longest side. 128 suits a blockout; raise it for thin "
     "fingers or tails.",
     "Плотность оболочки при создании сетки: количество ячеек вдоль самой длинной стороны модели. "
     "Значение 128 подходит для болванки; увеличьте его для тонких пальцев или хвостов."},
    {"Forge Sphere insert", "Вставка Forge Sphere"},
    {"Forge Sphere add", "Добавление Forge Sphere"},
    // --- PanelGeometry.cpp (tools/i18n/coverage.py) ---
    {"The subdivision level to sculpt at: 1 is the base cage, the highest has the finest detail. D / Shift+D step up "
     "/ down. Detail is kept on every level.",
     "Уровень подразделения для лепки: 1 - базовая основа, максимальный содержит мельчайшие детали. D "
     "/ Shift+D - шаг вверх / вниз. Детали сохраняются на каждом уровне."},
    {"Micro levels above the highest subdivision level: each 4x the triangles, stored as one 16-bit displacement per "
     "point (no mesh), so 300 million triangles take about 0.4 GB and sculpt in real time. Move reshapes the level "
     "below and the detail rides along.",
     "Микроуровни выше максимального уровня подразделения: каждый увеличивает число треугольников в 4 "
     "раза, сохраняя по одному 16-битному смещению на точку (без сетки), поэтому 300 млн "
     "треугольников занимают около 0.4 ГБ и обрабатываются в реальном времени. Move меняет форму "
     "нижнего уровня, а детали следуют за ней."},
    // --- PanelIntegrations.cpp (tools/i18n/coverage.py) ---
    {"Show SculptForge on Discord", "Показывать SculptForge в Discord"},
    {"Your Discord profile shows SculptForge, its icon, the time since you started it and one word for what you're "
     "doing: Sculpting, Painting or Idle. Sent only to the Discord app on this computer, which shows it to your "
     "friends. Needs the Discord app running. Off by default.",
     "В вашем профиле Discord отображаются SculptForge, значок приложения, время с момента запуска и "
     "статус действия одним словом: Sculpting, Painting или Idle. Данные передаются только приложению "
     "Discord на этом компьютере, которое показывает их друзьям. Требуется запущенное приложение "
     "Discord. По умолчанию отключено."},
    {"Shown on your Discord profile: SculptForge, its icon, the time since you started it, and Sculpting, Painting "
     "or Idle (nothing done for five minutes). Sent only to the Discord app on this computer. Nothing else: no "
     "file names, folders, Part names, user name or model details.",
     "Отображается в профиле Discord: SculptForge, его значок, время с момента запуска и статус: "
     "Sculpting, Painting или Idle (бездействие в течение пяти минут). Передается только приложению "
     "Discord на этом компьютере. Ничего лишнего: никаких имен файлов, папок, названий Частей, имени "
     "пользователя или сведений о модели."},
    {"Discord now shows only SculptForge and what you're doing, never the file name or a challenge theme. Those "
     "two options are gone.",
     "Теперь в Discord отображаются только SculptForge и текущее действие; имя файла или тема "
     "испытания никогда не передаются. Эти два параметра удалены."},
    // --- PanelKelvinlet.cpp (tools/i18n/coverage.py) ---
    {"How the Kelvinlet brushes' material keeps its volume (Poisson's ratio): 0 is rubbery (it stretches without "
     "bulging), 100 is incompressible clay (pressing in bulges the surface up around the thumb, pulling out draws "
     "the sides in).",
     "Сохранение объема материала кистями Kelvinlet (коэффициент Пуассона): 0 - резина (растягивается "
     "без вздутия), 100 - несжимаемая глина (вдавливание вспучивает поверхность вокруг точки нажатия, "
     "вытягивание стягивает бока)."},
    {"A tighter, more pointed peak at the brush centre with the same soft reach (a smaller inner scale of the "
     "multi-scale Kelvinlet): for pulling points and tips.",
     "Более резкий заостренный пик в центре кисти при том же мягком охвате (меньший внутренний "
     "масштаб многомасштабного Kelvinlet): для вытягивания острых кончиков и вершин."},
    {"Detail Clone: the distance between stamps along the stroke, in stamp widths (1 = edge to edge).",
     "Detail Clone: расстояние между оттисками вдоль мазка, в долях ширины оттиска (1 = встык)."},
    {"Detail Clone: each stamp's top turns with the stroke (a row of scales or rivets along a curve); off, every "
     "stamp keeps the screen's up.",
     "Detail Clone: верхняя часть каждого оттиска поворачивается вдоль мазка (ряд чешуек или заклепок "
     "вдоль кривой); если выключено, оттиски ориентированы по верху экрана."},
    {"Alpha and VDM from the viewport: drag a square over any sculpted detail (Shift for a circle) and capture it as "
     "a grayscale height alpha and as a vector displacement brush, ready to stamp with the VDM brush or along "
     "strokes with Detail Clone, and to save in your library.",
     "Alpha и VDM из области просмотра: обведите прямоугольником любую деталь скульптуры (Shift - для "
     "круга) и захватите ее как полутоновую альфа-карту высот и как кисть векторного смещения, "
     "готовую для штамповки кистью VDM или вдоль мазков с помощью Detail Clone, а также для "
     "сохранения в библиотеке."},
    {"What counts as the detail: the capture is the surface minus a smoothed copy of itself. 0 measures from a flat "
     "plane (the whole shape); higher takes away more of the broad form, so a detail on a curved arm or cheek "
     "captures flat. The VDM keeps each point's sideways offset too (overhangs).",
     "Что считается деталью: захват представляет собой поверхность за вычетом ее сглаженной копии. "
     "Значение 0 измеряет от плоскости (вся форма); более высокие значения срезают общую форму, "
     "позволяя захватить деталь на изогнутой руке или щеке плоской. VDM также сохраняет боковое "
     "смещение каждой точки (навесы)."},
    {"Fades the capture out toward its border, so stamps blend into any surface.",
     "Ослабляет захват к краям, обеспечивая плавное слияние оттисков с любой поверхностью."},
    {"Pixels a side of the alpha and the map (512 or less suits most details).",
     "Размер стороны в пикселях для Alpha и карты (512 или меньше подходит для большинства деталей)."},
    {"Height alpha: measure from a plane fitted to the surface (a tilted surface captures level) instead of the "
     "screen's plane.",
     "Альфа-карта высот: измерять от плоскости, подогнанной к поверхности (наклонная поверхность "
     "захватывается ровно), а не от плоскости экрана."},
    {"Height alpha: white = deepest (for carving brushes).",
     "Альфа-карта высот: белый = максимальная глубина (для кистей резьбы)."},
    {"What the alpha and the VDM are called in your library (the same name replaces).",
     "Название для Alpha и VDM в библиотеке (совпадающее имя перезапишет существующий элемент)."},
    {"Make the height capture the brush alpha (it shapes every brush's stamp).",
     "Назначить захват высоты в качестве альфа-карты кисти (задает форму оттиска любой кисти)."},
    {"Make the capture the VDM brush's map and pick the VDM brush (Drag Stamp stamps it).",
     "Назначить захват картой кисти VDM и выбрать кисть VDM (штампуется с помощью Drag Stamp)."},
    {"Paint copies of the captured detail along your strokes, each turned to follow the stroke.",
     "Рисовать копии захваченной детали вдоль мазков с автоматическим поворотом по направлению мазка."},
    {"Keep both: the alpha as a PNG in your Library Alphas folder, the VDM in your brush library (Alpha picker, Brush "
     "> Vector Displacement and the Library's Brush tab), with thumbnails.",
     "Сохранить оба: альфа-карту в формате PNG в папке Library Alphas, VDM - в библиотеке кистей "
     "(палитра Alpha, Кисть > Vector Displacement и вкладка Кисть в Библиотеке) с миниатюрами."},
    // --- PanelMasking.cpp (tools/i18n/coverage.py) ---
    {"Mask ridges, peaks and sharp edges (replaces the mask; uses the mask strength)",
     "Маскировать выступы, пики и острые ребра (заменяет маску; использует интенсивность маски)"},
    {"Mask where the vertex paint is close to the main colour (the left shelf's swatch); Tolerance sets how close.",
     "Маскировать области, где покраска вершин близка к основному цвету (образец на левой полке); "
     "«Допуск» задает степень близости."},
    {"Mask what faces the camera (or faces up or down; Facing below), within the angle: e.g. the front of a face, or "
     "the top of a rock.",
     "Маскировать поверхности, обращенные к камере (или вверх/вниз; см. «Направление» ниже), в "
     "пределах угла: например, переднюю часть лица или верх скалы."},
    {"Mask the open edges of the mesh and the edge rings inside them, so sculpting never moves the border. Replaces "
     "the mask and uses the mask strength. A closed mesh has no open edges.",
     "Маскировать открытые ребра сетки и внутренние кольца ребер, чтобы лепка не смещала границу. "
     "Заменяет маску и использует интенсивность маски. У замкнутой сетки открытые ребра отсутствуют."},
    {"Cavity / peaks threshold %.2f", "Порог впадин / пиков %.2f"},
    {"How deep a crease (By cavity) or how sharp a ridge (By peaks) must be: 0 takes anything, higher only the "
     "strongest.",
     "Требуемая глубина складки (по впадинам) или острота гребня (по пикам): 0 включает все, более "
     "высокие значения - только наиболее выраженные."},
    {"Colour tolerance %.2f", "Допуск цвета %.2f"},
    {"Border rings %d", "Граничных колец: %d"},
    {"Face Group borders", "Границы групп граней"},
    {"By border also masks where face groups meet.",
     "«По границе» также маскирует стыки групп граней."},
    {"Soft", "Мягко"},
    {"By border fades the mask from the border towards the innermost ring.",
     "«По границе» плавно ослабляет маску от границы к самому внутреннему кольцу."},
    // --- PanelMaya.cpp (tools/i18n/coverage.py) ---
    {"Get automatically", "Получать автоматически"},
    {"Load what Maya sends as soon as it arrives: SculptForge checks the exchange folder's manifest every "
     "250 ms (its modification time and size only). On once you choose the folder; off: use Get from Maya.",
     "Загружать данные из Maya сразу по прибытии: SculptForge проверяет манифест папки обмена каждые "
     "250 мс (только время изменения и размер). Включается при выборе папки; если выключено, "
     "используйте «Получить из Maya»."},
    {"Turn the Maya bridge off", "Отключить мост Maya"},
    {"Forget the exchange folder; nothing in it is deleted.",
     "Забыть папку обмена; файлы в ней не удаляются."},
    // --- PanelPacks.cpp (tools/i18n/coverage.py) ---
    {"Install Pack...", "Установить пакет..."},
    {"Install a SculptForge pack (.sfpack): brushes, alphas, Lit Spheres, Material Recipes, VDMs, keymaps, pie menus "
     "and macros. A review shows exactly what's inside, its license and its author before anything is installed. "
     "Packs hold data only: nothing in one ever runs.",
     "Установить пакет SculptForge (.sfpack): кисти, альфа-карты, Lit Spheres, Material Recipes, VDM, "
     "раскладки клавиш, круговые меню и макросы. Перед установкой окно просмотра показывает точное "
     "содержимое, лицензию и автора. Пакеты содержат только данные: исполняемый код в них отсутствует."},
    {"New Pack...", "Новый пакет..."},
    {"Make a pack from your own brushes, alphas, Lit Spheres, Material Recipe, VDMs, pie menus, shortcuts and macros, "
     "to share as one .sfpack file.",
     "Создать пакет из собственных кистей, альфа-карт, Lit Spheres, Material Recipe, VDM, круговых "
     "меню, горячих клавиш и макросов, чтобы поделиться ими в одном файле .sfpack."},
    {"Packs", "Пакеты"},
    {"Library > Packs: the installed packs. Switch one off or remove it, apply its keymap, add its pie menus.",
     "Библиотека > Пакеты: установленные пакеты. Отключите или удалите пакет, примените его раскладку "
     "клавиш, добавьте его круговые меню."},
    {"Record Macro", "Запись макроса"},
    {"Start recording: the commands you run (menus, buttons, the console) are kept as a macro until you press it "
     "again. Files inside the project folder are kept as relative paths, any other file is asked for when the macro "
     "runs.",
     "Начать запись: выполняемые команды (меню, кнопки, консоль) записываются в макрос до повторного "
     "нажатия. Файлы внутри папки проекта сохраняются как относительные пути, путь к любым другим "
     "файлам запрашивается при запуске макроса."},
    {"Macro Editor", "Редактор макросов"},
    {"Write or change a macro: SculptForge commands, one per line, checked as you type. Only SculptForge's own "
     "commands, nothing that reaches the network, and files only inside the project folder or picked when it runs.",
     "Создать или изменить макрос: команды SculptForge, по одной на строку, с проверкой при вводе. "
     "Допускаются только собственные команды SculptForge без доступа к сети, а файлы - только из "
     "папки проекта или выбранные при запуске."},
    {"Macros", "Макросы"},
    {"Install Pack", "Установить пакет"},
    {"This pack can't be installed", "Невозможно установить этот пакет"},
    {"Nothing was installed. SculptForge only installs packs that pass every check: plain data files of the kinds a "
     "pack may hold, listed in its pack.json, within safe sizes, with nothing that could leave the pack's folder.",
     "Ничего не было установлено. SculptForge устанавливает только пакеты, прошедшие все проверки: "
     "обычные файлы данных разрешенных типов, перечисленные в pack.json, допустимого размера и не "
     "выходящие за пределы папки пакета."},
    {"Member pack", "Пакет участника"},
    {"Author:", "Автор:"},
    {"License:", "Лицензия:"},
    {"Replaces the installed version", "Заменяет установленную версию"},
    {"Contains:", "Содержит:"},
    {"No license text in the pack (see License above).",
     "Текст лицензии в пакете отсутствует (см. «Лицензия» выше)."},
    {"Packs hold data only: nothing in this one runs on install or when a project opens. Its macros list their "
     "commands and ask before they first run.",
     "Пакеты содержат только данные: ничто в них не выполняется при установке или открытии проекта. "
     "Макросы пакета выводят список команд и запрашивают подтверждение перед первым запуском."},
    {"Keymaps and pie menus are only applied when you choose to (Library > Packs).",
     "Раскладки клавиш и круговые меню применяются только по вашему выбору (Библиотека > Пакеты)."},
    {"Install", "Установить"},
    {"Copy the pack into SculptForge's packs folder and add its items to the lists.",
     "Скопировать пакет в папку пакетов SculptForge и добавить его элементы в списки."},
    {"Stop Recording", "Остановить запись"},
    {"Safe mode (--no-packs): no pack is loaded this session",
     "Безопасный режим (--no-packs): в этой сессии пакеты не загружаются"},
    {"No packs installed. Drop a .sfpack on the window or use Install Pack...",
     "Нет установленных пакетов. Перетащите .sfpack в окно или выберите команду Установить пакет..."},
    {"Pack on", "Пакет включен"},
    {"Off: its items leave the lists until you switch it on again (nothing is deleted).",
     "Выкл: его элементы удаляются из списков до повторного включения (файлы не удаляются)."},
    {"Free for everyone. Insiders will get each release about two weeks early, starting with SculptForge 2027, and a vote on what's next.",
     "Бесплатно для всех. Инсайдеры будут получать каждый релиз примерно на две недели раньше, начиная со SculptForge 2027, и голос за то, что будет дальше."},
    {"Hold Ctrl over any control to see what it does. Shift+F1 opens the guide any time.", "Наведите курсор с зажатой клавишей Ctrl на любой элемент, чтобы узнать его назначение. Shift+F1 "
     "в любой момент открывает руководство."},
    {"Opens in your browser.", "Открывается в браузере."},
    {"Your art is never uploaded or used for training.", "Ваши работы никогда не выгружаются в сеть и не используются для обучения моделей."},
    {"Details", "Подробнее"},
    {"Remove", "Удалить"},
    {"Delete the pack and everything it brought. Your own files are never touched.",
     "Удалить пакет и все входящие в него компоненты. Ваши личные файлы не затрагиваются."},
    {"Apply keymap", "Применить раскладку"},
    {"Add pie menu", "Добавить круговое меню"},
    {"Run", "Запустить"},
    {"Your macros", "Ваши макросы"},
    {"Pack keymaps", "Раскладки клавиш пакета"},
    {"Take the keys of this keymap from an installed pack (only actions SculptForge knows; a key another action had "
     "moves here). Saved automatically.",
     "Взять горячие клавиши этой раскладки из установленного пакета (только действия, известные "
     "SculptForge; клавиши других действий переназначаются сюда). Сохраняется автоматически."},
    {"New Pack", "Новый пакет"},
    {"The pack's name, shown next to every item it brings.",
     "Название пакета, отображаемое рядом с каждым входящим в него элементом."},
    {"Id", "Id"},
    {"Its folder name: lower-case letters, digits, '.', '_' or '-'. A newer version keeps the same id.",
     "Имя папки пакета: строчные буквы, цифры, '.', '_' или '-'. Новые версии сохраняют тот же id."},
    {"Version", "Версия"},
    {"Author", "Автор"},
    {"Who made it (shown when it's installed).", "Автор пакета (отображается при установке)."},
    {"License", "Лицензия"},
    {"For example CC-BY-4.0, CC0-1.0 or your own terms.", "Например, CC-BY-4.0, CC0-1.0 или ваши собственные условия."},
    {"Member pack (insider channel)", "Пакет участника (канал для участников)"},
    {"Marks the pack as a members' pack (Member Requests). Display only: anyone can install it.",
     "Отмечает пакет как предназначенный для участников (Member Requests). Только метка: установить "
     "его может любой пользователь."},
    {"Nothing of your own yet: save brushes, put alphas and Lit Spheres in your Library folders, record a macro...",
     "Пользовательские элементы пока отсутствуют: сохраните кисти, добавьте альфа-карты и Lit Spheres "
     "в папки Библиотеки, запишите макрос..."},
    {"Save Pack...", "Сохранить пакет..."},
    {"Save Pack", "Сохранить пакет"},
    {"Write the .sfpack, checked exactly as an install would check it.",
     "Записать файл .sfpack с проверкой, аналогичной проверке при установке."},
    {"Run Macro?", "Запустить макрос?"},
    {"Your macro", "Ваш макрос"},
    {"Files it uses stay inside the project folder.",
     "Используемые им файлы остаются в папке проекта."},
    {"Run it now. You won't be asked again for this macro unless it changes.",
     "Запустить сейчас. Запрос для этого макроса больше не появится, если он не изменится."},
    {"One command per line, as in the console (# starts a comment). Files: a path inside the project folder, or ? to "
     "pick one when it runs.",
     "По одной команде на строку, как в консоли (# начинает комментарий). Файлы: путь внутри папки "
     "проекта или ?, чтобы выбрать файл при запуске."},
    {"Recording macro", "Запись макроса"},
    // --- PanelPaintLayers.cpp (tools/i18n/coverage.py) ---
    {"New layer", "Новый слой"},
    {"A paint layer, as in Tool > Paint Layers. Click to paint on it. Layers composite bottom to top with their blend mode and opacity.",
     "Слой рисования, как в меню Инструмент > Слои рисования. Щелкните, чтобы рисовать на нем. Слои "
     "компонуются снизу вверх с учетом их режима наложения и непрозрачности."},
    {"Fill layer with a mask. Edit it under Tool > Paint Layers.", "Слой заливки с маской. Редактируется в меню Инструмент > Слои рисования."},
    {"Lock the layer: the Paint brush, fills, clears and merges leave it alone.",
     "Заблокировать слой: кисть Paint, заливка, очистка и объединение не влияют на него."},
    {"Show or hide the layer. Hidden layers don't show or export.",
     "Показать или скрыть слой. Скрытые слои не отображаются и не экспортируются."},
    {"How the active layer mixes with the layers below, with Photoshop's maths: Multiply darkens, Screen lightens, "
     "Overlay adds contrast (50% grey changes nothing), Add brightens, ...",
     "Способ смешивания активного слоя с нижними слоями по алгоритмам Photoshop: Multiply затемняет, "
     "Screen осветляет, Overlay повышает контраст (50% серого ничего не меняет), Add делает ярче..."},
    {"How strongly the active layer shows (0-100%). Painting keeps its own coverage.",
     "Степень видимости активного слоя (0-100%). При рисовании сохраняется собственная плотность покрытия."},
    {"Add a transparent paint layer above the active one and paint on it.",
     "Добавить прозрачный слой рисования над активным и рисовать на нем."},
    {"Copy the active layer (Base becomes an opaque layer) to a new layer above it.",
     "Скопировать активный слой (Base становится непрозрачным слоем) в новый слой над ним."},
    {"Delete the active layer (undoable). Base can't be deleted.",
     "Удалить активный слой (действие можно отменить). Слой Base удалить нельзя."},
    {"Move the active layer up the stack (it then covers the layer it passed).",
     "Переместить активный слой выше по стеку (он перекроет слой под ним)."},
    {"Move the active layer down the stack (Base stays at the bottom).",
     "Переместить активный слой ниже по стеку (Base остается в самом низу)."},
    {"Merge the active layer into the one below it (Base for the lowest layer), keeping how it looks.",
     "Объединить активный слой с нижележащим (с Base для нижнего слоя) с сохранением внешнего вида."},
    {"Flatten", "Свести слои"},
    {"Bake every visible layer into Base and remove the layers (hidden layers are discarded).",
     "Запечь все видимые слои в Base и удалить их (скрытые слои отбрасываются)."},
    {"Clear the active layer: a layer becomes transparent, Base white. Undoable.",
     "Очистить активный слой: обычный слой становится прозрачным, Base - белым. Действие можно отменить."},
    {"Fill the active layer with the current colour (respects the mask, like Color > Fill).",
     "Залить активный слой текущим цветом (с учетом маски, аналогично Цвет > Залить)."},
    // --- PanelParts.cpp (tools/i18n/coverage.py) ---
    {"Draw the other Parts solid again", "Снова отображать другие Части непрозрачными"},
    {"See through the other Parts to the active one", "Просвечивать другие Части для видимости активной"},
    // --- PanelPbr.cpp (tools/i18n/coverage.py) ---
    {"Write the texture's channels as image files for an engine or DCC, with the export preset chosen beside the "
     "button (Unreal, Unity URP / HDRP, glTF, Godot, Blender, USD).",
     "Экспортировать каналы текстуры в виде файлов изображений для игрового движка или DCC с "
     "выбранным рядом пресетом экспорта (Unreal, Unity URP / HDRP, glTF, Godot, Blender, USD)."},
    {"Show one channel on its own on the model: roughness, metallic, height, AO and opacity in grey, the normal as "
     "its colours (with the height's normal in it), emission in colour. Painting updates it live.",
     "Отобразить на модели только один канал: шероховатость, металличность, высоту, AO и "
     "непрозрачность в градациях серого; нормаль - в цвете (включая нормаль высоты); излучение - в "
     "цвете. При рисовании обновляется в реальном времени."},
    {"Which files Export Maps writes and how channels are packed. Your own presets are JSON files (export_maps "
     "preset=path/to/preset.json; see the guide's Export presets page).",
     "Выбор файлов для функции «Экспорт карт» и упаковка каналов. Пользовательские пресеты "
     "представляют собой файлы JSON (export_maps preset=path/to/preset.json; см. страницу «Пресеты "
     "экспорта» в руководстве)."},
    {"Set the brush's colour, roughness and metallic at once, and make it paint those channels.",
     "Задать одновременно цвет, шероховатость и металличность кисти и включить рисование по этим каналам."},
    {"Which way painted normals lean (x, y); 0, 0 paints a flat normal.",
     "Направление наклона нарисованных нормалей (x, y); 0, 0 рисует плоскую нормаль."},
    {"Whether this layer affects the channel. Right-click for the channel's blend mode (Normal Combine lays normal "
     "detail onto the normals below) and opacity.",
     "Влияет ли этот слой на канал. Щелчок правой кнопкой мыши открывает режим наложения канала "
     "(Normal Combine накладывает детали нормалей на нижележащие) и непрозрачность."},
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
    // --- PanelPerformanceProfile.cpp (tools/i18n/coverage.py) ---
    {"Measure this computer again (about 2 seconds): the GPU's triangle throughput and upload speed, brush speed and "
     "memory bandwidth, then pick the performance profile. Your overrides are kept.",
     "Повторно оценить производительность компьютера (около 2 секунд): пропускную способность "
     "видеокарты по треугольникам и скорость загрузки, скорость кистей и пропускную способность "
     "памяти, затем выбрать профиль производительности. Пользовательские настройки сохраняются."},
    {"Hold the view at the target frame rate (60 fps, or 120 on a 120 Hz display) by drawing big scenes' lighter "
     "motion proxy sooner or later while the view moves. Only what you see changes, never the model.",
     "Поддерживать целевую частоту кадров (60 кадр/с или 120 кадр/с на дисплее 120 Гц) путем "
     "своевременного переключения больших сцен на упрощенный прокси движения при перемещении камеры. "
     "Меняется только отображение, сама модель остается неизменной."},
    {"SculptForge measures this computer on first launch (and when the graphics card, its driver or the version "
     "changes) and picks settings to match: how many triangles the view draws per frame, when big scenes switch to "
     "their lighter motion proxy, GPU memory and upload budgets, texture and subdivision limits, threads. Nothing is "
     "sent anywhere.",
     "SculptForge оценивает производительность компьютера при первом запуске (а также при смене "
     "видеокарты, драйвера или версии) и подбирает соответствующие параметры: количество "
     "треугольников, отрисовываемых за кадр, порог переключения больших сцен на упрощенный прокси "
     "движения, бюджеты видеопамяти и передачи данных, лимиты текстур и уровней подразделения, "
     "потоки. Никакие данные никуда не отправляются."},
    // --- PanelPhone.cpp (tools/i18n/coverage.py) ---
    {"Use your phone as SculptForge's camera: scan the QR code to send scans, photos and splat files, see the sculpt "
     "on your desk in AR, and drive a face with your own. No app to install; phone and computer on the same Wi-Fi.",
     "Использовать телефон как камеру SculptForge: отсканируйте QR-код для отправки сканов, "
     "фотографий и файлов Splat, просматривайте скульпт на столе в AR и управляйте лицом модели своей "
     "мимикой. Установка приложений не требуется; телефон и компьютер должны быть в одной сети Wi-Fi."},
    {"Record the live face feed into a take (Captures/<time>-face/take.jsonl, one frame of ARKit weights per line) "
     "for playback and export. Again: stop.",
     "Записать видеопоток лица в дубль (Captures/<time>-face/take.jsonl, по одному кадру весов ARKit "
     "на строку) для воспроизведения и экспорта. Повторное нажатие: остановить."},
    {"Point your phone's camera at it and tap the link: the capture page opens, paired with this window. A new code "
     "is made every time the window opens.",
     "Наведите камеру телефона и перейдите по ссылке: откроется страница захвата, связанная с этим "
     "окном. Новый код создается при каждом открытии окна."},
    {"For a phone that can't scan: open the address in its browser and type these 6 digits. After 5 wrong tries the "
     "code changes.",
     "Если телефон не может сканировать: откройте адрес в браузере телефона и введите эти 6 цифр. "
     "После 5 неверных попыток код изменится."},
    {"This computer has several network addresses. If the phone can't open the page, pick the one on the Wi-Fi the "
     "phone uses (often 192.168.x.x).",
     "Этот компьютер имеет несколько сетевых адресов. Если телефон не может открыть страницу, "
     "выберите адрес в сети Wi-Fi, к которой подключен телефон (часто 192.168.x.x)."},
    {"A photo sent from the phone starts Image to 3D straight away with the service chosen there (free Hugging Face "
     "by default). Off: it opens in Image to 3D and waits for Generate.",
     "Отправленное с телефона фото сразу запускает «Изображение в 3D» с выбранным там сервисом (по "
     "умолчанию бесплатный Hugging Face). Если выключено: фото открывается в «Изображение в 3D» и "
     "ожидает нажатия «Сгенерировать»."},
    {"While the phone shows the model, sculpting re-exports it (at most every few seconds); the phone offers the new "
     "version.",
     "Пока телефон отображает модель, лепка повторно экспортирует ее (не чаще одного раза в несколько "
     "секунд); телефон предлагает загрузить новую версию."},
    {"Swap the left and right expressions (and the head's turn), if the character winks with the wrong eye.",
     "Поменять местами левую и правую мимику (и поворот головы), если персонаж подмигивает не тем глазом."},
    // --- PanelProject.cpp (tools/i18n/coverage.py) ---
    {"Featured creator", "Избранный автор"},
    {"Hide this video.", "Скрыть это видео."},
    {"Opens the video in your browser.", "Открывает видео в браузере."},
    {"Watch", "Смотреть"},
    {"by", "от"},
    {"Once a day at startup, download a small file from the SculptForge website that names the newest version, and "
     "show a banner when there is a newer one. The welcome window's Featured creator card comes with it (off with this switch). "
     "Nothing about you or your computer is sent.",
     "Раз в день при запуске скачивать небольшой файл с сайта SculptForge с информацией о новейшей "
     "версии и показывать баннер при наличии обновления. Вместе с ним загружается карточка «Избранный "
     "автор» в окне приветствия (отключается этим переключателем). Никакие сведения о вас или "
     "компьютере не отправляются."},
        {"Once a day it fetches a small file from sculptforge.app that names the newest version. Nothing about you or your device is sent. Also in Preferences > Updates.",
     "Раз в день загружает небольшой файл с sculptforge.app со сведениями о новейшей версии. Никакие "
     "данные о вас или вашем устройстве не отправляются. Также доступно в Настройки > Обновления."},
{"Update channel", "Канал обновлений"},
    {"Stable", "Стабильный"},
    {"Preview (early builds)",
     "Предварительный (ранние сборки)"},
    {"Members get early builds here when there are any. Right now this channel gets the same releases as Stable.",
     "Здесь участники получают ранние сборки при их наличии. В настоящий момент в этот канал "
     "поступают те же релизы, что и в Стабильный."},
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
    // --- PanelSculptable.cpp (tools/i18n/coverage.py) ---
    {"Turn the capture into a clean, sculptable Part with its colours, in one go: a watertight surface (floaters "
     "dropped, holes filled), quad topology at the chosen polygon budget with edge loops round the eyes and mouth "
     "when it is a face, and vertex paint or a texture. The splats stay (hidden). Runs in the background; Cancel "
     "stops it.",
     "Преобразовать захват в чистую, готовую для лепки Часть с цветами за один шаг: герметичная "
     "поверхность (изолированные фрагменты удалены, отверстия закрыты), четырехугольная топология с "
     "выбранным числом полигонов с петлями ребер вокруг глаз и рта для лица, а также покраска вершин "
     "или текстура. Splats сохраняются (скрытыми). Выполняется в фоновом режиме; кнопка «Отмена» "
     "прерывает процесс."},
    {"Quad Remesh the scan along the face guides you checked, then colour it: the sculptable Part appears next to the "
     "scan (which is hidden).",
     "Выполнить Quad Remesh скана вдоль проверенных направляющих лица, затем раскрасить: готовая для "
     "лепки Часть появится рядом со сканом (который будет скрыт)."},
    {"Place the face landmarks yourself, one click each: the eye corners, the nose tip, the mouth corners and the "
     "chin (the panel says which is next). For faces the automatic search misses.",
     "Расставьте ориентиры лица вручную по одному щелчку: углы глаз, кончик носа, углы рта и "
     "подбородок (панель подсказывает следующий шаг). Для лиц, которые не удалось распознать "
     "автоматически."},
    {"Only the splats inside the box count: drag the box's face handles in the viewport to cut away the ground, the "
     "background or a stand.",
     "Учитываются только Splats внутри параллелепипеда: перетаскивайте маркеры граней параллелепипеда "
     "в области просмотра, чтобы отсечь землю, фон или подставку."},
    {"Working in the background; the new Part appears when it's done.",
     "Обработка в фоновом режиме; новая Часть появится по завершении."},
    {"Stop Make sculptable; nothing changes.", "Остановить подготовку к лепке; состояние не изменится."},
    {"Leave the review without remeshing (the scan Part stays as it is).",
     "Выйти из режима проверки без выполнения ремеша (Часть скана останется без изменений)."},
    {"Look for the face again from the current view (turn the view to face it first).",
     "Повторить поиск лица из текущего ракурса (сначала поверните вид лицом к модели)."},
    {"How finely the surface follows the capture: voxels across the subject. Higher keeps thinner parts and more "
     "detail but takes longer (about 5 s at 384 for a million splats).",
     "Степень соответствия поверхности захвату: количество вокселей по ширине объекта. Более высокое "
     "значение сохраняет тонкие детали, но требует больше времени (около 5 с при значении 384 для "
     "миллиона Splats)."},
    {"When the capture is a head, find the eyes, nose, mouth and chin as seen from the current view and give Quad "
     "Remesh edge loops round the eyes and mouth and along the nasolabial folds, mirrored across the face (animation "
     "topology). Turn the view to face it first.",
     "Если захвачена голова, найти глаза, нос, рот и подбородок из текущего ракурса и задать для Quad "
     "Remesh петли ребер вокруг глаз, рта и вдоль носогубных складок с зеркальным отражением "
     "(топология для анимации). Сначала поверните вид лицом к модели."},
    {"Stop after the scan to check the face landmarks and the loops: drag a dot to move it, or place them by hand, "
     "then Finish.",
     "Остановиться после сканирования для проверки ориентиров лица и петель: перетащите точку для "
     "перемещения или расставьте вручную, затем нажмите «Готово»."},
    {"The capture's colours go into the vertices (vertex paint): more polygons, more colour detail.",
     "Цвета захвата переносятся в вершины (покраска вершин): больше полигонов - выше детализация цвета."},
    {"Auto UV the result and bake the capture's colours into a 2K texture (sharp colour on a light mesh, for games "
     "and exports).",
     "Автоматически создать UV для результата и запечь цвета захвата в текстуру 2K (четкие цвета на "
     "легкой сетке, для игр и экспорта)."},
    {"Keep the dense voxel surface as a hidden \"<name> Scan\" Part, to Project Detail more detail from later.",
     "Сохранить плотную воксельную поверхность как скрытую Часть «<name> Scan», чтобы позже перенести "
     "с нее детали через Project Detail."},
    {"Splats fainter than this are ignored (haze and floaters are usually faint).",
     "Элементы Splats с меньшей яркостью игнорируются (дымка и изолированные точки обычно тусклые)."},
    {"Seal gaps up to this many voxels between splats.", "Заделывать зазоры между Splats размером до указанного числа вокселей."},
    {"Fill big holes such as the open bottom of a subject standing on a table (space boxed in on five sides counts as "
     "inside). Turn off for open cavities like a cup.",
     "Заполнять крупные отверстия, такие как открытый низ объекта, стоящего на столе (пространство, "
     "ограниченное с пяти сторон, считается внутренним). Отключите для открытых полостей вроде чашки."},
    {"Keep every solid piece instead of only the largest (floaters come back too).",
     "Сохранять все цельные фрагменты вместо только самого крупного (изолированные фрагменты также "
     "сохраняются)."},
    // --- PanelSelectionSets.cpp (tools/i18n/coverage.py) ---
    {"Set name", "Имя набора"},
    {"Name of the set Store makes; storing again with the same name replaces it.",
     "Имя набора, создаваемого функцией «Сохранить»; повторное сохранение с тем же именем заменяет его."},
    {"Store", "Сохранить в набор"},
    {"Store the checked channels of this Part as a named set (one undo step). Sets restore at any subdivision level "
     "and are saved in the project.",
     "Сохранить отмеченные каналы этой Части в виде именованного набора (один шаг отмены). Наборы "
     "восстанавливаются на любом уровне подразделения и сохраняются в проекте."},
    {"From Visible", "Из видимого"},
    {"Quick set: store the faces shown right now (Visible, Visible 2, ...).",
     "Быстрый набор: сохранить грани, отображаемые в данный момент (Visible, Visible 2, ...)."},
    {"Restore mode", "Режим восстановления"},
    {"How Restore meets the current mask and visibility: Replace them, or Union, Intersect or Subtract the set's. "
     "Combine uses the same mode (not Replace) to make a new set from two.",
     "Взаимодействие функции «Восстановить» с текущей маской и видимостью: «Заменить» либо операции "
     "набора «Объединить», «Пересечь» или «Вычесть». «Объединить» использует тот же режим (кроме "
     "«Заменить») для создания нового набора из двух."},
    {"No sets yet: Store saves one.", "Наборы пока отсутствуют: кнопка «Сохранить в набор» создает набор."},
    {"Put the selected set's channels back (not its shape: Morph to Set does that), carried to the current "
     "subdivision level. One undo step.",
     "Восстановить каналы выбранного набора (кроме формы: для этого используется «Морфинг в набор») с "
     "переносом на текущий уровень подразделения. Один шаг отмены."},
    {"Delete the selected set (undo brings it back).", "Удалить выбранный набор (отмена возвращает его)."},
    {"Combine", "Объединить"},
    {"Make a new set from the selected one and this one by their mask and visibility, with the mode above (Union, "
     "Intersect or Subtract).",
     "Создать новый набор из выбранного и этого по их маске и видимости в указанном выше режиме "
     "(«Объединение», «Пересечение» или «Вычитание»)."},
    {"Clear Morph Target", "Очистить Morph Target"},
    {"Morph Target", "Morph Target"},
    {"Make this set's shape the Morph brush's target and pick the Morph brush: strokes pull the surface back toward "
     "the stored shape (Alt pushes away), at any subdivision level.",
     "Сделать форму этого набора целью кисти Morph и выбрать кисть Morph: мазки притягивают "
     "поверхность обратно к сохраненной форме (Alt отталкивает) на любом уровне подразделения."},
    {"Morph to Set", "Морфинг к набору"},
    {"Move the whole surface toward the set's shape by the amount below, within the mask. One undo step.",
     "Переместить всю поверхность к форме набора на указанную ниже величину в пределах маски. Один "
     "шаг отмены."},
    {"Amount %.2f", "Величина %.2f"},
    {"Store with Shape checked to morph toward a set.", "Сохраните с включенным «Shape», чтобы выполнять морфинг к набору."},
    // --- PanelSplatTrain.cpp (tools/i18n/coverage.py) ---
    {"Train a Gaussian splat from a video of an object (walk slowly all the way around it). The sharpest frame of "
     "each moment is used. The splat shows in the viewport after a few hundred steps and sharpens live.",
     "Обучить Gaussian splat по видео объекта (медленно обойдите его вокруг). Используется самый "
     "четкий кадр каждого момента. Splat появляется в окне просмотра через несколько сотен шагов и "
     "повышает четкость в реальном времени."},
    {"Train a Gaussian splat from a folder: photos taken all around an object, a phone-link capture, or a COLMAP / "
     "nerfstudio dataset (which already has camera positions).",
     "Обучить Gaussian splat из папки: фотографии со всех сторон объекта, захват через связь с "
     "телефоном или набор данных COLMAP / nerfstudio (в котором уже есть положения камер)."},
    {"Stop training now and keep what it has learned (the newest checkpoint) as the result.",
     "Остановить обучение сейчас и сохранить результат (последнюю контрольную точку)."},
    {"Stop training. Nothing is saved; the last preview stays in the viewport until you Clear the splats.",
     "Остановить обучение. Ничего не сохраняется; последний предпросмотр остается в окне просмотра, "
     "пока вы не очистите Splats."},
    {"Use a Brush trainer you already have (brush_app): for example one you built yourself with cargo on Linux ARM, "
     "where there is no ready-made download.",
     "Использовать уже имеющийся обучающий модуль Brush (brush_app): например, собранный "
     "самостоятельно с помощью cargo на Linux ARM, где нет готовой загрузки."},
    {"Use a COLMAP program you already have (it finds where each photo was taken).",
     "Использовать уже имеющуюся программу COLMAP (она определяет, где была сделана каждая фотография)."},
    {"Download it once from its GitHub release; nothing else is sent.",
     "Загрузить один раз из релиза на GitHub; ничего другого не отправляется."},
    // --- PanelSupportCard.cpp (tools/i18n/coverage.py) ---
    {"I'm already a member", "Я уже участник"},
    {"Signs in with GitHub, as member builds do (Preferences > Updates): no more membership cards, and the member "
     "builds are on.",
     "Вход через GitHub, как и в сборках для участников (Настройки > Updates): карточки участников "
     "больше не нужны, а сборки для участников включены."},
    {"Member Requests: one a month, built first, credited to you",
     "Запросы участников: один в месяц, реализуется первым, с указанием вашего авторства"},
    {"The monthly feature vote: pick what we build next",
     "Ежемесячное голосование за функции: выбирайте, что мы реализуем следующим"},
    {"The members' channel on Discord",
     "Канал для участников в Discord"},
    {"Your name in the credits, in the app and on the website",
     "Ваше имя в титрах, в приложении и на сайте"},
    {"Members' requests are built first.",
     "Запросы участников реализуются в первую очередь."},
    {"$48 a year or $5 a month: the feature vote, Member Requests built first, and your name in the credits. Nothing in the desktop app is ever paywalled.",
     "$48 в год или $5 в месяц: голосование за функции, реализация запросов участников в первую "
     "очередь и ваше имя в титрах. В настольном приложении никогда нет платного контента."},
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
    // --- PanelTimeline.cpp (tools/i18n/coverage.py) ---
    {"Show or hide the history strip along the top or bottom of the canvas (Preferences > Interface > Timeline "
     "position): every stroke and operation as a tick. Drag to see the model at any point, click to go there; "
     "sculpting from an earlier point keeps the old continuation as a branch. Right-click a stroke to change its "
     "strength.",
     "Показать или скрыть ленту истории вдоль верха или низа холста (Настройки > Интерфейс > "
     "Положение шкалы времени): каждый мазок и операция в виде засечки. Перетащите, чтобы увидеть "
     "модель в любой точке, нажмите, чтобы перейти туда; скульптинг с более ранней точки сохраняет "
     "старое продолжение как ветку. Нажмите правой кнопкой мыши по мазку, чтобы изменить его силу."},
    {"Timeline position: the Sculpt Timeline strip runs along the top of the viewport, below the top shelf and away "
     "from the brushes on the bottom shelf (the default). Saved automatically.",
     "Положение шкалы времени: лента Sculpt Timeline идет вдоль верха окна просмотра, под верхней "
     "полкой и вдали от кистей на нижней полке (по умолчанию). Сохраняется автоматически."},
    {"Timeline position: the Sculpt Timeline strip runs along the bottom of the viewport, above the brush shelf. "
     "Saved automatically.",
     "Положение шкалы времени: лента Sculpt Timeline идет вдоль низа окна просмотра, над полкой "
     "кистей. Сохраняется автоматически."},
    {"Render the history of the active Part as a turntable timelapse video (1080p or 4K MP4, no captions).",
     "Рендерить историю активной Части как видео таймлапса с вращением (1080p или 4K MP4, без титров)."},
    {"Measure how responsive sculpting is on this computer: the standard scene (a 15 or 33 million triangle head; "
     "Clay small, medium and large, Move, Smooth and a 240 px brush) through the same code a pen uses, with a live "
     "display of frame times and how far the stroke trails the pointer. Writes a video and a JSON result you can "
     "share. Replaces the scene.",
     "Измерить отзывчивость скульптинга на этом компьютере: стандартная сцена (голова на 15 или 33 "
     "миллиона треугольников; Clay малый, средний и большой, Move, Smooth и кисть 240 px) через тот "
     "же код, который использует перо, с отображением времени кадров в реальном времени и отставания "
     "мазка от указателя. Записывает видео и результат JSON, которыми можно поделиться. Заменяет "
     "сцену."},
    {"Open the history strip.", "Открыть ленту истории."},
    {"Also save the history beside the project as <name>.sfhist (strokes, masks, vertex paint, visibility; a topology "
     "change cuts it). Opening the project brings it back.",
     "Также сохранять историю рядом с проектом как <name>.sfhist (мазки, маски, покраска вершин, "
     "видимость; изменение топологии обрезает ее). Открытие проекта восстанавливает ее."},
    {"Render this history as a turntable timelapse video.",
     "Рендерить эту историю как видео таймлапса с вращением."},
    {"Fold the timeline into a tab.", "Свернуть шкалу времени во вкладку."},
    {"How strongly this stroke shows: 1 = as sculpted, 0 = gone, 2 = twice as strong. Later strokes are not redone: "
     "where they overlap this one they keep their own displacement on top.",
     "Насколько сильно проявляется этот мазок: 1 = как создан, 0 = удален, 2 = вдвое сильнее. "
     "Последующие мазки не переделываются: там, где они перекрывают этот, они сохраняют собственное "
     "смещение поверх него."},
    // --- PanelUpdate.cpp (tools/i18n/coverage.py) ---
    {"SculptForge %s (%.0f MB) is downloaded from github.com/islandmed/SculptForge releases and checked.",
     "SculptForge %s (%.0f MB) загружен из релизов github.com/islandmed/SculptForge и проверен."},
    {"Restart now replaces %s after its code signature is checked too.",
     "Перезапуск сейчас заменит %s после того, как его цифровая подпись кода также будет проверена."},
    {"Download the new version from SculptForge's GitHub releases over a checked connection. SculptForge checks the download arrived intact (its checksum must match the release's checksum list) and that the app inside passes macOS's code signature check and comes from the same developer as this one. You confirm before anything is replaced; the current version is kept until the new one has started.",
     "Загрузить новую версию из релизов SculptForge на GitHub по защищенному соединению. SculptForge "
     "проверяет целостность загрузки (ее контрольная сумма должна совпадать со списком контрольных "
     "сумм релиза) и то, что приложение внутри проходит проверку подписи кода macOS и создано тем же "
     "разработчиком. Вы подтверждаете замену перед ее выполнением; текущая версия сохраняется до "
     "запуска новой."},
    {"Download the new version from SculptForge's GitHub releases over a checked connection. SculptForge checks the download arrived intact (its checksum must match the release's checksum list) and that the app inside passes macOS's code signature check. You confirm before anything is replaced; the current version is kept until the new one has started.",
     "Загрузить новую версию из релизов SculptForge на GitHub по защищенному соединению. SculptForge "
     "проверяет целостность загрузки (ее контрольная сумма должна совпадать со списком контрольных "
     "сумм релиза) и то, что приложение внутри проходит проверку подписи кода macOS. Вы подтверждаете "
     "замену перед ее выполнением; текущая версия сохраняется до запуска новой."},
    {"Download the new version from SculptForge's GitHub releases, check the download arrived intact, and install it. The current version is kept until the new one has started.",
     "Загрузить новую версию из релизов SculptForge на GitHub, проверить целостность загрузки и "
     "установить ее. Текущая версия сохраняется до запуска новой."},
    {"Downloading the update...", "Загрузка обновления..."},
    {"It installs when you quit.", "Оно установится при выходе."},
    {"Restart now", "Перезапустить сейчас"},
    {"Install it when you quit SculptForge; the next start is the new version.",
     "Установить при выходе из SculptForge; при следующем запуске откроется новая версия."},
    {"Update banner", "Баннер обновления"},
    {"Starting SculptForge %s...", "Запуск SculptForge %s..."},
    {"The update didn't work: %s.", "Обновление не удалось: %s."},
    {"Nothing was changed. Download it from the website instead, or try again.",
     "Ничего не изменилось. Загрузите его с сайта или повторите попытку."},
    {"Update with your package manager (%s)", "Обновить через менеджер пакетов (%s)"},
    {"Copy", "Копировать"},
    {"Download the new package from the website and open it.",
     "Загрузите новый пакет с сайта и откройте его."},
    {"Try again", "Повторить попытку"},
    {"Switched off by the Space's owner, use Image to 3D", "Отключено владельцем Space, используйте Image to 3D"},
    {"Update", "Обновить"},
    {"Asking GitHub...", "Запрос к GitHub..."},
    {"On GitHub, enter this code:", "На GitHub введите этот код:"},
    {"Open github.com/login/device", "Открыть github.com/login/device"},
    {"Open the invitations page", "Открыть страницу приглашений"},
    {"Waiting for GitHub...", "Ожидание GitHub..."},
    {"Member builds", "Сборки для участников"},
    {"Member and Studio members get each release early. Sign in with the GitHub account that has the invitation to "
     "the member repository: SculptForge then also offers the member builds, checked with the same signature as "
     "every release. The sign-in can only read that repository's releases; it is kept in your system's keychain and "
     "Sign out removes it.",
     "Участники Member и Studio получают каждый релиз раньше. Войдите с учетной записью GitHub, у "
     "которой есть приглашение в репозиторий участников: тогда SculptForge также предложит сборки для "
     "участников, проверенные той же подписью, что и каждый релиз. Вход позволяет читать только "
     "релизы этого репозитория; данные хранятся в связке ключей вашей системы, а «Sign out» удаляет "
     "их."},
    {"Signed in with GitHub: member builds on.", "Выполнен вход через GitHub: сборки для участников включены."},
    {"Signed in as %s: member builds on.", "Выполнен вход как %s: сборки для участников включены."},
    {"Sign out", "Выйти"},
    {"Sign in with GitHub", "Войти через GitHub"},
    // --- PanelUvEditor.cpp (tools/i18n/coverage.py) ---
    {"UV Editor", "Редактор UV"},
    {"Open the UV Editor: the Part's UV layout in 2D over the UDIM tiles. Select vertices, edges, faces or islands "
     "(here or on the model), move, rotate and scale them, mark seams, unwrap, pack, set texel density and lay "
     "islands into trim sheet strips. Stretch and texel density show live on the model while you edit.",
     "Открыть редактор UV: 2D-развертка Части поверх плиток UDIM. Выбирайте вершины, ребра, грани или "
     "островки (здесь или на модели), перемещайте, вращайте и масштабируйте их, помечайте швы, "
     "разворачивайте, упаковывайте, задавайте плотность текселей и размещайте островки на полосах "
     "trim sheet. Растяжение и плотность текселей отображаются на модели в реальном времени при "
     "редактировании."},
    {"Select UV vertices, edges, faces or whole islands (1-4 while the pointer is over the UV view). The selection "
     "converts when you switch.",
     "Выбрать UV-вершины, ребра, грани или целые островки (1-4 при наведении указателя на вид UV). "
     "Выделение преобразуется при переключении."},
    {"Unwrap", "Развернуть"},
    {"Unwrap with the chosen method: the selected faces (fitted where they were), or the whole Part (packed). Least "
     "Stretch keeps angles and lengths along the marked seams; Conformal keeps angles; By Face Groups cuts along the "
     "face group borders too; Planar projects each piece; Unfold flattens the current islands again in place, "
     "keeping pins; Auto Seams finds its own. Closed pieces get cut automatically. Runs in the background (Cancel "
     "under the view stops it).",
     "Развернуть выбранным методом: выделенные грани (вписанные на своих местах) или всю Часть (с "
     "упаковкой). Least Stretch сохраняет углы и длины вдоль отмеченных швов; Conformal сохраняет "
     "углы; By Face Groups также разрезает по границам групп граней; Planar проецирует каждый "
     "фрагмент плоско; Unfold снова выравнивает текущие островки на месте с сохранением булавок; Auto "
     "Seams находит собственные швы. Замкнутые фрагменты разрезаются автоматически. Выполняется в "
     "фоне (кнопка «Отмена» под видом останавливает процесс)."},
    {"Pack", "Упаковать"},
    {"Pack the selected islands (or all) as large as they fit into the 0-1 tile, or across the Columns x Rows grid of "
     "UDIM tiles: turned to their smallest box, scaled to one texel density, with the margin between them. "
     "Runs in the background (Cancel under the view stops it).",
     "Упаковать выбранные островки (или все) максимально крупно в плитку 0-1 или по сетке плиток UDIM "
     "Columns x Rows: повернутыми до минимального габаритного прямоугольника, приведенными к единой "
     "плотности текселей и с отступом между ними. Выполняется в фоне (кнопка «Отмена» под видом "
     "останавливает процесс)."},
    {"Packing...", "Упаковка..."},
    {"Packing: %d%%", "Упаковка: %d%%"},
    {"Unwrapping...", "Развертка..."},
    {"Unwrapping: %d%%", "Развертка: %d%%"},
    {"Stop the Unwrap or Pack that is running; the UVs stay as they are.", "Остановить выполняющуюся операцию Unwrap или Pack; UV останутся без изменений."},
    {"Mark Seam", "Пометить шов"},
    {"Mark the selected edges (or the border of the selected faces) as seams: Unwrap cuts there.",
     "Пометить выбранные ребра (или границу выбранных граней) как швы: Unwrap разрежет там."},
    {"Clear Seam", "Снять шов"},
    {"Clear the seams on the selected edges (or the border of the selected faces).",
     "Снять швы с выбранных ребер (или границы выбранных граней)."},
    {"Mark every face group border as a seam.", "Пометить каждую границу группы граней как шов."},
    {"Island Borders", "Границы островков"},
    {"Mark every current UV island border as a seam (keeps an imported layout's cuts for Unwrap).",
     "Пометить каждую текущую границу UV-островка как шов (сохраняет разрезы импортированной "
     "развертки для Unwrap)."},
    {"Sharp Edges", "Острые ребра"},
    {"Mark every edge sharper than the angle as a seam (hard-surface models).",
     "Пометить каждое ребро острее заданного угла как шов (для твердотельных моделей)."},
    {"Clear All", "Очистить все"},
    {"Clear every marked seam.", "Очистить все отмеченные швы."},
    {"Seam Tool", "Инструмент швов"},
    {"Draw seams on the model: drag along the edges you want cut (each stretch follows the shortest edge path); "
     "Alt+drag clears them. Seams show in red on the model while the UV Editor is open.",
     "Рисование швов на модели: ведите вдоль ребер, которые нужно разрезать (каждый отрезок следует "
     "кратчайшему пути по ребрам); Alt+перетаскивание удаляет их. Швы отображаются красным цветом на "
     "модели, пока открыт UV Editor."},
    {"Select in 3D", "Выбрать в 3D"},
    {"Select on the model: click or drag over it to select faces, islands, vertices or edges (the UV Editor's mode); "
     "Alt removes. The selection shows in both views.",
     "Выделение на модели: нажмите или проведите по ней, чтобы выбрать грани, островки, вершины или "
     "ребра (режим UV Editor); Alt снимает выделение. Выделение отображается в обоих окнах."},
    {"Pin", "Закрепить"},
    {"Pin the selected UVs: Unfold and Unwrap keep them where they are (P over the UV view).",
     "Закрепить выбранные UV: Unfold и Unwrap сохранят их положение (P над видом UV)."},
    {"Unpin", "Открепить"},
    {"Unpin the selected UVs (Alt+P over the UV view).", "Открепить выбранные UV (Alt+P над видом UV)."},
    {"Weld", "Сшить"},
    {"Weld the selected vertices: where they meet across a seam they become one UV each (the seam goes). W over the "
     "UV view.",
     "Сшить выбранные вершины: в местах их стыка вдоль шва они объединяются в одну UV-вершину (шов "
     "удаляется). W над видом UV."},
    {"Split", "Разделить"},
    {"Split the selection off: the selected edges, or the border of the selected faces, become seams so the faces "
     "move on their own (Y over the UV view).",
     "Отделить выделение: выбранные ребра или граница выбранных граней становятся швами, чтобы грани "
     "перемещались независимо (Y над видом UV)."},
    {"Straighten", "Выпрямить"},
    {"Line the selected vertices up on one horizontal or vertical line (an edge loop, a border).",
     "Выровнять выбранные вершины по одной горизонтальной или вертикальной линии (петля ребер, граница)."},
    {"Flip U", "Отразить по U"},
    {"Mirror the selected islands (or all) left to right.",
     "Отразить выбранные островки (или все) слева направо."},
    {"Flip V", "Отразить по V"},
    {"Mirror the selected islands (or all) top to bottom.",
     "Отразить выбранные островки (или все) сверху вниз."},
    {"Rotate 90", "Повернуть на 90"},
    {"Turn the selection (or everything) a quarter turn counter-clockwise.",
     "Повернуть выделенное (или все) на четверть оборота против часовой стрелки."},
    {"Set", "Задать"},
    {"Scale the selected islands (or all) to the target texel density.",
     "Масштабировать выбранные островки (или все) до целевой плотности текселей."},
    {"Match", "Сопоставить"},
    {"Give the selected islands (or all) one texel density: their mean, so their sizes match on the surface.",
     "Привести выбранные островки (или все) к единой плотности текселей: к их среднему значению, "
     "чтобы их размеры на поверхности совпадали."},
    {"Pick", "Взять"},
    {"Take the target texel density from the selected islands (or the whole Part).",
     "Взять целевую плотность текселей с выбранных островков (или со всей Части)."},
    {"Pack at Density", "Упаковать с плотностью"},
    {"Pack at exactly the target texel density, using as many UDIM tiles as it takes (1001, 1002, ..., Columns wide, "
     "then the next row up): every island keeps the same texels per unit across the tiles.",
     "Упаковать точно с целевой плотностью текселей, используя столько плиток UDIM, сколько "
     "потребуется (1001, 1002, ..., шириной в Columns, затем следующий ряд выше): каждый островок "
     "сохраняет одинаковое число текселей на единицу по всем плиткам."},
    {"Assign to Strip", "Назначить полосе"},
    {"Lay the selected islands into the chosen trim sheet strip: turned lengthwise, scaled to the strip's height and "
     "lined up along u. The texture stays put, so the islands pick up the strip's look.",
     "Разместить выбранные островки на выбранной полосе trim sheet: повернутыми вдоль, "
     "масштабированными по высоте полосы и выровненными вдоль u. Текстура остается на месте, поэтому "
     "островки перенимают вид полосы."},
    {"Fit the selection (or the whole layout) in the UV view (F over it).",
     "Вписать выделение (или всю развертку) в вид UV (F над ним)."},
    {"What the faces show, here and on the model: Islands (a colour each), Stretch (green: true to the surface; "
     "yellow to red: stretched or squashed; magenta: folded over), Density (texel density; blue: fewer texels than "
     "the mean, red: more) or Plain.",
     "Что отображают грани здесь и на модели: Островки (каждый своим цветом), Растяжение (зеленый: "
     "соответствует поверхности; от желтого к красному: растянуто или сжато; пурпурный: вывернуто), "
     "Плотность (плотность текселей; синий: меньше текселей, чем в среднем, красный: больше) или Без "
     "цвета."},
    {"Behind the layout: nothing, a checker, or the painted texture (tile 1001).",
     "Фон под разверткой: ничего, шахматная текстура или нарисованная текстура (плитка 1001)."},
    {"Colours on the model", "Цвета на модели"},
    {"Show the same colours on the model (islands, stretch, density and the selection), live while you edit.",
     "Показывать те же цвета на модели (островки, растяжение, плотность и выделение) в реальном "
     "времени при редактировании."},
    {"Checker", "Шахматная текстура"},
    {"Checker on the model", "Шахматная текстура на модели"},
    {"A checker on the model's UVs (tinted per UDIM tile): squares that stay square mean no stretch.",
     "Шахматная текстура на UV модели (с оттенком для каждой плитки UDIM): квадраты, остающиеся "
     "квадратными, означают отсутствие растяжения."},
    {"Click to select (Shift adds, Ctrl removes), drag a box; drag the box handles to move, scale (corners) or rotate "
     "(the knob). Keys over the view: 1-4 modes, A all, Alt+A none, Ctrl+I invert, G / R / S move, rotate, scale (X "
     "/ Y lock an axis, Ctrl snaps), F frame, P / Alt+P pin, W weld, Y split. Wheel zooms, right or middle drag pans.",
     "Нажмите для выбора (Shift добавляет, Ctrl убирает), перетащите рамку; перетаскивайте маркеры "
     "рамки для перемещения, масштабирования (углы) или вращения (ручка). Горячие клавиши над видом: "
     "режимы 1-4, A - все, Alt+A - снять, Ctrl+I - инвертировать, G / R / S - перемещение, вращение, "
     "масштабирование (X / Y фиксируют ось, Ctrl привязывает), F - центрировать, P / Alt+P - "
     "закрепить/открепить, W - сшить, Y - разделить. Колесо масштабирует, перетаскивание правой или "
     "средней кнопкой панорамирует."},
    {"Least Stretch: angles and lengths, along the marked seams (the default). Conformal (LSCM): angles only. By Face "
     "Groups: also cuts along the face group borders. Planar: each piece projected flat. Unfold Islands: the current "
     "islands flattened again where they are, keeping pins. Auto Seams: finds its own seams.",
     "Least Stretch: углы и длины вдоль отмеченных швов (по умолчанию). Conformal (LSCM): только "
     "углы. By Face Groups: также разрезает по границам групп граней. Planar: каждый фрагмент "
     "проецируется плоско. Unfold Islands: текущие островки повторно выравниваются на месте с "
     "сохранением булавок. Auto Seams: находит собственные швы."},
    {"Refine %.0f", "Уточнить %.0f"},
    {"Refine", "Уточнить"},
    {"Least-stretch steps after the conformal start: more keeps lengths better (0 = conformal).",
     "Шаги Least-stretch после конформного запуска: большее число лучше сохраняет длины (0 = conformal)."},
    {"%.0f deg", "%.0f deg"},
    {"Sharp angle", "Острый угол"},
    {"Sharp Edges marks the edges whose faces meet at more than this angle.",
     "«Острые ребра» помечает ребра, грани которых сходятся под углом больше этого значения."},
    {"Margin %.0f px", "Отступ %.0f px"},
    {"Margin", "Отступ"},
    {"Texels kept free between islands (half of it at the tile borders), at the texture's size.",
     "Тексели, остающиеся свободными между островками (половина этого значения у границ плитки), для "
     "размера текстуры."},
    {"Columns %.0f", "Столбцы %.0f"},
    {"Columns", "Столбцы"},
    {"UDIM tiles across (along u, 1001 onwards; ten make a full UDIM row). Packing fills Columns x Rows tiles and "
     "never goes wider, also when it packs at a fixed texel density.",
     "Плитки UDIM по горизонтали (вдоль u, начиная с 1001; десять составляют полный ряд UDIM). "
     "Упаковка заполняет плитки Columns x Rows и никогда не выходит за их пределы по ширине, в том "
     "числе при упаковке с фиксированной плотностью текселей."},
    {"UDIM rows up (along v: 1011 sits above 1001). 10 Columns x 2 Rows fills 1001-1020; more tiles, more texels per "
     "island.",
     "Ряды UDIM по вертикали (вдоль v: 1011 находится над 1001). 10 Columns x 2 Rows заполняют "
     "1001-1020; больше плиток - больше текселей на островок."},
    {"Turn islands to their smallest box and allow quarter turns, so more fit.",
     "Поворачивать островки до минимального габаритного прямоугольника и разрешать повороты на "
     "четверть оборота, чтобы поместилось больше."},
    {"Equal density", "Одинаковая плотность"},
    {"Scale the islands to one texel density before packing (off: they keep their sizes relative to each other).",
     "Масштабировать островки до единой плотности текселей перед упаковкой (откл.: сохраняют "
     "относительные размеры друг друга)."},
    {"The texture size densities and margins are measured at (the Part's texture's when it has one).",
     "Размер текстуры, по которому измеряются плотности и отступы (размер текстуры Части, если она есть)."},
    {"Target density", "Целевая плотность"},
    {"Texels per unit of surface length that Set and Pack at Density give the islands.",
     "Тексели на единицу длины поверхности, которые операции «Задать» и «Упаковать с плотностью» "
     "присваивают островкам."},
    {"Strips", "Полосы"},
    {"The sheet's horizontal strips: a count (4 equal strips), heights from the top (0.5,0.25,0.25), or v ranges "
     "(0-0.5;0.5-1). They show over tile 1001.",
     "Горизонтальные полосы листа: количество (4 равные полосы), высоты сверху (0.5,0.25,0.25) или "
     "диапазоны v (0-0.5;0.5-1). Отображаются поверх плитки 1001."},
    {"Fit width", "Подогнать по ширине"},
    {"Squeeze or stretch the row to fill u 0-1 exactly; off keeps the islands' proportions (trims repeat in u).",
     "Сжать или растянуть ряд, чтобы точно заполнить u 0-1; откл. сохраняет пропорции островков "
     "(trim-полосы повторяются по u)."},
    {"Checker %.0f per tile", "Шахматная текстура %.0f на плитку"},
    {"Paint stays on the model", "Краска остается на модели"},
    {"When the Part has a painted texture, every UV edit moves the paint with it (re-projected onto the new layout in "
     "the same undo step), so the model looks the same. Off: the texture stays put and the model shows the UVs' new "
     "place on it (what trim sheets want).",
     "Если у Части есть нарисованная текстура, каждое редактирование UV перемещает краску вместе с "
     "ней (перепроецируется на новую развертку в том же шаге отмены), поэтому модель выглядит "
     "неизменно. Откл.: текстура остается на месте, а модель показывает новое положение UV на ней "
     "(то, что требуется для trim sheet)."},
    // --- PanelVdm.cpp (tools/i18n/coverage.py) ---
    {"Load a vector displacement map for the VDM brush: a 32- or 16-bit OpenEXR from Blender's VDM Brush Baker (or "
     "any EXR whose RGB are X right, Y up, Z out of the surface, in brush radii) or a .sfvdm. It is kept in your "
     "brush library. You can also drop an .exr on the window.",
     "Загрузить карту векторного смещения для кисти VDM: 32- или 16-битный файл OpenEXR из VDM Brush "
     "Baker в Blender (или любой EXR, где RGB - это X вправо, Y вверх, Z от поверхности, в радиусах "
     "кисти) или .sfvdm. Она сохраняется в вашей библиотеке кистей. Вы также можете перетащить .exr в "
     "окно."},
    {"Add a flat VDM plane to sculpt a new brush on: seen from the top, its border masked so it stays put; the other "
     "Parts are hidden. Sculpt anything (overhangs welcome), then Create VDM.",
     "Добавить плоскую плоскость VDM для создания новой кисти: вид сверху, границы замаскированы, "
     "чтобы они оставались на месте; остальные Части скрыты. Скульптируйте что угодно (включая "
     "нависающие элементы), затем нажмите Create VDM."},
    {"Turn the sculpted VDM plane into a vector displacement brush: how far every point moved from the flat grid "
     "becomes the map, saved in your brush library and picked as the VDM brush's map Needs the VDM plane (its UVs "
     "record where each point started).",
     "Превратить вылепленную плоскость VDM в кисть векторного смещения: расстояние, на которое каждая "
     "точка сместилась относительно плоской сетки, становится картой, сохраняется в вашей библиотеке "
     "кистей и выбирается как карта кисти VDM. Требуется плоскость VDM (ее UV хранят начальное "
     "положение каждой точки)."},
    {"Save the VDM brush's map as a 32-bit float OpenEXR, for Blender: add it as the texture of a Draw brush with "
     "Area Plane mapping and Vector Displacement on (Help > User Guide > Sculpting > Vector displacement brushes).",
     "Сохранить карту кисти VDM как 32-битный float OpenEXR для Blender: добавьте ее как текстуру "
     "кисти Draw с отображением Area Plane и включенным Vector Displacement (Справка > Руководство "
     "пользователя > Скульптинг > Кисти векторного смещения)."},
    {"For maps that store the surface normal in G instead of B (Y-up apps). Blender's maps and ours need nothing; "
     "maps from other apps depend on how they were exported, so try this if a stamp comes out lying on its side.",
     "Для карт, сохраняющих нормаль поверхности в канале G вместо B (приложения с осью Y вверх). "
     "Картам Blender и нашим ничего не требуется; карты из других приложений зависят от способа "
     "экспорта, поэтому попробуйте этот параметр, если оттиск ложится на бок."},
    {"Mirror the map's sideways (R) channel when loading: for a stamp that comes out mirrored.",
     "Отразить горизонтальный канал (R) карты при загрузке: если оттиск получается зеркальным."},
    {"Mirror the map's up (G) channel when loading: for a stamp that leans the wrong way.",
     "Отразить вертикальный канал (G) карты при загрузке: если оттиск наклонен не в ту сторону."},
    {"Negate the map's height (B) when loading: for a map that digs in where it should rise.",
     "Инвертировать высоту карты (B) при загрузке: если карта вдавливается там, где должна возвышаться."},
    {"Multiply a loaded map's vectors: for maps saved in other units than the brush radius (1 = as stored).",
     "Умножить векторы загруженной карты: для карт, сохраненных в единицах, отличных от радиуса кисти "
     "(1 = как сохранено)."},
    {"Quads per side of a new VDM plane. 256 is a good start; divide it (Ctrl+D) for finer detail.",
     "Квадратов на сторону новой плоскости VDM. 256 - хорошее начало; подразделите ее (Ctrl+D) для "
     "более мелких деталей."},
    {"What Create VDM calls the new map (a map of the same name is replaced).",
     "Имя, присваиваемое новой карте функцией Create VDM (карта с таким же именем заменяется)."},
    {"Pixels a side of the map Create VDM makes. 256 holds most shapes; 512 for fine detail (Blender suggests 512 or "
     "less).",
     "Пикселей на сторону карты, создаваемой Create VDM. 256 подходит для большинства форм; 512 - для "
     "мелких деталей (Blender рекомендует 512 или меньше)."},
    // --- PanelVertexPaint.cpp (tools/i18n/coverage.py) ---
    {"The view's flat background colour. Choosing one switches the background to Flat Colour. It is saved "
     "automatically for the next session; projects keep their own.",
     "Сплошной цвет фона вида. Выбор цвета переключает фон в режим Flat Colour. Сохраняется "
     "автоматически для следующего сеанса; проекты сохраняют собственный цвет."},
    {"The paint layer the Paint brush and fills write into. Add and arrange layers in Tool > Paint Layers.",
     "Слой краски, в который рисует кисть Paint и заливки. Добавляйте и упорядочивайте слои в "
     "Инструмент > Paint Layers."},
    {"Remove all vertex paint from the Part, paint layers included (undoable).",
     "Удалить всю покраску вершин с Части, включая слои краски (можно отменить)."},
    {"On a Part with no vertex paint, the colour above tints its Lit Sphere material, so you can try a skin, stone or "
     "metal tone without painting. Grey and black leave the material as it is. Vertex paint, once there, shows "
     "instead.",
     "Если у Части нет покраски вершин, указанный выше цвет тонирует ее материал Lit Sphere, позволяя "
     "примерить оттенок кожи, камня или металла без рисования. Серый и черный цвета оставляют "
     "материал без изменений. Созданная покраска вершин отображается вместо него."},
    {"Use a Lit Sphere image of your own: a lit sphere filling a square PNG, JPG or EXR. It joins the list and is "
     "kept in Documents/SculptForge/Lit Spheres; images you put in that folder show up when a material list opens. "
     "Right-click one of your Lit Spheres to remove it.",
     "Использовать собственное изображение Lit Sphere: освещенная сфера, заполняющая квадратный файл "
     "PNG, JPG или EXR. Оно добавляется в список и сохраняется в Documents/SculptForge/Lit Spheres; "
     "изображения, помещенные в эту папку, появляются при открытии списка материалов. Нажмите правой "
     "кнопкой мыши по вашей Lit Sphere, чтобы удалить ее."},
    {"Viewport Shading", "Затенение окна просмотра"},
    {"Environment", "Окружение"},
    {"The light around the model: Studio (generated), Photo Studio, Small Studio and Outdoor Sky. HDR files (.hdr, .exr) in the folders of SCULPTFORGE_HDRI_PATH are listed after them, then the files you added with Add HDRI... at the end of the list.",
     "Освещение вокруг модели: Studio (генерируемое), Photo Studio, Small Studio и Outdoor Sky. Файлы "
     "HDR (.hdr, .exr) в папках SCULPTFORGE_HDRI_PATH перечисляются после них, затем в конце списка "
     "идут файлы, добавленные через «Добавить HDRI...»."},
    {"Environment fixed to",
     "Привязка окружения к"},
    {"Fixed in the world",
     "Зафиксировано в мире"},
    {"Follows the view",
     "Следовать за видом"},
    {"Fixed in the world: the environment's highlights and background stay where they are while you orbit, so they move on screen. Follows the view: they stay still on screen while the model turns, as the Lit Sphere view does. The lights you add always follow the view. The Rotation slider works either way. Saved with the project.",
     "Зафиксировано в мире: блики и фон окружения остаются на месте при вращении камеры, перемещаясь "
     "на экране. Следовать за видом: они остаются неподвижными на экране при повороте модели, как в "
     "режиме Lit Sphere. Добавляемые источники света всегда следуют за видом. Ползунок Rotation "
     "работает в обоих режимах. Сохраняется с проектом."},
    {"This HDRI can't be used",
     "Этот файл HDRI невозможно использовать"},
    {"can't be used",
     "невозможно использовать"},
    {"Couldn't add this file",
     "Не удалось добавить этот файл"},
    {"Add HDRI...",
     "Добавить HDRI..."},
    {"Remove from list",
     "Удалить из списка"},
    {"missing",
     "отсутствует"},
    {"This HDRI's file is missing. Put it back where it was, or remove it from the list.",
     "Файл этого HDRI отсутствует. Верните его на место или удалите из списка."},
    {"Takes the HDRI you added out of the Environment list. The file itself is not touched.",
     "Удаляет добавленный вами HDRI из списка Environment. Сам файл не затрагивается."},
    {"Brightness of the light in stops: +1 doubles it.", "Яркость света в ступенях: +1 удваивает ее."},
    {"Exposure %+.1f EV", "Экспозиция %+.1f EV"},
    {"Turns the environment about the up axis, moving the highlights.",
     "Поворачивает окружение вокруг вертикальной оси, смещая блики."},
    {"Tone map", "Тональная компрессия"},
    {"How bright light maps to the screen: ACES (filmic contrast), AgX (softer, keeps bright colours from going "
     "flat), Reinhard (gentle) or None.",
     "Отображение яркого света на экран: ACES (пленочный контраст), AgX (мягче, предотвращает "
     "выцветание ярких цветов), Reinhard (мягкий) или None."},
    {"Show environment", "Показывать окружение"},
    {"Show the environment behind the model instead of the background.",
     "Показывать окружение позади модели вместо фона."},
    {"How soft the environment behind the model is.", "Степень размытия окружения позади модели."},
    {"Roughness of Parts without a material texture (their colour comes from vertex paint or the base colour).",
     "Шероховатость Частей без текстуры материала (их цвет берется из покраски вершин или базового цвета)."},
    {"Roughness %.2f", "Шероховатость %.2f"},
    {"Metallic of Parts without a material texture.", "Металличность Частей без текстуры материала."},
    {"Metallic %.2f", "Металличность %.2f"},
    {"How much the sculpt's creases darken, so detail reads under even light. 0 is plain PBR.",
     "Степень затемнения складок скульпта для читаемости деталей при равномерном освещении. 0 - "
     "обычный PBR."},
    // --- PanelView.cpp (tools/i18n/coverage.py) ---
    {"See through the other Parts to the active one (again: solid). With only the active Part shown, it is "
     "see-through itself (#80, #91).",
     "Отображать остальные Части полупрозрачными, чтобы видеть активную (повторно: непрозрачные). "
     "Если отображается только активная Часть, полупрозрачной становится она сама (#80, #91)."},
    {"Save Render writes a PNG (lossless).", "«Сохранить рендер» записывает PNG (без потерь)."},
    {"Save Render writes a JPG (smaller files, for sharing).",
     "«Сохранить рендер» записывает JPG (файлы меньшего размера для публикации)."},
    {"Save Render's longer side: twice the view (at most 4096 pixels), or 1080, 1920, 2048 or 4096 pixels.",
     "Длинная сторона при сохранении рендера: двойной размер вида (не более 4096 пикселей) либо 1080, "
     "1920, 2048 или 4096 пикселей."},
    {"Light", "Свет"},
    {"Light direction", "Направление света"},
    {"Drag on the ball to move the light around the model (the dot is the light); double-click puts it back where the "
     "material has it. Lit Sphere and studio shading.",
     "Перетаскивайте шарик, чтобы перемещать свет вокруг модели (точка - это источник света); двойной "
     "щелчок возвращает исходное положение из материала. Затенение Lit Sphere и студийное."},
    {"How bright the light is: 1 is the material as made.",
     "Яркость света: 1 - исходное значение материала."},
    {"Ambient", "Фоновый свет"},
    {"Even light from everywhere that lifts the shadows, so the dark side still reads.",
     "Равномерный свет со всех сторон, осветляющий тени, чтобы темная сторона оставалась различимой."},
    {"Ambient %.2f", "Фоновый свет %.2f"},
    {"The material's own light again: direction, intensity and no ambient.",
     "Снова собственное освещение материала: направление, интенсивность и без фонового света."},
    {"PBR: Viewport Shading's rotation and exposure", "PBR: вращение и экспозиция из Viewport Shading"},
    // --- Pickers.cpp (tools/i18n/coverage.py) ---
    {"Sort", "Сортировка"},
    {"quad remesh Guides: draw curves on the model for Quad Remesh's edge loops to follow (a curve that ends where it "
     "started makes a loop). Alt+click a curve to delete it.",
     "Направляющие quad remesh: рисуйте кривые на модели, вдоль которых пойдут петли ребер Quad "
     "Remesh (кривая, замыкающаяся в исходной точке, образует петлю). Нажмите Alt+щелчок по кривой, "
     "чтобы удалить ее."},
    {"Brushes whose names start with this letter. Click to show only them.",
     "Кисти, названия которых начинаются с этой буквы. Нажмите, чтобы показать только их."},
    {"Brush packs", "Наборы кистей"},
    {"How far spray dabs land from the cursor, as a fraction of the brush size.",
     "Расстояние от курсора до пятен распыления в долях размера кисти."},
    {"Stamp this vector displacement map with the VDM brush (Drag Stamp).",
     "Отпечатать эту карту векторного смещения кистью VDM (Drag Stamp)."},
    {"Use any grayscale image as the alpha: white = full effect, black = none.",
     "Использовать любое полутоновое изображение как альфу: белый = полный эффект, черный = без эффекта."},
    {"Load image alphas as their negative (black = full effect).",
     "Загружать альфа-изображения инвертированными (черный = полный эффект)."},
    {"The vertex paint colour (C over the model picks one).",
     "Цвет покраски вершин (нажатие C над моделью выбирает цвет)."},
    {"Click to swap with the second colour.", "Нажмите, чтобы поменять со вторым цветом."},
    {"Click to swap it with the main colour.", "Нажмите, чтобы поменять с основным цветом."},
    // --- Precision.cpp (tools/i18n/coverage.py) ---
    {"Steady radius %.0f px", "Радиус стабилизации %.0f px"},
    {"Steady radius", "Радиус стабилизации"},
    {"Length of the string the brush trails on: longer = steadier lines.",
     "Длина нити, за которой тянется кисть: длиннее = более плавные линии."},
    {"Precision Intensity %.0f", "Точная интенсивность %.0f"},
    {"Precision Intensity", "Точная интенсивность"},
    {"Hold Shift+Alt while drawing: the brush moves at a quarter of the pen's speed for careful placement, and dabs "
     "at this intensity. Let go and it glides back under the pen.",
     "Удерживайте Shift+Alt во время рисования: кисть движется с четвертью скорости пера для точного "
     "позиционирования и наносит мазки с этой интенсивностью. Отпустите, и она плавно вернется под "
     "перо."},
    {"Brush pressure curve", "Кривая нажима кисти"},
    {"How pen pressure (left to right) becomes this brush's pressure (bottom to top), after the tablet's curve. Each "
     "brush keeps its own. Drag a point; double-click the curve to add one (up to 5); right-click a point to remove "
     "it.",
     "Преобразование нажима пера (слева направо) в нажим этой кисти (снизу вверх) с учетом кривой "
     "планшета. У каждой кисти своя кривая. Перетащите точку; дважды щелкните по кривой, чтобы "
     "добавить точку (до 5); щелкните правой кнопкой по точке, чтобы удалить ее."},
    // --- RadialMenu.cpp (tools/i18n/coverage.py) ---
    {"Radial Menus", "Радиальные меню"},
    {"Pie menus of your own: hold a menu's key (or its mouse or pen button), flick toward an item and let go to run "
     "it. Tap the key instead and the pie stays open: click an item, or beside the pie to close it. Up to 8 menus of "
     "8 items; an item is anything the command palette (F3) finds.",
     "Собственные секторные меню: удерживайте клавишу меню (или кнопку мыши либо пера), смахните в "
     "сторону пункта и отпустите для его вызова. Простое нажатие клавиши оставляет меню открытым: "
     "нажмите пункт или щелкните мимо меню, чтобы закрыть его. До 8 меню по 8 пунктов; пунктом может "
     "быть любая команда из палитры команд (F3)."},
    {"Add menu", "Добавить меню"},
    {"A new radial menu (up to 8). Give it a key, then items.",
     "Новое радиальное меню (до 8). Назначьте ему клавишу, затем добавьте пункты."},
    {"Key", "Клавиша"},
    {"Click, then press the key that opens this menu (Esc cancels, Backspace clears). A key another action has moves "
     "here. Preferences > Hotkeys lists it too.",
     "Нажмите, затем нажмите клавишу для открытия этого меню (Esc отменяет, Backspace очищает). Если "
     "клавиша занята другим действием, она будет переназначена сюда. В Настройки > Hotkeys она также "
     "указана."},
    {"Button", "Кнопка"},
    {"A mouse or pen button that opens this menu while held, besides the key. It then stops doing what it did before "
     "(a pen button's Preferences > Tablet mapping, the middle button's pan, the right button's turn). Mouse buttons "
     "open it only when no modifier key is held: Alt+middle still pans, Alt+right still zooms (Maya style), "
     "Shift+right still turns the view.",
     "Кнопка мыши или пера, открывающая это меню при удержании наряду с клавишей. Она перестает "
     "выполнять прежнее действие (назначение кнопки пера в Настройки > Tablet, панорамирование "
     "средней кнопкой, вращение правой кнопкой). Кнопки мыши открывают его только без "
     "клавиш-модификаторов: Alt+средняя кнопка по-прежнему панорамирует, Alt+правая по-прежнему "
     "зумирует (в стиле Maya), Shift+правая по-прежнему вращает вид."},
    {"Item", "Пункт"},
    {"Click to change its label, icon or action.", "Нажмите, чтобы изменить его название, значок или действие."},
    {"Label", "Название"},
    {"What the pie shows for it; empty: the action's own name.",
     "Что отображается в меню; если пусто: исходное название действия."},
    {"Icon", "Значок"},
    {"The icon the pie shows for it.", "Значок, отображаемый для него в меню."},
    {"Save this menu as a .json file to share or keep (action names only).",
     "Сохранить это меню в виде файла .json для совместного использования или резервной копии (только "
     "названия действий)."},
    {"Load a menu someone exported. Only action names are read; ones this version doesn't have are left out. Goes "
     "into this menu if it's empty, otherwise into a new one.",
     "Загрузить экспортированное меню. Считываются только названия действий; отсутствующие в этой "
     "версии пропускаются. Добавляется в текущее меню, если оно пустое, иначе в новое."},
    {"Empty this menu. Its key stays; an empty menu does nothing.",
     "Очистить это меню. Его клавиша сохраняется; пустое меню ничего не делает."},
    {"Restore default menus", "Восстановить меню по умолчанию"},
    {"Back to the three built-in menus: Brushes (T), Masking (Y) and Strokes (J).",
     "Возврат к трем встроенным меню: «Кисти» (T), «Маскирование» (Y) и «Мазки» (J)."},
    // --- Shell.cpp (tools/i18n/coverage.py) ---
    {"Sculpt brushes also paint the colour.", "Кисти для лепки также наносят цвет."},
    {"Front faces only: brushes leave the far side of thin parts alone.",
     "Только передние грани: кисти не затрагивают обратную сторону тонких частей."},
    {"Brushes only reach the surface joined to the point under the cursor, within the brush size: the other leg, the "
     "next finger or a lip across a gap stay as they are. Saved with the preferences and "
     "the project.",
     "Кисти воздействуют только на поверхность, связанную с точкой под курсором, в пределах размера "
     "кисти: другая нога, соседний палец или губа через зазор остаются без изменений. Сохраняется в "
     "настройках и в проекте."},
    {"The brush falloff is measured on screen, as a cylinder along the view. Move and Grab reach everything "
     "inside the brush circle, through the model and out the back; the other brushes stop about 1.5 to 3 brush "
     "radii behind the surface under the cursor. Turn on Connected only too to keep it to one piece.",
     "Спад кисти измеряется на экране как цилиндр вдоль вида. Move и Grab захватывают все внутри "
     "круга кисти, насквозь через модель; остальные кисти останавливаются примерно в 1.5-3 радиусах "
     "кисти за поверхностью под курсором. Включите также «Connected only», чтобы ограничить действие "
     "одной частью."},
    {"Ctrl+drag paints the mask with the brush; Ctrl+Alt+drag erases it. Ctrl+drag on the background clears it.",
     "Ctrl+перетаскивание рисует маску кистью; Ctrl+Alt+перетаскивание стирает ее. "
     "Ctrl+перетаскивание по фону очищает ее."},
    {"Ctrl+drag draws a lasso and masks everything inside it; Ctrl+Alt+drag unmasks. The far side is included.",
     "Ctrl+перетаскивание рисует лассо и маскирует все внутри него; Ctrl+Alt+перетаскивание снимает "
     "маску. Обратная сторона также включается."},
    {"Ctrl+drag draws a rectangle and masks everything inside it; Ctrl+Alt+drag unmasks. The far side is included.",
     "Ctrl+перетаскивание рисует прямоугольник и маскирует все внутри него; Ctrl+Alt+перетаскивание "
     "снимает маску. Обратная сторона также включается."},
    {"Ctrl+Shift+drag a rectangle to keep what's inside and hide the rest; add Alt to hide the inside.",
     "Ctrl+Shift+перетащите прямоугольник, чтобы оставить область внутри и скрыть остальное; добавьте "
     "Alt, чтобы скрыть область внутри."},
    {"Ctrl+Shift+drag a lasso to keep what's inside and hide the rest; add Alt to hide the inside.",
     "Ctrl+Shift+перетащите лассо, чтобы оставить область внутри и скрыть остальное; добавьте Alt, "
     "чтобы скрыть область внутри."},
    {"Ctrl+Shift+drag a line: the shaded side is cut (Alt: the other side). Away removes it through the whole Part "
     "and closes the cut flat; In steps it down by Depth; Add raises it; Clip presses it flat onto the line.",
     "Ctrl+Shift+проведите линию: затененная сторона отсекается (Alt: противоположная сторона). Away "
     "удаляет ее насквозь через всю Часть и закрывает срез плоскостью; In углубляет на Depth; Add "
     "поднимает; Clip прижимает плоско к линии."},
    {"Ctrl+Shift+drag a lasso: Away cuts a hole through the Part, In a pocket Depth deep, Add raises the shape, Clip "
     "presses what lies outside it onto its outline.",
     "Ctrl+Shift+обведите лассо: Away прорезает отверстие через всю Часть, In делает выемку глубиной "
     "Depth, Add поднимает форму, Clip прижимает все снаружи к ее контуру."},
    {"Ctrl+Shift+drag a rectangle: Away cuts a hole through the Part, In a pocket Depth deep, Add a block, Clip "
     "presses what lies outside it onto its edges.",
     "Ctrl+Shift+растяните прямоугольник: Away прорезает отверстие через всю Часть, In делает выемку "
     "глубиной Depth, Add добавляет блок, Clip прижимает все снаружи к его ребрам."},
    {"Ctrl+Shift+click points: click the first point to cut the polygon, double-click or Enter to cut along an open "
     "bent line (Alt: the other side), Esc to drop it.",
     "Ctrl+Shift+клик по точкам: нажмите первую точку, чтобы отсечь многоугольник, дважды нажмите или "
     "Enter, чтобы отсечь вдоль открытой ломаной (Alt: противоположная сторона), Esc для сброса."},
    {"Away", "Away"},
    {"Remove what the shape covers, through the whole Part, and close the cut with a flat cap.",
     "Удалить все, что перекрывает форма, насквозь через всю Часть и закрыть срез плоской крышкой."},
    {"In", "In"},
    {"Cut a flat-bottomed pocket Depth deep where the shape covers the Part.",
     "Вырезать выемку с плоским дном глубиной Depth там, где форма перекрывает Часть."},
    {"Add", "Add"},
    {"Add the shape, extruded Depth out of the surface, joined to the Part.",
     "Добавить форму, выдавленную из поверхности на Depth и объединенную с Частью."},
    {"Clip", "Clip"},
    {"Remove nothing: press the shaded side of a line, or everything outside a lasso or rectangle, flat onto the "
     "shape's outline, through the whole Part (#102). Hard-surface planes and clean silhouettes; the mask holds "
     "parts back.",
     "Ничего не удалять: прижать затененную сторону линии или все за пределами лассо или "
     "прямоугольника плоско к контуру формы насквозь через всю Часть (#102). Плоскости твердотельных "
     "поверхностей и четкие силуэты; маска удерживает части."},
    {"Remove nothing: cut the faces along the shape's outline and give what lies inside it (the left of a line) a new Face group, for each group it crosses. Use it to mark a region, then hide, mask or Split it.",
     "Ничего не удаляет: разрезает грани по контуру фигуры и отдаёт то, что внутри (слева от линии), в новую группу граней, для каждой пересечённой группы. Так можно отметить область, а затем скрыть, замаскировать или разделить её."},
    {"Pen pressure scales the brush strength.", "Нажим пера масштабирует силу кисти."},
    {"Pen pressure scales the brush size.", "Нажим пера масштабирует размер кисти."},
    {"Mirror strokes across X (left and right).", "Отразить мазки по X (слева и справа)."},
    {"Mirror strokes across Y (top and bottom).", "Отразить мазки по Y (сверху и снизу)."},
    {"Mirror strokes across Z (front and back).", "Отразить мазки по Z (спереди и сзади)."},
    {"Radial symmetry: repeat strokes around an axis (Radial Copies copies, Transform palette).",
     "Радиальная симметрия: повторять мазки вокруг оси (копий: Radial Copies, палитра Transform)."},
    {"Local symmetry: mirror and turn strokes about the active Part's centre instead of the world origin.",
     "Локальная симметрия: отражать и поворачивать мазки относительно центра активной Части, а не "
     "начала координат."},
    {"Set local axes from gizmo", "Задать локальные оси по гизмо"},
    {"Local symmetry for a head that is already turned (in its file, or imported turned): turn the gizmo to match it (Orient > Surface, then Alt+drag a rotate ring: the gizmo turns, the model stays), then click this. The mirror planes of Local symmetry take the gizmo's axes. One undo step; saved with the project.",
     "Локальная симметрия для головы, которая уже повёрнута (в файле или при импорте): поверните гизмо по ней (Ориентация > Поверхность, затем Alt+перетаскивание кольца вращения: поворачивается гизмо, а не модель) и нажмите это. Плоскости зеркала локальной симметрии примут оси гизмо. Один шаг отмены; сохраняется в проекте."},
    {"Reset local axes", "Сбросить локальные оси"},
    {"Local symmetry follows the active Part's position and turn (turning the whole Part turns its axes): set its axes back to the world's X, Y and Z. One undo step.",
     "Локальная симметрия следует за положением и поворотом активной Части (поворот всей Части поворачивает и её оси): возвращает её оси к мировым X, Y и Z. Один шаг отмены."},
    {"Browse, search and install brushes other sculptors shared.",
     "Просматривайте, ищите и устанавливайте кисти других скульпторов."},
    {"Wire", "Каркас"},
    {"Wireframe: show the polygons of the active Part (Shift+F).",
     "Каркас: показать полигоны активной Части (Shift+F)."},
    {"Colour each face group of the active Part.", "Раскрасить каждую группу граней активной Части."},
    {"Show or hide the mask (masked areas drawn darker). Hiding it keeps the mask: masked areas stay protected from "
     "brushes until you clear it.",
     "Показать или скрыть маску (маскированные области отображаются темнее). Скрытие сохраняет маску: "
     "маскированные области остаются защищенными от кистей, пока вы ее не очистите."},
    {"Show vertex paint colours (off: plain material).",
     "Показать цвета покраски вершин (откл.: обычный материал)."},
    {"Draw the sculpt.", "Отрисовать скульпт."},
    {"Open this menu. Its sections are the palettes of the Classic layout.",
     "Открыть это меню. Его разделы соответствуют палитрам раскладки Classic."},
    {"Camera locked", "Камера заблокирована"},
    {"Find any command, palette, brush or material by name and run it.",
     "Найти любую команду, палитру, кисть или материал по имени и выполнить."},
    {"Click to open or close the tray, drag to resize it. Palettes go in trays from their header icon.",
     "Нажмите, чтобы открыть или закрыть панель, перетащите, чтобы изменить ее размер. Палитры "
     "помещаются в панели через значок в их заголовке."},
    {"Shell", "Оболочка"},
    {"Brush radius in screen pixels (0.5 to 800), and in mm on the surface under the cursor. [ and ] change it by "
     "10%, Shift+[ and Shift+] by 1 px, Ctrl+Shift+right-drag scrubs it finely; Ctrl+click to type.",
     "Радиус кисти в экранных пикселях (от 0.5 до 800) и в мм на поверхности под курсором. [ и ] "
     "изменяют его на 10%, Shift+[ и Shift+] на 1 px, Ctrl+Shift+перетаскивание правой кнопкой плавно "
     "регулирует его; Ctrl+клик для ввода значения."},
    {"Triangles you can see and sculpt (visible Parts, hidden parts left out) and in the whole scene. Micro: the "
     "micro triangles of the visible Parts' micro levels (Geometry > Micro).",
     "Треугольники, доступные для просмотра и лепки (видимые Части, скрытые части исключены), и во "
     "всей сцене. Micro: микротреугольники микроуровней видимых Частей (Geometry > Micro)."},
    {"Ctrl held: the mask brush (Ctrl+Shift: the selection brush). Click, or press B with Ctrl held, to pick Mask Pen, Lasso Mask, Rectangle Mask or Circle Mask (Select Rectangle, Lasso or Circle).", "При удержании Ctrl: кисть маски (Ctrl+Shift: кисть выделения). Нажмите или нажмите B при "
     "удерживаемом Ctrl, чтобы выбрать Mask Pen, Lasso Mask, Rectangle Mask или Circle Mask (Select "
     "Rectangle, Lasso или Circle)."},
    {"Ctrl held: the mask's stroke, Dots (Mask Pen), Lasso or Rect (Ctrl+Shift: the selection's). Click with Ctrl "
     "held to choose.",
     "При удержании Ctrl: тип мазка маски, Dots (Mask Pen), Lasso или Rect (Ctrl+Shift: тип мазка "
     "выделения). Нажмите при удерживаемом Ctrl для выбора."},
    // --- SpaceMouse.cpp (tools/i18n/coverage.py) ---
    {"Copy device report", "Копировать отчет об устройстве"},
    {"Copies what SculptForge sees (each joystick's name, USB ids and why it was or wasn't used) to paste into a bug "
     "report.",
     "Копирует данные, распознанные SculptForge (имя каждого джойстика, идентификаторы USB и причину "
     "его использования или отказа), для вставки в отчет об ошибке."},
    {"Experimental. A 3Dconnexion SpaceMouse moves the view with one hand while the other holds the pen: push, pull "
     "and twist the cap to pan, zoom and turn the model about the pivot. Read directly as a USB device, without "
     "3Dconnexion's driver; tested only with simulated input so far.",
     "Экспериментально. 3Dconnexion SpaceMouse управляет видом одной рукой, пока другая держит перо: "
     "нажимайте, тяните и вращайте колпачок для панорамирования, масштабирования и поворота модели "
     "вокруг точки вращения. Считывается напрямую как USB-устройство, без драйвера 3Dconnexion; пока "
     "протестировано только с эмуляцией ввода."},
    {"Experimental. Off: the SpaceMouse is ignored.", "Экспериментально. Откл.: SpaceMouse игнорируется."},
    {"How fast the view moves for the same push on the cap.",
     "Скорость перемещения вида при одинаковом нажатии на колпачок."},
    {"How far the cap must move before the view does, so a hand resting on it or a slightly off-centre cap doesn't "
     "drift the view.",
     "На какое расстояние должен сместиться колпачок до движения вида, чтобы лежащая на нем рука или "
     "небольшое смещение от центра не приводили к дрейфу вида."},
    {"The model stays upright: twisting turns it about the world's up axis, tilting looks over or under it, and "
     "rolling the cap does nothing.",
     "Модель остается вертикальной: вращение поворачивает ее вокруг глобальной вертикальной оси, "
     "наклон направляет взгляд выше или ниже, а крен колпачка ничего не делает."},
    {"Hold during strokes", "Блокировать во время мазков"},
    {"While you sculpt, paint or mask, the SpaceMouse leaves the view alone and its buttons do nothing, so a hand "
     "resting on the cap never moves the model under the pen. Off: the view turns mid-stroke.",
     "Во время лепки, рисования или маскирования SpaceMouse не влияет на вид, а его кнопки не "
     "срабатывают, поэтому лежащая на колпачке рука не сдвинет модель под пером. Откл.: вид можно "
     "вращать прямо во время мазка."},
    {"Only the direction you push the most moves the view: a twist doesn't also pan a little.",
     "Вид перемещается только в направлении наибольшего нажатия: вращение не вызывает попутного "
     "панорамирования."},
    {"Move the view the other way for this push or turn of the cap.",
     "Перемещать вид в противоположном направлении при этом нажатии или повороте колпачка."},
    {"What the SpaceMouse reports now: Pan X, Zoom, Pan Y, Tilt, Roll, Spin. Grey: inside the dead zone.",
     "Текущие данные SpaceMouse: Pan X, Zoom, Pan Y, Tilt, Roll, Spin. Серый: внутри мертвой зоны."},
    {"On, speed 1, dead zone 8%, nothing inverted, free rotation, held during strokes, all axes at once; left button "
     "Frame, right button Front view.",
     "Вкл., скорость 1, мертвая зона 8%, без инверсии, свободное вращение, блокировка во время "
     "мазков, все оси одновременно; левая кнопка Frame, правая кнопка вид спереди."},
    // --- StrokePopup.cpp (tools/i18n/coverage.py) ---
    {"Stroke popup", "Всплывающее меню мазка"},
    {"A grid at the cursor with the stroke types, the modifiers (Add / Sub, Smooth, Mask, Select) and the mask and "
     "Cut shapes. Hold the key, point at one and let go; or tap the key and click. Smooth, Mask, Select and the "
     "shapes stay on without holding Shift or Ctrl, until you pick them again or another brush.",
     "Сетка у курсора с типами мазков, модификаторами (Add / Sub, Smooth, Mask, Select), а также "
     "формами маски и Cut. Удерживайте клавишу, наведите курсор и отпустите; либо нажмите клавишу и "
     "кликните. Smooth, Mask, Select и формы остаются активными без удержания Shift или Ctrl, пока вы "
     "не выберете их снова или другую кисть."},
    // --- Tablet.cpp (tools/i18n/coverage.py) ---
    {"Pressure", "Нажим"},
    {"No pressure? In Wacom Tablet Properties > Mapping, switch \"Use Windows Ink\" (on for most tablets, off for "
     "some older drivers), then bring the pen back. Without pressure the pen draws at full strength.",
     "Нет нажима? В Wacom Tablet Properties > Mapping переключите «Use Windows Ink» (включено для "
     "большинства планшетов, отключено для некоторых старых драйверов), затем верните перо. Без "
     "нажима перо рисует в полную силу."},
    {"Whether the pen reports pressure. Without it the pen draws at full strength; check the tablet in your desktop's "
     "tablet settings.",
     "Передает ли перо нажим. Без него перо рисует в полную силу; проверьте планшет в параметрах "
     "планшета вашей системы."},
    {"The pen SculptForge last saw, and whether it is in range or touching.",
     "Перо, последнее обнаруженное SculptForge, и находится ли оно в пределах досягаемости или "
     "касается поверхности."},
    {"Turn on if the tablet driver is set to Mouse mode: the pen moves the cursor by how far it moves, and lifting it "
     "and putting it down elsewhere leaves the cursor where it was. Off (Pen mode): the cursor is where the pen is.",
     "Включите, если драйвер планшета настроен на режим Mouse: перемещение пера сдвигает курсор на "
     "пройденное расстояние, а если поднять его и опустить в другом месте, курсор останется там, где "
     "был. Откл. (режим Pen): курсор находится там, где перо."},
    {"The pen's pressure as the tablet reports it, and after the pressure curve below (what brushes get).",
     "Нажим пера, передаваемый планшетом, и после кривой нажима ниже (то, что получают кисти)."},
    {"The pen's tilt, as the tablet reports it (brushes don't use it yet).",
     "Наклон пера, передаваемый планшетом (кисти его пока не используют)."},
    {"Draw here with the pen: the stroke is as thick as the brush pressure, and the line at the bottom plots it along "
     "the stroke.",
     "Рисуйте здесь пером: толщина мазка соответствует нажиму кисти, а линия внизу отображает график "
     "вдоль мазка."},
    {"How pen pressure (left to right) becomes brush pressure (bottom to top), before each brush's own curve. The dot "
     "is the pen right now.",
     "Как нажим пера (слева направо) преобразуется в нажим кисти (снизу вверх) перед индивидуальной "
     "кривой каждой кисти. Точка показывает текущее положение пера."},
    {"Below 1: soft, a light touch gives a lot. Above 1: firm, press harder.",
     "Меньше 1: мягко, легкое касание дает сильный отклик. Больше 1: жестко, нажимайте сильнее."},
    {"Brush pressure at the lightest touch.", "Нажим кисти при легчайшем касании."},
    {"Brush pressure when pressing fully.", "Нажим кисти при полном нажатии."},
    {"Pen pressure below this counts as the lightest touch (ignores a resting hand).",
     "Нажим пера ниже этого значения считается легчайшим касанием (игнорирует лежащую руку)."},
    {"Pen pressure that already counts as pressing fully (for a light hand).",
     "Нажим пера, который уже считается полным нажатием (для легкой руки)."},
    {"Eraser", "Ластик"},
    {"What the pen's eraser end does. Invert: brushes subtract, like holding Alt (with Ctrl it erases mask). Erase "
     "mask: removes mask wherever it draws.",
     "Действие ластика пера. Invert: кисти вычитают, как при удерживании Alt (с Ctrl стирает маску). "
     "Erase mask: удаляет маску везде, где рисует."},
    {"Eraser: Invert; lower button: Right-click; upper button: Invert (Alt); third button: Pan view; View speed 1.00. "
     "The curve and Mouse mode stay.",
     "Ластик: Invert; нижняя кнопка: правый клик; верхняя кнопка: Invert (Alt); третья кнопка: "
     "панорамирование вида; скорость вида 1.00. Кривая и режим Mouse сохраняются."},
    // --- UserGuide.cpp (tools/i18n/coverage.py) ---
    {"Go back to the page you were reading.", "Вернуться на предыдущую страницу."},
    {"Back (Alt+Left)", "Назад (Alt+Left)"},
    {"Go forward again.", "Перейти вперед."},
    {"Forward (Alt+Right)", "Вперед (Alt+Right)"},
    {"The guide's first page: every chapter.", "Первая страница руководства: все главы."},
    {"Find every place in the guide that mentions all of these words.",
     "Найти в руководстве все места, где упоминаются все эти слова."},
    {"Clear the search", "Очистить поиск"},
    {"Read this page on the SculptForge website.", "Читать эту страницу на сайте SculptForge."},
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
    // --- Config.cpp (tools/i18n/coverage.py) ---
    {"Press a key for '%s'", "Нажмите клавишу для '%s'"},
    {"%s is already used by %s.", "%s уже используется %s."},
    {"Click, then press the new key. Esc cancels, Backspace clears. Orange: changed from the default; the arrow beside it puts the default back.", "Нажмите, затем нажмите новую клавишу. Esc отменяет, Backspace очищает. Оранжевый: изменено "
     "относительно значения по умолчанию; стрелка рядом возвращает значение по умолчанию."},
    {"How fast the view moves while a Pan or Zoom key is held (Ctrl+Numpad 4, 6, 8 and 2 pan; Numpad Plus and Minus zoom; rebind them in Hotkeys). 1x is a screen in about two seconds.", "Скорость перемещения вида при удержании клавиши панорамирования или масштабирования "
     "(Ctrl+Numpad 4, 6, 8 и 2  -  панорамирование; Numpad Plus и Minus  -  масштабирование; "
     "переназначьте их в Hotkeys). 1x соответствует экрану примерно за две секунды."},
    {"Pan and zoom key speed", "Скорость клавиш: сдвиг и зум"},
    {"Two-key window", "Интервал для двух клавиш"},
    {"Two-key shortcuts", "Сочетания из двух клавиш"},
    {"On: a key that is part of a two-key shortcut waits the Two-key window for its partner key. Off: every key with an action of its own runs the moment you press it, and two-key shortcuts work only on keys that do nothing alone.",
     "Вкл.: клавиша, входящая в сочетание из двух клавиш, ждёт парную клавишу в течение интервала для двух клавиш. Выкл.: каждая клавиша с собственным действием срабатывает сразу при нажатии, а сочетания из двух клавиш работают только на клавишах, которые сами по себе ничего не делают."},
    {"How long the second key of a two-key shortcut (\"C then V\") has after the first, whether you press the two together (either one first) or tap them in a row. A key that is part of a two-key shortcut runs its own action once this time is up; every other key runs at once.", "Время на нажатие второй клавиши сочетания («C, затем V») после первой, независимо от того, "
     "нажимаются ли они вместе (в любом порядке) или последовательно. Клавиша, входящая в состав "
     "двухклавишного сочетания, выполняет собственное действие по истечении этого времени; любая "
     "другая клавиша срабатывает сразу."},
    {"It also works with both keys pressed together.", "Это также работает при одновременном нажатии обеих клавиш."},
    {"Puts this action's default shortcut back.", "Возвращает для этого действия сочетание клавиш по умолчанию."},
    {"Replace", "Заменить"},
    {"Replace gives it to '%s' and takes it from there.", "«Заменить» назначает его для '%s' и убирает оттуда."},
    {"Press two keys in a row for '%s'", "Нажмите две клавиши подряд для '%s'"},
    {"then...", "затем..."},
    {"press 2 keys...", "нажмите 2 клавиши..."},
    {"Two keys, or one key twice. Esc cancels, Backspace removes the two-key shortcuts.",
     "Две клавиши или одна клавиша дважды. Esc отменяет, Backspace удаляет сочетания из двух клавиш."},
    {"Two keys in a row", "Две клавиши подряд"},
    {"Adds a second shortcut that takes two keys one after the other, like A then S (within the Two-key window in Preferences > Input), or both pressed together; or one key twice, like A then A (release it between). Each key still works alone if it is bound; it runs when the window is up and the other key did not come.",
     "Добавляет второе сочетание, использующее две клавиши последовательно, например A затем S (в пределах Окна двух клавиш в Настройки > Ввод), или обе нажатые одновременно; либо одну клавишу дважды, например A затем A (отпустите между нажатиями). Каждая клавиша по-прежнему работает отдельно, если она назначена; действие выполняется, когда окно истекло, а вторая клавиша не была нажата."},
    {"This key is also part of a two-key shortcut, so pressed alone it runs once the Two-key window is up.",
     "Эта клавиша также является частью сочетания из двух клавиш, поэтому при одиночном нажатии она срабатывает, как только истекает Интервал для двух клавиш."},
    {"Reset to default", "Сбросить по умолчанию"},
    {"Pan left", "Панорамировать влево"},
    {"Pan right", "Панорамировать вправо"},
    {"Pan up", "Панорамировать вверх"},
    {"Pan down", "Панорамировать вниз"},
    {"Esc cancels, Backspace clears. A key that's taken asks first.", "Esc отменяет, Backspace очищает. Для занятой клавиши сначала запрашивается подтверждение."},
    {"Now:", "Сейчас:"},
    {"none", "нет"},
    {"No shortcut matches \"%s\".", "Сочетаний клавиш, соответствующих «%s», не найдено."},
    {"Double-click a row, or Ctrl+Alt+click any button, to assign a key.",
     "Дважды нажмите на строку или нажмите Ctrl+Alt+клик на любой кнопке, чтобы назначить клавишу."},
    // --- Input.cpp (tools/i18n/coverage.py) ---
    {"With Alt", "С Alt"},
    {"With Ctrl", "С Ctrl"},
    // --- PanelUvEditor.cpp (tools/i18n/coverage.py) ---
    {"On model", "На модели"},
    {"Seams (%zu edges)", "Швы (ребер: %zu)"},
    {"Select", "Выбрать"},
    // --- RadialMenu.cpp (tools/i18n/coverage.py) ---
    {"Right-drag opens this menu. Turn the view with %s.",
     "Перетаскивание правой кнопкой открывает это меню. Вращайте вид с помощью %s."},
    {"Action's own", "Собственное действие"},
    {"Change action", "Изменить действие"},
    {"Add item", "Добавить элемент"},
    {"No matching actions", "Нет подходящих действий"},
    {"Your menus save themselves", "Ваши меню сохраняются автоматически"},
    // --- SpaceMouse.cpp (tools/i18n/coverage.py) ---
    {"No SpaceMouse found", "SpaceMouse не найден"},
    {"Last button pressed: %d", "Последняя нажатая кнопка: %d"},
    // --- Tablet.cpp (tools/i18n/coverage.py) ---
    {"Pressure: no pen seen yet", "Нажим: перо пока не обнаружено"},
    {"Pressure: on", "Нажим: вкл."},
    {"Pressure: not detected", "Нажим: не обнаружен"},
    {"Pressure: touch the tablet to check", "Нажим: коснитесь планшета для проверки"},
    {"Troubleshooting", "Устранение неполадок"},
    {"No pen seen yet", "Перо пока не обнаружено"},
    {"Tilt: not reported by this pen", "Наклон: не передается этим пером"},
    {"Troubleshooting details", "Подробности для устранения неполадок"},
    {"Copy details", "Копировать подробности"},
    {"Classic pen timing", "Классический опрос пера"},
    {"The pen as in SculptForge 0.11.15 and before: strokes move without waiting for each pen sample's pressure, and a pressure sample the system lost is not held. Turn on only if pressure got worse with your tablet since 0.11.16, and tell us (Copy details below).", "Перо как в SculptForge 0.11.15 и ранее: мазки перемещаются без ожидания нажима каждой точки "
     "пера, а потерянный системой замер нажима не удерживается. Включайте, только если нажим с вашим "
     "планшетом ухудшился после 0.11.16, и сообщите нам (кнопка «Копировать подробности» ниже)."},
    {"Copies the lines above for a bug report about the pen: the SDL version, the display system, how SculptForge was installed and the pen's events.", "Копирует строки выше для отчета об ошибке с пером: версию SDL, графическую подсистему, способ "
     "установки SculptForge и события пера."},
    {"Running through XWayland. If the pen's pressure is poor, start SculptForge with SDL_VIDEO_DRIVER=wayland to use Wayland directly.", "Запуск через XWayland. Если нажим пера работает плохо, запустите SculptForge с переменной "
     "SDL_VIDEO_DRIVER=wayland, чтобы использовать Wayland напрямую."},
    {"Pressure curve (all brushes)", "Кривая нажима (все кисти)"},
    // --- UserGuide.cpp (tools/i18n/coverage.py) ---
    {"SculptForge is free and open source, and stays that way. If it helps your work, you can support its development.",
     "SculptForge бесплатен, имеет открытый исходный код и останется таким всегда. Если он помогает в "
     "вашей работе, вы можете поддержать его разработку."},
    {"Nothing in the guide matches \"%s\".", "В руководстве ничего не найдено по запросу «%s»."},
    // --- core/RadialMenu.cpp (tools/i18n/coverage.py) ---
    {"None", "Нет"},
    {"Middle mouse button", "Средняя кнопка мыши"},
    {"Mouse back button", "Кнопка «Назад» мыши"},
    {"Mouse forward button", "Кнопка «Вперед» мыши"},
    {"Pen lower button", "Нижняя кнопка пера"},
    {"Pen upper button", "Верхняя кнопка пера"},
    {"Pen third button", "Третья кнопка пера"},
    {"Right mouse button", "Правая кнопка мыши"},
    // --- PanelUvEditor.cpp (tools/i18n/coverage.py) ---
    {" (folds)", " (складки)"},
    {"%zu seam edges marked", "Отмечено ребер швов: %zu"},
    {"%u islands  |  %zu selected  |  stretch %.3f%s  |  %.0f tx/u at %dK  |  %s",
     "Островков: %u  |  выбрано: %zu  |  растяжение %.3f%s  |  %.0f tx/u при %dK  |  %s"},
    {"Density", "Плотность"},
    {"Edge", "Ребро"},
    {"Face", "Грань"},
    {"Island", "Островок"},
    {"Islands", "Островки"},
    {"No Image", "Нет изображения"},
    {"Plain", "Простой"},
    {"Selected", "Выбранное"},
    {"Stretch", "Растяжение"},
    {"Texel Density", "Плотность текселей"},
    {"Trim Sheet", "Trim Sheet"},
    {"Unwrap Selected", "Развернуть выбранное"},
    // --- Brush palette (tools/i18n/coverage.py) ---
    {"Filter brushes", "Фильтр кистей"},
    {"Alphas", "Alphas"},
    {"Built-in", "Встроенные"},
    {"Custom", "Пользовательские"},
    {"Custom brushes", "Пользовательские кисти"},
    {"Larger brush by 1 px", "Увеличить кисть на 1 px"},
    {"Smaller brush by 1 px", "Уменьшить кисть на 1 px"},
    {"On", "Вкл."},
    {"Use global", "Использовать глобальные"},
    {"Reset Brush to Default", "Сбросить кисть по умолчанию"},
    {"Save Brush Settings", "Сохранить параметры кисти"},
    {"Sort: Recent", "Сортировка: недавние"},
    {"Stamp rotation", "Поворот штампа"},
    {"Vector displacement", "Векторное смещение"},
    {"World Size", "Глобальный размер"},
    // Live mode (PanelAiLink.cpp)
    {"\"%s\" on this computer asks to sculpt in this window.", "«%s» на этом компьютере запрашивает разрешение на лепку в этом окне."},
    {"%d steps", "Шагов: %d"},
    {"%s wants to run:", "%s запрашивает выполнение:"},
    {"AI connected: ", "ИИ подключен: "},
    {"AI connected: %s", "ИИ подключен: %s"},
    {"AI connection declined", "Подключение ИИ отклонено"},
    {"AI connection request timed out", "Истекло время ожидания запроса на подключение ИИ"},
    {"AI step declined", "Шаг ИИ отклонен"},
    {"AI tool reconnected: ", "Инструмент ИИ переподключён: "},
    {"AI tool asks again before this step", "Инструмент ИИ снова спрашивает перед этим шагом"},
    {"Allowed for this session: %s", "Разрешено на эту сессию: %s"},
    {"Ask again before each of these steps.", "Спрашивать снова перед каждым из этих шагов."},
    {"Allow for this session", "Разрешить на эту сессию"},
    {"Don't ask again until it disconnects: %s. Revoke it in the AI connected badge.", "Больше не спрашивать до отключения: %s. Можно отозвать в значке «ИИ подключен»."},
    {"Start a new scene over unsaved changes", "Начать новую сцену поверх несохранённых изменений"},
    {"Recover AI-replaced scene", "Восстановить сцену, заменённую ИИ"},
    {"Previous scene kept (File menu)", "Сцена сохранена (меню «Файл»)"},
    {"No AI-replaced scene to recover", "Нет сцены, заменённой ИИ, для восстановления"},
    {"AI-replaced scene recovered: save it to keep it", "Сцена, заменённая ИИ, восстановлена: сохраните её, чтобы не потерять"},
    {"Open the scene an AI tool replaced while you had allowed that for the session (the last 3 are kept in the settings folder).", "Открыть сцену, которую инструмент ИИ заменил, пока это было разрешено вами для сеанса (последние 3 хранятся в папке настроек)."},
    {"AI tool disconnected", "Инструмент ИИ отключен"},
    {"AI tools can ask to control this window (Preferences > AI)", "Инструменты ИИ могут запрашивать управление этим окном (Preferences > AI)"},
    {"AI tools can't control this window", "Инструменты ИИ не могут управлять этим окном"},
    {"Allow once", "Разрешить один раз"},
    {"Allow this AI step?", "Разрешить этот шаг ИИ?"},
    {"Approve", "Одобрить"},
    {"Deny", "Отклонить"},
    {"Disconnect AI tool", "Отключить инструмент ИИ"},
    {"Disconnect", "Отключить"},
    {"It can run SculptForge's commands and see the viewport; what it sees goes to that tool's AI service. Every step is in Undo. Files outside the project, scripts and the network ask you first.", "Он может выполнять команды SculptForge и видеть область просмотра; изображение передается в "
     "ИИ-сервис этого инструмента. Каждый шаг сохраняется в истории отмены. Доступ к файлам вне "
     "проекта, скриптам и сети требует предварительного подтверждения."},
    {"Let AI tools control this window", "Разрешить инструментам ИИ управлять этим окном"},
    {"Let an AI tool control this window?", "Разрешить инструменту ИИ управлять этим окном?"},
    {"Live mode can't start: ", "Режим Live mode не может запуститься: "},
    {"Live mode: an AI tool on this computer (sculptforge-cli --mcp --attach) can ask to sculpt in this window while you watch. You approve each connection; files outside the project, scripts and the network ask first. Nothing listens on the network.", "Live mode: инструмент ИИ на этом компьютере (sculptforge-cli --mcp --attach) может запрашивать "
     "лепку в этом окне под вашим наблюдением. Вы одобряете каждое подключение; доступ к файлам вне "
     "проекта, скриптам и сети требует подтверждения. Сетевые порты не прослушиваются."},
    {"Stop the AI tool controlling this window now (its steps stay in Undo).", "Остановить инструмент ИИ, управляющий этим окном (его шаги останутся в истории отмены)."},
    {"Stop the AI tool now. Its steps stay in Undo.", "Остановить инструмент ИИ сейчас. Его шаги останутся в истории отмены."},
    {"Your AI tool asks: ", "Ваш инструмент ИИ запрашивает: "},
    // The in-app guide (Help > Connect an AI tool, PanelConnectAi.cpp) and its dialogs, in the guide's words
    {"1. Pick your tool", "1. Выберите инструмент"},
    {"2. Let it work in this window", "2. Разрешите ему работать в этом окне"},
    {"3. What happens next", "3. Что произойдет дальше"},
    {"Add this to its configuration file (Settings > Developer > Edit Config), then restart Claude Desktop.", "Добавьте это в файл его конфигурации (Settings > Developer > Edit Config), затем перезапустите "
     "Claude Desktop."},
    {"An AI tool on this computer can ask to work in this window while you watch. You approve it with a 6-digit code. Every step lands in Undo. Files outside the project, scripts and the network ask you first. What it sees goes to that tool's AI service. Nothing listens on the network. To set up your tool: Help > Connect an AI tool.", "Инструмент ИИ на этом компьютере может запросить разрешение на работу в этом окне под вашим "
     "наблюдением. Вы подтверждаете его 6-значным кодом. Каждый шаг сохраняется в истории отмены. "
     "Доступ к файлам вне проекта, скриптам и сети требует предварительного подтверждения. "
     "Изображение передается в ИИ-сервис этого инструмента. Сетевые порты не прослушиваются. "
     "Настройка инструмента: Help > Connect an AI tool."},
    {"Approval lasts until it disconnects. Every step lands in Undo. Files outside the project, scripts and the network ask you first. What it sees goes to that tool's AI service.", "Одобрение действует до момента отключения. Каждый шаг сохраняется в истории отмены. Доступ к "
     "файлам вне проекта, скриптам и сети требует предварительного подтверждения. Изображение "
     "передается в ИИ-сервис этого инструмента."},
    {"Ask your AI tool for something (below). SculptForge shows a 6-digit code: click Approve, or tell the AI the code.", "Запросите что-либо у вашего инструмента ИИ (ниже). SculptForge отобразит 6-значный код: нажмите "
     "«Одобрить» или сообщите код ИИ."},
    {"Block out a creature head with horns for me to sculpt.", "Создайте черновую форму головы существа с рогами для дальнейшей лепки."},
    {"Click Approve, or tell your AI tool this code:", "Нажмите «Одобрить» или сообщите этот код вашему инструменту ИИ:"},
    {"Every step lands in Undo as \"AI: ...\", so you can step back.", "Каждый шаг сохраняется в истории отмены как «AI: ...», так что вы можете вернуться назад."},
    {"It asks you first before files outside the project, scripts and the network.", "Он запрашивает разрешение перед обращением к файлам вне проекта, скриптам и сети."},
    {"It sees the viewport; what it sees goes to that tool's AI service.", "Он видит область просмотра; изображение передается в ИИ-сервис этого инструмента."},
    {"Look at my model from all sides and tell me what to fix.", "Осмотрите мою модель со всех сторон и подскажите, что исправить."},
    {"Make three rock variations I can refine.", "Создайте три варианта камней, которые я смогу доработать."},
    {"On: your AI tool can ask to connect.", "Вкл.: ваш инструмент ИИ может запрашивать подключение."},
    {"Plans and sign-in", "Тарифные планы и вход"},
    {"Teach me: walk me through sculpting an ear, step by step.", "Обучите меня: проведите меня через лепку уха шаг за шагом."},
    {"The AI blocks out a starting point and shows you options; you do the art.", "ИИ создает начальную болванку и предлагает варианты, а творчеством занимаетесь вы."},
    {"Try asking", "Попробуйте спросить"},
    {"While it works, the AI connected badge sits at the bottom right. Disconnect stops it.", "Во время работы значок подключения ИИ находится справа внизу. «Отключить» останавливает его."},

    // --- Help > Connect an AI tool (PanelConnectAi.cpp, ConnectAi.cpp) ---
    {"Add to Cursor's global MCP file (or .cursor/mcp.json in a project).",
     "Добавьте в глобальный файл MCP для Cursor (или .cursor/mcp.json в проекте)."},
    {"Add to Kiro's user MCP file.",
     "Добавьте в пользовательский файл MCP для Kiro."},
    {"Add to Rovo Dev's MCP file (acli rovodev mcp opens it).",
     "Добавьте в файл MCP для Rovo Dev (открывается командой acli rovodev mcp)."},
    {"Add to Zed's settings file (command palette: zed: open settings file).",
     "Добавьте в файл параметров Zed (палитра команд: zed: open settings file)."},
    {"Add to opencode.json.",
     "Добавьте в opencode.json."},
    {"Add to the global MCP file, then use it from Copilot Chat in Agent mode.",
     "Добавьте в глобальный файл MCP, затем используйте из Copilot Chat в режиме Agent."},
    {"Add to:",
     "Добавить в:"},
    {"Add under extensions in Goose's configuration file (or goose configure > Add Extension > Command-Line Extension).",
     "Добавьте в раздел extensions файла конфигурации Goose (или goose configure > Add Extension > "
     "Command-Line Extension)."},
    {"Claude Code uses your Pro, Max or Ultra plan when you sign in with your Claude account. If ANTHROPIC_API_KEY is set, it uses that key and API billing instead.",
     "Claude Code использует ваш тариф Pro, Max или Ultra, когда вы входите в аккаунт Claude. Если "
     "задана ANTHROPIC_API_KEY, вместо этого используется этот ключ и оплата по API."},
    {"Claude on the web and on phones can't start programs on your computer: use Claude Desktop or Claude Code.",
     "Claude в браузере и на телефонах не может запускать программы на компьютере: используйте Claude "
     "Desktop или Claude Code."},
    {"Connect an AI tool",
     "Подключить инструмент ИИ"},
    {"Connect an AI tool...",
     "Подключить инструмент ИИ..."},
    {"Copied to the clipboard",
     "Скопировано в буфер обмена"},
    {"Fields:",
     "Поля:"},
    {"For Gemini Code Assist Standard or Enterprise, or a Gemini API key. Run once in a terminal.",
     "Для Gemini Code Assist Standard или Enterprise либо ключа API Gemini. Выполняется один раз в "
     "терминале."},
    {"Google's CLI for personal Google accounts (free, Google AI Pro and Ultra). Add this to its MCP file, then sign in with Google.",
     "CLI Google для личных аккаунтов Google (бесплатно, Google AI Pro и Ultra). Добавьте это в его "
     "файл MCP, затем войдите с помощью Google."},
    {"In a terminal:",
     "В терминале:"},
    {"Other tools",
     "Другие инструменты"},
    {"Program tab > Install > Edit mcp.json, then paste this.",
     "Вкладка Program > Install > Edit mcp.json, затем вставьте это."},
    {"Rovo in Atlassian's web apps only takes public HTTPS servers added by an admin: use Rovo Dev CLI.",
     "Rovo в веб-приложениях Atlassian принимает только публичные серверы HTTPS, добавленные "
     "администратором: используйте Rovo Dev CLI."},
    {"Run once in a terminal (Cline CLI), or paste into Cline's MCP settings (MCP Servers > Configure).",
     "Запустите один раз в терминале (Cline CLI) или вставьте в параметры MCP для Cline (MCP Servers "
     "> Configure)."},
    {"Run once in a terminal, or add to the user MCP file.",
     "Запустите один раз в терминале или добавьте в пользовательский файл MCP."},
    {"Run once in a terminal, or open the command MCP: Open User Configuration and add the entry.",
     "Запустите один раз в терминале или вызовите команду MCP: Open User Configuration и добавьте запись."},
    {"Run once in a terminal, then choose Sign in with ChatGPT when Codex starts.",
     "Запустите один раз в терминале, затем выберите «Sign in with ChatGPT» при запуске Codex."},
    {"Run once in a terminal.",
     "Запустите один раз в терминале."},
    {"Run once in a terminal; it signs in with your Claude plan.",
     "Запустите один раз в терминале; вход выполняется с вашим планом Claude."},
    {"Save as a file in your workspace's .continue/mcpServers folder; tools work in agent mode.",
     "Сохраните как файл в папке .continue/mcpServers вашей рабочей области; инструменты работают в "
     "режиме агента."},
    {"Settings > Agents > MCP servers > Add, then paste this.",
     "Settings > Agents > MCP servers > Add, затем вставьте это."},
    {"Settings > MCP Servers > +, then fill in these fields.",
     "Settings > MCP Servers > +, затем заполните эти поля."},
    {"Settings > Tools > AI Assistant > Model Context Protocol (MCP): Add, choose STDIO and paste this.",
     "Settings > Tools > AI Assistant > Model Context Protocol (MCP): Add, выберите STDIO и вставьте это."},
    {"Since June 2026 personal Google accounts (free, Google AI Pro, Google AI Ultra) use Antigravity CLI; Gemini CLI is for Gemini Code Assist and API keys.",
     "С июня 2026 личные аккаунты Google (бесплатный, Google AI Pro, Google AI Ultra) используют "
     "Antigravity CLI; Gemini CLI предназначен для Gemini Code Assist и ключей API."},
    {"The ChatGPT app only connects to remote (HTTPS) servers, and SculptForge doesn't run one: nothing of yours listens on the network. Codex CLI runs on your computer and signs in with your ChatGPT plan.",
     "Приложение ChatGPT подключается только к удаленным (HTTPS) серверам, а SculptForge его не "
     "запускает: по сети данные не принимаются. Codex CLI работает на вашем компьютере и входит с "
     "вашим планом ChatGPT."},
    {"The Grok app (web, phone, X) can't reach programs on your computer, only public HTTPS servers: use Grok Build. xAI's documentation doesn't say which plans Grok Build's sign-in includes; it also takes an xAI API key.",
     "Приложение Grok (веб, телефон, X) не может обращаться к программам на вашем компьютере, только "
     "к общедоступным серверам HTTPS: используйте Grok Build. В документации xAI не указано, какие "
     "тарифы включает вход в Grok Build; он также принимает ключ API xAI."},
    {"Their documentation",
     "Их документация"},
    {"Turn this off in Preferences > AI.",
     "Отключите это в меню Настройки > AI."},
    {"Let an AI tool (Claude Code, Claude Desktop, Cursor and others) work in this window while you watch: pick your tool, copy its command, turn on live mode. The AI blocks out a starting point; you do the art. Nothing listens on the network.",
     "Разрешите инструменту ИИ (Claude Code, Claude Desktop, Cursor и др.) работать в этом окне под "
     "вашим наблюдением: выберите инструмент, скопируйте команду и включите интерактивный режим. ИИ "
     "создаст черновую основу, а художественной частью займетесь вы. Сетевые подключения не "
     "используются."},
    {"User guide: AI agents",
     "Руководство пользователя: ИИ-агенты"},
    {"Your own agent in Python (uses the OpenAI API with an API key).",
     "Ваш собственный агент на Python (использует API OpenAI с ключом API)."},
    {"Your own code with the OpenAI, Gemini or xAI API: sculptforge-cli --schema prints every tool as JSON (examples in the user guide, Scripting > AI agents).",
     "Собственный код с API OpenAI, Gemini или xAI: команда sculptforge-cli --schema выводит каждый "
     "инструмент в виде JSON (примеры в руководстве пользователя: Scripting > AI agents)."},
    {"Your own code with the xAI API: sculptforge-cli --schema gives the tool definitions (examples in the user guide, Scripting > AI agents). API usage is billed by xAI.",
     "Собственный код с API xAI: команда sculptforge-cli --schema выводит описания инструментов "
     "(примеры в руководстве пользователя: Scripting > AI agents). Использование API тарифицируется "
     "xAI."},
    {"xAI's coding agent (the grok command). Run once in a terminal; it signs in with your xAI account in the browser.",
     "Агент написания кода от xAI (команда grok). Запустите один раз в терминале; вход в аккаунт xAI "
     "выполняется через браузер."},
    // --- Studio controls: Preferences > AI (PanelAi.cpp, ai/Providers.cpp, core/ManagedPolicy.cpp) ---
    {"AI tools (MCP)", "Инструменты ИИ (MCP)"},
    {"AI tools can't connect: your studio turned them off.", "Инструменты ИИ не могут подключиться: они отключены вашей студией."},
    {"AI tools may use only the kinds of command your studio allows.", "Инструменты ИИ могут использовать только типы команд, разрешенные вашей студией."},
    {"AI tools work on their own scene; your studio doesn't let them control this window.", "Инструменты ИИ работают в собственной сцене; ваша студия запретила им управлять этим окном."},
    {"API key", "Ключ API"},
    {"Tier", "Уровень"},
    {"Off until you add your own key: hyper3d.ai > API dashboard (a Creator plan or higher).", "Отключено, пока вы не добавите собственный ключ: hyper3d.ai > API dashboard (план Creator или выше)."},
    {"Using your key from the system keychain.", "Используется ваш ключ из системной связки ключей."},
    {"Sends your image or description to Hyper3D (api.hyper3d.com), which builds the model. Each generation is billed to your Hyper3D account. Basic API access covers Extreme Low and Low.", "Отправляет изображение или описание в Hyper3D (api.hyper3d.com), где строится модель. Каждая "
     "генерация оплачивается с вашего аккаунта Hyper3D. Базовый доступ к API включает Extreme Low и "
     "Low."},
    {"Audit log", "Журнал аудита"},
    {"Connecting...", "Подключение..."},
    {"Copy code", "Скопировать код"},
    {"Copy path", "Скопировать путь"},
    {"Endpoint", "Конечная точка"},
    {"Every AI action (AI tools, AI Brush, Generate 3D) is recorded on this computer: time, tool, command and settings, never your artwork or keys.", "Каждое действие ИИ (Инструменты ИИ, AI Brush, Generate 3D) записывается на этом компьютере: "
     "время, инструмент, команда и параметры, но ни в коем случае не ваши работы или ключи."},
    {"Find models", "Найти модели"},
    {"In your browser, sign in and enter this code:", "Войдите в браузере и введите этот код:"},
    {"Managed by", "Управляется"},
    {"Managed by your studio", "Управляется вашей студией"},
    {"Model", "Модель"},
    {"Open the sign-in page", "Открыть страницу входа"},
    {"Provider", "Поставщик"},
    {"Requests go only to the endpoint above. Keys are kept in your system keychain (never in a settings file); leave empty to use the environment (ANTHROPIC_API_KEY, OPENAI_API_KEY). For private, offline use, pick Ollama or LM Studio.", "Запросы отправляются только на указанный выше адрес. Ключи хранятся в связке ключей вашей "
     "системы (никогда в файле настроек); оставьте поле пустым, чтобы использовать переменные "
     "окружения (ANTHROPIC_API_KEY, OPENAI_API_KEY). Для приватной работы без сети выберите Ollama "
     "или LM Studio."},
    {"Saved in your system keychain.", "Сохранено в системной связке ключей."},
    {"SculptForge has no telemetry: nothing about you or your work is collected.", "В SculptForge нет телеметрии: данные о вас или вашей работе не собираются."},
    {"Sign in with your studio account", "Войти с аккаунтом студии"},
    {"Signed in as", "Выполнен вход как"},
    {"Signed out of your studio account", "Выполнен выход из аккаунта студии"},
    {"Signs in through your studio's own login page in your browser. Nothing on this computer listens for it; the sign-in is kept in your system keychain.", "Вход выполняется через собственную страницу авторизации студии в браузере. На этом компьютере "
     "сетевые запросы не прослушиваются; данные входа хранятся в системной связке ключей."},
    {"Studio sign-in", "Вход для студии"},
    {"The studio policy can't be used, so AI, network features and AI tools are off:", "Невозможно применить политику студии, поэтому функции ИИ, сетевые функции и инструменты ИИ "
     "отключены:"},
    {"Uses your studio sign-in (Preferences > AI > Studio sign-in)", "Использует вход вашей студии (Настройки > AI > Studio sign-in)"},
    {"Using the key from the environment.", "Используется ключ из переменных окружения."},
    {"Your studio requires the sign-in for AI features.", "Ваша студия требует выполнить вход для использования функций ИИ."},
    {"Free - no account or key", "Бесплатно - без аккаунта и ключа"},
    {"Anthropic (Claude)", "Anthropic (Claude)"},
    {"OpenAI", "OpenAI"},
    {"Ollama (this computer)", "Ollama (этот компьютер)"},
    {"LM Studio (this computer)", "LM Studio (этот компьютер)"},
    {"vLLM server", "Сервер vLLM"},
    {"llama.cpp server", "Сервер llama.cpp"},
    {"LiteLLM proxy (studio gateway)", "Прокси LiteLLM (шлюз студии)"},
    {"OpenRouter", "OpenRouter"},
    {"Other OpenAI-compatible server", "Другой OpenAI-совместимый сервер"},
    {"An open model hosted by Pollinations.ai. Only your brush description and settings are sent.", "Открытая модель на базе Pollinations.ai. Отправляются только описание кисти и параметры."},
    {"Your Anthropic API key (console.anthropic.com).", "Ваш ключ API Anthropic (console.anthropic.com)."},
    {"Your OpenAI API key (platform.openai.com); then Find models.", "Ваш ключ API OpenAI (platform.openai.com); затем Find models."},
    {"Private: the model runs on this computer. No key.", "Локально: модель работает на этом компьютере. Без ключа."},
    {"Private: start LM Studio's server (Developer tab), then Find models. No key.", "Локально: запустите сервер LM Studio (вкладка Developer), затем нажмите «Найти модели». Без ключа."},
    {"A vLLM server (vllm serve <model>): this computer or a GPU server at your studio.", "Сервер vLLM (vllm serve <model>): этот компьютер или GPU-сервер вашей студии."},
    {"llama-server -m model.gguf: this computer or a server at your studio. No key.", "llama-server -m model.gguf: этот компьютер или сервер вашей студии. Без ключа."},
    {"Your studio's gateway: one address for every model your studio allows (Bedrock, Vertex AI, Azure OpenAI and others behind it). A virtual key, or your studio sign-in.", "Шлюз вашей студии: единый адрес для всех моделей, разрешенных студией (Bedrock, Vertex AI, "
     "Azure OpenAI и др.). Виртуальный ключ или вход для студии."},
    {"Many models through one key (openrouter.ai/keys).", "Множество моделей по одному ключу (openrouter.ai/keys)."},
    {"Any server with an OpenAI-style /v1/chat/completions endpoint.", "Любой сервер с конечной точкой в стиле OpenAI /v1/chat/completions."},
    {"Your studio's policy doesn't allow AI requests to this address", "Политика вашей студии запрещает запросы ИИ к этому адресу"},
    {"AI features are turned off by your studio's policy", "Функции ИИ отключены политикой вашей студии"},
    {"Rate limited to a request every few seconds; if it can't be reached, a running Ollama is used instead.", "Ограничение: один запрос раз в несколько секунд; если сервис недоступен, используется "
     "запущенная Ollama."},
    {"Your studio doesn't allow this provider: pick another", "Ваша студия не разрешает этого поставщика: выберите другого"},
    // Review fixes (fix/review-voidart-2)
    {"Ctrl+Z brings them back.", "Нажмите Ctrl+Z, чтобы вернуть их."},
    {"Remove Levels Above", "Удалить уровни выше"},
    {"Remove Levels Below", "Удалить уровни ниже"},
    {"Delete view", "Удалить вид"},
    {"Destructive: four times the polygons as one plain mesh, with no lower levels to step back to. On a Part with subdivision levels it removes them (it asks first; Ctrl+Z brings them back). To keep levels, use Add Level instead.", "Деструктивно: в 4 раза больше полигонов в виде обычной сетки без нижних уровней для возврата. У "
     "Части с уровнями подразделения они будут удалены (с запросом подтверждения; Ctrl+Z вернет их). "
     "Чтобы сохранить уровни, используйте «Добавить уровень»."},
    {"Don't ask again", "Больше не спрашивать"},
    {"Dynamic needs one plain mesh: Freeze keeps the level shown and removes the others (Ctrl+Z brings them back).", "Для Dynamic требуется одна обычная сетка: «Заморозить» оставит отображаемый уровень и удалит "
     "остальные (Ctrl+Z вернет их)."},
    {"Extract makes a shell from the masked area: mask it first (Ctrl+drag on the model).", "«Извлечь» создает оболочку из замаскированной области: сначала замаскируйте ее "
     "(Ctrl+перетаскивание по модели)."},
    {"Forget this saved view.", "Забыть этот сохраненный вид."},
    {"Freeze Levels + Dynamic", "Заморозить уровни + Dynamic"},
    {"Freeze Levels and Turn On Dynamic", "Заморозить уровни и включить Dynamic"},
    {"Go back to the view saved or restored last (View > Views).", "Вернуться к последнему сохраненному или восстановленному виду (Вид > Виды)."},
    {"Go to this saved view (Numpad 0 goes to the last one used).", "Перейти к этому сохраненному виду (Numpad 0 переходит к последнему использованному)."},
    {"How dark masked areas show (also in Preferences > Interface).", "Затемнение маскированных областей (также в Настройки > Интерфейс)."},
    {"How dark masked areas show: 0 = not at all, 1 = nearly black. The default keeps the form readable under the mask.", "Степень затемнения маскированных областей: 0 = нет, 1 = почти черный. По умолчанию форма под "
     "маской остается различимой."},
    {"Keep the subdivision level shown as a plain mesh, delete the other levels and turn Dynamic on (one undo step for the levels: Ctrl+Z brings them back).", "Оставить показанный уровень подразделения как обычную сетку, удалить остальные уровни и "
     "включить Dynamic (один шаг отмены для уровней: Ctrl+Z вернет их)."},
    {"Mask Darkness", "Затемнение маски"},
    {"Mask Darkness %.2f", "Затемнение маски: %.2f"},
    {"Mask colour", "Цвет маски"},
    {"The colour masked areas show. Reset goes back to the default: the model's own colours, darkened.", "Цвет отображения замаскированных областей. «Сбросить» возвращает значение по умолчанию: "
     "собственные затемненные цвета модели."},
    {"Mask darkness", "Затемнение маски"},
    {"Mask darkness %.2f", "Затемнение маски: %.2f"},
    {"Mask first (Ctrl+drag)", "Сначала замаскируйте (Ctrl+перетаскивание)"},
    {"Non-destructive: add a subdivision level: four times the polygons, and the lower levels are kept, so you can step down to shape big forms and back up to the detail. Quads stay quads (Catmull-Clark). Smooth off divides without smoothing.", "Недеструктивно: добавить уровень подразделения. Полигонов станет в 4 раза больше, а нижние "
     "уровни сохранятся, позволяя переходить вниз для правки формы и возвращаться к деталям. "
     "Четырехугольники сохраняются (Catmull-Clark). Отключение «Сгладить» делит без сглаживания."},
    {"Remember this camera as a named view (View > Views; the name field names it). Saved with the project.", "Запомнить эту камеру как именованный вид (Вид > Виды; имя задается в поле ввода). Сохраняется "
     "вместе с проектом."},
    {"Restore View", "Восстановить вид"},
    {"Save View", "Сохранить вид"},
    {"Saved view", "Сохраненный вид"},
    {"This Part has %d subdivision levels (%s).", "У этой Части уровней подразделения: %d (%s)."},
    {"This removes your %d subdivision levels. Undo brings them back.", "Будут удалены уровни подразделения (%d). «Отменить» вернет их."},
    {"Views", "Виды"},
    {"name (optional)", "имя (необязательно)"},
    // --- Preferences > AI and live mode's confirm reasons (fix/i18n-ai-prefs) ---
    {"AI Brush and Generate 3D. Off: they are hidden and SculptForge makes no AI network calls.",
     "AI Brush и Generate 3D. Откл.: скрыты, SculptForge не выполняет сетевых вызовов ИИ."},
    {"AI services & privacy",
     "Сервисы ИИ и конфиденциальность"},
    {"Set by this computer (SF_AI or --no-ai).",
     "Задано на этом компьютере (SF_AI или --no-ai)."},
    {"Your art is never uploaded or used for training. AI features run only when you use them and can be turned off.",
     "Ваши работы никогда не выгружаются и не используются для обучения. Функции ИИ работают только "
     "при явном вызове и могут быть отключены."},
    {"Hugging Face token (hf_...)",
     "Токен Hugging Face (hf_...)"},
    {"Connects to the network",
     "Подключается к сети"},
    {"Runs a macro or script",
     "Запускает макрос или скрипт"},
    {"Runs outside programs (splat training)",
     "Запускает внешние программы (обучение splat)"},
    {"Deletes a file from your library",
     "Удаляет файл из вашей библиотеки"},
    {"Writes a program or settings file: %s",
     "Записывает файл программы или параметров: %s"},
    {"Overwrites %s",
     "Перезаписывает %s"},
    {"Writes %s (outside the project folder and the files you picked)",
     "Записывает %s (вне папки проекта и выбранных файлов)"},
    {"Reads %s (outside the project folder and the files you picked)",
     "Считывает %s (вне папки проекта и выбранных файлов)"},
    {"Saves over the project",
     "Сохраняет поверх проекта"},
    {"Replaces the scene: your unsaved changes would be lost",
     "Заменяет сцену: несохраненные изменения будут потеряны"},
    // --- Labels that were shown without tr() until 11-06 (coverage.py --raw-check), Generate 3D first ---
    {"Hyper3D Rodin (direct) - paid, your key", "Hyper3D Rodin (напрямую) - платно, ваш ключ"},
    {"Gen-2.5 Extreme Low (fastest)", "Gen-2.5 Extreme Low (самый быстрый)"},
    {"Gen-2.5 Extreme High (more credits)", "Gen-2.5 Extreme High (больше кредитов)"},
    {"Hide the Parts in %s", "Скрыть Части в %s"},
    {"Show the Parts in %s", "Показать Части в %s"},
    {"%d frames, %.1f s",
     "Кадров: %d, %.1f с"},
    {"%s  connected",
     "%s  подключено"},
    {"%s: not seen for %.0f s",
     "%s: не обнаружено %.0f с"},
    {"Fill Layer",
     "Слой заливки"},
    {"Filter alphas",
     "Фильтр Alpha"},
    {"Filter shortcuts and gestures",
     "Фильтр сочетаний клавиш и жестов"},
    {"New",
     "Создать"},
    {"Save now",
     "Сохранить сейчас"},
    {"Sculpted before? Take the quick tour",
     "Уже занимались лепкой? Пройдите быстрый тур"},
    {"Search actions",
     "Поиск действий"},
    {"Search the guide (Ctrl+F)",
     "Поиск по руководству (Ctrl+F)"},
    {"See memberships",
     "Посмотреть подписки"},
    {"Show library folder",
     "Показать папку библиотеки"},
    {"Show me",
     "Показать"},
    {"Start from a head",
     "Начать с головы"},
    {"Start the 10-minute lesson",
     "Начать 10-минутный урок"},
    {"Waiting for your phone...",
     "Ожидание телефона..."},
    {"  Designing brush%.*s",
     "  Разработка кисти%.*s"},
    {"%.1f%% of texels found no surface: raise Front / Rear",
     "Для %.1f%% текселей не найдена поверхность: увеличьте Front / Rear"},
    {"%.1f%% of the map found no surface: raise the search distance to Front %.1f%%, Rear %.1f%%",
     "Для %.1f%% карты не найдена поверхность: увеличьте дистанцию поиска до Front %.1f%%, Rear %.1f%%"},
    {"Auto distance: Front %.1f%%, Rear %.1f%%",
     "Автодистанция: Front %.1f%%, Rear %.1f%%"},
    {"Bake Again with Suggested Distance",
     "Запечь снова с рекомендуемой дистанцией"},
    {"Some texels of the last bake found no surface because the search distance was too short. Turn Auto distance off, set Front and Rear to the distances that reach the high-poly for them, and bake again.",
     "При прошлом запекании для части текселей не найдена поверхность из-за малой дистанции поиска. "
     "Отключите автодистанцию, задайте Front и Rear до достижения high-poly и запеките снова."},
    {"%d commands",
     "Команд: %d"},
    {"%d items",
     "Элементов: %d"},
    {"%dx%d in %.1f s from %zu tris",
     "%dx%d за %.1f с из треугольников: %zu"},
    {"%dx%d texture, %d layer",
     "Текстура %dx%d, слоев: %d"},
    {"%dx%d texture, %d layers",
     "Текстура %dx%d, слоев: %d"},
    {"%s  -  %s unpacked",
     "%s  -  распаковано: %s"},
    {"%s %zu branch",
     "%s, ветвей: %zu"},
    {"%s %zu branches",
     "%s, ветвей: %zu"},
    {"%s elapsed",
     "Прошло: %s"},
    {"%s elapsed  -  %d photos",
     "Прошло: %s  -  фотографий: %d"},
    {"%s elapsed, about %s left",
     "Прошло: %s, осталось около %s"},
    {"%s of memory free now (%s)",
     "Свободно памяти: %s (%s)"},
    {"%s on '%s'",
     "%s на '%s'"},
    {"%s: %s, %s, %d%%\nClick: on / off. Right-click: blend and opacity.",
     "%s: %s, %s, %d%%\nЛКМ: вкл./откл. ПКМ: смешивание и непрозрачность."},
    {"%s: roughness %.2f, metallic %.0f",
     "%s: шероховатость %.2f, металличность %.0f"},
    {"Metal reflects its surroundings: it looks dark in a dark environment.", "Металл отражает окружение: в темном окружении он выглядит темным."},
    {"%zu points, height %.3g, reach %.2f radii",
     "Точек: %zu, высота %.3g, радиус действия: %.2f"},
    {"%zu result",
     "Результатов: %zu"},
    {"%zu results",
     "Результатов: %zu"},
    {"%zu results (best 50)",
     "Результатов: %zu (лучшие 50)"},
    {"%zu splats (SH %d)",
     "Splats: %zu (SH %d)"},
    {"(contains)  Backspace: undo a letter  Enter: first match",
     "(содержит)  Backspace: удалить букву  Enter: первое совпадение"},
    {"(root selected)",
     "(выбран корень)"},
    {"(sphere %d selected)",
     "(выбрана сфера %d)"},
    {"1. Install Ollama (or use your package manager, e.g. sudo pacman -S ollama):\n      curl -fsSL https://ollama.com/install.sh | sh\n2. Start it if needed:\n      sudo systemctl enable --now ollama\n3. Download the model:\n      ollama pull qwen3:4b-instruct\n4. Pick Ollama above, then Find models.",
     "1. Установите Ollama (или используйте пакетный менеджер, например sudo pacman -S "
     "ollama):\n      curl -fsSL https://ollama.com/install.sh | sh\n2. При необходимости запустите "
     "службу:\n      sudo systemctl enable --now ollama\n3. Скачайте модель:\n      ollama pull "
     "qwen3:4b-instruct\n4. Выберите Ollama выше и нажмите «Найти модели»."},
    {"1. Install Ollama from ollama.com/download and drag it to Applications.\n2. Download the model (in Terminal):\n      ollama pull qwen3:4b-instruct\n3. Ollama runs in the menu bar. Pick Ollama above, then Find models.",
     "1. Установите Ollama с ollama.com/download и перетащите в Applications.\n2. Скачайте модель (в "
     "Terminal):\n      ollama pull qwen3:4b-instruct\n3. Ollama работает в строке меню. Выберите "
     "Ollama выше и нажмите «Найти модели»."},
    {"1. Install Ollama from ollama.com/download, or in PowerShell:\n      winget install Ollama.Ollama\n2. Download the model (in PowerShell):\n      ollama pull qwen3:4b-instruct\n3. Ollama runs in the system tray. Pick Ollama above, then Find models.",
     "1. Установите Ollama с ollama.com/download или через PowerShell:\n      winget install "
     "Ollama.Ollama\n2. Скачайте модель (в PowerShell):\n      ollama pull qwen3:4b-instruct\n3. "
     "Ollama работает в системном трее. Выберите Ollama выше и нажмите «Найти модели»."},
    {"A live display shows the frame rate, frame times (median, 95th, 99th percentile), how far the stroke trails the pointer, and memory. The result is saved as JSON beside a video of the run:",
     "На экране отображаются частота кадров, время кадров (медиана, 95-й, 99-й процентили), "
     "отставание мазка от курсора и память. Результат сохраняется в JSON рядом с видеозаписью прогона:"},
    {"A neutral human head with clean quads and eye and mouth loops, ready for a portrait.",
     "Нейтральная голова человека с чистой сеткой из четырехугольников и контурами глаз и рта, "
     "готовая для портрета."},
    {"A two-second check of the GPU, the CPU and memory, so big scenes stay smooth. Once, then again only when the graphics card, its driver or SculptForge changes. Nothing leaves this computer.",
     "Двухсекундная проверка GPU, CPU и памяти для плавной работы больших сцен. Выполняется один раз "
     "и повторяется только при смене видеокарты, драйвера или SculptForge. Данные не покидают этот "
     "компьютер."},
    {"AI features:",
     "Функции ИИ:"},
    {"AI provider",
     "Поставщик ИИ"},
    {"About %d quads, then 1 subdivision level",
     "Четырехугольников: около %d, затем 1 уровень подразделения"},
    {"Add a brush to the shelf",
     "Добавить кисть на полку"},
    {"Ctrl held: the Ctrl brush (Ctrl+click a brush on the bottom shelf sets it). Click to pick a mask brush instead, and Ctrl masks again.",
     "Зажат Ctrl: кисть для Ctrl (Ctrl+клик по кисти на нижней полке назначает ее). Кликните, чтобы "
     "выбрать маскирующую кисть, и Ctrl снова будет маскировать."},
    {"Shift+click: hold Shift to use it instead of Smooth. Ctrl+click: hold Ctrl to use it instead of the mask.",
     "Shift+клик: удерживайте Shift, чтобы использовать вместо Smooth. Ctrl+клик: удерживайте Ctrl, "
     "чтобы использовать вместо маски."},
    {"Add to bottom shelf",
     "Добавить на нижнюю полку"},
    {"All tags",
     "Все теги"},
    {"All visible Parts",
     "Все видимые Части"},
    {"Android Chrome says \"This site can't be reached\"\n(ERR_TOO_MANY_RETRIES)? Recent Chrome versions can\nblock every home-network address, even your router.\nUse Firefox on the phone instead and allow it to\nreach local devices when it asks.",
     "В Android Chrome ошибка «Не удается получить доступ к сайту»\n(ERR_TOO_MANY_RETRIES)? Недавние "
     "версии Chrome могут\nблокировать адреса домашней сети, даже ваш роутер.\nИспользуйте Firefox на "
     "телефоне и разрешите доступ\nк локальным устройствам по запросу."},
    {"Any local model or script: {input} = image, {output} = .glb/.obj to write. See docs/generators.md.",
     "Любая локальная модель или скрипт: {input} = изображение, {output} = записываемый .glb/.obj. "
     "См. docs/generators.md."},
    {"Append another Part first",
     "Сначала добавьте еще одну Часть"},
    {"Auto",
     "Авто"},
    {"Back to automatic",
     "Вернуться в авторежим"},
    {"Back to the tour",
     "Назад к туру"},
    {"Background Preview (experimental): a big brush shows under the pen while it's still being worked out.",
     "Фоновый предпросмотр (экспериментально): большая кисть отображается под пером прямо во время "
     "расчета."},
    {"Backspace: undo a letter  Enter: first match",
     "Backspace: удалить букву  Enter: первое совпадение"},
    {"Baked: %s (%.1f s, exports with GLB / USD)",
     "Запечено: %s (%.1f с, экспортируется с GLB / USD)"},
    {"Be the first: sculptforge.app/support.html",
     "Будьте первым: sculptforge.app/support.html"},
    {"Benchmark results",
     "Результаты бенчмарка"},
    {"Big meshes are faster now",
     "Большие сетки теперь работают быстрее"},
    {"Block out a base mesh from connected spheres, then Make Mesh to sculpt it.",
     "Создайте базовую сетку из соединенных сфер, затем выполните «Создать сетку» для лепки."},
    {"Branch from step %zu: %zu step, ending with \"%s\"\nClick to make it the active branch",
     "Ветвление от шага %zu: шагов: %zu, заканчивается на «%s»\nКликните, чтобы сделать эту ветку активной"},
    {"Branch from step %zu: %zu steps, ending with \"%s\"\nClick to make it the active branch",
     "Ветвление от шага %zu: шагов: %zu, заканчивается на «%s»\nКликните, чтобы сделать эту ветку активной"},
    {"Break-up %.2f",
     "Разрушение: %.2f"},
    {"Bridge folder: %s",
     "Папка Bridge: %s"},
    {"Brush Lab",
     "Лаборатория кистей"},
    {"Brush is a free, open-source Gaussian splat trainer (Apache-2.0) that runs on your graphics card - NVIDIA, AMD, Intel or Apple, no CUDA needed. SculptForge runs it as a separate program.",
     "Brush - это бесплатная программа для обучения Gaussian splat с открытым исходным кодом "
     "(Apache-2.0), работающая на видеокарте (NVIDIA, AMD, Intel или Apple) без необходимости в CUDA. "
     "SculptForge запускает ее как отдельное приложение."},
    {"Brushes",
     "Кисти"},
    {"Brushes are data only (no code), shared under CC0. Installed brushes join your library.",
     "Кисти содержат только данные (без кода) и распространяются под лицензией CC0. Установленные "
     "кисти добавляются в вашу библиотеку."},
    {"Builds a whole model from the description with a generative 3D model, then makes it sculptable.",
     "Создает целую модель по описанию с помощью генеративной 3D-модели, затем подготавливает ее к лепке."},
    {"Builds the whole model - limbs, face, back - from one picture with a reconstruction model, then makes it sculptable. Characters on a transparent background work best.",
     "Создает целую модель (конечности, лицо, спину) по одному изображению с помощью модели "
     "реконструкции, затем подготавливает ее к лепке. Лучше всего подходят персонажи на прозрачном "
     "фоне."},
    {"Built with SDL 3 (zlib), Dear ImGui (MIT), GLM (MIT), stb (MIT/public domain), ufbx (MIT/public domain), xatlas (MIT), MikkTSpace (zlib), tinyexr (BSD-3-Clause), TweetNaCl (public domain), the Lucide icons (ISC), the Inter, JetBrains Mono and Noto Sans CJK typefaces (SIL OFL 1.1) and the MIT-licensed colours of the Forge Terminal look's schemes. Starter meshes: MakeHuman (CC0). Face template: ICT-FaceKit (MIT). Environments: Poly Haven (CC0). Quad Remesh follows Instant Meshes (BSD-3-Clause). The phone link uses QR Code generator (MIT), libdatachannel and libjuice (MPL-2.0), usrsctp (BSD-3-Clause) and Mbed TLS (Apache-2.0). Plugins run in Wasmtime (Apache-2.0 with LLVM exception) and scripts in CPython (PSF). Uses libcurl (curl license) where available.",
     "Создано с использованием SDL 3 (zlib), Dear ImGui (MIT), GLM (MIT), stb (MIT/public domain), "
     "ufbx (MIT/public domain), xatlas (MIT), MikkTSpace (zlib), tinyexr (BSD-3-Clause), TweetNaCl "
     "(public domain), значков Lucide (ISC), шрифтов Inter, JetBrains Mono и Noto Sans CJK (SIL OFL "
     "1.1) и MIT-лицензированных цветов для схем оформления Forge Terminal. Начальные сетки: "
     "MakeHuman (CC0). Шаблон лица: ICT-FaceKit (MIT). Окружения: Poly Haven (CC0). Quad Remesh "
     "основан на Instant Meshes (BSD-3-Clause). Подключение телефона использует QR Code generator "
     "(MIT), libdatachannel и libjuice (MPL-2.0), usrsctp (BSD-3-Clause) и Mbed TLS (Apache-2.0). "
     "Плагины работают в Wasmtime (Apache-2.0 с исключением LLVM), а скрипты - в CPython (PSF). Где "
     "доступно, используется libcurl (лицензия curl)."},
    {"Bust, full body, hand, foot, ear, eye, stylised and creature heads, torso and bevelled primitives: Library > Tool > Starter meshes.",
     "Бюст, тело, кисть руки, стопа, ухо, глаз, стилизованные головы и головы существ, торс и "
     "примитивы с фаской: Библиотека > Инструмент > Начальные сетки."},
    {"C over the model picks its colour",
     "Клавиша C над моделью выбирает ее цвет"},
    {"C over the model picks its material",
     "Клавиша C над моделью выбирает ее материал"},
    {"COLMAP (BSD licence) works out where each photo was taken, which training needs. SculptForge runs it as a separate program.",
     "COLMAP (лицензия BSD) вычисляет положение съемки для каждого фото, что требуется для обучения. "
     "SculptForge запускает ее как отдельное приложение."},
    {"Can't reach the brush gallery: %s",
     "Не удается подключиться к галерее кистей: %s"},
    {"Capture again",
     "Захватить снова"},
    {"Captures/%s",
     "Captures/%s"},
    {"Centre and scale to the sculpt",
     "Центрировать и масштабировать по скульпту"},
    {"Check that the gallery folder exists and has an index.json. Brushes you already installed keep working.",
     "Убедитесь, что папка галереи существует и содержит index.json. Уже установленные кисти "
     "продолжат работать."},
    {"Check your internet connection and try again. Brushes you already installed keep working.",
     "Проверьте подключение к интернету и повторите попытку. Уже установленные кисти продолжат работать."},
    {"Clay at 25, 60 and 120 px, Move, Smooth, a 240 px brush, then an orbit: the scene the website's table uses (same as sculptforge --benchmark %s)",
     "Clay при 25, 60 и 120 px, Move, Smooth, кисть 240 px, затем вращение камеры: сцена из таблицы "
     "на сайте (аналогично sculptforge --benchmark %s)"},
    {"Clean floaters",
     "Очистить висячие фрагменты"},
    {"Clear Base",
     "Очистить базу"},
    {"Clear chat",
     "Очистить чат"},
    {"Clear layer",
     "Очистить слой"},
    {"Click %s.",
     "Нажмите %s."},
    {"Click a level to inspect it in the viewport.",
     "Нажмите на уровень, чтобы просмотреть его во вьюпорте."},
    {"ComfyUI - your server",
     "ComfyUI - ваш сервер"},
    {"Coming from:",
     "Источник:"},
    {"Community gallery (or a URL / folder for a studio mirror)",
     "Галерея сообщества (или URL / папка зеркала студии)"},
    {"Connected (%s), no face for %.0f s",
     "Подключено (%s), лицо не обнаружено %.0f с"},
    {"Connected - %d model installed",
     "Подключено - установлено моделей: %d"},
    {"Connected - %d models installed",
     "Подключено - установлено моделей: %d"},
    {"Contrast %.2f",
     "Контраст: %.2f"},
    {"Copy brush code",
     "Скопировать код кисти"},
    {"Copyright (C) 2026 The SculptForge contributors. This program is free software: you can redistribute it and/or modify it under the terms of the GNU General Public License, version 3 or later. It comes with ABSOLUTELY NO WARRANTY.",
     "Copyright (C) 2026 The SculptForge contributors. Данная программа является свободным "
     "программным обеспечением: вы можете распространять и/или изменять ее на условиях лицензии GNU "
     "General Public License версии 3 или более поздней. Программа предоставляется БЕЗ КАКИХ-ЛИБО "
     "ГАРАНТИЙ."},
    {"Create",
     "Создать"},
    {"Custom bridge folder (optional)",
     "Пользовательская папка Bridge (необязательно)"},
    {"Delete '%s' from your brush library?",
     "Удалить «%s» из библиотеки кистей?"},
    {"Delete Sphere",
     "Удалить сферу"},
    {"Describe a brush the way you'd describe it to another sculptor.",
     "Опишите кисть так, как вы описали бы ее коллеге-скульптору."},
    {"Describe one object: \"a stylised dragon head with curled horns\", \"a cartoon fox sitting\".",
     "Опишите один объект: «стилизованная голова дракона с закрученными рогами», «сидящий мультяшный лис»."},
    {"Detected %s, %s -> %s",
     "Обнаружено %s, %s -> %s"},
    {"DirectX (Y-)",
     "DirectX (Y-)"},
    {"Displacement: mid-grey = 0, white = +%.4g",
     "Смещение: средне-серый = 0, белый = +%.4g"},
    {"Downloading...",
     "Скачивание..."},
    {"Draft brushes: always",
     "Черновые кисти: всегда"},
    {"Draft brushes: automatic",
     "Черновые кисти: авто"},
    {"Draft brushes: never",
     "Черновые кисти: никогда"},
    {"Drag the dots to move the landmarks (the other side follows). The lines are the loops Quad Remesh will follow.",
     "Перетащите точки, чтобы переместить ориентиры (другая сторона следует за ними). Линии "
     "показывают лупы, которым следует Quad Remesh."},
    {"Drop on a shelf to add",
     "Перетащите на полку, чтобы добавить"},
    {"Drop on a shelf to move, elsewhere to remove",
     "Перетащите на полку, чтобы переместить, в другое место - чтобы удалить"},
    {"Effort",
     "Усилие"},
    {"Either way: Preferences > Interface > Look changes it later.",
     "В любом случае: Настройки > Интерфейс > Внешний вид изменят это позже."},
    {"Exchange folder: %s",
     "Папка обмена: %s"},
    {"Export Bridge file...",
     "Экспорт файла Bridge..."},
    {"Faces down",
     "Смотрит вниз"},
    {"Faces the camera",
     "К камере"},
    {"Faces up",
     "Смотрит вверх"},
    {"Fit",
     "Вписать"},
    {"Flip",
     "Отразить"},
    {"A file with this name is already there: Replace writes over it.",
     "Файл с таким именем уже существует: «Заменить» перезапишет его."},
    {"Folder: %s",
     "Папка: %s"},
    {"Founding Members",
     "Участники-основатели"},
    {"Free and open-source digital sculpting.",
     "Бесплатный цифровой скульптинг с открытым исходным кодом."},
    {"From image",
     "Из изображения"},
    {"From text",
     "Из текста"},
    {"From text, Hunyuan3D 3.1 Rapid runs. Choose a Rodin model to use Rodin for text.",
     "Для текста запускается Hunyuan3D 3.1 Rapid. Выберите модель Rodin, чтобы использовать Rodin для "
     "текста."},
    {"Full 3D model (AI reconstruction)",
     "Полная 3D-модель (ИИ-реконструкция)"},
    {"Full guide: Windows, macOS, Linux, LM Studio",
     "Полное руководство: Windows, macOS, Linux, LM Studio"},
    {"GLB + blend shapes",
     "GLB + blend shapes"},
    {"GPU memory budget (GB)",
     "Лимит памяти GPU (GB)"},
    {"Gallery",
     "Галерея"},
    {"Gamma %.2f",
     "Гамма %.2f"},
    {"Generate 3D model",
     "Сгенерировать 3D-модель"},
    {"Generate LOD chain",
     "Сгенерировать цепочку LOD"},
    {"Generate the shapes first.",
     "Сначала сгенерируйте формы."},
    {"Get a key at fal.ai/dashboard/keys",
     "Получите ключ на fal.ai/dashboard/keys"},
    {"Get a key at meshy.ai (API settings)",
     "Получите ключ на meshy.ai (параметры API)"},
    {"Getting to know this computer",
     "Определение параметров компьютера"},
    {"Got it",
     "Понятно"},
    {"HF token",
     "Токен HF"},
    {"Height",
     "Высота"},
    {"Height %.2f",
     "Высота %.2f"},
    {"Height alpha",
     "Alpha высоты"},
    {"Hide layer",
     "Скрыть слой"},
    {"Hold Alt for the scripting parameters.",
     "Удерживайте Alt для параметров скриптов."},
    {"Hold Ctrl over any control to see what it does. The User Guide (Shift+F1) explains every tool, and the quick tour shows what is where.",
     "Наведите курсор с Ctrl на любой элемент, чтобы увидеть его назначение. Руководство (Shift+F1) "
     "описывает каждый инструмент, а краткий обзор покажет, что где находится."},
    {"How to share results",
     "Как поделиться результатами"},
    {"Hugging Face - free models",
     "Hugging Face - бесплатные модели"},
    {"Hunyuan3D 2 (Tencent) - free",
     "Hunyuan3D 2 (Tencent) - бесплатно"},
    {"Hunyuan3D 2 mini Turbo (Tencent) - free, fastest",
     "Hunyuan3D 2 mini Turbo (Tencent) - бесплатно, быстрее всех"},
    {"Hunyuan3D 2.1 (Tencent) - free, no token",
     "Hunyuan3D 2.1 (Tencent) - бесплатно, без токена"},
    {"Hunyuan3D 3.1 Rapid (Tencent) - fast",
     "Hunyuan3D 3.1 Rapid (Tencent) - быстро"},
    {"Hunyuan3D licence",
     "Лицензия Hunyuan3D"},
    {"Hunyuan3D models are under the Tencent Hunyuan Community License, which doesn't cover use in the EU, UK or South Korea. There, choose TRELLIS.2 (free token) or another model.",
     "Модели Hunyuan3D доступны по лицензии Tencent Hunyuan Community License, которая не действует в "
     "ЕС, Великобритании и Южной Корее. В них выберите TRELLIS.2 (бесплатный токен) или другую модель."},
    {"Import Bridge file...",
     "Импорт файла Bridge..."},
    {"Imports (or updates) the asset in the open Unreal Editor.\nNeeds the Python Editor Script Plugin and Project Settings > Python > Enable Remote Execution.",
     "Импортирует (или обновляет) ассет в открытом Unreal Editor.\nТребуются плагин Python Editor "
     "Script и Project Settings > Python > Enable Remote Execution."},
    {"In ComfyUI use Workflow > Export (API). The Load Image node (title it sf_image) gets the picture; the first mesh it saves is imported. See docs/comfyui.md.",
     "В ComfyUI выберите Workflow > Export (API). Нода Load Image (назовите ее sf_image) получает "
     "изображение; первая сохраненная ею сетка импортируется. См. docs/comfyui.md."},
    {"In ComfyUI use Workflow > Export (API). The node titled sf_prompt gets the description; the first mesh it saves is imported. See docs/comfyui.md.",
     "В ComfyUI выберите Workflow > Export (API). Нода sf_prompt получает описание; первая "
     "сохраненная ею сетка импортируется. См. docs/comfyui.md."},
    {"In Unreal: Project Settings > Plugins > Python > Advanced:\nMulticast Time-To-Live = 1, Multicast Bind Address = 0.0.0.0",
     "В Unreal: Project Settings > Plugins > Python > Advanced:\nMulticast Time-To-Live = 1, "
     "Multicast Bind Address = 0.0.0.0"},
    {"In high %.2f",
     "Вход макс. %.2f"},
    {"In low %.2f",
     "Вход мин. %.2f"},
    {"Inflates the outline into a rounded blob - good for simple shapes, not characters.",
     "Надувает контур в округлую форму - подходит для простых фигур, не для персонажей."},
    {"Insert a copy of another Part into the active one",
     "Вставить копию другой Части в активную"},
    {"Install .sfbrush...",
     "Установить .sfbrush..."},
    {"Install a brush someone shared: a brush code (sfbrush1:...) or .sfbrush text on the clipboard (Ctrl+V in the viewport)",
     "Установите кисть, которой поделились: код кисти (sfbrush1:...) или текст .sfbrush в буфере "
     "обмена (Ctrl+V во вьюпорте)"},
    {"Its .sfbrush file is removed. Copy its brush code first if you might want it back.",
     "Ее файл .sfbrush удален. Сначала скопируйте код кисти, если захотите вернуть ее."},
    {"Keep my layout",
     "Оставить мою раскладку"},
    {"KelvinGrab moves like Move with elastic, volume-keeping falloff. KelvinTwist and KelvinScale act where you press: drag right to turn clockwise or swell, left to turn back or pinch. KelvinSnake pulls tapering horns. Detail Clone stamps the VDM brush's map along the stroke: capture one from the model with Capture from view.",
     "KelvinGrab перемещает как Move с эластичным спадом, сохраняющим объем. KelvinTwist и "
     "KelvinScale действуют в месте нажатия: потяните вправо для вращения по часовой стрелке или "
     "раздувания, влево - для обратного вращения или сжатия. KelvinSnake вытягивает сужающиеся рога. "
     "Detail Clone штампует карту VDM-кисти вдоль мазка: захватите ее с модели с помощью «Захват из "
     "вида»."},
    {"LOD chain (GLB per level)",
     "Цепочка LOD (GLB на уровень)"},
    {"LODs",
     "LOD"},
    {"Laptop / Budget",
     "Ноутбук / Бюджетный"},
    {"Learns from frames while the view moves.",
     "Обучается на кадрах при перемещении вида."},
    {"Legacy",
     "Устаревшие"},
    {"Level %.2f",
     "Уровень %.2f"},
    {"Light areas rise: logos, coins, emblems, height maps, texture photos.",
     "Светлые области поднимаются: логотипы, монеты, эмблемы, карты высот, фото текстур."},
    {"Linux: allow port %d (TCP and UDP) through the\nfirewall, e.g. sudo ufw allow from\n<your network>/24 to any port %d",
     "Linux: разрешите порт %d (TCP и UDP) в\nбрандмауэре, например sudo ufw allow from\n<ваша "
     "сеть>/24 to any port %d"},
    {"Lit Spheres (no folder)",
     "Lit Spheres (без папки)"},
    {"Live over %s, %.0f fps",
     "Трансляция через %s, %.0f fps"},
    {"Load",
     "Загрузить"},
    {"Loading the brush gallery...",
     "Загрузка галереи кистей..."},
    {"Lock against painting",
     "Заблокировать от рисования"},
    {"Make relief",
     "Создать рельеф"},
    {"Manual overrides",
     "Ручные переопределения"},
    {"Mask brushes (Ctrl)",
     "Кисти маски (Ctrl)"},
    {"Mask stroke (Ctrl)",
     "Мазок маски (Ctrl)"},
    {"Material Channels",
     "Каналы материала"},
    {"Maybe later",
     "Может позже"},
    {"Meshy - paid, your key",
     "Meshy - платно, ваш ключ"},
    {"Model id",
     "ID модели"},
    {"More starter meshes",
     "Больше начальных сеток"},
    {"The rest of the tool row: it did not fit this window's width.", "Остальная часть панели инструментов: она не поместилась по ширине этого окна."},
    {"More",
     "Еще"},
    {"Motion proxy from (M triangles)",
     "Прокси движения от (млн треугольников)"},
    {"Move to folder",
     "Переместить в папку"},
    {"My generator command",
     "Моя команда генератора"},
    {"Name of the new VDM",
     "Имя нового VDM"},
    {"Needs the SculptForge add-on in Blender\n(Help > User Guide > Working with Blender).",
     "Требуется аддон SculptForge в Blender\n(Справка > Руководство > Работа с Blender)."},
    {"Needs the SculptForge shelf script in Maya\n(Help > User Guide > Working with Maya).",
     "Требуется скрипт полки SculptForge в Maya\n(Справка > Руководство > Работа с Maya)."},
    {"Neutral grey panels with one orange accent, and the SculptForge layout: menus by task, a status bar and a one-row tool shelf. Your layout stays as it is unless you try it.",
     "Нейтральные серые панели с одним оранжевым акцентом и раскладка SculptForge: меню по задачам, "
     "строка состояния и однорядная полка инструментов. Ваша раскладка останется без изменений, пока "
     "вы ее не опробуете."},
    {"New folder...",
     "Новая папка..."},
    {"New from Starter Mesh",
     "Создать из начальной сетки"},
    {"New to SculptForge? A quick tour",
     "Впервые в SculptForge? Краткий обзор"},
    {"New to SculptForge? A two-minute tour shows where everything is.",
     "Впервые в SculptForge? Двухминутный обзор покажет, где все находится."},
    {"Next",
     "Далее"},
    {"No UVs: Auto UV makes them",
     "Нет UV: Auto UV создаст их"},
    {"This graphics chip cannot show the texture on a model this dense. Painting still goes into the texture (see it in the UV view or export it); lower the triangle count to see it on the model.",
     "Этот графический чип не может отобразить текстуру на столь плотной модели. Рисование "
     "по-прежнему идет в текстуру (ее видно в UV-виде или при экспорте); уменьшите число "
     "треугольников, чтобы увидеть ее на модели."},
    {"This graphics chip rejected drawing the texture on the model. Painting still goes into the texture (see it in the UV view or export it). Help > Copy log to clipboard shows what failed.",
     "Этот графический чип отклонил отрисовку текстуры на модели. Рисование по-прежнему идет в "
     "текстуру (ее видно в UV-виде или при экспорте). Справка > Скопировать лог в буфер обмена "
     "покажет, что пошло не так."},
    {"No UVs: Tool > Texture Image > Auto UV",
     "Нет UV: Инструмент > Изображение текстуры > Auto UV"},
    {"No alpha matches \"%s\"",
     "Нет Alpha, совпадающей с «%s»"},
    {"No alpha",
     "Без Alpha"},
    {"Round (no alpha)",
     "Круглая (без Alpha)"},
    {"No brush matches \"%s\"",
     "Нет кисти, совпадающей с «%s»"},
    {"No brushes match your search.",
     "По вашему запросу кистей не найдено."},
    {"No camera? Open this in the phone's browser:",
     "Нет камеры? Откройте это в браузере телефона:"},
    {"No default bridge folder on this system;\nBridge files still import and export.",
     "В системе нет стандартной папки Bridge;\nфайлы Bridge по-прежнему импортируются и экспортируются."},
    {"No face found: Place by hand, or Finish without face loops.",
     "Лицо не найдено: укажите вручную или завершите без лупов лица."},
    {"No menus",
     "Без меню"},
    {"No parameters.",
     "Нет параметров."},
    {"No thanks",
     "Нет, спасибо"},
    {"Noise size %.3f",
     "Размер шума %.3f"},
    {"Normal view",
     "Обычный вид"},
    {"Not enough free memory for %s: it will be skipped. Close other apps first.",
     "Недостаточно свободной памяти для %s: операция будет пропущена. Сначала закройте другие приложения."},
    {"SculptForge runs on its members",
     "SculptForge существует благодаря участникам"},
    {"It's free for everyone. If it helps your work, $5 a month keeps new versions coming every few days.",
     "Программа бесплатна для всех. Если она помогает в работе, $5 в месяц обеспечивают выход новых "
     "версий каждые несколько дней."},
    {"Not now",
     "Не сейчас"},
    {"Terms & refunds", "Условия и возврат"},
    {"Nothing about memberships for a week.",
     "Не напоминать об участии неделю."},
    {"Off (raw mesh)",
     "Выкл. (исходная сетка)"},
    {"Off in this run: tests, renders and recordings use fixed settings.",
     "Отключено в этом запуске: тесты, рендеры и записи используют фиксированные параметры."},
    {"Off: choose an exchange folder first.",
     "Отключено: сначала выберите папку обмена."},
    {"Offline - showing the gallery from your last visit (%s).",
     "Автономно - показана галерея с вашего последнего визита (%s)."},
    {"Offline and instant, but only a puffy blockout of the outline - not a real reconstruction.",
     "Автономно и мгновенно, но лишь дутый блокаут контура - не настоящая реконструкция."},
    {"Offline blockout (inflate silhouette)",
     "Автономный блокаут (раздувание силуэта)"},
    {"Offline: no outside connections. Updates come only from your studio's channel.",
     "Автономно: нет внешних подключений. Обновления приходят только из канала вашей студии."},
    {"On a dense scan with micro levels, big brushes now keep up with the pen and the view turns smoothly right after a stroke.",
     "На плотном скане с микроуровнями большие кисти теперь поспевают за пером, а вид вращается "
     "плавно сразу после мазка."},
    {"On the phone: %s",
     "На телефоне: %s"},
    {"On the phone: Face capture. The front camera tracks 52 expressions on the phone; only the numbers come here.",
     "На телефоне: захват лица. Фронтальная камера отслеживает 52 выражения на телефоне; сюда "
     "приходят только числа."},
    {"One line of text to share in chat, email or a forum",
     "Одна строка текста, чтобы поделиться в чате, почте или на форуме"},
    {"Only brushes in your own library can be deleted",
     "Удалить можно только кисти из собственной библиотеки"},
    {"Onto %s (%zu tris, UVs)",
     "На %s (треугольников: %zu, UV)"},
    {"Open or drop a .ply capture (Polycam, Luma, Postshot, Scaniverse...) to sculpt against it.",
     "Откройте или перетащите захват .ply (Polycam, Luma, Postshot, Scaniverse...), чтобы "
     "скульптировать по нему."},
    {"Open the User Guide",
     "Открыть руководство пользователя"},
    {"OpenGL (Y+)",
     "OpenGL (Y+)"},
    {"Opens it in SculptForge; the tour waits at the bottom.",
     "Открывает это в SculptForge; обзор ждет внизу."},
    {"Opens sculptforge.app/support.html in your browser.",
     "Открывает sculptforge.app/support.html в вашем браузере."},
    {"Or drop a sketch, concept, logo, photo or height map onto the window.",
     "Или перетащите в окно эскиз, концепт, логотип, фото или карту высот."},
    {"Image size", "Размер изображения"},
    {"Other file (API format)...",
     "Другой файл (формат API)..."},
    {"Output folder (default: last export's)",
     "Папка вывода (по умолчанию: из прошлого экспорта)"},
    {"Output folder (default: project / library)",
     "Папка вывода (по умолчанию: проект / библиотека)"},
    {"Own micro level",
     "Собственный микроуровень"},
    {"Own top subdivision level",
     "Собственный верхний уровень подразделения"},
    {"Page won't open? Use Firefox on the phone: some Chrome versions block home-network addresses.",
     "Страница не открывается? Используйте Firefox на телефоне: некоторые версии Chrome блокируют "
     "адреса локальной сети."},
    {"Pause",
     "Пауза"},
    {"Pen detected",
     "Перо обнаружено"},
    {"Performance settings",
     "Параметры производительности"},
    {"Phone and computer on the same Wi-Fi. No app to install.",
     "Телефон и компьютер в одной сети Wi-Fi. Никаких приложений устанавливать не нужно."},
    {"Pick a look:",
     "Выберите тему:"},
    {"Play",
     "Воспроизвести"},
    {"Preparing the model for the phone...",
     "Подготовка модели для телефона..."},
    {"Press Esc to stop the run.",
     "Нажмите Esc, чтобы остановить выполнение."},
    {"Pressure -",
     "Нажим -"},
    {"Project page",
     "Страница проекта"},
    {"Projects the image onto the model from the current view as surface detail (uses the active layer).",
     "Проецирует изображение на модель из текущего вида как деталь поверхности (использует активный слой)."},
    {"Proof mode measures how responsive sculpting is on this computer. For each mesh size it builds a sphere with subdivision levels, then plays a scripted pen stroke through the same code your pen goes through (240 samples a second), with a normal and a large brush, and turns the view.",
     "Режим проверки измеряет отзывчивость скульптинга на этом компьютере. Для каждого размера сетки "
     "строится сфера с уровнями подразделения, затем воспроизводится программный мазок пера через тот "
     "же код, что и реальное перо (240 сэмплов в секунду), обычной и большой кистью, и вращается вид."},
    {"Q W E R: Draw, Move, Scale, Rotate; Shift+W: All",
     "Q W E R: Draw, Move, Scale, Rotate; Shift+W: Все"},
    {"Quad Remesh (default): clean quads ready for sculpting and subdividing, with one subdivision level holding the detail. Voxel remesh: an even, watertight triangle surface. Off: the model as the service made it.",
     "Quad Remesh (по умолчанию): чистые четырехугольники, готовые к скульптингу и подразделению, с "
     "одним уровнем подразделения для сохранения деталей. Воксельный ремеш: равномерная герметичная "
     "поверхность из треугольников. Выкл.: модель в том виде, как ее создал сервис."},
    {"Quad Remesh 2",
     "Quad Remesh 2"},
    {"Questions, tips and work in progress: opens the invite in your browser.",
     "Вопросы, советы и текущая работа: открывает приглашение в браузере."},
    {"Quick shapes (offline)",
     "Быстрые формы (автономно)"},
    {"Radius %.0f px",
     "Радиус %.0f px"},
    {"Receive",
     "Получить"},
    {"Received",
     "Получено"},
    {"Receiving %s (%s)",
     "Получение %s (%s)"},
    {"Reduction",
     "Упрощение"},
    {"Refresh",
     "Обновить"},
    {"Refresh failed: %s",
     "Сбой обновления: %s"},
    {"Regenerate",
     "Сгенерировать заново"},
    {"Result: %s",
     "Результат: %s"},
    {"Reveal in folder",
     "Показать в папке"},
    {"Right-click to share, rename or delete",
     "Правый клик, чтобы поделиться, переименовать или удалить"},
    {"Rodin 2.5 Fast (Hyper3D) - cheaper",
     "Rodin 2.5 Fast (Hyper3D) - дешевле"},
    {"Root sphere",
     "Корневая сфера"},
    {"Run a model on this computer",
     "Запустить модель на этом компьютере"},
    {"Runs a workflow on your own ComfyUI - this computer or a studio GPU server - with whatever models it has (Hunyuan3D, TRELLIS and more). Nothing goes anywhere else.",
     "Запускает workflow в вашем ComfyUI - на этом компьютере или студийном GPU-сервере - с любыми "
     "имеющимися моделями (Hunyuan3D, TRELLIS и др.). Данные больше никуда не передаются."},
    {"Runs free on Hugging Face's shared GPUs with a small daily allowance. A free token (huggingface.co/settings/tokens, read access) raises it; TRELLIS.2 needs one.",
     "Работает бесплатно на общих GPU Hugging Face с небольшим ежедневным лимитом. Бесплатный токен "
     "(huggingface.co/settings/tokens, доступ на чтение) увеличивает его; для TRELLIS.2 он необходим."},
    {"Runs on Hugging Face's shared GPUs with your account's free daily allowance.",
     "Работает на общих GPU Hugging Face в пределах бесплатного дневного лимита вашего аккаунта."},
    {"Same Wi-Fi: not a guest network, not mobile data.",
     "Одна сеть Wi-Fi: не гостевая сеть, не мобильные данные."},
    {"Save .sfbrush...",
     "Сохранить .sfbrush..."},
    {"Save as .sfbrush...",
     "Сохранить как .sfbrush..."},
    {"Save settings",
     "Сохранить параметры"},
    {"Save splats...",
     "Сохранить splats..."},
    {"Save your brush from Brush Lab, then open a pull request on the gallery.\nOpens %s",
     "Сохраните кисть из Brush Lab, затем откройте pull request в галерее.\nОткрывает %s"},
    {"Saved in %s/Captures. Only devices on your network can connect, and only while this window is open.",
     "Сохранено в %s/Captures. Подключиться могут только устройства из вашей сети и только пока "
     "открыто это окно."},
    {"Scan with your phone's camera",
     "Сканировать камерой телефона"},
    {"Sculpt a stroke to see what it costs.",
     "Сделайте мазок, чтобы оценить нагрузку."},
    {"Sculpt expressions & correctives;\nexported as glTF morph targets.",
     "Скульптинг мимики и коррекций;\nэкспорт как morph targets glTF."},
    {"Sculpt to splats",
     "Скульптинг в splats"},
    {"SculptForge has a new look",
     "У SculptForge новый внешний вид"},
    {"Search brushes (scales, skin, stone...)",
     "Поиск кистей (чешуя, кожа, камень...)"},
    {"Selection brushes (Ctrl+Shift)",
     "Кисти выделения (Ctrl+Shift)"},
    {"Selection stroke (Ctrl+Shift)",
     "Мазок выделения (Ctrl+Shift)"},
    {"Send",
     "Отправить"},
    {"Sending to Unreal...",
     "Отправка в Unreal..."},
    {"Server",
     "Сервер"},
    {"Several networks? Pick the Wi-Fi one under Network.",
     "Несколько сетей? Выберите сеть Wi-Fi в разделе «Сеть»."},
    {"Share yours",
     "Поделитесь своей"},
    {"Shift snaps (15 deg, grid, 10%). Alt+drag the gizmo: move it only. Alt+click the model: pivot there.",
     "Shift включает привязку (15 deg, сетка, 10%). Alt+перетаскивание гизмо: только перемещение. "
     "Alt+клик по модели: опорная точка там."},
    {"Show layer",
     "Показать слой"},
    {"Show only the active Part",
     "Показать только активную Часть"},
    {"Show the folder",
     "Показать папку"},
    {"Show the memberships",
     "Показать варианты участия"},
    {"Membership", "Участие"},
    {"SculptForge is free and stays free. Members get a say in what we build, their requests built first, and their name in the credits.",
     "SculptForge бесплатен и останется бесплатным. Участники влияют на разработку, их запросы "
     "реализуются первыми, а имена попадают в титры."},
    {"Show the other Parts again",
     "Снова показать остальные Части"},
    {"Sign in with GitHub (the member builds' sign-in): no more cards.",
     "Вход через GitHub (для сборок участников): без банковских карт."},
    {"Silhouette blockout",
     "Блокаут силуэта"},
    {"Skeletal mesh with %zu morph targets.",
     "Скелетная сетка, morph targets: %zu."},
    {"Skip",
     "Пропустить"},
    {"Softness %.2f",
     "Мягкость %.2f"},
    {"Software (safe mode)",
     "Программный (безопасный режим)"},
    {"Splat training needs Brush",
     "Для обучения splat требуется Brush"},
    {"Splat training needs COLMAP",
     "Для обучения splat требуется COLMAP"},
    {"Stable Fast 3D (Stability AI) - free, quick and simple",
     "Stable Fast 3D (Stability AI) - бесплатно, быстро и просто"},
    {"Stamp from this view",
     "Штамп из этого вида"},
    {"Stamp onto model",
     "Штамп на модель"},
    {"Stamp with Drag Stamp (drag sets size and turn) or Slide Stamp. Intensity 50 presses the map at its own size; Alt digs it in. A VDM moves points sideways, so it needs a dense mesh: divide first, and stamp at the highest subdivision level.",
     "Штампуйте с помощью Drag Stamp (перетаскивание задает размер и поворот) или Slide Stamp. "
     "Интенсивность 50 выдавливает карту в исходном размере; Alt вдавливает внутрь. VDM смещает точки "
     "в стороны, поэтому требуется плотная сетка: сначала подразделите и штампуйте на максимальном "
     "уровне подразделения."},
    {"Start",
     "Старт"},
    {"Static mesh with %d LODs.",
     "Статическая сетка, уровней LOD: %d."},
    {"Step %d: %s (%s)\n%u %s, %s%s\nClick or drag to show the model here; right-click to re-tune",
     "Шаг %d: %s (%s)\n%u %s, %s%s\nКликните или перетащите, чтобы показать модель здесь; правый клик "
     "для перенастройки"},
    {"Stop",
     "Стоп"},
    {"Stop download",
     "Остановить скачивание"},
    {"Strokes",
     "Мазки"},
    {"Subdivision limit (M triangles)",
     "Предел подразделения (млн треугольников)"},
    {"Supporters",
     "Спонсоры"},
    {"TRELLIS.2 (Microsoft) - detailed, open model",
     "TRELLIS.2 (Microsoft) - детализированная открытая модель"},
    {"TRELLIS.2 (Microsoft, MIT) - Best detail (needs a Hugging Face PRO token)",
     "TRELLIS.2 (Microsoft, MIT) - Лучшая детализация (нужен токен Hugging Face PRO)"},
    {"TRELLIS.2 needs a Hugging Face PRO token; without one it stops and asks you to pick another model.",
     "Для TRELLIS.2 нужен токен Hugging Face PRO; без него генерация останавливается и просит выбрать другую модель."},
    {"Take the tour",
     "Пройти обзор"},
    {"Tap View in AR on the phone: the active Part (or the scene) stands on your desk.",
     "Нажмите «View in AR» на телефоне: активная Часть (или сцена) появится на вашем столе."},
    {"Target: automatic",
     "Цель: авто"},
    {"Short slides: remeshing, dynamic topology, Parts, posing, texturing and rendering, each with a Show me button.",
     "Короткие слайды: ремешинг, динамическая топология, Части, позирование, текстурирование и рендеринг, каждый с кнопкой Показать."},
    {"Test connection",
     "Проверить соединение"},
    {"Text to 3D (AI)",
     "Текст в 3D (ИИ)"},
    {"Thank you to everyone who supports SculptForge:",
     "Спасибо всем, кто поддерживает SculptForge:"},
    {"The %s brush of the same name is used again.",
     "Кисть %s с тем же именем используется снова."},
    {"The %s brush stays as it is; the renamed copy goes into your library.",
     "Кисть %s остается как есть; переименованная копия отправляется в вашу библиотеку."},
    {"The 2.5 GB model needs about 4 GB of free memory and works without a graphics card (10-20 s per brush on a laptop CPU, a few seconds with a GPU).",
     "Модели размером 2.5 GB требуется около 4 GB свободной памяти, она работает без видеокарты "
     "(10-20 s на кисть на процессоре ноутбука, несколько секунд с GPU)."},
    {"The 52 Apple ARKit blend shapes for rigs and live face capture, fitted to this head.",
     "52 blend shapes Apple ARKit для ригов и прямого захвата лица, подогнанные под эту голову."},
    {"The current scene is replaced. Save your work first.",
     "Текущая сцена заменяется. Сначала сохраните работу."},
    {"Founding Members are our first %d yearly members: a badge, their name in the credits and their price locked for good.",
     "Founding Members: наши первые %d участников с годовой подпиской. Значок, имя в титрах и зафиксированная навсегда цена."},
    {"Founding Members, our first %d yearly members, with our thanks for good:",
     "Founding Members, наши первые %d участников с годовой подпиской, с нашей вечной благодарностью:"},
    {"The gallery is empty.",
     "Галерея пуста."},
    {"The page may be closed or the phone asleep: open it again to carry on.",
     "Возможно, страница закрыта или телефон заблокирован: откройте ее снова, чтобы продолжить."},
    {"The phone can't open the page?",
     "Телефон не может открыть страницу?"},
    {"The phone link couldn't start.",
     "Не удалось установить связь с телефоном."},
    {"There is no ready-made %s for this computer. %s",
     "Для этого компьютера нет готового %s. %s"},
    {"Thickness",
     "Толщина"},
    {"Third-party notices",
     "Уведомления сторонних авторов"},
    {"This build has no WebRTC, so the phone's face page can't connect.",
     "В этой сборке нет WebRTC, поэтому страница лица на телефоне не может подключиться."},
    {"This code expires in %.0f s",
     "Срок действия кода истекает через %.0f s"},
    {"This computer isn't on a local network.",
     "Этот компьютер не подключен к локальной сети."},
    {"This stays in the Model tooltip.",
     "Останется во всплывающей подсказке модели."},
    {"Threads (next start)",
     "Потоки (следующий запуск)"},
    {"Tier: automatic",
     "Уровень: авто"},
    {"Tools",
     "Инструменты"},
    {"Train from capture",
     "Обучить по захвату"},
    {"Trainer: Brush is not installed yet (it is offered when you start).",
     "Тренер: Brush еще не установлен (предлагается при запуске)."},
    {"Training - progress is over the viewport",
     "Обучение - ход процесса над вьюпортом"},
    {"Training splat - %s",
     "Обучение splat - %s"},
    {"Try an idea below, or ask for changes to the selected brush, like \"sharper\" or \"less buildup\".",
     "Попробуйте вариант ниже или запросите изменения выбранной кисти, например «sharper» или «less "
     "buildup»."},
    {"Try it",
     "Опробовать"},
    {"Open %s", "Открыть: %s"},
    {"Turn 90",
     "Повернуть на 90"},
    {"Turn off VPNs on the phone and the computer.",
     "Отключите VPN на телефоне и компьютере."},
    {"Turn upside down (most captures are)",
     "Перевернуть вверх ногами (как большинство захватов)"},
    {"Two settings in Preferences > Performance help most on big meshes:",
     "Два параметра в Настройки > Производительность наиболее полезны для больших сеток:"},
    {"Type a letter to narrow the brushes, then press its orange key",
     "Введите букву, чтобы сузить выбор кистей, затем нажмите ее оранжевую клавишу"},
    {"Type help and press Enter to list the commands.",
     "Введите help и нажмите Enter для вывода списка команд."},
    {"UVs, no texture yet",
     "UV, текстуры пока нет"},
    {"Unlock (allow painting)",
     "Разблокировать (разрешить рисование)"},
    {"Uploads per frame (MB)",
     "Загрузка за кадр (MB)"},
    {"Use",
     "Использовать"},
    {"Using FAL_KEY from the environment.",
     "Используется FAL_KEY из переменных окружения."},
    {"Using MESHY_API_KEY from the environment.",
     "Используется MESHY_API_KEY из переменных окружения."},
    {"Value %.2f",
     "Значение %.2f"},
    {"View budget (M triangles)",
     "Бюджет вида (M треугольников)"},
    {"View in AR",
     "Просмотр в AR"},
    {"View resolution 75%: draws about half the pixels, for integrated graphics and big screens.",
     "Разрешение вида 75%: отрисовывает около половины пикселей, для встроенной графики и больших экранов."},
    {"Remove flat background",
     "Удалить плоский фон"},
    {"Drops the flat plane a picture's background often becomes (a wall behind or ground under the subject) before the model lands. A relief or coin on its own is kept. Undo brings a removed plane back.",
     "Удаляет плоскую плоскость, в которую часто превращается фон изображения (стену сзади или землю "
     "под объектом), до размещения модели. Отдельный барельеф или монета сохраняются. Отменить "
     "возвращает удаленную плоскость."},
    {"Voxel remesh",
     "Воксельный ремеш"},
    {"Welcome to SculptForge",
     "Добро пожаловать в SculptForge"},
    {"Windows: allow SculptForge on private networks\nwhen the firewall asks.",
     "Windows: разрешите SculptForge доступ к частным сетям\nпри запросе брандмауэра."},
    {"Workflow",
     "Рабочий процесс"},
    {"Working...",
     "Обработка..."},
    {"Workstation",
     "Рабочая станция"},
    {"Your first sculpt: a cute owl head from this sphere, step by step, in about ten minutes.",
     "Ваш первый скульпт: милая голова совы из этой сферы, шаг за шагом, примерно за десять минут."},
    {"and type the code  %.3s %.3s",
     "и введите код  %.3s %.3s"},
    {"by %s  -  %s  -  %s",
     "от %s  -  %s  -  %s"},
    {"e.g. bark of an old oak tree",
     "напр. кора старого дуба"},
    {"editable",
     "редактируемый"},
    {"face_weights isn't in this build: the model doesn't move yet.",
     "Параметр face_weights отсутствует в этой сборке: модель пока не двигается."},
    {"fal.ai - paid, your key",
     "fal.ai - платно, ваш ключ"},
    {"help, or a command such as  remesh resolution=200",
     "help или команда вида  remesh resolution=200"},
    {"high",
     "высокий"},
    {"low",
     "низкий"},
    {"medium",
     "средний"},
    {"macOS: allow incoming connections for SculptForge\n(System Settings > Network > Firewall).",
     "macOS: разрешите входящие подключения для SculptForge\n(Системные настройки > Сеть > Брандмауэр)."},
    {"not found (photos without positions need it)",
     "не найдено (требуется для фото без позиций)"},
    {"not found (videos need it)",
     "не найдено (требуется для видео)"},
    {"not installed",
     "не установлено"},
    {"off",
     "выкл."},
    {"opacity %.2f",
     "непрозрачность %.2f"},
    {"weight %.2f",
     "вес %.2f"},
    {"x%.2f / level",
     "x%.2f / уровень"},
    {"triangles",
     "треугольники"},
    {"vertices",
     "вершины"},
    {"Studio mode",
     "Режим Studio"},
    {"Studio build for %s",
     "Сборка Studio для %s"},
    // Brush sets (#143)
    {"Brush set", "Набор кистей"},
    {"Delete brush set", "Удалить набор кистей"},
    {"Delete this brush set. The brushes and the shelf stay as they are.", "Удалить этот набор кистей. Кисти и Полка останутся без изменений."},
    {"Keep the bottom shelf's brushes and their keys as a named set (Wood, Metal, Stone...). Switch between sets in one step from the Brush palette's Brush set menu, the bottom shelf's right-click menu or here.", "Сохраните кисти нижней Полки и их клавиши как именованный набор (Wood, Metal, Stone...). "
     "Переключайтесь между наборами в один шаг из меню «Набор кистей» палитры Кисть, контекстного "
     "меню нижней Полки или отсюда."},
    {"Name, e.g. Wood, Metal or Stone", "Имя, напр. Wood, Metal или Stone"},
    {"Named bottom shelves with their keys (Wood, Metal, Stone...): pick one to swap the shelf's brushes and their keys in one step. Save keeps the shelf as it is now, with its keys, as a set. Sets live in your brush library; F3 finds them too.", "Именованные нижние Полки с их клавишами (Wood, Metal, Stone...): выберите одну, чтобы сменить "
     "кисти Полки и их клавиши в один шаг. «Сохранить» сохраняет текущую Полку с ее клавишами как "
     "набор. Наборы хранятся в вашей Библиотеке кистей; F3 также находит их."},
    {"No brush sets yet", "Пока нет наборов кистей"},
    {"Only the set goes: the brushes and the shelf stay as they are.", "Удаляется только набор: кисти и Полка остаются без изменений."},
    {"Save Shelf as Brush Set", "Сохранить Полку как набор кистей"},
    {"none yet", "пока нет"},
    {"this shelf (not saved)", "эта Полка (не сохранено)"},
    {"%d brush", "Кистей: %d"},
    {"%d brushes", "Кистей: %d"},
    {"Save Brush Set", "Сохранить набор кистей"},
    {"Delete Brush Set?", "Удалить набор кистей?"},
    {"The bottom shelf's %d brushes, in order, and their keys. Switching to the set later puts both back.", "Кистей на нижней Полке: %d (по порядку) и их клавиши. Переключение на этот набор позже вернет и "
     "то, и другое."},
    {"Replaces the set %s.", "Заменяет набор %s."},
    {"Delete the brush set %s?", "Удалить набор кистей %s?"},
    {"Switch the bottom shelf to this set's brushes and give them the set's keys.", "Переключить нижнюю Полку на кисти этого набора и назначить им клавиши набора."},
    {"%d key", "Клавиш: %d"},
    {"%d keys", "Клавиш: %d"},
    {"Brush set: %s (%s, %s)", "Набор кистей: %s (%s, %s)"},
    {"Brush set saved: %s (%s, %s)", "Набор кистей сохранен: %s (%s, %s)"},
    {"Brush set updated: %s (%s, %s)", "Набор кистей обновлен: %s (%s, %s)"},
    {"Brush set deleted: %s (the shelf stays as it is)", "Набор кистей удален: %s (Полка осталась без изменений)"},
    {"No brush set called %s", "Нет набора кистей с именем %s"},
    {"No brush sets yet: Save Shelf as Brush Set makes one", "Пока нет наборов кистей: пункт «Сохранить Полку как набор кистей» создаст его"},
    {"A brush set's name must be 1 to 64 characters", "Имя набора кистей должно содержать от 1 до 64 символов"},
    // --- Alpha > Stencil (#155, StencilOverlay.cpp) ---
    {"Stencil",
     "Трафарет"},
    {"Load Stencil...",
     "Загрузить трафарет..."},
    {"Show Stencil",
     "Показать трафарет"},
    {"Adjust Stencil",
     "Настроить трафарет"},
    {"Use alpha",
     "Использовать Alpha"},
    {"Tile",
     "Замостить"},
    {"Paint its colours",
     "Рисовать его цветами"},
    {"Hide while navigating",
     "Скрывать при навигации"},
    {"Outside the image",
     "Вне изображения"},
    {"Block",
     "Блокировать"},
    {"What a stroke does where the Stencil's image isn't. Sculpt: it works as if there were no Stencil. Block: it does nothing (the image's edge is a wall). A tiled image covers the whole view.",
     "Действие мазка за пределами изображения трафарета. Скульпт: работает так, будто трафарета нет. "
     "Блокировать: ничего не делает (край изображения служит границей). Замощенное изображение "
     "покрывает весь Вид."},
    {"Reset placement",
     "Сбросить положение"},
    {"Lay an image over the view and sculpt or paint through it: the sculpt brushes take its brightness (white = full effect), Vertex Paint its colours, only where it covers the model.",
     "Накладывает изображение поверх Вида для лепки или рисования сквозь него: кисти скульпта "
     "считывают его яркость (белый = полный эффект), а Покраска вершин  -  цвета, только там, где оно "
     "перекрывает модель."},
    {"Hidden, the Stencil is off: the brushes work as if it weren't there.",
     "В скрытом виде трафарет выключен: кисти работают так, как будто его нет."},
    {"Handles on the Stencil: drag inside it to move it, a corner to scale it, the round handle to turn it (Shift: 15 degree steps). Arrow keys move it, - and = scale it, comma and period turn it (Shift: finely). Enter or Esc goes back to sculpting.",
     "Маркеры трафарета: перетащите внутри для перемещения, за угол  -  для масштабирования, за "
     "круглый маркер  -  для вращения (Shift: с шагом 15 градусов). Клавиши со стрелками перемещают "
     "его, - и = масштабируют, запятая и точка вращают (Shift: плавно). Enter или Esc возвращают к "
     "лепке."},
    {"Make the brush's alpha (above, or one from the Library) the Stencil.",
     "Использовать Alpha кисти (выше или из Библиотеки) как трафарет."},
    {"Lay an image over the view, then sculpt or paint through it. Move it and repeat.",
     "Накладывайте изображение поверх Вида, затем лепите или рисуйте сквозь него. Перемещайте его и "
     "повторяйте."},
    {"Take the Stencil off the view.",
     "Убрать трафарет с Вида."},
    {"Use the image's negative: black works, white leaves the surface alone.",
     "Использовать негатив изображения: черный воздействует, белый оставляет поверхность нетронутой."},
    {"Repeat the image across the whole view, for skin, fabric and other patterns.",
     "Повторять изображение по всему Виду для создания текстур кожи, ткани и других узоров."},
    {"Vertex Paint lays the image's own colours. Off, its brightness masks the paint colour instead.",
     "Покраска вершин наносит собственные цвета изображения. Если выключено, его яркость маскирует "
     "цвет краски."},
    {"Fade the Stencil while the view turns, moves or zooms, so you can see the model under it.",
     "Делать трафарет полупрозрачным при вращении, перемещении или масштабировании Вида, чтобы видеть "
     "модель под ним."},
    {"How strongly the Stencil shows. The brushes always take all of it.",
     "Степень видимости трафарета. Кисти всегда используют его полностью."},
    {"The Stencil's height, in percent of the view's height.",
     "Высота трафарета в процентах от высоты Вида."},
    {"Turn the Stencil, in degrees counter-clockwise; Ctrl+click to type.",
     "Повернуть трафарет в градусах против часовой стрелки; Ctrl+клик для ввода."},
    {"Centre the Stencil again, upright, 80% of the view's height.",
     "Снова отцентрировать трафарет вертикально на 80% высоты Вида."},
    // --- Maya Live and the Live link (PanelMaya.cpp, Shell.cpp) ---
    {"Keep Maya in step as you sculpt: after each stroke (once you pause for 300 ms), the Parts it changed go to the exchange folder by themselves, and what Maya sends loads by itself. Still files only: no network. Turn on Live on Maya's SculptForge shelf too.",
     "Синхронизируйте Maya при лепке: после каждого мазка (при паузе в 300 мс) измененные им Части "
     "автоматически отправляются в папку обмена, а данные из Maya загружаются сами. Только локальные "
     "файлы: без сети. Включите также Live на Полке SculptForge в Maya."},
    {"Live link",
     "Live link"},
    {"Maya follows your strokes as you draw them, over a connection on this computer (the shelf's Link button). Asks first, every time; off again at every start.",
     "Maya повторяет ваши мазки по мере рисования через подключение на этом компьютере (кнопка Link "
     "на Полке). Запрашивает подтверждение каждый раз; отключается при каждом запуске."},
    {"Live link: connected to %s",
     "Live link: подключено к %s"},
    {"Live link on: waiting for Maya",
     "Live link включен: ожидание Maya"},
    {"Pairing code: %s",
     "Код сопряжения: %s"},
    {"Copy pairing code",
     "Копировать код сопряжения"},
    {"Turn the Live link off",
     "Отключить Live link"},
    {"Turn on the Maya Live link?",
     "Включить Live link для Maya?"},
    {"The Live link lets the SculptForge shelf in Maya follow your strokes as you sculpt.",
     "Live link позволяет Полке SculptForge в Maya следовать за вашими мазками во время лепки."},
    {"It opens a connection on this computer.",
     "Он открывает соединение на этом компьютере."},
    {"Anything running on this computer that knows the pairing code could send meshes into SculptForge. It carries meshes only: never commands, files or scripts. Other computers and web pages can't reach it.",
     "Любая запущенная на этом компьютере программа, знающая код сопряжения, сможет отправлять сетки "
     "в SculptForge. Передаются только сетки: никаких команд, файлов или скриптов. Другие компьютеры "
     "и веб-страницы не имеют к нему доступа."},
    {"Turn it off when you're not using it: click \"Live link on\" in the top bar. It is off again every time SculptForge starts.",
     "Отключайте его, когда не используете: нажмите «Live link включен» на верхней панели. Он "
     "отключается при каждом запуске SculptForge."},
    {"Turn on",
     "Включить"},
    {"Live link on",
     "Live link включен"},
    {"Click to turn the Maya Live link off.",
     "Нажмите, чтобы отключить Live link для Maya."},
    {"Top bar",
     "Верхняя панель"},
    {"Status bar",
     "Строка состояния"},
    {"%s: flat shading. Click: as the scene", "%s: плоское затенение. Клик: как в Сцене"},
    {"%s: shading as the scene (%s). Click: Smooth", "%s: затенение как в Сцене (%s). Клик: Сгладить"},
    {"%s: smooth shading. Click: Flat", "%s: гладкое затенение. Клик: Плоское"},
    {"Delete Masked", "Удалить маскированное"},
    {"Delete masked", "Удалить маскированное"},
    {"Delete the masked triangles (average mask above 50%); undo brings them back", "Удалить маскированные треугольники (средняя маска выше 50%); Отменить вернет их назад"},
    {"Delete the masked triangles (the average mask of their corners above 50%) of the active Part. Ctrl+Z brings them back.", "Удалить маскированные треугольники (средняя маска в вершинах выше 50%) активной Части. Ctrl+Z "
     "вернет их назад."},
    {"Move the hidden triangles of the active Part into a new Part just below it, shown. One undo step.", "Переместить скрытые треугольники активной Части в новую Часть чуть ниже, сделав ее видимой. "
     "Один шаг отмены."},
    {"Move the masked triangles (the average mask of their corners above 50%) into a new, unmasked Part just below. One undo step.", "Переместить маскированные треугольники (средняя маска в вершинах выше 50%) в новую "
     "немаскированную Часть чуть ниже. Один шаг отмены."},
    {"Move the triangles that are not masked into a new Part just below; the masked ones stay. One undo step.", "Переместить немаскированные треугольники в новую Часть чуть ниже; маскированные останутся. Один "
     "шаг отмены."},
    {"Split Hidden", "Отделить скрытое"},
    {"Split Masked", "Отделить маскированное"},
    {"Split Unmasked", "Отделить немаскированное"},
    {"flat", "плоское"},
    {"smooth", "гладкое"},
    {"Hidden", "Скрыто"},
    {"Masked", "Маска"},
    {"Unmasked", "Остаток"},
    {"Split hidden: the hidden triangles become a new Part", "Отделить скрытое: скрытые треугольники преобразуются в новую Часть"},
    {"Split masked: the masked triangles (average mask above 50%) become a new Part", "Отделить маскированное: маскированные треугольники (средняя маска выше 50%) преобразуются в "
     "новую Часть"},
    {"Split unmasked: the unmasked triangles become a new Part; the masked ones stay", "Отделить немаскированное: немаскированные треугольники преобразуются в новую Часть; "
     "маскированные останутся"},
    {"Keep original", "Сохранить оригинал"},
    {"%s: Boolean %s. Click to change", "%s: Boolean %s. Кликните для изменения"},
    {"%s: no Boolean. Click to add, subtract or intersect it", "%s: без Boolean. Кликните для объединения, вычитания или пересечения"},
    {"Boolean", "Boolean"},
    {"Can't preview", "Предпросмотр недоступен"},
    {"Combine the %d Parts with a Boolean into a new Part, in list order. They stay as they are, hidden. One undo step", "Объединить Части (всего: %d) операцией Boolean в новую Часть по порядку списка. Они останутся "
     "без изменений и будут скрыты. Один шаг отмены"},
    {"Combine the shown Parts with a Boolean (Add, Subtract or Intersect, set in the Parts list) into a new Part, in list order. They stay as they are, hidden. One undo step.", "Объединить видимые Части операцией Boolean (Add, Subtract или Intersect, заданными в списке "
     "Частей) в новую Часть по порядку списка. Они останутся без изменений и будут скрыты. Один шаг "
     "отмены."},
    {"Each source keeps its face groups. Off: one face group per source", "Каждый исходный объект сохраняет свои Группы граней. Если выключено: по одной Группе граней на "
     "объект"},
    {"Exact, %d ms", "Точно, %d мс"},
    {"Give two or more shown Parts a Boolean (the mark in each row: Add, Subtract or Intersect) to combine them, in list order", "Назначьте операцию Boolean двум или более видимым Частям (метка в строке: Add, Subtract или "
     "Intersect) для их объединения в порядке списка"},
    {"Keep face groups", "Сохранять Группы граней"},
    {"Make Boolean Mesh", "Создать сетку Boolean"},
    {"Cutter", "Резак"},
    {"Add cutter...", "Добавить резак..."},
    {"Pick a cutter, then click or drag on the model: it is added as a Part set to Subtract, standing on the surface", "Выберите резак, затем кликните или потяните по модели: он добавится как Часть в режиме Subtract, стоящая на поверхности"},
    {"Your cutters", "Ваши резаки"},
    {"Save active Part as cutter...", "Сохранить активную Часть как резак..."},
    {"Keep the active Part as a cutter in the Library's Cutters folder, to place again at any size. Its middle goes on the surface point", "Сохраняет активную Часть как резак в папке Резаки в Библиотеке, чтобы размещать ее снова любого размера. Ее центр ложится на точку поверхности"},
    {"Save as cutter", "Сохранить как резак"},
    {"Cutter size", "Размер резака"},
    {"Cutter size: auto", "Размер резака: авто"},
    {"Cutter depth", "Глубина резака"},
    {"Cutter depth: auto", "Глубина резака: авто"},
    {"The cutter's width (a round one's diameter) for a click. Auto: 6% of the scene. A drag on the model sets it by its length. Ctrl+click to type; 0 is auto", "Ширина резака (для круглого - диаметр) при клике. Авто: 6% сцены. Перетаскивание по модели задает размер по длине. Ctrl+click для ввода; 0 - авто"},
    {"How far the cutter goes below the surface. Auto: the cutter's own depth. Ctrl+click to type; 0 is auto", "Насколько глубоко резак уходит под поверхность. Авто: собственная глубина резака. Ctrl+click для ввода; 0 - авто"},
    {"Rounded slot", "Скругленный паз"},
    {"Countersunk hole", "Отверстие с зенковкой"},
    {"Chamfered pocket", "Карман с фаской"},
    {"Cylinder bore", "Цилиндрическое отверстие"},
    {"Panel groove", "Панельная канавка"},
    {"A long pocket with rounded ends", "Длинный карман со скругленными концами"},
    {"A hole with a conical seat for a screw head", "Отверстие с коническим углублением под головку винта"},
    {"A rectangular pocket with a chamfered rim", "Прямоугольный карман со снятой фаской по краю"},
    {"A round hole that stops inside the model", "Круглое отверстие, заканчивающееся внутри модели"},
    {"A narrow groove with a sloped floor, like a panel line", "Узкая канавка с наклонным дном, как линия панели"},
    {"Make Boolean Mesh options", "Параметры создания сетки Boolean"},
    {"Blend: a soft fillet where the active Part meets the Parts above it. Give it a Boolean first (the mark in its row)", "Смешивание: плавное скругление там, где активная Часть стыкуется с Частями выше неё. Сначала назначьте ей Boolean (отметка в её строке)"},
    {"Blend: a soft fillet where a Part meets the Parts above it. This Part is the base (the first with a Boolean): set the blend on the Parts below it", "Смешивание: плавное скругление там, где Часть стыкуется с Частями выше неё. Эта Часть является базовой (первая с Boolean): задайте смешивание для Частей ниже неё"},
    {"Blend: a soft fillet of this radius (scene units) where %s meets the Parts above it. 0 is sharp. Add fills the crease; Subtract and Intersect round the rim. Saved in the project; Make Boolean Mesh applies it", "Смешивание: плавное скругление этого радиуса (в единицах сцены) там, где %s стыкуется с Частями выше неё. 0 даёт острый край. \"Add\" заполняет складку; \"Subtract\" и \"Intersect\" скругляют кромку. Сохраняется в проекте; \"Создать сетку Boolean\" применяет его"},
    {"New face group on cut faces", "Новая Группа граней на срезах"},
    {"One closed surface. Off: each source keeps its own vertices along the cut (a hard edge)", "Одна замкнутая поверхность. Если выключено: каждый источник сохраняет свои вершины вдоль среза "
     "(жесткое ребро)"},
    {"Preview off", "Предпросмотр выкл."},
    {"Set a Boolean in two Parts' rows", "Boolean: строки двух Частей"},
    {"Show the result in the view in place of the Parts with a Boolean", "Показать результат в Виде вместо Частей с операцией Boolean"},
    {"See-through cutter", "Полупрозрачный резак"},
    {"The Subtract or Intersect Part you pick is drawn see-through over the preview, so the cut shows under it while you move it (Esc during a Gizmo drag puts it back)", "Выбранная часть Subtract или Intersect рисуется полупрозрачной поверх предпросмотра, чтобы разрез был виден под ней, пока вы её двигаете (Esc во время перетаскивания гизмо возвращает её на место)"},
    {"The faces a Subtract or Intersect Part leaves behind get a face group of their own", "Грани, остающиеся после Части Subtract или Intersect, получают собственную Группу граней"},
    {"Voxel (a Part isn't closed)", "Voxel (Часть не замкнута)"},
    {"Weld seams", "Сшить швы"},
    {"Subtract", "Subtract"},
    {"Intersect", "Intersect"},
    {"Split copies the triangles into the new Part and leaves this Part as it is", "Разделение копирует треугольники в новую Часть и оставляет эту Часть без изменений"},
    {"%zu point will merge", "Точек для объединения: %zu"},
    {"%zu points will merge", "Точек для объединения: %zu"},
    {"Check", "Проверить"},
    {"Find Problems", "Поиск проблем"},
    {"Count what makes the active Part hard to sculpt, remesh, print or export: non-manifold edges, holes, "
     "duplicate, degenerate and flipped triangles. Changes nothing; Tool > Geometry > Find Problems lists each "
     "with its Fix.",
     "Подсчет дефектов, мешающих лепке, ремешу, печати или экспорту активной Части: неоднородные "
     "ребра, отверстия, дубликаты, вырожденные и перевернутые треугольники. Ничего не меняет; "
     "Инструмент > Геометрия > Поиск проблем перечисляет их с вариантами исправления."},
    {"Degenerate triangles", "Вырожденные треугольники"},
    {"Distance", "Расстояние"},
    {"Duplicate triangles", "Дубликаты треугольников"},
    {"Edges shared by three or more triangles. Fix gives each extra triangle its own copy of the edge, so it comes loose; nothing is deleted.", "Ребра, общие для трех и более треугольников. «Исправить» дает каждому лишнему треугольнику свою "
     "копию ребра, разъединяя их; ничего не удаляется."},
    {"Fix", "Исправить"},
    {"Fix all", "Исправить все"},
    {"Fix every problem listed except holes, as one undo step, checking again until none is left. Holes stay open: a mesh can be open on purpose (use their own Fix to cap them). Whatever can't be fixed is listed below the rows, with why.", "Исправить все найденные проблемы, кроме отверстий, за один шаг отмены с повторной проверкой до "
     "полного устранения. Отверстия остаются открытыми: сетка может быть незамкнутой намеренно "
     "(используйте для них отдельное действие «Исправить»). Все, что не удалось исправить, выводится "
     "под строками с указанием причины."},
    {"Not fixed:", "Не исправлено:"},
    {"Pits in the surface are flipped triangles, not holes: Fix on Flipped triangles turns them.",
     "Ямки на поверхности - это перевернутые треугольники, а не отверстия: Исправить в строке Перевернутые треугольники разворачивает их."},
    {"Flipped triangles", "Перевернутые треугольники"},
    {"Holes", "Отверстия"},
    {"Isolated points", "Изолированные точки"},
    {"Let go of the slider to count", "Отпустите ползунок для подсчета"},
    {"Look for what makes a mesh hard to sculpt, remesh, print or export. Checking changes nothing; each Fix changes only what its row names, as one undo step.", "Поиск дефектов, мешающих лепке, ремешу, печати или экспорту сетки. Проверка ничего не меняет; "
     "каждое исправление влияет только на указанное в строке за один шаг отмены."},
    {"Merge", "Объединить"},
    {"Merge by Distance", "Объединить по расстоянию"},
    {"Merge the points of the active Part that are closer than the distance into one (an unwelded import, seams left by another program). Triangles that collapse are removed. One undo step.", "Объединить в одну точки активной Части, расположенные ближе заданного расстояния (несшитый "
     "импорт, швы из других программ). Схлопнувшиеся треугольники удаляются. Один шаг отмены."},
    {"No problems found", "Проблем не обнаружено"},
    {"Non-manifold edges", "Неоднородные ребра"},
    {"Not checked yet", "Еще не проверялось"},
    {"Open boundaries. Fix caps each one with a patch, as Fill Holes does.", "Открытые границы. «Исправить» закрывает каждую заплатой аналогично заполнению отверстий."},
    {"Points no triangle uses. Fix removes them.", "Точки, не используемые треугольниками. «Исправить» удаляет их."},
    {"Points this close (in scene units) or closer merge. 0 merges only points exactly on top of each other. The points that would merge show on the model in orange.", "Точки на этом расстоянии (в единицах Сцены) или ближе объединяются. При 0 объединяются только "
     "полностью совпадающие точки. Точки, которые будут объединены, подсвечиваются на модели "
     "оранжевым."},
    {"The mesh changed: check again", "Сетка изменилась: проверьте снова"},
    {"Triangles on the same three points as another. Fix deletes the copies.", "Треугольники, построенные на тех же трех точках, что и другие. «Исправить» удаляет дубликаты."},
    {"Triangles that use one point twice. Fix deletes them.", "Треугольники, использующие одну точку дважды. «Исправить» удаляет их."},
    {"Triangles whose three points are in one line. Fix collapses their shortest edge.", "Треугольники, все три точки которых лежат на одной линии. «Исправить» схлопывает их кратчайшее "
     "ребро."},
    {"Triangles wound against their neighbours, or whole closed pieces inside out. Fix turns them to match.", "Треугольники с направлением обхода, противоположным соседним, или вывернутые наизнанку "
     "замкнутые части. «Исправить» разворачивает их в нужном направлении."},
    {"Zero-area triangles", "Треугольники нулевой площади"},
    // Compact bars (@factoberplay)
    {"%zu branch",
     "Веток: %zu"},
    {"%zu branches",
     "Веток: %zu"},
    {"Compact timeline",
     "Компактная временная шкала"},
    {"Drag to make the Library's thumbnails bigger or smaller.",
     "Перетащите, чтобы изменить размер миниатюр в Библиотеке."},
    {"Fold the header row into the track's row: a thinner strip.",
     "Свернуть строку заголовка в строку дорожки: более узкая полоса."},
    {"Full timeline",
     "Полная временная шкала"},
    {"Library size",
     "Размер Библиотеки"},
    {"Show the timeline with its header row (Preferences > Interface > Compact timeline).",
     "Показать временную шкалу со строкой заголовка (Настройки > Интерфейс > Компактная временная шкала)."},
    {"Size of the Library's thumbnails (64 by default); dragging the strip's edge toward the canvas does the same.",
     "Размер миниатюр Библиотеки (по умолчанию 64); перетаскивание края панели к холсту делает то же "
     "самое."},
    {"The Sculpt Timeline as one thin row: the step count, the track and icon buttons (the default). Off: the full strip, with a header row above the track. Saved automatically.",
     "Временная шкала скульпта в виде одной тонкой строки: счетчик шагов, дорожка и кнопки со "
     "значками (по умолчанию). Выкл.: полная полоса со строкой заголовка над дорожкой. Сохраняется "
     "автоматически."},
    {"Thumbnail size",
     "Размер миниатюр"},
    {"Thumbnails %.0f px",
     "Миниатюры %.0f px"},
    // Membership moments (PanelSupportCard.cpp)
    {"Member", "Участник"},
    {"You've opened SculptForge %d times. Members keep it free and growing.",
     "Вы открывали SculptForge столько раз: %d. Участники помогают проекту оставаться бесплатным и "
     "развиваться."},
    {"You've sculpted %d hours in SculptForge. Members keep it free and growing.",
     "Вы занимались лепкой в SculptForge столько часов: %d. Участники помогают проекту оставаться "
     "бесплатным и развиваться."},
    {"You've saved your work %d times in SculptForge. Members keep it free and growing.",
     "Вы сохраняли работу в SculptForge столько раз: %d. Участники помогают проекту оставаться "
     "бесплатным и развиваться."},
    {"Members funded this month: %s.",
     "Финансирование от участников в этом месяце: %s."},
    {"Founding Members so far: %d of %d. A badge, your name in the credits and your price locked for good.",
     "Участников-основателей на данный момент: %d из %d. Значок, ваше имя в титрах и фиксированная "
     "навсегда стоимость."},
    {"%d change in this release was a member's request.",
     "Запросов от участников в этом выпуске: %d."},
    {"%d changes in this release were members' requests.",
     "Запросов от участников в этом выпуске: %d."},
    {"Thank you for being a member: you keep SculptForge free and growing.",
     "Спасибо за участие в проекте: благодаря вам SculptForge остается бесплатным и развивается."},
    {"SculptForge is free and open source. Members keep it free and growing (Help > Support SculptForge).",
     "SculptForge  -  бесплатное ПО с открытым исходным кодом. Участники помогают ему оставаться "
     "бесплатным и развиваться (Справка > Поддержать SculptForge)."},
    // Recent colours (Oslen on Discord)
    {"Recent colour",
     "Недавний цвет"},
    {"A colour you painted with lately: click to paint with it again.",
     "Цвет, которым вы недавно рисовали: кликните, чтобы рисовать им снова."},
    // --- Tube (Tool > Tube, PanelTube.cpp) ---
    // (Shape, Point spacing, Simplify: GABO on Discord)
    {"A flat ribbon, lying flat towards you as you draw: straps, cloth strips, leaves, hair cards (for new tubes, and the active Tube Part). Thickness sets how flat.",
     "Плоская лента, обращенная к вам при рисовании: ремни, полосы ткани, листья, плашки волос (для "
     "новых трубок и активной Части Tube). Толщина определяет степень плоскости."},
    {"A round cross-section (for new tubes, and the active Tube Part).",
     "Круглое сечение (для новых трубок и активной Части Tube)."},
    {"A square cross-section with sharp corners: beams, frames, planks (for new tubes, and the active Tube Part).",
     "Квадратное сечение с острыми углами: балки, рамы, доски (для новых трубок и активной Части Tube)."},
    {"A triangular cross-section: ridges, blades, spines (for new tubes, and the active Tube Part).",
     "Треугольное сечение: гребни, лезвия, шипы (для новых трубок и активной Части Tube)."},
    {"Circle",
     "Круг"},
    {"Fewer points: takes out about a third of them, the ones the curve needs least (the ends stay). Press again for fewer still; undo brings them back.",
     "Меньше точек: удаляет около трети наименее важных для кривой точек (концы остаются). Нажмите "
     "снова для еще большего сокращения; Отменить вернет их."},
    {"How far apart a drawn tube's points are, in tube radii: higher gives fewer points, easier to edit; lower follows the stroke more closely.",
     "Расстояние между точками создаваемой трубки в радиусах трубки: большее значение дает меньше "
     "точек для более легкого редактирования; меньшее точнее повторяет Мазок."},
    {"How much of the length narrows to a point at the end (0: none, 1: all of it).",
     "Какая доля длины сужается в точку в конце (0: нет, 1: вся длина)."},
    {"How much of the length narrows to a point at the start (0: none, 1: all of it): horns, claws, spikes.",
     "Какая доля длины сужается в точку в начале (0: нет, 1: вся длина): рога, когти, шипы."},
    {"How thick the ribbon is, as a fraction of its width.",
     "Толщина ленты в долях от ее ширины."},
    {"Point spacing",
     "Шаг точек"},
    {"Point spacing %.2f",
     "Шаг точек %.2f"},
    {"Ribbon",
     "Лента"},
    {"Simplify",
     "Упростить"},
    {"Square",
     "Квадрат"},
    {"A hollow tube with open ends: sleeves, pipes, bracelets, hoses (for new tubes, and the active Tube Part). Spread sets how thick the wall is.",
     "Полая трубка с открытыми концами: муфты, трубы, браслеты, шланги (для новых трубок и активной "
     "Части Tube). Spread определяет толщину стенки."},
    {"Braid",
     "Коса"},
    {"Each stroke makes a Curve Part: a guide line you can draw on or over the surface, move its points, Resample, and then turn into a tube with Tube from curve.",
     "Каждый Мазок создает Часть Curve: направляющую линию, которую можно рисовать на поверхности или "
     "над ней, перемещать ее точки, применять Resample и затем преобразовывать в трубку с помощью "
     "Tube from curve."},
    {"Make the active Curve Part a tube, with the Shape, Ends and modifiers set here. Undo brings the curve back.",
     "Преобразовать активную Часть Curve в трубку с параметрами Shape, Ends и модификаторами, "
     "заданными здесь. Отменить вернет кривую назад."},
    {"Replace the curve's points with exactly this many, evenly spaced along it (the ends stay). Fewer points give a smoother, easier to edit curve; more follow it closely.",
     "Заменяет точки кривой на точно указанное количество, равномерно распределенное вдоль нее (концы "
     "остаются). Меньше точек дают более плавную и простую в редактировании кривую; больше  -  точнее "
     "повторяют форму."},
    {"Resample",
     "Resample"},
    {"Resample %.0f points",
     "Точек Resample: %.0f"},
    {"How far apart the copies are, in lengths of the Part: 1 is end to end, less overlaps them like chain links.",
     "Расстояние между копиями в долях длины Части: 1  -  встык, меньшие значения дают наложение, как "
     "в звеньях цепи."},
    {"How many degrees each copy is turned about the curve more than the one before: positive is clockwise looking along the curve, negative the other way. 90 makes chain links alternate.",
     "На сколько градусов каждая копия повёрнута вокруг кривой больше предыдущей: положительное значение: по часовой стрелке, если смотреть вдоль кривой, отрицательное: в обратную сторону. 90 чередует звенья цепи."},
    {"How many strands the rope or braid has (a braid starts with two). One round strand is a spring; Spread opens it up.",
     "Количество прядей в канате или косе (коса начинается с двух). Одна круглая прядь образует "
     "пружину; Spread раздвигает ее."},
    {"Part to repeat",
     "Повторяемая Часть"},
    {"Pick a Part...",
     "Выбрать Часть..."},
    {"Repeat a Part along the curve",
     "Повторять Часть вдоль кривой"},
    {"Repeat along curve",
     "Повтор вдоль кривой"},
    {"Apply along curve", "Применить по кривой"},
    {"Brush along curve", "Кисть по кривой"},
    {"Curve brush width", "Ширина кисти по кривой"},
    {"Spacing: brush's own", "Шаг: как у кисти"},
    {"Curve brush spacing", "Шаг кисти по кривой"},
    {"Whole stamps", "Целые штампы"},
    {"Spaces the stamps so a whole number of them covers the curve from end to end: the pattern starts and ends clean, with the Spacing above rounded to what fits.", "Распределяет штампы так, чтобы целое их число покрывало кривую от края до края: узор начинается и заканчивается чисто, а шаг выше округляется до подходящего."},
    {"How far apart the stamps are, in brush radii. Left at the start, the brush's own spacing is used: stamps overlap and blur into a line. 2 puts one stamp after another, edge to edge, so an alpha repeats as a pattern.", "Расстояние между штампами в радиусах кисти. Вначале используется собственный шаг кисти: штампы перекрываются и сливаются в линию. При значении 2 штампы идут один за другим край к краю, и альфа повторяется как узор."},
    {"Curve to follow", "Кривая для следования"},
    {"Follow thickness", "Учитывать толщину"},
    {"How wide the brush is, in thicknesses of the curve: make a point thicker or thinner to widen or narrow the stroke there.", "Ширина кисти в толщинах кривой: сделайте точку толще или тоньше, чтобы расширить или сузить мазок в этом месте."},
    {"Sculpts with the current brush along the curve, on the surface under it. Move the curve's points and press again: the last stroke from that curve is replaced by one along the new line.", "Лепит текущей кистью вдоль кривой по поверхности под ней. Переместите точки кривой и нажмите снова: последний мазок от этой кривой заменится мазком по новой линии."},
    {"The Curve or Tube Part the brush follows. Draw it on the model (Result > Curve), snap it to the surface or take it from edges.", "Деталь «Кривая» или «Трубка», вдоль которой идёт кисть. Нарисуйте её на модели (Результат > Кривая), привяжите к поверхности или возьмите из рёбер."},
    {"The brush presses as hard as the curve is thick there, so a tapered curve fades the stroke out.", "Кисть давит тем сильнее, чем толще кривая в этом месте, поэтому сужающаяся кривая плавно сводит мазок на нет."},
    {"Stroke follows curve", "Штрих следует за кривой"},
    {"Hide curve after apply", "Скрыть кривую после применения"},
    {"Move a point of the curve and, when you let go, its last stroke is made again along the new line (one undo step with the move). Off: the stroke stays where it is.", "Переместите точку кривой, и когда вы отпустите её, последний штрих будет выполнен заново вдоль новой линии (один шаг отмены вместе с перемещением). Выкл.: штрих остаётся на месте."},
    {"Up close, a curve whose stroke is on the surface isn't drawn, so it doesn't cover the stroke; zoomed out it shows where the stroke runs. Selected, its points and line still show.", "Вблизи кривая, чей штрих лежит на поверхности, не отображается, чтобы не перекрывать штрих; при отдалении она показывает, где проходит штрих. При выделении её точки и линия всё равно отображаются."},
    {"Apply %s along curve", "Применить %s по кривой"},
    {"Apply %s again", "Применить %s снова"},
    {"Repeat spacing",
     "Интервал повтора"},
    {"Repeat turn",
     "Поворот при повторе"},
    {"Bridge to another curve",
     "Соединить мостом с другой кривой"},
    {"Pick a curve...",
     "Выбрать кривую..."},
    {"Curve to bridge to",
     "Кривая для моста"},
    {"The second curve (a Curve or Tube Part: draw one with this tool, or make one with Curve from edges). The strip joins the same fraction of each curve, on a surface or in space.",
     "Вторая кривая (Часть Кривая или Трубка: нарисуйте её этим инструментом или создайте через Кривая из рёбер). Лента соединяет одинаковые доли обеих кривых, на поверхности или в пространстве."},
    {"Bridge rows",
     "Ряды моста"},
    {"How many quads lie across the strip, from one curve to the other.",
     "Сколько квадов расположено поперёк ленты, от одной кривой к другой."},
    {"Bridge thickness",
     "Толщина моста"},
    {"0 leaves an open sheet. Above 0 the strip is a closed solid this thick, as a fraction of the strip's width.",
     "0 оставляет открытый лист. Больше 0 делает ленту замкнутым телом такой толщины, как доля ширины ленты."},
    {"Follow surface",
     "Следовать поверхности"},
    {"Bridge follow surface",
     "Мост: следовать поверхности"},
    {"For curves drawn on a model: the rows between them lie on its surface instead of straight across.",
     "Для кривых, нарисованных на модели: ряды между ними ложатся на её поверхность, а не идут напрямик."},
    {"Bridge curves",
     "Соединить кривые мостом"},
    {"Makes a Bridge Part between this curve and the other. It follows both curves while you move, add or resize their points, until you sculpt it or press Bake.",
     "Создаёт Часть Мост между этой кривой и другой. Она следует за обеими кривыми, пока вы перемещаете, добавляете или масштабируете их точки, пока вы не начнёте скульптить её или не нажмёте Запечь."},
    {"Select strip",
     "Выделить ленту"},
    {"Bake strip",
     "Запечь ленту"},
    {"Flip strip",
     "Перевернуть ленту"},
    {"Spacing %.2f",
     "Интервал %.2f"},
    {"Strands",
     "Пряди"},
    {"Strands %.0f",
     "Прядей: %.0f"},
    {"Corner",
     "Угол"},
    {"Corner %.2f",
     "Угол %.2f"},
    {"How round the corners are: 0 is sharp, 1 makes the section a circle.",
     "Насколько скруглены углы: 0: острые, 1: сечение становится кругом."},
    {"How many points the star has.",
     "Сколько лучей у звезды."},
    {"A star-shaped cross-section, three to twelve points: fluted columns, spikes, decorative trim (for new tubes, and the active Tube Part). Star points sets how many.",
     "Звездообразное сечение от трёх до двенадцати лучей: каннелированные колонны, шипы, декоративная отделка (для новых трубок и активной Части трубки). Лучи звезды задаёт их количество."},
    {"Star points",
     "Лучи звезды"},
    {"The Part whose copies are laid along the curve: a chain link, a bead, a scale. Its longest side follows the curve.",
     "Часть, копии которой размещаются вдоль кривой: звено цепи, бусина, чешуйка. Ее длинная сторона "
     "следует вдоль кривой."},
    {"Rope",
     "Канат"},
    {"Rope: how far apart the strands are (0.5: touching). Braid: how loose the weave is (0: strands packed together, 1: apart, long turns). Sleeve: how thick the wall is.",
     "Rope: расстояние между прядями (0.5: соприкасаются). Braid: плотность плетения (0: плотно "
     "сжатые пряди, 1: расставленные, длинные витки). Sleeve: толщина стенки."},
    {"Sleeve",
     "Рукав"},
    {"Round strands twisted over and under each other, two by default: braided cord, plaits, hair (for new tubes, and the active Tube Part). Spread sets how tight the weave is: 0 packs the strands together, 1 opens it up.",
     "Круглые пряди, переплетенные друг с другом (по умолчанию две): плетеный шнур, косички, волосы "
     "(для новых трубок и активной Части Tube). Spread задает плотность плетения: 0 плотно сжимает "
     "пряди, 1 раздвигает их."},
    {"Three strands wound round the curve: rope, cable, twine. Spread sets how far apart the strands are, Twist and Spin turn them (for new tubes, and the active Tube Part).",
     "Три пряди, закрученные вокруг кривой: веревка, кабель, шпагат. Spread задает расстояние между "
     "прядями, Twist и Spin вращают их (для новых трубок и активной Части Tube)."},
    {"Tube from curve",
     "Tube from curve"},
    {"Turns the cross-section a little more along the tube, so it has turned this many degrees by the far end: twisted ribbons, beams and ropes.",
     "Постепенно закручивает сечение вдоль трубки так, чтобы к дальнему концу оно повернулось на это "
     "количество градусов: скрученные ленты, балки и веревки."},
    {"Turns the cross-section steadily, this many degrees per tube radius of length: a screw thread, a barley twist.",
     "Равномерно закручивает сечение на указанное число градусов на радиус длины трубки: винтовая "
     "резьба, витой узор."},
    {"Spread", "Spread"},
    {"Spread %.2f", "Spread %.2f"},
    {"Wall", "Стенка"},
    {"Wall %.2f", "Стенка %.2f"},
    {"Taper end",
     "Сужение конца"},
    {"Taper end %.2f",
     "Сужение конца %.2f"},
    {"Taper start",
     "Сужение начала"},
    {"Taper start %.2f",
     "Сужение начала %.2f"},
    {"Thickness %.2f",
     "Толщина %.2f"},
    {"Triangle",
     "Треугольник"},
    {"Spin %.0f\xc2\xb0",
     "Вращение %.0f°"},
    {"Turn %.0f\xc2\xb0",
     "Поворот %.0f°"},
    {"Turns the cross-section about the curve, in degrees.",
     "Поворачивает поперечное сечение вокруг кривой, в градусах."},
    {"Delete Point", "Удалить точку"},
    {"Ends", "Концы"},
    {"Even edges", "Равные ребра"},
    {"Fixed", "Фиксировано"},
    {"Insert Point", "Вставить точку"},
    {"Distance %.2f", "Расстояние %.2f"},
    {"New Part", "Новая Часть"},
    {"(point %d selected)", "(выбрана точка %d)"},
    {"%d points", "Точек: %d"},
    {"Pressure %.2f", "Нажим %.2f"},
    {"Radius %.4g", "Радиус %.4g"},
    {"Draw Tube", "Рисовать трубку"},
    {"Result", "Результат"},
    {"Rounded", "Скругленные"},
    {"Select a Tube Part to edit its points.", "Выберите Часть Tube, чтобы редактировать ее точки."},
    {"Smoothing %.2f", "Сглаживание %.2f"},
    {"Snap to surfaces", "Привязка к поверхностям"},
    {"Add a point halfway between the selected point and the next one.",
     "Добавьте точку посередине между выбранной точкой и следующей."},
    {"Bake re-sweeps the tube in triangles of one size (good for dynamic topology) instead of keeping its quads.",
     "«Запечь» перестраивает трубку треугольниками одного размера (подходит для динамической "
     "топологии) вместо сохранения ее четырехугольников."},
    {"Delete the selected point (the one last dragged, in orange). Alt+click a point does the same.",
     "Удалите выбранную точку (последнюю перемещенную, оранжевого цвета). То же самое делает Alt+клик "
     "по точке."},
    {"Drag anywhere in the view to draw a clay tube in the air, like a 3D pen: on the model or off it. Pen pressure makes it thinner, Symmetry X draws the mirror copy. Alt+drag still moves the view.",
     "Перетащите курсор в любом месте вида, чтобы нарисовать глиняную трубку в воздухе, как "
     "3D-ручкой: на модели или вне ее. Нажим пера делает ее тоньше, Симметрия X рисует зеркальную "
     "копию. Alt+перетаскивание по-прежнему перемещает вид."},
    {"Each stroke goes into the active Part, with even edge lengths close to that Part's own, ready for dynamic topology.",
     "Каждый мазок добавляется в активную Часть с равной длиной ребер, близкой к ребрам этой Части, "
     "подготавливая сетку к динамической топологии."},
    {"Each stroke is carved out of the active Part: where the tube lies on the surface it cuts a groove as deep as its radius, and where it runs through, a channel. The view previews the cut while you draw; one undo step. Needs a Part with no subdivision levels (the result is a plain mesh).",
     "Каждый мазок вырезается из активной Части: там, где трубка лежит на поверхности, она прорезает "
     "канавку глубиной в свой радиус, а там, где проходит насквозь, - канал. Вид показывает предпросмотр "
     "выреза во время рисования; один шаг отмены. Требуется Часть без уровней подразделения (результат - "
     "обычная сетка)."},
    {"Each stroke makes a Tube Part whose points stay editable until Bake.",
     "Каждый мазок создает Часть Tube, точки которой можно редактировать до выполнения «Запечь»."},
    {"Flat ends (for new tubes, and the active Tube Part).",
     "Плоские концы (для новых трубок и активной Части Tube)."},
    {"How much a light touch of the pen thins the tube. 0: the same thickness all along.",
     "Степень утончения трубки при легком касании пера. 0: одинаковая толщина по всей длине."},
    {"How much the stroke's wobble is smoothed out before the tube is made.",
     "Степень сглаживания дрожания мазка перед созданием трубки."},
    {"How thick new tubes are, as a radius on screen at the depth you draw at.",
     "Толщина новых трубок в виде экранного радиуса на глубине рисования."},
    {"Make the active Tube Part a plain mesh to sculpt. Its points can't be edited after this (undo brings them back).",
     "Преобразовать активную Часть Tube в обычную сетку для лепки. После этого редактировать ее точки "
     "нельзя (действие можно отменить)."},
    {"Round ends (for new tubes, and the active Tube Part).",
     "Круглые концы (для новых трубок и активной Части Tube)."},
    {"Smoothing", "Сглаживание"},
    {"Strokes are drawn at a fixed distance from the camera (Depth below); orbit to draw at another angle.",
     "Мазки рисуются на фиксированном расстоянии от камеры («Глубина» ниже); поверните вид, чтобы "
     "рисовать под другим углом."},
    {"Strokes are drawn at the depth of the surface under the pen where they start; started off the model, at the depth where the last stroke ended (or the pivot).",
     "Мазки рисуются на глубине поверхности под пером в начальной точке; вне модели - на глубине "
     "завершения предыдущего мазка (или точки вращения)."},
    {"Strokes are drawn on the plane through the view's pivot, facing you.",
     "Мазки рисуются в плоскости, проходящей через точку вращения вида и направленной к вам."},
    {"Where the pen is over a surface, the tube lies on it (half sunk in), and off it the stroke carries on in the air from where it left the surface. Off: every point lies on the drawing plane.",
     "Когда перо находится над поверхностью, трубка лежит на ней (наполовину погружена), а вне ее "
     "мазок продолжается в воздухе из точки схода с поверхности. Выкл.: каждая точка лежит в "
     "плоскости рисования."},
    {"%s, %s: %s render profile",
     "%s, %s: профиль рендера %s"},
    {"Change it any time in",
     "Изменить в любое время в"},
    {"Compute",
     "Вычисления"},
    {"Everything this computer can safely give to sculpting speed, in one click: antialiasing off and a lighter view while you sculpt and orbit (full quality the moment you stop), and the top budgets of the tier this machine carries. It never goes past what the memory holds. Off puts everything back as you set it. Remembered on this computer.",
     "Все, что этот компьютер может безопасно дать для скорости лепки, в один клик: отключение "
     "сглаживания и облегченный вид при лепке и вращении (полное качество сразу при остановке), а "
     "также максимальные лимиты для уровня этого компьютера. Объем памяти никогда не превышается. "
     "«Выкл.» возвращает исходные настройки. Сохраняется на этом компьютере."},
    {"Graphics card",
     "Видеокарта"},
    {"Performance tier",
     "Уровень производительности"},
    {"Put this card away. It doesn't come back on this computer; the tier is in Preferences > Performance.",
     "Скрыть эту карточку. Она больше не появится на этом компьютере; уровень находится в меню "
     "Настройки > Производительность."},
    {"Preferences > Performance",
     "Настройки > Производительность"},
    {"Render profile",
     "Профиль рендера"},
    {"Render profile: automatic",
     "Профиль рендера: автоматический"},
    {"The hardware tier SculptForge runs at on this computer. Click for what it turns on and to change it (Preferences > Performance).",
     "Уровень аппаратных ресурсов, используемый SculptForge на этом компьютере. Нажмите, чтобы узнать "
     "подробности и изменить его (Настройки > Производительность)."},
    {"The hardware tier this computer runs at, why, and what it turns on (Preferences > Performance).",
     "Уровень аппаратных ресурсов этого компьютера, причины выбора и включаемые функции (Настройки > "
     "Производительность)."},
    {"Tuned for your machine",
     "Оптимизировано для вашего компьютера"},
    {"Turned on:",
     "Включено:"},
    {"What this computer can carry beyond the essentials: bigger Focus Detail caches, 16K textures and the levels to come switch on by themselves where they fit, never where they don't. Every tier sculpts smoothly; nothing is sent anywhere.",
     "Дополнительные возможности для этого компьютера сверх базовых: увеличенный кэш Focus Detail, "
     "текстуры 16K и последующие уровни включаются автоматически, если подходят, и никогда не "
     "включаются, если ресурсов мало. Лепка плавная на любом уровне; данные никуда не отправляются."},
    {"What this turns on:",
     "Что включается:"},
    {"Where the heavy work runs: on the processor (CPU) or the graphics card (GPU). Auto takes the GPU only where it measured faster on this computer, and never on the Essential tier. If a GPU path fails, that task switches to the CPU and says so once. Tasks without a GPU path yet stay on the CPU.",
     "Где выполняются тяжелые задачи: на процессоре (CPU) или видеокарте (GPU). Вариант «Авто» "
     "выбирает GPU только тогда, когда это быстрее на данном компьютере, и никогда на уровне "
     "Essential. При сбое GPU задача переключается на CPU с однократным уведомлением. Задачи без "
     "поддержки GPU выполняются на CPU."},
    {"Which graphics card draws SculptForge, on computers with two (a laptop's integrated and discrete GPU, or two cards). Auto takes the fastest discrete one. It applies the next time SculptForge starts, through the system's own setting (Windows' graphics preference; on Linux, Mesa's DRI_PRIME or NVIDIA's render offload). If that card can't start, SculptForge falls back to the system's choice and says so.",
     "Какая видеокарта отрисовывает SculptForge на компьютерах с двумя видеокартами (встроенная и "
     "дискретная в ноутбуке или две видеокарты). Вариант «Авто» выбирает самую быструю дискретную "
     "карту. Настройка применяется при следующем запуске SculptForge через системные параметры "
     "(параметры графики Windows; в Linux - Mesa DRI_PRIME или offload рендера NVIDIA). Если запуск "
     "на этой карте невозможен, SculptForge переключается на выбор системы с уведомлением."},
    {"free",
     "свободно"},
    {"RAM used by SculptForge",
     "ОЗУ используется SculptForge"},
    {"RAM free",
     "Свободно ОЗУ"},
    {"Graphics card memory in use (all programs)",
     "Видеопамять используется (все программы)"},
    {"Graphics card memory free",
     "Свободно видеопамяти"},
    {"This graphics card doesn't report its memory use",
     "Эта видеокарта не сообщает об использовании памяти"},
    {"Updated every second",
     "Обновляется каждую секунду"},
    // Sandboxed plugins (PanelPlugins.cpp, PanelPacks.cpp)
    {"%s %s by %s, from %s",
     "%s %s, автор: %s, источник: %s"},
    {"%s plugin, %s KB",
     "Плагин: %s, %s КБ"},
    {"Add Part",
     "Добавить Часть"},
    {"Defaults",
     "По умолчанию"},
    {"Nothing in this pack runs on install or when a project opens. Its plugins run sandboxed, only when you run them, with time and memory limits; macros list their commands and ask before they first run.",
     "Ничто из этого пакета не запускается при установке или открытии проекта. Плагины запускаются "
     "изолированно и только по вашей команде, с ограничениями по времени и памяти; макросы выводят "
     "список команд и запрашивают подтверждение перед первым запуском."},
    {"Permissions: none. It sees only the mesh it's given and returns a mesh: no files, network, clock or system access.",
     "Разрешения: нет. Видит только переданную сетку и возвращает сетку: без доступа к файлам, сети, "
     "часам и системе."},
    {"Plugins",
     "Плагины"},
    {"Running... %.1f s",
     "Выполняется... %.1f с"},
    {"Sandboxed: no files, network or system access; time and memory limits.",
     "Изолировано: без доступа к файлам, сети и системе; ограничения по времени и памяти."},
    {"Settings:",
     "Параметры:"},
    {"Turn on again",
     "Включить снова"},
    {"Turned off:",
     "Отключено:"},
    {"Deformer",
     "Деформер"},
    {"Generator",
     "Генератор"},
    // Generate 3D: candidates and the sculpting base (PanelGenerate3D.cpp)
    {"%d of %d ready - %s",
     "Готово: %d из %d - %s"},
    {"%zu tris",
     "Треугольников: %zu"},
    {"Candidates",
     "Кандидаты"},
    {"Discard all",
     "Отклонить все"},
    {"Each candidate is one generation on your key: %d are billed.",
     "Каждый кандидат - это одна генерация по вашему ключу: к оплате: %d."},
    {"For experts: the model as generated stays as a hidden Part right below the sculpting base. Divide the base, then Project Detail from it to bring fine detail back.",
     "Для экспертов: сгенерированная модель остается скрытой Частью прямо под базой для лепки. "
     "Подразделите базу, затем примените Project Detail для возврата мелких деталей."},
    {"Generate a model and pick one first.",
     "Сначала сгенерируйте модель и выберите один из вариантов."},
    {"How many shapes to make at once, shown side by side so you can pick the strongest form before you spend time sculpting it.",
     "Сколько форм создавать одновременно для сравнения рядом, чтобы выбрать наиболее удачную форму "
     "до начала лепки."},
    {"Judge the outline (the black shapes), not the detail: a strong silhouette sculpts well. The one you pick becomes a Part.",
     "Оценивайте силуэт (черные формы), а не детали: выразительный силуэт легче лепить. Выбранный "
     "вариант станет Частью."},
    {"Keep a high-detail copy (hidden)",
     "Сохранить высокодетализированную копию (скрыто)"},
    {"Keep the others as hidden Parts",
     "Оставить остальные как скрытые Части"},
    {"Moves the sculpting base onto the generated surface. Best after a Divide or two.",
     "Перемещает базу для лепки на сгенерированную поверхность. Рекомендуется после одного-двух "
     "подразделений."},
    {"Off: the ones you don't pick are discarded. On: they stay in the Parts list, hidden, to compare or use later.",
     "Выкл.: невыбранные варианты удаляются. Вкл.: они остаются в списке Частей скрытыми для "
     "сравнения или последующего использования."},
    {"Pick the strongest form",
     "Выберите наиболее удачную форму"},
    {"Pick %s",
     "Выбрать %s"},
    {"Project Detail from the high-detail copy",
     "Project Detail из высокодетализированной копии"},
    {"Same shape as %s",
     "Та же форма, что и у %s"},
    {"Sculpting base",
     "База для лепки"},
    {"The AI gives the form; SculptForge gives the topology. Use as sculpting base rebuilds the picked model as a clean, even mesh to sculpt on.",
     "ИИ задает форму, SculptForge создает топологию. «Использовать как базу для лепки» перестраивает "
     "выбранную модель в чистую равномерную сетку для лепки."},
    {"Then Quad Remesh",
     "Затем Quad Remesh"},
    {"Use as sculpting base",
     "Использовать как базу для лепки"},
    // Generate 3D: the Result choice and the AI provenance tag (PanelGenerate3D.cpp, PanelParts.cpp, Ui.cpp)
    {"AI: %s",
     "ИИ: %s"},
    {"Advanced",
     "Дополнительно"},
    {"Generate a model and pick one: it stays exactly as generated.",
     "Сгенерируйте модель и выберите вариант: он останется точно в сгенерированном виде."},
    {"Rebuilds the picked model as a sculpting base. A pick does this on its own; the button does it again, after Undo or for a model picked as a reference.",
     "Перестраивает выбранную модель в базу для лепки. При выборе это происходит автоматически; "
     "кнопка выполняет действие повторно после «Отменить» или для референсной модели."},
    {"Reference",
     "Референс"},
    {"High fidelity, exactly as generated",
     "Высокая точность, точно как сгенерировано"},
    {"Moderate density, clean quads",
     "Средняя плотность, чистые четырехугольники"},
    {"The AI gives the form; SculptForge gives the topology. Choose what the model you pick becomes:",
     "ИИ задает форму, SculptForge создает топологию. Выберите, чем станет выбранная модель:"},
    {"The model exactly as the service made it, every triangle. Sculpt on a base of your own and Project Detail from it, or export it as it is.",
     "Модель в исходном виде от сервиса, со всеми треугольниками. Лепите на собственной базе и "
     "переносите детали с помощью Project Detail или экспортируйте как есть."},
    {"Voxel Remesh, then Quad Remesh: about %d quads with one subdivision level, ready to divide and sculpt. The model as generated stays hidden as a Reference for Project Detail.",
     "Voxel Remesh, затем Quad Remesh: четырехугольников около %d с одним уровнем подразделения, "
     "готово к подразделению и лепке. Сгенерированная модель остается скрытой как Reference для "
     "Project Detail."},
    {"Voxel Remesh: one even, watertight surface of about %d triangles. The model as generated stays hidden as a Reference for Project Detail.",
     "Voxel Remesh: единая равномерная замкнутая поверхность, треугольников около %d. Сгенерированная "
     "модель остается скрытой как Reference для Project Detail."},
    {"generated",
     "сгенерировано"},
    {"reference",
     "референс"},
    {"sculpting base",
     "база для лепки"},
    {"Voxel Remesh first makes one even, watertight surface. Quad Remesh then turns it into clean quads with one subdivision level holding the detail, ready to divide and sculpt. Off: the even triangle surface.",
     "Сначала Voxel Remesh создает единую равномерную замкнутую поверхность. Затем Quad Remesh "
     "преобразует ее в чистые четырехугольники с одним уровнем подразделения, сохраняющим "
     "детализацию, готовую к подразделению и лепке. Выкл.: равномерная поверхность из треугольников."},
    {"Ready",
     "Готово"},
    {"Failed",
     "Ошибка"},
    {"Reading the model...",
     "Чтение модели..."},
    {"Sculpting base: Voxel Remesh, then Quad Remesh...",
     "База для лепки: Voxel Remesh, затем Quad Remesh..."},
    {"Sculpting base: Voxel Remesh...",
     "База для лепки: Voxel Remesh..."},
    // --- Tool > Geometry > Edges (PanelEdges.cpp, #108) ---
    {"Crease", "Crease"},
    {"Crease %.2f", "Crease %.2f"},
    {"Crease the selected edges by the Crease value (1 = fully sharp), for subdivision. Creased edges show tinted on the base level.", "Задайте выбранным ребрам значение Crease (1 = полностью острые) для подразделения. Ребра со "
     "значением Crease подсвечиваются на базовом уровне."},
    {"How sharp Crease makes the selected edges: 1 is fully sharp, lower values are softer.", "Насколько острыми Crease делает выбранные ребра: 1 - полностью острые, меньшие значения - мягче."},
    {"Remove the crease from the selected edges.", "Удалить Crease с выбранных ребер."},
    {"Uncrease", "Убрать Crease"},
    {"creased", "с Crease"},
    {"Add every edge that touches a selected one.", "Добавьте все ребра, соприкасающиеся с выбранными."},
    {"Add the open (border) edges: the rims of holes and of open surfaces.", "Добавьте открытые (граничные) ребра: края отверстий и открытых поверхностей."},
    {"Deselect All", "Снять выд."},
    {"Deselect every edge.", "Снять выделение со всех ребер."},
    {"Drop the selected edges at the loose ends of the selection (Shrink takes back what Grow added; closed loops keep every edge).", "Снять выделение с ребер на свободных концах (функция Shrink отменяет то, что добавила Grow; в "
     "замкнутых петлях остаются все ребра)."},
    {"Edges", "Ребра"},
    {"Edges mode", "Режим ребер"},
    {"Edges mode selects edges of the base level", "Режим ребер: ребра базового уровня"},
    // --- Tool > Polygon > Extrude (core/PolyExtrude.cpp op labels and help, shown by PanelPolygon.cpp) ---
    {"Extrude", "Выдавить"},
    {"Dissolve",
     "Растворить"},
    {"Collapse",
     "Схлопнуть"},
    {"Remove leftover points",
     "Удалить оставшиеся точки"},
    {"Remove the selected edges and keep the surface: the faces on both sides of each edge become one face, and a whole edge loop merges the strip it ran through. Points left with only two edges go too, so a quad mesh stays quads. Borders, UV seams and edges that would leave a hole are left alone and counted. One undo step; the merged faces stay selected.",
     "Удаляет выбранные рёбра, сохраняя поверхность: грани по обе стороны каждого ребра становятся одной гранью, а целая петля рёбер сливает полосу, через которую проходит. Точки, у которых остаётся только два ребра, тоже удаляются, чтобы сетка из квадов оставалась из квадов. Границы, UV-швы и рёбра, удаление которых оставит дыру, не трогаются и подсчитываются. Один шаг отмены; объединённые грани остаются выбранными."},
    {"Weld all the selected points (or the points of the selected edges or faces) into one point at their centre: close a gap, join two corners, or pull a whole face or edge to a single corner. Faces left with fewer than three corners go. One undo step; the merged point stays selected.",
     "Сваривает все выбранные точки (или точки выбранных рёбер или граней) в одну точку в их центре: закрывает зазор, соединяет два угла или стягивает целую грань или ребро в один угол. Грани, у которых остаётся меньше трёх углов, удаляются. Один шаг отмены; объединённая точка остаётся выбранной."},
    {"Shrink each connected group of selected points to one point at its own centre: every selected edge, or every run of selected faces, becomes a point; groups apart from each other stay apart (Merge joins them into one). Faces left with fewer than three corners go. One undo step.",
     "Стягивает каждую связную группу выбранных точек в одну точку в её собственном центре: каждое выбранное ребро или каждая цепочка выбранных граней становится точкой; отдельные группы остаются раздельными (Объединить соединяет их в одну). Грани, у которых остаётся меньше трёх углов, удаляются. Один шаг отмены."},
    {"Also remove the points the dissolve leaves with only two edges (the straight-through points of a loop). Off: they stay as extra corners of the merged faces.",
     "Также удаляет точки, у которых после растворения остаётся только два ребра (проходные точки петли). Выкл.: они остаются дополнительными углами объединённых граней."},
    {"The gizmo's axes follow the surface where the pivot was snapped (Y along the normal) and turn with your rotations, for moving a part along itself. In Polygon mode: the average normal of the selected points, edges or faces, so Move and Scale work along a curved or angled surface (on by default; World: the world's axes).",
     "Оси гизмо следуют за поверхностью, к которой привязан пивот (Y вдоль нормали), и поворачиваются вместе с вашими вращениями, чтобы двигать деталь вдоль неё самой. В режиме полигонов: средняя нормаль выбранных точек, рёбер или граней, благодаря чему Перемещение и Масштаб работают вдоль изогнутой или наклонной поверхности (включено по умолчанию; Мир: оси мира)."},
    {"Box select from empty space", "Выделение рамкой из пустого места"},
    {"Off: a drag from empty space turns the view, as in sculpting (Alt, the right or middle button and Space still navigate too). On, with Lock camera on, or holding Shift (add) or Ctrl (remove): a drag from empty space draws a selection box. A drag that starts on the model always selects. Remembered in the preferences.",
     "Выкл.: перетаскивание из пустого места вращает вид, как при скульптинге (Alt, правая или средняя кнопка и Пробел тоже перемещают вид). Вкл., при включённой блокировке камеры или с зажатым Shift (добавить) или Ctrl (убрать): перетаскивание из пустого места рисует рамку выделения. Перетаскивание, начатое на модели, всегда выделяет. Запоминается в настройках."},
    {"Auto Face group",
     "Автогруппа граней"},
    {"Every operation that makes new faces (Extrude walls, Inset rim, Bevel, Span) puts them in one new face group of its own, so one double-click selects them. Off: each keeps its own setting (Inset's rim and Bevel's New face group checkboxes). Remembered in the preferences.",
     "Каждая операция, создающая новые грани (стенки Экструдирования, ободок Вставки, Фаска, Пролёт), помещает их в отдельную новую группу граней, чтобы их можно было выделить двойным щелчком. Выкл.: каждая сохраняет свою настройку (флажки ободка Вставки и Новая группа граней у Фаски). Запоминается в настройках."},
    {"Inset", "Вставить"},
    {"Individual", "По отдельности"},
    {"Even thickness", "Равномерная толщина"},
    {"Keep shape", "Сохранять форму"},
    {"Close bottom", "Закрыть дно"},
    {"A whole open patch (a plane, a sheet) gets its back closed, so the result is solid; a selection on a closed Part is unchanged.", "Целый открытый участок (плоскость, лист) закрывается с обратной стороны, и результат получается сплошным; выделение на замкнутой Части не меняется."},
    {"Edges along normals", "Ребра вдоль нормалей"},
    {"Push the selected faces out along their normals (in, with a negative distance) with new side walls, as one region or face by face; selected open border edges extrude into a strip along the surface.", "Выдавливает выбранные грани вдоль их нормалей (внутрь при отрицательном расстоянии) с новыми "
     "боковыми стенками, единой областью или по отдельности; выбранные открытые граничные ребра "
     "выдавливаются в полосу вдоль поверхности."},
    {"How far out, as a fraction of the Part's size (negative: in).", "Расстояние выдавливания как доля размера Части (отрицательное значение: внутрь)."},
    {"Narrow the cap first by this much (a fraction of the selected region's narrowest width, per region), so the walls slant in.", "Предварительно сужает торец на эту величину (доля от наименьшей ширины выбранной области для "
     "каждого участка), чтобы стенки наклонялись внутрь."},
    {"Each face on its own, with a groove between neighbours, instead of the connected region.", "Каждая грань отдельно, с канавкой между соседними гранями, вместо связной области."},
    {"Where the selection bends, every face still moves the full distance along its own normal.", "В местах изгиба выделения каждая грань перемещается на полное расстояние вдоль своей нормали."},
    {"Move the whole region along one direction (its average normal) so it keeps its shape.", "Перемещать всю область в одном направлении (по ее усредненной нормали) для сохранения формы."},
    {"Edges: the strip stands on the surface instead of extending it.", "Ребра: полоса располагается на поверхности, а не продолжает ее."},
    // --- Tool > Polygon (Polygon mode, PanelPolygon.cpp) ---
    {"By Group", "По группам"},
    {"Extend each selected edge to its edge loop: across the quads, on through every vertex with four edges, until it comes back round or meets a pole or a border (a double-click on an edge does the same).", "Расширить каждое выбранное ребро до петли ребер: через четырехугольники, сквозь каждую вершину "
     "с четырьмя ребрами, пока она не замкнется или не встретит полюс либо границу (двойной клик по "
     "ребру делает то же самое)."},
    {"Extend each selected edge to its edge ring: the edges across the quads beside it, on until the ring comes back round or meets a triangle or a border (what an added edge loop would cut through).", "Расширить каждое выбранное ребро до кольца ребер: ребра поперек соседних четырехугольников, "
     "пока кольцо не замкнется или не встретит треугольник либо границу (линия, по которой прошла бы "
     "добавленная петля ребер)."},
    {"Extend the selection to the whole face groups the selected faces are in (a double-click on a face does the same).", "Расширить выделение на все группы граней, в которые входят выбранные грани (двойной клик по "
     "грани делает то же самое)."},
    {"Model with polygons: select Points, Edges or Faces of the Part on the model (click, Shift adds, Ctrl removes, drag a box; double-click an edge for its loop, a face for its face group), move them with the Transform gizmo and run the operations below on them. For low and medium-density meshes without subdivision or Micro levels. Esc, the button or any brush goes back to sculpting.", "Моделирование полигонами: выбирайте точки, ребра или грани Части на модели (клик, Shift "
     "добавляет, Ctrl убирает, рамка выделения; двойной клик по ребру выбирает его петлю, по грани - "
     "ее группу граней), перемещайте их с помощью гизмо Transform и выполняйте над ними операции "
     "ниже. Для сеток низкой и средней плотности без уровней подразделения или Micro. Esc, кнопка или "
     "любая кисть возвращают к лепке."},
    {"Operations", "Операции"},
    {"Polygon", "Полигон"},
    {"Polygon mode", "Режим полигонов"},
    {"Polygon mode selects points, edges and faces of the Part to model with", "Режим полигонов выбирает точки, ребра и грани Части для моделирования"},
    {"Ring", "Кольцо"},
    {"Only within selection", "Только внутри выделения"},
    {"Open Edges", "Откр. ребра"},
    {"Select by Angle", "Выбрать по углу"},
    {"Select by Angle keeps only the edges among those selected now (e.g. a loop's sharp stretch).", "«Выбрать по углу» оставляет только ребра среди уже выбранных (например, острый участок петли)."},
    {"Select by Angle takes the edges where the faces on either side meet at more than this many degrees (0 = flat). 30 finds the hard edges of most models; lower finds softer ones too.", "«Выбрать по углу» выбирает ребра, у которых грани с обеих сторон сходятся под углом больше "
     "указанного в градусах (0 = плоские). Значение 30 находит жесткие ребра большинства моделей; "
     "меньшие значения находят и более мягкие."},
    {"Select edges of the base level on the model, for edge creases: click an edge, Shift+click adds, Ctrl+click removes, double-click takes its edge loop. A Part with subdivision levels steps down to Level 1 (its base) first. Click the button again to sculpt.", "Выберите ребра базового уровня на модели для создания Crease на ребрах: клик по ребру, "
     "Shift+клик добавляет, Ctrl+клик убирает, двойной клик выбирает его петлю ребер. Часть с "
     "уровнями подразделения сначала переходит на Уровень 1 (свою базу). Нажмите кнопку еще раз для "
     "возврата к лепке."},
    {"Select every edge where the faces on either side meet at more than the Angle (30 degrees by default): the hard edges of a model. With Only within selection it keeps just those among the edges selected now.", "Выбрать каждое ребро, где грани с обеих сторон сходятся под углом больше параметра «Угол» (по "
     "умолчанию 30 градусов): жесткие ребра модели. При включенной опции «Только внутри выделения» "
     "остаются только ребра среди уже выбранных."},
    {"Select the edges that aren't selected, and drop those that are.", "Выбрать невыделенные ребра и снять выделение с выбранных."},
    // --- AI: the first-use notice for online services (PanelAiConsent.cpp, ai/Consent.h) ---
    {"Send to %s?", "Отправить в %s?"},
    {"What", "Что"},
    {"To", "Куда"},
    {"Pays", "Оплата"},
    {"your brush description and the current brush settings", "ваше описание кисти и текущие параметры кисти"},
    {"this image (framed, up to 1024 px)", "это изображение (в кадре, до 1024 пикс.)"},
    {"your description of the model", "ваше описание модели"},
    {"a check that the server answers, then your image or description", "проверка ответа сервера, затем ваше изображение или описание"},
    {"Free: Pollinations.ai pays (rate limited), no account", "Бесплатно: оплачивает Pollinations.ai (с ограничением частоты), без учетной записи"},
    {"Free: Hugging Face's shared GPUs (a daily allowance on your account or connection)", "Бесплатно: общие GPU Hugging Face (дневной лимит на аккаунт или подключение)"},
    {"You: billed per generation to your fal.ai key", "Вы: оплата за каждую генерацию по вашему ключу fal.ai"},
    {"You: billed per generation to your Meshy key", "Вы: оплата за каждую генерацию по вашему ключу Meshy"},
    {"You: billed per generation to your Hyper3D key", "Вы: оплата за каждую генерацию по вашему ключу Hyper3D"},
    {"You: billed to your Anthropic (Claude) key", "Вы: списание по вашему ключу Anthropic (Claude)"},
    {"You: billed to your OpenAI key", "Вы: списание по вашему ключу OpenAI"},
    {"You: billed to your OpenRouter key", "Вы: списание по вашему ключу OpenRouter"},
    {"You: billed to your API key", "Вы: оплата по вашему ключу API"},
    {"Whoever runs that server (your key, if you added one)", "Владелец сервера (ваш ключ, если вы его добавили)"},
    {"Whoever runs that ComfyUI server", "Владелец этого сервера ComfyUI"},
    {"Your sculpt stays on this computer. Asked once per service; Preferences > AI can revoke it.", "Ваш скульптинг остается на этом компьютере. Запрос выводится один раз для каждого сервиса; "
     "отозвать можно в меню Настройки > ИИ."},
    {"Allow", "Разрешить"},
    {"Use local instead", "Использовать локальный"},
    {"Set up local", "Настроить локально"},
    {"Looking for a model on this computer...", "Поиск модели на этом компьютере..."},
    {"Runs on this computer: nothing leaves it", "Работает на этом компьютере: данные не передаются вовне"},
    {"No local model found: how to run one (User Guide)", "Локальная модель не найдена: как ее запустить (Руководство пользователя)"},
    {"Online AI services", "Онлайн-сервисы ИИ"},
    {"Before the first request to a service on someone else's computer, SculptForge says what is sent and asks. Models on this computer never ask.", "Перед первым запросом к сервису на стороннем компьютере SculptForge сообщает об отправляемых "
     "данных и запрашивает разрешение. Локальные модели на этом компьютере запросов не выводят."},
    {"Blocked by your studio", "Заблокировано вашей студией"},
    {"Allowed by your studio", "Разрешено вашей студией"},
    {"Allowed", "Разрешено"},
    {"Asks first", "Спрашивать сначала"},
    {"Revoke", "Отозвать"},
    // Voxel Remesh up to 4096 (PanelRetopo.cpp)
    {"Estimate",
     "Оценка"},
    {"About %s triangles",
     "Треугольников: около %s"},
    {"About %s triangles, ~%s of memory",
     "Треугольников: около %s, памяти: ~%s"},
    {"About %s triangles, needs ~%s, %s free",
     "Треугольников: около %s, требуется ~%s, свободно %s"},
    {"About %s triangles, needs ~%s, %s free (may use swap)",
     "Треугольников: около %s, требуется ~%s, свободно %s (может использовать swap)"},
    {"Proceed anyway",
     "Все равно продолжить"},
    {"Remesh may use swap",
     "Remesh может использовать swap"},
    {"This needs about %s; %s is free. It may use swap and be slow.",
     "Для этого требуется около %s; свободно %s. Может использоваться swap, работа замедлится."},
    {"Voxel Remesh at resolution %d makes about %s triangles.",
     "Voxel Remesh с разрешением %d создает треугольников: около %s."},
    {"Your work is saved to the recovery copy first. Cancel in Tool > Remesh stops it and the Part stays as it is. This asks every time. A lower Resolution is lighter.",
     "Сначала работа сохраняется в резервную копию. «Отмена» в меню Инструмент > Remesh останавливает "
     "процесс, и Часть остается без изменений. Этот запрос выводится каждый раз. Более низкое "
     "значение Resolution требует меньше ресурсов."},
    {"About how many triangles Voxel Remesh makes at this Resolution, from the Part's surface area (fine detail smaller than a voxel counts, so a dense scan comes out lower). Above 512 also the memory the remesh needs; in orange when that is more than is free now but could run on swap (slow), in red when the computer can't hold it at all.",
     "Примерное количество треугольников, создаваемых Voxel Remesh при данном Resolution, на основе "
     "площади поверхности Части (мелкие детали меньше вокселя учитываются, поэтому для плотного скана "
     "число будет меньше). При значении выше 512 также отображается требуемая память; оранжевым, если "
     "она превышает текущий свободный объем, но может выполниться через swap (медленно), и красным, "
     "если компьютеру вовсе не хватает памяти."},
    {"Voxels across the model, 32 to 4096: higher keeps more detail and makes more triangles (about 4x for each doubling). The line under it estimates the result. Above 512 a remesh can make tens of millions of triangles and take minutes; it asks once first. If it needs more than the free memory it asks every time (swap makes it slow), and it won't start if the computer can't hold it at all. Ctrl+click to type a value.",
     "Количество вокселей по габаритам модели, от 32 до 4096: более высокие значения сохраняют больше "
     "деталей и создают больше треугольников (примерно в 4 раза при каждом удвоении). Строка ниже "
     "оценивает результат. При значении выше 512 remesh может создать десятки миллионов треугольников "
     "и занять несколько минут; сначала выводится один запрос. Если требуется больше свободной "
     "памяти, запрос выводится каждый раз (из-за swap процесс идет медленно), а если памяти совсем "
     "недостаточно, процесс не запустится. Ctrl+клик для ввода значения."},
    {"High resolution remesh",
     "Remesh высокого разрешения"},
    {"Voxel Remesh at resolution %d makes about %s triangles and needs about %s of memory (%s free).",
     "Voxel Remesh с разрешением %d создает треугольников: около %s и требует около %s памяти "
     "(свободно: %s)."},
    {"It can take a few minutes; Cancel in Tool > Remesh stops it and the Part stays as it is. This won't ask again until the Resolution goes back to 512 or less.",
     "Это может занять несколько минут; «Отмена» в меню Инструмент > Remesh останавливает процесс, и "
     "Часть остается без изменений. Запрос больше не появится, пока Resolution не вернется к 512 или "
     "меньше."},
    {"Sculpting that many triangles needs a fast computer: Decimate or a lower Resolution makes it lighter.",
     "Для лепки такого количества треугольников требуется быстрый компьютер: «Упростить» или более "
     "низкое Resolution облегчит модель."},
    // Panels in windows of their own (PanelWindows.cpp)
    {"Back in the main window", "Вернуть в главное окно"},
    {"Controls in its own window", "Элементы управления в отдельном окне"},
    {"In a window of its own", "В отдельном окне"},
    {"Show it", "Показать"},
    {"Move Controls to a window of its own, to keep on another monitor. It opens there next time too.", "Переместить «Элементы управления» в отдельное окно для размещения на другом мониторе. В "
     "следующий раз оно также откроется там."},
    {"Move the guide to a window of its own, to keep on another monitor. It opens there next time too.", "Переместить руководство в отдельное окно для размещения на другом мониторе. В следующий раз оно "
     "также откроется там."},
    {"Move this palette to a window of its own, to keep on another monitor or a pen display. Close that window to bring it back. It opens there next time too.", "Переместить эту палитру в отдельное окно для размещения на другом мониторе или интерактивном "
     "дисплее. Закройте окно, чтобы вернуть ее обратно. В следующий раз она также откроется там."},
    {"Open Controls (every shortcut and gesture) in a window of its own, to keep on another monitor.", "Открыть «Элементы управления» (все горячие клавиши и жесты) в отдельном окне для размещения на "
     "другом мониторе."},
    {"Open in its own window", "Открыть в отдельном окне"},
    {"Open the User Guide in a window of its own, to keep on another monitor. It opens there next time too.", "Открыть Руководство пользователя в отдельном окне для размещения на другом мониторе. В "
     "следующий раз оно также откроется там."},
    {"Put every panel that is in a window of its own back in the main window, and forget where those windows were.", "Вернуть все панели из отдельных окон в главное окно и сбросить позиции этих окон."},
    {"Put this panel back in the main window. Preferences > Saving & Layouts > Reset panel windows puts all of them back.", "Вернуть эту панель в главное окно. Настройки > Сохранение и интерфейс > Сбросить окна панелей "
     "возвращает все панели."},
    {"Reset panel windows", "Сбросить окна панелей"},
    {"User Guide in its own window", "Руководство пользователя в отдельном окне"},
    {"Alt+drag to add or move. Right-click an entry to remove it.", "Alt+перетаскивание для добавления или перемещения. Правый клик по элементу для его удаления."},
    {"Drop on My Panel to add", "Перетащите на «Моя панель» для добавления"},
    {"Drop on My Panel to move, elsewhere to remove", "Перетащите на «Моя панель» для перемещения или в другое место для удаления"},
    {"Drop on My Panel or a shelf to add", "Перетащите на «Моя панель» или полку для добавления"},
    {"Drop on My Panel or a shelf to move, elsewhere to remove", "Перетащите на «Моя панель» или полку для перемещения или в другое место для удаления"},
    {"Hold Alt and drag a button, or a section's title, from any palette into this panel. Right-click an entry to remove it.", "Удерживая Alt, перетащите кнопку или заголовок раздела из любой палитры в эту панель. Правый "
     "клик по элементу удаляет его."},
    {"My Panel", "Моя панель"},
    {"Add to My Panel", "Добавить в «Моя панель»"},
    {"Add to the top shelf", "Добавить на верхнюю полку"},
    {"Add to the left shelf", "Добавить на левую полку"},
    {"Add to the right shelf", "Добавить на правую полку"},
    {"Add to the bottom shelf", "Добавить на нижнюю полку"},
    {"Remove from My Panel", "Удалить из «Моя панель»"},
    {"Your own panel, floating at the cursor: the buttons, controls and sections you dragged into it (hold Alt and drag from any palette). Press the key again, or Esc, to close it. It is also a palette (Edit > My Panel) for a tray, and can be moved to a window of its own.", "Ваша собственная панель, всплывающая у курсора: кнопки, элементы управления и разделы, "
     "перетащенные в нее (удерживайте Alt и перетаскивайте из любой палитры). Нажмите клавишу еще раз "
     "или Esc, чтобы закрыть ее. Это также палитра (Правка > Моя панель) для панели интерфейса, ее "
     "можно переместить в отдельное окно."},
    {"Add images...",
     "Добавить изображения..."},
    {"Adjust Reference",
     "Настроить референс"},
    {"Behind the model: centred, 80% of the view's height. In the scene: just behind the model, as tall as it. Both back to the image's own proportions.",
     "Позади модели: по центру, 80% от высоты вида. В сцене: прямо за моделью, той же высоты. В обоих "
     "случаях восстанавливаются исходные пропорции изображения."},
    {"Embed",
     "Встроить"},
    {"Embed in the project",
     "Встроить в проект"},
    {"Flip across",
     "Отразить по горизонтали"},
    {"Flip up/down",
     "Отразить по вертикали"},
    {"Front reference image",
     "Фронтальный референс"},
    {"Front + side...",
     "Спереди + сбоку..."},
    {"GPU memory",
     "Память GPU"},
    {"GPU memory %.1f MB",
     "Память GPU %.1f МБ"},
    {"Handles on the selected reference image: drag inside it to move it, a corner to scale it (Shift keeps its proportions). Arrow keys move it, - and = scale it. Click another one to adjust that. Enter or Esc goes back to sculpting.",
     "Маркеры на выбранном референсном изображении: перетаскивание внутри перемещает его, за угол - "
     "масштабирует (Shift сохраняет пропорции). Клавиши со стрелками перемещают, - и = масштабируют. "
     "Нажмите на другое изображение для его настройки. Enter или Esc возвращает к лепке."},
    {"Hide every reference image, or show them again.",
     "Скрыть все референсные изображения или показать их снова."},
    {"How strongly the reference image shows over what is behind it.",
     "Степень видимости референсного изображения поверх того, что за ним."},
    {"Locked, Adjust leaves it where it is.",
     "Заблокировано, «Настроить» оставляет его на месте."},
    {"Mirror the image left to right.",
     "Отразить изображение слева направо."},
    {"Mirror the image top to bottom.",
     "Отразить изображение сверху вниз."},
    {"(missing)",
     "(отсутствует)"},
    {"(invalid image)",
     "(недопустимое изображение)"},
    {"linked:",
     "связано:"},
    {"Not found:",
     "Не найдено:"},
    {"Off, the reference shows only in this view: renders, exports, project thumbnails and the timelapse leave it out.",
     "Если выключено, референс отображается только в этом виде: в рендерах, экспорте, миниатюрах "
     "проекта и таймлапсе он опускается."},
    {"Pictures that stay in the view while you sculpt, to match against: behind the model, or as a plane at its front, side or top. They never take strokes. Dropping an image on the window while this section shows adds it too.",
     "Изображения, остающиеся в виде во время лепки для сверки: за моделью или плоскостью спереди, "
     "сбоку либо сверху. На них нельзя наносить мазки. Перетаскивание изображения в окно при открытом "
     "разделе также добавляет его."},
    {"Pictures to sculpt against: behind the model, or planes at its front, side or top. Drop images on the window while this shows.",
     "Изображения для сверки при лепке: позади модели или плоскости спереди, сбоку либо сверху. "
     "Перетащите изображения в окно, пока открыт этот раздел."},
    {"Reference image",
     "Референсное изображение"},
    {"Stamp view",
     "Заморозить вид"},
    {"Clear all",
     "Очистить всё"},
    {"Frozen views",
     "Замороженные виды"},
    {"Take every frozen view off the canvas.",
     "Убирает все замороженные виды с холста."},
    {"Freeze this view as a picture beside the model, turn, and freeze another to compare angles.",
     "Заморозьте этот вид как картинку рядом с моделью, поверните и заморозьте другой, чтобы сравнить ракурсы."},
    {"%d of %d frozen, %.1f MB of pictures",
     "%d из %d заморожено, %.1f МБ картинок"},
    {"Freeze the current view as a flat picture down the edge of the canvas. Turn the model and stamp again to compare angles side by side. At most four: the oldest goes. Pictures only, no extra mesh memory; they are not saved with the project.",
     "Замораживает текущий вид как плоскую картинку у края холста. Поверните модель и заморозьте снова, чтобы сравнить ракурсы рядом. Не больше четырёх: самая старая удаляется. Только картинки, без дополнительной памяти сетки; в проект они не сохраняются."},
    {"Reference images",
     "Референсные изображения"},
    {"Save the image inside the project, so it opens anywhere. Off, the project keeps only the file's path (a smaller project; the image must stay where it is).",
     "Сохранять изображение внутри проекта, чтобы открывать его везде. Если выключено, проект хранит "
     "только путь к файлу (проект меньше, но изображение должно оставаться на месте)."},
    {"Show in renders",
     "Показывать в рендерах"},
    {"Show or hide this shelf on its own. Tab over a shelf hides it; its tab on the canvas edge brings it back.",
     "Показать или скрыть эту полку отдельно. Tab над полкой скрывает её; её вкладка на краю холста возвращает её."},
    {"Show or hide this reference image.",
     "Показать или скрыть это референсное изображение."},
    {"Show Reference Images",
     "Показать референсные изображения"},
    {"Side reference image",
     "Боковое референсное изображение"},
    {"Take this reference image off the view.",
     "Убрать это референсное изображение из вида."},
    {"Two images, a front and a side view: each a plane in the scene behind the model, the same height, so the front shows in the Front view and the side in the Right view.",
     "Два изображения, вид спереди и сбоку: каждое плоскостью в сцене позади модели одинаковой "
     "высоты, так что переднее видно в виде Спереди, а боковое - в виде Справа."},
    {"What the reference images' textures take on the graphics card. Images over 4096 pixels are scaled down when they load.",
     "Объем видеопамяти, занимаемый текстурами референсных изображений. Изображения более 4096 "
     "пикселей уменьшаются при загрузке."},
    // --- The command line of the F3 search (CommandBar.cpp) ---
    {"Search, or say what you want: clay 40, mirror x", "Поиск или введите запрос: clay 40, mirror x"},
    {"%s - type a number", "%s - введите число"},
    {"%s - name a Part, or say all", "%s - укажите Часть или введите all"},
    {"%s - about %s triangles", "%s - треугольников: около %s"},
    {"%s - %s voxels", "%s - вокселей: %s"},
    {"Hide all", "Скрыть все"},
    {"Hide all except %s", "Скрыть все, кроме %s"},
    {"Hide %s", "Скрыть %s"},
    {"Show all except %s", "Показать все, кроме %s"},
    {"Show only %s", "Показать только %s"},
    {"Show %s", "Показать %s"},
    {"Isolate", "Изолировать"},
    {"Isolate %s", "Изолировать %s"},
    // View shadows and AO (PanelView.cpp)
    {"AO softness", "Мягкость AO"},
    {"AO strength", "Сила AO"},
    {"Ambient occlusion", "Ambient occlusion"},
    {"Creases and hollows darken where the light around the model can't reach. Auto: on when the graphics card has room for it (Standard tier and up).", "Складки и углубления затемняются там, куда не проникает окружающий свет. Авто: включено, если "
     "видеокарта справляется (уровень Standard и выше)."},
    {"How dark the occlusion gets.", "Степень затемнения окклюзии."},
    {"How soft and wide the occlusion looks.", "Степень мягкости и ширины окклюзии."},
    {"How soft the shadows' edges are.", "Степень мягкости краев теней."},
    {"Add a fill light: cool and soft, from the right, to lift the dark side.", "Добавить заполняющий свет: холодный и мягкий, справа, для подсветки темной стороны."},
    {"Add a key light: warm, from the upper left in front; it casts the view's shadows.", "Добавить рисующий свет: теплый, спереди слева сверху; отбрасывает тени в виде."},
    {"Add a rim light: from behind and above, along the silhouette.", "Добавить контурный свет: сзади и сверху, вдоль силуэта."},
    {"Drag on the ball to move the light around the model (the dot is the light; past the edge it goes round the back and shows as a ring); double-click puts it back where the material has it. Lit Sphere and studio shading.", "Перетаскивайте шарик, чтобы перемещать свет вокруг модели (точка - это источник света; за краем "
     "он переходит назад и отображается кольцом); двойной щелчок возвращает его в положение "
     "материала. Затенение Lit Sphere и студийное."},
    {"Drag on the ball to move this light around the model (the dot is the light; past the edge it goes round the back and shows as a ring); double-click puts it back where its role starts.", "Перетаскивайте шарик, чтобы перемещать этот свет вокруг модели (точка - это источник света; за "
     "краем он переходит назад и отображается кольцом); двойной щелчок возвращает его в исходное "
     "положение."},
    {"Fill light", "Заполняющий свет"},
    {"Four lights at most: remove one to add another.", "Не более четырех источников света: удалите один, чтобы добавить другой."},
    {"How bright this light is. With several lights, the brightest one's intensity is the total they share.", "Яркость этого света. При нескольких источниках интенсивность самого яркого задает их общий предел."},
    {"How dark the shadows get: 1 is the light's own share, towards 2 they deepen to black.", "Плотность теней: 1 соответствует доле самого источника, ближе к 2 они сгущаются до черного."},
    {"Key light", "Рисующий свет"},
    {"Lights", "Источники света"},
    {"Rim light", "Контурный свет"},
    {"Shadow strength", "Сила теней"},
    {"Shadow strength %.2f", "Сила теней %.2f"},
    {"Take this light away.", "Удалить этот источник света."},
    {"The light's colour: warm for a key, cool for a fill, white for a rim.", "Цвет источника света: теплый для рисующего, холодный для заполняющего, белый для контурного."},
    {"The view's cast shadows come from this light (Shadows & AO on). One light at most casts them: ticking it here takes them over; with none ticked they come from the material's light or the environment, as before.", "Тени в виде отбрасываются этим светом (при включенных Shadows & AO). Тени отбрасывает максимум "
     "один источник: отметка здесь переключает их на него; если ни один не отмечен, они исходят от "
     "света материала или окружения, как и раньше."},
    {"Up to four lights of your own on top of the material's light or the PBR environment: a Key (the main light; it starts with the view's shadows), a Fill (soft, from the other side) and a Rim (from behind, along the edges). Each has a direction pad, a colour, an intensity and a Shadows tick (one light casts them). Together they add one light's worth of exposure: a second light shares it with the first instead of piling on, up to the strongest light's own intensity. Saved in the project.", "До четырех собственных источников света поверх света материала или PBR-окружения: Key (основной "
     "свет; изначально дает тени вида), Fill (мягкий, с противоположной стороны) и Rim (сзади, вдоль "
     "краев). У каждого есть панель направления, цвет, интенсивность и флажок Shadows (тени "
     "отбрасывает один источник). Вместе они дают суммарную экспозицию одного источника: второй свет "
     "разделяет ее с первым, а не накладывается поверх, вплоть до интенсивности самого яркого "
     "источника. Сохраняется в проекте."},
    {"Shadow softness", "Мягкость теней"},
    {"Shadows", "Тени"},
    {"Shadows & AO", "Shadows & AO"},
    {"Shadows and ambient occlusion with the Lit Sphere and studio shading too, not only in the PBR view.", "Тени и ambient occlusion также при затенении Lit Sphere и студийном, а не только в виде PBR."},
    {"Shadows cast by the key light: the nose on the cheek, the brow over the eyes. Auto: on when the graphics card has room for them (Standard tier and up). They step aside while you orbit or sculpt if the frame needs it.", "Тени, отбрасываемые рисующим светом: нос на щеке, бровь над глазами. Авто: включено, если "
     "видеокарта справляется (уровень Standard и выше). Они временно отключаются при вращении или "
     "лепке, если этого требует частота кадров."},
    {"With Lit Sphere shading", "С затенением Lit Sphere"},
    {"Recommended models",
     "Рекомендуемые модели"},
    {"Get a free token",
     "Получить бесплатный токен"},
    {"Get a key",
     "Получить ключ"},
    {"Billed to your own account, at the provider's list price (it can change).",
     "Оплата с вашего аккаунта по прейскуранту провайдера (может меняться)."},
    {"Sharp, clean shapes with fine detail.",
     "Четкие, аккуратные формы с мелкой детализацией."},
    {"Clean geometry. Not licensed in the EU, UK or South Korea.",
     "Чистая геометрия. Нет лицензии в ЕС, Великобритании и Южной Корее."},
    {"The most photographic look.",
     "Наиболее фотореалистичный вид."},
    {"Shared GPUs with a daily allowance: no key, no account.",
     "Общие GPU с суточным лимитом: без ключа и аккаунта."},
    {"The fastest free one; works from text too.",
     "Самый быстрый бесплатный вариант; работает и по тексту."},
    {"The best detail; needs a Hugging Face PRO token.",
     "Лучшая детализация; нужен токен Hugging Face PRO."},
    {"Switched off",
     "Отключено"},
    {"May be slow to start",
     "Первый запуск может быть медленным"},
    {"Tripo (direct) - paid, your key",
     "Tripo (напрямую) - платно, ваш ключ"},
    {"Tripo v3.1 (H3.1) - recommended",
     "Tripo v3.1 (H3.1) - рекомендуется"},
    {"Tripo v3.0",
     "Tripo v3.0"},
    {"Off until you add your own key from your Tripo account (developers.tripo3d.ai).",
     "Отключено, пока вы не укажете собственный ключ из аккаунта Tripo (developers.tripo3d.ai)."},
    {"Sends your image or description to Tripo (openapi.tripo3d.ai), which builds the shape. About $0.20 a picture and $0.10 a description, billed to your Tripo account.",
     "Отправляет изображение или описание в Tripo (openapi.tripo3d.ai), создающий форму. Около $0.20 "
     "за изображение и $0.10 за описание с оплатой с вашего аккаунта Tripo."},
    {"Choose another model, or a paid service from the Recommended list.",
     "Выберите другую модель или платный сервис из списка «Рекомендуемые»."},
    {"You: billed per generation to your Tripo key",
     "Вы: оплата за генерацию по вашему ключу Tripo"},
    {"Start from an image, then make it yours.",
     "Начните с изображения, затем доработайте под себя."},
    {"List prices as of %s; they may change.",
     "Прейскурант по состоянию на %s; цены могут измениться."},
    {"About 2 minutes and 20 credits a picture (10 for text). Fast and good all-round.",
     "Около 2 минут и 20 кредитов за изображение (10 за текст). Быстро и универсально."},
    {"Best results: a single object on a plain or transparent background.",
     "Наилучший результат: один объект на однородном или прозрачном фоне."},
    // --- Circle shapes (#213) ---
    {"Draw from corner", "Рисовать из угла"},
    {"Keep round", "Сохранять круглым"},
    {"Always a perfect circle. Shift while dragging flips it for that drag (Select and Cut already hold Shift: letting go of it flips).", "Всегда правильный круг. Shift при перетаскивании инвертирует поведение для этого действия (в "
     "Select и Cut клавиша Shift уже зажата: ее отпускание инвертирует)."},
    {"The press and the cursor are opposite corners of the circle's box, not its centre. Cut Circle: Alt at the press turns it on for one drag.", "Точка нажатия и курсор - противоположные углы рамки круга, а не его центр. Cut Circle: Alt при "
     "нажатии включает режим на одно перетаскивание."},
    {"Ctrl+Shift+drag a circle from its centre (Alt at the press: from a corner): Away cuts a round hole through the Part, In a pocket Depth deep, Add a round boss, Clip presses what lies outside it onto its rim. Let go of Shift while dragging to keep it round.", "Ctrl+Shift+перетаскивание круга из центра (Alt при нажатии: из угла): Away вырезает круглое "
     "отверстие сквозь Часть, In - выемку глубиной Depth, Add - круглый выступ, Clip прижимает то, "
     "что снаружи, к его границе. Отпустите Shift при перетаскивании, чтобы сохранить круглым."},
    {"Ctrl+Shift+drag a circle from its centre to keep what's inside and hide the rest; add Alt to hide the inside. Let go of Shift while dragging to keep it round.", "Ctrl+Shift+перетаскивание круга из центра сохраняет то, что внутри, и скрывает остальное; "
     "добавьте Alt, чтобы скрыть область внутри. Отпустите Shift при перетаскивании, чтобы сохранить "
     "круглым."},
    {"Ctrl+drag a circle from its centre and masks everything inside it; Ctrl+Alt+drag unmasks. Shift while dragging keeps it round; drag from a corner with the option in Tool > Masking. The far side is included.", "Ctrl+перетаскивание круга из центра маскирует все внутри него; Ctrl+Alt+перетаскивание снимает "
     "маску. Shift при перетаскивании сохраняет круглым; перетаскивание из угла доступно через "
     "параметр в Tool > Masking. Обратная сторона также затрагивается."},
    // --- Python scripting (app/Python.h, PanelPython.cpp, Console.cpp) ---
    {"A Python script can do anything a program on this computer can. Only run scripts you trust. Scripts run only when you run them, or at start-up if you tick one below; nothing you open can start one.",
     "Скрипт Python может выполнять любые действия, доступные программам на этом компьютере. "
     "Запускайте только доверенные скрипты. Скрипты выполняются только по вашей команде или при "
     "запуске программы, если отмечены ниже; открываемые файлы не могут их запустить."},
    {"Commands",
     "Команды"},
    {"Enable Python scripts",
     "Включить скрипты Python"},
    {"Lets the console and the Scripts folder run Python. A Python script is a program: it can do anything you can on this computer (files, network, other programs). Only run scripts you trust. Off by default.",
     "Разрешает консоли и папке Scripts выполнять Python. Скрипт Python - это программа: он может "
     "делать на этом компьютере все, что и вы (файлы, сеть, другие программы). Запускайте только "
     "доверенные скрипты. По умолчанию отключено."},
    {"Open Scripts folder",
     "Открыть папку Scripts"},
    {"Put .py files in the Scripts folder (Preferences > Scripts) to list them here.",
     "Поместите файлы .py в папку Scripts (Настройки > Scripts), чтобы они отображались здесь."},
    {"Python scripts",
     "Скрипты Python"},
    {"Python, such as  sf.run('remesh', resolution=200)   or   print(doc.parts)",
     "Python, например  sf.run('remesh', resolution=200)   или   print(doc.parts)"},
    {"Scripts",
     "Скрипты"},
    {"The .py files in this folder are listed under File > Script. Packages you install into its site-packages folder can be imported.",
     "Файлы .py в этой папке отображаются в меню File > Script. Пакеты, установленные в папку "
     "site-packages, можно импортировать."},
    {"Run at start-up",
     "Запускать при старте"},
    {"Ticked scripts run each time SculptForge starts (with Python on), so the buttons and panels they add are there. A script that changed doesn't run until you tick it again.",
     "Отмеченные скрипты выполняются при каждом запуске SculptForge (при включенном Python), поэтому "
     "добавленные ими кнопки и панели остаются доступными. Измененный скрипт не запустится, пока вы "
     "не отметите его повторно."},
    {"Trust this version",
     "Доверять этой версии"},
    {"changed, didn't run",
     "изменен, не запускался"},
    {"The script changed since you chose to run it at start-up, so it didn't run. Look at what changed; if you trust it, this runs it at start-up from now on (it doesn't run it now).",
     "Скрипт изменился с момента добавления в автозапуск, поэтому он не был выполнен. Проверьте "
     "изменения; если вы доверяете ему, это действие включит его запуск при старте (сейчас он запущен "
     "не будет)."},
    // --- PanelRenderBridge.cpp (tools/i18n/coverage.py) ---
    {"Changed since you confirmed it",
     "Изменен после подтверждения"},
    {"Choose Editor...",
     "Выбрать редактор..."},
    {"Choose Folder...",
     "Выбрать папку..."},
    {"Choose Helper...",
     "Выбрать утилиту..."},
    {"Choose the image editor finished stills open in: any program.",
     "Выберите графический редактор для готовых кадров: любая программа."},
    {"Choose the program that renders: OpenUSD's usdrecord (from your USD install, a USD Python bundle or your studio's tools). It runs as its own program with the renderers your USD install finds.",
     "Выберите программу для рендера: usdrecord из OpenUSD (из вашей установки USD, сборки USD Python "
     "или студийных инструментов). Она работает как отдельная программа с рендерами, найденными вашей "
     "установкой USD."},
    {"Choose where finished stills are kept.",
     "Выберите место хранения готовых кадров."},
    {"Default",
     "По умолчанию"},
    {"Format",
     "Формат"},
    {"Height of the still in pixels (from the view's shape while Match view is on).",
     "Высота кадра в пикселях (по форме вида при включенной функции Match view)."},
    {"Image editor",
     "Графический редактор"},
    {"Key, fill and rim lights that turn with the camera, and a soft white sky. Off: the renderer's own camera light.",
     "Рисующий, заполняющий и контурный свет, поворачивающиеся вместе с камерой, и мягкое белое небо. "
     "Если выключено: собственный свет камеры рендера."},
    {"Looking for renderers...",
     "Поиск рендеров..."},
    {"Match view",
     "По виду"},
    {"Open each finished still in your image editor (Preferences > Render bridge).",
     "Открывать каждый готовый кадр в графическом редакторе (Настройки > Render bridge)."},
    {"Open in Image Editor",
     "Открыть в графическом редакторе"},
    {"Open in editor when done",
     "Открыть в редакторе по готовности"},
    {"Open stills with your system's default program for images.",
     "Открывать кадры системной программой просмотра изображений по умолчанию."},
    {"Open the folder the stills are kept in.",
     "Открыть папку с сохраненными кадрами."},
    {"Open the still in the image editor chosen in Preferences > Render bridge (else your system's default).",
     "Открыть кадр в графическом редакторе, выбранном в Настройки > Render bridge (иначе - по "
     "умолчанию в системе)."},
    {"PNG for previews; EXR (linear, high dynamic range) for compositing.",
     "PNG для предпросмотра; EXR (линейный, HDR) для композитинга."},
    {"Render a still from this view with a renderer you have installed (any Hydra render delegate your USD tools find), then see it here, keep it and open it in your image editor.",
     "Срендерить кадр из этого вида с помощью установленного рендера (любой Hydra render delegate, "
     "найденный инструментами USD), просмотреть его здесь, сохранить и открыть в графическом "
     "редакторе."},
    {"Render bridge",
     "Render bridge"},
    {"Render helper",
     "Утилита рендера"},
    {"Render the visible Parts from the current view with the chosen renderer.",
     "Срендерить видимые Части из текущего вида с помощью выбранного рендера."},
    {"Render with... (preview)",
     "Срендерить с помощью... (предпросмотр)"},
    {"Renderer",
     "Рендер"},
    {"Rendering %d:%02d",
     "Рендеринг %d:%02d"},
    {"Renders folder",
     "Папка рендеров"},
    {"Renders go through a render helper you already have: OpenUSD's usdrecord, with any Hydra renderer your USD install finds. Choose it once:",
     "Рендеринг выполняется через уже имеющуюся утилиту: usdrecord из OpenUSD с любым рендером Hydra, "
     "найденным установкой USD. Выберите ее один раз:"},
    {"Save a copy of the still somewhere else.",
     "Сохранить копию кадра в другое место."},
    {"SculptForge runs this program as a separate process to render, with the renderers your USD install finds. Only use one you trust.",
     "SculptForge запускает эту программу как отдельный процесс для рендера с рендерами, найденными "
     "вашей установкой USD. Используйте только утилиту, которой доверяете."},
    {"Show Folder",
     "Показать папку"},
    {"Stop the render.",
     "Остановить рендер."},
    {"Studio light",
     "Студийный свет"},
    {"System Default",
     "Системный по умолчанию"},
    {"The Hydra renderers your render helper finds (its own plugin paths). Default is the helper's own (the fast preview renderer that comes with OpenUSD).",
     "Рендеры Hydra, найденные утилитой рендера (по собственным путям плагинов). По умолчанию "
     "используется собственный рендер утилиты (быстрый рендер предпросмотра в комплекте с OpenUSD)."},
    {"The render helper changed",
     "Утилита рендера изменилась"},
    {"The still has the viewport's shape; off: the width and height you type.",
     "Кадр повторяет пропорции вьюпорта; если выключено: заданные ширина и высота."},
    {"This file is different from the one you confirmed (an update, or something replaced it). SculptForge runs it only if you say so.",
     "Этот файл отличается от подтвержденного вами (обновление или замена). SculptForge запустит его "
     "только с вашего разрешения."},
    {"Turned off by your studio's policy",
     "Отключено политикой вашей студии"},
    {"Use Found",
     "Использовать найденный"},
    {"Use This Helper",
     "Использовать эту утилиту"},
    {"Use the usdrecord found on your PATH (you confirm it before it runs).",
     "Использовать usdrecord, найденный в PATH (с подтверждением перед запуском)."},
    {"Use this render helper?",
     "Использовать эту утилиту рендера?"},
    {"Width",
     "Ширина"},
    {"Width of the still in pixels.",
     "Ширина кадра в пикселях."},
    {"not set up",
     "не настроено"},
    {"system default",
     "по умолчанию в системе"},
    {"Freehand",
     "От руки"},
    {"Points",
     "Точки"},
    {"Straight",
     "Прямая"},
    {"Line",
     "Линия"},
    {"Next line",
     "Следующая линия"},
    {"Snap points to surface",
     "Привязка точек к поверхности"},
    {"Cut with tube",
     "Вырезать трубкой"},
    {"Make this tube a cutter: the Part it lies on is shown with the tube carved out (Boolean Subtract), and the cut follows every edit of the tube's points, radii and shape. Unlike Result > Subtract the tube stays a tube, so you can keep reshaping the cut. Click again to stop cutting. Make Boolean Mesh keeps the result as a Part.",
     "Делает эту трубку резаком: на Части, на которой она лежит, отображается вырез по форме трубки (Boolean Subtract), и вырез обновляется при каждом изменении точек, радиусов и формы трубки. В отличие от «Результат > Subtract», трубка остаётся трубкой, поэтому форму выреза можно продолжать менять. Нажмите ещё раз, чтобы прекратить вырезание. «Создать сетку Boolean» сохраняет результат как Часть."},
    {"The cut is approximate: the Boolean fell back to voxels. A tube that folds over itself at a tight bend (or a Part that isn't closed) does this: move the tube's points apart or make it thinner there.",
     "Вырез приблизительный: Boolean перешёл на воксели. Так бывает, если трубка складывается сама на себя на крутом изгибе (или Часть не замкнута): раздвиньте точки трубки или сделайте её тоньше в этом месте."},
    {"(%d selected)",
     "(выбрано: %d)"},
    {"Drag to draw: the stroke becomes the tube or curve, smoothed and simplified into points.",
     "Перетащите для рисования: мазок преобразуется в трубку или кривую, сглаживается и упрощается до "
     "точек."},
    {"Click to place points one by one: each click adds a point to the curve being built, on the model where Snap to surfaces finds it. Enter, Next line, Esc or Draw Tube off ends the line; the next click starts a new one.",
     "Щелкайте для добавления точек по одной: каждый щелчок добавляет точку в создаваемую кривую на "
     "модели там, где срабатывает Snap to surfaces. Клавиши Enter, Esc, кнопка Next line или "
     "отключение Draw Tube завершают линию; следующий щелчок начинает новую."},
    {"End the curve being built: the next click starts a new one (Enter does the same).",
     "Завершить создаваемую кривую: следующий щелчок начнет новую (Enter делает то же самое)."},
    {"A smooth curve through the points (for new tubes and curves, and the active one). Switching keeps the points.",
     "Гладкая кривая через точки (для новых трубок и кривых, а также для активной). Переключение "
     "сохраняет точки."},
    {"Straight spans between the points with sharp corners, a polyline (for new tubes and curves, and the active one). Switching keeps the points.",
     "Прямые отрезки между точками с острыми углами, полилиния (для новых трубок и кривых, а также "
     "для активной). Переключение сохраняет точки."},
    {"Put the selected points (or all of them) on the nearest surface of the other visible Parts: a curve lies on it, a tube half sunk in. One undo step. With Snap to surfaces on, a curve's dot dragged over a Part lands on it too.",
     "Поместить выбранные точки (или все) на ближайшую поверхность других видимых Частей: кривая "
     "ложится на нее, трубка погружается наполовину. Один шаг отмены. При включенной функции Snap to "
     "surfaces точка кривой, перетаскиваемая над Частью, также привязывается к ней."},
    {"Delete the selected points (orange; Shift+click selects several). Alt+click a point does the same.",
     "Удалить выбранные точки (оранжевые; Shift+щелчок выбирает несколько). Alt+щелчок по точке "
     "делает то же самое."},
    {"Shift+click dots to select several; Move, Scale and Rotate (W, E, R) work on them.",
     "Shift+щелчок по точкам для выбора нескольких; Move, Scale и Rotate (W, E, R) работают с ними."},
    {"Hold Alt and drag a button, a slider, a checkbox or a section's title from any palette into this panel. Right-click an entry to remove it.", "Зажмите Alt и перетащите кнопку, ползунок, флажок или заголовок раздела из любой палитры в эту "
     "панель. Щелкните правой кнопкой мыши по элементу, чтобы удалить его."},
    {"(not shown now)", "(сейчас скрыто)"},
    {"Its palette does not show this control right now (it depends on the Part or the mode). It comes back when it does.", "В ее палитре этот элемент управления сейчас не отображается (зависит от Части или режима). Он "
     "вернется, когда станет доступен."},
    {"Triangle count", "Количество треугольников"},
    {"How many triangles the active Part has at its current level. Hold Alt and drag it into My Panel to keep it in view.", "Количество треугольников у активной Части на текущем уровне. Зажмите Alt и перетащите в панель "
     "My Panel, чтобы держать на виду."},
    {"Subdivision levels", "Уровни подразделения"},
    {"The level you are on, how many the Part has, and the triangles of the lowest and highest. Hold Alt and drag it into My Panel to keep it in view.", "Текущий уровень, их общее число у Части, а также количество треугольников на нижнем и верхнем "
     "уровнях. Зажмите Alt и перетащите в панель My Panel, чтобы держать на виду."},
    // Tool > Scatter (PanelScatter.cpp)
    {"Another seed gives another random scatter with the same settings.",
     "Другое значение зерна дает другое случайное распределение с теми же параметрами."},
    {"Copies",
     "Копии"},
    {"Count",
     "Количество"},
    {"Count %d",
     "Количество: %d"},
    {"Each copy becomes its own Part (up to 500). Off: all of them are one Part, each copy its own face group.",
     "Каждая копия становится отдельной Частью (до 500). Если выключено: все они составляют одну "
     "Часть, где каждая копия - отдельная группа граней."},
    {"Each copy gets a random size between these two (1 = the piece's own size).",
     "Каждая копия получает случайный размер между этими двумя (1 = собственный размер фрагмента)."},
    {"Each copy is turned about its up side by a random angle up to this either way (180: any way round).",
     "Каждая копия поворачивается вокруг своей вертикальной оси на случайный угол вплоть до этого "
     "значения в любую сторону (180: в любом направлении)."},
    {"Each copy leans off the surface by a random angle up to this.",
     "Каждая копия отклоняется от поверхности на случайный угол вплоть до этого значения."},
    {"Each copy stands along the surface where it sits (its up side along the surface's normal). Off: every copy stays upright, as the piece was made.",
     "Каждая копия выравнивается по поверхности в точке размещения (ее верхняя сторона - по нормали к "
     "поверхности). Если выключено: каждая копия остается вертикальной, как и был создан фрагмент."},
    {"Follow the surface",
     "По поверхности"},
    {"How many copies to scatter.",
     "Количество копий для распределения."},
    {"Keep apart",
     "Разделять"},
    {"Keep it",
     "Оставить"},
    {"Keeps the copies' boxes apart, so long or flat pieces pack close. Off: a round space around each copy (looser, more even gaps).",
     "Сохраняет границы копий раздельно, чтобы длинные или плоские элементы укладывались плотно. Если "
     "выключено: круговая область вокруг каждой копии (более свободные, равномерные промежутки)."},
    {"Keeps this Scatter as it is: the settings no longer change it.",
     "Сохраняет этот Scatter как есть: параметры больше не будут его изменять."},
    {"Lie flat",
     "Плашмя"},
    {"Only the masked area",
     "Только маскированная область"},
    {"Piece",
     "Фрагмент"},
    {"Random tilt",
     "Случайный наклон"},
    {"Random turn",
     "Случайный поворот"},
    {"Scatter only where the active Part is masked (mask it first: Ctrl+drag), not over all of it.",
     "Распределять только там, где активная Часть замаскирована (сначала замаскируйте: "
     "Ctrl+перетаскивание), а не по всей поверхности."},
    {"Scatters the copies over the active Part as a new Part (one undo step). Until you do something else, changing a setting scatters them again in its place.",
     "Распределяет копии по активной Части в виде новой Части (один шаг отмены). Пока вы не выполните "
     "другое действие, изменение параметра перераспределяет их заново на том же месте."},
    {"Seed",
     "Зерно"},
    {"Seed %d",
     "Зерно: %d"},
    {"Separate Parts",
     "Раздельные Части"},
    {"Shape size",
     "Размер формы"},
    {"Shape size %.3f",
     "Размер формы %.3f"},
    {"Size from",
     "Размер от"},
    {"Size from %.2f",
     "Размер от %.2f"},
    {"Size to",
     "Размер до"},
    {"Slides the copies over the surface until no two overlap or touch. Copies that still have no room are left out (the status line says how many): fewer or smaller copies, or less spacing, fit more.",
     "Сдвигает копии по поверхности, пока они не перестанут перекрываться или касаться. Копии, для "
     "которых не хватило места, исключаются (в строке состояния указано их число): меньшее "
     "количество, меньший размер или меньший интервал позволяют разместить больше."},
    {"Spacing",
     "Интервал"},
    {"The built-in shape's size, as a fraction of the active Part's size.",
     "Размер встроенной формы как доля от размера активной Части."},
    {"The gap kept between copies, in copy sizes: 0 lets them just touch.",
     "Промежуток между копиями в единицах их размера: 0 позволяет им соприкасаться."},
    {"The piece's thinnest side faces out of the surface, so scales, coins and leaves lie flat. Off: its own up side (+Y) does.",
     "Самая тонкая сторона фрагмента направлена наружу от поверхности, чтобы чешуйки, монеты и листья "
     "лежали плашмя. Если выключено: наружу направлен его собственный верх (+Y)."},
    {"Tight fit",
     "Плотная подгонка"},
    {"What is scattered over the active Part: a built-in shape (a pebble, a cube...) or another Part, such as a scale, a stud or a leaf you made. Its copies go on the active Part.",
     "Что распределяется по активной Части: встроенная форма (галька, куб...) или другая Часть, "
     "например созданная вами чешуйка, заклепка или лист. Ее копии размещаются на активной Части."},
    {"Where the copies sit, in their own heights along the surface: 0 is half sunk in it, 0.5 resting on it, below 0 deeper in.",
     "Положение копий по высоте вдоль поверхности: 0 - наполовину погружены, 0.5 - лежат на "
     "поверхности, меньше 0 - глубже внутри."},
    {"to %.2f",
     "до %.2f"},
    // --- Navigation: gesture names, hold-key status lines (NavBindings.h, Input.cpp) ---
    {"Brush size, finely (Ctrl+Shift+right-drag)", "Размер кисти точно (Ctrl+Shift+перетаскивание правой кнопкой)"},
    {"Centre the view on the pointer (Alt+middle click); a drag pans", "Центрировать вид по указателю (Alt+щелчок средней кнопкой); перетаскивание панорамирует"},
    {"Erase mask (Ctrl+Alt+drag)", "Стереть маску (Ctrl+Alt+перетаскивание)"},
    {"Hide / show by a shape (Ctrl+Shift+drag)", "Скрыть / показать формой (Ctrl+Shift+перетаскивание)"},
    {"Invert a stroke (Alt+drag; on the background: pan)", "Инвертировать мазок (Alt+перетаскивание; на фоне: панорамирование)"},
    {"Invert a stroke (Ctrl+drag)", "Инвертировать мазок (Ctrl+перетаскивание)"},
    {"Mask (Ctrl+Alt+drag)", "Маска (Ctrl+Alt+перетаскивание)"},
    {"Mask (Ctrl+drag; on the background: clear the mask)", "Маска (Ctrl+перетаскивание; на фоне: очистить маску)"},
    {"Mask (Ctrl+drag; on the background: zoom)", "Маска (Ctrl+перетаскивание; на фоне: зум)"},
    {"Pan (Alt+middle-drag)", "Панорамирование (Alt+перетаскивание средней кнопкой)"},
    {"Pan (Alt+right-drag)", "Панорамирование (Alt+перетаскивание правой кнопкой)"},
    {"Pan (Shift+Alt+left-drag)", "Панорамирование (Shift+Alt+перетаскивание левой кнопкой)"},
    {"Pan (Shift+drag)", "Панорамирование (Shift+перетаскивание)"},
    {"Pan (middle-drag)", "Панорамирование (перетаскивание средней кнопкой)"},
    {"Select and frame a Part (Shift+Alt+click)", "Выбрать и приблизить Часть (Shift+Alt+щелчок)"},
    {"Smooth (Shift+drag)", "Сгладить (Shift+перетаскивание)"},
    {"Turn the view", "Повернуть вид"},
    {"Turn the view (Alt+left-drag)", "Повернуть вид (Alt+перетаскивание левой кнопкой)"},
    {"Turn the view (Alt+left-drag, Blender's emulated middle button)", "Повернуть вид (Alt+перетаскивание левой кнопкой, эмуляция средней кнопки как в Blender)"},
    {"Turn the view (right-drag)", "Повернуть вид (перетаскивание правой кнопкой)"},
    {"Turn the view, snapping (Shift+right-drag)", "Повернуть вид с привязкой (Shift+перетаскивание правой кнопкой)"},
    {"Zoom (Alt+right-drag)", "Зум (Alt+перетаскивание правой кнопкой)"},
    {"Zoom (Ctrl+drag)", "Зум (Ctrl+перетаскивание)"},
    {"Zoom (Ctrl+middle-drag)", "Зум (Ctrl+перетаскивание средней кнопкой)"},
    {"Zoom (Ctrl+right-drag)", "Зум (Ctrl+перетаскивание правой кнопкой)"},
    {"Zoom beside the model, Erase mask on it (Ctrl+Alt+left-drag)", "Зум вне модели, стереть маску на ней (Ctrl+Alt+перетаскивание левой кнопкой)"},
    {"%s: give it a key in Preferences > Navigation, then hold it and drag", "%s: назначьте клавишу в Настройки > Navigation, затем удерживайте ее и перетаскивайте"},
    {"Hold %s and drag anywhere to turn the view", "Удерживайте %s и перетаскивайте в любом месте для поворота вида"},
    {"Hold %s and drag anywhere to pan the view", "Удерживайте %s и перетаскивайте в любом месте для панорамирования вида"},
    {"Hold %s and drag anywhere to zoom", "Удерживайте %s и перетаскивайте в любом месте для зумирования"},
    {"Navigation bindings back to their defaults", "Сбросить привязки навигации на значения по умолчанию"},
    {"%s on  \xc2\xb7  Esc turns it off", "%s включено  ·  Esc отключает"},
    // --- Added after the first tables (controller buttons, saved layouts, blur reach, See-through) ---
    {"Each blur widens %.1fx",
     "Каждое размытие расширяет в %.1fx"},
    {"Each blur widens",
     "Каждое размытие расширяет"},
    {"Each Blur click in a row (within about 2 seconds, on the same mask) reaches this many times further than the click before: at 2x a few clicks go from a slightly soft edge to a very soft one. 1x blurs every click the same, as always. Big Parts cap the reach to stay quick.",
     "Каждый клик Blur подряд (в течение примерно 2 секунд на одной и той же маске) действует во столько раз дальше предыдущего клика: при 2x несколько кликов превращают слегка мягкий край в очень мягкий. При 1x каждый клик размывает одинаково, как обычно. Большие Части ограничивают охват для сохранения скорости."},
    {"Clear controller buttons",
     "Очистить кнопки контроллера"},
    {"No game controller found",
     "Игровой контроллер не найден"},
    {"Press a controller button for '%s'",
     "Нажмите кнопку контроллера для '%s'"},
    {"A game controller's buttons (and the SpaceMouse's) run any action, as keys do: the action runs when the button goes down. A pie menu, the Quick Menu or the stroke popup on a button: hold it, point with the pen or mouse and let go to pick, or tap it and click. Buttons only: the sticks do nothing here.",
     "Кнопки игрового контроллера (и SpaceMouse) выполняют любое действие, как и клавиши: действие срабатывает при нажатии кнопки. Круговое меню, Quick Menu или всплывающее меню мазка на кнопке: удерживайте ее, наведите перо или мышь и отпустите для выбора либо коснитесь и кликните. Только кнопки: стики здесь ничего не делают."},
    {"Bind a button to any action in Preferences > Hotkeys: click the controller tile beside the action, then press the button. A pie menu on a button works in Clean view too.",
     "Привяжите кнопку к любому действию в Настройки > Горячие клавиши: нажмите плитку контроллера рядом с действием, затем нажмите кнопку. Круговое меню на кнопке работает и в виде Clean."},
    {"Click, then press a button of a game controller (or the SpaceMouse) to run this action with it. Esc cancels, Backspace clears. A pie menu on a button works in Clean view too.",
     "Кликните, затем нажмите кнопку игрового контроллера (или SpaceMouse), чтобы запускать это действие с ее помощью. Esc отменяет, Backspace очищает. Круговое меню на кнопке работает и в виде Clean."},
    {"Controller button",
     "Кнопка контроллера"},
    {"Controller buttons",
     "Кнопки контроллера"},
    {"Esc cancels, Backspace clears. A button that's bound already moves here.",
     "Esc отменяет, Backspace очищает. Уже назначенная кнопка переместится сюда."},
    {"Frees every controller button.",
     "Освобождает все кнопки контроллера."},
    {"Frees this button.",
     "Освобождает эту кнопку."},
    {"Last button pressed:",
     "Последняя нажатая кнопка:"},
    {"No buttons bound.",
     "Нет привязанных кнопок."},
    {"Off: a game controller's buttons are ignored.",
     "Выкл: кнопки игрового контроллера игнорируются."},
    {"Unbind",
     "Отвязать"},
    {"Use controller buttons",
     "Использовать кнопки контроллера"},
    {"Turn Turbo off",
     "Выключить Turbo"},
    {"Turbo is on: the view stays light while it moves, whatever this says.",
     "Turbo включен: вид остается облегченным при перемещении независимо от этого значения."},
    {"See-through %.0f%%",
     "Прозрачность %.0f%%"},
    {"See-through",
     "Прозрачность"},
    {"How much X-Ray lets through, 0 (solid) to 100 (a faint ghost); 70 is the usual X-Ray look. Only changes the view, never the Part or an export, and sculpting works on the visible front surface as always. Saved with the project; Ctrl+click to type.",
     "Степень прозрачности X-Ray: от 0 (сплошной) до 100 (слабый силуэт); 70 - обычный вид X-Ray. Меняет только вид, но не Часть и не экспорт, а лепка работает на видимой передней поверхности, как обычно. Сохраняется с проектом; Ctrl+клик для ввода."},
    {"About how many quads Quad Remesh makes (Ctrl+click to type a number). 100% sets it to the Part's current polygon count; 50% and 200% halve and double the Target, click after click.",
     "Примерное количество четырехугольников, создаваемых Quad Remesh (Ctrl+клик для ввода числа). 100% задает текущее число полигонов Части; 50% и 200% уменьшают и увеличивают Target вдвое с каждым кликом."},
    {"Halve the target: each click halves Target Quads (the first click starts from the Part's current polygon count).",
     "Уменьшить цель вдвое: каждый клик уменьшает Target Quads вдвое (первый клик начинается с текущего числа полигонов Части)."},
    {"Double the target: each click doubles Target Quads (the first click starts from the Part's current polygon count).",
     "Увеличить цель вдвое: каждый клик удваивает Target Quads (первый клик начинается с текущего числа полигонов Части)."},
    {"Save my layout",
     "Сохранить мою раскладку"},
    {"Reset layout and shortcuts",
     "Сбросить раскладку и горячие клавиши"},
    {"Reset panels and shelves",
     "Сбросить панели и полки"},
    {"Restore my saved layout",
     "Восстановить мою сохраненную раскладку"},
    {"Undo last reset",
     "Отменить последний сброс"},
    {"Import layout file...",
     "Импортировать файл раскладки..."},
    {"Export layout file...",
     "Экспортировать файл раскладки..."},
    {"My layout",
     "Моя раскладка"},
    {"Share",
     "Поделиться"},
    {"Start over",
     "Начать заново"},
    {"Nothing saved yet",
     "Пока ничего не сохранено"},
    {"Saved ",
     "Сохранено "},
    {"Last backup",
     "Последняя резервная копия"},
    {"Replace my layout",
     "Заменить мою раскладку"},
    {"Keep the current layout (shelves, trays, open palettes) as your saved layout, the one Restore my saved layout returns to. The layout, preferences and shortcuts also save themselves.",
     "Сохранить текущую раскладку (полки, панели, открытые палитры) как сохраненную раскладку, к которой возвращает «Восстановить мою сохраненную раскладку». Раскладка, настройки и горячие клавиши также сохраняются автоматически."},
    {"Go back to the built-in layout, shortcuts and radial menus. Your current ones are kept as a backup (Undo last reset); your saved layout stays, and Restore my saved layout still returns to it.",
     "Возврат к встроенной раскладке, горячим клавишам и радиальным меню. Текущие сохраняются в резервной копии («Отменить последний сброс»); сохраненная раскладка останется, и «Восстановить мою сохраненную раскладку» по-прежнему вернет к ней."},
    {"Back to the built-in shelves, trays and panels, with every panel in the main window. Shortcuts and preferences stay. Your current layout is kept as a backup (Undo last reset). Always works, whatever state the layout is in (a layout that can't be used: start with --reset-layout).",
     "Возврат к встроенным полкам и панелям, когда каждая панель находится в главном окне. Горячие клавиши и настройки остаются. Текущая раскладка сохраняется в резервной копии («Отменить последний сброс»). Работает всегда, в каком бы состоянии ни была раскладка (если раскладку невозможно использовать: запустите с --reset-layout)."},
    {"Go back to the layout the last Save my layout kept (the layout in use saves itself, so this is the way back to it). The layout you have now is kept as a backup (Undo last reset).",
     "Возврат к раскладке, сохраненной последней командой «Сохранить мою раскладку» (используемая раскладка сохраняется автоматически, так что это способ вернуться к ней). Текущая раскладка сохраняется в резервной копии («Отменить последний сброс»)."},
    {"Put back the layout, shortcuts, radial menus and panel windows you had before the last reset (or restore). Kept across a restart.",
     "Восстановить раскладку, горячие клавиши, радиальные меню и окна панелей, которые были до последнего сброса (или восстановления). Сохраняется после перезапуска."},
    {"Load a layout and shortcuts file someone shared (or you saved with Export layout file).",
     "Загрузить файл раскладки и горячих клавиш, которым с вами поделились (или который вы сохранили через «Экспортировать файл раскладки»)."},
    {"Put every panel that is in a window of its own back in the main window, and forget where those windows were. Undo last reset brings the windows back.",
     "Вернуть каждую панель из отдельного окна в главное окно и забыть положение этих окон. «Отменить последний сброс» вернет окна обратно."},
    {"Each of these asks once and keeps your current layout as a backup first. Preferences, shortcuts and the layout save themselves.",
     "Каждое из этих действий запрашивает подтверждение один раз и сначала сохраняет текущую раскладку в резервную копию. Настройки, горячие клавиши и раскладка сохраняются автоматически."},
    {"This replaces your current layout. Your current one is kept as a backup.",
     "Это заменит текущую раскладку. Текущая сохранится в резервной копии."},
    {"Shortcuts and radial menus go back to the built-in ones too.",
     "Горячие клавиши и радиальные меню также вернутся к встроенным."},
    {"Undo last reset (Preferences > Saving & Layouts) puts it back, also after a restart.",
     "«Отменить последний сброс» (Настройки > Сохранение и раскладки) вернет ее, в том числе после перезапуска."},
    {"Replace your layout?",
     "Заменить вашу раскладку?"},
    // The launch appeal (Support.h launchAppealCopy, PanelLaunchAppeal.cpp).
    {"Help keep SculptForge going",
     "Помогите развитию SculptForge"},
    {"A small independent team builds it in the open. Members keep it going.",
     "Небольшая независимая команда разрабатывает его открыто. Участники поддерживают его развитие."},
    {"Free for everyone, funded by the people who use it.",
     "Бесплатно для всех, финансируется пользователями."},
    {"Every release is free. Members make the next one possible.",
     "Каждый релиз бесплатен. Участники делают возможным следующий."},
    {"Early builds",
     "Ранние сборки"},
    {"Monthly feature vote",
     "Ежемесячное голосование за функции"},
    {"Requests built first",
     "Приоритетная реализация запросов"},
    {"$5 a month or $48 a year",
     "$5 в месяц или $48 в год"},
    {"Visit the shop",
     "Посетить магазин"},
    {"Copy share link",
     "Скопировать ссылку"},
    {"Link copied",
     "Ссылка скопирована"},
    {"Share on X",
     "Поделиться в X"},
    {"Share on Bluesky",
     "Поделиться в Bluesky"},
    {"Can't pay right now? Sharing helps too.",
     "Не можете заплатить сейчас? Поделиться ссылкой тоже поможет."},
    {"Closes this. It opens again the next time you start SculptForge.",
     "Закрывает это окно. Оно откроется снова при следующем запуске SculptForge."},
    {"A membership panel opens each time you start SculptForge. Members never see it: if you have joined, use I'm already a member.",
     "Панель участников открывается при каждом запуске SculptForge. Участники никогда ее не видят: если вы уже присоединились, используйте Я уже участник."},
    // The offline member key (PanelSupportCard.cpp drawMemberKeyField)
    {"No GitHub? Paste your member key from the welcome mail:",
     "Нет GitHub? Вставьте ключ участника из приветственного письма:"},
    {"Use key",
     "Использовать ключ"},
    {"Thanks, %s!",
     "Спасибо, %s!"},
    {"Thanks, %s! Your member key is on this computer: no membership asks show.",
     "Спасибо, %s! Ваш ключ участника сохранён на этом компьютере: предложения участия не показываются."},
    {"That key didn't work. Paste the whole key from the welcome mail, or reply to that mail.",
     "Этот ключ не подошёл. Вставьте ключ полностью из приветственного письма или ответьте на это письмо."},
    {"That key is dated after today: check this computer's date.",
     "Дата этого ключа позже сегодняшней: проверьте дату на этом компьютере."},
    {"Face group brush: a stroke gives the triangles under the brush a face group (a new group each stroke, or the one you picked with Shift+click). Respects the mask, hidden parts and symmetry. Alt+drag takes the group you press on back to its neighbour.",
     "Кисть группы граней: штрих назначает треугольникам под кистью группу граней (новую группу с каждым штрихом или выбранную с помощью Shift+click). Учитывает маску, скрытые части и симметрию. Alt+drag возвращает группу, на которую нажимают, к соседней."},
    {"New group each stroke",
     "Новая группа с каждым штрихом"},
    {"On: every stroke of the Face group brush makes a new face group. Off: strokes paint with the picked group (Shift+click a group on the model, or press C over it).",
     "Вкл.: каждый штрих кисти группы граней создает новую группу граней. Выкл.: штрихи рисуют выбранной группой (Shift+click по группе на модели или нажмите C над ней)."},
    {"Paint with the face group under the cursor (with the Face group brush: Shift+click it, or press C over it).",
     "Рисовать группой граней под курсором (с помощью кисти группы граней: Shift+click по ней или нажмите C над ней)."},
    {"Painting with group %u",
     "Рисование группой %u"},
    {"Pick group",
     "Выбрать группу"},
    {"The Face group brush: a stroke on the model gives the triangles under the brush a face group (a new group each stroke, or the one you picked). Mask, hidden parts and symmetry are respected. Alt+drag takes the group you press on back to its neighbour; Shift+click, or C over the model, picks a group to paint with. Pick any brush to sculpt again.",
     "Кисть группы граней: штрих по модели назначает треугольникам под кистью группу граней (новую группу с каждым штрихом или выбранную). Маска, скрытые части и симметрия учитываются. Alt+drag возвращает группу, на которую нажимают, к соседней; Shift+click или C над моделью выбирает группу для рисования. Выберите любую кисть, чтобы снова лепить."},
    {"The next stroke makes a new group",
     "Следующий штрих создает новую группу"},
    {"Cyclops by fxrtst",
     "Циклоп от fxrtst"},
    // --- Sculpt > Brush > Auto-masking (PanelAutoMask.cpp) ---
    {"Auto-masking",
     "Автомаскирование"},
    {"Auto-masking: %s",
     "Автомаскирование: %s"},
    {"Back faces",
     "Задние грани"},
    {"Back faces curve",
     "Кривая задних граней"},
    {"Back faces strength",
     "Сила задних граней"},
    {"Cavity curve",
     "Кривая впадин"},
    {"Cavity invert",
     "Инверсия впадин"},
    {"Cavity strength",
     "Сила впадин"},
    {"Connected surface",
     "Связная поверхность"},
    {"Connected surface curve",
     "Кривая связной поверхности"},
    {"Connected surface strength",
     "Сила связной поверхности"},
    {"Face group",
     "Группа граней"},
    {"Face group curve",
     "Кривая группы граней"},
    {"Face group strength",
     "Сила группы граней"},
    {"How much this auto-mask holds back (100: all of it).",
     "Насколько сильно сдерживает эта автомаска (100: полностью)."},
    {"Limit angle %.0f",
     "Предельный угол %.0f"},
    {"Ridges and peaks instead of cavities.",
     "Гребни и пики вместо впадин."},
    {"Surface turned this far from the view (degrees) is left alone; up to half of it, full strength.",
     "Поверхность, отклоненная от обзора на такой угол (в градусах), не затрагивается; в пределах половины угла: полная сила."},
    {"The shape of this auto-mask's fade: above 1 only what it fully lets through moves much, below 1 what it partly lets through moves more.",
     "Форма затухания этой автомаски: выше 1 заметно смещается только то, что проходит полностью; ниже 1 сильнее смещается то, что проходит частично."},
    {"This brush fades out on surface that turns away from you: full strength where it faces you, none from the Limit angle on. A softer way to keep the sides of a form as they are.",
     "Кисть затухает на поверхностях, отвернутых от обзора: полная сила там, где поверхность обращена к вам, и нулевая начиная с предельного угла. Более мягкий способ сохранить форму по бокам."},
    {"This brush leaves surface that faces away from you alone: the far side of a thin part, the inside of a shell. Unlike Front faces only (every brush), it is this brush's own and Strength sets how much it holds back.",
     "Кисть не затрагивает поверхности, отвернутые от обзора: обратную сторону тонкой детали, внутреннюю часть оболочки. В отличие от настройки Только лицевые грани (для всех кистей), это собственный параметр кисти, а Сила определяет степень сдерживания."},
    {"This brush moves only the face group where the stroke begins: one panel of a garment, one plate, even when the stroke runs over its border. The border's vertices move part way; Curve above 1 holds them still.",
     "Кисть перемещает только ту группу граней, где начинается мазок: панель одежды, пластину, даже если мазок пересекает границу. Вершины границы смещаются частично; Кривая выше 1 фиксирует их на месте."},
    {"This brush moves only the surface joined to the point under the cursor within the brush: the next finger, the other lip or a separate piece inside the brush stay put.",
     "Кисть перемещает только поверхность, соединенную с точкой под курсором в пределах кисти: соседний палец, вторая губа или отдельная деталь внутри кисти остаются неподвижными."},
    {"This brush works only into cavities: creases, folds and pits. Invert works only on ridges and peaks (wear on edges). Curve above 1 keeps it to the deepest; below 1 lets shallower dips take more.",
     "Кисть воздействует только на впадины: складки, заломы и углубления. Инверсия действует только на гребни и пики (износ краев). Кривая выше 1 ограничивает воздействие глубокими местами; ниже 1 позволяет сильнее деформировать неглубокие впадины."},
    {"View angle",
     "Угол обзора"},
    {"View angle curve",
     "Кривая угла обзора"},
    {"View angle limit",
     "Предел угла обзора"},
    {"View angle strength",
     "Сила угла обзора"},
    // Arrays (Tool > Parts > Array, core/PartArray.h)
    {"Showing %d of %d items: the copies' triangle limit. Lower the count to Apply.",
     "Показано %d из %d: предел треугольников для копий. Уменьшите число, чтобы применить."},
    {"%d of %d copies are drawn as glass; the rest show solid. Lower the count to see them all as glass.",
     "%d из %d копий нарисованы как стекло, остальные показаны сплошными. Уменьшите число, чтобы все были стеклянными."},
    {"A point the axis goes through: X, Y, Z in scene units.",
     "Точка, через которую проходит ось: X, Y, Z в единицах сцены."},
    {"Array",
     "Массив"},
    {"Centre",
     "Центр"},
    {"Copies of the active Part placed by a rule: a ring (Radial), a row (Linear), a Grid or a Spiral. They are drawn from the Part's own mesh, so sculpting it changes every copy and they cost almost no memory. Apply makes them linked Parts; Merge makes one mesh of them all. Each change is one undo step.",
     "Копии активной Части, расположенные по правилу: кольцо (Radial), ряд (Linear), Grid или Spiral. Они берутся из собственной сетки Части, поэтому ее скульптурирование изменяет каждую копию, и они почти не занимают память. Применить превращает их в связанные Части; Объединить объединяет все в одну сетку. Каждое изменение: один шаг отмены."},
    {"From one item to the next along X, Y and Z, in scene units.",
     "От одного элемента к следующему вдоль X, Y и Z, в единицах сцены."},
    {"From one item to the next: X, Y, Z in scene units.",
     "От одного элемента к следующему: X, Y, Z в единицах сцены."},
    {"Grid",
     "Сетка"},
    {"How far the last item is from the first along the axis.",
     "Расстояние от первого элемента до последнего вдоль оси."},
    {"How many items, the Part itself included (Ctrl+click to type up to 1024).",
     "Сколько элементов, включая саму Часть (Ctrl+клик для ввода до 1024)."},
    {"Items along X, Y and Z (up to 1024 in all).",
     "Элементы вдоль X, Y и Z (всего до 1024)."},
    {"Linear",
     "Линейный"},
    {"Make the copies Parts: linked to this one (one shared mesh), each where it is shown",
     "Превратить копии в Части: связанные с этой (одна общая сетка), каждая там, где показана"},
    {"Merge every copy into this Part's mesh (real geometry: one mesh)",
     "Объединить каждую копию в сетку этой Части (реальная геометрия: одна сетка)"},
    {"Moves the ring's centre away from the Part, so the ring gets wider.",
     "Отодвигает центр кольца от Части, делая кольцо шире."},
    {"Moves the spiral's centre away from the Part, so it gets wider.",
     "Отодвигает центр спирали от Части, делая ее шире."},
    {"Offset",
     "Смещение"},
    {"Origin",
     "Исходная точка"},
    {"Put the centre back at the scene origin",
     "Вернуть центр в начало координат сцены"},
    {"Radial",
     "Радиальный"},
    {"Radius",
     "Радиус"},
    {"Radius %.3f",
     "Радиус %.3f"},
    {"Span",
     "Охват"},
    {"Span %.0f\xc2\xb0",
     "Охват %.0f°"},
    {"Spiral",
     "Спираль"},
    {"Take the array away (undo brings it back)",
     "Удалить массив (отмена вернет его)"},
    {"The angle the copies spread over: 360 makes a closed ring; less puts the last copy at the end of it.",
     "Угол распределения копий: 360 создает замкнутое кольцо; меньшее значение помещает последнюю копию в его конец."},
    {"The axis the copies turn about (through Centre)",
     "Ось, вокруг которой вращаются копии (через Центр)"},
    {"This Part shares its mesh with linked Parts: Make Unique first, or Apply",
     "Эта Часть делит свою сетку со связанными Частями: сначала выберите «Сделать отдельным» или «Применить»"},
    {"Turns",
     "Обороты"},
    {"Turns %.2f",
     "Обороты %.2f"},
    {"Whole turns from the first item to the last.",
     "Полные обороты от первого элемента до последнего."},
    {"Curve from Edges",
     "Кривая из ребер"},
    {"Make a Curve Part along the selected edges (an edge loop stays a closed loop): its points are the vertices. Resample, Fit and Tube from curve in Tool > Tube work on it. Separate lines of edges make one curve each.",
     "Создает деталь-кривую вдоль выбранных ребер (петля ребер остается замкнутой): ее точками становятся вершины. Команды Resample, Подогнать и Tube from curve в меню Tool > Tube применимы к ней. Раздельные линии ребер образуют по одной кривой."},
    {"Fit Smooth",
     "Сгладить с подгонкой"},
    {"A smooth curve with as few points as it needs: keeps the fewest points that stay within half a radius of the line now. A polyline of many points (from edges, or clicked point by point) becomes a smooth curve that is easy to edit. Undo brings the points back.",
     "Сглаженная кривая с минимально необходимым числом точек: сохраняет наименьшее количество точек в пределах половины радиуса текущей линии. Полилиния из множества точек (из ребер или созданная по точкам) превращается в гладкую кривую, удобную для редактирования. Отмена возвращает исходные точки."},
    {"Show or hide the micro detail: off draws the surface under it, faster on a big level. Strokes on a micro level wait while it is hidden; the level itself is kept.",
     "Показать или скрыть микродетали. Выключено: рисуется поверхность под ними, быстрее на большом уровне. Пока микроуровень скрыт, мазки по нему ждут; сам уровень сохраняется."},
    {"Glass",
     "Стекло"},
    {"How much glass gives the full tint, in quarter-sizes of the Part: thicker parts are tinted deeper, thin ones stay clear.",
     "Толщина стекла для полного оттенка в четвертях размера Части: более толстые части окрашены глубже, тонкие остаются прозрачными."},
    {"How see-through the Part is: 1 is clear, less lets its own surface show through.",
     "Насколько прозрачна Часть: 1 - прозрачно, меньшее значение проявляет собственную поверхность."},
    {"Glass Refraction",
     "Преломление стекла"},
    {"Glass recipe",
     "Рецепт стекла"},
    {"Glass, water and diamond Parts (Material > This Part) show the scene behind them bent by their index and blurred when frosted: one copy of the frame per frame while a glass Part is on screen. Off, they are seen straight through, as a pane, and cost less on slow GPUs. Scenes without glass are unaffected either way.",
     "Стеклянные, водные и алмазные Части (Материал > Эта Часть) показывают сцену позади себя преломленной согласно своему индексу и размытой при матировании: одна копия кадра на кадр, пока стеклянная Часть находится на экране. В выключенном состоянии они видны насквозь, как простое стекло, и требуют меньше ресурсов на медленных GPU. Сцены без стекла не затрагиваются в обоих случаях."},
    {"How frosted the glass is: 0 shows the scene behind sharp, higher blurs it and softens the reflections (Frosted Glass is 0.4).",
     "Степень матовости стекла: 0 показывает сцену позади резкой, значения выше размывают ее и смягчают отражения (Frosted Glass: 0.4)."},
    {"Index",
     "Индекс"},
    {"Index %.2f",
     "Индекс %.2f"},
    {"The colour the glass takes on at full depth. White is clear.",
     "Цвет, который стекло приобретает на полной глубине. Белый - прозрачный."},
    {"The index of refraction: water 1.33, glass 1.5, diamond 2.42. A higher index mirrors the environment more strongly at the edges. The view does not bend what is behind the Part.",
     "Коэффициент преломления: вода 1.33, стекло 1.5, алмаз 2.42. Более высокий коэффициент сильнее отражает окружение по краям. Вид не преломляет то, что находится за Частью."},
    {"This graphics chip can't tint glass by its thickness: it is drawn clear.",
     "Этот видеочип не может окрашивать стекло по толщине: оно отображается прозрачным."},
    {"Lay a ready-made look on the Part: Clear Glass, Water, Diamond or Frosted Glass (a Material Recipe with a material; your own .sfmaterial files with one apply through Tool > Paint Layers or material_recipe). Undoable.",
     "Применить готовый вид к Части: Clear Glass, Water, Diamond или Frosted Glass (Material Recipe с материалом; ваши собственные файлы .sfmaterial применяются через Инструмент > Слои покраски или material_recipe). Отменяемо."},
    {"Lay a ready-made stack of Fill layers on the Part: Worn Metal, Painted Edges, Dirt and Dust, Rusted Iron, Wax, Oil Stain. They read the Part's Mesh Maps, so each model wears where it would. Clear Glass, Water, Diamond and Frosted Glass set the Part's own look instead (Material > This Part). Undoable.",
     "Применить готовый стек слоев заливки к Части: Worn Metal, Painted Edges, Dirt and Dust, Rusted Iron, Wax, Oil Stain. Они считывают Mesh Maps Части, благодаря чему каждая модель изнашивается там, где положено. Clear Glass, Water, Diamond и Frosted Glass вместо этого задают собственный вид Части (Материал > Эта Часть). Отменяемо."},
    {"Roughness",
     "Шероховатость"},
    {"The index of refraction: water 1.33, glass 1.5, diamond 2.42. A higher index bends the scene behind the Part more and mirrors the environment more strongly at the edges. Only what is on screen can show through bent.",
     "Показатель преломления: вода 1.33, стекло 1.5, алмаз 2.42. Более высокий показатель сильнее преломляет сцену позади Части и ярче отражает окружение по краям. Преломленным может отображаться только то, что видно на экране."},
    {"Tint",
     "Оттенок"},
    {"Transmission",
     "Пропускание"},
    {"Transmission %.2f",
     "Пропускание %.2f"},
    {"Stored Masks",
     "Сохранённые маски"},
    {"Up",
     "Вверх"},
    {"Down",
     "Вниз"},
    {"Wipe All",
     "Очистить всё"},
    {"No stored masks yet: Store saves the mask.",
     "Сохранённых масок пока нет: Сохранить записывает маску."},
    {"Delete the selected sets (undo brings them back).",
     "Удалить выбранные наборы (отмена вернёт их)."},
    {"Move the selected set one place up the list. Order is kept in the project.",
     "Переместить выбранный набор на одну позицию вверх по списку. Порядок сохраняется в проекте."},
    {"Move the selected set one place down the list. Order is kept in the project.",
     "Переместить выбранный набор на одну позицию вниз по списку. Порядок сохраняется в проекте."},
    {"Make a new set from the picked ones (Ctrl+click or Shift+click to pick several): the larger of their masks at every vertex, and the faces any of them shows. The picked sets stay.",
     "Создать новый набор из выбранных (Ctrl+click или Shift+click для выбора нескольких): наибольшее значение их масок в каждой вершине и грани, видимые хотя бы в одном из них. Выбранные наборы сохраняются."},
    {"Make the picked sets' masks hard-edged: values from one half up become fully masked, the rest unmasked. Their other channels stay.",
     "Сделать маски выбранных наборов с жёсткими краями: значения от половины и выше становятся полностью замаскированными, остальные без маски. Остальные их каналы сохраняются."},
    {"Mask name",
     "Имя маски"},
    {"Load mode",
     "Режим загрузки"},
    {"Name of the stored mask Store makes; storing again with the same name replaces it.",
     "Имя сохранённой маски, создаваемой командой Сохранить в набор; повторное сохранение с тем же именем заменяет её."},
    {"Store this Part's mask, soft edges included, as a named mask (one undo step). Stored masks restore at any subdivision level and are saved in the project.",
     "Сохранить в набор маску этой части, включая мягкие края, как именованную маску (один шаг отмены). Сохранённые маски восстанавливаются на любом уровне подразделения и сохраняются в проекте."},
    {"How Restore meets the current mask: Replace it, or Union (the larger of the two), Intersect or Subtract the stored one.",
     "Как Восстановить взаимодействует с текущей маской: Заменить её, либо применить Объединение (большее из двух), Пересечение или Вычитание сохранённой маски."},
    {"Put the selected stored mask back, carried to the current subdivision level. One undo step.",
     "Возвращает выбранную сохранённую маску с переносом на текущий уровень подразделения. Один шаг отмены."},
    {"Delete every stored mask (sets that also hold groups, paint, visibility, UVs or a shape stay). One undo step.",
     "Удаляет все сохранённые маски (наборы, которые также содержат группы, окраску, видимость, UV или форму, сохраняются). Один шаг отмены."},
    {"Delete every set of this Part. One undo step.",
     "Удаляет все наборы этой части. Один шаг отмены."},
    {"Store Morph Target",
     "Сохранить цель морфинга"},
    {"Switch",
     "Поменять"},
    {"Swap the surface with the stored Morph Target: the surface becomes the stored shape and the target becomes the shape it was, so the Morph brush brings the other one back. Switch again to go back. Whole Part, positions only, needs the same mesh. One undo step.",
     "Меняет поверхность и сохраненную цель морфинга местами: поверхность становится сохраненной формой, а цель становится прежней формой, так что кисть морфинга возвращает другую. Нажмите еще раз, чтобы вернуть. Вся часть, только позиции, нужна та же сетка. Один шаг отмены."},
    {"Switch is off: the Morph Target doesn't fit this mesh (its topology changed).",
     "Обмен недоступен: цель морфинга не подходит к этой сетке (топология изменилась)."},
    {"Delete Morph Target",
     "Удалить цель морфинга"},
    {"Project Morph",
     "Проецировать морфинг"},
    {"Morph",
     "Морфинг"},
    {"Morph %.2f",
     "Морфинг %.2f"},
    {"No morph target yet: Store Morph Target saves the shape.",
     "Цели морфинга пока нет: «Сохранить цель морфинга» сохраняет форму."},
    {"Store this Part's shape as its morph target (storing again replaces it). One undo step; saved in the project.",
     "Сохранить форму этой Части как ее цель морфинга (повторное сохранение заменяет ее). Один шаг отмены; сохраняется в проекте."},
    {"Delete the stored shape (undo brings it back).",
     "Удалить сохраненную форму (отмена вернет ее)."},
    {"How much of the morph moves the surface along X (the Part's left to right). 0 keeps every X.",
     "Насколько морфинг смещает поверхность вдоль X (слева направо Части). 0 сохраняет все X."},
    {"How much of the morph moves the surface along Y (up and down). 0 keeps every Y.",
     "Насколько морфинг смещает поверхность вдоль Y (вверх и вниз). 0 сохраняет все Y."},
    {"How much of the morph moves the surface along Z (toward and away from you). 0 keeps every Z.",
     "Насколько морфинг смещает поверхность вдоль Z (к вам и от вас). 0 сохраняет все Z."},
    {"Blend the surface from where it is (0) to the stored shape (1), within the mask. Letting go is one undo step.",
     "Смешать поверхность от текущего положения (0) к сохраненной форме (1) в пределах маски. Отпускание - один шаг отмены."},
    {"Move the whole surface all of the way to the stored shape (within the mask and the Width, Height and Distance above). One undo step.",
     "Переместить всю поверхность полностью к сохраненной форме (в пределах маски и значений «Ширина», «Высота» и «Расстояние» выше). Один шаг отмены."},
    {"Move every vertex onto the nearest point of the stored shape's surface within Reach, so detail sculpted since follows it. One undo step.",
     "Переместить каждую вершину в ближайшую точку поверхности сохраненной формы в пределах параметра «Охват», чтобы вылепленные с тех пор детали следовали за ней. Один шаг отмены."},
    {"How far Project Morph searches, as a fraction of the Part's size.",
     "Насколько далеко ищет «Проецировать морфинг», как доля размера Части."},
    {"Fly",
     "Лететь"},
    {"Fly through the scene: W A S D move, Q and E go down and up, the mouse looks around, the wheel sets the speed and Shift is faster. Press it again, Esc or click to land: orbiting then turns about the middle of the view. Hold the key instead of tapping it to fly only while it is down. Needs the perspective view (Orthographic off); the keys are free outside a flight.",
     "Лететь через сцену: W A S D - перемещение, Q и E - вниз и вверх, мышь осматривается, колесо задает скорость, а Shift ускоряет. Нажмите еще раз, Esc или щелкните для посадки: вращение затем происходит вокруг центра вида. Удерживайте клавишу вместо нажатия, чтобы лететь только пока она зажата. Требуется перспективный вид (Ортографический выкл.); вне полета клавиши свободны."},
    {"Fly needs the perspective view: turn Orthographic off first",
     "Для полета требуется перспективный вид: сначала отключите Ортографический"},
    {"Fly off: orbiting turns about the middle of the view",
     "Полет выключен: вращение происходит вокруг центра вида"},
    {"Fly speed %.2f view lengths a second",
     "Скорость полета %.2f длин обзора в секунду"},
    {"Flying: W A S D move, Q / E down and up. Esc lands",
     "Полет: W A S D - перемещение, Q / E - вниз и вверх. Esc - посадка"},
    {"Fold guides",
     "Направляющие складок"},
    {"Draw curves on the cloth: the Cloth brush and Drape fold along them.",
     "Рисуйте кривые на ткани: Кисть Cloth и Драпировка создают складки вдоль них."},
    {"Fold strength %.0f",
     "Сила складок %.0f"},
    {"Fold strength",
     "Сила складок"},
    {"Fold width %.0f%%",
     "Ширина складок %.0f%%"},
    {"Fold width",
     "Ширина складок"},
    {"How strongly the cloth folds along the curves: 0 ignores them, 100 pre-creases the fabric there so the folds run along each curve. Stiff fabric (Leather) needs more.",
     "Насколько сильно ткань складывается вдоль кривых: 0 игнорирует их, 100 заранее заминает ткань в этих местах, чтобы складки шли вдоль каждой кривой. Жесткой ткани (Кожа) требуется больше."},
    {"How far from a curve the pull reaches, as a share of the Part's size. A narrow band makes one crisp fold; a wide one a bundle of folds.",
     "На какое расстояние от кривой распространяется натяжение, как доля размера Части. Узкая полоса дает одну четкую складку; широкая - пучок складок."},
    {"Folds run along the curve. Mask the cloth to hold it in place: masked areas never fold.",
     "Складки идут вдоль кривой. Замаскируйте ткань, чтобы зафиксировать ее на месте: замаскированные области никогда не складываются."},
    {"The Fold Guides brush: drag on a cloth Part to draw a curve the Cloth brush and Drape pull folds along. A curve that ends where it started becomes a loop. Symmetry mirrors it; Alt+click a curve to delete it. Pick any brush to sculpt again.",
     "Кисть Направляющие складок: проведите по Части из ткани, чтобы нарисовать кривую, вдоль которой Кисть Cloth и Драпировка будут собирать складки. Кривая, заканчивающаяся в начальной точке, становится петлей. Симметрия отражает ее; Alt+click по кривой удаляет ее. Выберите любую кисть, чтобы продолжить скульпт."},
    {"Delete the last Fold guide curve drawn (with its mirror copies).",
     "Удалить последнюю нарисованную кривую направляющей складок (вместе с зеркальными копиями)."},
    {"Delete every Fold guide curve of this Part.",
     "Удалить все кривые направляющих складок этой Части."},
    {"Choose OBJ...",
     "Выбрать OBJ..."},
    {"Use active Part",
     "Использовать активную Часть"},
    {"View Figure: a skull, made in SculptForge.",
     "View Figure: череп, созданный в SculptForge."},
    {"View Figure: an anvil, made in SculptForge.",
     "View Figure: наковальня, созданная в SculptForge."},
    {"View Figure: pick an .obj file to show in the corner (decimated to a few thousand triangles).",
     "View Figure: выбрать файл .obj для показа в углу (упрощён до нескольких тысяч треугольников)."},
    {"View Figure: show a small copy of the active Part in the corner (decimated, the Part itself is not touched).",
     "View Figure: показать уменьшенную копию активной Части в углу (упрощена, сама Часть не изменяется)."},
    {"View Figure: the shaded head (the default).",
     "View Figure: голова с затенением (по умолчанию)."},
    {"View Figure: your own model, the one you last picked with Use active Part or Choose OBJ (the active Part when you have not picked one yet).",
     "View Figure: ваша собственная модель, выбранная последней через «Использовать активную Часть» или «Выбрать OBJ» (активная Часть, если модель ещё не выбрана)."},
    {"Screencast keys",
     "Клавиши на экране"},
    {"Left click",
     "Левый клик"},
    {"Middle click",
     "Средний клик"},
    {"Right click",
     "Правый клик"},
    {"Mouse button",
     "Кнопка мыши"},
    {"Pen tip",
     "Кончик пера"},
    {"Pen button",
     "Кнопка пера"},
    {"Scroll up",
     "Прокрутка вверх"},
    {"Scroll down",
     "Прокрутка вниз"},
    {"For talks and tutorials: show the keys, mouse buttons and pen buttons you press in a small stack at the bottom right of the canvas, each fading a moment after you let go. Off by default. Nothing you type into a text field is ever shown.",
     "Для выступлений и уроков: показывает нажатые клавиши, кнопки мыши и кнопки пера в небольшой стопке в правом нижнем углу холста, каждая из которых плавно исчезает вскоре после отпускания. По умолчанию выключено. То, что вы вводите в текстовое поле, никогда не отображается."},
    {"Watch USD file...",
     "Отслеживать файл USD..."},
    {"Stop watching USD file",
     "Остановить отслеживание файла USD"},
    {"USD file changed",
     "Файл USD изменён"},
    {"Reload from file",
     "Перезагрузить из файла"},
    {"Keep mine",
     "Оставить мои"},
    {"The file was saved again, and these Parts were also changed here:",
     "Файл был снова сохранён, а эти Части также были изменены здесь:"},
    {"Reload from file replaces them with the file's version (Undo brings your changes back). Keep mine leaves them as they are.",
     "«Перезагрузить из файла» заменит их версией из файла (Отмена вернёт ваши изменения). «Оставить мои» оставит их без изменений."},
    {"Open a USD file as Parts and reload them each time the file is saved again (a scene another program keeps saving, a script's output). A Part you changed here asks first. Local files only.",
     "Открыть файл USD как Части и перезагружать их при каждом повторном сохранении файла (сцена, которую сохраняет другая программа, или вывод скрипта). Для Части, изменённой здесь, сначала появится запрос. Только локальные файлы."},
    {"Leave the watched USD file's Parts as they are: they no longer reload when it is saved.",
     "Оставить Части отслеживаемого файла USD как есть: они больше не будут перезагружаться при его сохранении."},
    {"Another seed gives another pattern with the same settings.",
     "Другое зерно даёт другой узор при тех же настройках."},
    {"Bumps",
     "Бугорки"},
    {"Cells",
     "Ячейки"},
    {"Could not save the preset",
     "Не удалось сохранить пресет"},
    {"Fine Pores",
     "Мелкие поры"},
    {"Hammered",
     "Чеканка"},
    {"How many noise features fit across the Part: higher is finer.",
     "Сколько деталей шума умещается на Части: чем выше, тем мельче."},
    {"Layers of finer noise on top (each twice as fine and half as strong).",
     "Слои более мелкого шума поверх (каждый вдвое мельче и вдвое слабее)."},
    {"Make Noise",
     "Создать шум"},
    {"Mask Magnify",
     "Усиление маской"},
    {"Mask by noise",
     "Маскировать шумом"},
    {"Masks the Part by the noise (the curve's height: high is masked), adding to the mask it has.",
     "Маскирует Часть по шуму (высота кривой: выше - замаскировано), добавляя к текущей маске."},
    {"No preview on a Part this dense: Apply, then undo to compare",
     "Нет предпросмотра для столь плотной Части: Применить, затем отменить для сравнения"},
    {"Noise",
     "Шум"},
    {"Noise curve",
     "Кривая шума"},
    {"Noise type",
     "Тип шума"},
    {"Opens the Noise window: procedural noise or an alpha over the whole Part, with a curve, a live preview, Mask and Unmask by noise and presets, then Apply.",
     "Открывает окно Шум: процедурный шум или alpha на всю Часть, с кривой, живым предпросмотром, Маскировать и Снять маску шумом и пресетами, затем Применить."},
    {"Pebbles",
     "Галька"},
    {"Preset name",
     "Имя пресета"},
    {"Presets",
     "Пресеты"},
    {"Removes mask where the noise is high.",
     "Снимает маску там, где шум высок."},
    {"Ridges",
     "Гребни"},
    {"Rough Stone",
     "Грубый камень"},
    {"Save preset",
     "Сохранить пресет"},
    {"Saved preset",
     "Пресет сохранён"},
    {"Saves these settings as a preset in the Library's Noise folder, listed under Presets from then on.",
     "Сохраняет эти настройки как пресет в папке Шум Библиотеки, после чего он появится в разделе Пресеты."},
    {"Sets the curve back to a straight line (the noise as it is).",
     "Возвращает кривую в прямую линию (шум как есть)."},
    {"Shapes the noise: its value (left to right) becomes the height (bottom to top), and the middle is no change. Flatten the top for plateaus, the bottom for pits only. Drag a point; double-click to add one (up to 5); right-click a point to remove it.",
     "Формирует шум: его значение (слева направо) становится высотой (снизу вверх), середина - без изменений. Выровняйте верх для плато, низ - только для ямок. Перетащите точку; двойной клик добавит точку (до 5); правый клик по точке удалит её."},
    {"Shows the noise on the Part while you set it. Nothing changes until Apply: the preview is not in the undo history and is never saved or exported.",
     "Показывает шум на Части во время настройки. Ничего не меняется до нажатия Применить: предпросмотр не попадает в историю отмены и никогда не сохраняется и не экспортируется."},
    {"Starting points (Fine Pores, Wrinkles, Rough Stone, Pebbles, Hammered), then the presets you saved, kept in the Library's Noise folder.",
     "Базовые варианты (Мелкие поры, Морщины, Грубый камень, Галька, Чеканка), затем сохранённые вами пресеты из папки Шум Библиотеки."},
    {"Straight curve",
     "Прямая кривая"},
    {"Symmetric",
     "Симметрично"},
    {"The alpha tiled over the surface: a built-in pattern, or the brush's alpha (load an image as the brush's alpha to use your own).",
     "Текстура alpha, замощённая по поверхности: встроенный узор или alpha кисти (загрузите изображение как alpha кисти, чтобы использовать своё)."},
    {"The brush's alpha",
     "Alpha кисти"},
    {"The largest offset, in percent of the Part's size. Below 0 the noise goes the other way (bumps become dents).",
     "Максимальное смещение в процентах от размера Части. Ниже 0 шум инвертируется (бугорки становятся вмятинами)."},
    {"The name to save these settings under.",
     "Имя для сохранения этих настроек."},
    {"The same noise on both sides of X = 0, for a symmetric model.",
     "Одинаковый шум по обе стороны от X = 0 для симметричной модели."},
    {"Unmask by noise",
     "Снять маску шумом"},
    {"What the mask does: 0 keeps masked areas as they are (as brushes do), 1 ignores the mask, above 1 makes the noise that many times stronger where it is masked.",
     "Действие маски: 0 оставляет замаскированные области без изменений (как кисти), 1 игнорирует маску, выше 1 усиливает шум во столько же раз на замаскированных участках."},
    {"Wrinkles",
     "Морщины"},
    {"Adds the noise to the active Part (its micro level when it has one) as one undo step. Preview goes off: turn it on again to add more on top.",
     "Добавляет шум на активную Часть (на её микроуровень, если он есть) как один шаг отмены. Предпросмотр отключается: включите его снова, чтобы добавить ещё поверх."},
    {"X ring is edge-on: use Rotate (R) or turn the view", "Кольцо X видно ребром: используйте Вращение (R) или поверните вид"},
    {"Y ring is edge-on: use Rotate (R) or turn the view", "Кольцо Y видно ребром: используйте Вращение (R) или поверните вид"},
    {"Z ring is edge-on: use Rotate (R) or turn the view", "Кольцо Z видно ребром: используйте Вращение (R) или поверните вид"},
    // --- PanelMax.cpp, Config.cpp: the 3ds Max bridge (tools/i18n/coverage.py) ---
    {"Send to 3ds Max",
     "Отправить в 3ds Max"},
    {"Get from 3ds Max",
     "Получить из 3ds Max"},
    {"Turn the 3ds Max bridge off",
     "Отключить мост 3ds Max"},
    {"Needs the SculptForge script in 3ds Max\n(Help > User Guide > Working with 3ds Max).",
     "Требуется скрипт SculptForge в 3ds Max\n(Справка > Руководство пользователя > Работа с 3ds Max)."},
    {"Send the visible Parts to 3ds Max (OBJ with quads and UVs) through the exchange folder you chose; Get from SculptForge in 3ds Max's SculptForge menu loads them, replacing the objects they came from by name.",
     "Отправляет видимые Части в 3ds Max (OBJ с квадами и UVs) через выбранную папку обмена; команда «Получить из SculptForge» в меню SculptForge в 3ds Max загружает их, заменяя исходные объекты по имени."},
    {"Load what 3ds Max last sent with the script's Send to SculptForge. Each object replaces the Part with its name (undoable) or becomes a new one.",
     "Загружает то, что 3ds Max отправил в последний раз командой скрипта «Отправить в SculptForge». Каждый объект заменяет Часть с тем же именем (можно отменить) или становится новой."},
    {"Choose the folder SculptForge and 3ds Max exchange meshes through (pick the same one in 3ds Max's SculptForge script). SculptForge reads and writes only there: when you send or get, and when 3ds Max sends while Get automatically is on.",
     "Выберите папку, через которую SculptForge и 3ds Max обмениваются мешами (укажите ту же папку в скрипте SculptForge для 3ds Max). SculptForge читает и записывает только в ней: при отправке или получении, а также когда 3ds Max отправляет данные при включённом параметре «Получать автоматически»."},
    {"Load what 3ds Max sends as soon as it arrives: SculptForge checks the exchange folder's manifest every 250 ms (its modification time and size only). On once you choose the folder; off: use Get from 3ds Max.",
     "Загружает данные из 3ds Max сразу после поступления: SculptForge проверяет манифест папки обмена каждые 250 ms (только время изменения и размер). Включается после выбора папки; если отключено, используйте «Получить из 3ds Max»."},
    {"Symmetry is on: operations and Gizmo moves of the selection also act on its mirror image (drawn dimmer). An operation that doesn't mirror yet says so and applies to the selection only, not its mirror image.",
     "Симметрия включена: операции и перемещения гизмо над выделением действуют и на его зеркальный образ (он нарисован бледнее). Операция, которая пока не зеркалится, сообщает об этом и применяется только к выделению, а не к его зеркальному образу."},
    {"Radial symmetry doesn't follow a Gizmo move of the selection yet: turn Radial off to move it",
     "Радиальная симметрия пока не учитывает перемещение выделения гизмо: выключите Радиальную, чтобы переместить его"},
    {"Radial: operations mirror; Gizmo moves of the selection don't follow it yet.", "Радиальная: операции отражаются; перемещения гизмо над выделением пока её не учитывают."},
    {"Twist along %.0f\xc2\xb0",
     "Скручивание %.0f\xc2\xb0"},
    {"Size %.2f",
     "Размер %.2f"},
    {"Size at the end %.2f",
     "Размер в конце %.2f"},
    {"Stand on surface %.2f",
     "По поверхности %.2f"},
    {"Stop following",
     "Больше не следовать"},
    {"This Part follows the curve while you edit it.",
     "Эта Часть следует за кривой, пока вы её редактируете."},
    {"Repeat twist",
     "Скручивание при повторе"},
    {"Repeat size",
     "Размер при повторе"},
    {"Repeat size at the end",
     "Размер в конце при повторе"},
    {"Repeat follow thickness",
     "Учёт толщины при повторе"},
    {"Repeat stand on surface",
     "Выравнивание по поверхности при повторе"},
    {"How many degrees the copies have turned in all from the start to the end of the curve, however many there are (positive is clockwise looking along the curve). Turn is per copy; this is the total.",
     "На сколько градусов всего повернулись копии от начала до конца кривой, независимо от их числа (положительное значение: по часовой стрелке, если смотреть вдоль кривой). Поворот задаётся на каждую копию; это общий угол."},
    {"The size of the copies, 1 is the Part as it is.",
     "Размер копий, 1: Часть как есть."},
    {"The size at the end of the curve as a multiple of the size at its start: below 1 tapers the copies, above 1 grows them.",
     "Размер в конце кривой как множитель размера в её начале: значения меньше 1 сужают копии, больше 1: увеличивают их."},
    {"Sizes the copies with the curve's point radii too (relative to their average), so a thicker stretch of the curve gets bigger copies.",
     "Также изменяет размер копий с учётом радиусов точек кривой (относительно их среднего значения), поэтому на более толстом участке кривой копии будут крупнее."},
    {"Leans the thinnest side of each copy to the surface under it: 1 lies stitches flat and stands rivets up. Put the curve on the surface first (Snap points to surface).",
     "Наклоняет каждую копию самой тонкой стороной к поверхности под ней: при 1 стежки ложатся плашмя, а заклёпки встают вертикально. Сначала поместите кривую на поверхность (Привязка точек к поверхности)."},
    {"Front faces only is holding part of this surface still. Turn it off to pull it fully.",
     "Параметр «Только лицевые грани» удерживает часть этой поверхности на месте. Отключите его, чтобы вытянуть её полностью."},
    {"Videos need ffmpeg",
     "Для видео нужен ffmpeg"},
    {"ffmpeg is a free program that reads the frames out of a video. It is not installed on this computer. Run this command in a terminal, then press Check again (no restart needed):",
     "ffmpeg - бесплатная программа, которая извлекает кадры из видео. На этом компьютере она не установлена. Выполните эту команду в терминале и нажмите Проверить снова (перезапуск не нужен):"},
    {"Copy command",
     "Копировать команду"},
    {"Check again",
     "Проверить снова"},
    {"ffmpeg is still not found.",
     "ffmpeg по-прежнему не найден."},
    {"Use a folder of photos instead",
     "Использовать вместо этого папку с фотографиями"},
    {"Guide",
     "Руководство"},
    // --- Member small asks (12-05): Reset to default, Insert mask, mask shape Visible surface only, Export, tray Undo ---
    {"Mask the inserted piece",
     "Маскировать вставленную деталь"},
    {"The inserted piece is masked, so brushes leave it alone while you sculpt around it. Clear the mask (Tool > Masking) to sculpt it too.",
     "Вставленная деталь маскируется, поэтому кисти не трогают её, пока вы лепите вокруг. Очистите маску (Инструмент > Маскирование), чтобы лепить и её."},
    {"Show a preview",
     "Показывать предпросмотр"},
    {"A ghost of the piece follows the pointer over the model. It is only a drawing until you let go; Esc drops it.",
     "Призрак детали следует за указателем над моделью. Это лишь рисунок, пока вы не отпустите кнопку; Esc отменяет его."},
    {"Mask nothing",
     "Не маскировать"},
    {"Insert changes no mask.",
     "Вставка не меняет маски."},
    {"Mask the original",
     "Маскировать оригинал"},
    {"The model that was there is masked and the new piece is not, so you can sculpt it, split it or give it a face group at once. The model's own mask is replaced (Undo brings it back).",
     "Существующая модель маскируется, а новая деталь нет, поэтому её можно сразу лепить, разделить или назначить ей группу граней. Собственная маска модели заменяется (Отменить вернёт её)."},
    {"Pivot on the inserted piece",
     "Опорная точка на вставленной детали"},
    {"After Insert on the model the Gizmo's pivot sits at the centre of the new piece, so it moves and turns about the piece; Undo puts the pivot back. Off: the pivot stays where it was.",
     "После вставки на модель опорная точка гизмо помещается в центр новой детали, чтобы перемещение и вращение шли вокруг неё; Отменить возвращает опорную точку на место. Выкл.: опорная точка остаётся на месте."},
    {"Through the model",
     "Сквозь модель"},
    {"Lasso Mask, Rectangle Mask and Circle Mask skip the surface the model covers along the view, as the Mask Pen does: the far side and the inside of an opening stay as they are. Off, a shape goes through the whole model. Kept between sessions; the cursor says which.",
     "Lasso Mask, Rectangle Mask и Circle Mask пропускают поверхность, которую модель закрывает в виде, как Mask Pen: обратная сторона и внутренняя часть отверстия остаются без изменений. Выключено: фигура проходит через всю модель. Сохраняется между сеансами; курсор показывает состояние."},
    {"Save the model in a format you pick: OBJ, STL, GLB, USD, FBX and more (the same as File > Import / Export).",
     "Сохраняет модель в выбранном формате: OBJ, STL, GLB, USD, FBX и другие (как Файл > Импорт / Экспорт)."},
    {"%s left the tray",
     "%s убрана с панели"},
    {"As new Part", "Как новая Часть"},
    {"Faces across the bevel: 1 is a flat chamfer, more make it round.", "Грани поперёк фаски: 1: плоская фаска, больше - скруглённая."},
    {"How far the bevel cuts back from the panel's visible edge, as a fraction of the Part's size. 0 leaves it sharp; a low wall holds it to half its height.", "Насколько далеко фаска отступает от видимого края панели, в долях от размера Части. 0 оставляет край острым; низкая стенка ограничивает её половиной своей высоты."},
    {"How far the panel stands out of the surface, as a fraction of the Part's size. Negative sinks it in; 0 cuts the groove only.", "Насколько далеко панель выступает над поверхностью, в долях от размера Части. Отрицательное значение утапливает её внутрь; 0 прорезает только канавку."},
        {"Make a thick inset panel from a face group, the masked area or the strip along the mask's edge: cut along its border with a Gap, pushed out or in by Depth, the visible edge bevelled. One undo step; the face groups, paint and UVs stay.", "Создать толстую врезную панель из группы граней, замаскированной области или полосы вдоль края маски: прорезанную по границе с Зазором, выдвинутую или утопленную на Глубину, с фаской по видимому краю. Один шаг отмены; группы граней, раскраска и UV сохраняются."},
    {"Make panel", "Создать панель"},
    {"Make the panel as a closed solid of its own, a new Part, and leave the Part as it is.", "Создать панель как отдельное замкнутое тело, новую Часть, и оставить исходную Часть как есть."},
    {"Make the panel from the face group picked in Tool > Face groups.", "Создать панель из группы граней, выбранной в Инструмент > Группы граней."},
    {"Make the panel from the masked area (Ctrl+drag to mask).", "Создать панель из замаскированной области (Ctrl+перетаскивание для маскирования)."},
    {"Make the panel from the strip of faces the mask's edge runs through: a panel strip all round the masked area.", "Создать панель из полосы граней, через которую проходит край маски: панельная полоса вокруг всей замаскированной области."},
    {"Mask border", "Граница маски"},
    {"Panel strips", "Панельные полосы"},
    {"The face group the panel is made from: the one picked in Tool > Face groups (the group the last stroke made, or the one clicked).", "Группа граней, из которой создаётся панель: выбранная в Инструмент > Группы граней (группа, созданная последним мазком, или та, по которой щёлкнули)."},
    {"The groove cut between the panel and the surface round it, as a fraction of the Part's size (0.01 is 1%). 0 stands the panel on the region's own border.", "Канавка, прорезаемая между панелью и окружающей её поверхностью, в долях от размера Части (0.01: это 1%). 0 размещает панель по собственной границе области."},
    {"Evens out the panel's outline: a mask or face group on a triangle mesh has a staircase edge, and this turns it into a smooth line before the walls stand on it. Needs a Gap; 0 follows the faces exactly.", "Выравнивает контур панели: маска или группа граней на треугольной сетке имеет ступенчатый край, а это превращает его в плавную линию до того, как на ней будут построены стенки. Требуется Зазор; 0 точно повторяет грани."},
    {"%s isn't answering right now; your membership is remembered on this device for a week.",
     "%s сейчас не отвечает; ваша подписка сохраняется на этом устройстве в течение недели."},
    {"%s's billing isn't available on this device right now.",
     "Оплата через %s сейчас недоступна на этом устройстве."},
    {"A membership funds SculptForge's development: new tools, fixes and the apps on every device.",
     "Подписка финансирует разработку SculptForge: новые инструменты, исправления и приложения для всех устройств."},
    {"Already a member on this store account (another device, a reinstall)? This asks the store again.",
     "Уже есть подписка в этом аккаунте магазина (другое устройство, переустановка)? Это снова запросит данные у магазина."},
    {"Asking %s for the prices...",
     "Запрос цен у %s..."},
    {"Become a member, restore a membership on this device or manage it in the store.",
     "Станьте участником, восстановите подписку на этом устройстве или управляйте ею в магазине."},
    {"Billed by %s to your account. It renews until you cancel it in %s; cancelling keeps it on until the end of the period you paid for.",
     "Списывается через %s с вашего аккаунта. Продлевается, пока вы не отмените её в %s; после отмены она действует до конца оплаченного периода."},
    {"Cancelled: your membership stays on until the end of the period you paid for.",
     "Отменена: ваша подписка действует до конца оплаченного периода."},
    {"Free for the first %d days, then the price above.",
     "Бесплатно первые %d дн., затем по цене выше."},
    {"From %s, sculpting in this app needs a membership. Opening, viewing, saving and exporting your files stays free.",
     "С %s для скульптинга в этом приложении потребуется подписка. Открытие, просмотр, сохранение и экспорт ваших файлов останутся бесплатными."},
    {"Manage subscription",
     "Управление подпиской"},
    {"Members keep SculptForge growing (Help > Membership).",
     "Участники помогают SculptForge развиваться (Справка > Подписка)."},
    {"Monthly membership",
     "Ежемесячная подписка"},
    {"Opens your subscriptions in the store: cancel, change the plan or the payment card.",
     "Открывает ваши подписки в магазине: отмена, смена тарифа или платёжной карты."},
    {"Restore purchases",
     "Восстановить покупки"},
    {"Sculpting in this app needs a membership now. Opening, viewing, saving and exporting your files stays free.",
     "Для скульптинга в этом приложении теперь нужна подписка. Открытие, просмотр, сохранение и экспорт ваших файлов остаются бесплатными."},
    {"Sculpting needs a membership now: Help > Membership. Your files still open, show and export.",
     "Для скульптинга теперь нужна подписка: Справка > Подписка. Ваши файлы по-прежнему открываются, отображаются и экспортируются."},
    {"Thank you for becoming a member!",
     "Спасибо, что стали участником!"},
    {"Thank you for being a member! You keep SculptForge growing.",
     "Спасибо, что вы участник! Вы помогаете SculptForge развиваться."},
    {"Thank you for being a member: you keep SculptForge growing.",
     "Спасибо, что вы участник: вы помогаете SculptForge развиваться."},
    {"Yearly membership",
     "Годовая подписка"},
    {"Your payment is waiting to be completed in %s.",
     "Ваш платёж ожидает завершения в %s."},
    {"SculptForge is unlocked on this device. Thank you!",
     "SculptForge разблокирован на этом устройстве. Спасибо!"},
    {"Thank you! SculptForge is unlocked.",
     "Спасибо! SculptForge разблокирован."},
    {"Checking your purchases with %s...",
     "Проверка ваших покупок в %s..."},
    {"Free trial, days left: %d",
     "Бесплатный пробный период, осталось дней: %d"},
    {"One payment, no subscription. The app is yours to keep.",
     "Один платеж, без подписки. Приложение остается у вас навсегда."},
    {"Own it, %s",
     "Купить, %s"},
    {"Own the app or subscribe again to keep sculpting. Your files are still here: open, save and export them below.",
     "Купите приложение или снова оформите подписку, чтобы продолжить лепку. Ваши файлы на месте: открывайте, сохраняйте и экспортируйте их ниже."},
    {"Own the app to keep sculpting. Your files are still here: open, save and export them below.",
     "Купите приложение, чтобы продолжить лепку. Ваши файлы на месте: открывайте, сохраняйте и экспортируйте их ниже."},
    {"Sculpt on this device: try the whole app first, or own it with one payment.",
     "Лепите на этом устройстве: сначала попробуйте все приложение целиком или купите его одним платежом."},
    {"Sculpting is locked: see the screen in front for your choices. Your files still open, save and export.",
     "Лепка заблокирована: варианты указаны на экране перед вами. Ваши файлы по-прежнему можно открывать, сохранять и экспортировать."},
    {"The membership's first %d days are free. Then the plan you pick renews at the price on its button. Cancel any time in %s > Subscriptions before the free days end and you pay nothing.",
     "Первые %d дней членства бесплатны. Затем выбранный план продлевается по цене на кнопке. Отмените в любое время в %s > Подписки до окончания бесплатных дней, и вы ничего не заплатите."},
    {"The membership's first %d days are free. Then the plan you pick renews at the price on its button. Cancel any time in Settings > your name > Subscriptions, at least 24 hours before the free days end, and you pay nothing.",
     "Первые %d дней членства бесплатны. Затем выбранный план продлевается по цене на кнопке. Отмените в любое время в Настройки > ваше имя > Подписки, минимум за 24 часа до окончания бесплатных дней, и вы ничего не заплатите."},
    {"This device's date is earlier than it was. Set today's date to go on with your free trial.",
     "Дата на этом устройстве более ранняя, чем была раньше. Установите сегодняшнюю дату, чтобы продолжить бесплатный пробный период."},
    {"Try free for %d days",
     "Попробовать бесплатно %d дней"},
    {"Your free 7-day trial has started.",
     "Ваш 7-дневный бесплатный пробный период начался."},
    {"Your free trial",
     "Ваш бесплатный пробный период"},
    {"Your free trial has ended.",
     "Ваш бесплатный пробный период закончился."},
    {"%s can't be reached right now. Check the connection and that you are signed in there, then try again.",
     "Сейчас не удается подключиться к %s. Проверьте подключение и убедитесь, что вы там вошли в учетную запись, а затем повторите попытку."},
    {"Bought the app on this store account (another device, a reinstall)? This asks the store again.",
     "Покупали приложение с этой учетной записью магазина (на другом устройстве, после переустановки)? Это повторно запросит данные у магазина."},
    {"Free trial, days left: %d. To keep SculptForge after it, own it with one payment: Help > Purchase and restore.",
     "Бесплатный пробный период, осталось дней: %d. Чтобы сохранить SculptForge после него, купите приложение одним платежом: Справка > Покупка и восстановление."},
    {"Own the app or restore your purchase on this device.",
     "Купите приложение или восстановите покупку на этом устройстве."},
    {"Own the app, restore your purchase on this device or sign in with a member code.",
     "Купите приложение, восстановите покупку на этом устройстве или войдите с кодом участника."},
    {"Purchase and restore",
     "Покупка и восстановление"},
    {"The whole app for %d days, nothing to pay. After that, sculpting stops until you own it (%s, one time). Your files still open, save and export.",
     "Все приложение на %d дней, платить ничего не нужно. После этого лепка остановится, пока вы не купите его (%s, разово). Ваши файлы по-прежнему можно открывать, сохранять и экспортировать."},
    {"Go online once to keep SculptForge unlocked on this device.",
     "Подключитесь к интернету один раз, чтобы SculptForge остался разблокированным на этом устройстве."},
    {"Go online once to unlock SculptForge on this device again.",
     "Подключитесь к интернету один раз, чтобы снова разблокировать SculptForge на этом устройстве."},
    {"This member code was used on 6 new devices in the last 90 days, so a new one can't sign in now. Devices signed in already keep working. Need help? Reply to your welcome mail.",
     "За последние 90 дней этот код участника использовали на 6 новых устройствах, поэтому сейчас войти с ещё одного нельзя. Устройства, на которых вход уже выполнен, продолжают работать. Нужна помощь? Ответьте на приветственное письмо."},
    {"Your yearly membership includes this app, also after it ends, unless the payment is refunded or disputed. Go online at least once every 90 days.",
     "Ваша годовая подписка включает это приложение, в том числе после её окончания, если платёж не возвращён и не оспорен. Подключайтесь к интернету хотя бы раз в 90 дней."},
    {"The membership service can't tell yet whether your membership includes this app. The app asks again by itself when you're online. With a yearly membership, wait before you buy it.",
     "Сервис подписок пока не может сказать, включает ли ваша подписка это приложение. Приложение само спросит ещё раз, когда вы будете в сети. С годовой подпиской подождите с покупкой."},
    {"A yearly membership paid at its full price includes this app. With any other membership, try it free or own it with one payment.",
     "Годовая подписка, оплаченная по полной цене, включает это приложение. С любой другой подпиской попробуйте его бесплатно или купите одним платежом."},
    {"A yearly membership paid at its full price includes this app: sign in with the member code from your welcome mail.",
     "Годовая подписка, оплаченная по полной цене, включает это приложение: войдите с кодом участника из приветственного письма."},
    {"Your SculptForge",
     "Ваш SculptForge"},
    {"Your purchase, and Restore purchases for another device, are in Help > Purchase and restore.",
     "Ваша покупка и пункт Восстановить покупки для другого устройства находятся в Справка > Покупка и восстановление."},
    {"asking for your purchases again",
     "повторный запрос ваших покупок"},
    {"Asking %s for your purchases...",
     "Запрашиваем ваши покупки в %s..."},
    {"No purchases found. If you bought with another account, sign in to it in %s, then try again.",
     "Покупки не найдены. Если вы покупали с другого аккаунта, войдите в него в %s и попробуйте снова."},
    {"Restore didn't work: couldn't reach %s. Check the connection and that you are signed in, then try again.",
     "Восстановление не удалось: нет связи с %s. Проверьте подключение и убедитесь, что вы вошли в аккаунт, затем попробуйте снова."},
    {"the purchase window didn't open; try again in a moment",
     "окно покупки не открылось; попробуйте ещё раз чуть позже"},
    {"Monthly: %s a month",
     "Ежемесячно: %s в месяц"},
    {"Yearly: %s a year",
     "Ежегодно: %s в год"},
    {"%s can't be reached for the membership on this device right now. Check the connection, and that the %s app is installed, up to date and signed in, then try again.",
     "Сейчас на этом устройстве не удаётся связаться с %s по поводу подписки. Проверьте подключение и что приложение %s установлено, обновлено и в него выполнен вход, затем повторите попытку."},
    {"Couldn't reach %s. Check the connection, then try again.",
     "Не удалось связаться с %s. Проверьте подключение и повторите попытку."},
    {"%s isn't answering right now; your membership is remembered on this device for two weeks.",
     "%s сейчас не отвечает; ваша подписка сохраняется на этом устройстве в течение двух недель."},
    {"Billed by %s to your account. It renews until you cancel it in %s (Subscriptions); cancelling keeps it on until the end of the period you paid for.",
     "Оплата списывается через %s с вашего аккаунта. Подписка продлевается, пока вы не отмените ее в %s (Подписки); после отмены она остается активной до конца оплаченного периода."},
    {"Checking your membership with %s...",
     "Проверка вашей подписки в %s..."},
    {"Save your changes (Save As) before opening another file.",
     "Сохраните изменения (Сохранить как), прежде чем открывать другой файл."},
    {"SculptForge on this device is for members.",
     "SculptForge на этом устройстве доступен по подписке."},
    {"SculptForge on this device needs a membership: see the membership screen. Your files still open, save and export.",
     "Для работы SculptForge на этом устройстве нужна подписка: откройте экран подписки. Ваши файлы по-прежнему можно открывать, сохранять и экспортировать."},
    {"Start the free trial, then %s a month",
     "Начать бесплатный пробный период, затем %s в месяц"},
    {"Start the free trial, then %s a year",
     "Начать бесплатный пробный период, затем %s в год"},
    {"Subscribe again to keep sculpting. Your files are still here: open, save and export them below.",
     "Оформите подписку снова, чтобы продолжить скульптинг. Ваши файлы на месте: открывайте, сохраняйте и экспортируйте их ниже."},
    {"Try it free for %d days. After the trial the plan you pick renews at the price on its button. Cancel any time in %s > Subscriptions before the trial ends and you pay nothing.",
     "Попробуйте бесплатно в течение %d дн. После окончания пробного периода выбранный план продлевается по цене, указанной на его кнопке. Отмените в любое время в %s > Подписки до окончания пробного периода, и с вас ничего не спишут."},
    {"Your files",
     "Ваши файлы"},
    {"Your membership has ended.",
     "Срок действия вашей подписки истек."},
    {"Your payment is waiting to be completed in %s. SculptForge opens as soon as it goes through.",
     "Ваш платеж ожидает завершения в %s. SculptForge откроется сразу после его подтверждения."},
    // Forge Notes (PanelForgeNotes.cpp)
    {" (resolved)",
     " (решено)"},
    {"%zu unreadable items were skipped",
     "Пропущено нечитаемых элементов: %zu"},
    {"(no comment)",
     "(без комментария)"},
    {"(too big for most email)",
     "(слишком велико для большинства писем)"},
    {"Add an earlier version (a model, a project, or an earlier Forge Notes folder's model_preview.glb): the client drags a line across the model to compare it with this one.",
     "Добавьте предыдущую версию (модель, проект или model_preview.glb из прошлой папки Forge Notes): клиент перетаскивает линию по модели, чтобы сравнить ее с текущей."},
    {"Also writes model_full.glb: your full-resolution mesh, which anyone with the folder can download. Off: the client only gets the preview.",
     "Также записывает model_full.glb: вашу сетку в полном разрешении, которую может скачать любой, у кого есть папка. Выкл.: клиент получит только предпросмотр."},
    {"Artist or studio",
     "Художник или студия"},
    {"Before",
     "До"},
    {"Before / after",
     "До / после"},
    {"Change earlier version",
     "Изменить предыдущую версию"},
    {"Change logo",
     "Изменить логотип"},
    {"Choose folder and export",
     "Выбрать папку и экспортировать"},
    {"Close notes",
     "Закрыть заметки"},
    {"Export Forge Notes",
     "Экспорт Forge Notes"},
    {"Flies from note to note like a presentation: each saved view, then the pins outside them. Right and Left arrows step, Space pauses, Esc stops.",
     "Перемещается от заметки к заметке как презентация: сначала каждый сохраненный вид, затем метки вне их. Стрелки вправо и влево переключают, Пробел ставит на паузу, Esc останавливает."},
    {"Fly from note to note like a presentation: each saved view, then the pins. Arrow keys step, Space pauses, Esc stops.",
     "Переход от заметки к заметке как в презентации: сначала каждый сохраненный вид, затем метки. Стрелки переключают, Пробел ставит на паузу, Esc останавливает."},
    {"From",
     "От"},
    {"Import Forge Notes",
     "Импорт Forge Notes"},
    {"Include the full-resolution model",
     "Включить модель в полном разрешении"},
    {"Its name",
     "Название"},
    {"Last written:",
     "Последняя запись:"},
    {"Logo",
     "Логотип"},
    {"Markup",
     "Разметка"},
    {"Notes",
     "Заметки"},
    {"One page your client opens in any browser, offline, with nothing to install. They draw on the model, add arrows, circles, notes and pins, save views, and send you back forge-notes.json.",
     "Одна страница, которую клиент открывает в любом браузере офлайн, ничего не устанавливая. Он рисует на модели, добавляет стрелки, круги, заметки и метки, сохраняет виды и присылает вам обратно forge-notes.json."},
    {"Open the page",
     "Открыть страницу"},
    {"Pins",
     "Метки"},
    {"Play Forge Notes",
     "Воспроизвести Forge Notes"},
    {"Play notes",
     "Воспроизвести заметки"},
    {"Preview (thousand triangles)",
     "Предпросмотр (тысяч треугольников)"},
    {"Resolved",
     "Решено"},
    {"Show a client's forge-notes.json on the model: their drawings, arrows, circles, notes and pins, their saved views and comment threads. It never changes the mesh.",
     "Показывает клиентский forge-notes.json на модели: рисунки, стрелки, круги, заметки и метки, сохраненные виды и ветки комментариев. Сетка при этом никогда не меняется."},
    {"Show all markup",
     "Показать всю разметку"},
    {"Show on the model",
     "Показать на модели"},
    {"Shown in the page's header next to the title.",
     "Показывается в шапке страницы рядом с заголовком."},
    {"Six pictures around the model, rendered as the viewport shows it.",
     "Шесть снимков вокруг модели, отрендеренных так, как показывает вьюпорт."},
    {"The model in the page: every visible Part decimated to its share of this. More shows finer detail; less opens faster on a phone and makes a smaller file.",
     "Модель на странице: каждая видимая Часть упрощается пропорционально своей доле от этого числа. Больше - точнее детали; меньше - быстрее открывается на телефоне и меньше размер файла."},
    {"Turntable stills",
     "Круговые кадры"},
    {"What you want the client to look at. The page shows it under Notes.",
     "На что клиент должен обратить внимание. Страница показывает это в разделе Заметки."},
    {"Write one page your client opens in any browser, offline, with nothing to install: they draw on the model, add arrows, circles, notes, pins and views, and send you back forge-notes.json.",
     "Записывает одну страницу, которую клиент открывает в любом браузере офлайн, ничего не устанавливая: он рисует на модели, добавляет стрелки, круги, заметки, метки и виды, и присылает вам обратно forge-notes.json."},
    {"Writes what you marked Resolved back into the notes file.",
     "Записывает обратно в файл заметок все, что вы отметили как Решено."},
    {"Your logo in the page's header (made at most 256 pixels; only the picture goes in).",
     "Ваш логотип в шапке страницы (не более 256 пикселей; включается только изображение)."},
    {"notes.html: about %.0f MB",
     "notes.html: около %.0f МБ"},
    {"Clay",
     "Глина"},
    {"Lit",
     "Освещённый"},
    {"Gold",
     "Золото"},
    {"How the page shows the model at first; your client can switch. Vertex paint shows in every look.",
     "Как страница показывает модель изначально; ваш клиент может переключить. Раскраска вершин видна в каждом стиле."},
    // Benches (PanelBenches.cpp)
    {"Delete this Bench",
     "Удалить этот верстак"},
    {"Hide on this Bench",
     "Скрыть на этом верстаке"},
    {"Hide the Bench tabs",
     "Скрыть вкладки верстаков"},
    {"New Bench from this one",
     "Новый верстак из этого"},
    {"New Bench with every tool",
     "Новый верстак (все инструменты)"},
    {"Open Bench file...",
     "Открыть файл верстака..."},
    {"Reset this Bench",
     "Сбросить этот верстак"},
    {"Hide from this Bench",
     "Скрыть на этом верстаке"},
    {"Pin to this Bench",
     "Закрепить на этом верстаке"},
    {"%d more",
     "ещё %d"},
    {"All tools",
     "Все инструменты"},
    {"Back to the pinned sections. Esc does the same.",
     "Назад к закреплённым разделам. Esc делает то же."},
    {"Close search",
     "Закрыть поиск"},
    {"Every Tool section, by name or by the name of a control in it. The star pins one to this Bench; right-click any section to pin, hide or move it.",
     "Все разделы инструмента, по названию или по названию элемента в них. Звёздочка закрепляет раздел на этом верстаке; правый клик по разделу: закрепить, скрыть или переместить."},
    {"Every tool is on this Bench",
     "Все инструменты на этом верстаке"},
    {"Hidden on this Bench - All tools at the bottom of the panel has it",
     "Скрыт на этом верстаке - «Все инструменты» внизу панели вернёт его"},
    {"Mask or pick a Face group first",
     "Маска или сначала выберите группу граней"},
    {"Needs 2 Parts",
     "Нужно 2 части"},
    {"No tools match",
     "Ничего не найдено"},
    {"Search tools",
     "Поиск инструментов"},
    {"Type a section's name or a control's name. Esc clears the search, Esc again closes it.",
     "Введите название раздела или элемента. Esc очищает поиск, ещё раз Esc закрывает его."},
    {"Save Bench as file...",
     "Сохранить верстак в файл..."},
    {"Show all sections",
     "Показать все разделы"},
    {"This Bench...",
     "Этот верстак..."},
    {"A Bench of your own (a copy of this one), or open a Bench file someone shared.",
     "Создайте свой верстак (копию этого) или откройте файл верстака, которым с вами поделились."},
    {"A Bench of your own, starting as a copy of this one. Right-click its tab to rename it.",
     "Ваш собственный верстак на основе копии этого. Щелкните правой кнопкой по его вкладке, чтобы переименовать."},
    {"Add a Bench someone shared (a .sfbench file) as one of your own.",
     "Добавьте чужой верстак (файл .sfbench) как один из своих."},
    {"Bench",
     "Верстак"},
    {"Bench reset:",
     "Верстак сброшен:"},
    {"Bench tabs",
     "Вкладки верстаков"},
    {"Bench:",
     "Верстак:"},
    {"Bench: Paint",
     "Верстак: Покраска"},
    {"Bench: Pose",
     "Верстак: Поза"},
    {"Bench: Render",
     "Верстак: Рендер"},
    {"Bench: Sculpt",
     "Верстак: Скульптинг"},
    {"Bench: Topology",
     "Верстак: Топология"},
    {"Benches",
     "Верстаки"},
    {"Click it again (or right-click) to rename, duplicate, reset or share it. Every tool stays in the menus and F3.",
     "Нажмите еще раз (или правой кнопкой), чтобы переименовать, дублировать, сбросить или поделиться им. Все инструменты остаются в меню и в F3."},
    {"Colour the model: Paint mode, the colour, paint layers and textures.",
     "Раскрашивание модели: режим Покраска, цвет, слои покраски и текстуры."},
    {"Every Tool section is on this Bench now - right-click its tab > Reset this Bench for the short list",
     "Все разделы панели Инструмент теперь на этом верстаке - для краткого списка нажмите правой кнопкой по вкладке > Сбросить этот верстак"},
    {"More sections",
     "Другие разделы"},
    {"My Bench",
     "Мой верстак"},
    {"New Bench",
     "Новый верстак"},
    {"Pose and reshape: the gizmo, masks, Reshape and Morph.",
     "Позирование и деформация: гизмо, маски, Изменение формы и Морф."},
    {"Put this Bench's trays and shelves back as they came (your own Bench: as Sculpt's). Undo last reset brings it back.",
     "Вернуть лотки и полки этого верстака в исходный вид (свой верстак: как в верстаке Скульптинг). Отменить последний сброс вернет все назад."},
    {"Rebuild the surface: remesh, Quad Remesh, polygons and face groups.",
     "Перестройка поверхности: ремеш, Квад-ремеш, полигоны и группы граней."},
    {"Save this Bench to a .sfbench file to share it.",
     "Сохраните этот верстак в файл .sfbench, чтобы поделиться им."},
    {"Section hidden on this Bench - More sections at the bottom of the palette shows them all again",
     "Раздел скрыт на этом верстаке - Другие разделы внизу палитры снова покажет все"},
    {"Shape the model: brushes, Parts, layers, remesh and masking.",
     "Лепка модели: кисти, Части, слои, ремеш и маскирование."},
    {"Show it off: materials, lighting, the background, turntable and export.",
     "Презентация модели: материалы, освещение, фон, поворотный стол и экспорт."},
    {"Show the Bench tabs under the menu bar: one click switches the trays and shelves to a stage of your work (Sculpt, Paint, Pose, Topology, Render or your own). Every tool stays in the menus and F3.",
     "Показать вкладки верстаков под строкой меню: один клик переключает лотки и полки под этап работы (Скульптинг, Покраска, Поза, Топология, Рендер или свой). Все инструменты остаются в меню и в F3."},
    {"Switch layouts for each stage of your work. Every tool stays in the menus and search.",
     "Переключайте раскладки для каждого этапа работы. Все инструменты остаются в меню и в поиске."},
    {"The Bench you work on: tap to switch to another stage of your work (Sculpt, Paint, Pose, Topology, Render or your own). Every tool stays in the menus and search.",
     "Текущий верстак: нажмите, чтобы перейти к другому этапу работы (Скульптинг, Покраска, Поза, Топология, Рендер или свой). Все инструменты остаются в меню и в поиске."},
    {"This Bench shows the Tool sections for its stage. Click to show every section here; the Mesh menu and F3 always have them all.",
     "На этом верстаке показаны разделы панели Инструмент для текущего этапа. Нажмите, чтобы показать здесь все разделы; в меню Сетка и в F3 они доступны всегда."},
    {"Topology",
     "Топология"},
    {"Undo last reset brings back the one you had",
     "Отменить последний сброс вернет прежний вид"},
    {"Your own Bench: its trays and shelves as you left them.",
     "Ваш собственный верстак: лотки и полки остаются такими, какими вы их оставили."},
    // --- Surface distance (Move / Elastic Grab falloff along the surface) ---
    {"Surface distance",
     "Расстояние по поверхности"},
    {"Move and Elastic Grab measure the falloff along the surface from the point you grab, not through space: a lip under the cursor does not carry the other lip that lies inside the brush circle, and the cheek under the nose follows while the lip below stays. The reach is fixed when you press, so a long drag keeps to the patch it took hold of. Off (the default): the falloff is measured in space. Saved with the preferences, the project and brush files.",
     "«Перемещение» и «Эластичный захват» измеряют спад вдоль поверхности от захваченной точки, а не через пространство: губа под курсором не тянет за собой другую губу, попавшую в круг кисти, а щека под носом следует за ней, пока нижняя губа остаётся на месте. Охват фиксируется при нажатии, поэтому длинное перетаскивание остаётся в захваченной области. Выключено (по умолчанию): спад измеряется в пространстве. Сохраняется вместе с настройками, проектом и файлами кистей."},
    {"Already a member? Sign in with the member code from your welcome mail.",
     "Уже участник? Войдите с кодом участника из приветственного письма."},
    {"Checking your code...",
     "Проверка кода..."},
    {"Checking your membership...",
     "Проверка подписки..."},
    {"Connect once to keep your membership active.",
     "Подключитесь один раз, чтобы подписка оставалась активной."},
    {"Keep the current code",
     "Оставить текущий код"},
    {"Renew it to keep sculpting, then connect once. Your files are still here: open, save and export them below.",
     "Продлите её, чтобы продолжить лепку, затем подключитесь один раз. Ваши файлы на месте: открывайте, сохраняйте и экспортируйте их ниже."},
    {"Replace code",
     "Заменить код"},
    {"SculptForge on this device is for members. Sign in with the member code from your welcome mail.",
     "SculptForge на этом устройстве предназначен для участников. Войдите с кодом участника из приветственного письма."},
    {"Sign in with another member code (a new one from the welcome mail or support).",
     "Войдите с другим кодом участника (новым из приветственного письма или от поддержки)."},
    {"Sign in",
     "Войти"},
    {"Signed in with your member code. Thank you for being a member!",
     "Вы вошли с кодом участника. Спасибо, что вы участник!"},
    {"Signed in with your member code.",
     "Вы вошли с кодом участника."},
    {"That code has no membership, so your current one stays.",
     "У этого кода нет подписки, поэтому остается ваша текущая."},
    {"Signed in. Thank you for being a member!",
     "Вход выполнен. Спасибо, что вы участник!"},
    {"That isn't a member code: it has 26 letters and digits, as in your welcome mail.",
     "Это не код участника: он состоит из 26 букв и цифр, как в приветственном письме."},
    {"That member code isn't active. Check it against your welcome mail; a code that was replaced stops working.",
     "Этот код участника неактивен. Сверьте его с приветственным письмом; заменённый код перестаёт работать."},
    {"The code couldn't be stored on this device. Try again.",
     "Не удалось сохранить код на этом устройстве. Попробуйте ещё раз."},
    {"The membership service couldn't be reached. Check the connection and try again.",
     "Не удалось связаться со службой подписки. Проверьте подключение и попробуйте ещё раз."},
    {"This device's date and time look wrong. Set them right, then try again.",
     "Похоже, дата и время на этом устройстве настроены неверно. Установите их правильно и попробуйте ещё раз."},
    {"Too many tries for now. Wait a few minutes, then try again.",
     "Слишком много попыток. Подождите несколько минут и попробуйте ещё раз."},
    {"No member code in what you copied. Copy it from your welcome mail, then tap Paste.",
     "В скопированном тексте нет кода участника. Скопируйте его из приветственного письма и нажмите «Вставить»."},
    {"Your member code is in your welcome mail.",
     "Ваш код участника находится в приветственном письме."},
    {"Your membership doesn't renew: it ends on %s.",
     "Ваша подписка не продлевается: она закончится %s."},
    {"Membership screen",
     "Экран подписки"},
    {"Help > Membership",
     "Справка > Подписка"},
    {"Your membership is in use on 2 devices. Sign out one of them to use it here:",
     "Ваша подписка используется на 2 устройствах. Выйдите на одном из них, чтобы использовать её здесь:"},
    {"%s, last used %s",
     "%s, последнее использование: %s"},
    {"A device",
     "Устройство"},
    {"Signing that device out...",
     "Выход на этом устройстве..."},
    {"Lost it? Reply to your welcome mail and we'll send a new one. Not a member yet? See sculptforge.app.",
     "Потеряли его? Ответьте на приветственное письмо, и мы отправим новый. Ещё не участник? См. sculptforge.app."},
    {"Ctrl+click points and click the first one (or press Enter) to close the polygon and mask everything inside it; Ctrl+Alt unmasks. Backspace takes back the last point, Esc drops it. The far side is included.",
     "Поставьте точки с помощью Ctrl+клика и кликните по первой (или нажмите Enter), чтобы замкнуть полигон и замаскировать всё внутри него; Ctrl+Alt снимает маску. Backspace отменяет последнюю точку, Esc сбрасывает его. Обратная сторона включена."},
    // --- File > ArtCraft (PanelArtCraft.cpp) ---
    {"Add as Part",
     "Добавить как часть"},
    {"ArtCraft usually saves them in %s",
     "ArtCraft обычно сохраняет их в %s"},
    {"Centre on the origin and drop to the floor",
     "Центрировать по началу координат и поставить на пол"},
    {"Change folder...",
     "Сменить папку..."},
    {"Choose folder...",
     "Выбрать папку..."},
    {"Choose the folder ArtCraft saves its models in. SculptForge lists only that folder (and the folders directly in it), and only when you open the list; it never reads ArtCraft's settings or accounts.",
     "Выберите папку, в которую ArtCraft сохраняет свои модели. SculptForge показывает только эту папку (и папки непосредственно в ней) и только когда вы открываете список; настройки и аккаунты ArtCraft никогда не читаются."},
    {"Choose the folder ArtCraft saves your models in. Nothing is read until you choose it.",
     "Выберите папку, в которую ArtCraft сохраняет ваши модели. Пока вы её не выберете, ничего не читается."},
    {"Choose the folder Send to ArtCraft writes its GLB files to.",
     "Выберите папку, в которую Отправить в ArtCraft записывает файлы GLB."},
    {"Clean up",
     "Очистить"},
    {"Export the visible Parts as a GLB (UVs, textures and vertex paint kept) into the send folder you chose, then show it there: drop it into ArtCraft's 3D import.",
     "Экспортирует видимые части в GLB (UV, текстуры и вершинная краска сохраняются) в выбранную папку отправки и показывает его там: перетащите файл в 3D-импорт ArtCraft."},
    {"Files only: nothing is run and no connection is made.",
     "Только файлы: ничего не запускается, соединения не устанавливаются."},
    {"Fix mesh problems",
     "Исправить проблемы сетки"},
    {"Forget the ArtCraft folders",
     "Забыть папки ArtCraft"},
    {"Generated models: check the terms of the model or service you used; SculptForge adds none.",
     "Созданные модели: проверьте условия использованной модели или сервиса; SculptForge своих не добавляет."},
    {"List the models ArtCraft saved (.glb, .gltf, .obj) in the folder you chose, newest first, and open one. Nothing is opened by itself; a Clean up step follows (even surface, centred, on the floor).",
     "Показывает модели, сохранённые ArtCraft (.glb, .gltf, .obj) в выбранной папке, сначала новые, и открывает одну из них. Ничего не открывается само; затем идёт шаг очистки (ровная поверхность, по центру, на полу)."},
    {"Models folder...",
     "Папка моделей..."},
    {"No .glb, .gltf or .obj models here yet.",
     "Здесь пока нет моделей .glb, .gltf или .obj."},
    {"Not shown: %zu links or oversized files",
     "Не показано: %zu ссылок или слишком больших файлов"},
    {"Open from ArtCraft",
     "Открыть из ArtCraft"},
    {"Open from ArtCraft...",
     "Открыть из ArtCraft..."},
    {"Problems found: %s",
     "Найдены проблемы: %s"},
    {"Remesh to an even surface",
     "Ремеш в ровную поверхность"},
    {"Scale to the size of a new sphere",
     "Масштабировать до размера новой сферы"},
    {"Send folder...",
     "Папка отправки..."},
    {"Send to ArtCraft...",
     "Отправить в ArtCraft..."},
    // --- Displacement Map (Tool > Reshape) ---
    {"Apply Displacement Map",
     "Применить карту смещения"},
    {"Apply Displacement Map...",
     "Применить карту смещения..."},
    {"Choose...",
     "Выбрать..."},
    {"Displacement Map",
     "Карта смещения"},
    {"Map file",
     "Файл карты"},
    {"Midlevel",
     "Средний уровень"},
    {"Subdivide first",
     "Сначала подразделить"},
    {"How far white moves the surface, in scene units (negative: inside out).",
     "На сколько белый цвет смещает поверхность, в единицах сцены (отрицательное значение: внутрь)."},
    {"The map value that does not move the surface: 0.5, or 0 for a 0 to 1 map that only rises.",
     "Значение карты, которое не двигает поверхность: 0,5 или 0 для карты от 0 до 1, которая только поднимает."},
    {"The Part needs UVs: UV Editor > Unwrap first.",
     "Части нужны UV: сначала Редактор UV > Развернуть."},
    {"Opens the Displacement Map window: moves the Part along its normals by a height map (PNG, EXR or TIFF, up to 16K or 32K a side) read through the Part's UVs. A UDIM set takes one map per tile.",
     "Открывает окно Карта смещения: сдвигает часть вдоль её нормалей по карте высот, считанной через UV части (PNG, EXR или TIFF, до 16K или 32K по стороне). Набор UDIM берёт по одной карте на тайл."},
    {"Privacy Policy",
     "Политика конфиденциальности"},
    {"Terms of Use",
     "Условия использования"},
    {"The App Store can't be reached for the membership right now. Check the connection and that you are signed in to the App Store, then try again.",
     "Сейчас не удается подключиться к App Store для работы с подпиской. Проверьте подключение и убедитесь, что вы вошли в App Store, а затем повторите попытку."},
    {"Try it free for %d days. After the trial the plan you pick renews at the price on its button. Cancel any time in Settings > your name > Subscriptions, at least 24 hours before the trial ends, and you pay nothing.",
     "Попробуйте бесплатно в течение %d дн. После пробного периода выбранный план продлевается по цене, указанной на его кнопке. Отмените подписку в любое время в разделе Настройки > ваше имя > Подписки не позднее чем за 24 часа до окончания пробного периода, и вы ничего не заплатите."},
    {"SculptForge Membership is an auto-renewing subscription, monthly or yearly at the price on its button. Payment is charged to your Apple Account when you confirm the purchase, or when a free trial ends. It renews automatically unless you cancel at least 24 hours before the end of the current period, and your account is charged for the next period within 24 hours before it ends. Cancelling keeps it on until the end of the period you paid for. Manage or cancel it in Settings > your name > Subscriptions, or with the button below.",
     "SculptForge Membership - это подписка с автоматическим продлением, помесячная или годовая, по цене, указанной на ее кнопке. Оплата списывается с вашего Аккаунта Apple при подтверждении покупки или по окончании бесплатного пробного периода. Подписка продлевается автоматически, если вы не отмените ее не позднее чем за 24 часа до окончания текущего периода, при этом оплата за следующий период списывается с вашего аккаунта в течение 24 часов до его окончания. При отмене подписка остается активной до конца оплаченного периода. Управлять подпиской или отменить ее можно в разделе Настройки > ваше имя > Подписки или с помощью кнопки ниже."},
    {"Welcome back",
     "С возвращением"},
    {"SculptForge stopped unexpectedly last time. It was not something you did, and your work was saved as you went.",
     "В прошлый раз SculptForge неожиданно закрылся. Вы здесь ни при чём, а ваш прогресс сохранялся по ходу работы."},
    {"just now",
     "только что"},
    {"%d min ago",
     "%d мин назад"},
    {"%d h %d min ago",
     "%d ч %d мин назад"},
    {"%d days ago",
     "%d дн. назад"},
    {"Saved at",
     "Сохранено в"},
    {"Untitled sculpt",
     "Скульптура без названия"},
    {"Your last autosave",
     "Ваше последнее автосохранение"},
    {"Restore my work",
     "Восстановить"},
    {"Start fresh",
     "Начать с нуля"},
    {"Start fresh keeps the autosave until you next save or quit, so nothing is lost.",
     "«Начать с нуля» оставит автосохранение до следующего сохранения или выхода, так что ничего не пропадёт."},
    {"Later keeps your autosave as it is, and asks again next time.",
     "«Позже» оставит автосохранение как есть и спросит снова в следующий раз."},
    {"Enter restores. Esc starts fresh.",
     "Enter восстанавливает. Esc начинает с нуля."},
    {"Show log folder",
     "Папка журналов"},
    {"Copy log",
     "Копировать журнал"},
    {"Copied",
     "Скопировано"},
    {"Report it",
     "Сообщить"},
    {"Opens the issue tracker on GitHub in your browser.",
     "Откроет страницу сообщений о проблемах на GitHub в вашем браузере."},
    {"Ask on Discord",
     "Помощь в Discord"},
    {"What stopped it:",
     "Что его остановило:"},
    {"Last thing it did:",
     "Последнее действие:"},
    {"Version:",
     "Версия:"},
    {"Graphics:",
     "Графика:"},
    {"Memory:",
     "Память:"},
    {"Something ended it from outside (Force Quit, the system running out of memory, or a power cut).",
     "Приложение закрылось извне (принудительное завершение, нехватка памяти в системе или отключение питания)."},
    {"The last log shows nothing out of the ordinary. The work was saved by the autosave.",
     "В последнем журнале нет ничего необычного. Работа сохранилась благодаря автосохранению."},
    {"Nothing is sent anywhere. The log stays on this computer unless you copy or attach it yourself.",
     "Ничего никуда не отправляется. Журнал остаётся на этом компьютере, пока вы сами не скопируете или не прикрепите его."},
    {"Last line of its log:",
     "Последняя строка журнала:"},
    // --- Still Render (Material palette) ---
    {"%d of %d samples", "%d из %d сэмплов"},
    {"(restarted: the scene changed)", "(перезапуск: сцена изменилась)"},
    {"Aperture", "Диафрагма"},
    {"Aperture %.2f", "Диафрагма %.2f"},
    {"Blur what is nearer or farther than the focus, like a camera lens. The model's centre is sharp.", "Размывает всё, что ближе или дальше фокуса, как объектив камеры. Центр модели остаётся резким."},
    {"Build a still from many frames of the view: clean edges, soft shadows from the environment's light and, if you turn it on, depth of field. The window shows the image growing; Stop keeps what is there. Size and shape come from Save Render's choices above. Nothing runs until you press this.", "Собирает статичное изображение из множества кадров вида: чёткие края, мягкие тени от света окружения и, если включено, глубину резкости. В окне видно, как изображение улучшается; «Стоп» сохраняет текущий результат. Размер и пропорции берутся из настроек «Сохранить рендер» выше. Ничего не запускается, пока вы не нажмёте эту кнопку."},
    {"Depth of field", "Глубина резк."},
    {"Focus", "Фокус"},
    {"Focus %.2f", "Фокус %.2f"},
    {"How dark the cast shadows get: 0 none, 1 as the light says.", "Насколько тёмными будут падающие тени: 0 - без теней, 1 - как задаёт освещение."},
    {"How many directions of the environment's light cast shadows in each frame. More directions give smoother soft shadows sooner, at a cost per frame.", "Сколько направлений света окружения отбрасывают тени в каждом кадре. Больше направлений быстрее дают гладкие мягкие тени, но замедляют каждый кадр."},
    {"How many frames are added up. More is cleaner (smoother shadows, cleaner edges) and takes longer: 16 is a quick look, 64 a good still, 256 for the final. Stop keeps what is there.", "Сколько кадров суммируется. Больше - чище результат (глаже тени, чётче края), но дольше: 16 для быстрого просмотра, 64 для хорошего снимка, 256 для финала. «Стоп» сохраняет текущий результат."},
    {"Lights per frame", "Свет на кадр"},
    {"Lights per frame %d", "Свет на кадр %d"},
    {"Render Still", "Рендер кадра"},
    {"Render a ring of stills turning once round the model, at a lower sample count each, into a folder you choose (PNG files, turntable_000.png and on).", "Рендерит серию статичных кадров с полным оборотом вокруг модели, с меньшим числом сэмплов на каждый, в выбранную папку (файлы PNG, начиная с turntable_000.png)."},
    {"Samples", "Сэмплы"},
    {"Samples %d", "Сэмплы %d"},
    {"Save EXR", "Сохр. EXR"},
    {"Save PNG", "Сохр. PNG"},
    {"Save the still as a PNG in your library (Library > Image lists it).", "Сохраняет статичное изображение как PNG в вашу библиотеку (отображается в Library > Image)."},
    {"Save the still as an EXR (linear light, half floats) in your library, for compositing.", "Сохраняет статичное изображение как EXR (линейный свет, полуточная плавающая точка) в вашу библиотеку для композитинга."},
    {"Show Still", "Показать кадр"},
    {"Size and shape: Save Render's", "Размер и пропорции: из «Сохранить рендер»"},
    {"Still Render", "Still Render"},
    {"Stop the still; the image so far stays.", "Останавливает рендер кадра; полученное к этому моменту изображение сохраняется."},
    {"The first frame is on its way...", "Первый кадр уже готовится..."},
    {"The lens size: larger blurs more.", "Размер объектива: чем больше, тем сильнее размытие."},
    {"Where the sharp plane sits, from the near side of the model (-1) to the far side (1).", "Где расположена плоскость резкости: от ближней стороны модели (-1) до дальней (1)."},
    // --- Still Render (Material palette) ---
    {"Match view brightness", "Выровнять яркость по виду"},
    {"Shadows take light away, so a still is darker than the view. On: it is lifted so the picture averages what the view shows. Off: exactly as the shadows leave it.", "Тени забирают свет, поэтому статичное изображение темнее вида. Вкл.: яркость повышается так, чтобы в среднем изображение соответствовало тому, что показывает вид. Выкл.: точно так, как его оставляют тени."},
    {"Your first %d days are free",
     "Ваши первые %d дней бесплатны"},
    {"Try everything free for %d days. After that, continue with a SculptForge membership. Members also get a vote on what we build next. You can manage or cancel it any time in your %s account settings.",
     "Попробуйте всё бесплатно в течение %d дней. После этого продолжайте с подпиской SculptForge. Участники также могут голосовать за то, что мы сделаем дальше. Вы можете управлять подпиской или отменить её в любой момент в настройках вашего аккаунта %s."},
    {"SculptForge membership",
     "Подписка SculptForge"},
    {"Continue with a SculptForge membership through %s. Members also get a vote on what we build next. You can manage or cancel it any time in your account settings there.",
     "Продолжайте с подпиской SculptForge через %s. Участники также могут голосовать за то, что мы сделаем дальше. Вы можете в любой момент управлять подпиской или отменить её там, в настройках вашего аккаунта."},
    // --- Tube / curve polish ---
    {"%s is repeated along %s as %s. This Part is the %s: edit the curve or the source, the result follows.", "%s повторяется вдоль %s как %s. Эта Деталь: %s. Редактируйте кривую или источник, результат обновится."},
    {"A curve's points stay on the surface of the other visible Parts while you move them (the gizmo and a dragged dot). Off: they go where you put them.", "Точки кривой остаются на поверхности других видимых Деталей при перемещении (гизмо и перетаскивание точки). Выкл.: перемещаются туда, куда вы их поместите."},
    {"Add the point on each side of the selected ones.", "Добавить по точке с каждой стороны от выделенных."},
    {"Click to place points one by one: each click adds a point to the curve being built, on the model where Snap to surfaces finds it. Drag to turn the view between points (Lock view off). Enter, Next line, Esc or Draw Tube off ends the line; the next click starts a new one.", "Клик ставит точки по одной: каждый клик добавляет точку к строящейся кривой на модели там, где её находит «Привязка к поверхностям». Перетаскивание поворачивает вид между точками («Блокировка вида» выкл.). Enter, «Следующая линия», Esc или выключение «Рисовать трубку» завершают линию; следующий клик начинает новую."},
    {"Edit the curve", "Редактировать кривую"},
    {"Edit the source", "Редактировать источник"},
    {"Edit the source Part", "Редактировать исходную Деталь"},
    {"Keep on surface", "Держать на поверхности"},
    {"Lock view", "Блокировка вида"},
    {"Points: a drag places the point where you let go and the view stays still. Off (the default): a click places a point and a drag turns the view, so you can go round the model while you place points.", "Точки: перетаскивание ставит точку в месте отпускания, а вид не двигается. Выкл. (по умолчанию): клик ставит точку, а перетаскивание поворачивает вид, чтобы можно было обходить модель, расставляя точки."},
    {"Scales the radius of the selected points by one factor (every point when none is selected), so the differences between them stay. Shift+click or Ctrl+Shift+drag a loop selects several.", "Масштабирует радиус выделенных точек общим множителем (всех точек, если ничего не выделено), сохраняя разницу между ними. Shift+клик или Ctrl+Shift+обводка петлёй выделяют несколько."},
    {"Select all", "Выделить всё"},
    {"Select every point of this curve or tube (orange). Ctrl+Shift+drag a loop around dots selects those.", "Выделить все точки этой кривой или трубки (оранжевые). Ctrl+Shift+обводка петлёй вокруг точек выделяет их."},
    {"Select the Part being repeated so you can sculpt it. The copies along the curve follow the source while you edit it; come back to the curve from the source's Tube panel.", "Выбрать повторяемую Деталь, чтобы лепить её. Копии вдоль кривой следуют за источником при его редактировании; вернуться к кривой можно с панели «Трубка» источника."},
    {"Select the result", "Выбрать результат"},
    {"Take the outer points off the selection (a run of points gets two shorter).", "Убрать крайние точки из выделения (цепочка точек становится короче на две)."},
    {"Thickness of all x%.2f", "Толщина всех x%.2f"},
    {"Thickness of selected x%.2f", "Толщина выделенных x%.2f"},
    {"result", "результат"},
    {"source", "источник"},
    // --- Generate 3D setup: key on paste, one confirm, Options (feat/ai-setup-flow) ---
    {"Hunyuan3D licence: not for use in the EU, UK or South Korea.", "Лицензия Hunyuan3D: нельзя использовать в ЕС, Великобритании и Южной Корее."},
    {" %d candidates: %d generations.", " %d кандидатов: %d генераций."},
    {"%s elapsed.", "Прошло %s."},
    {"%s elapsed. %s a generation on your %s key.", "Прошло %s. %s за генерацию по вашему ключу %s."},
    {"A sketch, concept, photo or render: one object on a plain background works best.", "Эскиз, концепт, фото или рендер: лучше всего один объект на однотонном фоне."},
    {"Allow also lets Generate 3D and later AI steps send to %s (Preferences > AI can revoke it).", "Разрешение также позволит «Создать 3D» и следующим шагам AI отправлять в %s (отозвать: Настройки > AI)."},
    {"Allow and create", "Разрешить и создать"},
    {"Allow and generate", "Разрешить и создать"},
    {"Allow and send", "Разрешить и отправить"},
    {"Any fal.ai image-to-3D model id, for a model the list doesn't have.", "Любой id модели fal.ai «изображение в 3D», если её нет в списке."},
    {"Asked once for %s. Preferences > AI can revoke it.", "Спрашивается один раз для %s. Отозвать: Настройки > AI."},
    {"Asks once before the first send.", "Спросит один раз перед первой отправкой."},
    {"Basic API access covers Extreme Low and Low (a Creator plan or higher).", "Базовый доступ к API покрывает Extreme Low и Low (тариф Creator или выше)."},
    {"Describe one object: \"a cartoon fox sitting\"", "Опишите один объект: \"мультяшная сидящая лиса\""},
    {"Describe the model first", "Сначала опишите модель"},
    {"Drop an image here", "Перетащите изображение сюда"},
    {"Drop or choose an image first", "Сначала перетащите или выберите изображение"},
    {"Kept exactly as generated (Ctrl+Z removes it).", "Оставлено как сгенерировано (Ctrl+Z удаляет)."},
    {"Key saved (...%s)", "Ключ сохранён (...%s)"},
    {"No key yet.", "Ключа пока нет."},
    {"Optional: raises the free daily allowance.", "Необязательно: увеличивает бесплатный дневной лимит."},
    {"Options", "Параметры"},
    {"or click to choose a file", "или нажмите, чтобы выбрать файл"},
    {"Or drop another image onto the window", "Или перетащите другое изображение в окно"},
    {"Paste your %s key above to generate.", "Чтобы генерировать, вставьте выше ключ %s."},
    {"Paste your key", "Вставьте ключ"},
    {"Press Enter to save the key", "Нажмите Enter, чтобы сохранить ключ"},
    {"Remove key", "Удалить ключ"},
    {"Runs on this computer: nothing is sent.", "Работает на этом компьютере: ничего не отправляется."},
    {"Sends to %s: %s a generation (list price) on your %s key.", "Отправляет в %s: %s за генерацию (по прайсу) по вашему ключу %s."},
    {"Sends to %s. %s", "Отправляет в %s. %s"},
    {"Sends to %s. %s.", "Отправляет в %s. %s."},
    {"Service", "Сервис"},
    {"The model you pick becomes:", "Выбранная модель станет:"},
    {"Using %s from the environment", "Используется %s из окружения"},
    {"You: %s a generation (list price), billed to your %s key", "Вы: %s за генерацию (по прайсу), списывается по вашему ключу %s"},
    {"A turn around the model with Eevee, in the look you picked: the frames are saved in a folder in the Renders folder and play here as a loop.",
     "Оборот вокруг модели с Eevee в выбранном освещении: кадры сохраняются в папке внутри Renders и воспроизводятся здесь по кругу."},
    {"Asking Blender which version it is...",
     "Запрос версии Blender..."},
    {"Back to Renderers",
     "К рендерерам"},
    {"Blender (for Eevee)",
     "Blender (для Eevee)"},
    {"Blender changed",
     "Blender изменён"},
    {"Choose Blender...",
     "Выбрать Blender..."},
    {"Choose your Blender (3.6 or newer). It runs as its own program, headless, only to render; nothing runs until you choose it.",
     "Выберите ваш Blender (3.6 или новее). Он запускается как отдельная программа, без окна, только для рендера; ничего не запустится, пока вы его не выберете."},
    {"Eevee (Blender)",
     "Eevee (Blender)"},
    {"Eevee renders through your own Blender (3.6 or newer), started without a window only to render. Choose it once:",
     "Eevee рендерит через ваш Blender (3.6 или новее), запущенный без окна только для рендера. Выберите его один раз:"},
    {"Go back to the renderers your render helper finds.",
     "Вернуться к рендерерам, которые находит помощник рендера."},
    {"Hero Still",
     "Главный кадр"},
    {"How many frames one turn around the model has (2 to 120).",
     "Сколько кадров в одном обороте вокруг модели (от 2 до 120)."},
    {"One still of this view with Eevee, in the look you picked (it saves a PNG in the Renders folder).",
     "Один снимок этого вида с Eevee в выбранном освещении (сохраняет PNG в папке Renders)."},
    {"Or, with Blender 3.6 or newer on this computer: a hero still or a turntable with Eevee.",
     "Или, с Blender 3.6 или новее на этом компьютере: главный кадр или круговой облёт с Eevee."},
    {"Render with Eevee through your own Blender 3.6 or newer: a hero still or a turntable.",
     "Рендер с Eevee через ваш Blender 3.6 или новее: главный кадр или круговой облёт."},
    {"SculptForge runs this program as a separate process, without a window, only to render with Eevee. It starts with Blender's factory settings: none of your add-ons or scripts. Only use one you trust.",
     "SculptForge запускает эту программу отдельным процессом, без окна, только для рендера с Eevee. Она стартует с заводскими настройками Blender: без ваших аддонов и скриптов. Используйте только проверенную версию."},
    {"Studio: soft key, fill and rim lights on a light grey room. Rim: a dark room with two strong back lights. Outdoor: sun and sky.",
     "Студия: мягкий рисующий, заполняющий и контровой свет в светло-серой комнате. Контровой: тёмная комната с двумя сильными задними источниками света. Улица: солнце и небо."},
    {"The Hydra renderers your render helper finds (its own plugin paths), or Eevee through your own Blender (3.6 or newer: a hero still or a turntable). Default is the helper's own (the fast preview renderer that comes with OpenUSD).",
     "Рендереры Hydra, которые находит помощник рендера (по собственным путям плагинов), или Eevee через ваш Blender (3.6 или новее: главный кадр или круговой облёт). По умолчанию используется встроенный рендерер помощника (быстрый движок предпросмотра из OpenUSD)."},
    {"Turntable frames",
     "Кадры облёта"},
    {"Turntable, frame %d / %d",
     "Круговой облёт, кадр %d / %d"},
    {"Use Eevee (Blender)",
     "Использовать Eevee (Blender)"},
    {"Use This Blender",
     "Использовать этот Blender"},
    {"Use the Blender found on your computer (you confirm it before it runs).",
     "Использовать Blender, найденный на вашем компьютере (вы подтвердите его перед запуском)."},
    {"Use this Blender?",
     "Использовать этот Blender?"},
    // --- 2027 preview ---
    {"The 2027 interface, on by default; untick this to go back to Classic.",
     "Интерфейс 2027 включён по умолчанию; снимите флажок, чтобы вернуть «Классику»."},
    {"Brush radius in screen pixels (0.5 to 800). [ and ] change it by 10 percent. Drag, or Ctrl+click to type.",
     "Радиус кисти в пикселях экрана (от 0,5 до 800). [ и ] меняют его на 10 процентов. Перетащите или Ctrl+щелчок, чтобы ввести число."},
    {"Draw Tools and the bar as solid panels, not tinted glass over the model (the clearest text on bright clay).",
     "Рисовать Инструменты и панель сплошными, а не тонированным стеклом над моделью (самый чёткий текст на светлой глине)."},
    {"Falloff curve: drag the dot to make the tip harder or softer (double-click resets)",
     "Кривая спада: перетащите точку, чтобы сделать кончик твёрже или мягче (двойной щелчок сбрасывает)"},
    {"Hide the bar (a Bar pill brings it back)",
     "Скрыть панель (кнопка Панель вернёт её)"},
    {"Hide Tools (a Tools pill brings it back)",
     "Скрыть Инструменты (кнопка Инструменты вернёт их)"},
    {"Library: brushes, materials, alphas and packs",
     "Библиотека: кисти, материалы, альфы и наборы"},
    {"Light (Daylight Atelier)",
     "Светлый (Daylight Atelier)"},
    {"Mask: paint a mask to protect parts of the surface",
     "Маска: нарисуйте маску, чтобы защитить части поверхности"},
    {"Show or hide each panel. Each also folds to a labeled pill over the 3D view, and Clean view hides both.",
     "Показать или скрыть каждую панель. Каждая также сворачивается в подписанную кнопку над 3D-видом, а Чистый вид скрывает обе."},
    {"Show the bar",
     "Показать панель"},
    {"Keep open", "Не закрывать"},
    {"Bar is full, remove one first", "Панель заполнена, сначала уберите один"},
    {"Remove from bar", "Убрать с панели"},
    {"Move left", "Переместить влево"},
    {"Move right", "Переместить вправо"},
    {"Reset bar", "Сбросить панель"},
    {"Add to the bar", "Добавить на панель"},
    {"More space",
     "Больше места"},
    {"Every panel glides away and one pill stays (Shift+Tab; the pill's Show panels brings them back)",
     "Все панели уезжают, остаётся одна плашка (Shift+Tab; «Показать панели» возвращает их)"},
    {"Bring Tools, rails and the rest back (Shift+Tab does the same)",
     "Возвращает инструменты, боковые панели и остальное (Shift+Tab делает то же)"},
    {"click for this family's brushes",
     "Щелчок: кисти этого семейства"},
    {"One home for each control: the bar holds the brushes, Size, Intensity and, under More, the settings, so the mode row, the left rail and the brush row fold away. Each can be brought back from View > Panels.",
     "У каждого элемента одно место: на панели кисти, размер, интенсивность и, в меню Еще, настройки, поэтому строка режимов, левая панель и ряд кистей сворачиваются. Каждую можно вернуть через Вид > Панели."},
    {"The brushes of the family, the brush look, Size, Intensity and Falloff. Folded, a Bar pill brings it back.",
     "Кисти семейства, вид кисти, размер, интенсивность и спад. Свёрнутую возвращает кнопка «Панель»."},
    {"The families of brushes, Mask and the Library. Folded, a Tools pill brings it back.",
     "Семейства кистей, маска и библиотека. Свёрнутую возвращает кнопка «Инструменты»."},
    {"The history strip: every stroke as a tick. Folded, a History tab brings it back.",
     "Лента истории: каждый мазок как метка. Свёрнутую возвращает вкладка «История»."},
    {"The small head that turns with the view.",
     "Маленькая голова, которая поворачивается вместе с видом."},
    {"The view's axes or orientation widget in the corner.",
     "Виджет осей или ориентации вида в углу."},
    {"Show panels",
     "Показать панели"},
    {"Calm layout",
     "Спокойная раскладка"},
    {"Axes gizmo",
     "Индикатор осей"},
    {"Show Tools",
     "Показать Инструменты"},
    {"Solid panels",
     "Сплошные панели"},
    {"Bar",
     "Панель"},
    {"2027 in plaster and bronze instead of graphite and ember.",
     "2027 в гипсе и бронзе вместо графита и тлеющего оранжевого."},
    {"The brush falloff: below 0 a broad, hard tip, above 0 a soft point. The curve beside it shows how the strength drops from the centre to the edge.",
     "Спад кисти: ниже 0 широкий жёсткий кончик, выше 0 мягкий. Кривая рядом показывает, как сила падает от центра к краю."},
    {"Tools and the bar",
     "Инструменты и панель"},
    // --- Silhouette view, saved views, lens ---
    {"3/4 view", "Вид 3/4"},
    {"A light outline on a dark ground instead.", "Вместо этого светлый силуэт на тёмном фоне."},
    {"A small window with the model as a flat dark outline on a light ground, from the view you work in (it follows as you orbit) or from a saved view. A quick check that the form reads at a glance. Costs nothing while it is closed.", "Небольшое окно с моделью в виде плоского тёмного силуэта на светлом фоне: из рабочего вида (следует за вращением) или из сохранённого вида. Быстрая проверка читаемости формы с первого взгляда. В закрытом виде не расходует ресурсы."},
    {"From the view", "Из вида"},
    {"From the view: the outline follows the view as you orbit. Or pick a saved view to keep checking the model against one fixed angle while you work from another.", "Из вида: силуэт следует за видом при вращении. Или выберите сохранённый вид, чтобы проверять модель с фиксированного ракурса, работая с другого."},
    {"Go to this saved view (Numpad 0 goes to the last one used; the key before its name goes to it). Right-click to rename it, set it to the current view, or delete it.", "Перейти к этому сохранённому виду (Numpad 0 переходит к последнему использованному; клавиша перед именем переходит к этому виду). ПКМ: переименовать, задать текущий вид или удалить."},
    {"Lens", "Объектив"},
    {"Look at the model from a quarter turn off the front, a little above, in perspective. Front, Side and Top are the numpad views.", "Посмотреть на модель в перспективе с поворотом на четверть от вида спереди и слегка сверху. Спереди, Сбоку и Сверху - виды на цифровом блоке."},
    {"Mirror the outline left to right: a quick way to see the form with fresh eyes.", "Отразить силуэт по горизонтали: быстрый способ взглянуть на форму свежим взглядом."},
    {"Rename or update", "Переименовать или обновить"},
    {"Rename this view, or set it to the current view.", "Переименовать этот вид или задать ему текущий вид."},
    {"Set to the current view", "Задать текущий вид"},
    {"Silhouette from", "Силуэт из"},
    {"Silhouette view", "Вид силуэта"},
    {"The viewport's lens in millimetres, as on a full-frame camera (35 mm film, 24 mm tall frame): short (15-35 mm) exaggerates perspective, long (85-300 mm) flattens it, which helps judge proportions. The field of view in degrees is beside it. Orthographic views don't use it. Saved with the project; Ctrl+click to type.", "Объектив окна просмотра в миллиметрах, как на полнокадровой камере (плёнка 35 mm, высота кадра 24 mm): короткий (15-35 mm) усиливает перспективу, длинный (85-300 mm) выравнивает её, помогая оценивать пропорции. Рядом указан угол обзора в градусах. В ортогональных видах не используется. Сохраняется с проектом; Ctrl+click для ввода."},
    // --- File > Export > Turntable video (PanelTurntable.cpp) ---
    {"%d frames, %d x %d, %.1f degrees apart: a full turn that loops with no repeated picture.", "%d кадров, %d x %d, шаг %.1f градуса: полный оборот в цикле без повторяющегося кадра."},
    {"%d px, long side", "%d px, длинная сторона"},
    {"A GIF looks choppier than an MP4: choose MP4 wherever the site accepts it.", "GIF выглядит менее плавно, чем MP4: выбирайте MP4 везде, где сайт его принимает."},
    {"A file with this name is replaced.", "Файл с таким именем будет заменён."},
    {"Dark", "Тёмный"},
    {"Ease in/out", "Плавный старт/стоп"},
    {"Even", "Равномерно"},
    {"Frame %d of %d, %d:%02d so far", "Кадр %d из %d, прошло %d:%02d"},
    {"Frame rate", "Частота кадров"},
    {"MP4 video", "Видео MP4"},
    {"Making the turntable", "Создание кругового видео"},
    {"Save PNG frames for an editor instead", "Сохранить кадры PNG для редактора вместо этого"},
    {"Tall 9:16", "Вертикальный 9:16"},
    {"The model turned once round, from the view's angle and tilt, into one file. Parts you hid stay hidden.", "Модель поворачивается на один полный оборот под углом и наклоном текущего вида в один файл. Скрытые части остаются скрытыми."},
    {"Transparent", "Прозрачный"},
    {"Transparent works for a GIF or PNG frames only: an MP4 has no transparency.", "Прозрачность работает только для GIF или кадров PNG: у MP4 нет прозрачности."},
    {"Turn the model once round into an MP4 video or a looping GIF (or PNG frames for an editor).", "Поверните модель на один полный оборот в видео MP4 или зацикленный GIF (либо кадры PNG для редактора)."},
    {"Turntable video", "Круговое видео"},
    {"Wide 16:9", "Широкий 16:9"},
    {"frames a second", "кадров в секунду"},
    // Export timelapse: the "needs ffmpeg" dialog (PanelTimeline.cpp)
    {"1. Install it: open a terminal, paste this command and press Enter:", "1. Установите: откройте терминал, вставьте эту команду и нажмите Enter:"},
    {"1. Install it: open PowerShell (Start menu, type PowerShell), paste this command and press Enter. It works on Windows 10 and 11:", "1. Установите: откройте PowerShell (меню Пуск, введите PowerShell), вставьте эту команду и нажмите Enter. Работает в Windows 10 и 11:"},
    {"1. Install it: open Terminal (Applications > Utilities), paste this command and press Enter:", "1. Установите: откройте Terminal (Программы > Утилиты), вставьте эту команду и нажмите Enter:"},
    {"2. Or, if you already have an ffmpeg program file (a static build you extracted), pick it. Nothing else to set up.", "2. Или, если у вас уже есть файл программы ffmpeg (распакованная статическая сборка), выберите его. Больше ничего настраивать не нужно."},
    {"2. Or, if you already have an ffmpeg program file, pick it. Nothing else to set up.", "2. Или, если у вас уже есть файл программы ffmpeg, выберите его. Больше ничего настраивать не нужно."},
    {"2. Or, if you already have ffmpeg (a zip you downloaded and extracted), pick ffmpeg.exe: it is in the zip's bin folder. Nothing else to set up.", "2. Или, если у вас уже есть ffmpeg (скачанный и распакованный zip), выберите ffmpeg.exe: он находится в папке bin этого zip. Больше ничего настраивать не нужно."},
    {"Back to sculpting; Export timelapse brings this back.", "Вернуться к скульптингу; Экспорт таймлапса снова откроет это окно."},
    {"Choose the ffmpeg program you already have; SculptForge remembers it.", "Выберите уже имеющуюся программу ffmpeg; SculptForge запомнит ее."},
    {"Copied. Paste it, press Enter, wait until it finishes, then press Check again.", "Скопировано. Вставьте, нажмите Enter, дождитесь завершения, затем нажмите Проверить снова."},
    {"Copy the install command, to paste in a terminal.", "Скопировать команду установки для вставки в терминал."},
    {"ffmpeg is still not found. If the install just finished, wait a moment and press Check again; or pick the program (step 2).", "ffmpeg все еще не найден. Если установка только что завершилась, подождите немного и нажмите Проверить снова; или выберите программу (шаг 2)."},
    {"Found ffmpeg: ", "Найден ffmpeg: "},
    {"If PowerShell says winget is not recognized, install \"App Installer\" from the Microsoft Store, or use step 2.", "Если PowerShell сообщает, что winget не распознан, установите \"App Installer\" из Microsoft Store или используйте шаг 2."},
    {"Look for ffmpeg again and, when it is there, export the timelapse.", "Снова найти ffmpeg и, когда он будет найден, экспортировать таймлапс."},
    {"Pick ffmpeg", "Выбрать ffmpeg"},
    {"Pick ffmpeg...", "Выбрать ffmpeg..."},
    {"SculptForge makes the video with ffmpeg, a free video program. It isn't on this computer yet. Two ways to get it:", "SculptForge создает видео с помощью ffmpeg, бесплатной программы для видео. На этом компьютере ее пока нет. Два способа получить ее:"},
    {"Then press Check again: the export starts. No restart needed.", "Затем нажмите Проверить снова: экспорт начнется. Перезапуск не требуется."},
    {"The timelapse needs ffmpeg", "Для таймлапса нужен ffmpeg"},
    {"This needs Homebrew (brew.sh). No Homebrew? Use step 2.", "Для этого нужен Homebrew (brew.sh). Нет Homebrew? Используйте шаг 2."},
    {"History", "История"},
    {"Open the history strip: every step you made, to go back to any of them.", "Открывает ленту истории: каждый ваш шаг, к любому из них можно вернуться."},
    {"%s on screen = %s on the model, at the point under the cursor (the model's own units; it changes as you zoom).", "%s на экране = %s на модели, в точке под курсором (собственные единицы модели; меняется при масштабировании)."},
    {"Save options", "Параметры сохранения"},
    {"Save, Save As and a quick snapshot of the model.", "Сохранить, Сохранить как и быстрый снимок модели."},
    {"Saves the project. The orange dot means unsaved changes, the check means everything is saved. Long-press, or use the arrow beside it, for Save As.", "Сохраняет проект. Оранжевая точка: есть несохранённые изменения, галочка: всё сохранено. Долгое нажатие или стрелка рядом открывают «Сохранить как»."},
    // --- Parametric Head (PanelParamHead.cpp) ---
    {"-1 is the average masculine face's shape and 1 the average feminine one's, as the head model learned them from real scans; 0 is in between, and out to -2 or 2 it goes as far again. Double-click to put it back to 0.", "-1 - форма среднего мужского лица, 1 - среднего женского, как модель головы выучила их по реальным сканам; 0 - между ними, а до -2 или 2 - ещё столько же дальше. Двойной щелчок возвращает 0."},
    {"A mix of the four groups the head model was trained with (Google's GNM): African, Asian, European, Middle Eastern. Each slider is a weight and only the proportions count; mixing them gives in-between faces, and the shape sliders refine from there. The model learned these from scans, so the differences are subtle, as between real people. Double-click a slider for the even mix.", "Смесь четырёх групп, на которых обучена модель головы (GNM от Google): африканская, азиатская, европейская, ближневосточная. Каждый ползунок - вес, и важны только пропорции; смешивая их, получаете промежуточные лица, а ползунки формы уточняют дальше. Модель выучила их по сканам, поэтому различия тонкие, как между реальными людьми. Двойной щелчок по ползунку - равная смесь."},
    {"A new random face (the expression stays): a varied, natural face, never extreme. Click again for another; Reset Face goes back to the average.", "Новое случайное лицо (выражение остаётся): разнообразное и естественное, никогда не крайнее. Щёлкните ещё раз для другого; «Сбросить лицо» возвращает к среднему."},
    {"Ancestry", "Происхождение"},
    {"Ancestry back to an even mix, Strength to 1, Masculine - Feminine and every face-shape slider back to 0: the average head.", "Происхождение - к равной смеси, Сила - к 1, «Мужское - Женское» и все ползунки формы лица - к 0: средняя голова."},
    {"Character: how far the face is from the average head, as a multiple of everything above and the face shapes (1 is as set, 0 the average head, up to 3 a caricature). Random Face sets 1.5 so random people look clearly different. Double-click to put it back to 1.", "Характер: насколько лицо отличается от средней головы, как множитель всего, что выше, и форм лица (1 - как задано, 0 - средняя голова, до 3 - карикатура). Случайное лицо ставит 1,5, чтобы случайные люди заметно различались. Двойной щелчок возвращает 1."},
    {"Face shape", "Форма лица"},
    {"Masculine - Feminine", "Мужское - Женское"},
    {"Mouth and eye sliders", "Ползунки рта и глаз"},
    {"African", "Африканское"},
    {"Asian", "Азиатское"},
    {"European", "Европейское"},
    {"Middle Eastern", "Ближний Восток"},
    {"Smile", "Улыбка"},
    {"Wide Smile", "Широкая улыбка"},
    {"Frown", "Уголки вниз"},
    {"Surprise", "Удивление"},
    {"Disgust", "Отвращение"},
    {"Snarl", "Оскал"},
    {"Squint", "Прищур"},
    {"Scrunch", "Сморщить"},
    {"Wide Mouth", "Растянуть"},
    {"Pucker", "Губы трубочкой"},
    {"Oh", "О"},
    {"Puff Cheeks", "Надуть щёки"},
    {"Cheeks In", "Втянуть щёки"},
    {"Lips In", "Втянуть губы"},
    {"Wink Left", "Подмигнуть левым"},
    {"Wink Right", "Подмигнуть правым"},
    {"A realistic human head you shape with sliders, then sculpt.", "Реалистичная голова человека: придайте ей форму ползунками, затем лепите."},
    {"Back to the sliders: a new Parametric Head with the shape you last sculpted from (the sculpting is discarded; save it first to keep it).", "Назад к ползункам: новая Параметрическая голова с формой, с которой вы в последний раз начали лепить (вылепленное отбрасывается; сохраните его заранее, чтобы оставить)."},
    {"Both eyes alike", "Оба глаза одинаково"},
    {"Done shaping: divide the head twice (about 250,000 polygons, step down with the subdivision levels) so it is ready for brushes. The sliders stop here; Shape Again brings them back.", "Форма готова: голова дважды подразделяется (около 250 000 полигонов; спуститесь уровнями подразделения) и готова для кистей. Ползунки здесь останавливаются; «Снова задать форму» возвращает их."},
    {"Each slider is one way real heads differ, from the scans the model was learned from: the first ones change the most (overall size and proportions), later ones finer features. 0 is the average; double-click a slider to put it back to 0.", "Каждый ползунок задаёт одно из различий реальных голов, по сканам, на которых обучена модель: первые меняют больше всего (общий размер и пропорции), следующие меняют более тонкие черты. 0 означает среднее; двойной щелчок возвращает ползунок к 0."},
    {"Every mouth and eye slider back to 0: a neutral face.", "Все ползунки рта и глаз в 0: нейтральное лицо."},
    {"Expression", "Выражение"},
    {"Left eye", "Левый глаз"},
    {"More face shapes", "Ещё формы лица"},
    {"Mouth", "Рот"},
    {"Mouth, lips, jaw and cheeks, from the biggest movement to the smallest.", "Рот, губы, челюсть и щёки, от самого большого движения к самому малому."},
    {"New Parametric Head", "Новая параметрическая голова"},
    {"One set of sliders moves both eyes and lids as mirror images. Off: a set for each eye (a wink, an asymmetric squint).", "Один набор ползунков двигает оба глаза и века зеркально. Выкл.: свой набор для каждого глаза (подмигивание, несимметричный прищур)."},
    {"Parametric Head", "Параметрическая голова"},
    {"Random Face", "Случайное лицо"},
    {"Reset Expression", "Сбросить выражение"},
    {"Reset Face", "Сбросить лицо"},
    {"Right eye", "Правый глаз"},
    {"Sculpt It", "Лепить"},
    {"Shape Again", "Снова задать форму"},
    {"Start from a realistic human head (skin, eyes, teeth and tongue as Parts, all quads with UVs) and shape it with sliders in Tool > Parametric Head: face shape, mouth and jaw, eyes. Sculpt It makes it ready for brushes.", "Начните с реалистичной головы человека (кожа, глаза, зубы и язык как Части, только четырёхугольники с UV) и задайте ей форму ползунками в Инструмент > Параметрическая голова: форма лица, рот и челюсть, глаза. «Лепить» готовит её для кистей."},
    // --- Turntable video without ffmpeg (PanelTimeline.cpp drawFfmpegNeeded) ---
    {"The turntable needs ffmpeg", "Для кругового видео нужен ffmpeg"},
    {"Make an MP4 instead", "Сделать вместо этого MP4"},
    {"Save PNG frames instead", "Сохранить вместо этого кадры PNG"},
    {"Look for ffmpeg again and, when it is there, make the turntable.", "Поискать ffmpeg ещё раз и сделать круговое видео, когда он появится."},
    {"This computer makes MP4 videos with nothing to install: the same turn as an MP4.", "Этот компьютер умеет делать MP4-видео без установки чего-либо: то же вращение в MP4."},
    {"Write the frames to a folder now, with the command that makes the video from them.", "Сохранить кадры в папку прямо сейчас вместе с командой, которая соберёт из них видео."},
    {"Back to sculpting; File > Export > Turntable video brings this back.", "Назад к лепке; через Файл > Экспорт > Круговое видео ты сможешь сюда вернуться."},
    {"A bigger light makes softer shadows (the sun: how wide it looks, in degrees).", "Чем крупнее источник, тем мягче тени (для солнца: его видимая ширина в градусах)."},
    {"A multiplier over every light's power below (1 = as set).", "Множитель мощности всех источников ниже (1 = как задано)."},
    {"Add another light (up to 8).", "Добавить ещё один источник света (до 8)."},
    {"Add light", "Добавить свет"},
    {"All lights", "Весь свет"},
    {"All lights x%.2f", "Весь свет x%.2f"},
    {"Area: a soft panel facing the model. Sun: parallel light from far away. Point: a small bulb. Changing the kind sets a usual power and size.", "Панель: мягкая панель, направленная на модель. Солнце: параллельный свет издалека. Точка: маленькая лампочка. Смена типа задаёт обычную мощность и размер."},
    {"Delete this light from the list.", "Удалить этот источник света из списка."},
    {"Eevee's exposure in stops (EV): up brightens the whole render, down darkens it. 0 is the look's own.", "Экспозиция Eevee в ступенях (EV): выше - весь рендер светлее, ниже - темнее. 0 - значение самого стиля."},
    {"Environment rotation", "Поворот окружения"},
    {"Environment rotation %+.0f°", "Поворот окружения %+.0f°"},
    {"Environment tint", "Оттенок окружения"},
    {"Exposure", "Экспозиция"},
    {"How Eevee turns light into the picture's colours. Standard keeps your colours as painted; Filmic and AgX roll the highlights off and look softer.", "Как Eevee превращает свет в цвета изображения. Стандарт сохраняет цвета такими, как вы их нарисовали; Filmic и AgX сглаживают яркие блики и выглядят мягче."},
    {"How far the light is, in model sizes. Moving it never changes how bright it is.", "Как далеко находится свет, в размерах модели. Перемещение не меняет его яркость."},
    {"How high the light is: 0 level with the model, 90 straight above.", "Насколько высоко находится свет: 0 - на уровне модели, 90 - прямо сверху."},
    {"How much light the world gives. Less makes deeper shadows; more fills them in.", "Сколько света даёт мир. Меньше - тени глубже; больше - они заполняются светом."},
    {"How strong the light is (watts for a model of size 1; the sun: its strength).", "Сила света (ватты для модели размера 1; для солнца - его сила)."},
    {"Light angle", "Угол света"},
    {"Light colour", "Цвет света"},
    {"Light distance", "Дистанция света"},
    {"Light height", "Высота света"},
    {"Light kind", "Тип света"},
    {"Light on", "Свет вкл."},
    {"Light power", "Мощность света"},
    {"Light size", "Размер света"},
    {"Lighting options", "Настройки света"},
    {"Power %.0f", "Мощность %.0f"},
    {"Put every lighting value back to the look chosen above (Studio, Rim or Outdoor).", "Вернуть все значения света к выбранному выше стилю (Studio, Rim или Outdoor)."},
    {"Remove light", "Удалить свет"},
    {"Reset to look", "Сбросить к стилю"},
    {"Softness %.1f°", "Мягкость %.1f°"},
    {"Starting points that fill the lighting options below. Studio: soft key, fill and rim lights on a grey room. Rim: a dark room with two strong back lights. Outdoor: sun and sky. Studio clay: soft softbox light with a blue rim, for a plasticine clay look.", "Готовые основы, заполняющие настройки света ниже. Studio: мягкий основной, заполняющий и контровой свет в серой комнате. Rim: тёмная комната с двумя сильными задними источниками. Outdoor: солнце и небо. Studio clay: мягкий свет софтбоксов с синей контровой подсветкой, для вида пластилина."},
    {"Switch this light on or off.", "Включить или выключить этот свет."},
    {"These are Eevee's own lighting settings. Use viewport lighting (below) copies the viewport's lighting into them.", "Это собственные настройки освещения Eevee. Кнопка «Взять свет из окна просмотра» (ниже) копирует в них освещение окна просмотра."},
    {"The viewport environment whose light this world gives (Material > Viewport Shading lists them).", "Окружение окна просмотра, свет которого даёт этот мир (их список находится в «Материал > Шейдинг окна просмотра»)."},
    {"Turn all lights", "Повернуть весь свет"},
    {"Turn all lights %+.0f°", "Повернуть весь свет %+.0f°"},
    {"Turns every light around the model together, keeping how they sit against each other.", "Поворачивает все источники вокруг модели вместе, сохраняя их взаимное расположение."},
    {"Turns the environment about the up axis, moving its bright sun or softboxes around the model. Only Sunset, Softboxes and HDRI have a bright side to turn; the others look the same from every side.", "Поворачивает окружение вокруг вертикальной оси, перемещая яркое солнце или софтбоксы вокруг модели. Яркая сторона есть только у «Закат», «Софтбоксы» и HDRI; остальные выглядят одинаково со всех сторон."},
    {"View transform", "Преобразование вида"},
    {"What surrounds the model: a flat colour, a built-in environment (sky, sunset, overcast, softboxes) or HDRI, the light of a viewport environment (smoothed: no sharp reflections). It lights the model and fills the background.", "Что окружает модель: сплошной цвет, встроенное окружение (небо, закат, пасмурно, софтбоксы) или HDRI - свет окружения окна просмотра (сглаженный: без резких отражений). Оно освещает модель и заполняет фон."},
    {"Where the light sits around the model: 0 in front, + to the right, 180 behind.", "Где находится свет вокруг модели: 0 - спереди, + - справа, 180 - сзади."},
    {"World colour", "Цвет мира"},
    {"World strength", "Сила мира"},
    {"World strength %.2f", "Сила мира %.2f"},
    {"Flat colour", "Сплошной цвет"},
    {"Sky", "Небо"},
    {"Sunset", "Закат"},
    {"Overcast", "Пасмурно"},
    {"Softboxes", "Софтбоксы"},
    {"Standard", "Стандарт"},
    {"Filmic", "Filmic"},
    {"Area", "Панель"},
    {"Sun", "Солнце"},
    {"Point light", "Точечный свет"},
    {"Use viewport lighting", "Взять свет из окна просмотра"},
    {"Copy the viewport's lighting into these options: its lights (direction, colour, strength, shadow on or off), exposure and tone map, and the light of its PBR environment or its Lit Sphere.", "Копирует освещение окна просмотра в эти настройки: источники света (направление, цвет, силу, тени вкл. или выкл.), экспозицию и тональную компрессию, а также свет его PBR-окружения или Lit Sphere."},
    {"ACES becomes Filmic, 0.7 EV brighter to match. An HDRI or Lit Sphere comes as its soft light, without sharp reflections; shadow strength, ambient occlusion and roughness are not read.", "ACES становится Filmic, на 0,7 EV ярче для соответствия. HDRI или Lit Sphere передаются как мягкий свет, без резких отражений; сила теней, Ambient occlusion и шероховатость не используются."},
    {"Studio clay", "Studio глина"},
    {"This light casts a shadow of the model.", "Этот свет отбрасывает тень от модели."},
    {"Light shadows", "Тень света"},
    // --- Lighting presets (Material > Viewport Shading) ---
    {"Back to the lighting you had before you picked the last preset. It is there until you pick another.", "Возвращает освещение, которое было до выбора последнего пресета. Оно сохраняется, пока вы не выберете другой."},
    {"Export yours...", "Экспортировать ваши..."},
    {"Give one of your own presets another name (pick it in the list first; ours keep theirs).", "Дать одному из ваших пресетов другое имя (сначала выберите его в списке; наши сохраняют свои)."},
    {"Import presets...", "Импортировать пресеты..."},
    {"Keep the look you have now under a name of your own, in the list.", "Сохранить текущий вид в списке под собственным именем."},
    {"Lighting presets", "Пресеты освещения"},
    {"Lighting presets list", "Список пресетов освещения"},
    {"Ours", "Наши"},
    {"Pick a look. Your own are listed after ours; Import presets... adds a file a friend sent you, Export yours... writes yours to one.", "Выберите вид. Ваши идут после наших; Импортировать пресеты... добавляет файл, который прислал друг, Экспортировать ваши... записывает ваши в файл."},
    {"Reset to the look before", "Сбросить к прежнему виду"},
    {"Save as...", "Сохранить как..."},
    {"Take one of your own presets out of the list (pick it first; the look in the view stays).", "Удалить один из ваших пресетов из списка (сначала выберите его; вид во вьюпорте останется)."},
    {"The whole lit look in one pick: shading, environment, exposure, tone map, material values, shadows, ambient occlusion and every light. Studio clay is ours; Save as... keeps your own. Move over the list (or use the arrow keys) to see each look before you pick it; Reset goes back to the look you had.", "Весь световой вид за один выбор: шейдинг, окружение, экспозиция, тональная компрессия, параметры материала, тени, фоновое затенение и каждый источник света. Studio clay: наш; Сохранить как... сохраняет ваши. Проведите по списку (или используйте клавиши со стрелками), чтобы увидеть каждый вид перед выбором; Сброс возвращает прежний вид."},
    {"Your own lighting", "Ваше освещение"},
    {"Yours", "Ваши"},
    {"Search help",
     "Поиск по справке"},
    {"try: make it smoother",
     "например: сделать глаже"},
    {"Back to menu",
     "Назад в меню"},
    {"Nothing found. Try shorter words, or a menu name like Mask or Save.",
     "Ничего не найдено. Попробуйте слова покороче или название меню, например «Маска» или «Сохранить»."},
    {"Where most people start:",
     "С чего начинает большинство:"},
    {"Do it",
     "Выполнить"},
    {"Open guide",
     "Открыть руководство"},
    {"Not available right now",
     "Сейчас недоступно"},
    {"Done",
     "Готово"},
    {"Lost? Right-click and search.",
     "Заблудились? Нажмите правой кнопкой и найдите."},
    {"Type what you want in your own words (\"make it smoother\", \"lost my model\") and get the control, its key or the guide section. Also at the top of the right-click menu.",
     "Напишите своими словами, что хотите («сделать глаже», «потерял модель»), и найдите нужный элемент, его клавишу или раздел руководства. Поиск также есть вверху меню правой кнопки."},
    {"Scale all",
     "Масштаб всего"},
    {"Fade while dragging",
     "Затухание при перетаскивании"},
    {"Handle size",
     "Размер маркеров"},
    {"Handle size %.0f%%",
     "Маркеры %.0f%%"},
    {"Line weight",
     "Толщина линий"},
    {"Line weight %.0f%%",
     "Линии %.0f%%"},
    {"Opacity while dragging",
     "Непрозр. при перетаскивании"},
    {"Opacity while dragging %.0f%%",
     "Непрозр. при перетаскивании %.0f%%"},
    {"Reset gizmo look",
     "Сбросить вид гизмо"},
    {"Transform gizmo",
     "Гизмо трансформации"},
    {"How big the Transform gizmo is on screen: its arrows and rings and the outer ring that scales. 100%: as it has always been.",
     "Размер гизмо трансформации на экране: его стрелки и кольца и внешнее кольцо масштабирования. 100%: как всегда."},
    {"How thick the gizmo's lines are: thinner to see more of the model, thicker for a pen or a big screen.",
     "Толщина линий гизмо: тоньше, чтобы видеть больше модели, толще для пера или большого экрана."},
    {"How solid the gizmo is while you are not dragging it. 100%: fully solid.",
     "Насколько плотно гизмо, когда вы его не перетаскиваете. 100%: полностью плотное."},
    {"While you drag a handle the whole gizmo fades, so the model under it shows. On by default.",
     "Пока вы тянете маркер, всё гизмо становится полупрозрачным, и модель под ним видна. Включено по умолчанию."},
    {"How much of the gizmo's opacity is left while you drag a handle (the readout stays clear).",
     "Сколько непрозрачности гизмо остаётся, пока вы тянете маркер (показание остаётся чётким)."},
    {"Handle size, line weight, opacity and fade back to how they came.",
     "Размер маркеров, толщина линий, непрозрачность и затухание возвращаются к исходным."},
    {"Face group borders",
     "Границы групп граней"},
    {"How far each pass moves a border point toward the middle of its two border neighbours. Low and many iterations is gentle; 100 is the strongest each pass goes.",
     "На сколько каждый проход сдвигает точку границы к середине двух её соседей по границе. Малая сила при многих итерациях даёт мягкий результат; 100 это максимум за проход."},
    {"How many passes Smooth group borders makes. More passes: a cleaner curve.",
     "Сколько проходов делает «Сгладить границы групп». Больше проходов: чище кривая."},
    {"Iterations",
     "Итерации"},
    {"Iterations %d",
     "Итерации %d"},
    {"Relax every face group border into a clean curve in one click (set Strength and Iterations beside it, in Tool > Reshape or Tool > Face Groups). Border points slide along the surface, so the shape and size stay; points where three groups meet stay put. The mask holds what it covers, mirror axes are respected, hidden faces stay; one undo step. It needs face groups (Tool > Face Groups > By normals or From mask makes some).",
     "Одним щелчком выравнивает каждую границу групп граней в чистую кривую (силу и число итераций задайте рядом, в Инструмент > Reshape или Инструмент > Группы граней). Точки границы скользят вдоль поверхности, поэтому форма и размер сохраняются; точки, где сходятся три группы, не двигаются. Маска защищает закрытое ею, оси симметрии учитываются, скрытые грани остаются; один шаг отмены. Нужны группы граней (их создают Инструмент > Группы граней > По нормалям или Из маски)."},
    {"Smooth group borders",
     "Сгладить границы групп"},
    {"Needs face groups: Tool > Face Groups > By normals or From mask.",
     "Нужны группы граней: Инструмент > Группы граней > По нормалям или Из маски."},
    // --- My Panel: Settings, free grid, popup ---
    {"Settings",
     "Настройки"},
    {"Hide settings",
     "Скрыть настройки"},
    {"Button width",
     "Ширина кнопок"},
    {"Close gaps",
     "Убрать пустоты"},
    {"The key opens it as",
     "Клавиша открывает панель как"},
    {"How My Panel lays out its buttons, how wide they are, and how its key opens it.",
     "Как Моя панель размещает свои кнопки, какой они ширины и как ее открывает клавиша."},
    {"Stacked: buttons fill each line, one after the other. Free grid: drop a button on any cell, leave gaps.",
     "Стопкой: кнопки заполняют строку за строкой, одна за другой. Свободная сетка: перетащите кнопку в любую ячейку, пустые места остаются."},
    {"How wide one cell of the grid is.",
     "Какой ширины одна ячейка сетки."},
    {"Moves the rows up so there is no empty row between them.",
     "Сдвигает строки вверх, чтобы между ними не осталось пустой строки."},
    {"A window stays open and can be moved and resized. A popup appears at the cursor like the Quick Menu (Space) and closes after a click on a button.",
     "Окно остается открытым, его можно перемещать и менять его размер. Всплывающее меню появляется у курсора, как Quick Menu (Space), и закрывается после щелчка по кнопке."},
    {"Alt+drag to add or move: drop on any cell, the gaps stay. Right-click an entry to remove it.",
     "Alt+перетаскивание - добавить или переместить: отпустите над любой ячейкой, пустые места остаются. Правый щелчок по элементу удаляет его."},
    {"Stacked",
     "Стопкой"},
    {"Free grid",
     "Свободная сетка"},
    {"Narrow",
     "Узкие"},
    {"Wide",
     "Широкие"},
    {"A window",
     "Окно"},
    {"A popup",
     "Всплывающее меню"},
    {"Show brush size in mm",
     "Показывать размер кисти в мм"},
    {"Brush radius in screen pixels (0.5 to 800). [ and ] change it by 10%, Shift+[ and Shift+] by 1 px; Ctrl+Shift+right-drag scrubs it finely. Right-click: Show brush size in mm.",
     "Радиус кисти в пикселях экрана (от 0,5 до 800). [ и ] меняют его на 10%, Shift+[ и Shift+] на 1 px; Ctrl+Shift+перетаскивание правой кнопкой настраивает точно. Правый клик: Показывать размер кисти в мм."},
    {"Brush radius in screen pixels (0.5 to 800). [ and ] change it by 10%, Shift+[ and Shift+] by 1 px, Ctrl+Shift+right-drag scrubs it finely; Ctrl+click to type. Right-click: Show brush size in mm.",
     "Радиус кисти в пикселях экрана (от 0,5 до 800). [ и ] меняют его на 10%, Shift+[ и Shift+] на 1 px, Ctrl+Shift+перетаскивание правой кнопкой настраивает точно; Ctrl+клик, чтобы ввести число. Правый клик: Показывать размер кисти в мм."},
    {"The Size sliders and the brush readout add the brush radius on the model next to the pixels (\"Size 60 px, 12 mm\", in the unit above). Off: just the pixels. With World Size on the real size always shows, as the size is kept in it. Also in the right-click menu of a Size slider.",
     "Ползунки Размер и показание кисти добавляют рядом с пикселями радиус кисти на модели (\"Размер 60 px, 12 мм\", в единице выше). Выкл.: только пиксели. При включённом глобальном размере реальный размер показывается всегда, так как размер хранится в нём. Также в меню правого клика ползунка Размер."},
    {"Brush radius in screen pixels (0.5 to 800). Right-click: Show brush size in mm.",
     "Радиус кисти в пикселях экрана (от 0,5 до 800). Правый клик: Показывать размер кисти в мм."},
    {"Show brush normal line",
     "Показывать линию нормали кисти"},
    {"The short line out of the centre of the brush ring, along the direction of the surface under it. Off: the ring and the dot where the brush touches stay, the line goes. Needs Cursor follows surface. The same switch in Preferences > Cursor.",
     "Короткая линия из центра кольца кисти вдоль направления поверхности под ней. Выкл.: кольцо и точка касания кисти остаются, линия исчезает. Требуется, чтобы курсор следовал за поверхностью. Тот же переключатель есть в Настройки > Курсор."},
    {"Sharp corner", "Острый угол"},
    {"Make the selected points corners: the curve is smooth up to a Sharp point, then turns sharply, and the tube is mitred there with no pinch. Click again for Smooth. Square dots are sharp, round dots smooth. Also in the right-click menu on a point.",
     "Превращает выбранные точки в углы: кривая плавна до острой точки, затем резко поворачивает, а трубка стыкуется там под углом без сужения. Нажмите еще раз, чтобы вернуть плавную. Квадратные точки острые, круглые плавные. Также в меню правой кнопки на точке."},
    // --- first start: pick the interface ---
    {"Pick your interface",
     "Выберите интерфейс"},
    {"Suggested",
     "Рекомендуется"},
    {"Change it any time in Preferences > Interface.",
     "Это можно изменить в любой момент: Настройки > Интерфейс."},
    {"Keep the highlighted interface. Preferences > Interface changes it any time.",
     "Оставить выделенный интерфейс. Настройки > Интерфейс меняют его в любой момент."},
    {"The menu bar and shelves you may know: the palettes along the sides, nothing floating over the model.",
     "Строка меню и полки, которые вы, возможно, знаете: палитры по краям, ничего не парит над моделью."},
    {"The new interface: the brush families in Tools and one steady bar, over the 3D view.",
     "Новый интерфейс: семейства кистей в Инструментах и постоянная панель над 3D-видом."},
    {"Classic is the menu bar and shelves; 2027 puts Tools and one steady bar over the 3D view, in the Ember look. Every brush and every key works in both, and switching back brings your Classic look back as it was.",
     "Классический: строка меню и полки; 2027 выводит над 3D-видом Инструменты и постоянную панель в стиле Ember. Все кисти и клавиши работают в обоих, а при возврате классический вид остаётся таким, каким был."},
    {"Back to my layout",
     "Вернуть мой макет"},
    {"2027 has a saved layout of its own. Yours is kept as it was and comes back with Back to my layout.",
     "У 2027 свой сохранённый макет. Ваш остаётся как был и возвращается кнопкой «Вернуть мой макет»."},
    {"Turn 2027 off and put your layout back exactly as it was",
     "Выключить 2027 и вернуть ваш макет точно таким, каким он был"},
    {"Turn 2027 off and put your layout back exactly as it was when you turned it on: shelves, trays, My Panel, panel sizes and window places, and your saved layout (2027 never touches it).",
     "Выключить 2027 и вернуть ваш макет точно таким, каким он был при включении: полки, лотки, Моя панель, размеры панелей и места окон, а также ваш сохранённый макет (2027 его не трогает)."},
    // --- Roll stroke (Stroke settings) ---
    {"Roll stroke",
     "Штрих прокаткой"},
    {"Roll stroke width follows pressure",
     "Ширина штриха прокаткой зависит от нажима"},
    {"A harder press lays a wider strip.",
     "Более сильный нажим создаёт более широкую полосу."},
    {"Lays the alpha along the curve as one unbroken strip, one whole alpha per stamp. Spacing is not used.",
     "Укладывает альфу вдоль кривой одной непрерывной полосой, по одной целой альфе на отпечаток. Интервал не используется."},
    {"Lays the alpha along the stroke like a tape, one whole alpha after another with no gaps: seams, stitches, zips and treads in one strip. Works with the Dots and Lazy Stroke types.",
     "Укладывает альфу вдоль штриха как ленту, одну целую альфу за другой без разрывов: швы, стежки, молнии и протекторы одной полосой. Работает с типами штриха Точки и Ленивый штрих."},
    {"Build", "Объём"},
    {"Carve", "Резьба"},
    {"Trim", "Срез"},
};

} // namespace

std::span<const Entry> russianTable() { return {kRussian, std::size(kRussian)}; }

} // namespace sf::i18n
