# name: Hello
# id: hello
# version: 1.0
# category: demo
# description: Greets you and counts clicks - a first LosaScript example
window "Hello" 380 220
n = 0
label title 20 16 "Hello from LosaScript!"
label nm 20 54 "Name:"
input who 76 50 164 "" on_greet
button greet 250 50 110 28 "Greet" on_greet
label out 20 96 ""
button count 20 140 140 30 "Count clicks" on_count
label cnt 180 148 "Clicks: 0"
on_greet:
    set out "Nice to meet you, " + text(who) + "!"
on_count:
    n = n + 1
    set cnt "Clicks: " + n
