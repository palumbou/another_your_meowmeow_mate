# Come testare aymm

> **Lingue disponibili**: [English](testing.md) | [Italiano (corrente)](testing.it.md)


Questa pagina copre tre cose:

1. Smoke test rapidi che non richiedono una sessione Wayland.
2. Il test visivo completo sotto Hyprland (cursor chase + multi-monitor +
   notifiche).
3. Cosa c'è nei tarball pre-buildati e su che sistemi girano.

Per eseguire i test di regressione dalla root del progetto:

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j
ctest --test-dir build --output-on-failure
```

Se Sway, Bash, jq e dbus-run-session sono disponibili durante configurazione ed esecuzione, CTest avvia un desktop virtuale privato e prova visibilità, Pomodoro, Waybar e uscita. Con grim nel PATH verifica anche i pixel prima e dopo aver nascosto il gatto. Per misurare il processo su un output virtuale 1920×1080 usa:

```sh
dbus-run-session -- bash tests/headless.sh build/aymm --measure
```

Il test Wayland di CTest avvia due monitor affiancati. Con `grim` verifica
che all’avvio il gatto compaia su uno solo dei due monitor, anche quando
il compositor comunica le posizioni logiche tramite `xdg-output`.

## 1. Smoke test (no Hyprland)

Funzionano in una shell qualsiasi su qualsiasi Linux:

```sh
./build/aymm --version
./build/aymm --help
./build/aymm waybar-status        # JSON, anche a daemon fermo
```

Atteso:
- `--version` stampa `aymm <version>+<hash> (<commit-date>)`
- `waybar-status` stampa JSON valido che termina con `"percentage":0`
- A daemon fermo, il tooltip mostra `Pomodoro: stopped`. Solo nella variante
  `feature/queen-bianca-mode` l’account effettivo `bianca` vede
  `Queen's Pomodoro: stopped`. Verifica il nome con `id -un`.

Genera le tavole delle pose, delle stagioni e del passo in entrambi i versi.

```sh
cmake --build build --target render_test
./build/render_test --poses build/anteprima-gatti.png
./build/render_test --scenes build/anteprima-scene.png
./build/render_test --walk build/passi.png
```

Il test `christmas_calendar` verifica l’inizio del tema alla mezzanotte
locale del 15 novembre e la fine alla mezzanotte del 7 gennaio.
La tavola `passi.png` mostra gli otto fotogrammi della camminata.
Per misurare il gruppo su due monitor virtuali 4K:

```sh
AYMM_TEST_CATS=3 AYMM_TEST_OUTPUTS=2 AYMM_TEST_WIDTH=3840 AYMM_TEST_HEIGHT=2160 \
  dbus-run-session -- bash tests/headless.sh build/aymm --measure
```

## 2. Test completo su Hyprland

Serve una sessione Hyprland in esecuzione. aymm si aspetta:

- `$HYPRLAND_INSTANCE_SIGNATURE` settato nell'environment (Hyprland lo
  setta automaticamente nella sua sessione).
- Il socket IPC in
  `$XDG_RUNTIME_DIR/hypr/$HYPRLAND_INSTANCE_SIGNATURE/.socket.sock`.

### 2.1 Avvia il daemon

Da un terminale **dentro** la sessione Hyprland, **come tuo utente
normale** (non via `sudo` o `su -`, che strippano le env Wayland):

```sh
./build/aymm -c examples/aymm.conf
```

L’esempio avvia tre gatti con mantelli diversi. Muovi il mouse per
osservare il passo del primo gatto. Gli altri giocano, riposano e si spostano
in autonomia. Durante le feste fermati per cinque
secondi. Controlla che il gatto principale si giri verso una delle due
palline più basse. Solo quella toccata deve oscillare di più. Dopo un
riposino può cambiare lato. Muovi il mouse per interrompere il gioco.
Cerca l’albero in basso al centro dello schermo principale. Trascinalo fino
al bordo con il tasto sinistro e verifica che il gatto raggiunga ancora una
pallina. Fai clic destro sull’albero per *Jingle Bells* e sul gatto principale
per le attività.

<details>
<summary>Come provare la sorpresa musicale dell’albero</summary>

Tieni premuto il tasto sinistro sull’albero e fai clic destro. Il coro dei
gatti deve sostituire *Jingle Bells*. Ripeti il clic destro tenendo premuto
il sinistro e verifica che il coro prosegua senza ricominciare. Rilascia il
sinistro e fai clic destro per tornare a *Jingle Bells*.

Con tre gatti, controlla che tutti si siedano sul posto e aprano la bocca
a ogni «miao». Muovi il puntatore durante il coro. I gatti devono restare
seduti fino alla fine o al cambio di brano, poi riprendere a muoversi.
Con un pacchetto PNG puoi definire `anim.sing` in `sheet.conf` con quattro
fotogrammi in ordine di bocca chiusa, socchiusa, aperta e arrotondata.
Se manca questa animazione, il gatto principale usa `anim.idle`.

</details>

Fuori dal focus puoi sentire un miagolio ogni 20–45 secondi.
Con `sound_enabled=false` puoi ancora trascinare l’albero ed entrambi i
brani restano muti.

Con **più monitor**, trascina il cursore su un output secondario: il pet
deve apparire sul monitor dove c'è il cursore e sparire dall'altro.
Questo valida l'overlay multi-output.

