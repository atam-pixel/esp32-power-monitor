import serial, csv, time, re

PORT = "/dev/cu.usbserial-10"
BAUD = 115200
pattern = re.compile(r"Voltage:\s*([-\d.]+)\s*V\s+Current:\s*([-\d.]+)\s*A\s+Temp:\s*([-\d.]+)\s*C")

filename = f"discharge_{time.strftime('%Y-%m-%d_%H-%M')}.csv"   # NEW: unique name per run

with serial.Serial(PORT, BAUD, timeout=2) as ser, open(filename, "w", newline="") as f:   # CHANGED: no quotes
    writer = csv.writer(f)
    writer.writerow(["time_s", "voltage_V", "current_A", "temp_C"])
    start = time.time()
    print(f"Logging to {filename}... press Ctrl+C to stop")   # CHANGED: shows the name
    try:
        while True:
            line = ser.readline().decode(errors="ignore").strip()
            match = pattern.search(line)
            if match:
                t = round(time.time() - start, 1)
                writer.writerow([t, *match.groups()])
                f.flush()   # save to disk every line, so nothing is lost
                print(t, *match.groups())
    except KeyboardInterrupt:
        print(f"Stopped. Saved {filename}")   # CHANGED: real filename