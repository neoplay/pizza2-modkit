/* All user-visible text. The game is German, and so is the user interface. */
#ifndef MESSAGES_H
#define MESSAGES_H

#define MSG_PAK_MISSING L"Fehlt: Resources\\%ls"
#define MSG_PAK_UNKNOWN L"Unbekanntes Format: Resources\\%ls"
#define MSG_ENTRY_MISSING L"Nicht gefunden: %hs"

#define MSG_LEVEL_NAME_LENGTH L"Level %ls übersprungen: Dateiname muss 3 Zeichen haben."
#define MSG_LEVEL_NAME_CHARS L"Level %ls übersprungen: Kürzel nur aus a-z und 0-9."
#define MSG_LEVEL_NAME_TAKEN L"Level %ls übersprungen: Kürzel gehört einer Originalstadt."
#define MSG_LEVEL_UNREADABLE L"Level %ls: nicht lesbar."
#define MSG_LEVEL_BASE L"Level %ls übersprungen: Zeile \"// BASE ber\" fehlt oder Stadt unbekannt."
#define MSG_LEVEL_SHORT L"Level %ls übersprungen: SHORT muss \"%ls\" sein."
#define MSG_LEVEL_TITLE L"Level %ls übersprungen: NAME fehlt."
#define MSG_LEVEL_ENCODING L"Level %ls übersprungen: Datei ist nicht als UTF-8 gespeichert."
#define MSG_LEVEL_LONG_TITLE L"Hinweis: Name von Level %ls ist lang und wird im Spiel evtl. abgeschnitten."
#define MSG_LEVEL_ORDER \
    L"Hinweis: Das Kürzel von Level %ls sollte mit z beginnen, sonst stimmen Geräusche in den Originalstädten nicht."
#define MSG_LEVEL_MAP_MISSING L"Fehlt: Isokarten\\%hs.iso"

#define MSG_NO_GAME L"Keine pizza2.exe in diesem Ordner."
#define MSG_UNKNOWN_EXE L"Diese Version der pizza2.exe kenne ich nicht. Es wurde nichts geändert."
#define MSG_FRAME_FAILED L"Rahmenbild konnte nicht verbreitert werden."
#define MSG_PAGE_FAILED L"Breite Seitenbilder konnten nicht erstellt werden."
#define MSG_TEXTS L"Korrigierte Texte: %d"
#define MSG_TEXTS_SKIPPED L"Texte übersprungen."
#define MSG_LEVELS L"Eigene Level: %d"
#define MSG_SCALER_MISSING L"cnc-ddraw\\ddraw.dll fehlt im Mod-Kit."
#define MSG_PICTURE L"Bildschirm %dx%d, Spielbild %dx600"

#define MSG_UNREADABLE L"Nicht lesbar: %ls"
#define MSG_KEPT_ON_REMOVE L"Von dir geändert, bleibt erhalten: %ls"
#define MSG_KEPT_ON_INSTALL L"Von dir geändert, bleibt so: %ls"
#define MSG_ORIGINAL_BESIDE L"  Dein Original liegt daneben als %ls%ls"
#define MSG_DELETE_FAILED L"Kann nicht löschen (läuft das Spiel noch?): %ls"
#define MSG_RESTORE_FAILED L"Sicherung nicht zurückgespielt: %ls"
#define MSG_NOT_INSTALLED L"Hier ist kein Mod-Kit installiert."
#define MSG_DIR_NOT_EMPTY L"Ordner nicht leer, bleibt: %ls"
#define MSG_REMOVE_INCOMPLETE L"Nicht alles entfernt (%d Dateien offen)."
#define MSG_REMOVED L"Mod entfernt. Das Originalspiel ist wie vorher."
#define MSG_DIR_FAILED L"Ordner nicht beschreibbar: %ls"
#define MSG_OLD_BACKUP L"Alte Sicherung vorhanden, breche ab: %ls%ls"
#define MSG_BACKUP_FAILED L"Sicherung nicht möglich: %ls"
#define MSG_BACKED_UP L"Gesichert: %ls"
#define MSG_WRITE_FAILED L"Kann nicht schreiben (läuft das Spiel, oder ist der Ordner geschützt?): %ls"
#define MSG_UPGRADED L"Alte Version des Mod-Kits übernommen."
#define MSG_MANIFEST_FAILED L"Installationsprotokoll nicht beschreibbar. Vermutlich fehlen die Schreibrechte im Spielordner."
#define MSG_NO_RIGHTS L"Keine Schreibrechte im Spielordner. Es wurde nichts verändert."
#define MSG_INSTALL_FAILED L"Nicht vollständig installiert."
#define MSG_DONE L"Fertig."

#define MSG_LAUNCH_FAILED L"Spiel lässt sich nicht starten (Fehler %lu)."
#define MSG_EDITOR_MISSING L"Pizza2-Mapeditor.exe lässt sich nicht starten. Liegt sie im selben Ordner wie das Mod-Kit?"
#define MSG_LAUNCHED L"Spiel gestartet."
#define MSG_BAD_RESOLUTION L"Auflösung bitte wie 3440x1440 angeben."
#define MSG_CLI_USAGE L"Nichts zu tun: --install oder --remove angeben."

#define UI_TITLE L"Pizza2-Modkit"
#define UI_GAME_DIR L"Spielordner (mit pizza2.exe)"
#define UI_BROWSE L"Auswählen …"
#define UI_BROWSE_TITLE L"Ordner mit pizza2.exe auswählen"
#define UI_GROUP_PICTURE L"Bild"
#define UI_GROUP_KEYS L"Tasten im Spiel"
#define UI_GROUP_CONTENT L"Inhalt und Korrekturen"
#define UI_WIDESCREEN L"Breitbild"
#define UI_WINDOWED L"Im Fenster spielen"
#define UI_SMOOTH L"Flüssigere Stadt"
#define UI_LEVELS L"Eigene Levels"
#define UI_TEXTS L"Korrigierte Texte"
#define UI_SPEED_KEYS L"Spieltempo (1 bis 4)"
#define UI_TRAINING L"Filiale ausbilden (K, T, F)"
#define UI_GUESTS L"Gästebewertung (G)"
#define UI_FIXED_RATINGS L"Korrigierte Bewertung"
#define UI_CRASH_LOG L"Absturzprotokoll"
#define TIP_WIDESCREEN                                                                                                       \
    L"Zeigt links und rechts mehr von der Stadt und den Filialen, passend zur Form deines Monitors. Das gilt auch im "       \
    L"Fenster. "                                                                                                             \
    L"Rahmen, Hintergründe und Pausenbilder des Spiels wurden dafür verbreitert und ergänzt, sie entsprechen also nicht " \
    L"mehr "                                                                                                                 \
    L"ganz dem Original. Die Hauptmenüs bleiben unverändert."
#define TIP_WINDOWED                                                                                                    \
    L"Startet das Spiel in einem Fenster, das du verschieben und größer ziehen kannst. Größe und Position bleiben " \
    L"erhalten. "                                                                                                       \
    L"Alt+Eingabe wechselt im Spiel zwischen Fenster und Vollbild."
#define TIP_SMOOTH                                                                                                        \
    L"Zeichnet die Stadt bis zu 60 Mal pro Sekunde, im Original sind es 12. Autos und Leute bleiben gleich schnell. Der " \
    L"Rechner hat etwas mehr zu tun."
