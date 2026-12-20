# DriveCore: CAN-Bus Vehicle Telemetry & Diagnostics Simulator

A self-contained embedded Linux system running on QEMU (`aarch64`) built with Buildroot (`BR2_EXTERNAL`). It simulates an automotive ECU network over Linux SocketCAN (`vcan0`), decodes and logs Diagnostic Trouble Codes (DTCs), and exposes a TCP diagnostics interface on port `9000`.

## Architecture
- **`S45vcan`**: Brings up virtual CAN interface `vcan0` via `iproute2`.
- **`ecu-sim` (`S90ecu-sim`)**: Multi-threaded C daemon broadcasting `0x100` telemetry frames (500ms) and `0x200` DTC fault frames (~3s) on `vcan0`.
- **`diag-gateway` (`S91diag-gateway`)**: Filtered SocketCAN listener (`CAN_RAW_FILTER`) decoding frames, persisting DTC logs to `/var/log/drivecore-dtc.log`, and serving `STATUS`, `DTCS`, and `CLEAR_DTCS` over TCP port `9000`.

See [`docs/can-protocol.md`](docs/can-protocol.md) for frame formats and the [Project Overview Wiki](https://github.com/humphrey-de-conqueror/DriveCore/wiki/Project-Overview) for full design details.

## Build & Run
```bash
# 1. Configure Buildroot with the DriveCore external tree
make -C build/buildroot BR2_EXTERNAL="$(pwd)/build/external" qemu_aarch64_can_defconfig

# 2. Build kernel, rootfs, and DriveCore packages
make -C build/buildroot -j$(nproc)

# 3. Boot QEMU (forwards host TCP 9000 -> guest 9000, 10022 -> 22)
./run-qemu.sh
```
Log in as root (no password). Press Ctrl-A then X to exit QEMU.

## Verification
With QEMU running (in a second terminal on the host):
```bash
python3 tests/test_drivecore.py
```