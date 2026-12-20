    // --- PanelBake.cpp (tools/i18n/coverage.py) ---
    {"Bake the chosen maps from the source Part(s), or this Part's own top subdivision or micro level, onto its UVs, "
     "in the background. Maps are saved as PNGs (displacement also as a 32-bit EXR, position as a 16-bit PNG) in the "
     "output folder, one set per UDIM tile when the UVs use them, and the normal map shows on the model.",
     "Bake die gewählten Maps von dem/den Quell-Teil(en) oder der höchsten Unterteilungs- oder "
     "Mikrostufe dieses Teils im Hintergrund auf dessen UVs. Maps werden als PNGs (Displacement auch "
     "als 32-Bit-EXR, Position als 16-Bit-PNG) im Ausgabeordner gespeichert, ein Satz pro "
     "UDIM-Kachel, wenn die UVs sie nutzen, und die Normal Map wird auf dem Modell angezeigt."},
    {"Stop the bake that is running. Nothing is written.", "Laufenden Bake stoppen. Es wird nichts geschrieben."},
    {"Show the baked tangent-space normal map on the low-poly in the viewport (decoded with the same MikkTSpace "
     "tangents a game engine uses), to check it against the high-poly. Turn it off to see the bare low-poly.",
     "Gebakte Tangentenraum-Normal-Map auf dem Low-Poly im Viewport anzeigen (dekodiert mit denselben "
     "MikkTSpace-Tangenten, die eine Game-Engine verwendet), um sie mit dem High-Poly abzugleichen. "
     "Schalte sie aus, um das reine Low-Poly zu sehen."},
    {"Open the folder the last bake wrote its maps to.",
     "Ordner öffnen, in den der letzte Bake seine Maps geschrieben hat."},
    {"Choose the folder baked maps are written to. Empty: beside your last export, else the project's folder, else "
     "Bakes in your library folder.",
     "Wähle den Ordner, in den gebakte Maps geschrieben werden. Leer: neben deinem letzten Export, "
     "sonst der Projektordner, sonst Bakes in deinem Bibliotheksordner."},
    {"Maps are baked onto the active Part's UVs: make the low-poly active (it needs UVs from import or from Auto UV "
     "in Tool > Texture Image), and keep the high-poly Part(s) visible.",
     "Maps werden auf die UVs des aktiven Teils gebakt: Mache das Low-Poly aktiv (es benötigt UVs aus "
     "dem Import oder von Auto UV in Tool > Texture Image) und halte das/die High-Poly-Teil(e) "
     "sichtbar."},
    {"The high-poly to bake from: one Part, or every visible Part except the active one (the low-poly), or this "
     "Part's own top subdivision level baked onto its lowest level, or its micro level baked onto its base. Hidden "
     "faces of the source are ignored. UVs outside 0..1 bake as UDIM tiles (name.1001.png, ...).",
     "Das High-Poly, von dem gebakt werden soll: ein Teil oder jedes sichtbare Teil außer dem aktiven "
     "(dem Low-Poly), oder die oberste Unterteilungsebene dieses Teils auf seine niedrigste Ebene "
     "gebakt, oder dessen Mikro-Ebene auf seine Basis gebakt. Ausgeblendete Flächen der Quelle werden "
     "ignoriert. UVs außerhalb von 0..1 baken als UDIM-Kacheln (name.1001.png, ...)."},
    {"Width and height of the maps: 1K, 2K (the default), 4K or 8K. Bake time and memory grow with the area (an 8K "
     "bake holds about 200 MB per map while it runs).",
     "Breite und Höhe der Maps: 1K, 2K (Standard), 4K oder 8K. Bake-Dauer und Speicherbedarf wachsen "
     "mit der Fläche (ein 8K-Bake belegt während der Ausführung etwa 200 MB pro Map)."},
    {"AA %.0fx", "AA %.0fx"},
    {"Supersampling: n x n rays per texel, averaged. 1 is fastest; 2 (the default) gives clean edges; 4 costs 16 rays "
     "per texel.",
     "Supersampling: n x n Strahlen pro Texel, gemittelt. 1 ist am schnellsten; 2 (Standard) liefert "
     "saubere Kanten; 4 kostet 16 Strahlen pro Texel."},
    {"Measure how far the high-poly lies in front of and behind the low-poly before baking, and cast rays just that "
     "far. Turn it off to set Front and Rear yourself (e.g. when rays hit a nearby part).",
     "Vor dem Baken messen, wie weit das High-Poly vor und hinter dem Low-Poly liegt, und Strahlen "
     "genau so weit aussenden. Schalte dies aus, um Front und Rear selbst einzustellen (z. B. wenn "
     "Strahlen ein nahes Teil treffen)."},
    {"How far in front of the low-poly rays start, as a percentage of the model's size (its bounding-box diagonal). "
     "Raise it when details that stick out come out flat or missing.",
     "Wie weit vor dem Low-Poly Strahlen beginnen, als Prozentsatz der Modellgröße (dessen "
     "Bounding-Box-Diagonale). Erhöhe dies, wenn hervorstehende Details flach herauskommen oder "
     "fehlen."},
    {"How far behind the low-poly rays look, as a percentage of the model's size. Raise it when carved detail is "
     "missing; lower it when rays reach the far side of thin parts.",
     "Wie weit hinter das Low-Poly Strahlen blicken, als Prozentsatz der Modellgröße. Erhöhe dies, "
     "wenn eingekerbte Details fehlen; verringere dies, wenn Strahlen die ferne Seite dünner Teile "
     "erreichen."},
    {"Texels filled around each UV island with the island's edge colours, so seams don't show once the maps are "
     "mipmapped in an engine. 8 is plenty for 2K; use more for 4K and 8K.",
     "Um jede UV-Insel herum mit den Randfarben der Insel gefüllte Texel, damit Nähte nach dem "
     "Mipmapping der Maps in einer Engine nicht sichtbar werden. 8 reicht für 2K völlig aus; verwende "
     "mehr für 4K und 8K."},
    {"OpenGL (green up) suits Blender, Unity, Godot and Substance. DirectX (green down) is Unreal's native "
     "convention; Send to Unreal flips an OpenGL map on import, so either works there.",
     "OpenGL (Grün oben) eignet sich für Blender, Unity, Godot und Substance. DirectX (Grün unten) "
     "ist Unreals native Konvention; Send to Unreal kehrt eine OpenGL-Map beim Import um, sodass dort "
     "beides funktioniert."},
    {"Rays per texel for ambient occlusion: more is smoother and slower.",
     "Strahlen pro Texel für Ambient Occlusion: mehr ist glatter und langsamer."},
    {"How far away geometry still occludes, as a percentage of the model's size. Short: only creases darken. Long: "
     "whole cavities and the insides of shapes darken too.",
     "Wie weit entfernte Geometrie noch verdeckt, als Prozentsatz der Modellgröße. Kurz: Nur "
     "Vertiefungen dunkeln ab. Lang: Ganze Hohlräume und das Innere von Formen dunkeln ebenfalls ab."},
    {"Where the maps are written, as <Part>_normal.png, _ao.png, _displacement.png (+ .exr) and so on. Empty: beside "
     "your last export, else the project's folder, else Bakes in your library folder.",
     "Wohin die Maps geschrieben werden, als <Part>_normal.png, _ao.png, _displacement.png (+ .exr) "
     "usw. Leer: neben deinem letzten Export, sonst der Projektordner, sonst Bakes in deinem "
     "Bibliotheksordner."},
    {"Also write the displacement as a 32-bit float OpenEXR in world units (for renderers that take real distances). "
     "The 16-bit PNG is always written.",
     "Displacement zusätzlich als 32-Bit-Float-OpenEXR in Welteinheiten schreiben (für Renderer, die "
     "reale Distanzen verarbeiten). Das 16-Bit-PNG wird immer geschrieben."},
    {"Baking on every core in the background; you can keep working.",
     "Baken auf allen Kernen im Hintergrund; du kannst weiterarbeiten."},