#define TIP_LEVELS                                                                                                         \
    L"Baut die Levels aus dem Ordner \"levels\" ein, zum Beispiel die aus dem Pizza2-Mapeditor. Du findest sie im freien " \
    L"Spiel hinter den Originalstädten."
#define TIP_TEXTS L"Verwendet die überarbeiteten Hilfetexte aus der UPDATE.PAK des Spiels, die das Original nicht lädt."
#define TIP_SPEED_KEYS                                                                                               \
    L"Im Spiel: 1 = normal, 2 = doppelt, 3 = vierfach, 4 = achtfach. Uhr, Leute, Autos und Gegner werden gemeinsam " \
    L"schneller. Jede Partie beginnt mit normalem Tempo."
#define TIP_TRAINING                                                                                                      \
    L"Im Personalfenster einer Filiale: K = Kur, T = Tempo, F = Fachausbildung für alle, die es brauchen. Vorher fragt " \
    L"das "                                                                                                               \
    L"Spiel nach und nennt den Preis. Wie bei den Knöpfen brauchst du ein Hauptquartier Level 2."
#define TIP_GUESTS                                                                                                           \
    L"G in einer eigenen Filiale: die Bewertung jeder Zielgruppe von 0 bis 100 und was die meisten Punkte kostet. Extras "   \
    L"sind Aquarium, Klavier, Flipper und Ähnliches. G im Pizza-Designer: was das Rezept für jede Zielgruppe verbessert. " \
    L"Die runden Anzeigen dort folgen jeder Zutat sofort."
#define TIP_FIXED_RATINGS                                                                                                    \
    L"Behebt drei Fehler des Spiels: Eine gute Fachkraft verbessert jetzt die Bewertungen, statt sie zu verschlechtern. "    \
    L"Der "                                                                                                                  \
    L"Landesgeschmack zählt für die Zutaten, die die Stadtinformation anzeigt. Und zurückgenommene Zutaten zählen beim " \
    L"Rezept "                                                                                                               \
    L"nicht mehr mit."
#define TIP_CRASH_LOG \
    L"Stürzt das Spiel ab, steht die Ursache in der Datei modkit-crash.txt im Spielordner. Das hilft bei der Fehlersuche."
#define TIP_REMOVE                                                                                                     \
    L"Entfernt alles, was das Mod-Kit angelegt hat, und stellt gesicherte Dateien wieder her. Spielstände und deine " \
    L"Levels "                                                                                                         \
    L"bleiben erhalten."
#define UI_PLAY L"Spielen"
#define TIP_PLAY L"Installiert den Mod oder übernimmt deine Änderungen, falls nötig, und startet das Spiel."
#define UI_EDITOR L"Mapeditor"
#define TIP_EDITOR L"Öffnet den Pizza2-Mapeditor. Damit baust du eigene Levels und bearbeitest ihre Karten."
#define UI_REMOVE L"Mod entfernen"
#define UI_REMOVE_CONFIRM L"Alle vom Mod-Kit angelegten Dateien entfernen?\nSpielstände bleiben erhalten."
#define UI_NOT_CHOSEN L"Bitte zuerst den Ordner auswählen, in dem die pizza2.exe liegt."
#define UI_NOT_FOUND L"In diesem Ordner liegt keine pizza2.exe."
#define UI_INCOMPLETE L"Hier fehlen Dateien des Spiels (Resources\\main.pak oder iso.pak)."
#define UI_OTHER_VERSION L"Diese pizza2.exe passt nicht. Das Mod-Kit braucht die deutsche Version 1.004 (GOG)."
#define UI_NOT_INSTALLED L"Spiel gefunden (Version 1.004). Der Mod ist noch nicht installiert."
#define UI_CURRENT L"Der Mod ist installiert und auf dem neuesten Stand."
#define UI_OUTDATED L"Der Mod ist installiert. Änderungen werden beim nächsten Spielen übernommen."
#define UI_NO_RIGHTS L"Keine Schreibrechte im Spielordner. Bitte als Administrator starten."
#define UI_ASK_ELEVATE                                                                                                       \
    L"Windows erlaubt dem Mod-Kit nicht, in den Spielordner zu schreiben. Das ist unter \"Program Files\" üblich.\n\nSoll " \
    L"das "                                                                                                                  \
    L"Mod-Kit als Administrator neu starten?"
#define UI_INSTALLING L"Der Mod wird installiert …"
#define UI_WELCOME                                                                                                        \
    L"Die Originaldateien des Spiels gehen nicht verloren: Das Mod-Kit legt nur eigene Dateien dazu. Gibt es schon eine " \
    L"mit "                                                                                                               \
    L"demselben Namen, wird sie vorher gesichert und mit \"Mod entfernen\" wiederhergestellt."

/* ---- map editor ---- */

#define ED_TITLE L"Pizza2-Mapeditor"
#define ED_NO_GAME L"Ich finde das Spiel nicht. Bitte zuerst im Pizza2-Modkit den Spielordner auswählen."
#define ED_NO_ASSETS L"Die Spieldaten konnten nicht gelesen werden."
#define MSG_EDITOR_BAD_LEVEL L"Level %hs: Basis-Stadt oder Name fehlt in der Textdatei."
#define MSG_EDITOR_BAD_MAP L"Die Karte von Level %hs ist beschädigt oder passt nicht zu dieser Version des Spiels."

#define ED_MENU_FILE L"&Datei"
#define ED_MENU_NEW L"&Neues Level …\tStrg+N"
#define ED_MENU_OPEN L"Level &öffnen"
#define ED_MENU_SAVE L"&Speichern\tStrg+S"
#define ED_MENU_MODKIT L"Speichern und &Mod-Kit starten"
#define ED_MENU_QUIT L"&Beenden"
#define ED_MENU_EDIT L"&Bearbeiten"
#define ED_MENU_UNDO L"&Rückgängig\tStrg+Z"
#define ED_MENU_REDO L"&Wiederholen\tStrg+Y"
#define ED_MENU_DELETE L"&Löschen\tEntf"
#define ED_MENU_ROTATE L"&Drehen / Fahrtrichtung umkehren\tR"
#define ED_MENU_PICK L"&Pipette: noch einmal setzen\tP"
#define ED_MENU_SELECT_NONE L"&Auswahl aufheben\tEsc"
#define ED_MENU_TOOL L"&Werkzeug"
#define ED_TOOL_OBJECTS L"Objekte"
#define ED_TOOL_FOOTPATHS L"Gehwege"
#define ED_TOOL_LANES L"Fahrspuren"
#define ED_TOOL_CROSSINGS L"Zebrastreifen"
#define ED_TOOL_GROUND L"Boden"
#define ED_SURFACE_PAVEMENT L"Gehweg"
#define ED_SURFACE_ROAD L"Straße"
#define ED_SURFACE_GRASS L"Wiese"
#define ED_SURFACE_PARK_PATH L"Parkweg"
#define ED_SURFACE_COPY L"Kopieren"
#define ED_COPY_HERE L"aus dieser Karte"
#define ED_MENU_PAINT_LANES L"&Straßen unter alle Fahrspuren malen"
#define ED_MENU_FILL L"&Ganzen Boden zu Gehweg machen"
#define ED_ASK_FILL                                                                                                   \
    L"Der ganze Boden wird zu Gehweg, auch Straßen, Wiesen und Wasser. Objekte, Gehwege und Fahrspuren bleiben.\n\n" \
    L"Das lässt sich rückgängig machen. Fortfahren?"
