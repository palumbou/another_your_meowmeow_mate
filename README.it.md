# Another Your MeowMeow Mate

> **Lingue disponibili**: [English](README.md) | [Italiano (corrente)](README.it.md)

Un desktop pet Wayland-native che insegue il cursore — ispirato
a oneko, senza X11/XWayland nello stack.

```
                 ╱╲___╱╲
                ( -    - )       insegue il cursore
                 |  ⌒  |         livello overlay
                 ╰─────╯         Pomodoro opzionale
```

## Versione 0.2.0

L'inseguimento del cursore ora funziona anche su KDE Plasma 6, GNOME
Shell con l'estensione inclusa, Wayfire e Sway con i protocolli richiesti.
Se aggiorni da una versione precedente, imposta `cursor_source=auto`.
Consulta i [requisiti del tuo desktop](#compositor-supportati).

Il gatto insegue il cursore, si siede con la coda in movimento e
si raggomitola nella cuccia rosa. Il gatto singolo è bianco. Imposta
`cat_count` da 2 a 5 per aggiungere altri gatti. Ognuno sceglie dove
andare, quando giocare e quando dormire. A ogni avvio il gruppo estrae
mantelli diversi fra sei colori, compresi bianco e nero. L’esempio
`examples/aymm.conf` avvia tre gatti.

Dal **15 novembre al 6 gennaio inclusi** i gatti portano il cappello di
Babbo Natale e l’albero compare in basso al centro dello schermo principale.
**Trascinalo con il tasto sinistro** per spostarlo dove vuoi durante la
sessione. Poi **fai clic destro sull’albero** e ascolta cosa succede! 🎄
Un indizio per le orecchie più curiose… con due tasti del mouse puoi
far cantare anche i gatti. Si siedono dove sono e muovono il musetto
a tempo con i «miao». Finito il coro, ognuno torna alle sue attività.

Sulle sei punte dei rami dondolano le palline. Lascia fermo il mouse per
cinque secondi e il gatto principale sceglierà una delle due più basse.
Vicino al bordo sceglie il lato con spazio per giocare. Durante il focus
del Pomodoro i gatti riposano, le luci restano fisse e le palline si fermano.
Il tema segue la data locale anche a programma aperto.

Di norma sentirai un miagolio ogni **20–45 secondi** per tutto il gruppo.
Puoi cambiare l’intervallo con `meow_min_seconds` e `meow_max_seconds`.
La musica e i miagolii di ElevenLabs funzionano offline tramite `pw-play`
(PipeWire) o `paplay` (PulseAudio). Con `sound_enabled=false` puoi ancora
spostare l’albero in silenzio.

Il ramo `feature/queen-bianca-mode` personalizza i saluti e i messaggi
del Pomodoro per l’account Linux `bianca`. I gatti sono gli stessi di `master`.
Per compilare Bianca, scarica il ramo dal repository e segui le istruzioni di build.

```sh
git clone --single-branch --branch feature/queen-bianca-mode https://github.com/palumbou/another_your_meowmeow_mate.git aymm-bianca
cd aymm-bianca
```

I pacchetti PNG personali mantengono il proprio disegno per il gatto principale.

## Perché un pet Wayland-native

I fork di oneko esistenti (es. [IreneKnapp/oneko](https://github.com/IreneKnapp/oneko),
[glreno/oneko](https://github.com/glreno/oneko)) puntano direttamente a X11,
e il port Java passa comunque da XWayland sui Linux moderni. aymm è
costruito su `wlr-layer-shell-unstable-v1` e `wayland-client`, quindi
compone come overlay Wayland reale senza X server di mezzo. L'architettura
si ispira a [furudbat/wayland-vpets](https://github.com/furudbat/wayland-vpets)
(C++/CMake, layer-shell, Cairo).

La posizione globale del puntatore dipende dal compositor. Con
`cursor_source=auto` il programma sceglie la sorgente adatta alla sessione.
Su GNOME l'[estensione inclusa](#attivare-lestensione-gnome) gestisce
anche il disegno e i clic.

## Build

### Build rapido

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j
./build/aymm --version
```

Pacchetti di sistema richiesti:

| Distro   | Comando |
|----------|---------|
| NixOS    | `nix develop` (usa il flake), oppure `nix-shell -p cmake pkg-config wayland wayland-protocols wayland-scanner glib cairo pango gcc` |
| Fedora   | `sudo dnf install cmake make gcc-c++ pkgconf-pkg-config wayland-devel wayland-protocols-devel glib2-devel cairo-devel pango-devel` |
| Arch / CachyOS | `sudo pacman -S --needed base-devel cmake pkgconf wayland wayland-protocols glib2 cairo pango` |
| Debian / Ubuntu | `sudo apt install build-essential cmake pkg-config libwayland-dev wayland-protocols libwayland-bin libglib2.0-dev libcairo2-dev libpango1.0-dev` |

Le prove della 0.2.0 sulle nuove integrazioni Wayland sono state eseguite
su NixOS x86_64 in sessioni virtuali. Le prove su Fedora 45, Ubuntu 26.10
e 26.04 LTS, Debian 13, Arch Linux e CachyOS riguardano la 0.1.7.

Per l’audio con PipeWire installa `pipewire-utils` su Fedora, `pipewire-bin`
su Debian e Ubuntu o `pipewire-audio` su Arch e CachyOS. Il pacchetto Nix
include `pw-play`. In alternativa puoi usare `paplay` con PulseAudio.

### Nix

Su NixOS il percorso di installazione supportato è il flake, che risolve anche le librerie del programma.

Due opzioni equivalenti su NixOS / sistemi con nix:

```sh
# Flake (consigliato)
nix build .#aymm          # build
nix run  .#aymm           # esegui
nix develop               # shell di sviluppo con tutte le dipendenze

# shell.nix (no flake)
nix-shell                 # legge shell.nix dalla root del progetto
```

## Configurazione

Di default `aymm` cerca `$XDG_CONFIG_HOME/aymm/aymm.conf` (tipicamente
`~/.config/aymm/aymm.conf`). Il file `examples/aymm.conf` è un template
completamente commentato — copialo lì e modificalo, oppure punta `aymm` a
qualsiasi path con `-c` / `--config`:

```sh
aymm -c examples/aymm.conf            # prova l'esempio senza copiarlo
aymm --config /etc/aymm/site.conf     # config a livello sistema
aymm --config=~/aymm.conf             # accetta anche la forma con =
```

Il file di esempio contiene tutte le opzioni, tra cui queste impostazioni.

```ini
animation_name=default
cursor_source=auto
cat_count=3
sound_enabled=true
meow_min_seconds=20
meow_max_seconds=45
behavior=cursor_chase
movement_speed=8
idle_distance=24
overlay_layer=overlay
monitor=auto

enable_pomodoro=1
pomodoro_study_minutes=25
pomodoro_break_minutes=5
```

Gli sprite sheet sono opzionali — il gatto procedurale è il default.
Per sostituirlo con la tua arte, metti un PNG in
`assets/sprites/default/` (accanto a `sheet.conf`) e imposta
`sprite_dir=` nella config a quel path. Vedi
[docs/sprite-format.it.md](docs/sprite-format.it.md) e
[assets/sprites/default/README.it.md](assets/sprites/default/README.it.md).

## Autostart Hyprland

Per Hyprland 0.57 copia l’[esempio Lua](examples/hyprland-autostart.lua) in `~/.config/hypr/hyprland.lua`. Il gatto partirà al prossimo accesso. Per le installazioni che usano ancora Hyprlang è disponibile l’[esempio precedente](examples/hyprland-autostart.conf).

## Pomodoro

Avvia una sessione con un solo comando (non serve daemon prima):

```sh
aymm --pomodoro                                       # con i default
aymm --pomodoro --study-minutes 50 --break-minutes 10 # durate custom
aymm --pomodoro --focus-corner top-left               # parcheggia in alto a sx
```

Oppure controlla un daemon già in esecuzione:

```sh
aymm pomodoro start         # inizia una sessione di focus
aymm pomodoro pause
aymm pomodoro resume
aymm pomodoro skip          # salta alla fase successiva
aymm pomodoro stop
aymm pomodoro status        # leggibile umano
```

I flag CLI sovrascrivono le rispettive chiavi di config:

| Flag                                 | Chiave di config                         |
|--------------------------------------|------------------------------------------|
| `--study-minutes N`                  | `pomodoro_study_minutes`                 |
| `--break-minutes N`                  | `pomodoro_break_minutes`                 |
| `--long-break-minutes N`             | `pomodoro_long_break_minutes`            |
| `--sessions-before-long-break N`     | `pomodoro_sessions_before_long_break`    |
| `--focus-corner C`                   | `pomodoro_focus_corner`                  |

Fasi riportate da CLI / Waybar JSON: `focus`, `break`, `long_break`,
`paused`, `stopped`. In focus il gatto dorme nella cuccia nell'angolo
configurato; in break si sveglia e ricomincia a inseguire il cursore.

## Modulo Waybar

```jsonc
"custom/aymm": {
  "format": "{}",
  "return-type": "json",
  "interval": 1,
  "exec": "aymm waybar-status",
  "on-click":        "aymm pomodoro toggle",
  "on-click-right":  "aymm toggle",
  "on-click-middle": "aymm quit"
}
```

Payload prodotto:

```json
{ "text": "🐈 24:12", "tooltip": "Pomodoro: focus session — 24:12 remaining",
  "class": "focus", "percentage": 80 }
```

Se nessun daemon è in esecuzione, `aymm waybar-status` produce comunque
un payload `stopped` valido così Waybar non si lamenta.

## Sintesi CLI

```
aymm [run]                Avvia il daemon del pet (default).
aymm toggle               Mostra/nascondi su un daemon esistente.
aymm quit                 Termina il daemon esistente.
aymm status               Stato leggibile umano.
aymm waybar-status        JSON Waybar one-shot.
aymm pomodoro <cmd>       start | pause | resume | stop | skip | toggle | status
```

La CLI parla col daemon via socket AF_UNIX in
`$XDG_RUNTIME_DIR/aymm/control.sock`.

## Compositor supportati

Usa `cursor_source=auto` anche se hai già una configurazione con
`cursor_source=hyprland`. All'avvio il terminale indica quale sorgente è attiva.

| Sessione Wayland | Come funziona l'inseguimento |
|---|---|
| Hyprland | Socket IPC nativo |
| KDE Plasma 6 | Script temporaneo di KWin tramite D-Bus. Nessuna installazione manuale |
| GNOME Shell | Richiede l'estensione inclusa, anche per vedere i gatti |
| Sway e altri compositor compatibili | Eventi di posizione di `ext-image-copy-capture-v1`, se disponibili nella build e nel compositor |
| Wayfire 0.10.1 | Richiede i plugin `ipc` e `ipc-rules` e la variabile `WAYFIRE_SOCKET` |
| niri 26.04 e altri con solo layer-shell | Gatti, clic e Pomodoro funzionano. L'inseguimento globale automatico resta disattivato |

### Attivare l'estensione GNOME

Dalla radice del progetto, come utente della sessione GNOME, copia i due file.
Se usi una build installata, al posto di `integrations/gnome` usa
`<prefisso>/share/aymm/gnome/aymm@palumbou.github.io`.

```sh
dest="${XDG_DATA_HOME:-$HOME/.local/share}/gnome-shell/extensions/aymm@palumbou.github.io"
install -Dm644 -t "$dest" integrations/gnome/extension.js integrations/gnome/metadata.json
```

Esci dalla sessione e rientra. Poi esegui questi comandi.

```sh
gnome-extensions enable aymm@palumbou.github.io
./build/aymm -c examples/aymm.conf
```

L'estensione disegna i gatti sopra le finestre e comunica la posizione del
puntatore al processo collegato. Per disattivarla usa
`gnome-extensions disable aymm@palumbou.github.io`. Puoi anche lasciare
i gatti visibili e disattivare l'inseguimento con `cursor_source=null`.

Vedi la [guida alle sorgenti del cursore](docs/cursor-providers.it.md)
per i requisiti e i limiti di ogni sessione.

## Layout

```
src/
  app/            App.cpp, Config.cpp        run loop + parser config
  wayland/        OverlaySurface, GnomeOverlay   layer-shell, Cairo, GNOME Shell
  cursor/         Hyprland, KWin, Wayfire, evdev, null
  pet/            Pet, PetStateMachine,      FSM stile neko + comportamenti
                  CursorChaseBehavior,
                  PomodoroBehavior
  animation/      SpriteSheet, Animation     loader PNG + (stato,direzione)→frame
  pomodoro/       PomodoroTimer              timer puro
  waybar/         WaybarStatus               formatter JSON
  persona/        UserPersona                saluti e messaggi del Pomodoro
  cli/            Cli, ControlSocket         parser argv + canale AF_UNIX
```

## Licenza

[CC BY-NC 4.0](LICENSE) — Creative Commons Attribution-NonCommercial
4.0 International. Puoi usare, condividere e modificare per scopi non
commerciali con attribuzione. Per uso commerciale contattare prima.

L'XML di `wlr-layer-shell-unstable-v1` è vendorizzato sotto la stessa
licenza permissiva tipo MIT dell'upstream wlr-protocols.
