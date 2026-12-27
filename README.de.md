# 🍕 Pizza Connection 2 – Mod-Kit & Mapeditor

[English](README.md) · **Deutsch**

[![Spielversion: Deutsch 1.004 (GOG)](https://img.shields.io/badge/Spiel-Deutsch%201.004%20%28GOG%29-c0392b)](https://www.gog.com/en/game/pizza_connection_2)
![Plattform: Windows](https://img.shields.io/badge/Plattform-Windows-2d7dd2)
[![Lizenz: MIT](https://img.shields.io/badge/Lizenz-MIT-3a9d5d)](LICENSE)

**Der Pizza-Klassiker aus dem Jahr 2000 auf heutigen Computern, und dazu deine eigenen Städte.**

Dieses inoffizielle Mod-Kit bringt *Pizza Connection 2* auf breite Monitore, lässt es flüssiger laufen und ergänzt einen
Mapeditor. Ein Klick installiert alles, ein weiterer entfernt es wieder.

<p align="center">
  <img src="docs/images/modkit.png" width="560" alt="Das Fenster des Mod-Kits mit den Optionen und den Knöpfen zum Spielen und für den Mapeditor">
</p>

## Highlights

| | |
|---|---|
| 🖥️ **Für heutige Monitore** | Mehr von der Stadt sehen in 16:9 und 21:9, im Vollbild oder im Fenster |
| 🎞️ **Flüssiger und schneller** | Eine flüssige Stadtansicht und Tasten, die das Spiel beschleunigen |
| 👩‍🍳 **Weniger Klicks** | Das Personal einer ganzen Filiale auf einmal ausbilden, die Bewertung der Gäste ansehen und Rat für Rezepte bekommen |
| 🏙️ **Eigene Levels** | Deine eigenen Städte neben den originalen spielen |
| 🗺️ **Mapeditor** | Gebäude setzen, Straßen und Gehwege zeichnen, den Boden malen und die Karte prüfen lassen |
| 🛟 **Gefahrlos ausprobieren** | Keine Originaldatei geht verloren, und der Mod lässt sich jederzeit entfernen |

> **Stand:** frühe Entwicklung. Längere Spielrunden sind noch wenig getestet.

## Was du brauchst

- Windows
- Das Spiel selbst: die **deutsche Version 1.004**, wie es sie bei
  [GOG.com](https://www.gog.com/en/game/pizza_connection_2) gibt

Das Mod-Kit enthält keine Dateien des Spiels. Es erzeugt alles auf deinem Computer aus deiner eigenen Kopie.

<details>
<summary>Welche Version habe ich?</summary>

<br>

Die Nummer steht in der Datei `pizza connection ii.ver` im Spielordner. Windows zeigt bei der `pizza2.exe` 1.0.0.1 an,
das sagt nichts aus. Das Mod-Kit prüft das Programm, bevor es etwas ändert, und meldet, wenn deine Version nicht passt.

</details>

## Los geht's

1. Lade die Datei `Pizza2-Modkit-….zip` von der [Release-Seite](https://github.com/neoplay/pizza2-modkit/releases) herunter und
   entpacke sie in einen eigenen Ordner.
2. Starte `Pizza2-Modkit.exe`. Findet es das Spiel nicht von selbst, wähle den Spielordner aus.
   Möglicherweise [warnt dich Windows](#fragen) vorher.
3. Wähle deine Optionen und klicke auf **Spielen**.

Das ist alles. Beim ersten Start wird der Mod installiert, spätere Änderungen kommen auf dieselbe Weise ins Spiel. Bleib
mit der Maus auf einer Option, um zu lesen, was sie tut.

## Deine eigene Stadt bauen

<p align="center">
  <img src="docs/images/mapeditor.jpg" width="800" alt="Der Mapeditor mit einem Ausschnitt von Berlin, dem ausgewählten Brandenburger Tor und der Liste der Gebäude rechts">
</p>

Klicke im Mod-Kit auf **Mapeditor**, nimm eine der Originalstädte als Vorlage und verändere sie, oder fang ganz von vorn
an. Der Editor erinnert dich an alles, was ein funktionierendes Level braucht, von den Straßen bis zu den Lieferanten, und
sichert deine Arbeit. Der nächste Klick auf **Spielen** bringt das Level ins Spiel.

## Fragen

<details>
<summary>Windows oder mein Virenscanner warnt vor dem Mod-Kit</summary>

<br>

Die Programme sind nicht signiert, weil ein Zertifikat jedes Jahr Geld kostet. Windows kennt sie deshalb nicht und zeigt
möglicherweise „Der Computer wurde durch Windows geschützt“. Klicke auf **Weitere Informationen** und dann auf **Trotzdem
ausführen**.

Auch manche Virenscanner können misstrauisch werden, weil das Mod-Kit eine veränderte Kopie des Spielprogramms anlegt.
Genau das ist seine Aufgabe.

Lade es nur von der [Release-Seite](https://github.com/neoplay/pizza2-modkit/releases) dieses Projekts herunter. GitHub
baut die Pakete aus dem Quellcode, den du hier siehst. Bist du trotzdem unsicher, starte es nicht oder baue es selbst.

</details>

<details>
<summary>Verändert das mein Spiel?</summary>

<br>

Es kommen nur Dateien dazu. Gibt es schon eine mit demselben Namen, wird sie vorher gesichert. **Mod entfernen** löscht,
was dazugekommen ist, und stellt die gesicherten Dateien wieder her. Deine Spielstände bleiben erhalten.

</details>

<details>
<summary>Das Mod-Kit meldet fehlende Schreibrechte im Spielordner</summary>

<br>

Windows schützt Ordner wie `C:\Program Files (x86)`. Das Mod-Kit bietet an, sich als Administrator neu zu starten.

</details>

<details>
<summary>Das Spiel ist abgestürzt. Was kann ich tun?</summary>

<br>

Ist das Absturzprotokoll eingeschaltet, findest du im Spielordner die Datei `modkit-crash.txt`. Häng sie bitte an, wenn du
das Problem meldest.

</details>

## Für Entwickler

Wie man das Mod-Kit baut und testet, steht in der [englischen README](README.md#for-developers). Was wir über das Programm
und seine Dateiformate herausgefunden haben, steht ebenfalls auf Englisch in
[docs/reverse-engineering.md](docs/reverse-engineering.md).

## Danke

- [cnc-ddraw](https://github.com/FunkyFr3sh/cnc-ddraw) von FunkyFr3sh bringt die alte Grafik auf heutige
  Windows-Versionen. Es liegt unter seiner eigenen [MIT-Lizenz](third_party/cnc-ddraw/LICENSE.txt) bei.
- [pc2fix](https://github.com/mallgrab/pc2fix) von mallgrab, ein Fix für die amerikanische Version, war das Vorbild für
  das flüssigere Bild und die Tasten für das Spieltempo.
- [PizzaConn2-MOD](https://github.com/Spielhecksler/pc2-train-mod) von Spielhecksler, ein Mod für die amerikanische Version,
  hatte die Idee, das ganze Personal auf einmal auszubilden.

## Lizenz

Das Mod-Kit und der Mapeditor stehen unter der [MIT-Lizenz](LICENSE). Für das Spiel selbst gilt sie nicht.

Dies ist ein Fanprojekt. Es steht in keiner Verbindung zu den Entwicklern oder Herausgebern des Spiels. Alle Marken gehören
ihren Eigentümern.