#define ED_NO_SURFACE L"In der Vorlage-Stadt gibt es dafür kein Muster. Kopieren Sie es aus einer anderen Stadt."
#define ED_NO_GROUND L"Der Boden der Vorlage-Stadt konnte nicht geladen werden."
#define ED_MENU_VIEW L"&Ansicht"
#define ED_MENU_GROUND L"&Boden\t1"
#define ED_MENU_OBJECTS L"&Objekte\t2"
#define ED_MENU_FLAT L"Nur Grund&flächen der Objekte\tG"
#define ED_MENU_FOOTPATHS L"&Gehwege\t3"
#define ED_MENU_LANES L"&Fahrspuren\t4"
#define ED_MENU_CROSSINGS L"&Zebrastreifen\t5"
#define ED_MENU_GRID L"&Raster\t6"
#define ED_MENU_ZOOM_IN L"&Vergrößern\t+"
#define ED_MENU_ZOOM_OUT L"Ver&kleinern\t-"

/* Names of objects by the beginning of their system names. */
#define ED_OBJECT_TITLES(X)                                    \
    X("H_LEERPIZZ_A", L"Leere Filiale, klein")                 \
    X("H_LAGERLE_A", L"Leeres Lager, klein")                   \
    X("H_LEERPIZZ_B", L"Leere Filiale, mittel")                \
    X("H_LAGERLE_B", L"Leeres Lager, mittel")                  \
    X("H_LEERPIZZ_C", L"Leere Filiale, groß")                  \
    X("H_LAGERLE_C", L"Leeres Lager, groß")                    \
    X("H_LIEFERANT_A", L"Lieferant A")                         \
    X("H_LIEFERANT_B", L"Lieferant B")                         \
    X("H_LIEFERANT_C", L"Lieferant C")                         \
    X("H_LIEFERANT_D", L"Lieferant D")                         \
    X("H_LIEFERANT_E", L"Lieferant E")                         \
    X("H_BAHNHOF", L"Bahnhof")                                 \
    X("H_BANK", L"Bank")                                       \
    X("H_BUERO", L"Bürohaus")                                  \
    X("H_DOCKA", L"Hafengebäude, Kontor")                      \
    X("H_DOCKB", L"Hafengebäude, Halle")                       \
    X("H_KRAN", L"Hafenkran")                                  \
    X("H_FABRIK", L"Fabrik")                                   \
    X("H_KNAST", L"Gefängnis")                                 \
    X("H_HOTEL", L"Hotel")                                     \
    X("H_KAUFHAUS", L"Kaufhaus")                               \
    X("H_KINO", L"Kino")                                       \
    X("H_KIRCHE", L"Kirche")                                   \
    X("H_KNEIPE", L"Kneipe")                                   \
    X("H_OPER", L"Oper")                                       \
    X("H_PAVILLON", L"Parkpavillon")                           \
    X("H_POLIZEI", L"Polizeirevier")                           \
    X("H_POLIZEIARM", L"Polizeirevier, ärmlich")               \
    X("H_SCHULE", L"Schule")                                   \
    X("H_STADION", L"Stadion")                                 \
    X("H_STADTVER", L"Rathaus")                                \
    X("H_UBAHN", L"U-Bahn-Station")                            \
    X("H_UBAHN0A", L"U-Bahn-Station, Dach")                    \
    X("H_UBAHN3A", L"U-Bahn-Station, Dach")                    \
    X("H_UNI", L"Universität")                                 \
    X("W_BUER_GER", L"Bürgerhaus Deutschland")                 \
    X("W_BUERE_GER", L"Bürgerhaus Deutschland, Ecke")          \
    X("W_BUERF_GER", L"Bürgerhaus Deutschland, Reihenende")    \
    X("W_BUER_FRA", L"Bürgerhaus Frankreich")                  \
    X("W_BUERE_FRA", L"Bürgerhaus Frankreich, Ecke")           \
    X("W_BUERF_FRA", L"Bürgerhaus Frankreich, Reihenende")     \
    X("W_BUER_ITA", L"Bürgerhaus Italien")                     \
    X("W_BUERE_ITA", L"Bürgerhaus Italien, Ecke")              \
    X("W_BUERF_ITA", L"Bürgerhaus Italien, Reihenende")        \
    X("W_BUER_NOB", L"Bürgerhaus gehoben")                     \
    X("W_BUERE_NOB", L"Bürgerhaus gehoben, Ecke")              \
    X("W_BUERF_NOB", L"Bürgerhaus gehoben, Reihenende")        \
    X("W_BUER_USA", L"Bürgerhaus USA")                         \
    X("W_BUERE_USA", L"Bürgerhaus USA, Ecke")                  \
    X("W_BUERF_USA", L"Bürgerhaus USA, Reihenende")            \
    X("W_ALT_A", L"Altbau A")                                  \
    X("W_ALT_B", L"Altbau B")                                  \
    X("W_ALT_C", L"Altbau C")                                  \
    X("W_ALT_D", L"Altbau D")                                  \
    X("W_ALT_E", L"Altbau E")                                  \
    X("W_FERNOST_A", L"Haus Fernost A")                        \
    X("W_FERNOST_B", L"Haus Fernost B")                        \
    X("W_FERNOST_C", L"Haus Fernost C")                        \
    X("W_HOCH_A", L"Hochhaus A")                               \
    X("W_HOCH_B", L"Hochhaus B")                               \
    X("W_HOCH_C", L"Hochhaus C")                               \
    X("W_HOCH_D", L"Hochhaus D")                               \
    X("W_KLASS_A", L"Backsteinhaus A")                         \
    X("W_KLASS_B", L"Backsteinhaus B")                         \
    X("W_KLASS_C", L"Backsteinhaus C")                         \
    X("W_KLASS_D", L"Backsteinhaus D")                         \
    X("W_MODERN_A", L"Modernes Haus A")                        \
    X("W_MODERN_B", L"Modernes Haus B")                        \
    X("W_MODERN_C", L"Modernes Haus C")                        \
    X("W_MODERN_D", L"Modernes Haus D")                        \
    X("B_ALLEE_A", L"Alleebaum A")                             \
    X("B_ALLEE_B", L"Alleebaum B")                             \
    X("B_ALLEE_C", L"Alleebaum C")                             \
    X("B_ALLEE_D", L"Alleebaum D")                             \
    X("B_ALLEE_E", L"Alleebaum E")                             \
    X("B_BIRKE_A", L"Birke A")                                 \
    X("B_BIRKE_B", L"Birke B")                                 \
    X("B_BIRKE_C", L"Birke C")                                 \
    X("B_BIRKE_D", L"Birke D")                                 \
    X("B_BUSCH_A", L"Busch A")                                 \
    X("B_BUSCH_B", L"Busch B")                                 \
    X("B_BUSCH_WB_A", L"Brauner Busch A")                      \
    X("B_BUSCH_WB_B", L"Brauner Busch B")                      \
    X("B_BUSCH_WB_C", L"Brauner Busch C")                      \
    X("B_BUSCH_WB_D", L"Brauner Busch D")                      \
    X("B_LAUB_A", L"Laubbaum A")                               \
    X("B_LAUB_B", L"Laubbaum B")                               \
    X("B_LAUB_C", L"Laubbaum C")                               \
    X("B_LAUB_KL_A", L"Kleiner Laubbaum A")                    \
    X("B_LAUB_KL_B", L"Kleiner Laubbaum B")                    \
    X("B_LAUB_KL_C", L"Kleiner Laubbaum C")                    \
    X("B_LAUB_KL_D", L"Kleiner Laubbaum D")                    \
    X("B_LAUB_KL_E", L"Kleiner Laubbaum E")                    \
    X("B_PALME_A", L"Palme A")                                 \
    X("B_PALME_B", L"Palme B")                                 \
    X("B_PALME_C", L"Palme C")                                 \
    X("B_PALME_D", L"Palme D")                                 \
    X("B_TANNE_A", L"Tanne A")                                 \
    X("B_TANNE_B", L"Tanne B")                                 \
    X("B_TANNE_C", L"Tanne C")                                 \
    X("B_TANNE_D", L"Tanne D")                                 \
    X("B_TRWEID_A", L"Trauerweide A")                          \
    X("B_TRWEID_B", L"Trauerweide B")                          \
    X("B_TRWEID_C", L"Trauerweide C")                          \
    X("BRUNNEN_A", L"Brunnen A")                               \
    X("BRUNNEN_B", L"Brunnen B")                               \
    X("BRUNNEN_C", L"Brunnen C")                               \
    X("AMPEL01", L"Ampel 1")                                   \
    X("AMPEL02", L"Ampel 2")                                   \
    X("AMPEL03", L"Ampel 3")                                   \
    X("AMPEL04", L"Ampel 4")                                   \
    X("AMPEL05", L"Ampel 5")                                   \
    X("AMPEL06", L"Ampel 6")                                   \
    X("AMPEL07", L"Ampel 7")                                   \
    X("AMPEL04L", L"Ampel 4, links")                           \
    X("LATERNEGR00", L"Große Laterne 1")                       \
    X("LATERNEGR01", L"Große Laterne 2")                       \
    X("LATERNEGR02", L"Große Laterne 3")                       \
    X("LATERNEKL03", L"Kleine Laterne 1")                      \
    X("LATERNEKL04", L"Kleine Laterne 2")                      \
    X("S_BERLIN", L"Brandenburger Tor")                        \
    X("S_BIGBEN", L"Big Ben")                                  \
    X("S_MADRID", L"Puerta de Alcalá")                         \
    X("S_MOSKAU", L"Basilius-Kathedrale")                      \
    X("S_NEWYORK", L"Chrysler Building")                       \
    X("S_PARIS", L"Eiffelturm")                                \
    X("S_RIO", L"Zuckerhut")                                   \
    X("S_ROM", L"Kolosseum")                                   \
    X("S_SYDNEY", L"Opernhaus Sydney")                         \
    X("S_TOKIO", L"Tokyo Tower")                               \
    X("S_BAUSTELLE_L", L"Schild Baustelle, links")             \
    X("S_BAUSTELLE_R", L"Schild Baustelle, rechts")            \
    X("S_BUSH_L", L"Schild Bushaltestelle, links")             \
    X("S_BUSH_R", L"Schild Bushaltestelle, rechts")            \
    X("S_EINBAHN_L", L"Schild Einbahnstraße, links")           \
    X("S_EINBAHN_R", L"Schild Einbahnstraße, rechts")          \
    X("S_ENDE30_L", L"Schild Ende Tempo 30, links")            \
    X("S_ENDE30_R", L"Schild Ende Tempo 30, rechts")           \
    X("S_FUSSGANG_L", L"Schild Fußgänger, links")              \
    X("S_FUSSGANG_R", L"Schild Fußgänger, rechts")             \
    X("S_PARKEN_L", L"Schild Parkplatz, links")                \
    X("S_PARKEN_R", L"Schild Parkplatz, rechts")               \
    X("S_PARKVERB_L", L"Schild Parkverbot, links")             \
    X("S_PARKVERB_R", L"Schild Parkverbot, rechts")            \
    X("S_RECHTSAB_L", L"Schild Rechts abbiegen, links")        \
    X("S_RECHTSAB_R", L"Schild Rechts abbiegen, rechts")       \
    X("S_VORFAHRTACHTEN_L", L"Schild Vorfahrt achten, links")  \
    X("S_VORFAHRTACHTEN_R", L"Schild Vorfahrt achten, rechts") \
    X("S_VORFAHRT_L", L"Schild Vorfahrt, links")               \
    X("S_VORFAHRT_R", L"Schild Vorfahrt, rechts")              \
    X("S_WEGWEISER_L", L"Wegweiser, links")                    \
    X("S_WEGWEISER_R", L"Wegweiser, rechts")                   \
    X("S_ZEBRA_L", L"Schild Zebrastreifen, links")             \
    X("S_ZEBRA_R", L"Schild Zebrastreifen, rechts")            \
    X("BAUZELT", L"Bauzelt")                                   \
    X("BAU_ABSPERR01", L"Absperrung 1")                        \
    X("BAU_ABSPERR02", L"Absperrung 2")                        \
    X("BAU_LICHT", L"Warnleuchte")                             \
    X("BAU_WARNMARK", L"Warnbake")                             \
    X("BLINKI", L"Glitzern auf dem Wasser")                    \
    X("BRIEFKASTEN1", L"Briefkasten, gelb")                    \
    X("BRIEFKASTEN2", L"Briefkasten, blau")                    \
    X("CONTAINER", L"Altglascontainer")                        \
    X("FASS_A", L"Fass")                                       \
    X("FASS_B", L"Fässer")                                     \
    X("HYDRANT", L"Hydrant")                                   \
    X("LITFASS", L"Litfaßsäule")                               \
    X("MUELLEIMER", L"Mülleimer")                              \
    X("MUELLSACK", L"Müllsack")                                \
    X("MUELLTONNE", L"Mülltonne")                              \
    X("PARKUHR", L"Parkuhr")                                   \
    X("REIFENSTAPEL", L"Reifenstapel")                         \
    X("SCHROTTAUTO", L"Schrottauto")                           \
    X("SCHUTTCONTAINER", L"Schuttcontainer")                   \
    X("STROMKASTEN", L"Stromkasten")                           \
    X("TELE_DEU", L"Telefonzelle Deutschland")                 \
    X("TELE_ENGL", L"Telefonzelle England")                    \
    X("TELE_FRANZ", L"Telefonzelle Frankreich")                \
    X("WERBETAFEL", L"Werbetafel")                             \
    X("ZEITUNGSKASTEN", L"Zeitungskasten")                     \
    X("BAUMGITTER", L"Baumgitter")                             \
    X("KARUSSEL", L"Karussell")                                \
    X("KLETTERHAUS", L"Kletterhaus")                           \
    X("PARKBANK", L"Parkbank")                                 \
    X("PAVILLION", L"Säulenpavillon")                          \
    X("RUTSCHE", L"Rutsche")                                   \
    X("SANDKASTEN", L"Sandkasten")                             \
    X("SCHAUKEL", L"Schaukel")                                 \
    X("PADDELBOOT", L"Paddelboot")                             \
    X("STEG", L"Bootssteg")                                    \
    X("MADONNA", L"Madonna")                                   \
    X("RUINESAEULE", L"Säulenruine")                           \
    X("RUINESOCKEL", L"Verfallene Statue")                     \
    X("SIEGESSAEULE", L"Siegessäule")                          \
    X("STATUELOEWE", L"Löwenstatue")                           \
    X("STATUE_", L"Statue")                                    \
    X("ZEUS", L"Zeusstatue")                                   \
    X("RUINEMAUERECK", L"Mauerruine, Ecke")                    \
    X("RUINEMAUER", L"Mauerruine")                             \
    X("POLLERECK", L"Poller mit Kette, Ecke")                  \
    X("POLLER", L"Poller mit Kette")                           \
    X("ZAUN01", L"Lattenzaun")                                 \
    X("ZAUN01ECK", L"Lattenzaun, Ecke")                        \
    X("ZAUN02", L"Bretterzaun")                                \
    X("ZAUN02ECK", L"Bretterzaun, Ecke")                       \
    X("ZAUN03", L"Hecke")                                      \
    X("ZAUN03ECK", L"Hecke, Ecke")                             \
    X("KIOSK", L"Kiosk")                                       \
    X("KMAUER", L"Kremlmauer")

