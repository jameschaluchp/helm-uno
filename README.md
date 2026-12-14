# helm-uno

Arduino Uno R3 USB-UART motor controller firmware with a 350 ms safety watchdog for Helm.

## Build and flash (on Raspberry Pi 5)

```bash
arduino-cli compile --fqbn arduino:avr:uno helm_uno
arduino-cli upload -p /dev/serial/by-id/usb-Arduino* --fqbn arduino:avr:uno helm_uno
```

## Serial protocol (`115200` baud)

- `M <left_pwm> <right_pwm> <xor_hex>` — set wheel PWM (`-255..255`)
- `S` — stop both wheels immediately
- `P` — query current wheel PWM, direction (`F`/`R`/`S`), and E-Stop state
- `V` — query firmware version and capabilities (`INFO helm-uno 1.0 ...`)
