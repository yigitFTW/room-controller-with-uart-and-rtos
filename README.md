# Room Controller Project

## Türkçe

### Proje Özeti
Bu proje, `STM32F407G-DISC1` kartı üzerinde geliştirilen sadeleştirilmiş bir oda kontrol simülasyonudur. Sistem `FreeRTOS` tabanlıdır ve üç ana görevden oluşur:

- `Input Task`
- `Control Task`
- `Output Task`

Gerçek sıcaklık sensörü yerine `potansiyometre` kullanılmıştır. Potansiyometre değeri `0-4095` ADC aralığından okunur ve `0-100` arası bir `room level` değerine dönüştürülür.

Sistem iki modda çalışır:

- `AUTO`
- `MANUAL`

### Kullanılan Bileşenler
- `STM32F407G-DISC1`
- `Potansiyometre`
- `SG90 Servo Motor`
- `Buzzer`
- `USB-UART Dönüştürücü`
- Kart üzerindeki `B1` butonu
- Kart üzerindeki `LD4` yeşil LED
- Kart üzerindeki `LD5` kırmızı LED

### Çalışma Mantığı

#### AUTO Mod
Potansiyometreden okunan `room level` değeri eşik ile karşılaştırılır.

- `level < 60` ise:
  - `LD4` yeşil LED yanar
  - buzzer kapalıdır
  - servo `0°` konumundadır

- `level >= 60` ise:
  - `LD5` kırmızı LED yanar
  - buzzer aktif olur
  - servo `90°` konumuna gelir

#### MANUAL Mod
`B1` butonuna basıldığında sistem `MANUAL` moda geçer. Bu modda kontrol `UART` üzerinden yapılır.

Desteklenen komutlar:

```text
LED:RED
LED:GREEN
BUZZER:ON
BUZZER:OFF
SERVO:90
SERVO:0
```

### FreeRTOS Görevleri

#### 1. Input Task
- potansiyometre değerini okur
- `B1` butonunu okur
- mod değişimini yönetir

#### 2. Control Task
- `AUTO` modda pot değerine göre alarm kararını verir
- `MANUAL` modda UART ile verilen son komut durumunu kullanır

#### 3. Output Task
- LED çıkışlarını günceller
- buzzer durumunu uygular
- servo açısını ayarlar
- UART üzerinden durum mesajı yollar
- UART komutlarını alır ve çözümler

### Pin Bağlantıları

| Bileşen | STM32 Pini | Açıklama |
|---|---|---|
| Potansiyometre orta uç | `PA1` | ADC giriş |
| Servo sinyal | `PA8` | PWM çıkış |
| Buzzer IN | `PC6` | PWM / dijital sürme |
| UART TX | `PA2` | STM32'den PC'ye veri |
| UART RX | `PA3` | PC'den STM32'ye veri |
| Buton | `B1` | Kart üzerindeki dahili buton |
| Yeşil LED | `LD4` | Kart üzerindeki dahili LED |
| Kırmızı LED | `LD5` | Kart üzerindeki dahili LED |

### Bağlantı Notları
- Potansiyometrenin bir dış bacağı `3.3V`, diğer dış bacağı `GND`, orta ucu `PA1` olmalıdır.
- Servo için mümkünse harici `5V` besleme kullanılmalıdır.
- Buzzer modülü `VCC`, `GND` ve `IN` bağlantılarıyla bağlanmalıdır.
- `UART` bağlantısında hatlar çapraz bağlanır:
  - `STM32 PA2 (TX)` -> `USB-UART RX`
  - `STM32 PA3 (RX)` -> `USB-UART TX`
- Tüm sistemde `GND` ortak olmalıdır.

### Dokümantasyon
- [Docs ana sayfası](./docs/README.md)
- [Bağlantı şeması](./docs/connection-schematic.md)
- [Blok diyagram](./docs/block-diagram.md)
- [Durum diyagramı](./docs/state-diagram.md)

#### Özel Bağlantı Şeması
![Türkçe bağlantı şeması](./docs/assets/connection-schematic-tr-custom.png)

### UART Durum Mesajı
Sistem seri terminale aşağıdaki formata benzer mesajlar gönderir:

```text
MODE:AUTO LEVEL:64 RAW:2633 STATE:ALARM LED:RED BUZZER:ON SERVO:90
```

### Seri Terminal Ayarları
UART testleri için örnek terminal ayarları:

- `115200 baud`
- `8 data bits`
- `no parity`
- `1 stop bit`
- `no flow control`

`PuTTY` veya benzeri bir seri terminal programı kullanılabilir.

### Derleme ve Yükleme
Proje STM32 tabanlıdır ve `CMake` ile derlenebilir. Aynı zamanda `VS Code + ST-LINK` ile karta yüklenip debug edilebilir.