#define ED_SUB_ALL L"Alle"
#define ED_SUB_COUNT L"%ls (%d)"
#define ED_SUB_RESTAURANTS L"Leere Filialen"
#define ED_SUB_STOREHOUSES L"Leere Lager"
#define ED_SUB_SUPPLIERS L"Lieferanten"
#define ED_SUB_WORK L"Bank, Büro, Fabrik"
#define ED_SUB_EDUCATION L"Schule, Universität"
#define ED_SUB_SHOPS L"Kaufhaus, Hotel"
#define ED_SUB_LEISURE L"Freizeit, Kirche"
#define ED_SUB_AUTHORITIES L"Rathaus, Polizei, Gefängnis"
#define ED_SUB_TRANSPORT L"Bahnhof, U-Bahn"
#define ED_SUB_HARBOUR L"Hafen"
#define ED_SUB_GERMANY L"Deutschland"
#define ED_SUB_FRANCE L"Frankreich"
#define ED_SUB_ITALY L"Italien"
#define ED_SUB_NOBLE L"Europa, gehoben"
#define ED_SUB_USA L"USA"
#define ED_SUB_FAR_EAST L"Fernost"
#define ED_SUB_OLD L"Altbauten"
#define ED_SUB_BRICK L"Backsteinhäuser"
#define ED_SUB_MODERN L"Moderne Häuser"
#define ED_SUB_TOWERS L"Hochhäuser"
#define ED_SUB_BROADLEAF L"Laubbäume"
#define ED_SUB_AVENUE L"Alleebäume"
#define ED_SUB_BIRCHES L"Birken"
#define ED_SUB_WILLOWS L"Trauerweiden"
#define ED_SUB_FIRS L"Tannen"
#define ED_SUB_PALMS L"Palmen"
#define ED_SUB_BUSHES L"Büsche"
#define ED_SUB_TRAFFIC_LIGHTS L"Ampeln"
#define ED_SUB_TALL_LAMPS L"Große Laternen"
#define ED_SUB_SMALL_LAMPS L"Kleine Laternen"
#define ED_SUB_RIGHT_OF_WAY L"Vorfahrt, Fahrtrichtung"
#define ED_SUB_PARKING L"Parken"
#define ED_SUB_PEDESTRIANS L"Fußgänger, Bushaltestelle"
#define ED_SUB_DIRECTIONS L"Wegweiser, Baustelle"
#define ED_SUB_PARK L"Park, Spielplatz"
#define ED_SUB_STATUES L"Brunnen, Statuen"
#define ED_SUB_FENCES L"Zäune, Hecken, Poller"
#define ED_SUB_KREMLIN L"Kremlmauer"
#define ED_SUB_RUINS L"Ruinen"
#define ED_SUB_ADVERTS L"Werbung, Kioske"
#define ED_SUB_STREET L"Telefon, Post, Straße"
#define ED_SUB_BUILDING_SITE L"Baustelle"
#define ED_SUB_RUBBISH L"Müll, Schrott"
#define ED_SUB_WATER L"Am Wasser"
#define ED_GROUP_FUNCTION L"Gebäude mit Funktion"
#define ED_GROUP_HOMES L"Wohnhäuser"
#define ED_GROUP_PLANTS L"Bäume und Büsche"
#define ED_GROUP_LIGHTS L"Laternen und Ampeln"
#define ED_GROUP_SIGHTS L"Sehenswürdigkeiten"
#define ED_GROUP_SIGNS L"Schilder"
#define ED_GROUP_OTHER L"Sonstiges"
#define ED_GROUP_ALL L"Alle Objekte"
#define ED_SEARCH L"Suchen"
#define ED_HELP_FOOTPATHS                                                                        \
    L"Klicken Sie Punkt für Punkt, wo die Leute gehen sollen. Rechtsklick beendet den Weg.\n\n" \
    L"Auf einer Linie: erster Klick wählt sie aus, zweiter Klick zweigt ab.\n\n"                \
    L"Punkte ziehen: verschieben\nRahmen ziehen: mehrere wählen\nEntf: löschen\nG: Gebäude zeigen"
