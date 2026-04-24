# Blok Diyagram / Block Diagram

Bu diyagram sistemin gorevler ve donanim bloklari arasindaki genel veri akisini gosterir.

This diagram shows the overall data flow between the tasks and hardware blocks.

```mermaid
flowchart LR
    POT["Potansiyometre / Potentiometer"] --> INPUT["Input Task"]
    BTN["B1 Buton / Button"] --> INPUT

    INPUT --> CONTROL["Control Task"]
    CONTROL --> MODE["AUTO / MANUAL Decision"]
    MODE --> OUTPUT["Output Task"]

    UART_CMD["UART Commands"] --> OUTPUT

    OUTPUT --> LED["LED Control"]
    OUTPUT --> BUZZER["Buzzer Control"]
    OUTPUT --> SERVO["Servo Control"]
    OUTPUT --> UART_STATUS["UART Status"]

    subgraph MCU["STM32F407G-DISC1 + FreeRTOS"]
        INPUT
        CONTROL
        MODE
        OUTPUT
    end
```
