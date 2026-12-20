# name: Stopwatch
# id: stopwatch
# version: 1.0
# category: tools
# description: Start, stop and reset a stopwatch
window "Stopwatch" 300 150
running = 0
elapsed = 0
t0 = 0
label disp 20 20 "0.0 s"
button startb 20 80 80 30 "Start" on_start
button stopb 110 80 80 30 "Stop" on_stop
button resetb 200 80 80 30 "Reset" on_reset
timer 100 on_tick
on_start:
    if running == 0
        running = 1
        t0 = ticks() - elapsed
    end
on_stop:
    running = 0
on_reset:
    running = 0
    elapsed = 0
    set disp "0.0 s"
on_tick:
    if running
        elapsed = ticks() - t0
        set disp str(elapsed / 100) + "." + str((elapsed % 100) / 10) + " s"
    end
