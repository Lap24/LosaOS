# name: Paint
# id: paint
# version: 1.0
# category: graphics
# description: Draw with the mouse - pick a color or erase
window "Paint" 460 390
col = 0x000000
lastx = -1
lasty = -1
button b1 12 10 60 26 "Black" on_black
button b2 78 10 60 26 "Red" on_red
button b3 144 10 60 26 "Blue" on_blue
button b4 210 10 60 26 "Green" on_green
button b5 276 10 66 26 "Erase" on_erase
button b6 348 10 80 26 "Clear" on_clear
canvas pad 20 50 420 300 on_pad
on_black:
    col = 0x000000
on_red:
    col = 0xE03030
on_blue:
    col = 0x2050E0
on_green:
    col = 0x20A040
on_erase:
    col = 0xFFFFFF
on_clear:
    clear pad 0xFFFFFF
on_pad:
    if btn == 1
        if lastx >= 0
            line pad lastx lasty mx my col
        end
        fillrect pad mx my 2 2 col
        lastx = mx
        lasty = my
    else
        lastx = -1
    end