#define ED_HELP_LANES                                                                   \
    L"Klicken Sie Punkt für Punkt in Fahrtrichtung. Rechtsklick beendet die Spur.\n\n" \
    L"Auf einer Linie: erster Klick wählt sie aus, zweiter Klick zweigt ab.\n\n"       \
    L"Punkte ziehen: verschieben\nRahmen ziehen: mehrere wählen\nR: Richtung umkehren\nEntf: löschen\nG: Gebäude zeigen"
#define ED_HELP_CROSSINGS                                                                                           \
    L"Klicken oder ziehen: Zebrastreifen setzen oder entfernen. Hier warten Autos und Fußgänger aufeinander.\n\n" \
    L"Auf Straßen ändert sich das Bild mit."
#define ED_HELP_GROUND                                                                           \
    L"Ziehen Sie eine Fläche auf. Bordsteine, Ecken und Mittellinien entstehen von selbst.\n\n" \
    L"Damit Autos und Leute sich dort bewegen, zeichnen Sie Fahrspuren und Gehwege.\n\n"         \
    L"G: Gebäude zeigen"
#define ED_HELP_COPY                                                                                             \
    L"Ziehen Sie eine Fläche auf und klicken Sie dann, wo sie hin soll. Rechtsklick: neue Fläche wählen.\n\n" \
    L"So kommen auch Brücken, Wasser und Schatten auf die Karte."
/* Extended check. */
#define ED_MENU_REPORT L"&Erweiterte Prüfung …\tF8"
#define ED_REPORT_BUTTON L"Mehr …"
#define ED_REPORT_TITLE L"Erweiterte Prüfung"
#define ED_REPORT_HINT                                                                                                     \
    L"Üblich: Bereich der zehn Originalstädte ohne die beiden Ausreißer. Doppelklick: auf der Karte oder in der Liste " \
    L"zeigen."
