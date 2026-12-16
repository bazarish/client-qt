# Sounds

## Scope

The client carries three sounds of its own. This document
states where a recording of the user's own goes instead, what each one has to be,
what the ringing call window's pulse is taken from, and how the phone's copies
differ.

## The three

| Sound | When it is made | Replaced by |
|---|---|---|
| Notification | A message arrives that the user is not already looking at | `notify.wav` |
| Reaction | Somebody reacts to one of the user's messages | `reaction.wav` |
| Ringtone | A call is ringing, repeated until it is answered, declined or given up on | `ringtone.wav` |

A call owns the sound while it rings: nothing announces a message over it.

The reaction sound is the shorter and quieter of the first two on purpose. A
reaction is a smaller event than a message - it says somebody read what you wrote
and had a feeling about it, not that there is something to answer - and a sound
as long and as loud as an arrival's would make the two impossible to tell apart
from the next room. Its popup carries the emoji and the message the reaction
landed on while the text of notifications is on, and clicking it opens the
conversation the reaction landed in. In a one-to-one chat the reaction is flashed
there once so it can be found without hunting; a group host sends counts, which
carry no member's reaction to flash.

Each of the two announcements is rationed on its own clock, so a flurry of
reactions cannot swallow the one sound that says somebody wrote something.

Arrivals are announced without being smeared together: while what was announced is
still unread, two sounds are kept at least **half again the length of the sound in
use** apart, so a flood of messages is heard as a flood rather than as one long
noise made of sounds starting over each other. Reading what was announced clears
the hold, and the next arrival is heard as it comes. The spacing follows the file:
a longer recording of the user's own spaces itself further apart without anything
being configured. Only the sound is rationed - every message still shows its
popup, and on a Linux desktop the popups of one chat are one notice that the next
message replaces, so a burst in a group does not stack up.

What came while the app was away is not a flood. While the mailbox backlog is
being read after connecting, nothing is announced; when it is through, each chat
that still has unread messages gets one notice saying how many came and, with the
text of notifications on, the last of them. When more than three chats have
something, a single notice says how many messages arrived in how many chats. A
chat already read on another device in the meantime, or open in the window, is
left out.

## Where a replacement goes

A replacement is a desktop feature. It goes at the root of the installation - the
directory that holds `accounts/`, `settings.json` and the embedded router's state:

| Where the client runs | Root |
|---|---|
| Linux | `~/.local/share/bazarish` |
| Windows | `%APPDATA%\Bazarish` |
| Portable: a file named `.bazarish.portable` beside the executable | `<executable's directory>/bazarish_data` |

Nothing beside the executable is read in any other case, and `BAZARISH_ACCOUNTS_DIR`
moves the root with the accounts directory it names.

The three names above are the only ones looked for, and `.wav` is the only
format. All three are consulted every time the sound is made, so a file put there is
used without restarting and taking it away brings the carried one back.

The two call-progress tones - ringback while a call is being placed, and a
short burst when it fails - are synthesised at 425 Hz (ITU-T E.180) and cannot
be replaced.

## On Android

The phone plays copies kept in `packaging/android/source/res/raw/`. The message
sound is raised by
9.0 dB and the ringtone by 8.2 dB, so both peak at **-1 dBTP**: that is how loud
Android's own sounds are mastered (on a Pixel 8 the median of its 75
notification sounds is -15.2 LUFS at -0.7 dBTP), and the desktop recordings sit
9 dB below it. The reaction sound takes the message sound's gain and stays 11 dB
under it. The desktop recordings keep their level.

## What the ringtone has to be

**16-bit mono PCM, at most 8 MiB** - about 87 seconds at 48 kHz.

The client reads the ringtone's samples itself, because the call window pulses
with it: that needs the loudness of what is being heard at this instant. The
loudness is
measured over 20 ms frames, taken against the track's own loudest moment, and
published about thirty times a second. The position in the track is counted in
samples that have actually been played, so a track of any length takes the pulse
back to its start exactly where the sound repeats.

That is also why the format is narrow. A track that is not it - stereo, another
depth, another format under a `.wav` name, past the size above, or silent - is
refused, the reason is written to the log, and the carried track rings instead. A
call is not left silent by a choice of track.

The notification sound is handed to the media backend and is not read this way,
so it is any WAV the backend will play. One that will not play says so in the
log.
