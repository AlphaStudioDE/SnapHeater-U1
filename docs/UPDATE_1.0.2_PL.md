# SnapHeater U1 · aktualizacja z 1.0.1 do 1.0.2

**Najpierw sprawdź połączenie przez LAN w dotychczasowej aplikacji.** W wersji 1.0.2 zmienił się sposób przesyłania danych przez Bluetooth. Po wymianie samej aplikacji połączenie BLE ze starszym firmware może być niedostępne. OTA wymaga sieci lokalnej.

> [Wydanie testowe 1.0.2](https://github.com/AlphaStudioDE/SnapHeater-U1/releases/tag/v1.0.2) dotyczy oryginalnej elektroniki Panda Breath ESP32-C3 V1.0/V1.0.1. Nie używaj go na AirGuard 300. Obsługa grzałki i wentylatora jest włączona. Weryfikacja sprzętowa pozostaje otwarta. Wstrzymaj próby z grzaniem do czasu potwierdzenia [warunków bezpieczeństwa](SAFETY_STATUS.md). Przeczytaj [informację o ryzyku](HARDWARE_LIABILITY_DISCLAIMER.md).

## 1. Przygotuj urządzenie i telefon

1. Wybierz właściwą Pandę, sprawdź jej identyfikator i adres IP. Wybierz **Wyłącz grzanie**, anuluj harmonogram i poczekaj na zakończenie chłodzenia. Pauza zachowuje zadanie i blokuje OTA.
2. Upewnij się, że znasz **token dostępu LAN**. Jeśli go brakuje, skonfiguruj go w ustawieniach zaawansowanych przez BLE w zgodnej aplikacji 1.0.1. Nie publikuj tokenu ani danych Wi-Fi.
3. Na telefonie w tej samej sieci wybierz **Połącz przez LAN**. Sprawdź aktualne dane właściwej Pandy. Jeśli połączenie nie działa, pozostań przy dotychczasowej aplikacji do czasu rozwiązania problemu.
4. Przygotuj sposób odzyskania urządzenia zgodny z jego rewizją. Zachowaj stabilne zasilanie i połączenie sieciowe. Nie aktualizuj urządzenia z aktywnym błędem ani podejrzeniem uszkodzenia.

## 2. Pobierz pliki i zaktualizuj aplikację

W sekcji **Assets** na [stronie wydania](https://github.com/AlphaStudioDE/SnapHeater-U1/releases/tag/v1.0.2) wybierz `SnapHeater-U1-1.0.2-tester.zip` i rozpakuj archiwum. Możesz też pobrać oba pliki osobno.

| Plik | Przeznaczenie |
|---|---|
| `SnapHeater-U1-Android-1.0.2-debug.apk` | Aplikacja dla Androida 8 lub nowszego, kod wersji 9, bez podglądu |
| `SnapHeater-U1-1.0.2-ota.bin` | Obraz aplikacji ESP32-C3 do aktualizacji OTA, 1 269 952 bajty |
| `SHA256SUMS.txt` | Sumy kontrolne pobranych plików. Lista obok archiwum obejmuje również sam ZIP. |

Porównaj sumy SHA-256 z listą. Przy niezgodności przerwij aktualizację. Obraz firmware nie ma wymaganego podpisu wydawcy. Instaluj wyłącznie pliki ze sprawdzonego źródła.

Otwórz APK na telefonie i wybierz aktualizację istniejącej aplikacji. Jeśli Android zgłosi niezgodny podpis, nie odinstalowuj aplikacji. Grozi to utratą lokalnej historii i zapisanych połączeń.

## 3. Zaktualizuj firmware przez LAN

1. W aplikacji 1.0.2 połącz się z właściwą Pandą przez LAN. Potwierdź wyłączenie grzania, brak harmonogramu oraz zakończenie nadmuchu.
2. Wybierz **Ustawienia → Aktualizacja firmware (OTA)** i włącz **Zezwól na aktualizacje przez LAN**. Poczekaj na gotowość. Obie temperatury muszą spaść poniżej 30 °C. Wersja 1.0.2 wymaga co najmniej 5 sekund stabilnych pomiarów. Podczas przejścia z 1.0.1 o przyjęciu obrazu decyduje jeszcze starszy firmware. Nie zmieniaj kalibracji w celu obejścia blokady.
3. Wybierz **Wybierz plik .bin**, wskaż `SnapHeater-U1-1.0.2-ota.bin` i sprawdź rozmiar. Nie używaj pliku ZIP, `generic.bin`, bootloadera ani pełnej kopii pamięci. Nigdy nie zapisuj tego obrazu pod adresem `0x0`.
4. Wybierz **Wyślij i uruchom ponownie**. Do zakończenia aktualizacji nie odłączaj zasilania i nie zmieniaj sieci.

## 4. Sprawdź wynik

Po restarcie połącz się z tą samą Pandą. Sprawdź identyfikator, wersję **1.0.2**, bieżące wskazania oraz stan OFF. Wyłącz **Zezwól na aktualizacje przez LAN**. Po potwierdzeniu zgodności obu wersji można wrócić do BLE.

Dodatkowo w sieci lokalnej otwórz `http://ADRES_IP_PANDY/api/health`, zastępując `ADRES_IP_PANDY` rzeczywistym adresem urządzenia. Dla tej wersji oczekuj `version` równego `1.0.2`, prawidłowego `device_id` i wartości `true` w polach `ok`, `self_test` oraz `control_healthy`. Pole `image_id` powinno odpowiadać `app_elf_sha256` w `manifest.json`. Ten odczyt informuje o stanie oprogramowania. Nie potwierdza fizycznego przepływu powietrza ani odcięcia zasilania grzałki.

**Jeśli wynik jest nieznany, nie ponawiaj wysyłania w ciemno.** Najpierw sprawdź, która wersja się uruchomiła. Przy błędzie pozostaw grzanie wyłączone. Zachowaj komunikat i opis sytuacji bez danych dostępowych. Jeśli urządzenie nie odpowiada, OTA z telefonu może być niedostępne.

## Powrót do oryginalnego firmware

Na końcu [angielskiej instrukcji instalacji](INSTALL_1.0.2.md) znajdziesz procedurę przywracania oryginalnego oprogramowania. Wymaga działającego połączenia LAN oraz właściwego obrazu aplikacji producenta. Automatyczny powrót zależy od bootloadera i zawartości drugiej partycji. Nie zakładaj, że nadal znajduje się na niej oryginalny firmware.
