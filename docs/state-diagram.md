# Durum Diyagrami / State Diagram

Bu diyagram sistemin `AUTO` ve `MANUAL` modlari arasindaki gecislerini gosterir.

This diagram shows the transitions between `AUTO` and `MANUAL` modes.

```mermaid
stateDiagram-v2
    [*] --> AUTO

    AUTO --> MANUAL: B1 buton / button
    MANUAL --> AUTO: B1 buton / button

    state AUTO {
        [*] --> Normal
        Normal --> Alarm: room level >= 60
        Alarm --> Normal: room level < 60

        Normal: Green LED\nBuzzer Off\nServo 0 degrees
        Alarm: Red LED\nBuzzer On\nServo 90 degrees
    }

    state MANUAL {
        [*] --> Idle
        Idle: Controlled by UART commands
        Idle --> Idle: LED:RED
        Idle --> Idle: LED:GREEN
        Idle --> Idle: BUZZER:ON
        Idle --> Idle: BUZZER:OFF
        Idle --> Idle: SERVO:90
        Idle --> Idle: SERVO:0
    }
```
