#!/usr/bin/env python3
import socket
import sys
import time

HOST = "127.0.0.1"
PORT = 9000

def send_cmd(cmd: str) -> str:
    with socket.create_connection((HOST, PORT), timeout=5) as s:
        s.sendall((cmd + "\n").encode("utf-8"))
        chunks = []
        while True:
            data = s.recv(4096)
            if not data:
                break
            chunks.append(data.decode("utf-8", errors="replace"))
        return "".join(chunks).strip()

def main() -> int:
    print(f"[DriveCore Test] Connecting to {HOST}:{PORT}...")

    status = send_cmd("STATUS")
    print(f"[STATUS] {status}")
    if not status.startswith("OK ") or "frames_rx=" not in status:
        print("FAIL: Unexpected STATUS response")
        return 1

    # Wait briefly to ensure at least one DTC frame has been emitted
    print("[DriveCore Test] Waiting 4s for simulated DTC fault frames...")
    time.sleep(4)

    dtcs = send_cmd("DTCS")
    print(f"[DTCS]\n{dtcs}")
    if "severity=" not in dtcs or "code=P" not in dtcs:
        print("FAIL: Expected at least one logged DTC entry")
        return 1

    clear_resp = send_cmd("CLEAR_DTCS")
    print(f"[CLEAR_DTCS] {clear_resp}")
    if clear_resp != "CLEARED":
        print("FAIL: Expected CLEARED response")
        return 1

    dtcs_after = send_cmd("DTCS")
    print(f"[DTCS after clear] {dtcs_after}")
    if dtcs_after != "NO_DTCS":
        print("FAIL: Expected NO_DTCS immediately after CLEAR_DTCS")
        return 1

    print("[DriveCore Test] ALL CHECKS PASSED")
    return 0

if __name__ == "__main__":
    sys.exit(main())
