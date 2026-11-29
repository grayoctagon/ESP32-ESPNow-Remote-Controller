# ESP32-C3 RC Controller – Version 1.2

**Stand: 29. November 2026** | Arduino/C++ | ESP-NOW | SSD1306 OLED | Hall-Joystick

## AI Disclaimer

Dieses Projekt entsteht in einem iterativen, menschlich gesteuerten Entwicklungsprozess unter Einsatz generativer KI. Es beinhaltet wesentliche menschliche geistige und schöpferische Beiträge, insbesondere bei der Definition der Anforderungen, der Gestaltung der Softwarearchitektur und Projektstruktur sowie der Festlegung der Implementierungslogik. Generative KI dient dabei als unterstützendes Entwicklungswerkzeug.

Das Projekt steht unter der Lizenz Creative Commons Attribution-ShareAlike 4.0 International (CC BY-SA 4.0). Die Lizenzierung und die Urheberrechtsangaben beziehen sich auf die schutzfähigen Bestandteile sowie die schöpferische Gesamtgestaltung des Projekts, soweit entsprechende Rechte bestehen.

Die Software kann Fehler oder Sicherheitslücken enthalten. Es gelten die Gewährleistungs- und Haftungsregelungen der Lizenz.

## Versionshistorie

Aktuelle Version: **1.2**. Alle Änderungen der bisherigen Versionen sind in der [CHANGELOG.md](CHANGELOG.md) dokumentiert.

## 1. Ziel und Umfang

Eine eigenständige RC-Fernbedienung für ein kleines Raupenfahrzeug mit zwei ESP32-C3. Die Fernbedienung liest einen zweiachsigen analogen Hall-Effekt-Joystick mit Drucktaster und zeigt Debugging, Verbindungsstatus und erste Telemetrie auf einem 0,96-Zoll-OLED an. Das Fahrzeug interpretiert die rohen Achswerte selbst. Die Verbindung ist bidirektional und benötigt weder Router noch Access Point noch Internet.

**V1.2 enthält die komplette Fernbedienungs-Firmware sowie einen separaten Testempfänger ohne Motoransteuerung.** Die tatsächliche Fahrzeug-Firmware, Motorendstufe, Kettenmischung, Akkuüberwachung und zusätzliche Sensoren sind ein Folgeprojekt. Der Testempfänger dient zur Protokollintegration und zum Prüfen der Failsafe-Zustände über die serielle Konsole. Keine Motoren an die Test-Firmware anschließen.

## 2. Anforderungen und Umsetzung

| ID | Anforderung | Umsetzung in V1.2 |
|---|---|---|
| HW-01 | ESP32-C3 SuperMini (GPIO 0–10, 20, 21) | Arduino-ESP32; Pins siehe Abschnitt 3 |
| HW-02 | Analoger PS5-Hall-Joystick, X/Y + Taster | ADC1 GPIO 0/1, Taster GPIO 3 aktiv LOW mit internem Pull-up; Sensor-Pinout vor Anschluss prüfen |
| HW-03 | SSD1306 OLED über I²C | GPIO 6/7, 128 × 64 angenommen; Adressen 0x3C und 0x3D automatisch geprüft |
| RC-01 | Rohe Position übertragen, keine Fahrmischung | Zwei 12-Bit-ADC-Werte (0–4095), je vier Messungen gemittelt; keine Skalierung auf Motorleistung |
| RC-02 | Steuerdaten periodisch, auch bei unveränderter Auslenkung | Zielrate 15 Hz, konfigurierbar; keine Wiederholung alter Daten, verpasste Slots übersprungen |
| RC-03 | Bei Mittelstellung keine dauernden Steuerpakete nötig | Explizite STOP-Pakete bei Übergang; anschließend Heartbeats |
| NET-01 | Bidirektionale Verbindung ohne Infrastruktur | Verschlüsseltes ESP-NOW-Unicast, fester WLAN-Kanal, manuell konfigurierte Peer-MAC und Schlüssel |
| NET-02 | Heartbeat im Idle | Auch im Menü, Kalibrierungsmodus und Countdown; Default 1 s. Während Fahrt übernehmen CONTROL und ACK den Liveness-Nachweis |
| NET-03 | Minimalistische ACK-Variante | Ein Application-ACK je gültig dekodiertem CONTROL/STOP/HEARTBEAT, mit referenzierter Sequenznummer und Empfängerstatus |
| NET-04 | Paketverlust in Prozent | Gleitendes 5-s-Fenster, 500 ms ACK-Frist; Roundtrip-ACK-Verlustrate auf OLED |
| NET-05 | Erweiterbar für Telemetrie | ACK liefert Empfänger-RSSI, TELEMETRY-Typ mit Status/Uptime und optionalem Akkufeld; Testempfänger sendet Telemetrie ungefähr 1 Hz |
| UI-01 | OLED-Debugging | Rohwerte, Stickposition, ACK-Loss, RSSI, TX-Zielrate, Link- und Freigabestatus |
| UI-02 | Joystick-Button wechselt ins Menü | Entprellt, Druck öffnet Menü; nach Boot/Wakeup erst nach Loslassen wieder aktiv |
| UI-03 | Erste Menüoption immer `<- Back` | Y-Achse navigiert; X-Achse ändert Werte im Editiermodus; Button bestätigt |
| UI-04 | Einstellungen persistent | ESP32 Preferences/NVS; beim Bestätigen speichern, kein periodisches Flash-Schreiben |
| UI-05 | Kalibrierung | Mitte und vier Extremwerte in zwei Schritten; ungültige Kalibrierung sperrt Fahrfreigabe |
| PWR-01 | Idle erkennen | Nur bei kalibrierter Mittelstellung, ohne gedrückten Taster, im Steuerungsmodus; unveränderte Auslenkung ist KEIN Idle |
| PWR-02 | Konfigurierbare Idle-Zeit | 30 s Default, siehe Abschnitt 6 |
| PWR-03 | Seite „Going idle in“ mit Countdown | 8 s Default; Bewegung bricht ab, Button öffnet Menü |
| PWR-04 | Deep Sleep nach Countdown | STOP senden, OLED per I²C ausschalten und interne Ladungspumpe deaktivieren, WLAN aus, GPIO-Wakeup konfigurieren, ESP32 in Deep Sleep |
| PWR-05 | Wakeup mit Joystick-Taster | GPIO 3, LOW-Level, interner Pull-up (Standardkonfiguration von Arduino-ESP32); Neustart mit gespeicherten Einstellungen; OLED und Ladungspumpe neu initialisieren |
| PWR-06 | Einfache Peripherieversorgung ohne zusätzliche Schalthardware | Hall-Sensoren und OLED dauerhaft an 3,3 V; OLED softwareseitig in Standby; GPIO 5 bleibt frei |
| SAFE-01 | Fahrzeug stoppt bei Funkverlust | Empfängerseitiger Watchdog: 300 ms ohne frisches akzeptiertes CONTROL; ACK/HB verlängern keine Fahrbefehle |
| SAFE-02 | Wechsel Menü/Neutral/Sleep stoppt | STOP mit Priorität, bis zu drei neue STOP-Pakete; Empfänger behandelt auch Heartbeats als sicheren Stopp |
| SAFE-03 | Neutral-Arming | Nach Boot, Menü, Stopp, Sleep oder Linkverlust: 150 ms stabile Mitte plus bestätigtes Neutral-Paket; erst dann CONTROL |
| SAFE-04 | Keine alten Fahrbefehle | Sitzung pro Controller-Neustart, Sequenzprüfung, Duplikat-/Reihenfolgeprüfung, keine CONTROL-Retransmits; alte lokale RX-Queue-Einträge ablehnen |
| SAFE-05 | Rückkanal überwachen | Bei Fahrt spätestens nach 500 ms ohne passenden gültigen CONTROL-ACK Controller-Freigabe entziehen |
| SW-01 | Modularer Aufbau | Separate Header für Funk, Protokoll, Settings, Joystick, OLED, Menü, Linkstatistik und Receiver-State |
| SW-02 | Nicht blockierender Hauptablauf | Zeitsteuerung mit millis()/micros(), Funkcallbacks nur Queue/Status; OLED-I²C, NVS, Serial und Start/Shutdown sind kurze synchrone Operationen |

