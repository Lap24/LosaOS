# name: Guess
# id: guess
# version: 1.0
# category: games
# description: Guess the secret number between 1 and 100
window "Guess the number" 340 200
n = 0
label info 20 16 "I am thinking of a number from 1 to 100"
input g 20 50 120 "" on_guess
button b 150 50 90 26 "Guess" on_guess
label res 20 100 ""
label tries 20 130 "Tries: 0"
button nb 20 160 120 28 "New game" on_new
start:
    target = rnd(100) + 1
    n = 0
on_new:
    call start
    set res "New number picked!"
    set tries "Tries: 0"
on_guess:
    v = num(text(g))
    n = n + 1
    set tries "Tries: " + n
    if v == target
        set res "Correct! You needed " + n + " tries"
    else
        if v < target
            set res v + " is too low"
        else
            set res v + " is too high"
        end
    end