#define ED_REPORT_SUMMARY L"%d fehlende Pflichtpunkte   %d zu wenig oder zu prüfen   %d mehr als üblich   %d in Ordnung"
#define ED_REPORT_REQUIRED L"PFLICHT"
#define ED_REPORT_REQUIRED_MEANING L"Ohne das stürzt das Spiel ab oder hängt"
#define ED_REPORT_OPTIONAL L"OPTIONAL"
#define ED_REPORT_OPTIONAL_MEANING L"Nötig für ein vollständiges Spiel"
#define ED_REPORT_RECOMMENDED L"EMPFEHLUNGEN"
#define ED_REPORT_RECOMMENDED_MEANING L"Damit die Stadt wie die Originale wirkt"
#define ED_REPORT_RANGE L"%d bis %d"
#define ED_REPORT_CARS L"Platz für Autos"
#define ED_REPORT_NO_FOOTPATH L"Gebäude ohne Gehweg"
#define ED_REPORT_NO_CROSSING L"Straße ohne Zebrastreifen"
#define ED_REPORT_DEAD_ENDS L"Sackgassen, lose Punkte"
#define ED_REPORT_TRAPS L"Spuren ohne Rückweg"
#define ED_REPORT_OVERLAPS L"Überlappende Gebäude"
#define ED_REPORT_PARTS L"Getrennte Wege und Spuren"
#define ED_COLUMN_WHAT L"Was"
#define ED_COLUMN_COUNT L"Vorhanden"
#define ED_COLUMN_USUAL L"Üblich"
#define ED_COLUMN_RATING L"Bewertung"
#define ED_COLUMN_PURPOSE L"Wozu"
#define ED_RATING_GOOD L"gut"
#define ED_RATING_FAIR L"noch gut"
#define ED_RATING_FEW L"weniger als üblich"
#define ED_RATING_MANY L"mehr als üblich"
#define ED_RATING_MISSING L"fehlt"
#define ED_RATING_CHECK L"bitte prüfen"
#define ED_RATING_CRASH L"zu wenig: Absturz"
#define ED_MEASURE_ADVERTS L"Werbeflächen"
#define ED_MEASURE_DOCKS L"Hafengebäude"
#define ED_MEASURE_LANES L"Fahrspuren (Felder)"
#define ED_MEASURE_FOOTPATHS L"Gehwege (Felder)"
#define ED_MEASURE_CROSSINGS L"Zebrastreifen (Felder)"
#define ED_FOR_HOME L"Hier wohnen die Einwohner, nachts sind sie zu Hause"
#define ED_FOR_HOTEL L"Hier wohnen die Touristen"
#define ED_FOR_CITY_HALL L"Bürgermeister, Ämter und Einstellen von Personal"
#define ED_FOR_PRISON L"Kuriere, Schläger und Gangster anheuern"
#define ED_FOR_STATION L"Einwohner reisen ab und kommen an"
#define ED_FOR_STADIUM L"Veranstaltungen locken viele Leute an"
#define ED_FOR_SHOP L"Einkaufen; Zutaten für Filialen ohne Lager"
#define ED_FOR_SCHOOL L"Vormittags Kids und Teens"
#define ED_FOR_UNIVERSITY L"Studenten, vormittags bis abends"
#define ED_FOR_OFFICE L"Yuppies und Bonzen bei der Arbeit"
#define ED_FOR_FACTORY L"Prolls bei der Arbeit"
#define ED_FOR_BANK L"Yuppies, Bonzen und Grufties, bis mittags"
#define ED_FOR_CINEMA L"Abends für fast alle Gruppen"
#define ED_FOR_PUB L"Abends und nachts viel Betrieb"
#define ED_FOR_OPERA L"Yuppies, Bonzen und Touristen"
#define ED_FOR_RESTAURANT L"Mieten statt teuer selbst bauen"
#define ED_FOR_SUPPLIER L"Günstige Zutaten für Lagerhäuser"
#define ED_FOR_STOREHOUSE L"Mieten; nötig für Lieferanten"
#define ED_FOR_SIGHT L"Ziel für Touristen, Studenten und Grufties"
#define ED_FOR_CHURCH L"Ziel für Kids, Grufties und Touristen"
#define ED_FOR_PARK L"Ziel für fast alle, außer Bonzen"
#define ED_FOR_PLAYGROUND L"Ziel für Kids"
#define ED_FOR_SUBWAY L"Fußgänger kommen schneller durch die Stadt"
#define ED_FOR_ADVERTS L"Litfaßsäulen und Tafeln für Plakatwerbung"
#define ED_FOR_DOCKS L"Arbeitsplatz für Prolls, nur mit Wasser sinnvoll"
#define ED_FOR_LANES L"Alle Felder mit Fahrspur"
#define ED_FOR_FOOTPATHS L"Alle Felder mit Gehweg"
#define ED_FOR_CROSSINGS L"Alle Felder mit Zebrastreifen"
#define ED_FOR_CARS L"So viele Autos setzt das Spiel beim Start"
#define ED_FOR_NO_FOOTPATH L"Jedes Gebäude braucht einen Gehweg in der Nähe"
#define ED_FOR_NO_CROSSING L"Hier achten Autos und Leute nicht aufeinander"
#define ED_FOR_DEAD_ENDS L"Hier bleiben Autos oder Leute stecken"
#define ED_FOR_OVERLAPS L"In den Originalstädten kommt das nie vor"
#define ED_FOR_PARTS L"Von hier kommt man nicht in den Rest der Stadt"

#define ED_PROBLEMS_NONE L"Alles in Ordnung"
#define ED_PROBLEMS L"%d Pflicht, %d optional"
#define ED_PROBLEMS_REQUIRED L"PFLICHT (sonst Absturz)"
#define ED_PROBLEMS_OPTIONAL L"OPTIONAL (für ein volles Spiel)"
#define ED_PROBLEM_FEW_LANES L"Fahrspuren: für %d von 100 Autos"
#define ED_PROBLEM_MISSING L"Es fehlt: %ls"
#define ED_PROBLEM_TOO_FEW L"%ls: %d von %d"
#define ED_PROBLEM_NO_CROSSING L"Straße ohne Zebrastreifen (%d Felder)"
#define ED_KIND_HOMES L"Wohnhäuser"
#define ED_KIND_HOME L"Wohnhaus"
#define ED_KIND_HOTEL L"Hotel"
#define ED_KIND_CITY_HALL L"Rathaus"
#define ED_KIND_PRISON L"Gefängnis"
#define ED_KIND_STATION L"Bahnhof"
#define ED_KIND_STADIUM L"Stadion"
#define ED_KIND_SHOP L"Kaufhaus"
#define ED_KIND_SCHOOL L"Schule"
#define ED_KIND_UNIVERSITY L"Universität"
#define ED_KIND_OFFICE L"Bürohaus"
#define ED_KIND_FACTORY L"Fabrik"
#define ED_KIND_BANK L"Bank"
#define ED_KIND_CINEMA L"Kino"
#define ED_KIND_PUB L"Kneipe"
#define ED_KIND_OPERA L"Oper"
#define ED_KIND_RESTAURANT L"leere Filiale"
#define ED_KIND_SUPPLIER L"Lieferanten"
#define ED_KIND_STOREHOUSE L"leeres Lagerhaus"
#define ED_KIND_SIGHT L"Sehenswürdigkeit"
#define ED_KIND_CHURCH L"Kirche"
#define ED_KIND_PARK L"Park (Pavillon)"
#define ED_KIND_PLAYGROUND L"Spielplatz (Kletterhaus)"
#define ED_KIND_SUBWAY L"U-Bahn-Stationen"
#define ED_PROBLEM_NO_FOOTPATH L"Kein Gehweg bei %ls"
#define ED_PROBLEM_OVERLAP L"Überlappung mit %ls"
#define ED_PROBLEM_DEAD_END L"Sackgasse für Autos"
#define ED_PROBLEM_LONELY L"Einzelner Punkt ohne Weg"
#define ED_PROBLEM_TRAP L"Autos kommen hier nicht mehr heraus"
#define ED_PROBLEM_SEPARATE_PATH L"Getrennter Gehweg (%d Punkte)"
#define ED_PROBLEM_SEPARATE_LANE L"Getrennte Fahrspur (%d Punkte)"
#define ED_SEVERE                                                                                                  \
    L"Mit dieser Karte stürzt das Spiel ab oder bleibt hängen, manchmal erst nach ein paar Spieltagen:\n\n%ls\n" \
    L"Gespeichert ist sie trotzdem. Mod-Kit starten?"
