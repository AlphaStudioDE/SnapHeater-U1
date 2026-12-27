# SnapHeater U1 1.0.2

**Twoja grzałka komory. Połączona z Twoim wydrukiem.**

Otwarte firmware dla oryginalnej elektroniki Panda Breath, aplikacja Android
i bezpośrednia integracja z drukarką Snapmaker U1 przez Moonraker.
Nie jest to firmware dla AirGuard 300.

**[Pobierz wersję testową 1.0.2](https://github.com/AlphaStudioDE/SnapHeater-U1/releases/tag/v1.0.2)** · [Aktualizacja krok po kroku](UPDATE_1.0.2_PL.md)

> **Weryfikacja sprzętowa trwa.** Wstrzymaj próby z grzaniem do czasu potwierdzenia [warunków bezpieczeństwa](SAFETY_STATUS.md).
> Obsługa grzałki, wentylatora i przycisków jest włączona. Rozruch zaczyna się od OFF.
> Należy stale nadzorować urządzenie i zgłaszać nieprawidłowości. Oprogramowanie
> jest dostępne bez gwarancji. Autorzy wyłączają odpowiedzialność za szkody
> w zakresie dopuszczalnym przez obowiązujące prawo. Nie jest to zapewnienie
> bezpieczeństwa urządzenia ani zastępstwo jego prawidłowych zabezpieczeń.

## Co zyskujesz

- Czytelne tryby: preheat, AUTO, AUTO + Tempering, manual hold i suszenie.
- Pauzę grzania zachowującą zadanie oraz osobne zatrzymanie.
- Kreator połączenia z grzałką, Wi-Fi i drukarką; listę nazwanych grzałek.
- Wykresy, historię zdarzeń, eksport CSV i raport diagnostyczny.
- Uzupełnianie historii z bufora Pandy: próbka co 10 s, okno do 120 minut.
- Opcjonalny Symbiont sterujący obsługiwaną wentylacją komory/top cover.
- Lokalną realizację zadania na Pandzie mimo utraty połączenia z telefonem.
- Aktualizację OTA przez LAN do nieaktywnej partycji ze sprawdzeniem SHA-256.

Normalne uruchomienie trybu nie wymaga osobnego rytuału uzbrajania. Sam start
urządzenia nie włącza grzania. Zabezpieczenia temperatury, czujników i ZC pozostają
aktywne; po awarii nie ma automatycznego wznowienia zadania.
Limit celu wynosi 55 °C i nie oznacza gwarancji osiągnięcia tej temperatury.

Nie obiecujemy potwierdzonej poprawy jakości wydruków, oszczędności energii ani
większego bezpieczeństwa niż stock — takie porównania wymagają pomiarów.
Powiadomienia telefonu nie są gwarantowane i nie zastępują nadzoru.

Przed wymianą aplikacji 1.0.1 sprawdź dostęp do Pandy przez LAN. Nowe BLE wymaga zgodnych wersji aplikacji i firmware. Suszenie ma zakres 40–55 °C. Telefon po poleceniu STOP czeka na potwierdzenie wyłączenia grzania z właściwej Pandy. Nadmuch może dalej chłodzić urządzenie.

[Co zmieniło się w 1.0.2](RELEASE_1.0.2.md) ·
[Instalacja i powrót do oryginału (EN)](INSTALL_1.0.2.md) · [Stan funkcji](../FEATURE_MATRIX.md) ·
[Galeria](GALLERY.md) · [Opis projektu i Innovation Fund](PROJECT_STORY.md).

Projekt wrócił do życia dzięki pracy **plastikmana** nad sterowaniem wentylatorem Pandy w [DragonBreath](https://github.com/plastikman/DragonBreath).
SnapHeater pozostaje niezależnym projektem z własną aplikacją i funkcjami U1.
