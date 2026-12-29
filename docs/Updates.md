# Updates

The client asks the project's site once a day whether there is a newer version.
It downloads and installs nothing: the notice leads to the site.

## The request

    GET /latest.json?version=1.0.0
    Host: bazarimgy4dbtcsh23hlsqunh6a42iuzat7hw7zff6artc4jtjza.b32.i2p

It goes over I2P from a destination used for this one request, under any of the
three transports. The address is the hash of the site's key, so no other host can
answer in its place. The request carries the version of the client and nothing else
about it. The site counts the requests by day and version.

The answer is 304 when the version is the newest, or the document: the version of
the client and of every server package, each with its list of changes in the five
languages. A document over 64 KiB is refused.

## When

Checks are 18 to 30 hours apart, drawn at random each time. The time of the next one
is kept in `settings.json`, and one that passed while the client was closed takes
place one to five minutes after the start. A check waits for the I2P router to run.
One that fails is written to the log and the next one comes in its usual time.

## The notice

A green line with the new version, above every other line at the top of the window. A press opens the changes of the client and,
folded, of every server package, with links to the downloads. The cross removes the
line until the next check that finds a newer version.

"Check for updates" in the global settings turns the checks off. They are on by
default.
