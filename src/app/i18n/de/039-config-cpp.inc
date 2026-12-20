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
