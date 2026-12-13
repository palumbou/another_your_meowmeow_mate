import Clutter from 'gi://Clutter';
import Cogl from 'gi://Cogl';
import Gio from 'gi://Gio';
import GLib from 'gi://GLib';
import St from 'gi://St';
import {Extension} from 'resource:///org/gnome/shell/extensions/extension.js';
import * as Main from 'resource:///org/gnome/shell/ui/main.js';

const path = '/io/github/palumbou/Aymm1';
const iface = 'io.github.palumbou.Aymm1';
const xml = '<node><interface name="' + iface + '">' +
    '<method name="Attach"><arg type="a(siiii)" direction="out"/></method>' +
    '<method name="Track"><arg type="i" direction="in"/></method>' +
    '<method name="Frame"><arg type="a(iiiiay)" direction="in"/><arg type="a(iiii)" direction="in"/></method>' +
    '<signal name="Pointer"><arg type="i"/><arg type="i"/><arg type="i"/><arg type="i"/></signal>' +
    '<signal name="Layout"><arg type="a(siiii)"/></signal>' +
    '<signal name="Ready"/><signal name="Closed"/></interface></node>';

export default class AymmExtension extends Extension {
    enable() {
        this._tiles = [];
        this._hits = [];
        this._bus = Gio.DBus.session;
        const info = Gio.DBusNodeInfo.new_for_xml(xml);
        // Keep the image arrays as GBytes. Deep-unpacking them in JS would
        // allocate a JS number for every byte of every cat on each frame.
        this._object = this._bus.register_object(path, info.interfaces[0],
            (_bus, sender, _path, _iface, method, args, invocation) => {
                try {
                    const reply = this._call(sender, method, args);
                    invocation.return_value(reply);
                } catch (e) {
                    invocation.return_dbus_error(iface + '.Error', e.message);
                    if (sender === this._peer) {
                        console.error('aymm', e);
                        this._detach();
                    }
                }
            }, null, null);
        this._layoutId = Main.layoutManager.connect('monitors-changed', () => {
            if (this._peer)
                this._signal('Layout', this._layout());
        });
    }

    _layout() {
        const {monitors, primaryIndex} = Main.layoutManager;
        // Mutter moved connector names from Meta.Display to Meta.Monitor.
        const manager = global.backend?.get_monitor_manager?.();
        const logical = manager?.get_logical_monitors?.();
        const list = monitors.map(({x, y, width, height}, i) => {
            const output = logical?.find(m => m.get_number() === i)?.get_monitors()[0];
            const name = output?.get_connector() ?? global.display.get_monitor_plug_name?.(i);
            return [name ?? String(i), x, y, width, height];
        });
        if (primaryIndex > 0)
            list.unshift(...list.splice(primaryIndex, 1));
        return new GLib.Variant('(a(siiii))', [list]);
    }

    _call(sender, method, args) {
        if (method === 'Attach' && !this._peer) {
            this._peer = sender;
            this._watch = Gio.bus_watch_name_on_connection(this._bus, sender,
                Gio.BusNameWatcherFlags.NONE, null, () => this._detach());
        }
        if (this._peer !== sender)
            throw new Error('Another aymm client is active or Attach is missing');
        if (method === 'Attach')
            return this._layout();
        if (method === 'Track')
            this._track(args.get_child_value(0).get_int32());
        if (method === 'Frame') {
            this._frame(args);
            this._signal('Ready', null);
        }
        return null;
    }

    _signal(name, args) {
        if (this._peer)
            this._bus.emit_signal(this._peer, path, iface, name, args);
    }

    _pointer(kind, button, x, y) {
        this._signal('Pointer', new GLib.Variant('(iiii)',
            [kind, button, Math.floor(x), Math.floor(y)]));
    }

    _track(hz) {
        if (this._timer) {
            GLib.Source.remove(this._timer);
            this._timer = 0;
        }
        if (hz <= 0)
            return;
        let lastX, lastY;
        const sample = () => {
            const [x, y] = global.get_pointer();
            if (x !== lastX || y !== lastY) {
                this._pointer(0, 0, x, y);
                lastX = x;
                lastY = y;
            }
            return GLib.SOURCE_CONTINUE;
        };
        sample();
        this._timer = GLib.timeout_add(GLib.PRIORITY_DEFAULT, Math.max(8, Math.round(1000 / hz)), sample);
    }

    _actor(actors, index, reactive) {
        if (actors[index])
            return actors[index];
        const actor = new St.Widget({reactive, can_focus: false});
        if (reactive) {
            for (const [signal, kind] of [['button-press-event', 1], ['motion-event', 2], ['button-release-event', 3]]) {
                actor.connect(signal, (_actor, event) => {
                    const button = kind === 2 ? 0 : [0, 272, 274, 273][event.get_button()];
                    if (button === undefined)
                        return Clutter.EVENT_PROPAGATE;
                    this._pointer(kind, button, ...event.get_coords());
                    return Clutter.EVENT_STOP;
                });
            }
        }
        Main.layoutManager.addTopChrome(actor);
        actors.push(actor);
        return actor;
    }

    _trim(actors, count) {
        while (actors.length > count) {
            const actor = actors.pop();
            Main.layoutManager.removeChrome(actor);
            actor.destroy();
        }
    }

    _frame(args) {
        const tiles = args.get_child_value(0);
        const regions = args.get_child_value(1);
        if (tiles.n_children() > 128 || regions.n_children() > 128)
            throw new Error('Too many aymm actors');
        const hits = regions.deepUnpack();
        for (let i = 0; i < tiles.n_children(); i++) {
            const tile = tiles.get_child_value(i);
            const [x, y, w, h] = [0, 1, 2, 3].map(n => tile.get_child_value(n).get_int32());
            const pixels = tile.get_child_value(4).get_data_as_bytes();
            if (w < 1 || h < 1 || w * h > 1024 * 1024 || pixels.get_size() !== w * h * 4)
                throw new Error('Invalid aymm tile');
            const actor = this._actor(this._tiles, i, false);
            const image = actor.width === w && actor.height === h && actor.content
                ? actor.content : St.ImageContent.new_with_preferred_size(w, h);
            const format = Cogl.PixelFormat.BGRA_8888_PRE;
            if (image.set_bytes.length === 6) {
                const context = global.stage.get_context?.().get_backend().get_cogl_context()
                    ?? global.backend.get_cogl_context();
                image.set_bytes(context, pixels, format, w, h, w * 4);
            } else {
                image.set_bytes(pixels, format, w, h, w * 4);
            }
            actor.set_position(x, y);
            actor.set_size(w, h);
            actor.set_content(image);
        }
        this._trim(this._tiles, tiles.n_children());
        hits.forEach(([x, y, w, h], i) => {
            const actor = this._actor(this._hits, i, true);
            actor.set_position(x, y);
            actor.set_size(w, h);
        });
        this._trim(this._hits, hits.length);
    }

    _detach() {
        if (this._watch)
            Gio.bus_unwatch_name(this._watch);
        this._watch = 0;
        this._signal('Closed', null);
        this._peer = null;
        this._track(0);
        this._trim(this._hits, 0);
        this._trim(this._tiles, 0);
    }

    disable() {
        this._detach();
        Main.layoutManager.disconnect(this._layoutId);
        this._bus.unregister_object(this._object);
        this._bus = null;
    }
}
