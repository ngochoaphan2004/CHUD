# JC3248W535EN

## Capabilities and dependencies

| Capability | Available          | Component                                                                                              | Version |
| ---------- | ------------------ | ------------------------------------------------------------------------------------------------------ | ------- |
| LVGL_PORT  | :heavy_check_mark: | [espressif/esp_lvgl_port](https://components.espressif.com/components/espressif/esp_lvgl_port)         | ^2.7.0  |
| DISPLAY    | :heavy_check_mark: | [espressif/esp_lcd_axs15231b](https://components.espressif.com/components/espressif/esp_lcd_axs15231b) | ^2.0.2  |

## Hardware connection

### Display connection

```
ESP32-S3                              AXS15231B
┌──────────────────────┐              ┌───────────────────────────┐
│                  IO3 │◄─────────────┤ TP_INT                    │
│                  IO4 │◄────────────►│ TP_SDA                    │
│                  IO8 ├─────────────►│ TP_SCL                    │
│                      │              │                           │
│                 IO38 │◄─────────────┤ TE                        │
│                 IO45 ├─────────────►│ CSX (SQPI_CSN)            │
│                 IO47 ├─────────────►│ SCL (SQPI_SCK)            │
│                 IO21 ├─────────────►│ DIN_SDA_DUAL (QSPI_D0)    │
│                 IO48 ├─────────────►│ DIN_SDA (QSPI_D1)         │
│                 IO40 ├─────────────►│ VSYNC_QSPI_DIN2 (QSPI_D2) │
│                 IO39 ├─────────────►│ DE_QSPI_DIN3 (QSPI_D3)    │
│                      │              │                           │
│                  IO1 ├─────────────►│ LED_K                     │
│                      │              │                           │
│                   EN │◄────(BTN)───►│ RSTN                      │
│                      │              │                           │
│                      │              │ IM[0..3] = 0b1010 (QSPI)  │
└──────────────────────┘              └───────────────────────────┘
```

### Light sensor TEMT6000 connection

```
ESP32-S3                              TEMT6000
┌──────────────────────┐              ┌────────────┐
│             ┌ 1-GND  ├─────(RED)────┤ GND        │
│        (P3) │ 2-3.3V │              │            │
│             │ 3-IO17 │◄────(YEL)────┤ OUT        │
│             └ 4-IO18 ├─────(GRN)────┤ VCC        │
└──────────────────────┘              └────────────┘
```

### ELM327 ODB2 connection

```
ESP32-S3                              ELM327v1.5 Module (38.4kbps)
┌──────────────────────┐              ┌────────────┐
│             ┌ 1-IO5  │◄────(BLK)────┤ TXD        │
│        (P2) │ 2-IO6  ├─────(RED)───►│ RXD        │
│             │ 3-IO7  │              │            │
└──────────────────────┘              └────────────┘
```
