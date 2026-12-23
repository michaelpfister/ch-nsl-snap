// Snapslash capture backend for GNOME Shell (docs/01-architecture.md).
//
// Exports ch.netslash.Snap1 on the session bus. Every capture freezes the
// screen and then requires the user to select on the frozen picture, so no
// D-Bus caller can grab screen contents silently (docs/02-decisions.md,
// D-003, D-011).

import Gio from 'gi://Gio';
import GLib from 'gi://GLib';
import Shell from 'gi://Shell';

import {Extension} from 'resource:///org/gnome/shell/extensions/extension.js';

import {Position, countdown} from './countdown.js';
import {DEFAULT_HINTS, Mode, RegionSelect, freeze, select} from './overlay.js';

Gio._promisify(Shell.Screenshot, 'composite_to_stream');
Gio._promisify(Shell.Screenshot.prototype, 'screenshot_stage_to_content');

const BUS_NAME = 'ch.netslash.Snap.Shell';
const OBJECT_PATH = '/ch/netslash/Snap';
const ERROR_PREFIX = 'ch.netslash.Snap1.Error';
// 2: Capture with window and region mode, both on a frozen screen.
// 3: region by two clicks or a drag (region-select), with a magnifier.
// 4: screen mode (F-01).
// 5: delay with a countdown (F-04).
// 6: hints, the overlay's texts in the app's language (D-038).
// 7: countdown-position and countdown-click (F-04).
// 8: purpose "video": the pick for a video (F-50, D-039).
const API_VERSION = 8;

const IFACE_XML = `
<node>
  <interface name="ch.netslash.Snap1">
    <!--
      Freezes the screen, shows the capture overlay and returns what the
      user selected. W and R switch between window and region in it.
      options:
        mode (s): "window" (default), "region" or "screen": the mode the
                  overlay starts in (W, R, S switch in it).
        crop (s): window captures only. "frame" (default) crops to the
                  visible window, "buffer" keeps client-side shadow margins.
        region-select (s): "clicks" (default): two clicks set the corners;
                  "drag": press, drag, release (D-023).
        delay (u): seconds of countdown before the freeze (F-04); 0 (default)
                  freezes at once. Escape or a click on the countdown
                  cancels.
        countdown-position (s): "center" (default), "top-left", "top-right",
                  "bottom-left" or "bottom-right" of the primary monitor.
        countdown-click (b): true (default): a click on the countdown
                  cancels; false: clicks go through it, only Escape cancels.
        hints (a{sv}): the texts of the overlay and the countdown, in the
                  app's language (D-038): window, screens, screen,
                  region-first, region-second, region-drag, countdown.
                  Missing ones are shown in German.
        purpose (s): "image" (default), or "video" (F-50, D-039): the same
                  freeze and pick, window or screen only, and no image:
                  png is empty, info names what was picked, so the app can
                  record it with Mutter's screen cast. A window comes with
                  window-id (t), the id Mutter's RecordWindow takes; a
                  screen with rect (logical px, for RecordArea) and pixels.
      png:  the capture as PNG with alpha channel.
      info: mode ("window", "region" or "screen"), scale, width, height
            (image px); screen: one monitor or all (rect, pixels as region);
            window: title, app-id, wm-class, frame-rect, buffer-rect, crop;
            region: rect (logical px), pixels (physical px).
            video: as above without the image, plus window-id for a window.
    -->
    <method name="Capture">
      <arg type="a{sv}" name="options" direction="in"/>
      <arg type="ay" name="png" direction="out"/>
      <arg type="a{sv}" name="info" direction="out"/>
    </method>
    <!-- Version 1 API: Capture in window mode (PoC client). -->
    <method name="PickWindow">
      <arg type="a{sv}" name="options" direction="in"/>
      <arg type="ay" name="png" direction="out"/>
      <arg type="a{sv}" name="info" direction="out"/>
    </method>
    <property name="Version" type="u" access="read"/>
  </interface>
</node>`;

class CaptureError extends Error {
    constructor(name, message) {
        super(message);
        this.dbusName = `${ERROR_PREFIX}.${name}`;
    }
}

function rectVariant(r) {
    return new GLib.Variant('(iiii)', [r.x, r.y, r.width, r.height]);
}

async function encode(texture, x, y, width, height, scale) {
    const stream = Gio.MemoryOutputStream.new_resizable();
    // No cursor texture: the pointer is never part of a capture (F-05).
    await Shell.Screenshot.composite_to_stream(
        texture, x, y, width, height, scale,
        null, 0, 0, 1,
        stream);
    stream.close(null);
    return stream.steal_as_bytes();
}

/**
 * Encodes a window as it was at the freeze (rendered offscreen, so
 * overlapping windows do not matter).
 *
 * @param {object} entry - a window from freeze()
 * @param {string} crop - "frame" or "buffer" (D-005)
 * @returns {Promise<[GLib.Bytes, object]>} PNG bytes and info dictionary
 */
