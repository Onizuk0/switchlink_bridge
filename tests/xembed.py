"""Exercise the packaged UI on a private Xvfb display and private session bus."""
import os
import subprocess
import sys
import tempfile
import time

try:
    from gi.repository import Gio, GLib
    from Xlib import X, XK, display, protocol
    from Xlib.ext import xtest
except ImportError:
    sys.exit(77)


def wait_for(predicate, what):
    start = time.monotonic()
    while time.monotonic() - start < 5:
        GLib.MainContext.default().iteration(False)
        value = predicate()
        if value:
            return value
        time.sleep(.025)
    raise RuntimeError(f"Timed out waiting for {what}")


def run(binary, directory):
    # Reproduce org.freedesktop.DBus.Error.UnknownObject. A service owns
    # the name but no object exists at /StatusNotifierWatcher.
    bus = Gio.bus_get_sync(Gio.BusType.SESSION, None)
    reply = bus.call_sync('org.freedesktop.DBus', '/org/freedesktop/DBus',
                          'org.freedesktop.DBus', 'RequestName',
                          GLib.Variant('(su)', ('org.kde.StatusNotifierWatcher', 4)),
                          None, Gio.DBusCallFlags.NONE, 2000, None)
    assert reply.unpack() == (1,)
    server = display.Display()
    root = server.screen().root
    atom = server.intern_atom
    selection = atom('_NET_SYSTEM_TRAY_S0')
    assert not server.get_selection_owner(selection)
    host = root.create_window(5, 5, 32, 32, 0, X.CopyFromParent)
    host.set_selection_owner(selection, X.CurrentTime)
    host.map()
    server.sync()

    def icon_request():
        while server.pending_events():
            event = server.next_event()
            if event.type == X.ClientMessage and event.client_type == atom('_NET_SYSTEM_TRAY_OPCODE'):
                assert event.data[1][1] == 0
                return server.create_resource_object('window', event.data[1][2])

    def window(predicate):
        for w in root.query_tree().children:
            if w != host and w.get_attributes().map_state == X.IsViewable and predicate(w):
                return w

    def key(name):
        code = server.keysym_to_keycode(XK.string_to_keysym(name))
        for event in (X.KeyPress, X.KeyRelease):
            xtest.fake_input(server, event, code)
        server.sync()

    def click(button, x=18, y=18):
        xtest.fake_input(server, X.MotionNotify, x=x, y=y)
        server.sync()
        time.sleep(.05)
        for event in (X.ButtonPress, X.ButtonRelease):
            xtest.fake_input(server, event, button)
        server.sync()

    env = dict(os.environ, QT_QPA_PLATFORM='xcb', QT_XCB_GL_INTEGRATION='none',
               XDG_CONFIG_HOME=directory, XDG_DATA_HOME=directory, NO_AT_BRIDGE='1')
    env.pop('SESSION_MANAGER', None)
    app = subprocess.Popen([binary], env=env)
    try:
        icon = wait_for(icon_request, 'XEmbed request after failed D-Bus registration')
        main = wait_for(lambda: window(lambda w: w.get_geometry().width > 400), 'Bridge window')
        host.configure(stack_mode=X.Above)
        icon.reparent(host, 0, 0)
        icon.configure(width=32, height=32)
        icon.map()
        icon.send_event(protocol.event.ClientMessage(
            window=icon, client_type=atom('_XEMBED'), data=(32, [0, 0, 0, host.id, 0])))
        server.sync()
        time.sleep(.65)

        def hide():
            main.send_event(protocol.event.ClientMessage(
                window=main, client_type=atom('WM_PROTOCOLS'),
                data=(32, [atom('WM_DELETE_WINDOW'), 0, 0, 0, 0])))
            server.flush()
            dialog = wait_for(lambda: window(lambda w: w.get_wm_transient_for() == main), 'close prompt')
            dialog.set_input_focus(X.RevertToParent, X.CurrentTime)
            key('Return')
            wait_for(lambda: main.get_attributes().map_state == X.IsUnmapped, 'hidden window')
            assert app.poll() is None

        hide()
        click(1)
        wait_for(lambda: main.get_attributes().map_state == X.IsViewable, 'restore from tray')
        hide()
        icon.unmap()
        icon.reparent(root, 0, 0)
        server.sync()
        wait_for(lambda: main.get_attributes().map_state == X.IsViewable, 'recovery after losing the tray')
        icon.reparent(host, 0, 0)
        icon.map()
        host.configure(stack_mode=X.Above)
        server.sync()
        time.sleep(1.3)
        hide()
        click(3)
        popup = wait_for(lambda: window(lambda w: w.get_attributes().override_redirect), 'tray menu')
        time.sleep(.25)
        geo = popup.get_geometry()
        click(1, geo.x+geo.width//2, geo.y+3*geo.height//4)
        assert app.wait(timeout=5) == 0
        wait_for(lambda: not host.query_tree().children, 'icon cleanup')
    finally:
        if app.poll() is None:
            app.terminate()
            app.wait(timeout=3)
        server.close()


if __name__ == '__main__':
    with tempfile.TemporaryDirectory() as tmp:
        run(sys.argv[1], tmp)
