# Il puntatore su Wayland

[English](cursor-providers.md) · [Italiano](cursor-providers.it.md)

Usa `cursor_source=auto` nel file `~/.config/aymm/aymm.conf`. Se avevi
copiato un vecchio esempio, controlla che non imponga `hyprland`.
La riga `aymm: cursor provider = …` nel terminale indica la sorgente scelta.
`cursor_poll_hz` regola il ritmo dell'inseguimento. Il valore predefinito è 30.

## Come viene scelta la sorgente

Il protocollo base di Wayland consegna gli eventi del mouse alle superfici
interessate. Un gatto che vuole attraversare tutto lo schermo ha bisogno di
un'altra interfaccia. Il programma cerca le seguenti integrazioni.

- **GNOME Shell**. In assenza di layer-shell, l'[estensione](../README.it.md#attivare-lestensione-gnome)
  mostra i disegni di Cairo in piccoli riquadri e intercetta i clic solo nelle
  zone interattive. Invia la posizione al client collegato tramite il bus D-Bus
  di sessione quando cambia. Usa `monitor=auto` per tutti gli schermi.
  I gatti sono sopra le finestre, indipendentemente da `overlay_layer`.
  La disattivazione dell'estensione chiude la sessione del pet.
- **Hyprland** (`hyprland`). Legge `cursorpos` dal socket IPC individuato con
  `HYPRLAND_INSTANCE_SIGNATURE`, senza avviare `hyprctl`.
- **KDE Plasma 6** (`kwin`). Con KDE in `XDG_CURRENT_DESKTOP` o
  `KDE_FULL_SESSION`, aymm carica in KWin uno script temporaneo che osserva
  [workspace.cursorPos](https://develop.kde.org/docs/plasma/kwin/api/).
  Il file viene rimosso dopo l'avvio. Nascondere il gatto o uscire scarica lo
  script. Se il processo termina bruscamente lo script controlla ogni cinque
  secondi se il client è ancora presente. Serve l'accesso a KWin sul bus di
  sessione. Se gli script sono bloccati, resta disponibile la visualizzazione.
- **Wayfire** (`wayfire`). Il socket `WAYFIRE_SOCKET` deve offrire
  [window-rules/get_cursor_position](https://github.com/WayfireWM/wayfire/blob/master/plugins/ipc-rules/ipc-rules.cpp).
  Su Wayfire 0.10.1 controlla che `ipc` e `ipc-rules` siano fra i plugin attivi.
- **Sway e compositor compatibili** (`wlroots`). Servono layer-shell e i
  protocolli `ext-image-capture-source-v1` e
  [ext-image-copy-capture-v1](https://wayland.app/protocols/ext-image-copy-capture-v1)
  con eventi di posizione. La build deve trovare gli XML in `wayland-protocols`.
  Ogni schermo converte le coordinate del puntatore in coordinate logiche.
  Il programma non richiede immagini del desktop o del cursore. Se il compositor
  non invia gli eventi, l'inseguimento non è disponibile.

## Scelte manuali e limiti

Per forzare una sorgente usa il nome fra parentesi. Con `cursor_source=null`
il programma disattiva l'inseguimento. Le animazioni, l'albero e il Pomodoro
restano disponibili. Con `behavior=idle` il gatto principale resta fermo.

Su niri 26.04 e altri compositor con solo layer-shell manca una sorgente
automatica di coordinate globali. `cursor_source=evdev` è un'opzione esplicita
per chi ha già accesso ai dispositivi di input. Somma gli spostamenti relativi
X/Y a partire dal centro dello schermo. Accelerazione, touchpad e cambi di
monitor possono far divergere la stima dalla posizione reale. La modalità
automatica non apre `/dev/input`. Esegui aymm come utente della sessione grafica.
