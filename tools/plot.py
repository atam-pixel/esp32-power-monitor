import pandas as pd
import matplotlib.pyplot as plt

df = pd.read_csv("discharge.csv")
df["time_min"] = df["time_s"] / 60

# Energy delivered: add up power (V x I) over each small time step
dt_h = df["time_s"].diff().fillna(0) / 3600
energy_wh = (df["voltage_V"] * df["current_A"] * dt_h).sum()
charge_mah = (df["current_A"] * dt_h).sum() * 1000

fig, ax = plt.subplots(3, 1, figsize=(8, 8), sharex=True)
ax[0].plot(df["time_min"], df["voltage_V"], color="tab:blue")
ax[0].set_ylabel("Voltage (V)")
ax[1].plot(df["time_min"], df["current_A"], color="tab:orange")
ax[1].set_ylabel("Current (A)")
ax[2].plot(df["time_min"], df["temp_C"], color="tab:red")
ax[2].set_ylabel("Load temp (°C)")
ax[2].set_xlabel("Time (minutes)")
fig.suptitle(f"60-min load test: 4×AA NiMH into 20 Ω  |  {energy_wh:.2f} Wh, {charge_mah:.0f} mAh delivered")
for a in ax:
    a.grid(alpha=0.3)
plt.tight_layout()
plt.savefig("discharge_plot.png", dpi=150)

print(f"Energy delivered: {energy_wh:.2f} Wh")
print(f"Charge delivered: {charge_mah:.0f} mAh")
print(f"Voltage: {df['voltage_V'].iloc[0]:.3f} V -> {df['voltage_V'].iloc[-1]:.3f} V")
print(f"Temp: {df['temp_C'].iloc[0]:.1f} C -> {df['temp_C'].iloc[-1]:.1f} C")
print("Saved discharge_plot.png")