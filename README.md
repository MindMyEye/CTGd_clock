# CTGd Clock

Zegar na Arduino Nano ATmega328P z czterocyfrowym wyświetlaczem TM1637.

## Podłączenie

| TM1637 | Arduino Nano |
|---|---|
| CLK | D12 |
| DIO | D11 |
| VCC | 5V |
| GND | GND |

## Ustawianie czasu

Otwórz monitor portu szeregowego dla `/dev/ttyUSB0` z prędkością `115200` baud i zakończeniem linii `Newline`. Wpisz czas w formacie 24-godzinnym:

- `HH:MM` — na przykład `20:00`
- `HH:MM:SS`
- `HH:MM:SS.mmm`

Nano potwierdzi ustawienie linią `OK ...`. Przed ustawieniem czasu wyświetla `----`. Zegar odmierza czas programowo i po zaniku zasilania wymaga ponownego ustawienia.

## Budowanie i wgrywanie

Projekt jest skonfigurowany dla PlatformIO:

```sh
platformio run -e nanoatmega328
platformio run -e nanoatmega328 -t upload
```

Zależność TM1637 jest pobierana z oficjalnego repozytorium biblioteki.
