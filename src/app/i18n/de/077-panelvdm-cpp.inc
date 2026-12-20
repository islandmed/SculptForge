    // --- PanelVdm.cpp (tools/i18n/coverage.py) ---
    {"Load a vector displacement map for the VDM brush: a 32- or 16-bit OpenEXR from Blender's VDM Brush Baker (or "
     "any EXR whose RGB are X right, Y up, Z out of the surface, in brush radii) or a .sfvdm. It is kept in your "
     "brush library. You can also drop an .exr on the window.",
     "Vector-Displacement-Map für den VDM-Pinsel laden: 32- oder 16-Bit-OpenEXR aus Blenders VDM "
     "Brush Baker (oder beliebiges EXR, dessen RGB X rechts, Y oben, Z aus der Oberfläche heraus in "
     "Pinselradien sind) oder .sfvdm. Wird in deiner Pinselbibliothek aufbewahrt. Du kannst auch ein "
     ".exr auf das Fenster ziehen."},
    {"Add a flat VDM plane to sculpt a new brush on: seen from the top, its border masked so it stays put; the other "
     "Parts are hidden. Sculpt anything (overhangs welcome), then Create VDM.",
     "Flache VDM-Ebene hinzufügen, um neuen Pinsel darauf zu modellieren: von oben gesehen, Rand "
     "maskiert, damit sie an Ort und Stelle bleibt; andere Teile werden ausgeblendet. Beliebig "
     "modellieren (Überhänge willkommen), dann VDM erstellen."},
    {"Turn the sculpted VDM plane into a vector displacement brush: how far every point moved from the flat grid "
     "becomes the map, saved in your brush library and picked as the VDM brush's map Needs the VDM plane (its UVs "
     "record where each point started).",
     "Modellierte VDM-Ebene in Vector-Displacement-Pinsel umwandeln: Wie weit sich jeder Punkt vom "
     "flachen Gitter entfernt hat, wird zur Map, in deiner Pinselbibliothek gespeichert und als Map "
     "des VDM-Pinsels gewählt. Benötigt die VDM-Ebene (ihre UVs zeichnen auf, wo jeder Punkt begann)."},
    {"Save the VDM brush's map as a 32-bit float OpenEXR, for Blender: add it as the texture of a Draw brush with "
     "Area Plane mapping and Vector Displacement on (Help > User Guide > Sculpting > Vector displacement brushes).",
     "Map des VDM-Pinsels als 32-Bit-Float-OpenEXR für Blender speichern: Als Textur eines "
     "Draw-Pinsels mit Area-Plane-Mapping und aktiviertem Vector Displacement hinzufügen (Hilfe > "
     "Benutzerhandbuch > Sculpting > Vector-Displacement-Pinsel)."},
    {"For maps that store the surface normal in G instead of B (Y-up apps). Blender's maps and ours need nothing; "
     "maps from other apps depend on how they were exported, so try this if a stamp comes out lying on its side.",
     "Für Maps, die die Oberflächennormale in G statt B speichern (Y-nach-oben-Apps). Blenders Maps "
     "und unsere benötigen nichts; Maps aus anderen Apps hängen vom Export ab - probiere dies also "
     "aus, wenn ein Stempel auf der Seite liegt."},
    {"Mirror the map's sideways (R) channel when loading: for a stamp that comes out mirrored.",
     "Beim Laden horizontalen Kanal (R) der Map spiegeln: für Stempel, der spiegelverkehrt erscheint."},
    {"Mirror the map's up (G) channel when loading: for a stamp that leans the wrong way.",
     "Beim Laden vertikalen Kanal (G) der Map spiegeln: für Stempel, der sich in die falsche Richtung "
     "neigt."},
    {"Negate the map's height (B) when loading: for a map that digs in where it should rise.",
     "Beim Laden Höhe (B) der Map umkehren: für Map, die sich eingräbt, wo sie sich erheben sollte."},
    {"Multiply a loaded map's vectors: for maps saved in other units than the brush radius (1 = as stored).",
     "Vektoren einer geladenen Map multiplizieren: für Maps, die in anderen Einheiten als dem "
     "Pinselradius gespeichert wurden (1 = wie gespeichert)."},
    {"Quads per side of a new VDM plane. 256 is a good start; divide it (Ctrl+D) for finer detail.",
     "Quads pro Seite einer neuen VDM-Ebene. 256 ist guter Anfang; unterteile sie (Ctrl+D) für "
     "feinere Details."},
    {"What Create VDM calls the new map (a map of the same name is replaced).",
     "Wie VDM erstellen die neue Map benennt (gleichnamige Map wird ersetzt)."},
    {"Pixels a side of the map Create VDM makes. 256 holds most shapes; 512 for fine detail (Blender suggests 512 or "
     "less).",
     "Pixel pro Seite der von VDM erstellen erzeugten Map. 256 reicht für die meisten Formen; 512 für "
     "feine Details (Blender empfiehlt 512 oder weniger)."},
