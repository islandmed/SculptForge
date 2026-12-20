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
