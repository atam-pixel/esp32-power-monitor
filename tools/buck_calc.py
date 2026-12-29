V_IN = 12.0      # volts
V_OUT = 5.0      # volts
L = 100e-6       # henries (100 µH)

D = V_OUT/V_IN          # duty cycle
V_L = V_IN - V_OUT      # voltage across the inductor(switch on)

for f in [25_000, 50_000, 100_000, 200_000]:      # switching frequencies in Hz
    ripple = (V_L*D)/(L*f)                                 # ripple current in amps
    print(f"{f/1000:>5.0f} kHz:  D = {D:.3f}   ripple = {ripple:.3f} A")