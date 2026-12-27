#include <Arduino.h>       // Udostepnia Serial, millis() i typy Arduino.
#include <TM1637Display.h> // Udostepnia obsluge wyswietlacza TM1637.
#include <avr/sleep.h>     // Udostepnia usypianie procesora AVR.

namespace {

constexpr uint8_t TM1637_CLK_PIN = 12; // Pin CLK wyswietlacza jest podlaczony do D12.
constexpr uint8_t TM1637_DIO_PIN = 11; // Pin DIO wyswietlacza jest podlaczony do D11.
// Jasnosc TM1637 jest skokowa; poziom 1 (ok. 12,5%) jest najblizszy 10%.
constexpr uint8_t DISPLAY_BRIGHTNESS = 1; // Ustawia niski poziom jasnosci wyswietlacza.
constexpr uint32_t SECOND_INTERVAL_MS = 1000UL; // Czas jednej sekundy w milisekundach.
constexpr uint32_t COLON_TOGGLE_INTERVAL_MS = 500UL; // Dwukropek zmienia stan co pol sekundy.

TM1637Display display(TM1637_CLK_PIN, TM1637_DIO_PIN); // Tworzy obiekt wyswietlacza na wybranych pinach.

uint8_t hours = 0; // Przechowuje ustawiona godzine.
uint8_t minutes = 0; // Przechowuje ustawiona minute.
uint8_t seconds = 0; // Przechowuje ustawiona sekunde.
bool clockIsSet = false; // Informuje, czy odebrano poprawny czas.
uint32_t lastSecondTick = 0; // Zapamietuje millis() ostatniego pelnego tykniecia sekundy.

char serialLine[16]; // Bufor na jeden wiersz odebrany przez port szeregowy.
uint8_t serialLineLength = 0; // Liczba znakow zapisanych w buforze.
bool serialLineOverflow = false; // Oznacza, ze wiersz byl za dlugi i nalezy go odrzucic.

bool displayHasRendered = false; // Wymusza pierwsze narysowanie zawartosci wyswietlacza.
uint16_t lastDisplayedTime = 0; // Zapamietuje ostatnia pokazana wartosc HHMM.
bool lastDisplayedColon = false; // Zapamietuje ostatni stan dwukropka.

void printTwoDigits(uint8_t value) {
  if (value < 10) {
    Serial.print('0'); // Dodaje zero z przodu, aby wartosc miala zawsze dwie cyfry.
  }
  Serial.print(value); // Wysyla wartosc do monitora szeregowego.
}

// Odczytuje HH:MM, HH:MM:SS albo HH:MM:SS.mmm i sprawdza zakresy.
bool parseTimeLine(
    const char *line,
    uint8_t length,
    uint8_t &parsedHours,
    uint8_t &parsedMinutes,
    uint8_t &parsedSeconds,
    uint16_t &parsedMilliseconds) {
  if ((length != 5 && length != 8 && length != 12)
      || line[2] != ':' || line[0] < '0' || line[0] > '9'
      || line[1] < '0' || line[1] > '9'
      || line[3] < '0' || line[3] > '9'
      || line[4] < '0' || line[4] > '9') {
    return false; // Odrzuca nieznana dlugosc, separator lub niecyfrowy skladnik.
  }

  parsedHours = static_cast<uint8_t>((line[0] - '0') * 10 + (line[1] - '0')); // Zamienia dwie cyfry godziny na liczbe.
  parsedMinutes = static_cast<uint8_t>((line[3] - '0') * 10 + (line[4] - '0')); // Zamienia dwie cyfry minuty na liczbe.
  parsedSeconds = 0; // Domyslnie brak sekund w HH:MM oznacza sekunde 00.
  parsedMilliseconds = 0; // Domyslnie brak milisekund oznacza 000.

  if (length >= 8) {
    if (line[5] != ':'
        || line[6] < '0' || line[6] > '9'
        || line[7] < '0' || line[7] > '9') {
      return false; // Odrzuca bledny separator lub niecyfrowe sekundy.
    }
    parsedSeconds = static_cast<uint8_t>((line[6] - '0') * 10 + (line[7] - '0')); // Odczytuje sekundy z dluzszego formatu.
  }

  if (length == 12) {
    if (line[8] != '.') {
      return false; // Wymaga kropki przed milisekundami.
    }
    for (uint8_t i = 9; i < 12; ++i) {
      if (line[i] < '0' || line[i] > '9') {
        return false; // Odrzuca wiersz, jesli milisekunda nie jest cyfra.
      }
    }
    parsedMilliseconds = static_cast<uint16_t>(
        (line[9] - '0') * 100 + (line[10] - '0') * 10 + (line[11] - '0')); // Laczy trzy cyfry w liczbe milisekund.
  }

  return parsedHours < 24 && parsedMinutes < 60 && parsedSeconds < 60; // Akceptuje tylko poprawny czas doby.
}

// Zapisuje poprawny czas i wysyla potwierdzenie albo komunikat bledu.
void handleSerialLine(uint32_t now) {
  uint8_t newHours; // Zmienna na godzine odczytana z bufora.
  uint8_t newMinutes; // Zmienna na minute odczytana z bufora.
  uint8_t newSeconds; // Zmienna na sekunde odczytana z bufora.
  uint16_t newMilliseconds; // Zmienna na milisekundy odczytane z bufora.
  if (!parseTimeLine(
          serialLine,
          serialLineLength,
          newHours,
          newMinutes,
          newSeconds,
          newMilliseconds)) {
    Serial.println(F("ERR FORMAT")); // Informuje komputer o blednym formacie lub zakresie.
    return; // Nie zmienia zegara, gdy otrzymany czas jest niepoprawny.
  }

  hours = newHours; // Zapisuje nowa godzine.
  minutes = newMinutes; // Zapisuje nowa minute.
  seconds = newSeconds; // Zapisuje nowa sekunde.
  lastSecondTick = now - newMilliseconds; // Ustawia poczatek liczenia sekundy z uwzglednieniem milisekund.
  clockIsSet = true; // Wlacza odmierzanie i wyswietlanie ustawionego czasu.
  displayHasRendered = false; // Wymusza natychmiastowe odswiezenie wyswietlacza.

  Serial.print(F("OK ")); // Rozpoczyna potwierdzenie rozpoznanym prefiksem OK.
  printTwoDigits(hours); // Wypisuje godzine z dwoma cyframi.
  Serial.print(':'); // Wypisuje separator godziny i minuty.
  printTwoDigits(minutes); // Wypisuje minute z dwoma cyframi.
  Serial.print(':'); // Wypisuje separator minuty i sekundy.
  printTwoDigits(seconds); // Wypisuje sekunde z dwoma cyframi.
  Serial.print('.'); // Wypisuje separator sekund i milisekund.
  if (newMilliseconds < 100) {
    Serial.print('0'); // Dodaje setki, gdy liczba milisekund ma mniej niz trzy cyfry.
  }
  if (newMilliseconds < 10) {
    Serial.print('0'); // Dodaje dziesiatki, gdy liczba ma mniej niz dwie cyfry.
  }
  Serial.print(newMilliseconds); // Wypisuje milisekundy.
  Serial.println(); // Konczy potwierdzenie znakiem nowej linii.
}

// Odbiera znaki, sklada je w wiersz i obsluguje go po znaku nowej linii.
void readSerial(uint32_t now) {
  while (Serial.available() > 0) {
    const char incoming = static_cast<char>(Serial.read()); // Pobiera jeden dostepny znak z portu.

    if (incoming == '\n') {
      if (!serialLineOverflow) {
        handleSerialLine(now); // Przetwarza kompletny wiersz, jesli miesci sie w buforze.
      } else {
        Serial.println(F("ERR FORMAT")); // Informuje, ze zbyt dlugi wiersz zostal odrzucony.
      }

      serialLineLength = 0; // Przygotowuje bufor do odebrania kolejnego wiersza.
      serialLineOverflow = false; // Kasuje flage przepelnienia dla nowego wiersza.
    } else if (incoming != '\r') {
      if (serialLineLength < sizeof(serialLine) - 1) {
        serialLine[serialLineLength++] = incoming; // Dopisuje znak, zostawiajac miejsce na bezpieczna dlugosc.
      } else {
        serialLineOverflow = true; // Oznacza zbyt dlugi wiersz; dalsze znaki sa pomijane.
      }
    }
  }
}

// Dodaje uplyniete sekundy do czasu i zawija go po polnocy.
void advanceClock(uint32_t now) {
  if (!clockIsSet) {
    return; // Nie liczy czasu, zanim zostanie on ustawiony.
  }

  const uint32_t elapsed = now - lastSecondTick; // Oblicza czas od ostatniego tykniecia.
  const uint32_t elapsedSeconds = elapsed / SECOND_INTERVAL_MS; // Wyznacza liczbe pelnych uplynietych sekund.
  if (elapsedSeconds == 0) {
    return; // Nie zmienia zegara, jesli nie uplynela cala sekunda.
  }

  lastSecondTick += elapsedSeconds * SECOND_INTERVAL_MS; // Przesuwa punkt odniesienia o pelne sekundy.
  const uint32_t secondsSinceMidnight =
      static_cast<uint32_t>(hours) * 3600UL
      + static_cast<uint32_t>(minutes) * 60UL
      + seconds
      + (elapsedSeconds % 86400UL); // Przelicza aktualny czas i uplyw na sekundy od polnocy.
  const uint32_t wrappedSeconds = secondsSinceMidnight % 86400UL; // Zawija wynik do zakresu jednej doby.
  hours = wrappedSeconds / 3600UL; // Wylicza godzine z liczby sekund od polnocy.
  minutes = (wrappedSeconds / 60UL) % 60UL; // Wylicza minute po odjeciu pelnych godzin.
  seconds = wrappedSeconds % 60UL; // Wylicza pozostale sekundy.
}

bool colonShouldBeOn(uint32_t now) {
  return ((now / COLON_TOGGLE_INTERVAL_MS) % 2UL) == 0; // Zmienia dwukropek ze stanu wlaczonego na wylaczony co pol sekundy.
}

// Wyswietla kreski przed ustawieniem czasu, a pozniej aktualna godzine.
void renderDisplay(uint32_t now) {
  if (!clockIsSet) {
    if (!displayHasRendered) {
      const uint8_t unsetSegments[] = {0x40, 0x40, 0x40, 0x40}; // Ustawia segment G, czyli pozioma kreske na kazdej pozycji.
      display.setSegments(unsetSegments); // Wysyla cztery kreski do wyswietlacza.
      displayHasRendered = true; // Zapamietuje, ze stan nieustawionego zegara juz pokazano.
    }
    return; // Pozostawia kreski, dopoki czas nie zostanie ustawiony.
  }

  const uint16_t timeValue = static_cast<uint16_t>(hours) * 100U + minutes; // Formatuje HHMM jako liczbe dla biblioteki.
  const bool colonOn = colonShouldBeOn(now); // Wyznacza aktualny stan migajacego dwukropka.
  if (!displayHasRendered || timeValue != lastDisplayedTime || colonOn != lastDisplayedColon) {
    display.showNumberDecEx(timeValue, colonOn ? 0x40 : 0, true); // Odswieza cyfry i steruje dwukropkiem.
    lastDisplayedTime = timeValue; // Zapamietuje wyswietlona godzine, aby uniknac zbednego odswiezania.
    lastDisplayedColon = colonOn; // Zapamietuje stan dwukropka pokazany na ekranie.
    displayHasRendered = true; // Oznacza wyswietlacz jako zaktualizowany.
  }
}

}  // namespace

void setup() {
  Serial.begin(115200); // Uruchamia port szeregowy dla monitora z predkoscia 115200 baud.
  display.setBrightness(DISPLAY_BRIGHTNESS); // Ustawia niska jasnosc modulu.
  display.clear(); // Gasi wszystkie segmenty przy starcie.
  set_sleep_mode(SLEEP_MODE_IDLE); // Wybiera oszczedny tryb bezczynnosci, w ktorym nadal dzialaja przerwania.
  Serial.println(F("READY")); // Informuje monitor, ze Nano jest gotowe na komende czasu.
}

void loop() {
  const uint32_t now = millis(); // Pobiera aktualny czas pracy Nano w milisekundach.
  readSerial(now); // Odbiera ewentualna komende ustawienia czasu.
  advanceClock(now); // Aktualizuje godzine, jesli uplynela co najmniej sekunda.
  renderDisplay(now); // Odrysowuje ekran tylko po zmianie wartosci lub dwukropka.
  sleep_mode(); // Usypia procesor do kolejnego przerwania, ograniczajac pobor energii.
}
