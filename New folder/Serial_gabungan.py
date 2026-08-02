"""
serial.py — Logger CSV untuk sketch akuisisi suhu+getaran gabungan (versi 2).

Perbaikan dari versi 1:
- TIDAK lagi menunggu header dari ESP32. Script menulis header sendiri,
  jadi kamu bisa mulai merekam KAPAN SAJA (meski ESP32 sudah jalan lama).
- Setiap baris valid ber-17-kolom langsung direkam + timestamp_pc.

Pakai:
    1. TUTUP Serial Monitor Arduino/PlatformIO dulu (port tak bisa dipakai 2x).
    2. Sesuaikan PORT di bawah.
    3. python serial.py
    4. Tekan Ctrl+C untuk berhenti.

Butuh: pip install pyserial
"""

import csv
import time
from datetime import datetime

import serial  # pip install pyserial

# ============================ KONFIGURASI ============================
PORT = "COM17"                 # Windows: "COM5" | Linux: "/dev/ttyUSB0" / "/dev/ttyACM0" | Mac: "/dev/cu.usbserial-xxxx"
BAUD = 115200
OUTPUT_FILE = "02_data_normal_gabungan.csv"
# ====================================================================

# Header sama persis dengan urutan kolom dari ESP32 (ditulis oleh script ini).
HEADER = [
    "timestamp_pc", "sample", "millis_esp32",
    "raw_c", "offset_c", "calibrated_c", "stable_c",
    "ax_g", "ay_g", "az_g", "ax_ms2", "ay_ms2", "az_ms2",
    "vx_mm_s", "vy_mm_s", "vz_mm_s", "v_total_mm_s", "v_rms_mm_s",
]
N_DATA_COLS = 17              # jumlah kolom dari ESP32 (tanpa timestamp_pc)


def is_data_row(cols):
    """True jika baris benar-benar baris data numerik 17 kolom."""
    if len(cols) != N_DATA_COLS:
        return False
    try:
        int(cols[0])          # sample = integer
        int(cols[1])          # millis = integer
        float(cols[16])       # v_rms = float -> pastikan baris utuh
        return True
    except ValueError:
        return False


def main():
    try:
        ser = serial.Serial(PORT, BAUD, timeout=2)
    except serial.SerialException as e:
        print(f"GAGAL buka {PORT}: {e}")
        print("-> Pastikan Serial Monitor sudah DITUTUP dan PORT benar.")
        return

    time.sleep(2)             # beri waktu jika ESP32 auto-reset
    ser.reset_input_buffer()  # buang baris parsial pertama (header kita tulis sendiri)

    row_count = 0
    print(f"Merekam ke '{OUTPUT_FILE}' dari {PORT} @ {BAUD} baud ...")
    print("Tekan Ctrl+C untuk berhenti.\n")

    with open(OUTPUT_FILE, "w", newline="") as f:
        writer = csv.writer(f)
        writer.writerow(HEADER)   # tulis header LANGSUNG, tak menunggu ESP32
        f.flush()

        try:
            while True:
                line = ser.readline().decode("utf-8", "ignore").strip()
                if not line:
                    continue

                cols = line.split(",")
                if not is_data_row(cols):
                    # lewati header ESP32 / baris parsial / teks lain
                    continue

                ts = datetime.now().strftime("%Y-%m-%d %H:%M:%S")
                writer.writerow([ts] + cols)
                f.flush()

                row_count += 1
                if row_count % 100 == 0:
                    print(f"  {row_count} baris | suhu={cols[5]} C  v_rms={cols[16]} mm/s")

        except KeyboardInterrupt:
            print(f"\nSelesai. Total {row_count} baris tersimpan di '{OUTPUT_FILE}'.")
        finally:
            ser.close()


if __name__ == "__main__":
    main()