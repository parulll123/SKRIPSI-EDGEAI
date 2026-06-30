import serial
import csv
from datetime import datetime

SERIAL_PORT = "COM17"   # ganti sesuai port ESP32 kamu
BAUD_RATE = 115200
CSV_FILE = "02_data_suhu_max6675.csv"

ser = serial.Serial(SERIAL_PORT, BAUD_RATE, timeout=1)

with open(CSV_FILE, mode="a", newline="") as file:
    writer = csv.writer(file)

    # Header CSV dari komputer
    writer.writerow([
        "timestamp_pc",
        "millis_esp32",
        "raw_c",
        "offset_c",
        "calibrated_c",
        "stable_c"
    ])

    print("Logging dimulai...")
    print("Tekan CTRL + C untuk berhenti.\n")

    while True:
        line = ser.readline().decode("utf-8", errors="ignore").strip()

        if not line:
            continue

        # Lewati header dari ESP32
        if line.startswith("millis_esp32"):
            print(line)
            continue

        data = line.split(",")

        if len(data) == 5:
            timestamp_pc = datetime.now().strftime("%Y-%m-%d %H:%M:%S")

            writer.writerow([
                timestamp_pc,
                data[0],
                data[1],
                data[2],
                data[3],
                data[4]
            ])

            file.flush()
            print(timestamp_pc + "," + line)