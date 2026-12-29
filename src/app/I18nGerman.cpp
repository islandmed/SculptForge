// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
//
// The German interface (wave 1 of the interface languages): a machine translation, checked by script (placeholders, spacing,
// glyphs, vocabulary) and open to a native speaker's review. The English text is the key (I18n.h); a label without an entry
// stays in English.
//
// Conventions:
//   - Names of tools, brushes and products stay in English: Quad Remesh, Forge Spheres, Lit Sphere, Clay Block and every
//     other brush, Project Detail, Mask Pen, VDM. Generic words are translated: Teil (Part), Bibliothek (Library),
//     Vertex-Malen (Vertex Paint), Flächengruppen (Face Groups).
//   - Tooltips and help use the informal "du" or a neutral wording; labels are short (German runs long), nouns capitalised,
//     no final period.
//   - Plain ASCII apostrophes and quotes: the UI font is Basic Latin + Latin-1.
//   - printf conversions (%d, %.1f, %s, %%) stay in the same order: tests check every entry.
// Keep the entries sorted by English within each group, one entry per English text.
#include "app/I18n.h"

#include <iterator>

namespace sf::i18n {

namespace {

constexpr Entry kGerman[] = {
    // --- Palettes (the palette bar) and their sub-palettes ---
    {"Reading the mesh", "Netz wird gelesen"},
    {"Cutting into islands", "Wird in Inseln geschnitten"},
    {"Growing islands", "Inseln wachsen"},
    {"Merging islands", "Inseln werden verbunden"},
    {"Flattening islands", "Inseln werden abgeflacht"},
    {"Packing islands", "Inseln werden gepackt"},
    {"Keeping quads whole", "Quads bleiben ganz"},
    {"Decimate a copy", "Kopie dezimieren"},
    {"Duplicates this Part and reduces the copy to 150,000 triangles. The original stays.", "Dupliziert diese Part und reduziert die Kopie auf 150.000 Dreiecke. Das Original bleibt."},
    {"Run without time limit", "Ohne Zeitlimit ausführen"},
    {"Auto UV stopped: this mesh is too detailed for it at this size. Nothing was lost, the mesh and its UVs are as before. Next: decimate a copy, unwrap that, and bake the detail onto it.", "Auto UV wurde angehalten: Dieses Netz ist dafür in dieser Größe zu detailliert. Nichts ist verloren, Netz und UVs sind wie zuvor. Als Nächstes: eine Kopie dezimieren, abwickeln und die Details darauf backen."},
    {"Alpha", "Alpha"},
    {"Brush", "Pinsel"},
    {"Color", "Farbe"},
    {"Draw", "Zeichnen"},
    {"Edit", "Bearbeiten"},
    {"File", "Datei"},
    {"Generate", "Generieren"},
    {"Help", "Hilfe"},
    {"Material", "Material"},
    {"Preferences", "Voreinstellungen"},
    {"Render", "Rendern"},
    {"Script", "Skript"},
    {"Splats", "Splats"},
    {"Stroke", "Strich"},
    {"Tool", "Werkzeug"},
    {"Transform", "Transformieren"},
    // The SculptForge layout's task menus and their sections (Palettes.cpp taskMenus), Preferences > Interface > Look.
    {"Mesh", "Netz"},
    {"View", "Ansicht"},
    {"Draw & Tablet", "Zeichnen & Tablet"},
    {"Symmetry & Gizmo", "Symmetrie & Gizmo"},
    {"Vertex Paint & Color", "Vertex-Malen & Farbe"},
    {"Parts & Geometry", "Teile & Geometrie"},
    {"Materials", "Materialien"},
    {"Gaussian Splats", "Gauß-Splats"},
    {"Look", "Aussehen"},
    {"Colours:", "Farben:"},
    {"Monochrome", "Monochrom"},
    {"Grey only, no hue: the accent is white. Warnings and deletes keep their red.", "Nur Grau, kein Farbton: Akzent ist weiß. Warnungen und Löschungen bleiben rot."},
    {"Your own accent, panel and text colours in place of the look's scheme, in every look and both layouts. The other colours (borders, buttons, hovers) are worked out from the panel and the text.",
     "Eigene Akzent-, Panel- und Textfarben anstelle des Farbschemas des Erscheinungsbilds, in jedem Erscheinungsbild und beiden Layouts. Die übrigen Farben (Rahmen, Schaltflächen, Hover-Zustände) werden aus Panel und Text berechnet."},
    {"Custom colours", "Eigene Farben"},
    {"Accent", "Akzent"},
    {"Panel", "Panel"},
    {"Text", "Text"},
    {"Reset colours", "Farben zurücksetzen"},
    {"Text on the panel is below WCAG AA (4.5:1): small labels will be hard to read.", "Text auf dem Panel liegt unter WCAG AA (4.5:1): Kleine Beschriftungen sind schwer lesbar."},
    {"Accent on the panel is below WCAG AA (3:1): the current tool and focus will be hard to see.", "Akzent auf dem Panel liegt unter WCAG AA (3:1): Aktuelles Werkzeug und Fokus sind schwer erkennbar."},
    {"Match my desktop theme", "An Desktop-Design anpassen"},
    {"Uses your Omarchy theme's colours when Omarchy is installed", "Verwendet Farben deines Omarchy-Designs, wenn Omarchy installiert ist"},
    {"Green", "Grün"},
    {"Amber", "Bernstein"},
    {"Scanlines & glow", "Scanlines & Leuchten"},
    {"Classic", "Klassisch"},
    {"AI brush provider", "KI-Pinsel-Anbieter"},
    {"Autosave", "Automatisches Speichern"},
    {"Bake", "Bake"},
    {"Saving & Layouts", "Speichern & Layouts"},
    {"Reshape", "Umformen"},
    {"Display", "Anzeige"},
    {"Viewport Look", "Viewport-Aussehen"},
    {"Make Shell", "Hülle erstellen"},
    {"Export", "Exportieren"},
    {"Facial Shapes", "Gesichtsformen"},
    {"Geometry", "Geometrie"},
    {"Hotkeys", "Tastenkürzel"},
    {"Input", "Eingabe"},
    {"Interface", "Benutzeroberfläche"},
    {"Kelvinlet & Capture", "Kelvinlet & Erfassung"},
    {"Layers", "Ebenen"},
    {"Library", "Bibliothek"},
    {"Masking", "Maskieren"},
    {"Paint Layers", "Malebenen"},
    {"Performance", "Leistung"},
    {"Face Groups", "Flächengruppen"},
    {"Remesh", "Remesh"},
    {"Part", "Teil"},
    {"Parts", "Teile"},
    {"Tablet", "Tablet"},
    {"Texture Image", "Texturbild"},
    // --- Garments: Tool > Garments and the Pattern window (PanelGarments.cpp) ---
    {"%.1f x %.1f cm, %.0f cm2", "%.1f x %.1f cm, %.0f cm2"},
    {"%.1f, %.1f cm", "%.1f, %.1f cm"},
    {"%.1f, %.1f cm   %s: %.1f cm (Alt+click adds a point, C curves it)", "%.1f, %.1f cm   %s: %.1f cm (Alt+Klick fügt Punkt hinzu, C krümmt ihn)"},
    {"%s: %.1f cm", "%s: %.1f cm"},
    {"%d panels, %d seams", "%d Schnittteile, %d Nähte"},
    {"A mirrored copy of the selected panel (the other sleeve) beside it, with no seams.", "Gespiegelte Kopie des ausgewählten Schnittteils (der andere Ärmel) daneben, ohne Nähte."},
    {"Add a 40 x 30 cm rectangle panel, ready to reshape.", "Rechteckiges Schnittteil (40 x 30 cm) hinzufügen, bereit zum Umformen."},
    {"Add panels from an SVG: every closed shape, at the file's real size.", "Schnittteile aus SVG hinzufügen: jede geschlossene Form in Originalgröße der Datei."},
    {"Copy the selected panel beside it (Ctrl+D over the window).", "Ausgewähltes Schnittteil daneben kopieren (Ctrl+D über dem Fenster)."},
    {"Delete Panel", "Schnittteil löschen"},
    {"Distance between the cloth's particles: smaller makes finer folds and drapes slower.", "Abstand zwischen Stoffpartikeln: kleiner erzeugt feinere Falten und fällt langsamer."},
    {"Drag points to reshape, Alt+click an edge to add one, Delete removes it", "Punkte zum Umformen ziehen, Alt+Klick auf Kante fügt einen hinzu, Delete entfernt ihn"},
    {"Dragged points land on the 5 mm grid and on other panels' points. Ctrl drags freely.", "Gezogene Punkte rasten am 5-mm-Raster und an Punkten anderer Schnittteile ein. Ctrl zieht frei."},
    {"Export DXF", "DXF exportieren"},
    {"Export SVG", "SVG exportieren"},
    {"Fit every panel in the view (F over it).", "Alle Schnittteile in Ansicht einpassen (F darüber)."},
    {"Flip the selected panel left to right in place.", "Ausgewähltes Schnittteil an Ort und Stelle horizontal spiegeln."},
    {"Garment fabric", "Kleidungsstoff"},
    {"Garments", "Kleidung"},
    {"How the cloth stretches, bends and weighs.", "Wie der Stoff sich dehnt, biegt und wiegt."},
    {"Import SVG", "SVG importieren"},
    {"Mirror Copy", "Spiegelkopie"},
    {"A linked copy of the active Part standing as its mirror image across the X, Y or Z plane. Sculpt either and both change; move either and the other moves mirrored. Apply makes it real geometry.",
     "Eine verknüpfte Kopie des aktiven Teils als Spiegelbild an der X-, Y- oder Z-Ebene. Modelliere eines, beide ändern sich; verschiebe eines, das andere bewegt sich gespiegelt. Anwenden macht sie zu echter Geometrie."},
    {"World centre",
     "Weltmitte"},
    {"Part centre",
     "Teilmitte"},
    {"Make this copy real geometry: its own mesh, mirrored, no longer following. It can't be undone as a step; Make Unique lets go but keeps the mirrored place.",
     "Macht diese Kopie zu echter Geometrie: eigenes Netz, gespiegelt, folgt dem Teil nicht mehr. Nicht als einzelner Schritt rückgängig zu machen; Eindeutig machen löst sie, behält aber die gespiegelte Position."},
    {"Mirror copy across the %s plane",
     "Spiegelkopie an der Ebene %s"},
    {"%s plane",
     "%s-Ebene"},
    {"Mirrors %s",
     "Spiegelt %s"},
    {"Follow",
     "Folgen"},
    {"Re-mirror",
     "Neu spiegeln"},
    {"Ticked: move or turn either Part and the other goes mirrored. Untick to pose the copy on its own; sculpting still changes both, and Symmetry > Local still mirrors about the Part's own centre and axes.",
     "Aktiviert: Beim Bewegen oder Drehen eines Teils folgt das andere gespiegelt. Deaktivieren, um die Kopie unabhängig zu positionieren; das Modellieren ändert weiterhin beide, und Symmetrie > Lokal spiegelt weiterhin um das eigene Zentrum und die Achsen des Teils."},
    {"Snap the copy back to the mirrored place of its Part and follow it again. Ctrl+Z undoes it.",
     "Setzt die Kopie zurück an die gespiegelte Position ihres Teils und folgt ihm wieder. Strg+Z macht dies rückgängig."},
    {"Where the mirror plane goes: through the world's centre (0, 0, 0), or through the middle of this Part.",
     "Wo die Spiegelebene liegt: durch den Weltmittelpunkt (0, 0, 0) oder durch die Mitte dieses Teils."},
    {"No pattern yet", "Noch kein Schnittmuster"},
    {"No pattern yet: start from a T-shirt, add a rectangle or import an SVG", "Noch kein Schnittmuster: Starte mit einem T-Shirt, füge ein Rechteck hinzu oder importiere ein SVG"},
    {"Open the Pattern window: the garment's panels flat at real size. Drag points and curve handles, sew edges together, import and export SVG.", "Schnittmuster-Fenster öffnen: Schnittteile der Kleidung flach in Originalgröße. Punkte und "
     "Kurvengriffe ziehen, Kanten zusammennähen, SVG importieren und exportieren."},
    {"Panels", "Schnittteile"},
    {"Drape on the body", "Am Körper drapieren"},
    {"Place panels", "Schnittteile platzieren"},
    {"Click the body for %s.", "Klicke auf den Körper für %s."},
    {"Place each panel slightly in front of the body at its widest point, from the view that faces it: a front panel on the front of the chest, the back from behind, a sleeve on the upper arm from its side.", "Platziere jedes Schnittteil etwas vor dem Körper an seiner breitesten Stelle aus der "
     "zugewandten Ansicht: ein vorderes Schnittteil vor der Brust, das Rückenteil von hinten, einen "
     "Ärmel seitlich am Oberarm."},
    {"%s on the body:", "%s am Körper:"},
    {"%d of %d panels placed", "%d von %d Schnittteilen platziert"},
    {"Convert to Part", "In Teil umwandeln"},
    {"Click the body once for each panel: it sits a little in front of the click, facing you, its top up the screen. Place each panel slightly in front of the body at its widest point, from the view that faces it: a front panel on the front of the chest, the back from behind, a sleeve on the upper arm from its side. Cloth dropped from above settles behind overhangs like a chin or a beard.", "Klicke für jedes Schnittteil einmal auf den Körper: Es liegt etwas vor dem Klickpunkt, dir "
     "zugewandt, mit der Oberseite nach oben. Platziere jedes Schnittteil etwas vor dem Körper an "
     "seiner breitesten Stelle aus der zugewandten Ansicht: ein vorderes Schnittteil vor der Brust, "
     "das Rückenteil von hinten, einen Ärmel seitlich am Oberarm. Von oben fallender Stoff legt sich "
     "hinter Überhänge wie Kinn oder Bart."},
    {"Curls the panel back round the body: 0 flat, 360 a closed tube. A panel sewn to itself (a sleeve, a trouser leg) starts nearly closed, its own seam on the far side from your click.", "Wölbt das Schnittteil um den Körper: 0 flach, 360 geschlossene Röhre. Ein mit sich selbst "
     "vernähtes Schnittteil (Ärmel, Hosenbein) startet fast geschlossen, mit eigener Naht auf der dem "
     "Klick abgewandten Seite."},
    {"Gap", "Abstand"},
    {"Gap %.0f mm", "Abstand %.0f mm"},
    {"Wrap", "Wölbung"},
    {"Wrap %.0f°", "Wölbung %.0f°"},
    {"How far in front of the click the panel starts. Keep it clear of the body.", "Wie weit vor dem Klick das Schnittteil beginnt. Vom Körper fernhalten."},
    {"Keeps the draped garment as a Part to sculpt: seams welded, UVs from the flat pattern, the pattern's thickness. One undo step.", "Behält das drapierte Kleidungsstück als Teil zum Bildhauern: Nähte verschweißt, UVs vom flachen "
     "Schnittmuster, Dicke des Schnittmusters. Ein Rückgängig-Schritt."},
    {"Sews the placed panels together and lets the garment settle on the visible Parts, live. Place every panel first.", "Näht platzierte Schnittteile zusammen und lässt das Kleidungsstück live auf sichtbaren Teilen "
     "anpassen. Zuerst alle Schnittteile platzieren."},
    {"Turns the panel in the view's plane: a sleeve's top toward the shoulder.", "Dreht das Schnittteil in der Ansichtsebene: Oberseite eines Ärmels zur Schulter."},
    {"Particles", "Partikel"},
    {"Particles %.0f mm", "Partikel %.0f mm"},
    {"Pattern", "Schnittmuster"},
    {"Rectangle", "Rechteck"},
    {"Redo it (Ctrl+Shift+Z over the window).", "Wiederholen (Ctrl+Shift+Z über dem Fenster)."},
    {"Remove the selected panel and its seams.", "Ausgewähltes Schnittteil und seine Nähte entfernen."},
    {"Save the outlines in millimetres for cutting machines.", "Umrisse in Millimetern für Schneidemaschinen speichern."},
    {"Save the panels at real size for printing and sewing: sewing and cutting lines, notches, grain lines.", "Schnittteile in Originalgröße für Druck und Nähen speichern: Näh- und Schnittlinien, Kerben, "
     "Fadenläufe."},
    {"Seams", "Nähte"},
    {"Sew", "Nähen"},
    {"Sew start to start: the fabric turns over along the seam (rarely wanted).", "Anfang an Anfang nähen: Stoff dreht sich entlang der Naht um (selten erwünscht)."},
    {"Sew two edges: click one, then the other. Their lengths show while you pick; Flip sews start to start.", "Zwei Kanten nähen: Klicke auf eine, dann auf die andere. Längen werden bei Auswahl angezeigt; "
     "Umdrehen näht Anfang an Anfang."},
    {"Sewing %.1f cm to %.1f cm", "Nähen von %.1f cm an %.1f cm"},
    {"Sewing %.1f cm to...", "Nähen von %.1f cm an..."},
    {"Simulation", "Simulation"},
    {"Snap", "Einrasten"},
    {"Start from a T-shirt pattern: front, back and two sleeves, sewn. Replaces the pattern.", "Mit T-Shirt-Schnittmuster starten: Vorderseite, Rückseite und zwei Ärmel, genäht. Ersetzt das "
     "Schnittmuster."},
    {"Templates", "Vorlagen"},
    {"Start a garment from a template at your sizes: T-shirt, trousers, skirts, hoodie, dress, cloak, gloves. The size chart is saved in the project.", "Kleidungsstück aus Vorlage mit deinen Maßen starten: T-Shirt, Hose, Röcke, Hoodie, Kleid, "
     "Umhang, Handschuhe. Größentabelle wird im Projekt gespeichert."},
    {"Print", "Drucken"},
    {"Print the pattern at home on A4 or Letter pages that tape together, at real size.", "Schnittmuster zu Hause in Originalgröße auf A4- oder Letter-Seiten zum Zusammenkleben drucken."},
    {"Save PDF...", "PDF speichern..."},
    {"Every page in one PDF: trim lines, matching triangles, page names, the 50 mm square.", "Alle Seiten in einem PDF: Schnittlinien, Passdreiecke, Seitennamen, das 50-mm-Quadrat."},
    {"Save SVG pages...", "SVG-Seiten speichern..."},
    {"The same pages, one SVG file each (name-A1.svg, name-A2.svg, ...).", "Dieselben Seiten, jeweils eine SVG-Datei (name-A1.svg, name-A2.svg, ...)."},
    {"Chest", "Brust"},
    {"Waist", "Taille"},
    {"Hip", "Hüfte"},
    {"Neck", "Hals"},
    {"Shoulder width", "Schulterbreite"},
    {"Arm length", "Armlänge"},
    {"Upper arm", "Oberarm"},
    {"Wrist", "Handgelenk"},
    {"Back length", "Rückenlänge"},
    {"Inseam", "Schrittlänge"},
    {"Rise", "Leibhöhe"},
    {"Waist to knee", "Taille bis Knie"},
    {"Head", "Kopf"},
    {"Hand girth", "Handumfang"},
    {"Hand length", "Handlänge"},
    {"Round the fullest part of the chest", "Um die stärkste Stelle der Brust"},
    {"Round the natural waist", "Um die natürliche Taille"},
    {"Round the fullest part of the hips", "Um die stärkste Stelle der Hüfte"},
    {"Round the base of the neck", "Um den Halsansatz"},
    {"Shoulder point to shoulder point, across the back", "Von Schulterpunkt zu Schulterpunkt über den Rücken"},
    {"Shoulder point to wrist, arm hanging", "Von Schulterpunkt bis Handgelenk bei hängendem Arm"},
    {"Round the fullest part of the upper arm", "Um die stärkste Stelle des Oberarms"},
    {"Round the wrist", "Um das Handgelenk"},
    {"The bone at the base of the neck down to the waist", "Vom Knochen am Halsansatz hinunter zur Taille"},
    {"Crotch to the floor, or to where the trousers should end", "Schritt bis zum Boden oder bis zum gewünschten Hosenabschluss"},
    {"Sitting on a hard chair: waist down to the seat, at the side", "Auf hartem Stuhl sitzend: seitlich von der Taille bis zur Sitzfläche"},
    {"Waist to knee, down the side", "Seitlich von der Taille bis zum Knie"},
    {"Round the forehead and the back of the head", "Um Stirn und Hinterkopf"},
    {"Round the knuckles, thumb out", "Um die Knöchel, Daumen außen"},
    {"Wrist crease to the tip of the middle finger", "Von der Handgelenksbeuge bis zur Spitze des Mittelfingers"},
    {"New garment at your sizes", "Neues Kleidungsstück nach deinen Maßen"},
    {"Trousers", "Hose"},
    {"Straight skirt", "Gerader Rock"},
    {"A-line skirt", "A-Linien-Rock"},
    {"Hoodie", "Hoodie"},
    {"Dress", "Kleid"},
    {"Cloak", "Umhang"},
    {"Gloves", "Handschuhe"},
    {"Add beside the pattern", "Neben Schnittmuster einfügen"},
    {"Keep the pattern and add the new garment next to it (an outfit)", "Schnittmuster behalten und neues Kleidungsstück daneben hinzufügen (ein Outfit)"},
    {"Size chart (mm)", "Größentabelle (mm)"},
    {"Default sizes", "Standardgrößen"},
    {"Print at home, at real size", "Zu Hause in Originalgröße drucken"},
    {"A4", "A4"},
    {"Letter", "Letter"},
    {"Landscape", "Querformat"},
    {"%d pages", "%d Seiten"},
    {"Print at 100% (no fit to page), then measure the 50 mm square on page A1.", "Mit 100% drucken (keine Seitenanpassung), dann das 50-mm-Quadrat auf Seite A1 nachmessen."},
    {"T-Shirt", "T-Shirt"},
    {"The panel's name.", "Name des Schnittteils."},
    {"Thickness of the Part the garment becomes (0: a single surface).", "Dicke des Teils, zu dem das Kleidungsstück wird (0: einzelne Fläche)."},
    {"Undo the last pattern edit (Ctrl+Z over the window).", "Letzte Schnittmuster-Änderung rückgängig machen (Ctrl+Z über dem Fenster)."},
    {"Unsew", "Auftrennen"},
    {"Updates", "Aktualisierungen"},
    {"Vector Displacement", "Vektor-Displacement"},
    {"Visibility", "Sichtbarkeit"},
    {"Forge Spheres", "Forge Spheres"},
    {"Edit recipe", "Rezept bearbeiten"},

    // --- Palette paths in the Ctrl-help box ("Tool > Geometry") ---
    {"Bottom shelf", "Untere Leiste"},
    {"Left shelf", "Linke Leiste"},
    {"Right shelf", "Rechte Leiste"},
    {"Top shelf", "Obere Leiste"},
    {"Title", "Titel"},
    {"Layout", "Layout"},
    {"Dynamic topology", "Dynamische Topologie"},
    {"Camera", "Kamera"},
    {"Import / Export", "Importieren / Exportieren"},
    {"From an image", "Aus einem Bild"},
    {"From Image", "Aus Bild"},
    {"Voxel Remesh", "Voxel-Remesh"},
    {"Quick Remesh", "Schnelles Remesh"},
    {"Game Ready", "Game-Ready"},
    {"Navigation", "Navigation"},

    // --- Title bar, status line, search ---
    {"Untitled", "Ohne Titel"},
    {"Project", "Projekt"},
    {"Search", "Suchen"},
    {"Minimize", "Minimieren"},
    {"Menus", "Menüs"},
    {"More menus", "Weitere Menüs"},
    {"The menus that don't fit in the window's width.", "Menüs, die nicht in die Fensterbreite passen."},
    {"Snapshots", "Snapshots"},
    {"Save Snapshot", "Snapshot speichern"},
    {"Base", "Basis"},
    {"   Splats ", "   Splats "},
    {"Verts %s   Tris %s   Part %s (%d/%d)   Layer %s%s%s", "Verts %s   Tris %s   Teil %s (%d/%d)   Ebene %s%s%s"},
    {"Customize: Ctrl+Alt+drag to move or remove items", "Anpassen: Ctrl+Alt+Ziehen zum Verschieben oder Entfernen von Elementen"},
    {"Customize off", "Anpassen aus"},
    {"Standard layout and shortcuts restored", "Standardlayout und Tastenkürzel wiederhergestellt"},
    {"Parts of this file were damaged and were repaired: some points may be back on the base shape. Keep a copy of the file before you save.",
     "Teile dieser Datei waren beschädigt und wurden repariert: Einige Punkte liegen möglicherweise wieder auf der Grundform. Sichere vor dem Speichern eine Kopie der Datei."},
    {"Saved layout restored", "Gespeichertes Layout wiederhergestellt"},
    {"No saved layout yet - Save Layout first", "Noch kein gespeichertes Layout - zuerst Layout speichern"},
    {"Layout saved", "Layout gespeichert"},
    {"Preferences saved (they also save themselves)", "Voreinstellungen gespeichert (speichern sich auch selbst)"},
    {"Saved", "Gespeichert"},
    {"Background: Flat Colour", "Hintergrund: Volltonfarbe"},
    {"Background: Gradient", "Hintergrund: Verlauf"},

    // --- Command palette ---
    {"Recently used", "Zuletzt verwendet"},
    {"  No matching commands", "  Keine passenden Befehle"},
    {" result", " Ergebnis"},
    {" results", " Ergebnisse"},
    {"select", "auswählen"},
    {"run", "ausführen"},
    {"edit in console", "in Konsole bearbeiten"},
    {"close", "schließen"},

    // --- Ctrl-help box ---
    {"No UVs yet: pick a method and Unwrap (or mark seams first)", "Noch keine UVs: Methode wählen und Abwickeln (oder zuerst Nähte markieren)"},
    {"No mesh", "Kein Netz"},
    {"No description yet.", "Noch keine Beschreibung."},
    {"Not available right now.", "Derzeit nicht verfügbar."},
    {"Learn more: %s", "Mehr erfahren: %s"},
    {"Back to the palette bar", "Zurück zur Palettenleiste"},
    {"Move to the tray", "In die Ablage verschieben"},
    {"Take this palette out of the tray.", "Diese Palette aus der Ablage entfernen."},
    {"Bevel",
     "Abschrägen"},
    {"Keep this palette in the right tray (Shift+click: left tray), or drag the icon onto a tray.",
     "Diese Palette in der rechten Ablage behalten (Shift+Klick: linke Ablage) oder das Symbol auf "
     "eine Ablage ziehen."},
    {"Click to open or close. Opening one closes the others (Shift+click keeps them open; Preferences > Interface).",
     "Klicken zum Öffnen oder Schließen. Öffnen einer Palette schließt die anderen (Shift+Klick hält "
     "sie geöffnet; Voreinstellungen > Benutzeroberfläche)."},
    {"Click to save the project. * means it has unsaved changes.",
     "Klicken, um Projekt zu speichern. * bedeutet ungespeicherte Änderungen."},
    {"Find any command, brush or material by name and run it.",
     "Beliebigen Befehl, Pinsel oder Material nach Namen suchen und ausführen."},
    {"Minimize the SculptForge window.", "SculptForge-Fenster minimieren."},
    {"Left tray", "Linke Ablage"},
    {"Right tray", "Rechte Ablage"},
    {"Shortcut for", "Tastenkürzel für"},

    // --- Shelves ---
    {"Add a brush", "Pinsel hinzufügen"},
    {"Limit width",
     "Breite begrenzen"},
    {"New face group",
     "Neue Flächengruppe"},
    {"Profile",
     "Profil"},
    {"Put another brush (built-in or one of yours) on this shelf.",
     "Weiteren Pinsel (integriert oder benutzerdefiniert) auf dieser Leiste ablegen."},
    {"One of your custom brushes.", "Einer deiner benutzerdefinierten Pinsel."},
    {"Remove from shelf", "Von Leiste entfernen"},
    {"Tile size", "Kachelgröße"},
    {"Small", "Klein"},
    {"Medium", "Mittel"},
    {"Coarse", "Grob"},
    {"Fine", "Fein"},
    {"Very fine", "Sehr fein"},
    {"Show panel",
     "Panel anzeigen"},
    {"Hide panel",
     "Panel ausblenden"},
    {"Brings this panel back: click it, or drag it toward the middle of the model.",
     "Holt dieses Panel zurück: anklicken oder zur Mitte des Modells ziehen."},
    {"Folds this panel away to give the model more room. A Show panel button stays on the edge to bring it back.",
     "Klappt dieses Panel weg, damit das Modell mehr Platz hat. Am Rand bleibt eine Schaltfläche Panel anzeigen, die es zurückholt."},
    {"Show tools",
     "Werkzeuge anzeigen"},
    {"Show Tool panel",
     "Werkzeugpanel anzeigen"},
    {"Brings the Tool panel back: click it, or drag it toward the middle of the model.",
     "Holt das Werkzeugpanel zurück: anklicken oder zur Mitte des Modells ziehen."},
    {"Large", "Groß"},
    {"Segments",
     "Segmente"},
    {"The active brush. Click for the brush picker; the bottom shelf holds favourites.",
     "Der aktive Pinsel. Klicke für die Pinselauswahl; die untere Leiste enthält Favoriten."},
    {"How dabs follow the cursor: Dots, Drag Stamp, Slide Stamp, Spray or Lazy Stroke. Click to choose.",
     "Wie Tupfer dem Zeiger folgen: Dots, Drag Stamp, Slide Stamp, Spray oder Lazy Stroke. Zum "
     "Auswählen klicken."},
    {"The VDM brush's vector displacement map. Click to pick another.",
     "Vector-Displacement-Map des VDM-Pinsels. Klicke, um eine andere zu wählen."},
    {"The brush's stamp shape (white = full effect). Click for the alpha picker.",
     "Stempelform des Pinsels (Weiß = volle Wirkung). Klicke für die Alpha-Auswahl."},
    {"How the model is shaded in the view. Click for the material picker.",
     "Wie das Modell in der Ansicht schattiert wird. Klicke für die Materialauswahl."},
    {"Brush radius in screen pixels. [ and ] change it by 10%; Ctrl+click to type.",
     "Pinselradius in Bildschirmpixeln. [ und ] ändern ihn um 10%; Ctrl+Klick zum Eingeben."},
    {"Brush radius in screen pixels. [ and ] change it by 10%.",
     "Pinselradius in Bildschirmpixeln. [ und ] ändern ihn um 10%."},
    {"ActiveTris / TotalTris", "ActiveTris / TotalTris"},
    {"Move", "Verschieben"},
    {"Zoom", "Zoomen"},
    {"Rotate", "Drehen"},
    {"Scale", "Skalieren"},

    // --- Draw and the top shelf ---
    {"Size", "Größe"},
    {"Intensity", "Intensität"},
    {"Smooth Intensity", "Glättungsintensität"},
    {"Blend", "Mischen"},
    {"How painted colour mixes with the colour already there, with the paint layers' maths (Multiply, Screen, Overlay, ...); Erase paints back to white. Each brush keeps its own.",
     "Wie sich die gemalte Farbe mit der vorhandenen Farbe mischt, mit der Rechnung der Malebenen (Multiply, Screen, Overlay, ...); Erase malt zurück zu Weiß. Jeder Pinsel behält seinen eigenen Modus."},
    {"Colour intensity", "Farbintensität"},
    {"Focal Length", "Brennweite"},
    {"Detail", "Detail"},
    {"Sculpt", "Skulptieren"},
    {"Paint", "Malen"},
    {"Dynamic", "Dynamisch"},
    {"Constant detail", "Konstantes Detail"},
    {"Axes", "Achsen"},
    {"No pen detected", "Kein Stift erkannt"},
    {"Pen pressure", "Stiftdruck"},
    {"Pressure > Size", "Druck > Größe"},
    {"Pressure > Strength", "Druck > Stärke"},
    {"Front faces only", "Nur Vorderseiten"},
    {"Shift smooths the colour; Sculpt mode smooths the shape", "Shift glättet die Farbe; Sculpt-Modus glättet die Form"},
    {"Front faces only is ON", "Nur Vorderseiten ist AN"},
    {"Turn off", "Ausschalten"},
    {"Brushes skip surfaces that face away from you: the hidden inside of a thin or Extract-made Part, and its far side. Smooth cannot reach spikes there. Untick Front faces only below to reach them.",
     "Pinsel überspringen Flächen, die von dir abgewandt sind: die verborgene Innenseite eines dünnen "
     "oder durch Extract erstellten Teils und dessen Rückseite. Smooth kann Spitzen dort nicht "
     "erreichen. Deaktiviere unten 'Nur Vorderseiten', um sie zu erreichen."},
    {"Ctrl+Shift+drag a Cut shape", "Ziehe mit Ctrl+Shift eine Cut-Form"},
    {"Depth %.2f", "Tiefe %.2f"},
    {"Copy the active Part (%s)", "Aktives Teil (%s) kopieren"},
    {"Lasso Mask, Rectangle Mask and Circle Mask mask only what faces you: the far side and folds turned away stay as they are.", "Lasso Mask, Rectangle Mask und Circle Mask maskieren nur, was dir zugewandt ist: die Rückseite "
     "und abgewandte Falten bleiben unverändert."},
    {"The Mask Pen masks only what faces you: the far side of a thin part stays as it is. Untick it to paint through.", "Der Mask Pen maskiert nur, was dir zugewandt ist: die Rückseite eines dünnen Teils bleibt, wie sie ist. Abwählen, um hindurchzumalen."},
    {"How deep Cut In goes, or how far Cut Add stands out, as a share of the Part's size.",
     "Wie tief Cut In eindringt oder wie weit Cut Add hervorsteht, als Anteil der Teilgröße."},
    {"Added to the top shelf", "Zur oberen Leiste hinzugefügt"},
    {"Added to the left shelf", "Zur linken Leiste hinzugefügt"},
    {"Added to the right shelf", "Zur rechten Leiste hinzugefügt"},
    {"Added to the bottom shelf", "Zur unteren Leiste hinzugefügt"},
    {"Added to the right shelf, under its View button", "Zur rechten Leiste hinzugefügt, unter der Schaltfläche \"Ansicht\""},
    {"Added to the top shelf, under its Options button", "Zur oberen Leiste hinzugefügt, unter der Schaltfläche \"Optionen\""},
    {"Added to the top shelf, under its More button", "Zur oberen Leiste hinzugefügt, unter der Schaltfläche \"Mehr\""},
    {"In this layout it is on the Stroke Dock: More has a star that puts it on the bar", "In diesem Layout befindet es sich im Strich-Dock: Unter \"Mehr\" gibt es einen Stern, um es in die Leiste zu setzen"},
    {"Added to the shelf: it shows when it applies", "Zur Leiste hinzugefügt: wird angezeigt, wenn es zutrifft"},
    {"Added to the shelf, which this layout does not show", "Zur Leiste hinzugefügt, die dieses Layout nicht anzeigt"},
    {"Invert (Ctrl)", "Invertieren (Ctrl)"},
    {"Brushes subtract instead of add. Holding Ctrl flips it for one stroke.", "Pinsel subtrahieren statt hinzuzufügen. Ctrl gedrückt halten kehrt dies für einen Strich um."},
    {"Brushes add to the surface. Hold Ctrl to subtract for one stroke.", "Pinsel fügen der Oberfläche hinzu. Ctrl gedrückt halten, um für einen Strich zu subtrahieren."},
    {"Brushes subtract from the surface. Hold Ctrl to add for one stroke.", "Pinsel subtrahieren von der Oberfläche. Ctrl gedrückt halten, um für einen Strich hinzuzufügen."},
    {"Shift+click: hold Shift to use it instead of Smooth.", "Shift+Klick: Shift gedrückt halten, um ihn statt Smooth zu verwenden."},
    {"Added to the bottom shelf: it shows when the Tool panel is folded", "Zur unteren Leiste hinzugefügt: wird angezeigt, wenn das Werkzeug-Panel eingeklappt ist"},
    {"Invert (Alt)", "Invertieren (Alt)"},
    {"Invert", "Invertieren"},
    {"Smooth keeps volume", "Smooth behält Volumen bei"},
    {"Smooth face group borders only", "Nur Flächengruppen-Ränder glätten"},
    {"Symmetry X", "Symmetrie X"},
    {"Local", "Lokal"},
    {"X axis", "X-Achse"},
    {"Y axis", "Y-Achse"},
    {"Z axis", "Z-Achse"},
    {"Radial Copies %d", "Radiale Kopien %d"},
    {"Timeline position", "Timeline-Position"},
    {"Top of viewport", "Oben im Viewport"},
    {"How strongly painting colours the surface (1-100); Ctrl+click to type.",
     "Wie stark das Malen die Oberfläche färbt (1-100); Ctrl+Klick zum Eingeben."},
    {"This Part has subdivision levels, so strokes don't remesh it. Freeze Levels keeps the level shown as one plain "
     "mesh (Ctrl+Z brings the levels back).",
     "Dieses Teil hat Unterteilungsstufen, daher wird es durch Striche nicht neu vernetzt. Freeze "
     "Levels behält die angezeigte Stufe als einfaches Netz bei (Ctrl+Z stellt die Stufen wieder her)."},

    // --- Edit, File, Help ---
    {"Undo", "Rückgängig"},
    {"Redo", "Wiederholen"},
    {"Paste", "Einfügen"},
    {"Paste brush", "Pinsel einfügen"},
    {"New Sphere", "Neue Kugel"},
    {"New Plane", "Neue Plane"},
    {"New Forge Sphere", "Neue Forge Sphere"},
    {"Open", "Öffnen"},
    {"Open Recent", "Zuletzt geöffnet"},
    {"Save", "Sichern"},
    {"Save As", "Speichern unter"},
    {"Import", "Import"},
    {"Export OBJ", "OBJ exportieren"},
    {"Export STL", "STL exportieren"},
    {"Export GLB", "GLB exportieren"},
    {"Export LOD Chain", "LOD-Kette exportieren"},
    {"Export USD / USDZ", "USD / USDZ exportieren"},
    {"Export FBX for Unreal", "FBX für Unreal exportieren"},
    {"Export FBX",
     "FBX exportieren"},
    {"Export EXR", "EXR exportieren"},
    {"Export Maps", "Maps exportieren"},
    {"Export Texture", "Textur exportieren"},
    {"Export Displacement", "Displacement exportieren"},
    {"Export timelapse", "Zeitraffer exportieren"},
    {"Send to Unreal", "An Unreal senden"},
    {"Send to Blender", "An Blender senden"},
    {"Receive from Blender", "Von Blender empfangen"},
    {"Save Splats", "Splats speichern"},
    {"Capture from phone", "Vom Smartphone erfassen"},
    {"Quit", "Beenden"},
    {"Controls", "Steuerung"},
    {"User Guide", "Benutzerhandbuch"},
    {"What's New", "Neuigkeiten"},
    {"Check for updates", "Nach Updates suchen"},
    {"Command palette", "Befehlspalette"},
    {"Website & documentation", "Website & Dokumentation"},
    {"Join the Discord", "Discord beitreten"},
    {"Join the community on Discord", "Der Community auf Discord beitreten"},
    {"Report a problem", "Problem melden"},
    {"Copy log to clipboard", "Protokoll in die Zwischenablage kopieren"},
    {"Open log folder", "Protokollordner öffnen"},
    {"Record a performance trace", "Performance-Trace aufzeichnen"},
    {"Fixes & suggestions", "Korrekturen & Vorschläge"},
    {"Benchmark (proof mode)", "Benchmark (Proof-Modus)"},
    {"Support SculptForge", "SculptForge unterstützen"},
    {"About SculptForge", "Über SculptForge"},
    {"Welcome", "Willkommen"},

    // --- Generate ---
    {"Generate 3D", "3D generieren"},
    {"Choose image", "Bild auswählen"},
    {"Change image", "Bild ändern"},
    {"Relief", "Relief"},
    {"Inflate", "Inflate"},
    {"Stamp", "Stamp"},
    {"AI Brush", "AI Brush"},
    {"Image or text to a sculptable 3D model: Hugging Face (free), fal.ai, Meshy, your ComfyUI server, your own "
     "command, or an offline blockout.",
     "Bild oder Text zu einem skulpierbaren 3D-Modell: Hugging Face (kostenlos), fal.ai, Meshy, dein "
     "ComfyUI-Server, dein eigener Befehl oder ein Offline-Blockout."},

    // --- Render, Display, Material ---
    {"Wireframe", "Drahtgitter"},
    {"Show Mesh", "Netz anzeigen"},
    {"Show Vertex Paint", "Vertex-Malen anzeigen"},
    {"Show Mask", "Maske anzeigen"},
    {"Show Face Groups", "Flächengruppen anzeigen"},
    {"Show Splats", "Splats anzeigen"},
    {"Show mesh", "Netz anzeigen"},
    {"Show mask", "Maske anzeigen"},
    {"Faces", "Flächen"},
    {"Touching", "Berührend"},
    {"Centre inside", "Mitte innen"},
    {"Touching: the rectangle, lasso or circle takes every face it touches, even a corner of one.\nCentre inside: only faces whose centre is inside it (dense meshes look alike either way).",
     "Berührend: Rechteck, Lasso oder Kreis erfassen jede Fläche, die sie berühren, auch nur an einer Ecke.\nMitte innen: nur Flächen, deren Mitte innen liegt (bei dichten Netzen kaum ein Unterschied)."},
    {"Show face groups", "Flächengruppen anzeigen"},
    {"Not shown with this device's graphics (OpenGL ES 3.0) yet.",
     "Mit der Grafik dieses Geräts (OpenGL ES 3.0) noch nicht sichtbar."},
    {"Face group colours and textures are not shown with this device's graphics (OpenGL ES 3.0) yet.",
     "Farben der Flächengruppen und Texturen sind mit der Grafik dieses Geräts (OpenGL ES 3.0) noch nicht sichtbar."},
    {"Show vertex paint", "Vertex-Malen anzeigen"},
    {"Colour tints the material", "Farbe tönt das Material"},
    {"Show texture", "Textur anzeigen"},
    {"Show UVs", "UVs anzeigen"},
    {"Mask", "Maske"},
    {"Groups", "Gruppen"},
    {"Material colour", "Materialfarbe"},
    {"Colour of the Studio material (the clay colour).", "Farbe des Studio-Materials (die Tonfarbe)."},
    {"Frame model", "Modell einpassen"},
    {"Frame Part", "Teil einpassen"},
    {"Reset view", "Ansicht zurücksetzen"},
    {"Wheel zooms toward the pointer", "Mausrad zoomt zum Zeiger"},
    {"Orbit around the pointer", "Um den Zeiger rotieren"},
    {"A rotation that starts over the model turns the view about the point under the pointer, and later zooms work at that depth. Started over the background, it turns about the middle of the view while that is on the model; when it is on empty space, it turns about where you last sculpted (if that is in view) or the middle of the model, so the model stays put. In every key style.",
     "Eine Drehung, die über dem Modell beginnt, dreht die Ansicht um den Punkt unter dem Zeiger, und "
     "spätere Zooms wirken in dieser Tiefe. Über dem Hintergrund gestartet, dreht sie sich um die "
     "Mitte der Ansicht, solange diese auf dem Modell liegt; liegt sie auf leerem Raum, dreht sie "
     "sich um die Stelle, an der du zuletzt skulptiert hast (falls im Blickfeld) oder die Mitte des "
     "Modells, damit das Modell an Ort und Stelle bleibt. In jedem Tastenstil."},
    {"Frame last stroke", "Letzten Strich einpassen"},
    {"Move in on where you last sculpted (no key by default: bind one in Preferences > Hotkeys). The view keeps its angle; Frame fits the whole model.",
     "Heranfahren an die Stelle, an der du zuletzt skulptiert hast (standardmäßig keine Taste: weise "
     "eine unter Voreinstellungen > Hotkeys zu). Die Ansicht behält ihren Winkel; Einpassen passt das "
     "gesamte Modell ein."},
    {"Mouse orbit speed", "Maus-Orbit-Geschwindigkeit"},
    {"How far the view turns for each pixel a mouse or trackpad rotation drag moves, in every key style. 1x is the usual turn; lower it if the view spins too fast. The pen has its own View speed in Preferences > Tablet.", "Wie weit sich die Ansicht für jedes Pixel dreht, das eine Maus- oder Trackpad-Drehbewegung "
     "zurücklegt, in jedem Tastenstil. 1x ist die normale Drehung; verringere sie, wenn sich die "
     "Ansicht zu schnell dreht. Der Stift hat seine eigene Ansichtsgeschwindigkeit unter "
     "Voreinstellungen > Tablet."},
    {"Fullscreen", "Vollbild"},
    {"Gradient", "Verlauf"},
    {"Flat Colour", "Flache Farbe"},
    {"Background colour", "Hintergrundfarbe"},
    {"Flat", "Flach"},
    {"Load Lit Sphere", "Lit Sphere laden"},
    {"Material picker", "Material-Pipette"},
    {"Material swatches", "Material-Farbfelder"},
    {"Tick a channel to paint more than colour", "Aktiviere einen Kanal, um mehr als Farbe zu malen"},
    {"Set the brush's colour, roughness and metallic at once, and make it paint those channels (adding roughness and metallic to the texture if it lacks them).", "Lege Farbe, Roughness und Metallic des Pinsels gleichzeitig fest und lasse ihn diese Kanäle "
     "malen (Roughness und Metallic werden der Textur hinzugefügt, falls sie fehlen)."},
    {"The greyed channels are not on the texture yet: tick one to add it and paint it. Tool > Texture Image > Material Channels lists them too, and is where a channel is taken off again.", "Die ausgegrauten Kanäle sind noch nicht auf der Textur: Aktiviere einen, um ihn hinzuzufügen "
     "und zu malen. Werkzeug > Texturbild > Materialkanäle listet sie ebenfalls auf und dort wird ein "
     "Kanal wieder entfernt."},

    // --- Script ---
    {"Console", "Konsole"},
    {"Run script file", "Skriptdatei ausführen"},
    {"Copy session as script", "Sitzung als Skript kopieren"},
    {"Clear console", "Konsole leeren"},
    {"Close the console", "Konsole schließen"},
    {"Every action is a script command: run them with --script \"subdivide; remesh resolution=200\" or the "
     "sculptforge-cli tool.",
     "Jede Aktion ist ein Skriptbefehl: Führe sie mit --script \"subdivide; remesh resolution=200\" "
     "oder dem Werkzeug sculptforge-cli aus."},

    // --- Stroke ---
    {"Continuous", "Kontinuierlich"},
    {"Stroke picker", "Strich-Auswahl"},
    {"Lazy radius", "Lazy-Radius"},

    // --- Tool: header, Parts ---
    {"tris", "tris"},
    {"Append", "Anhängen"},
    {"Append as Part", "Als Teil anhängen"},
    {"Add a new Part beside the model", "Neues Teil neben dem Modell hinzufügen"},
    {"Insert on the model", "Auf dem Modell einfügen"},
    {"Duplicate", "Duplizieren"},
    {"Rename", "Umbenennen"},
    {"Delete", "Löschen"},
    {"Move up", "Nach oben verschieben"},
    {"Move down", "Nach unten verschieben"},
    {"Drag between rows to move it, onto a folder to put it inside", "Zwischen Zeilen ziehen zum Verschieben, auf einen Ordner ziehen zum Hineinlegen"},
    {"Move %s above %s", "%s über %s verschieben"},
    {"Move %s below %s", "%s unter %s verschieben"},
    {"Move %s into %s", "%s in %s verschieben"},
    {"Move up the list", "In der Liste nach oben verschieben"},
    {"Move down the list", "In der Liste nach unten verschieben"},
    {"Merge down", "Nach unten vereinen"},
    {"Merge the active Part with the one below it", "Aktives Teil mit dem darunterliegenden zusammenführen"},
    {"Merge visible", "Sichtbare vereinen"},
    {"Skeleton", "Skelett"},
    {"Pose joints", "Gelenke posieren"},
    {"Show joints", "Gelenke zeigen"},
    {"Symmetry follows bind pose", "Symmetrie folgt der Bind-Pose"},
    {"While the Part is posed, a mirrored stroke lands where the other side is in the bind pose (the other arm, the other side of a leaning chest), not across the world plane", "Wenn das Teil posiert ist, landet ein gespiegelter Strich dort, wo sich die andere Seite in der Bind-Pose befindet (der andere Arm, die andere Seite eines geneigten Brustkorbs), nicht an der Weltebene gespiegelt"},
    {"Reset pose", "Pose zurücksetzen"},
    {"Rest pose", "Ruhepose"},
    {"Save pose...", "Pose speichern..."},
    {"Load pose...", "Pose laden..."},
    {"Apply as Part", "Als Teil anwenden"},
    {"Remove skeleton", "Skelett entfernen"},
    {"Click a joint in the view and turn it with the gizmo's rings; X symmetry turns the other side too", "In der Ansicht auf ein Gelenk klicken und es mit den Ringen des Gizmos drehen; X-Symmetrie dreht die andere Seite mit"},
    {"Back to the bind pose the mesh was made in", "Zurück zur Bind-Pose, in der das Mesh erstellt wurde"},
    {"The rest pose the file gives the skeleton", "Die Ruhepose, die die Datei dem Skelett vorgibt"},
    {"A copy of the posed Part as a new Part; this one keeps its skeleton and pose", "Eine Kopie des posierten Teils als neues Teil; dieses behält sein Skelett und seine Pose"},
    {"Take the skeleton off; the mesh stays as posed", "Entfernt das Skelett; das Mesh bleibt in der aktuellen Pose"},
    {"The skeleton's weights fit another version of this mesh (before a remesh or at another level).", "Die Gewichte des Skeletts passen zu einer anderen Version dieses Meshs (vor einem Remesh oder auf einer anderen Stufe)."},
    {"Pose all Parts", "Alle Teile posieren"},
    {"A-pose", "A-Pose"},
    {"Drag a joint to turn it about the joint it grows from: everything growing from it comes along and keeps its shape, and every link keeps its length. Shift+drag twists it about its link. Drag the root to move the whole figure (Shift: turn it). Symmetry poses the left and right twin together.", "Ziehe an einem Gelenk, um es um das übergeordnete Gelenk zu drehen: Alles, was daran hängt, bewegt sich mit und behält seine Form, und jedes Verbindungsstück behält seine Länge. Shift+Ziehen dreht es um seine Achse. Ziehe an der Wurzel, um die ganze Figur zu verschieben (Shift: drehen). Symmetrie posiert linkes und rechtes Gegenstück gemeinsam."},
    {"Fist", "Faust"},
    {"Insert a posable adult figure, 7.5 heads tall, between the male and female builds. Drag its joints in Pose mode, pick a starter pose, then Make Mesh to sculpt it.", "Fügt eine posierbare Erwachsenenfigur mit 7.5 Kopfhöhen zwischen männlicher und weiblicher Statur ein. Ziehe ihre Gelenke im Pose-Modus, wähle eine Startpose und nutze Make Mesh zum Modellieren."},
    {"Insert a posable adult man, 7.75 heads tall, with broad shoulders and narrow hips.", "Fügt einen posierbaren erwachsenen Mann mit 7.75 Kopfhöhen, breiten Schultern und schmalen Hüften ein."},
    {"Insert a posable adult woman, 7.25 heads tall, with wider hips and a narrower waist.", "Fügt eine posierbare erwachsene Frau mit 7.25 Kopfhöhen, breiteren Hüften und schmalerer Taille ein."},
    {"Insert a posable four-legged animal: spine, neck, head, ears, a three-joint tail and four legs down to the paws.", "Fügt ein posierbares vierbeiniges Tier ein: Wirbelsäule, Hals, Kopf, Ohren, ein dreigliedriger Schwanz und vier Beine bis zu den Pfoten."},
    {"Insert a posable head on its neck: skull, brow, a jaw that opens, chin, nose and ears.", "Einen posierbaren Kopf auf seinem Hals einfügen: Schädel, Brauenbogen, ein sich öffnender Kiefer, Kinn, Nase und Ohren."},
    {"Insert a posable perching bird with folded wings, a tail and three toes forward and one back.", "Fügt einen posierbaren Sitzvogel mit angelegten Flügeln, Schwanz sowie drei Zehen nach vorn und einer nach hinten ein."},
    {"Insert a posable right hand: a wrist, a palm and three joints per finger and thumb (poses: Open, Fist, Point).", "Fügt eine posierbare rechte Hand ein: Handgelenk, Handfläche und je drei Gelenke pro Finger und Daumen (Posen: Offen, Faust, Zeigen)."},
    {"Joint", "Gelenk"},
    {"Mannequin: Adult Body (Female)", "Gliederpuppe: Erwachsenenkörper (Weiblich)"},
    {"Mannequin: Adult Body (Male)", "Gliederpuppe: Erwachsenenkörper (Männlich)"},
    {"Mannequin: Adult Body (Neutral)", "Gliederpuppe: Erwachsenenkörper (Neutral)"},
    {"Mannequin: Bird", "Gliederpuppe: Vogel"},
    {"Mannequin: Four-legged Animal", "Gliederpuppe: Vierbeiner"},
    {"Mannequin: Hand", "Gliederpuppe: Hand"},
    {"Mannequin: Head", "Gliederpuppe: Kopf"},
    {"Mannequins...", "Gliederpuppen..."},
    {"No poses yet: Save Pose adds one.", "Noch keine Posen: Pose speichern fügt eine hinzu."},
    {"Point", "Zeigen"},
    {"Pose", "Pose"},
    {"Pose list", "Posenliste"},
    {"Pose mode turns any sphere about its parent. Mannequins also have named joints and poses.", "Der Pose-Modus dreht jede Kugel um ihr übergeordnetes Element. Gliederpuppen haben zudem benannte Gelenke und Posen."},
    {"Pose name", "Posenname"},
    {"Put the figure in the pose picked beside it, as one undo step.", "Versetzt die Figur in einem Rückgängig-Schritt in die daneben gewählte Pose."},
    {"Ready-made posable figures (adult bodies, a hand, a head, a four-legged animal, a bird) in the Library: double-click one to add it as a Forge Sphere Part, pose it, then Make Mesh.", "Fertige posierbare Figuren (Erwachsenenkörper, eine Hand, ein Kopf, ein Vierbeiner, ein Vogel) in der Library: Doppelklicke eine, um sie als Forge Sphere-Teil hinzuzufügen, posiere sie und nutze dann Make Mesh."},
    {"Save Pose", "Pose speichern"},
    {"Save the figure's pose under the name beside it, in the library's Poses folder. It shows in the pose list for this and every figure of the same kind.", "Speichert die Pose der Figur unter dem Namen daneben im Ordner Poses der Library. Sie erscheint in der Posenliste für diese und jede Figur derselben Art."},
    {"Sitting", "Sitzend"},
    {"Standing", "Stehend"},
    {"T-pose", "T-Pose"},
    {"The starter poses for this figure, then the poses saved in the library's Poses folder. Apply turns every joint the pose names; link lengths stay, so a pose fits every figure of its kind.", "Die Startposen für diese Figur, gefolgt von den im Ordner Poses der Library gespeicherten Posen. Anwenden dreht jedes in der Pose benannte Gelenk; die Verbindungslängen bleiben erhalten, sodass eine Pose zu jeder Figur ihrer Art passt."},
    {"Walking", "Gehend"},
    {"Apply Pose", "Pose anwenden"},
    {"Cancel Pose", "Pose abbrechen"},
    {"Keep posing", "Weiter posieren"},
    {"Drop the pose and show the Parts as they were. Ctrl+Z brings the pose back", "Pose verwerfen und die Teile wie vorher zeigen. Ctrl+Z holt die Pose zurück"},
    {"Pose Mesh: up to %s triangles", "Pose Mesh: bis zu %s Dreiecke"},
    {"Pose Mesh size", "Pose-Mesh-Größe"},
    {"The most triangles the Pose Mesh uses: fewer is lighter to pose, more keeps small Parts' detail. Parts smaller than their share keep their own.", "Die höchste Dreiecksanzahl des Pose Mesh: weniger lässt sich leichter posen, mehr erhält die Details kleiner Teile. Teile, die kleiner als ihr Anteil sind, behalten ihre eigenen Dreiecke."},
    {"Give every Part the Pose Mesh's moves at full resolution, as one undo step", "Jedem Teil die Bewegungen des Pose Mesh bei voller Auflösung als einen Rückgängig-Schritt zuweisen"},
    {"Give every Part the Pose Mesh's moves at full resolution, as one undo step, and remove the Pose Mesh.", "Jedem Teil die Bewegungen des Pose Mesh bei voller Auflösung als einen Rückgängig-Schritt "
     "zuweisen und das Pose Mesh entfernen."},
    {"Merge the visible Parts into one light Pose Mesh and pose it with the Gizmo and masks; Apply Pose gives every Part the pose at full resolution.", "Die sichtbaren Teile zu einem leichten Pose Mesh zusammenführen und mit dem Gizmo und Masken "
     "posieren; Pose anwenden überträgt jedem Teil die Pose bei voller Auflösung."},
    {"Pose the visible Parts together on one light Pose Mesh with the Gizmo and masks, then Apply Pose", "Die sichtbaren Teile zusammen auf einem leichten Pose Mesh mit dem Gizmo und Masken posieren, "
     "dann Pose anwenden"},
    {"Remove the Pose Mesh and show the Parts again; nothing changes.", "Das Pose Mesh entfernen und die Teile wieder anzeigen; nichts ändert sich."},
    {"Split parts", "Teile trennen"},
    {"Split groups", "Gruppen trennen"},
    {"One Part per disconnected piece. This can't be undone.", "Ein Teil pro getrenntem Stück. Das lässt sich nicht rückgängig machen."},
    {"One Part per face group. This can't be undone.", "Ein Teil pro Flächengruppe. Das lässt sich nicht rückgängig machen."},
    {"Alt+click a Part to select it", "Alt+Klick auf ein Teil, um es auszuwählen"},
    {"Arrows outside", "Pfeile außen"},
    {"All mode: the move arrows' heads stand outside the rings, at the end of each axis, instead of inside them (off by default). Grabbing follows what is drawn.",
     "Modus Alle: Die Spitzen der Verschieben-Pfeile stehen am Ende jeder Achse außerhalb der Ringe statt innerhalb (standardmäßig aus). Gegriffen wird, was gezeichnet ist."},
    {"All Parts", "Alle Teile"},
    {"Exit Solo", "Solo beenden"},
    {"Solo", "Solo"},
    {"Sphere", "Kugel"},
    {"Cube", "Würfel"},
    {"Plane", "Ebene"},
    {"From file", "Aus Datei"},
    {"Active Part's copy", "Kopie des aktiven Teils"},
    {"Insert set from file...", "Set aus Datei einfügen..."},
    {"Insert set from folder...", "Set aus Ordner einfügen..."},
    {"Insert", "Einfügen"},
    {"Insert set...", "Set einfügen..."},
    {"Eyes", "Augen"},
    {"Ears and fins", "Ohren und Flossen"},
    {"Hard-surface bits", "Hard-Surface-Teile"},
    {"Original eyes to build on: round, slit, lidded, bulging and compound eyes and an eye on a stalk", "Originalaugen als Basis: runde Augen, Schlitzaugen, Augen mit Lidern, hervorstehende Augen, Facettenaugen und ein Stielauge"},
    {"Original ears and fins to build on: pointed, round, cat and bat ears, a frill and a dorsal fin", "Originale Ohren und Flossen als Basis: spitze, runde, Katzen- und Fledermausohren, eine Halskrause und eine Rückenflosse"},
    {"Original hard-surface parts to kitbash with: hex bolt, rivet, gear, pipe elbow, vent and piston", "Originale Hard-Surface-Teile zum Kitbashen: Sechskantschraube, Niete, Zahnrad, Rohrbogen, Lüftungsgitter und Kolben"},
    {"Round eye", "Rundes Auge"},
    {"Slit eye", "Schlitzauge"},
    {"Lidded eye", "Auge mit Lidern"},
    {"Eye stalk", "Stielauge"},
    {"Bulging eye", "Hervorstehendes Auge"},
    {"Compound eye", "Facettenauge"},
    {"Pointed ear", "Spitzes Ohr"},
    {"Round ear", "Rundes Ohr"},
    {"Cat ear", "Katzenohr"},
    {"Bat ear", "Fledermausohr"},
    {"Frill", "Halskrause"},
    {"Dorsal fin", "Rückenflosse"},
    {"Hex bolt", "Sechskantschraube"},
    {"Rivet", "Niete"},
    {"Pipe elbow", "Rohrbogen"},
    {"Vent", "Lüftungsgitter"},
    {"Piston", "Kolben"},
    {"Symmetry is on, but this Part is off the mirror plane, so strokes won't mirror where you expect.", "Symmetrie ist aktiv, aber dieses Teil liegt neben der Spiegelebene, sodass Striche nicht wie erwartet gespiegelt werden."},
    {"A Part off the symmetry plane", "Ein Teil neben der Symmetrieebene"},
    {"Creature bones", "Kreaturenknochen"},
    {"Skull", "Schädel"},
    {"Anvil", "Amboss"},
    {"Hide View Figure", "Ansichtsfigur ausblenden"},
    {"Show View Figure", "Ansichtsfigur einblenden"},
    {"Planar head", "Flächenkopf"},
    {"View Figure: a head of flat planes, made in SculptForge.", "Ansichtsfigur: ein Kopf aus flachen Flächen, in SculptForge gemacht."},
    {"View Figure: show the small head in the corner again.", "Ansichtsfigur: zeigt den kleinen Kopf in der Ecke wieder an."},
    {"Jaw", "Kiefer"},
    {"Fang", "Fangzahn"},
    {"Blade tooth", "Reißzahn"},
    {"Swept horn", "Geschwungenes Horn"},
    {"Spiral horn", "Spiralhorn"},
    {"Claw", "Klaue"},
    {"Vertebra", "Wirbel"},
    {"Tail vertebrae", "Schwanzwirbel"},
    {"Rib", "Rippe"},
    {"Limb bone", "Gliedmaßenknochen"},
    {"Wing bone", "Flügelknochen"},
    {"Wing finger", "Flügelfinger"},
    {"Original creature bones to build on: skull, jaw, teeth, horns, spine, ribs, limb and wing bones, claws and tail", "Originale Kreaturenknochen zum Weiterbauen: Schädel, Kiefer, Zähne, Hörner, Wirbelsäule, "
     "Rippen, Gliedmaßen- und Flügelknochen, Klauen und Schwanz"},
    {"A model file with several objects: insert them one at a time", "Eine Modelldatei mit mehreren Objekten: Füge sie nacheinander ein"},
    {"A folder of .obj, .ply or .glb files: insert them one at a time", "Ein Ordner mit .obj-, .ply- oder .glb-Dateien: Füge sie nacheinander ein"},
    {"Insert set", "Set einfügen"},
    {"[ / ] previous / next   Esc stops", "[ / ] vorheriges / nächstes   Esc stoppt"},
    {"Oldest undo step removed to free memory", "Ältester Rückgängig-Schritt entfernt, um Speicher freizugeben"},
    {"Undo memory was full: the oldest steps were removed, and Ctrl+Z can't bring the last pose back any more", "Der Rückgängig-Speicher war voll: Die ältesten Schritte wurden entfernt, und Strg+Z kann die letzte Pose nicht mehr zurückholen"},
    {"Oldest %d undo steps removed to free memory", "Älteste %d Rückgängig-Schritte entfernt, um Speicher freizugeben"},
    {"The last step alone is over the undo budget, so it is kept", "Der letzte Schritt allein ist über dem Rückgängig-Budget und wird daher behalten"},
    {"Not enough GPU memory to show every Part: hide some or step down a subdivision level.",
     "Nicht genügend GPU-Speicher, um jedes Teil anzuzeigen: Blende einige aus oder reduziere eine "
     "Unterteilungsstufe."},
    {"%s\n%zu vertices, %zu triangles%s%s%s%s\nClick to select, double-click to rename", "%s\n%zu Vertices, %zu Dreiecke%s%s%s%s\nKlicken zum Auswählen, Doppelklicken zum Umbenennen"},
    {"\nLinked: %d Parts share this mesh", "\nVerknüpft: %d Teile teilen sich dieses Netz"},
    {"Linked Duplicate", "Verknüpfte Kopie"},
    {"Make Unique", "Eindeutig machen"},
    {"A copy that shares the active Part's mesh, beside it: sculpt, paint or mask any of them and all change. Move each with the Gizmo; Make Unique gives one its own mesh again. Hundreds of copies cost about one mesh.",
     "Eine Kopie neben dem aktiven Teil, die dessen Netz teilt: Skulptiere, male oder maskiere eines "
     "davon, und alle ändern sich. Bewege jedes mit dem Gizmo; Eindeutig machen gibt einem wieder "
     "sein eigenes Netz. Hunderte Kopien kosten etwa so viel wie ein Netz."},
    {"Give the active linked Part its own copy of the mesh: it stays where it is and no longer changes with the others.",
     "Gib dem aktiven verknüpften Teil eine eigene Kopie des Netzes: Es bleibt, wo es ist, und ändert "
     "sich nicht mehr mit den anderen."},
    {"Extract", "Extract"},
    {"Accept", "Akzeptieren"},
    {"Double", "Doppelt"},
    {"Thickness %.3f", "Dicke %.3f"},
    {"Both Sides", "Beide Seiten"},
    {"Axis", "Achse"},
    {"The shape's axis: up (Y), or along X or Z", "Die Achse der Form: nach oben (Y) oder entlang X oder Z"},
    {"Low-poly (Polygon mode)", "Low-Poly (Polygon-Modus)"},
    {"Place at origin", "Am Ursprung platzieren"},
    {"New Parts land with the centre of their box on the world origin (0, 0, 0), so symmetry works at once; off: beside the visible model, on +X.",
     "Neue Teile landen mit der Mitte ihrer Box auf dem Weltursprung (0, 0, 0), sodass die Symmetrie sofort funktioniert; aus: neben dem sichtbaren Modell, auf +X."},
    {"Show hidden selection", "Verborgene Auswahl anzeigen"},
    {"Draw the selected points, edges and faces on the far side of the model too, dimmer than the visible ones.",
     "Ausgewählte Punkte, Kanten und Flächen auch auf der abgewandten Seite des Modells zeichnen, "
     "dunkler als die sichtbaren."},
    {"New primitives come as a low-poly cage (12 segments, 1 ring, a 1-cell cube) for Polygon mode; off: the dense sculpting mesh. The settings stay editable below the list until you sculpt.", "Neue Grundkörper entstehen als Low-Poly-Käfig (12 Segmente, 1 Ring, ein 1-Zellen-Würfel) für "
     "den Polygon-Modus; aus: das dichte Skulptiernetz. Die Einstellungen bleiben unterhalb der Liste "
     "bearbeitbar, bis du skulptierst."},
    {"Primitive", "Grundkörper"},
    {"This Part is still the primitive Append made: change its segments, rings, caps, radius or height here and it is built again (one undo step each). Sculpting, remeshing or editing its faces turns it into an ordinary mesh and the settings go; undo brings them back. Moving it whole with the Gizmo keeps them.", "Dieses Teil ist noch der durch Anhängen erstellte Grundkörper: Ändere seine Segmente, Ringe, "
     "Kappen, den Radius oder die Höhe hier, und er wird neu aufgebaut (jeweils ein "
     "Rückgängig-Schritt). Skulptieren, Neuvernetzen oder Bearbeiten seiner Flächen macht daraus ein "
     "gewöhnliches Netz und die Einstellungen verschwinden; Rückgängig bringt sie zurück. Wird er als "
     "Ganzes mit dem Gizmo verschoben, bleiben sie erhalten."},
    {"Dense", "Dicht"},
    {"The low-poly cage for Polygon mode", "Der Low-Poly-Käfig für den Polygon-Modus"},
    {"The dense mesh for sculpting", "Das dichte Netz zum Skulptieren"},
    {"Segments %d", "Segmente %d"},
    {"Cells %d", "Zellen %d"},
    {"Subdivisions %d", "Unterteilungen %d"},
    {"Rings %d", "Ringe %d"},
    {"Cap rings %d", "Kappenringe %d"},
    {"0: open ends; 1: a fan; more: rings of quads, then a fan", "0: offene Enden; 1: ein Fächer; mehr: Quad-Ringe, dann ein Fächer"},
    {"Quad caps", "Quad-Kappen"},
    {"Caps as an all-quad grid with no pole (segments become a multiple of 4)", "Kappen als reines Quad-Gitter ohne Pol (Segmente werden zu einem Vielfachen von 4)"},
    {"Radius %.2f", "Radius %.2f"},
    {"Top radius %.2f", "Oberer Radius %.2f"},
    {"Tube radius %.2f", "Röhrenradius %.2f"},
    {"Inner radius %.2f", "Innenradius %.2f"},
    {"1: a fan; more: rings of quads, then a fan", "1: Fächer; mehr: Ringe aus Quads, dann Fächer"},
    {"Arch", "Bogen"},
    {"Bevel steps %d", "Fasenschritte %d"},
    {"Bowl", "Schale"},
    {"Capsule", "Kapsel"},
    {"Chain Link", "Kettenglied"},
    {"L-Beam", "L-Profil"},
    {"Top size %.2f", "Obere Größe %.2f"},
    {"U-Channel", "U-Profil"},
    {"Coil", "Spiralfeder"},
    {"Cone", "Kegel"},
    {"Curves", "Kurven"},
    {"Cylinder", "Zylinder"},
    {"Dome", "Kuppel"},
    {"Egg", "Ei"},
    {"Gear", "Zahnrad"},
    {"Hard surface", "Hard-Surface"},
    {"Hole %.2f", "Loch %.2f"},
    {"I-Beam", "I-Träger"},
    {"Icosphere", "Ikosphäre"},
    {"Knot", "Knoten"},
    {"Legs %.2f", "Pfeiler %.2f"},
    {"Loops %d", "Schleifen %d"},
    {"Pipe", "Rohr"},
    {"Prism", "Prisma"},
    {"Quad Sphere", "Quad-Kugel"},
    {"Rounded Box", "Abgerundete Box"},
    {"Rounded Cylinder", "Abgerundeter Zylinder"},
    {"Sides %d", "Seiten %d"},
    {"Stairs", "Treppe"},
    {"Star", "Stern"},
    {"Tapered Box", "Verjüngte Box"},
    {"Teeth %d", "Zähne %d"},
    {"Thread depth %.2f", "Gewindetiefe %.2f"},
    {"Threaded Rod", "Gewindestange"},
    {"Tooth depth %.2f", "Zahntiefe %.2f"},
    {"Torus", "Torus"},
    {"Turns %d", "Windungen %d"},
    {"Twists %d", "Verdrehungen %d"},
    {"Wire radius %.2f", "Drahtradius %.2f"},
    {"Solidify", "Solidify"},
    {"Centred", "Zentriert"},
    {"Give a flat, single-sided Part thickness in place: a back pushed along the normals by Thickness, joined by a rim of quads along every open edge, one closed mesh. For a Plane, or an Extract made with Thickness 0.", "Einem flachen, einseitigen Teil an Ort und Stelle Dicke verleihen: eine entlang der Normalen um "
     "Dicke verschobene Rückseite, verbunden durch einen Quad-Rand entlang jeder offenen Kante, ein "
     "geschlossenes Netz. Für eine Ebene oder ein mit Dicke 0 erstelltes Extract."},
    {"Solidify centres the thickness on the surface, half in front and half behind, instead of all behind it.", "Solidify zentriert die Dicke auf der Oberfläche, je zur Hälfte davor und dahinter, statt "
     "vollständig dahinter."},
    {"Thickness Solidify adds, as a fraction of the Part's size (0.03 is 3%). Positive grows behind the surface, negative in front of it.", "Dicke, die Solidify hinzufügt, als Bruchteil der Größe des Teils (0.03 ist 3%). Positiv wächst "
     "hinter der Oberfläche, negativ davor."},
    {"Project Detail", "Project Detail"},
    {"Dist", "Abstand"},

    // --- Geometry ---
    {"Subdivide", "Unterteilen"},
    {"Subdivide (removes levels)", "Unterteilen (entfernt Stufen)"},
    {"Symmetry", "Symmetrie"},
    {"Levels", "Stufen"},
    {"Cleanup", "Bereinigen"},
    {"Resolution (no levels)", "Auflösung (keine Stufen)"},
    {"No subdivision levels - Add Level adds them", "Keine Stufen - Hinzufügen erstellt sie"},
    {"Remove levels %d to %d and the detail sculpted on them?", "Stufen %d bis %d und die darauf skulptierten Details entfernen?"},
    {"Remove levels 1 to %d? Level %d becomes the base mesh.", "Stufen 1 bis %d entfernen? Stufe %d wird zum Basisnetz."},
    {"Add Level", "Stufe hinzufügen"},
    {"Micro Detail", "Mikrodetail"},
    {"Subdivide and Remove Levels", "Unterteilen und Stufen entfernen"},
    {"Freeze Levels and Proceed", "Freeze Levels und fortfahren"},
    {"%d levels frozen (detail kept)", "%d Stufen eingefroren (Details erhalten)"},
    {"With Freeze Levels and Proceed, the detail is kept: Unfreeze Levels puts it back on new levels afterwards.", "Mit Freeze Levels und fortfahren bleiben die Details erhalten: Unfreeze Levels überträgt sie danach wieder auf neue Stufen."},
    {"Keep the sculpted detail aside and turn the level shown into a plain mesh (step to Level 1 for the base cage), so you can remesh it or edit its polygons. Unfreeze Levels then adds levels again and puts the detail back on them.", "Legt die skulptierten Details beiseite und wandelt die angezeigte Stufe in ein einfaches Mesh um (für den Basis-Käfig zu Stufe 1 wechseln), um ein Remesh durchzuführen oder die Polygone zu bearbeiten. Unfreeze Levels fügt danach wieder Stufen hinzu und überträgt die Details wieder darauf."},
    {"Freeze Levels", "Freeze Levels"},
    {"Unfreeze Levels", "Unfreeze Levels"},
    {"Proceed", "Fortfahren"},
    {"This Part has %d subdivision level, and %s works on one plain mesh.", "Dieses Teil hat %d Unterteilungsstufe, und %s arbeitet auf einem einzelnen einfachen Mesh."},
    {"This Part has %d subdivision levels, and %s works on one plain mesh.", "Dieses Teil hat %d Unterteilungsstufen, und %s arbeitet auf einem einzelnen einfachen Mesh."},
    {"With Proceed, %s works on the level shown and the levels go (Undo brings them back).", "Mit Fortfahren arbeitet %s auf der angezeigten Stufe und die Stufen gehen verloren (Rückgängig holt sie zurück)."},
    {"Add levels to the edited base until it is as fine as before Freeze Levels, and put the frozen detail back on them (the lower levels follow). New forms far from the old surface stay smooth.", "Der bearbeiteten Basis Stufen hinzufügen, bis sie so fein ist wie vor Freeze Levels, und die eingefrorenen Details wieder darauf übertragen (die unteren Stufen folgen). Neue Formen weit entfernt von der alten Oberfläche bleiben glatt."},
    {"This drops %d subdivision level. %s keeps the level shown as one plain mesh.", "Dies verwirft %d Unterteilungsstufe. %s behält die angezeigte Stufe als einfaches Netz bei."},
    {"This drops %d subdivision levels. %s keeps the level shown as one plain mesh.", "Dies verwirft %d Unterteilungsstufen. %s behält die angezeigte Stufe als einfaches Netz bei."},
    {"Undo brings the levels back.", "Rückgängig bringt die Stufen zurück."},
    {"Lower Level", "Niedrigere Stufe"},
    {"Higher Level", "Höhere Stufe"},
    {"Remove Below", "Darunter entfernen"},
    {"Remove Above", "Darüber entfernen"},
    {"Rebuild Lower Levels", "Untere Stufen neu aufbauen"},
    {"Add Micro", "Mikro hinzufügen"},
    {"Delete Micro", "Mikro löschen"},
    {"Bake Micro", "Bake Mikro"},
    {"Micro Surface Noise", "Mikro-Oberflächenrauschen"},
    {"Streamed: full detail loads where you look and sculpt", "Gestreamt: Volle Details laden dort, wo du hinsiehst und sculptest"},
    {"Focus Detail keeps this micro level in a .sfdetail file beside the project and loads full detail only where you look "
     "and sculpt. Keep the file with the project.",
     "Focus Detail behält diese Mikrostufe in einer .sfdetail-Datei neben dem Projekt und lädt volle "
     "Details nur dort, wo du hinsiehst und sculptest. Behalte die Datei beim Projekt."},
    {"Micro", "Mikro"},
    {"Level", "Stufe"},
    {"Decimate", "Dezimieren"},
    {"Keep", "Behalten"},
    {"Keep Face Groups", "Flächengruppen behalten"},
    {"Keep Masked", "Maskiertes behalten"},
    {"Follow Face Groups", "Flächengruppen folgen"},
    {"Keep Original", "Original behalten"},
    {"Keep Texture", "Textur behalten"},
    {"Reduce the triangle count while keeping the shape. Sculpt layers are kept.",
     "Dreiecksanzahl unter Beibehaltung der Form reduzieren. Sculptebenen bleiben erhalten."},
    {"Fraction of the triangles Decimate keeps.", "Anteil der Dreiecke, die Dezimieren behält."},
    {"Mirror", "Spiegeln"},
    {"Make Symmetric", "Symmetrisch machen"},
    {"Close Gaps", "Lücken schließen"},
    {"Fill holes", "Löcher füllen"},
    {"Remove Hidden", "Ausgeblendetes entfernen"},

    // --- Quad Remesh and Remesh ---
    {"Quad Remesh", "Quad Remesh"},
    {"Quad Remesh Guides", "Quad Remesh-Führungen"},
    {"Target Quads", "Ziel-Quads"},
    {"Size Variation", "Größenvariation"},
    {"Guide Strength", "Führungsstärke"},
    {"Guides", "Führungen"},
    {"Use Vertex Paint", "Mit Vertex-Malen"},
    {"Keep Hard Edges", "Harte Kanten behalten"},
    {"Fill Holes First", "Löcher zuerst füllen"},
    {"Fills the Part's open holes before remeshing, so the quads come out clean and watertight. Cracks are sewn, doubled points merged and loose triangles removed; the status line says what stayed open. Ignored with Keep Masked.", "Füllt die offenen Löcher des Teils vor dem Remeshen, damit die Quads sauber und wasserdicht werden. Risse werden vernäht, doppelte Punkte verschmolzen und lose Dreiecke entfernt; die Statuszeile nennt, was offen blieb. Wird mit Maskiertes behalten ignoriert."},
    {"Fuse Overlapping Pieces", "Überlappende Teile verschmelzen"},
    {"Pieces that cross or sit inside one another (a kitbash of overlapping shapes) first become one closed surface, so one click gives clean quads with no faces left inside. Pieces that touch nothing stay separate. Off: each piece is remeshed on its own.", "Teile, die sich überschneiden oder ineinander liegen (ein Kitbash überlappender Formen), werden zuerst zu einer geschlossenen Oberfläche verbunden, sodass mit einem Klick saubere Quads ohne innenliegende Flächen entstehen. Teile, die nichts berühren, bleiben getrennt. Aus: Jedes Teil wird einzeln remesht."},
    {"%zu overlapping pieces fused into one surface", "%zu überlappende Teile zu einer Oberfläche verschmolzen"},
    {"Quality Report", "Qualitätsbericht"},
    {"no curves", "keine Kurven"},
    {"%zu curves (%zu loops)", "%zu Kurven (%zu Schleifen)"},
    {"%zu polygons", "%zu Polygone"},
    {"%s: %zu quads in %.1f s", "%s: %zu Quads in %.1f s"},
    {"%zu piece(s) used the legacy method", "%zu Teil(e) nutzten die alte Methode"},
    {"Corners off square: %.1f deg mean, %.0f deg worst 1%%",
     "Ecken unrechtwinklig: %.1f deg Mittelwert, %.0f deg schlechteste 1%%"},
    {"Poles: %zu  (3 edges %zu, 5 edges %zu, other %zu)", "Pole: %zu  (3 Kanten %zu, 5 Kanten %zu, andere %zu)"},
    {"Distance to the sculpt: %.3f%% mean, %.2f%% max", "Abstand zum Sculpt: %.3f%% Mittelwert, %.2f%% max"},
    {"Resolution", "Auflösung"},
    {"Remeshing", "Remeshing"},
    {"Remesh after each stroke", "Nach jedem Strich neu vernetzen"},
    {"Remesh after each stroke: skipped, this Part has subdivision levels (a remesh would remove them). %s",
     "Nach jedem Strich neu vernetzen: übersprungen, dieses Teil hat Unterteilungsstufen (ein Remesh "
     "würde sie entfernen). %s"},
    {"Remesh after each stroke: skipped, this Part has sculpt layers (a remesh would remove them). %s",
     "Nach jedem Strich neu vernetzen: übersprungen, dieses Teil hat Sculptebenen (ein Remesh würde "
     "sie entfernen). %s"},
    {"%s remeshes it anyway.",
     "%s vernetzt es trotzdem neu."},
    {"Tool > Remesh > Remesh remeshes it anyway.",
     "Werkzeug > Remesh > Remesh vernetzt es trotzdem neu."},
    {"Cancel", "Abbrechen"},
    {"Stop the remesh; the Part stays as it is.", "Remesh stoppen; das Teil bleibt wie es ist."},
    {"Remesh for sculpting", "Remesh zum Sculpten"},

    // --- Masking ---
    {"Clear", "Löschen"},
    {"All", "Alle"},
    {"Blur", "Weichzeichnen"},
    {"Sharpen", "Schärfen"},
    {"Grow", "Erweitern"},
    {"Shrink", "Verkleinern"},
    {"By cavity", "Nach Vertiefung"},
    {"By face group", "Nach Flächengruppe"},
    {"By peaks", "Nach Spitzen"},
    {"By colour", "Nach Farbe"},
    {"By facing", "Nach Ausrichtung"},
    {"By border", "Nach Rand"},
    {"Shapes", "Formen"},
    {"Mask by", "Maskieren nach"},
    {"Adjust", "Anpassen"},
    {"Mask by options", "Optionen für Maskieren nach"},
    {"Face group %d", "Flächengruppe %d"},
    {"Passes", "Durchgänge"},
    {"Each blur widens %.1fx", "Jede Unschärfe weitet um %.1fx"},
    {"Each blur widens", "Jede Unschärfe weitet um"},
    {"Each Blur click in a row (within about 2 seconds, on the same mask) reaches this many times further than the click before: at 2x a few clicks go from a slightly soft edge to a very soft one. 1x blurs every click the same, as always. Big Parts cap the reach to stay quick.",
     "Jeder Unschärfe-Klick in Folge (innerhalb von etwa 2 Sekunden, auf derselben Maske) reicht so "
     "viel weiter als der Klick davor: Bei 2x gehen wenige Klicks von einer leicht weichen zu einer "
     "sehr weichen Kante. 1x verwischt jeden Klick gleich, wie immer. Große Teile begrenzen die "
     "Reichweite, damit es schnell bleibt."},
    {"Mask Strength", "Maskenstärke"},
    {"Threshold", "Schwellenwert"},
    {"Clear Mask", "Maske löschen"},
    {"Invert Mask", "Maske invertieren"},
    {"Mask All", "Alles maskieren"},
    {"Mask brush", "Maskenpinsel"},
    {"Unmask everything (Mask Pen: Ctrl + drag background)", "Alles demaskieren (Maskenstift: Ctrl + Hintergrund ziehen)"},
    {"Ctrl + click background", "Ctrl + Klick auf Hintergrund"},
    {"Mask creases and folds (replaces the mask; uses the mask strength)",
     "Falten und Fugen maskieren (ersetzt die Maske; nutzt die Maskenstärke)"},
    {"Mask one face group (replaces the mask)", "Flächengruppe maskieren (ersetzt)"},

    // --- Face Groups and Visibility ---
    {"By normals", "Nach Normalen"},
    {"By pieces", "Nach Teilen"},
    {"From mask", "Aus Maske"},
    {"Clear groups", "Gruppen löschen"},
    {"Angle", "Winkel"},
    {"Group from Mask", "Gruppe aus Maske"},
    {"Group by UVs", "Gruppieren nach UVs"},
    {"Masked triangles become a new group", "Maskierte Dreiecke werden eine neue Gruppe"},
    {"New group wherever the surface turns more than the angle",
     "Neue Gruppe, wo sich die Oberfläche stärker als der Winkel neigt"},
    {"One group per disconnected piece", "Eine Gruppe pro getrenntem Teil"},
    {"Visible face groups", "Sichtbare Flächengruppen"},
    {"Hide face group under cursor", "Flächengruppe unter Zeiger ausblenden"},
    {"Isolate face group under cursor", "Flächengruppe unter Zeiger isolieren"},
    {"Show only this", "Nur diese anzeigen"},
    {"Show all", "Alle anzeigen"},
    {"Unhide all", "Alle einblenden"},
    {"Invert visible", "Sichtbare invertieren"},
    {"Hide", "Ausblenden"},
    {"Show", "Anzeigen"},
    {"Ctrl+Shift+click a group to isolate it, +Alt to hide it, on the background to show all.\nCtrl+Shift+drag hides outside the rectangle, lasso or circle (Alt: inside).", "Ctrl+Shift+Klick auf eine Gruppe, um sie zu isolieren, +Alt zum Ausblenden, auf den "
     "Hintergrund, um alle anzuzeigen.\nCtrl+Shift+Ziehen blendet außerhalb von Rechteck, Lasso oder "
     "Kreis aus (Alt: innerhalb)."},

    // --- Layers, paint, texture ---
    {"New paint layer", "Neue Malebene"},
    {"Delete layer", "Ebene löschen"},
    {"Opacity", "Deckkraft"},
    {"Blend mode", "Mischmodus"},
    {"Texture", "Textur"},
    {"New Texture", "Neue Textur"},
    {"Import Texture", "Textur importieren"},
    {"Delete Texture", "Textur löschen"},
    {"Ignore vertex colour", "Vertex-Farbe ignorieren"},
    {"Leave the Part's vertex colours out while it has a texture. They multiply the texture's colour otherwise, so a texture baked from the vertex paint (Vertex Paint > Texture) looks twice as dark with the vertex paint still on. Off: as before. Saved in the project.",
     "Lässt die Vertex-Farben des Teils weg, solange es eine Textur hat. Andernfalls werden sie mit der Farbe der Textur multipliziert, sodass eine aus dem Vertex-Malen gebackene Textur (Vertex-Malen > Textur) bei noch aktivem Vertex-Malen doppelt so dunkel aussieht. Aus: wie bisher. Wird im Projekt gespeichert."},
    {"Vertex Paint > Texture", "Vertex-Malen > Textur"},
    {"Texture > Vertex Paint", "Textur > Vertex-Malen"},
    {"Texture size", "Texturgröße"},
    {"Auto UV", "Auto-UV"},
    {"Eyedropper", "Pipette"},
    {"Pick colour", "Farbe pipettieren"},
    {"Switch Color", "Farbe wechseln"},
    {"Main colour", "Hauptfarbe"},
    {"Second colour", "Zweitfarbe"},

    // --- Transform and the gizmo ---
    {"Gizmo", "Gizmo"},
    {"Front view", "Vorderansicht"},
    {"Back view", "Rückansicht"},
    {"Left view", "Ansicht von links"},
    {"Right view", "Ansicht von rechts"},
    // The orientation widget's sides (Draw > Camera > Corner gizmo; Top, Bottom, Front and Rear have entries elsewhere)
    {"Right", "Rechts"},
    {"Left", "Links"},
    {"Corner gizmo", "Eck-Gizmo"},
    {"Orientation", "Ausrichtung"},
    {"Corner gizmo: the X / Y / Z axes in the corner of the canvas. Click an end to look from that side, drag the disc "
     "to orbit.",
     "Eck-Gizmo: Die X- / Y- / Z-Achsen in der Ecke der Leinwand. Klicke auf ein Ende, um von dieser "
     "Seite zu blicken, ziehe die Scheibe zum Orbiten."},
    {"Corner gizmo: the orientation widget, the axes through a glass ball with a dot at each end. Click a dot to look from "
     "that side with a short move (the dot facing you again: the opposite side), drag it to orbit, double-click to frame "
     "the model.",
     "Eck-Gizmo: Das Ausrichtungs-Widget, die Achsen durch eine Glaskugel mit einem Punkt an jedem "
     "Ende. Klicke auf einen Punkt, um mit einer kurzen Bewegung von dieser Seite zu blicken (der "
     "Punkt zeigt wieder zu dir: die Gegenseite), ziehe daran zum Orbiten, doppelklicke, um das "
     "Modell einzupassen."},
    {"Position", "Position"},
    {"Top left", "Oben links"},
    {"Top right", "Oben rechts"},
    {"Position: the corner gizmo and the View Figure at the top left of the canvas.",
     "Position: Das Eck-Gizmo und die Ansichtsfigur oben links auf der Leinwand."},
    {"Position: the corner gizmo and the View Figure at the top right of the canvas.",
     "Position: Das Eck-Gizmo und die Ansichtsfigur oben rechts auf der Leinwand."},
    {"Corner gizmo: nothing in the corner of the canvas.", "Eck-Gizmo: Nichts in der Ecke der Leinwand."},
    {"Top view", "Draufsicht"},
    {"Bottom view", "Unteransicht"},
    {"Opposite side", "Gegenseite"},
    {"Orbit left", "Nach links orbiten"},
    {"Orbit right", "Nach rechts orbiten"},
    {"Orbit up", "Nach oben orbiten"},
    {"Orbit down", "Nach unten orbiten"},
    {"Zoom in", "Heranzoomen"},
    {"Zoom out", "Herauszoomen"},
    {"Orthographic", "Orthografisch"},
    {"Larger brush", "Größerer Pinsel"},
    {"Smaller brush", "Kleinerer Pinsel"},
    {"Pivot", "Drehpunkt"},

    // --- Preferences > Saving & Layouts ---
    {"Customize Shelves", "Leisten anpassen"},
    {"Save Preferences Now", "Voreinstellungen jetzt speichern"},
    {"Put back on the shelf: ", "Zurück auf die Leiste legen: "},

    // --- Preferences > Interface ---
    {"Language", "Sprache"},
    {"Language:", "Sprache:"},
    {"Change", "Ändern"},
    {"SculptForge is in %s.", "SculptForge ist auf %s."},
    {"Units", "Einheiten"},
    {"OBJ/PLY in", "OBJ/PLY in"},
    {"Part size", "Teilgröße"},
    {"Export size", "Exportgröße"},
    {"Active Part only", "Nur aktives Teil"},
    {"Exports write only the active Part (even if it is hidden), not every visible Part.",
     "Exporte schreiben nur das aktive Teil (auch wenn es ausgeblendet ist), nicht alle sichtbaren Teile."},
    {"The unit sizes show in: the brush size, the Part size in Tool and the export size in File. SculptForge works in metres; this only changes how sizes read.", "Die Einheitenmaße erscheinen bei: Pinselgröße, Teilgröße in Werkzeug und Exportgröße in Datei. "
     "SculptForge arbeitet in Metern; dies ändert nur die Anzeige der Größen."},
    {"OBJ and PLY files have no units. Their numbers are read in this unit (mm for most 3D printing files, m for Blender and game tools), and exporting OBJ or PLY writes them back in the unit they were opened with, so a part keeps its size. STL is always millimetres.", "OBJ- und PLY-Dateien haben keine Einheiten. Ihre Zahlen werden in dieser Einheit gelesen (mm "
     "für die meisten 3D-Druckdateien, m für Blender und Spielwerkzeuge), und der OBJ- oder "
     "PLY-Export schreibt sie in der Einheit zurück, mit der sie geöffnet wurden, damit ein Teil "
     "seine Größe behält. STL ist immer Millimeter."},
    {"The active Part's width x height x depth (X, Y, Z). The unit is set in Preferences > Interface > Units; STL exports write it in millimetres.", "Breite x Höhe x Tiefe (X, Y, Z) des aktiven Teils. Die Einheit wird in Voreinstellungen > "
     "Benutzeroberfläche > Einheiten festgelegt; STL-Exporte schreiben sie in Millimetern."},
    {"The language of menus, palettes, shelves and messages. Brush and tool names (Quad Remesh, Forge Spheres, "
     "Clay Block...) stay as they are.",
     "Die Sprache von Menüs, Paletten, Leisten und Meldungen. Pinsel- und Werkzeugnamen (Quad Remesh, "
     "Forge Spheres, Clay Block...) bleiben unverändert."},
    {"Ask before dropping subdivision levels", "Vor Stufenverlust nachfragen"},
    {"Subdivide, Voxel and Quad Remesh, Decimate, Delete Masked or Hidden, Split, Mirror, Make Symmetric and Merge by Distance remove the subdivision levels of a Part that has them. On: they ask first (Ctrl+Z brings the levels back). Off: they go straight through.",
     "Unterteilen, Voxel- und Quad Remesh, Dezimieren, Maskiertes oder Ausgeblendetes löschen, "
     "Teilen, Spiegeln, Symmetrisch machen und Nach Abstand zusammenführen entfernen die "
     "Unterteilungsstufen eines Teils, das welche hat. Ein: Sie fragen zuerst (Ctrl+Z bringt die "
     "Stufen zurück). Aus: Sie werden direkt ausgeführt."},
    {"Ctrl+hover help", "Ctrl+Hover-Hilfe"},
    {"Help box opacity", "Deckkraft der Hilfbox"},
    {"Tooltip delay", "Quickinfo-Verzögerung"},
    {"One sub-palette open", "Eine Unterpalette geöffnet"},
    {"Reduce motion", "Bewegung reduzieren"},
    {"Auto collapse left tray", "Linke Ablage auto-einklappen"},
    {"Auto collapse right tray", "Rechte Ablage auto-einklappen"},
    {"Palettes strictly A-Z", "Paletten strikt A-Z"},
    {"Left-handed layout", "Linkshänder-Layout"},
    {"Shelf tiles", "Leistenkacheln"},
    {"Interface size", "Größe der Oberfläche"},
    {"Smaller", "Kleiner"},
    {"Larger", "Größer"},
    {"The size of text and buttons, the same as Preferences > Interface > UI scale.", "Die Größe von Text und Schaltflächen, wie Voreinstellungen > Benutzeroberfläche > UI-Skalierung."},
    {"Click to show the tools", "Klicken, um die Werkzeuge zu zeigen"},
    {"Tap to show the tools", "Tippen, um die Werkzeuge zu zeigen"},
    {"Menu size", "Menügröße"},
    {"Menu size:", "Menügröße:"},
    {"Make the menus smaller or larger: Compact, Normal or Large (Preferences > Interface).",
     "Menüs kleiner oder größer machen: Kompakt, Normal oder Groß (Voreinstellungen > Benutzeroberfläche)."},
    {"Makes the shelves, tiles, text and spacing of the menus smaller or larger together: Compact 85%, Normal 100%, Large 120% (a phone tops out at 110%). Applied when you let the slider go. It adds to the UI scale below.",
     "Macht die Leisten, Kacheln, Texte und Abstände der Menüs gemeinsam kleiner oder größer: Kompakt 85%, Normal 100%, Groß 120% (ein Telefon kommt auf höchstens 110%). Wird übernommen, wenn Sie den Regler loslassen. Gilt zusätzlich zur UI-Skalierung darunter."},
    {"Swipe in from the edge to show the tools", "Vom Rand wischen, um die Werkzeuge zu zeigen"},
    {"UI scale", "UI-Skalierung"},
    {"Automatic", "Automatisch"},
    {"Rotation", "Drehung"},
    {"Free", "Frei"},
    {"Orbit lock",
     "Orbit-Sperre"},
    {"Y (turntable)",
     "Y (Drehteller)"},
    {"Rotation drags turn the view about the screen's axes and can roll it over the top (the default). "
     "Saved with the preferences.",
     "Dreh-Ziehgesten drehen die Ansicht um die Bildschirmachsen und können sie über Kopf rollen "
     "(Standard). Mit den Voreinstellungen gespeichert."},
    {"Rotation drags turn the view like a turntable: the model stays upright and turns about its vertical "
     "(Y) axis. Saved with the preferences.",
     "Dreh-Ziehgesten drehen die Ansicht wie ein Drehteller: Das Modell bleibt aufrecht und dreht "
     "sich um seine vertikale (Y-)Achse. Mit den Voreinstellungen gespeichert."},
    {"Rotation drags turn the view about the world X axis only (red): from the front, an up or down drag "
     "tips the model towards you or away. Shift still snaps to a side view; the axis gizmo shows the "
     "lock. Saved with the preferences.",
     "Dreh-Ziehgesten drehen die Ansicht nur um die Welt-X-Achse (rot): Von vorne kippt Ziehen nach "
     "oben oder unten das Modell zu dir hin oder weg. Shift rastet weiterhin in eine Seitenansicht "
     "ein; das Achsen-Gizmo zeigt die Sperre. Mit den Voreinstellungen gespeichert."},
    {"Rotation drags turn the view about the world Z axis only (blue): from the front, a drag around the "
     "middle turns the model like a wheel. Shift still snaps to a side view; the axis gizmo shows the "
     "lock. Saved with the preferences.",
     "Dreh-Ziehgesten drehen die Ansicht nur um die Welt-Z-Achse (blau): Von vorne dreht Ziehen um "
     "die Mitte das Modell wie ein Rad. Shift rastet weiterhin in eine Seitenansicht ein; das "
     "Achsen-Gizmo zeigt die Sperre. Mit den Voreinstellungen gespeichert."},
    {"Turntable", "Drehteller"},
    {"Camera notch", "Kamerakerbe"},
    {"Always reserve", "Immer reservieren"},
    {"Off", "Aus"},
    {"Hold Ctrl and point at any control to see what it does and its shortcut. Ctrl+Alt shows a command's scripting "
     "parameters.",
     "Halte Ctrl und zeige auf ein Steuerelement, um dessen Funktion und Tastenkürzel zu sehen. "
     "Ctrl+Alt zeigt die Skripting-Parameter eines Befehls."},
    {"How solid the Ctrl-help box is.", "Wie deckend die Ctrl-Hilfbox ist."},
    {"How long to point at an icon-only button (or a clipped label) before its name appears.",
     "Wie lange auf eine reine Symbol-Schaltfläche (oder eine abgeschnittene Beschriftung) gezeigt "
     "werden muss, bevor ihr Name erscheint."},
    {"Opening a sub-palette closes the others in that palette. Shift+click opens more than one.",
     "Das Öffnen einer Unterpalette schließt die anderen in dieser Palette. Shift+Klick öffnet mehr "
     "als eine."},
    {"Opening a palette in the left tray collapses the others when they would not fit.",
     "Das Öffnen einer Palette in der linken Ablage klappt die anderen ein, wenn sie nicht passen würden."},
    {"Opening a palette in the right tray collapses the others when they would not fit.",
     "Das Öffnen einer Palette in der rechten Ablage klappt die anderen ein, wenn sie nicht passen würden."},
    {"Mirror the shelves and trays: tools on the left, navigation on the right.",
     "Leisten und Ablagen spiegeln: Werkzeuge links, Navigation rechts."},
    {"How big the brush tiles on the bottom shelf are. Small leaves the most room for the model.",
     "Wie groß die Pinselkacheln auf der unteren Leiste sind. Klein lässt den meisten Platz für das "
     "Modell."},

    // --- Preferences > Input ---
    {"Style", "Stil"},
    {"Classic sculpting keys", "Klassische Sculpting-Tasten"},
    {"Ctrl-drag on the background zooms while nothing is masked. Rectangle Mask (Tool > Masking) or the Classic sculpting keys (Preferences > Input) draw a mask rectangle.",
     "Ctrl-Ziehen auf dem Hintergrund zoomt, solange nichts maskiert ist. Rectangle Mask (Werkzeug > Maskieren) oder Klassische Sculpting-Tasten (Voreinstellungen > Eingabe) zeichnen ein Maskenrechteck."},
    {"Blender", "Blender"},
    {"Maya", "Maya"},
    {"SculptForge", "SculptForge"},
    {"Emulate Numpad", "Ziffernblock emulieren"},
    {"Right click opens the Quick Menu", "Rechtsklick öffnet das Schnellmenü"},
    {"Hold Space and drag to move the camera", "Space + Ziehen: Kamera bewegen"},
    {"Start strokes off the model", "Striche abseits des Modells"},
    {"Sculpt: drag on the model. Turn: drag beside it. Zoom: pinch. Move: two fingers. Undo: the Undo button.",
     "Modellieren: auf dem Modell ziehen. Drehen: daneben ziehen. Zoom: Pinch. Verschieben: zwei Finger. Rückgängig: die Schaltfläche Rückgängig."},
    {"Sculpt: drag on the model. Turn: middle-drag. Zoom: wheel. Move: Shift+middle-drag. Undo: Ctrl+Z.",
     "Modellieren: auf dem Modell ziehen. Drehen: Mittelklick-Ziehen. Zoom: Mausrad. Verschieben: Umschalt+Mittelklick-Ziehen. Rückgängig: Strg+Z."},
    {"Sculpt: drag on the model. Turn: Alt+left-drag. Zoom: wheel. Move: Alt+middle-drag. Undo: Ctrl+Z.",
     "Modellieren: auf dem Modell ziehen. Drehen: Alt+Linksziehen. Zoom: Mausrad. Verschieben: Alt+Mittelklick-Ziehen. Rückgängig: Strg+Z."},
    {"Sculpt: drag on the model. Turn: right-drag. Zoom: wheel. Move: Alt+drag. Undo: Ctrl+Z.",
     "Modellieren: auf dem Modell ziehen. Drehen: Rechtsziehen. Zoom: Mausrad. Verschieben: Alt+Ziehen. Rückgängig: Strg+Z."},
    {"How to turn, zoom and undo",
     "So drehst, zoomst und machst du rückgängig"},
    {"Where are you starting from?",
     "Wo startest du?"},
    {"New to sculpting",
     "Neu beim Sculpting"},
    {"I've sculpted before",
     "Ich habe schon gesculptet"},
    {"Use the keys you know?",
     "Die Tasten verwenden, die du kennst?"},
    {"Blender keys",
     "Blender-Tasten"},
    {"Keep SculptForge keys",
     "SculptForge-Tasten behalten"},
    {"Keep the keys as they are. Preferences > Input changes them any time.",
     "Die Tasten so lassen. Voreinstellungen > Eingabe ändert sie jederzeit."},
    {"Same as New to sculpting. The question is not asked again; Preferences > Interface > Starting point changes it.",
     "Wie Neu beim Sculpting. Die Frage kommt nicht wieder; Voreinstellungen > Benutzeroberfläche > Einstieg ändert es."},
    {"New here? Your first sculpt (10 min)",
     "Neu hier? Dein erstes Sculpt (10 Min.)"},
    {"Starting point",
     "Einstieg"},
    {"New to sculpting keeps the short how-to line over the 3D view (how to turn, zoom and undo); I've sculpted before hides it. Nothing is locked either way; Preferences > Hints and Preferences > Input change the rest.",
     "Neu beim Sculpting behält die kurze Hilfezeile über der 3D-Ansicht (Drehen, Zoomen, Rückgängig); Ich habe schon gesculptet blendet sie aus. Nichts wird gesperrt; Voreinstellungen > Hinweise und Voreinstellungen > Eingabe ändern den Rest."},
    {"Getting started",
     "Erste Schritte"},
    {"The lesson, the quick tour, a starter head, the language, the look and the keys, in one window.",
     "Die Lektion, die Kurztour, ein Start-Kopf, Sprache, Look und Tasten in einem Fenster."},
    {"Strokes start off the model", "Striche beginnen abseits des Modells"},
    {"Toggle strokes off the model", "Striche abseits des Modells umschalten"},
    {"Cursor follows surface", "Zeiger folgt Oberfläche"},
    {"The PBR view on and off: on shows the texture's material channels lit by an environment, off is the Lit Sphere shading again (the same as Material > Viewport Shading).",
     "Die PBR-Ansicht ein und aus: Ein zeigt die von einer Umgebung beleuchteten Materialkanäle der Textur, Aus ist wieder das Lit Sphere-Shading (dasselbe wie Material > Ansichts-Shading)."},
    {"The brush ring lies on the model under the pointer, turned to the form of the surface (on), or stays a flat circle on the screen (off): the same switch as Preferences > Cursor > Cursor follows surface.",
     "Der Pinselring liegt unter dem Zeiger auf dem Modell, angepasst an die Form der Oberfläche (ein), oder bleibt ein flacher Kreis auf dem Bildschirm (aus): derselbe Schalter wie Voreinstellungen > Zeiger > Zeiger folgt Oberfläche."},
    {"Hide ring while stroking", "Ring beim Strich ausblenden"},
    {"Outlines", "Umrisse"},
    {"Don't show again", "Nicht wieder anzeigen"},
    {"Hints", "Hinweise"},
    {"Show hints in the viewport", "Hinweise im Ansichtsfenster anzeigen"},
    {"Show all hints again", "Alle Hinweise wieder anzeigen"},
    {"Previewing an LOD", "Vorschau einer LOD"},
    {"Face landmark steps", "Gesicht-Landmark-Schritte"},
    {"Subtle", "Subtil"},
    {"Outline opacity", "Umriss-Deckkraft"},
    {"Pop-up colours", "Pop-up-Farben"},
    {"By role", "Nach Rolle"},
    {"Pop-up colours: by role", "Pop-up-Farben: nach Rolle"},
    {"Pop-up colours: plain", "Pop-up-Farben: schlicht"},
    {"Pop-ups in the panels' own colours, as before 0.12.15.", "Pop-ups in den Eigenfarben der Bedienfelder, wie vor 0.12.15."},
    {"Pop-ups show what they are with a strip, an edge and an icon in one colour: tips and help blue, the welcome and the quick tour teal, What's New orange, warnings amber, deletes red. The default.", "Pop-ups zeigen ihre Art mit einem Streifen, einem Rand und einem Symbol in einer Farbe: Tipps "
     "und Hilfe blau, Begrüßung und Schnellüberblick petrol, Was ist neu orange, Warnungen "
     "bernsteinfarben, Löschvorgänge rot. Der Standard."},
    {"Viewport cursor", "Ansichtsfenster-Zeiger"},
    {"Crosshair", "Fadenkreuz"},
    {"Arrow", "Pfeil"},
    {"Import Blender keymap", "Blender-Tastenbelegung importieren"},
    {"Quick Menu", "Schnellmenü"},

    // --- Preferences > Hotkeys ---
    {"Filter", "Filtern"},
    {"press a key", "Taste drücken"},
    {"Default shortcuts", "Standard-Tastenkürzel"},

    // --- Preferences > Navigation (NavBindings.h, Config.cpp drawNavigationSection) ---
    {"%s and %s both use %s: %s wins. Change one of them.", "%s und %s verwenden beide %s: %s gewinnt. Ändere eines davon."},
    {"Hold to orbit", "Halten zum Orbiten"},
    {"Hold to pan", "Halten zum Schwenken"},
    {"Hold to zoom", "Halten zum Zoomen"},
    {"No key by default. Hold the key you bind here and drag anywhere on the canvas, with any mouse button or the pen, to turn the view: it never sculpts while the key is down. Preferences > Navigation sets it beside the other camera keys.", "Standardmäßig keine Taste. Halte die hier zugewiesene Taste und ziehe an beliebiger Stelle auf "
     "der Leinwand mit einer beliebigen Maustaste oder dem Stift, um die Ansicht zu drehen: Es wird "
     "nie gesculptet, während die Taste gedrückt ist. Voreinstellungen > Navigation platziert sie "
     "neben den anderen Kameratasten."},
    {"No key by default. Hold the key you bind here and drag anywhere on the canvas, with any mouse button or the pen, to pan the view: it never sculpts while the key is down. Preferences > Navigation sets it beside the other camera keys.", "Standardmäßig keine Taste. Halte die hier zugewiesene Taste und ziehe an beliebiger Stelle auf "
     "der Leinwand mit einer beliebigen Maustaste oder dem Stift, um die Ansicht zu schwenken: Es "
     "wird nie gesculptet, während die Taste gedrückt ist. Voreinstellungen > Navigation platziert "
     "sie neben den anderen Kameratasten."},
    {"No key by default. Hold the key you bind here and drag anywhere on the canvas, with any mouse button or the pen, to zoom: drag up to come closer, down to back away (the Classic sculpting keys the other way round). Preferences > Navigation sets it beside the other camera keys.", "Standardmäßig keine Taste. Halte die hier zugewiesene Taste und ziehe an beliebiger Stelle auf "
     "der Leinwand mit einer beliebigen Maustaste oder dem Stift, um zu zoomen: Nach oben ziehen zum "
     "Annähern, nach unten zum Entfernen (die klassischen Sculpting-Tasten umgekehrt). "
     "Voreinstellungen > Navigation platziert sie neben den anderen Kameratasten."},
    {"Hold a key and drag with any button or the pen, or drag with a mouse button and Ctrl, Shift or Alt. Nothing is set until you choose it: the key style's own gestures stay.", "Halte eine Taste und ziehe mit einer beliebigen Taste oder dem Stift, oder ziehe mit einer "
     "Maustaste und Ctrl, Shift oder Alt. Nichts ist festgelegt, bis du es wählst: Die eigenen Gesten "
     "des Tastenstils bleiben erhalten."},
    {"Hold key", "Taste halten"},
    {"Drag gesture", "Ziehgeste"},
    {"The mouse button that drags this camera move, with the keys beside it held: Left needs Ctrl, Shift or Alt (a plain left drag sculpts). None: the key style's own gestures. A gesture set here comes first, before what the key style does with that button; the warning under the list says what it takes over.", "Die Maustaste für diese Kameraziehbewegung bei gedrückten Zusatztasten daneben: Links benötigt "
     "Ctrl, Shift oder Alt (einfaches Linksziehen sculptet). Keine: Die eigenen Gesten des "
     "Tastenstils. Eine hier festgelegte Geste hat Vorrang vor der Belegung des Tastenstils; die "
     "Warnung unter der Liste besagt, was sie übernimmt."},
    {"Hold this key with the button for the gesture. Orange: part of the gesture.", "Halte diese Taste mit der Taste für die Geste. Orange: Teil der Geste."},
    {"Also bound to:", "Auch zugewiesen an:"},
    {"View keys", "Ansichtstasten"},
    {"Pen buttons", "Stifttasten"},
    {"Navigation defaults", "Navigationsstandards"},
    {"The hold keys unbound, no drag gestures, the view keys above back to the key style's defaults, and the pen's side buttons as the Tablet defaults. Other shortcuts stay as they are.", "Haltetasten nicht belegt, keine Ziehgesten, die Ansichtstasten oben zurück auf die Standards "
     "des Tastenstils und die Stift-Seitentasten auf die Tablet-Standards. Andere Tastenkürzel "
     "bleiben unverändert."},
    {"a plain left drag sculpts: add Ctrl, Shift or Alt", "einfaches Linksziehen sculptet: Ctrl, Shift oder Alt hinzufügen"},
    {"is also", "ist auch"},
    {"takes over", "übernimmt"},
    {"Orbit", "Orbiten"},
    {"Pan", "Schwenken"},
    {"Middle", "Mitte"},
    // --- Preferences > Display, Library, Tablet, Performance, Updates, Autosave ---
    {"Show at startup", "Beim Start anzeigen"},
    {"Fix triangle winding on import", "Dreiecksorientierung beim Import korrigieren"},
    {"Opening a model file turns triangles wound against their neighbours, and closed pieces wound inside out, the right way (the status line says how many); otherwise such a file shows holes where back faces are hidden. Off: the file's windings stay as they are. Nothing is merged or deleted either way.",
     "Beim Öffnen einer Modelldatei werden Dreiecke, die gegen ihre Nachbarn orientiert sind, und nach innen gekehrte geschlossene Teile richtig herum gedreht (die Statuszeile nennt die Anzahl); sonst zeigt eine solche Datei Löcher, wo Rückseiten ausgeblendet werden. Aus: Die Orientierung der Datei bleibt unverändert. In beiden Fällen wird nichts verschmolzen oder gelöscht."},
    {"Show startup splash", "Start-Splash anzeigen"},
    {"Show the SculptForge logo for half a second or more at every start. Turn it off for an instant start. Applies at the next start.",
     "Zeige das SculptForge-Logo bei jedem Start für eine halbe Sekunde oder länger. Deaktiviere es "
     "für einen Sofortstart. Gilt ab dem nächsten Start."},
    {"Show Library at startup", "Bibliothek beim Start anzeigen"},
    {"Placement", "Platzierung"},
    {"Top", "Oben"},
    {"Bottom", "Unten"},
    {"Rows", "Zeilen"},
    {"Library folder", "Bibliotheksordner"},
    {"Use the default folder", "Standardordner verwenden"},
    {"Mouse & pen", "Maus & Stift"},
    {"Ignore fingers while the pen is near", "Finger bei Stiftnähe ignorieren"},
    {"Palm rejection", "Handballenerkennung"},
    {"A hand resting on the screen while you draw is not a touch: fingers that land while the pen is in range, and for a moment after it leaves, do nothing. A trackpad is never ignored. On by default on Android.",
     "Eine beim Zeichnen auf dem Bildschirm aufliegende Hand ist keine Berührung: Finger, die "
     "aufsetzen, während sich der Stift in Reichweite befindet und kurz nachdem er sie verlässt, "
     "bewirken nichts. Ein Trackpad wird nie ignoriert. Unter Android standardmäßig aktiviert."},
    {"Mouse mode (relative)", "Mausmodus (relativ)"},
    {"Mouse mode", "Mausmodus"},
    {"View speed", "Ansichtsgeschwindigkeit"},
    {"View speed %.2f", "Ansichtsgeschwindigkeit %.2f"},
    {"How far the pen turns, pans and zooms the view, against the mouse's 1.00. A tablet spreads its whole area over "
     "the screen, so a short pen movement crosses many pixels: if the view spins too fast with the pen, turn this down.",
     "Wie stark der Stift die Ansicht dreht, verschiebt und zoomt, bezogen auf 1.00 der Maus. Ein "
     "Grafiktablett verteilt seine gesamte Fläche über den Bildschirm, sodass eine kurze "
     "Stiftbewegung viele Pixel überquert: Wenn sich die Ansicht mit dem Stift zu schnell dreht, "
     "verringere diesen Wert."},
    {"Pressure curve", "Druckkurve"},
    {"Pressure test", "Drucktest"},
    {"Pressure meter", "Druckanzeige"},
    {"Tablet defaults", "Tablett-Standardwerte"},
    {"Tilt  X %+.0f\xc2\xb0   Y %+.0f\xc2\xb0", "Neigung  X %+.0f°   Y %+.0f°"},
    {"Min", "Min"},
    {"Max", "Max"},
    {"Minimum", "Minimum"},
    {"Maximum", "Maximum"},
    {"Full at", "Voll bei"},
    {"Full pressure at", "Voller Druck bei"},
    {"Curve", "Kurve"},
    {"Pen", "Stift"},
    {"Keyboard", "Tastatur"},
    {"Bring the pen close to the tablet. Pressure works through the system's tablet driver.",
     "Führe den Stift nah an das Tablett heran. Der Druck funktioniert über den Tablett-Treiber des "
     "Systems."},
    {"Bring the pen close to the tablet. Wacom: turn on \"Use Windows Ink\" in Wacom Tablet Properties > Mapping; "
     "Huion / XP-Pen: enable Windows Ink in the driver.",
     "Führe den Stift nah an das Tablett heran. Wacom: Aktiviere \"Windows-Freihand verwenden\" in "
     "Wacom Tablett-Eigenschaften > Projektion; Huion / XP-Pen: Windows Ink im Treiber aktivieren."},
    {"SpaceMouse (experimental)", "SpaceMouse (experimentell)"},
    {"Clear controller buttons",
     "Controller-Tasten löschen"},
    {"No game controller found",
     "Kein Gamecontroller gefunden"},
    {"Press a controller button for '%s'",
     "Drücke eine Controller-Taste für '%s'"},
    {"A game controller's buttons (and the SpaceMouse's) run any action, as keys do: the action runs when the button goes down. A pie menu, the Quick Menu or the stroke popup on a button: hold it, point with the pen or mouse and let go to pick, or tap it and click. Buttons only: the sticks do nothing here.",
     "Die Tasten eines Gamecontrollers (und der SpaceMouse) führen jede Aktion aus, wie "
     "Tastaturtasten: Die Aktion läuft beim Drücken der Taste. Ein Kreismenü, das Quick Menu oder das "
     "Strich-Popup auf einer Taste: Halte sie, zeige mit Stift oder Maus und lass zum Auswählen los, "
     "oder tippe sie an und klicke. Nur Tasten: Die Sticks tun hier nichts."},
    {"Bind a button to any action in Preferences > Hotkeys: click the controller tile beside the action, then press the button. A pie menu on a button works in Clean view too.",
     "Belege eine Taste mit einer beliebigen Aktion unter Voreinstellungen > Hotkeys: Klicke die "
     "Controller-Kachel neben der Aktion an und drücke dann die Taste. Ein Kreismenü auf einer Taste "
     "funktioniert auch in der Clean-Ansicht."},
    {"Click, then press a button of a game controller (or the SpaceMouse) to run this action with it. Esc cancels, Backspace clears. A pie menu on a button works in Clean view too.",
     "Klicke und drücke dann eine Taste eines Gamecontrollers (oder der SpaceMouse), um diese Aktion "
     "damit auszuführen. Esc bricht ab, Rücktaste löscht. Ein Kreismenü auf einer Taste funktioniert "
     "auch in der Clean-Ansicht."},
    {"Controller button",
     "Controller-Taste"},
    {"Controller buttons",
     "Controller-Tasten"},
    {"Esc cancels, Backspace clears. A button that's bound already moves here.",
     "Esc bricht ab, Rücktaste löscht. Eine bereits belegte Taste wandert hierher."},
    {"Frees every controller button.",
     "Gibt alle Controller-Tasten frei."},
    {"Frees this button.",
     "Gibt diese Taste frei."},
    {"Last button pressed:",
     "Zuletzt gedrückte Taste:"},
    {"No buttons bound.",
     "Keine Tasten belegt."},
    {"Off: a game controller's buttons are ignored.",
     "Aus: Die Tasten eines Gamecontrollers werden ignoriert."},
    {"Unbind",
     "Lösen"},
    {"Use controller buttons",
     "Controller-Tasten verwenden"},
    {"Use SpaceMouse", "SpaceMouse verwenden"},
    {"SpaceMouse speed", "SpaceMouse-Geschwindigkeit"},
    {"SpaceMouse defaults", "SpaceMouse-Standardwerte"},
    {"Speed", "Geschwindigkeit"},
    {"Dead zone", "Totzone"},
    {"Dominant axis", "Dominante Achse"},
    {"Lock rotation to turntable", "Drehung auf Drehteller sperren"},
    {"Flat shading", "Flat Shading"},
    {"Flat shading (on): every polygon shows its own face. Off: smooth shading, the default. The same as Material > Smooth | Flat; Parts set to Smooth or Flat keep their own. A preference, saved automatically.", "Flat Shading (ein): Jedes Polygon zeigt seine eigene Fläche. Aus: Glatt schattieren, die "
     "Standardeinstellung. Entspricht Material > Glätten | Flach; auf Glätten oder Flach gesetzte "
     "Teile behalten ihre eigene bei. Eine Voreinstellung, wird automatisch gespeichert."},
    {"Rotation drags turn the view like a turntable, the model upright (on), or freely about the screen's axes (off). The same as View > Orbit lock: Y (turntable) or Free. Saved with the preferences.", "Drehbewegungen drehen die Ansicht wie einen Drehteller mit aufrechtem Modell (ein) oder frei um "
     "die Bildschirmachsen (aus). Entspricht Ansicht > Orbit-Sperre: Y (Drehteller) oder Frei. Wird "
     "mit den Voreinstellungen gespeichert."},
    {"Plug it in. If 3DxWare is installed it may keep the device to itself: see the Navigation page of the guide.",
     "Schließe es an. Wenn 3DxWare installiert ist, belegt es das Gerät möglicherweise für sich: "
     "Siehe die Navigationsseite im Handbuch."},
    {"Push the cap: if the bars below stay still, another program (3DxWare, spacenavd) holds the SpaceMouse. See the "
     "Navigation page of the guide.",
     "Drücke die Kappe: Wenn die Balken unten stillstehen, belegt ein anderes Programm (3DxWare, "
     "spacenavd) die SpaceMouse. Siehe die Navigationsseite im Handbuch."},
    {"Opened, but no motion arrives while the 3Dconnexion driver runs: it keeps the cap's input "
     "to itself. Quit the driver (its menu bar or tray icon) while you sculpt here and start it "
     "again afterwards, or turn the view with the pen, mouse or trackpad.",
     "Geöffnet, aber es kommt keine Bewegung an, solange der Treiber von 3Dconnexion läuft: Er "
     "behält die Eingaben der Kappe für sich. Beenden Sie den Treiber (Menüleisten- oder Tray-"
     "Symbol), während Sie hier modellieren, und starten Sie ihn danach wieder, oder drehen Sie "
     "die Ansicht mit Stift, Maus oder Trackpad."},
    {"No joysticks or game controllers seen.", "Keine Joysticks oder Gamecontroller erkannt."},
    {"Plug it in. SculptForge reads it as a joystick (/dev/input): you need read access to it, and spacenavd may hold "
     "it. See the Navigation page of the guide.",
     "Schließe es an. SculptForge liest es als Joystick (/dev/input): Du benötigst Lesezugriff "
     "darauf, und spacenavd belegt es möglicherweise. Siehe die Navigationsseite im Handbuch."},
    {"Antialiasing", "Antialiasing"},
    {"Anti-aliasing", "Anti-Aliasing"},
    {"Fast Navigation", "Schnelle Navigation"},
    {"Multithreading", "Multithreading"},
    {"Turn Turbo off",
     "Turbo ausschalten"},
    {"Turbo is on: the view stays light while it moves, whatever this says.",
     "Turbo ist an: Die Ansicht bleibt bei Bewegung leicht, egal was hier steht."},
    {"Predictive Strokes", "Vorhersagende Striche"},
    {"Draft Strokes", "Entwurfsstriche"},
    {"Keep Strokes Editable (Experimental)", "Striche editierbar (experimentell)"},
    {"On a micro level, every stroke keeps the dabs it was made of, so it can be moved, changed or "
     "taken out later and the strokes over it follow exactly. Each stroke sculpts and undoes exactly "
     "as before. Strokes that move the base (big Standard, Clay and Inflate brushes, Move on the "
     "base) or use the Stencil fix the strokes they reach in place; so does a stroke once 20 others "
     "sit on it. Off when memory is low."
     " Experimental: a tester reports Move results can snap back with it on; we're checking.",
     "Auf Mikroebene behält jeder Strich die Pinselabdrücke, aus denen er besteht. So lässt er sich "
     "später verschieben, ändern oder entfernen, und die Striche darüber folgen genau. Jeder Strich "
     "wird wie bisher modelliert und rückgängig gemacht. Striche, die die Basis bewegen (große "
     "Standard-, Clay- und Inflate-Pinsel, Move auf der Basis) oder die Schablone verwenden, fixieren "
     "die Striche, die sie berühren; ebenso ein Strich, auf dem 20 weitere liegen. Aus bei wenig "
     "Speicher. Experimentell: Ein Tester meldet, dass Move-Ergebnisse bei aktivierter Option "
     "zurückspringen können; wir prüfen das."},
    {"Live Move (Experimental)", "Live Move (Experimentell)"},
    {"Background Preview (Experimental)", "Hintergrund-Vorschau (Experimentell)"},
    {"Fast Upload (Experimental)", "Schneller Upload (Experimentell)"},
    {"%d threads", "%d Threads"},
    {"Memory", "Speicher"},
    {"Hardware profile", "Hardware-Profil"},
    {"Frame Governor", "Frame-Governor"},
    {"Re-calibrate", "Neu kalibrieren"},
    {"Keep vertical sync on (frame rate capped at the display's)",
     "Vertikale Synchronisation beibehalten (Bildrate auf die des Displays begrenzt)"},
    {"Every %d min", "Alle %d min"},
    {"Autosave off", "Automatisches Speichern aus"},
    {"Save a recovery copy this often (0 = off). Restored after a crash.",
     "So oft eine Wiederherstellungskopie speichern (0 = aus). Wird nach einem Absturz wiederhergestellt."},

    // --- Library ---
    {"Image", "Bild"},
    {"Recent", "Zuletzt verwendet"},
    {"Nothing here yet.", "Hier ist noch nichts."},
    {"Nothing here yet. Projects you save (Ctrl+S) into the User folder show up here.",
     "Hier ist noch nichts. Projekte, die du im Benutzerordner speicherst (Ctrl+S), werden hier angezeigt."},
    {"Nothing here yet. Save Snapshot keeps timestamped copies of your scene here.",
     "Hier ist noch nichts. \"Schnappschuss speichern\" legt hier Kopien deiner Szene mit Zeitstempel ab."},
    {"Nothing here yet. Files you open show up here.", "Hier ist noch nichts. Dateien, die du öffnest, werden hier angezeigt."},
    {"Nothing here yet. Put reference images in the User folder.",
     "Hier ist noch nichts. Lege Referenzbilder im Benutzerordner ab."},
    {"Nothing here yet. Put Gaussian splat captures (.ply, .splat) in the User folder.",
     "Hier ist noch nichts. Lege Gaussian-Splat-Aufnahmen (.ply, .splat) im Benutzerordner ab."},
    {"Back", "Zurück"},
    {"Forward", "Vorwärts"},
    {"Open folder", "Ordner öffnen"},
    {"Close Library", "Bibliothek schließen"},
    {"Relief from image", "Relief aus Bild"},
    {"Inflate image", "Bild aufblasen"},
    {"Project onto model", "Auf Modell projizieren"},
    {"Use as alpha", "Als Alpha verwenden"},
    {"Use as Alpha", "Als Alpha verwenden"},
    {"Use as VDM", "Als VDM verwenden"},
    {"Show in file manager", "Im Dateimanager anzeigen"},
    {"Refresh thumbnail", "Miniaturansicht aktualisieren"},
    {"Regenerate thumbnail", "Miniaturansicht neu generieren"},
    {"Nothing here matches \"%s\".", "Nichts hier stimmt mit \"%s\" überein."},
    {"Library rows", "Bibliothekszeilen"},
    {"Library at the top", "Bibliothek oben"},
    {"Library at the bottom", "Bibliothek unten"},
    {"Show the items whose names contain this text.", "Elemente anzeigen, deren Namen diesen Text enthalten."},
    {"Show only the items whose names contain this text.", "Nur Elemente anzeigen, deren Namen diesen Text enthalten."},
    {"The previous tab or folder.", "Der vorherige Tab oder Ordner."},
    {"Forward again after going back.", "Nach dem Zurückgehen wieder vorwärts."},
    {"Hide the Library (comma toggles it).", "Bibliothek ausblenden (Komma schaltet um)."},
    {"How many rows of thumbnails the Library shows (1-4).", "Wie viele Zeilen von Miniaturansichten die Bibliothek anzeigt (1-4)."},
    {"Your projects (.sfproj) and recently opened projects.", "Deine Projekte (.sfproj) und kürzlich geöffnete Projekte."},
    {"Models to start from or append as Parts: primitives and model files.",
     "Modelle als Ausgangspunkt oder zum Anhängen als Teile: Grundkörper und Modelldateien."},
    {"Every brush: built-in, custom and .sfbrush files in your library.",
     "Jeder Pinsel: Integrierte, benutzerdefinierte und .sfbrush-Dateien in deiner Bibliothek."},
    {"Brush alphas: built-in stamps and images in your Alphas folder.",
     "Pinsel-Alphas: Integrierte Stempel und Bilder in deinem Alphas-Ordner."},
    {"Viewport materials: Studio and the Lit Spheres.", "Viewport-Materialien: Studio und die Lit Spheres."},
    {"Reference images: generate 3D, relief, inflate, project onto the model or use as an alpha.",
     "Referenzbilder: 3D generieren, Relief, Aufblasen, auf das Modell projizieren oder als Alpha "
     "verwenden."},
    {"Gaussian splat captures (.ply, .splat) to sculpt against.",
     "Gaussian-Splat-Aufnahmen (.ply, .splat) als Modellier-Referenz."},
    {"Snapshots and the autosave, newest first.", "Schnappschüsse und die automatische Speicherung, neueste zuerst."},
    {"Recently opened files of every kind.", "Kürzlich geöffnete Dateien jeder Art."},
    {"Add a folder of your own to the Library (shown at the root of every tab).",
     "Eigenen Ordner zur Bibliothek hinzufügen (wird im Stammverzeichnis jedes Tabs angezeigt)."},
    {"Browse projects, models, brushes, alphas, materials, images and splats. Double-click to load; Shift+double-click "
     "a model to append it as a Part; drag sideways to scrub.",
     "Projekte, Modelle, Pinsel, Alphas, Materialien, Bilder und Splats durchsuchen. Doppelklick zum "
     "Laden; Shift+Doppelklick auf ein Modell, um es als Teil anzuhängen; seitlich ziehen zum "
     "Durchlaufen."},

    // --- Pickers and brushes ---
    {"Brush picker", "Pinselauswahl"},
    {"Alpha picker", "Alpha-Auswahl"},
    {"Community brushes", "Community-Pinsel"},
    {"Save to Library", "In Bibliothek speichern"},
    {"Strength", "Stärke"},
    {"Falloff", "Abfall"},
    {"Name", "Name"},

    // --- Common words and buttons ---
    {"Apply", "Anwenden"},
    {"Reset", "Zurücksetzen"},
    {"Preview", "Vorschau"},
    {"Turntable, Orthographic, Floor grid, Flat shading and Unlit: the window is too short to show them as buttons here, so they wait in this list.", "Drehteller, Orthografisch, Bodengitter, Flat Shading und Unlit: Das Fenster ist zu klein, um "
     "sie hier als Schaltflächen anzuzeigen, daher stehen sie in dieser Liste."},
    {"Unlit", "Unlit"},
    {"Unlit view (on): the base colour alone, with no lighting, Lit Sphere or PBR shading, so painted colour reads exactly as stored. Works with vertex paint, texture paint and PBR; the mask and wireframe still draw. Saved with the project.", "Unlit-Ansicht (ein): Nur die Basisfarbe ohne Beleuchtung, Lit Sphere oder PBR-Shading, sodass "
     "gemalte Farben exakt wie gespeichert dargestellt werden. Funktioniert mit Vertex-Malen, "
     "Textur-Malen und PBR; Maske und Drahtgittermodell werden weiterhin gezeichnet. Wird mit dem "
     "Projekt gespeichert."},
    {"Preview detail", "Detailvorschau"},
    {"Finish", "Fertigstellen"},
    {"Close", "Schließen"},
    {"OK", "OK"},
    {"Yes", "Ja"},
    {"No", "Nein"},
    {"Lock", "Sperren"},
    {"Live", "Live"},
    {"Mean", "Mittelwert"},
    {"Source", "Quelle"},
    {"Method", "Methode"},
    {"Weight", "Gewichtung"},
    {"Review", "Überprüfen"},
    {"Network", "Netzwerk"},
    {"Contents", "Inhalt"},
    {"Video", "Video"},
    {"Surface", "Oberfläche"},
    {"World", "Welt"},
    {"Vertex", "Vertex"},
    {"Front", "Vorne"},
    {"Rear", "Hinten"},
    {"Sharpness", "Schärfe"},
    {"Padding", "Abstand"},
    {"Map size", "Map-Größe"},
    {"Map Size", "Map-Größe"},
    {"Output folder", "Ausgabeordner"},
    {"Output Folder", "Ausgabeordner"},
    {"Open in browser", "Im Browser öffnen"},
    {"Open Folder", "Ordner öffnen"},

    // --- Project: unsaved changes, recovery, updates ---
    {"Clear Recent", "Zuletzt verwendet leeren"},
    {"Autosave (min)", "Automatisches Speichern (min)"},
    {"Opening %s", "%s wird geöffnet"},
    {"This can take a minute. If your system says the app is not responding, choose Wait.", "Das kann eine Minute dauern. Falls dein System meldet, dass die App nicht reagiert, wähle \"Warten\"."},
    {"Save changes to %s before continuing?", "Änderungen an %s vor dem Fortfahren speichern?"},
    {"Your changes will be lost if you don't save them.", "Deine Änderungen gehen verloren, wenn du sie nicht speicherst."},
    {"Not saved yet: still finishing your strokes", "Noch nicht gespeichert: Deine Striche werden noch fertiggestellt"},
    {"Not saved: cancelled", "Nicht gespeichert: abgebrochen"},
    {"Not saved: the last stroke is not finished", "Nicht gespeichert: Der letzte Strich ist nicht fertig"},
    {"Not saved: the disk is full", "Nicht gespeichert: Der Datenträger ist voll"},
    {"%s was not replaced: another program has it open, or it is read-only. It is as it was.", "%s wurde nicht ersetzt: Ein anderes Programm hat die Datei geöffnet, oder sie ist schreibgeschützt. Sie ist unverändert."},
    {"Your work is saved beside it: %s", "Deine Arbeit ist daneben gespeichert: %s"},
    {"Not Saved", "Nicht gespeichert"},
    {"Don't Save", "Nicht speichern"},
    {"SculptForge did not close normally last time.", "SculptForge wurde beim letzten Mal nicht ordnungsgemäß beendet."},
    {"Restore the autosaved work?", "Automatisch gespeicherte Arbeit wiederherstellen?"},
    {"What happened is in sculptforge-previous.log (Help > Open log folder);",
     "Was passiert ist, steht in sculptforge-previous.log (Hilfe > Protokollordner öffnen);"},
    {"please attach it if you report the problem.", "bitte hänge sie an, wenn du das Problem meldest."},
    {"Restore", "Wiederherstellen"},
    {"Discard", "Verwerfen"},
    {"SculptForge %s is available", "SculptForge %s ist verfügbar"},
    {"(you have %s)", "(du hast %s)"},
    {"What's new", "Was ist neu"},
    {"Download", "Herunterladen"},
    {"Later", "Später"},
    {"Skip this version", "Diese Version überspringen"},
    {"Become a member", "Mitglied werden"},
    {"Insiders will get each release about two weeks early, starting with SculptForge 2027.",
     "Insider erhalten jede Version etwa zwei Wochen früher, ab SculptForge 2027."},
    {"Checking", "Prüfen"},
    {"This build gets its updates from your package manager.",
     "Dieser Build erhält seine Updates über deinen Paketmanager."},
    {"This app doesn't look for updates itself: new versions come from where you installed it.",
     "Diese App sucht nicht selbst nach Updates: Neue Versionen kommen von dort, wo du sie installiert hast."},

    // --- Sculpt Timeline ---
    {"Sculpt Timeline", "Sculpt-Zeitleiste"},
    {"Step %zu of %zu", "Schritt %zu von %zu"},
    {"Step %d: %s", "Schritt %d: %s"},
    {"Save with project", "Mit Projekt speichern"},
    {"Start of the history", "Beginn des Verlaufs"},
    {"Show the model here", "Modell hier anzeigen"},
    {"Sculpting from an earlier step starts a branch;\nthe later steps stay as a lane above.",
     "Das Modellieren ab einem früheren Schritt startet einen Zweig;\ndie späteren Schritte bleiben "
     "als Spur darüber erhalten."},
    {"The history of the active Part (%zu steps up to the cursor) played as a turntable.",
     "Der Verlauf des aktiven Teils (%zu Schritte bis zum Cursor), abgespielt als Drehteller."},
    {"Length", "Länge"},
    {"Rendering timelapse", "Zeitraffer rendern"},

    // --- Color, Vertex Paint, paint layers ---
    {"Fill", "Füllen"},
    {"Fill layer", "Füllebene"},
    {"Fill masked", "Maskiertes füllen"},
    {"Line Gradient", "Linienverlauf"},
    {"End", "Ende"},
    {"Swap", "Tauschen"},
    {"Drag a line across the model.", "Ziehe eine Linie über das Modell."},
    {"Drag its ends to adjust. Enter keeps it, Esc takes it back.", "Ziehe an den Enden zum Anpassen. Enter übernimmt es, Esc verwirft es."},
    {"Swap the paint colour and the End colour.", "Malfarbe und Endfarbe vertauschen."},
    {"The colour at the end of the line. The start is the paint colour above.",
     "Die Farbe am Ende der Linie. Der Anfang ist die obige Malfarbe."},
    {"Fade the paint colour out instead: the paint underneath shows through towards the end of the line.",
     "Stattdessen die Malfarbe ausblenden: Die darunterliegende Farbe scheint zum Ende der Linie hin "
     "durch."},
    {"Drag a line across the model: the paint colour at its start runs into the End colour (or fades to "
     "clear) at its end, in screen space, into vertex paint or the texture. Drag either end to adjust it; "
     "Enter keeps it, Esc takes it back. Respects the mask; one undo step.",
     "Ziehe eine Linie über das Modell: Die Malfarbe am Anfang geht an ihrem Ende im Bildschirmraum "
     "in die Endfarbe über (oder blendet transparent aus), in das Vertex-Malen oder die Textur. Ziehe "
     "an beiden Enden zum Anpassen; Enter übernimmt es, Esc nimmt es zurück. Berücksichtigt die "
     "Maske; ein Rückgängig-Schritt."},
    {"Fill the unmasked area (the whole mesh if nothing is masked)",
     "Den unmaskierten Bereich füllen (das gesamte Netz, wenn nichts maskiert ist)"},
    {"Cavity", "Vertiefung"},
    {"Darken creases and cavities (respects the mask)", "Falten und Vertiefungen abdunkeln (berücksichtigt die Maske)"},
    {"Background", "Hintergrund"},
    {"Shading", "Shading"},
    {"Scene", "Szene"},
    {"Colour", "Farbe"},
    {"Base colour", "Basisfarbe"},
    {"Paint brush (P)", "Malpinsel (P)"},
    {"Paint into", "Malen in"},
    {"Paint layer", "Malebene"},
    {"Painting on: %s", "Malen auf: %s"},
    {"Painting on: texture, %s", "Malen auf: Textur, %s"},
    {"Layer channel", "Ebenenkanal"},
    {"Channel view", "Kanalansicht"},
    {"RGB while sculpting", "RGB beim Modellieren"},
    {"Sculpt brushes also paint the colour", "Modellierpinsel malen auch die Farbe"},
    {"Min Opacity", "Min. Deckkraft"},
    {"+ Add", "+ Neu"},
    {"Group %d", "Gruppe %d"},
    {"Group", "Gruppe"},
    {"(Ctrl paints, Ctrl+Alt erases)", "(Ctrl malt, Ctrl+Alt radiert)"},
    {"(Ctrl masks, Ctrl+Alt unmasks)", "(Ctrl maskiert, Ctrl+Alt demaskiert)"},

    // --- More actions (shelves, Quick Menu, palettes) ---
    {"Shelves", "Leisten"},
    {"Frame", "Einpassen"},
    {"Size at cursor", "Größe am Cursor"},
    {"Intensity at cursor", "Intensität am Cursor"},
    {"Colour intensity at cursor", "Farbintensität am Cursor"},
    {"Falloff at cursor", "Abfall am Cursor"},
    {"Last stroke", "Letzter Strich"},
    {"Both sides (average)", "Beide Seiten (Mittelwert)"},
    {"Make Symmetric blends the two sides: each point moves halfway to where the other side mirrors it, then the result is copied across. Use it when neither side is the one to keep. The two sides may have different topology.", "Symmetrisch machen mischt die beiden Seiten: Jeder Punkt wandert zur Hälfte dorthin, wo ihn die andere Seite spiegelt, dann wird das Ergebnis auf die andere Seite kopiert. Nützlich, wenn keine Seite die richtige ist. Die beiden Seiten dürfen unterschiedliche Topologie haben."},
    {"To Surface", "Zur Oberfläche"},
    {"Crop Box", "Zuschneidebox"},
    {"Make Mesh", "Netz erstellen"},
    {"Delete Last", "Letzten löschen"},
    {"Make sculptable", "Modellierbar machen"},
    {"Sculpt to Splats", "Sculpt zu Splats"},
    {"Preview Normal Map", "Normal-Map-Vorschau"},
    {"AA Off", "AA Aus"},
    {"AA 2x", "AA 2x"},
    {"AA 4x", "AA 4x"},
    {"AA 8x", "AA 8x"},
    {"These settings save themselves.", "Diese Einstellungen speichern sich selbst."},
    {"Pan X", "Schwenken X"},
    {"Pan Y", "Schwenken Y"},
    {"Roll", "Rollen"},
    {"Tilt", "Neigen"},
    {"Spin", "Drehen"},

    // --- Reshape > Stack (PanelDeform.cpp) ---
    {"Turn", "Wenden"},
    {"Bend", "Biegen"},
    {"Twist", "Verwinden"},
    {"Taper", "Verjüngen"},
    {"Shear", "Scheren"},
    {"Round", "Runden"},
    {"Box", "Quader"},
    {"Sag", "Durchhängen"},
    {"Some of this Part is hidden. %s works on all of it.",
     "Ein Teil dieses Teils ist ausgeblendet. %s wirkt auf alles."},
    {"Unhide and continue", "Einblenden und fortfahren"},
    {"Unhide everything first, so you see what changes. Undo brings it back.",
     "Blende zuerst alles ein, damit du siehst, was sich ändert. Rückgängig stellt es wieder her."},
    {"Masked only", "Nur maskierte"},
    {"Merge only masked points, with each other; the rest of the Part stays as it is. Mask a seam or an area first. The points that would merge show on the model while you point at this or the distance.",
     "Nur maskierte Punkte miteinander zusammenführen; der Rest des Teils bleibt unverändert. "
     "Maskiere zuerst eine Naht oder einen Bereich. Die Punkte, die zusammengeführt würden, werden "
     "auf dem Modell angezeigt, während du hierauf oder auf den Abstand zeigst."},
    {"Shape", "Form"},
    {"Bend & Twist", "Biegen & Verwinden"},
    {"Stack", "Stapel"},
    {"Add step", "Schritt hinzufügen"},
    {"No steps yet: Add step", "Noch keine Schritte: Schritt hinzufügen"},
    {"Direction", "Richtung"},
    {"Keep volume", "Volumen beibehalten"},
    {"Repeat", "Wiederholen"},
    {"Apply Selected", "Ausgewählte anwenden"},
    {"Add a deformation to the stack: Transform (Move, Turn, Scale, Squash), Bend & Twist (Bend, Twist, Taper, Shear), Shape (Round, Box, Flatten, Sag, Depth) or Surface (Polish, Relax, Smooth, Balloon). The steps run in order on the whole Part.",
     "Eine Verformung zum Stapel hinzufügen: Transform (Move, Turn, Scale, Squash), Bend & Twist "
     "(Bend, Twist, Taper, Shear), Shape (Round, Box, Flatten, Sag, Depth) oder Surface (Polish, "
     "Relax, Smooth, Balloon). Die Schritte werden der Reihe nach auf das gesamte Teil angewendet."},
    {"Add the selected step again right after it (twice the twist, a second bend...).",
     "Den ausgewählten Schritt direkt danach erneut hinzufügen (doppelte Verwindung, eine zweite "
     "Biegung...)."},
    {"An axis the selected step works along (several: one after the other, or together for Move, Scale, Round and Box).",
     "Eine Achse, entlang derer der ausgewählte Schritt wirkt (mehrere: nacheinander oder zusammen "
     "für Move, Scale, Round und Box)."},
    {"Ease the step out toward the ends of the Part instead of an even change along it (a bend that curves most in the middle, a cut with a rounded edge).",
     "Schwäche den Schritt zu den Enden des Teils hin ab, statt einer gleichmäßigen Änderung entlang "
     "des Teils (eine Biegung, die sich in der Mitte am stärksten krümmt, ein Schnitt mit "
     "abgerundeter Kante)."},
    {"Keep only the selected step on the Part (one undo step) and take it off the stack; the rest stay to edit.",
     "Behalte nur den ausgewählten Schritt auf dem Teil (ein Rückgängig-Schritt) und nimm ihn vom "
     "Stapel; der Rest bleibt zum Bearbeiten."},
    {"Keep the stack's result on the Part (one undo step) and start a new stack. With Preview on, what you see is what stays.",
     "Behalte das Ergebnis des Stapels auf dem Teil (ein Rückgängig-Schritt) und starte einen neuen "
     "Stapel. Bei aktivem Preview bleibt das erhalten, was du siehst."},
    {"Show the stack on the Part as you edit it. It is applied for real (one undo step), so it saves and exports like any change; Reset takes it back.",
     "Zeige den Stapel beim Bearbeiten auf dem Teil an. Er wird tatsächlich angewendet (ein "
     "Rückgängig-Schritt), speichert und exportiert sich also wie jede Änderung; Reset nimmt ihn "
     "zurück."},
    {"Take the preview back off the Part and empty the stack.", "Nimm die Vorschau vom Teil zurück und leere den Stapel."},
    {"Take the selected step off the stack.", "Nimm den ausgewählten Schritt vom Stapel."},
    {"Which way the step bends or leans, in degrees around its axis: 0 is toward +Y (toward +X for the Y axis).",
     "In welche Richtung sich der Schritt biegt oder neigt, in Grad um seine Achse: 0 ist in Richtung "
     "+Y (für die Y-Achse in Richtung +X)."},
    {"Uniform",
     "Gleichmäßig"},
    {"Resizing one side resizes the others in proportion, keeping the Part's shape.",
     "Das Skalieren einer Seite skaliert die anderen proportional, wodurch die Form des Teils "
     "erhalten bleibt."},
    {"The active Part's width (X), height (Y) and depth (Z) in scene units. Drag, or double-click and type an exact value: the Part resizes about its centre (one undo step). With Uniform, the other sides follow in proportion.",
     "Breite (X), Höhe (Y) und Tiefe (Z) des aktiven Teils in Szeneneinheiten. Ziehe oder "
     "doppelklicke und tippe einen genauen Wert ein: Das Teil skaliert um sein Zentrum (ein "
     "Rückgängig-Schritt). Mit Gleichmäßig folgen die anderen Seiten proportional."},
    // --- Extract, Project, Deformation ---
    {"Edge Smooth", "Kantenglättung"},
    {"Edge Smooth %.0f", "Kantenglättung %.0f"},
    {"Corners", "Ecken"},
    {"Border", "Rand"},
    {"Parts too", "Auch Teile"},
    {"This Part", "Dieses Teil"},
    {"Every Part follows the scene's material again: one material for the whole scene, as before any Part had its own.", "Jedes Teil folgt wieder dem Material der Szene: ein Material für die gesamte Szene, wie bevor irgendein Teil ein eigenes hatte."},
    {"Pick a material for the active Part alone: chrome eyes in a clay head. The other Parts keep the scene's material; the Scene tile puts the Part back on it. Saved in the project.", "Wählen Sie ein Material nur für das aktive Teil: Chromaugen in einem Tonkopf. Die anderen Teile behalten das Material der Szene; die Kachel Szene setzt das Teil wieder darauf zurück. Im Projekt gespeichert."},
    {"Pick the material every Part is shaded with (Parts with a material of their own keep it).", "Wählen Sie das Material, mit dem jedes Teil schattiert wird (Teile mit eigenem Material behalten dieses)."},
    {"Scene material", "Szenenmaterial"},
    {"Scene material for every Part", "Szenenmaterial für jedes Teil"},
    {"The active Part follows the scene's material again (the material picker's Scene | This Part gives a Part a Lit Sphere of its own). Saved in the project.", "Das aktive Teil folgt wieder dem Material der Szene (Szene | Dieses Teil in der Materialauswahl gibt einem Teil eine eigene Lit Sphere). Im Projekt gespeichert."},
    {"The active Part follows the scene's material again (the one shown here).", "Das aktive Teil folgt wieder dem Material der Szene (dem hier gezeigten)."},
    {"Use for the whole scene", "Für die ganze Szene verwenden"},
    {"Use for this Part only", "Nur für dieses Teil verwenden"},
    {"Move along normals", "Entlang Normalen bewegen"},
    {"Mirror left and right", "Links und rechts spiegeln"},
    {"Flip X", "X spiegeln"},
    {"Flip Y", "Y spiegeln"},
    {"Flip Z", "Z spiegeln"},
    {"Swap Y/Z", "Y/Z tauschen"},
    {"Squash", "Stauchen"},
    {"Fit plane", "Ebene anpassen"},
    {"Edge Fade", "Kantenabfall"},
    {"Base Smoothing", "Basisglättung"},
    {"All pieces", "Alle Teile"},
    {"Face loops", "Flächen-Loops"},
    {"Low-poly", "Low-Poly"},
    {"Base mesh", "Basisnetz"},

    // --- Bake ---
    {"Baking", "Baking"},
    {"AO rays", "AO-Strahlen"},
    {"AO reach", "AO-Reichweite"},
    {"Auto distance", "Automatische Distanz"},
    {"Max Frontal Distance", "Maximale vordere Distanz"},
    {"Max Rear Distance", "Maximale hintere Distanz"},
    {"Normal map convention", "Normal-Map-Konvention"},
    {"Export preset", "Export-Voreinstellung"},
    {"EXR displacement", "EXR-Displacement"},
    {"UV view", "UV-Ansicht"},

    // --- Facial shapes, Make sculptable, phone, splats ---
    {"Generate Facial Shapes", "Gesichtsformen generieren"},
    {"Record face take", "Gesichts-Take aufnehmen"},
    {"Play Take", "Take abspielen"},
    {"Load Take", "Take laden"},
    {"Bake Take", "Take baken"},
    {"Clear Baked Take", "Gebakten Take leeren"},
    {"Cancel Bake", "Bake abbrechen"},
    {"Take", "Take"},
    {"Live axes", "Live-Achsen"},
    {"Landmarks", "Landmarks"},
    {"Place Landmarks", "Landmarks platzieren"},
    {"Auto Landmarks", "Automatische Landmarks"},
    {"Clear Landmarks", "Landmarks löschen"},
    {"Place by hand", "Manuell platzieren"},
    {"Good enough - stop", "Gut genug - anhalten"},
    {"Try a test head", "Testkopf ausprobieren"},
    {"Face test", "Gesichtstest"},
    {"From scan", "Aus Scan"},
    {"Keep scan", "Scan behalten"},
    {"Generate from a photo at once", "Sofort aus Foto generieren"},
    {"Capture from view", "Aus Ansicht erfassen"},
    {"Pairing code", "Kopplungscode"},
    {"QR code", "QR-Code"},
    {"Unreal is on another computer", "Unreal auf anderem Computer"},
    {"Receive automatically", "Automatisch empfangen"},
    {"Update after each stroke", "Nach jedem Strich aktualisieren"},
    {"Record a video of the run (needs ffmpeg)", "Video aufnehmen (braucht ffmpeg)"},
    {"Choose Brush", "Pinsel wählen"},
    {"Choose COLMAP", "COLMAP wählen"},
    {"Photos Folder", "Foto-Ordner"},
    {"Find again", "Erneut suchen"},

    // --- VDM, Kelvinlet, brush editing ---
    {"Create VDM", "VDM erstellen"},
    {"Load VDM", "VDM laden"},
    {"New VDM Plane", "Neue VDM-Ebene"},
    {"VDM name", "VDM-Name"},
    {"Plane Res", "Ebenenauflösung"},
    {"Normal tilt", "Normalenneigung"},
    {"Detail Clone", "Detail klonen"},
    {"Clone Spacing", "Klon-Abstand"},
    {"Clone follows stroke", "Klon folgt Strich"},
    {"Drape", "Drapieren"},
    {"Cloth in one place: how the Cloth brush behaves while you sculpt, and dropping a whole Part as fabric.", "Stoff an einem Ort: Wie sich der Cloth-Pinsel beim Bildhauern verhält und das Fallenlassen "
     "eines ganzen Teils als Stoff."},
    {"Cloth brush", "Cloth-Pinsel"},
    {"Fabric, gravity and folds for the brush on the shelf: drag, push or settle cloth by hand.", "Stoff, Schwerkraft und Falten für den Pinsel auf der Leiste: Ziehe, schiebe oder lege Stoff von "
     "Hand ab."},
    {"Drape a Part", "Ein Teil drapieren"},
    {"Lets the active Part fall as cloth until it rests on the other Parts (a shirt on a body).", "Lässt das aktive Teil als Stoff fallen, bis es auf den anderen Teilen aufliegt (ein Hemd auf "
     "einem Körper)."},
    {"Cloth settings...", "Stoffeinstellungen..."},
    {"Opens Tool > Cloth: the Cloth brush settings and Drape together in one place.", "Öffnet Werkzeug > Stoff: Die Einstellungen des Cloth-Pinsels und Drapieren zusammen an einem Ort."},
    {"Quad Remesh is in Remesh",
     "Quad Remesh ist in Remesh"},
    {"A thin part of the sculpt (a tip or a strand) may be missing from the result. Undo to compare.",
     "Ein dünner Teil des Sculpts (eine Spitze oder eine Strähne) fehlt vielleicht im Ergebnis. Zum Vergleichen rückgängig machen."},
    {"The open edge of the result has a small nick: look along the rim. Undo to compare.",
     "Der offene Rand des Ergebnisses hat eine kleine Kerbe: am Rand entlang nachsehen. Zum Vergleichen rückgängig machen."},
    {"Open Remesh",
     "Remesh öffnen"},
    {"Quad Remesh, its Target Quads and options and the Quad Remesh Guides brush are in Tool > Remesh, next to Voxel Remesh. This opens it.",
     "Quad Remesh, seine Target Quads und Optionen und der Pinsel Quad Remesh Guides sind unter Werkzeug > Remesh, neben Voxel Remesh. Das öffnet es."},
    {"Drops the active Part as cloth under gravity until it rests on the other Parts. It shows live; at rest the result is kept as one undo step.", "Lässt das aktive Teil unter Schwerkraft als Stoff fallen, bis es auf den anderen Teilen "
     "aufliegt. Wird live angezeigt; im Ruhezustand wird das Ergebnis als ein Rückgängig-Schritt "
     "beibehalten."},
    {"How big the sculpt is in real life: 1 when it is modelled at real size (a SculptForge unit is a metre). A body 2 units tall that should be a 1.8 m person: 1.11. Cloth drapes by real size. The value was guessed from the size of the scene (centimetres above 20 units, millimetres above 600); move it to set it yourself.", "Wie groß die Skulptur in Wirklichkeit ist: 1, wenn sie in realer Größe modelliert ist (eine "
     "SculptForge-Einheit ist ein Meter). Ein 2 Einheiten hoher Körper, der eine 1,8 m große Person "
     "sein soll: 1,11. Stoff drapiert nach realer Größe. Der Wert wurde anhand der Szenengröße "
     "geschätzt (Zentimeter über 20 Einheiten, Millimeter über 600); bewege ihn, um ihn selbst "
     "einzustellen."},
    {"How the cloth hangs: Silk flows into many fine folds, Cotton medium ones, Denim holds broad folds, Leather barely folds.", "Wie der Stoff fällt: Seide fließt in viele feine Falten, Baumwolle in mittlere, Denim behält "
     "breite Falten, Leder wirft kaum Falten."},
    {"Masked areas hold still, like pins (a waistband, a collar).", "Maskierte Bereiche bleiben fixiert, wie Stecknadeln (ein Hosenbund, ein Kragen)."},
    {"From view", "Aus Ansicht"},
    {"Gusts", "Böen"},
    {"Gusts %.0f%%", "Böen %.0f%%"},
    {"How hard the air blows on the cloth, in metres per second: 0 none, 3 a breeze, 8 makes flags fly, 15 is hard to walk in. It pushes on the cloth's face and skims along it. Change it while the simulation runs, too.", "Wie stark die Luft auf den Stoff bläst, in Metern pro Sekunde: 0 keine, 3 eine Brise, 8 lässt "
     "Fahnen wehen, 15 erschwert das Gehen. Sie drückt auf die Stoffoberfläche und streift daran "
     "entlang. Ändere dies auch während die Simulation läuft."},
    {"How much the wind varies from place to place and moment to moment: the cloth ripples and flaps and never quite settles, so press Keep at the frame you like (it stops by itself after a minute).", "Wie stark der Wind von Ort zu Ort und von Moment zu Moment variiert: Der Stoff kräuselt sich, "
     "flattert und kommt nie ganz zur Ruhe; drücke also bei dem Frame, der dir gefällt, auf Behalten "
     "(er stoppt nach einer Minute von selbst)."},
    {"Lift", "Auftrieb"},
    {"Lift %.0f deg", "Auftrieb %.0f deg"},
    {"Points the wind away from you: it blows from the camera toward the model (heading and lift).", "Richtet den Wind von dir weg aus: Er weht von der Kamera zum Modell (Richtung und Auftrieb)."},
    {"Tilts the wind up from level (a skirt lifts) or down, in degrees.", "Neigt den Wind aus der Waagerechten nach oben (ein Rock hebt sich) oder unten, in Grad."},
    {"Toward", "Richtung"},
    {"Toward %.0f deg", "Richtung %.0f deg"},
    {"Where the wind blows toward, as a heading: 0 is away from the front view, 90 to the right, 180 toward it.", "Wohin der Wind weht, als Kurs: 0 ist von der Vorderansicht weg, 90 nach rechts, 180 darauf zu."},
    {"Wind", "Wind"},
    {"Wind %.1f m/s", "Wind %.1f m/s"},
    {"Pins from mask", "Nadeln aus Maske"},
    {"Resume", "Fortsetzen"},
    {"Simulate", "Simulieren"},
    {"The cloth falls onto the other visible Parts and rests on them (a shirt on a body).", "Der Stoff fällt auf die anderen sichtbaren Teile und liegt auf ihnen auf (ein Hemd auf einem "
     "Körper)."},
    {"Units per metre", "Einheiten pro Meter"},
    {"Units per metre %.2f", "Einheiten pro Meter %.2f"},
    {"Cloth", "Cloth"},
    {"Cloth brush: pick it from the brush shelf. Masked areas hold still, like pins.", "Cloth-Pinsel: Wähle ihn aus der Pinselleiste. Maskierte Bereiche bleiben fixiert, wie Stecknadeln."},
    {"Cloth mode", "Cloth-Modus"},
    {"Collide with other Parts", "Mit anderen Teilen kollidieren"},
    {"Cotton", "Baumwolle"},
    {"Denim", "Denim"},
    {"Drag", "Drag"},
    {"Drag: the surface under the brush follows the stroke as fabric, folding where it bunches up. Push: presses it in along the surface (Alt pulls it out) and the cloth around follows. Settle: only gravity, the surface under the brush sags and drapes over what is below it. Grab: the cloth where the stroke starts is held and follows the brush, the rest trails and folds. Expand and Pinch: spread the cloth out from the brush centre or gather it in (Alt swaps). Inflate: adds fabric under the brush so it balloons out and wrinkles (Alt takes fabric away).", "Drag: Die Oberfläche unter dem Pinsel folgt dem Strich als Stoff und schlägt Falten, wo sie "
     "sich staucht. Push: Drückt sie entlang der Oberfläche nach innen (Alt zieht sie heraus) und der "
     "umgebende Stoff folgt. Settle: Nur Schwerkraft, die Oberfläche unter dem Pinsel sackt ab und "
     "drapiert sich über das Darunterliegende. Grab: Der Stoff am Anfang des Strichs wird gehalten "
     "und folgt dem Pinsel, der Rest zieht nach und wirft Falten. Expand und Pinch: Breiten den Stoff "
     "von der Pinselmitte aus oder raffen ihn zusammen (Alt wechselt). Inflate: Fügt Stoff unter dem "
     "Pinsel hinzu, sodass er sich aufbläht und Falten wirft (Alt nimmt Stoff weg)."},
    {"Fabric", "Stoff"},
    {"Gravity", "Schwerkraft"},
    {"Gravity %.0f", "Schwerkraft %.0f"},
    {"How much of the surface around the brush is simulated, in brush radii. Further out stays put. More reach lets folds travel further and costs more.", "Wie viel der Oberfläche um den Pinsel simuliert wird, in Pinselradien. Weiter außen bleibt "
     "unverändert. Eine größere Reichweite lässt Falten weiter wandern und kostet mehr Leistung."},
    {"How the cloth folds: Silk makes many fine folds, Cotton medium ones, Denim broad ones and Leather a few wide, stiff ones.", "Wie der Stoff Falten wirft: Seide wirft viele feine Falten, Baumwolle mittlere, Denim breite "
     "und Leder wenige breite, steife Falten."},
    {"Leather", "Leder"},
    {"Pulls the simulated cloth down (world down) while you drag, so folds hang. 0 keeps Drag and Push in place; Settle always uses at least 50.", "Zieht den simulierten Stoff beim Ziehen nach unten (Welt-Unten), sodass Falten herabhängen. 0 "
     "hält Drag und Push an Ort und Stelle; Settle verwendet immer mindestens 50."},
    {"Push", "Push"},
    {"Reach", "Reichweite"},
    {"Reach %.1f", "Reichweite %.1f"},
    {"Settle", "Settle"},
    {"Grab", "Grab"},
    {"Expand", "Expand"},
    {"Pinch", "Pinch"},
    {"Soft body", "Soft Body"},
    {"Soft body %.0f", "Soft Body %.0f"},
    {"Self-collision", "Selbstkollision"},
    {"0: the cloth stays where the brush leaves it. Higher: it springs back toward its shape at the start of the stroke, like a stuffed or elastic surface.", "0: Der Stoff bleibt dort, wo der Pinsel ihn verlässt. Höher: Er federt zu seiner Form zu Beginn "
     "des Strichs zurück, wie eine gepolsterte oder elastische Oberfläche."},
    {"Folds push against each other instead of passing through. A little slower on big regions.", "Falten drücken gegeneinander, statt sich zu durchdringen. Bei großen Bereichen etwas langsamer."},
    {"Silk", "Seide"},
    {"Simulation steps per dab: more is softer and settles further, but slower.", "Simulationsschritte pro Tupfer: Mehr ist weicher und setzt sich weiter ab, aber langsamer."},
    {"Steps", "Schritte"},
    {"Steps %d", "Schritte %d"},
    {"The cloth rests on the other visible Parts instead of passing through them (a shirt on a body).", "Der Stoff liegt auf den anderen sichtbaren Teilen auf, anstatt sie zu durchdringen (ein Hemd "
     "auf einem Körper)."},
    {"Refine the selected brush", "Ausgewählten Pinsel verfeinern"},
    {"Preset amount", "Voreinstellungsmenge"},
    {"preset amount", "Voreinstellungsmenge"},
    {"Reset to 1", "Auf 1 zurücksetzen"},
    {"Scatter", "Streuen"},
    {"Loop", "Schleife"},
    {"Letter index", "Buchstabenindex"},
    {"Load image", "Bild laden"},
    {"Invert loaded image", "Geladenes Bild invertieren"},
    {"Dark is high", "Dunkel ist hoch"},
    // --- App.cpp (tools/i18n/coverage.py) ---
    {"Strokes go into the base shape, not a layer.", "Striche gehen in die Basisform, nicht in eine Ebene."},
    {"Select to sculpt into this layer. With subdivision levels, record at any level: a layer keeps its own detail on every level and follows Lower Level / Higher Level and Add Level.", "Wähle dies aus, um in diese Ebene zu sculpten. Bei Unterteilungsstufen kannst du auf jeder "
     "Stufe aufnehmen: Eine Ebene behält ihre eigenen Details auf jeder Stufe und folgt Lower Level / "
     "Higher Level und Add Level."},
    {"Animate this blend shape 0 -> 1 -> 0 (Stop sets it back to 1).",
     "Diese Blend-Shape 0 -> 1 -> 0 animieren (Stop setzt sie auf 1 zurück)."},
    {"Delete this layer on every subdivision level (undoable).",
     "Diese Ebene auf jeder Unterteilungsstufe löschen (widerrufbar)."},
    {"How strongly the layer shows: 0 = off, 1 = as sculpted. One weight for every subdivision level.",
     "Wie stark die Ebene sichtbar ist: 0 = aus, 1 = wie gesculptet. Eine Gewichtung für jede "
     "Unterteilungsstufe."},
    {"Add a sculpt layer with the name typed beside it; strokes go into it.",
     "Eine Sculpt-Ebene mit dem daneben eingegebenen Namen hinzufügen; Striche wandern hinein."},
    {"Hugging Face token", "Hugging-Face-Token"},
    {"Free at huggingface.co/settings/tokens (read access). Raises the free daily allowance in Generate 3D, and "
     "TRELLIS.2 needs it. Empty = the HF_TOKEN environment variable.",
     "Kostenlos unter huggingface.co/settings/tokens (Lesezugriff). Erhöht das kostenlose "
     "Tageskontingent in Generate 3D, und TRELLIS.2 benötigt es. Leer = die Umgebungsvariable "
     "HF_TOKEN."},
    {"Load a built-in test capture (a stylised head as Gaussian splats, with a few floaters) to try Make sculptable "
     "without a scan of your own. splat_test_capture kind=object loads a mug instead.",
     "Lade eine integrierte Testerfassung (ein stilisierter Kopf als Gaussian Splats mit ein paar "
     "Floatern), um Make sculptable ohne eigenen Scan auszuprobieren. splat_test_capture kind=object "
     "lädt stattdessen einen Becher."},
    // --- Config.cpp (tools/i18n/coverage.py) ---
    {"Fill Holes", "Löcher füllen"},
    {"Cap every open boundary of the active Part (a hole, an open bottom, the rim of an extracted shell) with a new "
     "patch sized like the polygons around it, so remeshing and sculpting see a closed surface. The rest of the Part "
     "stays as it is; the patches get a face group of their own (#103).",
     "Schließe jeden offenen Rand des aktiven Teils (ein Loch, einen offenen Boden, den Rand einer "
     "extrahierten Schale) mit einem neuen Patch in Größe der umliegenden Polygone, sodass Remeshing "
     "und Sculpting eine geschlossene Oberfläche vorfinden. Der Rest des Teils bleibt unverändert; "
     "die Patches erhalten eine eigene Flächengruppe (#103)."},
    {"Add a subdivision level: four times the polygons, and the lower levels are kept, so you can step down to shape big forms and back up to the detail. Quads stay quads (Catmull-Clark). Smooth off divides without smoothing.", "Eine Unterteilungsstufe hinzufügen: Vierfache Anzahl an Polygonen, und die niedrigeren Stufen "
     "bleiben erhalten, sodass du herabsteigen kannst, um große Formen zu gestalten, und wieder "
     "hinauf zu den Details. Quads bleiben Quads (Catmull-Clark). Glätten aus unterteilt ohne "
     "Glättung."},
    {"Smooth the next new level (on by default). Off: the new level keeps the hard edges and flat faces of the one below.", "Die nächste neue Stufe glätten (standardmäßig an). Aus: Die neue Stufe behält die harten Kanten "
     "und flachen Flächen der darunterliegenden bei."},
    {"Step one subdivision level down (fewer polygons, for big forms). The detail of the higher levels is kept.",
     "Eine Unterteilungsstufe nach unten wechseln (weniger Polygone, für große Formen). Die Details "
     "der höheren Stufen bleiben erhalten."},
    {"Step one subdivision level up (more polygons, for detail). Edits made below carry the detail along.",
     "Eine Unterteilungsstufe nach oben wechseln (mehr Polygone, für Details). Unten vorgenommene "
     "Bearbeitungen übertragen die Details mit."},
    {"Store the surface above the highest level as micro displacements: hundreds of millions of sculptable triangles "
     "in a fraction of the memory (300M take about 0.4 GB). The Micro slider sets how fine.",
     "Speichere die Oberfläche über der höchsten Stufe als Micro-Displacements: Hunderte Millionen "
     "sculptbarer Dreiecke in einem Bruchteil des Speichers (300M benötigen etwa 0,4 GB). Der "
     "Micro-Schieberegler bestimmt, wie fein."},
    {"Turn the micro level into a regular mesh in a new Part (for export or tools that need real geometry).",
     "Die Micro-Stufe in ein reguläres Netz in einem neuen Teil umwandeln (für den Export oder "
     "Werkzeuge, die echte Geometrie benötigen)."},
    {"Write the micro level as a 32-bit EXR displacement map over the base UVs (next to the project).",
     "Die Micro-Stufe als 32-Bit-EXR-Displacement-Map über den Basis-UVs schreiben (neben dem Projekt)."},
    {"Sculpting: %s", "Sculpting: %s"},
    {"No Part under the cursor", "Kein Teil unter dem Mauszeiger"},
    {"Sculpt the Part under the cursor", "Das Teil unter dem Mauszeiger sculpten"},
    {"Make the Part under the pointer the one you sculpt, without moving the view (each Part keeps its mask). "
     "The same key as Blender's; Preferences > Hotkeys changes it.",
     "Mache das Teil unter dem Zeiger zu dem, das du sculptest, ohne die Ansicht zu bewegen (jedes "
     "Teil behält seine Maske). Dieselbe Taste wie in Blender; Voreinstellungen > Hotkeys ändert sie."},
    {"Duplicate folder", "Ordner duplizieren"},
    {"Duplicate on drag", "Beim Ziehen duplizieren"},
    {"Duplicate together", "Zusammen duplizieren"},
    {"Each drag of a handle copies the unmasked part inside the Part first (a new face group; the original stays where it was, masked) and moves the copy. Ctrl+drag a handle does the same once, without this switch.", "Jedes Ziehen eines Griffs kopiert zuerst den nicht maskierten Teil innerhalb des Teils (neue Flächengruppe; das Original bleibt maskiert an seinem Platz) und verschiebt die Kopie. Strg+Ziehen an einem Griff macht dasselbe einmal, ohne diesen Schalter."},
    {"Grow visible", "Mehr zeigen"},
    {"Shrink visible", "Weniger zeigen"},
    {"Hide edge loop", "Kantenschleife ausblenden"},
    {"Point at an edge and press the key (Ctrl+Shift+E): the loop of faces running through that edge is hidden. Or click this, then click or tap edges; click it again or press Esc to stop. With symmetry on, the mirrored loop too. One undo step each.", "Auf eine Kante zeigen und die Taste drücken (Ctrl+Shift+E): Die Flächenschleife, die durch diese Kante läuft, wird ausgeblendet. Oder hier klicken und dann Kanten anklicken oder antippen; erneut klicken oder Esc beendet. Bei aktiver Symmetrie auch die gespiegelte Schleife. Jeweils ein Rückgängig-Schritt."},
    {"Show edge loop", "Kantenschleife einblenden"},
    {"Point at an edge on the hidden part's border and press the key (Ctrl+Alt+Shift+E): the hidden loop just beyond it comes back. Or click this, then click or tap border edges; click it again or press Esc to stop. One undo step each.", "Auf eine Kante am Rand des ausgeblendeten Teils zeigen und die Taste drücken (Ctrl+Alt+Shift+E): Die ausgeblendete Schleife direkt dahinter erscheint wieder. Oder hier klicken und dann Randkanten anklicken oder antippen; erneut klicken oder Esc beendet. Jeweils ein Rückgängig-Schritt."},
    {"Show one more ring of faces around the shown part (Ctrl+]); press again to keep walking outwards. With symmetry on, the mirrored side grows too. One undo step.", "Zeigt einen weiteren Flächenring um den sichtbaren Teil (Ctrl+]); erneut drücken, um weiter nach außen zu gehen. Bei aktiver Symmetrie wächst auch die gespiegelte Seite. Ein Rückgängig-Schritt."},
    {"Hide the outermost ring of faces of the shown part (Ctrl+[); press again to keep walking inwards (takes back what Grow visible added). With symmetry on, the mirrored side shrinks too. One undo step.", "Blendet den äußersten Flächenring des sichtbaren Teils aus (Ctrl+[); erneut drücken, um weiter nach innen zu gehen (nimmt zurück, was Mehr zeigen hinzugefügt hat). Bei aktiver Symmetrie schrumpft auch die gespiegelte Seite. Ein Rückgängig-Schritt."},
    {"Grow by groups", "Nach Gruppen erweitern"},
    {"Shrink by groups", "Nach Gruppen verkleinern"},
    {"Show the whole face groups next to the shown part, one ring a press (isolate a group, then grow to its neighbours). One undo step.", "Zeigt die ganzen Flächengruppen neben dem sichtbaren Teil, ein Ring pro Klick (eine Gruppe isolieren, dann zu den Nachbarn erweitern). Ein Rückgängig-Schritt."},
    {"Hide the shown face groups that touch the hidden part, one ring a press (takes back what Grow by groups added). One undo step.", "Blendet die sichtbaren Flächengruppen aus, die den ausgeblendeten Teil berühren, ein Ring pro Klick (nimmt zurück, was Nach Gruppen erweitern hinzugefügt hat). Ein Rückgängig-Schritt."},
    {"Duplicate Part", "Teil duplizieren"},
    {"Copy the active Part, with its layers and attributes, and make the copy active (also in the Parts list's "
     "right-click menu).",
     "Kopiere das aktive Teil mit seinen Ebenen und Attributen und mache die Kopie aktiv (auch im "
     "Kontextmenü der Teileliste)."},
    {"Make a shell from the masked part of the Part (a helmet, a strap, clothing), shown as a preview below it. "
     "Change Thickness, Edge Smooth, Both Sides, Corners or Border and it updates; Accept keeps it as a new Part.",
     "Erstelle eine Schale aus dem maskierten Bereich des Teils (ein Helm, ein Riemen, Kleidung), die "
     "darunter als Vorschau angezeigt wird. Ändere Dicke, Kantenglättung, Beide Seiten, Ecken oder "
     "Rand, und sie aktualisiert sich; Akzeptieren behält sie als neues Teil bei."},
    {"Keep the Extract preview as a new Part below this one. Ctrl+Z takes it away again.",
     "Behalte die Extract-Vorschau als neues Teil unter diesem bei. Ctrl+Z nimmt sie wieder weg."},
    {"Grow the extracted shell both inward and outward from the surface, instead of outward only.",
     "Die extrahierte Schale sowohl nach innen als auch nach außen von der Oberfläche aus wachsen "
     "lassen, statt nur nach außen."},
    {"Triangle corners: where the extracted edge turns sharply, the rim is made of triangles instead of quads.",
     "Dreiecksecken: Wo die extrahierte Kante scharf abbiegt, besteht der Rand aus Dreiecken statt Quads."},
    {"Triangle border: the whole rim of the extracted shell is made of triangles instead of quads.",
     "Dreiecksrand: Der gesamte Rand der extrahierten Schale besteht aus Dreiecken statt Quads."},
    {"Mirror the + side of the Part onto the - side across the chosen axis and weld the seam into one watertight "
     "mesh. Face Groups and vertex paint come along. To keep the other side, Symmetry > Mirror first.",
     "Spiegle die +-Seite des Teils über die gewählte Achse auf die --Seite und verschweiße die Naht "
     "zu einem wasserdichten Netz. Flächengruppen und Vertex-Malen werden übernommen. Um die andere "
     "Seite zu behalten, zuerst Symmetrie > Spiegeln verwenden."},
    {"+ to -",
     "+ zu -"},
    {"- to +",
     "- zu +"},
    {"Copies the side you sculpted last onto the other.",
     "Kopiert die zuletzt bearbeitete Seite auf die andere."},
    {"Make Symmetric copies the + side onto the - side (X: the model's left onto its right).",
     "Make Symmetric kopiert die +-Seite auf die --Seite (X: die linke Seite des Modells auf die rechte)."},
    {"Make Symmetric copies the - side onto the + side (X: the model's right onto its left).",
     "Make Symmetric kopiert die --Seite auf die +-Seite (X: die rechte Seite des Modells auf die linke)."},
    {"Make Symmetric keeps the side you sculpted last and copies it onto the other. Until you have sculpted this Part, the + side is used.",
     "Make Symmetric behält die zuletzt bearbeitete Seite und kopiert sie auf die andere. Solange dieses Teil noch nicht bearbeitet wurde, gilt die +-Seite."},
    {"Mirror one side of the Part onto the other across the chosen axis and weld the seam into one watertight mesh. The arrows beside it pick which side is copied: + to -, - to +, or the side you sculpted last. Face Groups and vertex paint come along.",
     "Spiegle eine Seite des Teils über die gewählte Achse auf die andere und verschweiße die Naht zu einem wasserdichten Netz. Die Pfeile daneben wählen die kopierte Seite: + zu -, - zu + oder die zuletzt bearbeitete Seite. Flächengruppen und Vertex-Malen werden übernommen."},
    {"Sculpt this Part once: until then + is copied onto -.",
     "Bearbeite dieses Teil einmal: bis dahin wird + auf - kopiert."},
    {"Visible Parts", "Sichtbare Teile"},
    {"Mirror flips only this Part, or every visible Part about the same plane so the Eyes follow the head.",
     "Spiegeln dreht nur dieses Teil oder alle sichtbaren Teile an derselben Ebene, damit die Augen dem Kopf folgen."},
    {"Other Parts go with this one (Eyes, linked copies): pick Visible Parts to mirror them too.",
     "Andere Teile gehören zu diesem (Augen, verknüpfte Kopien): Wähle Sichtbare Teile, um sie mitzuspiegeln."},
    {"Flip the Part across the chosen axis, through the origin (the plane symmetry and Make Symmetric use).", "Spiegle das Teil über die gewählte Achse durch den Ursprung (die Ebene, die Symmetrie und Make "
     "Symmetric verwenden)."},
    {"An axis Make Symmetric mirrors across (several: one after the other).", "Eine Achse, über die Make Symmetric spiegelt (mehrere: nacheinander)."},
    {"An axis Mirror flips along (several: one after the other).",
     "Eine Achse, entlang derer Spiegeln umkehrt (mehrere: nacheinander)."},
    {"New from Starter Mesh...", "Neu aus Starter-Netz..."},
    {"Start from a base mesh: human head, bust, full body, hand, foot, ear, eye, stylised and creature heads, torso, "
     "or a bevelled box, cylinder, capsule or ring (Library > Tool > Starter meshes).",
     "Starte von einem Basisnetz: Menschlicher Kopf, Büste, ganzer Körper, Hand, Fuß, Ohr, Auge, "
     "stilisierte und Kreaturenköpfe, Torso oder eine abgeschrägte Box, Zylinder, Kapsel oder Ring "
     "(Bibliothek > Werkzeug > Starter meshes)."},
    {"Open a project (.sfproj), a model (.obj, .glb, .fbx, .stl, .ply, .usd ...) or splats.",
     "Öffne ein Projekt (.sfproj), ein Modell (.obj, .glb, .fbx, .stl, .ply, .usd ...) oder Splats."},
    {"Save the project (.sfproj: every Part, layer, brush and setting). Asks for a name the first time.",
     "Speichere das Projekt (.sfproj: Jedes Teil, jede Ebene, jeder Pinsel und jede Einstellung). "
     "Fragt beim ersten Mal nach einem Namen."},
    {"Save the project under a new name.", "Speichere das Projekt unter einem neuen Namen."},
    {"Save Visible Parts As...", "Sichtbare Teile speichern unter..."},
    {"Save a copy of the project (.sfproj) with only the visible Parts, and their materials and layers. The open project stays as it is.",
     "Speichere eine Kopie des Projekts (.sfproj) mit nur den sichtbaren Teilen und deren Materialien "
     "und Ebenen. Das geöffnete Projekt bleibt unverändert."},
    {"Export the model as glTF binary, with sculpt layers as blend shapes (morph targets).",
     "Exportiere das Modell als glTF-Binärdatei mit Sculpt-Ebenen als Blend-Shapes (Morph Targets)."},
    {"Save the visible Parts as one binary STL, for 3D printing.",
     "Speichere die sichtbaren Teile als eine binäre STL für den 3D-Druck."},
    {"Export a game-ready FBX and import it into the running Unreal Editor (Python remote execution).",
     "Exportiere ein spielbereites FBX und importiere es in den laufenden Unreal Editor "
     "(Python-Remote-Ausführung)."},
    {"Send the visible Parts back to Blender (the SculptForge add-on): objects that came from Blender update in "
     "place, keeping their transform, materials and modifiers; new Parts become new objects.",
     "Sende die sichtbaren Teile zurück an Blender (das SculptForge-Add-on): Objekte, die aus Blender "
     "stammen, werden an Ort und Stelle aktualisiert, wobei Transformation, Materialien und "
     "Modifikatoren erhalten bleiben; neue Teile werden zu neuen Objekten."},
    {"Load what Blender last sent with the add-on's Send to SculptForge. Each object updates its Part (undoable) or "
     "becomes a new one; this happens by itself while Receive automatically is on.",
     "Lade, was Blender zuletzt mit Send to SculptForge des Add-ons gesendet hat. Jedes Objekt "
     "aktualisiert sein Teil (widerrufbar) oder wird zu einem neuen; dies geschieht von selbst, "
     "solange Automatisch empfangen aktiviert ist."},
    {"Send to Maya", "An Maya senden"},
    {"Send the visible Parts to Maya (OBJ with quads and UVs) through the exchange folder you chose; Get from "
     "SculptForge on Maya's SculptForge shelf loads them, replacing the objects they came from by name.",
     "Sende die sichtbaren Teile über den gewählten Austauschordner an Maya (OBJ mit Quads und UVs); "
     "Get from SculptForge auf Mayas SculptForge-Leiste lädt sie und ersetzt die Ursprungsobjekte "
     "nach Namen."},
    {"Get from Maya", "Von Maya holen"},
    {"Load what Maya last sent with the shelf's Send to SculptForge. Each object replaces the Part with its name "
     "(undoable) or becomes a new one.",
     "Lade, was Maya zuletzt mit Send to SculptForge der Leiste gesendet hat. Jedes Objekt ersetzt "
     "das Teil mit seinem Namen (widerrufbar) oder wird zu einem neuen."},
    {"Exchange folder...", "Austauschordner..."},
    {"Choose the folder SculptForge and Maya exchange meshes through (pick the same one in Maya's shelf script). "
     "SculptForge reads and writes only there: when you send or get, and when Maya sends while Get automatically is on.",
     "Wähle den Ordner, über den SculptForge und Maya Netze austauschen (wähle denselben im "
     "Leistenskript von Maya). SculptForge liest und schreibt nur dort: Wenn du sendest oder abrufst "
     "und wenn Maya sendet, während Automatisch empfangen aktiviert ist."},
    {"Add the brush on the clipboard: a brush code someone shared, or the text of a .sfbrush file.",
     "Füge den Pinsel aus der Zwischenablage hinzu: Ein Pinselcode, den jemand geteilt hat, oder der "
     "Text einer .sfbrush-Datei."},
    {"Every brush keeps its own Size, Intensity, Falloff, Colour intensity, stroke and alpha while you work. This "
     "saves the current brush's, so it starts with them every time SculptForge opens.",
     "Jeder Pinsel behält beim Arbeiten seine eigene Größe, Intensität, Abfall, Farbintensität, "
     "Strich und Alpha. Dies speichert die Einstellungen des aktuellen Pinsels, sodass er bei jedem "
     "Öffnen von SculptForge damit startet."},
    {"Put the current brush's Size, Intensity, Falloff, Colour intensity, stroke and alpha back to the values "
     "SculptForge ships with, and forget what Save Brush Settings stored for it.",
     "Setze Größe, Intensität, Abfall, Farbintensität, Strich und Alpha des aktuellen Pinsels auf die "
     "Standardwerte von SculptForge zurück und verwirf, was Save Brush Settings dafür gespeichert hat."},
    {"On: Size and Intensity stay as they are when you pick another brush (as before 0.10.8); Falloff, Colour "
     "intensity, the stroke and the alpha still follow each brush. Off (the default): every brush keeps its own.",
     "Ein: Größe und Intensität bleiben unverändert, wenn du einen anderen Pinsel wählst (wie vor "
     "0.10.8); Abfall, Farbintensität, Strich und Alpha folgen weiterhin jedem Pinsel. Aus "
     "(Standard): Jeder Pinsel behält seine eigenen."},
    {"Make the brush 10% smaller (hold to repeat; Shift+[ steps one pixel).",
     "Mache den Pinsel 10% kleiner (halten zum Wiederholen; Shift+[ springt um ein Pixel)."},
    {"Make the brush 10% larger (hold to repeat; Shift+] steps one pixel).",
     "Mache den Pinsel 10% größer (halten zum Wiederholen; Shift+] springt um ein Pixel)."},
    {"Mirror strokes across the X axis (left / right).", "Striche über die X-Achse spiegeln (links / rechts)."},
    {"Show the mesh's polygons (quads and triangles) over the surface.",
     "Polygone des Netzes (Quads und Dreiecke) über der Oberfläche anzeigen."},
    {"Fit the whole model in the view.", "Gesamtes Modell in die Ansicht einpassen."},
    {"Center on origin", "Am Ursprung zentrieren"},
    {"Drop to floor", "Auf den Boden absenken"},
    {"Fit every visible Part in the view (bind a key to it: F frames the active Part on the Classic sculpting keys).", "Jedes sichtbare Teil in die Ansicht einpassen (weise dem eine Taste zu: F fokussiert das aktive "
     "Teil bei den klassischen Sculpting-Tasten)."},
    {"Fit the whole model in the view. Classic sculpting keys, with several Parts: F frames the active Part, F twice quickly frames the whole scene.", "Gesamtes Modell in die Ansicht einpassen. Klassische Sculpting-Tasten bei mehreren Teilen: F "
     "fokussiert das aktive Teil, zweimal schnell F fokussiert die gesamte Szene."},
    {"Frame double-tap", "Frame-Doppeltippen"},
    {"Frame double-tap %.0f ms", "Frame-Doppeltippen %.0f ms"},
    {"Frame scene", "Szene einpassen"},
    {"Move the Part so the centre of its bounding box sits at the world origin 0,0,0, as one undo step (with All Parts: every visible Part together, keeping how they sit to each other).", "Verschiebe das Teil so, dass das Zentrum seines Begrenzungsrahmens am Weltursprung 0,0,0 liegt, "
     "als ein Rückgängig-Schritt (mit Alle Teile: Alle sichtbaren Teile zusammen, unter Beibehaltung "
     "ihrer relativen Lage)."},
    {"Move the Part straight down (or up) until its lowest point rests on the floor, Y = 0, as one undo step (with All Parts: every visible Part together).", "Bewege das Teil gerade nach unten (oder oben), bis sein tiefster Punkt auf dem Boden ruht, Y = "
     "0, als ein Rückgängig-Schritt (mit Alle Teile: Alle sichtbaren Teile zusammen)."},
    {"With several Parts, F frames the active Part and F twice within this time frames the whole scene. 0: F always frames the whole scene.", "Bei mehreren Teilen fokussiert F das aktive Teil und zweimal F innerhalb dieser Zeit die "
     "gesamte Szene. 0: F fokussiert immer die gesamte Szene."},
    {"Take the paint colour from the model under the cursor.", "Malfarbe vom Modell unter dem Mauszeiger aufnehmen."},
    {"Every shortcut and mouse gesture, generated from the commands themselves.",
     "Jeder Kurzbefehl und jede Mausgeste, direkt aus den Befehlen generiert."},
    {"The SculptForge user guide: every tool explained, with search. Hold Ctrl over a control and press F1 to open "
     "the chapter about it.",
     "Das SculptForge-Benutzerhandbuch: Jedes Werkzeug erklärt, mit Suchfunktion. Halte Ctrl über "
     "einem Bedienelement und drücke F1, um das entsprechende Kapitel zu öffnen."},
    {"Your first sculpt (10 min)", "Dein erster Sculpt (10 min)"},
    {"A step-by-step lesson for complete beginners: a cute owl head from the default sphere, painted and rendered, in "
     "about ten minutes.",
     "Eine Schritt-für-Schritt-Lektion für absolute Anfänger: Ein süßer Eulenkopf aus der "
     "Standardkugel, bemalt und gerendert, in etwa zehn Minuten."},
    {"Quick tour", "Schnelle Tour"},
    {"Short slides for sculptors who know another app: where remeshing, dynamic topology, Parts, posing, texturing and rendering are, each with a Show me button.",
     "Kurze Folien für Bildhauer, die eine andere App kennen: wo Remeshing, dynamische Topologie, Teile, Posing, Texturierung und Rendering sind, jeweils mit einer Zeig-es-mir-Schaltfläche."},
    {"What changed in this version and the ones before it (opens once by itself after an update).",
     "Was sich in dieser Version und den Vorgängern geändert hat (öffnet sich nach einem Update "
     "einmal von selbst)."},
    {"Ask the SculptForge website whether a newer version is out. SculptForge also checks by itself once a day "
     "(Preferences > Updates).",
     "Auf der SculptForge-Website nachsehen, ob eine neuere Version verfügbar ist. SculptForge prüft "
     "auch einmal täglich selbstständig (Voreinstellungen > Updates)."},
    {"Version, licence and the open-source components SculptForge is built with.",
     "Version, Lizenz und die Open-Source-Komponenten, mit denen SculptForge erstellt wurde."},
    {"SculptForge is free and stays free. A membership adds each release about two weeks early, starting with SculptForge 2027, Member Requests (one request a month, built first and credited to you), a vote on what we build next and your name in the credits: opens sculptforge.app/support.html in your browser. Nothing in the app changes either way.",
     "SculptForge ist kostenlos und bleibt kostenlos. Eine Mitgliedschaft bietet jede Version etwa zwei Wochen früher, ab SculptForge 2027, Member Requests (eine Anfrage pro Monat, zuerst umgesetzt und dir zugeschrieben), eine Stimme darüber, was wir als Nächstes entwickeln, und deinen Namen in den Credits: öffnet sculptforge.app/support.html in deinem Browser. In der App ändert sich so oder so nichts."},
    {"The official SculptForge community on Discord: questions, tips and work in progress. Opens the invite in your "
     "browser. Bugs still go to Report a problem (GitHub issues).",
     "Die offizielle SculptForge-Community auf Discord: Fragen, Tipps und aktuelle Arbeiten. Öffnet "
     "die Einladung im Browser. Fehler gehören weiterhin in Problem melden (GitHub-Issues)."},
    {"The welcome note shown the first time SculptForge starts.",
     "Der Begrüßungstext, der beim ersten Start von SculptForge angezeigt wird."},
    {"Open the SculptForge website and user guide in your browser.",
     "Öffne die SculptForge-Website und das Benutzerhandbuch in deinem Browser."},
    {"Open the issue tracker in your browser.", "Öffne den Issue-Tracker in deinem Browser."},
    {"Copies the last 60 lines of sculptforge.log, so you can paste them into a problem report where a file can't be "
     "attached or found.",
     "Kopiert die letzten 60 Zeilen von sculptforge.log, damit du sie in einen Problembericht "
     "einfügen kannst, wenn eine Datei nicht angehängt oder gefunden werden kann."},
    {"Open the folder with sculptforge.log: what SculptForge did and, after a crash, what crashed. "
     "sculptforge-previous.log beside it is the last session's. Attach both to a problem report.",
     "Öffne den Ordner mit sculptforge.log: Was SculptForge getan hat und nach einem Absturz, was "
     "abgestürzt ist. Das daneben liegende sculptforge-previous.log stammt aus der letzten Sitzung. "
     "Hänge beide an einen Problembericht an."},
    {"While on, sculptforge-trace.log in the log folder records what makes SculptForge slow: every frame over 33 ms "
     "with where its time went, strokes, uploads to the GPU, remeshes and other background jobs, the mesh size and "
     "levels, and the GPU and driver. Turn it on, do what is slow, turn it off and attach the file to your report. A "
     "small file on this computer only; off by default and costs nothing when off.",
     "Während aktiv, zeichnet sculptforge-trace.log im Protokollordner auf, was SculptForge "
     "verlangsamt: Jeden Frame über 33 ms inklusive Zeitverteilung, Striche, Uploads auf die GPU, "
     "Remeshes und andere Hintergrundaufgaben, die Netzgröße und -stufen sowie GPU und Treiber. "
     "Aktiviere es, führe die langsame Aktion aus, deaktiviere es und hänge die Datei an deinen "
     "Bericht an. Eine kleine Datei nur auf diesem Computer; standardmäßig aus und verursacht "
     "deaktiviert keinerlei Leistungseinbußen."},
    {"Submit a request for a fix or a suggestion: opens the bug report and feature request forms in your browser.",
     "Eine Fehlerkorrektur anfordern oder einen Vorschlag einreichen: Öffnet die Formulare für "
     "Fehlerberichte und Funktionsanfragen in deinem Browser."},
    {"Search every command, brush and setting by name and run it. Commands that need parameters open in the console.",
     "Suche jeden Befehl, Pinsel und jede Einstellung nach Namen und führe sie aus. Befehle, die "
     "Parameter benötigen, öffnen sich in der Konsole."},
    {"The script console: every command you run appears as a script line, and you can type commands yourself.",
     "Die Skriptkonsole: Jeder ausgeführte Befehl erscheint als Skriptzeile, und du kannst Befehle "
     "selbst eintippen."},
    {"Run a text file of script statements, one per line (# starts a comment).",
     "Führe eine Textdatei mit Skriptanweisungen aus, eine pro Zeile (# leitet einen Kommentar ein)."},
    {"Put every command run this session on the clipboard as a script, ready to replay (a macro recorder).",
     "Lege jeden in dieser Sitzung ausgeführten Befehl als Skript in die Zwischenablage, bereit zum "
     "Wiederholen (ein Makro-Rekorder)."},
    {"Empty the console log (the session script is kept).",
     "Konsolenprotokoll leeren (das Sitzungsskript bleibt erhalten)."},
    {"Write the preferences and shortcuts to disk now. Not needed: they save themselves a moment after every change.",
     "Schreibe die Voreinstellungen und Tastenkürzel jetzt auf die Festplatte. Nicht erforderlich: "
     "Sie speichern sich kurz nach jeder Änderung von selbst."},
    {"Save the layout, shortcuts and interface preferences to a file you can share.",
     "Speichere Layout, Tastenkürzel und Oberflächeneinstellungen in einer Datei, die du teilen kannst."},
    {"Rearrange the shelves: Ctrl+Alt+drag any button onto a shelf to add or move it, or off the shelves to remove it. (At any time, Customize off too, hold Alt and drag any button, checkbox, slider or choice from a palette onto a shelf.)",
     "Ordne die Leisten neu an: Ziehe mit Ctrl+Alt eine beliebige Schaltfläche auf eine Leiste, um "
     "sie hinzuzufügen oder zu verschieben, oder von den Leisten herunter, um sie zu entfernen. "
     "(Jederzeit, auch bei Anpassen aus, Alt gedrückt halten und eine beliebige Schaltfläche, ein "
     "Kontrollkästchen, einen Schieberegler oder eine Auswahl aus einer Palette auf eine Leiste "
     "ziehen.)"},
    {"The short notes SculptForge shows over the 3D view (a mode that is on, the next step of a tool). Off hides them "
     "all; each also has its own Don't show again.",
     "Die kurzen Hinweise, die SculptForge über der 3D-Ansicht anzeigt (ein aktiver Modus, der "
     "nächste Schritt eines Werkzeugs). Aus blendet alle aus; jeder hat auch sein eigenes Nicht mehr "
     "anzeigen."},
    {"Hover and focus highlights change colour only: no easing, and tiles don't lift or grow.",
     "Hover- und Fokus-Hervorhebungen ändern nur die Farbe: Kein Easing, und Kacheln heben sich weder "
     "an noch vergrößern sie sich."},
    {"Off: File and Edit come first in the palette bar and Help last, the rest A to Z. On: every palette A to Z.",
     "Aus: Datei und Bearbeiten stehen in der Palettenleiste an erster Stelle und Hilfe an letzter, "
     "der Rest von A bis Z. Ein: Jede Palette von A bis Z."},
    {"Follow the display the window is on (Windows: Settings > Display > Scale, per monitor; macOS and Wayland: the "
     "display's scaling; X11: the desktop's font DPI). Untick, or move the slider, to choose a size.",
     "Dem Bildschirm folgen, auf dem sich das Fenster befindet (Windows: Einstellungen > Anzeige > "
     "Skalierung, pro Monitor; macOS und Wayland: Skalierung der Anzeige; X11: Schrift-DPI des "
     "Desktops). Deaktiviere das Kontrollkästchen oder bewege den Schieberegler, um eine Größe zu "
     "wählen."},
    {"Size of text and controls, 70% to 300%, applied when you let the slider go (double-click it to type a value). "
     "Below 100% the buttons keep a little more room around their text, so they stay easy to hit. The size is "
     "remembered for the monitor the window is on, so a laptop screen and a 4K monitor can each have their own.",
     "Größe von Text und Bedienelementen, 70% bis 300%, angewendet beim Loslassen des Schiebereglers "
     "(doppelklicken, um einen Wert einzutippen). Unter 100% behalten die Schaltflächen etwas mehr "
     "Platz um ihren Text, damit sie leicht zu treffen bleiben. Die Größe wird für den Monitor "
     "gespeichert, auf dem sich das Fenster befindet, sodass ein Laptop-Bildschirm und ein 4K-Monitor "
     "jeweils ihre eigene Größe haben können."},
    {"Aa Bb 123", "Aa Bb 123"},
    {"Free: dragging turns the model about the screen's axes and can roll it over the top; press Shift while rotating "
     "to snap to the nearest front, side, top or bottom view. Turntable: the model stays upright and turns about its "
     "vertical axis, as in Blender or Maya. X axis, Z axis: it turns about that world axis only (View > Orbit lock).",
     "Frei: Ziehen dreht das Modell um die Bildschirmachsen und kann es über Kopf rollen; drücke beim "
     "Drehen Shift, um an der nächsten Vorder-, Seiten-, Drauf- oder Unteransicht einzurasten. "
     "Drehteller: Das Modell bleibt aufrecht und dreht sich um seine vertikale Achse wie in Blender "
     "oder Maya. X-Achse, Z-Achse: Es dreht sich nur um diese Weltachse (Ansicht > Orbit-Sperre)."},
    {"Keeps the interface below the camera notch of MacBooks (and other laptops) when SculptForge fills the screen. "
     "Automatic asks the system (macOS) or recognises a notched MacBook display (Linux).",
     "Hält die Benutzeroberfläche unter der Kamera-Notch von MacBooks (und anderen Laptops), wenn "
     "SculptForge den Bildschirm ausfüllt. Automatisch fragt das System (macOS) ab oder erkennt ein "
     "MacBook-Display mit Notch (Linux)."},
    {"Click, then press the new key. Esc cancels, Backspace clears. Orange: changed from the default.",
     "Klicke und drücke dann die neue Taste. Esc bricht ab, Backspace löscht. Orange: Vom Standard "
     "geändert."},
    {"Undo every shortcut change.", "Alle Kurzbefehlsänderungen rückgängig machen."},
    {"Open Library on the Project tab when SculptForge starts.",
     "Öffne die Bibliothek beim Start von SculptForge auf dem Projekt-Reiter."},
    {"How many rows of thumbnails the Library strip shows.",
     "Wie viele Zeilen von Miniaturbildern die Bibliotheksleiste anzeigt."},
    {"Library opens along the top edge of the canvas.", "Die Bibliothek öffnet sich am oberen Rand des Arbeitsbereichs."},
    {"Library opens above the bottom shelf.", "Die Bibliothek öffnet sich über der unteren Leiste."},
    {"Where your projects, tools, brushes, alphas, images, splats and Snapshots live. Library shows it as User.",
     "Wo deine Projekte, Werkzeuge, Pinsel, Alphas, Bilder, Splats und Snapshots liegen. Die "
     "Bibliothek zeigt dies als User an."},
    {"Colours", "Farben"},
    {"Forge Terminal's colour scheme, from well-known open-source terminal themes.",
     "Farbschema von Forge Terminal aus bekannten Open-Source-Terminal-Themes."},
    {"Uses your Omarchy theme's colours when Omarchy is installed (read from its theme folder; SculptForge never "
     "changes it). After switching themes, toggle this to pick up the new colours.",
     "Verwendet die Farben deines Omarchy-Themes, wenn Omarchy installiert ist (aus dessen "
     "Theme-Ordner gelesen; SculptForge ändert ihn nie). Schalte dies nach dem Wechseln von Themes "
     "um, um die neuen Farben zu übernehmen."},
    {"Faint scanlines and a glow around the focused panel, on the interface only (never on the 3D view). Off by "
     "default.",
     "Zarte Scanlines und ein Leuchten um das aktive Panel, nur auf der Benutzeroberfläche (nie in "
     "der 3D-Ansicht). Standardmäßig aus."},
    {"The borders around the panels in Forge Terminal, Phosphor and Blueprint. Subtle (the default): faint, and "
     "nothing lights up under the pointer. Off: no borders, the gaps alone separate the panels. On: clear borders, "
     "the panel under the pointer a faint step lighter.",
     "Die Ränder um die Panels in Forge Terminal, Phosphor und Blueprint. Subtil (Standard): zart, "
     "und unter dem Zeiger leuchtet nichts auf. Aus: keine Ränder, die Lücken allein trennen die "
     "Panels. Ein: deutliche Ränder, das Panel unter dem Zeiger eine Stufe heller."},
    {"How strong the panel borders are (0-100%), on top of Outlines: 100% draws them as Subtle or On does, lower "
     "fades them into the panels (#98). Ctrl+click to type.",
     "Wie stark die Panel-Ränder sind (0-100%), zusätzlich zu Outlines: 100% zeichnet sie wie Subtil "
     "oder Ein, niedrigere Werte lassen sie in die Panels übergehen (#98). Ctrl+Klick zum Eintippen."},
    {"SculptForge layout", "SculptForge-Layout"},
    {"Menus by task (File, Edit, Sculpt, Paint, Mesh, View, Render, Help), a status bar and a one-row tool shelf. "
     "Every palette is a section of one menu, and F3 finds them all.",
     "Menüs nach Aufgabe (File, Edit, Sculpt, Paint, Mesh, View, Render, Help), eine Statusleiste und "
     "eine einzeilige Werkzeugleiste. Jede Palette ist ein Abschnitt eines Menüs, und F3 findet sie "
     "alle."},
    {"Classic layout", "Klassisches Layout"},
    {"The alphabetical palette bar and the two-row top shelf.",
     "Die alphabetische Palettenleiste und die zweizeilige obere Leiste."},
    // --- Console.cpp (tools/i18n/coverage.py) ---
    {"Hide the console. The log and the session script are kept.",
     "Blende die Konsole aus. Das Protokoll und das Sitzungsskript bleiben erhalten."},
    {"Runs SculptForge script: one command per line or separated by ';', parameters as name=value (quote text with "
     "spaces). Tab completes, Up/Down recalls, help lists every command.",
     "Führt SculptForge-Skripte aus: ein Befehl pro Zeile oder durch ';' getrennt, Parameter als "
     "name=value (Text mit Leerzeichen in Anführungszeichen setzen). Tab vervollständigt, Auf/Ab ruft "
     "ab, help listet alle Befehle auf."},
    // --- Gizmo.cpp (tools/i18n/coverage.py) ---
    {"Draw mode: brushes sculpt and paint (leaves the Gizmo).",
     "Zeichenmodus: Pinsel skulptieren und malen (verlässt das Gizmo)."},
    {"Gizmo, Move: drag an arrow to move along an axis, a square to move in a plane, the centre to move in the view. "
     "Masked parts stay; Shift snaps to the grid; Alt+drag moves only the gizmo. W again: back to Draw.",
     "Gizmo, Move: Ziehe an einem Pfeil zum Verschieben entlang einer Achse, an einem Quadrat für "
     "eine Ebene, an der Mitte für die Ansicht. Maskierte Teile bleiben; Shift rastet am Raster ein; "
     "Alt+Ziehen bewegt nur das Gizmo. Erneut W: zurück zu Draw."},
    {"Gizmo, Scale: drag a ball to stretch along an axis or the centre to scale evenly (right or up: bigger). Shift "
     "snaps to 10% steps. E again: back to Draw.",
     "Gizmo, Scale: Ziehe an einer Kugel zum Strecken entlang einer Achse oder an der Mitte zum "
     "gleichmäßigen Skalieren (rechts oder oben: größer). Shift rastet in 10%-Schritten ein. Erneut "
     "E: zurück zu Draw."},
    {"Gizmo, All: move, rotate and scale handles at once. Arrows and squares move, the centre moves in the view, "
     "rings turn, the ball on each axis stretches along it and the four outer tabs scale evenly. Shift snaps. "
     "Shift+W again: back to Draw.",
     "Gizmo, All: Griffe für Verschieben, Drehen und Skalieren zugleich. Pfeile und Quadrate "
     "verschieben, die Mitte verschiebt in der Ansicht, Ringe drehen, die Kugel auf jeder Achse "
     "streckt daran entlang und die vier äußeren Reiter skalieren gleichmäßig. Shift rastet ein. "
     "Erneut Shift+W: zurück zu Draw."},
    {"Gizmo, Rotate: drag a ring to turn about that axis, the outer ring to turn in the view. Mask the body and put "
     "the pivot at a joint to pose a limb. Shift snaps to 15 degrees. R again: back to Draw.",
     "Gizmo, Rotate: Ziehe an einem Ring zum Drehen um diese Achse, am äußeren Ring zum Drehen in der "
     "Ansicht. Maskiere den Körper und setze den Pivot auf ein Gelenk, um ein Glied zu posieren. "
     "Shift rastet auf 15 Grad ein. Erneut R: zurück zu Draw."},
    {"Put the gizmo back at the centre of what moves (the Part, or its unmasked part) with world axes.",
     "Setze das Gizmo mit Weltachsen zurück in die Mitte des bewegten Objekts (das Teil oder dessen "
     "unmaskierter Teil)."},
    {"Put the pivot on the surface: click this, then click the model (or Alt+click the model at any time). With "
     "Surface orientation the axes follow the surface there (Y along the normal).",
     "Setze den Pivot auf die Oberfläche: Klicke hierauf und dann auf das Modell (oder jederzeit "
     "Alt+Klick auf das Modell). Mit Surface-Ausrichtung folgen die Achsen dort der Oberfläche (Y "
     "entlang der Normale)."},
    {"The gizmo's axes are the world's X, Y and Z.", "Die Achsen des Gizmos sind X, Y und Z der Welt."},
    {"The gizmo's axes follow the surface where the pivot was snapped (Y along the normal) and turn with your "
     "rotations, for moving a part along itself.",
     "Die Achsen des Gizmos folgen der Oberfläche, an der der Pivot eingerastet ist (Y entlang der "
     "Normale), und drehen sich mit deinen Rotationen mit, um ein Teil an sich selbst entlang zu "
     "bewegen."},
    {"Masked parts stay where they are and partly masked parts move partly (on by default). Off: the whole Part moves "
     "whatever the mask.",
     "Maskierte Teile bleiben, wo sie sind, und teilweise maskierte Teile bewegen sich teilweise "
     "(standardmäßig aktiv). Aus: Das gesamte Teil bewegt sich unabhängig von der Maske."},
    {"Folder", "Ordner"},
    {"Hide its Parts", "Teile ausblenden"},
    {"Show its Parts", "Teile einblenden"},
    {"Move with the gizmo", "Mit dem Gizmo verschieben"},
    {"New folder", "Neuer Ordner"},
    {"New folder with the active Part (drag Parts onto a folder to add them)", "Neuer Ordner mit dem aktiven Teil (Teile auf einen Ordner ziehen, um sie hinzuzufügen)"},
    {"Out of the folder", "Aus dem Ordner"},
    {"Remove folder (keep its Parts)", "Ordner entfernen (Teile behalten)"},
    {"Click to open, double-click to rename, drag Parts onto it", "Klicken zum Öffnen, Doppelklick zum Umbenennen, Teile daraufziehen"},
    {"Click to fold, double-click to rename, drag Parts onto it", "Klicken zum Zuklappen, Doppelklick zum Umbenennen, Teile daraufziehen"},
    {"Transform the visible Parts in the active Part's folder together (Parts list folders). Each Part gets its own undo step.", "Sichtbare Teile im Ordner des aktiven Teils gemeinsam transformieren (Teilelisten-Ordner). "
     "Jedes Teil erhält seinen eigenen Rückgängig-Schritt."},
    {"Transform every visible Part together. Each Part gets its own undo step.",
     "Alle sichtbaren Teile gemeinsam transformieren. Jedes Teil erhält seinen eigenen Rückgängig-Schritt."},
    {"Where the gizmo sits: rotation and scaling turn about this point. It follows the centre of what moves until you "
     "place it: Alt+drag the gizmo, Alt+click the model, To Surface, or type here.",
     "Wo das Gizmo sitzt: Drehung und Skalierung erfolgen um diesen Punkt. Es folgt dem Mittelpunkt "
     "der Bewegung, bis du es platzierst: Alt+Ziehen am Gizmo, Alt+Klick auf das Modell, To Surface "
     "oder hier eintippen."},
    {"A soft joint for posing: the movement eases in over this distance from the masked part (a share of the Part's "
     "size), so a hard mask edge bends smoothly instead of creasing. It reaches at most half of each free area, so a"
     " small one still moves fully in its middle. 0: the mask as it is.",
     "Ein weiches Gelenk zum Posieren: Die Bewegung blendet über diesen Abstand vom maskierten Teil weich "
     "ein (ein Anteil der Größe des Teils), sodass sich eine harte Maskenkante weich biegt statt zu knicken. "
     "Sie reicht höchstens bis zur Hälfte jedes freien Bereichs, sodass sich ein kleiner Bereich in seiner "
     "Mitte immer noch voll bewegt. 0: die Maske wie sie ist."},
    {"Distance to move along X, Y and Z (the gizmo's axes) when you press Apply.",
     "Entlang von X, Y und Z (den Achsen des Gizmos) zu verschiebender Abstand beim Drücken von Anwenden."},
    {"Degrees to turn about X, then Y, then Z (the gizmo's axes, through the pivot) when you press Apply.",
     "Grad für die Drehung um X, dann Y, dann Z (die Achsen des Gizmos, durch den Pivot) beim Drücken "
     "von Anwenden."},
    {"Size to scale to about the pivot when you press Apply (100% = unchanged).",
     "Größe, auf die um den Pivot skaliert werden soll, beim Drücken von Anwenden (100% = unverändert)."},
    {"Move, rotate and scale by the numbers above, about the pivot, as one undo step (the transform command). Masked "
     "parts stay; with symmetry on, a masked transform is mirrored.",
     "Anhand der obigen Zahlen um den Pivot verschieben, drehen und skalieren als ein "
     "Rückgängig-Schritt (der Transformationsbefehl). Maskierte Teile bleiben; bei aktiver Symmetrie "
     "wird eine maskierte Transformation gespiegelt."},
    {"Set Move and Rotate back to 0 and Scale to 100%.", "Move und Rotate auf 0 und Scale auf 100% zurücksetzen."},
    // --- Input.cpp (tools/i18n/coverage.py) ---
    {"An Intensity slider under the cursor: drag it, or type a number (1-100) and press Enter. Hold Shift (or pick "
     "Smooth) to set Smooth's own Intensity.",
     "Ein Intensität-Schieberegler unter dem Zeiger: Ziehe daran oder tippe eine Zahl (1-100) ein und "
     "drücke Enter. Halte Shift (oder wähle Smooth), um die eigene Intensität von Smooth einzustellen."},
    {"An Colour intensity slider under the cursor: how strongly painting colours the surface (1-100).",
     "Ein Farbintensität-Schieberegler unter dem Zeiger: Wie stark das Malen die Oberfläche färbt (1-100)."},
    {"A Falloff slider under the cursor: below 0 a broad, hard brush tip, above 0 a soft point (-100..100). The inner "
     "ring of the brush cursor shows it.",
     "Ein Abfall-Schieberegler unter dem Zeiger: unter 0 eine breite, harte Pinselspitze, über 0 ein "
     "weicher Punkt (-100..100). Der innere Ring des Pinselzeigers zeigt ihn an."},
    {"The Quick Menu under the cursor: brush, stroke, alpha, material, colour, Size, Falloff and the intensities. "
     "Hold Space and let go to close it, or tap Space to keep it open.",
     "Das Schnellmenü unter dem Zeiger: Pinsel, Strich, Alpha, Material, Farbe, Größe, Abfall und die "
     "Intensitäten. Halte Space gedrückt und lasse los, um es zu schließen, oder tippe Space kurz an, "
     "um es geöffnet zu lassen."},
    {"Steady Stroke", "Steady Stroke"},
    {"Steady Stroke on or off, with every stroke type (Dots, Drag Stamp, Slide Stamp, Spray): the brush trails the "
     "cursor on a string and only moves once the string is taut, for steady lines without hand shake.",
     "Steady Stroke ein oder aus, bei jedem Strichtyp (Dots, Drag Stamp, Slide Stamp, Spray): Der "
     "Pinsel folgt dem Zeiger an einer Schnur und bewegt sich erst, wenn die Schnur gestrafft ist, "
     "für ruhige Linien ohne Handzittern."},
    {"Catch up on release", "Beim Loslassen aufholen"},
    {"Steady Stroke: when you let go, the line runs on to where the cursor is, instead of stopping a string's length "
     "behind it.",
     "Steady Stroke: Wenn du loslässt, läuft die Linie bis zur Zeigerposition weiter, anstatt eine "
     "Schnurlänge dahinter anzuhalten."},
    {"Keep the brush size in model units (mm) instead of screen pixels: it stays the same on the surface as you zoom "
     "in and out, for pores, wrinkles and trims of an exact width.",
     "Pinselgröße in Modelleinheiten (mm) statt Bildschirmpixeln beibehalten: Sie bleibt beim Hinein- "
     "und Herauszoomen auf der Oberfläche gleich, für Poren, Falten und Zierleisten mit exakter "
     "Breite."},
    {"Make the brush one pixel smaller (half a pixel below 2 px), down to 0.5 px.",
     "Pinsel um ein Pixel verkleinern (halbes Pixel unter 2 px), bis zu 0.5 px."},
    {"Make the brush one pixel larger (half a pixel below 2 px).",
     "Pinsel um ein Pixel vergrößern (halbes Pixel unter 2 px)."},
    {"Continuous on or off: while you hold the brush still on the model it keeps adding, 30 dabs a second (build up a "
     "bump without moving). Not for Move, Tendril or the drag strokes.",
     "Continuous ein oder aus: Während du den Pinsel auf dem Modell stillhältst, trägt er weiter auf, "
     "30 Tupfer pro Sekunde (Aufbau einer Wölbung ohne Bewegung). Nicht für Move, Tendril oder die "
     "Ziehstriche."},
    {"Swap the main and the secondary colour.", "Haupt- und Sekundärfarbe tauschen."},
    {"Left shelf width", "Breite der linken Leiste"},
    {"Drag to make the column wider or narrower (the colour field grows with it). Double-click for the default.",
     "Ziehe, um die Spalte breiter oder schmaler zu machen (das Farbfeld wächst mit). Doppelklick für "
     "den Standardwert."},
    {"Show newer menu rows", "Neuere Menüzeilen anzeigen"},
    {"File > Render with..., and Preferences > Scripts and > Render bridge, came after 0.13.0. Off by default in the Classic layout, on in the SculptForge layout; a feature you already set up keeps its row either way.",
     "File > Render with... und Preferences > Scripts und > Render bridge kamen nach 0.13.0 hinzu. Im "
     "Classic-Layout standardmäßig aus, im SculptForge-Layout an; eine bereits eingerichtete Funktion "
     "behält ihre Zeile in jedem Fall."},
    {"Mask the whole visible Part.", "Das gesamte sichtbare Teil maskieren."},
    {"Unmask everything (also: Ctrl+drag on the background, away from the model).",
     "Alles demaskieren (auch: Ctrl+Ziehen auf dem Hintergrund, abseits des Modells)."},
    {"Mask what is unmasked and unmask what is masked (also: Ctrl+click the background).",
     "Maskiere, was unmaskiert ist, und demaskiere, was maskiert ist (auch: Ctrl+Klick auf den "
     "Hintergrund)."},
    {"Turn the masked part into a new face group and clear the mask. With nothing masked, everything visible becomes "
     "one group (its own group when part of the mesh is hidden).",
     "Den maskierten Teil in eine neue Flächengruppe umwandeln und die Maske löschen. Wenn nichts "
     "maskiert ist, wird alles Sichtbare zu einer Gruppe (eine eigene Gruppe, wenn ein Teil des "
     "Netzes ausgeblendet ist)."},
    {"One face group per UV island: triangles that touch without a UV seam share a group. Only the visible part is "
     "regrouped. Needs UVs (Tool > Texture Image > Auto UV makes some).",
     "Eine Flächengruppe pro UV-Insel: Dreiecke, die sich ohne UV-Naht berühren, teilen sich eine "
     "Gruppe. Nur der sichtbare Teil wird neu gruppiert. Erfordert UVs (Tool > Texture Image > Auto "
     "UV erzeugt welche)."},
    {"The classic sculpting keys and gestures: I is Colour intensity, 9 saves a snapshot, the number keys don't pick "
     "brushes, and Ctrl+drag on the background only clears the mask.",
     "Die klassischen Skulptiertasten und Gesten: I ist Farbintensität, 9 speichert einen Snapshot, "
     "die Zifferntasten wählen keine Pinsel und Ctrl+Ziehen auf dem Hintergrund löscht nur die Maske."},
    {"SculptForge's own keys (the default): 1-9 and 0 pick the first ten brushes, I is Falloff (as is O), U "
     "Intensity, and Ctrl+drag on the background zooms when nothing is masked.",
     "Eigene Tasten von SculptForge (Standard): 1-9 und 0 wählen die ersten zehn Pinsel, I ist Abfall "
     "(ebenso wie O), U Intensität und Ctrl+Ziehen auf dem Hintergrund zoomt, wenn nichts maskiert "
     "ist."},
    {"Blender's navigation and sculpt-mode keys: middle-drag orbits (Shift pans, Ctrl zooms), Alt+left-drag does the "
     "same for pens and trackpads, Ctrl inverts a stroke, Shift smooths, F / Shift+F set radius and strength, V S P "
     "I G C K pick brushes and M the mask brush, Home frames everything. Rotation switches to Turntable.",
     "Blenders Navigations- und Skulptiermodus-Tasten: Ziehen mit mittlerer Maustaste kreist (Shift "
     "verschiebt, Ctrl zoomt), Alt+Links-Ziehen tut dasselbe für Stifte und Trackpads, Ctrl kehrt "
     "einen Strich um, Shift glättet, F / Shift+F stellen Radius und Stärke ein, V S P I G C K wählen "
     "Pinsel und M den Maskenpinsel, Home zentriert alles. Drehung wechselt zu Turntable."},
    {"Maya's view controls: Alt+left-drag orbits, Alt+middle-drag pans, Alt+right-drag zooms, anywhere on the canvas; "
     "hold Alt, then add Ctrl, and a left drag rolls the view. Alt+F frames the Part, Alt+H resets the view, the "
     "wheel zooms toward the pointer. Ctrl inverts a stroke, Ctrl+Alt masks (Ctrl+Alt+drag on the background clears "
     "the mask), Shift smooths, Ctrl+Shift hides and shows. The Classic sculpting keys stay for everything else.",
     "Mayas Ansichtssteuerung: Alt+Links-Ziehen kreist, Alt+Mitte-Ziehen verschiebt, "
     "Alt+Rechts-Ziehen zoomt, überall auf dem Arbeitsbereich; halte Alt gedrückt und füge Ctrl "
     "hinzu, und Links-Ziehen rollt die Ansicht. Alt+F passt das Teil ein, Alt+H setzt die Ansicht "
     "zurück, das Rad zoomt auf den Zeiger zu. Ctrl kehrt einen Strich um, Ctrl+Alt maskiert "
     "(Ctrl+Alt+Ziehen auf dem Hintergrund löscht die Maske), Shift glättet, Ctrl+Shift blendet aus "
     "und ein. Die klassischen Skulptiertasten bleiben für alles andere."},
    {"Blender style: the number keys above the letters work as the numpad (1 front, 3 right, 7 top, 5 "
     "orthographic...), for keyboards without one.",
     "Blender-Stil: Die Zifferntasten über den Buchstaben funktionieren wie der Ziffernblock (1 "
     "vorne, 3 rechts, 7 oben, 5 orthografisch...), für Tastaturen ohne Ziffernblock."},
    {"A right click on the canvas, without dragging, opens the Quick Menu under the cursor (Space does too). A right "
     "drag still turns, pans or zooms the view. A pen button set to Right click works the same.",
     "Ein Rechtsklick auf den Arbeitsbereich ohne Ziehen öffnet das Schnellmenü unter dem Zeiger "
     "(Space tut dies auch). Ziehen mit rechts dreht, verschiebt oder zoomt die Ansicht weiterhin. "
     "Eine auf Rechtsklick eingestellte Stifttaste funktioniert genauso."},
    {"While Space is held, a drag on the canvas moves the camera: left-drag turns it, right- or middle-drag pans, and "
     "with Ctrl held too a drag zooms (#43). Off by default: with the Classic sculpting keys, Space opens the Quick "
     "Menu (with this on, a right click still does). Typing a space in a text field is never taken.",
     "Während Space gehalten wird, bewegt ein Ziehen auf dem Arbeitsbereich die Kamera: Links-Ziehen "
     "dreht sie, Rechts- oder Mitte-Ziehen verschiebt sie, und bei zusätzlich gehaltenem Ctrl zoomt "
     "ein Ziehen (#43). Standardmäßig aus: Bei den klassischen Skulptiertasten öffnet Space das "
     "Schnellmenü (wenn dies aktiv ist, tut dies weiterhin ein Rechtsklick). Das Eintippen eines "
     "Leerzeichens in ein Textfeld wird nie abgefangen."},
    {"Emulate 3 Button Mouse", "3-Tasten-Maus emulieren"},
    {"Blender style: Alt+left-drag always turns the view (Shift pans, Ctrl zooms), as Blender's Emulate 3 Button "
     "Mouse preference does, for pens and trackpads. Off (as Blender's default keymap, 5.1 and later): Alt+left-drag "
     "on the model masks and Ctrl+Alt+left-drag unmasks; beside the model it still turns the view (#77).",
     "Blender-Stil: Alt+Links-Ziehen dreht immer die Ansicht (Shift verschiebt, Ctrl zoomt), wie "
     "Blenders Voreinstellung 'Emulate 3 Button Mouse', für Stifte und Trackpads. Aus (wie Blenders "
     "Standard-Tastenbelegung ab 5.1): Alt+Links-Ziehen auf dem Modell maskiert und "
     "Ctrl+Alt+Links-Ziehen demaskiert; neben dem Modell dreht es weiterhin die Ansicht (#77)."},
    {"A left-drag that starts on the background begins a brush stroke instead of turning the view; the brush touches "
     "the model once the cursor reaches it (#62). Ctrl (mask) and Shift (smooth) work the same way, and a Ctrl+click "
     "on the background still inverts the mask. The view still turns with a right-drag or a pen button set to Right "
     "click, pans with Alt+drag or a middle-drag, and moves with Space held if Hold Space is on; with Maya keys, "
     "Alt+left-drag orbits, with Blender keys beside the model. Shift+L (View > Lock camera) turns it on and off.",
     "Ein Links-Ziehen, das auf dem Hintergrund beginnt, startet einen Pinselstrich, anstatt die "
     "Ansicht zu drehen; der Pinsel berührt das Modell, sobald der Zeiger es erreicht (#62). Ctrl "
     "(Maske) und Shift (Glätten) funktionieren auf die gleiche Weise, und ein Ctrl+Klick auf den "
     "Hintergrund kehrt die Maske weiterhin um. Die Ansicht dreht sich weiterhin mit Rechts-Ziehen "
     "oder einer auf Rechtsklick eingestellten Stifttaste, verschiebt sich mit Alt+Ziehen oder Ziehen "
     "mit mittlerer Maustaste und bewegt sich bei gehaltenem Space, wenn Hold Space aktiv ist; mit "
     "Maya-Tasten kreist Alt+Links-Ziehen, mit Blender-Tasten neben dem Modell. Shift+L (View > Lock "
     "camera) schaltet es ein und aus."},
    {"Lock camera", "Kamera sperren"},
    {"Lock the camera for left-drags: a drag that starts on the background sculpts once it reaches the model instead "
     "of turning the view (Preferences > Input > Start strokes off the model, #62). The status bar shows CAMERA "
     "LOCKED while it is on. Right-drag or Alt+drag still move the view. Shift+L turns it on and off.",
     "Sperre die Kamera für Links-Ziehen: Ein Ziehen, das auf dem Hintergrund beginnt, skulptiert, "
     "sobald es das Modell erreicht, anstatt die Ansicht zu drehen (Preferences > Input > Start "
     "strokes off the model, #62). Die Statusleiste zeigt CAMERA LOCKED an, während dies aktiv ist. "
     "Rechts-Ziehen oder Alt+Ziehen bewegen die Ansicht weiterhin. Shift+L schaltet es ein und aus."},
    {"The brush ring lies on the model under the pointer: a circle at the brush's real size there, turned to the form "
     "of the surface (averaged over the brush, so fine bumps don't make it wobble), with a short line along the "
     "surface's direction. With symmetry on, a dot shows where each mirrored or radial copy lands. Off the model, "
     "and with this off, the ring is a flat circle on the screen.",
     "Der Pinselring liegt auf dem Modell unter dem Zeiger: ein Kreis in der tatsächlichen "
     "Pinselgröße dort, angepasst an die Form der Oberfläche (gemittelt über den Pinsel, damit feine "
     "Unebenheiten ihn nicht wackeln lassen), mit einer kurzen Linie entlang der Oberflächenrichtung. "
     "Bei aktiver Symmetrie zeigt ein Punkt an, wo jede gespiegelte oder radiale Kopie auftrifft. "
     "Abseits des Modells und bei deaktivierter Funktion ist der Ring ein flacher Kreis auf dem "
     "Bildschirm."},
    {"Cursor", "Zeiger"},
    {"While a stroke runs, show only the dot where the brush touches (and the symmetry dots), not the ring: nothing "
     "between you and the surface you are shaping. Off by default: the ring shows the brush size throughout.",
     "Zeige während eines Strichs nur den Punkt, an dem der Pinsel auftrifft (und die "
     "Symmetriepunkte), nicht den Ring: nichts zwischen dir und der Oberfläche, die du formst. "
     "Standardmäßig aus: Der Ring zeigt durchgehend die Pinselgröße an."},
    {"Use the keys from a keymap you exported in Blender (Preferences > Keymap > Export, a .py file). Switches to the "
     "Blender style, then takes the navigation and sculpt keys SculptForge has an equivalent for. The file is only "
     "read, never run. Saved automatically.",
     "Verwende die Tasten aus einer in Blender exportierten Tastenbelegung (Preferences > Keymap > "
     "Export, eine .py-Datei). Wechselt zum Blender-Stil und übernimmt dann die Navigations- und "
     "Skulptiertasten, für die SculptForge eine Entsprechung hat. Die Datei wird nur gelesen, nie "
     "ausgeführt. Automatisch gespeichert."},
    {"Paint the mask with a plain left drag, Ctrl+drag to unmask (Blender's Mask brush). Press it again, or pick "
     "another brush, to go back.",
     "Male die Maske mit einfachem Links-Ziehen, Ctrl+Ziehen zum Demaskieren (Blenders Mask-Pinsel). "
     "Drücke erneut oder wähle einen anderen Pinsel, um zurückzukehren."},
    {"Hide the face group under the cursor (Blender: hide the face set).",
     "Blende die Flächengruppe unter dem Zeiger aus (Blender: Flächen-Set ausblenden)."},
    {"Show only the face group under the cursor; again, with it isolated, shows everything (Blender: toggle "
     "visibility).",
     "Zeige nur die Flächengruppe unter dem Zeiger; erneut, wenn sie isoliert ist, zeigt alles an "
     "(Blender: Sichtbarkeit umschalten)."},
    {"Permanently delete the hidden part of the mesh (one undo step). What stays keeps its mask, paint, face groups, UVs and sculpt layers.",
     "Lösche den ausgeblendeten Teil des Netzes dauerhaft (ein Rückgängig-Schritt). Der verbleibende "
     "Teil behält Maske, Vertex-Malen, Flächengruppen, UVs und Skulptierebenen."},
    {"Show every hidden part of the mesh.", "Alle ausgeblendeten Teile des Netzes einblenden."},
    {"Look at the model from the front (orthographic).", "Betrachte das Modell von vorne (orthografisch)."},
    {"Look at the model from behind (orthographic).", "Betrachte das Modell von hinten (orthografisch)."},
    {"Look at the model's right side (orthographic).", "Betrachte die rechte Seite des Modells (orthografisch)."},
    {"Look at the model's left side (orthographic).", "Betrachte die linke Seite des Modells (orthografisch)."},
    {"Look down on the model (orthographic).", "Von oben auf das Modell blicken (orthografisch)."},
    {"Look up at the model from below (orthographic).", "Von unten auf das Modell blicken (orthografisch)."},
    {"Gizmo size: how big the X / Y / Z axes and the View Figure are in the corner of the canvas. Grows with the UI "
     "scale.",
     "Gizmo-Größe: Wie groß die X- / Y- / Z-Achsen und die View Figure in der Ecke des "
     "Arbeitsbereichs sind. Wächst mit der UI-Skalierung."},
    {"Switch between a perspective and an orthographic view (no foreshortening: sizes don't shrink with depth).",
     "Zwischen einer perspektivischen und einer orthografischen Ansicht umschalten (keine Verkürzung: "
     "Größen schrumpfen nicht mit der Tiefe)."},
    {"Turn the view 15 degrees to the left around the model.",
     "Drehe die Ansicht um 15 Grad nach links um das Modell."},
    {"Turn the view 15 degrees to the right around the model.",
     "Drehe die Ansicht um 15 Grad nach rechts um das Modell."},
    {"Turn the view 15 degrees up over the model.", "Drehe die Ansicht um 15 Grad nach oben über das Modell."},
    {"Turn the view 15 degrees down under the model.", "Drehe die Ansicht um 15 Grad nach unten unter das Modell."},
    {"Look at the model from the other side.", "Betrachte das Modell von der anderen Seite."},
    {"Move the view closer.", "Ansicht näher heranbewegen."},
    {"Move the view back.", "Ansicht zurückbewegen."},
    {"Fit the active Part in the view (Blender: View Selected; Maya keys: Alt+F).",
     "Das aktive Teil in die Ansicht einpassen (Blender: View Selected; Maya-Tasten: Alt+F)."},
    {"Back to the view a new model opens with: from the front, in perspective, the whole model in view (Maya keys: "
     "Alt+H).",
     "Zurück zur Ansicht, mit der ein neues Modell öffnet: von vorne, in Perspektive, das gesamte "
     "Modell im Blick (Maya-Tasten: Alt+H)."},
    {"Zoom drag", "Zoom-Ziehen"},
    {"Sideways (Maya)", "Seitwärts (Maya)"},
    {"Up and down", "Auf und ab"},
    {"Alt+right drag zooms. Sideways (the default, as Maya's own dolly): drag right to zoom in, left to zoom out. Up "
     "and down: drag up to zoom in, as the SculptForge style.",
     "Alt+Rechts-Ziehen zoomt. Seitwärts (Standard, wie Mayas eigenes Dolly): nach rechts ziehen zum "
     "Hineinzoomen, nach links zum Herauszoomen. Auf und ab: nach oben ziehen zum Hineinzoomen, wie "
     "im SculptForge-Stil."},
    {"Invert zoom", "Zoom umkehren"},
    {"Turn zoom drags around (the mouse wheel stays as it is).",
     "Zoom-Ziehrichtung umkehren (das Mausrad bleibt unverändert)."},
    {"Fingers navigate, pen sculpts", "Finger navigieren, Stift modelliert"},
    {"On a touch screen with a pen: one finger turns the view, two fingers pan, pinch and twist it, a two-finger tap undoes, and fingers resting beside the pen are ignored. Only the pen sculpts. It starts on once a pen has been used on this computer (on Android a finger sculpts until you turn it on).", "Auf einem Touchscreen mit Stift: Ein Finger dreht die Ansicht, zwei Finger verschieben, zoomen und rotieren sie, Tippen mit zwei Fingern macht rückgängig, und neben dem Stift ruhende Finger werden ignoriert. Nur der Stift modelliert. Die Option ist beim Start aktiv, sobald auf diesem Computer ein Stift verwendet wurde (unter Android modelliert ein Finger, bis Sie sie einschalten)."},
    {"Touch gestures (over the 3D view)", "Touch-Gesten (über der 3D-Ansicht)"},
    {"Two-finger tap undoes", "Zwei-Finger-Tippen macht rückgängig"},
    {"Three-finger tap redoes", "Drei-Finger-Tippen wiederholt"},
    {"Four-finger tap toggles fullscreen", "Vier-Finger-Tippen schaltet Vollbild um"},
    {"Tap the 3D view with two fingers at once, quickly and without moving them, to undo. Panning, pinching and twisting with two fingers still navigate. Touch screens only. On by default on Android.", "Tippen Sie mit zwei Fingern gleichzeitig, schnell und ohne sie zu bewegen, auf die 3D-Ansicht, um rückgängig zu machen. Schwenken, Zoomen und Drehen mit zwei Fingern navigieren weiterhin. Nur Touchscreens. Unter Android standardmäßig aktiviert."},
    {"Tap the 3D view with three fingers at once, quickly and without moving them, to redo.", "Tippen Sie mit drei Fingern gleichzeitig, schnell und ohne sie zu bewegen, auf die 3D-Ansicht, um zu wiederholen."},
    {"Tap the 3D view with four fingers at once, quickly and without moving them, to fill the screen (again: back to a window).", "Tippen Sie mit vier Fingern gleichzeitig, schnell und ohne sie zu bewegen, auf die 3D-Ansicht, um den Bildschirm auszufüllen (erneut: zurück zum Fenster)."},
    {"Drag three fingers up on the 3D view to make the brush bigger, down to make it smaller. The drag locks to up and down or to left and right once it starts, so it never changes both.", "Ziehen Sie mit drei Fingern auf der 3D-Ansicht nach oben, um den Pinsel zu vergrößern, nach unten, um ihn zu verkleinern. Das Ziehen rastet beim Start auf oben/unten oder links/rechts ein, sodass nie beides geändert wird."},
    {"Drag three fingers right on the 3D view for a stronger brush, left for a weaker one.", "Ziehen Sie mit drei Fingern auf der 3D-Ansicht nach rechts für einen stärkeren Pinsel, nach links für einen schwächeren."},
    {"Three fingers up/down: Size", "Drei Finger hoch/runter: Größe"},
    {"Three fingers left/right: Intensity", "Drei Finger links/rechts: Intensität"},
    {"Invert twist", "Drehung umkehren"},
    {"Roll the view against your fingers when you twist two fingers on a touch screen or trackpad. Off: the view rolls with them. A rotation lock (Turntable, X or Z axis) ignores the twist.",
     "Rollen der Ansicht gegen deine Finger beim Drehen zweier Finger auf einem Touchscreen oder "
     "Trackpad. Aus: Die Ansicht rollt mit ihnen. Eine Rotationssperre (Turntable, X- oder Z-Achse) "
     "ignoriert die Drehung."},
    {"The mouse wheel zooms toward the point of the model under the pointer, which stays under it, instead of the "
     "middle of the view. On with Maya keys (choosing a style sets it), off with the others.",
     "Das Mausrad zoomt auf den Punkt des Modells unter dem Zeiger zu, der darunter bleibt, statt auf "
     "die Mitte der Ansicht. An bei Maya-Tasten (wird bei Stilwahl festgelegt), aus bei den anderen."},
    {"Along the normal", "Entlang der Normale"},
    {"Shift", "Shift"},
    {"Ctrl", "Ctrl"},
    {"Alt", "Alt"},
    {"Slide Stamp rotates with", "Slide Stamp dreht mit"},
    {"How dabs follow the cursor: Dots, Drag Stamp, Slide Stamp, Spray or Lazy Stroke. Click to choose. In Slide Stamp, hold Shift while dragging to turn the alpha toward the cursor (Preferences > Input).", "Wie Tupfer dem Zeiger folgen: Dots, Drag Stamp, Slide Stamp, Spray oder Lazy Stroke. Klicken "
     "zum Auswählen. Halte bei Slide Stamp beim Ziehen Shift gedrückt, um das Alpha zum Zeiger zu "
     "drehen (Preferences > Input)."},
    {"With the Slide Stamp stroke, hold this key after the stroke has begun and the stamp stays where it is while its alpha turns toward the cursor; let go and it slides on with that turn. Held at the press it keeps its own meaning (Shift smooths, Ctrl masks, Alt inverts). The turn belongs to that stroke: the brush's Angle is not changed. Off: the key does nothing here.", "Halte beim Slide-Stamp-Strich diese Taste nach Beginn des Strichs gedrückt, und der Stempel "
     "bleibt, wo er ist, während sich sein Alpha zum Zeiger dreht; lasse los und er gleitet mit "
     "dieser Drehung weiter. Beim Drücken gehalten, behält sie ihre eigene Bedeutung (Shift glättet, "
     "Ctrl maskiert, Alt kehrt um). Die Drehung gehört zu diesem Strich: Angle des Pinsels wird nicht "
     "geändert. Aus: Die Taste bewirkt hier nichts."},
    {"Always", "Immer"},
    {"Never", "Nie"},
    {"Move, Tendril, Elastic Tendril and KelvinGrab: with the invert key held as the stroke begins (Alt; Ctrl in the "
     "Blender and Maya styles), the surface moves along the average normal under the brush instead of across the "
     "screen, so it pulls straight out of the surface or pushes straight in. Always: every stroke of those brushes "
     "does; Never: the key does nothing for them.",
     "Move, Tendril, Elastic Tendril und KelvinGrab: Wird die Umkehrtaste bei Beginn des Strichs "
     "gehalten (Alt; Ctrl in den Stilen von Blender und Maya), bewegt sich die Oberfläche entlang der "
     "durchschnittlichen Normale unter dem Pinsel statt über den Bildschirm, sodass sie gerade aus "
     "der Oberfläche herausgezogen oder hineingedrückt wird. Immer: Jeder Strich dieser Pinsel "
     "verhält sich so; Nie: Die Taste bewirkt bei ihnen nichts."},
    {"Share size and intensity across brushes", "Größe/Intensität für alle Pinsel"},
    {"Free: the model turns about the screen's axes and can roll over the top. Turntable: it stays upright, as in "
     "Blender or Maya. X axis, Z axis: it turns about that world axis only (View > Orbit lock).",
     "Frei: Das Modell dreht sich um die Bildschirmachsen und kann über Kopf rollen. Turntable: Es "
     "bleibt aufrecht, wie in Blender oder Maya. X-Achse, Z-Achse: Es dreht sich nur um diese "
     "Weltachse (View > Orbit lock)."},
    {"The pointer over the 3D view: a crosshair (the default, as in most sculpting apps; it stays while the view "
     "turns) or the arrow. Panels, menus and popups always show the arrow (or their own resize and text cursors). "
     "Saved automatically.",
     "Der Zeiger über der 3D-Ansicht: ein Fadenkreuz (Standard wie in den meisten Skulptier-Apps; "
     "bleibt beim Drehen der Ansicht bestehen) oder der Pfeil. Panels, Menüs und Popups zeigen immer "
     "den Pfeil (oder ihre eigenen Größenänderungs- und Textzeiger). Automatisch gespeichert."},
    {"Brush radius in screen pixels (0.5 to 800), and in mm on the surface.",
     "Pinselradius in Bildschirmpixeln (0.5 bis 800) und in mm auf der Oberfläche."},
    {"Below 0: a broad, hard tip. Above 0: a soft point.", "Unter 0: eine breite, harte Spitze. Über 0: ein weicher Punkt."},
    {"How strongly the brush changes the surface.", "Wie stark der Pinsel die Oberfläche verändert."},
    {"How strongly painting colours the surface.", "Wie stark das Malen die Oberfläche färbt."},
    // --- LibraryBrowser.cpp (tools/i18n/coverage.py) ---
    {"Closes the Library strip. Esc, the comma key or the Library button open and close it too.",
     "Schließt die Bibliotheksleiste. Esc, die Kommataste oder die Schaltfläche Bibliothek öffnen und schließen sie ebenfalls."},
    {"Close the Library (Esc)", "Bibliothek schließen (Esc)"},
    {"Library tabs", "Bibliotheks-Reiter"},
    {"What the Library shows: projects, models, brushes, alphas, materials, images, splats, snapshots, recent files "
     "and packs.",
     "Was die Bibliothek anzeigt: Projekte, Modelle, Pinsel, Alphas, Materialien, Bilder, Splats, "
     "Snapshots, zuletzt geöffnete Dateien und Pakete."},
    {"Hide the Library (comma toggles it; Esc closes it).",
     "Bibliothek ausblenden (Komma schaltet sie um; Esc schließt sie)."},
    {"Open the Library on the Project tab when SculptForge starts.",
     "Öffne die Bibliothek beim Start von SculptForge auf dem Projekt-Reiter."},
    {"Rows of thumbnails in the Library strip.", "Zeilen von Miniaturbildern in der Bibliotheksleiste."},
    {"Show the Library along the top or the bottom of the canvas.", "Die Bibliothek oben oder unten am Arbeitsbereich anzeigen."},
    {"Show or hide the Library: thumbnails of your projects, models, brushes, alphas, materials, images, splats and "
     "Snapshots along the top of the canvas. Double-click to load.",
     "Bibliothek ein- oder ausblenden: Miniaturbilder deiner Projekte, Modelle, Pinsel, Alphas, "
     "Materialien, Bilder, Splats und Snapshots am oberen Rand des Arbeitsbereichs. Doppelklick zum "
     "Laden."},
    {"Pop up every brush under the cursor. Type the first letter of a brush, then the orange letter on its tile (B S "
     "T = Standard).",
     "Blende alle Pinsel unter dem Zeiger als Popup ein. Tippe den Anfangsbuchstaben eines Pinsels "
     "und dann den orangen Buchstaben auf seiner Kachel (B S T = Standard)."},
    {"Pop up the stroke types: Dots, Drag Stamp, Slide Stamp, Spray and Lazy Stroke.",
     "Strichtypen als Popup einblenden: Dots, Drag Stamp, Slide Stamp, Spray und Lazy Stroke."},
    {"Pop up the brush alphas: built-in stamps and images from your library.",
     "Pinsel-Alphas als Popup einblenden: integrierte Stempel und Bilder aus deiner Bibliothek."},
    {"Pop up the materials under the cursor. Hover one to preview it on the model; click to keep it.",
     "Materialien unter dem Zeiger als Popup einblenden. Fahre über eines, um eine Vorschau auf dem "
     "Modell zu sehen; klicke, um es zu behalten."},
    {"A Size slider under the cursor: drag it, or type a number and press Enter.",
     "Ein Größe-Schieberegler unter dem Zeiger: Ziehe daran oder tippe eine Zahl ein und drücke Enter."},
    {"Save a timestamped snapshot of the whole scene to your library (the last 10 are kept). Your project file is not "
     "changed. Find them in the Library's Snapshots tab.",
     "Speichere einen Snapshot der gesamten Szene mit Zeitstempel in deiner Bibliothek (die letzten "
     "10 werden behalten). Deine Projektdatei wird nicht geändert. Du findest sie im Snapshots-Reiter "
     "der Bibliothek."},
    {"Save Render", "Rendern speichern"},
    {"Render the view (without the interface) to an image in your library: Library > Image lists it, and the status "
     "bar names the file. Material sets its size (twice the view by default), shape (the view's, 1:1, 16:9, 9:16, "
     "4:3) and format (PNG or JPG).",
     "Rendere die Ansicht (ohne Benutzeroberfläche) als Bild in deiner Bibliothek: Library > Image "
     "listet es auf und die Statusleiste nennt die Datei. Material legt Größe (standardmäßig doppelte "
     "Ansichtsgröße), Form (die der Ansicht, 1:1, 16:9, 9:16, 4:3) und Format (PNG oder JPG) fest."},
    // --- MemoryConfirm.cpp (tools/i18n/coverage.py) ---
    {"Not enough free memory", "Nicht genügend freier Speicher"},
    {"If the computer runs out of memory it can stop responding and SculptForge may close without saving. Close other "
     "apps (or save first) before you go on.",
     "Wenn dem Computer der Speicher ausgeht, reagiert er möglicherweise nicht mehr und SculptForge "
     "schließt sich eventuell ohne zu speichern. Schließe andere Apps (oder speichere zuerst), bevor "
     "du fortfährst."},
    {"Continue anyway", "Trotzdem fortfahren"},
    // --- Palettes.cpp (tools/i18n/coverage.py) ---
    {"Brushes subtract instead of add. Holding Alt flips it for one stroke.",
     "Pinsel subtrahieren statt hinzuzufügen. Halten von Alt kehrt dies für einen Strich um."},
    {"Accumulate", "Akkumulieren"},
    {"This brush's own switch. Off: within one stroke a point moves at most as far as a single dab moves it, so a crossing or a second pass over the same spot leaves what one dab would, and a single pass is shallower too (its own dabs overlap): raise Intensity to make up for it. On (the default): strokes pile up as before. Only for the brushes that build on the surface.",
     "Eigener Schalter dieses Pinsels. Aus: Innerhalb eines Strichs bewegt sich ein Punkt höchstens so weit, wie ihn ein einzelner Tupfer bewegt, sodass eine Kreuzung oder ein zweiter Durchgang über dieselbe Stelle das Ergebnis eines einzelnen Tupfers hinterlässt, und ein einzelner Durchgang ist ebenfalls flacher (seine eigenen Tupfer überlappen): Intensität erhöhen, um dies auszugleichen. Ein (Standard): Striche häufen sich wie zuvor auf. Nur für Pinsel, die auf der Oberfläche aufbauen."},
    {"Connected only", "Nur Verbundene"},
    {"Lock plane", "Ebene sperren"},
    {"Crisp edge", "Scharfe Kante"},
    {"Stop at mesh depth", "Bei Netztiefe stoppen"},
    {"A pinching cut stops deepening and tightening once the mesh can't hold its groove (about a brush radius deep): repeated passes no longer saw the walls into teeth. Untick it, or turn on Dynamic, to cut on.", "Ein quetschender Schnitt hört auf, sich zu vertiefen und zu verengen, sobald das Netz seine "
     "Rille nicht mehr halten kann (etwa einen Pinselradius tief): Wiederholte Durchgänge sägen die "
     "Wände nicht mehr in Zacken. Deaktiviere dies oder schalte Dynamic ein, um weiterzuschneiden."},
    {"Keep the plane the stroke starts on for the whole stroke.", "Behalte die Ebene, auf der der Strich beginnt, für den gesamten Strich bei."},
    {"A hard, clean tip edge and a full plane pull, for hard-surface planes.", "Eine harte, saubere Spitzenkante und voller Ebenenzug, für Hard-Surface-Ebenen."},
    {"View falloff", "Ansichtsabfall"},
    {"Visible surface only", "Nur sichtbare Oberfläche"},
    {"Blend across Parts", "Über Teile überblenden"},
    {"Smooth and Dynamic strokes blend the Part you sculpt into the shown Parts it overlaps. With Dynamic on, a stroke that starts where another Part crosses this one first merges the two into one Part (the originals are kept, hidden; Undo brings them back), so the seam remeshes and smooths away. With Dynamic off, Smooth rounds this Part into the other along the seam and keeps them apart. Off at first. Saved with the preferences and the project.",
     "Striche mit Glätten und Dynamisch überblenden das gerade modellierte Teil in die sichtbaren Teile, die es überlappt. Bei aktiviertem Dynamisch führt ein Strich, der dort beginnt, wo ein anderes Teil dieses schneidet, zuerst beide zu einem Teil zusammen (die Originale bleiben ausgeblendet erhalten; Rückgängig bringt sie zurück), sodass die Naht neu vernetzt und geglättet wird. Bei deaktiviertem Dynamisch rundet Glätten dieses Teil entlang der Naht in das andere ab und hält beide getrennt. Anfangs deaktiviert. Wird mit den Einstellungen und dem Projekt gespeichert."},
    {"A brush moves only the surface you can see: what the model covers along the view (the inside of an eye, the mouth behind the lips, the far wall of a deep fold) stays as it is. Off (the default): brushes reach everything inside the brush. Saved with the preferences, the project and brush files.",
     "Ein Pinsel bewegt nur die Oberfläche, die du siehst: Was das Modell in der Ansicht verdeckt (das Innere eines Auges, der Mund hinter den Lippen, die ferne Wand einer tiefen Falte), bleibt, wie es ist. Aus (Standard): Pinsel erreichen alles innerhalb des Pinsels. Wird mit den Einstellungen, dem Projekt und den Pinseldateien gespeichert."},
    {"Contact facing", "Kontaktausrichtung"},
    {"Facing angle %.0f", "Ausrichtungswinkel %.0f"},
    {"The surface under the cursor decides what moves: the falloff is measured along the surface, so the far wall of a narrow slot or the other side of a fold stays as it is while the rim under the cursor follows. Facing angle (180 at first) also fades surface turned away from it: full strength up to half of it, none past it. Smooth forms move as without it. Move and Grab still reach everything. Saved with the preferences and the project.",
     "Die Oberfläche unter dem Zeiger bestimmt, was sich bewegt: Der Abfall wird entlang der "
     "Oberfläche gemessen, sodass die ferne Wand eines schmalen Schlitzes oder die andere Seite einer "
     "Falte unverändert bleibt, während der Rand unter dem Zeiger folgt. Facing angle (zunächst 180) "
     "blendet auch von ihr abgewandte Oberflächen aus: volle Stärke bis zur Hälfte, darüber hinaus "
     "keine. Smooth-Formen bewegen sich wie ohne diese Funktion. Move und Grab erreichen weiterhin "
     "alles. Mit den Voreinstellungen und dem Projekt gespeichert."},
    {"The Smooth brush (and Shift) removes bumps without shrinking the form, instead of the plain smooth that also "
     "flattens it. Either way, let go of Shift while still pressing a Shift-smooth stroke to switch to the other "
     "smooth for the rest of the stroke.",
     "Der Smooth-Pinsel (und Shift) entfernt Unebenheiten, ohne die Form schrumpfen zu lassen, "
     "anstelle des einfachen Glättens, das sie auch abflacht. In beiden Fällen lässt du Shift los, "
     "während du noch einen Shift-Glätten-Strich ausführst, um für den Rest des Strichs zum anderen "
     "Glätten zu wechseln."},
    {"The Smooth brush (and Shift) straightens the borders between face groups and leaves everything else alone: a "
     "jagged clothing edge, a cuff or a panel line becomes a clean line along the surface. Corners where three "
     "groups meet stay where they are.",
     "Der Smooth-Pinsel (und Shift) begradigt die Grenzen zwischen Flächengruppen und lässt alles "
     "andere unberührt: Ein gezackter Kleidungssaum, eine Manschette oder eine Panellinie wird zu "
     "einer sauberen Linie entlang der Oberfläche. Ecken, an denen drei Gruppen zusammentreffen, "
     "bleiben, wo sie sind."},
    {"Brush radius in screen pixels (0.5 to 800), and in mm on the surface under the cursor. [ and ] change it by "
     "10%, Shift+[ and Shift+] by 1 px; Ctrl+Shift+right-drag scrubs it finely.",
     "Pinselradius in Bildschirmpixeln (0.5 bis 800) und in mm auf der Oberfläche unter dem Zeiger. [ "
     "und ] ändern ihn um 10%, Shift+[ und Shift+] um 1 px; Ctrl+Shift+Rechts-Ziehen regelt ihn "
     "feinfühlig."},
    {"The brush falloff: below 0 a broad, hard tip, above 0 a soft point. The brush cursor's inner ring shows where "
     "the brush works at half strength.",
     "Der Pinselabfall: unter 0 eine breite, harte Spitze, über 0 ein weicher Punkt. Der innere Ring "
     "des Pinselzeigers zeigt, wo der Pinsel mit halber Stärke wirkt."},
    {"Off (the default): the triangle size follows the brush size on screen, as in Dynamic Topology. On: one size for "
     "the whole mesh, set by Detail. A preference (saved automatically).",
     "Aus (Standard): Die Dreiecksgröße folgt der Pinselgröße auf dem Bildschirm wie bei Dynamic "
     "Topology. Ein: eine Größe für das gesamte Netz, festgelegt durch Detail. Eine Voreinstellung "
     "(automatisch gespeichert)."},
    {"Smooth remesh", "Smooth-Remesh"},
    {"How much Smooth (Shift) changes the topology while Dynamic is on. 100 (the default): it also simplifies, "
     "merging triangles toward twice the size. Lower: it remeshes less. 0: Smooth only smooths and the triangles "
     "stay as they are. A preference (saved automatically).",
     "Wie stark Smooth (Shift) die Topologie ändert, während Dynamic aktiv ist. 100 (Standard): Es "
     "vereinfacht auch und führt Dreiecke bis zur doppelten Größe zusammen. Niedriger: Es remesht "
     "weniger. 0: Smooth glättet nur und die Dreiecke bleiben, wie sie sind. Eine Voreinstellung "
     "(automatisch gespeichert)."},
    {"The viewport's lens, as on a full-frame camera: short (15-35 mm) exaggerates perspective, long (85-300 mm) "
     "flattens it, which helps judge proportions. Saved with the project; Ctrl+click to type.",
     "Das Objektiv des Viewports wie bei einer Vollformatkamera: kurz (15-35 mm) übertreibt die "
     "Perspektive, lang (85-300 mm) flacht sie ab, was beim Beurteilen von Proportionen hilft. Mit "
     "dem Projekt gespeichert; Ctrl+Klick zum Eintippen."},
    {"Show the X / Y / Z directions in the corner of the canvas.",
     "X- / Y- / Z-Richtungen in der Ecke des Arbeitsbereichs anzeigen."},
    {"View Figure", "Ansichtsfigur"},
    {"Show a small shaded head in the corner of the canvas that turns with the view. Click it to look from the "
     "nearest side (front, back, left, right, top or bottom).",
     "Einen kleinen schattierten Kopf in der Ecke des Arbeitsbereichs anzeigen, der sich mit der "
     "Ansicht dreht. Klicke darauf, um von der nächsten Seite zu blicken (vorne, hinten, links, "
     "rechts, oben oder unten)."},
    // Split view (SplitView.cpp)
    {"Split view", "Ansicht teilen"},
    {"Beside", "Nebeneinander"},
    {"Below", "Untereinander"},
    {"Swap views", "Ansichten tauschen"},
    {"Single view", "Einzelansicht"},
    {"Upper view", "Obere Ansicht"},
    {"Lower view", "Untere Ansicht"},
    {"One view, the whole canvas.", "Eine Ansicht, der gesamte Arbeitsbereich."},
    {"Two views side by side: left and right.", "Zwei Ansichten nebeneinander: links und rechts."},
    {"Two views one above the other.", "Zwei Ansichten untereinander."},
    {"The two views trade places.", "Die beiden Ansichten tauschen die Plätze."},
    {"This view's direction: Free turns like any view; Front, Right and Top hold that side (orthographic), pan and zoom still work. The view under the pointer is the one you sculpt and turn in.", "Richtung dieser Ansicht: Free dreht wie jede Ansicht; Front, Right und Top halten diese Seite "
     "(orthografisch), Verschieben und Zoomen funktionieren weiterhin. Die Ansicht unter dem Zeiger "
     "ist diejenige, in der du skulptierst und drehst."},
    {"A second live view of the scene beside this one (View > Split view: beside or below, and each view's direction). The view under the pointer is the one you sculpt and turn in; the other follows every stroke. Again: one view.", "Eine zweite Live-Ansicht der Szene neben dieser (View > Split view: nebeneinander oder "
     "untereinander und die Richtung jeder Ansicht). Die Ansicht unter dem Zeiger ist diejenige, in "
     "der du skulptierst und drehst; die andere folgt jedem Strich. Erneut: eine Ansicht."},
    {"Gizmo size", "Gizmo-Größe"},
    {"AI features are off (Preferences > AI): Relief, Inflate and Stamp work offline.",
     "KI-Funktionen sind aus (Preferences > AI): Relief, Inflate und Stamp arbeiten offline."},
    {"A sketch, concept, logo, photo or height map (or drop one on the window).",
     "Eine Skizze, ein Konzept, Logo, Foto oder eine Höhenkarte (oder auf das Fenster ziehen)."},
    {"Light areas rise: logos, coins, emblems, height maps.",
     "Helle Bereiche treten hervor: Logos, Münzen, Embleme, Höhenkarten."},
    {"Inflates the outline into a rounded blockout.", "Bläst den Umriss zu einem abgerundeten Blockout auf."},
    {"Projects the image onto the model from this view as surface detail.",
     "Projiziert das Bild aus dieser Ansicht als Oberflächendetail auf das Modell."},
    {"Integrations", "Integrationen"},
    {"Support", "Support"},
    {"X-Ray", "Röntgen"},
    {"See-through %.0f%%", "Durchsichtig %.0f%%"},
    {"See-through", "Durchsichtig"},
    {"How much X-Ray lets through, 0 (solid) to 100 (a faint ghost); 70 is the usual X-Ray look. Only changes the view, never the Part or an export, and sculpting works on the visible front surface as always. Saved with the project; Ctrl+click to type.",
     "Wie viel der Röntgen-Modus durchlässt, von 0 (massiv) bis 100 (ein schwacher Geist); 70 ist der "
     "übliche Röntgen-Look. Ändert nur die Ansicht, nie das Teil oder einen Export, und das Sculpten "
     "wirkt wie immer auf die sichtbare Vorderfläche. Wird mit dem Projekt gespeichert; Ctrl+Klick "
     "zum Eintippen."},
    {"View resolution", "Ansichtsauflösung"},
    {"Decimate leaves masked vertices where they are, so masked areas keep their triangles exactly; the rest is "
     "decimated around them.",
     "Dezimieren belässt maskierte Vertices an ihrer Stelle, sodass maskierte Bereiche ihre Dreiecke "
     "exakt behalten; der Rest wird um sie herum dezimiert."},
    {"Remeshing in the background (with a painted texture: Auto UV of the new surface, then the texture projected "
     "onto it). The result replaces the Part when it's done.",
     "Remeshing im Hintergrund (bei einer bemalten Textur: Auto UV der neuen Oberfläche, dann wird "
     "die Textur darauf projiziert). Das Ergebnis ersetzt das Teil, sobald es fertig ist."},
    {"Tool > Remesh", "Tool > Remesh"},
    {"Cut", "Ausschneiden"},
    {"Selection Sets", "Auswahlsätze"},
    {"Floor grid", "Bodenraster"},
    {"A faint grid on the floor the model stands on (its lowest point, Y up), fading into the distance: a "
     "reference for perspective and lining up Parts; the red and blue lines are the X and Z axes. It moves when "
     "a stroke or a move ends (Floor grid at Y=0 keeps it still). Off by default; saved automatically.",
     "Ein zartes Raster auf dem Boden, auf dem das Modell steht (sein tiefster Punkt, Y nach oben), "
     "das in der Ferne verblasst: eine Referenz für die Perspektive und das Ausrichten von Teilen; "
     "die roten und blauen Linien sind die X- und Z-Achsen. Es bewegt sich, wenn ein Strich oder ein "
     "Verschieben endet (Floor grid at Y=0 hält es fest). Standardmäßig aus; automatisch gespeichert."},
    {"Show symmetry line", "Symmetrielinie anzeigen"},
    {"Draw the line where each Symmetry plane (X, Y or Z; with Local, the Part's own) cuts the active Part, so you see where strokes mirror. Seen from the side a plane is a line. Off by default; saved automatically.",
     "Zeichnet die Linie, an der jede Symmetrieebene (X, Y oder Z; mit Lokal die des Teils selbst) das aktive Teil schneidet, damit du siehst, wo Striche gespiegelt werden. Von der Seite gesehen ist eine Ebene eine Linie. Standardmäßig aus; wird automatisch gespeichert."},
    {"Floor grid at Y=0", "Bodenraster bei Y=0"},
    {"Keep the floor grid at world height zero (Y=0) instead of under the lowest point of the visible Parts: a "
     "fixed reference while you move Parts up and down or work on a base. Off by default (the grid follows the "
     "model); saved automatically.",
     "Halte das Bodenraster auf Welthöhe null (Y=0) anstatt unter dem tiefsten Punkt der sichtbaren "
     "Teile: eine feste Referenz, während du Teile auf und ab bewegst oder an einer Basis arbeitest. "
     "Standardmäßig aus (das Raster folgt dem Modell); automatisch gespeichert."},
    {"Centre view on the pointer", "Ansicht auf den Zeiger zentrieren"},
    {"Slide the view so the point under the pointer is in the middle, keeping the zoom and the angle; the view then "
     "turns about that point. Alt+middle click on the canvas does it in every key style (a drag still pans); this "
     "action does the same at the pointer when you press its key (no key by default: bind one in Preferences > Hotkeys).",
     "Verschiebe die Ansicht so, dass der Punkt unter dem Zeiger in der Mitte liegt, wobei Zoom und "
     "Winkel beibehalten werden; die Ansicht dreht sich dann um diesen Punkt. Alt+Mittelklick auf den "
     "Arbeitsbereich tut dies in jedem Tastenstil (ein Ziehen verschiebt weiterhin); diese Aktion tut "
     "dasselbe am Zeiger, wenn du deren Taste drückst (standardmäßig keine Taste: weise eine unter "
     "Preferences > Hotkeys zu)."},
    {"Backface culling", "Backface Culling"},
    {"Don't draw the back faces of the model: faster on dense meshes, and you see through the openings of open meshes "
     "(a scan, a garment) instead of their inside. Brushes then work only on faces you can see. Off by default; "
     "saved automatically, projects keep their own.",
     "Rückseiten des Modells nicht zeichnen: schneller bei dichten Netzen, und du blickst durch die "
     "Öffnungen offener Netze (ein Scan, ein Kleidungsstück) hindurch statt auf deren Innenseite. "
     "Pinsel wirken dann nur auf sichtbare Flächen. Standardmäßig aus; automatisch gespeichert, "
     "Projekte behalten ihre eigene Einstellung."},
    {"Radial Copies", "Radiale Kopien"},
    {"How many copies radial symmetry makes of every stroke, turned evenly around the axis (2 to 64). With X, Y or Z "
     "on too, each mirror image gets its copies.",
     "Wie viele Kopien die radiale Symmetrie von jedem Strich erzeugt, gleichmäßig um die Achse "
     "gedreht (2 bis 64). Sind X, Y oder Z ebenfalls aktiv, erhält jedes Spiegelbild seine Kopien."},
    // --- PanelAi.cpp (tools/i18n/coverage.py) ---
    {"Enable AI features", "KI-Funktionen aktivieren"},
    {"Brush Lab: describe a brush in words and AI builds it; tweak the recipe with sliders.",
     "Brush Lab: Beschreibe einen Pinsel in Worten und KI baut ihn; passe das Rezept mit "
     "Schiebereglern an."},
    {"Turn an image or a description into a sculptable model (Hugging Face, fal.ai, Meshy, ComfyUI or offline).",
     "Wandle ein Bild oder eine Beschreibung in ein skulptierbares Modell um (Hugging Face, fal.ai, "
     "Meshy, ComfyUI oder offline)."},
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
    // --- PanelBlender.cpp (tools/i18n/coverage.py) ---
    {"Load what Blender sends as soon as it arrives (checked once a second). Off: use Receive from Blender.",
     "Lade, was Blender sendet, sobald es ankommt (wird einmal pro Sekunde geprüft). Aus: Verwende "
     "Receive from Blender."},
    // --- PanelBrushes.cpp (tools/i18n/coverage.py) ---
    {"Follow stroke direction", "Strichrichtung folgen"},
    {"The alpha turns with the stroke: its top points the way you are drawing, for scales, stitches and hair that "
     "line up along the stroke. Small wobbles are smoothed out (the direction is taken every 20 pixels, as Blender's "
     "Rake does). Angle still adds its turn.",
     "Das Alpha dreht sich mit dem Strich mit: Seine Oberseite zeigt in die Zeichenrichtung, für "
     "Schuppen, Nähte und Haare, die sich am Strich ausrichten. Kleine Wackler werden geglättet (die "
     "Richtung wird alle 20 Pixel ermittelt, wie bei Blenders Rake). Angle fügt seine Drehung "
     "weiterhin hinzu."},
    {"Turn the alpha by a fixed angle in degrees (counter-clockwise); Ctrl+click to type.",
     "Drehe das Alpha um einen festen Winkel in Grad (gegen den Uhrzeigersinn); Ctrl+Klick zum Eintippen."},
    {"Angle jitter %.0f", "Winkel-Jitter %.0f"},
    {"The stamp turns with you: with Drag Stamp its top points the way you drag; in a dots stroke it turns along "
     "the stroke. Off, Drag Stamp only sets the size and the stamp keeps Angle's turn. Slide Stamp never turns "
     "while you slide it.",
     "Der Stempel dreht sich mit: Bei Drag Stamp zeigt seine Oberseite in Ziehrichtung; bei einem "
     "Dots-Strich dreht er sich entlang des Strichs. Aus: Drag Stamp legt nur die Größe fest und der "
     "Stempel behält die Drehung von Angle bei. Slide Stamp dreht sich beim Gleiten nie."},
    {"Angle jitter", "Winkel-Jitter"},
    {"Add to alpha pool", "Zum Alpha-Pool hinzufügen"},
    {"Alpha pool", "Alpha-Pool"},
    {"Alpha pool: empty", "Alpha-Pool: leer"},
    {"Each dab and each Drag Stamp takes one of these alphas at random, ahead of the brush's own alpha. Clear puts the brush's own alpha back. Kept until you quit.", "Jeder Tupfer und jeder Drag Stamp wählt zufällig eines dieser Alphas vor dem eigenen Alpha des "
     "Pinsels. Clear stellt das eigene Alpha des Pinsels wieder her. Bleibt bis zum Beenden erhalten."},
    {"Make each dab bigger or smaller by a random amount, up to this many percent either way: wood grain, pores and chips that are never the same size twice.", "Mache jeden Tupfer um einen zufälligen Betrag größer oder kleiner, um bis zu so viele Prozent "
     "in beide Richtungen: Holzmaserung, Poren und Splitter, die nie zweimal gleich groß sind."},
    {"Move each dab off the cursor by a random amount, up to this many percent of the brush radius, so a line of stamps does not sit in a tidy row.", "Versetze jeden Tupfer um einen zufälligen Betrag vom Zeiger weg, um bis zu so viele Prozent des "
     "Pinselradius, damit eine Stempelreihe nicht in einer ordentlichen Linie liegt."},
    {"Position jitter", "Positions-Jitter"},
    {"Position jitter %.0f%%", "Positions-Jitter %.0f%%"},
    {"Right-click an alpha in the Library or the alpha list and pick Add to alpha pool, or right-click a folder of images and pick Use folder as alpha pool. Then every dab takes one of them at random, so scanned planks or pores never repeat. Tile does not apply to pool alphas.", "Klicke mit der rechten Maustaste auf ein Alpha in der Bibliothek oder der Alphaliste und wähle "
     "Zum Alpha-Pool hinzufügen, oder klicke mit rechts auf einen Bilderordner und wähle Ordner als "
     "Alpha-Pool verwenden. Dann übernimmt jeder Tupfer zufällig eines davon, sodass sich gescannte "
     "Bretter oder Poren nie wiederholen. Kacheln gilt nicht für Pool-Alphas."},
    {"Scale jitter", "Skalierungs-Jitter"},
    {"Scale jitter %.0f%%", "Skalierungs-Jitter %.0f%%"},
    {"Use folder as alpha pool", "Ordner als Alpha-Pool verwenden"},
    {"Turn each dab by a random angle, up to this many degrees either way: breaks up repeats in skin, rock and noise "
     "alphas.",
     "Drehe jeden Tupfer um einen zufälligen Winkel, um bis zu so viele Grad in beide Richtungen: "
     "bricht Wiederholungen bei Haut-, Fels- und Rausch-Alphas auf."},
    {"Tile across %.0f", "Horizontal kacheln %.0f"},
    {"Tile across", "Horizontal kacheln"},
    {"Repeat the alpha this many times across the brush (1 = once).",
     "Wiederhole das Alpha so oft quer über den Pinsel (1 = einmal)."},
    {"Tile down %.0f", "Vertikal kacheln %.0f"},
    {"Tile down", "Vertikal kacheln"},
    {"Repeat the alpha this many times down the brush (1 = once).",
     "Wiederhole das Alpha so oft entlang des Pinsels nach unten (1 = einmal)."},
    // --- PanelCut.cpp (tools/i18n/coverage.py) ---
    {"Depth", "Tiefe"},
    // --- PanelExtract.cpp (tools/i18n/coverage.py) ---
    {"Smooths the extracted edge, which otherwise follows the mask's triangles in steps (0 = as masked).",
     "Glättet die extrahierte Kante, die sonst den Dreiecken der Maske stufenförmig folgt (0 = wie "
     "maskiert)."},
    {"Thickness of the shell, as a fraction of the Part's size (0.015 is 1.5%). Negative grows it inward; 0 makes a "
     "single-sided surface.",
     "Dicke der Hülle als Bruchteil der Größe des Teils (0.015 entspricht 1.5%). Ein negativer Wert "
     "lässt sie nach innen wachsen; 0 erzeugt eine einseitige Oberfläche."},
    {"Reshape > Smooth smooths without shrinking the form (Taubin smoothing) instead of the plain smooth, which "
     "also shrinks it.",
     "Reshape > Smooth glättet, ohne die Form schrumpfen zu lassen (Taubin-Glättung), anstelle des "
     "einfachen Glättens, das sie auch schrumpft."},
    // --- PanelFace.cpp (tools/i18n/coverage.py) ---
    {"Give the active Part (a humanoid head, looking down +Z in the front view) the 52 Apple ARKit blend shapes as "
     "sculpt layers: eyeBlinkLeft, jawOpen, mouthSmileRight and the rest, fitted to this head's proportions. Then "
     "fix any of them by sculpting into its layer (Tool > Layers), test them with the presets below, export them as "
     "morph targets (GLB, USD, FBX, Blender) or drive them live from your phone. The landmarks you placed (at least "
     "3) guide the fit; otherwise it finds the face by itself. Eyes, teeth and tongue Parts (by name) and Parts on "
     "the face get the shapes they need. Running it again replaces the 52 layers (undo brings back the old ones and "
     "the fixes sculpted into them).",
     "Weise dem aktiven Teil (ein humanoider Kopf, der in der Frontansicht nach +Z blickt) die 52 "
     "Apple-ARKit-Blendshapes als Skulptierebenen zu: eyeBlinkLeft, jawOpen, mouthSmileRight und den "
     "Rest, angepasst an die Proportionen dieses Kopfes. Korrigiere sie anschließend nach Belieben "
     "durch Skulptieren in deren Ebene (Tool > Layers), teste sie mit den Voreinstellungen unten, "
     "exportiere sie als Morph-Targets (GLB, USD, FBX, Blender) oder steuere sie live über dein "
     "Telefon an. Die von dir platzierten Landmarken (mindestens 3) leiten die Anpassung; andernfalls "
     "wird das Gesicht selbstständig erkannt. Teile für Augen, Zähne und Zunge (nach Name) sowie "
     "Teile im Gesicht erhalten die benötigten Shapes. Eine erneute Ausführung ersetzt die 52 Ebenen "
     "(Rückgängig stellt die alten Ebenen und die hineinskulptierten Korrekturen wieder her)."},
    {"Guide the fit for heads it gets wrong (stylised proportions, a turned head, a bust with big shoulders): click "
     "the eye corners, the nose tip, the mouth corners and the chin on the sculpt, in the order the canvas asks. "
     "Right and left are the character's own (its right eye is on your left in the front view). Click a dot again "
     "later to move it. 3 are enough to start; all 8 fit best. Auto places them all for you to check.",
     "Passe die Einpassung bei fehlerhaften Köpfen an (stilisierte Proportionen, gedrehter Kopf, "
     "Büste mit breiten Schultern): Klicke auf dem Sculpt auf Augenwinkel, Nasenspitze, Mundwinkel "
     "und Kinn in der vom Canvas abgefragten Reihenfolge. Rechts und links beziehen sich auf die "
     "Figur selbst (ihr rechtes Auge liegt in der Frontansicht links). Klicke später erneut auf einen "
     "Punkt, um ihn zu verschieben. 3 reichen für den Anfang; alle 8 passen am besten. Auto platziert "
     "alle zur Überprüfung."},
    {"Find the landmarks automatically (the same fit Generate makes without landmarks) and show them, so you can "
     "check where the eye and mouth corners landed and move any that are off before generating.",
     "Landmarken automatisch ermitteln (dieselbe Einpassung, die Generieren ohne Landmarken vornimmt) "
     "und anzeigen, damit du die Position der Augen- und Mundwinkel prüfen und ungenaue Punkte vor "
     "dem Generieren verschieben kannst."},
    {"Remove the landmarks: Generate then finds the face by itself.",
     "Landmarken entfernen: Generieren erkennt das Gesicht dann von selbst."},
    {"Play a recorded face take on the facial shapes: the JSON frames the phone link records ({\"type\":\"face\", "
     "\"t\":ms, \"weights\":{...}} as an array, {\"frames\":[...]} or JSON Lines).",
     "Einen aufgenommenen Face-Take auf den Gesichts-Shapes abspielen: die JSON-Frames, die die "
     "Smartphone-Verbindung aufzeichnet ({\"type\":\"face\", \"t\":ms, \"weights\":{...}} als Array, "
     "{\"frames\":[...]} oder JSON Lines)."},
    {"Play or pause the loaded take (it loops while Loop is on).",
     "Geladenen Take abspielen oder anhalten (wiederholt sich in Schleife, solange Loop aktiv ist)."},
    {"Bake the loaded take into keyframes at 30 fps: Export GLB writes them as a glTF animation of the morph target "
     "weights, Export USD as time samples (Blender, Maya, Unreal, Omniverse play them). Saved with the project.",
     "Bake den geladenen Take mit 30 fps in Keyframes: Export GLB schreibt sie als glTF-Animation der "
     "Morph-Target-Gewichte, Export USD als Time-Samples (Blender, Maya, Unreal, Omniverse spielen "
     "sie ab). Wird im Projekt gespeichert."},
    {"Remove the baked take, so exports are a still pose again.",
     "Gebakten Take entfernen, sodass Exporte wieder eine Standpose sind."},
    {"Auto: Left and Right shapes are made exact mirror images when the sculpt is symmetric about X = 0. On: always "
     "(asymmetric spots take the average). Off: each side as fitted.",
     "Auto: Left- und Right-Shapes werden exakt gespiegelt, wenn der Sculpt um X = 0 symmetrisch ist. "
     "Ein: Immer (asymmetrische Stellen übernehmen den Mittelwert). Aus: Jede Seite wie eingepasst."},
    {"Eyes (Parts named Eye...) turn for the eyeLook shapes, Teeth / Tongue follow the jaw below the bite (and "
     "tongueOut), and other Parts on the face (brows, lashes, a beard) follow the skin.",
     "Augen (Teile namens Eye...) drehen sich für die eyeLook-Shapes, Zähne / Zunge folgen dem Kiefer "
     "unterhalb des Bisses (und tongueOut), und andere Teile im Gesicht (Brauen, Wimpern, Bart) "
     "folgen der Haut."},
    {"How strongly the presets above are applied (click a preset again to see it).",
     "Wie stark die obigen Voreinstellungen angewendet werden (klicke erneut auf eine Voreinstellung, "
     "um sie zu sehen)."},
    {"This ARKit shape's weight (it drives the same-named layer on every Part). To fix the shape, select its layer in "
     "Tool > Layers, set the weight to 1 and sculpt.",
     "Gewicht dieses ARKit-Shapes (steuert die gleichnamige Ebene auf jedem Teil). Um das Shape zu "
     "korrigieren, wähle seine Ebene unter Werkzeug > Ebenen, setze das Gewicht auf 1 und sculpte."},
    {"Play the take again from the start when it ends.",
     "Take nach dem Ende wieder von vorne abspielen."},
    // --- PanelFill.cpp (tools/i18n/coverage.py) ---
    {"Fill Layers", "Füllebenen"},
    {"New Fill Layer", "Neue Füllebene"},
    {"Add a Fill layer: a material over the whole Part through a mask you build from effects (Edge Wear, Dirt, "
     "Gradient, Thickness, Light Direction, Noise, a painted mask, Levels, Blur, Invert). Change it any time; it "
     "follows the sculpt.",
     "Eine Füllebene hinzufügen: Ein Material über das gesamte Teil durch eine Maske, die du aus "
     "Effekten aufbaust (Edge Wear, Dirt, Gradient, Thickness, Light Direction, Noise, gemalte Maske, "
     "Levels, Blur, Invert). Jederzeit änderbar; folgt dem Sculpt."},
    {"Material Recipe", "Material-Rezept"},
    {"Lay a ready-made stack of Fill layers on the Part: Worn Metal, Painted Edges, Dirt and Dust, Rusted Iron, Wax, Oil Stain. They "
     "read the Part's Mesh Maps, so each model wears where it would. Undoable.",
     "Fertigen Stapel von Füllebenen auf das Teil legen: Worn Metal, Painted Edges, Dirt and Dust, "
     "Rusted Iron, Wax, Oil Stain. Diese lesen die Mesh Maps des Teils aus, sodass jedes Modell an "
     "den passenden Stellen Gebrauchsspuren erhält. Rückgängig machbar."},
    {"Baking Mesh Maps...", "Bake Mesh Maps..."},
    {"No Mesh Maps yet", "Noch keine Mesh Maps"},
    {"Mesh Maps", "Mesh Maps"},
    {"Ambient occlusion, curvature, thickness, position, world normal and ID of the Part on its texture's UVs, which "
     "Fill layers read. Baked in the background when a Fill layer needs them; with Live on, the tiles near what you "
     "sculpt are baked again after each stroke.",
     "Ambient Occlusion, Krümmung, Dicke, Position, World-Normal und ID des Teils auf den UVs seiner "
     "Textur, die von Füllebenen ausgelesen werden. Werden im Hintergrund gebakt, wenn eine Füllebene "
     "sie benötigt; bei aktivem Live werden Kacheln nahe deiner Sculpt-Stelle nach jedem Strich "
     "erneut gebakt."},
    {"Fill colour", "Füllfarbe"},
    {"The base colour the Fill layer lays down.", "Die Grundfarbe, die die Füllebene aufträgt."},
    {"Paint on the model with this layer active (Alt erases)", "Bei aktiver Ebene auf dem Modell malen (Alt löscht)"},
    {"Add mask effect", "Maskeneffekt hinzufügen"},
    {"Add an effect to the bottom of the mask stack. Generators read the Mesh Maps: Edge Wear (convex edges), Dirt (crevices), Gradient, Thickness (thin parts), Light Direction (surfaces facing up). Noise is in 3D, so it has no UV seams. Pattern tiles an alpha along the UVs and joins the island borders. Paint lets you paint the mask with the Paint brush.",
     "Einen Effekt unten im Maskenstapel hinzufügen. Generatoren lesen die Mesh Maps aus: Edge Wear (konvexe Kanten), Dirt (Spalten), Gradient, Thickness (dünne Bereiche), Light Direction (nach oben zeigende Flächen). Noise ist 3D und hat daher keine UV-Nähte. Muster kachelt ein Alpha entlang der UVs und verbindet die Inselränder. Paint ermöglicht das Bemalen der Maske mit dem Paint-Pinsel."},
    // --- PanelForgeSpheres.cpp (tools/i18n/coverage.py) ---
    {"Add a Forge Sphere Part: one root sphere to block out a body, creature or plant from. Click a sphere to grow "
     "limbs from it, drag them into place and proportion, check the skin with Preview (A), then Make Mesh.",
     "Ein Forge Sphere-Teil hinzufügen: Eine Basiskugel zum Blockout eines Körpers, einer Kreatur "
     "oder einer Pflanze. Klicke auf eine Kugel, um Gliedmaßen daraus wachsen zu lassen, ziehe sie an "
     "Position und in Proportion, prüfe die Haut mit Preview (A), dann Make Mesh."},
    {"Build without switching modes: click a sphere to grow a new one from it, drag a sphere to move it, drag "
     "near its edge to resize it (the cursor shows which). Click a link between two spheres to add a joint "
     "there, and drag to place it. Alt+click a sphere to delete it.",
     "Ohne Moduswechsel bauen: Klicke auf eine Kugel, um eine neue daraus wachsen zu lassen, ziehe "
     "eine Kugel zum Verschieben, ziehe nahe ihres Rands zum Skalieren (der Zeiger zeigt die Aktion "
     "an). Klicke auf eine Verbindung zwischen zwei Kugeln, um dort ein Gelenk hinzuzufügen, und "
     "ziehe es an die gewünschte Position. Alt+Klick auf eine Kugel löscht sie."},
    {"Drag a sphere to move it; the links stretch to follow. Symmetry moves its mirror twin too.",
     "Ziehe eine Kugel, um sie zu verschieben; die Verbindungen dehnen sich mit. Symmetrie bewegt "
     "auch den gespiegelten Zwilling."},
    {"Drag a sphere up or right to make it bigger, down or left to make it smaller.",
     "Ziehe eine Kugel nach oben oder rechts, um sie zu vergrößern, nach unten oder links, um sie zu "
     "verkleinern."},
    {"Drag a sphere to move it; it stays under the pointer at its depth and the links stretch to follow. Hold Shift to swing it around the sphere it grows from (its link keeps its length). Symmetry moves its mirror twin too.",
     "Ziehe eine Kugel, um sie zu verschieben; sie bleibt auf ihrer Tiefe unter dem Mauszeiger und "
     "die Verbindungen dehnen sich mit. Halte Shift gedrückt, um sie um ihre Ursprungskugel zu "
     "schwenken (ihre Verbindung behält die Länge). Symmetrie bewegt auch den gespiegelten Zwilling."},
    {"Snap to Surface",
     "An Oberfläche einrasten"},
    {"Move Branch",
     "Ast verschieben"},
    {"Moving a sphere puts its centre on the surface of the sphere under the pointer (off them, it moves at its depth as usual). Handy for seating a head or limb on the body.",
     "Das Verschieben einer Kugel platziert ihren Mittelpunkt auf der Oberfläche der Kugel unter dem "
     "Zeiger (außerhalb bewegt sie sich wie gewohnt auf ihrer Tiefe). Praktisch zum Ansetzen von Kopf "
     "oder Gliedmaßen am Körper."},
    {"Moving a sphere carries everything that grows from it along, keeping its shape: drag a leg and the foot comes too, drag the body and the whole creature moves. Off, only the sphere moves and its links stretch.",
     "Das Verschieben einer Kugel nimmt alles mit, was daraus wächst, und behält die Form bei: Ziehe "
     "ein Bein und der Fuß folgt, ziehe den Körper und die ganze Kreatur bewegt sich. Aus: Nur die "
     "Kugel bewegt sich und ihre Verbindungen dehnen sich."},
    {"Drag places child", "Ziehen platziert Kind"},
    {"Child size", "Kindgröße"},
    {"Child size %.2f", "Kindgröße %.2f"},
    {"How big a new sphere is, in its parent's radii. A Draw click and Drag places child start from this size.",
     "Wie groß eine neue Kugel ist, in Radien ihrer Elternkugel. Ein Klick in Zeichnen und Ziehen platziert Kind beginnen mit dieser Größe."},
    {"Draw: dragging on a sphere grows a new sphere and moves it away from it (one drag places a limb joint) "
     "instead of moving the sphere. Off, hold Ctrl while you drag for the same.",
     "Zeichnen: Ziehen an einer Kugel lässt eine neue Kugel wachsen und entfernt sie von ihr "
     "(einmaliges Ziehen platziert ein Gliedmaßengelenk), statt die Kugel zu verschieben. Aus: Halte "
     "beim Ziehen Ctrl gedrückt, um dasselbe zu tun."},
    {"click: add  drag: move", "Klick: Hinzufügen  Ziehen: Verschieben"},
    {"drag: add", "Ziehen: Hinzufügen"},
    {"drag: resize", "Ziehen: Skalieren"},
    {"Delete Selected", "Auswahl löschen"},
    {"Delete the selected sphere (the one you last clicked or added, outlined in orange) and everything growing from "
     "it. The root stays.",
     "Die ausgewählte Kugel (die zuletzt angeklickte oder hinzugefügte, orange umrandet) und alles, "
     "was daraus wächst, löschen. Die Wurzel bleibt erhalten."},
    {"Insert Between", "Dazwischen einfügen"},
    {"Add a joint halfway along the link from the selected sphere to the one it grows from.",
     "Ein Gelenk auf halber Strecke der Verbindung zwischen der ausgewählten Kugel und ihrer "
     "Ursprungskugel hinzufügen."},
    {"Set as Root", "Als Wurzel festlegen"},
    {"Make the selected sphere the root: the armature keeps its shape and grows from there (the links on the way turn "
     "around).",
     "Die ausgewählte Kugel zur Wurzel machen: Das Skelett behält seine Form und wächst von dort aus "
     "(die dazwischenliegenden Verbindungen kehren sich um)."},
    {"Show the skin Make Mesh would build instead of the spheres. Turn it off to edit the spheres again.",
     "Die Haut anzeigen, die Make Mesh anstelle der Kugeln erzeugen würde. Ausschalten, um die Kugeln "
     "wieder zu bearbeiten."},
    {"Build the skin as a new, sculptable Part right below (watertight quads, one face group per link), like Make "
     "Adaptive Skin. The Forge Sphere Part is hidden and kept: show it to change the proportions and make a new mesh.",
     "Die Haut als neues, sculptbares Teil direkt darunter erstellen (wasserdichte Quads, eine "
     "Flächengruppe pro Verbindung), wie Make Adaptive Skin. Das Forge Sphere-Teil wird ausgeblendet "
     "und behalten: Blende es ein, um Proportionen zu ändern und ein neues Netz zu erstellen."},
    {"How dense Make Mesh's skin is: cells across the model's longest side. 128 suits a blockout; raise it for thin "
     "fingers or tails.",
     "Wie dicht die Haut von Make Mesh ist: Zellen entlang der längsten Seite des Modells. 128 eignet "
     "sich für ein Blockout; für dünne Finger oder Schwänze erhöhen."},
    {"Forge Sphere insert", "Forge Sphere einfügen"},
    {"Forge Sphere add", "Forge Sphere hinzufügen"},
    // --- PanelGeometry.cpp (tools/i18n/coverage.py) ---
    {"The subdivision level to sculpt at: 1 is the base cage, the highest has the finest detail. D / Shift+D step up "
     "/ down. Detail is kept on every level.",
     "Die Unterteilungsstufe, auf der gesculptet wird: 1 ist der Basiskäfig, die höchste besitzt die "
     "feinsten Details. D / Shift+D wechselt nach oben / unten. Details bleiben auf jeder Stufe "
     "erhalten."},
    {"Micro levels above the highest subdivision level: each 4x the triangles, stored as one 16-bit displacement per "
     "point (no mesh), so 300 million triangles take about 0.4 GB and sculpt in real time. Move reshapes the level "
     "below and the detail rides along.",
     "Mikrostufen über der höchsten Unterteilungsstufe: jeweils 4x so viele Dreiecke, gespeichert als "
     "ein 16-Bit-Displacement pro Punkt (kein Netz), sodass 300 Millionen Dreiecke etwa 0,4 GB "
     "belegen und in Echtzeit gesculptet werden können. Move formt die darunterliegende Stufe um und "
     "die Details wandern mit."},
    // --- PanelIntegrations.cpp (tools/i18n/coverage.py) ---
    {"Show SculptForge on Discord", "SculptForge auf Discord anzeigen"},
    {"Your Discord profile shows SculptForge, its icon, the time since you started it and one word for what you're "
     "doing: Sculpting, Painting or Idle. Sent only to the Discord app on this computer, which shows it to your "
     "friends. Needs the Discord app running. New installs on macOS and Linux start with it on; the Windows installer asks.",
     "Dein Discord-Profil zeigt SculptForge, dessen Icon, die Zeit seit dem Start und ein Wort für deine Aktivität: Sculpting, Painting oder Idle. Wird nur an die Discord-App auf diesem Computer gesendet, die es deinen Freunden anzeigt. Erfordert eine laufende Discord-App. Neuinstallationen unter macOS und Linux starten damit aktiviert; das Windows-Installationsprogramm fragt."},
    {"Shown on your Discord profile: SculptForge, its icon, the time since you started it, and Sculpting, Painting "
     "or Idle (nothing done for five minutes). Sent only to the Discord app on this computer. Nothing else: no "
     "file names, folders, Part names, user name or model details.",
     "Auf deinem Discord-Profil wird angezeigt: SculptForge, dessen Icon, die Zeit seit dem Start "
     "sowie Sculpting, Painting oder Idle (fünf Minuten lang keine Aktivität). Wird nur an die "
     "Discord-App auf diesem Computer gesendet. Sonst nichts: Keine Dateinamen, Ordner, Teil-Namen, "
     "Benutzernamen oder Modelldetails."},
    {"Discord now shows only SculptForge and what you're doing, never the file name or a challenge theme. Those "
     "two options are gone.",
     "Discord zeigt jetzt nur noch SculptForge und deine Aktivität an, niemals den Dateinamen oder "
     "ein Challenge-Thema. Diese beiden Optionen wurden entfernt."},
    // --- PanelKelvinlet.cpp (tools/i18n/coverage.py) ---
    {"How the Kelvinlet brushes' material keeps its volume (Poisson's ratio): 0 is rubbery (it stretches without "
     "bulging), 100 is incompressible clay (pressing in bulges the surface up around the thumb, pulling out draws "
     "the sides in).",
     "Wie das Material der Kelvinlet-Pinsel sein Volumen beibehält (Poissonzahl): 0 ist gummiartig "
     "(dehnt sich ohne Ausbeulung), 100 ist inkompressibler Ton (Eindrücken wölbt die Oberfläche um "
     "den Daumen auf, Herausziehen zieht die Seiten nach innen)."},
    {"A tighter, more pointed peak at the brush centre with the same soft reach (a smaller inner scale of the "
     "multi-scale Kelvinlet): for pulling points and tips.",
     "Eine engere, spitzere Spitze in der Pinselmitte bei gleicher weicher Reichweite (kleinere "
     "innere Skalierung des Multiskalen-Kelvinlets): Zum Herausziehen von Punkten und Spitzen."},
    {"Detail Clone: the distance between stamps along the stroke, in stamp widths (1 = edge to edge).",
     "Detail Clone: Der Abstand zwischen Stempeln entlang des Strichs in Stempelbreiten (1 = Kante an "
     "Kante)."},
    {"Detail Clone: each stamp's top turns with the stroke (a row of scales or rivets along a curve); off, every "
     "stamp keeps the screen's up.",
     "Detail Clone: Die Oberseite jedes Stempels dreht sich mit dem Strich (eine Reihe von Schuppen "
     "oder Nieten entlang einer Kurve); aus: Jeder Stempel behält die Bildschirmausrichtung nach oben "
     "bei."},
    {"Alpha and VDM from the viewport: drag a square over any sculpted detail (Shift for a circle) and capture it as "
     "a grayscale height alpha and as a vector displacement brush, ready to stamp with the VDM brush or along "
     "strokes with Detail Clone, and to save in your library.",
     "Alpha und VDM aus dem Viewport: Ziehe ein Quadrat über ein gesculptetes Detail (Shift für einen "
     "Kreis) und erfasse es als Graustufen-Höhen-Alpha sowie als Vector-Displacement-Pinsel, bereit "
     "zum Stempeln mit dem VDM-Pinsel oder entlang von Strichen mit Detail Clone und zum Speichern in "
     "deiner Bibliothek."},
    {"What counts as the detail: the capture is the surface minus a smoothed copy of itself. 0 measures from a flat "
     "plane (the whole shape); higher takes away more of the broad form, so a detail on a curved arm or cheek "
     "captures flat. The VDM keeps each point's sideways offset too (overhangs).",
     "Was als Detail gilt: Die Erfassung ist die Oberfläche abzüglich einer geglätteten Kopie ihrer "
     "selbst. 0 misst von einer flachen Ebene (die gesamte Form); höhere Werte ziehen mehr von der "
     "Grundform ab, sodass ein Detail auf einem gekrümmten Arm oder einer Wange flach erfasst wird. "
     "Das VDM behält auch den seitlichen Versatz jedes Punktes bei (Überhänge)."},
    {"Fades the capture out toward its border, so stamps blend into any surface.",
     "Blendet die Erfassung zum Rand hin aus, sodass Stempel weich in jede Oberfläche übergehen."},
    {"Pixels a side of the alpha and the map (512 or less suits most details).",
     "Pixel pro Seite des Alphas und der Map (512 oder weniger reicht für die meisten Details)."},
    {"Height alpha: measure from a plane fitted to the surface (a tilted surface captures level) instead of the "
     "screen's plane.",
     "Höhen-Alpha: Von einer an die Oberfläche angepassten Ebene messen (eine geneigte Oberfläche "
     "wird plan erfasst) statt von der Bildschirmebene."},
    {"Height alpha: white = deepest (for carving brushes).",
     "Höhen-Alpha: Weiß = Am tiefsten (für Schnitzpinsel)."},
    {"What the alpha and the VDM are called in your library (the same name replaces).",
     "Wie Alpha und VDM in deiner Bibliothek heißen (gleicher Name ersetzt)."},
    {"Make the height capture the brush alpha (it shapes every brush's stamp).",
     "Die Höhenerfassung zum Pinsel-Alpha machen (formt den Stempel jedes Pinsels)."},
    {"Make the capture the VDM brush's map and pick the VDM brush (Drag Stamp stamps it).",
     "Die Erfassung zur Map des VDM-Pinsels machen und den VDM-Pinsel wählen (Drag Stamp stempelt sie)."},
    {"Paint copies of the captured detail along your strokes, each turned to follow the stroke.",
     "Kopien des erfassten Details entlang deiner Striche malen, jeweils in Strichrichtung gedreht."},
    {"Keep both: the alpha as a PNG in your Library Alphas folder, the VDM in your brush library (Alpha picker, Brush "
     "> Vector Displacement and the Library's Brush tab), with thumbnails.",
     "Beides behalten: Das Alpha als PNG im Ordner Bibliothek > Alphas, das VDM in deiner "
     "Pinselbibliothek (Alpha-Auswahl, Pinsel > Vector Displacement und der Pinsel-Reiter der "
     "Bibliothek), mit Vorschaubildern."},
    // --- PanelMasking.cpp (tools/i18n/coverage.py) ---
    {"Mask ridges, peaks and sharp edges (replaces the mask; uses the mask strength)",
     "Grate, Spitzen und scharfe Kanten maskieren (ersetzt die Maske; nutzt die Maskenstärke)"},
    {"Mask where the vertex paint is close to the main colour (the left shelf's swatch); Tolerance sets how close.",
     "Bereiche maskieren, in denen das Vertex-Malen nahe an der Hauptfarbe liegt (Farbfeld in der "
     "linken Leiste); Toleranz bestimmt die Nähe."},
    {"Mask what faces the camera (or faces up or down; Facing below), within the angle: e.g. the front of a face, or "
     "the top of a rock.",
     "Bereiche maskieren, die zur Kamera zeigen (oder nach oben bzw. unten zeigen; Ausrichtung "
     "unten), innerhalb des Winkels: z. B. die Vorderseite eines Gesichts oder die Oberseite eines "
     "Felsens."},
    {"Mask the open edges of the mesh and the edge rings inside them, so sculpting never moves the border. Replaces "
     "the mask and uses the mask strength. A closed mesh has no open edges.",
     "Die offenen Kanten des Netzes und die Kantenringe darin maskieren, damit Sculpting den Rand nie "
     "verschiebt. Ersetzt die Maske und nutzt die Maskenstärke. Ein geschlossenes Netz hat keine "
     "offenen Kanten."},
    {"Cavity / peaks threshold %.2f", "Schwelle Vertiefung/Grat %.2f"},
    {"How deep a crease (By cavity) or how sharp a ridge (By peaks) must be: 0 takes anything, higher only the "
     "strongest.",
     "Wie tief eine Falte (Nach Vertiefung) oder wie scharf ein Grat (Nach Grat) sein muss: 0 erfasst "
     "alles, höhere Werte nur die stärksten."},
    {"Colour tolerance %.2f", "Farbtoleranz %.2f"},
    {"Border rings %d", "Randringe %d"},
    {"Face Group borders", "Flächengruppenränder"},
    {"By border also masks where face groups meet.",
     "Nach Rand maskiert auch dort, wo Flächengruppen aufeinandertreffen."},
    {"Soft", "Weich"},
    {"By border fades the mask from the border towards the innermost ring.",
     "Nach Rand blendet die Maske vom Rand zum innersten Ring hin weich aus."},
    // --- PanelMaya.cpp (tools/i18n/coverage.py) ---
    {"Get automatically", "Automatisch abrufen"},
    {"Load what Maya sends as soon as it arrives: SculptForge checks the exchange folder's manifest every "
     "250 ms (its modification time and size only). On once you choose the folder; off: use Get from Maya.",
     "Von Maya gesendete Daten direkt beim Eintreffen laden: SculptForge prüft das Manifest des "
     "Austauschordners alle 250 ms (nur Änderungsdatum und Größe). Aktiv, sobald du den Ordner "
     "wählst; aus: Aus Maya abrufen verwenden."},
    {"Turn the Maya bridge off", "Maya-Bridge deaktivieren"},
    {"Forget the exchange folder; nothing in it is deleted.",
     "Austauschordner vergessen; darin wird nichts gelöscht."},
    // --- PanelPacks.cpp (tools/i18n/coverage.py) ---
    {"Install Pack...", "Paket installieren..."},
    {"Install a SculptForge pack (.sfpack): brushes, alphas, Lit Spheres, Material Recipes, VDMs, keymaps, pie menus "
     "and macros. A review shows exactly what's inside, its license and its author before anything is installed. "
     "Packs hold data only: nothing in one ever runs.",
     "Ein SculptForge-Paket (.sfpack) installieren: Pinsel, Alphas, Lit Spheres, Material Recipes, "
     "VDMs, Tastaturbelegungen, Pie-Menüs und Makros. Eine Prüfung zeigt vor der Installation genau "
     "den Inhalt, die Lizenz und den Autor. Pakete enthalten nur Daten: Nichts darin wird jemals "
     "ausgeführt."},
    {"New Pack...", "Neues Paket..."},
    {"Make a pack from your own brushes, alphas, Lit Spheres, Material Recipe, VDMs, pie menus, shortcuts and macros, "
     "to share as one .sfpack file.",
     "Erstelle ein Paket aus eigenen Pinseln, Alphas, Lit Spheres, Material Recipes, VDMs, Pie-Menüs, "
     "Shortcuts und Makros, um es als einzelne .sfpack-Datei zu teilen."},
    {"Packs", "Pakete"},
    {"Library > Packs: the installed packs. Switch one off or remove it, apply its keymap, add its pie menus.",
     "Bibliothek > Pakete: Die installierten Pakete. Deaktiviere oder entferne eines, wende seine "
     "Tastaturbelegung an, füge seine Pie-Menüs hinzu."},
    {"Record Macro", "Makro aufzeichnen"},
    {"Start recording: the commands you run (menus, buttons, the console) are kept as a macro until you press it "
     "again. Files inside the project folder are kept as relative paths, any other file is asked for when the macro "
     "runs.",
     "Aufzeichnung starten: Ausgeführte Befehle (Menüs, Schaltflächen, die Konsole) werden bis zum "
     "erneuten Drücken als Makro gespeichert. Dateien im Projektordner werden als relative Pfade "
     "gespeichert, alle anderen Dateien werden beim Ausführen des Makros abgefragt."},
    {"Macro Editor", "Makro-Editor"},
    {"Write or change a macro: SculptForge commands, one per line, checked as you type. Only SculptForge's own "
     "commands, nothing that reaches the network, and files only inside the project folder or picked when it runs.",
     "Makro schreiben oder ändern: SculptForge-Befehle, einer pro Zeile, direkt bei der Eingabe "
     "geprüft. Nur eigene Befehle von SculptForge, keine Netzwerkzugriffe, und Dateien nur innerhalb "
     "des Projektordners oder bei Ausführung ausgewählt."},
    {"Macros", "Makros"},
    {"Install Pack", "Paket installieren"},
    {"This pack can't be installed", "Dieses Paket kann nicht installiert werden"},
    {"Nothing was installed. SculptForge only installs packs that pass every check: plain data files of the kinds a "
     "pack may hold, listed in its pack.json, within safe sizes, with nothing that could leave the pack's folder.",
     "Es wurde nichts installiert. SculptForge installiert nur Pakete, die jede Prüfung bestehen: "
     "Reine Datendateien der zulässigen Pakettypen, aufgeführt in der pack.json, innerhalb sicherer "
     "Größen und ohne Inhalte, die den Paketordner verlassen könnten."},
    {"Member pack", "Mitglieder-Paket"},
    {"Author:", "Autor:"},
    {"License:", "Lizenz:"},
    {"Replaces the installed version", "Ersetzt die installierte Version"},
    {"Contains:", "Enthält:"},
    {"No license text in the pack (see License above).",
     "Kein Lizenztext im Paket (siehe Lizenz oben)."},
    {"Packs hold data only: nothing in this one runs on install or when a project opens. Its macros list their "
     "commands and ask before they first run.",
     "Pakete enthalten nur Daten: Nichts hierin wird bei der Installation oder beim Öffnen eines "
     "Projekts ausgeführt. Seine Makros listen ihre Befehle auf und fragen vor dem ersten Ausführen "
     "nach."},
    {"Keymaps and pie menus are only applied when you choose to (Library > Packs).",
     "Tastaturbelegungen und Pie-Menüs werden nur angewendet, wenn du es auswählst (Bibliothek > Pakete)."},
    {"Install", "Installieren"},
    {"Copy the pack into SculptForge's packs folder and add its items to the lists.",
     "Das Paket in den packs-Ordner von SculptForge kopieren und seine Einträge zu den Listen hinzufügen."},
    {"Stop Recording", "Aufzeichnung stoppen"},
    {"Safe mode (--no-packs): no pack is loaded this session",
     "Abgesicherter Modus (--no-packs): In dieser Sitzung wird kein Paket geladen"},
    {"No packs installed. Drop a .sfpack on the window or use Install Pack...",
     "Keine Pakete installiert. Ziehe ein .sfpack auf das Fenster oder nutze Paket installieren..."},
    {"Pack on", "Paket an"},
    {"Off: its items leave the lists until you switch it on again (nothing is deleted).",
     "Aus: Seine Einträge verschwinden aus den Listen, bis du es wieder aktivierst (nichts wird gelöscht)."},
    {"Free for everyone. Insiders will get each release about two weeks early, starting with SculptForge 2027, and a vote on what's next.",
     "Kostenlos für alle. Insider erhalten jede Version etwa zwei Wochen früher, ab SculptForge 2027, und eine Stimme darüber, was als Nächstes kommt."},
    {"Hold Ctrl over any control to see what it does. Shift+F1 opens the guide any time.", "Halte Ctrl über einem Bedienelement gedrückt, um dessen Funktion zu sehen. Shift+F1 öffnet "
     "jederzeit die Anleitung."},
    {"Opens in your browser.", "Öffnet im Browser."},
    {"Your art is never uploaded or used for training.", "Deine Kunst wird niemals hochgeladen oder für Trainingszwecke verwendet."},
    {"Details", "Details"},
    {"Remove", "Entfernen"},
    {"Delete the pack and everything it brought. Your own files are never touched.",
     "Das Paket und alle enthaltenen Daten löschen. Deine eigenen Dateien bleiben unberührt."},
    {"Apply keymap", "Tastaturbelegung anwenden"},
    {"Add pie menu", "Pie-Menü hinzufügen"},
    {"Run", "Ausführen"},
    {"Your macros", "Deine Makros"},
    {"Pack keymaps", "Paket-Tastaturbelegungen"},
    {"Take the keys of this keymap from an installed pack (only actions SculptForge knows; a key another action had "
     "moves here). Saved automatically.",
     "Tasten dieser Belegung aus einem installierten Paket übernehmen (nur SculptForge bekannte "
     "Aktionen; einer anderen Aktion zugewiesene Tasten werden hierher verschoben). Automatisch "
     "gespeichert."},
    {"New Pack", "Neues Paket"},
    {"The pack's name, shown next to every item it brings.",
     "Der Name des Pakets, angezeigt neben jedem enthaltenen Eintrag."},
    {"Id", "ID"},
    {"Its folder name: lower-case letters, digits, '.', '_' or '-'. A newer version keeps the same id.",
     "Sein Ordnername: Kleinbuchstaben, Ziffern, '.', '_' oder '-'. Eine neuere Version behält "
     "dieselbe ID bei."},
    {"Version", "Version"},
    {"Author", "Autor"},
    {"Who made it (shown when it's installed).", "Wer es erstellt hat (wird bei der Installation angezeigt)."},
    {"License", "Lizenz"},
    {"For example CC-BY-4.0, CC0-1.0 or your own terms.", "Zum Beispiel CC-BY-4.0, CC0-1.0 oder eigene Bedingungen."},
    {"Member pack (insider channel)", "Mitglieder-Paket (Insider-Kanal)"},
    {"Marks the pack as a members' pack (Member Requests). Display only: anyone can install it.",
     "Markiert das Paket als Mitglieder-Paket (Member Requests). Nur Anzeige: Jeder kann es installieren."},
    {"Nothing of your own yet: save brushes, put alphas and Lit Spheres in your Library folders, record a macro...",
     "Noch keine eigenen Inhalte: Speichere Pinsel, lege Alphas und Lit Spheres in deine "
     "Bibliotheksordner, zeichne ein Makro auf..."},
    {"Save Pack...", "Paket speichern..."},
    {"Save Pack", "Paket speichern"},
    {"Write the .sfpack, checked exactly as an install would check it.",
     "Schreibt das .sfpack, exakt so geprüft wie bei einer Installation."},
    {"Run Macro?", "Makro ausführen?"},
    {"Your macro", "Dein Makro"},
    {"Files it uses stay inside the project folder.",
     "Verwendete Dateien bleiben im Projektordner."},
    {"Run it now. You won't be asked again for this macro unless it changes.",
     "Jetzt ausführen. Du wirst für dieses Makro nicht mehr gefragt, es sei denn, es ändert sich."},
    {"One command per line, as in the console (# starts a comment). Files: a path inside the project folder, or ? to "
     "pick one when it runs.",
     "Ein Befehl pro Zeile wie in der Konsole (# beginnt einen Kommentar). Dateien: Ein Pfad im "
     "Projektordner oder ?, um bei der Ausführung eine auszuwählen."},
    {"Recording macro", "Makro wird aufgezeichnet"},
    // --- PanelPaintLayers.cpp (tools/i18n/coverage.py) ---
    {"New layer", "Neue Ebene"},
    {"A paint layer, as in Tool > Paint Layers. Click to paint on it. Layers composite bottom to top with their blend mode and opacity.",
     "Eine Malebene wie unter Werkzeug > Malebenen. Klicke, um darauf zu malen. Ebenen werden von "
     "unten nach oben mit ihrem Mischmodus und ihrer Deckkraft zusammengesetzt."},
    {"Fill layer with a mask. Edit it under Tool > Paint Layers.", "Füllebene mit Maske. Bearbeite sie unter Werkzeug > Malebenen."},
    {"Lock the layer: the Paint brush, fills, clears and merges leave it alone.",
     "Ebene sperren: Paint-Pinsel, Füllen, Leeren und Zusammenführen wirken sich nicht darauf aus."},
    {"Show or hide the layer. Hidden layers don't show or export.",
     "Ebene ein- oder ausblenden. Ausgeblendete Ebenen werden weder angezeigt noch exportiert."},
    {"How the active layer mixes with the layers below, with Photoshop's maths: Multiply darkens, Screen lightens, "
     "Overlay adds contrast (50% grey changes nothing), Add brightens, ...",
     "Wie sich die aktive Ebene mit den darunterliegenden Ebenen mischt (nach Photoshop-Berechnung): "
     "Multiplizieren dunkelt ab, Negativ multiplizieren hellt auf, Ineinanderkopieren verstärkt den "
     "Kontrast (50% Grau ändert nichts), Addieren erhellt, ..."},
    {"How strongly the active layer shows (0-100%). Painting keeps its own coverage.",
     "Wie stark die aktive Ebene sichtbar ist (0-100%). Malen behält seine eigene Deckung bei."},
    {"Add a transparent paint layer above the active one and paint on it.",
     "Eine transparente Malebene über der aktiven hinzufügen und darauf malen."},
    {"Copy the active layer (Base becomes an opaque layer) to a new layer above it.",
     "Die aktive Ebene (Basis wird zu einer deckenden Ebene) auf eine neue Ebene darüber kopieren."},
    {"Delete the active layer (undoable). Base can't be deleted.",
     "Die aktive Ebene löschen (rückgängig machbar). Basis kann nicht gelöscht werden."},
    {"Move the active layer up the stack (it then covers the layer it passed).",
     "Die aktive Ebene im Stapel nach oben bewegen (sie überdeckt dann die überholte Ebene)."},
    {"Move the active layer down the stack (Base stays at the bottom).",
     "Die aktive Ebene im Stapel nach unten bewegen (Basis bleibt ganz unten)."},
    {"Merge the active layer into the one below it (Base for the lowest layer), keeping how it looks.",
     "Die aktive Ebene mit der darunterliegenden zusammenführen (Basis bei der untersten Ebene), ohne "
     "das Aussehen zu verändern."},
    {"Flatten", "Auf eine Ebene reduzieren"},
    {"Bake every visible layer into Base and remove the layers (hidden layers are discarded).",
     "Alle sichtbaren Ebenen in Basis baken und die Ebenen entfernen (ausgeblendete Ebenen werden "
     "verworfen)."},
    {"Clear the active layer: a layer becomes transparent, Base white. Undoable.",
     "Aktive Ebene leeren: Eine Ebene wird transparent, Basis weiß. Rückgängig machbar."},
    {"Fill the active layer with the current colour (respects the mask, like Color > Fill).",
     "Die aktive Ebene mit der aktuellen Farbe füllen (berücksichtigt die Maske, wie Farbe > Füllen)."},
    // --- PanelParts.cpp (tools/i18n/coverage.py) ---
    {"Draw the other Parts solid again", "Andere Teile wieder deckend zeichnen"},
    {"See through the other Parts to the active one", "Durch die anderen Teile hindurch auf das aktive Teil blicken"},
    // --- PanelPbr.cpp (tools/i18n/coverage.py) ---
    {"Write the texture's channels as image files for an engine or DCC, with the export preset chosen beside the "
     "button (Unreal, Unity URP / HDRP, glTF, Godot, Blender, USD).",
     "Texturkanäle als Bilddateien für eine Engine oder DCC ausgeben, mit der neben der Schaltfläche "
     "gewählten Export-Voreinstellung (Unreal, Unity URP / HDRP, glTF, Godot, Blender, USD)."},
    {"Show one channel on its own on the model: roughness, metallic, height, AO and opacity in grey, the normal as "
     "its colours (with the height's normal in it), emission in colour. Painting updates it live.",
     "Einen einzelnen Kanal isoliert auf dem Modell anzeigen: Roughness, Metallic, Height, AO und "
     "Deckkraft in Grau, Normal als Farben (inklusive der Normal aus Height), Emission in Farbe. "
     "Malen aktualisiert ihn live."},
    {"Which files Export Maps writes and how channels are packed. Your own presets are JSON files (export_maps "
     "preset=path/to/preset.json; see the guide's Export presets page).",
     "Welche Dateien Export Maps schreibt und wie Kanäle gepackt werden. Eigene Voreinstellungen sind "
     "JSON-Dateien (export_maps preset=pfad/zu/preset.json; siehe Seite Export presets in der "
     "Anleitung)."},
    {"Set the brush's colour, roughness and metallic at once, and make it paint those channels.",
     "Farbe, Roughness und Metallic des Pinsels gleichzeitig festlegen und diese Kanäle bemalen lassen."},
    {"Which way painted normals lean (x, y); 0, 0 paints a flat normal.",
     "In welche Richtung gemalte Normalen neigen (x, y); 0, 0 malt eine flache Normale."},
    {"Whether this layer affects the channel. Right-click for the channel's blend mode (Normal Combine lays normal "
     "detail onto the normals below) and opacity.",
     "Ob diese Ebene den Kanal beeinflusst. Rechtsklick für Mischmodus (Normal Combine legt "
     "Normalen-Details über darunterliegende Normalen) und Deckkraft des Kanals."},
    // --- PanelPerformance.cpp (tools/i18n/coverage.py) ---
    {"While you rotate, pan or zoom a big scene (over the hardware profile's motion proxy threshold, which the frame "
     "governor adjusts; 10 million triangles without a profile), draw a lighter version without antialiasing, so the "
     "view keeps up; it is full detail again as soon as the view stops.",
     "Beim Drehen, Schwenken oder Zoomen einer großen Szene (über dem Motion-Proxy-Schwellenwert des "
     "Hardwareprofils, den der Frame-Governor anpasst; 10 Millionen Dreiecke ohne Profil) eine "
     "leichtere Version ohne Kantenglättung zeichnen, damit die Ansicht flüssig bleibt; sobald die "
     "Bewegung stoppt, wird wieder das volle Detail dargestellt."},
    {"Run brushes, normal and BVH updates and project saving on every core. Turn it off only to compare speeds or "
     "rule it out when troubleshooting: the results are the same either way.",
     "Pinsel, Normalen- und BVH-Aktualisierungen sowie Projektspeicherung auf allen Kernen ausführen. "
     "Nur deaktivieren, um Geschwindigkeiten zu vergleichen oder Fehlerursachen einzugrenzen: Die "
     "Ergebnisse sind in beiden Fällen identisch."},
    {"Sculpt strokes work out the brush on their own thread while the view keeps drawing at full speed, and show the "
     "dabs still being worked out as a preview on the surface, with the cursor and the stroke's head drawn where the "
     "pen is about to be. On a heavy mesh the surface moves under the pen at once and lifting the pen is instant. "
     "The finished sculpt is exactly the same either way.",
     "Sculpt-Striche berechnen den Pinsel auf einem eigenen Thread, während die Ansicht mit voller "
     "Geschwindigkeit weiterzeichnet, und zeigen noch in Berechnung befindliche Tupfer als Vorschau "
     "auf der Oberfläche an, wobei Zeiger und Strichspitze dort gezeichnet werden, wo der Stift "
     "gleich sein wird. Bei einem dichten Netz bewegt sich die Oberfläche sofort unter dem Stift und "
     "das Absetzen erfolgt verzögerungsfrei. Das fertige Sculpt ist in beiden Fällen exakt gleich."},
    {"Experimental. The Move brush's drag is drawn by the graphics card from where the surface started, so it follows "
     "the pen at the view's frame rate whatever the mesh size; the move itself is applied once, exactly, when you "
     "lift the pen. Big drags on meshes of a million vertices or more always move this way; this turns it on for every mesh and size. Not "
     "with masks, hidden parts, sculpt layers, micro levels, Connected Only or View falloff (Move works as before "
     "there).",
     "Experimentell. Das Ziehen des Move-Pinsels wird von der Grafikkarte ab der ursprünglichen "
     "Oberfläche gezeichnet, sodass es dem Stift unabhängig von der Netzgröße mit der "
     "Bildwiederholrate der Ansicht folgt; die Verschiebung selbst wird beim Absetzen des Stifts "
     "einmal exakt angewendet. Weites Ziehen auf Netzen ab einer Million Vertices bewegt sich immer "
     "so; dies aktiviert es für jedes Netz und jede Größe. Nicht bei Masken, ausgeblendeten Teilen, "
     "Sculpt-Ebenen, Mikrostufen, Connected Only oder Ansichts-Abfall (Move arbeitet dort wie bisher)."},
    {"Experimental. On meshes of 2 million vertices or more, big brushes are worked out on their own thread; with "
     "this on, the dabs still being worked out are shown as a preview on the surface (as Predictive Strokes does), "
     "so the stroke stays under the pen. The finished sculpt is exactly the same either way.",
     "Experimentell. Auf Netzen mit 2 Millionen oder mehr Vertices werden große Pinsel auf einem "
     "eigenen Thread berechnet; hierbei werden noch in Berechnung befindliche Tupfer als Vorschau auf "
     "der Oberfläche angezeigt (wie bei Predictive Strokes), sodass der Strich unter dem Stift "
     "bleibt. Das fertige Sculpt ist in beiden Fällen exakt gleich."},
    {"Experimental. While you sculpt, the changed part of the mesh goes to the graphics card through memory both can "
     "see, and the card copies it into place itself, instead of the driver copying it during the frame. The sculpt "
     "and the view are exactly the same either way; needs a driver with buffer storage (OpenGL 4.4).",
     "Experimentell. Beim Sculpten gelangt der veränderte Teil des Netzes über gemeinsam genutzten "
     "Speicher an die Grafikkarte, und die Karte kopiert ihn selbst an Ort und Stelle, anstatt dass "
     "der Treiber dies während des Frames übernimmt. Sculpt und Ansicht sind in beiden Fällen exakt "
     "gleich; erfordert einen Treiber mit Buffer-Storage (OpenGL 4.4)."},
    {"With Predictive Strokes: while you sculpt, the brush only moves the surface and shades the moved part from its "
     "facets; the smooth shading, the cavities and the rest are worked out once when you lift the pen. Lighter on "
     "laptops and on battery: the hardware profile turns it on there by itself (its Draft brushes setting); this "
     "turns it on everywhere. Brushes that follow the surface's direction (Inflate, the plane brushes) use its "
     "direction from the stroke's start, so the result can differ slightly from a full stroke.",
     "Mit Predictive Strokes: Beim Sculpten bewegt der Pinsel nur die Oberfläche und schattiert den "
     "verschobenen Teil anhand seiner Facetten; die weiche Schattierung, Vertiefungen und der Rest "
     "werden beim Absetzen des Stifts einmalig berechnet. Ressourcenschonender auf Laptops und im "
     "Akkubetrieb: Das Hardwareprofil aktiviert dies dort automatisch (dessen Einstellung Draft "
     "brushes); dies schaltet es überall ein. Pinsel, die der Oberflächenrichtung folgen (Inflate, "
     "die Ebenen-Pinsel), nutzen die Richtung vom Strichbeginn, sodass das Ergebnis minimal von einem "
     "vollständigen Strich abweichen kann."},
    {"Samples per pixel in the 3D view: more smooths edges, fewer is faster on huge meshes.",
     "Samples pro Pixel in der 3D-Ansicht: Mehr glättet Kanten, weniger ist auf riesigen Netzen schneller."},
    {"Draw the 3D view at a share of the window's resolution and scale it up: 75% draws about half the pixels, 50% a "
     "quarter. For slow or integrated GPUs and big screens; Save Render stays sharp (#80).",
     "3D-Ansicht mit einem Bruchteil der Fensterauflösung zeichnen und hochskalieren: 75% zeichnet "
     "etwa die Hälfte der Pixel, 50% ein Viertel. Für langsame oder integrierte GPUs und große "
     "Bildschirme; Save Render bleibt scharf (#80)."},
    {"What the last brush stroke cost, per dab (one step of the brush, all symmetry sides): finding and moving the "
     "vertices, updating their normals and the BVH (the picking structure), and sending the change to the GPU (per "
     "frame). Under 16 ms keeps up with a 60 Hz display.",
     "Rechenaufwand des letzten Pinselstrichs pro Tupfer (ein Pinselschritt, alle Symmetrieseiten): "
     "Auffinden und Verschieben der Vertices, Aktualisieren ihrer Normalen und des BVH (die "
     "Picking-Struktur) sowie Senden der Änderung an die GPU (pro Frame). Unter 16 ms hält mit einem "
     "60-Hz-Display Schritt."},
    {"What the scene holds: the meshes with their topology, the BVHs, the subdivision levels kept for stepping "
     "between them, the undo history (Edit keeps as much as free memory allows, dropping the oldest steps), painted textures with their "
     "layers and material channels (only painted 64x64 tiles of a channel use memory), and the GPU buffers of the "
     "visible Parts.",
     "Was die Szene enthält: Die Netze mit ihrer Topologie, die BVHs, die zum Wechseln vorgehaltenen "
     "Unterteilungsstufen, den Rückgängig-Verlauf (Bearbeiten behält so viel wie der freie Speicher "
     "erlaubt und verwirft die ältesten Schritte), bemalte Texturen mit ihren Ebenen und "
     "Materialkanälen (nur bemalte 64x64-Kacheln eines Kanals belegen Speicher) sowie die GPU-Puffer "
     "der sichtbaren Teile."},
    // --- PanelPerformanceProfile.cpp (tools/i18n/coverage.py) ---
    {"Measure this computer again (about 2 seconds): the GPU's triangle throughput and upload speed, brush speed and "
     "memory bandwidth, then pick the performance profile. Your overrides are kept.",
     "Diesen Computer erneut messen (ca. 2 Sekunden): Dreiecks-Durchsatz und Upload-Geschwindigkeit "
     "der GPU, Pinselgeschwindigkeit und Speicherbandbreite, dann das Leistungsprofil wählen. Deine "
     "manuellen Anpassungen bleiben erhalten."},
    {"Hold the view at the target frame rate (60 fps, or 120 on a 120 Hz display) by drawing big scenes' lighter "
     "motion proxy sooner or later while the view moves. Only what you see changes, never the model.",
     "Die Ansicht auf der Ziel-Bildrate halten (60 fps oder 120 auf einem 120-Hz-Display), indem bei "
     "Bewegung der Ansicht der leichtere Motion-Proxy großer Szenen früher oder später gezeichnet "
     "wird. Nur die Anzeige ändert sich, nie das Modell."},
    {"SculptForge measures this computer on first launch (and when the graphics card, its driver or the version "
     "changes) and picks settings to match: how many triangles the view draws per frame, when big scenes switch to "
     "their lighter motion proxy, GPU memory and upload budgets, texture and subdivision limits, threads. Nothing is "
     "sent anywhere.",
     "SculptForge misst diesen Computer beim ersten Start (sowie bei Änderungen an Grafikkarte, "
     "Treiber oder Version) und wählt passende Einstellungen: Wie viele Dreiecke die Ansicht pro "
     "Frame zeichnet, wann große Szenen auf ihren leichteren Motion-Proxy umschalten, GPU-Speicher- "
     "und Upload-Budgets, Textur- und Unterteilungslimits, Threads. Es wird nichts übertragen."},
    // --- PanelPhone.cpp (tools/i18n/coverage.py) ---
    {"Use your phone as SculptForge's camera: scan the QR code to send scans, photos and splat files, see the sculpt "
     "on your desk in AR, and drive a face with your own. No app to install; phone and computer on the same Wi-Fi.",
     "Nutze dein Smartphone als Kamera für SculptForge: Scanne den QR-Code, um Scans, Fotos und "
     "Splat-Dateien zu senden, betrachte das Sculpt in AR auf deinem Schreibtisch und steuere ein "
     "Gesicht mit deinem eigenen. Keine App-Installation nötig; Smartphone und Computer im selben "
     "WLAN."},
    {"Record the live face feed into a take (Captures/<time>-face/take.jsonl, one frame of ARKit weights per line) "
     "for playback and export. Again: stop.",
     "Den Live-Face-Feed als Take aufnehmen (Captures/<time>-face/take.jsonl, ein Frame mit "
     "ARKit-Gewichten pro Zeile) zur Wiedergabe und zum Exportieren. Erneut drücken: Stopp."},
    {"Point your phone's camera at it and tap the link: the capture page opens, paired with this window. A new code "
     "is made every time the window opens.",
     "Richte deine Smartphone-Kamera darauf und tippe auf den Link: Die Aufnahme-Seite öffnet sich, "
     "gekoppelt mit diesem Fenster. Bei jedem Öffnen des Fensters wird ein neuer Code erzeugt."},
    {"For a phone that can't scan: open the address in its browser and type these 6 digits. After 5 wrong tries the "
     "code changes.",
     "Für ein Smartphone, das nicht scannen kann: Adresse im Browser öffnen und diese 6 Ziffern "
     "eingeben. Nach 5 Fehlversuchen ändert sich der Code."},
    {"This computer has several network addresses. If the phone can't open the page, pick the one on the Wi-Fi the "
     "phone uses (often 192.168.x.x).",
     "Dieser Computer hat mehrere Netzwerkadressen. Wenn das Smartphone die Seite nicht öffnen kann, "
     "wähle die Adresse im vom Smartphone genutzten WLAN (oft 192.168.x.x)."},
    {"A photo sent from the phone starts Image to 3D straight away with the service chosen there (free Hugging Face "
     "by default). Off: it opens in Image to 3D and waits for Generate.",
     "Ein vom Smartphone gesendetes Foto startet Image to 3D sofort mit dem dort gewählten Dienst "
     "(standardmäßig kostenloses Hugging Face). Aus: Es öffnet sich in Image to 3D und wartet auf "
     "Generieren."},
    {"While the phone shows the model, sculpting re-exports it (at most every few seconds); the phone offers the new "
     "version.",
     "Während das Smartphone das Modell anzeigt, wird es beim Sculpten erneut exportiert (höchstens "
     "alle paar Sekunden); das Smartphone bietet die neue Version an."},
    {"Swap the left and right expressions (and the head's turn), if the character winks with the wrong eye.",
     "Linke und rechte Mimik (sowie die Kopfdrehung) tauschen, falls die Figur mit dem falschen Auge "
     "zwinkert."},
    // --- PanelProject.cpp (tools/i18n/coverage.py) ---
    {"Featured creator", "Vorgestellter Creator"},
    {"Hide this video.", "Dieses Video ausblenden."},
    {"Opens the video in your browser.", "Öffnet das Video im Browser."},
    {"Watch", "Ansehen"},
    {"by", "von"},
    {"Once a day at startup, download a small file from the SculptForge website that names the newest version, and "
     "show a banner when there is a newer one. The welcome window's Featured creator card comes with it (off with this switch). "
     "Nothing about you or your computer is sent.",
     "Einmal täglich beim Start eine kleine Datei von der SculptForge-Website herunterladen, die die "
     "neueste Version nennt, und ein Banner anzeigen, wenn eine neuere verfügbar ist. Die Karte "
     "Vorgestellter Creator im Willkommensfenster wird mitgeladen (mit diesem Schalter aus). Es "
     "werden keine Daten über dich oder deinen Computer gesendet."},
        {"Once a day it fetches a small file from sculptforge.app that names the newest version. Nothing about you or your device is sent. Also in Preferences > Updates.",
     "Ruft einmal täglich eine kleine Datei von sculptforge.app ab, die die neueste Version nennt. Es "
     "werden keine Daten über dich oder dein Gerät gesendet. Auch unter Voreinstellungen > Updates."},
{"Update channel", "Update-Kanal"},
    {"Stable", "Stabil"},
    {"Preview (early builds)",
     "Preview (Vorabversionen)"},
    {"Members get early builds here when there are any. Right now this channel gets the same releases as Stable.",
     "Mitglieder erhalten hier Vorabversionen, sofern verfügbar. Derzeit erhält dieser Kanal "
     "dieselben Releases wie Stabil."},
    // --- PanelRetopo.cpp (tools/i18n/coverage.py) ---
    {"Automatic quad retopology: rebuilds the Part as clean, all-quad topology whose edge loops follow the forms, close to Target Quads. Runs in the background (Cancel stops it); undoable. Then divide it and use Part > Project > Project Detail to bring the detail back.", "Automatische Quad-Retopologie: Baut das Teil als saubere, reine Quad-Topologie neu auf, deren "
     "Kanten-Loops den Formen folgen, nahe an Ziel-Quads. Läuft im Hintergrund (Abbrechen stoppt den "
     "Vorgang); rückgängig machbar. Anschließend unterteilen und Teil > Projizieren > Project Detail "
     "nutzen, um die Details wiederherzustellen."},
    {"The Quad Remesh Guides brush: drag on the model to draw a curve for Quad Remesh's edge loops to follow, around "
     "an eye, the mouth or a joint. A curve that ends where it started becomes a loop. Symmetry mirrors it; "
     "Alt+click a curve to delete it. Pick any brush to sculpt again.",
     "Der Quad Remesh Guides-Pinsel: Ziehe auf dem Modell, um eine Kurve zu zeichnen, der die "
     "Kanten-Loops von Quad Remesh folgen sollen - um ein Auge, den Mund oder ein Gelenk. Eine Kurve, "
     "die am Ausgangspunkt endet, wird zu einem Loop. Symmetrie spiegelt sie; Alt+Klick auf eine "
     "Kurve löscht sie. Wähle einen beliebigen Pinsel, um wieder zu sculpten."},
    {"Delete the last Quad Remesh guide curve drawn (with its mirror copies).",
     "Die zuletzt gezeichnete Quad Remesh-Führungskurve löschen (mitsamt ihren Spiegelkopien)."},
    {"Delete every Quad Remesh guide curve of this Part.", "Alle Quad Remesh-Führungskurven dieses Teils löschen."},
    {"Project the shape and vertex paint of every other visible Part onto this one: each vertex moves along its "
     "normal to the nearest surface within Dist. The mask holds vertices back. Typical use: Quad Remesh a copy, "
     "divide it a few times, show the original, Project Detail.",
     "Form und Vertex-Malen jedes anderen sichtbaren Teils auf dieses projizieren: Jeder Vertex "
     "bewegt sich entlang seiner Normalen zur nächsten Oberfläche innerhalb von Dist. Die Maske hält "
     "Vertices zurück. Typische Nutzung: Quad Remesh auf eine Kopie anwenden, einige Male "
     "unterteilen, das Original einblenden, Project Detail anwenden."},
    {"After a stroke that stretched the surface (edges pulled to more than 1.6 times their length), the active Part is remeshed at the Resolution above in the background. Sculpting never waits: a stroke made meanwhile remeshes again. Each remesh is one undo step. A Part with subdivision levels asks first (Freeze Levels and Proceed); a painted texture is carried over (Keep Texture); not on a Part with sculpt layers.",
     "Nach einem Strich, der die Oberfläche gedehnt hat (Kanten auf mehr als das 1,6-Fache ihrer Länge gestreckt), wird das aktive Teil im Hintergrund mit der obigen Auflösung geremesht. Sculpting muss nie warten: Ein währenddessen ausgeführter Strich remesht erneut. Jedes Remeshen ist ein Rückgängig-Schritt. Ein Teil mit Unterteilungsstufen fragt zuerst (Freeze Levels und fortfahren); eine bemalte Textur wird übernommen (Textur behalten); nicht auf einem Teil mit Sculpt-Ebenen."},
    {"Remeshing in the background. The result replaces the Part when it's done.",
     "Remeshen im Hintergrund. Das Ergebnis ersetzt das Teil nach Fertigstellung."},
    {"Stop Quad Remesh; the Part stays as it is.", "Quad Remesh anhalten; das Teil bleibt unverändert."},
    {"Quad Remesh 2 (default): a curvature-aligned layout solved as one integer grid over the whole model, so poles "
     "appear only where the form needs them and edge loops run unbroken; open guide curves become exact edge loops. "
     "Legacy: the method of SculptForge 0.9 (more poles, a split look).",
     "Quad Remesh 2 (Standard): Ein an der Krümmung ausgerichtetes Layout, gelöst als ganzzahliges "
     "Gitter über das gesamte Modell, sodass Pole nur dort entstehen, wo die Form sie erfordert, und "
     "Kanten-Loops ununterbrochen verlaufen; offene Führungskurven werden zu exakten Kanten-Loops. "
     "Legacy: Die Methode aus SculptForge 0.9 (mehr Pole, geteilte Optik)."},
    {"About how many quads Quad Remesh makes (Ctrl+click to type a number). 100% sets it to the Part's current polygon count; 50% and 200% halve and double the Target, click after click.",
     "Ungefähre Zahl der Quads, die Quad Remesh erzeugt (Ctrl+Klick zum Eintippen einer Zahl). 100% "
     "setzt sie auf die aktuelle Polygonzahl des Teils; 50% und 200% halbieren und verdoppeln das "
     "Ziel, Klick für Klick."},
    {"Halve the target: each click halves Target Quads (the first click starts from the Part's current polygon count).",
     "Ziel halbieren: Jeder Klick halbiert die Ziel-Quads (der erste Klick geht von der aktuellen "
     "Polygonzahl des Teils aus)."},
    {"Target the Part's current polygon count (to clean up topology without changing its density).",
     "Zielt auf die aktuelle Polygonanzahl des Teils ab (um die Topologie ohne Änderung der Dichte zu "
     "bereinigen)."},
    {"Double the target: each click doubles Target Quads (the first click starts from the Part's current polygon count).",
     "Ziel verdoppeln: Jeder Klick verdoppelt die Ziel-Quads (der erste Klick geht von der aktuellen "
     "Polygonzahl des Teils aus)."},
    {"0: quads all about the same size. Higher: smaller quads where the surface curves, bigger ones on flat areas "
     "(the count stays near the target).",
     "0: Alle Quads ungefähr gleich groß. Höher: Kleinere Quads bei gekrümmter Oberfläche, größere "
     "auf flachen Bereichen (die Gesamtzahl bleibt nahe am Zielwert)."},
    {"Edge loops follow the face group borders exactly and the result keeps the face groups. Paint groups where you "
     "want loops (around the eyes, the mouth) to guide the flow.",
     "Kanten-Loops folgen exakt den Grenzen der Flächengruppen und das Ergebnis behält die "
     "Flächengruppen bei. Male Gruppen dorthin, wo du Loops haben möchtest (um Augen, Mund), um den "
     "Fluss zu leiten."},
    {"Hard edges get an edge loop, so they stay sharp (Quad Remesh 2: faces meeting at more than about 60 degrees "
     "along a line at least a few quads long; legacy: more than 50 degrees).",
     "Harte Kanten erhalten einen Kanten-Loop, damit sie scharf bleiben (Quad Remesh 2: Flächen, die "
     "entlang einer mindestens einige Quads langen Linie in einem Winkel von mehr als etwa 60 Grad "
     "aufeinandertreffen; Legacy: mehr als 50 Grad)."},
    {"Paint where you want density: red areas get up to 4 times the quads, blue areas down to a quarter, white is "
     "unchanged.",
     "Male dort, wo du Dichte wünschst: Rote Bereiche erhalten bis zu 4-mal so viele Quads, blaue "
     "Bereiche bis zu einem Viertel, Weiß bleibt unverändert."},
    {"Keep the Part as it was, hidden, right below the new one (\"<name> Original\"), ready to Project Detail its "
     "detail back. Off: replace it (undo brings it back).",
     "Das Teil wie bisher ausgeblendet direkt unter dem neuen behalten (\"<name> Original\"), bereit, "
     "um mit Project Detail seine Details wiederherzustellen. Aus: Ersetzen (Rückgängig stellt es "
     "wieder her)."},
    {"How clean the new topology is: poles are vertices with other than four edges (fewer is cleaner), corners off "
     "square measure how far quad corners are from 90 degrees, and the distance is how far the new surface strays "
     "from the sculpt (as a percentage of its size; Project Detail brings fine detail back).",
     "Wie sauber die neue Topologie ist: Pole sind Vertices mit einer anderen Kantenanzahl als vier "
     "(weniger ist sauberer), Eckabweichungen messen den Abstand der Quad-Ecken von 90 Grad, und der "
     "Abstand gibt an, wie weit die neue Oberfläche vom Sculpt abweicht (als Prozentsatz seiner "
     "Größe; Project Detail bringt feine Details zurück)."},
    {"How far around each guide curve the edge flow follows it: 0 = only the edge loop on the curve, 100 = about six "
     "quads to each side. The loop on the curve is always made.",
     "Wie weit der Kantenfluss um jede Führungskurve herum ihr folgt: 0 = nur der Kanten-Loop auf der "
     "Kurve, 100 = etwa sechs Quads zu jeder Seite. Der Loop auf der Kurve wird immer erstellt."},
    {"How far each vertex looks for the source surface, along its normal, as a fraction of the Part's size. Raise it "
     "if parts don't pick up the detail; lower it where surfaces are close together.",
     "Wie weit jeder Vertex entlang seiner Normalen nach der Quelloberfläche sucht, als Bruchteil der "
     "Größe des Teils. Erhöhe den Wert, falls Bereiche die Details nicht übernehmen; verringere ihn "
     "bei dicht beieinander liegenden Oberflächen."},
    {"Smooth the projected result this many times (softens noise from the source).",
     "Das projizierte Ergebnis so oft glätten (mindert Rauschen der Quelle)."},
    {"Where the source is found on both sides of a vertex, settle halfway between instead of on the nearest.",
     "Wenn die Quelle auf beiden Seiten eines Vertex gefunden wird, auf halbem Weg dazwischen "
     "anordnen statt am nächsten Punkt."},
    {"Project the shape (into the active sculpt layer).", "Form projizieren (in die aktive Sculpt-Ebene)."},
    {"Vertex Paint", "Vertex-Malen"},
    {"Project the vertex paint (into the active paint layer) when a source has any.",
     "Vertex-Malen projizieren (in die aktive Malebene), sofern eine Quelle solches besitzt."},
    // --- PanelSculptable.cpp (tools/i18n/coverage.py) ---
    {"Turn the capture into a clean, sculptable Part with its colours, in one go: a watertight surface (floaters "
     "dropped, holes filled), quad topology at the chosen polygon budget with edge loops round the eyes and mouth "
     "when it is a face, and vertex paint or a texture. The splats stay (hidden). Runs in the background; Cancel "
     "stops it.",
     "Die Erfassung in einem Schritt in ein sauberes, sculptbares Teil mit seinen Farben umwandeln: "
     "Eine wasserdichte Oberfläche (schwebende Fragmente verworfen, Löcher gefüllt), Quad-Topologie "
     "im gewählten Polygon-Budget mit Kanten-Loops um Augen und Mund bei Gesichtern sowie "
     "Vertex-Malen oder eine Textur. Die Splats bleiben (ausgeblendet) erhalten. Läuft im "
     "Hintergrund; Abbrechen stoppt den Vorgang."},
    {"Quad Remesh the scan along the face guides you checked, then colour it: the sculptable Part appears next to the "
     "scan (which is hidden).",
     "Den Scan per Quad Remesh entlang der geprüften Gesichtsführungen neu aufbauen und einfärben: "
     "Das sculptbare Teil erscheint neben dem Scan (dieser wird ausgeblendet)."},
    {"Place the face landmarks yourself, one click each: the eye corners, the nose tip, the mouth corners and the "
     "chin (the panel says which is next). For faces the automatic search misses.",
     "Platziere die Gesichts-Landmarken selbst mit jeweils einem Klick: Augenwinkel, Nasenspitze, "
     "Mundwinkel und Kinn (das Panel gibt den nächsten Punkt an). Für Gesichter, die die automatische "
     "Suche verfehlt."},
    {"Only the splats inside the box count: drag the box's face handles in the viewport to cut away the ground, the "
     "background or a stand.",
     "Nur Splats innerhalb der Box zählen: Ziehe die Flächengriffe der Box im Viewport, um Boden, "
     "Hintergrund oder einen Sockel wegzuschneiden."},
    {"Working in the background; the new Part appears when it's done.",
     "Wird im Hintergrund verarbeitet; das neue Teil erscheint nach Fertigstellung."},
    {"Stop Make sculptable; nothing changes.", "Sculptbar machen stoppen; nichts wird verändert."},
    {"Leave the review without remeshing (the scan Part stays as it is).",
     "Die Überprüfung ohne Remeshen verlassen (das Scan-Teil bleibt unverändert)."},
    {"Look for the face again from the current view (turn the view to face it first).",
     "Aus der aktuellen Ansicht erneut nach dem Gesicht suchen (drehe die Ansicht vorher frontal darauf)."},
    {"How finely the surface follows the capture: voxels across the subject. Higher keeps thinner parts and more "
     "detail but takes longer (about 5 s at 384 for a million splats).",
     "Wie fein die Oberfläche der Erfassung folgt: Voxel über das gesamte Objekt. Höhere Werte "
     "erhalten dünnere Bereiche und mehr Details, dauern aber länger (ca. 5 s bei 384 für eine "
     "Million Splats)."},
    {"When the capture is a head, find the eyes, nose, mouth and chin as seen from the current view and give Quad "
     "Remesh edge loops round the eyes and mouth and along the nasolabial folds, mirrored across the face (animation "
     "topology). Turn the view to face it first.",
     "Wenn die Erfassung ein Kopf ist, Augen, Nase, Mund und Kinn aus der aktuellen Ansicht ermitteln "
     "und Quad Remesh Kanten-Loops um Augen und Mund sowie entlang der Nasolabialfalten zuweisen, "
     "über das Gesicht gespiegelt (Animations-Topologie). Drehe die Ansicht vorher frontal darauf."},
    {"Stop after the scan to check the face landmarks and the loops: drag a dot to move it, or place them by hand, "
     "then Finish.",
     "Nach dem Scan anhalten, um Gesichts-Landmarken und Loops zu prüfen: Ziehe einen Punkt zum "
     "Verschieben oder platziere sie manuell, danach Fertigstellen."},
    {"The capture's colours go into the vertices (vertex paint): more polygons, more colour detail.",
     "Die Farben der Erfassung werden in die Vertices übertragen (Vertex-Malen): Mehr Polygone, mehr "
     "Farbdetails."},
    {"Auto UV the result and bake the capture's colours into a 2K texture (sharp colour on a light mesh, for games "
     "and exports).",
     "Das Ergebnis automatisch UV-unwrappen und die Farben der Erfassung in eine 2K-Textur baken "
     "(scharfe Farben auf leichtem Netz, für Spiele und Exporte)."},
    {"Keep the dense voxel surface as a hidden \"<name> Scan\" Part, to Project Detail more detail from later.",
     "Die dichte Voxel-Oberfläche als ausgeblendetes \"<name> Scan\"-Teil behalten, um später mit "
     "Project Detail weitere Details zu übertragen."},
    {"Splats fainter than this are ignored (haze and floaters are usually faint).",
     "Splats, die schwächer als dieser Wert sind, werden ignoriert (Dunst und Fragmente sind meist "
     "schwach)."},
    {"Seal gaps up to this many voxels between splats.", "Lücken von bis zu so vielen Voxeln zwischen Splats schließen."},
    {"Fill big holes such as the open bottom of a subject standing on a table (space boxed in on five sides counts as "
     "inside). Turn off for open cavities like a cup.",
     "Große Löcher füllen, wie etwa die offene Unterseite eines auf einem Tisch stehenden Objekts "
     "(auf fünf Seiten umschlossener Raum gilt als innen). Bei offenen Hohlräumen wie einer Tasse "
     "deaktivieren."},
    {"Keep every solid piece instead of only the largest (floaters come back too).",
     "Jedes feste Teilstück behalten statt nur des größten (auch Fragmente kehren zurück)."},
    // --- PanelSelectionSets.cpp (tools/i18n/coverage.py) ---
    {"Set name", "Set-Name"},
    {"Name of the set Store makes; storing again with the same name replaces it.",
     "Name des von Speichern erstellten Sets; erneutes Speichern unter demselben Namen ersetzt es."},
    {"Store", "Speichern"},
    {"Store the checked channels of this Part as a named set (one undo step). Sets restore at any subdivision level "
     "and are saved in the project.",
     "Die markierten Kanäle dieses Teils als benanntes Set speichern (ein Rückgängig-Schritt). Sets "
     "lassen sich auf jeder Unterteilungsstufe wiederherstellen und werden im Projekt gespeichert."},
    {"From Visible", "Aus Sichtbaren"},
    {"Quick set: store the faces shown right now (Visible, Visible 2, ...).",
     "Schnelles Set: Die aktuell angezeigten Flächen speichern (Sichtbar, Sichtbar 2, ...)."},
    {"Restore mode", "Wiederherstellungsmodus"},
    {"How Restore meets the current mask and visibility: Replace them, or Union, Intersect or Subtract the set's. "
     "Combine uses the same mode (not Replace) to make a new set from two.",
     "Wie Wiederherstellen auf die aktuelle Maske und Sichtbarkeit trifft: Ersetzen oder Vereinigen, "
     "Schnittmenge bilden bzw. Subtrahieren des Sets. Kombinieren nutzt denselben Modus (außer "
     "Ersetzen), um aus zweien ein neues Set zu bilden."},
    {"No sets yet: Store saves one.", "Noch keine Sets: Speichern sichert eines."},
    {"Put the selected set's channels back (not its shape: Morph to Set does that), carried to the current "
     "subdivision level. One undo step.",
     "Die Kanäle des ausgewählten Sets wiederherstellen (nicht seine Form: das übernimmt Morph to "
     "Set), übertragen auf die aktuelle Unterteilungsstufe. Ein Rückgängig-Schritt."},
    {"Delete the selected set (undo brings it back).", "Ausgewähltes Set löschen (Rückgängig stellt es wieder her)."},
    {"Combine", "Kombinieren"},
    {"Make a new set from the selected one and this one by their mask and visibility, with the mode above (Union, "
     "Intersect or Subtract).",
     "Neues Set aus dem ausgewählten und diesem anhand von Maske und Sichtbarkeit im obigen Modus "
     "erstellen (Vereinigen, Schneiden oder Subtrahieren)."},
    {"Clear Morph Target", "Morph Target löschen"},
    {"Morph Target", "Morph Target"},
    {"Make this set's shape the Morph brush's target and pick the Morph brush: strokes pull the surface back toward "
     "the stored shape (Alt pushes away), at any subdivision level.",
     "Form dieses Sets zum Ziel des Morph-Pinsels machen und Morph-Pinsel wählen: Striche ziehen die "
     "Oberfläche auf jeder Unterteilungsstufe zur gespeicherten Form zurück (Alt drückt weg)."},
    {"Morph to Set", "Zu Set morphen"},
    {"Move the whole surface toward the set's shape by the amount below, within the mask. One undo step.",
     "Gesamte Oberfläche innerhalb der Maske um den untenstehenden Betrag zur Form des Sets bewegen. "
     "Ein Rückgängig-Schritt."},
    {"Amount %.2f", "Betrag %.2f"},
    {"Store with Shape checked to morph toward a set.", "Mit Form speichern aktivieren, um zu einem Set zu morphen."},
    // --- PanelSplatTrain.cpp (tools/i18n/coverage.py) ---
    {"Train a Gaussian splat from a video of an object (walk slowly all the way around it). The sharpest frame of "
     "each moment is used. The splat shows in the viewport after a few hundred steps and sharpens live.",
     "Gaussian Splat aus einem Video eines Objekts trainieren (langsam ganz darum herumgehen). Das "
     "schärfste Einzelbild jedes Moments wird verwendet. Das Splat erscheint nach einigen hundert "
     "Schritten im Ansichtsfenster und wird live schärfer."},
    {"Train a Gaussian splat from a folder: photos taken all around an object, a phone-link capture, or a COLMAP / "
     "nerfstudio dataset (which already has camera positions).",
     "Gaussian Splat aus einem Ordner trainieren: rund um ein Objekt aufgenommene Fotos, eine "
     "Phone-Link-Aufnahme oder ein COLMAP- / nerfstudio-Datensatz (der bereits Kamerapositionen "
     "enthält)."},
    {"Stop training now and keep what it has learned (the newest checkpoint) as the result.",
     "Training jetzt stoppen und das Gelernte (den neuesten Checkpoint) als Ergebnis behalten."},
    {"Stop training. Nothing is saved; the last preview stays in the viewport until you Clear the splats.",
     "Training stoppen. Nichts wird gespeichert; die letzte Vorschau bleibt im Ansichtsfenster, bis "
     "du die Splats löschst."},
    {"Use a Brush trainer you already have (brush_app): for example one you built yourself with cargo on Linux ARM, "
     "where there is no ready-made download.",
     "Bereits vorhandenen Brush-Trainer verwenden (brush_app): zum Beispiel einen selbst mit cargo "
     "auf Linux ARM gebauten, wo es keinen vorgefertigten Download gibt."},
    {"Use a COLMAP program you already have (it finds where each photo was taken).",
     "Bereits vorhandenes COLMAP-Programm verwenden (ermittelt, wo jedes Foto aufgenommen wurde)."},
    {"Download it once from its GitHub release; nothing else is sent.",
     "Einmalig von dessen GitHub-Release herunterladen; sonst wird nichts gesendet."},
    // --- PanelSupportCard.cpp (tools/i18n/coverage.py) ---
    {"I'm already a member", "Ich bin bereits Mitglied"},
    {"Signs in with GitHub, as member builds do (Preferences > Updates): no more membership cards, and the member "
     "builds are on.",
     "Meldet mit GitHub an, wie Mitglieder-Builds (Voreinstellungen > Updates): keine Mitgliedskarten "
     "mehr, und Mitglieder-Builds sind aktiv."},
    {"Member Requests: one a month, built first, credited to you",
     "Mitglieder-Wünsche: einer pro Monat, zuerst gebaut, dir zugeschrieben"},
    {"The monthly feature vote: pick what we build next",
     "Monatliche Feature-Abstimmung: Wähle, was wir als Nächstes bauen"},
    {"The members' channel on Discord",
     "Der Mitglieder-Kanal auf Discord"},
    {"Your name in the credits, in the app and on the website",
     "Dein Name im Abspann, in der App und auf der Website"},
    {"Members' requests are built first.",
     "Mitglieder-Wünsche werden zuerst gebaut."},
    {"$48 a year or $5 a month: the feature vote, Member Requests built first, and your name in the credits. Nothing in the desktop app is ever paywalled.",
     "$48 im Jahr oder $5 im Monat: die Feature-Abstimmung, Mitglieder-Wünsche zuerst gebaut und dein "
     "Name im Abspann. Nichts in der Desktop-App ist jemals hinter einer Bezahlschranke."},
    // --- PanelTexture.cpp (tools/i18n/coverage.py) ---
    {"Paint into the vertices (vertex paint): the colour resolution is the mesh's. Shown when the Part has a texture "
     "(Tool > Texture Image).",
     "In die Vertices malen (Vertex-Malen): Die Farbauflösung entspricht der des Netzes. Angezeigt, "
     "wenn das Teil eine Textur hat (Werkzeug > Texturbild)."},
    {"Paint into the Part's texture: the colour resolution comes from the texture, not the mesh. The Paint brush, Rgb "
     "sculpting, fills and Paint Layers all work on it.",
     "In die Textur des Teils malen: Farbauflösung stammt von der Textur, nicht vom Netz. "
     "Paint-Pinsel, Rgb-Sculpting, Füllungen und Malebenen funktionieren alle darauf."},
    {"Start texture painting: give the Part a texture (the size chosen in Tool > Texture Image, 2K by default) so paint "
     "goes into texels instead of vertices, and the detail comes from the texture, not the mesh. Without UVs, Auto "
     "UV unwraps the model first (in the background, with its progress in the status bar).",
     "Texturmalen starten: Dem Teil eine Textur zuweisen (in Werkzeug > Texturbild gewählte Größe, "
     "standardmäßig 2K), damit Farbe in Texel statt Vertices fließt und Details von der Textur statt "
     "vom Netz kommen. Ohne UVs wickelt Auto UV das Modell zuerst ab (im Hintergrund, mit Fortschritt "
     "in der Statusleiste)."},
    {"Show the painted texture on the model (multiplied over the material, like vertex paint).",
     "Gemalte Textur auf dem Modell anzeigen (über das Material multipliziert, wie Vertex-Malen)."},
    {"Unwrap the Part automatically: cut it into UV islands and pack them, so any sculpt can carry a texture. "
     "Replaces existing UVs (undoable). Runs in the background; big meshes can take a minute or more.",
     "Teil automatisch abwickeln: In UV-Inseln schneiden und packen, damit jedes Sculpt eine Textur "
     "tragen kann. Ersetzt bestehende UVs (rückgängig machbar). Läuft im Hintergrund; große Netze "
     "können eine Minute oder länger dauern."},
    {"Give the Part a texture of the chosen size to paint into (white). Needs UVs: Auto UV makes them. Replaces an "
     "existing texture (undoable).",
     "Dem Teil eine Textur der gewählten Größe zum Bemalen zuweisen (weiß). Benötigt UVs: Auto UV "
     "erstellt sie. Ersetzt vorhandene Textur (rückgängig machbar)."},
    {"Show the texture with the UV layout drawn over it, below these buttons.",
     "Textur mit darüber gezeichnetem UV-Layout unter diesen Schaltflächen anzeigen."},
    {"Bake the vertex paint (all paint layers) into the active texture layer. Makes a 2K texture if there is none.",
     "Bake das Vertex-Malen (alle Malebenen) in die aktive Texturebene. Erstellt eine 2K-Textur, "
     "falls keine vorhanden ist."},
    {"Copy the texture into the vertex paint of every vertex (detail finer than the mesh is lost).",
     "Textur in das Vertex-Malen jedes Vertex kopieren (feinere Details als das Netz gehen verloren)."},
    {"Save the texture (every visible layer composited) as a PNG image.",
     "Textur (alle sichtbaren Ebenen zusammengefügt) als PNG-Bild speichern."},
    {"Load an image as the Part's texture (replacing its layers; undoable).",
     "Bild als Textur des Teils laden (ersetzt dessen Ebenen; rückgängig machbar)."},
    {"Remove the Part's texture (undoable). Painting goes back to the vertices.",
     "Textur des Teils entfernen (rückgängig machbar). Malen wechselt zurück zu den Vertices."},
    {"Voxel Remesh and Quad Remesh keep a painted texture: the new mesh gets Auto UVs and the texture (every layer) "
     "is projected onto it from the old surface, in the same undo step. Off: the texture is dropped. Merging Parts "
     "keeps textures too. Shown under Remesh and Quad Remesh when the Part has a texture.",
     "Voxel Remesh und Quad Remesh behalten eine gemalte Textur: Das neue Netz erhält Auto-UVs und "
     "die Textur (jede Ebene) wird im selben Rückgängig-Schritt von der alten Oberfläche darauf "
     "projiziert. Aus: Die Textur wird verworfen. Zusammenführen von Teilen behält Texturen ebenfalls "
     "bei. Angezeigt unter Remesh und Quad Remesh, wenn das Teil eine Textur hat."},
    {"Keep the painted texture: the new mesh gets Auto UVs and the texture (every layer) is projected onto it from "
     "the old surface, in the same undo step (it adds the Auto UV time). Off: the texture is dropped. Scripts: "
     "keep_texture=false.",
     "Gemalte Textur behalten: Neues Netz erhält Auto-UVs und die Textur (jede Ebene) wird im selben "
     "Rückgängig-Schritt von der alten Oberfläche darauf projiziert (erhöht die Dauer um die "
     "Auto-UV-Zeit). Aus: Textur wird verworfen. Skripte: keep_texture=false."},
    {"Unwrapping the Part in the background; you can keep working.",
     "Teil wird im Hintergrund abgewickelt; du kannst weiterarbeiten."},
    {"Size of a new texture: 1K, 2K (the default), 4K or 8K texels square. Bigger holds finer paint and uses more "
     "memory (8K: 256 MB per layer).",
     "Größe einer neuen Textur: 1K, 2K (Standard), 4K oder 8K Texel im Quadrat. Größer fasst feinere "
     "Malerei und benötigt mehr Speicher (8K: 256 MB pro Ebene)."},
    {"The texture with the Part's UV layout over it (island borders on big meshes). Paint on the model; the texture "
     "fills in here.",
     "Textur mit UV-Layout des Teils darüber (Inselränder bei großen Netzen). Male auf dem Modell; "
     "die Textur füllt sich hier."},
    // --- PanelTimeline.cpp (tools/i18n/coverage.py) ---
    {"Show or hide the history strip along the top or bottom of the canvas (Preferences > Interface > Timeline "
     "position): every stroke and operation as a tick. Drag to see the model at any point, click to go there; "
     "sculpting from an earlier point keeps the old continuation as a branch. Right-click a stroke to change its "
     "strength.",
     "Verlaufsleiste oben oder unten auf der Leinwand ein- oder ausblenden (Voreinstellungen > "
     "Benutzeroberfläche > Timeline-Position): jeder Strich und Vorgang als Markierung. Ziehe, um das "
     "Modell an einem beliebigen Punkt zu sehen, klicke, um dorthin zu springen; Sculpting von einem "
     "früheren Punkt behält die alte Fortsetzung als Zweig. Rechtsklicke auf einen Strich, um dessen "
     "Stärke zu ändern."},
    {"Timeline position: the Sculpt Timeline strip runs along the top of the viewport, below the top shelf and away "
     "from the brushes on the bottom shelf (the default). Saved automatically.",
     "Timeline-Position: Die Sculpt-Timeline-Leiste verläuft oben im Ansichtsfenster, unter der "
     "oberen Leiste und getrennt von den Pinseln auf der unteren Leiste (Standard). Automatisch "
     "gespeichert."},
    {"Timeline position: the Sculpt Timeline strip runs along the bottom of the viewport, above the brush shelf. "
     "Saved automatically.",
     "Timeline-Position: Die Sculpt-Timeline-Leiste verläuft unten im Ansichtsfenster, über der "
     "Pinselleiste. Automatisch gespeichert."},
    {"Render the history of the active Part as a turntable timelapse video (1080p or 4K MP4, no captions).",
     "Verlauf des aktiven Teils als Turntable-Zeitraffervideo rendern (1080p oder 4K MP4, keine "
     "Untertitel)."},
    {"Measure how responsive sculpting is on this computer: the standard scene (a 15 or 33 million triangle head; "
     "Clay small, medium and large, Move, Smooth and a 240 px brush) through the same code a pen uses, with a live "
     "display of frame times and how far the stroke trails the pointer. Writes a video and a JSON result you can "
     "share. Replaces the scene.",
     "Messen, wie reaktionsschnell das Sculpting auf diesem Computer ist: Standardszene (ein Kopf mit "
     "15 oder 33 Millionen Dreiecken; Clay klein, mittel und groß, Move, Smooth und ein "
     "240-px-Pinsel) durch denselben Code, den ein Stift verwendet, mit Live-Anzeige der Framezeiten "
     "und wie weit der Strich dem Zeiger hinterherhinkt. Schreibt ein Video und ein JSON-Ergebnis zum "
     "Teilen. Ersetzt die Szene."},
    {"Open the history strip.", "Verlaufsleiste öffnen."},
    {"Also save the history beside the project as <name>.sfhist (strokes, masks, vertex paint, visibility; a topology "
     "change cuts it). Opening the project brings it back.",
     "Verlauf zusätzlich neben dem Projekt als <name>.sfhist speichern (Striche, Masken, "
     "Vertex-Malen, Sichtbarkeit; eine Topologieänderung trennt ihn ab). Öffnen des Projekts stellt "
     "ihn wieder her."},
    {"Render this history as a turntable timelapse video.",
     "Diesen Verlauf als Turntable-Zeitraffervideo rendern."},
    {"Fold the timeline into a tab.", "Timeline zu einem Reiter zusammenklappen."},
    {"How strongly this stroke shows: 1 = as sculpted, 0 = gone, 2 = twice as strong. Later strokes are not redone: "
     "where they overlap this one they keep their own displacement on top.",
     "Wie stark dieser Strich sichtbar ist: 1 = wie modelliert, 0 = verschwunden, 2 = doppelt so "
     "stark. Spätere Striche werden nicht wiederholt: Wo sie diesen überlappen, behalten sie ihre "
     "eigene Verschiebung darüber."},
    // --- PanelUpdate.cpp (tools/i18n/coverage.py) ---
    {"SculptForge %s (%.0f MB) is downloaded from github.com/islandmed/SculptForge releases and checked.",
     "SculptForge %s (%.0f MB) ist von den github.com/islandmed/SculptForge-Releases heruntergeladen "
     "und geprüft."},
    {"Restart now replaces %s after its code signature is checked too.",
     "Jetzt neu starten ersetzt %s, nachdem auch dessen Codesignatur geprüft wurde."},
    {"Download the new version from SculptForge's GitHub releases over a checked connection. SculptForge checks the download arrived intact (its checksum must match the release's checksum list) and that the app inside passes macOS's code signature check and comes from the same developer as this one. You confirm before anything is replaced; the current version is kept until the new one has started.",
     "Neue Version über eine geprüfte Verbindung von den GitHub-Releases von SculptForge "
     "herunterladen. SculptForge prüft, ob der Download unbeschädigt ankam (Prüfsumme muss mit der "
     "Prüfsummenliste des Releases übereinstimmen) und ob die enthaltene App die "
     "macOS-Codesignaturprüfung besteht und vom selben Entwickler stammt. Du bestätigst, bevor etwas "
     "ersetzt wird; die aktuelle Version wird beibehalten, bis die neue gestartet ist."},
    {"Download the new version from SculptForge's GitHub releases over a checked connection. SculptForge checks the download arrived intact (its checksum must match the release's checksum list) and that the app inside passes macOS's code signature check. You confirm before anything is replaced; the current version is kept until the new one has started.",
     "Neue Version über eine geprüfte Verbindung von den GitHub-Releases von SculptForge "
     "herunterladen. SculptForge prüft, ob der Download unbeschädigt ankam (Prüfsumme muss mit der "
     "Prüfsummenliste des Releases übereinstimmen) und ob die enthaltene App die "
     "macOS-Codesignaturprüfung besteht. Du bestätigst, bevor etwas ersetzt wird; die aktuelle "
     "Version wird beibehalten, bis die neue gestartet ist."},
    {"Download the new version from SculptForge's GitHub releases, check the download arrived intact, and install it. The current version is kept until the new one has started.",
     "Neue Version von den GitHub-Releases von SculptForge herunterladen, prüfen, ob der Download "
     "unbeschädigt ankam, und installieren. Die aktuelle Version wird beibehalten, bis die neue "
     "gestartet ist."},
    {"Downloading the update...", "Update wird heruntergeladen..."},
    {"It installs when you quit.", "Wird beim Beenden installiert."},
    {"Restart now", "Jetzt neu starten"},
    {"Install it when you quit SculptForge; the next start is the new version.",
     "Beim Beenden von SculptForge installieren; der nächste Start ist die neue Version."},
    {"Update banner", "Update-Banner"},
    {"Starting SculptForge %s...", "SculptForge %s wird gestartet..."},
    {"The update didn't work: %s.", "Das Update hat nicht funktioniert: %s."},
    {"Nothing was changed. Download it from the website instead, or try again.",
     "Nichts wurde geändert. Lade es stattdessen von der Website herunter oder versuche es erneut."},
    {"Update with your package manager (%s)", "Mit deinem Paketmanager aktualisieren (%s)"},
    {"Copy", "Kopieren"},
    {"Download the new package from the website and open it.",
     "Neues Paket von der Website herunterladen und öffnen."},
    {"Try again", "Erneut versuchen"},
    {"Switched off by the Space's owner, use Image to 3D", "Vom Besitzer des Space deaktiviert, verwende Image to 3D"},
    {"Update", "Aktualisieren"},
    {"Asking GitHub...", "GitHub wird abgefragt..."},
    {"On GitHub, enter this code:", "Gib auf GitHub diesen Code ein:"},
    {"Open github.com/login/device", "github.com/login/device öffnen"},
    {"Open the invitations page", "Einladungsseite öffnen"},
    {"Waiting for GitHub...", "Warten auf GitHub..."},
    {"Member builds", "Mitglieder-Builds"},
    {"Member and Studio members get each release early. Sign in with the GitHub account that has the invitation to "
     "the member repository: SculptForge then also offers the member builds, checked with the same signature as "
     "every release. The sign-in can only read that repository's releases; it is kept in your system's keychain and "
     "Sign out removes it.",
     "Member- und Studio-Mitglieder erhalten jedes Release früher. Melde dich mit dem GitHub-Konto "
     "an, das die Einladung zum Mitglieder-Repository hat: SculptForge bietet dann auch die "
     "Mitglieder-Builds an, geprüft mit derselben Signatur wie jedes Release. Die Anmeldung kann nur "
     "die Releases dieses Repositorys lesen; sie wird im Schlüsselbund deines Systems gespeichert und "
     "durch Abmelden entfernt."},
    {"Signed in with GitHub: member builds on.", "Mit GitHub angemeldet: Mitglieder-Builds aktiv."},
    {"Signed in as %s: member builds on.", "Angemeldet als %s: Mitglieder-Builds aktiv."},
    {"Sign out", "Abmelden"},
    {"Sign in with GitHub", "Mit GitHub anmelden"},
    // --- PanelUvEditor.cpp (tools/i18n/coverage.py) ---
    {"UV Editor", "UV-Editor"},
    {"Open the UV Editor: the Part's UV layout in 2D over the UDIM tiles. Select vertices, edges, faces or islands "
     "(here or on the model), move, rotate and scale them, mark seams, unwrap, pack, set texel density and lay "
     "islands into trim sheet strips. Stretch and texel density show live on the model while you edit.",
     "UV-Editor öffnen: UV-Layout des Teils in 2D über den UDIM-Kacheln. Vertices, Kanten, Flächen "
     "oder Inseln wählen (hier oder auf dem Modell), bewegen, rotieren und skalieren, Nähte "
     "markieren, abwickeln, packen, Texeldichte festlegen und Inseln in Trim-Sheet-Streifen "
     "platzieren. Verzerrung und Texeldichte werden während des Bearbeitens live auf dem Modell "
     "angezeigt."},
    {"Select UV vertices, edges, faces or whole islands (1-4 while the pointer is over the UV view). The selection "
     "converts when you switch.",
     "UV-Vertices, Kanten, Flächen oder ganze Inseln wählen (1-4, während sich der Zeiger über der "
     "UV-Ansicht befindet). Auswahl konvertiert beim Umschalten."},
    {"Unwrap", "Abwickeln"},
    {"Unwrap with the chosen method: the selected faces (fitted where they were), or the whole Part (packed). Least "
     "Stretch keeps angles and lengths along the marked seams; Conformal keeps angles; By Face Groups cuts along the "
     "face group borders too; Planar projects each piece; Unfold flattens the current islands again in place, "
     "keeping pins; Auto Seams finds its own. Closed pieces get cut automatically. Runs in the background (Cancel "
     "under the view stops it).",
     "Mit gewählter Methode abwickeln: ausgewählte Flächen (dort eingepasst, wo sie waren) oder "
     "gesamtes Teil (gepackt). Geringste Verzerrung behält Winkel und Längen entlang markierter Nähte "
     "bei; Konform behält Winkel bei; Nach Flächengruppen schneidet auch entlang "
     "Flächengruppen-Rändern; Planar projiziert jedes Stück; Entfalten glättet aktuelle Inseln wieder "
     "an Ort und Stelle unter Beibehaltung von Pins; Automatische Nähte findet eigene. Geschlossene "
     "Stücke werden automatisch zerschnitten. Läuft im Hintergrund (Abbrechen unter der Ansicht "
     "stoppt es)."},
    {"Pack", "Packen"},
    {"Pack the selected islands (or all) as large as they fit into the 0-1 tile, or across the Columns x Rows grid of "
     "UDIM tiles: turned to their smallest box, scaled to one texel density, with the margin between them. "
     "Runs in the background (Cancel under the view stops it).",
     "Ausgewählte Inseln (oder alle) so groß wie möglich in die 0-1-Kachel oder über das "
     "Spalten-x-Zeilen-Raster von UDIM-Kacheln packen: auf kleinsten Begrenzungsrahmen gedreht, auf "
     "einheitliche Texeldichte skaliert, mit Abstand dazwischen. Läuft im Hintergrund (Abbrechen "
     "unter der Ansicht stoppt es)."},
    {"Packing...", "Packen..."},
    {"Packing: %d%%", "Packen: %d%%"},
    {"Unwrapping...", "Abwickeln..."},
    {"Unwrapping: %d%%", "Abwickeln: %d%%"},
    {"Stop the Unwrap or Pack that is running; the UVs stay as they are.", "Laufendes Abwickeln oder Packen stoppen; UVs bleiben unverändert."},
    {"Mark Seam", "Naht markieren"},
    {"Mark the selected edges (or the border of the selected faces) as seams: Unwrap cuts there.",
     "Ausgewählte Kanten (oder Rand der ausgewählten Flächen) als Nähte markieren: Abwickeln "
     "schneidet dort."},
    {"Clear Seam", "Naht aufheben"},
    {"Clear the seams on the selected edges (or the border of the selected faces).",
     "Nähte auf ausgewählten Kanten (oder Rand der ausgewählten Flächen) aufheben."},
    {"Mark every face group border as a seam.", "Jeden Flächengruppen-Rand als Naht markieren."},
    {"Island Borders", "Inselränder"},
    {"Mark every current UV island border as a seam (keeps an imported layout's cuts for Unwrap).",
     "Jeden aktuellen UV-Inselrand als Naht markieren (behält Schnitte eines importierten Layouts "
     "fürs Abwickeln bei)."},
    {"Sharp Edges", "Scharfe Kanten"},
    {"Mark every edge sharper than the angle as a seam (hard-surface models).",
     "Jede Kante, die schärfer als der Winkel ist, als Naht markieren (Hard-Surface-Modelle)."},
    {"Clear All", "Alle löschen"},
    {"Clear every marked seam.", "Alle markierten Nähte aufheben."},
    {"Seam Tool", "Naht-Werkzeug"},
    {"Draw seams on the model: drag along the edges you want cut (each stretch follows the shortest edge path); "
     "Alt+drag clears them. Seams show in red on the model while the UV Editor is open.",
     "Nähte auf dem Modell zeichnen: Entlang der zu schneidenden Kanten ziehen (jeder Abschnitt folgt "
     "dem kürzesten Kantenpfad); Alt+Ziehen hebt sie auf. Nähte werden rot auf dem Modell angezeigt, "
     "während der UV-Editor geöffnet ist."},
    {"Select in 3D", "In 3D wählen"},
    {"Select on the model: click or drag over it to select faces, islands, vertices or edges (the UV Editor's mode); "
     "Alt removes. The selection shows in both views.",
     "Auf dem Modell auswählen: Klicken oder darüberziehen, um Flächen, Inseln, Vertices oder Kanten "
     "auszuwählen (Modus des UV-Editors); Alt entfernt. Auswahl wird in beiden Ansichten angezeigt."},
    {"Pin", "Anheften"},
    {"Pin the selected UVs: Unfold and Unwrap keep them where they are (P over the UV view).",
     "Ausgewählte UVs anheften: Entfalten und Abwickeln belassen sie dort, wo sie sind (P über der "
     "UV-Ansicht)."},
    {"Unpin", "Lösen"},
    {"Unpin the selected UVs (Alt+P over the UV view).", "Ausgewählte UVs lösen (Alt+P über der UV-Ansicht)."},
    {"Weld", "Verschweißen"},
    {"Weld the selected vertices: where they meet across a seam they become one UV each (the seam goes). W over the "
     "UV view.",
     "Ausgewählte Vertices verschweißen: Wo sie sich über eine Naht hinweg treffen, werden sie "
     "jeweils zu einer UV (die Naht verschwindet). W über der UV-Ansicht."},
    {"Split", "Trennen"},
    {"Split the selection off: the selected edges, or the border of the selected faces, become seams so the faces "
     "move on their own (Y over the UV view).",
     "Auswahl abtrennen: Ausgewählte Kanten oder Rand der ausgewählten Flächen werden zu Nähten, "
     "sodass sich Flächen eigenständig bewegen (Y über der UV-Ansicht)."},
    {"Straighten", "Begradigen"},
    {"Line the selected vertices up on one horizontal or vertical line (an edge loop, a border).",
     "Ausgewählte Vertices auf einer horizontalen oder vertikalen Linie ausrichten (ein Kanten-Loop, "
     "ein Rand)."},
    {"Flip U", "U spiegeln"},
    {"Mirror the selected islands (or all) left to right.",
     "Ausgewählte Inseln (oder alle) von links nach rechts spiegeln."},
    {"Flip V", "V spiegeln"},
    {"Mirror the selected islands (or all) top to bottom.",
     "Ausgewählte Inseln (oder alle) von oben nach unten spiegeln."},
    {"Rotate 90", "90 drehen"},
    {"Turn the selection (or everything) a quarter turn counter-clockwise.",
     "Auswahl (oder alles) um eine Vierteldrehung gegen den Uhrzeigersinn drehen."},
    {"Set", "Zuweisen"},
    {"Scale the selected islands (or all) to the target texel density.",
     "Ausgewählte Inseln (oder alle) auf die Ziel-Texeldichte skalieren."},
    {"Match", "Angleichen"},
    {"Give the selected islands (or all) one texel density: their mean, so their sizes match on the surface.",
     "Ausgewählten Inseln (oder allen) einheitliche Texeldichte zuweisen: ihren Mittelwert, damit "
     "ihre Größen auf der Oberfläche übereinstimmen."},
    {"Pick", "Aufnehmen"},
    {"Take the target texel density from the selected islands (or the whole Part).",
     "Ziel-Texeldichte von ausgewählten Inseln (oder dem gesamten Teil) übernehmen."},
    {"Pack at Density", "Mit Dichte packen"},
    {"Pack at exactly the target texel density, using as many UDIM tiles as it takes (1001, 1002, ..., Columns wide, "
     "then the next row up): every island keeps the same texels per unit across the tiles.",
     "Exakt mit Ziel-Texeldichte packen unter Verwendung so vieler UDIM-Kacheln wie nötig (1001, "
     "1002, ..., Spalten breit, dann nächste Zeile nach oben): Jede Insel behält kachelübergreifend "
     "gleiche Texel pro Einheit."},
    {"Assign to Strip", "Streifen zuweisen"},
    {"Lay the selected islands into the chosen trim sheet strip: turned lengthwise, scaled to the strip's height and "
     "lined up along u. The texture stays put, so the islands pick up the strip's look.",
     "Ausgewählte Inseln im gewählten Trim-Sheet-Streifen platzieren: längs gedreht, auf Streifenhöhe "
     "skaliert und entlang u ausgerichtet. Textur bleibt unverändert, sodass Inseln das Aussehen des "
     "Streifens annehmen."},
    {"Fit the selection (or the whole layout) in the UV view (F over it).",
     "Auswahl (oder gesamtes Layout) in die UV-Ansicht einpassen (F darüber)."},
    {"What the faces show, here and on the model: Islands (a colour each), Stretch (green: true to the surface; "
     "yellow to red: stretched or squashed; magenta: folded over), Density (texel density; blue: fewer texels than "
     "the mean, red: more) or Plain.",
     "Was Flächen hier und auf dem Modell zeigen: Inseln (jeweils eine Farbe), Verzerrung (Grün: "
     "oberflächengetreu; Gelb bis Rot: gedehnt oder gestaucht; Magenta: umgeklappt), Dichte "
     "(Texeldichte; Blau: weniger Texel als Mittelwert, Rot: mehr) oder Einfach."},
    {"Behind the layout: nothing, a checker, or the painted texture (tile 1001).",
     "Hinter dem Layout: Nichts, Schachbrett oder gemalte Textur (Kachel 1001)."},
    {"Colours on the model", "Farben auf dem Modell"},
    {"Show the same colours on the model (islands, stretch, density and the selection), live while you edit.",
     "Dieselben Farben live beim Bearbeiten auf dem Modell anzeigen (Inseln, Verzerrung, Dichte und "
     "Auswahl)."},
    {"Checker", "Schachbrett"},
    {"Checker on the model", "Schachbrett auf dem Modell"},
    {"A checker on the model's UVs (tinted per UDIM tile): squares that stay square mean no stretch.",
     "Schachbrett auf den UVs des Modells (pro UDIM-Kachel getönt): Quadrate, die quadratisch "
     "bleiben, bedeuten keine Verzerrung."},
    {"Click to select (Shift adds, Ctrl removes), drag a box; drag the box handles to move, scale (corners) or rotate "
     "(the knob). Keys over the view: 1-4 modes, A all, Alt+A none, Ctrl+I invert, G / R / S move, rotate, scale (X "
     "/ Y lock an axis, Ctrl snaps), F frame, P / Alt+P pin, W weld, Y split. Wheel zooms, right or middle drag pans.",
     "Klicken zum Auswählen (Shift fügt hinzu, Ctrl entfernt), Rahmen ziehen; an Rahmengriffen ziehen "
     "zum Bewegen, Skalieren (Ecken) oder Drehen (Anfasser). Tasten über der Ansicht: 1-4 Modi, A "
     "alle, Alt+A keine, Ctrl+I invertieren, G / R / S bewegen, rotieren, skalieren (X / Y sperrt "
     "Achse, Ctrl rastet ein), F einpassen, P / Alt+P anheften, W verschweißen, Y trennen. Mausrad "
     "zoomt, Ziehen mit rechter oder mittlerer Maustaste verschiebt."},
    {"Least Stretch: angles and lengths, along the marked seams (the default). Conformal (LSCM): angles only. By Face "
     "Groups: also cuts along the face group borders. Planar: each piece projected flat. Unfold Islands: the current "
     "islands flattened again where they are, keeping pins. Auto Seams: finds its own seams.",
     "Geringste Verzerrung: Winkel und Längen entlang markierter Nähte (Standard). Konform (LSCM): "
     "nur Winkel. Nach Flächengruppen: schneidet auch entlang Flächengruppen-Rändern. Planar: jedes "
     "Stück flach projiziert. Inseln entfalten: aktuelle Inseln wieder an Ort und Stelle geglättet "
     "unter Beibehaltung von Pins. Automatische Nähte: findet eigene Nähte."},
    {"Refine %.0f", "Verfeinern %.0f"},
    {"Refine", "Verfeinern"},
    {"Least-stretch steps after the conformal start: more keeps lengths better (0 = conformal).",
     "Schritte für geringste Verzerrung nach konformem Start: Mehr erhält Längen besser (0 = konform)."},
    {"%.0f deg", "%.0f deg"},
    {"Sharp angle", "Scharfer Winkel"},
    {"Sharp Edges marks the edges whose faces meet at more than this angle.",
     "Scharfe Kanten markiert Kanten, deren Flächen in einem größeren Winkel als diesem "
     "aufeinandertreffen."},
    {"Margin %.0f px", "Abstand %.0f px"},
    {"Margin", "Abstand"},
    {"Texels kept free between islands (half of it at the tile borders), at the texture's size.",
     "Zwischen Inseln freigehaltene Texel (Hälfte davon an Kachelrändern), bei Größe der Textur."},
    {"Columns %.0f", "Spalten %.0f"},
    {"Columns", "Spalten"},
    {"UDIM tiles across (along u, 1001 onwards; ten make a full UDIM row). Packing fills Columns x Rows tiles and "
     "never goes wider, also when it packs at a fixed texel density.",
     "UDIM-Kacheln horizontal (entlang u, ab 1001; zehn ergeben eine volle UDIM-Zeile). Packen füllt "
     "Spalten x Zeilen Kacheln und wird nie breiter, auch wenn mit fester Texeldichte gepackt wird."},
    {"UDIM rows up (along v: 1011 sits above 1001). 10 Columns x 2 Rows fills 1001-1020; more tiles, more texels per "
     "island.",
     "UDIM-Zeilen vertikal (entlang v: 1011 liegt über 1001). 10 Spalten x 2 Zeilen füllt 1001-1020; "
     "mehr Kacheln, mehr Texel pro Insel."},
    {"Turn islands to their smallest box and allow quarter turns, so more fit.",
     "Inseln auf kleinsten Begrenzungsrahmen drehen und Vierteldrehungen erlauben, damit mehr "
     "hineinpassen."},
    {"Equal density", "Gleiche Dichte"},
    {"Scale the islands to one texel density before packing (off: they keep their sizes relative to each other).",
     "Inseln vor dem Packen auf einheitliche Texeldichte skalieren (aus: behalten Größen relativ "
     "zueinander)."},
    {"The texture size densities and margins are measured at (the Part's texture's when it has one).",
     "Texturgröße, bei der Dichten und Abstände gemessen werden (die der Textur des Teils, falls "
     "vorhanden)."},
    {"Target density", "Zieldichte"},
    {"Texels per unit of surface length that Set and Pack at Density give the islands.",
     "Texel pro Einheit der Oberflächenlänge, die Zuweisen und Mit Dichte packen den Inseln zuweisen."},
    {"Strips", "Streifen"},
    {"The sheet's horizontal strips: a count (4 equal strips), heights from the top (0.5,0.25,0.25), or v ranges "
     "(0-0.5;0.5-1). They show over tile 1001.",
     "Horizontale Streifen des Sheets: Anzahl (4 gleiche Streifen), Höhen von oben (0.5,0.25,0.25) "
     "oder v-Bereiche (0-0.5;0.5-1). Werden über Kachel 1001 angezeigt."},
    {"Fit width", "Breite einpassen"},
    {"Squeeze or stretch the row to fill u 0-1 exactly; off keeps the islands' proportions (trims repeat in u).",
     "Zeile stauchen oder strecken, um u 0-1 exakt auszufüllen; aus behält Proportionen der Inseln "
     "bei (Trims wiederholen sich in u)."},
    {"Checker %.0f per tile", "Schachbrett %.0f pro Kachel"},
    {"Paint stays on the model", "Farbe bleibt auf dem Modell"},
    {"When the Part has a painted texture, every UV edit moves the paint with it (re-projected onto the new layout in "
     "the same undo step), so the model looks the same. Off: the texture stays put and the model shows the UVs' new "
     "place on it (what trim sheets want).",
     "Hat das Teil eine gemalte Textur, verschiebt jede UV-Bearbeitung die Bemalung mit (im selben "
     "Rückgängig-Schritt auf das neue Layout reprojiziert), sodass das Modell gleich aussieht. Aus: "
     "Textur bleibt unverändert und Modell zeigt neue Position der UVs darauf (was für Trim-Sheets "
     "gewünscht ist)."},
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
    // --- PanelVertexPaint.cpp (tools/i18n/coverage.py) ---
    {"The view's flat background colour. Choosing one switches the background to Flat Colour. It is saved "
     "automatically for the next session; projects keep their own.",
     "Flache Hintergrundfarbe der Ansicht. Auswahl schaltet Hintergrund auf Einfarbig um. Automatisch "
     "für nächste Sitzung gespeichert; Projekte behalten eigene."},
    {"The paint layer the Paint brush and fills write into. Add and arrange layers in Tool > Paint Layers.",
     "Malebene, in die der Paint-Pinsel und Füllungen schreiben. Ebenen in Werkzeug > Malebenen "
     "hinzufügen und anordnen."},
    {"Remove all vertex paint from the Part, paint layers included (undoable).",
     "Alles Vertex-Malen vom Teil entfernen, einschließlich Malebenen (rückgängig machbar)."},
    {"On a Part with no vertex paint, the colour above tints its Lit Sphere material, so you can try a skin, stone or "
     "metal tone without painting. Grey and black leave the material as it is. Vertex paint, once there, shows "
     "instead.",
     "Bei Teil ohne Vertex-Malen tönt die obige Farbe sein Lit-Sphere-Material, um Haut-, Stein- oder "
     "Metalltöne ohne Malen auszuprobieren. Grau und Schwarz lassen Material unverändert. Sobald "
     "vorhanden, wird stattdessen Vertex-Malen angezeigt."},
    {"Use a Lit Sphere image of your own: a lit sphere filling a square PNG, JPG or EXR. It joins the list and is "
     "kept in Documents/SculptForge/Lit Spheres; images you put in that folder show up when a material list opens. "
     "Right-click one of your Lit Spheres to remove it.",
     "Eigenes Lit-Sphere-Bild verwenden: beleuchtete Kugel, die quadratisches PNG, JPG oder EXR "
     "ausfüllt. Wird der Liste hinzugefügt und in Documents/SculptForge/Lit Spheres aufbewahrt; "
     "Bilder in diesem Ordner erscheinen beim Öffnen einer Materialliste. Rechtsklicke auf eine "
     "deiner Lit Spheres, um sie zu entfernen."},
    {"Viewport Shading", "Ansichts-Shading"},
    {"Environment", "Umgebung"},
    {"The light around the model: Studio (generated), Photo Studio, Small Studio and Outdoor Sky. HDR files (.hdr, .exr) in the folders of SCULPTFORGE_HDRI_PATH are listed after them, then the files you added with Add HDRI... at the end of the list.",
     "Licht um das Modell: Studio (generiert), Photo Studio, Small Studio und Outdoor Sky. "
     "HDR-Dateien (.hdr, .exr) in den Ordnern von SCULPTFORGE_HDRI_PATH werden danach aufgeführt, "
     "dann Dateien, die du mit HDRI hinzufügen... hinzugefügt hast, am Ende der Liste."},
    {"Environment fixed to",
     "Umgebung fixiert an"},
    {"Fixed in the world",
     "In der Welt fixiert"},
    {"Follows the view",
     "Folgt der Ansicht"},
    {"Fixed in the world: the environment's highlights and background stay where they are while you orbit, so they move on screen. Follows the view: they stay still on screen while the model turns, as the Lit Sphere view does. The lights you add always follow the view. The Rotation slider works either way. Saved with the project.",
     "In der Welt fixiert: Glanzlichter und Hintergrund der Umgebung bleiben beim Kreisen an Ort und "
     "Stelle, bewegen sich also auf dem Bildschirm. Folgt der Ansicht: Bleiben auf dem Bildschirm "
     "fixiert, während sich Modell dreht, wie in Lit-Sphere-Ansicht. Hinzugefügte Lichter folgen "
     "immer der Ansicht. Drehung-Schieberegler funktioniert in beiden Fällen. Mit Projekt gespeichert."},
    {"This HDRI can't be used",
     "Dieses HDRI kann nicht verwendet werden"},
    {"can't be used",
     "kann nicht verwendet werden"},
    {"Couldn't add this file",
     "Diese Datei konnte nicht hinzugefügt werden"},
    {"Add HDRI...",
     "HDRI hinzufügen..."},
    {"Remove from list",
     "Aus Liste entfernen"},
    {"missing",
     "fehlt"},
    {"This HDRI's file is missing. Put it back where it was, or remove it from the list.",
     "Datei dieses HDRIs fehlt. Lege sie dorthin zurück, wo sie war, oder entferne sie aus der Liste."},
    {"Takes the HDRI you added out of the Environment list. The file itself is not touched.",
     "Entfernt hinzugefügtes HDRI aus Umgebungsliste. Datei selbst wird nicht verändert."},
    {"Brightness of the light in stops: +1 doubles it.", "Helligkeit des Lichts in Blendenstufen: +1 verdoppelt sie."},
    {"Exposure %+.1f EV", "Belichtung %+.1f EV"},
    {"Turns the environment about the up axis, moving the highlights.",
     "Dreht Umgebung um die Hochachse und verschiebt Glanzlichter."},
    {"Tone map", "Tone-Mapping"},
    {"How bright light maps to the screen: ACES (filmic contrast), AgX (softer, keeps bright colours from going "
     "flat), Reinhard (gentle) or None.",
     "Wie helles Licht auf den Bildschirm abgebildet wird: ACES (filmischer Kontrast), AgX (sanfter, "
     "verhindert Ausbleichen heller Farben), Reinhard (sanft) oder Keine."},
    {"Show environment", "Umgebung anzeigen"},
    {"Show the environment behind the model instead of the background.",
     "Umgebung anstelle des Hintergrunds hinter dem Modell anzeigen."},
    {"How soft the environment behind the model is.", "Wie weich die Umgebung hinter dem Modell ist."},
    {"Roughness of Parts without a material texture (their colour comes from vertex paint or the base colour).",
     "Rauheit von Teilen ohne Materialtextur (Farbe stammt aus Vertex-Malen oder Basisfarbe)."},
    {"Roughness %.2f", "Rauheit %.2f"},
    {"Metallic of Parts without a material texture.", "Metallisch von Teilen ohne Materialtextur."},
    {"Metallic %.2f", "Metallisch %.2f"},
    {"How much the sculpt's creases darken, so detail reads under even light. 0 is plain PBR.",
     "Wie stark sich Falten des Sculpts abdunkeln, damit Details bei gleichmäßigem Licht erkennbar "
     "sind. 0 ist reines PBR."},
    // --- PanelView.cpp (tools/i18n/coverage.py) ---
    {"See through the other Parts to the active one (again: solid). With only the active Part shown, it is "
     "see-through itself (#80, #91).",
     "Durch andere Teile hindurch auf aktives Teil blicken (erneut: deckend). Wenn nur aktives Teil "
     "angezeigt wird, ist es selbst durchsichtig (#80, #91)."},
    {"Save Render writes a PNG (lossless).", "Rendern speichern schreibt ein PNG (verlustfrei)."},
    {"Save Render writes a JPG (smaller files, for sharing).",
     "Rendern speichern schreibt ein JPG (kleinere Dateien, zum Teilen)."},
    {"Save Render's longer side: twice the view (at most 4096 pixels), or 1080, 1920, 2048 or 4096 pixels.",
     "Längere Seite von Rendern speichern: doppelte Ansicht (maximal 4096 Pixel) oder 1080, 1920, "
     "2048 oder 4096 Pixel."},
    {"Light", "Licht"},
    {"Light direction", "Lichtrichtung"},
    {"Drag on the ball to move the light around the model (the dot is the light); double-click puts it back where the "
     "material has it. Lit Sphere and studio shading.",
     "An Kugel ziehen, um Licht um Modell zu bewegen (Punkt ist Licht); Doppelklick setzt es dorthin "
     "zurück, wo Material es hat. Lit-Sphere- und Studio-Shading."},
    {"How bright the light is: 1 is the material as made.",
     "Wie hell das Licht ist: 1 entspricht dem Material im Originalzustand."},
    {"Ambient", "Umgebungslicht"},
    {"Even light from everywhere that lifts the shadows, so the dark side still reads.",
     "Gleichmäßiges Licht von überall, das Schatten aufhellt, sodass dunkle Seite erkennbar bleibt."},
    {"Ambient %.2f", "Umgebungslicht %.2f"},
    {"The material's own light again: direction, intensity and no ambient.",
     "Wieder material-eigenes Licht: Richtung, Intensität und kein Umgebungslicht."},
    {"PBR: Viewport Shading's rotation and exposure", "PBR: Drehung und Belichtung des Ansichts-Shadings"},
    // --- Pickers.cpp (tools/i18n/coverage.py) ---
    {"Sort", "Sortieren"},
    {"quad remesh Guides: draw curves on the model for Quad Remesh's edge loops to follow (a curve that ends where it "
     "started makes a loop). Alt+click a curve to delete it.",
     "quad remesh Guides: Kurven auf das Modell zeichnen, denen Edge Loops von Quad Remesh folgen "
     "sollen (Kurve, die am Ausgangspunkt endet, bildet einen Loop). Alt+Klick auf Kurve zum Löschen."},
    {"Brushes whose names start with this letter. Click to show only them.",
     "Pinsel, deren Namen mit diesem Buchstaben beginnen. Klicken, um nur diese anzuzeigen."},
    {"Brush packs", "Pinsel-Pakete"},
    {"How far spray dabs land from the cursor, as a fraction of the brush size.",
     "Wie weit Sprühpunkte vom Zeiger entfernt landen, als Bruchteil der Pinselgröße."},
    {"Stamp this vector displacement map with the VDM brush (Drag Stamp).",
     "Diese Vector-Displacement-Map mit dem VDM-Pinsel stempeln (Drag Stamp)."},
    {"Use any grayscale image as the alpha: white = full effect, black = none.",
     "Beliebiges Graustufenbild als Alpha verwenden: Weiß = volle Wirkung, Schwarz = keine."},
    {"Load image alphas as their negative (black = full effect).",
     "Bild-Alphas als Negativ laden (Schwarz = volle Wirkung)."},
    {"The vertex paint colour (C over the model picks one).",
     "Farbe für Vertex-Malen (C über dem Modell wählt eine aus)."},
    {"Click to swap with the second colour.", "Klicken zum Tauschen mit zweiter Farbe."},
    {"Click to swap it with the main colour.", "Klicken zum Tauschen mit Hauptfarbe."},
    // --- Precision.cpp (tools/i18n/coverage.py) ---
    {"Steady radius %.0f px", "Steady-Radius %.0f px"},
    {"Steady radius", "Steady-Radius"},
    {"Length of the string the brush trails on: longer = steadier lines.",
     "Länge der Schnur, an der Pinsel nachgezogen wird: länger = gleichmäßigere Linien."},
    {"Precision Intensity %.0f", "Präzisions-Intensität %.0f"},
    {"Precision Intensity", "Präzisions-Intensität"},
    {"Hold Shift+Alt while drawing: the brush moves at a quarter of the pen's speed for careful placement, and dabs "
     "at this intensity. Let go and it glides back under the pen.",
     "Beim Zeichnen Shift+Alt gedrückt halten: Pinsel bewegt sich für präzise Platzierung mit Viertel "
     "der Stiftgeschwindigkeit und tupft mit dieser Intensität. Beim Loslassen gleitet er unter den "
     "Stift zurück."},
    {"Brush pressure curve", "Pinsel-Druckkurve"},
    {"How pen pressure (left to right) becomes this brush's pressure (bottom to top), after the tablet's curve. Each "
     "brush keeps its own. Drag a point; double-click the curve to add one (up to 5); right-click a point to remove "
     "it.",
     "Wie Stiftdruck (links nach rechts) nach Tablettkurve zum Druck dieses Pinsels (unten nach oben) "
     "wird. Jeder Pinsel behält eigene. Ziehe Punkt; Doppelklick auf Kurve fügt einen hinzu (bis zu "
     "5); Rechtsklick auf Punkt entfernt ihn."},
    // --- RadialMenu.cpp (tools/i18n/coverage.py) ---
    {"Radial Menus", "Radialmenüs"},
    {"Pie menus of your own: hold a menu's key (or its mouse or pen button), flick toward an item and let go to run "
     "it. Tap the key instead and the pie stays open: click an item, or beside the pie to close it. Up to 8 menus of "
     "8 items; an item is anything the command palette (F3) finds.",
     "Eigene Pie-Menüs: Taste eines Menüs (oder Maus- bzw. Stifttaste) gedrückt halten, in Richtung "
     "eines Eintrags schnippen und loslassen zum Ausführen. Bei kurzem Antippen bleibt Menü offen: "
     "Eintrag anklicken oder daneben klicken zum Schließen. Bis zu 8 Menüs mit je 8 Einträgen; "
     "Eintrag ist alles, was Befehlspalette (F3) findet."},
    {"Add menu", "Menü hinzufügen"},
    {"A new radial menu (up to 8). Give it a key, then items.",
     "Neues Radialmenü (bis zu 8). Taste zuweisen, dann Einträge."},
    {"Key", "Taste"},
    {"Click, then press the key that opens this menu (Esc cancels, Backspace clears). A key another action has moves "
     "here. Preferences > Hotkeys lists it too.",
     "Klicken, dann Taste drücken, die dieses Menü öffnet (Esc bricht ab, Backspace löscht). Taste, "
     "die anderer Aktion zugewiesen ist, wird hierher verschoben. Voreinstellungen > Hotkeys führt "
     "sie ebenfalls auf."},
    {"Button", "Button"},
    {"A mouse or pen button that opens this menu while held, besides the key. It then stops doing what it did before "
     "(a pen button's Preferences > Tablet mapping, the middle button's pan, the right button's turn). Mouse buttons "
     "open it only when no modifier key is held: Alt+middle still pans, Alt+right still zooms (Maya style), "
     "Shift+right still turns the view.",
     "Maus- oder Stifttaste, die dieses Menü beim Halten öffnet, neben der Taste. Führt bisherige "
     "Aktion nicht mehr aus (Tablettzuweisung unter Voreinstellungen > Tablett, Verschieben bei "
     "mittlerer Taste, Drehen bei rechter Taste). Maustasten öffnen es nur ohne Modifikatortaste: "
     "Alt+Mitteltaste verschiebt weiterhin, Alt+Rechtsklick zoomt weiterhin (Maya-Stil), "
     "Shift+Rechtsklick dreht weiterhin Ansicht."},
    {"Item", "Eintrag"},
    {"Click to change its label, icon or action.", "Klicken, um Beschriftung, Symbol oder Aktion zu ändern."},
    {"Label", "Beschriftung"},
    {"What the pie shows for it; empty: the action's own name.",
     "Was das Pie-Menü dafür anzeigt; leer: eigener Name der Aktion."},
    {"Icon", "Symbol"},
    {"The icon the pie shows for it.", "Symbol, das das Pie-Menü dafür anzeigt."},
    {"Save this menu as a .json file to share or keep (action names only).",
     "Menü als .json-Datei zum Teilen oder Aufbewahren speichern (nur Aktionsnamen)."},
    {"Load a menu someone exported. Only action names are read; ones this version doesn't have are left out. Goes "
     "into this menu if it's empty, otherwise into a new one.",
     "Exportiertes Menü laden. Nur Aktionsnamen werden gelesen; in dieser Version nicht vorhandene "
     "werden ausgelassen. Fließt in dieses Menü ein, wenn leer, sonst in ein neues."},
    {"Empty this menu. Its key stays; an empty menu does nothing.",
     "Menü leeren. Taste bleibt erhalten; leeres Menü bewirkt nichts."},
    {"Restore default menus", "Standardmenüs wiederherstellen"},
    {"Back to the three built-in menus: Brushes (T), Masking (Y) and Strokes (J).",
     "Zurück zu den drei integrierten Menüs: Pinsel (T), Maskieren (Y) und Striche (J)."},
    // --- Shell.cpp (tools/i18n/coverage.py) ---
    {"Sculpt brushes also paint the colour.", "Sculpt-Pinsel malen auch die Farbe."},
    {"Front faces only: brushes leave the far side of thin parts alone.",
     "Nur Vorderseiten: Pinsel lassen die Rückseite dünner Teile unberührt."},
    {"Brushes only reach the surface joined to the point under the cursor, within the brush size: the other leg, the "
     "next finger or a lip across a gap stay as they are. Saved with the preferences and "
     "the project.",
     "Pinsel erreichen nur die mit dem Punkt unter dem Cursor verbundene Oberfläche innerhalb der "
     "Pinselgröße: Das andere Bein, der nächste Finger oder eine Lippe über einer Lücke bleiben "
     "unverändert. Mit den Voreinstellungen und dem Projekt gespeichert."},
    {"The brush falloff is measured on screen, as a cylinder along the view. Move and Grab reach everything "
     "inside the brush circle, through the model and out the back; the other brushes stop about 1.5 to 3 brush "
     "radii behind the surface under the cursor. Turn on Connected only too to keep it to one piece.",
     "Der Pinselabfall wird auf dem Bildschirm als Zylinder entlang der Ansicht gemessen. Move und "
     "Grab erreichen alles innerhalb des Pinselkreises, durch das Modell hindurch bis zur Rückseite; "
     "die anderen Pinsel stoppen etwa 1.5 bis 3 Pinselradien hinter der Oberfläche unter dem Cursor. "
     "Aktiviere auch Nur Verbunden, um es auf ein Teil zu beschränken."},
    {"Ctrl+drag paints the mask with the brush; Ctrl+Alt+drag erases it. Ctrl+drag on the background clears it.",
     "Ctrl+Ziehen malt die Maske mit dem Pinsel; Ctrl+Alt+Ziehen radiert sie. Ctrl+Ziehen auf dem "
     "Hintergrund löscht sie."},
    {"Ctrl+drag draws a lasso and masks everything inside it; Ctrl+Alt+drag unmasks. The far side is included.",
     "Ctrl+Ziehen zeichnet ein Lasso und maskiert alles darin; Ctrl+Alt+Ziehen demaskiert. Die "
     "Rückseite ist eingeschlossen."},
    {"Ctrl+drag draws a rectangle and masks everything inside it; Ctrl+Alt+drag unmasks. The far side is included.",
     "Ctrl+Ziehen zeichnet ein Rechteck und maskiert alles darin; Ctrl+Alt+Ziehen demaskiert. Die "
     "Rückseite ist eingeschlossen."},
    {"Ctrl+Shift+drag a rectangle to keep what's inside and hide the rest; add Alt to hide the inside.",
     "Ziehe mit Ctrl+Shift ein Rechteck, um das Innere zu behalten und den Rest auszublenden; nimm "
     "Alt dazu, um das Innere auszublenden."},
    {"Ctrl+Shift+drag a lasso to keep what's inside and hide the rest; add Alt to hide the inside.",
     "Ziehe mit Ctrl+Shift ein Lasso, um das Innere zu behalten und den Rest auszublenden; nimm Alt "
     "dazu, um das Innere auszublenden."},
    {"Ctrl+Shift+drag a line: the shaded side is cut (Alt: the other side). Away removes it through the whole Part "
     "and closes the cut flat; In steps it down by Depth; Add raises it; Clip presses it flat onto the line.",
     "Ziehe mit Ctrl+Shift eine Linie: Die schattierte Seite wird geschnitten (Alt: die andere "
     "Seite). Away entfernt sie durch das gesamte Teil und schließt den Schnitt flach; In senkt sie "
     "um Depth ab; Add hebt sie an; Clip drückt sie flach auf die Linie."},
    {"Ctrl+Shift+drag a lasso: Away cuts a hole through the Part, In a pocket Depth deep, Add raises the shape, Clip "
     "presses what lies outside it onto its outline.",
     "Ziehe mit Ctrl+Shift ein Lasso: Away schneidet ein Loch durch das Teil, In eine Vertiefung mit "
     "der Tiefe Depth, Add hebt die Form an, Clip drückt alles außerhalb auf deren Umriss."},
    {"Ctrl+Shift+drag a rectangle: Away cuts a hole through the Part, In a pocket Depth deep, Add a block, Clip "
     "presses what lies outside it onto its edges.",
     "Ziehe mit Ctrl+Shift ein Rechteck: Away schneidet ein Loch durch das Teil, In eine Vertiefung "
     "mit der Tiefe Depth, Add einen Block, Clip drückt alles außerhalb auf dessen Kanten."},
    {"Ctrl+Shift+click points: click the first point to cut the polygon, double-click or Enter to cut along an open "
     "bent line (Alt: the other side), Esc to drop it.",
     "Klicke Punkte mit Ctrl+Shift an: Klicke auf den ersten Punkt, um das Polygon zu schneiden, "
     "doppelklicke oder drücke Enter, um entlang einer offenen Kurve zu schneiden (Alt: die andere "
     "Seite), Esc zum Verwerfen."},
    {"Away", "Away"},
    {"Remove what the shape covers, through the whole Part, and close the cut with a flat cap.",
     "Entferne den von der Form abgedeckten Bereich durch das gesamte Teil und schließe den Schnitt "
     "mit einem flachen Deckel."},
    {"In", "In"},
    {"Cut a flat-bottomed pocket Depth deep where the shape covers the Part.",
     "Schneide eine flache Vertiefung mit der Tiefe Depth dort ein, wo die Form das Teil abdeckt."},
    {"Add", "Add"},
    {"Add the shape, extruded Depth out of the surface, joined to the Part.",
     "Füge die Form, um Depth aus der Oberfläche extrudiert, mit dem Teil verbunden hinzu."},
    {"Clip", "Clip"},
    {"Remove nothing: press the shaded side of a line, or everything outside a lasso or rectangle, flat onto the "
     "shape's outline, through the whole Part (#102). Hard-surface planes and clean silhouettes; the mask holds "
     "parts back.",
     "Nichts entfernen: Drücke die schattierte Seite einer Linie oder alles außerhalb eines Lassos "
     "oder Rechtecks flach auf den Umriss der Form, durch das gesamte Teil (#102). "
     "Hard-Surface-Ebenen und saubere Silhouetten; die Maske hält Teile zurück."},
    {"Remove nothing: cut the faces along the shape's outline and give what lies inside it (the left of a line) a new Face group, for each group it crosses. Use it to mark a region, then hide, mask or Split it.",
     "Entfernt nichts: schneidet die Flächen entlang der Umrisslinie der Form und gibt dem, was innen liegt (links einer Linie), eine neue Flächengruppe, für jede Gruppe, die sie kreuzt. Damit markierst du einen Bereich, den du dann ausblenden, maskieren oder trennen kannst."},
    {"Pen pressure scales the brush strength.", "Stiftdruck skaliert die Pinselstärke."},
    {"Pen pressure scales the brush size.", "Stiftdruck skaliert die Pinselgröße."},
    {"Mirror strokes across X (left and right).", "Striche über X spiegeln (links und rechts)."},
    {"Mirror strokes across Y (top and bottom).", "Striche über Y spiegeln (oben und unten)."},
    {"Mirror strokes across Z (front and back).", "Striche über Z spiegeln (vorne und hinten)."},
    {"Radial symmetry: repeat strokes around an axis (Radial Copies copies, Transform palette).",
     "Radiale Symmetrie: Striche um eine Achse wiederholen (Radial Copies Kopien, Transform-Palette)."},
    {"Local symmetry: mirror and turn strokes about the active Part's centre instead of the world origin.",
     "Lokale Symmetrie: Striche um den Mittelpunkt des aktiven Teils spiegeln und drehen statt um den "
     "Weltursprung."},
    {"Set local axes from gizmo", "Lokale Achsen vom Gizmo übernehmen"},
    {"Local symmetry for a head that is already turned (in its file, or imported turned): turn the gizmo to match it (Orient > Surface, then Alt+drag a rotate ring: the gizmo turns, the model stays), then click this. The mirror planes of Local symmetry take the gizmo's axes. One undo step; saved with the project.",
     "Lokale Symmetrie für einen Kopf, der schon gedreht ist (in seiner Datei oder gedreht importiert): Drehen Sie das Gizmo passend (Ausrichtung > Oberfläche, dann Alt+Ziehen an einem Drehring: das Gizmo dreht sich, das Modell nicht) und klicken Sie hier. Die Spiegelebenen der lokalen Symmetrie übernehmen die Achsen des Gizmos. Ein Rückgängig-Schritt; wird mit dem Projekt gespeichert."},
    {"Reset local axes", "Lokale Achsen zurücksetzen"},
    {"Local symmetry follows the active Part's position and turn (turning the whole Part turns its axes): set its axes back to the world's X, Y and Z. One undo step.",
     "Die lokale Symmetrie folgt Position und Drehung des aktiven Teils (wird das ganze Teil gedreht, drehen sich seine Achsen mit): setzt seine Achsen auf die Welt-Achsen X, Y und Z zurück. Ein Rückgängig-Schritt."},
    {"Browse, search and install brushes other sculptors shared.",
     "Durchsuche, finde und installiere Pinsel, die andere Artists geteilt haben."},
    {"Wire", "Drahtgitter"},
    {"Wireframe: show the polygons of the active Part (Shift+F).",
     "Drahtgitter: Polygone des aktiven Teils anzeigen (Shift+F)."},
    {"Colour each face group of the active Part.", "Jede Flächengruppe des aktiven Teils einfärben."},
    {"Show or hide the mask (masked areas drawn darker). Hiding it keeps the mask: masked areas stay protected from "
     "brushes until you clear it.",
     "Maske ein- oder ausblenden (maskierte Bereiche werden dunkler dargestellt). Das Ausblenden "
     "behält die Maske bei: Maskierte Bereiche bleiben vor Pinseln geschützt, bis du sie löschst."},
    {"Show vertex paint colours (off: plain material).",
     "Vertex-Malen-Farben anzeigen (Aus: einfaches Material)."},
    {"Draw the sculpt.", "Sculpt zeichnen."},
    {"Open this menu. Its sections are the palettes of the Classic layout.",
     "Dieses Menü öffnen. Seine Abschnitte sind die Paletten des Classic-Layouts."},
    {"Camera locked", "Kamera gesperrt"},
    {"Find any command, palette, brush or material by name and run it.",
     "Befehl, Palette, Pinsel oder Material nach Namen suchen und ausführen."},
    {"Click to open or close the tray, drag to resize it. Palettes go in trays from their header icon.",
     "Klicken zum Öffnen oder Schließen der Ablage, Ziehen zum Ändern der Größe. Paletten werden über "
     "ihr Kopfzeilensymbol in Ablagen abgelegt."},
    {"Shell", "Hülle"},
    {"Brush radius in screen pixels (0.5 to 800), and in mm on the surface under the cursor. [ and ] change it by "
     "10%, Shift+[ and Shift+] by 1 px, Ctrl+Shift+right-drag scrubs it finely; Ctrl+click to type.",
     "Pinselradius in Bildschirmpixeln (0.5 bis 800) und in mm auf der Oberfläche unter dem Cursor. [ "
     "und ] ändern ihn um 10%, Shift+[ und Shift+] um 1 px, Ctrl+Shift+Rechtsziehen regelt ihn fein; "
     "Ctrl+Klick zum Eintippen."},
    {"Triangles you can see and sculpt (visible Parts, hidden parts left out) and in the whole scene. Micro: the "
     "micro triangles of the visible Parts' micro levels (Geometry > Micro).",
     "Dreiecke, die du sehen und sculpten kannst (sichtbare Teile, ausgeblendete Teile weggelassen) "
     "und in der gesamten Szene. Micro: die Mikrodreiecke der Mikrostufen der sichtbaren Teile "
     "(Geometrie > Micro)."},
    {"Ctrl held: the mask brush (Ctrl+Shift: the selection brush). Click, or press B with Ctrl held, to pick Mask Pen, Lasso Mask, Rectangle Mask or Circle Mask (Select Rectangle, Lasso or Circle).", "Ctrl gehalten: der Maskenpinsel (Ctrl+Shift: der Auswahlpinsel). Klicke oder drücke B bei "
     "gehaltener Ctrl-Taste, um Mask Pen, Lasso Mask, Rectangle Mask oder Circle Mask (Select "
     "Rectangle, Lasso oder Circle) zu wählen."},
    {"Ctrl held: the mask's stroke, Dots (Mask Pen), Lasso or Rect (Ctrl+Shift: the selection's). Click with Ctrl "
     "held to choose.",
     "Ctrl gehalten: der Maskenstrich, Dots (Mask Pen), Lasso oder Rect (Ctrl+Shift: der der "
     "Auswahl). Bei gehaltener Ctrl-Taste klicken zum Auswählen."},
    // --- SpaceMouse.cpp (tools/i18n/coverage.py) ---
    {"Copy device report", "Gerätebericht kopieren"},
    {"Copies what SculptForge sees (each joystick's name, USB ids and why it was or wasn't used) to paste into a bug "
     "report.",
     "Kopiert, was SculptForge erkennt (Name jedes Joysticks, USB-IDs und warum er verwendet oder "
     "nicht verwendet wurde), um es in einen Fehlerbericht einzufügen."},
    {"Experimental. A 3Dconnexion SpaceMouse moves the view with one hand while the other holds the pen: push, pull "
     "and twist the cap to pan, zoom and turn the model about the pivot. Read directly as a USB device, without "
     "3Dconnexion's driver; tested only with simulated input so far.",
     "Experimentell. Eine 3Dconnexion SpaceMouse bewegt die Ansicht mit einer Hand, während die "
     "andere den Stift hält: Drücke, ziehe und drehe die Kappe, um das Modell um den Drehpunkt zu "
     "verschieben, zu zoomen und zu drehen. Wird direkt als USB-Gerät gelesen, ohne "
     "3Dconnexion-Treiber; bisher nur mit simulierter Eingabe getestet."},
    {"Experimental. Off: the SpaceMouse is ignored.", "Experimentell. Aus: Die SpaceMouse wird ignoriert."},
    {"How fast the view moves for the same push on the cap.",
     "Wie schnell sich die Ansicht bei gleichem Druck auf die Kappe bewegt."},
    {"How far the cap must move before the view does, so a hand resting on it or a slightly off-centre cap doesn't "
     "drift the view.",
     "Wie weit sich die Kappe bewegen muss, bevor sich die Ansicht bewegt, damit eine aufgelegte Hand "
     "oder eine leicht dezentrierte Kappe die Ansicht nicht verdriftet."},
    {"The model stays upright: twisting turns it about the world's up axis, tilting looks over or under it, and "
     "rolling the cap does nothing.",
     "Das Modell bleibt aufrecht: Drehen dreht es um die Aufwärtsachse der Welt, Neigen blickt "
     "darüber oder darunter und das Rollen der Kappe bewirkt nichts."},
    {"Stop when the cap stops reporting",
     "Anhalten, wenn die Kappe nichts mehr meldet"},
    {"Some older models never report that the cap was let go, so the view would drift on at the last speed. On: a cap that has not changed at all for a third of a second counts as let go. Off: the last report is trusted for ever.",
     "Manche älteren Modelle melden nie, dass die Kappe losgelassen wurde; die Ansicht würde mit der letzten Geschwindigkeit weiterdriften. Ein: Eine Kappe, die sich eine Drittelsekunde lang gar nicht geändert hat, gilt als losgelassen. Aus: Die letzte Meldung gilt für immer."},
    {"Hold during strokes", "Während Strichen anhalten"},
    {"While you sculpt, paint or mask, the SpaceMouse leaves the view alone and its buttons do nothing, so a hand "
     "resting on the cap never moves the model under the pen. Off: the view turns mid-stroke.",
     "Während du sculptest, malst oder maskierst, lässt die SpaceMouse die Ansicht unberührt und ihre "
     "Tasten tun nichts, sodass eine auf der Kappe ruhende Hand das Modell unter dem Stift nie "
     "bewegt. Aus: Die Ansicht dreht sich mitten im Strich."},
    {"Only the direction you push the most moves the view: a twist doesn't also pan a little.",
     "Nur die Richtung, in die du am stärksten drückst, bewegt die Ansicht: Ein Drehen verschiebt "
     "nicht gleichzeitig ein wenig."},
    {"Move the view the other way for this push or turn of the cap.",
     "Die Ansicht bei diesem Druck oder Drehen der Kappe in die entgegengesetzte Richtung bewegen."},
    {"What the SpaceMouse reports now: Pan X, Zoom, Pan Y, Tilt, Roll, Spin. Grey: inside the dead zone.",
     "Was die SpaceMouse gerade meldet: Schwenken X, Zoom, Schwenken Y, Neigung, Rollen, Drehung. "
     "Grau: innerhalb der Totzone."},
    {"On, speed 1, dead zone 8%, nothing inverted, free rotation, held during strokes, all axes at once; left button "
     "Frame, right button Front view.",
     "Ein, Geschwindigkeit 1, Totzone 8%, nichts invertiert, freie Rotation, während Strichen "
     "angehalten, alle Achsen gleichzeitig; linke Taste Einpassen, rechte Taste Vorderansicht."},
    // --- StrokePopup.cpp (tools/i18n/coverage.py) ---
    {"Stroke popup", "Strich-Popup"},
    {"A grid at the cursor with the stroke types, the modifiers (Add / Sub, Smooth, Mask, Select) and the mask and "
     "Cut shapes. Hold the key, point at one and let go; or tap the key and click. Smooth, Mask, Select and the "
     "shapes stay on without holding Shift or Ctrl, until you pick them again or another brush.",
     "Ein Raster am Cursor mit den Strichtypen, den Modifikatoren (Add / Sub, Glätten, Maske, "
     "Auswählen) und den Masken- und Cut-Formen. Halte die Taste gedrückt, zeige auf eines und lasse "
     "los; oder tippe die Taste an und klicke. Glätten, Maske, Auswählen und die Formen bleiben "
     "aktiv, ohne Shift oder Ctrl gedrückt zu halten, bis du sie erneut oder einen anderen Pinsel "
     "wählst."},
    // --- Tablet.cpp (tools/i18n/coverage.py) ---
    {"Pressure", "Druck"},
    {"No pressure? In Wacom Tablet Properties > Mapping, switch \"Use Windows Ink\" (on for most tablets, off for "
     "some older drivers), then bring the pen back. Without pressure the pen draws at full strength.",
     "Kein Druck? Schalte in Wacom Tablet Properties > Mapping \"Use Windows Ink\" um (bei den "
     "meisten Tabletts ein, bei manchen älteren Treibern aus) und führe den Stift wieder heran. Ohne "
     "Druck zeichnet der Stift mit voller Stärke."},
    {"Whether the pen reports pressure. Without it the pen draws at full strength; check the tablet in your desktop's "
     "tablet settings.",
     "Gibt an, ob der Stift Druck meldet. Ohne ihn zeichnet der Stift mit voller Stärke; überprüfe "
     "das Tablett in den Tablett-Einstellungen deines Desktops."},
    {"The pen SculptForge last saw, and whether it is in range or touching.",
     "Der Stift, den SculptForge zuletzt erkannt hat, und ob er in Reichweite ist oder aufsetzt."},
    {"Turn on if the tablet driver is set to Mouse mode: the pen moves the cursor by how far it moves, and lifting it "
     "and putting it down elsewhere leaves the cursor where it was. Off (Pen mode): the cursor is where the pen is.",
     "Aktivieren, wenn der Tablett-Treiber auf Mausmodus eingestellt ist: Der Stift bewegt den Cursor "
     "um die zurückgelegte Strecke, und beim Anheben und Wiederaufsetzen an anderer Stelle bleibt der "
     "Cursor dort, wo er war. Aus (Stiftmodus): Der Cursor ist dort, wo sich der Stift befindet."},
    {"The pen's pressure as the tablet reports it, and after the pressure curve below (what brushes get).",
     "Der Stiftdruck, wie ihn das Tablett meldet, und nach der Druckkurve unten (was Pinsel erhalten)."},
    {"The pen's tilt, as the tablet reports it (brushes don't use it yet).",
     "Die Stiftneigung, wie das Tablett sie meldet (Pinsel verwenden sie noch nicht)."},
    {"Draw here with the pen: the stroke is as thick as the brush pressure, and the line at the bottom plots it along "
     "the stroke.",
     "Zeichne hier mit dem Stift: Der Strich ist so dick wie der Pinseldruck, und die Linie unten "
     "zeichnet ihn entlang des Strichs auf."},
    {"How pen pressure (left to right) becomes brush pressure (bottom to top), before each brush's own curve. The dot "
     "is the pen right now.",
     "Wie der Stiftdruck (links nach rechts) zum Pinseldruck (unten nach oben) wird, vor der eigenen "
     "Kurve jedes Pinsels. Der Punkt zeigt den aktuellen Stift."},
    {"Below 1: soft, a light touch gives a lot. Above 1: firm, press harder.",
     "Unter 1: weich, eine leichte Berührung bewirkt viel. Über 1: fest, stärker drücken."},
    {"Brush pressure at the lightest touch.", "Pinseldruck bei leichtester Berührung."},
    {"Brush pressure when pressing fully.", "Pinseldruck bei vollem Druck."},
    {"Pen pressure below this counts as the lightest touch (ignores a resting hand).",
     "Stiftdruck darunter zählt als leichteste Berührung (ignoriert eine aufgelegte Hand)."},
    {"Pen pressure that already counts as pressing fully (for a light hand).",
     "Stiftdruck, der bereits als voller Druck zählt (für eine leichte Hand)."},
    {"Eraser", "Radierer"},
    {"What the pen's eraser end does. Invert: brushes subtract, like holding Alt (with Ctrl it erases mask). Erase "
     "mask: removes mask wherever it draws.",
     "Was das Radierer-Ende des Stifts tut. Invertieren: Pinsel subtrahieren, wie das Halten von Alt "
     "(mit Ctrl wird die Maske gelöscht). Maske löschen: Entfernt die Maske überall dort, wo "
     "gezeichnet wird."},
    {"Eraser: Invert; lower button: Right-click; upper button: Invert (Alt); third button: Pan view; View speed 1.00. "
     "The curve and Mouse mode stay.",
     "Radierer: Invertieren; untere Taste: Rechtsklick; obere Taste: Invertieren (Alt); dritte Taste: "
     "Ansicht verschieben; Ansichtsgeschwindigkeit 1.00. Die Kurve und der Mausmodus bleiben erhalten."},
    // --- UserGuide.cpp (tools/i18n/coverage.py) ---
    {"Go back to the page you were reading.", "Zurück zur zuvor gelesenen Seite gehen."},
    {"Back (Alt+Left)", "Zurück (Alt+Left)"},
    {"Go forward again.", "Wieder vorwärts gehen."},
    {"Forward (Alt+Right)", "Vorwärts (Alt+Right)"},
    {"The guide's first page: every chapter.", "Die erste Seite des Handbuchs: alle Kapitel."},
    {"Find every place in the guide that mentions all of these words.",
     "Jede Stelle im Handbuch finden, die alle diese Wörter enthält."},
    {"Clear the search", "Suche löschen"},
    {"Read this page on the SculptForge website.", "Diese Seite auf der SculptForge-Website lesen."},
    // --- Shell.cpp (tools/i18n/coverage.py) ---
    {"Brushes change the shape. Turn on Rgb to paint colour at the same time.",
     "Pinsel verändern die Form. Aktiviere Rgb, um gleichzeitig Farbe zu malen."},
    {"Paint colour without sculpting. Alt paints back to white, Shift still smooths.",
     "Farbe malen ohne zu sculpten. Alt malt zurück zu Weiß, Shift glättet weiterhin."},
    {"Brushes add to the surface. Hold Alt to subtract for one stroke.",
     "Pinsel tragen auf die Oberfläche auf. Halte Alt gedrückt, um für einen Strich zu subtrahieren."},
    {"Sub", "Sub"},
    {"Brushes subtract from the surface. Hold Alt to add for one stroke.",
     "Pinsel tragen von der Oberfläche ab. Halte Alt gedrückt, um für einen Strich aufzutragen."},
    {"Dynamic topology: brushes add triangles where they need detail and remove them where they don't, so you can "
     "pull out horns or fingers without stretching. Detail sets how small the triangles get; zoom in or shrink the "
     "brush for finer ones. Needs a mesh without subdivision levels; quads under the brush become triangles; UVs and the "
     "painted texture are kept.",
     "Dynamische Topologie: Pinsel fügen Dreiecke dort hinzu, wo Details benötigt werden, und "
     "entfernen sie dort, wo nicht, sodass Hörner oder Finger ohne Dehnung herausgezogen werden "
     "können. Detail bestimmt, wie klein die Dreiecke werden; zoome heran oder verkleinere den Pinsel "
     "für feinere Dreiecke. Erfordert ein Netz ohne Unterteilungsstufen; Quads unter dem Pinsel "
     "werden zu Dreiecken; UVs und die gemalte Textur bleiben erhalten."},
    {"Lit Sphere shading (the default): the chosen material sphere or the studio lights, made for reading forms while "
     "sculpting.",
     "Lit-Sphere-Shading (Standard): Die gewählte Materialkugel oder die Studiolichter, geschaffen "
     "zum Erkennen von Formen beim Sculpten."},
    {"PBR shading: the texture's material channels (base colour, roughness, metallic, normal, height, AO, emissive) "
     "lit by an environment, as a game engine or renderer shows them. Meshes without a material use the roughness "
     "and metallic set here.",
     "PBR-Shading: Die Materialkanäle der Textur (Basisfarbe, Rauheit, Metallisch, Normal, Höhe, AO, "
     "Emissiv), beleuchtet von einer Umgebung, wie sie eine Game-Engine oder ein Renderer anzeigt. "
     "Netze ohne Material verwenden die hier eingestellte Rauheit und Metallizität."},
    {"Smooth", "Glätten"},
    {"Smooth shading (the default): normals blend across polygons, so the surface reads as one form.",
     "Smooth Shading (Standard): Normalen gehen über Polygone ineinander über, sodass die Oberfläche "
     "als eine zusammenhängende Form erscheint."},
    {"Flat shading: every polygon shows its own face, so the mesh's structure and each stroke's effect on it read "
     "clearly. Parts set to Smooth or Flat keep their own. A preference, saved automatically.",
     "Flat Shading: Jedes Polygon zeigt seine eigene Fläche, sodass die Struktur des Netzes und die "
     "Wirkung jedes Strichs darauf deutlich erkennbar sind. Teile, die auf Smooth oder Flat "
     "eingestellt sind, behalten ihre Einstellung bei. Eine Voreinstellung, die automatisch "
     "gespeichert wird."},
    {"The view's background is the charcoal radial gradient (the default).",
     "Der Hintergrund der Ansicht ist der anthrazitfarbene radiale Verlauf (Standard)."},
    {"The view's background is one solid colour (pick it below), without the gradient. A preference, saved "
     "automatically; projects keep their own.",
     "Der Hintergrund der Ansicht ist eine durchgehende Farbe (unten auswählen) ohne Verlauf. Eine "
     "Voreinstellung, die automatisch gespeichert wird; Projekte behalten ihre eigene."},
    {"Fill the screen with SculptForge (again: back to a window).",
     "Den Bildschirm mit SculptForge füllen (erneut: zurück zum Fenster)."},
    {"Show the Gaussian splat capture.", "Die Gauß-Splat-Erfassung anzeigen."},
    {"Show only the active Part (again: show the others).",
     "Nur das aktive Teil anzeigen (erneut: die anderen anzeigen)."},
    {"Drag on this button to pan the view (or Alt+drag the background).",
     "Ziehe an dieser Schaltfläche, um die Ansicht zu verschieben (oder ziehe mit Alt auf dem "
     "Hintergrund)."},
    {"Drag up and down on this button to zoom (or use the mouse wheel).",
     "Ziehe an dieser Schaltfläche nach oben und unten, um zu zoomen (oder nutze das Mausrad)."},
    {"Drag on this button to orbit the view (or drag the background).",
     "Ziehe an dieser Schaltfläche, um die Ansicht zu rotieren (oder ziehe auf dem Hintergrund)."},
    {"Add a model file as a new Part.", "Modelldatei als neues Teil hinzufügen."},
    {"Save the visible Parts as Wavefront OBJ.", "Sichtbare Teile als Wavefront OBJ speichern."},
    {"One GLB per level of detail.", "Eine GLB pro Detailstufe."},
    {"OpenUSD for Apple, Omniverse and film pipelines.", "OpenUSD für Apple, Omniverse und Film-Pipelines."},
    {"FBX sized and named for Unreal Engine, with LODs.", "FBX skaliert und benannt für Unreal Engine, mit LODs."},
    {"Save the visible Parts as a plain FBX: UVs, layers as blend shapes, the painted texture beside it; no LODs.",
     "Die sichtbaren Parts als einfache FBX speichern: UVs, Ebenen als Blend Shapes, die gemalte Textur daneben; keine LODs."},
    {"Save the Gaussian splats (PLY, glTF or USD).", "Gauß-Splats speichern (PLY, glTF oder USD)."},
    {"Close SculptForge (asks to save changes first).", "SculptForge schließen (fragt zuerst nach dem Speichern von Änderungen)."},
    {"Rebuild as an even surface: merges parts, fixes scans and generated models. Gaps under about a voxel close; wider gaps stay open, so run Fill Holes first (Solidify for a flat shell).",
     "Als gleichmäßige Oberfläche neu aufbauen: Verbindet Teile, repariert Scans und generierte Modelle. Lücken unter etwa einem Voxel schließen sich; breitere Lücken bleiben offen, führe daher zuerst Löcher füllen aus (Solidify für eine flache Schale)."},
    {"Remesh the active Part at the Voxel Remesh resolution, in the background (on by default in the SculptForge layout, off in Classic; Tool > Remesh > Quick Remesh switches it).",
     "Aktives Teil mit der Voxel-Remesh-Auflösung im Hintergrund neu vernetzen (standardmäßig im SculptForge-Layout aktiv, in Classic aus; Werkzeug > Remesh > Quick Remesh schaltet es um)."},
    {"Quick Remesh (hold and drag)", "Quick Remesh (halten und ziehen)"},
    {"Hold this key and click or drag on the background to remesh the active Part; hold it and drag on the model to refresh only the stretched triangles under the brush at the Part's detail (on by default in the SculptForge layout, off in Classic; Tool > Remesh > Quick Remesh switches it).",
     "Halte diese Taste gedrückt und klicke oder ziehe auf dem Hintergrund, um das aktive Teil neu zu vernetzen; halte sie gedrückt und ziehe auf dem Modell, um nur die gedehnten Dreiecke unter dem Pinsel mit der Detailstufe des Teils zu aktualisieren (standardmäßig im SculptForge-Layout aktiv, in Classic aus; Werkzeug > Remesh > Quick Remesh schaltet es um)."},
    {"Turn the sculpt into Gaussian splats.", "Den Sculpt in Gauß-Splats umwandeln."},
    {"Tap or click the model to take its colour as the paint colour, then go on with the same brush. Works with touch, pen and mouse. With a mouse, C over the model does the same without the button.",
     "Tippe oder klicke auf das Modell, um dessen Farbe als Malfarbe zu übernehmen, und male dann mit demselben Pinsel weiter. Funktioniert mit Touch, Stift und Maus. Mit der Maus macht C über dem Modell dasselbe, ohne die Schaltfläche."},
    {"Fill the unmasked area with the colour.", "Unmaskierten Bereich mit der Farbe füllen."},
    {"Hide or show the shelves and trays around the canvas.",
     "Leisten und Ablagen um den Arbeitsbereich aus- oder einblenden."},
    {"Clean view", "Reine Ansicht"},
    {"Fullscreen with only the 3D view: no menu bar, shelves, trays or status bar (again, or Esc: back).",
     "Vollbild nur mit der 3D-Ansicht: keine Menüleiste, Leisten, Ablagen oder Statusleiste (erneut "
     "oder Esc: zurück)."},
    {"Press %s to leave Clean view", "Drücke %s, um die Reine Ansicht zu verlassen"},
    {"Hide all panels",
     "Alle Bereiche ausblenden"},
    {"Show all panels",
     "Alle Bereiche einblenden"},
    {"Press %s to bring the panels back",
     "Drücke %s, um die Bereiche zurückzuholen"},
    {"Hide every shelf, tray and edge grabber for a clean workspace; the menu bar stays. The same key (or View > Show all panels) brings them back as they were.",
     "Blendet alle Leisten, Ablagen und Randgriffe für einen aufgeräumten Arbeitsbereich aus; die Menüleiste bleibt. Dieselbe Taste (oder Ansicht > Alle Bereiche einblenden) holt sie so zurück, wie sie waren."},
    {"Bring every shelf, tray and edge grabber back as they were (Shift+Tab does the same).",
     "Holt alle Leisten, Ablagen und Randgriffe so zurück, wie sie waren (Shift+Tab macht dasselbe)."},
    {"Tap with four fingers to leave Clean view", "Tippe mit vier Fingern, um die Reine Ansicht zu verlassen"},
    {"Show or hide the palette bar under the title.", "Palettenleiste unter dem Titel ein- oder ausblenden."},
    {"Open or close the left tray (or click its divider).",
     "Linke Ablage öffnen oder schließen (oder auf deren Trennlinie klicken)."},
    {"Open or close the right tray (or click its divider).",
     "Rechte Ablage öffnen oder schließen (oder auf deren Trennlinie klicken)."},
    {"Menus by task (File, Edit, Sculpt, Paint, Mesh, View, Render, Help), a status bar and a one-row tool shelf.",
     "Menüs nach Aufgabe (Datei, Bearbeiten, Sculpten, Malen, Netz, Ansicht, Rendern, Hilfe), eine "
     "Statusleiste und eine einzeilige Werkzeugleiste."},
    {"The alphabetical palette bar and the two-row top shelf, as experienced sculptors expect.",
     "Die alphabetische Palettenleiste und die zweizeilige obere Leiste, wie erfahrene Sculptor es "
     "erwarten."},
    {"Palettes", "Paletten"},
    // --- Config.cpp (tools/i18n/coverage.py) ---
    {"Press a key for '%s'", "Taste für '%s' drücken"},
    {"%s is already used by %s.", "%s wird bereits von %s verwendet."},
    {"Click, then press the new key. Esc cancels, Backspace clears. Orange: changed from the default; the arrow beside it puts the default back.", "Klicken, dann die neue Taste drücken. Esc bricht ab, Rücktaste löscht. Orange: vom Standard "
     "abweichend; der Pfeil daneben stellt den Standard wieder her."},
    {"How fast the view moves while a Pan or Zoom key is held (Ctrl+Numpad 4, 6, 8 and 2 pan; Numpad Plus and Minus zoom; rebind them in Hotkeys). 1x is a screen in about two seconds.", "Wie schnell sich die Ansicht bewegt, während eine Schwenk- oder Zoomtaste gehalten wird "
     "(Ctrl+Numpad 4, 6, 8 und 2 schwenken; Numpad Plus und Minus zoomen; in Hotkeys neu belegen). 1x "
     "entspricht einem Bildschirm in etwa zwei Sekunden."},
    {"Pan and zoom key speed", "Tastentempo Schwenken/Zoom"},
    {"Two-key window", "Zwei-Tasten-Zeitfenster"},
    {"Two-key shortcuts", "Zwei-Tasten-Kürzel"},
    {"On: a key that is part of a two-key shortcut waits the Two-key window for its partner key. Off: every key with an action of its own runs the moment you press it, and two-key shortcuts work only on keys that do nothing alone.",
     "An: Eine Taste, die zu einem Zwei-Tasten-Kürzel gehört, wartet im Zwei-Tasten-Zeitfenster auf ihre Partnertaste. Aus: Jede Taste mit einer eigenen Aktion läuft sofort beim Drücken, und Zwei-Tasten-Kürzel funktionieren nur auf Tasten, die allein nichts tun."},
    {"How long the second key of a two-key shortcut (\"C then V\") has after the first, whether you press the two together (either one first) or tap them in a row. A key that is part of a two-key shortcut runs its own action once this time is up; every other key runs at once.", "Wie viel Zeit die zweite Taste eines Zwei-Tasten-Kürzels (\"C dann V\") nach der ersten hat, "
     "egal ob beide zusammen (eine zuerst) gedrückt oder nacheinander angetippt werden. Eine Taste, "
     "die Teil eines Zwei-Tasten-Kürzels ist, führt ihre eigene Aktion aus, sobald diese Zeit "
     "abgelaufen ist; jede andere Taste wird sofort ausgeführt."},
    {"It also works with both keys pressed together.", "Funktioniert auch, wenn beide Tasten zusammen gedrückt werden."},
    {"Puts this action's default shortcut back.", "Setzt das Standardkürzel dieser Aktion zurück."},
    {"Replace", "Ersetzen"},
    {"Replace gives it to '%s' and takes it from there.", "Ersetzen weist es '%s' zu und nimmt es von dort."},
    {"Press two keys in a row for '%s'", "Drücke zwei Tasten nacheinander für '%s'"},
    {"then...", "dann..."},
    {"press 2 keys...", "2 Tasten drücken..."},
    {"Two keys, or one key twice. Esc cancels, Backspace removes the two-key shortcuts.",
     "Zwei Tasten oder eine Taste zweimal. Esc bricht ab, Rücktaste entfernt die Zwei-Tasten-Kürzel."},
    {"Two keys in a row", "Zwei Tasten nacheinander"},
    {"Adds a second shortcut that takes two keys one after the other, like A then S (within the Two-key window in Preferences > Input), or both pressed together; or one key twice, like A then A (release it between). Each key still works alone if it is bound; it runs when the window is up and the other key did not come.",
     "Fügt ein zweites Kürzel hinzu, der zwei Tasten nacheinander erfordert, wie A dann S (innerhalb des Zwei-Tasten-Zeitfensters unter Voreinstellungen > Eingabe), oder beide gleichzeitig gedrückt; oder eine Taste zweimal, wie A dann A (dazwischen loslassen). Jede Taste funktioniert weiterhin einzeln, falls sie zugewiesen ist; sie wird ausgeführt, wenn das Fenster abgelaufen ist und die andere Taste nicht gedrückt wurde."},
    {"This key is also part of a two-key shortcut, so pressed alone it runs once the Two-key window is up.",
     "Diese Taste ist auch Teil eines Zwei-Tasten-Kürzels; wird sie allein gedrückt, wird sie ausgeführt, sobald das Zwei-Tasten-Zeitfenster abgelaufen ist."},
    {"Reset to default", "Auf Standard zurücksetzen"},
    {"Pan left", "Nach links schwenken"},
    {"Pan right", "Nach rechts schwenken"},
    {"Pan up", "Nach oben schwenken"},
    {"Pan down", "Nach unten schwenken"},
    {"Esc cancels, Backspace clears. A key that's taken asks first.", "Esc bricht ab, Rücktaste löscht. Eine bereits belegte Taste fragt zuerst nach."},
    {"Now:", "Jetzt:"},
    {"none", "keine"},
    {"No shortcut matches \"%s\".", "Kein Kürzel entspricht \"%s\"."},
    {"Double-click a row, or Ctrl+Alt+click any button, to assign a key.",
     "Doppelklicke auf eine Zeile oder klicke mit Ctrl+Alt auf eine beliebige Schaltfläche, um eine "
     "Taste zuzuweisen."},
    // --- Input.cpp (tools/i18n/coverage.py) ---
    {"With Alt", "Mit Alt"},
    {"With Ctrl", "Mit Ctrl"},
    // --- PanelUvEditor.cpp (tools/i18n/coverage.py) ---
    {"On model", "Auf Modell"},
    {"Seams (%zu edges)", "Nähte (%zu Kanten)"},
    {"Select", "Auswählen"},
    // --- RadialMenu.cpp (tools/i18n/coverage.py) ---
    {"Right-drag opens this menu. Turn the view with %s.",
     "Rechtsziehen öffnet dieses Menü. Drehe die Ansicht mit %s."},
    {"Action's own", "Aktionseigene"},
    {"Change action", "Aktion ändern"},
    {"Add item", "Element hinzufügen"},
    {"No matching actions", "Keine passenden Aktionen"},
    {"Your menus save themselves", "Deine Menüs speichern sich selbst"},
    // --- SpaceMouse.cpp (tools/i18n/coverage.py) ---
    {"No SpaceMouse found", "Keine SpaceMouse gefunden"},
    {"Last button pressed: %d", "Zuletzt gedrückte Taste: %d"},
    // --- Tablet.cpp (tools/i18n/coverage.py) ---
    {"Pressure: no pen seen yet", "Druck: noch kein Stift erkannt"},
    {"Pressure: on", "Druck: ein"},
    {"Pressure: not detected", "Druck: nicht erkannt"},
    {"Pressure: touch the tablet to check", "Druck: Tablett zum Prüfen berühren"},
    {"Troubleshooting", "Fehlerbehebung"},
    {"No pen seen yet", "Noch kein Stift erkannt"},
    {"Tilt: not reported by this pen", "Neigung: wird von diesem Stift nicht gemeldet"},
    {"Troubleshooting details", "Details zur Fehlerbehebung"},
    {"Copy details", "Details kopieren"},
    {"Classic pen timing", "Klassisches Stift-Timing"},
    {"The pen as in SculptForge 0.11.15 and before: strokes move without waiting for each pen sample's pressure, and a pressure sample the system lost is not held. Turn on only if pressure got worse with your tablet since 0.11.16, and tell us (Copy details below).", "Der Stift wie in SculptForge 0.11.15 und früher: Striche bewegen sich, ohne auf den Druck jedes "
     "Stiftabtastwerts zu warten, und ein vom System verlorener Druckabtastwert wird nicht gehalten. "
     "Nur aktivieren, wenn sich der Druck mit deinem Tablett seit 0.11.16 verschlechtert hat, und uns "
     "mitteilen (Details unten kopieren)."},
    {"Copies the lines above for a bug report about the pen: the SDL version, the display system, how SculptForge was installed and the pen's events.", "Kopiert die obigen Zeilen für einen Fehlerbericht über den Stift: die SDL-Version, das "
     "Anzeigesystem, wie SculptForge installiert wurde und die Stiftereignisse."},
    {"Running through XWayland. If the pen's pressure is poor, start SculptForge with SDL_VIDEO_DRIVER=wayland to use Wayland directly.", "Wird über XWayland ausgeführt. Wenn der Stiftdruck mangelhaft ist, starte SculptForge mit "
     "SDL_VIDEO_DRIVER=wayland, um Wayland direkt zu nutzen."},
    {"Pressure curve (all brushes)", "Druckkurve (alle Pinsel)"},
    // --- UserGuide.cpp (tools/i18n/coverage.py) ---
    {"SculptForge is free and open source, and stays that way. If it helps your work, you can support its development.",
     "SculptForge ist kostenlos und quelloffen und bleibt es auch. Wenn es dir bei deiner Arbeit "
     "hilft, kannst du seine Entwicklung unterstützen."},
    {"Nothing in the guide matches \"%s\".", "Nichts im Handbuch entspricht \"%s\"."},
    // --- core/RadialMenu.cpp (tools/i18n/coverage.py) ---
    {"None", "Keine"},
    {"Middle mouse button", "Mittlere Maustaste"},
    {"Mouse back button", "Maus-Zurücktaste"},
    {"Mouse forward button", "Maus-Vorwärtstaste"},
    {"Pen lower button", "Untere Stifttaste"},
    {"Pen upper button", "Obere Stifttaste"},
    {"Pen third button", "Dritte Stifttaste"},
    {"Right mouse button", "Rechte Maustaste"},
    // --- PanelUvEditor.cpp (tools/i18n/coverage.py) ---
    {" (folds)", " (Falten)"},
    {"%zu seam edges marked", "%zu Nahtkanten markiert"},
    {"%u islands  |  %zu selected  |  stretch %.3f%s  |  %.0f tx/u at %dK  |  %s",
     "%u Inseln  |  %zu ausgewählt  |  Dehnung %.3f%s  |  %.0f tx/u bei %dK  |  %s"},
    {"Density", "Dichte"},
    {"Edge", "Kante"},
    {"Face", "Fläche"},
    {"Island", "Insel"},
    {"Islands", "Inseln"},
    {"No Image", "Kein Bild"},
    {"Plain", "Einfach"},
    {"Selected", "Ausgewählt"},
    {"Stretch", "Dehnung"},
    {"Texel Density", "Texeldichte"},
    {"Trim Sheet", "Trim-Sheet"},
    {"Has UVs", "Hat UVs"},
    {"No UVs", "Keine UVs"},
    {"Redo Parts with UVs", "Teile mit UVs neu machen"},
    {"Unwrap all Parts", "Alle Teile abwickeln"},
    {"Unwrap all Parts (%d)", "Alle Teile abwickeln (%d)"},
    {"Unwrap all Parts also unwraps the Parts that have UVs already.", "Alle Teile abwickeln wickelt auch die Teile ab, die schon UVs haben."},
    {"Unwrap every Part that has no UVs, hidden ones too, with the chosen method (Redo Parts with UVs: every Part). One undo step. Runs in the background (Cancel under the view stops it, and no UVs change).", "Wickelt jedes Teil ohne UVs ab, auch ausgeblendete, mit der gewählten Methode (Teile mit UVs neu machen: alle). Ein Rückgängig-Schritt. Läuft im Hintergrund (Abbrechen unter der Ansicht stoppt es, und keine UVs ändern sich)."},
    {"Unwrap Selected", "Ausgewählte abwickeln"},
    // --- Brush palette (tools/i18n/coverage.py) ---
    {"Filter brushes", "Pinsel filtern"},
    {"Alphas", "Alphas"},
    {"Built-in", "Integriert"},
    {"Custom", "Benutzerdefiniert"},
    {"Custom brushes", "Benutzerdefinierte Pinsel"},
    {"Larger brush by 1 px", "Größerer Pinsel um 1 px"},
    {"Smaller brush by 1 px", "Kleinerer Pinsel um 1 px"},
    {"On", "Ein"},
    {"Use global", "Global verwenden"},
    {"Reset Brush to Default", "Pinsel auf Standard zurücksetzen"},
    {"Save Brush Settings", "Pinseleinstellungen speichern"},
    {"Sort: Recent", "Sortierung: Zuletzt verwendet"},
    {"Stamp rotation", "Stempeldrehung"},
    {"Vector displacement", "Vektor-Displacement"},
    {"World Size", "Weltgröße"},
    // Live mode (PanelAiLink.cpp)
    {"\"%s\" on this computer asks to sculpt in this window.", "\"%s\" auf diesem Computer bittet darum, in diesem Fenster zu sculpten."},
    {"%d steps", "%d Schritte"},
    {"%s wants to run:", "%s möchte Folgendes ausführen:"},
    {"AI connected: ", "AI verbunden: "},
    {"AI connected: %s", "AI verbunden: %s"},
    {"AI connection declined", "AI-Verbindung abgelehnt"},
    {"AI connection request timed out", "AI-Verbindungsanfrage abgelaufen"},
    {"AI step declined", "AI-Schritt abgelehnt"},
    {"AI tool reconnected: ", "AI-Werkzeug wieder verbunden: "},
    {"AI tool asks again before this step", "AI-Werkzeug fragt vor diesem Schritt wieder nach"},
    {"Allowed for this session: %s", "Für diese Sitzung erlaubt: %s"},
    {"Ask again before each of these steps.", "Vor jedem dieser Schritte wieder nachfragen."},
    {"Allow for this session", "Für diese Sitzung erlauben"},
    {"Don't ask again until it disconnects: %s. Revoke it in the AI connected badge.", "Bis zur Trennung nicht mehr fragen: %s. Du kannst es im Badge \"AI verbunden\" widerrufen."},
    {"Start a new scene over unsaved changes", "Neue Szene trotz ungespeicherter Änderungen starten"},
    {"Recover AI-replaced scene", "Durch AI ersetzte Szene wiederherstellen"},
    {"Previous scene kept (File menu)", "Szene gesichert (Menü Datei)"},
    {"No AI-replaced scene to recover", "Keine durch AI ersetzte Szene zum Wiederherstellen"},
    {"AI-replaced scene recovered: save it to keep it", "Durch AI ersetzte Szene wiederhergestellt: Speichere sie, um sie zu behalten"},
    {"Open the scene an AI tool replaced while you had allowed that for the session (the last 3 are kept in the settings folder).", "Öffnet die Szene, die ein AI-Werkzeug ersetzt hat, während du das für die Sitzung erlaubt hattest (die letzten 3 werden im Einstellungsordner aufbewahrt)."},
    {"AI tool disconnected", "AI-Werkzeug getrennt"},
    {"AI tools can ask to control this window (Preferences > AI)", "AI-Werkzeuge können anfragen, dieses Fenster zu steuern (Voreinstellungen > AI)"},
    {"AI tools can't control this window", "AI-Werkzeuge können dieses Fenster nicht steuern"},
    {"Allow once", "Einmal erlauben"},
    {"Allow this AI step?", "Diesen AI-Schritt erlauben?"},
    {"Approve", "Genehmigen"},
    {"Deny", "Ablehnen"},
    {"Disconnect AI tool", "AI-Werkzeug trennen"},
    {"Disconnect", "Trennen"},
    {"It can run SculptForge's commands and see the viewport; what it sees goes to that tool's AI service. Every step is in Undo. Files outside the project, scripts and the network ask you first.", "Es kann die Befehle von SculptForge ausführen und das Ansichtsfenster sehen; was es sieht, geht "
     "an den AI-Dienst dieses Werkzeugs. Jeder Schritt ist in Rückgängig. Dateien außerhalb des "
     "Projekts, Skripte und das Netzwerk fragen dich zuerst nach."},
    {"Let AI tools control this window", "KI-Werkzeuge steuern Fenster"},
    {"Let an AI tool control this window?", "Einem AI-Werkzeug erlauben, dieses Fenster zu steuern?"},
    {"Live mode can't start: ", "Live-Modus kann nicht starten: "},
    {"Live mode: an AI tool on this computer (sculptforge-cli --mcp --attach) can ask to sculpt in this window while you watch. You approve each connection; files outside the project, scripts and the network ask first. Nothing listens on the network.", "Live-Modus: Ein AI-Werkzeug auf diesem Computer (sculptforge-cli --mcp --attach) kann anfragen, "
     "in diesem Fenster zu sculpten, während du zusiehst. Du genehmigst jede Verbindung; Dateien "
     "außerhalb des Projekts, Skripte und das Netzwerk fragen zuerst nach. Nichts lauscht im Netzwerk."},
    {"Stop the AI tool controlling this window now (its steps stay in Undo).", "Stoppe das AI-Werkzeug, das dieses Fenster steuert, jetzt (seine Schritte bleiben in Rückgängig)."},
    {"Stop the AI tool now. Its steps stay in Undo.", "Stoppe das AI-Werkzeug jetzt. Seine Schritte bleiben in Rückgängig."},
    {"Your AI tool asks: ", "Dein AI-Werkzeug fragt: "},
    // The in-app guide (Help > Connect an AI tool, PanelConnectAi.cpp) and its dialogs, in the guide's words
    {"1. Pick your tool", "1. Wähle dein Werkzeug"},
    {"2. Let it work in this window", "2. Lass es in diesem Fenster arbeiten"},
    {"3. What happens next", "3. Was als Nächstes passiert"},
    {"Add this to its configuration file (Settings > Developer > Edit Config), then restart Claude Desktop.", "Füge dies zu dessen Konfigurationsdatei hinzu (Einstellungen > Entwickler > Konfiguration "
     "bearbeiten), starte dann Claude Desktop neu."},
    {"An AI tool on this computer can ask to work in this window while you watch. You approve it with a 6-digit code. Every step lands in Undo. Files outside the project, scripts and the network ask you first. What it sees goes to that tool's AI service. Nothing listens on the network. To set up your tool: Help > Connect an AI tool.", "Ein AI-Werkzeug auf diesem Computer kann anfragen, in diesem Fenster zu arbeiten, während du "
     "zusiehst. Du genehmigst es mit einem 6-stelligen Code. Jeder Schritt landet in Rückgängig. "
     "Dateien außerhalb des Projekts, Skripte und das Netzwerk fragen dich zuerst nach. Was es sieht, "
     "geht an den AI-Dienst dieses Werkzeugs. Nichts lauscht im Netzwerk. So richtest du dein "
     "Werkzeug ein: Hilfe > AI-Werkzeug verbinden."},
    {"Approval lasts until it disconnects. Every step lands in Undo. Files outside the project, scripts and the network ask you first. What it sees goes to that tool's AI service.", "Die Genehmigung dauert an, bis die Verbindung getrennt wird. Jeder Schritt landet in "
     "Rückgängig. Dateien außerhalb des Projekts, Skripte und das Netzwerk fragen dich zuerst nach. "
     "Was es sieht, geht an den AI-Dienst dieses Werkzeugs."},
    {"Ask your AI tool for something (below). SculptForge shows a 6-digit code: click Approve, or tell the AI the code.", "Bitte dein AI-Werkzeug um etwas (unten). SculptForge zeigt einen 6-stelligen Code an: Klicke "
     "auf Genehmigen oder nenne der AI den Code."},
    {"Block out a creature head with horns for me to sculpt.", "Erstelle ein Grobmodell eines Kreaturenkopfes mit Hörnern, an dem ich sculpten kann."},
    {"Click Approve, or tell your AI tool this code:", "Klicke auf Genehmigen oder nenne deinem AI-Werkzeug diesen Code:"},
    {"Every step lands in Undo as \"AI: ...\", so you can step back.", "Jeder Schritt landet in Rückgängig als \"AI: ...\", sodass du zurückgehen kannst."},
    {"It asks you first before files outside the project, scripts and the network.", "Es fragt dich zuerst vor Dateien außerhalb des Projekts, Skripten und dem Netzwerk."},
    {"It sees the viewport; what it sees goes to that tool's AI service.", "Es sieht das Ansichtsfenster; was es sieht, geht an den AI-Dienst dieses Werkzeugs."},
    {"Look at my model from all sides and tell me what to fix.", "Sieh dir mein Modell von allen Seiten an und sag mir, was zu korrigieren ist."},
    {"Make three rock variations I can refine.", "Erstelle drei Felsvariationen, die ich verfeinern kann."},
    {"On: your AI tool can ask to connect.", "Ein: Dein AI-Werkzeug kann eine Verbindung anfragen."},
    {"Plans and sign-in", "Pläne und Anmeldung"},
    {"Teach me: walk me through sculpting an ear, step by step.", "Bring es mir bei: Führe mich Schritt für Schritt durch das Sculpten eines Ohrs."},
    {"The AI blocks out a starting point and shows you options; you do the art.", "Die AI erstellt einen groben Ausgangspunkt und zeigt dir Optionen; du machst die Kunst."},
    {"Try asking", "Versuche zu fragen"},
    {"While it works, the AI connected badge sits at the bottom right. Disconnect stops it.", "Während der Arbeit steht das Badge für verbundene KI unten rechts. Trennen stoppt es."},

    // --- Help > Connect an AI tool (PanelConnectAi.cpp, ConnectAi.cpp) ---
    {"Add to Cursor's global MCP file (or .cursor/mcp.json in a project).",
     "Zu Cursors globaler MCP-Datei hinzufügen (oder .cursor/mcp.json in einem Projekt)."},
    {"Add to Kiro's user MCP file.",
     "Zu Kiros Benutzer-MCP-Datei hinzufügen."},
    {"Add to Rovo Dev's MCP file (acli rovodev mcp opens it).",
     "Zu Rovo Devs MCP-Datei hinzufügen (acli rovodev mcp öffnet sie)."},
    {"Add to Zed's settings file (command palette: zed: open settings file).",
     "Zu Zeds Einstellungsdatei hinzufügen (Befehlspalette: zed: open settings file)."},
    {"Add to opencode.json.",
     "Zu opencode.json hinzufügen."},
    {"Add to the global MCP file, then use it from Copilot Chat in Agent mode.",
     "Zur globalen MCP-Datei hinzufügen, dann aus Copilot Chat im Agent-Modus verwenden."},
    {"Add to:",
     "Hinzufügen zu:"},
    {"Add under extensions in Goose's configuration file (or goose configure > Add Extension > Command-Line Extension).",
     "Unter extensions in Gooses Konfigurationsdatei hinzufügen (oder goose configure > Add Extension "
     "> Command-Line Extension)."},
    {"Claude Code uses your Pro, Max or Ultra plan when you sign in with your Claude account. If ANTHROPIC_API_KEY is set, it uses that key and API billing instead.",
     "Claude Code nutzt deinen Pro-, Max- oder Ultra-Tarif, wenn du dich mit deinem Claude-Konto "
     "anmeldest. Ist ANTHROPIC_API_KEY gesetzt, wird stattdessen dieser Schlüssel mit API-Abrechnung "
     "verwendet."},
    {"Claude on the web and on phones can't start programs on your computer: use Claude Desktop or Claude Code.",
     "Claude im Web und auf Smartphones kann keine Programme auf deinem Computer starten: Verwende "
     "Claude Desktop oder Claude Code."},
    {"Connect an AI tool",
     "KI-Werkzeug verbinden"},
    {"Connect an AI tool...",
     "KI-Werkzeug verbinden..."},
    {"Copied to the clipboard",
     "In die Zwischenablage kopiert"},
    {"Fields:",
     "Felder:"},
    {"For Gemini Code Assist Standard or Enterprise, or a Gemini API key. Run once in a terminal.",
     "Für Gemini Code Assist Standard oder Enterprise oder einen Gemini-API-Schlüssel. Einmal im "
     "Terminal ausführen."},
    {"Google's CLI for personal Google accounts (free, Google AI Pro and Ultra). Add this to its MCP file, then sign in with Google.",
     "Googles CLI für persönliche Google-Konten (kostenlos, Google AI Pro und Ultra). Zu dessen "
     "MCP-Datei hinzufügen, dann mit Google anmelden."},
    {"In a terminal:",
     "In einem Terminal:"},
    {"Other tools",
     "Andere Werkzeuge"},
    {"Program tab > Install > Edit mcp.json, then paste this.",
     "Programm-Tab > Install > Edit mcp.json, dann dies einfügen."},
    {"Rovo in Atlassian's web apps only takes public HTTPS servers added by an admin: use Rovo Dev CLI.",
     "Rovo in Atlassians Web-Apps akzeptiert nur von Administratoren hinzugefügte öffentliche "
     "HTTPS-Server: Rovo Dev CLI verwenden."},
    {"Run once in a terminal (Cline CLI), or paste into Cline's MCP settings (MCP Servers > Configure).",
     "Einmal in einem Terminal ausführen (Cline CLI) oder in Clines MCP-Einstellungen einfügen (MCP "
     "Servers > Configure)."},
    {"Run once in a terminal, or add to the user MCP file.",
     "Einmal in einem Terminal ausführen oder zur Benutzer-MCP-Datei hinzufügen."},
    {"Run once in a terminal, or open the command MCP: Open User Configuration and add the entry.",
     "Einmal in einem Terminal ausführen oder den Befehl MCP: Open User Configuration öffnen und den "
     "Eintrag hinzufügen."},
    {"Run once in a terminal, then choose Sign in with ChatGPT when Codex starts.",
     "Einmal in einem Terminal ausführen, dann beim Start von Codex Sign in with ChatGPT wählen."},
    {"Run once in a terminal.",
     "Einmal in einem Terminal ausführen."},
    {"Run once in a terminal; it signs in with your Claude plan.",
     "Einmal in einem Terminal ausführen; meldet sich mit deinem Claude-Abo an."},
    {"Save as a file in your workspace's .continue/mcpServers folder; tools work in agent mode.",
     "Als Datei im Ordner .continue/mcpServers deines Arbeitsbereichs speichern; Werkzeuge "
     "funktionieren im Agent-Modus."},
    {"Settings > Agents > MCP servers > Add, then paste this.",
     "Einstellungen > Agents > MCP servers > Add, dann dies einfügen."},
    {"Settings > MCP Servers > +, then fill in these fields.",
     "Einstellungen > MCP Servers > +, dann diese Felder ausfüllen."},
    {"Settings > Tools > AI Assistant > Model Context Protocol (MCP): Add, choose STDIO and paste this.",
     "Einstellungen > Tools > AI Assistant > Model Context Protocol (MCP): Add wählen, STDIO "
     "auswählen und dies einfügen."},
    {"Since June 2026 personal Google accounts (free, Google AI Pro, Google AI Ultra) use Antigravity CLI; Gemini CLI is for Gemini Code Assist and API keys.",
     "Seit Juni 2026 nutzen persönliche Google-Konten (kostenlos, Google AI Pro, Google AI Ultra) die "
     "Antigravity CLI; die Gemini CLI ist für Gemini Code Assist und API-Schlüssel."},
    {"The ChatGPT app only connects to remote (HTTPS) servers, and SculptForge doesn't run one: nothing of yours listens on the network. Codex CLI runs on your computer and signs in with your ChatGPT plan.",
     "Die ChatGPT-App verbindet sich nur mit Remote-Servern (HTTPS), und SculptForge betreibt keinen: "
     "Nichts von dir lauscht im Netzwerk. Codex CLI läuft auf deinem Computer und meldet sich mit "
     "deinem ChatGPT-Abo an."},
    {"The Grok app (web, phone, X) can't reach programs on your computer, only public HTTPS servers: use Grok Build. xAI's documentation doesn't say which plans Grok Build's sign-in includes; it also takes an xAI API key.",
     "Die Grok-App (Web, Handy, X) erreicht keine Programme auf deinem Computer, nur öffentliche "
     "HTTPS-Server: Nutze Grok Build. Die xAI-Dokumentation sagt nicht, welche Tarife die Anmeldung "
     "von Grok Build einschließt; es akzeptiert auch einen xAI-API-Schlüssel."},
    {"Their documentation",
     "Deren Dokumentation"},
    {"Turn this off in Preferences > AI.",
     "In Voreinstellungen > AI deaktivieren."},
    {"Let an AI tool (Claude Code, Claude Desktop, Cursor and others) work in this window while you watch: pick your tool, copy its command, turn on live mode. The AI blocks out a starting point; you do the art. Nothing listens on the network.",
     "Lass ein KI-Werkzeug (Claude Code, Claude Desktop, Cursor und andere) in diesem Fenster "
     "arbeiten, während du zusiehst: Wähle dein Werkzeug, kopiere seinen Befehl, aktiviere den "
     "Live-Modus. Die KI blockt eine Ausgangsform; du machst die Kunst. Nichts lauscht im Netzwerk."},
    {"User guide: AI agents",
     "Benutzerhandbuch: KI-Agenten"},
    {"Your own agent in Python (uses the OpenAI API with an API key).",
     "Dein eigener Agent in Python (nutzt die OpenAI-API mit einem API-Schlüssel)."},
    {"Your own code with the OpenAI, Gemini or xAI API: sculptforge-cli --schema prints every tool as JSON (examples in the user guide, Scripting > AI agents).",
     "Eigener Code mit der OpenAI-, Gemini- oder xAI-API: sculptforge-cli --schema gibt jedes "
     "Werkzeug als JSON aus (Beispiele im Benutzerhandbuch, Scripting > AI agents)."},
    {"Your own code with the xAI API: sculptforge-cli --schema gives the tool definitions (examples in the user guide, Scripting > AI agents). API usage is billed by xAI.",
     "Eigener Code mit der xAI-API: sculptforge-cli --schema liefert die Werkzeugdefinitionen "
     "(Beispiele im Benutzerhandbuch, Scripting > AI agents). API-Nutzung wird von xAI abgerechnet."},
    {"xAI's coding agent (the grok command). Run once in a terminal; it signs in with your xAI account in the browser.",
     "Coding-Agent von xAI (der Befehl grok). Einmal in einem Terminal ausführen; meldet sich mit "
     "deinem xAI-Konto im Browser an."},
    // --- Studio controls: Preferences > AI (PanelAi.cpp, ai/Providers.cpp, core/ManagedPolicy.cpp) ---
    {"AI tools (MCP)", "KI-Werkzeuge (MCP)"},
    {"AI tools can't connect: your studio turned them off.", "KI-Werkzeuge können sich nicht verbinden: Dein Studio hat sie deaktiviert."},
    {"AI tools may use only the kinds of command your studio allows.", "KI-Werkzeuge dürfen nur Befehlsarten verwenden, die dein Studio erlaubt."},
    {"AI tools work on their own scene; your studio doesn't let them control this window.", "KI-Werkzeuge arbeiten an ihrer eigenen Szene; dein Studio erlaubt ihnen nicht, dieses Fenster "
     "zu steuern."},
    {"API key", "API-Schlüssel"},
    {"Tier", "Stufe"},
    {"Off until you add your own key: hyper3d.ai > API dashboard (a Creator plan or higher).", "Aus, bis du deinen eigenen Schlüssel hinzufügst: hyper3d.ai > API dashboard (ein Creator-Tarif "
     "oder höher)."},
    {"Using your key from the system keychain.", "Verwendet deinen Schlüssel aus dem System-Schlüsselbund."},
    {"Sends your image or description to Hyper3D (api.hyper3d.com), which builds the model. Each generation is billed to your Hyper3D account. Basic API access covers Extreme Low and Low.", "Sendet dein Bild oder deine Beschreibung an Hyper3D (api.hyper3d.com), das das Modell erstellt. "
     "Jede Erstellung wird über dein Hyper3D-Konto abgerechnet. Basis-API-Zugriff deckt Extreme Low "
     "und Low ab."},
    {"Audit log", "Audit-Protokoll"},
    {"Connecting...", "Verbinden..."},
    {"Copy code", "Code kopieren"},
    {"Copy path", "Pfad kopieren"},
    {"Endpoint", "Endpunkt"},
    {"Every AI action (AI tools, AI Brush, Generate 3D) is recorded on this computer: time, tool, command and settings, never your artwork or keys.", "Jede KI-Aktion (KI-Werkzeuge, AI Brush, Generate 3D) wird auf diesem Computer aufgezeichnet: "
     "Zeit, Werkzeug, Befehl und Einstellungen, niemals deine Kunstwerke oder Schlüssel."},
    {"Find models", "Modelle suchen"},
    {"In your browser, sign in and enter this code:", "Melde dich in deinem Browser an und gib diesen Code ein:"},
    {"Managed by", "Verwaltet von"},
    {"Managed by your studio", "Von deinem Studio verwaltet"},
    {"Model", "Modell"},
    {"Open the sign-in page", "Anmeldeseite öffnen"},
    {"Provider", "Anbieter"},
    {"Requests go only to the endpoint above. Keys are kept in your system keychain (never in a settings file); leave empty to use the environment (ANTHROPIC_API_KEY, OPENAI_API_KEY). For private, offline use, pick Ollama or LM Studio.", "Anfragen gehen nur an den obigen Endpunkt. Schlüssel liegen in der Schlüsselverwaltung deines "
     "Systems (nie in einer Einstellungsdatei); leer lassen, um die Umgebung zu verwenden "
     "(ANTHROPIC_API_KEY, OPENAI_API_KEY). Für private Offline-Nutzung wähle Ollama oder LM Studio."},
    {"Saved in your system keychain.", "In deinem System-Schlüsselbund gespeichert."},
    {"SculptForge has no telemetry: nothing about you or your work is collected.", "SculptForge hat keine Telemetrie: Es werden keine Daten über dich oder deine Arbeit erfasst."},
    {"Sign in with your studio account", "Mit Studio-Konto anmelden"},
    {"Signed in as", "Angemeldet als"},
    {"Signed out of your studio account", "Von deinem Studio-Konto abgemeldet"},
    {"Signs in through your studio's own login page in your browser. Nothing on this computer listens for it; the sign-in is kept in your system keychain.", "Meldet sich über die studioeigene Anmeldeseite in deinem Browser an. Nichts auf diesem Computer "
     "lauscht darauf; die Anmeldung wird in deinem System-Schlüsselbund aufbewahrt."},
    {"Studio sign-in", "Studio-Anmeldung"},
    {"The studio policy can't be used, so AI, network features and AI tools are off:", "Die Studio-Richtlinie kann nicht verwendet werden, daher sind KI, Netzwerkfunktionen und "
     "KI-Werkzeuge aus:"},
    {"Uses your studio sign-in (Preferences > AI > Studio sign-in)", "Verwendet deine Studio-Anmeldung (Voreinstellungen > AI > Studio-Anmeldung)"},
    {"Using the key from the environment.", "Verwendet den Schlüssel aus der Umgebung."},
    {"Your studio requires the sign-in for AI features.", "Dein Studio erfordert die Anmeldung für KI-Funktionen."},
    {"Free - no account or key", "Kostenlos - kein Konto oder Schlüssel"},
    {"Anthropic (Claude)", "Anthropic (Claude)"},
    {"OpenAI", "OpenAI"},
    {"Ollama (this computer)", "Ollama (dieser Computer)"},
    {"LM Studio (this computer)", "LM Studio (dieser Computer)"},
    {"vLLM server", "vLLM-Server"},
    {"llama.cpp server", "llama.cpp-Server"},
    {"LiteLLM proxy (studio gateway)", "LiteLLM-Proxy (Studio-Gateway)"},
    {"OpenRouter", "OpenRouter"},
    {"Other OpenAI-compatible server", "Anderer OpenAI-kompatibler Server"},
    {"An open model hosted by Pollinations.ai. Only your brush description and settings are sent.", "Ein offenes Modell, gehostet von Pollinations.ai. Nur deine Pinselbeschreibung und "
     "Einstellungen werden gesendet."},
    {"Your Anthropic API key (console.anthropic.com).", "Dein Anthropic-API-Schlüssel (console.anthropic.com)."},
    {"Your OpenAI API key (platform.openai.com); then Find models.", "Dein OpenAI-API-Schlüssel (platform.openai.com); danach Modelle suchen."},
    {"Private: the model runs on this computer. No key.", "Privat: Das Modell läuft auf diesem Computer. Kein Schlüssel."},
    {"Private: start LM Studio's server (Developer tab), then Find models. No key.", "Privat: Starte den Server von LM Studio (Developer-Tab), dann Modelle suchen. Kein Schlüssel."},
    {"A vLLM server (vllm serve <model>): this computer or a GPU server at your studio.", "Ein vLLM-Server (vllm serve <model>): Dieser Computer oder ein GPU-Server in deinem Studio."},
    {"llama-server -m model.gguf: this computer or a server at your studio. No key.", "llama-server -m model.gguf: Dieser Computer oder ein Server in deinem Studio. Kein Schlüssel."},
    {"Your studio's gateway: one address for every model your studio allows (Bedrock, Vertex AI, Azure OpenAI and others behind it). A virtual key, or your studio sign-in.", "Das Gateway deines Studios: Eine Adresse für jedes Modell, das dein Studio erlaubt (Bedrock, "
     "Vertex AI, Azure OpenAI und andere dahinter). Ein virtueller Schlüssel oder deine "
     "Studio-Anmeldung."},
    {"Many models through one key (openrouter.ai/keys).", "Viele Modelle über einen Schlüssel (openrouter.ai/keys)."},
    {"Any server with an OpenAI-style /v1/chat/completions endpoint.", "Jeder Server mit einem OpenAI-artigen /v1/chat/completions-Endpunkt."},
    {"Your studio's policy doesn't allow AI requests to this address", "Die Richtlinie deines Studios erlaubt keine KI-Anfragen an diese Adresse"},
    {"AI features are turned off by your studio's policy", "KI-Funktionen sind durch die Richtlinie deines Studios deaktiviert"},
    {"Rate limited to a request every few seconds; if it can't be reached, a running Ollama is used instead.", "Ratenbegrenzt auf eine Anfrage alle paar Sekunden; falls nicht erreichbar, wird stattdessen ein "
     "laufendes Ollama verwendet."},
    {"Your studio doesn't allow this provider: pick another", "Dein Studio erlaubt diesen Anbieter nicht: Wähle einen anderen"},
    // Review fixes (fix/review-voidart-2)
    {"Ctrl+Z brings them back.", "Ctrl+Z stellt sie wieder her."},
    {"Remove Levels Above", "Stufen darüber entfernen"},
    {"Remove Levels Below", "Stufen darunter entfernen"},
    {"Delete view", "Ansicht löschen"},
    {"Destructive: four times the polygons as one plain mesh, with no lower levels to step back to. On a Part with subdivision levels it removes them (it asks first; Ctrl+Z brings them back). To keep levels, use Add Level instead.", "Destruktiv: Vierfache Polygonanzahl als einzelnes einfaches Netz, ohne untere Stufen zum "
     "Zurückkehren. Bei einem Teil mit Unterteilungsstufen werden diese entfernt (fragt vorher nach; "
     "Ctrl+Z stellt sie wieder her). Um Stufen zu behalten, verwende stattdessen Stufe hinzufügen."},
    {"Don't ask again", "Nicht wieder fragen"},
    {"Dynamic needs one plain mesh: Freeze keeps the level shown and removes the others (Ctrl+Z brings them back).", "Dynamic benötigt ein einzelnes einfaches Netz: Einfrieren behält die angezeigte Stufe und "
     "entfernt die anderen (Ctrl+Z stellt sie wieder her)."},
    {"Extract makes a shell from the masked area: mask it first (Ctrl+drag on the model).", "Extrahieren erzeugt eine Hülle aus dem maskierten Bereich: Zuerst maskieren (Ctrl+Ziehen auf "
     "dem Modell)."},
    {"Forget this saved view.", "Diese gespeicherte Ansicht verwerfen."},
    {"Freeze Levels + Dynamic", "Stufen einfrieren + Dynamic"},
    {"Freeze Levels and Turn On Dynamic", "Stufen einfrieren, Dynamic an"},
    {"Go back to the view saved or restored last (View > Views).", "Zur zuletzt gespeicherten oder wiederhergestellten Ansicht zurückkehren (Ansicht > Ansichten)."},
    {"Go to this saved view (Numpad 0 goes to the last one used).", "Zu dieser gespeicherten Ansicht wechseln (Nummernblock 0 wechselt zur zuletzt verwendeten)."},
    {"How dark masked areas show (also in Preferences > Interface).", "Wie dunkel maskierte Bereiche angezeigt werden (auch in Voreinstellungen > Benutzeroberfläche)."},
    {"How dark masked areas show: 0 = not at all, 1 = nearly black. The default keeps the form readable under the mask.", "Wie dunkel maskierte Bereiche angezeigt werden: 0 = gar nicht, 1 = fast schwarz. Der Standard "
     "hält die Form unter der Maske lesbar."},
    {"Keep the subdivision level shown as a plain mesh, delete the other levels and turn Dynamic on (one undo step for the levels: Ctrl+Z brings them back).", "Die angezeigte Unterteilungsstufe als einfaches Netz behalten, die anderen Stufen löschen und "
     "Dynamic aktivieren (ein Rückgängig-Schritt für die Stufen: Ctrl+Z stellt sie wieder her)."},
    {"Mask Darkness", "Maskendunkelheit"},
    {"Mask Darkness %.2f", "Maskendunkelheit %.2f"},
    {"Mask colour", "Maskenfarbe"},
    {"The colour masked areas show. Reset goes back to the default: the model's own colours, darkened.", "Die Farbe, in der maskierte Bereiche dargestellt werden. Zurücksetzen kehrt zum Standard "
     "zurück: Die eigenen Farben des Modells, abgedunkelt."},
    {"Mask darkness", "Maskendunkelheit"},
    {"Mask darkness %.2f", "Maskendunkelheit %.2f"},
    {"Mask first (Ctrl+drag)", "Zuerst maskieren (Ctrl+Ziehen)"},
    {"Non-destructive: add a subdivision level: four times the polygons, and the lower levels are kept, so you can step down to shape big forms and back up to the detail. Quads stay quads (Catmull-Clark). Smooth off divides without smoothing.", "Nicht-destruktiv: Eine Unterteilungsstufe hinzufügen: Vierfache Polygonanzahl, und die unteren "
     "Stufen bleiben erhalten, sodass du herabsteigen kannst, um große Formen zu gestalten, und "
     "wieder hinauf zu den Details. Quads bleiben Quads (Catmull-Clark). Glätten aus unterteilt ohne "
     "Glättung."},
    {"Remember this camera as a named view (View > Views; the name field names it). Saved with the project.", "Diese Kamera als benannte Ansicht merken (Ansicht > Ansichten; das Namensfeld benennt sie). "
     "Wird mit dem Projekt gespeichert."},
    {"Restore View", "Ansicht wiederherstellen"},
    {"Save View", "Ansicht speichern"},
    {"Saved view", "Gespeicherte Ansicht"},
    {"This Part has %d subdivision levels (%s).", "Dieses Teil hat %d Unterteilungsstufen (%s)."},
    {"This removes your %d subdivision levels. Undo brings them back.", "Dies entfernt deine %d Unterteilungsstufen. Rückgängig stellt sie wieder her."},
    {"Views", "Ansichten"},
    {"name (optional)", "Name (optional)"},
    // --- Preferences > AI and live mode's confirm reasons (fix/i18n-ai-prefs) ---
    {"AI Brush and Generate 3D. Off: they are hidden and SculptForge makes no AI network calls.",
     "AI Brush und Generate 3D. Aus: Sie werden ausgeblendet und SculptForge führt keine "
     "KI-Netzwerkaufrufe durch."},
    {"AI services & privacy",
     "KI-Dienste & Datenschutz"},
    {"Set by this computer (SF_AI or --no-ai).",
     "Von diesem Computer festgelegt (SF_AI oder --no-ai)."},
    {"Your art is never uploaded or used for training. AI features run only when you use them and can be turned off.",
     "Deine Kunst wird niemals hochgeladen oder für Training verwendet. KI-Funktionen laufen nur, "
     "wenn du sie verwendest, und können abgeschaltet werden."},
    {"Hugging Face token (hf_...)",
     "Hugging-Face-Token (hf_...)"},
    {"Connects to the network",
     "Verbindet mit dem Netzwerk"},
    {"Runs a macro or script",
     "Führt ein Makro oder Skript aus"},
    {"Runs outside programs (splat training)",
     "Führt externe Programme aus (Splat-Training)"},
    {"Deletes a file from your library",
     "Löscht eine Datei aus deiner Bibliothek"},
    {"Writes a program or settings file: %s",
     "Schreibt eine Programm- oder Einstellungsdatei: %s"},
    {"Overwrites %s",
     "Überschreibt %s"},
    {"Writes %s (outside the project folder and the files you picked)",
     "Schreibt %s (außerhalb des Projektordners und der ausgewählten Dateien)"},
    {"Reads %s (outside the project folder and the files you picked)",
     "Liest %s (außerhalb des Projektordners und der ausgewählten Dateien)"},
    {"Saves over the project",
     "Überschreibt das Projekt"},
    {"Replaces the scene: your unsaved changes would be lost",
     "Ersetzt die Szene: Deine ungespeicherten Änderungen gehen verloren"},
    // --- Labels that were shown without tr() until 11-06 (coverage.py --raw-check), Generate 3D first ---
    {"Hyper3D Rodin (direct) - paid, your key", "Hyper3D Rodin (direkt) - kostenpflichtig, dein Schlüssel"},
    {"Gen-2.5 Extreme Low (fastest)", "Gen-2.5 Extreme Low (am schnellsten)"},
    {"Gen-2.5 Extreme High (more credits)", "Gen-2.5 Extreme High (mehr Credits)"},
    {"Hide the Parts in %s", "Teile in %s ausblenden"},
    {"Show the Parts in %s", "Teile in %s einblenden"},
    {"%d frames, %.1f s",
     "%d Frames, %.1f s"},
    {"%s  connected",
     "%s  verbunden"},
    {"%s: not seen for %.0f s",
     "%s: seit %.0f s nicht gesehen"},
    {"Fill Layer",
     "Füllebene"},
    {"Filter alphas",
     "Alphas filtern"},
    {"Search looks",
     "Looks suchen"},
    {"Add to favourites",
     "Zu Favoriten hinzufügen"},
    {"Remove from favourites",
     "Aus Favoriten entfernen"},
    {"No look matches \"%s\"",
     "Kein Look entspricht \"%s\""},
    {"Favourites",
     "Favoriten"},
    {"Basics",
     "Grundformen"},
    {"Scales",
     "Schuppen"},
    {"Fabric & Leather",
     "Stoff & Leder"},
    {"Hard Surface",
     "Harte Oberflächen"},
    {"Nature",
     "Natur"},
    {"Ornament",
     "Ornamente"},
    {"Symbols",
     "Symbole"},
    {"Roll Tiles",
     "Roll-Streifen"},
    {"Creature Skin",
     "Kreaturenhaut"},
    {"Clay & sculpt",
     "Ton & Skulptur"},
    {"Wax, gel & jade",
     "Wachs, Gel & Jade"},
    {"Ceramic & plastic",
     "Keramik & Kunststoff"},
    {"Metals",
     "Metalle"},
    {"Toon & ink",
     "Toon & Tusche"},
    {"Reading aids",
     "Lesehilfen"},
    {"Skin",
     "Haut"},
    {"Stylised",
     "Stilisiert"},
    {"Filter shortcuts and gestures",
     "Tastenkürzel und Gesten filtern"},
    {"New",
     "Neu"},
    {"Save now",
     "Jetzt speichern"},
    {"Sculpted before? Take the quick tour",
     "Schon mal modelliert? Mach die kurze Tour"},
    {"Search actions",
     "Aktionen suchen"},
    {"Search the guide (Ctrl+F)",
     "Handbuch durchsuchen (Ctrl+F)"},
    {"See memberships",
     "Mitgliedschaften ansehen"},
    {"Show library folder",
     "Bibliotheksordner anzeigen"},
    {"Show me",
     "Zeig es mir"},
    {"Start from a head",
     "Mit einem Kopf beginnen"},
    {"Start the 10-minute lesson",
     "10-Minuten-Lektion starten"},
    {"Waiting for your phone...",
     "Warte auf dein Smartphone..."},
    {"  Designing brush%.*s",
     "  Pinsel wird entworfen%.*s"},
    {"%.1f%% of texels found no surface: raise Front / Rear",
     "%.1f%% der Texel fanden keine Oberfläche: Front / Rear erhöhen"},
    {"%.1f%% of the map found no surface: raise the search distance to Front %.1f%%, Rear %.1f%%",
     "%.1f%% der Map fand keine Oberfläche: Suchabstand auf Front %.1f%%, Rear %.1f%% erhöhen"},
    {"Auto distance: Front %.1f%%, Rear %.1f%%",
     "Automatischer Abstand: Front %.1f%%, Rear %.1f%%"},
    {"Bake Again with Suggested Distance",
     "Erneut mit vorgeschlagenem Abstand baken"},
    {"Some texels of the last bake found no surface because the search distance was too short. Turn Auto distance off, set Front and Rear to the distances that reach the high-poly for them, and bake again.",
     "Einige Texel des letzten Bakes fanden keine Oberfläche, da der Suchabstand zu gering war. "
     "Deaktiviere Automatischer Abstand, stelle Front und Rear auf die Abstände ein, die das "
     "High-Poly erreichen, und bake erneut."},
    {"%d commands",
     "%d Befehle"},
    {"%d items",
     "%d Elemente"},
    {"%dx%d in %.1f s from %zu tris",
     "%dx%d in %.1f s aus %zu Dreiecken"},
    {"%dx%d texture, %d layer",
     "%dx%d-Textur, %d Ebene"},
    {"%dx%d texture, %d layers",
     "%dx%d-Textur, %d Ebenen"},
    {"%s  -  %s unpacked",
     "%s  -  %s entpackt"},
    {"%s %zu branch",
     "%s %zu Zweig"},
    {"%s %zu branches",
     "%s %zu Zweige"},
    {"%s elapsed",
     "%s vergangen"},
    {"%s elapsed  -  %d photos",
     "%s vergangen  -  %d Fotos"},
    {"%s elapsed, about %s left",
     "%s vergangen, ca. %s verbleibend"},
    {"%s of memory free now (%s)",
     "%s Speicher jetzt frei (%s)"},
    {"%s on '%s'",
     "%s auf '%s'"},
    {"%s: %s, %s, %d%%\nClick: on / off. Right-click: blend and opacity.",
     "%s: %s, %s, %d%%\nKlick: Ein / Aus. Rechtsklick: Überblenden und Deckkraft."},
    {"%s: roughness %.2f, metallic %.0f",
     "%s: Rauheit %.2f, Metallisch %.0f"},
    {"Metal reflects its surroundings: it looks dark in a dark environment.", "Metall reflektiert seine Umgebung: In einer dunklen Umgebung sieht es dunkel aus."},
    {"%zu points, height %.3g, reach %.2f radii",
     "%zu Punkte, Höhe %.3g, Reichweite %.2f Radien"},
    {"%zu result",
     "%zu Ergebnis"},
    {"%zu results",
     "%zu Ergebnisse"},
    {"%zu results (best 50)",
     "%zu Ergebnisse (beste 50)"},
    {"%zu splats (SH %d)",
     "%zu Splats (SH %d)"},
    {"(contains)  Backspace: undo a letter  Enter: first match",
     "(enthält)  Rücktaste: Buchstabe rückgängig  Enter: erster Treffer"},
    {"(root selected)",
     "(Wurzel ausgewählt)"},
    {"(sphere %d selected)",
     "(Kugel %d ausgewählt)"},
    {"1. Install Ollama (or use your package manager, e.g. sudo pacman -S ollama):\n      curl -fsSL https://ollama.com/install.sh | sh\n2. Start it if needed:\n      sudo systemctl enable --now ollama\n3. Download the model:\n      ollama pull qwen3:4b-instruct\n4. Pick Ollama above, then Find models.",
     "1. Installiere Ollama (oder nutze deine Paketverwaltung, z. B. sudo pacman -S ollama):\n      "
     "curl -fsSL https://ollama.com/install.sh | sh\n2. Starte es bei Bedarf:\n      sudo systemctl "
     "enable --now ollama\n3. Lade das Modell herunter:\n      ollama pull qwen3:4b-instruct\n4. "
     "Wähle oben Ollama, dann Modelle suchen."},
    {"1. Install Ollama from ollama.com/download and drag it to Applications.\n2. Download the model (in Terminal):\n      ollama pull qwen3:4b-instruct\n3. Ollama runs in the menu bar. Pick Ollama above, then Find models.",
     "1. Installiere Ollama von ollama.com/download und ziehe es in Programme.\n2. Lade das Modell "
     "herunter (im Terminal):\n      ollama pull qwen3:4b-instruct\n3. Ollama läuft in der "
     "Menüleiste. Wähle oben Ollama, dann Modelle suchen."},
    {"1. Install Ollama from ollama.com/download, or in PowerShell:\n      winget install Ollama.Ollama\n2. Download the model (in PowerShell):\n      ollama pull qwen3:4b-instruct\n3. Ollama runs in the system tray. Pick Ollama above, then Find models.",
     "1. Installiere Ollama von ollama.com/download oder in PowerShell:\n      winget install "
     "Ollama.Ollama\n2. Lade das Modell herunter (in PowerShell):\n      ollama pull "
     "qwen3:4b-instruct\n3. Ollama läuft in der Taskleiste. Wähle oben Ollama, dann Modelle suchen."},
    {"A live display shows the frame rate, frame times (median, 95th, 99th percentile), how far the stroke trails the pointer, and memory. The result is saved as JSON beside a video of the run:",
     "Eine Live-Anzeige zeigt die Bildrate, Frame-Zeiten (Median, 95. und 99. Perzentil), wie weit "
     "der Strich dem Zeiger hinterherläuft, und Speicher. Das Ergebnis wird als JSON neben einem "
     "Video des Durchlaufs gespeichert:"},
    {"A neutral human head with clean quads and eye and mouth loops, ready for a portrait.",
     "Ein neutraler menschlicher Kopf mit sauberen Quads sowie Augen- und Mundschleifen, bereit für "
     "ein Porträt."},
    {"A two-second check of the GPU, the CPU and memory, so big scenes stay smooth. Once, then again only when the graphics card, its driver or SculptForge changes. Nothing leaves this computer.",
     "Eine zwei Sekunden dauernde Prüfung von GPU, CPU und Speicher, damit große Szenen flüssig "
     "bleiben. Einmalig, danach nur erneut, wenn sich Grafikkarte, Treiber oder SculptForge ändern. "
     "Nichts verlässt diesen Computer."},
    {"AI features:",
     "KI-Funktionen:"},
    {"AI provider",
     "KI-Anbieter"},
    {"About %d quads, then 1 subdivision level",
     "Etwa %d Quads, dann 1 Unterteilungsstufe"},
    {"Add a brush to the shelf",
     "Pinsel zur Leiste hinzufügen"},
    {"Ctrl held: the Ctrl brush (Ctrl+click a brush on the bottom shelf sets it). Click to pick a mask brush instead, and Ctrl masks again.",
     "Ctrl gehalten: der Ctrl-Pinsel (Ctrl+Klick auf einen Pinsel auf der unteren Leiste legt ihn "
     "fest). Klicke, um stattdessen einen Maskenpinsel zu wählen, und Ctrl maskiert wieder."},
    {"Shift+click: hold Shift to use it instead of Smooth. Ctrl+click: hold Ctrl to use it instead of the mask.",
     "Shift+Klick: Halte Shift, um es anstelle von Smooth zu verwenden. Ctrl+Klick: Halte Ctrl, um es "
     "anstelle der Maske zu verwenden."},
    {"Add to bottom shelf",
     "Zur unteren Leiste hinzufügen"},
    {"All tags",
     "Alle Tags"},
    {"All visible Parts",
     "Alle sichtbaren Teile"},
    {"Android Chrome says \"This site can't be reached\"\n(ERR_TOO_MANY_RETRIES)? Recent Chrome versions can\nblock every home-network address, even your router.\nUse Firefox on the phone instead and allow it to\nreach local devices when it asks.",
     "Android Chrome meldet \"Diese Website ist nicht erreichbar\"\n(ERR_TOO_MANY_RETRIES)? Neuere "
     "Chrome-Versionen können\njede Heimnetzwerkadresse blockieren, selbst deinen Router.\nVerwende "
     "stattdessen Firefox auf dem Telefon und erlaube\nden Zugriff auf lokale Geräte, wenn danach "
     "gefragt wird."},
    {"Any local model or script: {input} = image, {output} = .glb/.obj to write. See docs/generators.md.",
     "Jedes lokale Modell oder Skript: {input} = Bild, {output} = zu schreibendes .glb/.obj. Siehe "
     "docs/generators.md."},
    {"Append another Part first",
     "Zuerst ein weiteres Teil anhängen"},
    {"Auto",
     "Auto"},
    {"Back to automatic",
     "Zurück zu Automatisch"},
    {"Back to the tour",
     "Zurück zur Tour"},
    {"Background Preview (experimental): a big brush shows under the pen while it's still being worked out.",
     "Hintergrund-Vorschau (experimentell): Ein großer Pinsel wird unter dem Stift angezeigt, während "
     "er noch berechnet wird."},
    {"Backspace: undo a letter  Enter: first match",
     "Rücktaste: Buchstabe rückgängig  Enter: erster Treffer"},
    {"Baked: %s (%.1f s, exports with GLB / USD)",
     "Gebaked: %s (%.1f s, exportiert mit GLB / USD)"},
    {"Be the first: sculptforge.app/support.html",
     "Sei der Erste: sculptforge.app/support.html"},
    {"Benchmark results",
     "Benchmark-Ergebnisse"},
    {"Big meshes are faster now",
     "Große Netze sind jetzt schneller"},
    {"Block out a base mesh from connected spheres, then Make Mesh to sculpt it.",
     "Ein Basisnetz aus verbundenen Kugeln blocken, dann Netz erstellen, um es zu modellieren."},
    {"Branch from step %zu: %zu step, ending with \"%s\"\nClick to make it the active branch",
     "Zweig von Schritt %zu: %zu Schritt, endend mit \"%s\"\nKlicken, um ihn zum aktiven Zweig zu machen"},
    {"Branch from step %zu: %zu steps, ending with \"%s\"\nClick to make it the active branch",
     "Zweig von Schritt %zu: %zu Schritte, endend mit \"%s\"\nKlicken, um ihn zum aktiven Zweig zu machen"},
    {"Break-up %.2f",
     "Aufbrechen %.2f"},
    {"Bridge folder: %s",
     "Bridge-Ordner: %s"},
    {"Brush Lab",
     "Brush Lab"},
    {"Brush is a free, open-source Gaussian splat trainer (Apache-2.0) that runs on your graphics card - NVIDIA, AMD, Intel or Apple, no CUDA needed. SculptForge runs it as a separate program.",
     "Brush ist ein kostenloser Open-Source-Gaussian-Splat-Trainer (Apache-2.0), der auf deiner "
     "Grafikkarte läuft - NVIDIA, AMD, Intel oder Apple, kein CUDA erforderlich. SculptForge führt "
     "ihn als separates Programm aus."},
    {"Brushes",
     "Pinsel"},
    {"Brushes are data only (no code), shared under CC0. Installed brushes join your library.",
     "Pinsel sind reine Daten (kein Code), geteilt unter CC0. Installierte Pinsel werden deiner "
     "Bibliothek hinzugefügt."},
    {"Builds a whole model from the description with a generative 3D model, then makes it sculptable.",
     "Erstellt mit einem generativen 3D-Modell ein ganzes Modell aus der Beschreibung und macht es "
     "modellierbar."},
    {"Builds the whole model - limbs, face, back - from one picture with a reconstruction model, then makes it sculptable. Characters on a transparent background work best.",
     "Erstellt das gesamte Modell - Gliedmaßen, Gesicht, Rücken - aus einem Bild mit einem "
     "Rekonstruktionsmodell und macht es modellierbar. Charaktere auf transparentem Hintergrund "
     "funktionieren am besten."},
    {"Built with SDL 3 (zlib), Dear ImGui (MIT), GLM (MIT), stb (MIT/public domain), ufbx (MIT/public domain), xatlas (MIT), MikkTSpace (zlib), tinyexr (BSD-3-Clause), TweetNaCl (public domain), the Lucide icons (ISC), the Inter, JetBrains Mono and Noto Sans CJK typefaces (SIL OFL 1.1) and the MIT-licensed colours of the Forge Terminal look's schemes. Starter meshes: MakeHuman (CC0). Face template: ICT-FaceKit (MIT). Environments: Poly Haven (CC0). Quad Remesh follows Instant Meshes (BSD-3-Clause). The phone link uses QR Code generator (MIT), libdatachannel and libjuice (MPL-2.0), usrsctp (BSD-3-Clause) and Mbed TLS (Apache-2.0). Plugins run in Wasmtime (Apache-2.0 with LLVM exception) and scripts in CPython (PSF). Uses libcurl (curl license) where available.",
     "Erstellt mit SDL 3 (zlib), Dear ImGui (MIT), GLM (MIT), stb (MIT/Public Domain), ufbx "
     "(MIT/Public Domain), xatlas (MIT), MikkTSpace (zlib), tinyexr (BSD-3-Clause), TweetNaCl (Public "
     "Domain), den Lucide-Icons (ISC), den Schriftarten Inter, JetBrains Mono und Noto Sans CJK (SIL "
     "OFL 1.1) und den MIT-lizenzierten Farben der Schemas des Forge-Terminal-Looks. Starter-Netze: "
     "MakeHuman (CC0). Gesichtsvorlage: ICT-FaceKit (MIT). Umgebungen: Poly Haven (CC0). Quad Remesh "
     "folgt Instant Meshes (BSD-3-Clause). Die Telefonverbindung verwendet QR Code generator (MIT), "
     "libdatachannel und libjuice (MPL-2.0), usrsctp (BSD-3-Clause) und Mbed TLS (Apache-2.0). "
     "Plugins laufen in Wasmtime (Apache-2.0 mit LLVM-Ausnahme) und Skripte in CPython (PSF). "
     "Verwendet libcurl (curl-Lizenz), wo verfügbar."},
    {"Bust, full body, hand, foot, ear, eye, stylised and creature heads, torso and bevelled primitives: Library > Tool > Starter meshes.",
     "Büste, Ganzkörper, Hand, Fuß, Ohr, Auge, stilisierte Köpfe und Kreaturenköpfe, Torso und "
     "abgeflachte Grundkörper: Bibliothek > Werkzeug > Starter-Netze."},
    {"C over the model picks its colour",
     "C über dem Modell wählt seine Farbe"},
    {"C over the model picks its material",
     "C über dem Modell wählt sein Material"},
    {"COLMAP (BSD licence) works out where each photo was taken, which training needs. SculptForge runs it as a separate program.",
     "COLMAP (BSD-Lizenz) ermittelt, wo jedes Foto aufgenommen wurde, was das Training benötigt. "
     "SculptForge führt es als separates Programm aus."},
    {"Can't reach the brush gallery: %s",
     "Pinselgalerie kann nicht erreicht werden: %s"},
    {"Capture again",
     "Erneut aufnehmen"},
    {"Captures/%s",
     "Captures/%s"},
    {"Centre and scale to the sculpt",
     "Auf Skulptur zentrieren und skalieren"},
    {"Check that the gallery folder exists and has an index.json. Brushes you already installed keep working.",
     "Prüfe, ob der Galerieordner existiert und eine index.json enthält. Bereits installierte Pinsel "
     "funktionieren weiterhin."},
    {"Check your internet connection and try again. Brushes you already installed keep working.",
     "Prüfe deine Internetverbindung und versuche es erneut. Bereits installierte Pinsel "
     "funktionieren weiterhin."},
    {"Clay at 25, 60 and 120 px, Move, Smooth, a 240 px brush, then an orbit: the scene the website's table uses (same as sculptforge --benchmark %s)",
     "Clay bei 25, 60 und 120 px, Move, Smooth, ein 240-px-Pinsel, dann ein Orbit: Die Szene, die die "
     "Tabelle der Website verwendet (identisch mit sculptforge --benchmark %s)"},
    {"Clean floaters",
     "Schwebende Teile bereinigen"},
    {"Clear Base",
     "Basis löschen"},
    {"Clear chat",
     "Chat leeren"},
    {"Clear layer",
     "Ebene leeren"},
    {"Click %s.",
     "Klicke %s."},
    {"Click a level to inspect it in the viewport.",
     "Klicke auf eine Stufe, um sie im Viewport zu untersuchen."},
    {"ComfyUI - your server",
     "ComfyUI - dein Server"},
    {"Coming from:",
     "Herkunft:"},
    {"Community gallery (or a URL / folder for a studio mirror)",
     "Community-Galerie (oder URL / Ordner für einen Studio-Mirror)"},
    {"Connected (%s), no face for %.0f s",
     "Verbunden (%s), kein Gesicht seit %.0f s"},
    {"Connected - %d model installed",
     "Verbunden - %d Modell installiert"},
    {"Connected - %d models installed",
     "Verbunden - %d Modelle installiert"},
    {"Contrast %.2f",
     "Kontrast %.2f"},
    {"Copy brush code",
     "Pinselcode kopieren"},
    {"Copyright (C) 2026 The SculptForge contributors. This program is free software: you can redistribute it and/or modify it under the terms of the GNU General Public License, version 3 or later. It comes with ABSOLUTELY NO WARRANTY.",
     "Copyright (C) 2026 The SculptForge contributors. Dieses Programm ist freie Software: Du kannst "
     "es unter den Bedingungen der GNU General Public License, Version 3 oder höher, weitergeben "
     "und/oder modifizieren. Es kommt OHNE JEDE GEWÄHRLEISTUNG."},
    {"Create",
     "Erstellen"},
    {"Custom bridge folder (optional)",
     "Benutzerdefinierter Bridge-Ordner (optional)"},
    {"Delete '%s' from your brush library?",
     "'%s' aus deiner Pinselbibliothek löschen?"},
    {"Delete Sphere",
     "Kugel löschen"},
    {"Describe a brush the way you'd describe it to another sculptor.",
     "Beschreibe einen Pinsel so, wie du ihn einem anderen Bildhauer beschreiben würdest."},
    {"Describe one object: \"a stylised dragon head with curled horns\", \"a cartoon fox sitting\".",
     "Beschreibe ein einzelnes Objekt: \"ein stilisierter Drachenkopf mit geschwungenen Hörnern\", "
     "\"ein sitzender Cartoon-Fuchs\"."},
    {"Detected %s, %s -> %s",
     "%s erkannt, %s -> %s"},
    {"DirectX (Y-)",
     "DirectX (Y-)"},
    {"Displacement: mid-grey = 0, white = +%.4g",
     "Displacement: Mittelgrau = 0, Weiß = +%.4g"},
    {"Downloading...",
     "Herunterladen..."},
    {"Draft brushes: always",
     "Entwurfspinsel: immer"},
    {"Draft brushes: automatic",
     "Entwurfspinsel: automatisch"},
    {"Draft brushes: never",
     "Entwurfspinsel: nie"},
    {"Drag the dots to move the landmarks (the other side follows). The lines are the loops Quad Remesh will follow.",
     "Ziehe an den Punkten, um die Orientierungspunkte zu verschieben (die andere Seite folgt). Die "
     "Linien sind die Schleifen, denen Quad Remesh folgen wird."},
    {"Drop on a shelf to add",
     "Zum Hinzufügen auf einer Leiste ablegen"},
    {"Drop on a shelf to move, elsewhere to remove",
     "Auf einer Leiste ablegen zum Verschieben, anderswo zum Entfernen"},
    {"Effort",
     "Aufwand"},
    {"Either way: Preferences > Interface > Look changes it later.",
     "So oder so: Voreinstellungen > Interface > Look ändert es später."},
    {"Exchange folder: %s",
     "Austauschordner: %s"},
    {"Export Bridge file...",
     "Bridge-Datei exportieren..."},
    {"Faces down",
     "Zeigt nach unten"},
    {"Faces the camera",
     "Zeigt zur Kamera"},
    {"Faces up",
     "Zeigt nach oben"},
    {"Fit",
     "Einpassen"},
    {"Flip",
     "Umdrehen"},
    {"A file with this name is already there: Replace writes over it.",
     "Eine Datei mit diesem Namen ist bereits vorhanden: Ersetzen überschreibt sie."},
    {"Folder: %s",
     "Ordner: %s"},
    {"Founding Members",
     "Gründungsmitglieder"},
    {"Free and open-source digital sculpting.",
     "Freies und quelloffenes digitales Bildhauen."},
    {"From image",
     "Aus Bild"},
    {"From text",
     "Aus Text"},
    {"From text, Hunyuan3D 3.1 Rapid runs. Choose a Rodin model to use Rodin for text.",
     "Aus Text wird Hunyuan3D 3.1 Rapid ausgeführt. Wähle ein Rodin-Modell, um Rodin für Text zu nutzen."},
    {"Full 3D model (AI reconstruction)",
     "Vollständiges 3D-Modell (KI-Rekonstruktion)"},
    {"Full guide: Windows, macOS, Linux, LM Studio",
     "Anleitung: Windows, macOS, Linux, LM Studio"},
    {"GLB + blend shapes",
     "GLB + Blendshapes"},
    {"GPU memory budget (GB)",
     "GPU-Speicherbudget (GB)"},
    {"Gallery",
     "Galerie"},
    {"Gamma %.2f",
     "Gamma %.2f"},
    {"Generate 3D model",
     "3D-Modell generieren"},
    {"Generate LOD chain",
     "LOD-Kette generieren"},
    {"Generate the shapes first.",
     "Generiere zuerst die Formen."},
    {"Get a key at fal.ai/dashboard/keys",
     "Hole dir einen Schlüssel unter fal.ai/dashboard/keys"},
    {"Get a key at meshy.ai (API settings)",
     "Hole dir einen Schlüssel unter meshy.ai (API-Einstellungen)"},
    {"Getting to know this computer",
     "Diesen Computer kennenlernen"},
    {"Got it",
     "Verstanden"},
    {"HF token",
     "HF-Token"},
    {"Height",
     "Höhe"},
    {"Height %.2f",
     "Höhe %.2f"},
    {"Height alpha",
     "Höhen-Alpha"},
    {"Hide layer",
     "Ebene ausblenden"},
    {"Hold Alt for the scripting parameters.",
     "Halte Alt für die Skriptparameter gedrückt."},
    {"Hold Ctrl over any control to see what it does. The User Guide (Shift+F1) explains every tool, and the quick tour shows what is where.",
     "Halte Ctrl über einem Steuerelement, um dessen Funktion zu sehen. Das Benutzerhandbuch "
     "(Shift+F1) erklärt jedes Werkzeug, und die Kurztour zeigt, wo was ist."},
    {"How to share results",
     "So teilst du Ergebnisse"},
    {"Hugging Face - free models",
     "Hugging Face - kostenlose Modelle"},
    {"Hunyuan3D 2 (Tencent) - free",
     "Hunyuan3D 2 (Tencent) - kostenlos"},
    {"Hunyuan3D 2 mini Turbo (Tencent) - free, fastest",
     "Hunyuan3D 2 mini Turbo (Tencent) - kostenlos, am schnellsten"},
    {"Hunyuan3D 2.1 (Tencent) - free, no token",
     "Hunyuan3D 2.1 (Tencent) - kostenlos, kein Token"},
    {"Hunyuan3D 3.1 Rapid (Tencent) - fast",
     "Hunyuan3D 3.1 Rapid (Tencent) - schnell"},
    {"Hunyuan3D licence",
     "Hunyuan3D-Lizenz"},
    {"Hunyuan3D models are under the Tencent Hunyuan Community License, which doesn't cover use in the EU, UK or South Korea. There, choose TRELLIS.2 (free token) or another model.",
     "Hunyuan3D-Modelle stehen unter der Tencent Hunyuan Community License, die die Nutzung in der "
     "EU, im Vereinigten Königreich oder in Südkorea nicht abdeckt. Wähle dort TRELLIS.2 (kostenloses "
     "Token) oder ein anderes Modell."},
    {"Import Bridge file...",
     "Bridge-Datei importieren..."},
    {"Imports (or updates) the asset in the open Unreal Editor.\nNeeds the Python Editor Script Plugin and Project Settings > Python > Enable Remote Execution.",
     "Importiert (oder aktualisiert) das Asset im geöffneten Unreal Editor.\nErfordert das Python "
     "Editor Script Plugin und Projekteinstellungen > Python > Enable Remote Execution."},
    {"In ComfyUI use Workflow > Export (API). The Load Image node (title it sf_image) gets the picture; the first mesh it saves is imported. See docs/comfyui.md.",
     "Nutze in ComfyUI Workflow > Export (API). Der Knoten Load Image (als sf_image benennen) erhält "
     "das Bild; das erste gespeicherte Netz wird importiert. Siehe docs/comfyui.md."},
    {"In ComfyUI use Workflow > Export (API). The node titled sf_prompt gets the description; the first mesh it saves is imported. See docs/comfyui.md.",
     "Nutze in ComfyUI Workflow > Export (API). Der Knoten mit dem Titel sf_prompt erhält die "
     "Beschreibung; das erste gespeicherte Netz wird importiert. Siehe docs/comfyui.md."},
    {"In Unreal: Project Settings > Plugins > Python > Advanced:\nMulticast Time-To-Live = 1, Multicast Bind Address = 0.0.0.0",
     "In Unreal: Projekteinstellungen > Plugins > Python > Advanced:\nMulticast Time-To-Live = 1, "
     "Multicast Bind Address = 0.0.0.0"},
    {"In high %.2f",
     "Eingang hoch %.2f"},
    {"In low %.2f",
     "Eingang tief %.2f"},
    {"Inflates the outline into a rounded blob - good for simple shapes, not characters.",
     "Bläst den Umriss zu einem abgerundeten Blob auf - gut für einfache Formen, nicht für Charaktere."},
    {"Insert a copy of another Part into the active one",
     "Kopie eines anderen Teils in das aktive einfügen"},
    {"Install .sfbrush...",
     ".sfbrush installieren..."},
    {"Install a brush someone shared: a brush code (sfbrush1:...) or .sfbrush text on the clipboard (Ctrl+V in the viewport)",
     "Einen geteilten Pinsel installieren: einen Pinselcode (sfbrush1:...) oder .sfbrush-Text in der "
     "Zwischenablage (Ctrl+V im Viewport)"},
    {"Its .sfbrush file is removed. Copy its brush code first if you might want it back.",
     "Die zugehörige .sfbrush-Datei wird entfernt. Kopiere zuerst den Pinselcode, falls du ihn später "
     "wiederhaben möchtest."},
    {"Keep my layout",
     "Mein Layout beibehalten"},
    {"KelvinGrab moves like Move with elastic, volume-keeping falloff. KelvinTwist and KelvinScale act where you press: drag right to turn clockwise or swell, left to turn back or pinch. KelvinSnake pulls tapering horns. Detail Clone stamps the VDM brush's map along the stroke: capture one from the model with Capture from view.",
     "KelvinGrab verschiebt wie Move mit elastischem, volumenerhaltendem Abfall. KelvinTwist und "
     "KelvinScale wirken dort, wo du drückst: Ziehe nach rechts, um im Uhrzeigersinn zu drehen oder "
     "anzuschwellen, nach links, um zurückzudrehen oder einzuschnüren. KelvinSnake zieht spitz "
     "zulaufende Hörner. Detail Clone stempelt die Map des VDM-Pinsels entlang des Strichs: Erfasse "
     "eine vom Modell mit Capture from view."},
    {"LOD chain (GLB per level)",
     "LOD-Kette (GLB pro Stufe)"},
    {"LODs",
     "LODs"},
    {"Laptop / Budget",
     "Laptop / Budget"},
    {"Learns from frames while the view moves.",
     "Lernt aus Frames, während sich die Ansicht bewegt."},
    {"Legacy",
     "Legacy"},
    {"Level %.2f",
     "Stufe %.2f"},
    {"Light areas rise: logos, coins, emblems, height maps, texture photos.",
     "Helle Bereiche treten hervor: Logos, Münzen, Embleme, Height-Maps, Texturfotos."},
    {"Linux: allow port %d (TCP and UDP) through the\nfirewall, e.g. sudo ufw allow from\n<your network>/24 to any port %d",
     "Linux: Port %d (TCP und UDP) durch die\nFirewall erlauben, z. B. sudo ufw allow from\n<your "
     "network>/24 to any port %d"},
    {"Lit Spheres (no folder)",
     "Lit Spheres (kein Ordner)"},
    {"Live over %s, %.0f fps",
     "Live über %s, %.0f fps"},
    {"Load",
     "Laden"},
    {"Loading the brush gallery...",
     "Pinselgalerie wird geladen..."},
    {"Lock against painting",
     "Vor Bemalen sperren"},
    {"Make relief",
     "Relief erstellen"},
    {"Manual overrides",
     "Manuelle Überschreibungen"},
    {"Mask brushes (Ctrl)",
     "Maskenpinsel (Ctrl)"},
    {"Mask stroke (Ctrl)",
     "Maskenstrich (Ctrl)"},
    {"Material Channels",
     "Materialkanäle"},
    {"Maybe later",
     "Vielleicht später"},
    {"Meshy - paid, your key",
     "Meshy - kostenpflichtig, dein Schlüssel"},
    {"Model id",
     "Modell-ID"},
    {"More starter meshes",
     "Weitere Starter-Netze"},
    {"The rest of the tool row: it did not fit this window's width.", "Der Rest der Werkzeugleiste: er passte nicht in die Breite dieses Fensters."},
    {"More",
     "Mehr"},
    {"Motion proxy from (M triangles)",
     "Bewegungsproxy ab (M Dreiecke)"},
    {"Move to folder",
     "In Ordner verschieben"},
    {"My generator command",
     "Mein Generator-Befehl"},
    {"Name of the new VDM",
     "Name des neuen VDM"},
    {"Needs the SculptForge add-on in Blender\n(Help > User Guide > Working with Blender).",
     "Erfordert das SculptForge-Add-on in Blender\n(Hilfe > Benutzerhandbuch > Mit Blender arbeiten)."},
    {"Needs the SculptForge shelf script in Maya\n(Help > User Guide > Working with Maya).",
     "Erfordert das SculptForge-Leistenskript in Maya\n(Hilfe > Benutzerhandbuch > Mit Maya arbeiten)."},
    {"Neutral grey panels with one orange accent, and the SculptForge layout: menus by task, a status bar and a one-row tool shelf. Your layout stays as it is unless you try it.",
     "Neutrale graue Bedienfelder mit einem orangen Akzent und das SculptForge-Layout: Menüs nach "
     "Aufgabe, eine Statusleiste und eine einzeilige Werkzeugleiste. Dein Layout bleibt unverändert, "
     "sofern du es nicht ausprobierst."},
    {"New folder...",
     "Neuer Ordner..."},
    {"New from Starter Mesh",
     "Neu aus Starter-Netz"},
    {"New to SculptForge? A quick tour",
     "Neu bei SculptForge? Eine Kurztour"},
    {"New to SculptForge? A two-minute tour shows where everything is.",
     "Neu bei SculptForge? Eine zweiminütige Tour zeigt, wo alles ist."},
    {"Next",
     "Weiter"},
    {"No UVs: Auto UV makes them",
     "Keine UVs: Auto-UV erstellt sie"},
    {"This graphics chip cannot show the texture on a model this dense. Painting still goes into the texture (see it in the UV view or export it); lower the triangle count to see it on the model.",
     "Dieser Grafikchip kann die Textur auf einem so dichten Modell nicht anzeigen. Das Malen wird "
     "dennoch in die Textur übertragen (in der UV-Ansicht sichtbar oder beim Exportieren); reduziere "
     "die Dreiecksanzahl, um sie auf dem Modell zu sehen."},
    {"This graphics chip rejected drawing the texture on the model. Painting still goes into the texture (see it in the UV view or export it). Help > Copy log to clipboard shows what failed.",
     "Dieser Grafikchip hat das Zeichnen der Textur auf dem Modell verweigert. Das Malen wird dennoch "
     "in die Textur übertragen (in der UV-Ansicht sichtbar oder beim Exportieren). Hilfe > Protokoll "
     "in die Zwischenablage kopieren zeigt den Fehler."},
    {"No UVs: Tool > Texture Image > Auto UV",
     "Keine UVs: Werkzeug > Texturbild > Auto-UV"},
    {"No alpha matches \"%s\"",
     "Kein Alpha entspricht \"%s\""},
    {"No alpha",
     "Kein Alpha"},
    {"Round (no alpha)",
     "Rund (kein Alpha)"},
    {"No brush matches \"%s\"",
     "Kein Pinsel entspricht \"%s\""},
    {"No brushes match your search.",
     "Keine Pinsel entsprechen deiner Suche."},
    {"No camera? Open this in the phone's browser:",
     "Keine Kamera? Öffne dies im Browser des Telefons:"},
    {"No default bridge folder on this system;\nBridge files still import and export.",
     "Kein Standard-Bridge-Ordner auf diesem System;\nBridge-Dateien werden weiterhin importiert und "
     "exportiert."},
    {"No face found: Place by hand, or Finish without face loops.",
     "Kein Gesicht gefunden: Von Hand platzieren oder ohne Gesichtsschleifen fertigstellen."},
    {"No menus",
     "Keine Menüs"},
    {"No parameters.",
     "Keine Parameter."},
    {"No thanks",
     "Nein danke"},
    {"Noise size %.3f",
     "Rauschgröße %.3f"},
    {"Normal view",
     "Normalansicht"},
    {"Not enough free memory for %s: it will be skipped. Close other apps first.",
     "Nicht genügend freier Speicher für %s: wird übersprungen. Schließe zuerst andere Anwendungen."},
    {"SculptForge runs on its members",
     "SculptForge lebt von seinen Mitgliedern"},
    {"It's free for everyone. If it helps your work, $5 a month keeps new versions coming every few days.",
     "Es ist für alle kostenlos. Wenn es deiner Arbeit hilft, sorgen 5 $ pro Monat dafür, dass alle "
     "paar Tage neue Versionen erscheinen."},
    {"Not now",
     "Nicht jetzt"},
    {"Terms & refunds", "Bedingungen & Rückerstattungen"},
    {"Nothing about memberships for a week.",
     "Eine Woche lang nichts über Mitgliedschaften."},
    {"Off (raw mesh)",
     "Aus (Rohnetz)"},
    {"Off in this run: tests, renders and recordings use fixed settings.",
     "In diesem Durchlauf aus: Tests, Renderings und Aufnahmen verwenden feste Einstellungen."},
    {"Off: choose an exchange folder first.",
     "Aus: Wähle zuerst einen Austauschordner."},
    {"Offline - showing the gallery from your last visit (%s).",
     "Offline - Galerie von deinem letzten Besuch (%s) wird angezeigt."},
    {"Offline and instant, but only a puffy blockout of the outline - not a real reconstruction.",
     "Offline und sofort, aber nur ein bauschiges Blockout des Umrisses - keine echte Rekonstruktion."},
    {"Offline blockout (inflate silhouette)",
     "Offline-Blockout (Silhouette aufblasen)"},
    {"Offline: no outside connections. Updates come only from your studio's channel.",
     "Offline: keine externen Verbindungen. Updates kommen nur über den Kanal deines Studios."},
    {"On a dense scan with micro levels, big brushes now keep up with the pen and the view turns smoothly right after a stroke.",
     "Bei einem dichten Scan mit Mikrostufen halten große Pinsel nun mit dem Stift Schritt, und die "
     "Ansicht dreht sich direkt nach einem Strich flüssig."},
    {"On the phone: %s",
     "Auf dem Telefon: %s"},
    {"On the phone: Face capture. The front camera tracks 52 expressions on the phone; only the numbers come here.",
     "Auf dem Telefon: Face Capture. Die Frontkamera erfasst 52 Ausdrücke auf dem Telefon; nur die "
     "Zahlen kommen hier an."},
    {"One line of text to share in chat, email or a forum",
     "Eine Textzeile zum Teilen im Chat, per E-Mail oder im Forum"},
    {"Only brushes in your own library can be deleted",
     "Nur Pinsel in deiner eigenen Bibliothek können gelöscht werden"},
    {"Onto %s (%zu tris, UVs)",
     "Auf %s (%zu Dreiecke, UVs)"},
    {"Open or drop a .ply capture (Polycam, Luma, Postshot, Scaniverse...) to sculpt against it.",
     "Öffne oder ziehe eine .ply-Aufnahme hinein (Polycam, Luma, Postshot, Scaniverse...), um daran "
     "zu modellieren."},
    {"Open the User Guide",
     "Benutzerhandbuch öffnen"},
    {"OpenGL (Y+)",
     "OpenGL (Y+)"},
    {"Opens it in SculptForge; the tour waits at the bottom.",
     "Öffnet es in SculptForge; die Tour wartet unten."},
    {"Opens sculptforge.app/support.html in your browser.",
     "Öffnet sculptforge.app/support.html in deinem Browser."},
    {"Or drop a sketch, concept, logo, photo or height map onto the window.",
     "Oder ziehe eine Skizze, ein Konzept, Logo, Foto oder eine Height-Map auf das Fenster."},
    {"Image size", "Bildgröße"},
    {"Other file (API format)...",
     "Andere Datei (API-Format)..."},
    {"Output folder (default: last export's)",
     "Ausgabeordner (Standard: des letzten Exports)"},
    {"Output folder (default: project / library)",
     "Ausgabeordner (Standard: Projekt / Bibliothek)"},
    {"Own micro level",
     "Eigene Mikrostufe"},
    {"Own top subdivision level",
     "Eigene höchste Unterteilungsstufe"},
    {"Page won't open? Use Firefox on the phone: some Chrome versions block home-network addresses.",
     "Seite öffnet sich nicht? Nutze Firefox auf dem Telefon: Manche Chrome-Versionen blockieren "
     "Heimnetzwerkadressen."},
    {"Pause",
     "Pause"},
    {"Pen detected",
     "Stift erkannt"},
    {"Performance settings",
     "Leistungseinstellungen"},
    {"Phone and computer on the same Wi-Fi. No app to install.",
     "Telefon und Computer im selben WLAN. Keine App zu installieren."},
    {"Pick a look:",
     "Wähle einen Look:"},
    {"Play",
     "Abspielen"},
    {"Preparing the model for the phone...",
     "Modell wird für das Telefon vorbereitet..."},
    {"Press Esc to stop the run.",
     "Drücke Esc, um den Durchlauf zu stoppen."},
    {"Pressure -",
     "Druck -"},
    {"Project page",
     "Projektseite"},
    {"Projects the image onto the model from the current view as surface detail (uses the active layer).",
     "Projiziert das Bild aus der aktuellen Ansicht als Oberflächendetail auf das Modell (verwendet "
     "die aktive Ebene)."},
    {"Proof mode measures how responsive sculpting is on this computer. For each mesh size it builds a sphere with subdivision levels, then plays a scripted pen stroke through the same code your pen goes through (240 samples a second), with a normal and a large brush, and turns the view.",
     "Der Testmodus misst, wie reaktionsschnell das Modellieren auf diesem Computer ist. Für jede "
     "Netzgröße erstellt er eine Kugel mit Unterteilungsstufen und spielt dann einen "
     "skriptgesteuerten Pinselstrich durch denselben Code ab, den dein Stift durchläuft (240 "
     "Abtastungen pro Sekunde), mit einem normalen und einem großen Pinsel, und dreht die Ansicht."},
    {"Q W E R: Draw, Move, Scale, Rotate; Shift+W: All",
     "Q W E R: Draw, Move, Scale, Rotate; Shift+W: Alle"},
    {"Quad Remesh (default): clean quads ready for sculpting and subdividing, with one subdivision level holding the detail. Voxel remesh: an even, watertight triangle surface. Off: the model as the service made it.",
     "Quad Remesh (Standard): saubere Quads, bereit zum Modellieren und Unterteilen, wobei eine "
     "Unterteilungsstufe die Details enthält. Voxel-Remesh: eine gleichmäßige, wasserdichte "
     "Dreiecksoberfläche. Aus: das Modell so, wie der Dienst es erstellt hat."},
    {"Quad Remesh 2",
     "Quad Remesh 2"},
    {"Questions, tips and work in progress: opens the invite in your browser.",
     "Fragen, Tipps und unfertige Arbeiten: Öffnet die Einladung in deinem Browser."},
    {"Quick shapes (offline)",
     "Schnelle Formen (offline)"},
    {"Radius %.0f px",
     "Radius %.0f px"},
    {"Receive",
     "Empfangen"},
    {"Received",
     "Empfangen"},
    {"Receiving %s (%s)",
     "Empfange %s (%s)"},
    {"Reduction",
     "Reduktion"},
    {"Refresh",
     "Aktualisieren"},
    {"Refresh failed: %s",
     "Aktualisierung fehlgeschlagen: %s"},
    {"Regenerate",
     "Neu generieren"},
    {"Result: %s",
     "Ergebnis: %s"},
    {"Reveal in folder",
     "Im Ordner anzeigen"},
    {"Right-click to share, rename or delete",
     "Rechtsklick zum Teilen, Umbenennen oder Löschen"},
    {"Rodin 2.5 Fast (Hyper3D) - cheaper",
     "Rodin 2.5 Fast (Hyper3D) - günstiger"},
    {"Root sphere",
     "Wurzelkugel"},
    {"Run a model on this computer",
     "Modell auf diesem Computer"},
    {"Runs a workflow on your own ComfyUI - this computer or a studio GPU server - with whatever models it has (Hunyuan3D, TRELLIS and more). Nothing goes anywhere else.",
     "Führt einen Workflow auf deinem eigenen ComfyUI aus - auf diesem Computer oder einem "
     "Studio-GPU-Server - mit allen vorhandenen Modellen (Hunyuan3D, TRELLIS und mehr). Nichts wird "
     "nach außen gesendet."},
    {"Runs free on Hugging Face's shared GPUs with a small daily allowance. A free token (huggingface.co/settings/tokens, read access) raises it; TRELLIS.2 needs one.",
     "Läuft kostenlos auf den geteilten GPUs von Hugging Face mit einem kleinen täglichen Kontingent. "
     "Ein kostenloses Token (huggingface.co/settings/tokens, Lesezugriff) erhöht es; TRELLIS.2 "
     "benötigt eines."},
    {"Runs on Hugging Face's shared GPUs with your account's free daily allowance.",
     "Läuft auf den geteilten GPUs von Hugging Face mit dem kostenlosen täglichen Kontingent deines "
     "Kontos."},
    {"Same Wi-Fi: not a guest network, not mobile data.",
     "Gleiches WLAN: kein Gastnetzwerk, keine mobilen Daten."},
    {"Save .sfbrush...",
     ".sfbrush speichern..."},
    {"Save as .sfbrush...",
     "Als .sfbrush speichern..."},
    {"Save settings",
     "Einstellungen speichern"},
    {"Save splats...",
     "Splats speichern..."},
    {"Save your brush from Brush Lab, then open a pull request on the gallery.\nOpens %s",
     "Speichere deinen Pinsel aus dem Brush Lab und öffne dann einen Pull-Request für die "
     "Galerie.\nÖffnet %s"},
    {"Saved in %s/Captures. Only devices on your network can connect, and only while this window is open.",
     "Gespeichert in %s/Captures. Nur Geräte in deinem Netzwerk können sich verbinden, und nur "
     "während dieses Fenster geöffnet ist."},
    {"Scan with your phone's camera",
     "Mit der Kamera deines Telefons scannen"},
    {"Sculpt a stroke to see what it costs.",
     "Modelliere einen Strich, um den Aufwand zu sehen."},
    {"Sculpt expressions & correctives;\nexported as glTF morph targets.",
     "Ausdrücke & Korrekturen modellieren;\nexportiert als glTF-Morph-Targets."},
    {"Sculpt to splats",
     "Sculpt zu Splats"},
    {"SculptForge has a new look",
     "SculptForge hat einen neuen Look"},
    {"Search brushes (scales, skin, stone...)",
     "Pinsel suchen (Schuppen, Haut, Stein...)"},
    {"Selection brushes (Ctrl+Shift)",
     "Auswahlpinsel (Ctrl+Shift)"},
    {"Selection stroke (Ctrl+Shift)",
     "Auswahlstrich (Ctrl+Shift)"},
    {"Send",
     "Senden"},
    {"Sending to Unreal...",
     "Wird an Unreal gesendet..."},
    {"Server",
     "Server"},
    {"Several networks? Pick the Wi-Fi one under Network.",
     "Mehrere Netzwerke? Wähle das WLAN unter Netzwerk."},
    {"Share yours",
     "Eigene teilen"},
    {"Shift snaps (15 deg, grid, 10%). Alt+drag the gizmo: move it only. Alt+click the model: pivot there.",
     "Shift rastet ein (15 Grad, Raster, 10%). Alt+Ziehen des Gizmos: nur bewegen. Alt+Klick auf das "
     "Modell: Drehpunkt dorthin setzen."},
    {"Show layer",
     "Ebene anzeigen"},
    {"Show only the active Part",
     "Nur das aktive Teil anzeigen"},
    {"Show the folder",
     "Ordner anzeigen"},
    {"Show the memberships",
     "Mitgliedschaften anzeigen"},
    {"Membership", "Mitgliedschaft"},
    {"SculptForge is free and stays free. Members get a say in what we build, their requests built first, and their name in the credits.",
     "SculptForge ist kostenlos und bleibt kostenlos. Mitglieder bestimmen mit, was wir entwickeln, "
     "ihre Wünsche werden zuerst umgesetzt und ihr Name erscheint im Abspann."},
    {"Show the other Parts again",
     "Die anderen Teile wieder anzeigen"},
    {"Sign in with GitHub (the member builds' sign-in): no more cards.",
     "Mit GitHub anmelden (Anmeldung für Mitglieder-Builds): keine Karten mehr."},
    {"Silhouette blockout",
     "Silhouetten-Blockout"},
    {"Skeletal mesh with %zu morph targets.",
     "Skeletal Mesh mit %zu Morph-Targets."},
    {"Skip",
     "Überspringen"},
    {"Softness %.2f",
     "Weichheit %.2f"},
    {"Software (safe mode)",
     "Software (sicherer Modus)"},
    {"Splat training needs Brush",
     "Splat-Training erfordert Brush"},
    {"Splat training needs COLMAP",
     "Splat-Training erfordert COLMAP"},
    {"Stable Fast 3D (Stability AI) - free, quick and simple",
     "Stable Fast 3D (Stability AI) - kostenlos, schnell und einfach"},
    {"Stamp from this view",
     "Aus dieser Ansicht stempeln"},
    {"Stamp onto model",
     "Auf Modell stempeln"},
    {"Stamp with Drag Stamp (drag sets size and turn) or Slide Stamp. Intensity 50 presses the map at its own size; Alt digs it in. A VDM moves points sideways, so it needs a dense mesh: divide first, and stamp at the highest subdivision level.",
     "Stemple mit Drag Stamp (Ziehen bestimmt Größe und Drehung) oder Slide Stamp. Intensität 50 "
     "prägt die Map in Originalgröße ein; Alt gräbt sie ein. Ein VDM verschiebt Punkte seitlich und "
     "benötigt daher ein dichtes Netz: Zuerst unterteilen und auf der höchsten Unterteilungsstufe "
     "stempeln."},
    {"Start",
     "Start"},
    {"Static mesh with %d LODs.",
     "Static Mesh mit %d LODs."},
    {"Step %d: %s (%s)\n%u %s, %s%s\nClick or drag to show the model here; right-click to re-tune",
     "Schritt %d: %s (%s)\n%u %s, %s%s\nKlicken oder ziehen, um das Modell hier anzuzeigen; "
     "Rechtsklick zum Nachjustieren"},
    {"Stop",
     "Stopp"},
    {"Stop download",
     "Herunterladen abbrechen"},
    {"Strokes",
     "Striche"},
    {"Subdivision limit (M triangles)",
     "Unterteilungslimit (M Dreiecke)"},
    {"Supporters",
     "Unterstützer"},
    {"TRELLIS.2 (Microsoft) - detailed, open model",
     "TRELLIS.2 (Microsoft) - detailliertes, offenes Modell"},
    {"TRELLIS.2 (Microsoft, MIT) - Best detail (needs a Hugging Face PRO token)",
     "TRELLIS.2 (Microsoft, MIT) - Beste Details (benötigt ein Hugging-Face-PRO-Token)"},
    {"TRELLIS.2 needs a Hugging Face PRO token; without one it stops and asks you to pick another model.",
     "TRELLIS.2 benötigt ein Hugging-Face-PRO-Token; ohne dieses stoppt die Erzeugung und bittet dich, ein anderes Modell zu wählen."},
    {"Take the tour",
     "Tour starten"},
    {"Tap View in AR on the phone: the active Part (or the scene) stands on your desk.",
     "Tippe auf dem Telefon auf View in AR: Das aktive Teil (oder die Szene) steht auf deinem "
     "Schreibtisch."},
    {"Target: automatic",
     "Ziel: automatisch"},
    {"Short slides: remeshing, dynamic topology, Parts, posing, texturing and rendering, each with a Show me button.",
     "Kurze Folien: Remeshing, dynamische Topologie, Teile, Posing, Texturierung und Rendering, jeweils mit einer Zeig-es-mir-Schaltfläche."},
    {"Test connection",
     "Verbindung testen"},
    {"Text to 3D (AI)",
     "Text zu 3D (KI)"},
    {"Thank you to everyone who supports SculptForge:",
     "Vielen Dank an alle, die SculptForge unterstützen:"},
    {"The %s brush of the same name is used again.",
     "Der gleichnamige Pinsel %s wird erneut verwendet."},
    {"The %s brush stays as it is; the renamed copy goes into your library.",
     "Der Pinsel %s bleibt unverändert; die umbenannte Kopie wandert in deine Bibliothek."},
    {"The 2.5 GB model needs about 4 GB of free memory and works without a graphics card (10-20 s per brush on a laptop CPU, a few seconds with a GPU).",
     "Das 2.5 GB-Modell benötigt etwa 4 GB freien Speicher und funktioniert ohne Grafikkarte (10-20 s "
     "pro Pinsel auf einer Laptop-CPU, wenige Sekunden mit einer GPU)."},
    {"The 52 Apple ARKit blend shapes for rigs and live face capture, fitted to this head.",
     "Die 52 Apple-ARKit-Blendshapes für Rigs und Live-Face-Capture, angepasst an diesen Kopf."},
    {"The current scene is replaced. Save your work first.",
     "Die aktuelle Szene wird ersetzt. Speichere zuerst deine Arbeit."},
    {"Founding Members are our first %d yearly members: a badge, their name in the credits and their price locked for good.",
     "Gründungsmitglieder sind unsere ersten %d Jahresmitglieder: ein Abzeichen, ihr Name im Abspann und ihr Preis dauerhaft gesichert."},
    {"Founding Members, our first %d yearly members, with our thanks for good:",
     "Gründungsmitglieder, unsere ersten %d Jahresmitglieder, mit unserem dauerhaften Dank:"},
    {"The gallery is empty.",
     "Die Galerie ist leer."},
    {"The page may be closed or the phone asleep: open it again to carry on.",
     "Die Seite ist möglicherweise geschlossen oder das Telefon im Ruhezustand: Öffne sie erneut, um "
     "fortzufahren."},
    {"The phone can't open the page?",
     "Telefon öffnet Seite nicht?"},
    {"The phone link couldn't start.",
     "Die Telefonverbindung konnte nicht gestartet werden."},
    {"There is no ready-made %s for this computer. %s",
     "Es gibt kein vorgefertigtes %s für diesen Computer. %s"},
    {"Thickness",
     "Dicke"},
    {"Third-party notices",
     "Hinweise von Drittanbietern"},
    {"This build has no WebRTC, so the phone's face page can't connect.",
     "Dieser Build enthält kein WebRTC, daher kann sich die Face-Seite des Telefons nicht verbinden."},
    {"This code expires in %.0f s",
     "Dieser Code läuft in %.0f s ab"},
    {"This computer isn't on a local network.",
     "Dieser Computer befindet sich nicht in einem lokalen Netzwerk."},
    {"This stays in the Model tooltip.",
     "Dies bleibt im Modell-Tooltip."},
    {"Threads (next start)",
     "Threads (nächster Start)"},
    {"Tier: automatic",
     "Stufe: automatisch"},
    {"Tools",
     "Werkzeuge"},
    {"Train from capture",
     "Aus Aufnahme trainieren"},
    {"Trainer: Brush is not installed yet (it is offered when you start).",
     "Trainer: Brush ist noch nicht installiert (wird beim Start angeboten)."},
    {"Training - progress is over the viewport",
     "Training - Fortschritt wird über dem Viewport angezeigt"},
    {"Training splat - %s",
     "Splat-Training - %s"},
    {"Try an idea below, or ask for changes to the selected brush, like \"sharper\" or \"less buildup\".",
     "Probiere eine Idee unten aus oder frage nach Änderungen am ausgewählten Pinsel, wie "
     "\"schärfer\" oder \"weniger Aufbau\"."},
    {"Try it",
     "Ausprobieren"},
    {"Open %s", "%s öffnen"},
    {"Turn 90",
     "90 drehen"},
    {"Turn off VPNs on the phone and the computer.",
     "Schalte VPNs auf Telefon und Computer aus."},
    {"Turn upside down (most captures are)",
     "Auf den Kopf drehen (die meisten Aufnahmen sind es)"},
    {"Two settings in Preferences > Performance help most on big meshes:",
     "Zwei Einstellungen unter Voreinstellungen > Leistung helfen bei großen Netzen am meisten:"},
    {"Type a letter to narrow the brushes, then press its orange key",
     "Tippe einen Buchstaben, um die Pinsel einzugrenzen, und drücke dann seine orange Taste"},
    {"Type help and press Enter to list the commands.",
     "Tippe help und drücke Enter, um die Befehle aufzulisten."},
    {"UVs, no texture yet",
     "UVs, noch keine Textur"},
    {"Unlock (allow painting)",
     "Entsperren (Malen erlauben)"},
    {"Uploads per frame (MB)",
     "Uploads pro Frame (MB)"},
    {"Use",
     "Verwenden"},
    {"Using FAL_KEY from the environment.",
     "FAL_KEY aus der Umgebung wird verwendet."},
    {"Using MESHY_API_KEY from the environment.",
     "MESHY_API_KEY aus der Umgebung wird verwendet."},
    {"Value %.2f",
     "Wert %.2f"},
    {"View budget (M triangles)",
     "Ansichtsbudget (M Dreiecke)"},
    {"View in AR",
     "In AR ansehen"},
    {"View resolution 75%: draws about half the pixels, for integrated graphics and big screens.",
     "Ansichtsauflösung 75%: Zeichnet etwa die Hälfte der Pixel, für integrierte Grafikkarten und "
     "große Bildschirme."},
    {"Remove flat background",
     "Flachen Hintergrund entfernen"},
    {"Drops the flat plane a picture's background often becomes (a wall behind or ground under the subject) before the model lands. A relief or coin on its own is kept. Undo brings a removed plane back.",
     "Verwirft die flache Ebene, zu der der Hintergrund eines Bildes oft wird (eine Wand hinter oder "
     "Boden unter dem Motiv), bevor das Modell landet. Ein Relief oder eine Münze allein bleibt "
     "erhalten. Rückgängig bringt eine entfernte Ebene zurück."},
    {"Voxel remesh",
     "Voxel-Remesh"},
    {"Welcome to SculptForge",
     "Willkommen bei SculptForge"},
    {"Windows: allow SculptForge on private networks\nwhen the firewall asks.",
     "Windows: Erlaube SculptForge in privaten Netzwerken,\nwenn die Firewall nachfragt."},
    {"Workflow",
     "Workflow"},
    {"Working...",
     "Arbeitet..."},
    {"Workstation",
     "Workstation"},
    {"Your first sculpt: a cute owl head from this sphere, step by step, in about ten minutes.",
     "Dein erstes Sculpt: Ein süßer Eulenkopf aus dieser Kugel, Schritt für Schritt, in etwa zehn Minuten."},
    {"and type the code  %.3s %.3s",
     "und tippe den Code  %.3s %.3s"},
    {"by %s  -  %s  -  %s",
     "von %s  -  %s  -  %s"},
    {"e.g. bark of an old oak tree",
     "z. B. Rinde einer alten Eiche"},
    {"editable",
     "editierbar"},
    {"face_weights isn't in this build: the model doesn't move yet.",
     "face_weights ist in diesem Build nicht enthalten: Das Modell bewegt sich noch nicht."},
    {"fal.ai - paid, your key",
     "fal.ai - kostenpflichtig, dein Schlüssel"},
    {"help, or a command such as  remesh resolution=200",
     "help oder ein Befehl wie  remesh resolution=200"},
    {"high",
     "hoch"},
    {"low",
     "niedrig"},
    {"medium",
     "mittel"},
    {"macOS: allow incoming connections for SculptForge\n(System Settings > Network > Firewall).",
     "macOS: Eingehende Verbindungen für SculptForge erlauben\n(Systemeinstellungen > Netzwerk > "
     "Firewall)."},
    {"not found (photos without positions need it)",
     "nicht gefunden (Fotos ohne Positionen benötigen es)"},
    {"not found (videos need it)",
     "nicht gefunden (Videos benötigen es)"},
    {"not installed",
     "nicht installiert"},
    {"off",
     "aus"},
    {"opacity %.2f",
     "Deckkraft %.2f"},
    {"weight %.2f",
     "Gewicht %.2f"},
    {"x%.2f / level",
     "x%.2f / Stufe"},
    {"triangles",
     "Dreiecke"},
    {"vertices",
     "Vertices"},
    {"Studio mode",
     "Studio-Modus"},
    {"Studio build for %s",
     "Studio-Build für %s"},
    // Brush sets (#143)
    {"Brush set", "Pinselset"},
    {"Delete brush set", "Pinselset löschen"},
    {"Delete this brush set. The brushes and the shelf stay as they are.", "Dieses Pinselset löschen. Die Pinsel und die Leiste bleiben unverändert."},
    {"Keep the bottom shelf's brushes and their keys as a named set (Wood, Metal, Stone...). Switch between sets in one step from the Brush palette's Brush set menu, the bottom shelf's right-click menu or here.", "Behalte die Pinsel der unteren Leiste und ihre Tasten als benanntes Set (Holz, Metall, "
     "Stein...). Wechsle in einem Schritt zwischen Sets über das Menü Pinselset der Pinselpalette, "
     "das Kontextmenü der unteren Leiste oder hier."},
    {"Name, e.g. Wood, Metal or Stone", "Name, z. B. Holz, Metall oder Stein"},
    {"Named bottom shelves with their keys (Wood, Metal, Stone...): pick one to swap the shelf's brushes and their keys in one step. Save keeps the shelf as it is now, with its keys, as a set. Sets live in your brush library; F3 finds them too.", "Benannte untere Leisten mit ihren Tasten (Holz, Metall, Stein...): Wähle eine, um die Pinsel "
     "der Leiste und ihre Tasten in einem Schritt auszutauschen. Speichern behält die Leiste, wie sie "
     "jetzt ist, mit ihren Tasten als Set. Sets liegen in deiner Pinselbibliothek; F3 findet sie "
     "ebenfalls."},
    {"No brush sets yet", "Noch keine Pinselsets"},
    {"Only the set goes: the brushes and the shelf stay as they are.", "Nur das Set wird entfernt: Die Pinsel und die Leiste bleiben unverändert."},
    {"Save Shelf as Brush Set", "Leiste als Pinselset speichern"},
    {"none yet", "noch keine"},
    {"this shelf (not saved)", "diese Leiste (nicht gespeichert)"},
    {"%d brush", "%d Pinsel"},
    {"%d brushes", "%d Pinsel"},
    {"Save Brush Set", "Pinselset speichern"},
    {"Delete Brush Set?", "Pinselset löschen?"},
    {"The bottom shelf's %d brushes, in order, and their keys. Switching to the set later puts both back.", "Die %d Pinsel der unteren Leiste der Reihe nach und ihre Tasten. Ein späterer Wechsel zum Set "
     "stellt beides wieder her."},
    {"Replaces the set %s.", "Ersetzt das Set %s."},
    {"Delete the brush set %s?", "Pinselset %s löschen?"},
    {"Switch the bottom shelf to this set's brushes and give them the set's keys.", "Schalte die untere Leiste auf die Pinsel dieses Sets um und weise ihnen die Tasten des Sets zu."},
    {"%d key", "%d Taste"},
    {"%d keys", "%d Tasten"},
    {"Brush set: %s (%s, %s)", "Pinselset: %s (%s, %s)"},
    {"Brush set saved: %s (%s, %s)", "Pinselset gespeichert: %s (%s, %s)"},
    {"Brush set updated: %s (%s, %s)", "Pinselset aktualisiert: %s (%s, %s)"},
    {"Brush set deleted: %s (the shelf stays as it is)", "Pinselset gelöscht: %s (die Leiste bleibt unverändert)"},
    {"No brush set called %s", "Kein Pinselset namens %s"},
    {"No brush sets yet: Save Shelf as Brush Set makes one", "Noch keine Pinselsets: Leiste als Pinselset speichern erstellt eines"},
    {"A brush set's name must be 1 to 64 characters", "Der Name eines Pinselsets muss 1 bis 64 Zeichen lang sein"},
    // --- Alpha > Stencil (#155, StencilOverlay.cpp) ---
    {"Stencil",
     "Schablone"},
    {"Load Stencil...",
     "Schablone laden..."},
    {"Show Stencil",
     "Schablone anzeigen"},
    {"Adjust Stencil",
     "Schablone anpassen"},
    {"Use alpha",
     "Alpha verwenden"},
    {"Tile",
     "Kacheln"},
    {"Paint its colours",
     "Dessen Farben malen"},
    {"Hide while navigating",
     "Beim Navigieren ausblenden"},
    {"Outside the image",
     "Außerhalb des Bildes"},
    {"Block",
     "Blockieren"},
    {"What a stroke does where the Stencil's image isn't. Sculpt: it works as if there were no Stencil. Block: it does nothing (the image's edge is a wall). A tiled image covers the whole view.",
     "Was ein Strich dort bewirkt, wo das Bild der Schablone nicht ist. Sculpt: Funktioniert so, als "
     "gäbe es keine Schablone. Blockieren: Bewirkt nichts (der Bildrand ist eine Wand). Ein "
     "gekacheltes Bild deckt die gesamte Ansicht ab."},
    {"Reset placement",
     "Platzierung zurücksetzen"},
    {"Lay an image over the view and sculpt or paint through it: the sculpt brushes take its brightness (white = full effect), Vertex Paint its colours, only where it covers the model.",
     "Lege ein Bild über die Ansicht und sculpte oder male hindurch: Die Sculpt-Pinsel übernehmen "
     "seine Helligkeit (Weiß = volle Wirkung), Vertex-Malen seine Farben, nur dort, wo es das Modell "
     "bedeckt."},
    {"Hidden, the Stencil is off: the brushes work as if it weren't there.",
     "Ausgeblendet ist die Schablone inaktiv: Die Pinsel arbeiten so, als wäre sie nicht da."},
    {"Handles on the Stencil: drag inside it to move it, a corner to scale it, the round handle to turn it (Shift: 15 degree steps). Arrow keys move it, - and = scale it, comma and period turn it (Shift: finely). Enter or Esc goes back to sculpting.",
     "Griffe an der Schablone: Ziehe im Inneren zum Verschieben, an einer Ecke zum Skalieren, am "
     "runden Griff zum Drehen (Shift: 15-Grad-Schritte). Pfeiltasten verschieben sie, - und = "
     "skalieren sie, Komma und Punkt drehen sie (Shift: fein). Enter oder Esc kehrt zum Sculpten "
     "zurück."},
    {"Make the brush's alpha (above, or one from the Library) the Stencil.",
     "Das Alpha des Pinsels (oben oder eines aus der Bibliothek) zur Schablone machen."},
    {"Lay an image over the view, then sculpt or paint through it. Move it and repeat.",
     "Lege ein Bild über die Ansicht und sculpte oder male hindurch. Verschiebe es und wiederhole den "
     "Vorgang."},
    {"Take the Stencil off the view.",
     "Schablone aus Ansicht entfernen."},
    {"Use the image's negative: black works, white leaves the surface alone.",
     "Negativ des Bildes verwenden: Schwarz wirkt, Weiß lässt die Oberfläche unberührt."},
    {"Repeat the image across the whole view, for skin, fabric and other patterns.",
     "Bild über die gesamte Ansicht wiederholen, für Haut, Stoff und andere Muster."},
    {"Vertex Paint lays the image's own colours. Off, its brightness masks the paint colour instead.",
     "Vertex-Malen trägt die Farben des Bildes auf. Ausgeschaltet maskiert seine Helligkeit "
     "stattdessen die Malfarbe."},
    {"Fade the Stencil while the view turns, moves or zooms, so you can see the model under it.",
     "Schablone ausblenden, während die Ansicht gedreht, verschoben oder gezoomt wird, um das Modell "
     "darunter zu sehen."},
    {"How strongly the Stencil shows. The brushes always take all of it.",
     "Wie deutlich die Schablone sichtbar ist. Die Pinsel übernehmen immer die volle Wirkung."},
    {"The Stencil's height, in percent of the view's height.",
     "Höhe der Schablone in Prozent der Ansichtshöhe."},
    {"Turn the Stencil, in degrees counter-clockwise; Ctrl+click to type.",
     "Drehe die Schablone in Grad gegen den Uhrzeigersinn; Ctrl+Klick zum Tippen."},
    {"Centre the Stencil again, upright, 80% of the view's height.",
     "Schablone wieder aufrecht zentrieren, 80% der Ansichtshöhe."},
    // --- Maya Live and the Live link (PanelMaya.cpp, Shell.cpp) ---
    {"Keep Maya in step as you sculpt: after each stroke (once you pause for 300 ms), the Parts it changed go to the exchange folder by themselves, and what Maya sends loads by itself. Still files only: no network. Turn on Live on Maya's SculptForge shelf too.",
     "Maya beim Sculpten synchron halten: Nach jedem Strich (sobald du 300 ms pausierst) wandern die "
     "geänderten Teile automatisch in den Austauschordner, und was Maya sendet, lädt automatisch. Nur "
     "Standdateien: Kein Netzwerk. Aktiviere Live auch auf Mayas SculptForge-Leiste."},
    {"Live link",
     "Live-Link"},
    {"Maya follows your strokes as you draw them, over a connection on this computer (the shelf's Link button). Asks first, every time; off again at every start.",
     "Maya folgt deinen Strichen beim Zeichnen über eine Verbindung auf diesem Computer "
     "(Link-Schaltfläche der Leiste). Fragt jedes Mal zuerst nach; bei jedem Start wieder aus."},
    {"Live link: connected to %s",
     "Live-Link: Verbunden mit %s"},
    {"Live link on: waiting for Maya",
     "Live-Link an: Warten auf Maya"},
    {"Pairing code: %s",
     "Kopplungscode: %s"},
    {"Copy pairing code",
     "Kopplungscode kopieren"},
    {"Turn the Live link off",
     "Live-Link ausschalten"},
    {"Turn on the Maya Live link?",
     "Maya-Live-Link aktivieren?"},
    {"The Live link lets the SculptForge shelf in Maya follow your strokes as you sculpt.",
     "Der Live-Link lässt die SculptForge-Leiste in Maya deinen Strichen beim Sculpten folgen."},
    {"It opens a connection on this computer.",
     "Er öffnet eine Verbindung auf diesem Computer."},
    {"Anything running on this computer that knows the pairing code could send meshes into SculptForge. It carries meshes only: never commands, files or scripts. Other computers and web pages can't reach it.",
     "Alles, was auf diesem Computer läuft und den Kopplungscode kennt, könnte Netze an SculptForge "
     "senden. Er überträgt nur Netze: Niemals Befehle, Dateien oder Skripte. Andere Computer und "
     "Webseiten können ihn nicht erreichen."},
    {"Turn it off when you're not using it: click \"Live link on\" in the top bar. It is off again every time SculptForge starts.",
     "Schalte ihn aus, wenn du ihn nicht verwendest: Klicke in der oberen Leiste auf \"Live-Link "
     "an\". Er ist bei jedem Start von SculptForge wieder aus."},
    {"Turn on",
     "Aktivieren"},
    {"Live link on",
     "Live-Link an"},
    {"Click to turn the Maya Live link off.",
     "Klicken, um den Maya-Live-Link auszuschalten."},
    {"Top bar",
     "Obere Leiste"},
    {"Status bar",
     "Statusleiste"},
    {"%s: flat shading. Click: as the scene", "%s: flache Schattierung. Klick: wie die Szene"},
    {"%s: shading as the scene (%s). Click: Smooth", "%s: Schattierung wie die Szene (%s). Klick: Glatt"},
    {"%s: smooth shading. Click: Flat", "%s: glatte Schattierung. Klick: Flach"},
    {"Delete Masked", "Maskierte löschen"},
    {"Delete masked", "Maskierte löschen"},
    {"Delete the masked triangles (average mask above 50%); undo brings them back", "Die maskierten Dreiecke löschen (durchschnittliche Maske über 50%); Rückgängig bringt sie zurück"},
    {"Delete the masked triangles (the average mask of their corners above 50%) of the active Part. Ctrl+Z brings them back.", "Die maskierten Dreiecke (durchschnittliche Maske ihrer Ecken über 50%) des aktiven Teils "
     "löschen. Ctrl+Z bringt sie zurück."},
    {"Move the hidden triangles of the active Part into a new Part just below it, shown. One undo step.", "Die ausgeblendeten Dreiecke des aktiven Teils in ein neues, sichtbares Teil direkt darunter "
     "verschieben. Ein Rückgängig-Schritt."},
    {"Move the masked triangles (the average mask of their corners above 50%) into a new, unmasked Part just below. One undo step.", "Die maskierten Dreiecke (durchschnittliche Maske ihrer Ecken über 50%) in ein neues, "
     "unmaskiertes Teil direkt darunter verschieben. Ein Rückgängig-Schritt."},
    {"Move the triangles that are not masked into a new Part just below; the masked ones stay. One undo step.", "Die nicht maskierten Dreiecke in ein neues Teil direkt darunter verschieben; die maskierten "
     "bleiben erhalten. Ein Rückgängig-Schritt."},
    {"Split Hidden", "Ausgeblendete trennen"},
    {"Split Masked", "Maskierte trennen"},
    {"Split Unmasked", "Unmaskierte trennen"},
    {"flat", "flach"},
    {"smooth", "glatt"},
    {"Hidden", "Versteckt"},
    {"Masked", "Maskiert"},
    {"Unmasked", "Unmaskiert"},
    {"Split hidden: the hidden triangles become a new Part", "Ausgeblendete trennen: Die ausgeblendeten Dreiecke werden zu einem neuen Teil"},
    {"Split masked: the masked triangles (average mask above 50%) become a new Part", "Maskierte trennen: Die maskierten Dreiecke (durchschnittliche Maske über 50%) werden zu einem "
     "neuen Teil"},
    {"Split unmasked: the unmasked triangles become a new Part; the masked ones stay", "Unmaskierte trennen: Die unmaskierten Dreiecke werden zu einem neuen Teil; die maskierten "
     "bleiben erhalten"},
    {"Keep original", "Original behalten"},
    {"%s: Boolean %s. Click to change", "%s: Boolesch %s. Zum Ändern klicken"},
    {"%s: no Boolean. Click to add, subtract or intersect it", "%s: kein Boolesch. Klicken zum Hinzufügen, Subtrahieren oder Schneiden"},
    {"Boolean", "Boolesch"},
    {"Can't preview", "Keine Vorschau möglich"},
    {"Combine the %d Parts with a Boolean into a new Part, in list order. They stay as they are, hidden. One undo step", "Die %d Teile mit einer Booleschen Operation in Listenreihenfolge zu einem neuen Teil "
     "kombinieren. Sie bleiben unverändert, ausgeblendet. Ein Rückgängig-Schritt"},
    {"Combine the shown Parts with a Boolean (Add, Subtract or Intersect, set in the Parts list) into a new Part, in list order. They stay as they are, hidden. One undo step.", "Die angezeigten Teile mit einer Booleschen Operation (Hinzufügen, Subtrahieren oder Schneiden, "
     "festgelegt in der Teileliste) in Listenreihenfolge zu einem neuen Teil kombinieren. Sie bleiben "
     "unverändert, ausgeblendet. Ein Rückgängig-Schritt."},
    {"Each source keeps its face groups. Off: one face group per source", "Jede Quelle behält ihre Flächengruppen. Aus: Eine Flächengruppe pro Quelle"},
    {"Exact, %d ms", "Exakt, %d ms"},
    {"Give two or more shown Parts a Boolean (the mark in each row: Add, Subtract or Intersect) to combine them, in list order", "Weise zwei oder mehr angezeigten Teilen eine Boolesche Operation zu (die Markierung in jeder "
     "Zeile: Hinzufügen, Subtrahieren oder Schneiden), um sie in Listenreihenfolge zu kombinieren"},
    {"Keep face groups", "Flächengruppen behalten"},
    {"Make Boolean Mesh", "Boolesches Netz erstellen"},
    {"Cutter", "Schnittkörper"},
    {"Add cutter...", "Schnittkörper hinzufügen..."},
    {"Pick a cutter, then click or drag on the model: it is added as a Part set to Subtract, standing on the surface", "Schnittkörper wählen, dann auf das Modell klicken oder ziehen: Er wird als Teil mit Subtrahieren hinzugefügt und steht auf der Oberfläche"},
    {"Your cutters", "Eigene Schnittkörper"},
    {"Save active Part as cutter...", "Aktives Teil als Schnittkörper speichern..."},
    {"Keep the active Part as a cutter in the Library's Cutters folder, to place again at any size. Its middle goes on the surface point", "Speichert das aktive Teil als Schnittkörper im Ordner Schnittkörper der Bibliothek, um es in beliebiger Größe erneut zu platzieren. Seine Mitte liegt auf dem Oberflächenpunkt"},
    {"Save as cutter", "Als Schnittkörper speichern"},
    {"Cutter size", "Schnittkörpergröße"},
    {"Cutter size: auto", "Schnittkörpergröße: Auto"},
    {"Cutter depth", "Schnittkörpertiefe"},
    {"Cutter depth: auto", "Schnittkörpertiefe: Auto"},
    {"The cutter's width (a round one's diameter) for a click. Auto: 6% of the scene. A drag on the model sets it by its length. Ctrl+click to type; 0 is auto", "Breite des Schnittkörpers (bei runden der Durchmesser) beim Klicken. Auto: 6% der Szene. Ziehen auf dem Modell legt sie über die Länge fest. Ctrl+click zum Eingeben; 0 ist Auto"},
    {"How far the cutter goes below the surface. Auto: the cutter's own depth. Ctrl+click to type; 0 is auto", "Wie weit der Schnittkörper unter die Oberfläche reicht. Auto: eigene Tiefe des Schnittkörpers. Ctrl+click zum Eingeben; 0 ist Auto"},
    {"Rounded slot", "Abgerundeter Schlitz"},
    {"Countersunk hole", "Senkbohrung"},
    {"Chamfered pocket", "Angefaste Tasche"},
    {"Cylinder bore", "Zylinderbohrung"},
    {"Panel groove", "Panelnut"},
    {"A long pocket with rounded ends", "Eine lange Tasche mit abgerundeten Enden"},
    {"A hole with a conical seat for a screw head", "Eine Bohrung mit konischem Sitz für einen Schraubenkopf"},
    {"A rectangular pocket with a chamfered rim", "Eine rechteckige Tasche mit angefastem Rand"},
    {"A round hole that stops inside the model", "Eine runde Bohrung, die im Inneren des Modells endet"},
    {"A narrow groove with a sloped floor, like a panel line", "Eine schmale Nut mit schrägem Boden, wie eine Panellinie"},
    {"Make Boolean Mesh options", "Optionen für Boolesches Netz erstellen"},
    {"Blend: a soft fillet where the active Part meets the Parts above it. Give it a Boolean first (the mark in its row)", "Mischen: eine weiche Abrundung, wo das aktive Teil auf die Teile darüber trifft. Weisen Sie ihm zuerst eine Boolean-Operation zu (die Markierung in seiner Zeile)"},
    {"Blend: a soft fillet where a Part meets the Parts above it. This Part is the base (the first with a Boolean): set the blend on the Parts below it", "Mischen: eine weiche Abrundung, wo ein Teil auf die Teile darüber trifft. Dieses Teil ist die Basis (das erste mit einer Boolean-Operation): Stellen Sie das Mischen für die Teile darunter ein"},
    {"Blend: a soft fillet of this radius (scene units) where %s meets the Parts above it. 0 is sharp. Add fills the crease; Subtract and Intersect round the rim. Saved in the project; Make Boolean Mesh applies it", "Mischen: eine weiche Abrundung mit diesem Radius (Szeneneinheiten), wo %s auf die Teile darüber trifft. 0 ist scharf. \"Add\" füllt die Kerbe; \"Subtrahieren\" und \"Schneiden\" runden den Rand ab. Wird im Projekt gespeichert; \"Boolesches Netz erstellen\" wendet es an"},
    {"New face group on cut faces", "Neue Gruppe auf Schnittflächen"},
    {"One closed surface. Off: each source keeps its own vertices along the cut (a hard edge)", "Eine geschlossene Oberfläche. Aus: Jede Quelle behält ihre eigenen Vertices entlang des "
     "Schnitts (eine harte Kante)"},
    {"Preview off", "Vorschau aus"},
    {"Set a Boolean in two Parts' rows", "Boolesch: zwei Teile-Zeilen"},
    {"Show the result in the view in place of the Parts with a Boolean", "Das Ergebnis in der Ansicht anstelle der Teile mit Boolescher Operation anzeigen"},
    {"See-through cutter", "Durchsichtiger Schnittkörper"},
    {"The Subtract or Intersect Part you pick is drawn see-through over the preview, so the cut shows under it while you move it (Esc during a Gizmo drag puts it back)", "Das gewählte Teil mit Subtrahieren oder Schneiden wird durchsichtig über der Vorschau gezeichnet, so dass der Schnitt darunter sichtbar ist, während Sie es bewegen (Esc während eines Gizmo-Ziehens setzt es zurück)"},
    {"The faces a Subtract or Intersect Part leaves behind get a face group of their own", "Die Flächen, die ein Subtrahieren- oder Schneiden-Teil hinterlässt, erhalten eine eigene "
     "Flächengruppe"},
    {"Voxel (a Part isn't closed)", "Voxel (ein Teil ist nicht geschlossen)"},
    {"Weld seams", "Nähte verschweißen"},
    {"Subtract", "Subtrahieren"},
    {"Intersect", "Schneiden"},
    {"Split copies the triangles into the new Part and leaves this Part as it is", "Trennen kopiert die Dreiecke in das neue Teil und belässt dieses Teil, wie es ist"},
    {"%zu point will merge", "%zu Punkt wird zusammengeführt"},
    {"%zu points will merge", "%zu Punkte werden zusammengeführt"},
    {"Check", "Prüfen"},
    {"Find Problems", "Probleme suchen"},
    {"Count what makes the active Part hard to sculpt, remesh, print or export: non-manifold edges, holes, "
     "duplicate, degenerate and flipped triangles. Changes nothing; Tool > Geometry > Find Problems lists each "
     "with its Fix.",
     "Zählt, was das aktive Teil schwer zu sculpten, remeshen, drucken oder exportieren macht: "
     "Nicht-mannigfaltige Kanten, Löcher, doppelte, entartete und umgedrehte Dreiecke. Ändert nichts; "
     "Werkzeug > Geometrie > Probleme suchen listet jedes mit seiner Reparatur auf."},
    {"Degenerate triangles", "Entartete Dreiecke"},
    {"Distance", "Abstand"},
    {"Duplicate triangles", "Doppelte Dreiecke"},
    {"Edges shared by three or more triangles. Fix gives each extra triangle its own copy of the edge, so it comes loose; nothing is deleted.", "Kanten, die von drei oder mehr Dreiecken geteilt werden. Beheben gibt jedem zusätzlichen "
     "Dreieck eine eigene Kopie der Kante, sodass es sich löst; nichts wird gelöscht."},
    {"Fix", "Beheben"},
    {"Fix all", "Alle beheben"},
    {"Fix every problem listed except holes, as one undo step, checking again until none is left. Holes stay open: a mesh can be open on purpose (use their own Fix to cap them). Whatever can't be fixed is listed below the rows, with why.", "Behebt jedes aufgelistete Problem außer Löchern als einen Rückgängig-Schritt und prüft erneut, "
     "bis keines mehr übrig ist. Löcher bleiben offen: Ein Netz kann absichtlich offen sein (verwende "
     "deren eigenes Beheben, um sie zu schließen). Was nicht behoben werden kann, wird unter den "
     "Zeilen mit Begründung aufgeführt."},
    {"Not fixed:", "Nicht behoben:"},
    {"Pits in the surface are flipped triangles, not holes: Fix on Flipped triangles turns them.",
     "Kleine Löcher in der Oberfläche sind umgedrehte Dreiecke, keine Löcher: Beheben bei Umgedrehte Dreiecke dreht sie um."},
    {"Flipped triangles", "Umgedrehte Dreiecke"},
    {"Holes", "Löcher"},
    {"Isolated points", "Isolierte Punkte"},
    {"Let go of the slider to count", "Schieberegler loslassen zum Zählen"},
    {"Look for what makes a mesh hard to sculpt, remesh, print or export. Checking changes nothing; each Fix changes only what its row names, as one undo step.", "Sucht nach Gründen, die ein Netz schwer zu sculpten, remeshen, drucken oder exportieren machen. "
     "Prüfen ändert nichts; jedes Beheben ändert nur das, was seine Zeile benennt, als einen "
     "Rückgängig-Schritt."},
    {"Merge", "Zusammenführen"},
    {"Merge by Distance", "Nach Abstand zusammenführen"},
    {"Merge the points of the active Part that are closer than the distance into one (an unwelded import, seams left by another program). Triangles that collapse are removed. One undo step.", "Führt Punkte des aktiven Teils, die näher als der Abstand beieinander liegen, zu einem zusammen "
     "(ein nicht verschweißter Import, von einem anderen Programm hinterlassene Nähte). Kollabierende "
     "Dreiecke werden entfernt. Ein Rückgängig-Schritt."},
    {"No problems found", "Keine Probleme gefunden"},
    {"Non-manifold edges", "Nicht-mannigfaltige Kanten"},
    {"Not checked yet", "Noch nicht geprüft"},
    {"Open boundaries. Fix caps each one with a patch, as Fill Holes does.", "Offene Ränder. Beheben verschließt jeden mit einem Patch, wie Löcher füllen."},
    {"Points no triangle uses. Fix removes them.", "Punkte, die von keinem Dreieck verwendet werden. Beheben entfernt sie."},
    {"Points this close (in scene units) or closer merge. 0 merges only points exactly on top of each other. The points that would merge show on the model in orange.", "Punkte, die so nah (in Szeneneinheiten) oder näher beieinander liegen, werden zusammengeführt. "
     "0 führt nur Punkte zusammen, die exakt aufeinander liegen. Die Punkte, die zusammengeführt "
     "würden, werden auf dem Modell in Orange angezeigt."},
    {"The mesh changed: check again", "Das Netz wurde geändert: Erneut prüfen"},
    {"Triangles on the same three points as another. Fix deletes the copies.", "Dreiecke auf denselben drei Punkten wie ein anderes. Beheben löscht die Kopien."},
    {"Triangles that use one point twice. Fix deletes them.", "Dreiecke, die einen Punkt zweimal verwenden. Beheben löscht sie."},
    {"Triangles whose three points are in one line. Fix collapses their shortest edge.", "Dreiecke, deren drei Punkte auf einer Linie liegen. Beheben kollabiert ihre kürzeste Kante."},
    {"Triangles wound against their neighbours, or whole closed pieces inside out. Fix turns them to match.", "Dreiecke, die gegen ihre Nachbarn gewickelt sind, oder ganze geschlossene Stücke, die von innen "
     "nach außen gekehrt sind. Beheben richtet sie passend aus."},
    {"Zero-area triangles", "Dreiecke mit Fläche Null"},
    // Compact bars (@factoberplay)
    {"%zu branch",
     "%zu Verzweigung"},
    {"%zu branches",
     "%zu Verzweigungen"},
    {"Compact timeline",
     "Kompakte Zeitleiste"},
    {"Drag to make the Library's thumbnails bigger or smaller.",
     "Ziehen, um die Vorschaubilder der Bibliothek größer oder kleiner zu machen."},
    {"Fold the header row into the track's row: a thinner strip.",
     "Kopfzeile in die Spurzeile einklappen: Ein dünnerer Streifen."},
    {"Full timeline",
     "Vollständige Zeitleiste"},
    {"Library size",
     "Bibliotheksgröße"},
    {"Show the timeline with its header row (Preferences > Interface > Compact timeline).",
     "Zeitleiste mit ihrer Kopfzeile anzeigen (Voreinstellungen > Benutzeroberfläche > Kompakte "
     "Zeitleiste)."},
    {"Size of the Library's thumbnails (64 by default); dragging the strip's edge toward the canvas does the same.",
     "Größe der Vorschaubilder der Bibliothek (standardmäßig 64); das Ziehen des Streifenrandes zur "
     "Arbeitsfläche bewirkt dasselbe."},
    {"The Sculpt Timeline as one thin row: the step count, the track and icon buttons (the default). Off: the full strip, with a header row above the track. Saved automatically.",
     "Die Sculpt-Zeitleiste als eine dünne Zeile: Die Schrittanzahl, die Spur und "
     "Symbol-Schaltflächen (Standard). Aus: Der vollständige Streifen mit einer Kopfzeile über der "
     "Spur. Automatisch gespeichert."},
    {"Thumbnail size",
     "Vorschaubildgröße"},
    {"Thumbnails %.0f px",
     "Vorschaubilder %.0f px"},
    // Membership moments (PanelSupportCard.cpp)
    {"Member", "Mitglied"},
    {"You've opened SculptForge %d times. Members keep it free and growing.",
     "Du hast SculptForge %d-mal geöffnet. Mitglieder halten es kostenlos und wachsend."},
    {"You've sculpted %d hours in SculptForge. Members keep it free and growing.",
     "Du hast %d Stunden in SculptForge gesculptet. Mitglieder halten es kostenlos und wachsend."},
    {"You've saved your work %d times in SculptForge. Members keep it free and growing.",
     "Du hast deine Arbeit %d-mal in SculptForge gespeichert. Mitglieder halten es kostenlos und wachsend."},
    {"Members funded this month: %s.",
     "Diesen Monat von Mitgliedern finanziert: %s."},
    {"Founding Members so far: %d of %d. A badge, your name in the credits and your price locked for good.",
     "Gründungsmitglieder bisher: %d von %d. Ein Abzeichen, dein Name im Abspann und dein Preis "
     "dauerhaft gesichert."},
    {"%d change in this release was a member's request.",
     "%d Änderung in dieser Version war der Wunsch eines Mitglieds."},
    {"%d changes in this release were members' requests.",
     "%d Änderungen in dieser Version waren Wünsche von Mitgliedern."},
    {"Thank you for being a member: you keep SculptForge free and growing.",
     "Danke, dass du Mitglied bist: Du hältst SculptForge kostenlos und wachsend."},
    {"SculptForge is free and open source. Members keep it free and growing (Help > Support SculptForge).",
     "SculptForge ist kostenlos und Open Source. Mitglieder halten es kostenlos und wachsend (Hilfe > "
     "SculptForge unterstützen)."},
    // Recent colours (Oslen on Discord)
    {"Recent colour",
     "Zuletzt verwendete Farbe"},
    {"A colour you painted with lately: click to paint with it again.",
     "Eine Farbe, mit der du kürzlich gemalt hast: Klicke, um wieder damit zu malen."},
    // --- Tube (Tool > Tube, PanelTube.cpp) ---
    // (Shape, Point spacing, Simplify: GABO on Discord)
    {"A flat ribbon, lying flat towards you as you draw: straps, cloth strips, leaves, hair cards (for new tubes, and the active Tube Part). Thickness sets how flat.",
     "Ein flaches Band, das beim Zeichnen flach zu dir liegt: Riemen, Stoffstreifen, Blätter, "
     "Hair-Cards (für neue Röhren und das aktive Röhrenteil). Dicke bestimmt, wie flach."},
    {"A round cross-section (for new tubes, and the active Tube Part).",
     "Ein runder Querschnitt (für neue Röhren und das aktive Röhrenteil)."},
    {"A square cross-section with sharp corners: beams, frames, planks (for new tubes, and the active Tube Part).",
     "Ein quadratischer Querschnitt mit scharfen Ecken: Balken, Rahmen, Planken (für neue Röhren und "
     "das aktive Röhrenteil)."},
    {"A triangular cross-section: ridges, blades, spines (for new tubes, and the active Tube Part).",
     "Ein dreieckiger Querschnitt: Rippen, Klingen, Stacheln (für neue Röhren und das aktive Röhrenteil)."},
    {"Circle",
     "Kreis"},
    {"Fewer points: takes out about a third of them, the ones the curve needs least (the ends stay). Press again for fewer still; undo brings them back.",
     "Weniger Punkte: Entfernt etwa ein Drittel von ihnen, diejenigen, die die Kurve am wenigsten "
     "benötigt (die Enden bleiben). Für noch weniger erneut drücken; Rückgängig bringt sie zurück."},
    {"How far apart a drawn tube's points are, in tube radii: higher gives fewer points, easier to edit; lower follows the stroke more closely.",
     "Wie weit die Punkte einer gezeichneten Röhre voneinander entfernt sind, in Röhrenradien: Höher "
     "ergibt weniger Punkte, leichter zu bearbeiten; niedriger folgt dem Strich genauer."},
    {"How much of the length narrows to a point at the end (0: none, 1: all of it).",
     "Wie viel der Länge am Ende spitz zuläuft (0: nichts, 1: alles)."},
    {"How much of the length narrows to a point at the start (0: none, 1: all of it): horns, claws, spikes.",
     "Wie viel der Länge am Anfang spitz zuläuft (0: nichts, 1: alles): Hörner, Krallen, Stacheln."},
    {"How thick the ribbon is, as a fraction of its width.",
     "Wie dick das Band ist, als Bruchteil seiner Breite."},
    {"Point spacing",
     "Punktabstand"},
    {"Point spacing %.2f",
     "Punktabstand %.2f"},
    {"Ribbon",
     "Band"},
    {"Simplify",
     "Vereinfachen"},
    {"Square",
     "Quadrat"},
    {"A hollow tube with open ends: sleeves, pipes, bracelets, hoses (for new tubes, and the active Tube Part). Spread sets how thick the wall is.",
     "Eine hohle Röhre mit offenen Enden: Manschetten, Rohre, Armreifen, Schläuche (für neue Röhren "
     "und das aktive Röhrenteil). Spreizung bestimmt, wie dick die Wand ist."},
    {"Braid",
     "Geflecht"},
    {"Each stroke makes a Curve Part: a guide line you can draw on or over the surface, move its points, Resample, and then turn into a tube with Tube from curve.",
     "Jeder Strich erstellt ein Kurventeil: Eine Führungslinie, die du auf oder über die Oberfläche "
     "zeichnen, deren Punkte du verschieben, neu abtasten und dann mit Röhre aus Kurve in eine Röhre "
     "verwandeln kannst."},
    {"Make the active Curve Part a tube, with the Shape, Ends and modifiers set here. Undo brings the curve back.",
     "Das aktive Kurventeil zu einer Röhre machen, mit der hier eingestellten Form, den Enden und "
     "Modifikatoren. Rückgängig bringt die Kurve zurück."},
    {"Replace the curve's points with exactly this many, evenly spaced along it (the ends stay). Fewer points give a smoother, easier to edit curve; more follow it closely.",
     "Ersetzt die Punkte der Kurve durch genau so viele, gleichmäßig entlang der Kurve verteilt (die "
     "Enden bleiben). Weniger Punkte ergeben eine glattere, leichter zu bearbeitende Kurve; mehr "
     "folgen ihr genau."},
    {"Resample",
     "Neu abtasten"},
    {"Resample %.0f points",
     "%.0f Punkte neu abtasten"},
    {"How far apart the copies are, in lengths of the Part: 1 is end to end, less overlaps them like chain links.",
     "Wie weit die Kopien voneinander entfernt sind, in Längen des Teils: 1 ist Ende an Ende, weniger "
     "überlappt sie wie Kettenglieder."},
    {"How many degrees each copy is turned about the curve more than the one before: positive is clockwise looking along the curve, negative the other way. 90 makes chain links alternate.",
     "Um wie viele Grad jede Kopie gegenüber der vorherigen um die Kurve gedreht ist: positiv ist im Uhrzeigersinn entlang der Kurve gesehen, negativ andersherum. 90 lässt Kettenglieder abwechseln."},
    {"How many strands the rope or braid has (a braid starts with two). One round strand is a spring; Spread opens it up.",
     "Wie viele Stränge das Seil oder Geflecht hat (ein Geflecht beginnt mit zwei). Ein runder Strang "
     "ist eine Feder; Spreizung öffnet ihn."},
    {"Part to repeat",
     "Zu wiederholendes Teil"},
    {"Pick a Part...",
     "Teil auswählen..."},
    {"Repeat a Part along the curve",
     "Ein Teil entlang der Kurve wiederholen"},
    {"Repeat along curve",
     "Entlang Kurve wiederholen"},
    {"Apply along curve", "Entlang Kurve anwenden"},
    {"Brush along curve", "Pinsel entlang Kurve"},
    {"Curve brush width", "Kurvenpinsel-Breite"},
    {"Spacing: brush's own", "Abstand: wie der Pinsel"},
    {"Curve brush spacing", "Kurvenpinsel-Abstand"},
    {"Whole stamps", "Ganze Stempel"},
    {"Spaces the stamps so a whole number of them covers the curve from end to end: the pattern starts and ends clean, with the Spacing above rounded to what fits.", "Verteilt die Stempel so, dass eine ganze Zahl davon die Kurve von Ende zu Ende abdeckt: Das Muster beginnt und endet sauber, der Abstand oben wird passend gerundet."},
    {"How far apart the stamps are, in brush radii. Left at the start, the brush's own spacing is used: stamps overlap and blur into a line. 2 puts one stamp after another, edge to edge, so an alpha repeats as a pattern.", "Wie weit die Stempel auseinanderliegen, in Pinselradien. Am Anfang gilt der eigene Abstand des Pinsels: Die Stempel überlappen sich und verschwimmen zu einer Linie. Bei 2 folgt ein Stempel dem anderen Rand an Rand, sodass sich ein Alpha als Muster wiederholt."},
    {"Curve to follow", "Zu folgende Kurve"},
    {"Follow thickness", "Dicke folgen"},
    {"How wide the brush is, in thicknesses of the curve: make a point thicker or thinner to widen or narrow the stroke there.", "Wie breit der Pinsel ist, in Vielfachen der Kurvendicke: Machen Sie einen Punkt dicker oder dünner, um den Strich dort zu verbreitern oder zu verschmälern."},
    {"Sculpts with the current brush along the curve, on the surface under it. Move the curve's points and press again: the last stroke from that curve is replaced by one along the new line.", "Skulptiert mit dem aktuellen Pinsel entlang der Kurve auf der darunterliegenden Oberfläche. Verschieben Sie die Punkte der Kurve und drücken Sie erneut: Der letzte Strich dieser Kurve wird durch einen entlang der neuen Linie ersetzt."},
    {"The Curve or Tube Part the brush follows. Draw it on the model (Result > Curve), snap it to the surface or take it from edges.", "Das Kurven- oder Röhren-Teil, dem der Pinsel folgt. Zeichnen Sie es auf das Modell (Ergebnis > Kurve), rasten Sie es auf der Oberfläche ein oder übernehmen Sie es aus Kanten."},
    {"The brush presses as hard as the curve is thick there, so a tapered curve fades the stroke out.", "Der Pinsel drückt so stark auf, wie die Kurve an dieser Stelle dick ist, sodass eine sich verjüngende Kurve den Strich auslaufen lässt."},
    {"Stroke follows curve", "Strich folgt Kurve"},
    {"Hide curve after apply", "Kurve nach Anwenden ausblenden"},
    {"Move a point of the curve and, when you let go, its last stroke is made again along the new line (one undo step with the move). Off: the stroke stays where it is.", "Wird ein Punkt der Kurve verschoben, wird beim Loslassen der letzte Strich entlang der neuen Linie neu erzeugt (ein Rückgängig-Schritt zusammen mit dem Verschieben). Aus: Der Strich bleibt, wo er ist."},
    {"Up close, a curve whose stroke is on the surface isn't drawn, so it doesn't cover the stroke; zoomed out it shows where the stroke runs. Selected, its points and line still show.", "In der Nahansicht wird eine Kurve, deren Strich auf der Oberfläche liegt, nicht gezeichnet, damit sie den Strich nicht verdeckt; herausgezoomt zeigt sie, wo der Strich verläuft. Ist sie ausgewählt, werden ihre Punkte und ihre Linie weiterhin angezeigt."},
    {"Apply %s along curve", "%s entlang Kurve anwenden"},
    {"Apply %s again", "%s erneut anwenden"},
    {"Repeat spacing",
     "Wiederholungsabstand"},
    {"Repeat turn",
     "Wiederholungsdrehung"},
    {"Bridge to another curve",
     "Mit anderer Kurve überbrücken"},
    {"Pick a curve...",
     "Kurve wählen..."},
    {"Curve to bridge to",
     "Kurve zum Überbrücken"},
    {"The second curve (a Curve or Tube Part: draw one with this tool, or make one with Curve from edges). The strip joins the same fraction of each curve, on a surface or in space.",
     "Die zweite Kurve (ein Kurven- oder Rohr-Teil: zeichne eine mit diesem Werkzeug oder erstelle eine mit Kurve aus Kanten). Der Streifen verbindet denselben Anteil jeder Kurve, auf einer Oberfläche oder im Raum."},
    {"Bridge rows",
     "Überbrückungsreihen"},
    {"How many quads lie across the strip, from one curve to the other.",
     "Wie viele Quads quer über den Streifen liegen, von einer Kurve zur anderen."},
    {"Bridge thickness",
     "Überbrückungsdicke"},
    {"0 leaves an open sheet. Above 0 the strip is a closed solid this thick, as a fraction of the strip's width.",
     "0 ergibt eine offene Fläche. Über 0 ist der Streifen ein geschlossener Körper mit dieser Dicke, als Anteil der Streifenbreite."},
    {"Follow surface",
     "Oberfläche folgen"},
    {"Bridge follow surface",
     "Überbrückung: Oberfläche folgen"},
    {"For curves drawn on a model: the rows between them lie on its surface instead of straight across.",
     "Für Kurven, die auf einem Modell gezeichnet wurden: Die Reihen dazwischen liegen auf dessen Oberfläche statt gerade hinüber."},
    {"Bridge curves",
     "Kurven überbrücken"},
    {"Makes a Bridge Part between this curve and the other. It follows both curves while you move, add or resize their points, until you sculpt it or press Bake.",
     "Erstellt ein Überbrückungs-Teil zwischen dieser und der anderen Kurve. Es folgt beiden Kurven, während du ihre Punkte verschiebst, hinzufügst oder skalierst, bis du es skulptierst oder Backen drückst."},
    {"Select strip",
     "Streifen auswählen"},
    {"Bake strip",
     "Streifen backen"},
    {"Flip strip",
     "Streifen umdrehen"},
    {"Spacing %.2f",
     "Abstand %.2f"},
    {"Strands",
     "Stränge"},
    {"Strands %.0f",
     "Stränge %.0f"},
    {"Corner",
     "Ecke"},
    {"Corner %.2f",
     "Ecke %.2f"},
    {"How round the corners are: 0 is sharp, 1 makes the section a circle.",
     "Wie rund die Ecken sind: 0 ist scharf, 1 macht den Querschnitt zu einem Kreis."},
    {"How many points the star has.",
     "Wie viele Zacken der Stern hat."},
    {"A star-shaped cross-section, three to twelve points: fluted columns, spikes, decorative trim (for new tubes, and the active Tube Part). Star points sets how many.",
     "Ein sternförmiger Querschnitt, drei bis zwölf Zacken: kannelierte Säulen, Stacheln, Zierleisten (für neue Röhren und den aktiven Röhrenteil). Sternzacken legt die Anzahl fest."},
    {"Star points",
     "Sternzacken"},
    {"The Part whose copies are laid along the curve: a chain link, a bead, a scale. Its longest side follows the curve.",
     "Das Teil, dessen Kopien entlang der Kurve gelegt werden: Ein Kettenglied, eine Perle, eine "
     "Schuppe. Seine längste Seite folgt der Kurve."},
    {"Rope",
     "Seil"},
    {"Rope: how far apart the strands are (0.5: touching). Braid: how loose the weave is (0: strands packed together, 1: apart, long turns). Sleeve: how thick the wall is.",
     "Seil: Wie weit die Stränge voneinander entfernt sind (0.5: berührend). Geflecht: Wie locker das "
     "Gewebe ist (0: Stränge dicht zusammen, 1: auseinander, lange Windungen). Hülse: Wie dick die "
     "Wand ist."},
    {"Sleeve",
     "Hülse"},
    {"Round strands twisted over and under each other, two by default: braided cord, plaits, hair (for new tubes, and the active Tube Part). Spread sets how tight the weave is: 0 packs the strands together, 1 opens it up.",
     "Runde Stränge, die über- und untereinander verflochten sind, standardmäßig zwei: geflochtene "
     "Kordel, Zöpfe, Haare (für neue Röhren und das aktive Röhrenteil). Spreizung bestimmt, wie dicht "
     "das Geflecht ist: 0 packt die Stränge zusammen, 1 öffnet es."},
    {"Three strands wound round the curve: rope, cable, twine. Spread sets how far apart the strands are, Twist and Spin turn them (for new tubes, and the active Tube Part).",
     "Drei um die Kurve gewickelte Stränge: Seil, Kabel, Schnur. Spreizung bestimmt den Abstand der "
     "Stränge, Twist und Spin drehen sie (für neue Röhren und das aktive Röhrenteil)."},
    {"Tube from curve",
     "Röhre aus Kurve"},
    {"Turns the cross-section a little more along the tube, so it has turned this many degrees by the far end: twisted ribbons, beams and ropes.",
     "Dreht den Querschnitt entlang der Röhre etwas weiter, sodass er sich am entfernten Ende um "
     "diese Gradzahl gedreht hat: Verdrehte Bänder, Balken und Seile."},
    {"Turns the cross-section steadily, this many degrees per tube radius of length: a screw thread, a barley twist.",
     "Dreht den Querschnitt gleichmäßig um so viele Grad pro Röhrenradius an Länge: Ein "
     "Schraubengewinde, eine Kordeldrehung."},
    {"Spread", "Spreizung"},
    {"Spread %.2f", "Spreizung %.2f"},
    {"Wall", "Wand"},
    {"Wall %.2f", "Wand %.2f"},
    {"Taper end",
     "Ende verjüngen"},
    {"Taper end %.2f",
     "Ende verjüngen %.2f"},
    {"Taper start",
     "Anfang verjüngen"},
    {"Taper start %.2f",
     "Anfang verjüngen %.2f"},
    {"Thickness %.2f",
     "Dicke %.2f"},
    {"Triangle",
     "Dreieck"},
    {"Spin %.0f\xc2\xb0",
     "Drehung %.0f°"},
    {"Turn %.0f\xc2\xb0",
     "Drehen %.0f°"},
    {"Turns the cross-section about the curve, in degrees.",
     "Dreht den Querschnitt um die Kurve, in Grad."},
    {"Delete Point", "Punkt löschen"},
    {"Ends", "Enden"},
    {"Even edges", "Gleichmäßige Kanten"},
    {"Fixed", "Fest"},
    {"Insert Point", "Punkt einfügen"},
    {"Distance %.2f", "Abstand %.2f"},
    {"New Part", "Neues Teil"},
    {"(point %d selected)", "(Punkt %d ausgewählt)"},
    {"%d points", "%d Punkte"},
    {"Pressure %.2f", "Druck %.2f"},
    {"Radius %.4g", "Radius %.4g"},
    {"Draw Tube", "Röhre zeichnen"},
    {"Result", "Ergebnis"},
    {"Rounded", "Abgerundet"},
    {"Select a Tube Part to edit its points.", "Wähle ein Röhrenteil, um dessen Punkte zu bearbeiten."},
    {"Smoothing %.2f", "Glättung %.2f"},
    {"Snap to surfaces", "An Oberflächen einrasten"},
    {"Add a point halfway between the selected point and the next one.",
     "Füge einen Punkt auf halbem Weg zwischen dem ausgewählten Punkt und dem nächsten hinzu."},
    {"Bake re-sweeps the tube in triangles of one size (good for dynamic topology) instead of keeping its quads.",
     "Bake führt die Röhre in Dreiecken einheitlicher Größe neu aus (gut für dynamische Topologie), "
     "statt ihre Quads zu behalten."},
    {"Delete the selected point (the one last dragged, in orange). Alt+click a point does the same.",
     "Lösche den ausgewählten Punkt (den zuletzt gezogenen, in Orange). Alt+Klick auf einen Punkt tut "
     "dasselbe."},
    {"Drag anywhere in the view to draw a clay tube in the air, like a 3D pen: on the model or off it. Pen pressure makes it thinner, Symmetry X draws the mirror copy. Alt+drag still moves the view.",
     "Ziehe irgendwo in die Ansicht, um wie mit einem 3D-Stift eine Tonröhre in die Luft zu zeichnen: "
     "auf dem Modell oder daneben. Stiftdruck macht sie dünner, Symmetrie X zeichnet die gespiegelte "
     "Kopie. Alt+Ziehen bewegt weiterhin die Ansicht."},
    {"Each stroke goes into the active Part, with even edge lengths close to that Part's own, ready for dynamic topology.",
     "Jeder Strich fließt in das aktive Teil ein, mit gleichmäßigen Kantenlängen nahe denen des Teils "
     "selbst, bereit für dynamische Topologie."},
    {"Each stroke is carved out of the active Part: where the tube lies on the surface it cuts a groove as deep as its radius, and where it runs through, a channel. The view previews the cut while you draw; one undo step. Needs a Part with no subdivision levels (the result is a plain mesh).",
     "Jeder Strich wird aus dem aktiven Teil herausgearbeitet: Wo die Röhre auf der Oberfläche liegt, "
     "schneidet sie eine Rille so tief wie ihr Radius, und wo sie hindurchgeht, einen Kanal. Die Ansicht "
     "zeigt während des Zeichnens eine Vorschau des Schnitts; ein Rückgängig-Schritt. Erfordert ein Teil "
     "ohne Unterteilungsstufen (das Ergebnis ist ein einfaches Mesh)."},
    {"Each stroke makes a Tube Part whose points stay editable until Bake.",
     "Jeder Strich erzeugt ein Röhrenteil, dessen Punkte bis zum Bake bearbeitbar bleiben."},
    {"Flat ends (for new tubes, and the active Tube Part).",
     "Flache Enden (für neue Röhren und das aktive Röhrenteil)."},
    {"How much a light touch of the pen thins the tube. 0: the same thickness all along.",
     "Wie stark eine leichte Berührung des Stifts die Röhre verjüngt. 0: durchgehend gleiche Dicke."},
    {"How much the stroke's wobble is smoothed out before the tube is made.",
     "Wie stark das Zittern des Strichs geglättet wird, bevor die Röhre erzeugt wird."},
    {"How thick new tubes are, as a radius on screen at the depth you draw at.",
     "Wie dick neue Röhren sind, als Radius auf dem Bildschirm in der Tiefe, in der du zeichnest."},
    {"Make the active Tube Part a plain mesh to sculpt. Its points can't be edited after this (undo brings them back).",
     "Mache das aktive Röhrenteil zu einem einfachen Netz zum Bildhauen. Seine Punkte können danach "
     "nicht mehr bearbeitet werden (Rückgängig stellt sie wieder her)."},
    {"Round ends (for new tubes, and the active Tube Part).",
     "Runde Enden (für neue Röhren und das aktive Röhrenteil)."},
    {"Smoothing", "Glättung"},
    {"Strokes are drawn at a fixed distance from the camera (Depth below); orbit to draw at another angle.",
     "Striche werden in festem Abstand zur Kamera gezeichnet (Tiefe unten); kreise, um aus einem "
     "anderen Winkel zu zeichnen."},
    {"Strokes are drawn at the depth of the surface under the pen where they start; started off the model, at the depth where the last stroke ended (or the pivot).",
     "Striche werden in der Tiefe der Oberfläche unter dem Stift gezeichnet, wo sie beginnen; abseits "
     "des Modells begonnen, in der Tiefe, in der der letzte Strich endete (oder am Drehpunkt)."},
    {"Strokes are drawn on the plane through the view's pivot, facing you.",
     "Striche werden auf der Ebene durch den Drehpunkt der Ansicht dir zugewandt gezeichnet."},
    {"Where the pen is over a surface, the tube lies on it (half sunk in), and off it the stroke carries on in the air from where it left the surface. Off: every point lies on the drawing plane.",
     "Wo sich der Stift über einer Oberfläche befindet, liegt die Röhre darauf (halb versenkt), und "
     "daneben wird der Strich in der Luft von dort fortgeführt, wo er die Oberfläche verlassen hat. "
     "Aus: Jeder Punkt liegt auf der Zeichenebene."},
    {"%s, %s: %s render profile",
     "%s, %s: %s-Renderprofil"},
    {"Change it any time in",
     "Jederzeit änderbar in"},
    {"Compute",
     "Berechnen"},
    {"Everything this computer can safely give to sculpting speed, in one click: antialiasing off and a lighter view while you sculpt and orbit (full quality the moment you stop), and the top budgets of the tier this machine carries. It never goes past what the memory holds. Off puts everything back as you set it. Remembered on this computer.",
     "Alles, was dieser Computer sicher für die Bildhauergeschwindigkeit hergeben kann, mit einem "
     "Klick: Antialiasing aus und eine leichtere Ansicht beim Bildhauen und Kreisen (volle Qualität, "
     "sobald du anhältst), und die Spitzenbudgets der Stufe, die dieser Rechner unterstützt. Es "
     "übersteigt niemals den vorhandenen Speicher. Aus setzt alles so zurück, wie du es eingestellt "
     "hast. Wird auf diesem Computer gespeichert."},
    {"Graphics card",
     "Grafikkarte"},
    {"Performance tier",
     "Leistungsstufe"},
    {"Put this card away. It doesn't come back on this computer; the tier is in Preferences > Performance.",
     "Diese Karte verwerfen. Sie wird auf diesem Computer nicht wieder angezeigt; die Stufe befindet "
     "sich in Voreinstellungen > Leistung."},
    {"Preferences > Performance",
     "Voreinstellungen > Leistung"},
    {"Render profile",
     "Renderprofil"},
    {"Render profile: automatic",
     "Renderprofil: Automatisch"},
    {"The hardware tier SculptForge runs at on this computer. Click for what it turns on and to change it (Preferences > Performance).",
     "Die Hardware-Stufe, auf der SculptForge auf diesem Computer läuft. Klicke hier, um zu sehen, "
     "was sie aktiviert, und um sie zu ändern (Voreinstellungen > Leistung)."},
    {"The hardware tier this computer runs at, why, and what it turns on (Preferences > Performance).",
     "Die Hardware-Stufe, auf der dieser Computer läuft, warum und was sie aktiviert "
     "(Voreinstellungen > Leistung)."},
    {"Tuned for your machine",
     "Für dein Gerät optimiert"},
    {"Turned on:",
     "Aktiviert:"},
    {"What this computer can carry beyond the essentials: bigger Focus Detail caches, 16K textures and the levels to come switch on by themselves where they fit, never where they don't. Every tier sculpts smoothly; nothing is sent anywhere.",
     "Was dieser Computer über das Wesentliche hinaus leisten kann: größere Caches für Focus Detail, "
     "16K-Texturen und künftige Stufen schalten sich automatisch dort ein, wo sie passen, niemals "
     "dort, wo sie nicht passen. Jede Stufe modelliert flüssig; nichts wird irgendwohin gesendet."},
    {"What this turns on:",
     "Was dies aktiviert:"},
    {"Where the heavy work runs: on the processor (CPU) or the graphics card (GPU). Auto takes the GPU only where it measured faster on this computer, and never on the Essential tier. If a GPU path fails, that task switches to the CPU and says so once. Tasks without a GPU path yet stay on the CPU.",
     "Wo die rechenintensive Arbeit läuft: auf dem Prozessor (CPU) oder der Grafikkarte (GPU). Auto "
     "nutzt die GPU nur dort, wo sie auf diesem Computer schneller gemessen wurde, und niemals in der "
     "Basis-Stufe. Schlägt ein GPU-Pfad fehl, wechselt diese Aufgabe zur CPU und meldet dies einmal. "
     "Aufgaben ohne bisherigen GPU-Pfad bleiben auf der CPU."},
    {"Which graphics card draws SculptForge, on computers with two (a laptop's integrated and discrete GPU, or two cards). Auto takes the fastest discrete one. It applies the next time SculptForge starts, through the system's own setting (Windows' graphics preference; on Linux, Mesa's DRI_PRIME or NVIDIA's render offload). If that card can't start, SculptForge falls back to the system's choice and says so.",
     "Welche Grafikkarte SculptForge zeichnet, auf Computern mit zwei Karten (integrierte und "
     "dedizierte GPU eines Laptops oder zwei Karten). Auto wählt die schnellste dedizierte Karte. "
     "Dies wird beim nächsten Start von SculptForge über die Systemeinstellung angewendet "
     "(Windows-Grafikeinstellungen; unter Linux Mesas DRI_PRIME oder NVIDIAs Render-Offload). Kann "
     "diese Karte nicht gestartet werden, greift SculptForge auf die Systemauswahl zurück und meldet "
     "dies."},
    {"free",
     "frei"},
    {"RAM used by SculptForge",
     "Von SculptForge belegter RAM"},
    {"RAM free",
     "Freier RAM"},
    {"Graphics card memory in use (all programs)",
     "Verwendeter Grafikkartenspeicher (alle Programme)"},
    {"Graphics card memory free",
     "Freier Grafikkartenspeicher"},
    {"This graphics card doesn't report its memory use",
     "Diese Grafikkarte meldet ihre Speichernutzung nicht"},
    {"Updated every second",
     "Sekündlich aktualisiert"},
    // Sandboxed plugins (PanelPlugins.cpp, PanelPacks.cpp)
    {"%s %s by %s, from %s",
     "%s %s von %s, aus %s"},
    {"%s plugin, %s KB",
     "%s-Plugin, %s KB"},
    {"Add Part",
     "Teil hinzufügen"},
    {"Defaults",
     "Standardwerte"},
    {"Nothing in this pack runs on install or when a project opens. Its plugins run sandboxed, only when you run them, with time and memory limits; macros list their commands and ask before they first run.",
     "Nichts in diesem Paket wird bei der Installation oder beim Öffnen eines Projekts ausgeführt. "
     "Seine Plugins laufen in einer Sandbox, nur wenn du sie ausführst, mit Zeit- und Speicherlimits; "
     "Makros listen ihre Befehle auf und fragen vor ihrer ersten Ausführung nach."},
    {"Permissions: none. It sees only the mesh it's given and returns a mesh: no files, network, clock or system access.",
     "Berechtigungen: Keine. Es sieht nur das übergebene Netz und gibt ein Netz zurück: kein Datei-, "
     "Netzwerk-, Uhrzeit- oder Systemzugriff."},
    {"Plugins",
     "Plugins"},
    {"Running... %.1f s",
     "Wird ausgeführt... %.1f s"},
    {"Sandboxed: no files, network or system access; time and memory limits.",
     "In Sandbox: Kein Datei-, Netzwerk- oder Systemzugriff; Zeit- und Speicherlimits."},
    {"Settings:",
     "Einstellungen:"},
    {"Turn on again",
     "Wieder aktivieren"},
    {"Turned off:",
     "Deaktiviert:"},
    {"Deformer",
     "Deformer"},
    {"Generator",
     "Generator"},
    // Generate 3D: candidates and the sculpting base (PanelGenerate3D.cpp)
    {"%d of %d ready - %s",
     "%d von %d bereit - %s"},
    {"%zu tris",
     "%zu Tris"},
    {"Candidates",
     "Kandidaten"},
    {"Discard all",
     "Alle verwerfen"},
    {"Each candidate is one generation on your key: %d are billed.",
     "Jeder Kandidat ist eine Generierung über deinen Schlüssel: %d werden abgerechnet."},
    {"For experts: the model as generated stays as a hidden Part right below the sculpting base. Divide the base, then Project Detail from it to bring fine detail back.",
     "Für Experten: Das generierte Modell bleibt als ausgeblendetes Teil direkt unter der "
     "Sculpting-Basis erhalten. Unterteile die Basis und nutze dann Project Detail davon, um feine "
     "Details zurückzuholen."},
    {"Generate a model and pick one first.",
     "Generiere zuerst ein Modell und wähle eines aus."},
    {"How many shapes to make at once, shown side by side so you can pick the strongest form before you spend time sculpting it.",
     "Wie viele Formen gleichzeitig erstellt werden sollen, nebeneinander dargestellt, damit du die "
     "stärkste Form wählen kannst, bevor du Zeit mit dem Bildhauen verbringst."},
    {"Judge the outline (the black shapes), not the detail: a strong silhouette sculpts well. The one you pick becomes a Part.",
     "Beurteile die Umrisse (die schwarzen Formen), nicht die Details: Eine starke Silhouette lässt "
     "sich gut modellieren. Die gewählte Form wird zu einem Teil."},
    {"Keep a high-detail copy (hidden)",
     "Hochdetail-Kopie (ausgeblendet)"},
    {"Keep the others as hidden Parts",
     "Andere als ausgeblendete Teile"},
    {"Moves the sculpting base onto the generated surface. Best after a Divide or two.",
     "Verschiebt die Sculpting-Basis auf die generierte Oberfläche. Am besten nach ein oder zwei "
     "Unterteilungen."},
    {"Off: the ones you don't pick are discarded. On: they stay in the Parts list, hidden, to compare or use later.",
     "Aus: Nicht gewählte werden verworfen. Ein: Sie bleiben ausgeblendet in der Teileliste, um sie "
     "später zu vergleichen oder zu verwenden."},
    {"Pick the strongest form",
     "Wähle die stärkste Form"},
    {"Pick %s",
     "%s wählen"},
    {"Project Detail from the high-detail copy",
     "Project Detail aus Hochdetail-Kopie"},
    {"Same shape as %s",
     "Gleiche Form wie %s"},
    {"Sculpting base",
     "Sculpting-Basis"},
    {"The AI gives the form; SculptForge gives the topology. Use as sculpting base rebuilds the picked model as a clean, even mesh to sculpt on.",
     "Die KI gibt die Form vor; SculptForge liefert die Topologie. \"Als Sculpting-Basis verwenden\" "
     "baut das gewählte Modell als sauberes, gleichmäßiges Netz zum Bildhauen neu auf."},
    {"Then Quad Remesh",
     "Dann Quad Remesh"},
    {"Use as sculpting base",
     "Als Sculpting-Basis verwenden"},
    // Generate 3D: the Result choice and the AI provenance tag (PanelGenerate3D.cpp, PanelParts.cpp, Ui.cpp)
    {"AI: %s",
     "KI: %s"},
    {"Advanced",
     "Erweitert"},
    {"Generate a model and pick one: it stays exactly as generated.",
     "Generiere ein Modell und wähle eines aus: Es bleibt genau so, wie es generiert wurde."},
    {"Rebuilds the picked model as a sculpting base. A pick does this on its own; the button does it again, after Undo or for a model picked as a reference.",
     "Baut das gewählte Modell als Sculpting-Basis neu auf. Eine Auswahl tut dies automatisch; die "
     "Schaltfläche wiederholt es nach Rückgängig oder für ein als Referenz gewähltes Modell."},
    {"Reference",
     "Referenz"},
    {"High fidelity, exactly as generated",
     "Hohe Genauigkeit, genau wie generiert"},
    {"Moderate density, clean quads",
     "Moderate Dichte, saubere Quads"},
    {"The AI gives the form; SculptForge gives the topology. Choose what the model you pick becomes:",
     "Die KI liefert die Form; SculptForge liefert die Topologie. Wähle, wozu das gewählte Modell "
     "werden soll:"},
    {"The model exactly as the service made it, every triangle. Sculpt on a base of your own and Project Detail from it, or export it as it is.",
     "Das Modell genau so, wie der Dienst es erstellt hat, jedes einzelne Dreieck. Sculpte auf einer "
     "eigenen Basis und wende Project Detail darauf an, oder exportiere es unverändert."},
    {"Voxel Remesh, then Quad Remesh: about %d quads with one subdivision level, ready to divide and sculpt. The model as generated stays hidden as a Reference for Project Detail.",
     "Voxel Remesh, dann Quad Remesh: etwa %d Quads mit einer Unterteilungsstufe, bereit zum "
     "Unterteilen und Bildhauen. Das generierte Modell bleibt als Referenz für Project Detail "
     "ausgeblendet."},
    {"Voxel Remesh: one even, watertight surface of about %d triangles. The model as generated stays hidden as a Reference for Project Detail.",
     "Voxel Remesh: eine gleichmäßige, wasserdichte Oberfläche von etwa %d Dreiecken. Das generierte "
     "Modell bleibt als Referenz für Project Detail ausgeblendet."},
    {"generated",
     "generiert"},
    {"reference",
     "Referenz"},
    {"sculpting base",
     "Sculpting-Basis"},
    {"Voxel Remesh first makes one even, watertight surface. Quad Remesh then turns it into clean quads with one subdivision level holding the detail, ready to divide and sculpt. Off: the even triangle surface.",
     "Voxel Remesh erzeugt zuerst eine gleichmäßige, wasserdichte Oberfläche. Quad Remesh verwandelt "
     "sie dann in saubere Quads mit einer Unterteilungsstufe, die die Details enthält, bereit zum "
     "Unterteilen und Bildhauen. Aus: die gleichmäßige Dreiecksoberfläche."},
    {"Ready",
     "Bereit"},
    {"Failed",
     "Fehlgeschlagen"},
    {"Reading the model...",
     "Modell wird gelesen..."},
    {"Sculpting base: Voxel Remesh, then Quad Remesh...",
     "Sculpting-Basis: Voxel Remesh, dann Quad Remesh..."},
    {"Sculpting base: Voxel Remesh...",
     "Sculpting-Basis: Voxel Remesh..."},
    // --- Tool > Geometry > Edges (PanelEdges.cpp, #108) ---
    {"Crease", "Crease"},
    {"Crease %.2f", "Crease %.2f"},
    {"Crease the selected edges by the Crease value (1 = fully sharp), for subdivision. Creased edges show tinted on the base level.", "Versehen die ausgewählten Kanten mit einem Crease-Wert (1 = vollständig scharf) für die "
     "Unterteilung. Kanten mit Crease werden auf der Basisebene getönt dargestellt."},
    {"How sharp Crease makes the selected edges: 1 is fully sharp, lower values are softer.", "Wie scharf Crease die ausgewählten Kanten macht: 1 ist vollkommen scharf, niedrigere Werte sind "
     "weicher."},
    {"Remove the crease from the selected edges.", "Entferne den Crease von den ausgewählten Kanten."},
    {"Uncrease", "Crease aufheben"},
    {"creased", "mit Crease"},
    {"Add every edge that touches a selected one.", "Füge jede Kante hinzu, die eine ausgewählte berührt."},
    {"Add the open (border) edges: the rims of holes and of open surfaces.", "Füge die offenen Kanten (Randkanten) hinzu: die Ränder von Löchern und offenen Oberflächen."},
    {"Deselect All", "Abwählen"},
    {"Deselect every edge.", "Wähle alle Kanten ab."},
    {"Drop the selected edges at the loose ends of the selection (Shrink takes back what Grow added; closed loops keep every edge).", "Entferne die ausgewählten Kanten an den losen Enden der Auswahl (Verkleinern nimmt zurück, was "
     "Vergrößern hinzugefügt hat; geschlossene Loops behalten jede Kante)."},
    {"Edges", "Kanten"},
    {"Edges mode", "Kantenmodus"},
    {"Edges mode selects edges of the base level", "Kantenmodus wählt Kanten der Basisebene aus"},
    // --- Tool > Polygon > Extrude (core/PolyExtrude.cpp op labels and help, shown by PanelPolygon.cpp) ---
    {"Extrude", "Extrudieren"},
    {"Dissolve",
     "Auflösen"},
    {"Collapse",
     "Kollabieren"},
    {"Remove leftover points",
     "Übrige Punkte entfernen"},
    {"Remove the selected edges and keep the surface: the faces on both sides of each edge become one face, and a whole edge loop merges the strip it ran through. Points left with only two edges go too, so a quad mesh stays quads. Borders, UV seams and edges that would leave a hole are left alone and counted. One undo step; the merged faces stay selected.",
     "Entfernt die ausgewählten Kanten und erhält die Oberfläche: Die Flächen auf beiden Seiten jeder Kante werden zu einer Fläche, und eine ganze Kantenschleife verschmilzt den Streifen, durch den sie verläuft. Punkte, an denen nur noch zwei Kanten bleiben, werden ebenfalls entfernt, sodass ein Quad-Mesh aus Quads bestehen bleibt. Ränder, UV-Nähte und Kanten, die ein Loch hinterlassen würden, bleiben unberührt und werden gezählt. Ein Rückgängig-Schritt; die verschmolzenen Flächen bleiben ausgewählt."},
    {"Weld all the selected points (or the points of the selected edges or faces) into one point at their centre: close a gap, join two corners, or pull a whole face or edge to a single corner. Faces left with fewer than three corners go. One undo step; the merged point stays selected.",
     "Verschweißt alle ausgewählten Punkte (oder die Punkte der ausgewählten Kanten oder Flächen) zu einem Punkt in ihrer Mitte: Schließt eine Lücke, verbindet zwei Ecken oder zieht eine ganze Fläche oder Kante auf eine einzige Ecke zusammen. Flächen mit weniger als drei Ecken werden entfernt. Ein Rückgängig-Schritt; der verschmolzene Punkt bleibt ausgewählt."},
    {"Shrink each connected group of selected points to one point at its own centre: every selected edge, or every run of selected faces, becomes a point; groups apart from each other stay apart (Merge joins them into one). Faces left with fewer than three corners go. One undo step.",
     "Schrumpft jede zusammenhängende Gruppe ausgewählter Punkte auf einen Punkt in ihrer eigenen Mitte: Jede ausgewählte Kante oder jede zusammenhängende Reihe ausgewählter Flächen wird zu einem Punkt; voneinander getrennte Gruppen bleiben getrennt (Verschmelzen fügt sie zu einem zusammen). Flächen mit weniger als drei Ecken werden entfernt. Ein Rückgängig-Schritt."},
    {"Also remove the points the dissolve leaves with only two edges (the straight-through points of a loop). Off: they stay as extra corners of the merged faces.",
     "Entfernt auch die Punkte, die beim Auflösen mit nur noch zwei Kanten übrig bleiben (die durchlaufenden Punkte einer Schleife). Aus: Sie bleiben als zusätzliche Ecken der verschmolzenen Flächen erhalten."},
    {"The gizmo's axes follow the surface where the pivot was snapped (Y along the normal) and turn with your rotations, for moving a part along itself. In Polygon mode: the average normal of the selected points, edges or faces, so Move and Scale work along a curved or angled surface (on by default; World: the world's axes).",
     "Die Achsen des Gizmos folgen der Oberfläche, an der der Pivot eingerastet wurde (Y entlang der Normale), und drehen sich mit deinen Rotationen mit, um ein Teil entlang seiner selbst zu verschieben. Im Polygon-Modus: die durchschnittliche Normale der ausgewählten Punkte, Kanten oder Flächen, sodass Verschieben und Skalieren entlang einer gekrümmten oder geneigten Oberfläche funktionieren (standardmäßig ein; Welt: die Weltachsen)."},
    {"Box select from empty space", "Box-Auswahl aus dem leeren Raum"},
    {"Off: a drag from empty space turns the view, as in sculpting (Alt, the right or middle button and Space still navigate too). On, with Lock camera on, or holding Shift (add) or Ctrl (remove): a drag from empty space draws a selection box. A drag that starts on the model always selects. Remembered in the preferences.",
     "Aus: Ein Ziehen aus dem leeren Raum dreht die Ansicht, wie beim Sculpten (Alt, die rechte oder mittlere Taste und Leertaste navigieren ebenfalls). An, mit Kamera sperren oder bei gedrückter Umschalt- (hinzufügen) oder Strg-Taste (entfernen): Ein Ziehen aus dem leeren Raum zieht einen Auswahlrahmen auf. Ein Ziehen, das auf dem Modell beginnt, wählt immer aus. Wird in den Einstellungen gemerkt."},
    {"Auto Face group",
     "Auto-Flächengruppe"},
    {"Every operation that makes new faces (Extrude walls, Inset rim, Bevel, Span) puts them in one new face group of its own, so one double-click selects them. Off: each keeps its own setting (Inset's rim and Bevel's New face group checkboxes). Remembered in the preferences.",
     "Jede Operation, die neue Flächen erzeugt (Extrudieren-Wände, Einsetzen-Rand, Abschrägen, Überspannen), legt sie in eine eigene neue Flächengruppe, sodass sie sich per Doppelklick auswählen lassen. Aus: Jede behält ihre eigene Einstellung (die Kontrollkästchen für Rand bei Einsetzen und Neue Flächengruppe bei Abschrägen). Wird in den Einstellungen gemerkt."},
    {"Inset", "Inset"},
    {"Individual", "Einzeln"},
    {"Even thickness", "Gleichmäßige Dicke"},
    {"Keep shape", "Form beibehalten"},
    {"Close bottom", "Unterseite schließen"},
    {"A whole open patch (a plane, a sheet) gets its back closed, so the result is solid; a selection on a closed Part is unchanged.", "Ein ganzes offenes Flächenstück (eine Ebene, ein Blatt) bekommt seine Rückseite geschlossen, sodass das Ergebnis massiv ist; eine Auswahl auf einem geschlossenen Teil bleibt unverändert."},
    {"Edges along normals", "Kanten entlang Normalen"},
    {"Push the selected faces out along their normals (in, with a negative distance) with new side walls, as one region or face by face; selected open border edges extrude into a strip along the surface.", "Schiebe die ausgewählten Flächen entlang ihrer Normalen heraus (hinein bei negativem Abstand) "
     "mit neuen Seitenwänden, als ein Bereich oder Fläche für Fläche; ausgewählte offene Randkanten "
     "werden zu einem Streifen entlang der Oberfläche extrudiert."},
    {"How far out, as a fraction of the Part's size (negative: in).", "Wie weit heraus, als Bruchteil der Größe des Teils (negativ: hinein)."},
    {"Narrow the cap first by this much (a fraction of the selected region's narrowest width, per region), so the walls slant in.", "Verenge den Deckel zuerst um diesen Wert (ein Bruchteil der schmalsten Breite des ausgewählten "
     "Bereichs, pro Bereich), sodass die Wände nach innen abfallen."},
    {"Each face on its own, with a groove between neighbours, instead of the connected region.", "Jede Fläche einzeln, mit einer Nut zwischen Nachbarn, statt als zusammenhängender Bereich."},
    {"Where the selection bends, every face still moves the full distance along its own normal.", "Wo sich die Auswahl biegt, bewegt sich jede Fläche dennoch um den vollen Abstand entlang ihrer "
     "eigenen Normale."},
    {"Move the whole region along one direction (its average normal) so it keeps its shape.", "Bewege den gesamten Bereich entlang einer Richtung (seiner gemittelten Normale), damit er seine "
     "Form behält."},
    {"Edges: the strip stands on the surface instead of extending it.", "Kanten: Der Streifen steht auf der Oberfläche, statt sie zu verlängern."},
    // --- Tool > Polygon (Polygon mode, PanelPolygon.cpp) ---
    {"By Group", "Nach Gruppe"},
    {"Extend each selected edge to its edge loop: across the quads, on through every vertex with four edges, until it comes back round or meets a pole or a border (a double-click on an edge does the same).", "Erweitere jede ausgewählte Kante zu ihrem Kanten-Loop: über die Quads hinweg, weiter durch "
     "jeden Vertex mit vier Kanten, bis er zurückkehrt oder auf einen Pol oder Rand trifft (ein "
     "Doppelklick auf eine Kante tut dasselbe)."},
    {"Extend each selected edge to its edge ring: the edges across the quads beside it, on until the ring comes back round or meets a triangle or a border (what an added edge loop would cut through).", "Erweitere jede ausgewählte Kante zu ihrem Kanten-Ring: die Kanten quer über die Quads daneben, "
     "weiter bis der Ring zurückkehrt oder auf ein Dreieck oder einen Rand trifft (was ein "
     "hinzugefügter Kanten-Loop durchtrennen würde)."},
    {"Extend the selection to the whole face groups the selected faces are in (a double-click on a face does the same).", "Erweitere die Auswahl auf die gesamten Flächengruppen, in denen sich die ausgewählten Flächen "
     "befinden (ein Doppelklick auf eine Fläche tut dasselbe)."},
    {"Model with polygons: select Points, Edges or Faces of the Part on the model (click, Shift adds, Ctrl removes, drag a box; double-click an edge for its loop, a face for its face group), move them with the Transform gizmo and run the operations below on them. For low and medium-density meshes without subdivision or Micro levels. Esc, the button or any brush goes back to sculpting.", "Modelliere mit Polygonen: Wähle Punkte, Kanten oder Flächen des Teils auf dem Modell aus "
     "(Klick, Shift fügt hinzu, Ctrl entfernt, Rahmen aufziehen; Doppelklick auf eine Kante für ihren "
     "Loop, auf eine Fläche für ihre Flächengruppe), bewege sie mit dem Transformieren-Gizmo und "
     "führe die folgenden Operationen darauf aus. Für Netze geringer und mittlerer Dichte ohne "
     "Unterteilungs- oder Micro-Stufen. Esc, die Schaltfläche oder ein beliebiger Pinsel kehrt zum "
     "Bildhauen zurück."},
    {"Operations", "Operationen"},
    {"Polygon", "Polygon"},
    {"Polygon mode", "Polygonmodus"},
    {"Polygon mode selects points, edges and faces of the Part to model with", "Polygonmodus wählt Punkte, Kanten und Flächen des Teils zum Modellieren aus"},
    {"Ring", "Ring"},
    {"Only within selection", "Nur innerhalb der Auswahl"},
    {"Open Edges", "Offene Kanten"},
    {"Select by Angle", "Nach Winkel"},
    {"Select by Angle keeps only the edges among those selected now (e.g. a loop's sharp stretch).", "Nach Winkel auswählen behält nur die Kanten unter den aktuell ausgewählten (z. B. den scharfen "
     "Abschnitt eines Loops)."},
    {"Select by Angle takes the edges where the faces on either side meet at more than this many degrees (0 = flat). 30 finds the hard edges of most models; lower finds softer ones too.", "Nach Winkel auswählen nimmt die Kanten, bei denen die Flächen beiderseits in einem Winkel von "
     "mehr als so vielen Grad zusammentreffen (0 = flach). 30 findet die harten Kanten der meisten "
     "Modelle; niedrigere Werte finden auch weichere."},
    {"Select edges of the base level on the model, for edge creases: click an edge, Shift+click adds, Ctrl+click removes, double-click takes its edge loop. A Part with subdivision levels steps down to Level 1 (its base) first. Click the button again to sculpt.", "Wähle Kanten der Basisebene auf dem Modell für Kantenfalten aus: Klick auf eine Kante, "
     "Shift+Klick fügt hinzu, Ctrl+Klick entfernt, Doppelklick nimmt ihren Kanten-Loop. Ein Teil mit "
     "Unterteilungsstufen wechselt zuerst auf Stufe 1 (seine Basis) herunter. Klicke die Schaltfläche "
     "erneut, um zu sculpten."},
    {"Select every edge where the faces on either side meet at more than the Angle (30 degrees by default): the hard edges of a model. With Only within selection it keeps just those among the edges selected now.", "Wähle jede Kante aus, bei der die Flächen beiderseits in einem größeren Winkel als dem Winkel "
     "(standardmäßig 30 Grad) zusammentreffen: die harten Kanten eines Modells. Mit \"Nur innerhalb "
     "der Auswahl\" bleiben nur diejenigen unter den aktuell ausgewählten Kanten erhalten."},
    {"Select the edges that aren't selected, and drop those that are.", "Wähle die Kanten aus, die nicht ausgewählt sind, und hebe die Auswahl der übrigen auf."},
    // --- AI: the first-use notice for online services (PanelAiConsent.cpp, ai/Consent.h) ---
    {"Send to %s?", "An %s senden?"},
    {"What", "Was"},
    {"To", "An"},
    {"Pays", "Zahlt"},
    {"your brush description and the current brush settings", "deine Pinselbeschreibung und die aktuellen Pinseleinstellungen"},
    {"this image (framed, up to 1024 px)", "dieses Bild (eingepasst, bis zu 1024 px)"},
    {"your description of the model", "deine Beschreibung des Modells"},
    {"a check that the server answers, then your image or description", "eine Prüfung, ob der Server antwortet, dann dein Bild oder deine Beschreibung"},
    {"Free: Pollinations.ai pays (rate limited), no account", "Kostenlos: Pollinations.ai übernimmt die Kosten (ratenbegrenzt), kein Konto"},
    {"Free: Hugging Face's shared GPUs (a daily allowance on your account or connection)", "Kostenlos: Geteilte GPUs von Hugging Face (ein tägliches Kontingent für dein Konto oder deine "
     "Verbindung)"},
    {"You: billed per generation to your fal.ai key", "Du: pro Generierung über deinen fal.ai-Schlüssel abgerechnet"},
    {"You: billed per generation to your Meshy key", "Du: pro Generierung über deinen Meshy-Schlüssel abgerechnet"},
    {"You: billed per generation to your Hyper3D key", "Du: pro Generierung über deinen Hyper3D-Schlüssel abgerechnet"},
    {"You: billed to your Anthropic (Claude) key", "Du: über deinen Anthropic-Schlüssel (Claude) abgerechnet"},
    {"You: billed to your OpenAI key", "Du: über deinen OpenAI-Schlüssel abgerechnet"},
    {"You: billed to your OpenRouter key", "Du: über deinen OpenRouter-Schlüssel abgerechnet"},
    {"You: billed to your API key", "Du: Abrechnung über deinen API-Schlüssel"},
    {"Whoever runs that server (your key, if you added one)", "Wer diesen Server betreibt (dein Schlüssel, falls hinzugefügt)"},
    {"Whoever runs that ComfyUI server", "Wer diesen ComfyUI-Server betreibt"},
    {"Your sculpt stays on this computer. Asked once per service; Preferences > AI can revoke it.", "Dein Modell bleibt auf diesem Computer. Wird einmal pro Dienst abgefragt; Voreinstellungen > KI "
     "kann dies widerrufen."},
    {"Allow", "Erlauben"},
    {"Use local instead", "Stattdessen lokal verwenden"},
    {"Set up local", "Lokal einrichten"},
    {"Looking for a model on this computer...", "Suche nach einem Modell auf diesem Computer..."},
    {"Runs on this computer: nothing leaves it", "Läuft auf diesem Computer: Nichts verlässt ihn"},
    {"No local model found: how to run one (User Guide)", "Kein lokales Modell gefunden: So wird eines ausgeführt (Benutzerhandbuch)"},
    {"Online AI services", "Online-KI-Dienste"},
    {"Before the first request to a service on someone else's computer, SculptForge says what is sent and asks. Models on this computer never ask.", "Vor der ersten Anfrage an einen Dienst auf einem fremden Computer teilt SculptForge mit, was "
     "gesendet wird, und fragt nach. Modelle auf diesem Computer fragen nie nach."},
    {"Blocked by your studio", "Durch dein Studio blockiert"},
    {"Allowed by your studio", "Durch dein Studio erlaubt"},
    {"Allowed", "Erlaubt"},
    {"Asks first", "Fragt zuerst"},
    {"Revoke", "Widerrufen"},
    // Voxel Remesh up to 4096 (PanelRetopo.cpp)
    {"Estimate",
     "Schätzung"},
    {"About %s triangles",
     "Ungefähr %s Dreiecke"},
    {"About %s triangles, ~%s of memory",
     "Ungefähr %s Dreiecke, ~%s Speicher"},
    {"About %s triangles, needs ~%s, %s free",
     "Ungefähr %s Dreiecke, benötigt ~%s, %s frei"},
    {"About %s triangles, needs ~%s, %s free (may use swap)",
     "Ungefähr %s Dreiecke, benötigt ~%s, %s frei (kann Swap nutzen)"},
    {"Proceed anyway",
     "Trotzdem fortfahren"},
    {"Remesh may use swap",
     "Remesh nutzt möglicherweise Swap"},
    {"This needs about %s; %s is free. It may use swap and be slow.",
     "Dies benötigt etwa %s; %s ist frei. Es kann Swap nutzen und langsam sein."},
    {"Voxel Remesh at resolution %d makes about %s triangles.",
     "Voxel Remesh bei Auflösung %d erzeugt etwa %s Dreiecke."},
    {"Your work is saved to the recovery copy first. Cancel in Tool > Remesh stops it and the Part stays as it is. This asks every time. A lower Resolution is lighter.",
     "Deine Arbeit wird zuerst in der Wiederherstellungskopie gespeichert. Abbrechen in Werkzeug > "
     "Remesh stoppt den Vorgang und das Teil bleibt, wie es ist. Dies wird jedes Mal abgefragt. Eine "
     "niedrigere Auflösung ist ressourcenschonender."},
    {"About how many triangles Voxel Remesh makes at this Resolution, from the Part's surface area (fine detail smaller than a voxel counts, so a dense scan comes out lower). Above 512 also the memory the remesh needs; in orange when that is more than is free now but could run on swap (slow), in red when the computer can't hold it at all.",
     "Ungefähr wie viele Dreiecke Voxel Remesh bei dieser Auflösung anhand der Oberfläche des Teils "
     "erzeugt (feine Details kleiner als ein Voxel zählen mit, daher fällt ein dichter Scan geringer "
     "aus). Über 512 auch der vom Remesh benötigte Speicher; in Orange, wenn dies mehr als der "
     "aktuell freie Speicher ist, aber über Swap laufen könnte (langsam), in Rot, wenn der Computer "
     "ihn überhaupt nicht fassen kann."},
    {"Voxels across the model, 4 to 4096: higher keeps more detail and makes more triangles (about 4x for each doubling). 4 to 16 gives about 100 to 2,000 triangles to start a sculpt from; a loose piece smaller than a voxel can vanish (the status line says so). The buttons under it jump to Coarse, Medium, Fine and Very fine. The line under the buttons estimates the result. Above 512 a remesh can make tens of millions of triangles and take minutes; it asks once first. If it needs more than the free memory it asks every time (swap makes it slow), and it won't start if the computer can't hold it at all. Ctrl+click or double-click to type a value; Medium goes back to 200.",
     "Voxel über das Modell, 4 bis 4096: Höhere Werte erhalten mehr Details und erzeugen mehr Dreiecke (etwa 4x pro Verdopplung). 4 bis 16 ergeben etwa 100 bis 2.000 Dreiecke als Startpunkt zum Sculpten; ein loses Teil, das kleiner als ein Voxel ist, kann verschwinden (die Statuszeile weist darauf hin). Die Schaltflächen darunter springen zu Grob, Mittel, Fein und Sehr fein. Die Zeile unter den Schaltflächen schätzt das Ergebnis. Über 512 kann ein Remesh zig Millionen Dreiecke erzeugen und Minuten dauern; es fragt vorher einmal nach. Wenn mehr als der freie Speicher benötigt wird, fragt es jedes Mal nach (Swap macht es langsam), und es startet gar nicht erst, wenn der Computer es überhaupt nicht fassen kann. Strg+Klick oder Doppelklick, um einen Wert einzugeben; Mittel setzt auf 200 zurück."},
    {"High resolution remesh",
     "Hochauflösendes Remesh"},
    {"Voxel Remesh at resolution %d makes about %s triangles and needs about %s of memory (%s free).",
     "Voxel Remesh bei Auflösung %d erzeugt etwa %s Dreiecke und benötigt etwa %s Speicher (%s frei)."},
    {"It can take a few minutes; Cancel in Tool > Remesh stops it and the Part stays as it is. This won't ask again until the Resolution goes back to 512 or less.",
     "Es kann einige Minuten dauern; Abbrechen in Werkzeug > Remesh stoppt den Vorgang und das Teil "
     "bleibt, wie es ist. Dies wird erst wieder abgefragt, wenn die Auflösung wieder auf 512 oder "
     "weniger sinkt."},
    {"Sculpting that many triangles needs a fast computer: Decimate or a lower Resolution makes it lighter.",
     "Das Bildhauen so vieler Dreiecke erfordert einen schnellen Computer: Dezimieren oder eine "
     "niedrigere Auflösung macht es ressourcenschonender."},
    // Panels in windows of their own (PanelWindows.cpp)
    {"Back in the main window", "Zurück im Hauptfenster"},
    {"Controls in its own window", "Steuerung in eigenem Fenster"},
    {"In a window of its own", "In eigenem Fenster"},
    {"Show it", "Anzeigen"},
    {"Move Controls to a window of its own, to keep on another monitor. It opens there next time too.", "Steuerung in ein eigenes Fenster verschieben, um sie auf einem anderen Monitor zu behalten. Sie "
     "öffnet sich beim nächsten Mal ebenfalls dort."},
    {"Move the guide to a window of its own, to keep on another monitor. It opens there next time too.", "Den Leitfaden in ein eigenes Fenster verschieben, um ihn auf einem anderen Monitor zu behalten. "
     "Er öffnet sich beim nächsten Mal ebenfalls dort."},
    {"Move this palette to a window of its own, to keep on another monitor or a pen display. Close that window to bring it back. It opens there next time too.", "Diese Palette in ein eigenes Fenster verschieben, um sie auf einem anderen Monitor oder "
     "Stiftdisplay zu behalten. Schließe dieses Fenster, um sie zurückzuholen. Sie öffnet sich beim "
     "nächsten Mal ebenfalls dort."},
    {"Open Controls (every shortcut and gesture) in a window of its own, to keep on another monitor.", "Steuerung (alle Kurzbefehle und Gesten) in einem eigenen Fenster öffnen, um sie auf einem "
     "anderen Monitor zu behalten."},
    {"Open in its own window", "In eigenem Fenster öffnen"},
    {"Open the User Guide in a window of its own, to keep on another monitor. It opens there next time too.", "Das Benutzerhandbuch in einem eigenen Fenster öffnen, um es auf einem anderen Monitor zu "
     "behalten. Es öffnet sich beim nächsten Mal ebenfalls dort."},
    {"Put this panel back in the main window. Preferences > Saving & Layouts > Reset panel windows puts all of them back.", "Dieses Bedienfeld zurück ins Hauptfenster verschieben. Voreinstellungen > Speichern & Layouts > "
     "Bedienfeldfenster zurücksetzen setzt alle zurück."},
    {"Reset panel windows", "Bedienfeldfenster zurücksetzen"},
    {"User Guide in its own window", "Benutzerhandbuch in eigenem Fenster"},
    {"Alt+drag to add or move. Right-click an entry to remove it.", "Alt+Ziehen zum Hinzufügen oder Verschieben. Rechtsklick auf einen Eintrag, um ihn zu entfernen."},
    {"Drop on My Panel to add", "Auf \"Mein Panel\" ablegen zum Hinzufügen"},
    {"Drop on My Panel to move, elsewhere to remove", "Auf \"Mein Panel\" ablegen zum Verschieben, woanders zum Entfernen"},
    {"Drop on My Panel or a shelf to add", "Auf \"Mein Panel\" oder einer Leiste ablegen zum Hinzufügen"},
    {"Drop on My Panel or a shelf to move, elsewhere to remove", "Auf \"Mein Panel\" oder einer Leiste ablegen zum Verschieben, woanders zum Entfernen"},
    {"Hold Alt and drag a button, or a section's title, from any palette into this panel. Right-click an entry to remove it.", "Halte Alt und ziehe eine Schaltfläche oder einen Abschnittstitel aus einer beliebigen Palette "
     "in dieses Bedienfeld. Rechtsklick auf einen Eintrag, um ihn zu entfernen."},
    {"My Panel", "Mein Panel"},
    {"Add to My Panel", "Zu \"Mein Panel\" hinzufügen"},
    {"Add to the top shelf", "Zur oberen Leiste hinzufügen"},
    {"Add to the left shelf", "Zur linken Leiste hinzufügen"},
    {"Add to the right shelf", "Zur rechten Leiste hinzufügen"},
    {"Add to the bottom shelf", "Zur unteren Leiste hinzufügen"},
    {"Remove from My Panel", "Aus \"Mein Panel\" entfernen"},
    {"Your own panel, floating at the cursor: the buttons, controls and sections you dragged into it (hold Alt and drag from any palette). Press the key again, or Esc, to close it. It is also a palette (Edit > My Panel) for a tray, and can be moved to a window of its own.", "Dein eigenes Bedienfeld, freischwebend am Mauszeiger: die Schaltflächen, Steuerelemente und "
     "Abschnitte, die du hineingezogen hast (halte Alt und ziehe aus einer beliebigen Palette). "
     "Drücke die Taste erneut oder Esc, um es zu schließen. Es ist auch eine Palette (Bearbeiten > "
     "Mein Panel) für eine Ablage und kann in ein eigenes Fenster verschoben werden."},
    {"Add images...",
     "Bilder hinzufügen..."},
    {"Adjust Reference",
     "Referenz anpassen"},
    {"Behind the model: centred, 80% of the view's height. In the scene: just behind the model, as tall as it. Both back to the image's own proportions.",
     "Hinter dem Modell: zentriert, 80% der Ansichtshöhe. In der Szene: direkt hinter dem Modell, "
     "genauso hoch wie dieses. Beide zurück zu den Originalproportionen des Bildes."},
    {"Embed",
     "Einbetten"},
    {"Embed in the project",
     "Im Projekt einbetten"},
    {"Flip across",
     "Horizontal spiegeln"},
    {"Flip up/down",
     "Vertikal spiegeln"},
    {"Front reference image",
     "Vorderes Referenzbild"},
    {"Front + side...",
     "Vorne + Seite..."},
    {"GPU memory",
     "GPU-Speicher"},
    {"GPU memory %.1f MB",
     "GPU-Speicher %.1f MB"},
    {"Handles on the selected reference image: drag inside it to move it, a corner to scale it (Shift keeps its proportions). Arrow keys move it, - and = scale it. Click another one to adjust that. Enter or Esc goes back to sculpting.",
     "Anfasser am ausgewählten Referenzbild: Ziehe darin, um es zu verschieben, an einer Ecke zum "
     "Skalieren (Shift behält die Proportionen bei). Pfeiltasten verschieben es, - und = skalieren "
     "es. Klicke auf ein anderes, um jenes anzupassen. Enter oder Esc kehrt zum Bildhauen zurück."},
    {"Hide every reference image, or show them again.",
     "Blende alle Referenzbilder aus oder zeige sie wieder an."},
    {"How strongly the reference image shows over what is behind it.",
     "Wie deutlich das Referenzbild über dem dahinter Liegenden zu sehen ist."},
    {"Locked, Adjust leaves it where it is.",
     "Gesperrt, Anpassen belässt es an Ort und Stelle."},
    {"Mirror the image left to right.",
     "Spiegle das Bild von links nach rechts."},
    {"Mirror the image top to bottom.",
     "Spiegle das Bild von oben nach unten."},
    {"(missing)",
     "(fehlt)"},
    {"(invalid image)",
     "(ungültiges Bild)"},
    {"linked:",
     "verknüpft:"},
    {"Not found:",
     "Nicht gefunden:"},
    {"Off, the reference shows only in this view: renders, exports, project thumbnails and the timelapse leave it out.",
     "Aus: Die Referenz wird nur in dieser Ansicht angezeigt; Renders, Exporte, "
     "Projekt-Miniaturbilder und der Zeitraffer sparen sie aus."},
    {"Pictures that stay in the view while you sculpt, to match against: behind the model, or as a plane at its front, side or top. They never take strokes. Dropping an image on the window while this section shows adds it too.",
     "Bilder, die beim Skulptieren zum Abgleich in der Ansicht bleiben: hinter dem Modell oder als "
     "Ebene vorne, seitlich oder oben. Sie nehmen keine Striche an. Ein Bild auf das Fenster ziehen, "
     "während dieser Bereich angezeigt wird, fügt es ebenfalls hinzu."},
    {"Pictures to sculpt against: behind the model, or planes at its front, side or top. Drop images on the window while this shows.",
     "Bilder zum Abgleich beim Skulptieren: hinter dem Modell oder als Ebenen vorne, seitlich oder "
     "oben. Ziehe Bilder auf das Fenster, während dies angezeigt wird."},
    {"Reference image",
     "Referenzbild"},
    {"Stamp view",
     "Einfrieren"},
    {"Clear all",
     "Alle löschen"},
    {"Frozen views",
     "Eingefrorene Ansichten"},
    {"Take every frozen view off the canvas.",
     "Entfernt alle eingefrorenen Ansichten von der Arbeitsfläche."},
    {"Freeze this view as a picture beside the model, turn, and freeze another to compare angles.",
     "Friere diese Ansicht als Bild neben dem Modell ein, drehe und friere eine weitere ein, um Blickwinkel zu vergleichen."},
    {"%d of %d frozen, %.1f MB of pictures",
     "%d von %d eingefroren, %.1f MB Bilder"},
    {"Freeze the current view as a flat picture down the edge of the canvas. Turn the model and stamp again to compare angles side by side. At most four: the oldest goes. Pictures only, no extra mesh memory; they are not saved with the project.",
     "Friert die aktuelle Ansicht als flaches Bild am Rand der Arbeitsfläche ein. Drehe das Modell und friere erneut ein, um Blickwinkel nebeneinander zu vergleichen. Höchstens vier: das älteste fällt weg. Nur Bilder, kein zusätzlicher Netzspeicher; sie werden nicht mit dem Projekt gespeichert."},
    {"Reference images",
     "Referenzbilder"},
    {"Save the image inside the project, so it opens anywhere. Off, the project keeps only the file's path (a smaller project; the image must stay where it is).",
     "Bild im Projekt speichern, damit es überall geöffnet werden kann. Deaktiviert speichert das "
     "Projekt nur den Dateipfad (kleineres Projekt; das Bild muss am Speicherort bleiben)."},
    {"Show in renders",
     "In Renders anzeigen"},
    {"Show or hide this shelf on its own. Tab over a shelf hides it; its tab on the canvas edge brings it back.",
     "Diese Leiste einzeln ein- oder ausblenden. Tab über einer Leiste blendet sie aus; ihr Reiter am Rand der Arbeitsfläche holt sie zurück."},
    {"Show or hide this reference image.",
     "Dieses Referenzbild anzeigen oder ausblenden."},
    {"Show Reference Images",
     "Referenzbilder anzeigen"},
    {"Side reference image",
     "Seitliches Referenzbild"},
    {"Take this reference image off the view.",
     "Dieses Referenzbild aus der Ansicht entfernen."},
    {"Two images, a front and a side view: each a plane in the scene behind the model, the same height, so the front shows in the Front view and the side in the Right view.",
     "Zwei Bilder, eine Vorder- und eine Seitenansicht: jeweils eine Ebene in der Szene hinter dem "
     "Modell, gleich hoch, sodass die Front in der Ansicht \"Vorne\" und die Seite in der Ansicht "
     "\"Rechts\" angezeigt wird."},
    {"What the reference images' textures take on the graphics card. Images over 4096 pixels are scaled down when they load.",
     "Grafikkartenspeicher, den die Texturen der Referenzbilder belegen. Bilder über 4096 Pixel "
     "werden beim Laden herunterskaliert."},
    // --- The command line of the F3 search (CommandBar.cpp) ---
    {"Search, or say what you want: clay 40, mirror x", "Suchen oder eingeben, was du willst: clay 40, mirror x"},
    {"%s - type a number", "%s - Zahl eingeben"},
    {"%s - name a Part, or say all", "%s - Teil benennen oder all eingeben"},
    {"%s - about %s triangles", "%s - etwa %s Dreiecke"},
    {"%s - %s voxels", "%s - %s Voxel"},
    {"Hide all", "Alle ausblenden"},
    {"Hide all except %s", "Alle außer %s ausblenden"},
    {"Hide %s", "%s ausblenden"},
    {"Show all except %s", "Alle außer %s anzeigen"},
    {"Show only %s", "Nur %s anzeigen"},
    {"Show %s", "%s anzeigen"},
    {"Isolate", "Isolieren"},
    {"Isolate %s", "%s isolieren"},
    // View shadows and AO (PanelView.cpp)
    {"AO softness", "AO-Weichheit"},
    {"AO strength", "AO-Stärke"},
    {"Ambient occlusion", "Ambient Occlusion"},
    {"Creases and hollows darken where the light around the model can't reach. Auto: on when the graphics card has room for it (Standard tier and up).", "Falten und Vertiefungen dunkeln ab, wo das Umgebungslicht nicht hinreicht. Auto: ein, wenn die "
     "Grafikkarte Kapazität dafür hat (ab Standard-Stufe)."},
    {"How dark the occlusion gets.", "Wie dunkel die Verdeckung wird."},
    {"How soft and wide the occlusion looks.", "Wie weich und weit die Verdeckung wirkt."},
    {"How soft the shadows' edges are.", "Wie weich die Schattenkanten sind."},
    {"Add a fill light: cool and soft, from the right, to lift the dark side.", "Aufhelllicht hinzufügen: kühl und weich, von rechts, um die Schattenseite aufzuhellen."},
    {"Add a key light: warm, from the upper left in front; it casts the view's shadows.", "Führungslicht hinzufügen: warm, von vorne links oben; wirft die Schatten der Ansicht."},
    {"Add a rim light: from behind and above, along the silhouette.", "Streiflicht hinzufügen: von hinten und oben, entlang der Silhouette."},
    {"Drag on the ball to move the light around the model (the dot is the light; past the edge it goes round the back and shows as a ring); double-click puts it back where the material has it. Lit Sphere and studio shading.", "An der Kugel ziehen, um das Licht um das Modell zu bewegen (der Punkt ist das Licht; hinter dem "
     "Rand wandert es nach hinten und wird als Ring angezeigt); Doppelklick setzt es auf das Material "
     "zurück. Lit Sphere und Studio-Shading."},
    {"Drag on the ball to move this light around the model (the dot is the light; past the edge it goes round the back and shows as a ring); double-click puts it back where its role starts.", "An der Kugel ziehen, um dieses Licht um das Modell zu bewegen (der Punkt ist das Licht; hinter "
     "dem Rand wandert es nach hinten und wird als Ring angezeigt); Doppelklick setzt es auf die "
     "Ausgangsposition zurück."},
    {"Fill light", "Aufhelllicht"},
    {"Four lights at most: remove one to add another.", "Maximal vier Lichter: Entferne eines, um ein anderes hinzuzufügen."},
    {"How bright this light is. With several lights, the brightest one's intensity is the total they share.", "Wie hell dieses Licht ist. Bei mehreren Lichtern entspricht die Intensität des hellsten Lichts "
     "dem geteilten Gesamtwert."},
    {"How dark the shadows get: 1 is the light's own share, towards 2 they deepen to black.", "Wie dunkel die Schatten werden: 1 ist der Eigenanteil des Lichts, gegen 2 vertiefen sie sich zu "
     "Schwarz."},
    {"Key light", "Führungslicht"},
    {"Lights", "Lichter"},
    {"Rim light", "Streiflicht"},
    {"Shadow strength", "Schattenstärke"},
    {"Shadow strength %.2f", "Schattenstärke %.2f"},
    {"Take this light away.", "Dieses Licht entfernen."},
    {"The light's colour: warm for a key, cool for a fill, white for a rim.", "Lichtfarbe: warm für Führungslicht, kühl für Aufhelllicht, weiß für Streiflicht."},
    {"The view's cast shadows come from this light (Shadows & AO on). One light at most casts them: ticking it here takes them over; with none ticked they come from the material's light or the environment, as before.", "Die geworfenen Schatten der Ansicht stammen von diesem Licht (Schatten & AO aktiv). Maximal ein "
     "Licht wirft Schatten: Hier aktivieren übernimmt sie; ist keines aktiviert, stammen sie wie "
     "zuvor vom Materiallicht oder der Umgebung."},
    {"Up to four lights of your own on top of the material's light or the PBR environment: a Key (the main light; it starts with the view's shadows), a Fill (soft, from the other side) and a Rim (from behind, along the edges). Each has a direction pad, a colour, an intensity and a Shadows tick (one light casts them). Together they add one light's worth of exposure: a second light shares it with the first instead of piling on, up to the strongest light's own intensity. Saved in the project.", "Bis zu vier eigene Lichter zusätzlich zum Materiallicht oder der PBR-Umgebung: ein "
     "Führungslicht (Hauptlicht; wirft anfangs die Schatten der Ansicht), ein Aufhelllicht (weich, "
     "von der anderen Seite) und ein Streiflicht (von hinten, entlang der Kanten). Jedes verfügt über "
     "ein Richtungskreuz, eine Farbe, eine Intensität und ein Schatten-Häkchen (ein Licht wirft "
     "Schatten). Zusammen erzeugen sie die Belichtung eines einzelnen Lichts: Ein zweites Licht teilt "
     "sie sich mit dem ersten, anstatt sie aufzuaddieren, bis zur Intensität des stärksten Lichts. Im "
     "Projekt gespeichert."},
    {"Shadow softness", "Schattenweichheit"},
    {"Shadows", "Schatten"},
    {"Shadows & AO", "Schatten & AO"},
    {"Shadows and ambient occlusion with the Lit Sphere and studio shading too, not only in the PBR view.", "Schatten und Ambient Occlusion auch beim Lit Sphere- und Studio-Shading, nicht nur in der "
     "PBR-Ansicht."},
    {"Shadows cast by the key light: the nose on the cheek, the brow over the eyes. Auto: on when the graphics card has room for them (Standard tier and up). They step aside while you orbit or sculpt if the frame needs it.", "Vom Führungslicht geworfene Schatten: die Nase auf der Wange, die Braue über den Augen. Auto: "
     "ein, wenn die Grafikkarte genug Kapazität hat (ab Standard-Stufe). Sie pausieren beim Drehen "
     "der Ansicht oder Skulptieren, falls die Bildrate es erfordert."},
    {"With Lit Sphere shading", "Mit Lit Sphere-Shading"},
    {"Recommended models",
     "Empfohlene Modelle"},
    {"Get a free token",
     "Kostenloses Token holen"},
    {"Get a key",
     "Schlüssel holen"},
    {"Billed to your own account, at the provider's list price (it can change).",
     "Wird über dein eigenes Konto zum Listenpreis des Anbieters abgerechnet (kann sich ändern)."},
    {"Sharp, clean shapes with fine detail.",
     "Scharfe, saubere Formen mit feinen Details."},
    {"Clean geometry. Not licensed in the EU, UK or South Korea.",
     "Saubere Geometrie. Nicht lizenziert in der EU, im Vereinigten Königreich oder in Südkorea."},
    {"The most photographic look.",
     "Der fotorealistischste Look."},
    {"Shared GPUs with a daily allowance: no key, no account.",
     "Geteilte GPUs mit täglichem Kontingent: kein Schlüssel, kein Konto."},
    {"The fastest free one; works from text too.",
     "Das schnellste kostenlose Modell; funktioniert auch mit Text."},
    {"The best detail; needs a Hugging Face PRO token.",
     "Die besten Details; benötigt ein Hugging-Face-PRO-Token."},
    {"Switched off",
     "Ausgeschaltet"},
    {"May be slow to start",
     "Start kann dauern"},
    {"Tripo (direct) - paid, your key",
     "Tripo (direkt) - kostenpflichtig, dein Schlüssel"},
    {"Tripo v3.1 (H3.1) - recommended",
     "Tripo v3.1 (H3.1) - empfohlen"},
    {"Tripo v3.0",
     "Tripo v3.0"},
    {"Off until you add your own key from your Tripo account (developers.tripo3d.ai).",
     "Deaktiviert, bis du deinen eigenen Schlüssel aus deinem Tripo-Konto (developers.tripo3d.ai) "
     "hinzufügst."},
    {"Sends your image or description to Tripo (openapi.tripo3d.ai), which builds the shape. About $0.20 a picture and $0.10 a description, billed to your Tripo account.",
     "Sendet dein Bild oder deine Beschreibung an Tripo (openapi.tripo3d.ai), das die Form erstellt. "
     "Ca. 0,20 $ pro Bild und 0,10 $ pro Beschreibung, abgerechnet über dein Tripo-Konto."},
    {"Choose another model, or a paid service from the Recommended list.",
     "Wähle ein anderes Modell oder einen kostenpflichtigen Dienst aus der Liste \"Empfohlen\"."},
    {"You: billed per generation to your Tripo key",
     "Du: Abrechnung pro Generierung über deinen Tripo-Schlüssel"},
    {"Start from an image, then make it yours.",
     "Starte mit einem Bild und passe es an."},
    {"List prices as of %s; they may change.",
     "Listenpreise mit Stand vom %s; Änderungen vorbehalten."},
    {"About 2 minutes and 20 credits a picture (10 for text). Fast and good all-round.",
     "Ca. 2 Minuten und 20 Credits pro Bild (10 für Text). Schnell und rundum gut."},
    {"Best results: a single object on a plain or transparent background.",
     "Beste Ergebnisse: ein einzelnes Objekt auf einfarbigem oder transparentem Hintergrund."},
    // --- Circle shapes (#213) ---
    {"Draw from corner", "Aus Ecke zeichnen"},
    {"Keep round", "Rund halten"},
    {"Always a perfect circle. Shift while dragging flips it for that drag (Select and Cut already hold Shift: letting go of it flips).", "Immer ein perfekter Kreis. Shift beim Ziehen schaltet dies für diesen Vorgang um (bei "
     "\"Auswählen\" und \"Ausschneiden\" ist Shift bereits gedrückt: Loslassen schaltet um)."},
    {"The press and the cursor are opposite corners of the circle's box, not its centre. Cut Circle: Alt at the press turns it on for one drag.", "Klickpunkt und Zeiger bilden gegenüberliegende Ecken des Kreisrahmens, nicht dessen "
     "Mittelpunkt. Kreisschnitt: Alt beim Drücken aktiviert dies für einen Ziehvorgang."},
    {"Ctrl+Shift+drag a circle from its centre (Alt at the press: from a corner): Away cuts a round hole through the Part, In a pocket Depth deep, Add a round boss, Clip presses what lies outside it onto its rim. Let go of Shift while dragging to keep it round.", "Ctrl+Shift+Ziehen eines Kreises aus der Mitte (Alt beim Drücken: aus einer Ecke): Weg schneidet "
     "ein rundes Loch durch das Teil, Hinein eine Vertiefung entsprechend der Tiefe, Hinzufügen einen "
     "runden Aufsatz, Beschneiden drückt außerhalb Liegendes auf seinen Rand. Shift beim Ziehen "
     "loslassen, um ihn rund zu halten."},
    {"Ctrl+Shift+drag a circle from its centre to keep what's inside and hide the rest; add Alt to hide the inside. Let go of Shift while dragging to keep it round.", "Ctrl+Shift+Ziehen eines Kreises aus der Mitte, um das Innere zu behalten und den Rest "
     "auszublenden; zusätzlich Alt blendet das Innere aus. Shift beim Ziehen loslassen, um ihn rund "
     "zu halten."},
    {"Ctrl+drag a circle from its centre and masks everything inside it; Ctrl+Alt+drag unmasks. Shift while dragging keeps it round; drag from a corner with the option in Tool > Masking. The far side is included.", "Ctrl+Ziehen zieht einen Kreis aus der Mitte und maskiert alles darin; Ctrl+Alt+Ziehen hebt die "
     "Maske auf. Shift beim Ziehen hält ihn rund; Ziehen aus einer Ecke mit der Option in Werkzeug > "
     "Maskierung. Die Rückseite wird mit einbezogen."},
    // --- Python scripting (app/Python.h, PanelPython.cpp, Console.cpp) ---
    {"A Python script can do anything a program on this computer can. Only run scripts you trust. Scripts run only when you run them, or at start-up if you tick one below; nothing you open can start one.",
     "Ein Python-Skript kann alles tun, was ein Programm auf diesem Computer tun kann. Führe nur "
     "Skripte aus, denen du vertraust. Skripte laufen nur, wenn du sie ausführst, oder beim Start, "
     "wenn du unten eines aktivierst; geöffnete Dateien können keines starten."},
    {"Commands",
     "Befehle"},
    {"Enable Python scripts",
     "Python-Skripte aktivieren"},
    {"Lets the console and the Scripts folder run Python. A Python script is a program: it can do anything you can on this computer (files, network, other programs). Only run scripts you trust. Off by default.",
     "Ermöglicht der Konsole und dem Ordner \"Scripts\" die Ausführung von Python. Ein Python-Skript "
     "ist ein Programm: Es kann alles tun, was du auf diesem Computer tun kannst (Dateien, Netzwerk, "
     "andere Programme). Führe nur Skripte aus, denen du vertraust. Standardmäßig deaktiviert."},
    {"Open Scripts folder",
     "Ordner \"Scripts\" öffnen"},
    {"Put .py files in the Scripts folder (Preferences > Scripts) to list them here.",
     ".py-Dateien im Ordner \"Scripts\" ablegen (Voreinstellungen > Scripts), um sie hier aufzulisten."},
    {"Python scripts",
     "Python-Skripte"},
    {"Python, such as  sf.run('remesh', resolution=200)   or   print(doc.parts)",
     "Python, wie etwa  sf.run('remesh', resolution=200)   oder   print(doc.parts)"},
    {"Scripts",
     "Skripte"},
    {"The .py files in this folder are listed under File > Script. Packages you install into its site-packages folder can be imported.",
     "Die .py-Dateien in diesem Ordner werden unter Datei > Skript aufgeführt. Pakete, die du im "
     "Ordner site-packages installierst, können importiert werden."},
    {"Run at start-up",
     "Beim Start ausführen"},
    {"Ticked scripts run each time SculptForge starts (with Python on), so the buttons and panels they add are there. A script that changed doesn't run until you tick it again.",
     "Aktivierte Skripte werden bei jedem Start von SculptForge ausgeführt (mit aktivem Python), "
     "sodass die hinzugefügten Schaltflächen und Bedienfelder vorhanden sind. Ein geändertes Skript "
     "wird erst wieder ausgeführt, wenn du es erneut aktivierst."},
    {"Trust this version",
     "Dieser Version vertrauen"},
    {"changed, didn't run",
     "geändert, nicht ausgeführt"},
    {"The script changed since you chose to run it at start-up, so it didn't run. Look at what changed; if you trust it, this runs it at start-up from now on (it doesn't run it now).",
     "Das Skript wurde geändert, seit du festgelegt hast, es beim Start auszuführen; daher wurde es "
     "nicht ausgeführt. Prüfe die Änderungen; wenn du ihm vertraust, wird es ab jetzt beim Start "
     "ausgeführt (wird jetzt nicht ausgeführt)."},
    // --- PanelRenderBridge.cpp (tools/i18n/coverage.py) ---
    {"Changed since you confirmed it",
     "Seit deiner Bestätigung geändert"},
    {"Choose Editor...",
     "Editor wählen..."},
    {"Choose Folder...",
     "Ordner wählen..."},
    {"Choose Helper...",
     "Hilfsprogramm wählen..."},
    {"Choose the image editor finished stills open in: any program.",
     "Bildbearbeitungsprogramm wählen, in dem fertige Einzelbilder geöffnet werden: beliebiges Programm."},
    {"Choose the program that renders: OpenUSD's usdrecord (from your USD install, a USD Python bundle or your studio's tools). It runs as its own program with the renderers your USD install finds.",
     "Programm zum Rendern wählen: usdrecord von OpenUSD (aus deiner USD-Installation, einem "
     "USD-Python-Bundle oder den Werkzeugen deines Studios). Es läuft als eigenständiges Programm mit "
     "den Renderern, die deine USD-Installation findet."},
    {"Choose where finished stills are kept.",
     "Speicherort für fertige Einzelbilder wählen."},
    {"Default",
     "Standard"},
    {"Format",
     "Format"},
    {"Height of the still in pixels (from the view's shape while Match view is on).",
     "Höhe des Einzelbilds in Pixeln (aus dem Format der Ansicht, wenn \"Ansicht anpassen\" aktiv ist)."},
    {"Image editor",
     "Bildbearbeitungsprogramm"},
    {"Key, fill and rim lights that turn with the camera, and a soft white sky. Off: the renderer's own camera light.",
     "Führungs-, Aufhell- und Streiflicht, die sich mit der Kamera drehen, sowie ein weicher weißer "
     "Himmel. Aus: eigenes Kameralicht des Renderers."},
    {"Looking for renderers...",
     "Suche nach Renderern..."},
    {"Match view",
     "Ansicht anpassen"},
    {"Open each finished still in your image editor (Preferences > Render bridge).",
     "Fertige Einzelbilder jeweils im Bildbearbeitungsprogramm öffnen (Voreinstellungen > Render-Brücke)."},
    {"Open in Image Editor",
     "Im Bildbearbeitungsprogramm öffnen"},
    {"Open in editor when done",
     "Danach im Editor öffnen"},
    {"Open stills with your system's default program for images.",
     "Einzelbilder mit dem Standardprogramm deines Systems für Bilder öffnen."},
    {"Open the folder the stills are kept in.",
     "Ordner öffnen, in dem die Einzelbilder gespeichert sind."},
    {"Open the still in the image editor chosen in Preferences > Render bridge (else your system's default).",
     "Einzelbild im unter Voreinstellungen > Render-Brücke gewählten Bildbearbeitungsprogramm öffnen "
     "(sonst Standardprogramm des Systems)."},
    {"PNG for previews; EXR (linear, high dynamic range) for compositing.",
     "PNG für Vorschauen; EXR (linear, hoher Dynamikumfang) für Compositing."},
    {"Render a still from this view with a renderer you have installed (any Hydra render delegate your USD tools find), then see it here, keep it and open it in your image editor.",
     "Rendere ein Einzelbild aus dieser Ansicht mit einem installierten Renderer (jedes "
     "Hydra-Render-Delegate, das deine USD-Tools finden), sieh es dir hier an, behalte es und öffne "
     "es in deinem Bildbearbeitungsprogramm."},
    {"Render bridge",
     "Render-Brücke"},
    {"Render helper",
     "Render-Hilfsprogramm"},
    {"Render the visible Parts from the current view with the chosen renderer.",
     "Sichtbare Teile aus der aktuellen Ansicht mit dem gewählten Renderer rendern."},
    {"Render with... (preview)",
     "Rendern mit... (Vorschau)"},
    {"Renderer",
     "Renderer"},
    {"Rendering %d:%02d",
     "Rendern %d:%02d"},
    {"Renders folder",
     "Render-Ordner"},
    {"Renders go through a render helper you already have: OpenUSD's usdrecord, with any Hydra renderer your USD install finds. Choose it once:",
     "Renderings erfolgen über ein vorhandenes Render-Hilfsprogramm: usdrecord von OpenUSD mit jedem "
     "Hydra-Renderer, den deine USD-Installation findet. Einmalig auswählen:"},
    {"Save a copy of the still somewhere else.",
     "Kopie des Einzelbilds an einem anderen Ort speichern."},
    {"SculptForge runs this program as a separate process to render, with the renderers your USD install finds. Only use one you trust.",
     "SculptForge führt dieses Programm als separaten Prozess zum Rendern aus, mit den Renderern, die "
     "deine USD-Installation findet. Verwende nur Programme, denen du vertraust."},
    {"Show Folder",
     "Ordner anzeigen"},
    {"Stop the render.",
     "Rendern anhalten."},
    {"Studio light",
     "Studiolicht"},
    {"System Default",
     "Systemstandard"},
    {"The Hydra renderers your render helper finds (its own plugin paths). Default is the helper's own (the fast preview renderer that comes with OpenUSD).",
     "Die Hydra-Renderer, die dein Render-Hilfsprogramm findet (dessen eigene Plugin-Pfade). Standard "
     "ist das eigene des Hilfsprogramms (der schnelle Vorschau-Renderer von OpenUSD)."},
    {"The render helper changed",
     "Das Render-Hilfsprogramm wurde geändert"},
    {"The still has the viewport's shape; off: the width and height you type.",
     "Das Einzelbild übernimmt das Format des Viewports; aus: die eingegebene Breite und Höhe."},
    {"This file is different from the one you confirmed (an update, or something replaced it). SculptForge runs it only if you say so.",
     "Diese Datei weicht von der zuvor bestätigten ab (Aktualisierung oder ersetzt). SculptForge "
     "führt sie nur nach deiner Bestätigung aus."},
    {"Turned off by your studio's policy",
     "Durch Studio-Richtlinie deaktiviert"},
    {"Use Found",
     "Gefundenes verwenden"},
    {"Use This Helper",
     "Dieses Hilfsprogramm verwenden"},
    {"Use the usdrecord found on your PATH (you confirm it before it runs).",
     "Das in PATH gefundene usdrecord verwenden (Bestätigung vor der Ausführung erforderlich)."},
    {"Use this render helper?",
     "Dieses Render-Hilfsprogramm verwenden?"},
    {"Width",
     "Breite"},
    {"Width of the still in pixels.",
     "Breite des Einzelbilds in Pixeln."},
    {"not set up",
     "nicht eingerichtet"},
    {"system default",
     "Systemstandard"},
    {"Freehand",
     "Freihand"},
    {"Points",
     "Punkte"},
    {"Straight",
     "Gerade"},
    {"Line",
     "Linie"},
    {"Next line",
     "Nächste Linie"},
    {"Snap points to surface",
     "Punkte an Oberfläche einrasten"},
    {"Cut with tube",
     "Mit Röhre schneiden"},
    {"Make this tube a cutter: the Part it lies on is shown with the tube carved out (Boolean Subtract), and the cut follows every edit of the tube's points, radii and shape. Unlike Result > Subtract the tube stays a tube, so you can keep reshaping the cut. Click again to stop cutting. Make Boolean Mesh keeps the result as a Part.",
     "Macht diese Röhre zum Schneidwerkzeug: Das Teil, auf dem sie liegt, wird mit herausgeschnittener Röhre angezeigt (Boolean Subtrahieren), und der Schnitt folgt jeder Änderung an Punkten, Radien und Form der Röhre. Anders als bei Ergebnis > Subtrahieren bleibt die Röhre eine Röhre, sodass sich der Schnitt weiter umformen lässt. Erneut klicken, um das Schneiden zu beenden. Boolesches Netz erstellen behält das Ergebnis als Teil bei."},
    {"The cut is approximate: the Boolean fell back to voxels. A tube that folds over itself at a tight bend (or a Part that isn't closed) does this: move the tube's points apart or make it thinner there.",
     "Der Schnitt ist angenähert: Boolean ist auf Voxel ausgewichen. Das passiert bei einer Röhre, die sich in einer engen Biegung über sich selbst faltet (oder einem Teil, das nicht geschlossen ist): Punkte der Röhre auseinanderziehen oder sie dort dünner machen."},
    {"(%d selected)",
     "(%d ausgewählt)"},
    {"Drag to draw: the stroke becomes the tube or curve, smoothed and simplified into points.",
     "Ziehen zum Zeichnen: Der Strich wird zum Schlauch oder zur Kurve, geglättet und in Punkte "
     "vereinfacht."},
    {"Click to place points one by one: each click adds a point to the curve being built, on the model where Snap to surfaces finds it. Enter, Next line, Esc or Draw Tube off ends the line; the next click starts a new one.",
     "Klicken, um Punkte nacheinander zu setzen: Jeder Klick fügt der erstellten Kurve einen Punkt "
     "hinzu, auf dem Modell, wo \"An Oberflächen einrasten\" ihn findet. Enter, Nächste Linie, Esc "
     "oder \"Schlauch zeichnen\" aus beendet die Linie; der nächste Klick startet eine neue."},
    {"End the curve being built: the next click starts a new one (Enter does the same).",
     "Die erstellte Kurve beenden: Der nächste Klick startet eine neue (Enter bewirkt dasselbe)."},
    {"A smooth curve through the points (for new tubes and curves, and the active one). Switching keeps the points.",
     "Eine glatte Kurve durch die Punkte (für neue Schläuche und Kurven sowie die aktive). Umschalten "
     "behält die Punkte bei."},
    {"Straight spans between the points with sharp corners, a polyline (for new tubes and curves, and the active one). Switching keeps the points.",
     "Gerade Abschnitte zwischen den Punkten mit scharfen Ecken, ein Polygonzug (für neue Schläuche "
     "und Kurven sowie die aktive). Umschalten behält die Punkte bei."},
    {"Put the selected points (or all of them) on the nearest surface of the other visible Parts: a curve lies on it, a tube half sunk in. One undo step. With Snap to surfaces on, a curve's dot dragged over a Part lands on it too.",
     "Ausgewählte Punkte (oder alle) auf die nächstgelegene Oberfläche der anderen sichtbaren Teile "
     "setzen: Eine Kurve liegt auf, ein Schlauch ist halb versenkt. Ein Rückgängig-Schritt. Ist \"An "
     "Oberflächen einrasten\" aktiv, landet ein über ein Teil gezogener Kurvenpunkt ebenfalls darauf."},
    {"Delete the selected points (orange; Shift+click selects several). Alt+click a point does the same.",
     "Ausgewählte Punkte löschen (orange; Shift+Klick wählt mehrere aus). Alt+Klick auf einen Punkt "
     "bewirkt dasselbe."},
    {"Shift+click dots to select several; Move, Scale and Rotate (W, E, R) work on them.",
     "Shift+Klick auf Punkte, um mehrere auszuwählen; Move, Scale und Rotate (W, E, R) wirken auf sie."},
    {"Hold Alt and drag a button, a slider, a checkbox or a section's title from any palette into this panel. Right-click an entry to remove it.", "Alt gedrückt halten und eine Schaltfläche, einen Schieberegler, ein Kontrollkästchen oder einen "
     "Bereichstitel aus einer beliebigen Palette in dieses Bedienfeld ziehen. Rechtsklick auf einen "
     "Eintrag entfernt ihn."},
    {"(not shown now)", "(derzeit nicht angezeigt)"},
    {"Its palette does not show this control right now (it depends on the Part or the mode). It comes back when it does.", "Seine Palette zeigt dieses Steuerelement derzeit nicht an (abhängig vom Teil oder Modus). Es "
     "erscheint wieder, wenn verfügbar."},
    {"Triangle count", "Dreiecksanzahl"},
    {"How many triangles the active Part has at its current level. Hold Alt and drag it into My Panel to keep it in view.", "Wie viele Dreiecke das aktive Teil auf seiner aktuellen Stufe hat. Alt gedrückt halten und in "
     "\"Mein Panel\" ziehen, um es im Blick zu behalten."},
    {"Subdivision levels", "Unterteilungsstufen"},
    {"The level you are on, how many the Part has, and the triangles of the lowest and highest. Hold Alt and drag it into My Panel to keep it in view.", "Die aktuelle Stufe, wie viele das Teil hat, und die Dreiecke der niedrigsten und höchsten. Alt "
     "gedrückt halten und in \"Mein Panel\" ziehen, um es im Blick zu behalten."},
    // Tool > Scatter (PanelScatter.cpp)
    {"Another seed gives another random scatter with the same settings.",
     "Ein anderer Seed erzeugt bei gleichen Einstellungen eine andere Zufallsstreuung."},
    {"Copies",
     "Kopien"},
    {"Count",
     "Anzahl"},
    {"Count %d",
     "Anzahl %d"},
    {"Each copy becomes its own Part (up to 500). Off: all of them are one Part, each copy its own face group.",
     "Jede Kopie wird zu einem eigenen Teil (bis zu 500). Aus: Alle bilden ein einziges Teil, jede "
     "Kopie eine eigene Flächengruppe."},
    {"Each copy gets a random size between these two (1 = the piece's own size).",
     "Jede Kopie erhält eine zufällige Größe zwischen diesen beiden (1 = Originalgröße des Objekts)."},
    {"Each copy is turned about its up side by a random angle up to this either way (180: any way round).",
     "Jede Kopie wird um ihre Oberseite um einen Zufallswinkel bis zu diesem Wert in beide Richtungen "
     "gedreht (180: beliebige Ausrichtung)."},
    {"Each copy leans off the surface by a random angle up to this.",
     "Jede Kopie neigt sich um einen Zufallswinkel bis zu diesem Wert von der Oberfläche weg."},
    {"Each copy stands along the surface where it sits (its up side along the surface's normal). Off: every copy stays upright, as the piece was made.",
     "Jede Kopie steht entlang der Oberfläche, auf der sie sitzt (ihre Oberseite entlang der "
     "Oberflächennormale). Aus: Jede Kopie bleibt aufrecht, wie das Objekt erstellt wurde."},
    {"Follow the surface",
     "Oberfläche folgen"},
    {"How many copies to scatter.",
     "Wie viele Kopien gestreut werden sollen."},
    {"Keep apart",
     "Abstand halten"},
    {"Keep it",
     "Beibehalten"},
    {"Keeps the copies' boxes apart, so long or flat pieces pack close. Off: a round space around each copy (looser, more even gaps).",
     "Hält die Begrenzungsrahmen der Kopien auf Abstand, sodass lange oder flache Objekte dicht "
     "packen. Aus: ein runder Abstand um jede Kopie (lockerere, gleichmäßigere Abstände)."},
    {"Keeps this Scatter as it is: the settings no longer change it.",
     "Behält diese Streuung bei: Die Einstellungen ändern sie nicht mehr."},
    {"Lie flat",
     "Flach anlegen"},
    {"Only the masked area",
     "Nur maskierter Bereich"},
    {"Piece",
     "Objekt"},
    {"Random tilt",
     "Zufällige Neigung"},
    {"Random turn",
     "Zufällige Drehung"},
    {"Scatter only where the active Part is masked (mask it first: Ctrl+drag), not over all of it.",
     "Nur dort streuen, wo das aktive Teil maskiert ist (zuerst maskieren: Ctrl+Ziehen), nicht über "
     "das gesamte Teil."},
    {"Scatters the copies over the active Part as a new Part (one undo step). Until you do something else, changing a setting scatters them again in its place.",
     "Streut die Kopien als neues Teil über das aktive Teil (ein Rückgängig-Schritt). Bis zu einer "
     "weiteren Aktion streut jede Einstellungsänderung sie an dieser Stelle neu."},
    {"Seed",
     "Seed"},
    {"Seed %d",
     "Seed %d"},
    {"Separate Parts",
     "Separate Teile"},
    {"Shape size",
     "Formgröße"},
    {"Shape size %.3f",
     "Formgröße %.3f"},
    {"Size from",
     "Größe von"},
    {"Size from %.2f",
     "Größe von %.2f"},
    {"Size to",
     "Größe bis"},
    {"Slides the copies over the surface until no two overlap or touch. Copies that still have no room are left out (the status line says how many): fewer or smaller copies, or less spacing, fit more.",
     "Verschiebt die Kopien über die Oberfläche, bis sich keine zwei überlappen oder berühren. Kopien "
     "ohne Platz werden ausgelassen (die Statuszeile zeigt die Anzahl): Weniger oder kleinere Kopien "
     "bzw. geringerer Abstand bieten mehr Platz."},
    {"Spacing",
     "Abstand"},
    {"The built-in shape's size, as a fraction of the active Part's size.",
     "Größe der integrierten Form als Bruchteil der Größe des aktiven Teils."},
    {"The gap kept between copies, in copy sizes: 0 lets them just touch.",
     "Eingehaltene Lücke zwischen Kopien, gemessen in Kopiegrößen: 0 lässt sie sich gerade berühren."},
    {"The piece's thinnest side faces out of the surface, so scales, coins and leaves lie flat. Off: its own up side (+Y) does.",
     "Die dünnste Seite des Objekts zeigt von der Oberfläche nach außen, sodass Schuppen, Münzen und "
     "Blätter flach anliegen. Aus: Seine eigene Oberseite (+Y) zeigt nach außen."},
    {"Tight fit",
     "Dicht packen"},
    {"What is scattered over the active Part: a built-in shape (a pebble, a cube...) or another Part, such as a scale, a stud or a leaf you made. Its copies go on the active Part.",
     "Was über das aktive Teil gestreut wird: eine integrierte Form (ein Kiesel, ein Würfel...) oder "
     "ein anderes Teil, wie etwa eine Schuppe, eine Niete oder ein Blatt, das du erstellt hast. Seine "
     "Kopien werden auf dem aktiven Teil platziert."},
    {"Where the copies sit, in their own heights along the surface: 0 is half sunk in it, 0.5 resting on it, below 0 deeper in.",
     "Wo die Kopien sitzen, in eigener Höhe entlang der Oberfläche: 0 ist halb versenkt, 0.5 sitzt "
     "auf, unter 0 tiefer versenkt."},
    {"to %.2f",
     "bis %.2f"},
    // --- Navigation: gesture names, hold-key status lines (NavBindings.h, Input.cpp) ---
    {"Brush size, finely (Ctrl+Shift+right-drag)", "Pinselgröße, fein (Ctrl+Shift+Rechts-Ziehen)"},
    {"Centre the view on the pointer (Alt+middle click); a drag pans", "Ansicht auf Zeiger zentrieren (Alt+Mittelklick); Ziehen verschiebt"},
    {"Erase mask (Ctrl+Alt+drag)", "Maske löschen (Ctrl+Alt+Ziehen)"},
    {"Hide / show by a shape (Ctrl+Shift+drag)", "Über Form aus-/einblenden (Ctrl+Shift+Ziehen)"},
    {"Invert a stroke (Alt+drag; on the background: pan)", "Strich invertieren (Alt+Ziehen; auf Hintergrund: Verschieben)"},
    {"Invert a stroke (Ctrl+drag)", "Strich invertieren (Ctrl+Ziehen)"},
    {"Mask (Ctrl+Alt+drag)", "Maskieren (Ctrl+Alt+Ziehen)"},
    {"Mask (Ctrl+drag; on the background: clear the mask)", "Maskieren (Ctrl+Ziehen; auf Hintergrund: Maske löschen)"},
    {"Mask (Ctrl+drag; on the background: zoom)", "Maskieren (Ctrl+Ziehen; auf Hintergrund: Zoomen)"},
    {"Pan (Alt+middle-drag)", "Verschieben (Alt+Mittel-Ziehen)"},
    {"Pan (Alt+right-drag)", "Verschieben (Alt+Rechts-Ziehen)"},
    {"Pan (Shift+Alt+left-drag)", "Verschieben (Shift+Alt+Links-Ziehen)"},
    {"Pan (Shift+drag)", "Verschieben (Shift+Ziehen)"},
    {"Pan (middle-drag)", "Verschieben (Mittel-Ziehen)"},
    {"Select and frame a Part (Shift+Alt+click)", "Teil auswählen und einpassen (Shift+Alt+Klick)"},
    {"Smooth (Shift+drag)", "Glätten (Shift+Ziehen)"},
    {"Turn the view", "Ansicht drehen"},
    {"Turn the view (Alt+left-drag)", "Ansicht drehen (Alt+Links-Ziehen)"},
    {"Turn the view (Alt+left-drag, Blender's emulated middle button)", "Ansicht drehen (Alt+Links-Ziehen, Blenders emulierte mittlere Maustaste)"},
    {"Turn the view (right-drag)", "Ansicht drehen (Rechts-Ziehen)"},
    {"Turn the view, snapping (Shift+right-drag)", "Ansicht drehen mit Einrasten (Shift+Rechts-Ziehen)"},
    {"Zoom (Alt+right-drag)", "Zoomen (Alt+Rechts-Ziehen)"},
    {"Zoom (Ctrl+drag)", "Zoomen (Ctrl+Ziehen)"},
    {"Zoom (Ctrl+middle-drag)", "Zoomen (Ctrl+Mittel-Ziehen)"},
    {"Zoom (Ctrl+right-drag)", "Zoomen (Ctrl+Rechts-Ziehen)"},
    {"Zoom beside the model, Erase mask on it (Ctrl+Alt+left-drag)", "Neben Modell zoomen, darauf Maske löschen (Ctrl+Alt+Links-Ziehen)"},
    {"%s: give it a key in Preferences > Navigation, then hold it and drag", "%s: In Voreinstellungen > Navigation eine Taste zuweisen, dann halten und ziehen"},
    {"Hold %s and drag anywhere to turn the view", "%s halten und beliebig ziehen, um die Ansicht zu drehen"},
    {"Hold %s and drag anywhere to pan the view", "%s halten und beliebig ziehen, um die Ansicht zu verschieben"},
    {"Hold %s and drag anywhere to zoom", "%s halten und beliebig ziehen, um zu zoomen"},
    {"Navigation bindings back to their defaults", "Navigationsbelegungen auf Standard zurücksetzen"},
    {"%s on  \xc2\xb7  Esc turns it off", "%s ein  ·  Esc schaltet es aus"},
    // --- Preferences > Saving & Layouts: My layout / Share / Start over, Undo last reset ---
    {"Save my layout",
     "Mein Layout speichern"},
    {"Reset layout and shortcuts",
     "Layout und Hotkeys zurücksetzen"},
    {"Reset panels and shelves",
     "Panels und Leisten zurücksetzen"},
    {"Restore my saved layout",
     "Mein Layout wiederherstellen"},
    {"Undo last reset",
     "Letztes Zurücksetzen rückgängig"},
    {"Import layout file...",
     "Layout-Datei importieren..."},
    {"Export layout file...",
     "Layout-Datei exportieren..."},
    {"My layout",
     "Mein Layout"},
    {"Share",
     "Teilen"},
    {"Start over",
     "Neu beginnen"},
    {"Nothing saved yet",
     "Noch nichts gespeichert"},
    {"Saved ",
     "Gespeichert "},
    {"Last backup",
     "Letzte Sicherung"},
    {"Replace my layout",
     "Mein Layout ersetzen"},
    {"Keep the current layout (shelves, trays, open palettes) as your saved layout, the one Restore my saved layout returns to. The layout, preferences and shortcuts also save themselves.",
     "Behält das aktuelle Layout (Leisten, Ablagen, offene Paletten) als dein gespeichertes Layout, "
     "zu dem Mein Layout wiederherstellen zurückkehrt. Layout, Voreinstellungen und Hotkeys speichern "
     "sich auch von selbst."},
    {"Go back to the built-in layout, shortcuts and radial menus. Your current ones are kept as a backup (Undo last reset); your saved layout stays, and Restore my saved layout still returns to it.",
     "Zurück zu den eingebauten Layouts, Hotkeys und Radialmenüs. Deine aktuellen bleiben als "
     "Sicherung erhalten (Letztes Zurücksetzen rückgängig); dein gespeichertes Layout bleibt, und "
     "Mein Layout wiederherstellen führt weiterhin dorthin."},
    {"Back to the built-in shelves, trays and panels, with every panel in the main window. Shortcuts and preferences stay. Your current layout is kept as a backup (Undo last reset). Always works, whatever state the layout is in (a layout that can't be used: start with --reset-layout).",
     "Zurück zu den eingebauten Leisten, Ablagen und Panels, mit allen Panels im Hauptfenster. "
     "Hotkeys und Voreinstellungen bleiben. Dein aktuelles Layout bleibt als Sicherung erhalten "
     "(Letztes Zurücksetzen rückgängig). Funktioniert immer, in welchem Zustand das Layout auch ist "
     "(bei unbrauchbarem Layout: mit --reset-layout starten)."},
    {"Go back to the layout the last Save my layout kept (the layout in use saves itself, so this is the way back to it). The layout you have now is kept as a backup (Undo last reset).",
     "Zurück zu dem Layout, das Mein Layout speichern zuletzt behalten hat (das aktuelle Layout "
     "speichert sich selbst, dies ist also der Weg zurück). Dein aktuelles Layout bleibt als "
     "Sicherung erhalten (Letztes Zurücksetzen rückgängig)."},
    {"Put back the layout, shortcuts, radial menus and panel windows you had before the last reset (or restore). Kept across a restart.",
     "Stellt Layout, Hotkeys, Radialmenüs und Panel-Fenster wieder her, die du vor dem letzten "
     "Zurücksetzen (oder Wiederherstellen) hattest. Bleibt nach einem Neustart erhalten."},
    {"Load a layout and shortcuts file someone shared (or you saved with Export layout file).",
     "Lädt eine Layout- und Hotkey-Datei, die jemand geteilt hat (oder die du mit Layout-Datei "
     "exportieren gespeichert hast)."},
    {"Put every panel that is in a window of its own back in the main window, and forget where those windows were. Undo last reset brings the windows back.",
     "Holt jedes Panel in einem eigenen Fenster zurück ins Hauptfenster und vergisst, wo diese "
     "Fenster waren. Letztes Zurücksetzen rückgängig bringt die Fenster zurück."},
    {"Each of these asks once and keeps your current layout as a backup first. Preferences, shortcuts and the layout save themselves.",
     "Jede dieser Aktionen fragt einmal nach und sichert zuerst dein aktuelles Layout. "
     "Voreinstellungen, Hotkeys und Layout speichern sich von selbst."},
    {"This replaces your current layout. Your current one is kept as a backup.",
     "Das ersetzt dein aktuelles Layout. Dein aktuelles bleibt als Sicherung erhalten."},
    {"Shortcuts and radial menus go back to the built-in ones too.",
     "Hotkeys und Radialmenüs gehen ebenfalls zu den eingebauten zurück."},
    {"Undo last reset (Preferences > Saving & Layouts) puts it back, also after a restart.",
     "Letztes Zurücksetzen rückgängig (Voreinstellungen > Speichern & Layouts) holt es zurück, auch "
     "nach einem Neustart."},
    {"Replace your layout?",
     "Dein Layout ersetzen?"},
    // The launch appeal (Support.h launchAppealCopy, PanelLaunchAppeal.cpp).
    {"Help keep SculptForge going",
     "Hilf mit, SculptForge am Laufen zu halten"},
    {"A small independent team builds it in the open. Members keep it going.",
     "Ein kleines unabhängiges Team entwickelt es öffentlich. Mitglieder halten es am Laufen."},
    {"Free for everyone, funded by the people who use it.",
     "Kostenlos für alle, finanziert von den Menschen, die es nutzen."},
    {"Every release is free. Members make the next one possible.",
     "Jede Version ist kostenlos. Mitglieder machen die nächste möglich."},
    {"Early builds",
     "Vorabversionen"},
    {"Monthly feature vote",
     "Monatliche Funktionsabstimmung"},
    {"Requests built first",
     "Wünsche werden zuerst umgesetzt"},
    {"$5 a month or $48 a year",
     "$5 pro Monat oder $48 pro Jahr"},
    {"Visit the shop",
     "Shop besuchen"},
    {"Copy share link",
     "Freigabelink kopieren"},
    {"Link copied",
     "Link kopiert"},
    {"Share on X",
     "Auf X teilen"},
    {"Share on Bluesky",
     "Auf Bluesky teilen"},
    {"Can't pay right now? Sharing helps too.",
     "Kannst du gerade nicht zahlen? Teilen hilft auch."},
    {"Closes this. It opens again the next time you start SculptForge.",
     "Schließt dieses Fenster. Es öffnet sich beim nächsten Start von SculptForge wieder."},
    {"A membership panel opens each time you start SculptForge. Members never see it: if you have joined, use I'm already a member.",
     "Ein Mitglieder-Panel öffnet sich jedes Mal, wenn du SculptForge startest. Mitglieder sehen es nie: Wenn du beigetreten bist, nutze Ich bin bereits Mitglied."},
    // The offline member key (PanelSupportCard.cpp drawMemberKeyField)
    {"No GitHub? Paste your member key from the welcome mail:",
     "Kein GitHub? Füge deinen Mitgliedsschlüssel aus der Willkommens-E-Mail ein:"},
    {"Use key",
     "Schlüssel verwenden"},
    {"Thanks, %s!",
     "Danke, %s!"},
    {"Thanks, %s! Your member key is on this computer: no membership asks show.",
     "Danke, %s! Dein Mitgliedsschlüssel ist auf diesem Computer: Es erscheinen keine Mitgliedschaftshinweise."},
    {"That key didn't work. Paste the whole key from the welcome mail, or reply to that mail.",
     "Dieser Schlüssel hat nicht funktioniert. Füge den ganzen Schlüssel aus der Willkommens-E-Mail ein oder antworte auf diese E-Mail."},
    {"That key is dated after today: check this computer's date.",
     "Dieser Schlüssel ist nach dem heutigen Tag datiert: Prüfe das Datum dieses Computers."},
    {"Face group brush: a stroke gives the triangles under the brush a face group (a new group each stroke, or the one you picked with Shift+click). Respects the mask, hidden parts and symmetry. Alt+drag takes the group you press on back to its neighbour.",
     "Flächengruppen-Pinsel: Ein Strich weist den Dreiecken unter dem Pinsel eine Flächengruppe zu (bei jedem Strich eine neue Gruppe oder diejenige, die du mit Shift+click ausgewählt hast). Beachtet die Maske, ausgeblendete Teile und Symmetrie. Alt+drag setzt die Gruppe, auf die du drückst, auf ihren Nachbarn zurück."},
    {"New group each stroke",
     "Neue Gruppe bei jedem Strich"},
    {"On: every stroke of the Face group brush makes a new face group. Off: strokes paint with the picked group (Shift+click a group on the model, or press C over it).",
     "Ein: Jeder Strich des Flächengruppen-Pinsels erstellt eine neue Flächengruppe. Aus: Striche malen mit der ausgewählten Gruppe (Shift+click auf eine Gruppe auf dem Modell oder drücke C darüber)."},
    {"Paint with the face group under the cursor (with the Face group brush: Shift+click it, or press C over it).",
     "Mit der Flächengruppe unter dem Cursor malen (mit dem Flächengruppen-Pinsel: Shift+click darauf oder drücke C darüber)."},
    {"Painting with group %u",
     "Malen mit Gruppe %u"},
    {"Pick group",
     "Gruppe auswählen"},
    {"The Face group brush: a stroke on the model gives the triangles under the brush a face group (a new group each stroke, or the one you picked). Mask, hidden parts and symmetry are respected. Alt+drag takes the group you press on back to its neighbour; Shift+click, or C over the model, picks a group to paint with. Pick any brush to sculpt again.",
     "Der Flächengruppen-Pinsel: Ein Strich auf dem Modell weist den Dreiecken unter dem Pinsel eine Flächengruppe zu (bei jedem Strich eine neue Gruppe oder diejenige, die du ausgewählt hast). Maske, ausgeblendete Teile und Symmetrie werden beachtet. Alt+drag setzt die Gruppe, auf die du drückst, auf ihren Nachbarn zurück; Shift+click oder C über dem Modell wählt eine Gruppe zum Malen aus. Wähle einen beliebigen Pinsel, um wieder zu modellieren."},
    {"The next stroke makes a new group",
     "Der nächste Strich erstellt eine neue Gruppe"},
    {"Cyclops by fxrtst",
     "Zyklop von fxrtst"},
    // --- Sculpt > Brush > Auto-masking (PanelAutoMask.cpp) ---
    {"Auto-masking",
     "Automatische Maskierung"},
    {"Auto-masking: %s",
     "Automatische Maskierung: %s"},
    {"Back faces",
     "Rückseiten"},
    {"Back faces curve",
     "Rückseitenkurve"},
    {"Back faces strength",
     "Rückseitenstärke"},
    {"Cavity curve",
     "Vertiefungskurve"},
    {"Cavity invert",
     "Vertiefung invertieren"},
    {"Cavity strength",
     "Vertiefungsstärke"},
    {"Connected surface",
     "Verbundene Oberfläche"},
    {"Connected surface curve",
     "Kurve der verbundenen Oberfläche"},
    {"Connected surface strength",
     "Stärke der verbundenen Oberfläche"},
    {"Face group",
     "Flächengruppe"},
    {"Face group curve",
     "Flächengruppenkurve"},
    {"Face group strength",
     "Flächengruppenstärke"},
    {"How much this auto-mask holds back (100: all of it).",
     "Wie viel diese automatische Maske zurückhält (100: alles)."},
    {"Limit angle %.0f",
     "Grenzwinkel %.0f"},
    {"Ridges and peaks instead of cavities.",
     "Kanten und Spitzen statt Vertiefungen."},
    {"Surface turned this far from the view (degrees) is left alone; up to half of it, full strength.",
     "Oberflächen, die so weit von der Ansicht abgewandt sind (Grad), bleiben unberührt; bis zur Hälfte davon mit voller Stärke."},
    {"The shape of this auto-mask's fade: above 1 only what it fully lets through moves much, below 1 what it partly lets through moves more.",
     "Der Verlauf der Abschwächung dieser automatischen Maske: über 1 bewegt sich nur das stark, was voll durchgelassen wird; unter 1 bewegt sich das, was teilweise durchgelassen wird, mehr."},
    {"This brush fades out on surface that turns away from you: full strength where it faces you, none from the Limit angle on. A softer way to keep the sides of a form as they are.",
     "Dieser Pinsel blendet auf abgewandten Oberflächen aus: volle Stärke bei zugewandten Bereichen, keine ab dem Grenzwinkel. Eine sanftere Art, die Seiten einer Form beizubehalten."},
    {"This brush leaves surface that faces away from you alone: the far side of a thin part, the inside of a shell. Unlike Front faces only (every brush), it is this brush's own and Strength sets how much it holds back.",
     "Dieser Pinsel lässt abgewandte Oberflächen unberührt: die Rückseite dünner Teile oder das Innere einer Schale. Im Gegensatz zu Nur Vorderseiten (jeder Pinsel) gilt dies nur für diesen Pinsel, und Stärke regelt die Rückhaltung."},
    {"This brush moves only the face group where the stroke begins: one panel of a garment, one plate, even when the stroke runs over its border. The border's vertices move part way; Curve above 1 holds them still.",
     "Dieser Pinsel bewegt nur die Flächengruppe, an der der Strich beginnt: eine Stoffbahn, eine Platte, selbst wenn der Strich über den Rand hinausgeht. Die Randpunkte bewegen sich teilweise; Kurve über 1 hält sie fest."},
    {"This brush moves only the surface joined to the point under the cursor within the brush: the next finger, the other lip or a separate piece inside the brush stay put.",
     "Dieser Pinsel bewegt nur die mit dem Punkt unter dem Zeiger verbundene Oberfläche innerhalb des Pinsels: der Nachbarfinger, die andere Lippe oder getrennte Teile bleiben unbewegt."},
    {"This brush works only into cavities: creases, folds and pits. Invert works only on ridges and peaks (wear on edges). Curve above 1 keeps it to the deepest; below 1 lets shallower dips take more.",
     "Dieser Pinsel wirkt nur in Vertiefungen: Rillen, Falten und Gruben. Invertieren wirkt nur auf Kanten und Spitzen (Abnutzung an Kanten). Kurve über 1 beschränkt ihn auf die tiefsten Stellen; unter 1 werden auch flachere Senken stärker beeinflusst."},
    {"View angle",
     "Blickwinkel"},
    {"View angle curve",
     "Blickwinkelkurve"},
    {"View angle limit",
     "Blickwinkelgrenze"},
    {"View angle strength",
     "Blickwinkelstärke"},
    // Arrays (Tool > Parts > Array, core/PartArray.h)
    {"Showing %d of %d items: the copies' triangle limit. Lower the count to Apply.",
     "%d von %d Elementen angezeigt: das Dreieckslimit der Kopien. Verringere die Anzahl, um anzuwenden."},
    {"%d of %d copies are drawn as glass; the rest show solid. Lower the count to see them all as glass.",
     "%d von %d Kopien werden als Glas gezeichnet, die übrigen erscheinen massiv. Verringere die Anzahl, um alle als Glas zu sehen."},
    {"A point the axis goes through: X, Y, Z in scene units.",
     "Ein Punkt, durch den die Achse verläuft: X, Y, Z in Szeneneinheiten."},
    {"Array",
     "Array"},
    {"Centre",
     "Zentrum"},
    {"Copies of the active Part placed by a rule: a ring (Radial), a row (Linear), a Grid or a Spiral. They are drawn from the Part's own mesh, so sculpting it changes every copy and they cost almost no memory. Apply makes them linked Parts; Merge makes one mesh of them all. Each change is one undo step.",
     "Kopien des aktiven Teils nach einer Regel angeordnet: ein Ring (Radial), eine Reihe (Linear), ein Grid oder eine Spiral. Sie stammen aus dem eigenen Mesh des Teils; Bildhauern verändert also jede Kopie und sie verbrauchen fast keinen Speicher. Anwenden macht sie zu verknüpften Teilen; Zusammenführen macht daraus ein einziges Mesh. Jede Änderung ist ein Rückgängig-Schritt."},
    {"From one item to the next along X, Y and Z, in scene units.",
     "Von einem Element zum nächsten entlang X, Y und Z, in Szeneneinheiten."},
    {"From one item to the next: X, Y, Z in scene units.",
     "Von einem Element zum nächsten: X, Y, Z in Szeneneinheiten."},
    {"Grid",
     "Gitter"},
    {"How far the last item is from the first along the axis.",
     "Abstand des letzten Elements vom ersten entlang der Achse."},
    {"How many items, the Part itself included (Ctrl+click to type up to 1024).",
     "Wie viele Elemente, einschließlich des Teils selbst (Strg+Klick zum Eingeben von bis zu 1024)."},
    {"Items along X, Y and Z (up to 1024 in all).",
     "Elemente entlang X, Y und Z (insgesamt bis zu 1024)."},
    {"Linear",
     "Linear"},
    {"Make the copies Parts: linked to this one (one shared mesh), each where it is shown",
     "Kopien zu Teilen machen: mit diesem verknüpft (ein geteiltes Mesh), jeweils an der angezeigten Stelle"},
    {"Merge every copy into this Part's mesh (real geometry: one mesh)",
     "Jede Kopie in das Mesh dieses Teils zusammenführen (echte Geometrie: ein Mesh)"},
    {"Moves the ring's centre away from the Part, so the ring gets wider.",
     "Bewegt das Zentrum des Rings vom Teil weg, sodass der Ring breiter wird."},
    {"Moves the spiral's centre away from the Part, so it gets wider.",
     "Bewegt das Zentrum der Spirale vom Teil weg, sodass sie breiter wird."},
    {"Offset",
     "Versatz"},
    {"Origin",
     "Ursprung"},
    {"Put the centre back at the scene origin",
     "Zentrum wieder am Szenenursprung platzieren"},
    {"Radial",
     "Radial"},
    {"Radius",
     "Radius"},
    {"Radius %.3f",
     "Radius %.3f"},
    {"Span",
     "Spanne"},
    {"Span %.0f\xc2\xb0",
     "Spanne %.0f°"},
    {"Spiral",
     "Spirale"},
    {"Take the array away (undo brings it back)",
     "Array entfernen (Rückgängig stellt es wieder her)"},
    {"The angle the copies spread over: 360 makes a closed ring; less puts the last copy at the end of it.",
     "Der Winkel, über den sich die Kopien verteilen: 360 ergibt einen geschlossenen Ring; weniger platziert die letzte Kopie an dessen Ende."},
    {"The axis the copies turn about (through Centre)",
     "Die Achse, um die sich die Kopien drehen (durch Zentrum)"},
    {"This Part shares its mesh with linked Parts: Make Unique first, or Apply",
     "Dieses Teil teilt sein Mesh mit verknüpften Teilen: Zuerst Eindeutig machen, oder Anwenden"},
    {"Turns",
     "Umdrehungen"},
    {"Turns %.2f",
     "Umdrehungen %.2f"},
    {"Whole turns from the first item to the last.",
     "Ganze Umdrehungen vom ersten bis zum letzten Element."},
    {"Curve from Edges",
     "Kurve aus Kanten"},
    {"Make a Curve Part along the selected edges (an edge loop stays a closed loop): its points are the vertices. Resample, Fit and Tube from curve in Tool > Tube work on it. Separate lines of edges make one curve each.",
     "Erstellt ein Kurventeil entlang der ausgewählten Kanten (ein Kanten-Loop bleibt geschlossen): Seine Punkte sind die Eckpunkte. Neu abtasten, Glatt einpassen und Röhre aus Kurve unter Tool > Tube wirken darauf. Getrennte Kantenlinien ergeben je eine Kurve."},
    {"Fit Smooth",
     "Glatt einpassen"},
    {"A smooth curve with as few points as it needs: keeps the fewest points that stay within half a radius of the line now. A polyline of many points (from edges, or clicked point by point) becomes a smooth curve that is easy to edit. Undo brings the points back.",
     "Eine glatte Kurve mit so wenigen Punkten wie nötig: Behält die wenigsten Punkte, die innerhalb eines halben Radius der jetzigen Linie bleiben. Ein Polygonzug aus vielen Punkten (aus Kanten oder Punkt für Punkt geklickt) wird zu einer glatten Kurve, die leicht zu bearbeiten ist. Rückgängig holt die Punkte zurück."},
    {"Show or hide the micro detail: off draws the surface under it, faster on a big level. Strokes on a micro level wait while it is hidden; the level itself is kept.",
     "Zeigt oder verbirgt das Mikrodetail: aus zeichnet die Oberfläche darunter, schneller bei einer großen Stufe. Striche auf einer Mikrostufe warten, solange sie verborgen ist; die Stufe bleibt erhalten."},
    {"Glass",
     "Glas"},
    {"How much glass gives the full tint, in quarter-sizes of the Part: thicker parts are tinted deeper, thin ones stay clear.",
     "Glasmenge für die volle Tönung, in Viertelgrößen des Teils: Dickere Teile sind dunkler getönt, dünne bleiben transparent."},
    {"How see-through the Part is: 1 is clear, less lets its own surface show through.",
     "Wie durchsichtig das Teil ist: 1 ist transparent, weniger lässt die eigene Oberfläche durchscheinen."},
    {"Glass Refraction",
     "Glasbrechung"},
    {"Glass recipe",
     "Glas-Rezept"},
    {"Glass, water and diamond Parts (Material > This Part) show the scene behind them bent by their index and blurred when frosted: one copy of the frame per frame while a glass Part is on screen. Off, they are seen straight through, as a pane, and cost less on slow GPUs. Scenes without glass are unaffected either way.",
     "Glas-, Wasser- und Diamant-Teile (Material > Dieses Teil) zeigen die Szene dahinter durch ihren Index gebrochen und bei Mattierung unscharf: eine Frame-Kopie pro Frame, solange ein Glas-Teil auf dem Bildschirm zu sehen ist. Ausgeschaltet sind sie wie eine Glasscheibe direkt durchsichtig und beanspruchen langsame GPUs weniger. Szenen ohne Glas bleiben in beiden Fällen unbeeinflusst."},
    {"How frosted the glass is: 0 shows the scene behind sharp, higher blurs it and softens the reflections (Frosted Glass is 0.4).",
     "Wie matt das Glas ist: 0 zeigt die Szene dahinter scharf, höhere Werte zeichnen sie unscharf und weichen Reflexionen ab (Frosted Glass ist 0.4)."},
    {"Index",
     "Index"},
    {"Index %.2f",
     "Index %.2f"},
    {"The colour the glass takes on at full depth. White is clear.",
     "Die Farbe, die das Glas bei voller Tiefe annimmt. Weiß ist transparent."},
    {"The index of refraction: water 1.33, glass 1.5, diamond 2.42. A higher index mirrors the environment more strongly at the edges. The view does not bend what is behind the Part.",
     "Der Brechungsindex: Wasser 1.33, Glas 1.5, Diamant 2.42. Ein höherer Index spiegelt die Umgebung an den Kanten stärker wider. Die Ansicht bricht nicht, was hinter dem Teil liegt."},
    {"This graphics chip can't tint glass by its thickness: it is drawn clear.",
     "Dieser Grafikchip kann Glas nicht nach seiner Dicke tönen: Es wird transparent dargestellt."},
    {"Lay a ready-made look on the Part: Clear Glass, Water, Diamond or Frosted Glass (a Material Recipe with a material; your own .sfmaterial files with one apply through Tool > Paint Layers or material_recipe). Undoable.",
     "Vorgefertigten Look auf das Teil anwenden: Clear Glass, Water, Diamond oder Frosted Glass (ein Material Recipe mit einem Material; eigene .sfmaterial-Dateien werden über Werkzeug > Malebenen oder material_recipe angewendet). Rückgängig machbar."},
    {"Lay a ready-made stack of Fill layers on the Part: Worn Metal, Painted Edges, Dirt and Dust, Rusted Iron, Wax, Oil Stain. They read the Part's Mesh Maps, so each model wears where it would. Clear Glass, Water, Diamond and Frosted Glass set the Part's own look instead (Material > This Part). Undoable.",
     "Vorgefertigten Stapel von Füllebenen auf das Teil anwenden: Worn Metal, Painted Edges, Dirt and Dust, Rusted Iron, Wax, Oil Stain. Diese lesen die Mesh Maps des Teils, sodass sich jedes Modell realistisch abnutzt. Clear Glass, Water, Diamond und Frosted Glass legen stattdessen das eigene Aussehen des Teils fest (Material > Dieses Teil). Rückgängig machbar."},
    {"Roughness",
     "Rauheit"},
    {"The index of refraction: water 1.33, glass 1.5, diamond 2.42. A higher index bends the scene behind the Part more and mirrors the environment more strongly at the edges. Only what is on screen can show through bent.",
     "Der Brechungsindex: Wasser 1.33, Glas 1.5, Diamant 2.42. Ein höherer Index bricht die Szene hinter des Teils stärker und spiegelt die Umgebung an den Rändern deutlicher wider. Nur Bildschirminhalte können gebrochen durchscheinen."},
    {"Tint",
     "Tönung"},
    {"Transmission",
     "Transmission"},
    {"Transmission %.2f",
     "Transmission %.2f"},
    {"Stored Masks",
     "Gespeicherte Masken"},
    {"Up",
     "Hoch"},
    {"Down",
     "Runter"},
    {"Wipe All",
     "Alle löschen"},
    {"No stored masks yet: Store saves the mask.",
     "Noch keine gespeicherten Masken: Speichern sichert die Maske."},
    {"Delete the selected sets (undo brings them back).",
     "Die ausgewählten Sets löschen (Rückgängig stellt sie wieder her)."},
    {"Move the selected set one place up the list. Order is kept in the project.",
     "Das ausgewählte Set in der Liste eine Position nach oben verschieben. Die Reihenfolge bleibt im Projekt erhalten."},
    {"Move the selected set one place down the list. Order is kept in the project.",
     "Das ausgewählte Set in der Liste eine Position nach unten verschieben. Die Reihenfolge bleibt im Projekt erhalten."},
    {"Make a new set from the picked ones (Ctrl+click or Shift+click to pick several): the larger of their masks at every vertex, and the faces any of them shows. The picked sets stay.",
     "Ein neues Set aus den ausgewählten erstellen (Ctrl+click oder Shift+click zum Auswählen mehrerer): der größere ihrer Maskenwerte an jedem Vertex und die Flächen, die mindestens eines davon zeigt. Die ausgewählten Sets bleiben erhalten."},
    {"Make the picked sets' masks hard-edged: values from one half up become fully masked, the rest unmasked. Their other channels stay.",
     "Die Masken der ausgewählten Sets hartkantig machen: Werte ab der Hälfte aufwärts werden vollständig maskiert, der Rest unmaskiert. Ihre anderen Kanäle bleiben erhalten."},
    {"Mask name",
     "Maskenname"},
    {"Load mode",
     "Lademodus"},
    {"Name of the stored mask Store makes; storing again with the same name replaces it.",
     "Name der gespeicherten Maske, die Speichern erstellt; erneutes Speichern unter demselben Namen ersetzt sie."},
    {"Store this Part's mask, soft edges included, as a named mask (one undo step). Stored masks restore at any subdivision level and are saved in the project.",
     "Speichert die Maske dieses Teils samt weicher Kanten als benannte Maske (ein Rückgängig-Schritt). Gespeicherte Masken lassen sich auf jeder Unterteilungsstufe wiederherstellen und werden im Projekt gespeichert."},
    {"How Restore meets the current mask: Replace it, or Union (the larger of the two), Intersect or Subtract the stored one.",
     "Wie Wiederherstellen auf die aktuelle Maske trifft: Ersetzen, oder die gespeicherte Maske per Vereinigen (der größere Wert beider), Schneiden oder Subtrahieren anwenden."},
    {"Put the selected stored mask back, carried to the current subdivision level. One undo step.",
     "Stellt die ausgewählte gespeicherte Maske wieder her, übertragen auf die aktuelle Unterteilungsstufe. Ein Rückgängig-Schritt."},
    {"Delete every stored mask (sets that also hold groups, paint, visibility, UVs or a shape stay). One undo step.",
     "Löscht alle gespeicherten Masken (Sets, die auch Gruppen, Farbe, Sichtbarkeit, UVs oder eine Form enthalten, bleiben erhalten). Ein Rückgängig-Schritt."},
    {"Delete every set of this Part. One undo step.",
     "Löscht alle Sets dieses Teils. Ein Rückgängig-Schritt."},
    {"Store Morph Target",
     "Morph-Ziel speichern"},
    {"Switch",
     "Tauschen"},
    {"Swap the surface with the stored Morph Target: the surface becomes the stored shape and the target becomes the shape it was, so the Morph brush brings the other one back. Switch again to go back. Whole Part, positions only, needs the same mesh. One undo step.",
     "Tauscht die Oberfläche mit dem gespeicherten Morph-Ziel: Die Oberfläche wird zur gespeicherten Form und das Ziel zur bisherigen Form, sodass der Morph-Pinsel die andere zurückbringt. Erneut tauschen geht zurück. Ganzer Teil, nur Positionen, gleiches Netz nötig. Ein Rückgängig-Schritt."},
    {"Switch is off: the Morph Target doesn't fit this mesh (its topology changed).",
     "Tauschen ist aus: Das Morph-Ziel passt nicht zu diesem Netz (die Topologie hat sich geändert)."},
    {"Delete Morph Target",
     "Morph-Ziel löschen"},
    {"Project Morph",
     "Morph projizieren"},
    {"Morph",
     "Morph"},
    {"Morph %.2f",
     "Morph %.2f"},
    {"No morph target yet: Store Morph Target saves the shape.",
     "Noch kein Morph-Ziel: Morph-Ziel speichern sichert die Form."},
    {"Store this Part's shape as its morph target (storing again replaces it). One undo step; saved in the project.",
     "Speichert die Form dieses Teils als Morph-Ziel (erneutes Speichern ersetzt es). Ein Rückgängig-Schritt; im Projekt gespeichert."},
    {"Delete the stored shape (undo brings it back).",
     "Löscht die gespeicherte Form (Rückgängig holt sie zurück)."},
    {"How much of the morph moves the surface along X (the Part's left to right). 0 keeps every X.",
     "Wie stark der Morph die Oberfläche entlang X bewegt (links nach rechts des Teils). 0 behält jedes X bei."},
    {"How much of the morph moves the surface along Y (up and down). 0 keeps every Y.",
     "Wie stark der Morph die Oberfläche entlang Y bewegt (oben und unten). 0 behält jedes Y bei."},
    {"How much of the morph moves the surface along Z (toward and away from you). 0 keeps every Z.",
     "Wie stark der Morph die Oberfläche entlang Z bewegt (auf Sie zu und von Ihnen weg). 0 behält jedes Z bei."},
    {"Blend the surface from where it is (0) to the stored shape (1), within the mask. Letting go is one undo step.",
     "Überblendet die Oberfläche von ihrer aktuellen Position (0) zur gespeicherten Form (1), innerhalb der Maske. Loslassen ist ein Rückgängig-Schritt."},
    {"Move the whole surface all of the way to the stored shape (within the mask and the Width, Height and Distance above). One undo step.",
     "Bewegt die gesamte Oberfläche vollständig zur gespeicherten Form (innerhalb der Maske sowie Breite, Höhe und Abstand oben). Ein Rückgängig-Schritt."},
    {"Move every vertex onto the nearest point of the stored shape's surface within Reach, so detail sculpted since follows it. One undo step.",
     "Bewegt jeden Vertex auf den nächsten Punkt der Oberfläche der gespeicherten Form innerhalb der Reichweite, sodass seitdem modellierte Details ihr folgen. Ein Rückgängig-Schritt."},
    {"How far Project Morph searches, as a fraction of the Part's size.",
     "Wie weit Morph projizieren sucht, als Bruchteil der Größe des Teils."},
    {"Fly",
     "Fliegen"},
    {"Fly through the scene: W A S D move, Q and E go down and up, the mouse looks around, the wheel sets the speed and Shift is faster. Press it again, Esc or click to land: orbiting then turns about the middle of the view. Hold the key instead of tapping it to fly only while it is down. Needs the perspective view (Orthographic off); the keys are free outside a flight.",
     "Fliege durch die Szene: W A S D bewegen, Q und E senken und heben, die Maus schaut umher, das Rad stellt das Tempo ein und Shift ist schneller. Erneut drücken, Esc oder klicken zum Landen: der Orbit dreht sich dann um die Mitte der Ansicht. Taste gedrückt halten statt antippen, um nur während des Haltens zu fliegen. Erfordert die Perspektivansicht (Orthografisch aus); die Tasten sind außerhalb des Flugs frei."},
    {"Fly needs the perspective view: turn Orthographic off first",
     "Fliegen erfordert die Perspektivansicht: schalte zuerst Orthografisch aus"},
    {"Fly off: orbiting turns about the middle of the view",
     "Flug aus: Drehung erfolgt um die Mitte der Ansicht"},
    {"Fly speed %.2f view lengths a second",
     "Fluggeschwindigkeit %.2f Ansichtslängen pro Sekunde"},
    {"Flying: W A S D move, Q / E down and up. Esc lands",
     "Fliegen: W A S D bewegen, Q / E runter und hoch. Esc landet"},
    {"Fold guides",
     "Faltenführungen"},
    {"Draw curves on the cloth: the Cloth brush and Drape fold along them.",
     "Zeichne Kurven auf den Stoff: Der Cloth-Pinsel und Drapieren falten entlang dieser Kurven."},
    {"Fold strength %.0f",
     "Faltenstärke %.0f"},
    {"Fold strength",
     "Faltenstärke"},
    {"Fold width %.0f%%",
     "Faltenbreite %.0f%%"},
    {"Fold width",
     "Faltenbreite"},
    {"How strongly the cloth folds along the curves: 0 ignores them, 100 pre-creases the fabric there so the folds run along each curve. Stiff fabric (Leather) needs more.",
     "Wie stark sich der Stoff entlang der Kurven faltet: 0 ignoriert sie, 100 knickt den Stoff dort vor, sodass die Falten jeder Kurve folgen. Steifer Stoff (Leder) braucht mehr."},
    {"How far from a curve the pull reaches, as a share of the Part's size. A narrow band makes one crisp fold; a wide one a bundle of folds.",
     "Wie weit der Zug von einer Kurve reicht, als Anteil an der Größe des Teils. Ein schmales Band erzeugt eine scharfe Falte; ein breites ein Bündel Falten."},
    {"Folds run along the curve. Mask the cloth to hold it in place: masked areas never fold.",
     "Falten verlaufen entlang der Kurve. Maskiere den Stoff, um ihn festzuhalten: Maskierte Bereiche falten sich nie."},
    {"The Fold Guides brush: drag on a cloth Part to draw a curve the Cloth brush and Drape pull folds along. A curve that ends where it started becomes a loop. Symmetry mirrors it; Alt+click a curve to delete it. Pick any brush to sculpt again.",
     "Der Faltenführungen-Pinsel: Ziehe auf einem Stoff-Teil, um eine Kurve zu zeichnen, entlang der der Cloth-Pinsel und Drapieren Falten ziehen. Eine Kurve, die an ihrem Startpunkt endet, wird zur Schleife. Symmetrie spiegelt sie; Alt+click auf eine Kurve löscht sie. Wähle einen beliebigen Pinsel, um weiter zu modellieren."},
    {"Delete the last Fold guide curve drawn (with its mirror copies).",
     "Löscht die zuletzt gezeichnete Faltenführungs-Kurve (samt Spiegelkopien)."},
    {"Delete every Fold guide curve of this Part.",
     "Löscht alle Faltenführungs-Kurven dieses Teils."},
    {"Choose OBJ...",
     "OBJ wählen..."},
    {"Use active Part",
     "Aktives Teil verwenden"},
    {"View Figure: a skull, made in SculptForge.",
     "Ansichtsfigur: ein Schädel, erstellt in SculptForge."},
    {"View Figure: an anvil, made in SculptForge.",
     "Ansichtsfigur: ein Amboss, erstellt in SculptForge."},
    {"View Figure: pick an .obj file to show in the corner (decimated to a few thousand triangles).",
     "Ansichtsfigur: eine .obj-Datei für die Anzeige in der Ecke wählen (auf wenige tausend Dreiecke dezimiert)."},
    {"View Figure: show a small copy of the active Part in the corner (decimated, the Part itself is not touched).",
     "Ansichtsfigur: eine kleine Kopie des aktiven Teils in der Ecke anzeigen (dezimiert, das Teil selbst bleibt unverändert)."},
    {"View Figure: the shaded head (the default).",
     "Ansichtsfigur: der schattierte Kopf (Standard)."},
    {"View Figure: your own model, the one you last picked with Use active Part or Choose OBJ (the active Part when you have not picked one yet).",
     "Ansichtsfigur: Ihr eigenes Modell, das zuletzt mit Aktives Teil verwenden oder OBJ wählen gewählt wurde (das aktive Teil, solange noch keines gewählt wurde)."},
    {"Screencast keys",
     "Tasten einblenden"},
    {"Left click",
     "Linksklick"},
    {"Middle click",
     "Mittelklick"},
    {"Right click",
     "Rechtsklick"},
    {"Mouse button",
     "Maustaste"},
    {"Pen tip",
     "Stiftspitze"},
    {"Pen button",
     "Stifttaste"},
    {"Scroll up",
     "Nach oben scrollen"},
    {"Scroll down",
     "Nach unten scrollen"},
    {"For talks and tutorials: show the keys, mouse buttons and pen buttons you press in a small stack at the bottom right of the canvas, each fading a moment after you let go. Off by default. Nothing you type into a text field is ever shown.",
     "Für Vorträge und Tutorials: Zeigt die gedrückten Tasten, Maustasten und Stifttasten in einem kleinen Stapel unten rechts auf der Arbeitsfläche an, wobei jede kurz nach dem Loslassen verblasst. Standardmäßig deaktiviert. Eingaben in Textfeldern werden niemals angezeigt."},
    {"Watch USD file...",
     "USD-Datei überwachen..."},
    {"Stop watching USD file",
     "USD-Datei nicht mehr überwachen"},
    {"USD file changed",
     "USD-Datei geändert"},
    {"Reload from file",
     "Aus Datei neu laden"},
    {"Keep mine",
     "Meine behalten"},
    {"The file was saved again, and these Parts were also changed here:",
     "Die Datei wurde erneut gespeichert, und diese Teile wurden auch hier geändert:"},
    {"Reload from file replaces them with the file's version (Undo brings your changes back). Keep mine leaves them as they are.",
     "Aus Datei neu laden ersetzt sie durch die Version aus der Datei (Rückgängig stellt Ihre Änderungen wieder her). Meine behalten lässt sie unverändert."},
    {"Open a USD file as Parts and reload them each time the file is saved again (a scene another program keeps saving, a script's output). A Part you changed here asks first. Local files only.",
     "Eine USD-Datei als Teile öffnen und sie jedes Mal neu laden, wenn die Datei erneut gespeichert wird (eine Szene, die ein anderes Programm laufend speichert, oder die Ausgabe eines Skripts). Bei einem hier geänderten Teil wird zuerst gefragt. Nur lokale Dateien."},
    {"Leave the watched USD file's Parts as they are: they no longer reload when it is saved.",
     "Die Teile der überwachten USD-Datei unverändert lassen: Sie werden beim Speichern nicht mehr neu geladen."},
    {"Another seed gives another pattern with the same settings.",
     "Ein anderer Seed erzeugt ein anderes Muster bei gleichen Einstellungen."},
    {"Bumps",
     "Beulen"},
    {"Cells",
     "Zellen"},
    {"Could not save the preset",
     "Vorlage konnte nicht gespeichert werden"},
    {"Fine Pores",
     "Feine Poren"},
    {"Hammered",
     "Gehämmert"},
    {"How many noise features fit across the Part: higher is finer.",
     "Wie viele Rauschdetails auf das Teil passen: höher ist feiner."},
    {"Layers of finer noise on top (each twice as fine and half as strong).",
     "Schichten feineren Rauschens darüber (jede doppelt so fein und halb so stark)."},
    {"Make Noise",
     "Rauschen erzeugen"},
    {"Pattern alpha",
     "Muster-Alpha"},
    {"The alpha tiled along the UVs: a built-in pattern, or the brush's alpha (load an image as the brush's alpha to use your own).",
     "Das entlang der UVs gekachelte Alpha: ein eingebautes Muster oder das Alpha des Pinsels (für ein eigenes ein Bild als Pinsel-Alpha laden)."},
    {"Through UVs",
     "Entlang der UVs"},
    {"Tiles the alpha along the Part's UVs instead of from three sides, and joins the island borders so no seam shows. Needs UVs (Tool > UV > Unwrap).",
     "Kachelt das Alpha entlang der UVs des Teils statt von drei Seiten und verbindet die Inselränder, sodass keine Naht sichtbar ist. Braucht UVs (Tool > UV > Unwrap)."},
    {"Mask Magnify",
     "Maske verstärken"},
    {"Mask by noise",
     "Nach Rauschen maskieren"},
    {"Masks the Part by the noise (the curve's height: high is masked), adding to the mask it has.",
     "Maskiert das Teil nach dem Rauschen (Höhe der Kurve: hoch wird maskiert) und fügt es der vorhandenen Maske hinzu."},
    {"No preview on a Part this dense: Apply, then undo to compare",
     "Keine Vorschau bei so dichtem Teil: Anwenden, dann zum Vergleichen rückgängig machen"},
    {"Noise",
     "Rauschen"},
    {"Noise curve",
     "Rauschkurve"},
    {"Noise type",
     "Rauschtyp"},
    {"Opens the Noise window: procedural noise or an alpha over the whole Part, with a curve, a live preview, Mask and Unmask by noise and presets, then Apply.",
     "Öffnet das Rauschen-Fenster: prozedurales Rauschen oder ein Alpha über das ganze Teil, mit Kurve, Live-Vorschau, Maskieren und Demaskieren nach Rauschen sowie Vorlagen, dann Anwenden."},
    {"Pebbles",
     "Kiesel"},
    {"Preset name",
     "Vorlagenname"},
    {"Presets",
     "Vorlagen"},
    {"Removes mask where the noise is high.",
     "Entfernt die Maske dort, wo das Rauschen hoch ist."},
    {"Ridges",
     "Grate"},
    {"Rough Stone",
     "Rauer Stein"},
    {"Save preset",
     "Vorlage speichern"},
    {"Saved preset",
     "Vorlage gespeichert"},
    {"Saves these settings as a preset in the Library's Noise folder, listed under Presets from then on.",
     "Speichert diese Einstellungen als Vorlage im Ordner Rauschen der Bibliothek, ab dann unter Vorlagen aufgeführt."},
    {"Sets the curve back to a straight line (the noise as it is).",
     "Setzt die Kurve auf eine gerade Linie zurück (das unveränderte Rauschen)."},
    {"Shapes the noise: its value (left to right) becomes the height (bottom to top), and the middle is no change. Flatten the top for plateaus, the bottom for pits only. Drag a point; double-click to add one (up to 5); right-click a point to remove it.",
     "Formt das Rauschen: Sein Wert (links nach rechts) wird zur Höhe (unten nach oben), die Mitte ändert nichts. Oben abflachen für Plateaus, unten nur für Vertiefungen. Punkt ziehen; Doppelklick fügt einen hinzu (bis zu 5); Rechtsklick auf einen Punkt entfernt ihn."},
    {"Shows the noise on the Part while you set it. Nothing changes until Apply: the preview is not in the undo history and is never saved or exported.",
     "Zeigt das Rauschen beim Einstellen auf dem Teil. Bis zum Anwenden ändert sich nichts: Die Vorschau erscheint nicht im Verlauf und wird nie gespeichert oder exportiert."},
    {"Starting points (Fine Pores, Wrinkles, Rough Stone, Pebbles, Hammered), then the presets you saved, kept in the Library's Noise folder.",
     "Ausgangspunkte (Feine Poren, Falten, Rauer Stein, Kiesel, Gehämmert), danach gespeicherte Vorlagen im Ordner Rauschen der Bibliothek."},
    {"Straight curve",
     "Gerade Kurve"},
    {"Symmetric",
     "Symmetrisch"},
    {"The alpha tiled over the surface: a built-in pattern, or the brush's alpha (load an image as the brush's alpha to use your own).",
     "Das über die Oberfläche gekachelte Alpha: ein integriertes Muster oder das Alpha des Pinsels (ein Bild als Pinsel-Alpha laden, um ein eigenes zu verwenden)."},
    {"The brush's alpha",
     "Alpha des Pinsels"},
    {"Stamps (edges show when tiled)", "Stempel (Kanten beim Kacheln sichtbar)"},
    {"The largest offset, in percent of the Part's size. Below 0 the noise goes the other way (bumps become dents).",
     "Der größte Versatz in Prozent der Größe des Teils. Unter 0 kehrt sich das Rauschen um (Beulen werden zu Dellen)."},
    {"The name to save these settings under.",
     "Der Name, unter dem diese Einstellungen gespeichert werden."},
    {"The same noise on both sides of X = 0, for a symmetric model.",
     "Dasselbe Rauschen auf beiden Seiten von X = 0, für ein symmetrisches Modell."},
    {"Unmask by noise",
     "Nach Rauschen demaskieren"},
    {"What the mask does: 0 keeps masked areas as they are (as brushes do), 1 ignores the mask, above 1 makes the noise that many times stronger where it is masked.",
     "Wirkung der Maske: 0 lässt maskierte Bereiche unverändert (wie bei Pinseln), 1 ignoriert die Maske, über 1 macht das Rauschen an maskierten Stellen entsprechend vielfach stärker."},
    {"Wrinkles",
     "Falten"},
    {"Adds the noise to the active Part (its micro level when it has one) as one undo step. Preview goes off: turn it on again to add more on top.",
     "Fügt das Rauschen dem aktiven Teil (dessen Mikro-Ebene, falls vorhanden) als einen Rückgängig-Schritt hinzu. Die Vorschau wird ausgeschaltet: Schalten Sie sie wieder ein, um mehr darüber hinzuzufügen."},
    {"X ring is edge-on: use Rotate (R) or turn the view", "Der X-Ring steht kantig zur Ansicht: nutze Drehen (R) oder drehe die Ansicht"},
    {"Y ring is edge-on: use Rotate (R) or turn the view", "Der Y-Ring steht kantig zur Ansicht: nutze Drehen (R) oder drehe die Ansicht"},
    {"Z ring is edge-on: use Rotate (R) or turn the view", "Der Z-Ring steht kantig zur Ansicht: nutze Drehen (R) oder drehe die Ansicht"},
    // --- PanelDaz.cpp, Config.cpp: the DAZ Studio and Poser bridge (tools/i18n/coverage.py) ---
    {"DAZ Studio and Poser bridge scripts: RAMWorks & Claude, CC BY 4.0, changed for SculptForge.",
     "Skripte der Brücke für DAZ Studio und Poser: RAMWorks & Claude, CC BY 4.0, für SculptForge angepasst."},
    {"DAZ Studio and Poser",
     "DAZ Studio und Poser"},
    {"Dynamic topology adds and removes points. %s can only take back the same points, in the same order, that it sent.",
     "Dynamische Topologie fügt Punkte hinzu und entfernt sie. %s kann nur genau die Punkte in derselben Reihenfolge zurücknehmen, die es gesendet hat."},
    {"Get from DAZ Studio or Poser",
     "Aus DAZ Studio oder Poser abrufen"},
    {"Keep it on",
     "Eingeschaltet lassen"},
    {"Load the figure as soon as the Send to SculptForge script writes it (checked once a second). Off: use Get from DAZ Studio or Poser.",
     "Lädt die Figur, sobald das Skript Send to SculptForge sie schreibt (jede Sekunde geprüft). Aus: Aus DAZ Studio oder Poser abrufen verwenden."},
    {"Load the figure the Send to SculptForge script last wrote. This happens by itself while Get automatically is on.",
     "Lädt die zuletzt vom Skript Send to SculptForge geschriebene Figur. Geschieht automatisch, solange Automatisch abrufen aktiv ist."},
    {"Nothing was sent.",
     "Es wurde nichts gesendet."},
    {"Pick Poser's own folder (the one that holds Runtime): SculptForge puts the two bridge scripts into its Scripts menu, after showing you the list.",
     "Wähle den eigenen Ordner von Poser (den mit Runtime): SculptForge legt die beiden Bridge-Skripte in dessen Scripts-Menü ab, nachdem dir die Liste angezeigt wurde."},
    {"Pick your DAZ Studio content library: SculptForge puts the two bridge scripts into its Scripts folder, after showing you the list.",
     "Wähle deine Inhaltsbibliothek von DAZ Studio: SculptForge legt die beiden Bridge-Skripte in deren Scripts-Ordner ab, nachdem dir die Liste angezeigt wurde."},
    {"Replace the changed files",
     "Geänderte Dateien ersetzen"},
    {"Scripts by RAMWorks & Claude (CC BY 4.0).",
     "Skripte von RAMWorks & Claude (CC BY 4.0)."},
    {"SculptForge will write these files:",
     "SculptForge schreibt diese Dateien:"},
    {"Send back",
     "Zurücksenden"},
    {"Send back needs the same points",
     "Zurücksenden erfordert dieselben Punkte"},
    {"Send back to %s",
     "Zurücksenden an %s"},
    {"Send the sculpt back to DAZ Studio or Poser, where Get from SculptForge makes it a morph. Same points, same order: dynamic topology, remesh and decimate can't go back.",
     "Sendet die Skulptur zurück an DAZ Studio oder Poser, wo Get from SculptForge daraus einen Morph erstellt. Dieselben Punkte, dieselbe Reihenfolge: Dynamische Topologie, Remesh und Dezimieren können nicht zurück."},
    {"new file",
     "neue Datei"},
    {"already there",
     "schon vorhanden"},
    {"will be updated",
     "wird aktualisiert"},
    {"changed by someone",
     "von jemandem geändert"},
    {"Sent back: now run Get from SculptForge in %s",
     "Zurückgesendet: jetzt Get from SculptForge in %s ausführen"},
    {"Already set up: these files are in place.",
     "Schon eingerichtet: Diese Dateien sind vorhanden."},
    {"Set up %s",
     "%s einrichten"},
    {"Set up in DAZ Studio...",
     "In DAZ Studio einrichten..."},
    {"Set up in Poser...",
     "In Poser einrichten..."},
    {"Set up once, then use Send to SculptForge\nthere (Help > User Guide > DAZ Studio and Poser).",
     "Einmal einrichten, dann dort Send to SculptForge\nverwenden (Hilfe > Benutzerhandbuch > DAZ Studio und Poser)."},
    {"Set up",
     "Einrichten"},
    {"Then in DAZ Studio: Content Library > Scripts > RAMWorks > RAMWorks SculptForge Bridge > Send to SculptForge.",
     "Dann in DAZ Studio: Content Library > Scripts > RAMWorks > RAMWorks SculptForge Bridge > Send to SculptForge."},
    {"Then restart Poser: Scripts > RAMWorks SculptForge Bridge > Send to SculptForge.",
     "Dann Poser neu starten: Scripts > RAMWorks SculptForge Bridge > Send to SculptForge."},
    {"This Part's points are not the ones %s sent: dynamic topology, a remesh, decimate or a cut changes them.",
     "Die Punkte dieses Teils stimmen nicht mit denen überein, die %s gesendet hat: Dynamische Topologie, Remesh, Dezimieren oder ein Schnitt verändern sie."},
    {"Turn it off",
     "Ausschalten"},
    {"Way back: Undo until before that step. If the step is gone: duplicate this Part, send the figure again, then use Project Detail from the copy.",
     "Weg zurück: Bis vor diesen Schritt rückgängig machen. Falls der Schritt weg ist: dieses Teil duplizieren, die Figur erneut senden und dann Project Detail von der Kopie verwenden."},
    // --- PanelMax.cpp, Config.cpp: the 3ds Max bridge (tools/i18n/coverage.py) ---
    {"Send to 3ds Max",
     "An 3ds Max senden"},
    {"Get from 3ds Max",
     "Von 3ds Max holen"},
    {"Turn the 3ds Max bridge off",
     "3ds Max-Bridge deaktivieren"},
    {"Needs the SculptForge script in 3ds Max\n(Help > User Guide > Working with 3ds Max).",
     "Erfordert das SculptForge-Skript in 3ds Max\n(Hilfe > Benutzerhandbuch > Arbeiten mit 3ds Max)."},
    {"Send the visible Parts to 3ds Max (OBJ with quads and UVs) through the exchange folder you chose; Get from SculptForge in 3ds Max's SculptForge menu loads them, replacing the objects they came from by name.",
     "Sendet die sichtbaren Teile an 3ds Max (OBJ mit Quads und UVs) über den gewählten Austauschordner; \"Von SculptForge abrufen\" im SculptForge-Menü von 3ds Max lädt sie und ersetzt die ursprünglichen Objekte anhand ihres Namens."},
    {"Load what 3ds Max last sent with the script's Send to SculptForge. Each object replaces the Part with its name (undoable) or becomes a new one.",
     "Lädt, was 3ds Max zuletzt über \"An SculptForge senden\" im Skript gesendet hat. Jedes Objekt ersetzt das gleichnamige Teil (rückgängig machbar) oder wird zu einem neuen."},
    {"Choose the folder SculptForge and 3ds Max exchange meshes through (pick the same one in 3ds Max's SculptForge script). SculptForge reads and writes only there: when you send or get, and when 3ds Max sends while Get automatically is on.",
     "Wählen Sie den Ordner, über den SculptForge und 3ds Max Meshes austauschen (wählen Sie denselben im SculptForge-Skript von 3ds Max). SculptForge liest und schreibt nur dort: beim Senden oder Abrufen sowie wenn 3ds Max sendet, während \"Automatisch abrufen\" aktiviert ist."},
    {"Load what 3ds Max sends as soon as it arrives: SculptForge checks the exchange folder's manifest every 250 ms (its modification time and size only). On once you choose the folder; off: use Get from 3ds Max.",
     "Lädt Sendungen aus 3ds Max sofort nach Eintreffen: SculptForge prüft das Manifest des Austauschordners alle 250 ms (nur Änderungszeit und Größe). Nach Auswahl des Ordners aktiv; deaktiviert: \"Von 3ds Max abrufen\" verwenden."},
    {"Symmetry is on: operations and Gizmo moves of the selection also act on its mirror image (drawn dimmer). An operation that doesn't mirror yet says so and applies to the selection only, not its mirror image.",
     "Symmetrie ist an: Operationen und Gizmo-Bewegungen der Auswahl wirken auch auf ihr Spiegelbild (blasser gezeichnet). Eine Operation, die noch nicht spiegelt, sagt das und gilt nur für die Auswahl, nicht für ihr Spiegelbild."},
    {"Radial symmetry doesn't follow a Gizmo move of the selection yet: turn Radial off to move it",
     "Radiale Symmetrie folgt einer Gizmo-Bewegung der Auswahl noch nicht: Schalte Radial aus, um sie zu bewegen"},
    {"Radial: operations mirror; Gizmo moves of the selection don't follow it yet.", "Radial: Operationen werden gespiegelt; Gizmo-Bewegungen der Auswahl folgen dem noch nicht."},
    {"Twist along %.0f\xc2\xb0",
     "Verdrehen %.0f\xc2\xb0"},
    {"Size %.2f",
     "Größe %.2f"},
    {"Size at the end %.2f",
     "Größe am Ende %.2f"},
    {"Stand on surface %.2f",
     "Auf Oberfläche stellen %.2f"},
    {"Stop following",
     "Nicht mehr folgen"},
    {"This Part follows the curve while you edit it.",
     "Dieses Teil folgt der Kurve, während sie bearbeitet wird."},
    {"Repeat twist",
     "Wiederholungsverdrehung"},
    {"Repeat size",
     "Wiederholungsgröße"},
    {"Repeat size at the end",
     "Wiederholungsgröße am Ende"},
    {"Repeat follow thickness",
     "Wiederholung: Dicke folgen"},
    {"Repeat stand on surface",
     "Wiederholung: Auf Oberfläche stellen"},
    {"How many degrees the copies have turned in all from the start to the end of the curve, however many there are (positive is clockwise looking along the curve). Turn is per copy; this is the total.",
     "Um wie viele Grad sich die Kopien insgesamt vom Anfang bis zum Ende der Kurve gedreht haben, egal wie viele es sind (positiv ist im Uhrzeigersinn entlang der Kurve gesehen). Drehen gilt pro Kopie; dies ist die Summe."},
    {"The size of the copies, 1 is the Part as it is.",
     "Die Größe der Kopien, 1 entspricht dem unveränderten Teil."},
    {"The size at the end of the curve as a multiple of the size at its start: below 1 tapers the copies, above 1 grows them.",
     "Die Größe am Ende der Kurve als Vielfaches der Größe am Anfang: Unter 1 werden die Kopien verjüngt, über 1 vergrößert."},
    {"Sizes the copies with the curve's point radii too (relative to their average), so a thicker stretch of the curve gets bigger copies.",
     "Skaliert die Kopien zusätzlich nach den Punktradien der Kurve (relativ zu ihrem Durchschnitt), sodass ein dickerer Abschnitt der Kurve größere Kopien erhält."},
    {"Leans the thinnest side of each copy to the surface under it: 1 lies stitches flat and stands rivets up. Put the curve on the surface first (Snap points to surface).",
     "Neigt die dünnste Seite jeder Kopie zur Oberfläche darunter: Bei 1 liegen Stiche flach auf und Nieten stehen aufrecht. Kurve zuerst auf die Oberfläche legen (Punkte an Oberfläche einrasten)."},
    {"Front faces only is holding part of this surface still. Turn it off to pull it fully.",
     "\"Nur Vorderseiten\" hält einen Teil dieser Oberfläche fest. Deaktivieren Sie die Option, um sie vollständig zu ziehen."},
    {"Videos need ffmpeg",
     "Videos benötigen ffmpeg"},
    {"ffmpeg is a free program that reads the frames out of a video. It is not installed on this computer. Run this command in a terminal, then press Check again (no restart needed):",
     "ffmpeg ist ein kostenloses Programm, das die Einzelbilder aus einem Video liest. Es ist auf diesem Computer nicht installiert. Führen Sie diesen Befehl in einem Terminal aus und drücken Sie dann Erneut prüfen (kein Neustart nötig):"},
    {"Copy command",
     "Befehl kopieren"},
    {"Check again",
     "Erneut prüfen"},
    {"ffmpeg is still not found.",
     "ffmpeg wurde noch nicht gefunden."},
    {"Use a folder of photos instead",
     "Stattdessen einen Fotoordner verwenden"},
    {"Guide",
     "Anleitung"},
    // --- Member small asks (12-05): Reset to default, Insert mask, mask shape Visible surface only, Export, tray Undo ---
    {"Mask the inserted piece",
     "Eingefügtes Stück maskieren"},
    {"The inserted piece is masked, so brushes leave it alone while you sculpt around it. Clear the mask (Tool > Masking) to sculpt it too.",
     "Das eingefügte Stück wird maskiert, damit die Pinsel es in Ruhe lassen, während du darum herum sculptest. Lösche die Maske (Werkzeug > Maskieren), um es auch zu bearbeiten."},
    {"Show a preview",
     "Vorschau zeigen"},
    {"A ghost of the piece follows the pointer over the model. It is only a drawing until you let go; Esc drops it.",
     "Ein Geisterbild des Stücks folgt dem Zeiger über dem Modell. Es ist nur eine Zeichnung, bis du loslässt; Esc verwirft es."},
    {"Mask nothing",
     "Nichts maskieren"},
    {"Insert changes no mask.",
     "Einfügen ändert keine Maske."},
    {"Mask the original",
     "Original maskieren"},
    {"The model that was there is masked and the new piece is not, so you can sculpt it, split it or give it a face group at once. The model's own mask is replaced (Undo brings it back).",
     "Das vorhandene Modell wird maskiert und das neue Teil nicht, sodass es sofort modelliert, geteilt oder einer Flächengruppe zugewiesen werden kann. Die eigene Maske des Modells wird ersetzt (Rückgängig stellt sie wieder her)."},
    {"Through the model",
     "Durch das Modell"},
    {"Lasso Mask, Rectangle Mask and Circle Mask skip the surface the model covers along the view, as the Mask Pen does: the far side and the inside of an opening stay as they are. Off, a shape goes through the whole model. Kept between sessions; the cursor says which.",
     "Lasso Mask, Rectangle Mask und Circle Mask überspringen die Fläche, die das Modell in der Ansicht verdeckt, wie der Mask Pen: die Rückseite und das Innere einer Öffnung bleiben, wie sie sind. Aus: eine Form geht durch das ganze Modell. Wird zwischen Sitzungen gespeichert; der Cursor zeigt den Zustand."},
    {"Save the model in a format you pick: OBJ, STL, GLB, USD, FBX and more (the same as File > Import / Export).",
     "Speichert das Modell im gewählten Format: OBJ, STL, GLB, USD, FBX und mehr (wie Datei > Importieren / Exportieren)."},
    {"%s left the tray",
     "%s hat die Ablage verlassen"},
    {"As new Part", "Als neues Teil"},
    {"Faces across the bevel: 1 is a flat chamfer, more make it round.", "Flächen quer zur Abschrägung: 1 ist eine flache Fase, mehr machen sie rund."},
    {"How far the bevel cuts back from the panel's visible edge, as a fraction of the Part's size. 0 leaves it sharp; a low wall holds it to half its height.", "Wie weit die Abschrägung von der sichtbaren Kante des Paneels zurückreicht, als Bruchteil der Größe des Teils. 0 lässt sie scharf; eine niedrige Wand begrenzt sie auf die halbe Höhe."},
    {"How far the panel stands out of the surface, as a fraction of the Part's size. Negative sinks it in; 0 cuts the groove only.", "Wie weit das Paneel aus der Oberfläche herausragt, als Bruchteil der Größe des Teils. Negative Werte senken es ein; 0 schneidet nur die Rille."},
        {"Make a thick inset panel from a face group, the masked area or the strip along the mask's edge: cut along its border with a Gap, pushed out or in by Depth, the visible edge bevelled. One undo step; the face groups, paint and UVs stay.", "Erstellt ein dickes, eingelassenes Paneel aus einer Flächengruppe, dem maskierten Bereich oder dem Streifen entlang der Maskenkante: entlang des Rands mit einem Abstand geschnitten, um die Tiefe nach außen oder innen gedrückt, die sichtbare Kante abgeschrägt. Ein Rückgängig-Schritt; die Flächengruppen, Bemalung und UVs bleiben erhalten."},
    {"Make panel", "Paneel erstellen"},
    {"Make the panel as a closed solid of its own, a new Part, and leave the Part as it is.", "Erstellt das Paneel als eigenen geschlossenen Volumenkörper, ein neues Teil, und lässt das Teil unverändert."},
    {"Make the panel from the face group picked in Tool > Face groups.", "Erstellt das Paneel aus der unter Werkzeug > Flächengruppen gewählten Flächengruppe."},
    {"Make the panel from the masked area (Ctrl+drag to mask).", "Erstellt das Paneel aus dem maskierten Bereich (Ctrl+Ziehen zum Maskieren)."},
    {"Make the panel from the strip of faces the mask's edge runs through: a panel strip all round the masked area.", "Erstellt das Paneel aus dem Flächenstreifen, durch den die Maskenkante verläuft: ein Paneelstreifen rund um den maskierten Bereich."},
    {"Mask border", "Maskenrand"},
    {"Panel strips", "Paneelstreifen"},
    {"The face group the panel is made from: the one picked in Tool > Face groups (the group the last stroke made, or the one clicked).", "Die Flächengruppe, aus der das Paneel erstellt wird: die unter Werkzeug > Flächengruppen gewählte (die vom letzten Strich erstellte Gruppe oder die angeklickte)."},
    {"The groove cut between the panel and the surface round it, as a fraction of the Part's size (0.01 is 1%). 0 stands the panel on the region's own border.", "Die Rille, die zwischen dem Paneel und der umliegenden Oberfläche geschnitten wird, als Bruchteil der Größe des Teils (0.01 ist 1%). 0 setzt das Paneel auf den eigenen Rand des Bereichs."},
    {"Evens out the panel's outline: a mask or face group on a triangle mesh has a staircase edge, and this turns it into a smooth line before the walls stand on it. Needs a Gap; 0 follows the faces exactly.", "Gleicht den Umriss des Panels aus: Eine Maske oder Flächengruppe auf einem Dreiecksnetz hat eine treppenförmige Kante, und dies verwandelt sie in eine glatte Linie, bevor die Wände darauf entstehen. Benötigt einen Abstand; 0 folgt den Flächen exakt."},
    {"%s isn't answering right now; your membership is remembered on this device for a week.",
     "%s antwortet gerade nicht; deine Mitgliedschaft wird auf diesem Gerät eine Woche lang gemerkt."},
    {"%s's billing isn't available on this device right now.",
     "Die Abrechnung über %s ist auf diesem Gerät gerade nicht verfügbar."},
    {"A membership funds SculptForge's development: new tools, fixes and the apps on every device.",
     "Eine Mitgliedschaft finanziert die Entwicklung von SculptForge: neue Werkzeuge, Fehlerbehebungen und die Apps auf jedem Gerät."},
    {"Already a member on this store account (another device, a reinstall)? This asks the store again.",
     "Schon Mitglied über dieses Store-Konto (anderes Gerät, Neuinstallation)? Dies fragt den Store erneut ab."},
    {"Asking %s for the prices...",
     "Preise werden bei %s abgefragt..."},
    {"Become a member, restore a membership on this device or manage it in the store.",
     "Werde Mitglied, stelle eine Mitgliedschaft auf diesem Gerät wieder her oder verwalte sie im Store."},
    {"Billed by %s to your account. It renews until you cancel it in %s; cancelling keeps it on until the end of the period you paid for.",
     "Wird über %s deinem Konto belastet. Verlängert sich, bis du in %s kündigst; bei Kündigung bleibt sie bis zum Ende des bezahlten Zeitraums aktiv."},
    {"Cancelled: your membership stays on until the end of the period you paid for.",
     "Gekündigt: Deine Mitgliedschaft bleibt bis zum Ende des bezahlten Zeitraums aktiv."},
    {"Free for the first %d days, then the price above.",
     "Die ersten %d Tage kostenlos, danach zum oben genannten Preis."},
    {"From %s, sculpting in this app needs a membership. Opening, viewing, saving and exporting your files stays free.",
     "Ab %s erfordert das Modellieren in dieser App eine Mitgliedschaft. Das Öffnen, Anzeigen, Speichern und Exportieren deiner Dateien bleibt kostenlos."},
    {"Manage subscription",
     "Abo verwalten"},
    {"Members keep SculptForge growing (Help > Membership).",
     "Mitglieder lassen SculptForge weiter wachsen (Hilfe > Mitgliedschaft)."},
    {"Monthly membership",
     "Monatliche Mitgliedschaft"},
    {"Opens your subscriptions in the store: cancel, change the plan or the payment card.",
     "Öffnet deine Abos im Store: kündigen, Tarif oder Zahlungskarte ändern."},
    {"Restore purchases",
     "Käufe wiederherstellen"},
    {"Sculpting in this app needs a membership now. Opening, viewing, saving and exporting your files stays free.",
     "Das Modellieren in dieser App erfordert jetzt eine Mitgliedschaft. Das Öffnen, Anzeigen, Speichern und Exportieren deiner Dateien bleibt kostenlos."},
    {"Sculpting needs a membership now: Help > Membership. Your files still open, show and export.",
     "Modellieren erfordert jetzt eine Mitgliedschaft: Hilfe > Mitgliedschaft. Deine Dateien lassen sich weiterhin öffnen, anzeigen und exportieren."},
    {"Thank you for becoming a member!",
     "Vielen Dank, dass du Mitglied geworden bist!"},
    {"Thank you for being a member! You keep SculptForge growing.",
     "Vielen Dank für deine Mitgliedschaft! Du lässt SculptForge weiter wachsen."},
    {"Thank you for being a member: you keep SculptForge growing.",
     "Vielen Dank für deine Mitgliedschaft: Du lässt SculptForge weiter wachsen."},
    {"Yearly membership",
     "Jährliche Mitgliedschaft"},
    {"Your payment is waiting to be completed in %s.",
     "Deine Zahlung wartet in %s auf Abschluss."},
    {"%s lists your purchase, but this device couldn't verify it, so it doesn't count yet. Restart the device, then try Restore purchases again.",
     "%s führt deinen Kauf, aber dieses Gerät konnte ihn nicht prüfen, daher zählt er noch nicht. Starte das Gerät neu und versuche es dann noch einmal mit \"Käufe wiederherstellen\"."},
    {"Not finished yet: confirm it in the window of %s. Nothing is charged until you do.",
     "Noch nicht abgeschlossen: Bestätige im Fenster von %s. Vorher wird nichts berechnet."},
    {"The purchase wasn't finished in the window of %s: nothing was charged. Press the button again to finish it.",
     "Der Kauf wurde im Fenster von %s nicht abgeschlossen: Es wurde nichts berechnet. Tippe noch einmal auf die Schaltfläche, um ihn abzuschließen."},
    {"%s didn't complete the purchase. Try again, or press Restore purchases if you were charged.",
     "%s hat den Kauf nicht abgeschlossen. Versuche es noch einmal, oder tippe auf \"Käufe wiederherstellen\", falls dir etwas berechnet wurde."},
    {"%s finished, but doesn't list the purchase yet. Wait a minute, then press Restore purchases.",
     "%s ist fertig, führt den Kauf aber noch nicht. Warte eine Minute und tippe dann auf \"Käufe wiederherstellen\"."},
    {"You own SculptForge. Thank you!",
     "SculptForge gehört dir. Danke!"},
    {"SculptForge is unlocked on this device. Thank you!",
     "SculptForge ist auf diesem Gerät freigeschaltet. Danke!"},
    {"Thank you! SculptForge is unlocked.",
     "Danke! SculptForge ist freigeschaltet."},
    {"Checking your purchases with %s...",
     "Käufe werden bei %s geprüft..."},
    {"Free trial, days left: %d",
     "Kostenlose Testphase, verbleibende Tage: %d"},
    {"One payment, no subscription. The app is yours to keep.",
     "Eine Zahlung, kein Abo. Die App gehört dauerhaft dir."},
    {"Own it, %s",
     "Kaufen, %s"},
    {"Own the app or subscribe again to keep sculpting. Your files are still here: open, save and export them below.",
     "Kaufe die App oder abonniere erneut, um weiter zu modellieren. Deine Dateien sind noch da: Öffne, speichere und exportiere sie unten."},
    {"Own the app to keep sculpting. Your files are still here: open, save and export them below.",
     "Kaufe die App, um weiter zu modellieren. Deine Dateien sind noch da: Öffne, speichere und exportiere sie unten."},
    {"Sculpt on this device: try the whole app first, or own it with one payment.",
     "Modelliere auf diesem Gerät: Teste zuerst die ganze App oder kaufe sie mit einer Zahlung."},
    {"Sculpting is locked: see the screen in front for your choices. Your files still open, save and export.",
     "Das Modellieren ist gesperrt: Sieh auf dem Bildschirm davor nach deinen Optionen. Deine Dateien lassen sich weiterhin öffnen, speichern und exportieren."},
    {"The membership's first %d days are free. Then the plan you pick renews at the price on its button. Cancel any time in %s > Subscriptions before the free days end and you pay nothing.",
     "Die ersten %d Tage der Mitgliedschaft sind kostenlos. Danach verlängert sich der gewählte Tarif zum Preis auf dem Button. Kündige jederzeit unter %s > Abos vor Ablauf der kostenlosen Tage und du zahlst nichts."},
    {"The membership's first %d days are free. Then the plan you pick renews at the price on its button. Cancel any time in Settings > your name > Subscriptions, at least 24 hours before the free days end, and you pay nothing.",
     "Die ersten %d Tage der Mitgliedschaft sind kostenlos. Danach verlängert sich der gewählte Tarif zum Preis auf dem Button. Kündige jederzeit unter Einstellungen > dein Name > Abonnements, mindestens 24 Stunden vor Ablauf der kostenlosen Tage, und du zahlst nichts."},
    {"This device's date is earlier than it was. Set today's date to go on with your free trial.",
     "Das Datum dieses Geräts liegt früher als zuvor. Stelle das heutige Datum ein, um deine kostenlose Testphase fortzusetzen."},
    {"Try free for %d days",
     "%d Tage kostenlos testen"},
    {"Your free 7-day trial has started.",
     "Deine 7-tägige kostenlose Testphase hat begonnen."},
    {"Your free trial",
     "Deine kostenlose Testphase"},
    {"Your free trial has ended.",
     "Deine kostenlose Testphase ist abgelaufen."},
    {"%s can't be reached right now. Check the connection and that you are signed in there, then try again.",
     "%s ist gerade nicht erreichbar. Prüfe die Verbindung und ob du dort angemeldet bist, und versuche es dann erneut."},
    {"Bought the app on this store account (another device, a reinstall)? This asks the store again.",
     "Du hast die App mit diesem Store-Konto gekauft (anderes Gerät, Neuinstallation)? Das fragt den Store erneut ab."},
    {"Free trial, days left: %d. To keep SculptForge after it, own it with one payment: Help > Purchase and restore.",
     "Kostenlose Testphase, verbleibende Tage: %d. Um SculptForge danach zu behalten, kaufe die App mit einer Zahlung: Hilfe > Kauf und Wiederherstellung."},
    {"Own the app or restore your purchase on this device.",
     "Kaufe die App oder stelle deinen Kauf auf diesem Gerät wieder her."},
    {"Own the app, restore your purchase on this device or sign in with a member code.",
     "Kaufe die App, stelle deinen Kauf auf diesem Gerät wieder her oder melde dich mit einem Mitgliedscode an."},
    {"Purchase and restore",
     "Kauf und Wiederherstellung"},
    {"The whole app for %d days, nothing to pay. After that, sculpting stops until you own it (%s, one time). Your files still open, save and export.",
     "Die ganze App für %d Tage, nichts zu zahlen. Danach stoppt das Modellieren, bis du sie kaufst (%s, einmalig). Deine Dateien lassen sich weiterhin öffnen, speichern und exportieren."},
    {"Go online once to keep SculptForge unlocked on this device.",
     "Geh einmal online, damit SculptForge auf diesem Gerät freigeschaltet bleibt."},
    {"Go online once to unlock SculptForge on this device again.",
     "Geh einmal online, um SculptForge auf diesem Gerät wieder freizuschalten."},
    {"This member code was used on 6 new devices in the last 90 days, so a new one can't sign in now. Devices signed in already keep working. Need help? Reply to your welcome mail.",
     "Dieser Mitgliedscode wurde in den letzten 90 Tagen auf 6 neuen Geräten verwendet, daher kann sich gerade kein weiteres anmelden. Bereits angemeldete Geräte funktionieren weiter. Brauchst du Hilfe? Antworte auf deine Willkommens-E-Mail."},
    {"Your yearly membership includes this app, also after it ends, unless the payment is refunded or disputed. Go online at least once every 90 days.",
     "Deine Jahresmitgliedschaft enthält diese App, auch nach ihrem Ende, außer die Zahlung wird erstattet oder angefochten. Geh mindestens alle 90 Tage einmal online."},
    {"The membership service didn't accept this device with your code. Check again in a minute. If it stays like this, reply to your welcome mail for a new code, then sign in with it under Replace code.",
     "Der Mitgliedschaftsdienst hat dieses Gerät mit deinem Code nicht angenommen. Prüfe in einer Minute erneut. Bleibt es so, antworte auf deine Willkommensmail, um einen neuen Code zu bekommen, und melde dich dann unter »Code ersetzen« damit an."},
    {"The membership service didn't accept this device with your code. Sign in again in a minute. If it stays like this, reply to your welcome mail for a new code, then sign in with it here.",
     "Der Mitgliedschaftsdienst hat dieses Gerät mit deinem Code nicht angenommen. Melde dich in einer Minute erneut an. Bleibt es so, antworte auf deine Willkommensmail, um einen neuen Code zu bekommen, und melde dich dann hier damit an."},
    {"The membership service couldn't answer just now. Try again in a minute.",
     "Der Mitgliedschaftsdienst konnte gerade nicht antworten. Versuche es in einer Minute erneut."},
    {"Check again (%d s)",
     "Erneut prüfen (%d s)"},
    {"Ask the membership service now. It can be asked once a minute; after too many tries, once a quarter of an hour.",
     "Jetzt beim Mitgliedschaftsdienst nachfragen. Das geht einmal pro Minute, nach zu vielen Versuchen einmal pro Viertelstunde."},
    {"Check again (%d min)",
     "Erneut prüfen (%d Min.)"},
    {"Your membership doesn't include this app: only a yearly membership paid at its full price does. Try it free or own it with one payment.",
     "Deine Mitgliedschaft enthält diese App nicht: Nur eine zum vollen Preis bezahlte Jahresmitgliedschaft enthält sie. Teste sie kostenlos oder kaufe sie mit einer Zahlung."},
    {"The membership service hasn't said yet whether your membership includes this app. A yearly membership paid at its full price does: the app asks again by itself. With any other membership, try it free or own it with one payment.",
     "Der Mitgliedschaftsdienst hat noch nicht gesagt, ob deine Mitgliedschaft diese App enthält. Eine zum vollen Preis bezahlte Jahresmitgliedschaft enthält sie: Die App fragt von selbst erneut nach. Mit jeder anderen Mitgliedschaft kannst du sie kostenlos testen oder mit einer Zahlung kaufen."},
    {"A yearly membership paid at its full price includes this app: sign in with the member code from your welcome mail.",
     "Eine zum vollen Preis bezahlte Jahresmitgliedschaft enthält diese App: Melde dich mit dem Mitgliedscode aus deiner Willkommens-E-Mail an."},
    {"Your SculptForge",
     "Dein SculptForge"},
    {"Your purchase, and Restore purchases for another device, are in Help > Purchase and restore.",
     "Deinen Kauf und Käufe wiederherstellen für ein anderes Gerät findest du unter Hilfe > Kauf und Wiederherstellung."},
    {"asking for your purchases again",
     "deine Käufe werden erneut abgefragt"},
    {"Asking %s for your purchases...",
     "Deine Käufe werden bei %s abgefragt..."},
    {"No purchases found. If you bought with another account, sign in to it in %s, then try again.",
     "Keine Käufe gefunden. Wenn du mit einem anderen Konto gekauft hast, melde dich damit bei %s an und versuche es erneut."},
    {"Restore didn't work: couldn't reach %s. Check the connection and that you are signed in, then try again.",
     "Wiederherstellen hat nicht geklappt: %s war nicht erreichbar. Prüfe deine Verbindung und ob du angemeldet bist, und versuche es erneut."},
    {"the purchase window didn't open; try again in a moment",
     "das Kauffenster konnte nicht geöffnet werden; versuche es gleich noch einmal"},
    {"Monthly: %s a month",
     "Monatlich: %s pro Monat"},
    {"Yearly: %s a year",
     "Jährlich: %s pro Jahr"},
    {"%s can't be reached for the membership on this device right now. Check the connection, and that the %s app is installed, up to date and signed in, then try again.",
     "%s ist für die Mitgliedschaft auf diesem Gerät gerade nicht erreichbar. Prüfe deine Verbindung und ob die %s-App installiert, aktuell und angemeldet ist, und versuche es erneut."},
    {"Couldn't reach %s. Check the connection, then try again.",
     "%s war nicht erreichbar. Prüfe deine Verbindung und versuche es erneut."},
    {"%s isn't answering right now; your membership is remembered on this device for two weeks.",
     "%s antwortet derzeit nicht; deine Mitgliedschaft bleibt auf diesem Gerät zwei Wochen lang gespeichert."},
    {"Billed by %s to your account. It renews until you cancel it in %s (Subscriptions); cancelling keeps it on until the end of the period you paid for.",
     "Wird über %s deinem Konto in Rechnung gestellt. Die Mitgliedschaft verlängert sich, bis du sie in %s (Abos) kündigst; nach der Kündigung bleibt sie bis zum Ende des bezahlten Zeitraums aktiv."},
    {"Checking your membership with %s...",
     "Deine Mitgliedschaft wird bei %s geprüft..."},
    {"Save your changes (Save As) before opening another file.",
     "Speichere deine Änderungen (Speichern unter), bevor du eine andere Datei öffnest."},
    {"SculptForge on this device is for members.",
     "SculptForge auf diesem Gerät ist für Mitglieder."},
    {"SculptForge on this device needs a membership: see the membership screen. Your files still open, save and export.",
     "SculptForge auf diesem Gerät erfordert eine Mitgliedschaft: Sieh dir den Mitgliedschaftsbildschirm an. Deine Dateien lassen sich weiterhin öffnen, speichern und exportieren."},
    {"Start the free trial, then %s a month",
     "Kostenlose Testphase starten, danach %s pro Monat"},
    {"Start the free trial, then %s a year",
     "Kostenlose Testphase starten, danach %s pro Jahr"},
    {"Subscribe again to keep sculpting. Your files are still here: open, save and export them below.",
     "Abonniere erneut, um weiter zu modellieren. Deine Dateien sind noch da: Öffne, speichere und exportiere sie unten."},
    {"Try it free for %d days. After the trial the plan you pick renews at the price on its button. Cancel any time in %s > Subscriptions before the trial ends and you pay nothing.",
     "Teste es %d Tage lang kostenlos. Nach der Testphase verlängert sich der gewählte Tarif zum auf der Schaltfläche angezeigten Preis. Kündige jederzeit vor Ablauf der Testphase unter %s > Abos und du zahlst nichts."},
    {"Your files",
     "Deine Dateien"},
    {"Your membership has ended.",
     "Deine Mitgliedschaft ist abgelaufen."},
    {"Your payment is waiting to be completed in %s. SculptForge opens as soon as it goes through.",
     "Deine Zahlung muss noch in %s abgeschlossen werden. SculptForge öffnet sich, sobald sie durchgeht."},
    // Forge Notes (PanelForgeNotes.cpp)
    {" (resolved)",
     " (erledigt)"},
    {"%zu unreadable items were skipped",
     "%zu unlesbare Elemente wurden übersprungen"},
    {"(no comment)",
     "(kein Kommentar)"},
    {"(too big for most email)",
     "(zu groß für die meisten E-Mails)"},
    {"Add an earlier version (a model, a project, or an earlier Forge Notes folder's model_preview.glb): the client drags a line across the model to compare it with this one.",
     "Frühere Version hinzufügen (ein Modell, ein Projekt oder model_preview.glb aus einem früheren Forge Notes-Ordner): Der Kunde zieht eine Linie über das Modell, um es mit diesem zu vergleichen."},
    {"Also writes model_full.glb: your full-resolution mesh, which anyone with the folder can download. Off: the client only gets the preview.",
     "Schreibt auch model_full.glb: Ihr Mesh in voller Auflösung, das jeder mit dem Ordner herunterladen kann. Aus: Der Kunde erhält nur die Vorschau."},
    {"Artist or studio",
     "Künstler oder Studio"},
    {"Before",
     "Vorher"},
    {"Before / after",
     "Vorher / Nachher"},
    {"Change earlier version",
     "Frühere Version ändern"},
    {"Change logo",
     "Logo ändern"},
    {"Choose folder and export",
     "Ordner wählen und exportieren"},
    {"Close notes",
     "Notizen schließen"},
    {"Export Forge Notes",
     "Forge Notes exportieren"},
    {"Flies from note to note like a presentation: each saved view, then the pins outside them. Right and Left arrows step, Space pauses, Esc stops.",
     "Fliegt wie eine Präsentation von Notiz zu Notiz: erst jede gespeicherte Ansicht, dann die Pins außerhalb davon. Pfeiltasten rechts und links wechseln, Leertaste pausiert, Esc stoppt."},
    {"Fly from note to note like a presentation: each saved view, then the pins. Arrow keys step, Space pauses, Esc stops.",
     "Wie eine Präsentation von Notiz zu Notiz fliegen: erst jede gespeicherte Ansicht, dann die Pins. Pfeiltasten wechseln, Leertaste pausiert, Esc stoppt."},
    {"From",
     "Von"},
    {"Import Forge Notes",
     "Forge Notes importieren"},
    {"Include the full-resolution model",
     "Modell in voller Auflösung einschließen"},
    {"Its name",
     "Versionsname"},
    {"Last written:",
     "Zuletzt geschrieben:"},
    {"Logo",
     "Logo"},
    {"Markup",
     "Markierungen"},
    {"Notes",
     "Notizen"},
    {"One page your client opens in any browser, offline, with nothing to install. They draw on the model, add arrows, circles, notes and pins, save views, and send you back forge-notes.json.",
     "Eine Seite, die Ihr Kunde in jedem Browser offline und ohne Installation öffnen kann. Er zeichnet auf dem Modell, fügt Pfeile, Kreise, Notizen und Pins hinzu, speichert Ansichten und sendet Ihnen forge-notes.json zurück."},
    {"Open the page",
     "Seite öffnen"},
    {"Pins",
     "Pins"},
    {"Play Forge Notes",
     "Forge Notes abspielen"},
    {"Play notes",
     "Notizen abspielen"},
    {"Preview (thousand triangles)",
     "Vorschau (tausend Dreiecke)"},
    {"Resolved",
     "Erledigt"},
    {"Show a client's forge-notes.json on the model: their drawings, arrows, circles, notes and pins, their saved views and comment threads. It never changes the mesh.",
     "Zeigt die forge-notes.json eines Kunden auf dem Modell an: seine Zeichnungen, Pfeile, Kreise, Notizen und Pins, gespeicherte Ansichten und Kommentarverläufe. Das Mesh wird nie verändert."},
    {"Show all markup",
     "Alle Markierungen anzeigen"},
    {"Show on the model",
     "Auf dem Modell anzeigen"},
    {"Shown in the page's header next to the title.",
     "Wird in der Kopfzeile der Seite neben dem Titel angezeigt."},
    {"Six pictures around the model, rendered as the viewport shows it.",
     "Sechs Bilder rund um das Modell, gerendert wie im Ansichtsfenster."},
    {"The model in the page: every visible Part decimated to its share of this. More shows finer detail; less opens faster on a phone and makes a smaller file.",
     "Das Modell auf der Seite: Jedes sichtbare Teil wird auf seinen Anteil hieran dezimiert. Mehr zeigt feinere Details; weniger öffnet schneller auf dem Smartphone und ergibt eine kleinere Datei."},
    {"Turntable stills",
     "Drehteller-Standbilder"},
    {"What you want the client to look at. The page shows it under Notes.",
     "Worauf der Kunde achten soll. Die Seite zeigt es unter Notizen an."},
    {"Write one page your client opens in any browser, offline, with nothing to install: they draw on the model, add arrows, circles, notes, pins and views, and send you back forge-notes.json.",
     "Schreibt eine Seite, die Ihr Kunde in jedem Browser offline und ohne Installation öffnen kann: Er zeichnet auf dem Modell, fügt Pfeile, Kreise, Notizen, Pins und Ansichten hinzu und sendet Ihnen forge-notes.json zurück."},
    {"Writes what you marked Resolved back into the notes file.",
     "Schreibt alles, was Sie als Erledigt markiert haben, zurück in die Notizdatei."},
    {"Your logo in the page's header (made at most 256 pixels; only the picture goes in).",
     "Ihr Logo in der Kopfzeile der Seite (höchstens 256 Pixel; nur das Bild wird eingebettet)."},
    {"notes.html: about %.0f MB",
     "notes.html: ca. %.0f MB"},
    {"Clay",
     "Ton"},
    {"Lit",
     "Beleuchtet"},
    {"Gold",
     "Gold"},
    {"How the page shows the model at first; your client can switch. Vertex paint shows in every look.",
     "Wie die Seite das Modell zuerst anzeigt; Ihr Kunde kann wechseln. Vertex-Bemalung ist in jeder Darstellung sichtbar."},
    // Benches (PanelBenches.cpp)
    {"Delete this Bench",
     "Diese Werkbank löschen"},
    {"Hide on this Bench",
     "Auf dieser Werkbank ausblenden"},
    {"Hide the Bench tabs",
     "Werkbank-Tabs ausblenden"},
    {"New Bench from this one",
     "Neue Werkbank aus dieser"},
    {"New Bench with every tool",
     "Neue Werkbank mit allen Werkzeugen"},
    {"Open Bench file...",
     "Werkbank-Datei öffnen..."},
    {"Reset this Bench",
     "Diese Werkbank zurücksetzen"},
    {"Hide from this Bench",
     "Auf dieser Werkbank ausblenden"},
    {"Pin to this Bench",
     "An diese Werkbank anheften"},
    {"%d more",
     "%d weitere"},
    {"All tools",
     "Alle Werkzeuge"},
    {"Back to the pinned sections. Esc does the same.",
     "Zurück zu den angehefteten Bereichen. Esc tut dasselbe."},
    {"Close search",
     "Suche schließen"},
    {"Every Tool section, by name or by the name of a control in it. The star pins one to this Bench; right-click any section to pin, hide or move it.",
     "Alle Werkzeug-Bereiche, nach Name oder nach dem Namen eines Reglers darin. Der Stern heftet einen an diese Werkbank; Rechtsklick auf einen Bereich zum Anheften, Ausblenden oder Verschieben."},
    {"Every tool is on this Bench",
     "Alle Werkzeuge sind auf dieser Werkbank"},
    {"Hidden on this Bench - All tools at the bottom of the panel has it",
     "Auf dieser Werkbank ausgeblendet - Alle Werkzeuge am Ende des Panels zeigt ihn"},
    {"Mask or pick a Face group first",
     "Maske oder zuerst eine Flächengruppe wählen"},
    {"Needs 2 Parts",
     "Braucht 2 Teile"},
    {"No tools match",
     "Keine Werkzeuge gefunden"},
    {"Search tools",
     "Werkzeuge suchen"},
    {"Type a section's name or a control's name. Esc clears the search, Esc again closes it.",
     "Namen eines Bereichs oder Reglers eingeben. Esc löscht die Suche, noch einmal Esc schließt sie."},
    {"Save Bench as file...",
     "Werkbank als Datei speichern..."},
    {"Show all sections",
     "Alle Bereiche anzeigen"},
    {"This Bench...",
     "Diese Werkbank..."},
    {"A Bench of your own (a copy of this one), or open a Bench file someone shared.",
     "Eine eigene Werkbank (Kopie dieser) oder eine geteilte Werkbank-Datei öffnen."},
    {"A Bench of your own, starting as a copy of this one. Right-click its tab to rename it.",
     "Eine eigene Werkbank als Kopie dieser. Rechtsklick auf ihren Tab zum Umbenennen."},
    {"Add a Bench someone shared (a .sfbench file) as one of your own.",
     "Eine geteilte Werkbank (.sfbench-Datei) als eigene hinzufügen."},
    {"Bench",
     "Werkbank"},
    {"Bench reset:",
     "Werkbank zurückgesetzt:"},
    {"Bench tabs",
     "Werkbank-Tabs"},
    {"Bench:",
     "Werkbank:"},
    {"Bench: Paint",
     "Werkbank: Malen"},
    {"Bench: Pose",
     "Werkbank: Pose"},
    {"Bench: Render",
     "Werkbank: Rendern"},
    {"Bench: Sculpt",
     "Werkbank: Skulptieren"},
    {"Bench: Topology",
     "Werkbank: Topologie"},
    {"Benches",
     "Werkbänke"},
    {"Click it again (or right-click) to rename, duplicate, reset or share it. Every tool stays in the menus and F3.",
     "Erneut klicken (oder Rechtsklick) zum Umbenennen, Duplizieren, Zurücksetzen oder Teilen. Alle Werkzeuge bleiben in den Menüs und F3."},
    {"Colour the model: Paint mode, the colour, paint layers and textures.",
     "Das Modell färben: Malen-Modus, Farbe, Malebenen und Texturen."},
    {"Every Tool section is on this Bench now - right-click its tab > Reset this Bench for the short list",
     "Alle Werkzeug-Bereiche sind jetzt auf dieser Werkbank - Rechtsklick auf ihren Tab > Diese Werkbank zurücksetzen für die kurze Liste"},
    {"More sections",
     "Weitere Bereiche"},
    {"My Bench",
     "Meine Werkbank"},
    {"New Bench",
     "Neue Werkbank"},
    {"Pose and reshape: the gizmo, masks, Reshape and Morph.",
     "Posieren und umformen: Gizmo, Masken, Umformen und Morph."},
    {"Put this Bench's trays and shelves back as they came (your own Bench: as Sculpt's). Undo last reset brings it back.",
     "Stellt Ablagen und Leisten dieser Werkbank wieder her (eigene Werkbank: wie Skulptieren). Letztes Zurücksetzen rückgängig holt sie zurück."},
    {"Rebuild the surface: remesh, Quad Remesh, polygons and face groups.",
     "Oberfläche neu aufbauen: Remesh, Quad Remesh, Polygone und Flächengruppen."},
    {"Save this Bench to a .sfbench file to share it.",
     "Diese Werkbank als .sfbench-Datei zum Teilen speichern."},
    {"Section hidden on this Bench - More sections at the bottom of the palette shows them all again",
     "Bereich auf dieser Werkbank ausgeblendet - Weitere Bereiche unten in der Palette zeigt wieder alle"},
    {"Shape the model: brushes, Parts, layers, remesh and masking.",
     "Das Modell formen: Pinsel, Teile, Ebenen, Remesh und Maskieren."},
    {"Show it off: materials, lighting, the background, turntable and export.",
     "In Szene setzen: Materialien, Beleuchtung, Hintergrund, Drehteller und Export."},
    {"Show the Bench tabs under the menu bar: one click switches the trays and shelves to a stage of your work (Sculpt, Paint, Pose, Topology, Render or your own). Every tool stays in the menus and F3.",
     "Zeigt die Werkbank-Tabs unter der Menüleiste: ein Klick schaltet Ablagen und Leisten auf einen Arbeitsschritt (Skulptieren, Malen, Pose, Topologie, Rendern oder eigene). Alle Werkzeuge bleiben in den Menüs und F3."},
    {"Switch layouts for each stage of your work. Every tool stays in the menus and search.",
     "Layouts für jeden Arbeitsschritt wechseln. Alle Werkzeuge bleiben in den Menüs und der Suche."},
    {"The Bench you work on: tap to switch to another stage of your work (Sculpt, Paint, Pose, Topology, Render or your own). Every tool stays in the menus and search.",
     "Die aktive Werkbank: antippen, um zu einem anderen Arbeitsschritt zu wechseln (Skulptieren, Malen, Pose, Topologie, Rendern oder eigene). Alle Werkzeuge bleiben in den Menüs und der Suche."},
    {"This Bench shows the Tool sections for its stage. Click to show every section here; the Mesh menu and F3 always have them all.",
     "Diese Werkbank zeigt die Werkzeug-Bereiche ihres Schritts. Klicken, um hier alle anzuzeigen; das Netz-Menü und F3 enthalten immer alle."},
    {"Topology",
     "Topologie"},
    {"Undo last reset brings back the one you had",
     "Letztes Zurücksetzen rückgängig stellt die vorherige wieder her"},
    {"Your own Bench: its trays and shelves as you left them.",
     "Eigene Werkbank: Ablagen und Leisten wie zuletzt gelassen."},
    // --- Surface distance (Move / Elastic Grab falloff along the surface) ---
    {"Surface distance",
     "Oberflächenabstand"},
    {"Move and Elastic Grab measure the falloff along the surface from the point you grab, not through space: a lip under the cursor does not carry the other lip that lies inside the brush circle, and the cheek under the nose follows while the lip below stays. The reach is fixed when you press, so a long drag keeps to the patch it took hold of. Off (the default): the falloff is measured in space. Saved with the preferences, the project and brush files.",
     "Verschieben und Elastisch greifen messen den Abfall entlang der Oberfläche vom gegriffenen Punkt aus, nicht durch den Raum: Eine Lippe unter dem Cursor zieht die andere Lippe, die im Pinselkreis liegt, nicht mit, und die Wange unter der Nase folgt, während die Lippe darunter bleibt. Die Reichweite steht beim Drücken fest, ein langer Zug bleibt also bei dem Bereich, den er gegriffen hat. Aus (Standard): Der Abfall wird im Raum gemessen. Wird mit den Einstellungen, dem Projekt und den Pinseldateien gespeichert."},
    {"Already a member? Sign in with the member code from your welcome mail.",
     "Schon Mitglied? Melde dich mit dem Mitgliedscode aus deiner Willkommens-E-Mail an."},
    {"Checking your code...",
     "Dein Code wird geprüft..."},
    {"Checking your membership...",
     "Deine Mitgliedschaft wird geprüft..."},
    {"Connect once to keep your membership active.",
     "Verbinde dich einmal, damit deine Mitgliedschaft aktiv bleibt."},
    {"Keep the current code",
     "Aktuellen Code behalten"},
    {"Renew it to keep sculpting, then connect once. Your files are still here: open, save and export them below.",
     "Verlängere sie, um weiter zu modellieren, und verbinde dich dann einmal. Deine Dateien sind noch da: Öffne, speichere und exportiere sie unten."},
    {"Replace code",
     "Code ersetzen"},
    {"SculptForge on this device is for members. Sign in with the member code from your welcome mail.",
     "SculptForge auf diesem Gerät ist für Mitglieder. Melde dich mit dem Mitgliedscode aus deiner Willkommens-E-Mail an."},
    {"Sign in with another member code (a new one from the welcome mail or support).",
     "Melde dich mit einem anderen Mitgliedscode an (einem neuen aus der Willkommens-E-Mail oder vom Support)."},
    {"Sign in",
     "Anmelden"},
    {"Signed in with your member code. Thank you for being a member!",
     "Mit deinem Mitgliedscode angemeldet. Danke, dass du Mitglied bist!"},
    {"Signed in with your member code.",
     "Mit deinem Mitgliedscode angemeldet."},
    {"That code has no membership, so your current one stays.",
     "Zu diesem Code gehört keine Mitgliedschaft, deshalb bleibt deine aktuelle bestehen."},
    {"Signed in. Thank you for being a member!",
     "Angemeldet. Danke, dass du Mitglied bist!"},
    {"That isn't a member code: it has 26 letters and digits, as in your welcome mail.",
     "Das ist kein Mitgliedscode: Er besteht aus 26 Buchstaben und Ziffern, wie in deiner Willkommens-E-Mail."},
    {"That member code isn't active. Check it against your welcome mail; a code that was replaced stops working.",
     "Dieser Mitgliedscode ist nicht aktiv. Vergleiche ihn mit deiner Willkommens-E-Mail; ein ersetzter Code funktioniert nicht mehr."},
    {"The code couldn't be stored on this device. Try again.",
     "Der Code konnte nicht auf diesem Gerät gespeichert werden. Versuche es erneut."},
    {"The membership service couldn't be reached. Check the connection and try again.",
     "Der Mitgliedschaftsdienst konnte nicht erreicht werden. Prüfe die Verbindung und versuche es erneut."},
    {"This device's date and time look wrong. Set them right, then try again.",
     "Datum und Uhrzeit dieses Geräts scheinen nicht zu stimmen. Stelle sie richtig ein und versuche es erneut."},
    {"Too many tries for now. Wait a few minutes, then try again.",
     "Derzeit zu viele Versuche. Warte ein paar Minuten und versuche es dann erneut."},
    {"No member code in what you copied. Copy it from your welcome mail, then tap Paste.",
     "Im Kopierten steckt kein Mitgliedscode. Kopiere ihn aus deiner Willkommens-E-Mail und tippe dann auf Einfügen."},
    {"Your member code is in your welcome mail.",
     "Dein Mitgliedscode steht in deiner Willkommens-E-Mail."},
    {"Your membership doesn't renew: it ends on %s.",
     "Deine Mitgliedschaft verlängert sich nicht: Sie endet am %s."},
    {"Membership screen",
     "Mitgliedschaftsbildschirm"},
    {"Help > Membership",
     "Hilfe > Mitgliedschaft"},
    {"Your membership is in use on 2 devices. Sign out one of them to use it here:",
     "Deine Mitgliedschaft wird auf 2 Geräten verwendet. Melde eines davon ab, um sie hier zu verwenden:"},
    {"%s, last used %s",
     "%s, zuletzt verwendet: %s"},
    {"A device",
     "Ein Gerät"},
    {"Signing that device out...",
     "Dieses Gerät wird abgemeldet..."},
    {"Lost it? Reply to your welcome mail and we'll send a new one. Not a member yet? See sculptforge.app.",
     "Verloren? Antworten Sie auf Ihre Willkommens-E-Mail und wir senden Ihnen einen neuen. Noch kein Mitglied? Siehe sculptforge.app."},
    {"Ctrl+click points and click the first one (or press Enter) to close the polygon and mask everything inside it; Ctrl+Alt unmasks. Backspace takes back the last point, Esc drops it. The far side is included.",
     "Mit Ctrl+Klick Punkte setzen und auf den ersten klicken (oder Enter drücken), um das Polygon zu schließen und alles darin zu maskieren; Ctrl+Alt hebt die Maskierung auf. Backspace nimmt den letzten Punkt zurück, Esc verwirft es. Die Rückseite ist eingeschlossen."},
    // --- File > ArtCraft (PanelArtCraft.cpp) ---
    {"Add as Part",
     "Als Teil hinzufügen"},
    {"ArtCraft usually saves them in %s",
     "ArtCraft speichert sie meist in %s"},
    {"Centre on the origin and drop to the floor",
     "Auf den Ursprung zentrieren und auf den Boden setzen"},
    {"Change folder...",
     "Ordner ändern..."},
    {"Choose folder...",
     "Ordner wählen..."},
    {"Choose the folder ArtCraft saves its models in. SculptForge lists only that folder (and the folders directly in it), and only when you open the list; it never reads ArtCraft's settings or accounts.",
     "Wähle den Ordner, in dem ArtCraft seine Modelle speichert. SculptForge listet nur diesen Ordner (und die Ordner direkt darin) und nur, wenn du die Liste öffnest; die Einstellungen und Konten von ArtCraft werden nie gelesen."},
    {"Choose the folder ArtCraft saves your models in. Nothing is read until you choose it.",
     "Wähle den Ordner, in dem ArtCraft deine Modelle speichert. Nichts wird gelesen, bis du ihn gewählt hast."},
    {"Choose the folder Send to ArtCraft writes its GLB files to.",
     "Wähle den Ordner, in den An ArtCraft senden seine GLB-Dateien schreibt."},
    {"Clean up",
     "Bereinigen"},
    {"Export the visible Parts as a GLB (UVs, textures and vertex paint kept) into the send folder you chose, then show it there: drop it into ArtCraft's 3D import.",
     "Exportiert die sichtbaren Teile als GLB (UVs, Texturen und Vertexfarbe bleiben erhalten) in den gewählten Sendeordner und zeigt sie dort an: Ziehe die Datei in den 3D-Import von ArtCraft."},
    {"Files only: nothing is run and no connection is made.",
     "Nur Dateien: Es wird nichts ausgeführt und keine Verbindung aufgebaut."},
    {"Fix mesh problems",
     "Netzprobleme beheben"},
    {"Forget the ArtCraft folders",
     "ArtCraft-Ordner vergessen"},
    {"Generated models: check the terms of the model or service you used; SculptForge adds none.",
     "Generierte Modelle: Prüfe die Bedingungen des verwendeten Modells oder Dienstes; SculptForge fügt keine hinzu."},
    {"List the models ArtCraft saved (.glb, .gltf, .obj) in the folder you chose, newest first, and open one. Nothing is opened by itself; a Clean up step follows (even surface, centred, on the floor).",
     "Listet die von ArtCraft gespeicherten Modelle (.glb, .gltf, .obj) im gewählten Ordner auf, die neuesten zuerst, und öffnet eines. Nichts wird von selbst geöffnet; danach folgt ein Bereinigungsschritt (gleichmäßige Oberfläche, zentriert, auf dem Boden)."},
    {"Models folder...",
     "Modellordner..."},
    {"No .glb, .gltf or .obj models here yet.",
     "Hier gibt es noch keine .glb-, .gltf- oder .obj-Modelle."},
    {"Not shown: %zu links or oversized files",
     "Nicht angezeigt: %zu Verknüpfungen oder zu große Dateien"},
    {"Open from ArtCraft",
     "Aus ArtCraft öffnen"},
    {"Open from ArtCraft...",
     "Aus ArtCraft öffnen..."},
    {"Problems found: %s",
     "Gefundene Probleme: %s"},
    {"Remesh to an even surface",
     "Zu gleichmäßiger Oberfläche remeshen"},
    {"Scale to the size of a new sphere",
     "Auf die Größe einer neuen Kugel skalieren"},
    {"Send folder...",
     "Sendeordner..."},
    {"Send to ArtCraft...",
     "An ArtCraft senden..."},
    // --- Displacement Map (Tool > Reshape) ---
    {"Apply Displacement Map",
     "Displacement-Map anwenden"},
    {"Apply Displacement Map...",
     "Displacement-Map anwenden..."},
    {"Choose...",
     "Wählen..."},
    {"Displacement Map",
     "Displacement-Map"},
    {"Map file",
     "Map-Datei"},
    {"Midlevel",
     "Mittelwert"},
    {"Subdivide first",
     "Zuerst unterteilen"},
    {"How far white moves the surface, in scene units (negative: inside out).",
     "Wie weit Weiß die Oberfläche verschiebt, in Szeneneinheiten (negativ: nach innen)."},
    {"The map value that does not move the surface: 0.5, or 0 for a 0 to 1 map that only rises.",
     "Der Map-Wert, der die Oberfläche nicht bewegt: 0,5, oder 0 für eine 0-bis-1-Map, die nur ansteigt."},
    {"The Part needs UVs: UV Editor > Unwrap first.",
     "Das Teil braucht UVs: zuerst UV-Editor > Abwickeln."},
    {"Opens the Displacement Map window: moves the Part along its normals by a height map (PNG, EXR or TIFF, up to 16K or 32K a side) read through the Part's UVs. A UDIM set takes one map per tile.",
     "Öffnet das Fenster Displacement-Map: verschiebt das Teil entlang seiner Normalen mit einer Höhen-Map, die über die UVs des Teils gelesen wird (PNG, EXR oder TIFF, bis 16K oder 32K Kantenlänge). Ein UDIM-Set nimmt eine Map pro Kachel."},
    {"Privacy Policy",
     "Datenschutzerklärung"},
    {"Terms of Use",
     "Nutzungsbedingungen"},
    {"The App Store can't be reached for the membership right now. Check the connection and that you are signed in to the App Store, then try again.",
     "Der App Store ist für die Mitgliedschaft derzeit nicht erreichbar. Prüfen Sie Ihre Verbindung und stellen Sie sicher, dass Sie im App Store angemeldet sind, und versuchen Sie es erneut."},
    {"Try it free for %d days. After the trial the plan you pick renews at the price on its button. Cancel any time in Settings > your name > Subscriptions, at least 24 hours before the trial ends, and you pay nothing.",
     "Testen Sie es %d Tage lang kostenlos. Nach dem Testzeitraum verlängert sich der gewählte Tarif zu dem auf der Schaltfläche angegebenen Preis. Kündigen Sie jederzeit unter Einstellungen > Ihr Name > Abonnements, mindestens 24 Stunden vor Ablauf des Testzeitraums, und Sie zahlen nichts."},
    {"SculptForge Membership is an auto-renewing subscription, monthly or yearly at the price on its button. Payment is charged to your Apple Account when you confirm the purchase, or when a free trial ends. It renews automatically unless you cancel at least 24 hours before the end of the current period, and your account is charged for the next period within 24 hours before it ends. Cancelling keeps it on until the end of the period you paid for. Manage or cancel it in Settings > your name > Subscriptions, or with the button below.",
     "SculptForge Membership ist ein Abonnement mit automatischer Verlängerung, monatlich oder jährlich zu dem auf der Schaltfläche angegebenen Preis. Die Zahlung wird Ihrem Apple Account belastet, sobald Sie den Kauf bestätigen oder wenn ein kostenloser Testzeitraum endet. Das Abonnement verlängert sich automatisch, sofern Sie nicht mindestens 24 Stunden vor Ablauf des aktuellen Zeitraums kündigen, und Ihr Account wird innerhalb von 24 Stunden vor Ablauf für den nächsten Zeitraum belastet. Bei einer Kündigung bleibt das Abonnement bis zum Ende des bereits bezahlten Zeitraums aktiv. Sie können es unter Einstellungen > Ihr Name > Abonnements oder über die Schaltfläche unten verwalten oder kündigen."},
    {"Welcome back",
     "Willkommen zurück"},
    {"SculptForge stopped unexpectedly last time. It was not something you did, and your work was saved as you went.",
     "SculptForge wurde beim letzten Mal unerwartet beendet. Das lag nicht an dir, und deine Arbeit wurde laufend gespeichert."},
    {"just now",
     "gerade eben"},
    {"%d min ago",
     "vor %d Min."},
    {"%d h %d min ago",
     "vor %d Std. %d Min."},
    {"%d days ago",
     "vor %d Tagen"},
    {"Saved at",
     "Gespeichert um"},
    {"Untitled sculpt",
     "Unbenannte Skulptur"},
    {"Your last autosave",
     "Deine letzte automatische Speicherung"},
    {"Restore my work",
     "Wiederherstellen"},
    {"Start fresh",
     "Neu beginnen"},
    {"Start fresh keeps the autosave until you next save or quit, so nothing is lost.",
     "Neu beginnen behält die automatische Speicherung, bis du das nächste Mal speicherst oder beendest, es geht also nichts verloren."},
    {"Later keeps your autosave as it is, and asks again next time.",
     "Später lässt die automatische Speicherung, wie sie ist, und fragt beim nächsten Mal wieder."},
    {"Enter restores. Esc starts fresh.",
     "Enter stellt wieder her. Esc beginnt neu."},
    {"Show log folder",
     "Protokollordner"},
    {"Copy log",
     "Protokoll kopieren"},
    {"Copied",
     "Kopiert"},
    {"Report it",
     "Melden"},
    {"Opens the issue tracker on GitHub in your browser.",
     "Öffnet die Problemübersicht auf GitHub in deinem Browser."},
    {"Ask on Discord",
     "Frag auf Discord"},
    {"What stopped it:",
     "Wodurch es beendet wurde:"},
    {"Last thing it did:",
     "Letzte Aktion:"},
    {"Version:",
     "Version:"},
    {"Graphics:",
     "Grafik:"},
    {"Memory:",
     "Arbeitsspeicher:"},
    {"Something ended it from outside (Force Quit, the system running out of memory, or a power cut).",
     "Etwas von außen hat es beendet (sofortiges Beenden, zu wenig Arbeitsspeicher im System oder ein Stromausfall)."},
    {"The last log shows nothing out of the ordinary. The work was saved by the autosave.",
     "Das letzte Protokoll zeigt nichts Ungewöhnliches. Die Arbeit wurde durch die automatische Speicherung gesichert."},
    {"Nothing is sent anywhere. The log stays on this computer unless you copy or attach it yourself.",
     "Es wird nichts irgendwohin gesendet. Das Protokoll bleibt auf diesem Computer, solange du es nicht selbst kopierst oder anhängst."},
    {"Last line of its log:",
     "Letzte Zeile des Protokolls:"},
    // --- Still Render (Material palette) ---
    {"%d of %d samples", "%d von %d Samples"},
    {"(restarted: the scene changed)", "(neu gestartet: Szene geändert)"},
    {"Aperture", "Blende"},
    {"Aperture %.2f", "Blende %.2f"},
    {"Blur what is nearer or farther than the focus, like a camera lens. The model's centre is sharp.", "Macht alles unscharf, was näher oder weiter entfernt ist als der Fokus, wie ein Kameraobjektiv. Die Mitte des Modells bleibt scharf."},
    {"Build a still from many frames of the view: clean edges, soft shadows from the environment's light and, if you turn it on, depth of field. The window shows the image growing; Stop keeps what is there. Size and shape come from Save Render's choices above. Nothing runs until you press this.", "Erstellt ein Standbild aus vielen Frames der Ansicht: saubere Kanten, weiche Schatten durch das Umgebungslicht und, falls aktiviert, Tiefenschärfe. Das Fenster zeigt den Fortschritt des Bildes; Stopp behält den aktuellen Stand. Größe und Format stammen aus den obigen Einstellungen von Render sichern. Nichts startet, bevor du hier drückst."},
    {"Depth of field", "Tiefenschärfe"},
    {"Focus", "Fokus"},
    {"Focus %.2f", "Fokus %.2f"},
    {"How dark the cast shadows get: 0 none, 1 as the light says.", "Wie dunkel die Schlagschatten sind: 0 keine, 1 wie vom Licht vorgegeben."},
    {"How many directions of the environment's light cast shadows in each frame. More directions give smoother soft shadows sooner, at a cost per frame.", "Wie viele Richtungen des Umgebungslichts pro Frame Schatten werfen. Mehr Richtungen ergeben schneller weichere Schatten, kosten aber mehr Zeit pro Frame."},
    {"How many frames are added up. More is cleaner (smoother shadows, cleaner edges) and takes longer: 16 is a quick look, 64 a good still, 256 for the final. Stop keeps what is there.", "Wie viele Frames zusammengerechnet werden. Mehr ergibt ein saubereres Bild (weichere Schatten, glattere Kanten) und dauert länger: 16 für eine schnelle Vorschau, 64 für ein gutes Standbild, 256 für das Endergebnis. Stopp behält den aktuellen Stand."},
    {"Lights per frame", "Lichter/Frame"},
    {"Lights per frame %d", "Lichter/Frame %d"},
    {"Render Still", "Bild rendern"},
    {"Render a ring of stills turning once round the model, at a lower sample count each, into a folder you choose (PNG files, turntable_000.png and on).", "Rendert eine 360°-Reihe von Standbildern rund um das Modell mit geringerer Sample-Zahl pro Bild in einen gewählten Ordner (PNG-Dateien ab turntable_000.png)."},
    {"Samples", "Samples"},
    {"Samples %d", "Samples %d"},
    {"Save EXR", "EXR sichern"},
    {"Save PNG", "PNG sichern"},
    {"Save the still as a PNG in your library (Library > Image lists it).", "Speichert das Standbild als PNG in deiner Bibliothek (zu finden unter Library > Image)."},
    {"Save the still as an EXR (linear light, half floats) in your library, for compositing.", "Speichert das Standbild als EXR (lineares Licht, Half-Float) in deiner Bibliothek für das Compositing."},
    {"Show Still", "Bild zeigen"},
    {"Size and shape: Save Render's", "Größe und Format: wie Render sichern"},
    {"Still Render", "Still Render"},
    {"Stop the still; the image so far stays.", "Stoppt das Standbild; das bisherige Bild bleibt erhalten."},
    {"The first frame is on its way...", "Der erste Frame ist unterwegs..."},
    {"The lens size: larger blurs more.", "Die Objektivgröße: Größer sorgt für mehr Unschärfe."},
    {"Where the sharp plane sits, from the near side of the model (-1) to the far side (1).", "Wo die Schärfeebene liegt, von der nahen Seite des Modells (-1) bis zur fernen Seite (1)."},
    // --- Still Render (Material palette) ---
    {"Match view brightness", "Helligkeit an Ansicht angleichen"},
    {"Shadows take light away, so a still is darker than the view. On: it is lifted so the picture averages what the view shows. Off: exactly as the shadows leave it.", "Schatten nehmen Licht weg, daher ist ein Standbild dunkler als die Ansicht. Ein: Die Helligkeit wird angehoben, sodass das Bild im Durchschnitt dem entspricht, was die Ansicht zeigt. Aus: genau so, wie die Schatten es belassen."},
    {"Your first %d days are free",
     "Deine ersten %d Tage sind kostenlos"},
    {"Try everything free for %d days. After that, continue with a SculptForge membership. Members also get a vote on what we build next. You can manage or cancel it any time in your %s account settings.",
     "Probiere %d Tage lang alles kostenlos aus. Danach geht es mit einer SculptForge-Mitgliedschaft weiter. Mitglieder können außerdem mit abstimmen, was wir als Nächstes entwickeln. Du kannst sie jederzeit in deinen %s-Kontoeinstellungen verwalten oder kündigen."},
    {"SculptForge membership",
     "SculptForge-Mitgliedschaft"},
    {"Continue with a SculptForge membership through %s. Members also get a vote on what we build next. You can manage or cancel it any time in your account settings there.",
     "Mach mit einer SculptForge-Mitgliedschaft über %s weiter. Mitglieder können außerdem mit abstimmen, was wir als Nächstes entwickeln. Du kannst sie dort jederzeit in deinen Kontoeinstellungen verwalten oder kündigen."},
    // --- Tube / curve polish ---
    {"%s is repeated along %s as %s. This Part is the %s: edit the curve or the source, the result follows.", "%s wird entlang %s als %s wiederholt. Dieses Teil (%s): Kurve oder Quelle bearbeiten, das Ergebnis folgt."},
    {"A curve's points stay on the surface of the other visible Parts while you move them (the gizmo and a dragged dot). Off: they go where you put them.", "Punkte einer Kurve bleiben beim Verschieben auf der Oberfläche der anderen sichtbaren Teile (Gizmo und gezogener Punkt). Aus: Punkte gehen dorthin, wo sie abgelegt werden."},
    {"Add the point on each side of the selected ones.", "Jeweils den Punkt auf beiden Seiten der ausgewählten Punkte hinzufügen."},
    {"Click to place points one by one: each click adds a point to the curve being built, on the model where Snap to surfaces finds it. Drag to turn the view between points (Lock view off). Enter, Next line, Esc or Draw Tube off ends the line; the next click starts a new one.", "Klicken, um Punkte einzeln zu setzen: Jeder Klick fügt der entstehenden Kurve einen Punkt hinzu, dort auf dem Modell, wo An Oberflächen einrasten es findet. Ziehen dreht die Ansicht zwischen Punkten (Ansicht sperren aus). Enter, Nächste Linie, Esc oder Röhre zeichnen aus beendet die Linie; der nächste Klick beginnt eine neue."},
    {"Edit the curve", "Kurve bearbeiten"},
    {"Edit the source", "Quelle bearbeiten"},
    {"Edit the source Part", "Quell-Teil bearbeiten"},
    {"Keep on surface", "Auf Oberfläche halten"},
    {"Lock view", "Ansicht sperren"},
    {"Points: a drag places the point where you let go and the view stays still. Off (the default): a click places a point and a drag turns the view, so you can go round the model while you place points.", "Punkte: Ziehen setzt den Punkt beim Loslassen und die Ansicht bleibt still. Aus (Standard): Klicken setzt einen Punkt und Ziehen dreht die Ansicht, um beim Setzen von Punkten um das Modell herumzugehen."},
    {"Scales the radius of the selected points by one factor (every point when none is selected), so the differences between them stay. Shift+click or Ctrl+Shift+drag a loop selects several.", "Skaliert den Radius der ausgewählten Punkte um einen Faktor (alle Punkte, wenn keiner ausgewählt ist), sodass die Unterschiede erhalten bleiben. Shift+Klick oder mit Ctrl+Shift eine Schleife ziehen, um mehrere auszuwählen."},
    {"Select all", "Alle auswählen"},
    {"Select every point of this curve or tube (orange). Ctrl+Shift+drag a loop around dots selects those.", "Alle Punkte dieser Kurve oder Röhre auswählen (orange). Mit Ctrl+Shift eine Schleife um Punkte ziehen, um diese auszuwählen."},
    {"Select the Part being repeated so you can sculpt it. The copies along the curve follow the source while you edit it; come back to the curve from the source's Tube panel.", "Das wiederholte Teil zum Modellieren auswählen. Die Kopien entlang der Kurve folgen der Quelle beim Bearbeiten; über das Röhre-Panel der Quelle zurück zur Kurve wechseln."},
    {"Select the result", "Ergebnis auswählen"},
    {"Take the outer points off the selection (a run of points gets two shorter).", "Die äußeren Punkte aus der Auswahl entfernen (eine Punktreihe wird um zwei kürzer)."},
    {"Thickness of all x%.2f", "Dicke für alle x%.2f"},
    {"Thickness of selected x%.2f", "Dicke der Auswahl x%.2f"},
    {"result", "Ergebnis"},
    {"source", "Quelle"},
    // --- Generate 3D setup: key on paste, one confirm, Options (feat/ai-setup-flow) ---
    {"Hunyuan3D licence: not for use in the EU, UK or South Korea.", "Hunyuan3D-Lizenz: nicht für die EU, das Vereinigte Königreich oder Südkorea."},
    {" %d candidates: %d generations.", " %d Kandidaten: %d Generierungen."},
    {"%s elapsed.", "%s vergangen."},
    {"%s elapsed. %s a generation on your %s key.", "%s vergangen. %s pro Generierung über deinen %s-Schlüssel."},
    {"A sketch, concept, photo or render: one object on a plain background works best.", "Skizze, Konzept, Foto oder Render: Ein einzelnes Objekt vor schlichtem Hintergrund funktioniert am besten."},
    {"Allow also lets Generate 3D and later AI steps send to %s (Preferences > AI can revoke it).", "Erlauben lässt auch 3D generieren und spätere AI-Schritte an %s senden (Voreinstellungen > AI kann es widerrufen)."},
    {"Allow and create", "Erlauben und erstellen"},
    {"Allow and generate", "Erlauben und generieren"},
    {"Allow and send", "Erlauben und senden"},
    {"Any fal.ai image-to-3D model id, for a model the list doesn't have.", "Beliebige Modell-ID für Bild zu 3D bei fal.ai, für ein Modell, das nicht in der Liste steht."},
    {"Asked once for %s. Preferences > AI can revoke it.", "Einmal gefragt für %s. Voreinstellungen > AI kann es widerrufen."},
    {"Asks once before the first send.", "Fragt einmal vor dem ersten Senden."},
    {"Basic API access covers Extreme Low and Low (a Creator plan or higher).", "Einfacher API-Zugang umfasst Extreme Low und Low (Creator-Tarif oder höher)."},
    {"Describe one object: \"a cartoon fox sitting\"", "Beschreibe ein Objekt: \"ein sitzender Comic-Fuchs\""},
    {"Describe the model first", "Beschreibe zuerst das Modell"},
    {"Drop an image here", "Bild hier ablegen"},
    {"Drop or choose an image first", "Zuerst ein Bild ablegen oder auswählen"},
    {"Kept exactly as generated (Ctrl+Z removes it).", "Genau so behalten, wie generiert (Strg+Z entfernt es)."},
    {"Key saved (...%s)", "Schlüssel gespeichert (...%s)"},
    {"No key yet.", "Noch kein Schlüssel."},
    {"Optional: raises the free daily allowance.", "Optional: erhöht das kostenlose Tageskontingent."},
    {"Options", "Optionen"},
    {"or click to choose a file", "oder klicken, um eine Datei auszuwählen"},
    {"Or drop another image onto the window", "Oder ein anderes Bild aufs Fenster ziehen"},
    {"Paste your %s key above to generate.", "Füge oben deinen %s-Schlüssel ein, um zu generieren."},
    {"Paste your key", "Schlüssel einfügen"},
    {"Press Enter to save the key", "Eingabe drücken, um den Schlüssel zu speichern"},
    {"Remove key", "Schlüssel entfernen"},
    {"Runs on this computer: nothing is sent.", "Läuft auf diesem Computer: Es wird nichts gesendet."},
    {"Sends to %s: %s a generation (list price) on your %s key.", "Sendet an %s: %s pro Generierung (Listenpreis) über deinen %s-Schlüssel."},
    {"Sends to %s. %s", "Sendet an %s. %s"},
    {"Sends to %s. %s.", "Sendet an %s. %s."},
    {"Service", "Dienst"},
    {"The model you pick becomes:", "Das gewählte Modell wird zu:"},
    {"Using %s from the environment", "Verwendet %s aus der Umgebung"},
    {"You: %s a generation (list price), billed to your %s key", "Du: %s pro Generierung (Listenpreis), abgerechnet über deinen %s-Schlüssel"},
    {"A turn around the model with Eevee, in the look you picked: the frames are saved in a folder in the Renders folder and play here as a loop.",
     "Eine Drehung um das Modell mit Eevee in der gewählten Lichtstimmung: Die Bilder werden in einem Ordner im Ordner Renders gespeichert und hier als Schleife abgespielt."},
    {"Asking Blender which version it is...",
     "Blender-Version wird abgefragt..."},
    {"Back to Renderers",
     "Zurück zu Renderern"},
    {"Blender (for Eevee)",
     "Blender (für Eevee)"},
    {"Blender changed",
     "Blender geändert"},
    {"Choose Blender...",
     "Blender wählen..."},
    {"Choose your Blender (3.6 or newer). It runs as its own program, headless, only to render; nothing runs until you choose it.",
     "Wähle dein Blender (3.6 oder neuer). Es läuft als eigenes Programm ohne Fenster nur zum Rendern; nichts startet, bis du es auswählst."},
    {"Eevee (Blender)",
     "Eevee (Blender)"},
    {"Eevee renders through your own Blender (3.6 or newer), started without a window only to render. Choose it once:",
     "Eevee rendert über dein eigenes Blender (3.6 oder neuer), das ohne Fenster nur zum Rendern gestartet wird. Einmal auswählen:"},
    {"Go back to the renderers your render helper finds.",
     "Zurück zu den Renderern, die dein Render-Helfer findet."},
    {"Hero Still",
     "Hauptbild"},
    {"How many frames one turn around the model has (2 to 120).",
     "Wie viele Bilder eine Drehung um das Modell hat (2 bis 120)."},
    {"One still of this view with Eevee, in the look you picked (it saves a PNG in the Renders folder).",
     "Ein Einzelbild dieser Ansicht mit Eevee in der gewählten Lichtstimmung (speichert ein PNG im Ordner Renders)."},
    {"Or, with Blender 3.6 or newer on this computer: a hero still or a turntable with Eevee.",
     "Oder mit Blender 3.6 oder neuer auf diesem Computer: ein Hauptbild oder eine Drehansicht mit Eevee."},
    {"Render with Eevee through your own Blender 3.6 or newer: a hero still or a turntable.",
     "Mit Eevee über dein eigenes Blender 3.6 oder neuer rendern: ein Hauptbild oder eine Drehansicht."},
    {"SculptForge runs this program as a separate process, without a window, only to render with Eevee. It starts with Blender's factory settings: none of your add-ons or scripts. Only use one you trust.",
     "SculptForge startet dieses Programm als eigenen Prozess ohne Fenster, nur zum Rendern mit Eevee. Es startet mit den Werkseinstellungen von Blender: ohne deine Add-ons oder Skripte. Verwende nur eine Version, der du vertraust."},
    {"Studio: soft key, fill and rim lights on a light grey room. Rim: a dark room with two strong back lights. Outdoor: sun and sky.",
     "Studio: weiches Führungs-, Füll- und Kantenlicht in einem hellgrauen Raum. Kantenlicht: ein dunkler Raum mit zwei starken Gegenlichtern. Außen: Sonne und Himmel."},
    {"The Hydra renderers your render helper finds (its own plugin paths), or Eevee through your own Blender (3.6 or newer: a hero still or a turntable). Default is the helper's own (the fast preview renderer that comes with OpenUSD).",
     "Die Hydra-Renderer, die dein Render-Helfer findet (über seine eigenen Plugin-Pfade), oder Eevee über dein eigenes Blender (3.6 oder neuer: ein Hauptbild oder eine Drehansicht). Standard ist der eigene Renderer des Helfers (der schnelle Vorschau-Renderer aus OpenUSD)."},
    {"Turntable frames",
     "Drehansicht-Bilder"},
    {"Turntable, frame %d / %d",
     "Drehansicht, Bild %d / %d"},
    {"Use Eevee (Blender)",
     "Eevee (Blender) nutzen"},
    {"Use This Blender",
     "Dieses Blender nutzen"},
    {"Use the Blender found on your computer (you confirm it before it runs).",
     "Das auf diesem Computer gefundene Blender verwenden (du bestätigst vor dem Start)."},
    {"Use this Blender?",
     "Dieses Blender nutzen?"},
    // --- 2027 preview ---
    {"The 2027 interface, on by default; untick this to go back to Classic.",
     "Die 2027-Oberfläche, standardmäßig an; abwählen, um zu Klassisch zurückzukehren."},
    {"Brush radius in screen pixels (0.5 to 800). [ and ] change it by 10 percent. Drag, or Ctrl+click to type.",
     "Pinselradius in Bildschirmpixeln (0,5 bis 800). [ und ] ändern ihn um 10 Prozent. Ziehen, oder Strg+Klick zum Eintippen."},
    {"Draw Tools and the bar as solid panels, not tinted glass over the model (the clearest text on bright clay).",
     "Zeichnet Werkzeuge und Leiste als feste Flächen statt als getöntes Glas über dem Modell (der klarste Text auf hellem Ton)."},
    {"Falloff curve: drag the dot to make the tip harder or softer (double-click resets)",
     "Abfall-Kurve: Den Punkt ziehen, um die Spitze härter oder weicher zu machen (Doppelklick setzt zurueck)"},
    {"Hide the bar (a Bar pill brings it back)",
     "Leiste ausblenden (ein Leiste-Schalter bringt sie zurueck)"},
    {"Hide Tools (a Tools pill brings it back)",
     "Werkzeuge ausblenden (ein Werkzeuge-Schalter bringt sie zurueck)"},
    {"Library: brushes, materials, alphas and packs",
     "Bibliothek: Pinsel, Materialien, Alphas und Pakete"},
    {"Light (Daylight Atelier)",
     "Hell (Daylight Atelier)"},
    {"Mask: paint a mask to protect parts of the surface",
     "Maske: eine Maske malen, um Teile der Oberfläche zu schützen"},
    {"Show or hide each panel. Each also folds to a labeled pill over the 3D view, and Clean view hides both.",
     "Zeigt oder blendet jedes Panel aus. Jedes klappt auch zu einem beschrifteten Schalter über der 3D-Ansicht zusammen, und die Saubere Ansicht blendet beide aus."},
    {"Show the bar",
     "Leiste einblenden"},
    {"Keep open", "Offen lassen"},
    {"Bar is full, remove one first", "Leiste ist voll, erst eines entfernen"},
    {"Remove from bar", "Aus der Leiste entfernen"},
    {"Move left", "Nach links"},
    {"Move right", "Nach rechts"},
    {"Reset bar", "Leiste zurücksetzen"},
    {"Add to the bar", "Zur Leiste hinzufügen"},
    {"More space",
     "Mehr Platz"},
    {"Every panel glides away and one pill stays (Shift+Tab; the pill's Show panels brings them back)",
     "Alle Panels gleiten weg, ein Schalter bleibt (Umschalt+Tab; »Panels einblenden« im Schalter holt sie zurück)"},
    {"Bring Tools, rails and the rest back (Shift+Tab does the same)",
     "Bringt die Werkzeuge, die Randleisten und den Rest zurück (Umschalt+Tab macht dasselbe)"},
    {"click for this family's brushes",
     "Klick für die Pinsel dieser Familie"},
    {"One home for each control: the bar holds the brushes, Size, Intensity and, under More, the settings, so the mode row, the left rail and the brush row fold away. Each can be brought back from View > Panels.",
     "Ein Platz für jedes Bedienelement: Die Leiste enthält die Pinsel, Größe, Intensität und unter Mehr die Einstellungen, deshalb klappen Modus-Zeile, linke Randleiste und Pinselreihe weg. Jedes lässt sich über Ansicht > Panels zurückholen."},
    {"The brushes of the family, the brush look, Size, Intensity and Falloff. Folded, a Bar pill brings it back.",
     "Die Pinsel der Familie, der Pinsel-Look, Größe, Intensität und Abfall. Zugeklappt holt ein Leiste-Schalter sie zurück."},
    {"The families of brushes, Mask and the Library. Folded, a Tools pill brings it back.",
     "Die Pinselfamilien, Maske und die Bibliothek. Zugeklappt holt ein Werkzeuge-Schalter es zurück."},
    {"The history strip: every stroke as a tick. Folded, a History tab brings it back.",
     "Der Verlaufsstreifen: jeder Strich als Marke. Zugeklappt holt ein Verlauf-Reiter ihn zurück."},
    {"The small head that turns with the view.",
     "Der kleine Kopf, der sich mit der Ansicht dreht."},
    {"The view's axes or orientation widget in the corner.",
     "Das Achsen- oder Orientierungs-Widget der Ansicht in der Ecke."},
    {"Show panels",
     "Panels einblenden"},
    {"Calm layout",
     "Ruhiges Layout"},
    {"Axes gizmo",
     "Achsen-Anzeige"},
    {"Show Tools",
     "Werkzeuge einblenden"},
    {"Solid panels",
     "Feste Panels"},
    {"Bar",
     "Leiste"},
    {"2027 in plaster and bronze instead of graphite and ember.",
     "2027 in Gips und Bronze statt Graphit und Glut."},
    {"The brush falloff: below 0 a broad, hard tip, above 0 a soft point. The curve beside it shows how the strength drops from the centre to the edge.",
     "Der Pinselabfall: unter 0 eine breite, harte Spitze, über 0 eine weiche. Die Kurve daneben zeigt, wie die Stärke von der Mitte zum Rand abnimmt."},
    {"Tools and the bar",
     "Werkzeuge und Leiste"},
    // --- Silhouette view, saved views, lens ---
    {"3/4 view", "3/4-Ansicht"},
    {"A light outline on a dark ground instead.", "Stattdessen ein heller Umriss auf dunklem Grund."},
    {"A small window with the model as a flat dark outline on a light ground, from the view you work in (it follows as you orbit) or from a saved view. A quick check that the form reads at a glance. Costs nothing while it is closed.", "Ein kleines Fenster mit dem Modell als flachem dunklem Umriss auf hellem Grund, aus der Arbeitsansicht (folgt beim Drehen) oder einer gespeicherten Ansicht. Ein schneller Test, ob die Form auf einen Blick wirkt. Kostet geschlossen nichts."},
    {"From the view", "Aus der Ansicht"},
    {"From the view: the outline follows the view as you orbit. Or pick a saved view to keep checking the model against one fixed angle while you work from another.", "Aus der Ansicht: Der Umriss folgt der Ansicht beim Drehen. Oder wähle eine gespeicherte Ansicht, um das Modell aus einem festen Winkel zu prüfen, während du aus einem anderen arbeitest."},
    {"Go to this saved view (Numpad 0 goes to the last one used; the key before its name goes to it). Right-click to rename it, set it to the current view, or delete it.", "Zu dieser gespeicherten Ansicht wechseln (Numpad 0 geht zur zuletzt genutzten; die Taste vor ihrem Namen geht direkt dorthin). Rechtsklick, um sie umzubenennen, auf die aktuelle Ansicht zu setzen oder zu löschen."},
    {"Lens", "Objektiv"},
    {"Look at the model from a quarter turn off the front, a little above, in perspective. Front, Side and Top are the numpad views.", "Modell perspektivisch um eine Vierteldrehung seitlich von vorne und leicht von oben betrachten. Vorne, Seite und Oben sind die Ziffernblock-Ansichten."},
    {"Mirror the outline left to right: a quick way to see the form with fresh eyes.", "Den Umriss horizontal spiegeln: eine schnelle Möglichkeit, die Form mit frischem Blick zu sehen."},
    {"Rename or update", "Umbenennen oder aktualisieren"},
    {"Rename this view, or set it to the current view.", "Diese Ansicht umbenennen oder auf die aktuelle Ansicht setzen."},
    {"Set to the current view", "Auf aktuelle Ansicht setzen"},
    {"Silhouette from", "Silhouette aus"},
    {"Silhouette view", "Silhouettenansicht"},
    {"The viewport's lens in millimetres, as on a full-frame camera (35 mm film, 24 mm tall frame): short (15-35 mm) exaggerates perspective, long (85-300 mm) flattens it, which helps judge proportions. The field of view in degrees is beside it. Orthographic views don't use it. Saved with the project; Ctrl+click to type.", "Das Objektiv des Viewports in Millimetern, wie bei einer Vollformatkamera (35 mm Film, 24 mm Bildhöhe): kurz (15-35 mm) verstärkt die Perspektive, lang (85-300 mm) flacht sie ab, was beim Beurteilen von Proportionen hilft. Das Sichtfeld in Grad steht daneben. Orthografische Ansichten nutzen es nicht. Wird mit dem Projekt gespeichert; Ctrl+click zum Eingeben."},
    // --- File > Export > Turntable video (PanelTurntable.cpp) ---
    {"%d frames, %d x %d, %.1f degrees apart: a full turn that loops with no repeated picture.", "%d Bilder, %d x %d, %.1f Grad Abstand: eine volle Umdrehung als Schleife ohne doppeltes Bild."},
    {"%d px, long side", "%d px, lange Seite"},
    {"A GIF looks choppier than an MP4: choose MP4 wherever the site accepts it.", "Ein GIF wirkt ruckeliger als ein MP4: Wähle MP4, wo immer die Website es akzeptiert."},
    {"A file with this name is replaced.", "Eine Datei mit diesem Namen wird ersetzt."},
    {"Dark", "Dunkel"},
    {"Ease in/out", "Weicher Start/Stopp"},
    {"Even", "Gleichmäßig"},
    {"Frame %d of %d, %d:%02d so far", "Bild %d von %d, bisher %d:%02d"},
    {"Frame rate", "Bildrate"},
    {"MP4 video", "MP4-Video"},
    {"Making the turntable", "Drehteller wird erstellt"},
    {"Save PNG frames for an editor instead", "Stattdessen PNG-Bilder für ein Schnittprogramm speichern"},
    {"Tall 9:16", "Hochformat 9:16"},
    {"The model turned once round, from the view's angle and tilt, into one file. Parts you hid stay hidden.", "Das Modell wird einmal vollständig aus dem Winkel und der Neigung der Ansicht in eine Datei gedreht. Ausgeblendete Teile bleiben ausgeblendet."},
    {"Transparent", "Transparent"},
    {"Transparent works for a GIF or PNG frames only: an MP4 has no transparency.", "Transparent funktioniert nur für GIF oder PNG-Bilder: MP4 unterstützt keine Transparenz."},
    {"Turn the model once round into an MP4 video or a looping GIF (or PNG frames for an editor).", "Drehe das Modell einmal vollständig zu einem MP4-Video oder einer GIF-Schleife (oder zu PNG-Bildern für ein Schnittprogramm)."},
    {"Turntable video", "Drehteller-Video"},
    {"Wide 16:9", "Querformat 16:9"},
    {"frames a second", "Bilder pro Sekunde"},
    // Export timelapse: the "needs ffmpeg" dialog (PanelTimeline.cpp)
    {"1. Install it: open a terminal, paste this command and press Enter:", "1. Installieren: Terminal öffnen, diesen Befehl einfügen und Enter drücken:"},
    {"1. Install it: open PowerShell (Start menu, type PowerShell), paste this command and press Enter. It works on Windows 10 and 11:", "1. Installieren: PowerShell öffnen (Startmenü, PowerShell eingeben), diesen Befehl einfügen und Enter drücken. Funktioniert unter Windows 10 und 11:"},
    {"1. Install it: open Terminal (Applications > Utilities), paste this command and press Enter:", "1. Installieren: Terminal öffnen (Programme > Dienstprogramme), diesen Befehl einfügen und Enter drücken:"},
    {"2. Or, if you already have an ffmpeg program file (a static build you extracted), pick it. Nothing else to set up.", "2. Oder wählen Sie eine bereits vorhandene ffmpeg-Programmdatei (einen entpackten statischen Build) aus. Weiter ist nichts einzurichten."},
    {"2. Or, if you already have an ffmpeg program file, pick it. Nothing else to set up.", "2. Oder wählen Sie eine bereits vorhandene ffmpeg-Programmdatei aus. Weiter ist nichts einzurichten."},
    {"2. Or, if you already have ffmpeg (a zip you downloaded and extracted), pick ffmpeg.exe: it is in the zip's bin folder. Nothing else to set up.", "2. Oder, falls Sie ffmpeg bereits haben (eine heruntergeladene und entpackte zip-Datei), wählen Sie ffmpeg.exe aus: sie befindet sich im Ordner bin der zip-Datei. Weiter ist nichts einzurichten."},
    {"Back to sculpting; Export timelapse brings this back.", "Zurück zum Sculpting; Zeitraffer exportieren öffnet dies wieder."},
    {"Choose the ffmpeg program you already have; SculptForge remembers it.", "Wählen Sie das bereits vorhandene ffmpeg-Programm aus; SculptForge merkt es sich."},
    {"Copied. Paste it, press Enter, wait until it finishes, then press Check again.", "Kopiert. Einfügen, Enter drücken, warten bis es fertig ist, dann auf Erneut prüfen klicken."},
    {"Copy the install command, to paste in a terminal.", "Kopiert den Installationsbefehl zum Einfügen in ein Terminal."},
    {"ffmpeg is still not found. If the install just finished, wait a moment and press Check again; or pick the program (step 2).", "ffmpeg wurde noch nicht gefunden. Wenn die Installation gerade abgeschlossen wurde, warten Sie einen Moment und klicken Sie auf Erneut prüfen; oder wählen Sie das Programm aus (Schritt 2)."},
    {"Found ffmpeg: ", "ffmpeg gefunden: "},
    {"If PowerShell says winget is not recognized, install \"App Installer\" from the Microsoft Store, or use step 2.", "Wenn PowerShell meldet, dass winget nicht erkannt wird, installieren Sie \"App Installer\" aus dem Microsoft Store oder nutzen Sie Schritt 2."},
    {"Look for ffmpeg again and, when it is there, export the timelapse.", "Sucht erneut nach ffmpeg und exportiert den Zeitraffer, sobald es gefunden wird."},
    {"Pick ffmpeg", "ffmpeg auswählen"},
    {"Pick ffmpeg...", "ffmpeg auswählen..."},
    {"SculptForge makes the video with ffmpeg, a free video program. It isn't on this computer yet. Two ways to get it:", "SculptForge erstellt das Video mit ffmpeg, einem kostenlosen Videoprogramm. Es ist noch nicht auf diesem Computer installiert. Zwei Möglichkeiten, es zu erhalten:"},
    {"Then press Check again: the export starts. No restart needed.", "Klicken Sie dann auf Erneut prüfen: Der Export startet. Kein Neustart erforderlich."},
    {"The timelapse needs ffmpeg", "Der Zeitraffer benötigt ffmpeg"},
    {"This needs Homebrew (brew.sh). No Homebrew? Use step 2.", "Dies erfordert Homebrew (brew.sh). Kein Homebrew? Nutzen Sie Schritt 2."},
    {"History", "Verlauf"},
    {"Open the history strip: every step you made, to go back to any of them.", "Öffnet die Verlaufsleiste: jeder Schritt, den du gemacht hast, mit Rückkehr zu jedem davon."},
    {"%s on screen = %s on the model, at the point under the cursor (the model's own units; it changes as you zoom).", "%s auf dem Bildschirm = %s am Modell, an der Stelle unter dem Cursor (die eigenen Einheiten des Modells; ändert sich beim Zoomen)."},
    {"Save options", "Speicheroptionen"},
    {"Save, Save As and a quick snapshot of the model.", "Speichern, Speichern unter und ein schneller Schnappschuss des Modells."},
    {"Saves the project. The orange dot means unsaved changes, the check means everything is saved. Long-press, or use the arrow beside it, for Save As.", "Speichert das Projekt. Der orange Punkt bedeutet ungespeicherte Änderungen, das Häkchen, dass alles gespeichert ist. Lange drücken oder den Pfeil daneben benutzen für Speichern unter."},
    // --- Parametric Head (PanelParamHead.cpp) ---
    {"-1 is the average masculine face's shape and 1 the average feminine one's, as the head model learned them from real scans; 0 is in between, and out to -2 or 2 it goes as far again. Double-click to put it back to 0.", "-1 ist die Form eines durchschnittlichen männlichen Gesichts und 1 die eines weiblichen, wie das Kopfmodell sie aus echten Scans gelernt hat; 0 liegt dazwischen, und bis -2 oder 2 geht es noch einmal so weit. Doppelklick setzt auf 0 zurück."},
    {"A mix of the four groups the head model was trained with (Google's GNM): African, Asian, European, Middle Eastern. Each slider is a weight and only the proportions count; mixing them gives in-between faces, and the shape sliders refine from there. The model learned these from scans, so the differences are subtle, as between real people. Double-click a slider for the even mix.", "Eine Mischung der vier Gruppen, mit denen das Kopfmodell trainiert wurde (Googles GNM): afrikanisch, asiatisch, europäisch, nahöstlich. Jeder Regler ist ein Gewicht, und nur die Verhältnisse zählen; Mischen ergibt Gesichter dazwischen, und die Formregler verfeinern von dort aus. Das Modell hat sie aus Scans gelernt, daher sind die Unterschiede fein, wie zwischen echten Menschen. Doppelklick auf einen Regler für die gleichmäßige Mischung."},
    {"A new random face (the expression stays): a varied, natural face, never extreme. Click again for another; Reset Face goes back to the average.", "Ein neues zufälliges Gesicht (der Ausdruck bleibt): vielfältig und natürlich, nie extrem. Noch einmal klicken für ein anderes; Gesicht zurücksetzen geht zum Durchschnitt zurück."},
    {"Ancestry", "Herkunft"},
    {"Ancestry back to an even mix, Strength to 1, Masculine - Feminine and every face-shape slider back to 0: the average head.", "Herkunft zurück auf eine gleichmäßige Mischung, Stärke auf 1, Männlich - Weiblich und alle Gesichtsform-Regler auf 0: der Durchschnittskopf."},
    {"Character: how far the face is from the average head, as a multiple of everything above and the face shapes (1 is as set, 0 the average head, up to 3 a caricature). Random Face sets 1.5 so random people look clearly different. Double-click to put it back to 1.", "Charakter: wie weit das Gesicht vom Durchschnittskopf abweicht, als Vielfaches von allem darüber und den Gesichtsformen (1 wie eingestellt, 0 der Durchschnittskopf, bis 3 eine Karikatur). Zufälliges Gesicht setzt 1,5, damit zufällige Menschen deutlich verschieden aussehen. Doppelklick setzt auf 1 zurück."},
    {"Face shape", "Gesichtsform"},
    {"Masculine - Feminine", "Männlich - Weiblich"},
    {"Mouth and eye sliders", "Mund- und Augenregler"},
    {"African", "Afrikanisch"},
    {"Asian", "Asiatisch"},
    {"European", "Europäisch"},
    {"Middle Eastern", "Nahost"},
    {"Smile", "Lächeln"},
    {"Wide Smile", "Breites Lächeln"},
    {"Frown", "Mundwinkel runter"},
    {"Surprise", "Überraschung"},
    {"Disgust", "Ekel"},
    {"Snarl", "Zähnefletschen"},
    {"Squint", "Augen zukneifen"},
    {"Scrunch", "Zusammenkneifen"},
    {"Wide Mouth", "Strecken"},
    {"Pucker", "Kussmund"},
    {"Oh", "Oh"},
    {"Puff Cheeks", "Backen aufblasen"},
    {"Cheeks In", "Wangen einziehen"},
    {"Lips In", "Lippen einziehen"},
    {"Wink Left", "Zwinkern links"},
    {"Wink Right", "Zwinkern rechts"},
    {"A realistic human head you shape with sliders, then sculpt.", "Ein realistischer menschlicher Kopf, den du mit Schiebereglern formst und dann modellierst."},
    {"Back to the sliders: a new Parametric Head with the shape you last sculpted from (the sculpting is discarded; save it first to keep it).", "Zurück zu den Schiebereglern: ein neuer Parametrischer Kopf mit der Form, von der du zuletzt aus modelliert hast (das Modellierte wird verworfen; vorher speichern, um es zu behalten)."},
    {"Both eyes alike", "Beide Augen gleich"},
    {"Done shaping: divide the head twice (about 250,000 polygons, step down with the subdivision levels) so it is ready for brushes. The sliders stop here; Shape Again brings them back.", "Fertig geformt: unterteilt den Kopf zweimal (etwa 250.000 Polygone; mit den Unterteilungsstufen zurückschalten), bereit für Pinsel. Die Schieberegler enden hier; Erneut formen bringt sie zurück."},
    {"Each slider is one way real heads differ, from the scans the model was learned from: the first ones change the most (overall size and proportions), later ones finer features. 0 is the average; double-click a slider to put it back to 0.", "Jeder Schieberegler ist eine Art, in der sich echte Köpfe unterscheiden, gelernt aus Scans: die ersten ändern am meisten (Größe und Proportionen), spätere feinere Merkmale. 0 ist der Durchschnitt; Doppelklick setzt einen Regler auf 0 zurück."},
    {"Every mouth and eye slider back to 0: a neutral face.", "Alle Mund- und Augenregler auf 0: ein neutrales Gesicht."},
    {"Expression", "Ausdruck"},
    {"Left eye", "Linkes Auge"},
    {"More face shapes", "Weitere Gesichtsformen"},
    {"Mouth", "Mund"},
    {"Mouth, lips, jaw and cheeks, from the biggest movement to the smallest.", "Mund, Lippen, Kiefer und Wangen, von der größten Bewegung zur kleinsten."},
    {"New Parametric Head", "Neuer parametrischer Kopf"},
    {"One set of sliders moves both eyes and lids as mirror images. Off: a set for each eye (a wink, an asymmetric squint).", "Ein Satz Regler bewegt beide Augen und Lider spiegelbildlich. Aus: ein Satz pro Auge (ein Zwinkern, ein ungleiches Zusammenkneifen)."},
    {"Parametric Head", "Parametrischer Kopf"},
    {"Random Face", "Zufälliges Gesicht"},
    {"Reset Expression", "Ausdruck zurücksetzen"},
    {"Reset Face", "Gesicht zurücksetzen"},
    {"Right eye", "Rechtes Auge"},
    {"Sculpt It", "Modellieren"},
    {"Shape Again", "Erneut formen"},
    {"Start from a realistic human head (skin, eyes, teeth and tongue as Parts, all quads with UVs) and shape it with sliders in Tool > Parametric Head: face shape, mouth and jaw, eyes. Sculpt It makes it ready for brushes.", "Starte mit einem realistischen menschlichen Kopf (Haut, Augen, Zähne und Zunge als Teile, nur Vierecke mit UVs) und forme ihn mit Schiebereglern in Werkzeug > Parametrischer Kopf: Gesichtsform, Mund und Kiefer, Augen. Modellieren macht ihn bereit für Pinsel."},
    // --- Turntable video without ffmpeg (PanelTimeline.cpp drawFfmpegNeeded) ---
    {"The turntable needs ffmpeg", "Das Drehteller-Video braucht ffmpeg"},
    {"Make an MP4 instead", "Stattdessen ein MP4 erstellen"},
    {"Save PNG frames instead", "Stattdessen PNG-Einzelbilder speichern"},
    {"Look for ffmpeg again and, when it is there, make the turntable.", "Noch einmal nach ffmpeg suchen und das Drehteller-Video erstellen, sobald es da ist."},
    {"This computer makes MP4 videos with nothing to install: the same turn as an MP4.", "Dieser Computer erstellt MP4-Videos, ohne dass du etwas installieren musst: dieselbe Drehung als MP4."},
    {"Write the frames to a folder now, with the command that makes the video from them.", "Die Einzelbilder jetzt in einen Ordner schreiben, zusammen mit dem Befehl, der daraus das Video macht."},
    {"Back to sculpting; File > Export > Turntable video brings this back.", "Zurück zum Modellieren; über Datei > Exportieren > Drehteller-Video kommst du hierher zurück."},
    {"A bigger light makes softer shadows (the sun: how wide it looks, in degrees).", "Ein größeres Licht erzeugt weichere Schatten (Sonne: wie breit sie erscheint, in Grad)."},
    {"A multiplier over every light's power below (1 = as set).", "Ein Multiplikator für die Leistung aller Lichter unten (1 = wie eingestellt)."},
    {"Add another light (up to 8).", "Ein weiteres Licht hinzufügen (bis zu 8)."},
    {"Add light", "Licht hinzufügen"},
    {"All lights", "Alle Lichter"},
    {"All lights x%.2f", "Alle Lichter x%.2f"},
    {"Area: a soft panel facing the model. Sun: parallel light from far away. Point: a small bulb. Changing the kind sets a usual power and size.", "Fläche: ein weiches Lichtfeld zum Modell hin. Sonne: paralleles Licht aus großer Ferne. Punkt: eine kleine Glühbirne. Ein Wechsel der Art setzt eine übliche Leistung und Größe."},
    {"Delete this light from the list.", "Dieses Licht aus der Liste entfernen."},
    {"Eevee's exposure in stops (EV): up brightens the whole render, down darkens it. 0 is the look's own.", "Eevees Belichtung in Blendenstufen (EV): höher hellt das ganze Rendering auf, niedriger dunkelt es ab. 0 ist der eigene Wert des Looks."},
    {"Environment rotation", "Umgebungsdrehung"},
    {"Environment rotation %+.0f°", "Umgebungsdrehung %+.0f°"},
    {"Environment tint", "Umgebungstönung"},
    {"Exposure", "Belichtung"},
    {"How Eevee turns light into the picture's colours. Standard keeps your colours as painted; Filmic and AgX roll the highlights off and look softer.", "Wie Eevee Licht in Bildfarben umwandelt. Standard behält die gemalten Farben bei; Filmic und AgX schwächen helle Lichter sanft ab und wirken weicher."},
    {"How far the light is, in model sizes. Moving it never changes how bright it is.", "Wie weit das Licht entfernt ist, in Modellgrößen. Das Verschieben ändert nie seine Helligkeit."},
    {"How high the light is: 0 level with the model, 90 straight above.", "Wie hoch das Licht steht: 0 auf Höhe des Modells, 90 direkt darüber."},
    {"How much light the world gives. Less makes deeper shadows; more fills them in.", "Wie viel Licht die Welt abgibt. Weniger sorgt für tiefere Schatten; mehr hellt sie auf."},
    {"How strong the light is (watts for a model of size 1; the sun: its strength).", "Wie stark das Licht ist (Watt für ein Modell der Größe 1; Sonne: ihre Stärke)."},
    {"Light angle", "Lichtwinkel"},
    {"Light colour", "Lichtfarbe"},
    {"Light distance", "Lichtabstand"},
    {"Light height", "Lichthöhe"},
    {"Light kind", "Lichtart"},
    {"Light on", "Licht an"},
    {"Light power", "Lichtleistung"},
    {"Light size", "Lichtgröße"},
    {"Lighting options", "Beleuchtungsoptionen"},
    {"Power %.0f", "Leistung %.0f"},
    {"Put every lighting value back to the look chosen above (Studio, Rim or Outdoor).", "Setzt alle Beleuchtungswerte auf den oben gewählten Look zurück (Studio, Rim oder Outdoor)."},
    {"Remove light", "Licht entfernen"},
    {"Reset to look", "Auf Look zurücksetzen"},
    {"Softness %.1f°", "Weichheit %.1f°"},
    {"Starting points that fill the lighting options below. Studio: soft key, fill and rim lights on a grey room. Rim: a dark room with two strong back lights. Outdoor: sun and sky. Studio clay: soft softbox light with a blue rim, for a plasticine clay look.", "Ausgangspunkte, die die Beleuchtungsoptionen unten ausfüllen. Studio: weiches Führungs-, Aufhell- und Kantenlicht in einem grauen Raum. Rim: ein dunkler Raum mit zwei starken Gegenlichtern. Outdoor: Sonne und Himmel. Studio clay: weiches Softbox-Licht mit blauem Kantenlicht für einen Knetmasse-Look."},
    {"Switch this light on or off.", "Schaltet dieses Licht ein oder aus."},
    {"These are Eevee's own lighting settings. Use viewport lighting (below) copies the viewport's lighting into them.", "Dies sind Eevees eigene Beleuchtungseinstellungen. Mit \"Beleuchtung der Ansicht übernehmen\" (unten) wird die Beleuchtung der Ansicht hierhin kopiert."},
    {"The viewport environment whose light this world gives (Material > Viewport Shading lists them).", "Die Umgebung der Ansicht, deren Licht diese Welt liefert (aufgelistet unter Material > Ansichtsschattierung)."},
    {"Turn all lights", "Alle Lichter drehen"},
    {"Turn all lights %+.0f°", "Alle Lichter drehen %+.0f°"},
    {"Turns every light around the model together, keeping how they sit against each other.", "Dreht alle Lichter gemeinsam um das Modell und behält ihre Position zueinander bei."},
    {"Turns the environment about the up axis, moving its bright sun or softboxes around the model. Only Sunset, Softboxes and HDRI have a bright side to turn; the others look the same from every side.", "Dreht die Umgebung um die Hochachse und bewegt die helle Sonne oder Softboxen um das Modell. Nur Sonnenuntergang, Softboxen und HDRI haben eine helle Seite zum Drehen; die anderen sehen von jeder Seite gleich aus."},
    {"View transform", "Ansichtstransformation"},
    {"What surrounds the model: a flat colour, a built-in environment (sky, sunset, overcast, softboxes) or HDRI, the light of a viewport environment (smoothed: no sharp reflections). It lights the model and fills the background.", "Was das Modell umgibt: eine einfarbige Fläche, eine integrierte Umgebung (Himmel, Sonnenuntergang, Bewölkt, Softboxen) oder HDRI, das Licht einer Umgebung der Ansicht (geglättet: keine scharfen Reflexionen). Sie beleuchtet das Modell und füllt den Hintergrund."},
    {"Where the light sits around the model: 0 in front, + to the right, 180 behind.", "Wo das Licht um das Modell herum steht: 0 vorne, + rechts, 180 hinten."},
    {"World colour", "Weltfarbe"},
    {"World strength", "Weltstärke"},
    {"World strength %.2f", "Weltstärke %.2f"},
    {"Flat colour", "Einfarbig"},
    {"Sky", "Himmel"},
    {"Sunset", "Sonnenuntergang"},
    {"Overcast", "Bewölkt"},
    {"Softboxes", "Softboxen"},
    {"Standard", "Standard"},
    {"Filmic", "Filmic"},
    {"Area", "Fläche"},
    {"Sun", "Sonne"},
    {"Point light", "Punktlicht"},
    {"Use viewport lighting", "Beleuchtung der Ansicht übernehmen"},
    {"Copy the viewport's lighting into these options: its lights (direction, colour, strength, shadow on or off), exposure and tone map, and the light of its PBR environment or its Lit Sphere.", "Übernimmt die Beleuchtung der Ansicht in diese Optionen: ihre Lichter (Richtung, Farbe, Stärke, Schatten an oder aus), Belichtung und Tone-Mapping sowie das Licht ihrer PBR-Umgebung oder ihrer Lit Sphere."},
    {"ACES becomes Filmic, 0.7 EV brighter to match. An HDRI or Lit Sphere comes as its soft light, without sharp reflections; shadow strength, ambient occlusion and roughness are not read.", "ACES wird zu Filmic, um 0,7 EV heller zur Angleichung. Ein HDRI oder eine Lit Sphere wird als weiches Licht ohne scharfe Reflexionen übernommen; Schattenstärke, Ambient Occlusion und Rauheit werden nicht gelesen."},
    {"Studio clay", "Studio-Ton"},
    {"This light casts a shadow of the model.", "Dieses Licht wirft einen Schatten des Modells."},
    {"Light shadows", "Schatten des Lichts"},
    // --- Lighting presets (Material > Viewport Shading) ---
    {"Back to the lighting you had before you picked the last preset. It is there until you pick another.", "Zurück zur Beleuchtung, die du vor der letzten Voreinstellung hattest. Sie bleibt erhalten, bis du eine andere wählst."},
    {"Export yours...", "Deine exportieren..."},
    {"Give one of your own presets another name (pick it in the list first; ours keep theirs).", "Gib einer deiner eigenen Voreinstellungen einen anderen Namen (wähle sie zuerst in der Liste aus; unsere behalten ihren)."},
    {"Import presets...", "Voreinstellungen importieren..."},
    {"Keep the look you have now under a name of your own, in the list.", "Behalte deinen aktuellen Look unter einem eigenen Namen in der Liste."},
    {"Lighting presets", "Licht-Voreinstellungen"},
    {"Lighting presets list", "Liste der Licht-Voreinstellungen"},
    {"Ours", "Unsere"},
    {"Pick a look. Your own are listed after ours; Import presets... adds a file a friend sent you, Export yours... writes yours to one.", "Wähle einen Look. Deine eigenen stehen hinter unseren; Voreinstellungen importieren... fügt eine Datei hinzu, die dir ein Freund geschickt hat, Deine exportieren... schreibt deine in eine Datei."},
    {"Reset to the look before", "Auf vorherigen Look zurücksetzen"},
    {"Save as...", "Speichern unter..."},
    {"Take one of your own presets out of the list (pick it first; the look in the view stays).", "Entferne eine deiner eigenen Voreinstellungen aus der Liste (wähle sie zuerst aus; der Look in der Ansicht bleibt)."},
    {"The whole lit look in one pick: shading, environment, exposure, tone map, material values, shadows, ambient occlusion and every light. Studio clay is ours; Save as... keeps your own. Move over the list (or use the arrow keys) to see each look before you pick it; Reset goes back to the look you had.", "Der gesamte Licht-Look auf einen Klick: Shading, Umgebung, Belichtung, Tone Mapping, Materialwerte, Schatten, Ambient Occlusion und jedes Licht. Studio clay ist von uns; Speichern unter... speichert deine eigenen. Fahre über die Liste (oder nutze die Pfeiltasten), um jeden Look vor der Auswahl zu sehen; Zurücksetzen geht zurück zu dem Look, den du hattest."},
    {"Your own lighting", "Deine eigene Beleuchtung"},
    {"Yours", "Deine"},
    {"Search help",
     "In der Hilfe suchen"},
    {"try: make it smoother",
     "Zum Beispiel: glatter machen"},
    {"Back to menu",
     "Zurück zum Menü"},
    {"Nothing found. Try shorter words, or a menu name like Mask or Save.",
     "Nichts gefunden. Versuche kürzere Wörter oder den Namen eines Menüs, z. B. Maske oder Speichern."},
    {"Where most people start:",
     "Hier fangen die meisten an:"},
    {"Do it",
     "Ausführen"},
    {"Open guide",
     "Anleitung öffnen"},
    {"Not available right now",
     "Gerade nicht verfügbar"},
    {"Done",
     "Erledigt"},
    {"Lost? Right-click and search.",
     "Verloren? Rechtsklick und suchen."},
    {"Type what you want in your own words (\"make it smoother\", \"lost my model\") and get the control, its key or the guide section. Also at the top of the right-click menu.",
     "Schreibe in eigenen Worten, was du willst (\"glatter machen\", \"mein Modell ist weg\"), und finde das Bedienelement, seine Taste oder den Abschnitt der Anleitung. Es steht auch ganz oben im Rechtsklick-Menü."},
    {"Scale all",
     "Alles skalieren"},
    {"Fade while dragging",
     "Beim Ziehen ausblenden"},
    {"Handle size",
     "Griffgröße"},
    {"Handle size %.0f%%",
     "Griffgröße %.0f%%"},
    {"Line weight",
     "Linienstärke"},
    {"Line weight %.0f%%",
     "Linienstärke %.0f%%"},
    {"Opacity while dragging",
     "Deckkraft beim Ziehen"},
    {"Opacity while dragging %.0f%%",
     "Deckkraft beim Ziehen %.0f%%"},
    {"Reset gizmo look",
     "Gizmo-Aussehen zurücksetzen"},
    {"Transform gizmo",
     "Transform-Gizmo"},
    {"How big the Transform gizmo is on screen: its arrows and rings and the outer ring that scales. 100%: as it has always been.",
     "Wie groß das Transform-Gizmo auf dem Bildschirm ist: seine Pfeile und Ringe und der äußere Ring, der skaliert. 100%: wie bisher."},
    {"How thick the gizmo's lines are: thinner to see more of the model, thicker for a pen or a big screen.",
     "Wie dick die Linien des Gizmos sind: dünner, um mehr vom Modell zu sehen, dicker für einen Stift oder einen großen Bildschirm."},
    {"How solid the gizmo is while you are not dragging it. 100%: fully solid.",
     "Wie deckend das Gizmo ist, solange es nicht gezogen wird. 100%: voll deckend."},
    {"While you drag a handle the whole gizmo fades, so the model under it shows. On by default.",
     "Beim Ziehen eines Griffs wird das ganze Gizmo durchscheinend, damit das Modell darunter zu sehen ist. Standardmäßig an."},
    {"How much of the gizmo's opacity is left while you drag a handle (the readout stays clear).",
     "Wie viel von der Deckkraft des Gizmos beim Ziehen eines Griffs bleibt (die Anzeige bleibt klar)."},
    {"Handle size, line weight, opacity and fade back to how they came.",
     "Griffgröße, Linienstärke, Deckkraft und Ausblenden zurück auf die Ausgangswerte."},
    {"Face group borders",
     "Rand der Flächengruppen"},
    {"How far each pass moves a border point toward the middle of its two border neighbours. Low and many iterations is gentle; 100 is the strongest each pass goes.",
     "Wie weit jeder Durchgang einen Randpunkt zur Mitte seiner beiden Randnachbarn bewegt. Wenig Stärke mit vielen Iterationen ist sanft; 100 ist das Stärkste pro Durchgang."},
    {"How many passes Smooth group borders makes. More passes: a cleaner curve.",
     "Wie viele Durchgänge Gruppenränder glätten macht. Mehr Durchgänge: eine sauberere Kurve."},
    {"Iterations",
     "Iterationen"},
    {"Iterations %d",
     "Iterationen %d"},
    {"Relax every face group border into a clean curve in one click (set Strength and Iterations beside it, in Tool > Reshape or Tool > Face Groups). Border points slide along the surface, so the shape and size stay; points where three groups meet stay put. The mask holds what it covers, mirror axes are respected, hidden faces stay; one undo step. It needs face groups (Tool > Face Groups > By normals or From mask makes some).",
     "Entspannt jeden Rand einer Flächengruppe mit einem Klick zu einer sauberen Kurve (Stärke und Iterationen daneben einstellen, in Werkzeug > Reshape oder Werkzeug > Flächengruppen). Die Randpunkte gleiten an der Oberfläche entlang: Form und Größe bleiben; Punkte, an denen drei Gruppen zusammenstoßen, bleiben stehen. Die Maske hält, was sie bedeckt, Spiegelachsen werden beachtet, versteckte Flächen bleiben; ein Rückgängig-Schritt. Es braucht Flächengruppen (Werkzeug > Flächengruppen > Nach Normalen oder Aus Maske erzeugt welche)."},
    {"Smooth group borders",
     "Gruppenränder glätten"},
    {"Needs face groups: Tool > Face Groups > By normals or From mask.",
     "Braucht Flächengruppen: Werkzeug > Flächengruppen > Nach Normalen oder Aus Maske."},
    // --- My Panel: Settings, free grid, popup ---
    {"Settings",
     "Einstellungen"},
    {"Hide settings",
     "Einstellungen ausblenden"},
    {"Button width",
     "Schaltflächenbreite"},
    {"Close gaps",
     "Lücken schließen"},
    {"The key opens it as",
     "Die Taste öffnet es als"},
    {"How My Panel lays out its buttons, how wide they are, and how its key opens it.",
     "Wie Mein Panel seine Schaltflächen anordnet, wie breit sie sind und wie die Taste es öffnet."},
    {"Stacked: buttons fill each line, one after the other. Free grid: drop a button on any cell, leave gaps.",
     "Gestapelt: Die Schaltflächen füllen eine Zeile nach der anderen. Freies Raster: Lege eine Schaltfläche auf eine beliebige Zelle, Lücken bleiben."},
    {"How wide one cell of the grid is.",
     "Wie breit eine Rasterzelle ist."},
    {"Moves the rows up so there is no empty row between them.",
     "Rückt die Zeilen nach oben, sodass keine leere Zeile dazwischen bleibt."},
    {"A window stays open and can be moved and resized. A popup appears at the cursor like the Quick Menu (Space) and closes after a click on a button.",
     "Ein Fenster bleibt offen und lässt sich verschieben und in der Größe ändern. Ein Popup erscheint am Mauszeiger wie das Schnellmenü (Space) und schließt sich nach einem Klick auf eine Schaltfläche."},
    {"Alt+drag to add or move: drop on any cell, the gaps stay. Right-click an entry to remove it.",
     "Alt+Ziehen zum Hinzufügen oder Verschieben: Auf eine beliebige Zelle ablegen, die Lücken bleiben. Rechtsklick auf einen Eintrag entfernt ihn."},
    {"Stacked",
     "Gestapelt"},
    {"Free grid",
     "Freies Raster"},
    {"Narrow",
     "Schmal"},
    {"Wide",
     "Breit"},
    {"A window",
     "Ein Fenster"},
    {"A popup",
     "Ein Popup"},
    {"Show brush size in mm",
     "Pinselgröße in mm anzeigen"},
    {"Brush radius in screen pixels (0.5 to 800). [ and ] change it by 10%, Shift+[ and Shift+] by 1 px; Ctrl+Shift+right-drag scrubs it finely. Right-click: Show brush size in mm.",
     "Pinselradius in Bildschirmpixeln (0,5 bis 800). [ und ] ändern ihn um 10%, Umschalt+[ und Umschalt+] um 1 px; Strg+Umschalt+Rechtsziehen stellt ihn fein ein. Rechtsklick: Pinselgröße in mm anzeigen."},
    {"Brush radius in screen pixels (0.5 to 800). [ and ] change it by 10%, Shift+[ and Shift+] by 1 px, Ctrl+Shift+right-drag scrubs it finely; Ctrl+click to type. Right-click: Show brush size in mm.",
     "Pinselradius in Bildschirmpixeln (0,5 bis 800). [ und ] ändern ihn um 10%, Umschalt+[ und Umschalt+] um 1 px, Strg+Umschalt+Rechtsziehen stellt ihn fein ein; Strg+Klick zum Eintippen. Rechtsklick: Pinselgröße in mm anzeigen."},
    {"The Size sliders and the brush readout add the brush radius on the model next to the pixels (\"Size 60 px, 12 mm\", in the unit above). Off: just the pixels. With World Size on the real size always shows, as the size is kept in it. Also in the right-click menu of a Size slider.",
     "Die Größenregler und die Pinselanzeige zeigen neben den Pixeln auch den Pinselradius auf dem Modell (\"Größe 60 px, 12 mm\", in der Einheit oben). Aus: nur die Pixel. Bei aktiver Weltgröße wird die reale Größe immer angezeigt, da die Größe darin gehalten wird. Auch im Rechtsklickmenü eines Größenreglers."},
    {"Brush radius in screen pixels (0.5 to 800). Right-click: Show brush size in mm.",
     "Pinselradius in Bildschirmpixeln (0,5 bis 800). Rechtsklick: Pinselgröße in mm anzeigen."},
    {"Show brush normal line",
     "Normalenlinie des Pinsels anzeigen"},
    {"The short line out of the centre of the brush ring, along the direction of the surface under it. Off: the ring and the dot where the brush touches stay, the line goes. Needs Cursor follows surface. The same switch in Preferences > Cursor.",
     "Die kurze Linie aus der Mitte des Pinselrings, in Richtung der Oberfläche darunter. Aus: Ring und Punkt, an dem der Pinsel berührt, bleiben, die Linie verschwindet. Benötigt \"Zeiger folgt Oberfläche\". Derselbe Schalter in Einstellungen > Cursor."},
    {"Sharp corner", "Scharfe Ecke"},
    {"Make the selected points corners: the curve is smooth up to a Sharp point, then turns sharply, and the tube is mitred there with no pinch. Click again for Smooth. Square dots are sharp, round dots smooth. Also in the right-click menu on a point.",
     "Macht die ausgewählten Punkte zu Ecken: Die Kurve verläuft glatt bis zu einem scharfen Punkt, knickt dort ab, und die Röhre wird dort auf Gehrung verbunden, ohne Einschnürung. Erneut klicken für Glatt. Eckige Punkte sind scharf, runde sind glatt. Auch im Rechtsklickmenü eines Punkts."},
    // --- first start: pick the interface ---
    {"Pick your interface",
     "Wähle deine Oberfläche"},
    {"Suggested",
     "Empfohlen"},
    {"Change it any time in Preferences > Interface.",
     "Du kannst sie jederzeit unter Voreinstellungen > Benutzeroberfläche ändern."},
    {"Keep the highlighted interface. Preferences > Interface changes it any time.",
     "Die hervorgehobene Oberfläche behalten. Voreinstellungen > Benutzeroberfläche ändert sie jederzeit."},
    {"The menu bar and shelves you may know: the palettes along the sides, nothing floating over the model.",
     "Die Menüleiste und die Regale, die du vielleicht kennst: die Paletten an den Seiten, nichts schwebt über dem Modell."},
    {"The new interface: the brush families in Tools and one steady bar, over the 3D view.",
     "Die neue Oberfläche: die Pinselfamilien unter Werkzeuge und eine feste Leiste, über der 3D-Ansicht."},
    {"Classic is the menu bar and shelves; 2027 puts Tools and one steady bar over the 3D view, in the Ember look. Every brush and every key works in both, and switching back brings your Classic look back as it was.",
     "Classic ist die Menüleiste mit Regalen; 2027 legt die Werkzeuge und eine feste Leiste im Ember-Look über die 3D-Ansicht. Jeder Pinsel und jede Taste funktioniert in beiden, und beim Zurückwechseln ist dein Classic-Look wieder genau so, wie er war."},
    {"Back to my layout",
     "Zurück zu meinem Layout"},
    {"2027 has a saved layout of its own. Yours is kept as it was and comes back with Back to my layout.",
     "2027 hat ein eigenes gespeichertes Layout. Deines bleibt, wie es war, und kommt mit Zurück zu meinem Layout wieder."},
    {"Turn 2027 off and put your layout back exactly as it was",
     "2027 ausschalten und dein Layout genau so zurückholen, wie es war"},
    {"Turn 2027 off and put your layout back exactly as it was when you turned it on: shelves, trays, My Panel, panel sizes and window places, and your saved layout (2027 never touches it).",
     "2027 ausschalten und dein Layout genau so zurückholen, wie es beim Einschalten war: Leisten, Ablagen, Mein Panel, Panelgrößen und Fensterplätze sowie dein gespeichertes Layout (2027 rührt es nie an)."},
    // --- Roll stroke (Stroke settings) ---
    {"Roll stroke",
     "Abrollstrich"},
    {"Roll stroke width follows pressure",
     "Abrollstrich-Breite folgt dem Druck"},
    {"A harder press lays a wider strip.",
     "Stärkerer Druck legt einen breiteren Streifen an."},
    {"Lays the alpha along the curve as one unbroken strip, one whole alpha per stamp. Spacing is not used.",
     "Legt das Alpha als einen durchgehenden Streifen entlang der Kurve an, ein ganzes Alpha pro Stempel. Abstand wird nicht verwendet."},
    {"Lays the alpha along the stroke like a tape, one whole alpha after another with no gaps: seams, stitches, zips and treads in one strip. Works with the Dots and Lazy Stroke types.",
     "Legt das Alpha wie ein Band entlang des Strichs an, ein ganzes Alpha nach dem anderen ohne Lücken: Nähte, Stiche, Reißverschlüsse und Profile in einem Streifen. Funktioniert mit den Strichtypen Punkte und Träger Strich."},
    {"Build", "Aufbauen"},
    {"Carve", "Schnitzen"},
    {"Trim", "Kappen"},
    {"Add to",
     "Hinzufügen zu"},
    {"Clicked point",
     "Angeklickter Punkt"},
    {"Nothing",
     "Nichts"},
    {"Original",
     "Original"},
    {"Place on model",
     "Auf Modell platzieren"},
    {"The piece joins the active Part as a new face group.",
     "Das Stück wird als neue Flächengruppe zum aktiven Teil hinzugefügt."},
    {"The piece is a Part of its own, placed on whichever Part you press on.",
     "Das Stück ist ein eigenes Teil und wird auf dem angeklickten Teil platziert."},
    {"The Gizmo's pivot lands at the foot of the new piece.",
     "Der Drehpunkt des Gizmos liegt an der Basis des neuen Stücks."},
    {"The Gizmo's pivot lands on the point you pressed.",
     "Der Drehpunkt des Gizmos liegt auf dem angeklickten Punkt."},
    {"The Gizmo's pivot lands at the centre of the new piece.",
     "Der Drehpunkt des Gizmos liegt in der Mitte des neuen Stücks."},
    {"The inserted piece is masked.",
     "Das eingefügte Stück ist maskiert."},
    {"The model that was there is masked, the new piece is free.",
     "Das vorhandene Modell ist maskiert, das neue Stück ist frei."},
    {"This Part has levels: the piece becomes a new Part, so no level changes.",
     "Dieses Teil hat Stufen: Das Stück wird ein neues Teil, sodass sich keine Stufe ändert."},
    {"Press on the model and drag: the shape is put there, sized and turned by the drag.",
     "Auf das Modell drücken und ziehen: Die Form wird dort platziert und durch das Ziehen skaliert und gedreht."},
    {"Insert as a new Part",
     "Als neues Teil einfügen"},
    {"On: what an Insert brush puts down is a Part of its own, placed on whichever Part you press on. Off: it joins the active Part as a new face group.",
     "Ein: Was ein Einfügepinsel platziert, ist ein eigenes Teil auf dem angeklickten Teil. Aus: Es wird als neue Flächengruppe zum aktiven Teil hinzugefügt."},
    {"Insert pivot: base",
     "Einfüge-Drehpunkt: Basis"},
    {"Insert pivot: clicked point",
     "Einfüge-Drehpunkt: angeklickter Punkt"},
    {"Insert pivot: centre",
     "Einfüge-Drehpunkt: Mitte"},
    {"After an insert the Gizmo's pivot sits at the foot of the new piece, its axes along the surface.",
     "Nach dem Einfügen sitzt der Drehpunkt des Gizmos an der Basis des neuen Stücks, mit Achsen entlang der Oberfläche."},
    {"After an insert the Gizmo's pivot sits on the point you pressed, its axes along the surface.",
     "Nach dem Einfügen sitzt der Drehpunkt des Gizmos auf dem angeklickten Punkt, mit Achsen entlang der Oberfläche."},
    {"After an insert the Gizmo's pivot sits at the centre of the new piece.",
     "Nach dem Einfügen sitzt der Drehpunkt des Gizmos in der Mitte des neuen Stücks."},
    {"Then press on the model and drag: the chosen model is put there as a new Part, sized and turned by the drag, with its mirrored twin when Symmetry is on.",
     "Dann auf das Modell drücken und ziehen: Das gewählte Modell wird dort als neues Teil platziert, durch das Ziehen skaliert und gedreht, bei eingeschalteter Symmetrie samt gespiegeltem Gegenstück."},
    {"Conform",
     "Anschmiegen"},
    {"Sink depth",
     "Einsinktiefe"},
    {"Variations",
     "Variationen"},
    {"Same item",
     "Gleiches Element"},
    {"Next in set",
     "Nächstes im Set"},
    {"Random from set",
     "Zufällig aus Set"},
    {"Random size",
     "Zufällige Größe"},
    {"How far the piece bends to hug the surface: 0 keeps its shape, 1 follows the surface. Right-click resets.",
     "Wie stark sich das Teil an die Oberfläche anschmiegt: 0 behält seine Form, 1 folgt der Oberfläche. Rechtsklick setzt zurück."},
    {"In the piece's heights: -0.5 half in, 0 resting on the surface, -1 wholly under. Right-click resets.",
     "In Teilhöhen: -0.5 halb versenkt, 0 auf der Oberfläche aufliegend, -1 vollständig darunter. Rechtsklick setzt zurück."},
    {"Every press places the item shown.",
     "Jedes Drücken platziert das angezeigte Element."},
    {"Each press places the next item of the set.",
     "Jedes Drücken platziert das nächste Element des Sets."},
    {"Each press places a random item of the set.",
     "Jedes Drücken platziert ein zufälliges Element des Sets."},
    {"Each piece comes a little larger or smaller, by up to this share. Right-click resets.",
     "Jedes Teil wird bis zu diesem Anteil etwas größer oder kleiner. Rechtsklick setzt zurück."},
    {"Each piece is turned about the surface normal by up to this many degrees. Right-click resets.",
     "Jedes Teil wird um bis zu so viele Grad um die Oberflächennormale gedreht. Rechtsklick setzt zurück."},
    {"Place", "Platzieren"},
    {"Kept curve",
     "Behaltene Kurve"},
    {"Edit curve",
     "Kurve bearbeiten"},
    {"Show the curve this tube was made from (kept hidden in the Curves folder) and select it. Move, add or resize its points or change its Shape, and the tube is swept again from it. A tube you sculpted is swept again too.",
     "Zeigt die Kurve an, aus der diese Röhre erstellt wurde (ausgeblendet im Ordner Curves gespeichert), und wählt sie aus. Verschiebe, füge hinzu oder skaliere ihre Punkte oder ändere ihre Form, und die Röhre wird neu aus ihr erzeugt. Auch eine bereits skulptierte Röhre wird neu erzeugt."},
    {"Back to the tube",
     "Zurück zur Röhre"},
    {"Hide the kept curve again and select its tube.",
     "Blendet die behaltene Kurve wieder aus und wählt ihre Röhre aus."},
    {"Editing the kept curve",
     "Behaltene Kurve wird bearbeitet"},
    {"The tube follows while you move, add or resize points or change the Shape.",
     "Die Röhre folgt, während du Punkte verschiebst, hinzufügst, skalierst oder die Form änderst."},
    {"The kept curve is gone.",
     "Die behaltene Kurve ist nicht mehr vorhanden."},
    {"Keep curve",
     "Kurve behalten"},
    {"Leaves the curve hidden in the Curves folder when it becomes a tube (or when the tube is baked), so Edit curve can change its points and Shape later and the tube follows. Off: the curve is gone, as before.",
     "Lässt die Kurve ausgeblendet im Ordner Curves, wenn sie zu einer Röhre wird (oder wenn die Röhre gebacken wird), sodass \"Kurve bearbeiten\" ihre Punkte und Form später ändern kann und die Röhre folgt. Aus: Die Kurve wird wie bisher entfernt."},
    {"Ring round model",
     "Ring um Modell"},
    {"Drag a line across the model: a plane through the line and the view direction slices it, and the closed section (over the back, all the way round) becomes the curve or tube. Holding Shift while you drag does the same for one stroke. Click again to draw freely.",
     "Ziehe eine Linie über das Modell: Eine Ebene durch die Linie und die Blickrichtung schneidet es, und der geschlossene Querschnitt (hinten herum, einmal komplett rundherum) wird zur Kurve oder Röhre. Shift beim Ziehen gedrückt zu halten bewirkt dasselbe für einen Strich. Erneut klicken, um frei zu zeichnen."},
    {"Ring: let go to wrap round the model",
     "Ring: Loslassen, um das Modell zu umschließen"},
    {"Auto handles",
     "Automatische Griffe"},
    {"Done pushing",
     "Drücken beenden"},
    {"Drag on the model and the surface along the whole curve moves as one piece: up pulls it out, down pushes it in. Width and Taper ends shape it. Press again or Esc to stop.",
     "Ziehe auf dem Modell, und die Oberfläche entlang der gesamten Kurve bewegt sich als ein Stück: nach oben zieht sie heraus, nach unten drückt sie hinein. Breite und Enden verjüngen bestimmen die Form. Erneut drücken oder Esc zum Beenden."},
    {"Give the selected points (all with none selected) the smooth curve's own handles again, undoing handles you dragged or a Resample set. Select a point of a Smooth curve to see its two handles; drag one to bend the curve.",
     "Gibt den ausgewählten Punkten (oder allen, wenn keiner ausgewählt ist) wieder die eigenen Griffe der glatten Kurve zurück und macht gezogene oder durch Neu abtasten gesetzte Griffe rückgängig. Wähle einen Punkt einer Kurve vom Typ Glatt aus, um seine beiden Griffe zu sehen; ziehe an einem, um die Kurve zu biegen."},
    {"Push along curve",
     "Entlang Kurve drücken"},
    {"Push along curve follows the drag, in the plane of the screen.",
     "Entlang Kurve drücken folgt dem Ziehen in der Bildschirmebene."},
    {"Push along curve moves out from the surface (drag up) or into it (drag down).",
     "Entlang Kurve drücken bewegt sich aus der Oberfläche heraus (nach oben ziehen) oder in sie hinein (nach unten ziehen)."},
    {"Replace the curve's points with exactly this many, evenly spaced along it (the ends stay): drag the slider or type the number. A smooth curve keeps its shape (the new points get handles where needed).",
     "Ersetzt die Punkte der Kurve durch genau diese Anzahl, gleichmäßig entlang der Kurve verteilt (die Enden bleiben): Ziehe am Schieberegler oder gib die Zahl ein. Eine glatte Kurve behält ihre Form (neue Punkte erhalten bei Bedarf Griffe)."},
    {"Screen plane",
     "Bildschirmebene"},
    {"Surface normal",
     "Oberflächennormale"},
    {"Taper ends",
     "Enden verjüngen"},
    {"Taper ends %.2f",
     "Enden verjüngen %.2f"},
    {"The push eases to nothing towards both ends of the curve.",
     "Das Drücken läuft zu beiden Enden der Kurve hin sanft auf null aus."},
    {"Then drag on the model: the surface along the whole curve moves as one piece, up to pull out, down to push in. Width sets how far it reaches. One undo step, and Stroke follows curve covers it too.",
     "Ziehe dann auf dem Modell: Die Oberfläche entlang der gesamten Kurve bewegt sich als ein Stück, nach oben zum Herausziehen, nach unten zum Hineindrücken. Breite legt die Reichweite fest. Ein einzelner Rückgängig-Schritt, und Strich folgt Kurve deckt es ebenfalls ab."},
    {"%s is %s across, the start sphere is %s.", "%s misst %s, die Startkugel %s."},
    {"%s is %s across, your sculpt is %s.", "%s misst %s, deine Skulptur %s."},
    {"The start sphere is hidden.", "Die Startkugel ist ausgeblendet."},
    {"Only the new Part is shown.", "Nur das neue Teil wird angezeigt."},
    {"Scale to fit", "Größe anpassen"},
    {"Keep real size", "Echte Größe behalten"},
    {"Show sphere", "Kugel anzeigen"},
    {"Show all Parts", "Alle Teile anzeigen"},
    {"Remove %s from My Panel", "%s aus \"Mein Panel\" entfernen"},
    {"Don't ask again until I quit", "Bis zum Beenden nicht mehr fragen"},
    {"Ask before deleting Parts", "Vor dem Löschen von Teilen fragen"},
    {"Ask before merging Parts", "Vor Zusammenführen fragen"},
    {"Copy all", "Alles kopieren"},
    {"Copy selection", "Auswahl kopieren"},
    {"Copy the whole console log as text: commands, results, errors and warnings.", "Das ganze Konsolenprotokoll als Text kopieren: Befehle, Ergebnisse, Fehler und Warnungen."},
    {"Copy the selected console lines. Click a line or drag over several to select; Shift+click extends.", "Die ausgewählten Konsolenzeilen kopieren. Auf eine Zeile klicken oder über mehrere ziehen, um sie auszuwählen; Umschalt+Klick erweitert."},
    {"Copy console", "Konsole kopieren"},
    {"Copy console selection", "Konsolenauswahl kopieren"},
    {"Delete Part and Cancel Pose ask first (Ctrl+Z brings the Part or the pose back). Off: they go straight through. Tick Don't ask again until I quit in the pop-up to skip it for one session only.", "Teil löschen und Pose abbrechen fragen zuerst (Strg+Z bringt das Teil oder die Pose zurück). Aus: sie laufen direkt durch. Im Dialog \"Bis zum Beenden nicht mehr fragen\" ankreuzen, um nur für eine Sitzung nicht zu fragen."},
    {"Merge Down and Merge Visible ask first. Off: they go straight through. Tick Don't ask again until I quit in the pop-up to skip it for one session only.", "Nach unten zusammenführen und Sichtbare zusammenführen fragen zuerst. Aus: sie laufen direkt durch. Im Dialog \"Bis zum Beenden nicht mehr fragen\" ankreuzen, um nur für eine Sitzung nicht zu fragen."},
    {"%.0f quads, ends open. Move them with the gizmo; undo brings the tube back.",
     "%.0f Quads, offene Enden. Mit dem Gizmo verschieben; Rückgängig stellt das Rohr wieder her."},
    {"Bake low-poly quads",
     "Low-Poly-Quads backen"},
    {"Gives the selected points (every point when none is selected) exactly this radius, in scene units: drag it, or double-click and type a value. Thickness above scales instead.",
     "Weist den ausgewählten Punkten (allen Punkten, wenn keiner ausgewählt ist) genau diesen Radius in Szeneneinheiten zu: ziehen oder doppelklicken und einen Wert eingeben. Dicke darüber skaliert stattdessen."},
    {"How many bands of quads lie along the curve (the rings are evenly spaced by length). Each band gets its own Face group.",
     "Wie viele Quad-Bänder entlang der Kurve liegen (die Ringe sind gleichmäßig nach Länge verteilt). Jedes Band erhält eine eigene Flächengruppe."},
    {"How many quads go round the tube. Rings times Segments is the number of quads.",
     "Wie viele Quads um das Rohr herum verlaufen. Ringe mal Segmente ergibt die Anzahl der Quads."},
    {"Low-poly quads",
     "Low-Poly-Quads"},
    {"Low-poly rings",
     "Low-Poly-Ringe"},
    {"Low-poly segments",
     "Low-Poly-Segmente"},
    {"Make the active Tube Part a coarse mesh of pure quads you choose the size of: Rings bands along the curve of Segments quads round it, one Face group per band, so you can move it with the gizmo or sculpt it. Undo brings the tube back.",
     "Wandelt das aktive Rohr-Teil in ein grobes Mesh aus reinen Quads in der gewünschten Größe um: \"Ringe\" Bänder entlang der Kurve mit \"Segmente\" Quads rundherum, eine Flächengruppe pro Band, damit du es mit dem Gizmo verschieben oder sculpten kannst. Rückgängig stellt das Rohr wieder her."},
    {"Repeat vary along curve",
     "Wiederholung entlang Kurve variieren"},
    {"Rings %.0f",
     "Ringe %.0f"},
    {"Set radius",
     "Radius festlegen"},
    {"Set radius of all %.4g",
     "Radius aller festlegen %.4g"},
    {"Set radius of selected %.4g",
     "Radius der Auswahl festlegen %.4g"},
    {"The rotation of the last copy about this axis: the copies between ramp smoothly from the start value.",
     "Die Drehung der letzten Kopie um diese Achse: Die Kopien dazwischen gehen fließend vom Startwert über."},
    {"The rotation ramps from the start values to End X, Y and Z at the end of the curve, instead of staying the same on every copy.",
     "Die Drehung geht von den Startwerten bis zu Ende X, Y und Z am Ende der Kurve über, statt bei jeder Kopie gleich zu bleiben."},
    {"Vary along curve",
     "Entlang Kurve variieren"},
    {"Rotate %s", "%s drehen"},
    {"Rotate %s at start", "%s drehen am Anfang"},
    {"Rotate %s at end", "%s drehen am Ende"},
    {"Along the tube", "Entlang der Röhre"},
    {"Whole tube", "Ganze Röhre"},
    {"Start and end", "Anfang und Ende"},
    {"Each point", "Jeder Punkt"},
    {"Twist at start", "Verdrehung am Anfang"},
    {"Twist at end", "Verdrehung am Ende"},
    {"Spin at start", "Drall am Anfang"},
    {"Spin at end", "Drall am Ende"},
    {"Spread at start", "Spreizung am Anfang"},
    {"Spread at end", "Spreizung am Ende"},
    {"Wall at start", "Wand am Anfang"},
    {"Wall at end", "Wand am Ende"},
    {"Twist at start %.0f\xc2\xb0", "Verdrehung am Anfang %.0f\xc2\xb0"},
    {"Twist at end %.0f\xc2\xb0", "Verdrehung am Ende %.0f\xc2\xb0"},
    {"Spin at start %.0f\xc2\xb0", "Drall am Anfang %.0f\xc2\xb0"},
    {"Spin at end %.0f\xc2\xb0", "Drall am Ende %.0f\xc2\xb0"},
    {"Spread at start %.2f", "Spreizung am Anfang %.2f"},
    {"Spread at end %.2f", "Spreizung am Ende %.2f"},
    {"Wall at start %.2f", "Wand am Anfang %.2f"},
    {"Wall at end %.2f", "Wand am Ende %.2f"},
    {"Point twist %.0f\xc2\xb0", "Verdrehung am Punkt %.0f\xc2\xb0"},
    {"Point spin %.0f\xc2\xb0", "Drall am Punkt %.0f\xc2\xb0"},
    {"Point spread %.2f", "Spreizung am Punkt %.2f"},
    {"Point wall %.2f", "Wand am Punkt %.2f"},
    {"Subdivide %.0f", "Unterteilen %.0f"},
    {"Select points to set their Twist, Spin and Spread.", "Punkte auswählen, um Verdrehung, Drall und Spreizung festzulegen."},
    {"Twist, Spin and Spread: for the whole tube, from its start to its end, or point by point.", "Verdrehung, Drall und Spreizung: für die ganze Röhre, vom Anfang zum Ende oder Punkt für Punkt."},
    {"The value at this end of the tube; it blends evenly to the other end.", "Der Wert an diesem Ende der Röhre; er geht gleichmäßig zum anderen Ende über."},
    {"A denser tube while its points stay editable: each step halves the edges, so Bake gives a finer mesh.", "Eine dichtere Röhre, deren Punkte bearbeitbar bleiben: Jede Stufe halbiert die Kanten, sodass Backen ein feineres Netz ergibt."},
    // --- Gizmo scale modifiers (feat/gizmo-wacom-pass) ---
    {"Alt: move the gizmo only", "Alt: nur das Gizmo verschieben"},
    {"Alt: the far side stays put", "Alt: gegenüberliegende Seite bleibt fest"},
    {"Alt: turn the gizmo's axes only", "Alt: nur die Gizmo-Achsen drehen"},
    {"Ctrl+Alt: flatten from the far end", "Ctrl+Alt: vom anderen Ende abflachen"},
    {"Ctrl+Shift: inflate (push out along the surface)", "Ctrl+Shift: aufblasen (entlang der Oberfläche herausdrücken)"},
    {"Ctrl: flatten from this end", "Ctrl: von diesem Ende abflachen"},
    {"Ctrl: move a copy", "Ctrl: Kopie verschieben"},
    {"Move: drag", "Verschieben: ziehen"},
    {"Rotate: drag", "Drehen: ziehen"},
    {"Scale along the axis: drag", "Entlang der Achse skalieren: ziehen"},
    {"Scale evenly: drag", "Gleichmäßig skalieren: ziehen"},
    {"Shift: 10% steps", "Shift: 10%-Schritte"},
    {"Shift: 15° steps", "Shift: 15°-Schritte"},
    {"Shift: grid steps", "Shift: Rasterschritte"},
    {"Each drag of a move handle copies the unmasked part inside the Part first (a new face group; the original stays where it was, masked) and moves the copy. Ctrl+drag a move handle does the same once, without this switch.", "Jedes Ziehen an einem Verschiebe-Griff kopiert zuerst den unmaskierten Bereich im Teil (eine neue Flächengruppe; das Original bleibt maskiert an seinem Platz) und verschiebt die Kopie. Ctrl+Ziehen an einem Verschiebe-Griff macht dasselbe einmalig, ohne diesen Schalter."},
    {"Gizmo, Scale: drag a ball to stretch along an axis or the centre to scale evenly (right or up: bigger). Shift snaps to 10% steps; Alt+drag a ball keeps the opposite side, Ctrl+drag clips flat, Ctrl+Shift+drag inflates. E again: back to Draw.", "Gizmo, Skalieren: Eine Kugel ziehen, um entlang einer Achse zu dehnen, oder die Mitte, um gleichmäßig zu skalieren (rechts oder oben: größer). Shift rastet in 10%-Schritten ein; Alt+Ziehen an einer Kugel hält die Gegenseite fest, Ctrl+Ziehen flacht ab, Ctrl+Shift+Ziehen bläht auf. Erneut E: zurück zu Zeichnen."},
    // --- Gizmo: aim the axes, pivot menu ---
    {"Alt: turn the gizmo toward the pointer",
     "Alt: Gizmo zum Zeiger drehen"},
    {"Centre of mass",
     "Schwerpunkt"},
    {"Ctrl+Alt: in 15° steps",
     "Ctrl+Alt: in 15°-Schritten"},
    {"Gizmo, Move: drag an arrow to move along an axis, a square to move in a plane, the centre to move in the view. Masked parts stay; Shift snaps to the grid; Alt+drag an arrow turns only the gizmo toward the pointer (Ctrl: 15 degree steps), Alt+drag a square or the centre moves only the gizmo. W again: back to Draw.",
     "Gizmo, Verschieben: Ziehen Sie an einem Pfeil zum Verschieben entlang einer Achse, an einem Quadrat zum Verschieben in einer Ebene, an der Mitte zum Verschieben in der Ansicht. Maskierte Bereiche bleiben fest; Shift rastet am Raster ein; Alt+Ziehen an einem Pfeil dreht nur das Gizmo zum Zeiger (Ctrl: 15-Grad-Schritte), Alt+Ziehen an einem Quadrat oder der Mitte verschiebt nur das Gizmo. Erneut W: zurück zu Zeichnen."},
    {"Mask border centre",
     "Maskenrand-Mitte"},
    {"Masked centre",
     "Maskierte Mitte"},
    {"Pivot at",
     "Drehpunkt bei"},
    {"Pivot at the centre of mass: where the Part's surface balances (every triangle by its area), whatever the mask.",
     "Drehpunkt am Schwerpunkt: dort, wo die Oberfläche des Teils im Gleichgewicht liegt (jedes Dreieck nach seiner Fläche), unabhängig von der Maske."},
    {"Pivot at the centre of the mask's border, the ring where masked meets free: turn a limb about its joint. With no mask border it stays at the centre of what moves.",
     "Drehpunkt in der Mitte des Maskenrands, dem Ring, an dem maskierter und freier Bereich aufeinandertreffen: Drehen Sie ein Glied um sein Gelenk. Ohne Maskenrand bleibt er in der Mitte dessen, was sich bewegt."},
    {"Pivot at the centre of the masked zone (the middle of its bounds). With nothing masked it stays at the centre of what moves.",
     "Drehpunkt in der Mitte des maskierten Bereichs (Mitte seiner Grenzen). Wenn nichts maskiert ist, bleibt er in der Mitte dessen, was sich bewegt."},
    {"Pivot at the centre of what moves: the Part, or its unmasked part (the default).",
     "Drehpunkt in der Mitte dessen, was sich bewegt: das Teil oder sein unmaskierter Bereich (Standard)."},
    {"Reset gizmo orientation",
     "Gizmo-Ausrichtung zurücksetzen"},
    {"Shift snaps (15 deg, grid, 10%). Alt+drag the gizmo: move it only, an arrow turns it. Alt+click the model: pivot there.",
     "Shift rastet ein (15 Grad, Raster, 10%). Alt+Ziehen am Gizmo: verschiebt nur das Gizmo, ein Pfeil dreht es. Alt+Klick auf das Modell: setzt den Drehpunkt dorthin."},
    {"Turn the axes back to the world's (or the surface's), as they were before Alt+drag turned them. The pivot and the model stay where they are.",
     "Drehen Sie die Achsen zurück auf die der Welt (oder der Oberfläche), wie vor dem Drehen per Alt+Ziehen. Der Drehpunkt und das Modell bleiben an ihrer Stelle."},
    {"Turn the gizmo's axes back to the world's (or the surface's, with Surface) after Alt+drag turned them. The pivot and the model stay where they are.",
     "Drehen Sie die Achsen des Gizmos nach dem Drehen per Alt+Ziehen zurück auf die der Welt (oder der Oberfläche, bei Oberfläche). Der Drehpunkt und das Modell bleiben an ihrer Stelle."},
    {"Unmasked centre",
     "Unmaskierte Mitte"},
    {"Where the pivot sits by itself: Unmasked centre (the centre of what moves, the default), Centre of mass (where the surface balances), Masked centre (the middle of the masked zone), Mask border centre (the middle of the ring where masked meets free). Alt+drag or Alt+click still places it by hand; Reset puts it back.",
     "Wo der Drehpunkt automatisch liegt: Unmaskierte Mitte (die Mitte dessen, was sich bewegt, Standard), Schwerpunkt (wo die Oberfläche im Gleichgewicht liegt), Maskierte Mitte (die Mitte des maskierten Bereichs), Maskenrand-Mitte (die Mitte des Rings, an dem maskierter und freier Bereich aufeinandertreffen). Alt+Ziehen oder Alt+Klick platziert ihn weiterhin manuell; Zurücksetzen setzt ihn wieder zurück."},
};

} // namespace

std::span<const Entry> germanTable() { return {kGerman, std::size(kGerman)}; }

} // namespace sf::i18n
