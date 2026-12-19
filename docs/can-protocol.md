# DriveCore CAN Frame Protocol Specification

## 1. Bus Configuration
* **Interface:** `vcan0` (Linux SocketCAN virtual CAN)
* **Frame Format:** Standard 11-bit Identifier (CAN 2.0A)

## 2. Arbitration IDs & Payload Layout

| CAN ID | Name | DLC | Byte Layout (Big-Endian) |
| :--- | :--- | :--- | :--- |
| `0x100` | Engine Telemetry | 5 | Bytes 0-1: RPM (`uint16`, 1 rpm/bit)<br>Byte 2: Coolant Temp (`uint8`, offset -40°C)<br>Byte 3: Vehicle Speed (`uint8`, km/h)<br>Byte 4: Throttle (`uint8`, 0-100%) |
| `0x200` | Diagnostic Trouble Code (DTC) | 4 | Byte 0: Severity (`0`=Clear, `1`=Warning, `2`=Critical)<br>Bytes 1-2: DTC Code (`uint16`, e.g., `0x0300`)<br>Byte 3: Subsystem ID (`0x01`=Engine, `0x02`=Cooling, `0x03`=Speed) |

## 3. Host TCP Diagnostics Interface (Port 9000)
* `STATUS` — Returns latest decoded RPM, coolant temperature, speed, and throttle.
* `DTCS` — Lists active and logged Diagnostic Trouble Codes.
* `CLEAR_DTCS` — Clears active DTCs and resets fault log.