Örnek derleme:

```powershell
cmake --build --preset Debug
```

### Test Durumu
Bu sürüm donanım üzerinde aşağıdaki başlıklarda test edilmiştir:

- `AUTO` mod davranışı
- `MANUAL` mod davranışı
- buton ile mod geçişi
- potansiyometre okuma
- LED kontrolü
- buzzer kontrolü
- servo kontrolü
- UART üzerinden komut alma
- UART üzerinden durum çıktısı verme

### Gelecekte Geliştirilebilecek Özellikler
- gerçek sıcaklık / nem sensörü ekleme
- OLED veya LCD ekran ekleme
- UART komut setini genişletme
- eşik değerini UART üzerinden değiştirme
- alarm desenleri ekleme
- EEPROM / flash ile ayar saklama
- mobil uygulama veya kablosuz haberleşme entegrasyonu

---

## English

### Project Overview
This project is a simplified room controller simulation developed on the `STM32F407G-DISC1` board. The system is based on `FreeRTOS` and consists of three main tasks:

- `Input Task`
- `Control Task`
- `Output Task`

Instead of using a real temperature sensor, a `potentiometer` is used as a simulated room input. The potentiometer is read in the `0-4095` ADC range and converted into a `0-100` `room level`.

The system operates in two modes:

- `AUTO`
- `MANUAL`

### Components Used
- `STM32F407G-DISC1`
- `Potentiometer`
- `SG90 Servo Motor`
- `Buzzer`
- `USB-UART Adapter`
- On-board `B1` button
- On-board `LD4` green LED
- On-board `LD5` red LED

### Working Principle

#### AUTO Mode
The `room level` value derived from the potentiometer is compared against a threshold.

- If `level < 60`:
  - `LD4` green LED turns on
  - buzzer remains off
  - servo stays at `0°`

- If `level >= 60`:
  - `LD5` red LED turns on
  - buzzer turns on
  - servo moves to `90°`

#### MANUAL Mode
When the `B1` button is pressed, the system switches to `MANUAL` mode. In this mode, outputs are controlled through `UART`.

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

#### 1. Input Task
- reads the potentiometer
- reads the `B1` button
- handles mode switching

#### 2. Control Task
- decides the alarm state in `AUTO` mode based on the potentiometer value
- uses the latest UART-controlled output state in `MANUAL` mode

#### 3. Output Task
- updates LED outputs
- applies buzzer state
- sets servo angle
- sends status messages over UART
- receives and parses UART commands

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

### Wiring Notes
- One outer pin of the potentiometer should be connected to `3.3V`, the other outer pin to `GND`, and the wiper to `PA1`.
- An external `5V` supply is recommended for the servo.
- The buzzer module should be connected through `VCC`, `GND`, and `IN`.
- UART lines must be crossed:
  - `STM32 PA2 (TX)` -> `USB-UART RX`
  - `STM32 PA3 (RX)` -> `USB-UART TX`
- All grounds must be common.

### Documentation
- [Docs home](./docs/README.md)
- [Connection schematic](./docs/connection-schematic.md)
- [Block diagram](./docs/block-diagram.md)
- [State diagram](./docs/state-diagram.md)

#### Custom Connection Schematic
![English connection schematic](./docs/assets/connection-schematic-en-custom.png)

### UART Status Output
The system periodically sends status messages to a serial terminal in a format similar to this:

```text
MODE:AUTO LEVEL:64 RAW:2633 STATE:ALARM LED:RED BUZZER:ON SERVO:90
```

### Serial Terminal Settings
Recommended UART terminal settings:

- `115200 baud`
- `8 data bits`
- `no parity`
- `1 stop bit`
- `no flow control`

`PuTTY` or any similar serial terminal can be used.

### Build and Flash
The project can be built with `CMake`. It can also be flashed and debugged using `VS Code + ST-LINK`.

Example build command:

```powershell
cmake --build --preset Debug
```

### Test Status
This version has been tested on hardware for the following:

- `AUTO` mode behavior
- `MANUAL` mode behavior
- mode switching with the button
- potentiometer reading
- LED control
- buzzer control
- servo control
- receiving UART commands
- sending UART status messages

### Possible Future Improvements
- adding a real temperature / humidity sensor
- adding an OLED or LCD display
- extending the UART command set
- changing the threshold over UART
- adding alarm patterns
- storing settings in EEPROM / flash
- integrating a mobile app or wireless communication
#   r o o m - c o n t r o l l e r - w i t h - r t o s - a n d - u a r t  
 #   r o o m - c o n t r o l l e r - w i t h - r t o s - a n d - u a r t  
 