async function encodeWindow(entry, crop) {
    const texture = entry.content.get_texture();
    const texWidth = texture.get_width();
    const texHeight = texture.get_height();
    const {scale, frameRect: frame, bufferRect: buffer} = entry;

    let [x, y, width, height] = [0, 0, texWidth, texHeight];
    if (crop === 'frame') {
        // The texture starts at the buffer origin and is in buffer pixels.
        x = Math.max(0, Math.round((frame.x - buffer.x) * scale));
        y = Math.max(0, Math.round((frame.y - buffer.y) * scale));
        width = Math.min(Math.round(frame.width * scale), texWidth - x);
        height = Math.min(Math.round(frame.height * scale), texHeight - y);
    }

    const png = await encode(texture, x, y, width, height, scale);
    const window = entry.window;
    const info = {
        'mode': GLib.Variant.new_string(Mode.WINDOW),
        'title': GLib.Variant.new_string(entry.title),
        'app-id': GLib.Variant.new_string(
            Shell.WindowTracker.get_default().get_window_app(window)?.get_id() ?? ''),
        'wm-class': GLib.Variant.new_string(window.get_wm_class() ?? ''),
        'frame-rect': rectVariant(frame),
        'buffer-rect': rectVariant(buffer),
        'scale': GLib.Variant.new_double(scale),
        'width': GLib.Variant.new_int32(width),
        'height': GLib.Variant.new_int32(height),
        'crop': GLib.Variant.new_string(crop),
    };
    return [png, info];
}

/**
 * What was picked for a video (F-50, D-039): no image, only enough for the
 * app to record it with Mutter's screen cast. The id is useless without the
 * user's pick: there is still no method that lists windows (D-003).
 *
 * @param {object} frozen - result of freeze()
 * @param {object} result - the overlay's selection
 * @returns {[GLib.Bytes, object]} empty bytes and the info dictionary
 */
function describeForVideo(frozen, result) {
    const empty = new GLib.Bytes(new Uint8Array(0));
    if (result.mode === Mode.WINDOW) {
        const entry = result.window;
        const {scale, frameRect: frame} = entry;
        return [empty, {
            'mode': GLib.Variant.new_string(Mode.WINDOW),
            'window-id': GLib.Variant.new_uint64(entry.window.get_id()),
            'title': GLib.Variant.new_string(entry.title),
            'app-id': GLib.Variant.new_string(
                Shell.WindowTracker.get_default().get_window_app(entry.window)?.get_id() ?? ''),
            'frame-rect': rectVariant(frame),
            'scale': GLib.Variant.new_double(scale),
            'width': GLib.Variant.new_int32(Math.round(frame.width * scale)),
            'height': GLib.Variant.new_int32(Math.round(frame.height * scale)),
        }];
    }
    const region = result.region;
    const scale = frozen.scale;
    const logical = {
        x: Math.round(region.x / scale), y: Math.round(region.y / scale),
        width: Math.round(region.width / scale), height: Math.round(region.height / scale),
    };
    return [empty, {
        'mode': GLib.Variant.new_string(Mode.SCREEN),
        'rect': rectVariant(logical),
        'pixels': rectVariant(region),
        'scale': GLib.Variant.new_double(scale),
        'width': GLib.Variant.new_int32(region.width),
        'height': GLib.Variant.new_int32(region.height),
    }];
}

/**
 * Encodes a region of the frozen screen (F-03).
 *
 * @param {object} frozen - result of freeze()
 * @param {object} region - {x, y, width, height} in physical px (texture px)
 * @returns {Promise<[GLib.Bytes, object]>} PNG bytes and info dictionary
 */
async function encodeRegion(frozen, region, mode = Mode.REGION) {
    const texture = frozen.content.get_texture();
    const scale = frozen.scale;
    // Inside the texture.
    const x = Math.max(0, region.x);
    const y = Math.max(0, region.y);
    const width = Math.min(region.width, texture.get_width() - x);
    const height = Math.min(region.height, texture.get_height() - y);

    const png = await encode(texture, x, y, width, height, scale);
    const logical = {
        x: Math.round(x / scale), y: Math.round(y / scale),
        width: Math.round(width / scale), height: Math.round(height / scale),
    };
    const info = {
        'mode': GLib.Variant.new_string(mode),
        'rect': rectVariant(logical),
        'pixels': rectVariant({x, y, width, height}),
        'scale': GLib.Variant.new_double(scale),
        'width': GLib.Variant.new_int32(width),
        'height': GLib.Variant.new_int32(height),
    };
    return [png, info];
}

class SnapService {
    constructor(settings) {
        this._settings = settings;
        this._countdown = null;
        this._dbus = Gio.DBusExportedObject.wrapJSObject(IFACE_XML, this);
        this._dbus.export(Gio.DBus.session, OBJECT_PATH);
        this._nameId = Gio.bus_own_name_on_connection(
            Gio.DBus.session, BUS_NAME, Gio.BusNameOwnerFlags.NONE, null, null);
        this._selection = null;
        this._busy = false;
        this._destroyed = false;
    }

