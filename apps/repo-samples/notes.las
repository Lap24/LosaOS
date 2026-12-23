# name: Quick Notes
# id: notes
# version: 1.0
# category: tools
# description: One-line note that is remembered between sessions (save/load)
window "Quick Notes" 380 170
label t 20 14 "Your note (stored in /var/lib/losa/appdata):"
input note 20 44 340 "" on_save
button sv 20 90 100 30 "Save" on_save
label st 140 98 ""
start:
    set note load("note")
on_save:
    save note text(note)
    set st "Saved!"
    toast "Note saved"