Se non vedi nulla o ottieni un errore su stderr, vedi
[cursor-providers.it.md](cursor-providers.it.md) — la causa più comune è
lanciare il binario come root (env strippate) o fuori da una sessione
Wayland.

### 2.2 Pilota il daemon da un altro terminale

Apri un secondo terminale (anche quello come tuo utente, dentro la
sessione Wayland) e:

```sh
./build/aymm status              # leggibile
./build/aymm toggle              # mostra/nascondi pet
./build/aymm pomodoro start      # focus session
./build/aymm pomodoro status     # 'focus 24:59' o simile
./build/aymm pomodoro skip       # salta a break — fa partire una notifica
./build/aymm pomodoro stop
./build/aymm quit                # daemon esce, gatto saluta
```

`pomodoro skip` è il modo più rapido di verificare il path delle
**notifiche**: triggera una transizione di fase istantanea, che fa
partire `notify-send -u normal -a aymm ...`. Assicurati di avere un
notification daemon in esecuzione (`mako`, `swaync`, `dunst`, …) e
`notify-send` su `$PATH`. Il gatto mostra anche un fumetto on-screen
per gli stessi eventi.

### 2.3 Valida il JSON Waybar in live

Mentre il daemon è in esecuzione:

```sh
./build/aymm pomodoro start
./build/aymm waybar-status        # adesso parla col daemon
# {"text":"🐈 24:58","tooltip":"Pomodoro: focus session — 24:58 remaining","class":"focus","percentage":0}
```

Inserisci `examples/waybar-module.jsonc` nella tua config Waybar e
ricarica Waybar (`pkill -SIGUSR2 waybar`). Il modulo dovrebbe ora
mostrare il timer live; click sx alterna Pomodoro, click dx alterna il
pet, click centrale termina il daemon.

### 2.4 Autostart Hyprland

Per Hyprland 0.57 copia l’[esempio Lua](../examples/hyprland-autostart.lua) in `~/.config/hypr/hyprland.lua`. Il gatto partirà al prossimo accesso. Per le installazioni che usano ancora Hyprlang è disponibile l’[esempio precedente](../examples/hyprland-autostart.conf).

### 2.5 Sprite sheet custom (opzionale)

Il gatto procedurale è il default. Per usare la tua arte, metti un PNG
in `share/aymm/sprites/default/` (accanto a `sheet.conf`), aggiorna
`image=` per matchare il nome file, e setta `sprite_dir=...` nella
config (o passa `--config` che la imposta). Vedi
[sprite-format.it.md](sprite-format.it.md) per la reference del manifest.

## 3. Verifica del pacchetto estratto

Esegui le prove come utente normale dalla cartella dei sorgenti. Imposta
`prefix` sul percorso estratto che contiene `bin/aymm`. Per NixOS segui
`INSTALL.txt` e usa `prefix=./result`. Per installazioni personalizzate imposta
`-DCMAKE_INSTALL_PREFIX=/percorso` in fase di configurazione. Il servizio
systemd usa quel percorso.

```sh
prefix=/path/to/unpacked/usr
"$prefix/bin/aymm" --version
AYMM_TEST_CATS=3 AYMM_TEST_OUTPUTS=2 dbus-run-session -- bash tests/headless.sh "$prefix/bin/aymm"
```

Il test richiede Sway con `swaymsg`, Bash, jq e `dbus-run-session`.
Con `grim` controlla anche i pixel del desktop virtuale. Un sostituto
temporaneo di `pw-play` verifica che il programma trovi un miagolio e
ne richieda la riproduzione. Per verificare l’uscita audio e il movimento
del mouse su Hyprland segui le prove della sezione 2.

## 4. Prove degli altri desktop Wayland

Per i [requisiti delle singole sessioni](cursor-providers.it.md) usa un
terminale del desktop in prova. Per GNOME attiva prima l'estensione
seguendo il [README](../README.it.md#attivare-lestensione-gnome).

```sh
./build/aymm -c examples/aymm.conf
```

1. Controlla la riga `cursor provider`. Su Plasma deve indicare `KWin`,
   su GNOME `GNOME Shell`, su Wayfire con IPC `Wayfire` e su Sway
   compatibile `Wayland cursor session`.
2. Attraversa due monitor, anche con scale diverse. Verifica che il gatto
   segua il puntatore. Prova il clic su una finestra fuori dai gatti.
3. Prova il clic destro sul gatto. A Natale sposta l'albero col sinistro
   e avvia la musica col destro. Ripeti con `cat_count=3`.
4. In un secondo terminale esegui `./build/aymm toggle` due volte,
   poi `./build/aymm quit`. Alla chiusura i clic devono tornare alle finestre.
5. Con `cursor_source=null` ripeti la prova senza inseguimento.
   Su GNOME senza estensione deve apparire il comando per abilitarla.

Puoi ripetere il test automatico Sway con rilevamento della sorgente.
La sessione virtuale senza mouse controlla il rendering e i comandi.
Per verificare le coordinate serve un puntatore reale o simulato.

```sh
AYMM_TEST_CURSOR=auto AYMM_TEST_OUTPUTS=2 AYMM_TEST_CATS=3 dbus-run-session -- bash tests/headless.sh ./build/aymm
```
