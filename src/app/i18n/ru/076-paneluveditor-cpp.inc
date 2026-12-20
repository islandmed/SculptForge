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
