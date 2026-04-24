# Room Controller Project

## Turkce

### Proje Ozeti
Bu proje, `STM32F407G-DISC1` karti uzerinde gelistirilen sadelestirilmis bir oda kontrol simulasyonudur. Sistem `FreeRTOS` tabanlidir ve `AUTO` ile `MANUAL` olmak uzere iki modda calisir.

Potansiyometre, gercek sensor yerine kullanilir ve `0-4095` ADC araligindaki deger `0-100` arasi bir `room level` degerine donusturulur.

### Kullanilan Bilesenler
- `STM32F407G-DISC1`
- `Potansiyometre`
- `SG90 Servo Motor`
- `Buzzer`
- `USB-UART Donusturucu`
- Dahili `B1` butonu
- Dahili `LD4` yesil LED
- Dahili `LD5` kirmizi LED

### Calisma Modlari

#### AUTO
- `level < 60`
  - yesil LED yanar
  - buzzer kapalidir
  - servo `0 deg` konumundadir
- `level >= 60`
  - kirmizi LED yanar
  - buzzer aktif olur
  - servo `90 deg` konumuna gelir

#### MANUAL
`B1` butonuna basildiginda sistem `MANUAL` moda gecer. Bu modda kontrol `UART` uzerinden yapilir.

Desteklenen komutlar:

```text
LED:RED
LED:GREEN
BUZZER:ON
BUZZER:OFF
SERVO:90
SERVO:0
```

### FreeRTOS Gorevleri

#### Input Task
- potansiyometreyi okur
- `B1` butonunu okur
- mod degisimini yonetir

#### Control Task
- `AUTO` modda alarm kararini verir
- `MANUAL` modda son komut durumunu kullanir

#### Output Task
- LED cikislarini gunceller
- buzzer durumunu uygular
- servo acisini ayarlar
- UART uzerinden durum mesaji yollar
- UART komutlarini alir

### Pin Baglantilari

| Bilesen | STM32 Pini | Aciklama |
|---|---|---|
| Potansiyometre orta uc | `PA1` | ADC giris |
| Servo sinyal | `PA8` | PWM cikis |
| Buzzer IN | `PC6` | PWM / dijital surme |
| UART TX | `PA2` | STM32'dan PC'ye veri |
| UART RX | `PA3` | PC'den STM32'ye veri |
| Buton | `B1` | Dahili buton |
| Yesil LED | `LD4` | Dahili LED |
| Kirmizi LED | `LD5` | Dahili LED |

### Dokumantasyon
- [Docs ana sayfasi](./docs/README.md)
- [Baglanti semasi](./docs/connection-schematic.md)
- [Blok diyagram](./docs/block-diagram.md)
- [Durum diyagrami](./docs/state-diagram.md)

#### Turkce Ozel Baglanti Semasi
![Turkce baglanti semasi](./docs/assets/connection-schematic-tr-custom.png)

### Seri Terminal Ayarlari
- `115200 baud`
- `8 data bits`
- `no parity`
- `1 stop bit`
- `no flow control`

### Derleme

```powershell
cmake --build --preset Debug
```

### Test Durumu
Bu surum donanim uzerinde test edilmistir:
- `AUTO` mod
- `MANUAL` mod
- buton ile mod gecisi
- potansiyometre okuma
- LED kontrolu
- buzzer kontrolu
- servo kontrolu
- UART komut alma ve durum ciktisi

---

## English

### Project Overview
This project is a simplified room controller simulation developed on the `STM32F407G-DISC1` board. The system is based on `FreeRTOS` and operates in two modes: `AUTO` and `MANUAL`.

Instead of a real sensor, a potentiometer is used. The `0-4095` ADC value is converted into a `0-100` `room level`.

### Components
- `STM32F407G-DISC1`
- `Potentiometer`
- `SG90 Servo Motor`
- `Buzzer`
- `USB-UART Adapter`
- On-board `B1` button
- On-board `LD4` green LED
- On-board `LD5` red LED

### Operating Modes

#### AUTO
- `level < 60`
  - green LED turns on
  - buzzer stays off
  - servo stays at `0 deg`
- `level >= 60`
  - red LED turns on
  - buzzer turns on
  - servo moves to `90 deg`

#### MANUAL
When the `B1` button is pressed, the system switches to `MANUAL` mode. In this mode, outputs are controlled over `UART`.

Supported commands:

```text
LED:RED
LED:GREEN
BUZZER:ON
BUZZER:OFF
SERVO:90
SERVO:0
```

### FreeRTOS Tasks

#### Input Task
- reads the potentiometer
- reads the `B1` button
- handles mode switching

#### Control Task
- decides the alarm state in `AUTO` mode
- uses the last command state in `MANUAL` mode

#### Output Task
- updates LED outputs
- applies buzzer state
- sets servo angle
- sends UART status messages
- receives UART commands

### Pin Mapping

| Component | STM32 Pin | Description |
|---|---|---|
| Potentiometer wiper | `PA1` | ADC input |
| Servo signal | `PA8` | PWM output |
| Buzzer IN | `PC6` | PWM / digital drive |
| UART TX | `PA2` | Data from STM32 to PC |
| UART RX | `PA3` | Data from PC to STM32 |
| Button | `B1` | On-board button |
| Green LED | `LD4` | On-board LED |
| Red LED | `LD5` | On-board LED |

### Documentation
- [Docs home](./docs/README.md)
- [Connection schematic](./docs/connection-schematic.md)
- [Block diagram](./docs/block-diagram.md)
- [State diagram](./docs/state-diagram.md)

#### English Custom Connection Schematic
![English connection schematic](./docs/assets/connection-schematic-en-custom.png)

### Serial Terminal Settings
- `115200 baud`
- `8 data bits`
- `no parity`
- `1 stop bit`
- `no flow control`

### Build

```powershell
cmake --build --preset Debug
```

### Test Status
This version has been validated on hardware for:
- `AUTO` mode
- `MANUAL` mode
- mode switching with the button
- potentiometer reading
- LED control
- buzzer control
- servo control
- UART command input and status output
