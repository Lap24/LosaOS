# name: Todo
# id: todo
# version: 1.0
# category: tools
# description: A tiny to-do list with five slots
window "Todo" 360 270
count = 0
input item 20 20 230 "New task" on_add
button add 260 20 80 26 "Add" on_add
label l1 20 70 ""
label l2 20 96 ""
label l3 20 122 ""
label l4 20 148 ""
label l5 20 174 ""
button clr 20 215 110 28 "Clear all" on_clear
on_add:
    if len(text(item)) > 0
        if count < 5
            count = count + 1
            if count == 1
                set l1 "1. " + text(item)
            end
            if count == 2
                set l2 "2. " + text(item)
            end
            if count == 3
                set l3 "3. " + text(item)
            end
            if count == 4
                set l4 "4. " + text(item)
            end
            if count == 5
                set l5 "5. " + text(item)
            end
            set item ""
        end
    end
on_clear:
    count = 0
    set l1 ""
    set l2 ""
    set l3 ""
    set l4 ""
    set l5 ""