#define ED_SAVED_SEVERE                                                                                               \
    L"Gespeichert. Mit dieser Karte stürzt das Spiel aber noch ab oder bleibt hängen, manchmal erst nach ein paar " \
    L"Spieltagen:\n\n%ls"
#define ED_HINT_SELECT \
    L"Klicken: auswählen   Ziehen: verschieben   P: Pipette   Rechte Maustaste: Karte bewegen   Mausrad: Zoom"
#define ED_HINT_PATH L"Klicken: Punkt setzen oder auswählen   Rechtsklick: fertig   Rechts ziehen: Karte bewegen"
#define ED_HINT_GROUND L"Ziehen: Fläche malen   Rechts ziehen: Karte bewegen   Mausrad: Zoom"
#define ED_HINT_COPY L"Ziehen: Fläche wählen   Klicken: einsetzen   Rechtsklick: andere Fläche"
#define ED_STATUS_SIZE L"%d x %d Felder"
#define ED_HINT_CROSSING L"Klicken oder ziehen: Zebrastreifen setzen oder entfernen"
#define ED_HINT_PLACE L"Klicken: %ls setzen   R: drehen   Esc: fertig"
#define ED_STATUS_OBJECT L"%ls (%ls)"
#define ED_STATUS_CELL L"Feld %d, %d   %ls"
#define ED_STATUS_OVERLAP L"Überlappt mit %ls"
#define ED_STATUS_OCCUPIED L"Hier ist schon etwas."
#define ED_STATUS_SAVED L"Gespeichert: levels\\%hs.iso"
#define ED_STATUS_SELECTED L"%d ausgewählt"

/* Names of the citizens. */
#define ED_MENU_PEOPLE L"&Namen der Einwohner …"
#define ED_PEOPLE_TITLE L"Namen der Einwohner"
#define ED_PEOPLE_FEMALE L"Vornamen, weiblich"
#define ED_PEOPLE_MALE L"Vornamen, männlich"
#define ED_PEOPLE_FAMILY L"Nachnamen"
#define ED_PEOPLE_HINT                                                                                                        \
    L"Ein Name pro Zeile, höchstens 7 Buchstaben wie in den Originalstädten. Das Spiel setzt Vor- und Nachnamen zufällig " \
    L"zusammen."
#define ED_PEOPLE_RESET L"Namen der Vorlage einsetzen"
#define ED_PEOPLE_EMPTY L"Die Liste „%ls“ ist leer. Das Spiel braucht mindestens einen Namen."
#define ED_PEOPLE_TOO_LONG L"„%ls“ ist zu lang. Höchstens %d Buchstaben sind möglich."
#define ED_PEOPLE_BAD_LETTER L"„%ls“ enthält ein Zeichen, das das Spiel nicht darstellen kann."
#define ED_PEOPLE_WRITE_FAILED L"Die Namen konnten nicht gespeichert werden."
#define ED_PEOPLE_READ_FAILED L"Die Namen der Vorlage konnten nicht gelesen werden."

/* Earlier versions and unsaved changes. */
#define ED_MENU_VERSIONS L"&Frühere Version …"
#define ED_VERSIONS_TITLE L"Frühere Versionen"
#define ED_VERSIONS_NONE L"Von diesem Level gibt es noch keine früheren Versionen. Sie entstehen beim Speichern."
#define ED_VERSIONS_HINT                                                                                                   \
    L"Der jetzige Stand wird vorher ebenfalls gesichert, du kannst also wieder zurück. Aufgehoben werden die letzten 10 " \
    L"Versionen und zwei Wochen lang die letzte jedes Tages."
#define ED_VERSION_ENTRY L"%.2ls.%.2ls.%.4ls, %.2ls:%.2ls Uhr   %ls"
#define ED_VERSION_NO_PICTURE L"keine Vorschau"
#define ED_VERSION_RESTORE L"Zurückholen"
#define ED_VERSION_FAILED L"Diese Version konnte nicht zurückgeholt werden."
#define ED_BACKUP_FAILED \
    L"Der bisherige Stand konnte nicht gesichert werden. Ist die Festplatte voll?\n\nTrotzdem speichern?"
#define ED_RECOVER                                                                                                   \
    L"Der Editor wurde beim letzten Mal nicht normal beendet. Von „%ls“ gibt es ungespeicherte Änderungen vom " \
    L"%02d.%02d.%04d, %02d:%02d Uhr.\n\nWiederherstellen?"
#define ED_RECOVER_FAILED L"Die ungespeicherten Änderungen konnten nicht gelesen werden."
#define ED_AUTOSAVE_FAILED L"Schutz vor Abstürzen: Die Änderungen konnten nicht zwischengespeichert werden."

/* Settings of a level. */
#define ED_MENU_SETTINGS L"Level-&Einstellungen …\tF9"
#define ED_SETTINGS_TITLE L"Level-Einstellungen"
#define ED_SET_TAKE_FROM L"Werte übernehmen von"
#define ED_SET_TAKE L"Übernehmen"
#define ED_SET_ORIGINALS L"Originale"
#define ED_SET_ECONOMY L"WIRTSCHAFT"
#define ED_SET_CLIMATE L"KLIMA (Grad)"
#define ED_SET_CITIZENS L"BEVÖLKERUNG"
#define ED_SET_SHARE L"Anteil in %"
#define ED_SET_VISITORS L"Stadionbesucher"
#define ED_SET_TASTE L"LIEBLINGSZUTATEN"
#define ED_SET_RENTS L"Mieten"
#define ED_SET_PATIENCE L"Geduld"
#define ED_SET_PRICES L"Kaufpreise"
#define ED_SET_INCOME L"Einkommen"
#define ED_SET_QUALITY L"Qualität"
#define ED_SET_COMFORT L"Komfort"
#define ED_SPRING L"Frühling"
#define ED_SUMMER L"Sommer"
#define ED_AUTUMN L"Herbst"
#define ED_WINTER L"Winter"
#define ED_KIDS L"Kids"
#define ED_TEENS L"Teens"
#define ED_STUDENTS L"Studenten"
#define ED_WORKERS L"Prolls"
#define ED_YUPPIES L"Yuppies"
#define ED_RICH L"Bonzen"
#define ED_SENIORS L"Grufties"
#define ED_TOURISTS L"Touristen"
#define ED_VEGETABLES L"Gemüse"
#define ED_MEAT L"Fleisch"
#define ED_FISH L"Fisch"
#define ED_FRUIT L"Obst"
#define ED_CHEESE L"Käse"
#define ED_SPICES L"Gewürze"
#define ED_SET_LIKES L"beliebt"
#define ED_SET_NEUTRAL L"neutral"
#define ED_SET_DISLIKES L"unbeliebt"
#define ED_SET_SUM L"Summe: %d %%"
#define ED_SET_SAVE L"Speichern"
#define ED_SET_HINT                                                                                                     \
    L"Bei der Wirtschaft ist 50 normal. Einwohnerzahl, Startgeld, Gegner, Schwierigkeit und Ziele stellst du im Spiel " \
    L"selbst ein, wenn du ein freies Spiel startest."
