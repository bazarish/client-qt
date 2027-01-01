# The core and the window

## Scope

This document records how the client divides into a core that keeps the accounts
and a window that shows them, and what passes between the two.

## The halves

The core holds what has to go on with no window: the accounts, the I2P router,
receiving and storing mail, sending, calls and their sound, notifications, and
every write to an account's database and to `settings.json`. The window holds the
interface: its models, paging, search, drafts and voice recording. It reads a
conversation from the account's database itself, read-only, with the key the core
hands it, and asks the core for everything else.

On the desktop both halves run in one process. On Android they run in two
([On Android](#on-android)). The core is built as a library of
its own, without Qt Quick and Qt QML, so nothing in it can come to depend on the
window.

## Frames

The halves speak in frames. A frame names a scope - an account, `app` or `i2p` -
a signal, and the signal's arguments in `QDataStream` form, version Qt 6.8. A
frame that does not read to its end, or names a signal the other side does not
have, is refused whole. Within one process that is a fault, and the application
ends.

The same frames cross a local socket when the core runs alone, as it does on
Android and in the two-process test. There a frame is preceded by its length and
is at most **16 MiB**, and a window that falls **64 MiB** behind is let go.

## A window attaching

A window may attach to a core that has been running for a while. It is told first
which accounts are open, then the last value of every event that states something
rather than reports it - identity, presence, contacts, the server, the call,
avatars, settings and the router's state - in the order they happened, then the
operations still running, and last that it has been told everything. Until then
it shows an empty screen. Every start of the application attaches its window this
way.

## On Android

The core is a foreground service in a process of its own, `:core`, started by the
window, at boot or after an update of the app. The window is the activity's process and ends with it, so
swiping the app from the recent apps leaves the core and its tunnels standing,
and the next window attaches to them in seconds. What only the window showed - the server's
overview, downloads, the connection log, who is online - is no longer asked for.

A window starts the core and connects once the core answers that it listens; the
socket is the name `bazarish-core-` followed by a digest of the installation
root. A window that loses its core starts it again, once it is in front, and
attaches anew, unless the core said it was quitting, which only the restart after a backend change asks
for. Otherwise only the system stops the core, and brings it back on its own; a
core with no account open leaves again. A core that cannot work - its data folder
takes no write, or its settings do not read - tells the window why, ends its
service and stays down until it is started again. Its line in the shade carries no
buttons; swiped away, it stays hidden until the core starts again.

### When the processor sleeps

The core lets the processor sleep unless one of these holds:

- an account is switched on, the router runs inside the app or is reached over SAM,
  and there is a network: tunnels last minutes and are kept up from here;
- a call is ringing or under way;
- the device does work of its own: a queued command, an account being saved,
  restored, re-encrypted or received from another device, a video being converted.

The router inside the app pauses 120 s after the last I2P address of the app is
closed, which is what switching every account off does: it builds no tunnels and
its connections run out. A new address - an account switched on, a pairing, the
update check - starts it again at once. It does not pause while it carries others'
traffic, is a floodfill, or serves SAM, BOB, I2CP or a proxy set in `i2pd.conf`.

Behind a gateway the tunnels stand on the gateway, so only its socket has to
live. A packet from the gateway wakes the device, and each record sent or
received keeps it awake 5 s longer. An alarm wakes it for the probe due after
silence, every 120 to 240 s in the background
(`bazarish-server/gateway/PROTOCOL.md`, Keepalive),
and for the wait after an unanswered probe. While the gateway cannot be reached,
the pause between attempts grows to 120 s in the background and to 15 s in front.
With no network the link asks for no alarm: the network's return wakes the device.

Waits that must not stretch while the processor sleeps are measured by a clock
that counts the sleep: the probe, the attempts to reach the gateway, the pauses
of the mail wait, the outbox's retries and the app lock. The rest of the timers
are looked at again at each alarm, when the screen goes on and when a network
appears.

An incoming call opens the window over the lock screen at once, before the window
has heard of the call; the call screen follows as soon as the window has been
told.

Only the app itself reaches the core. The socket file lies in the app's private
cache directory, which no other app can enter, and whoever connects there gets
the whole account. The service is not exported. The notices open the window
through `NoticeEntry`, an entry other apps cannot start. The launcher entry,
which any app can start, opens the window and, for a `bazarish://` link, the
sheet that link names, filled in. It acts on nothing: no answering, no showing
over the lock screen, no opening a chat, no sending.
