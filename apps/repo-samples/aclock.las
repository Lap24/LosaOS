# name: Analog Clock
# id: aclock
# version: 1.0
# category: tools
# description: Analog and digital clock drawn on a canvas with sin/cos
window "Analog Clock" 300 340
canvas face 20 16 260 260 on_none
label digital 100 290 ""
timer 500 on_tick
start:
    call on_tick
on_none:
    return
on_tick:
    clear face 0xFFFFFF
    circle face 130 130 126 0x303848
    circle face 130 130 120 0xFFFFFF
    i = 0
    while i < 12
        a = i * 30
        x0 = 130 + sin(a) * 100 / 1000
        y0 = 130 - cos(a) * 100 / 1000
        x1 = 130 + sin(a) * 116 / 1000
        y1 = 130 - cos(a) * 116 / 1000
        line face x0 y0 x1 y1 0x303848
        i = i + 1
    end
    a = (hour() % 12) * 30 + minute() / 2
    xe = 130 + sin(a) * 62 / 1000
    ye = 130 - cos(a) * 62 / 1000
    line face 130 130 xe ye 0x202838
    line face 131 130 xe ye 0x202838
    line face 130 131 xe ye 0x202838
    a = minute() * 6
    xe = 130 + sin(a) * 92 / 1000
    ye = 130 - cos(a) * 92 / 1000
    line face 130 130 xe ye 0x2050C0
    line face 131 130 xe ye 0x2050C0
    a = second() * 6
    xe = 130 + sin(a) * 106 / 1000
    ye = 130 - cos(a) * 106 / 1000
    line face 130 130 xe ye 0xE03030
    circle face 130 130 6 0x303848
    m = minute()
    ms = str(m)
    if m < 10
        ms = "0" + ms
    end
    sec = second()
    ss = str(sec)
    if sec < 10
        ss = "0" + ss
    end
    set digital str(hour()) + ":" + ms + ":" + ss
