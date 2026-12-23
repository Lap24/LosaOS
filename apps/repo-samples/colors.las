# name: Color Mixer
# id: colors
# version: 1.0
# category: graphics
# description: Mix colors with three sliders
window "Color Mixer" 380 270
label lr 20 22 "Red"
slider r 90 20 250 0 255 on_mix
label lg 20 58 "Green"
slider g 90 56 250 0 255 on_mix
label lb 20 94 "Blue"
slider b 90 92 250 0 255 on_mix
canvas sw 20 134 340 70 on_none
label hex 20 216 ""
start:
    set r 120
    set g 80
    set b 200
    call on_mix
on_none:
    return
on_mix:
    col = value(r) * 65536 + value(g) * 256 + value(b)
    clear sw col
    set hex "RGB " + value(r) + ", " + value(g) + ", " + value(b)
