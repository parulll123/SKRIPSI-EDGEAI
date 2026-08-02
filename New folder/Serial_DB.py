"""
serial_to_db.py
================
Baca output Serial dari ESP32 (format DATA:{...}),
parse JSON, simpan ke CSV.

Kebutuhan:
    pip install pyserial

Penggunaan:
    python serial_to_db.py              # pakai COM17, CSV default
    python serial_to_db.py COM5         # port manual
    python serial_to_db.py --csv hasil.csv

Kolom CSV:
    received_at, ms, temp, vrms, cluster, dist, anomaly, status, err
"""

import argparse
import csv
import json
import os
import signal
import sys
import time
from datetime import datetime

import serial
import serial.tools.list_ports

# ─────────────────────────────────────────────────────────────
#  KONFIGURASI DEFAULT
# ─────────────────────────────────────────────────────────────
DEFAULT_PORT  = "COM17"
DEFAULT_BAUD  = 115200
DEFAULT_CSV   = "01_sensor_data.csv"
DATA_PREFIX   = "DATA:"   # prefix baris data dari ESP32
PRINT_EVERY   = 10        # cetak ke terminal tiap N sampel (0 = diam)

CSV_HEADER = ["received_at", "ms", "temp", "vrms", "cluster", "dist", "anomaly", "status", "err"]

# ─────────────────────────────────────────────────────────────
#  CSV WRITER
# ─────────────────────────────────────────────────────────────
def open_csv(path: str):
    """Buka file CSV (append jika sudah ada, buat + tulis header jika baru)."""
    file_exists = os.path.isfile(path)
    f = open(path, "a", newline="", encoding="utf-8")
    writer = csv.writer(f)
    if not file_exists:
        writer.writerow(CSV_HEADER)
        f.flush()
        print(f"[CSV] File baru dibuat: {path}")
    else:
        print(f"[CSV] Append ke file: {path}")
    return f, writer

def write_row(writer, f, received_at: str, d: dict):
    writer.writerow([
        received_at,
        int(d.get("ms",      0)),
        float(d.get("temp",   0.0)),
        float(d.get("vrms",   0.0)),
        int(d.get("cluster",  0)),
        float(d.get("dist",   0.0)),
        int(d.get("anomaly",  0)),
        int(d.get("status",   0)),
        int(d.get("err",      0)),
    ])
    f.flush()   # tulis langsung ke disk tiap baris

# ─────────────────────────────────────────────────────────────
#  MAIN
# ─────────────────────────────────────────────────────────────
def main():
    parser = argparse.ArgumentParser(description="ESP32 Serial → CSV logger")
    parser.add_argument("port",   nargs="?", default=DEFAULT_PORT,
                        help=f"Port COM (default: {DEFAULT_PORT})")
    parser.add_argument("--baud", type=int, default=DEFAULT_BAUD)
    parser.add_argument("--csv",  default=DEFAULT_CSV, help="Path file CSV output")
    args = parser.parse_args()

    csv_file, writer = open_csv(args.csv)

    total  = 0
    saved  = 0
    errors = 0

    # Graceful shutdown (Ctrl+C)
    def _sig(sig, frame):
        print(f"\n[INFO] Stop. Diterima={total}  Disimpan={saved}  Error={errors}")
        csv_file.close()
        sys.exit(0)
    signal.signal(signal.SIGINT,  _sig)
    signal.signal(signal.SIGTERM, _sig)

    print(f"[SERIAL] Koneksi ke {args.port} @ {args.baud} baud ...")
    try:
        ser = serial.Serial(args.port, args.baud, timeout=2)
        time.sleep(1.5)   # tunggu ESP32 selesai reset
        ser.reset_input_buffer()
        print("[SERIAL] Terhubung. Menunggu data DATA:{...} ...\n")
    except serial.SerialException as e:
        print(f"[ERROR] Gagal buka port {args.port}: {e}")
        csv_file.close()
        sys.exit(1)

    while True:
        try:
            raw = ser.readline()
            if not raw:
                continue
            line = raw.decode("utf-8", errors="replace").strip()
        except serial.SerialException as e:
            print(f"[SERIAL] Error: {e}")
            time.sleep(1)
            continue

        # Baris debug dari ESP32 (tidak berprefix DATA:)
        if not line.startswith(DATA_PREFIX):
            if line:
                print(f"  [ESP32] {line}")
            continue

        total += 1
        json_str = line[len(DATA_PREFIX):]

        try:
            d = json.loads(json_str)
        except json.JSONDecodeError as e:
            errors += 1
            print(f"[PARSE] Error JSON: {e} | raw: {json_str}")
            continue

        received_at = datetime.now().isoformat(timespec="milliseconds")

        try:
            write_row(writer, csv_file, received_at, d)
            saved += 1
        except OSError as e:
            errors += 1
            print(f"[CSV] Write error: {e}")

        if PRINT_EVERY > 0 and total % PRINT_EVERY == 0:
            anomaly_str = "⚠ ANOMALI" if d.get("anomaly") else "OK"
            print(
                f"[{received_at}]  ms={d.get('ms'):>8}  "
                f"T={d.get('temp'):>6.2f}°C  "
                f"vrms={d.get('vrms'):>7.3f}mm/s  "
                f"cluster={d.get('cluster')}  "
                f"dist={d.get('dist'):.4f}  "
                f"{anomaly_str}  [baris={saved}]"
            )

if __name__ == "__main__":
    main()