# Changelog

Alle wesentlichen Änderungen an diesem Projekt werden hier dokumentiert. Die Einträge sind absteigend nach Version sortiert und orientieren sich an [Keep a Changelog](https://keepachangelog.com/de/1.1.0/).

Version 1.1 ist der erste auf GitHub veröffentlichte Projektstand. Version 1.0 war ein interner Entwicklungsstand vor der Veröffentlichung. Die angegebenen Daten bezeichnen die Erstellung der jeweiligen Version. Reine Dokumentationsänderungen innerhalb derselben Version sind dem jeweiligen Eintrag zugeordnet. Der aktuelle Funktionsumfang, die Hardware, die Installation und die Bedienung sind in der [README.md](README.md) beschrieben.

## [1.2] - 2026-11-29

### Added

- Sechs repräsentative OLED-Beispielgrafiken als PNG-Dateien unter `docs/images/`: Steuerungsmodus (IDLE und DRIVE), Einstellungsmenü, Bearbeiten einer Einstellung, Kalibrierung der Mittelstellung und Idle-Countdown. Die Bilder sind in der README über relative Links eingebettet und anklickbar. Es handelt sich um aus der Softwarelogik abgeleitete Illustrationen, nicht um Hardware-Screenshots.
- Zusätzliche automatisierte C++-Tests für unzulässige Paketfeldkombinationen sowie den Rückfall auf die unmittelbar vorherige Session.
- Separate `CHANGELOG.md` mit der rekonstruierten Versionshistorie von 1.0 bis 1.2; die README verlinkt auf diese Datei.

### Changed

- Strengere Dekodierung der ESP-NOW-Pakete in beiden Sketches: Prüfung der zulässigen Kombinationen aus Pakettyp, `ackSeq`, X/Y, Flags, RSSI und Akkuspannung. Die beiden Kopien von `protocol.h` bleiben identisch.
- OLED-Anzeige im Steuerungsmodus: Bei Fahrt wird weiterhin die konfigurierte CONTROL-Zielrate in Hz angezeigt; in der Mittelstellung wird das konfigurierte Heartbeat-Intervall in Millisekunden bzw. bei anstehender Neutralfreigabe das 250-ms-Intervall angezeigt.
- Dokumentation zum OLED präzisiert: Die Firmware verlangt ein beim Boot erkanntes OLED für die Fahrfreigabe und den automatischen Idle-Countdown. Ein späterer Ausfall oder das Trennen eines zuvor erkannten Displays wird nicht aktiv erkannt und sperrt die Fahrt daher nicht automatisch. Die Erkennung nur beim Start ist unverändert; die Entscheidung, bei später getrenntem Display weiterfahren zu können, bleibt bestehen.
- Praktischen Hardwaretest für das OLED angepasst und das spätere Trennen als optionalen Test beschrieben.
- Test für unveränderte Joystick-Auslenkung von 5 auf 60 Sekunden verlängert, damit er die standardmäßige Idle-Zeit von 30 Sekunden tatsächlich überschreitet.
- Verzeichnisbaum der README um den Grafikordner und die neue Changelog-Datei ergänzt.

### Fixed

- Empfängerseitige Session-Regression: Nach einem Sessionwechsel wird die unmittelbar vorherige Session nicht erneut akzeptiert. Verspätete Pakete dieser Session können dadurch nicht erneut eine Fahrfreigabe aufbauen. Dies ist kein vollständiger Replay-Schutz gegen alle jemals verwendeten Sessions.
- Irreführende Anzeige wie `15Hz HB` beseitigt; bei Heartbeats erscheint nun beispielsweise `HB:1000ms` oder `HB:250ms`.
- Mehrere Dokumentationsungenauigkeiten und Versionsbezüge aktualisiert.

### Kompatibilität und Validierung

- Das binäre Paketlayout (32 Byte), die Protokollversionsnummer 1, das NVS-Schema (`rc-v1`), die Kalibrierungsdaten, die Pinbelegung und die Standardeinstellungen bleiben unverändert. Die Paketvalidierung und Empfängerlogik haben sich geändert; für die Abnahme sollten beide Sketches in Version 1.2 verwendet werden.
- Die erweiterten hardwareunabhängigen Host-Tests wurden bei der Erstellung erfolgreich kompiliert und ausgeführt. Ein vollständiger Arduino-ESP32-Build und praktische Hardwaretests stehen weiterhin aus.
- Die nachträgliche Auslagerung der Versionshistorie ist eine reine Dokumentationsänderung und erhöht die Firmware-Version nicht.

## [1.1] - 2026-11-29

Erste auf GitHub veröffentlichte Version.

### Added

- Dokumentation der gemessenen sehr geringen Stromaufnahme der Hall-Sensoren (`0,000 A` innerhalb der Messauflösung) sowie Begründung für die dauerhaft angeschlossene 3,3-V-Peripherieversorgung.

### Changed

- OLED-Standby in `Controller/display.h` optimiert: Nach `SSD1306_DISPLAYOFF` (`0xAE`) wird die interne Ladungspumpe mit `SSD1306_CHARGEPUMP` (`0x8D`) und `0x10` explizit deaktiviert. Beim Neustart bzw. Aufwachen initialisiert die bestehende Firmware Display und Ladungspumpe wieder.
- Das vorherige Löschen und Übertragen eines schwarzen Framebuffers unmittelbar vor Deep Sleep entfällt. Die Abschaltung erfolgt direkt durch die SSD1306-Befehle.
- Hall-Sensoren und OLED bleiben dauerhaft an der stabilen 3,3-V-Versorgung angeschlossen. Die zuvor angedachte physische Peripherieabschaltung mittels zusätzlichem MOSFET/Load-Switch oder GPIO-Versorgung wird nicht weiterverfolgt: geringe erwartete Einsparung, mögliche Spannungsabfälle und verfälschte Analogwerte, zusätzliche Schaltlogik und Risiko von Rückspeisung. GPIO 5 bleibt frei; GPIO 4 bleibt für eine spätere Akkumessung reserviert.
- Hardware-Anforderungen, Pinbelegung, Stromverbrauchsabschnitt und Hardwaretestplan an die vereinfachte Versorgung angepasst. Der tatsächliche Sleep-Gesamtstrom bleibt zu messen.
- Tasterverdrahtung auf den bereits in der Firmware vorgesehenen internen Pull-up vereinfacht: GPIO 3 direkt über den Taster nach GND, aktives LOW. Die standardmäßige interne Pull-up-Konfiguration für Deep-Sleep-Wakeup wird dokumentiert; der praktische Wakeup-Test ohne Zusatzwiderstand steht noch aus.

### Removed

- Geplante zusätzliche Hardware zur physischen Abschaltung von OLED und Hall-Sensoren aus den Anforderungen und der README entfernt. Diese war in Version 1.0 nur vorgesehen, nicht implementiert.
- Externen 10-kΩ-Pull-up aus Hardwareliste, Pin-/Anschlusstabellen, Verdrahtungsdiagramm, Anforderungen, Deep-Sleep-Dokumentation und Testplan entfernt. Die Firmware verwendete bereits `INPUT_PULLUP`; hierfür war keine Codeänderung erforderlich. Optionale ADC-Spannungsteiler bleiben davon unberührt.

### Kompatibilität und Validierung

- Gegenüber Version 1.0 änderte sich im Quellcode nur `Controller/display.h`. Funkprotokoll (Version 1), Testempfänger, Einstellungen, NVS-Namespace `rc-v1` und Kalibrierungsdaten blieben unverändert und kompatibel. Ein erneutes Flashen des Testempfängers war für dieses Update nicht erforderlich.
- Die nachträgliche Korrektur der Pull-up-Dokumentation erfolgte ohne Änderung der Firmware-Version.
- Die bestehenden hardwareunabhängigen Host-Tests wurden erfolgreich ausgeführt. Der vollständige ESP32-Build und die Hardwaretests standen noch aus.

## [1.0] - 2026-11-29

Interner Entwicklungsstand vor der ersten Veröffentlichung auf GitHub.

### Added

Erste Implementierung (ursprünglich als V1 bezeichnet) der eigenständigen RC-Fernbedienung für ein kleines Raupenfahrzeug. Die Fahrzeug-Firmware mit tatsächlicher Motoransteuerung ist bewusst nicht Teil dieses Projektstands.

**Hardware und Architektur**

- Unterstützung eines ESP32-C3 SuperMini, eines zweiachsigen analogen PS5-Hall-Effekt-Joysticks mit Taster und eines 0,96-Zoll-SSD1306-OLEDs mit angenommener Auflösung 128 × 64 Pixel.
- Pinbelegung: X an GPIO 0, Y an GPIO 1, Taster an GPIO 3, I²C SDA an GPIO 6 und SCL an GPIO 7. Automatische Prüfung der OLED-Adressen `0x3C` und `0x3D`; Hinweise zu ADC-Messbereich, Sensor-Pinout und optionalen Spannungsteilern.
- Zwei eigenständige Arduino-Sketches (`Controller/Controller.ino` und `TestReceiver/TestReceiver.ino`) mit modularen Header-Dateien für Hardwarekonfiguration, Funk, Protokoll, Joystick, Einstellungen, Menü, OLED, Linkstatistik und Empfänger-Zustandsmaschine.
- Weitgehend nicht blockierende zeitgesteuerte Hauptschleife und entkoppelte ESP-NOW-Callbacks über eine RX-Queue.

**Steuerung und Funk**

- Periodische Übertragung roher, gemittelter 12-Bit-ADC-Werte für X und Y; keine Fahrmischung bzw. Umrechnung auf Motorleistung im Controller. Standardrate 15 Hz, einstellbar von 5 bis 30 Hz; unveränderte Auslenkung wird ebenfalls gesendet. In der Mittelstellung STOP statt kontinuierlicher CONTROL-Pakete, danach Heartbeats.
- Bidirektionale verschlüsselte ESP-NOW-Unicast-Kommunikation ohne Router oder Internet, fester konfigurierbarer WLAN-Kanal, manuell hinterlegte Peer-MAC-Adressen und PMK/LMK ohne allgemein bekannte Standardschlüssel.
- Festes 32-Byte-Protokoll V1 mit `CONTROL`, `STOP`, `HEARTBEAT`, `ACK` und `TELEMETRY`, Session-ID pro Controller-Neustart und Sequenznummern.
- Application-Level-ACKs, Heartbeats mit 1 s Standardintervall (250–2000 ms einstellbar), RSSI-Rückmeldung und Roundtrip-ACK-Verlustrate in einem gleitenden 5-s-Fenster mit 500-ms-ACK-Frist.
- Separater Testempfänger ohne Motorsteuerung mit serieller Ausgabe, ACKs und ungefähr einmal pro Sekunde gesendeter Basistelemetrie. Optionales Akkuspannungsfeld im Protokoll, jedoch noch keine Akkumessung.

**Bedienung und Einstellungen**

- OLED-Debugansicht mit Rohwerten, grafischer Stickposition, Linkstatus, Freigabestatus, Paketverlust, RSSI und TX-Zielrate.
- Entprellter Joystick-Taster zum Öffnen des Einstellungsmenüs; erster Menüpunkt immer `<- Back`. Y navigiert, X ändert Werte im Editiermodus, Tastendruck bestätigt.
- Zweistufige Kalibrierung der Mitte und vier Extremwerte mit Mindestbereichsprüfung, für Neutralerkennung und Menünavigation; Rohwerte auf dem Funkkanal bleiben unskaliert.
- Persistente Speicherung bestätigter Einstellungen und Kalibrierung in ESP32 Preferences/NVS (`rc-v1`). Einstellbare TX-Rate, Heartbeat, Idle-Zeit, Countdown, Auto-Sleep, Deadzone, Display-Rate und Kontrast. Fehlgeschlagene Speicherungen werden angezeigt.

**Energiesparen und Sicherheit**

- Idle-Erkennung bei kalibrierter Mittelstellung: Standard 30 s Idle-Zeit, gefolgt von einer 8-s-Anzeige `Going idle in`; beide Werte einstellbar. Bewegung bricht den Countdown ab; ein dauerhaft ausgelenkter Joystick gilt nicht als Idle.
- Deep Sleep nach priorisierten STOP-Paketen und kurzer Abschlussphase; OLED per I²C ausschalten, WLAN abschalten und über LOW an GPIO 3 aufwecken. Nach Wakeup Neustart und Laden der gespeicherten Einstellungen; ein gehaltener Taster öffnet nicht sofort das Menü.
- Interner Taster-Pull-up bereits in der Firmware aktiviert; ursprüngliche Hardwaredokumentation sah zusätzlich einen externen 10-kΩ-Pull-up vor. GPIO 5 war zunächst für eine mögliche spätere Peripherieabschaltung reserviert, aber nicht als Versorgungsausgang implementiert.
- Empfängerseitiger Failsafe nach 300 ms ohne frische akzeptierte CONTROL-Pakete; STOP und Heartbeats setzen den sicheren Stoppzustand. Duplikate, alte Sequenzen und veraltete Queue-Einträge verlängern den Fahrbefehl nicht.
- Neutral-Arming mit 150 ms stabiler Mitte und bestätigtem Neutral-Paket, erneute Freigabe nach Unterbrechungen, 500-ms-CONTROL-ACK-Timeout, 6,5-s-Idle-Freigabeablauf beim Empfänger sowie priorisierte STOP-Wiederholungen.

**Dokumentation und Tests**

- Ausführliche README mit Anforderungsmatrix, Hardwareliste, Verdrahtung, Arduino-IDE-Installation, Verschlüsselungskonfiguration, Kalibrierung, Bedienung, Einstellungen, Protokollbeschreibung, Sicherheitsgrenzen, Stromverbrauch, Projektstruktur und 17 praktischen Hardwaretests.
- Hardwareunabhängige C++-Tests in `tests/test_v1.cpp` für Paketlayout, Dekodierung, Sessionwechsel, Reihenfolge, Duplikate, Failsafe, Idle-Lease, Zähler-/Zeitüberläufe und ACK-Verluststatistik. Bei Erstellung erfolgreich kompiliert und ausgeführt.
- Ein vollständiger ESP32-Arduino-Build und praktische Hardwaretests waren mangels verfügbarer Toolchain bzw. Hardware noch nicht durchgeführt. Motoransteuerung, Kettenmischung, Akkuüberwachung und weitere Sensoren blieben Folgeprojekte.
