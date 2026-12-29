# Installation layout

## Scope

This document specifies what the installation keeps outside any one account:
where its root is, what the settings document holds, and what the command line
takes. The account files themselves are specified in
[AccountStorage.md](AccountStorage.md).

## The root

| Platform | Root |
|---|---|
| Linux | `$HOME/.local/share/bazarish` |
| Windows | `%APPDATA%\Bazarish` |
| Portable mode | `bazarish_data` beside the executable |

```
<root>/
  settings.json     application settings: one JSON document
  notify.wav        replaces the notification sound, if present
  reaction.wav      replaces the reaction sound, if present
  ringtone.wav      replaces the ringtone, if present
  accounts/         one account per file: <id>.db and <id>.key beside it
  i2p/              the embedded router's state
```

Portable mode is a marker file, `.bazarish.portable`, beside the executable. The
switch in Global settings closes every account, moves the layout to the other
root and needs the application started again. The three sound files are
specified in [Sounds.md](Sounds.md).

The move adds to the other root and never changes what is already there. It goes
unit by unit:

- an account - every file in `accounts/` named after its id - moves whole; if
  any file of that id is already there, the account stays where it was;
- `i2p/` moves unless a non-empty `i2p/` is already there; into an empty one its
  contents move;
- `settings.json`, the sound files and any other entry move only if absent
  there.

A unit is renamed when both roots share a file system and copied otherwise; a
copied unit leaves the old root only after every unit has arrived and the marker
was written or removed. If a unit or the marker fails, everything this move put
in the other root is taken out again, the old root keeps its data and the marker
stays as it was. The router stops just before `i2p/` moves, so a failure after
that point still needs the application started again. Accounts that stayed
behind are named on screen; other entries that stayed are written to the log.

## settings.json

The document holds what belongs to the installation rather than to an account:
the account last in the foreground, the accounts switched off, notifications,
whether the background-activity panel is shown, the interface language, the
theme (`lightTheme`, light unless set), whether updates are looked for and when next
([Updates.md](Updates.md)), and how
I2P is carried - which of the three transports, tunnel length, engine logging,
the clearnet proxy, and a private gateway's address and key
([I2pRouter.md](I2pRouter.md)).

The core is its only writer: it reads the file at start and rewrites it whole on
every change, so the file on disk is always a complete document
([Processes.md](Processes.md)). A file larger than **64 KiB** at that path is refused
unread and the defaults apply: settings run to a few hundred bytes, and nothing
at that path is allowed to decide how much memory the application takes at start.

## The command line

Accounts are created and opened in the application; it takes no account on the
command line. One flag exists, for a case that is not the normal one:

- `--console` - on Windows, take the console the application was started from, or
  open one, so the log can be read while it runs.

`BAZARISH_ACCOUNTS_DIR` overrides the accounts directory, which is how a second
copy runs beside the first.

## bazarish:// links

The client registers itself as the handler for the scheme and is given the link
the way each desktop gives one: as an argument on Linux and Windows, as an open
event on macOS, which starts no second copy. A copy that finds the account folder
already claimed hands the link to the one holding it and exits.

What the link carries decides where it opens:

| Link | Where it goes |
|---|---|
| `bazarish://invite?...` | the add-contact sheet, with the invite in it |
| `bazarish://server?...` | the connect form, with the server in it |
| `bazarish://sign?...` | the sign-with-key sheet, with the challenge in it |
| `bazarish://serveradmin?...`, `bazarish://gatewayadmin?...`, `bazarish://bots?...` | the form that adds a server the account administers, with the link in it |
| `bazarish://pair?...` | the wizard that enrols this device, with the link in it |
| `bazarish://gateway?...` | a question whether to use the gateway the link names |

An invite, server, sign or administration link acts on an open account, so one that
arrives before an account is open waits for it. A link of any other shape is refused on
screen and written to the log.

The association is registered where each desktop keeps it: the desktop entry
carries `MimeType=x-scheme-handler/bazarish` on Linux (the client writes
`~/.local/share/applications/bazarish.desktop` when there is none and leaves an
existing one as it is), the bundle's property list
carries `CFBundleURLSchemes` on macOS, and the registry carries the scheme under
`HKEY_CURRENT_USER\Software\Classes` on Windows.