## 3. Hardware und Verdrahtung

### Benötigt

- 1 × ESP32-C3 SuperMini als Controller
- 1 × SSD1306 OLED 0,96 Zoll, I²C, angenommen 128 × 64
- 1 × analoger Hall-Joystick für PS5, [verlinktes Modell](https://www.amazon.de/dp/B0D7CSNNCS)
- Ggf. zwei Spannungsteiler und 100-nF-Kondensatoren (siehe ADC-Hinweis)
- 1 × zweiter ESP32-C3 für den Testempfänger; dessen übrige Pins sind noch nicht belegt
- Stabile, geeignete 3,3-V-Versorgung bzw. USB-Strom für die ersten Tests

### Pinbelegung

| GPIO | Funktion | Hinweise |
|---|---|---|
| 0 | Joystick X | ADC1_CH0 |
| 1 | Joystick Y | ADC1_CH1 |
| 2 | Nicht verwenden | Strapping-Pin |
| 3 | Joystick Button | `INPUT_PULLUP` (interner Pull-up), aktives LOW, Deep-Sleep-Wakeup |
| 4 | Reserviert | ADC1, spätere Akkumessung |
| 5 | Frei | Keine geschaltete Peripherieversorgung; Firmware treibt diesen Pin nicht |
| 6 | SDA | I²C, 400 kHz |
| 7 | SCL | I²C, 400 kHz |
| 8 | Nicht verwenden | Strapping, bei vielen SuperMini-Boards Onboard-LED |
| 9 | Nicht verwenden | Strapping, meist BOOT-Taster |
| 10 | Frei | Erweiterung |
| 20 | UART RX | Reserviert für Debugging/Erweiterung |
| 21 | UART TX | Reserviert für Debugging/Erweiterung |

| Komponente | Anschluss | ESP32-C3 |
|---|---|---|
| OLED | VCC | Dauerhaft 3V3 (wenn vom Modul unterstützt) |
| OLED | GND | GND |
| OLED | SDA | GPIO 6 |
| OLED | SCL | GPIO 7 |
| Joystick | VCC | Dauerhaft 3V3, NUR nach Verifikation des Sensortyps |
| Joystick | GND | GND |
| Joystick | X analog | GPIO 0, ggf. Spannungsteiler |
| Joystick | Y analog | GPIO 1, ggf. Spannungsteiler |
| Joystick | Taster | Direkt zwischen GPIO 3 und GND; interner Pull-up |

```
GPIO 3 ------ Taster ------ GND
(interner Pull-up im ESP32-C3)

GPIO 0 <---- X (analog, ggf. Spannungsteiler)
GPIO 1 <---- Y (analog, ggf. Spannungsteiler)
GPIO 6 <----> OLED SDA
GPIO 7 <----> OLED SCL
GND    ------ gemeinsame Masse aller Komponenten
```

Der Joystick-Taster wird direkt zwischen GPIO 3 und GND angeschlossen. Die Firmware aktiviert mit `pinMode(cfg::PIN_BUTTON, INPUT_PULLUP)` den internen Pull-up: offen = HIGH, gedrückt = LOW. Es ist kein zusätzlicher Taster-Pull-up-Widerstand vorgesehen. Hinweise zur Aktivierung während Deep Sleep stehen in Abschnitt 9.

### Wichtiger ADC-Hinweis

Der exakte Hall-Sensor und dessen Pinbelegung sowie Versorgungsspannung sind nicht verifiziert. Insbesondere die drei Anschlüsse eines Hall-Sensors nicht aus seiner mechanischen Orientierung ableiten. Vor dem Anschließen mit Datenblatt bzw. Multimeter prüfen. Der Joystick muss einen **analogen** Ausgang pro Achse haben; ein digitaler Sensor wäre mit V1.2 nicht kompatibel.

Der ESP32-C3 hat bei 11-dB-ADC-Dämpfung einen spezifizierten Messbereich bis etwa 2,5 V. Wenn ein bestätigter 3,3-V-Sensor bis 3,3 V ausgibt, ist z. B. pro Achse ein Spannungsteiler aus 10 kΩ oben und 27 kΩ unten geeignet: 3,3 V × 27/37 ≈ 2,41 V (Bauteiltoleranzen und Versorgung berücksichtigen). Optional 100 nF vom ADC-Eingang gegen Masse gegen Rauschen. Ausgangstreiber-Belastbarkeit und Einschwingzeit prüfen. Bei 5-V-Sensoren ist dieser Teiler nicht ausreichend! Niemals unzulässige Spannungen an ESP-GPIOs legen. Nicht vom ADC-Rohwert auf sichere Eingangsspannungen schließen.

### OLED-Adresse

`0x7B` ist das 8-Bit-Lesebyte zur 7-Bit-Adresse `0x3D`; `0x7A` wäre das Schreibbyte. Üblich sind `0x3C` / `0x3D` (7 Bit). `0xBC` ist keine gültige 7-Bit-Adresse und passt auch nicht als normales 8-Bit-Adressbyte zum SSD1306. Die Firmware prüft beide üblichen Adressen, protokolliert die gefundene Adresse und sperrt die Fahrfreigabe, wenn beim Start kein OLED erkannt wird. Wird ein zuvor erkanntes Display später während des Betriebs getrennt, überwacht V1.2 das nicht aktiv; die Fernbedienung kann dann grundsätzlich weiterlaufen, jedoch ohne garantierte weitere Bildausgabe. I²C-Pull-ups müssen auf 3,3 V liegen. Falls das Display 128 × 32 oder SH1106 ist, muss die Display-Implementierung angepasst werden.

## 4. Installation und erste Inbetriebnahme

### Arduino IDE

1. Arduino IDE 2.x installieren.
2. Unter **Datei → Voreinstellungen → Zusätzliche Boardverwalter-URLs** die offizielle URL ergänzen: `https://espressif.github.io/arduino-esp32/package_esp32_index.json`.
3. Im Boardverwalter **esp32 by Espressif Systems**, Arduino-ESP32 **3.x mit ESP-IDF 5.x**, installieren. Als Ausgangspunkt ist die 3.3.x-Reihe vorgesehen. Das Projekt enthält den passenden ESP-NOW-Sendecallback für IDF vor und ab 5.5. Arduino-ESP32 2.x ist nicht vorgesehen.
4. Bibliotheksverwalter: **Adafruit SSD1306**, **Adafruit GFX Library** und ggf. **Adafruit BusIO** installieren.
5. Board **ESP32C3 Dev Module** auswählen (SuperMini-Klone können abweichen). Bei USB-Serial über den nativen USB-Port ggf. **USB CDC On Boot: Enabled**, Flash-Größe entsprechend dem Modul, gewöhnlich 4 MB. Upload-Port wählen.
6. Die Datei `Controller/Controller.ino` öffnen; alle dazugehörigen Header bleiben im Sketch-Ordner. Für den Testempfänger `TestReceiver/TestReceiver.ino` separat öffnen und flashen.

### MAC-Adressen und Verschlüsselung (zwingend)

Die beiden `config.h` enthalten absichtlich Nullwerte, damit kein allgemein bekannter Standardschlüssel verwendet wird. Ohne Konfiguration ist keine Fahrfreigabe möglich. Für die Ersteinrichtung zunächst beide Sketches mit Nullwerten flashen und im Serial Monitor bei 115200 Baud die **STA MAC** ablesen (wird wiederholt ausgegeben). In die jeweilige `PEER_MAC` die MAC des anderen Geräts eintragen, z. B. `{0xAA,0xBB,0xCC,0xDD,0xEE,0xFF}` (nur Formatbeispiel).

Zwei zufällige 16-Byte-Schlüssel generieren, z. B. mit Python 3:

```bash
python -c "import secrets; [print(n+' = {'+', '.join('0x%02X'%b for b in secrets.token_bytes(16))+'};') for n in ('PMK','LMK')]"
```

PMK und LMK in **beiden** `config.h` jeweils identisch eintragen; PMK und LMK müssen sich voneinander unterscheiden. Schlüssel nicht veröffentlichen. Der Kanal (Default 6) muss in beiden Geräten gleich sein. Kanalwahl ist bewusst Compile-Time-Konfiguration und kein Live-Menüpunkt, weil sonst ein Gerät den anderen ohne koordinierten Kanalwechsel verlieren würde. Beide Boards erneut flashen.

### Erste Kalibrierung

1. Beim Einschalten Joystick in Mitte lassen. Bei unkalibriertem Controller dient die beim Boot gemessene Mitte nur für die Menünavigation; sie erlaubt keine Fahrt.
2. Taster drücken → Menü → `Calibrate` mit Y anwählen → Taster drücken.
3. Joystick loslassen und kurz drücken/loslassen → Mitte übernehmen.
4. In alle vier Richtungen bis an die mechanischen Anschläge bewegen (X min/max, Y min/max).
5. Joystick zentrieren, kurz drücken/loslassen → speichern. Mindestens 150 ADC-Schritte pro Seite werden verlangt. Fehlerhafte Kalibrierung führt zurück zur Mitte-Aufnahme. Taster 1,2 s halten bricht die Kalibrierung ab.
6. `<- Back` auswählen (nach Kalibrierung automatisch erste Option) und drücken. In Mitte bleiben, bis `LINK OK / IDLE` erscheint.
7. Erst jetzt auslenken. Testempfänger muss `state=CONTROL` und die X/Y-Rohwerte ausgeben. Die Mitte ergibt `STOP`; erneute Bewegung erst nach stabiler Mitte und ACK-Freigabe. Wenn die Y-Richtung im Menü umgekehrt ist, die andere Richtung verwenden; keine Umkehr der übertragenen Rohwerte.

## 5. Zustandsmaschine / Bedienung

| Zustand | Display | Funk und Verhalten | Übergänge |
|---|---|---|---|
| Boot/Wakeup | Start → Control | Einstellungen laden, Session-ID neu, initial STOP; keine Fahrt bis Kalibrierung und neutraler Freigabe | Control |
| Control (nicht freigegeben) | CALIBRATE FIRST / LINK LOST / CENTER TO ARM | STOP/HB, keine CONTROL-Pakete | Kalibriert + stabile Mitte + neutraler ACK → freigegeben |
| Control (freigegeben, Mitte) | LINK OK / IDLE | STOP/HB, keine kontinuierlichen CONTROL-Pakete | Auslenkung → Fahrt; Taster → Menü; Idle-Zeit → Countdown |
| Control (Fahrt) | LINK OK / DRIVE | Periodische CONTROL-Pakete, ACK je Paket; Zielrate einstellbar | Mitte, Taster oder Rückkanal-Timeout → STOP und erneute Neutral-Freigabe |
| Menu | SETTINGS bzw. Edit | STOP/HB ohne Neutral-Freigabe | Y navigiert, Button wählt; X ändert Wert; Button bestätigt; Back → Control |
| Calibration | CAL 1/2, CAL 2/2 | STOP/HB, keine Fahrt | Kurz drücken für Capture/Save; lang drücken für Abbruch → Menü |
| Countdown | Going idle in / Sekunden | STOP/HB, keine Fahrt | Auslenkung → Control (neutrale Freigabe erneut nötig), Button → Menü, Timeout → Sleep Prep |
| Sleep Prep | Going to sleep | Priorisierte STOP-Pakete; 150–400 ms kurze Abschlussphase, dann OLED und Funk aus | Bewegung/Taster vor Sleep bricht ab; ansonsten Deep Sleep |
| Deep Sleep | OLED aus | Funk aus | Taster LOW → Neustart |

Ein dauerhaft ausgelenkter Joystick (auch unverändert) verhindert automatisches Idle. Das gilt auch, wenn die Verbindung gerade nicht verfügbar ist. Idle-Timer läuft nur in Control, nicht im Menü oder während Kalibrierung. Nach Verlassen eines Menüs startet die Idle-Zeit neu. Die Eingangsfreigabe nach Wakeup wartet auf Loslassen des Tasters. Ein neuer Tastendruck ist erforderlich, um das Menü zu öffnen.


### OLED-Beispielansichten (entsprechen V1.2)

Die folgenden Beispielbilder wurden aus der aktuellen Softwarelogik abgeleitet und dienen als repräsentative Vorschau der wichtigsten OLED-Seiten. Sie liegen zusätzlich als PNG-Dateien im Repository unter `docs/images/`.

#### Control: IDLE
[![OLED Control Idle](docs/images/oled-control-idle.png)](docs/images/oled-control-idle.png)

#### Control: DRIVE
[![OLED Control Drive](docs/images/oled-control-drive.png)](docs/images/oled-control-drive.png)

#### Settings-Menü
[![OLED Settings Menu](docs/images/oled-menu-settings.png)](docs/images/oled-menu-settings.png)

#### Setting bearbeiten
[![OLED Edit Setting](docs/images/oled-edit-setting.png)](docs/images/oled-edit-setting.png)

#### Kalibrierung: Mitte erfassen
[![OLED Calibration Center](docs/images/oled-cal-center.png)](docs/images/oled-cal-center.png)

#### Idle-Countdown
[![OLED Countdown](docs/images/oled-countdown.png)](docs/images/oled-countdown.png)

## 6. Einstellungen

| Menüpunkt | Default | Bereich / Schritte | Wirkung |
|---|---:|---|---|
| `<- Back` | – | – | Zurück zur Steuerung |
| Calibrate | Noch nicht kalibriert | Mitte, vier Extremwerte | Deadzone und UI, nicht Skalierung des Wire-Protokolls |
| TX rate | 15 Hz | 5–30 Hz / 1 Hz | Zielrate CONTROL |
| Heartbeat | 1000 ms | 250–2000 ms / 250 ms | Idle-HB-Intervall; bei fehlender Freigabe in stabiler Mitte 250 ms |
| Idle time | 30 s | 5–600 s / 5 s | Zeit in Mittelstellung bis Countdown |
| Countdown | 8 s | 1–60 s / 1 s | Dauer vor Deep Sleep |
| Auto sleep | ON | ON/OFF | Automatischer Deep Sleep |
| Deadzone | 3 % | 1–15 % / 1 % | Pro Achse und pro kalibrierter Halbachse; beide Achsen müssen in der Zone liegen |
| Display Hz | 10 Hz | 2–15 Hz / 1 Hz | Zielrate OLED |
| Contrast | 50 % | 5–100 % / 5 % | SSD1306-Kontrastregister, nicht linear zur subjektiven Helligkeit |

Y zum Scrollen; Schwelle ca. 55 % normierte Auslenkung, Rückkehr unter 35 % gibt neu frei; Halten wiederholt nach 400 ms alle 140 ms. Bei einem Wert Button → Editiermodus, X links/rechts zum Ändern, Button speichert. Änderungen werden in NVS im Namespace `rc-v1` gespeichert. Ohne explizites Bestätigen werden Draft-Werte nicht geschrieben. Bei Schreibfehler bleibt der bisherige Wert gültig (`SAVE FAILED`). Zum Zurücksetzen aller Settings den Flash/NVS bewusst löschen; dies löscht auch die Kalibrierung und erfordert eine neue Kalibrierung.

**Weitere feste Parameter:** ADC-Abtastung 100 Hz Zielrate, vier 12-Bit-Messwerte pro Achse gemittelt; Button-Debounce 30 ms; Neutral-Dwell 150 ms; Empfänger-Failsafe 300 ms; Controller-Fahrt-ACK-Timeout 500 ms; STOP-Wiederholung 3 Pakete mit mindestens 35 ms Abstand; RX-Arming-Lease im Idle 6,5 s. Diese sind für V1.2 nicht im Menü, sondern im Quellcode definiert. Die Funk- und Displayraten sind Zielraten und können durch I²C, Funklast oder Schleifenlatenz abweichen. Niedrige TX-Raten erhöhen bei Paketverlust die Wahrscheinlichkeit eines Failsafe-Stopps.

## 7. Kommunikationsprotokoll (V1)

ESP-NOW verschlüsselt (PMK/LMK, Unicast). Beide Geräte im Wi-Fi-STA-Modus, keine WLAN-Anmeldung. Ein Peer pro Gerät, WLAN-Kanal identisch. Keine automatische Kopplung, kein Broadcast. ESP-NOW-Callbacks laufen im Wi-Fi-Task; eingehende Pakete werden kopiert und über eine FreeRTOS-Queue (32 Einträge) verarbeitet. Es ist maximal eine TX-Übertragung gleichzeitig in Arbeit. Keine blockierenden ACK-Warteschleifen.

### Pakettypen

| Wert | Typ | Richtung | Bedeutung |
|---:|---|---|---|
| 1 | CONTROL | Controller → Fahrzeug | Neue rohe X/Y-Werte. Nur bei freigegebener Fahrt. |
| 2 | STOP | Controller → Fahrzeug | Unverzügliches Stoppen. Optional Neutral-Freigabe. |
| 3 | HEARTBEAT | Controller → Fahrzeug | Liveness und sichere Motor-Aus-Anweisung; optional Neutral-Freigabe. |
| 4 | ACK | Fahrzeug → Controller | Bestätigung auf Anwendungsebene für CONTROL/STOP/HB. `ackSeq` referenziert das ursprüngliche Paket. |
| 5 | TELEMETRY | Fahrzeug → Controller | Unaufgeforderter Status; kein ACK erforderlich. V1.2 Testempfänger ungefähr 1 Hz, sofern kürzlich Kommunikation bestand. |

### Binärlayout, 32 Byte, Little Endian

| Offset | Typ | Feld | Bedeutung |
|---:|---|---|---|
| 0 | uint16 | magic | 0x4352 (Bytes `52 43`, ASCII RC) |
| 2 | uint8 | version | 1 |
| 3 | uint8 | type | Pakettyp |
| 4 | uint32 | session | Zufällige, von 0 verschiedene Controller-Session pro Boot; Rückpakete spiegeln sie |
| 8 | uint32 | seq | Monoton je Sender, Wraparound berücksichtigt |
| 12 | uint32 | ackSeq | Bei ACK: Sequenznummer des bestätigten Controller-Pakets; sonst 0 |
| 16 | uint16 | x | Roher ADC-Wert X, 0–4095; bei STOP/HB nur Debugging |
| 18 | uint16 | y | Roher ADC-Wert Y, 0–4095; bei STOP/HB nur Debugging |
| 20 | uint16 | flags | Siehe nächste Tabelle |
| 22 | int8 | rssi | Am Fahrzeug gemessener Empfangspegel des Controller-Pakets in dBm, wenn gültig |
| 23 | uint8 | reserved | 0 |
| 24 | uint16 | batteryMv | Optional Fahrzeug-Akkuspannung in mV |
| 26 | uint16 | reserved2 | 0 |
| 28 | uint32 | uptimeMs | Sender-Uptime, nicht zwischen Geräten synchronisiert |

| Bit | Flag | Bedeutung |
|---:|---|---|
| 0 | NEUTRAL_READY | Nur STOP/HB: kalibrierte Mitte stabil, UI im Control-Modus; Empfänger darf Freigabe vorbereiten, bleibt gestoppt |
| 1 | RX_READY | Empfänger hat Freigabe vorbereitet |
| 2 | RX_ACTIVE | Empfänger hat frisches CONTROL akzeptiert, logischer Fahrzustand aktiv |
| 3 | RX_ACCEPTED | ACK: Anwendung hat referenziertes Paket akzeptiert |
| 4 | RSSI_VALID | RSSI-Feld gültig |
| 5 | BATTERY_VALID | batteryMv gültig; Testempfänger setzt das Flag NICHT |

Unbekannte Versionen/Typen, falsche Länge, falsche MAC, reservierte Bytes oder unzulässige Flags werden verworfen. Keine Fahrfreigabe aus Telemetrie. ACKs spiegeln die aktuelle Session und werden gegen die offenen Sequenzen geprüft. ACKs müssen innerhalb der ACK-Frist liegen; Duplikate zählen nicht doppelt. Eine neue Session kann nur mit STOP/HB am Empfänger aufgebaut werden. Unbekannte Session mit CONTROL löst keine Fahrt aus. Sitzungs-ID/Sequenzen sind Anwendungslogik gegen veraltete Zustände, kein Ersatz für Funkverschlüsselung.

### Beispiel: Normalbetrieb

```
Controller                              Testempfaenger
STOP (neutral=0, seq=1) ---------------> STOP, disarmed
                          <------------- ACK(seq=1)
HB (neutral=1, seq=2) -----------------> STOP, ready
                          <------------- ACK(seq=2, ready)
           [Stick ausgelenkt]
CONTROL (seq=3, x,y) ------------------> active
                          <------------- ACK(seq=3, ready, active)
CONTROL (seq=4, x,y) ------------------> active
                          <------------- ACK(seq=4, ready, active)
           [Stick zentriert]
STOP (seq=5) --------------------------> STOP
                          <------------- ACK(seq=5)
           [Mitte stabil, neue Freigabe]
HB (neutral=1, seq=6) -----------------> STOP, ready
                          <------------- ACK(seq=6, ready)
```

### Paketverlust und Linkanzeige

`Loss = 100 × nicht rechtzeitig bestätigte gesendete Pakete / auswertbare gesendete Pakete`.

Auswertbar sind die Pakete, deren 500-ms-ACK-Frist abgelaufen ist, im davorliegenden gleitenden 5-s-Fenster. Während der Anlaufphase `--`, wenn keine auswertbaren Pakete vorhanden sind. Nur erfolgreich an den ESP-NOW-Treiber übergebene Pakete zählen. Lokal nicht eingereihte bzw. übersprungene Slots sind nicht Bestandteil dieser Statistik. Ein ACK kann ein empfangenes, aber vom Empfänger abgelehntes Paket bestätigen: Für Verbindungsqualität zählt es als angekommen, für Fahrfreigabe ist `RX_ACCEPTED` zusätzlich erforderlich. Gemessen wird die **Roundtrip-Verlustrate** (Hin- ODER Rückweg oder Anwendung/Queue), nicht die reine Funkverlustrate einer einzelnen Richtung. Bei wenigen Idle-HBs ist der Prozentwert entsprechend grob. RSSI ist der am Fahrzeug empfangene Pegel, per ACK zurückgesendet; bei Linkverlust wird er ausgeblendet.

## 8. Sicherheitslogik und Grenzen

Der Testempfänger setzt `active=false` bei STOP oder HEARTBEAT. Bei 300 ms ohne akzeptiertes frisches CONTROL stoppt und entwaffnet er selbstständig. CONTROL-Pakete ohne Freigabe, doppelte Sequenzen, veraltete Pakete und alte Warteschlangeneinträge dürfen den Watchdog nicht verlängern. Der Watchdog verwendet die lokale Empfangszeit des Funkcallbacks. Auch bei verlorenem STOP kann der letzte gültige Fahrbefehl nicht unendlich weiterwirken. Bei einer späteren echten Motor-Firmware muss dieser Zustand die Motorleistung unmittelbar auf einen geeigneten sicheren Wert setzen und auch bei Software- oder Hardwarefehlern absichern. V1.2 hat keine physische Motor-Ausgabe.

Die Fernbedienung benötigt eine bestätigte Neutralstellung. Nach jeder Fahrtunterbrechung wird die Freigabe neu eingeholt (konservativ auch beim Wechsel durch die Mitte). Nach einem Sessionwechsel akzeptiert der Testempfänger die unmittelbar vorherige Session nicht erneut, sodass verspätete Pakete der alten Sitzung den Empfänger nicht zurücksetzen können. Im Idle läuft ein Link-Timeout von `3 × Heartbeat + 500 ms`; während der Fahrt gilt zusätzlich ein maximaler Abstand von 500 ms zu einem akzeptierten CONTROL-ACK (ab Fahrtbeginn zunächst 500 ms). Ein Empfänger-Neustart während der Fahrt führt durch die fehlende Freigabe am Empfänger zum Stopp, auch wenn der Controller weiter CONTROL versucht. Die Empfänger-Freigabe ohne Fahrt läuft nach 6,5 s ab. Bei fehlendem OLED, unkalibriertem Stick oder fehlerhafter Funkkonfiguration keine Fahrt.

**Grenzen:** Keine zertifizierte Sicherheitsfunktion, keine garantierte Echtzeit, keine automatische Erkennung eines elektrisch defekten/disconnected Joysticks; die ADC-Werte könnten plausibel aussehen. Keine Fahrmotoren an V1.2 anschließen. Für das Fahrzeug getrennten Hardware-Not-Aus, sicheren Motor-Treiber-Enable-Pegel beim Boot, geeigneten Watchdog, Signalplausibilisierung und reale Reichweiten-/Ausfalltests vorsehen. ESP-NOW nutzt das unlizenzierte 2,4-GHz-Band; Reichweite, Verlust und Latenz hängen von Umgebung, Antennen, Störungen und Versorgung ab.

## 9. Deep Sleep und Stromverbrauch

GPIO 3 ist beim ESP32-C3 für Deep-Sleep-GPIO-Wakeup geeignet. Im Normalbetrieb aktiviert `pinMode(cfg::PIN_BUTTON, INPUT_PULLUP)` den internen Pull-up. Für Deep Sleep konfiguriert die Firmware `esp_deep_sleep_enable_gpio_wakeup(1ULL << cfg::PIN_BUTTON, ESP_GPIO_WAKEUP_GPIO_LOW)`. Mit der standardmäßig aktivierten ESP-IDF-Option `CONFIG_ESP_SLEEP_GPIO_ENABLE_INTERNAL_RESISTORS` wird der passende interne Pull-up beim Eintritt in Deep Sleep aktiviert. Dadurch bleibt der offene Taster auf HIGH; ein Tastendruck verbindet GPIO 3 mit GND und löst den Wakeup aus. Die Standardverdrahtung benötigt keinen zusätzlichen Widerstand. Der interne Pull-up ist relativ hochohmig; kurze Tasterleitungen und ein praktischer Wakeup-Test sind daher sinnvoll. Bei einem abweichend konfigurierten ESP-IDF-/Arduino-Core muss die Aktivierung des internen Pull-ups im Deep Sleep geprüft werden. Der Tastendruck wird nach dem Neustart bis zur entprellten Freigabe ignoriert. Der Controller prüft vor Sleep erneut den Taster und die Neutralstellung; STOP wird vor Abschalten mit kurzer Wartephase versucht, der unabhängige Fahrzeug-Failsafe bleibt maßgeblich.

### OLED-Standby über I²C

Vor dem Deep Sleep sendet `oled::off()` in `Controller/display.h` die folgenden Befehle an den SSD1306:

| Befehl | Wirkung |
|---|---|
| `SSD1306_DISPLAYOFF` (`0xAE`) | Display deaktivieren; die Pixel werden nicht mehr angesteuert |
| `SSD1306_CHARGEPUMP` (`0x8D`), gefolgt von `0x10` | Interne Ladungspumpe deaktivieren |

Ein schwarzes Bild allein reicht nicht aus, da dabei Displaycontroller und Ladungspumpe weiterhin aktiv sein können. Die V1.2 sendet stattdessen direkt die Standby-Befehle; ein vorheriges Übertragen eines schwarzen Framebuffers ist nicht erforderlich. Beim Aufwachen durch den Taster startet der ESP32-C3 neu. `oled::begin()` initialisiert das Display mit `SSD1306_SWITCHCAPVCC`, aktiviert die interne Ladungspumpe wieder und stellt den normalen Displaybetrieb her. Der gespeicherte Kontrast wird anschließend wieder gesetzt.

### Warum keine zusätzliche Hardware zur Peripherieabschaltung notwendig ist

- **Hall-Joystick:** Bei der bisherigen Messung beider Hall-Sensoren zusammen zeigte das verwendete Messgerät `0,000 A` an. Die Stromaufnahme war damit unterhalb seiner ablesbaren Auflösung bzw. Rundungsschwelle. Das ist kein Nachweis für exakt 0 A, spricht aber für einen sehr geringen Verbrauch. Die Hall-Sensoren bleiben dauerhaft an der stabilen 3,3-V-Versorgung angeschlossen.
- **Keine Versorgung über einen GPIO:** Ein geschalteter GPIO würde nur eine sehr kleine, bislang nicht messbare Einsparung bringen, könnte jedoch durch lastabhängigen Spannungsabfall die analogen Hall-Messwerte und damit die Kalibrierung beeinflussen. Zudem entfällt die zusätzliche GPIO-Hold- und Wakeup-Logik.
- **OLED:** Die Pixel werden im Display-OFF-Zustand nicht mehr angesteuert, und die interne Ladungspumpe wird explizit ausgeschaltet. Der verbleibende Standby-Strom ist modulabhängig und muss gemessen werden. Das OLED bleibt dauerhaft an 3,3 V; dafür ist kein MOSFET oder Load-Switch vorgesehen.
- **Weniger Komplexität:** Die direkte Versorgung vermeidet zusätzliche Bauteile, Schaltlogik und das Risiko einer Rückspeisung stromloser Peripherie über I²C- oder Analogsignalleitungen. GPIO 5 bleibt für andere Erweiterungen frei; GPIO 4 bleibt für eine spätere Akkumessung reserviert.

Der Taster bleibt unabhängig davon direkt zwischen GPIO 3 und GND angeschlossen und nutzt ausschließlich den internen Pull-up für das Aufwecken. Der ESP32-C3 geht in Deep Sleep, WLAN wird abgeschaltet. Der Restverbrauch des OLED-Moduls, der Hall-Sensoren, des Spannungsreglers und einer gegebenenfalls vorhandenen Power-LED muss bei der realen Gesamtstromaufnahme berücksichtigt werden. Der Datenblattwert des ESP32-C3-Chips allein ist daher kein verlässlicher Gesamtwert für das SuperMini-Board.

Für V1.2 ist aufgrund der bisherigen Messung und des OLED-Standby-Modus keine physische Peripherieabschaltung vorgesehen. Der tatsächliche Sleep-Gesamtstrom ist im Hardwaretest zu messen; die Entscheidung beruht nicht auf einer garantierten Stromaufnahme von exakt null. Batterie-/Laderegler-Implementierung bleibt ein separates Thema.

## 10. Dateien

```
RC-Controller-V1.2/
├── README.md
├── CHANGELOG.md
├── LICENSE.txt
├── Controller/
│   ├── Controller.ino     Hauptablauf, UI-Zustandsmaschine, Sleep
│   ├── config.h           Pinout, Peer, Schlüssel, Timing
│   ├── protocol.h         32-Byte-Protokoll, Validierung
│   ├── radio.h            ESP-NOW, RX-Queue, TX-Synchronisierung
│   ├── settings.h         NVS, Parameter, Kalibrierungsdaten
│   ├── joystick.h         ADC, Button, Normalisierung für UI
│   ├── display.h          I²C, SSD1306
│   ├── menu.h             Scrollen, Editieren, Speichern
│   └── link_stats.h       Gleitende ACK-Statistik
├── TestReceiver/
│   ├── TestReceiver.ino   Testempfänger ohne Motoransteuerung
│   ├── config.h           Kanal, Peer, Schlüssel
│   ├── protocol.h         Identische Kopie für eigenständigen Sketch
│   ├── radio.h            Identische Kopie für eigenständigen Sketch
│   └── receiver_state.h   Hardwareunabhängige Failsafe-State-Machine
├── docs/
│   └── images/
│       ├── oled-control-idle.png
│       ├── oled-control-drive.png
│       ├── oled-menu-settings.png
│       ├── oled-edit-setting.png
│       ├── oled-cal-center.png
│       └── oled-countdown.png
└── tests/
    └── test_v1.cpp        Host-Tests für Protokoll, RX und ACK-Statistik
```

Die beiden Arduino-Sketches lassen sich unabhängig in der IDE öffnen. `protocol.h` und `radio.h` sind bewusst identisch in beiden Ordnern enthalten (keine problematischen relativen Arduino-Includes). Änderungen an diesen Dateien müssen in beide Sketches übernommen werden.

## 11. Testplan / Abnahme

### Automatisierte Host-Tests

Auf einem Computer mit g++ im Projektverzeichnis:

```bash
g++ -std=c++11 -Wall -Wextra -Werror -pedantic tests/test_v1.cpp -o rc-v1-tests
./rc-v1-tests
```

Tests prüfen Paketlayout und Dekodierung, falsche Paketlängen/Versionen/Werte/Flags/Feldkombinationen, Neutralfreigabe, Sessionwechsel einschließlich Rückfall auf die vorherige Session, Duplikate und Reihenfolge, 300-ms-Failsafe, alte RX-Queue-Einträge, Idle-Freigabeablauf, Zähler-/Zeitwraparound sowie ACK-Statistik einschließlich verspäteter und doppelter ACKs.

### Praktische Hardwaretests (noch durchzuführen)

| Test | Erwartung |
|---|---|
| 1. Boot ohne konfigurierten Peer | MAC erscheint seriell, keine Fahrfreigabe |
| 2. OLED an 0x3C oder 0x3D | Adresse wird erkannt; bei fehlendem Display beim Start bleibt Fahrt gesperrt; optional späteres Trennen beobachten: Betrieb darf grundsätzlich weiterlaufen, Anzeige kann jedoch ausfallen |
| 3. Rohwerte | Beide Achsen verändern unabhängig ihren ADC-Wert; keine unerwartete Sättigung |
| 4. Kalibrierung | Ungültige Extrema werden abgelehnt; gültige Werte bleiben nach Reset erhalten |
| 5. Peer einschalten, Mitte | LINK OK / IDLE, Testempfänger STOP/ready=1 |
| 6. Joystick 60 s konstant auslenken | CONTROLS werden weiter gesendet; keine Idle-Aktivierung |
| 7. Mitte | STOP, danach HB; Controller wartet erneut auf Neutral-ACK |
| 8. Button bei ausgelenktem Stick | STOP, Menü; keine Bewegungskommandos während Navigation |
| 9. Werte ändern / Reset | Bestätigte Settings persistent, erster Menüeintrag Back |
| 10. Controller während Fahrt ausschalten | Empfänger setzt active spätestens beim nächsten Loop nach 300 ms ohne CONTROL auf false |
| 11. Empfänger während Fahrt ausschalten/neustarten | Keine weitere Freigabe, LINK LOST bzw. CENTER TO ARM; erst Mitte + ACK gibt frei |
| 12. Funkverlust / Abstand / Störung | ACK-Loss steigt; sichere Zustände, kein erneutes Fahren aus unveränderter Auslenkung |
| 13. Idle + Countdown | Nach Default 30 s Mitte erscheint Countdown 8 s; Auslenkung bricht ab (erneute Mitte zum Arming) |
| 14. Sleep und Wakeup | Ohne zusätzlichen Tasterwiderstand testen: OLED per I²C deaktiviert, interne Ladungspumpe aus, WLAN aus; Gerät bleibt bei offenem Taster im Deep Sleep und wacht bei Tastendruck zuverlässig auf (mehrfach wiederholen); Display wird neu initialisiert; gehaltene Taste öffnet nicht sofort das Menü |
| 15. Strommessung | Aktiven und Sleep-Gesamtstrom messen; wenn möglich OLED-Standby- und Hall-Sensorstrom mit ausreichend empfindlichem Messbereich separat erfassen |
| 16. 5/15/30 Hz | Effektive Paketfrequenz, Jitter und Failsafe mit realer Funkstrecke messen |
| 17. Beide Boards mit falschem Kanal/LMK | Keine erfolgreiche Kommunikation und keine Fahrt |

**Validierungsstand:** Die hardwareunabhängigen C++-Tests wurden in der Erstellungsumgebung kompiliert und bestanden. Die komplette Firmware wurde nicht gegen Arduino-ESP32 kompiliert und nicht auf Hardware ausgeführt, da die ESP32-Toolchain in der Umgebung fehlt und ihr Download nicht erreichbar war. Pinbelegung des konkreten Hall-Joysticks, ADC-Spannungen, OLED-Auflösung, Board-Variante, Sleep-Strom und tatsächliche Funkleistung sind vor Einsatz zu prüfen.

## 12. Offizielle technische Referenzen

- [Arduino-ESP32 ADC API](https://docs.espressif.com/projects/arduino-esp32/en/latest/api/adc.html)
- [ESP-IDF ESP32-C3 Sleep Modes (5.1)](https://docs.espressif.com/projects/esp-idf/en/release-v5.1/esp32c3/api-reference/system/sleep_modes.html)
- [ESP-IDF ESP32-C3 ESP-NOW](https://docs.espressif.com/projects/esp-idf/en/latest/esp32c3/api-reference/network/esp_now.html)
- [Arduino-ESP32 ESP-NOW Implementierung und Callback-Wechsel ab IDF 5.5](https://github.com/espressif/arduino-esp32/blob/master/libraries/ESP_NOW/src/ESP32_NOW.cpp)
- [Adafruit SSD1306 Bibliothek](https://github.com/adafruit/Adafruit_SSD1306)

<a id="license"></a>

## Lizenz

Lizenziert unter **CC-BY-SA 4.0**.
Attribution-ShareAlike 4.0 International CC-BY-SA 

Die Inhalte dürfen unter **Angabe der Quelle** https://github.com/grayoctagon/ verwendet, geteilt und bearbeitet werden. Bearbeitete Versionen müssen unter denselben Lizenzbedingungen veröffentlicht werden.



(details see [LICENSE.txt](LICENSE.txt) file)

[![CC-BY-SA](https://i.creativecommons.org/l/by-sa/4.0/88x31.png)](#license)