#define ED_SET_BAD_NUMBER L"Bitte eine Zahl von %d bis %d eingeben."
#define ED_SET_BAD_SUM L"Die Anteile der Bevölkerung ergeben zusammen %d %%. Es sollten etwa 100 %% sein."
#define ED_SET_WRITE_FAILED L"Die Einstellungen konnten nicht gespeichert werden."
#define ED_SET_READ_FAILED L"Die Einstellungen konnten nicht gelesen werden."

#define ED_NEW_TITLE L"Neues Level"
#define ED_NEW_BASE L"Vorlage (Aussehen und Einstellungen)"
#define ED_NEW_EMPTY L"Leer anfangen: ohne Gebäude, Straßen und Wege"
#define ED_NEW_NAME L"Name im Spiel"
#define ED_OK L"Anlegen"
#define ED_CANCEL L"Abbrechen"
#define ED_NEW_BAD_NAME L"Bitte einen Namen ohne Anführungszeichen eingeben."
#define ED_ASK_SAVE L"Änderungen an \"%ls\" speichern?"

/* Shown by the game, which addresses the player formally and uses code page 1252. Number of people, sum in dollars. */
#define TRAINING_CURE "Möchten Sie %d Mitarbeiter für zusammen %s $ heilen?"
#define TRAINING_CURE_PARTIAL "Das Geld reicht nur für %d von %d Mitarbeitern. Möchten Sie diese für zusammen %s $ heilen?"
#define TRAINING_CURE_NOBODY "Zur Zeit kann hier niemand zur Kur. Alle sind bei 100 % oder werden gerade ausgebildet."
#define TRAINING_SPEED "Möchten Sie %d Mitarbeiter für zusammen %s $ in Geschwindigkeit ausbilden?"
#define TRAINING_SPEED_PARTIAL \
    "Das Geld reicht nur für %d von %d Mitarbeitern. Möchten Sie diese für zusammen %s $ in Geschwindigkeit ausbilden?"
#define TRAINING_SPEED_NOBODY \
    "Zur Zeit kann hier niemand in Geschwindigkeit ausgebildet werden. Alle sind bei 100 % oder schon in Ausbildung."
#define TRAINING_SKILL "Möchten Sie %d Mitarbeiter für zusammen %s $ in ihrem Beruf ausbilden?"
#define TRAINING_SKILL_PARTIAL \
    "Das Geld reicht nur für %d von %d Mitarbeitern. Möchten Sie diese für zusammen %s $ in ihrem Beruf ausbilden?"
#define TRAINING_SKILL_NOBODY                                                                                       \
    "Zur Zeit kann hier niemand in seinem Beruf ausgebildet werden. Alle sind bei 100 %, schon in Ausbildung oder " \
    "Laufburschen."
#define TRAINING_HEADQUARTERS "Sie brauchen ein Hauptquartier Level 2, um Personal auszubilden!"
#define TRAINING_NO_STAFF "Diese Filiale hat noch kein Personal."
#define TRAINING_NO_MONEY "Sie haben nicht mehr so viel Geld!"

/* The page with the ratings by the guests. Each group has two lines, and there is no room
   for more. A line holds about 20 letters. */
#define GUESTS_TITLE "Gästebewertung"
#define GUESTS_KIDS "KIDS"
#define GUESTS_TEENS "TEENS"
#define GUESTS_STUDENTS "STUDIES"
#define GUESTS_WORKERS "PROLLS"
#define GUESTS_YUPPIES "YUPPIES"
#define GUESTS_RICH "BONZEN"
#define GUESTS_SENIORS "GRUFTIES"
#define GUESTS_TOURISTS "TOURISTEN"
#define GUESTS_CONTENT "zufrieden"
#define GUESTS_NO_STAFF "kein Personal"
#define GUESTS_SKILL "Können: %d statt %d"
#define GUESTS_SPEED "Tempo: %d statt %d"
#define GUESTS_MOTIVATION "Motivation nur %d"
#define GUESTS_HEALTH "Gesundheit nur %d"
#define GUESTS_AGE "Alter: %d statt %d"
#define GUESTS_PEOPLE "Personal: %d statt %d"
#define GUESTS_GUARDS "zu viele Wachen"
#define GUESTS_ATTACKS "Anschläge"
#define GUESTS_STYLE "Stil: lieber %s"
#define GUESTS_PLAIN "einfach"
#define GUESTS_MODERN "modern"
#define GUESTS_RUSTIC "rustikal"
#define GUESTS_NOBLE "edel"
#define GUESTS_MATCHING "Möbel passen nicht"
#define GUESTS_ONE_STYLE "Stile gemischt"
#define GUESTS_WORN "Möbel abgenutzt"
#define GUESTS_EVEN "Möbel ungleichmäßig"
#define GUESTS_DECORATION "zu wenig Deko"
#define GUESTS_EMPTY "Raum zu leer"
#define GUESTS_FULL "Raum zu voll"
#define GUESTS_SPACE "zu eng an den Tischen"
#define GUESTS_CHAIRS "Stühle pro Tisch: bis %d"
#define GUESTS_NO_MUSIC "keine Musik"
#define GUESTS_MUSIC "falsche Musik"
#define GUESTS_MORE_EXTRAS "zu wenig Extras"
#define GUESTS_FEWER_EXTRAS "zu viele Extras"
#define GUESTS_PRICE "Preis: %d $ zu hoch"
#define GUESTS_RECIPES "Rezepte: %d statt %d"
#define GUESTS_TASTE "Rezepte unpassend"
#define GUESTS_PUNKS "Punks"
#define GUESTS_VERMIN "Ungeziefer"

/* The page with the advice for a recipe, with the same room. */
#define RECIPE_TITLE "Rezeptberater"
#define RECIPE_CONTENT "gelungen"
#define RECIPE_FEW_PIECES "mind. %d Stücke"
#define RECIPE_SPREAD "gleichmäßig belegen"
#define RECIPE_SYMMETRY "symmetrisch belegen"
#define RECIPE_TURN "Stücke gegendrehen"
#define RECIPE_MORE_THAN "mehr als %d g"
#define RECIPE_AT_MOST "höchstens %d g"
#define RECIPE_KNOWN "einzigartiger"
#define RECIPE_FINER "feinere Zutaten"
#define RECIPE_UNUSUAL "Ausgefalleneres"
#define RECIPE_USUAL "Gewöhnlicheres"
#define RECIPE_SMALLER "kleinere Stücke"
#define RECIPE_LARGER "größere Stücke"
#define RECIPE_LESS "weniger %s"
#define RECIPE_MORE "mehr %s"
#define RECIPE_WITHOUT "ohne %.15s"
#define RECIPE_WITH "dazu %.15s"
#define RECIPE_VEGETABLES "Gemüse"
#define RECIPE_CHEESE "Käse"
#define RECIPE_MEAT "Fleisch"
#define RECIPE_FISH "Fisch"
#define RECIPE_FRUIT "Obst"
#define RECIPE_SPICES "Gewürze"

#endif
