# Updates

The client asks the project's site once a day whether there is a newer version, and
fetches it when the user asks for it.

## The request

    GET /latest.json?version=1.0.0
    Host: bazarimgy4dbtcsh23hlsqunh6a42iuzat7hw7zff6artc4jtjza.b32.i2p

It goes over I2P from a destination used for this one request, under any of the
three transports. The address is the hash of the site's key, so no other host can
answer in its place. The request carries the version of the client and nothing else
about it. The site counts the requests by day and version.

The answer is 304 when the version is the newest, or a document of 64 KiB at most:

- the description: the version of the client and of every server package, each with its
  list of changes in the five languages;
- two lists of sums, SHA-256 and SHA3-256, of the client's files and of the description;
- the signatures of each list by both release keys, Ed25519 and ML-DSA-65 (FIPS 204),
  whose public halves are compiled into the client;
- the info hash and the size of each file's torrent, and the hosts that always seed it.

The client takes the document only when all four signatures hold and both lists name the
description. Anything else is a failed check: whoever holds the site can neither offer a
file of their own nor change what is said of a release. What is said of the
torrents is not signed: a wrong info hash or host leads to a file that fails its sums.

## When

Checks are 18 to 30 hours apart, drawn at random each time. The time of the next one
is kept in `settings.json`, and one that passed while the client was closed takes
place one to five minutes after the start. A check waits for the I2P router to run.
One that fails is written to the log and the next one comes in its usual time.

## The notice

A green line with the new version, above every other line at the top of the window. A
press opens the changes of the client and, folded, of every server package. The cross
removes the line until the next check that finds a newer version.

"Check for updates" in the global settings turns the checks off. They are on by
default.

## The file

The window offers the file of the system the client was built for; without one it links to
the site alone. The file is fetched as a torrent over I2P and seeded for an hour from its
last byte, longer while someone still takes it. There is one such download for the whole
application: every account's Downloads shows it first. Stopping it removes it, and so does
the end of its hour; it is not resumed.

| System | Where it is kept | What follows |
|---|---|---|
| Android | `updates/` beside `accounts/`, deleted with the download | the system's installer, which asks to allow the application as a source |
| Linux, Windows | where the user says, and it stays there | the folder is shown |

Until it is checked the file is called `<name>.unverified`. It gets its name once both its
SHA-256 and its SHA3-256 are the signed ones, and is read against the SHA-256 again under
that name. A file that differs is deleted, and the window says so. An APK is besides
checked by Android, which replaces the application only with one signed by the same key.