    get Version() {
        return API_VERSION;
    }

    CaptureAsync(_params, invocation) {
        const [options] = invocation.get_parameters().recursiveUnpack();
        this._reply(invocation, () => this._capture(options));
    }

    PickWindowAsync(_params, invocation) {
        const [options] = invocation.get_parameters().recursiveUnpack();
        this._reply(invocation, () => this._capture({...options, mode: Mode.WINDOW}));
    }

    async _reply(invocation, capture) {
        try {
            const [png, info] = await capture();
            invocation.return_value(GLib.Variant.new_tuple([
                GLib.Variant.new_from_bytes(new GLib.VariantType('ay'), png, true),
                new GLib.Variant('a{sv}', info),
            ]));
        } catch (e) {
            if (e instanceof CaptureError) {
                invocation.return_dbus_error(e.dbusName, e.message);
            } else {
                logError(e, 'Snapslash: capture failed');
                invocation.return_dbus_error(`${ERROR_PREFIX}.Failed`, e.message);
            }
        }
    }

    async _capture(options) {
        if (this._busy)
            throw new CaptureError('Busy', 'A capture is already in progress');
        const mode = options.mode ?? Mode.WINDOW;
        const crop = options.crop ?? 'frame';
        const how = options['region-select'] ?? RegionSelect.CLICKS;
        const delay = options.delay ?? 0;
        const position = options['countdown-position'] ?? Position.CENTER;
        const clickCancels = options['countdown-click'] ?? true;
        const hints = {...DEFAULT_HINTS};
        for (const [key, text] of Object.entries(options.hints ?? {})) {
            if (key in DEFAULT_HINTS && typeof text === 'string')
                hints[key] = text;
        }
        if (!Object.values(Mode).includes(mode))
            throw new CaptureError('InvalidArgs', `Unknown mode "${mode}"`);
        if (crop !== 'frame' && crop !== 'buffer')
            throw new CaptureError('InvalidArgs', `Unknown crop "${crop}"`);
        if (how !== RegionSelect.CLICKS && how !== RegionSelect.DRAG)
            throw new CaptureError('InvalidArgs', `Unknown region-select "${how}"`);
        if (!Number.isInteger(delay) || delay < 0 || delay > 60)
            throw new CaptureError('InvalidArgs', `Invalid delay ${delay}`);
        if (!Object.values(Position).includes(position))
            throw new CaptureError('InvalidArgs', `Unknown countdown-position "${position}"`);
        if (typeof clickCancels !== 'boolean')
            throw new CaptureError('InvalidArgs', 'countdown-click must be a boolean');
        const purpose = options.purpose ?? 'image';
        if (purpose !== 'image' && purpose !== 'video')
            throw new CaptureError('InvalidArgs', `Unknown purpose "${purpose}"`);
        const video = purpose === 'video';

        this._busy = true;
        try {
            // After the countdown, if any: the countdown is gone before the
            // freeze (F-04).
            if (delay > 0) {
                this._countdown = countdown(delay, this._settings, hints, position, clickCancels);
                const go = await this._countdown.promise;
                this._countdown = null;
                if (!go)
                    throw new CaptureError('Cancelled', 'Cancelled by the user');
                this._throwIfDestroyed();
            }
            // Freeze first, then select on the frozen picture (D-011).
            const frozen = await freeze();
            this._throwIfDestroyed();
            this._selection = select(frozen, mode, how, hints, video);
            const result = await this._selection.promise;
            this._selection = null;
            if (!result)
                throw new CaptureError('Cancelled', 'Cancelled by the user');
            if (video)
                return describeForVideo(frozen, result);
            if (result.mode === Mode.WINDOW)
                return await encodeWindow(result.window, crop);
            return await encodeRegion(frozen, result.region, result.mode);
        } finally {
            this._countdown = null;
            this._selection = null;
            this._busy = false;
        }
    }

    // The extension may be turned off while a capture waits, e.g. when the
    // screen locks. There is no selection to cancel yet then, so the capture
    // has to notice by itself before it puts the overlay on the screen.
    _throwIfDestroyed() {
        if (this._destroyed)
            throw new CaptureError('Cancelled', 'The extension was turned off');
    }

    destroy() {
        this._destroyed = true;
        this._countdown?.cancel();
        this._countdown = null;
        this._selection?.cancel();
        this._selection = null;
        Gio.bus_unown_name(this._nameId);
        this._dbus.unexport();
    }
}

export default class NslSnapExtension extends Extension {
    enable() {
        this._service = new SnapService(this.getSettings());
    }

    disable() {
        this._service?.destroy();
        this._service = null;
    }
}
