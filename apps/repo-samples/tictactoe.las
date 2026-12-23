# name: Tic Tac Toe
# id: tictactoe
# version: 1.0
# category: games
# description: Two players, one board - X goes first
window "Tic Tac Toe" 300 360
turn = 1
over = 0
moves = 0
c0 = 0
c1 = 0
c2 = 0
c3 = 0
c4 = 0
c5 = 0
c6 = 0
c7 = 0
c8 = 0
button b0 20 20 80 80 "" p0
button b1 110 20 80 80 "" p1
button b2 200 20 80 80 "" p2
button b3 20 110 80 80 "" p3
button b4 110 110 80 80 "" p4
button b5 200 110 80 80 "" p5
button b6 20 200 80 80 "" p6
button b7 110 200 80 80 "" p7
button b8 200 200 80 80 "" p8
label status 20 296 "X to play"
button nb 190 290 90 32 "New game" on_new
on_new:
    turn = 1
    over = 0
    moves = 0
    c0 = 0
    set b0 ""
    c1 = 0
    set b1 ""
    c2 = 0
    set b2 ""
    c3 = 0
    set b3 ""
    c4 = 0
    set b4 ""
    c5 = 0
    set b5 ""
    c6 = 0
    set b6 ""
    c7 = 0
    set b7 ""
    c8 = 0
    set b8 ""
    set status "X to play"
p0:
    if c0 == 0
        if over == 0
            c0 = turn
            if turn == 1
                set b0 "X"
            else
                set b0 "O"
            end
            moves = moves + 1
            call after
        end
    end
p1:
    if c1 == 0
        if over == 0
            c1 = turn
            if turn == 1
                set b1 "X"
            else
                set b1 "O"
            end
            moves = moves + 1
            call after
        end
    end
p2:
    if c2 == 0
        if over == 0
            c2 = turn
            if turn == 1
                set b2 "X"
            else
                set b2 "O"
            end
            moves = moves + 1
            call after
        end
    end
p3:
    if c3 == 0
        if over == 0
            c3 = turn
            if turn == 1
                set b3 "X"
            else
                set b3 "O"
            end
            moves = moves + 1
            call after
        end
    end
p4:
    if c4 == 0
        if over == 0
            c4 = turn
            if turn == 1
                set b4 "X"
            else
                set b4 "O"
            end
            moves = moves + 1
            call after
        end
    end
p5:
    if c5 == 0
        if over == 0
            c5 = turn
            if turn == 1
                set b5 "X"
            else
                set b5 "O"
            end
            moves = moves + 1
            call after
        end
    end
p6:
    if c6 == 0
        if over == 0
            c6 = turn
            if turn == 1
                set b6 "X"
            else
                set b6 "O"
            end
            moves = moves + 1
            call after
        end
    end
p7:
    if c7 == 0
        if over == 0
            c7 = turn
            if turn == 1
                set b7 "X"
            else
                set b7 "O"
            end
            moves = moves + 1
            call after
        end
    end
p8:
    if c8 == 0
        if over == 0
            c8 = turn
            if turn == 1
                set b8 "X"
            else
                set b8 "O"
            end
            moves = moves + 1
            call after
        end
    end
after:
    call check
    if over == 0
        if moves == 9
            set status "Draw!"
            over = 1
        else
            turn = 3 - turn
            if turn == 1
                set status "X to play"
            else
                set status "O to play"
            end
        end
    end
check:
    if c0 == turn and c1 == turn and c2 == turn
        over = 1
        if turn == 1
            set status "X wins!"
        else
            set status "O wins!"
        end
    end
    if c3 == turn and c4 == turn and c5 == turn
        over = 1
        if turn == 1
            set status "X wins!"
        else
            set status "O wins!"
        end
    end
    if c6 == turn and c7 == turn and c8 == turn
        over = 1
        if turn == 1
            set status "X wins!"
        else
            set status "O wins!"
        end
    end
    if c0 == turn and c3 == turn and c6 == turn
        over = 1
        if turn == 1
            set status "X wins!"
        else
            set status "O wins!"
        end
    end
    if c1 == turn and c4 == turn and c7 == turn
        over = 1
        if turn == 1
            set status "X wins!"
        else
            set status "O wins!"
        end
    end
    if c2 == turn and c5 == turn and c8 == turn
        over = 1
        if turn == 1
            set status "X wins!"
        else
            set status "O wins!"
        end
    end
    if c0 == turn and c4 == turn and c8 == turn
        over = 1
        if turn == 1
            set status "X wins!"
        else
            set status "O wins!"
        end
    end
    if c2 == turn and c4 == turn and c6 == turn
        over = 1
        if turn == 1
            set status "X wins!"
        else
            set status "O wins!"
        end
    end
