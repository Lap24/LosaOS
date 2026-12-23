# Apps, the App Store and updates

## Where things come from
| What | Source | How it gets into Losa OS |
|---|---|---|
| Apps | https://github.com/Lap24/losa-os-apps (every `*.las` file, any folder) | `buildiso.ps1` downloads the repo and bundles it into the ISO (`/var/lib/losa/repo`). The App Store and `apt` install from that bundle. |
| OS updates | Releases of https://github.com/Lap24/LosaOS : an asset named `losa-update-<version>.tar` | `buildiso.ps1` downloads the latest release asset into `/var/lib/losa/updates`. Settings > System and `update apply` install it: files in the tar **replace** existing files or are **added**. |

The OS itself cannot download from GitHub yet (it has no network driver/TCP-IP/TLS stack). The repo and releases are
fetched on your PC at build time. Rebuild the ISO (`buildiso.bat`) to pick up newly pushed apps and releases.
`buildiso.bat -NoSync` builds without contacting GitHub.

## Publishing an app (losa-os-apps)
Put a `.las` file anywhere in the repo. The first lines are the header:
```
# name: My App
# id: myapp            (letters, digits, - _ ; defaults to the file name)
# version: 1.0         (bump it to make "apt upgrade" / the Updates tab offer the new version)
# category: tools
# description: One line shown in the store
```
`apps/repo-samples/*.las` in the OS source are examples (hello, paint, stopwatch, todo, guess); copy them into your repo.

## Publishing an OS update (LosaOS releases)
1. Make a folder that mirrors the Losa OS file system (`etc/packages.idk`, `apps/..`, `var/lib/losa/repo/..`, `usr/share/..`).
2. `.\tools\make-update.ps1 -Version 0.2.0 -Source .\update-files` -> `dist\losa-update-0.2.0.tar`
3. Create a GitHub Release on Lap24/LosaOS and attach that file. Rebuild the ISO to bundle it.
Notes: the version must be higher than the installed one (`/etc/losa-version`). Files under `boot/` (kernel) are stored but
only take effect when a new ISO is built - a running kernel cannot replace itself.

## Terminal commands
`apt update | list | search <w> | show <app> | install <app>... | remove <app>... | upgrade`, `update`, `update apply`.
`apt install chrome` explains that Linux packages need a Linux userland, which Losa OS does not have.

## LosaScript reference
```
window "Title" W H                         window size (content area)
label  id x y "text"                       text
button id x y w h "text" handler           button; calls handler when clicked
input  id x y w "initial" [handler]        text box; handler runs on Enter
canvas id x y w h handler                  drawing area; handler gets mx, my, btn (1 while pressed)
checkbox id x y "text" [handler]            tick box (checked(id) = 1/0)
slider id x y w min max handler            slider (value(id)); handler runs while dragging
progress id x y w h                        progress bar, 0..100 (set id n)
rect   x y w h 0xRRGGBB                    coloured box
timer  ms handler        onkey handler     periodic handler / key handler (variable: key)
handler_name:                              starts a handler (a block of statements until the next label)
  x = expr            set id expr          variables / change text of label, button, input
  if expr ... else ... end      while expr ... end      call handler      return      exit
  msgbox expr
  plot c x y col      line c x1 y1 x2 y2 col      fillrect c x y w h col      clear c col      circle c x y r col
  save key expr (remember between runs)      toast expr      title expr
expressions: numbers (123, 0xFF00FF), "strings", + - * / %, == != < > <= >=, and or not, ( )
functions:   text(id) value(id) checked(id) load("key") len(s) str(n) num(s) mid(s,start,len) chr(n) rnd(n) ticks()
             hour() minute() second() day() month() year()  sin(deg) cos(deg) (x1000)  abs(n) min(a,b) max(a,b)
```
A handler named `start` runs once when the app opens. Scripts are sandboxed: they can only touch their own window,
and a script that runs too long is stopped.
