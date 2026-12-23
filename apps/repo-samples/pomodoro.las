# name: Pomodoro
# id: pomodoro
# version: 1.0
# category: tools
# description: 25 minute focus timer with a progress bar
window "Pomodoro" 320 200
total = 1500
left = 1500
running = 0
label ph 20 14 "Focus session"
progress bar 20 44 280 16
label tm 20 72 "25:00"
button go 20 120 100 32 "Start" on_go
button rs 130 120 100 32 "Reset" on_reset
timer 1000 on_tick
on_go:
    running = 1 - running
    if running
        set go "Pause"
    else
        set go "Start"
    end
on_reset:
    running = 0
    left = total
    set go "Start"
    call fmt
on_tick:
    if running
        left = left - 1
        call fmt
        if left <= 0
            running = 0
            left = total
            set go "Start"
            toast "Pomodoro finished - take a break!"
        end
    end
fmt:
    m = left / 60
    s = left % 60
    ss = str(s)
    if s < 10
        ss = "0" + ss
    end
    set tm str(m) + ":" + ss
    set bar (total - left) * 100 / total
