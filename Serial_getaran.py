import serial
import csv
from datetime import datetime

SERIAL_PORT = "COM17"   # ganti sesuai port ESP32 kamu
BAUD_RATE = 115200
CSV_FILE = "09_data_getaran_mpu6050_mm_s.csv"

ser = serial.Serial(SERIAL_PORT, BAUD_RATE, timeout=1)

with open(CSV_FILE, mode="a", newline="") as file:
    writer = csv.writer(file)

    # Header CSV dari komputer
    writer.writerow([
        "timestamp_pc",
        "sample",
        "millis_esp32",
        "ax_g",
        "ay_g",
        "az_g",
        "ax_ms2",
        "ay_ms2",
        "az_ms2",
        "vx_mm_s",
        "vy_mm_s",
        "vz_mm_s",
        "v_total_mm_s",
        "v_rms_mm_s"
    ])

    print("Logging data getaran dimulai...")
    print("Tekan CTRL + C untuk berhenti.\n")

    JUMLAH_KOLOM = 13

    try:
        while True:
            line = ser.readline().decode("utf-8", errors="ignore").strip()

            if not line:
                continue

            # Lewati header dari ESP32
            if line.startswith("sample"):
                print(line)
                continue

            data = line.split(",")

            # Data dari ESP32 harus berjumlah 13 kolom:
            # sample,time_ms,ax_g,ay_g,az_g,ax_ms2,ay_ms2,az_ms2,
            # vx_mm_s,vy_mm_s,vz_mm_s,v_total_mm_s,v_rms_mm_s
            #
            # Kadang baris serial nyambung dengan sisa baris sebelumnya
            # (akibat noise/buffer di baud rate tinggi), sehingga jumlah
            # kolom jadi lebih dari 13. Kalau begitu, ambil 13 kolom
            # TERAKHIR saja karena itu adalah data yang utuh & terbaru.
            if len(data) > JUMLAH_KOLOM:
                data = data[-JUMLAH_KOLOM:]
            elif len(data) < JUMLAH_KOLOM:
                print(f"[SKIP] Baris terpotong ({len(data)} kolom): {line}")
                continue

            try:
                # Pastikan semua nilai memang angka yang valid
                [float(x) for x in data]
            except ValueError:
                print(f"[SKIP] Baris tidak valid (gagal parse angka): {line}")
                continue

            timestamp_pc = datetime.now().strftime("%Y-%m-%d %H:%M:%S")

            writer.writerow([
                timestamp_pc,
                data[0],   # sample
                data[1],   # millis_esp32
                data[2],   # ax_g
                data[3],   # ay_g
                data[4],   # az_g
                data[5],   # ax_ms2
                data[6],   # ay_ms2
                data[7],   # az_ms2
                data[8],   # vx_mm_s
                data[9],   # vy_mm_s
                data[10],  # vz_mm_s
                data[11],  # v_total_mm_s
                data[12]   # v_rms_mm_s
            ])

            file.flush()
            print(timestamp_pc + "," + ",".join(data))

    except KeyboardInterrupt:
        print("\nLogging dihentikan oleh user.")

    finally:
        ser.close()
        print("Serial ditutup. Data tersimpan di:", CSV_FILE)