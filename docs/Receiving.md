# Incoming mail

## Scope

The protocol specifies that a mailbox holds a request open until something is
waiting for the caller, that it answers a delivery at once, and that it lists
what is waiting in arrival order (`docs-main/api/ClientApi.md`). This document
specifies how this client asks, what it does with the answer, and the values it
applies where the protocol names none.

## One mechanism

Mail is heard about in exactly one way: a request held open by the server for a
hold the client draws for each ask (*Parameters*, below). A wait that ends in an
error is asked again immediately, on the same connection the loop already holds.

The same request is also what the account's connection state is drawn from: an
answer means the server is there, an error means it is not.

It reports failures, not absences, so **whatever stops that loop on purpose has
to report the loss itself**. Rebuilding the I2P links - which is what moving the
tunnel-length slider does - tears the loop down, releases the links and starts a
new loop that cannot answer until fresh tunnels are up; the state is set to
unreachable at the moment the links go, and the first answer from the new loop
puts it back.

## Nothing else holds mail back

The thread that owns an account reads its mail, keeps its state and never waits
for the network. Whatever it has to ask goes out on a line of its own, and the
answer comes back to it as one more thing to take in:

| Line | Carries |
|---|---|
| Duties | Requests to this account's server: delivery passes, the device list, the card, the delegation, registration, the commands of the account windows |
| Contacts | The cards of contacts, from their servers |
| Alias registry | The wallet and everything asked of the registry |
| Outbox | Letters (`Sending.md`) |

A line left without an answer delays what waits behind it on that line and
nothing else. What the server has not confirmed is kept with the account and
asked again after 10 s, or as soon as the server answers anything. A contact
request and an agreement to one leave after the server has admitted the pass they
give away, so an answer to them is never refused.

## Procedure

1. A loop of its own, on its own outbound destination, holds the wait. The
   session's own transport is left free for what the user is doing.
2. When the wait returns, the mailbox is read on the worker thread: one bounded
   pass, each item fetched and decrypted, each surfaced to the interface.
3. An item is acked only after the core has stored it. A store that fails leaves
   the item on the server and stops receiving for that account with the
   database's error, so a crash or a full disk between fetching and storing loses
   nothing. A record of the account the database does not take while mail comes in, such as
   the mailbox's used bytes, stops receiving the same way. Receiving resumes when the account
   is switched off and on, or the application is started again. An ack the server did not take stays owed and is sent before the next
   wait.
4. The loop asks again once that pass has read everything it fetched, without
   waiting for the server to answer its acks: an ack whose answer is lost does not
   hold new mail back. Entries read and not yet confirmed as acked are named in the
   wait, and so are those the account keeps waiting for a key or for a contact's
   device list (`docs-main/Messages.md`, Encoding), so they alone do not answer it.
   A wait names at most 32 entries (`kMaxDeferredMailItems`); with more than that
   unconfirmed the loop asks once enough acks are confirmed.
5. A wait that fails, other than as in step 6, pauses 5 s, looks the facade's
   lease set up past the cache, pauses 5 s more and is asked again. A newer lease
   set asks at once after the lookup. A lookup that finds no lease set of the
   facade repeats alone every 10 s until one is found. After 3 minutes without an
   answer every pause is 60 s. Each new ask lifts the stand-off of the link. A
   pause ends early on any of these causes:

   | Cause | When |
   |---|---|
   | A held wait broke | At once, before any pause, one time per answered wait that had a cause of its own: the stream went, a new one is the answer |
   | The link came back | The gateway session rejoined, or the device moved to another network |
   | Our server answered | Another request of this account reached the server, a letter to the account's own mailbox among them |
   | This device was registered again | After a wait the server refused as unregistered |

6. A wait the facade answered with 502 `UPSTREAM_UNAVAILABLE` reached the facade
   but not the server behind it, and nothing on the client hears of the server's
   return. It is asked again after 1 s, then 5 s, then 10 s and every 10 s after
   that, until the facade answers anything else; any other answer starts the
   sequence over at 1 s. The link came back, our server answered and this device
   was registered again still end a pause early; no lease set is looked up, since
   the facade answered. From the first such answer to the first other one the
   account shows **No tunnel to the server**.
7. A wait that fails while the device has no network waits for the network
   alone: no lease set ages meanwhile, so the network coming back is its only
   cause.

   A closed or locked account stops the loop; it asks nothing.

## When the network goes

The platform says when the network is gone and when it is back: on Android the
default network being lost or losing its internet capability, on the desktop the
system reporting no connection at all. A network that reaches only the local
site still counts as a network, since a gateway may be on it.

When it goes, the gateway's sockets are closed, every gateway call that is
waiting fails at once and no stream is dialled until the network is back, so
nothing piles up behind a dead socket. When it comes back, the mail wait is
asked first. What waits in the outbox for any recipient goes once our server has
answered - that wait or any other request - so the link is known to be up end to
end, and not before (`Sending.md`).

## What the connection strip says

While an account is switched on but its mail wait is not answered, the strip at
the top names the state and, beside it, why the server is out of reach. The
reason is the one the last failed wait gave:

| Shown | When |
|---|---|
| **No network** (in place of *Connecting*) | The device has no network |
| No connection to the I2P network | The wait failed before the router had a link to I2P |
| No connection to the external gateway | The gateway does not answer, or the session with it is not ready |
| The gateway refused a link to the server | The gateway answered and refused the stream |
| The I2P tunnels are being built | The router is up and the tunnels of the wait are not |
| The server is not answering | The facade's address was dialled and no whole answer came back |
| No tunnel to the server | The facade answered 502 `UPSTREAM_UNAVAILABLE`: it has no server behind it |
| The server refused the connection | The facade or the server answered with a refusal: an error status, or noise in place of a tunnel |
| The server answered incorrectly | An answer came that does not read: not HTTP, a server card that does not verify or names another server, or a tunnel answer that does not decode |
| The links to the server are being rebuilt | The tunnel length changed and the account's links are being built again; it stays until the next wait is answered or fails |

Before any wait has failed there is no reason, and the strip says only
*Connecting*. An account its server holds for approval shows **Waiting for
approval** in place of the state, a declined or banned one **Not approved**, and
one the operator took out of service **Account suspended** on a red strip
(Waiting for approval, below). An account whose database refused a write (step 3)
shows **Receiving stopped** on a red strip with the database's error.

A failed connection or request to a server gives its reason in the same words;
an answer that carries the server's own error code shows the server's word
instead. Signing in to a site says *The site is not answering*, *The site
refused the sign-in* or *The site answered incorrectly*. Changing an alias at
the alias registry says *The alias registry is not answering*, *The alias
registry refused the request* or *The alias registry answered incorrectly*.

The same three causes - no answer, a refusal, an answer that does not read -
are named for every other far side:

| Far side | Where | No answer | Refusal | Answer that does not read |
|---|---|---|---|---|
| The alias registry | adding a contact by alias, alias servicing | *The alias registry is not answering* | *The alias registry refused the request* | *The alias registry answered incorrectly* |
| The contact's server | fetching the card of an invite | *The contact's server is not answering* | *This invite is out of date* | *The contact's server answered incorrectly* |
| The other device | adding a device, on either device | *The other device is not answering* | *The other device refused the pairing* | *The other device answered incorrectly* |
| The contact | sending or receiving a file | *The contact is not answering* | *The contact refused the transfer* | *The file arrived damaged* |
| An external router | checking a SAM address | *No router answers at this address* | *The router refused the SAM connection* | *The router answered incorrectly* |

A cause on this side is named by what it is: *This invite link is damaged*,
*This alias is not valid*, *This pairing link is damaged*, *This build has no
alias registry*, *The account is too large to move to another device*,
*Another device is already being added*, *The transfer was stopped*, *The
contact no longer has this file*, *The file cannot be read*, *The file cannot be
saved*, *The file changed, send it again*, *Files over 492 KiB, folders and
torrents need the built-in I2P router or a gateway*, *This torrent is already in Downloads*, *The folder has
no files*, *The folder has too many files*, *Some file names in the folder do not
fit a torrent*, *The router address must be a local IPv4 address*. A failure
the core names no cause for says *Internal error*. The log keeps the full detail
of every failure. An error of this device outside these paths, such as its
storage, keeps its own text.

## Parameters

| Parameter | Value |
|---|---|
| Held-open request | names a hold drawn between 60 and 300 s; answered the moment mail lands, else when the hold runs out; no answer 60 s after the hold is a broken link |
| Next ask after an answer | after a pause drawn between 0 and 800 ms |
| Any other request | an answer within 180 s |
| A failed wait asked again | on a cause (step 5); without one, after 11 min (lease lifetime 10 min and 1 min of clock skew) |
| A wait the facade answered with 502 asked again | after 1 s, 5 s, 10 s, then every 10 s (step 6) |
| Items per pass | 5 |
| Local upkeep | at its next due duty, with no fixed tick; the delegation check at most once an hour, the alias registry when the account connects or registers and otherwise at most once an hour |

The upkeep reads no mail. The account's worker sleeps until the soonest duty that
is due and wakes early for each event handed to it: news from the outbox, a
background errand that finished, a change of the account's own devices. Its
duties are the settled deliveries and the echoes of this device's own sends to
the account's other devices, torrents made ready to send and asks to seed, the account's epoch keys
and presence schedules at their deadlines, the delegation check at most once an
hour, and the alias registry, asked when the account connects or registers and
otherwise at most once an hour. A duty that fails is tried again on the next
event.

Every answer to the mail wait also carries the mailbox's used and granted bytes.
The client keeps the latest pair in the account database with the account
overview (`Devices.md`) and asks for them nothing else. At 85% of the quota a red
strip at the top of the window says the mailbox is almost full, and at 100% that
new messages are not accepted; tapping it opens the account window.

## Waiting for approval

An account its server holds for approval does not wait for mail. It keeps one
held `GET /v1/account/i2p-status?hold=1&since=pending` on a connection of its own,
which the node answers when the operator approves, declines or bans the account,
or with the same status when the hold it names runs out.
Approved, the device registers and starts the mail wait. Declined or banned, the
connection strip says **Not approved** with the operator's reason, and nothing is
asked again. A failed wait is asked again on the same causes as a failed mail
wait (step 5).

An account already in service comes here too. When its server refuses the
tunnel or answers `ACCOUNT_UNKNOWN`, the mail wait asks `i2p-status`; `pending`
ends the mail wait and starts this one. With `held` - the operator took the
account out of service - the strip is red and says **Account suspended** with
the start of the operator's message; tapping it opens the account window, which
shows the whole message under the I2P destination. Back in service, the device
registers again and the mail wait resumes.

## Service messages

A conversation also holds rows that are not mail: the contact request with the
stages it goes through, a chat cleared on either side, a request the
correspondent agreed to, and - after this account has changed its address - a
notice that its new contact details did not reach this correspondent, with a
**Try again** beside it. That one is written per correspondent, in their own
chat, and is removed when the update lands; the queue behind it survives a
restart and is also tried on its own whenever the account comes back online. Such a row is stored as the sentence it names plus the
values that go into it - a correspondent's name, a count of attempts - and the
sentence is put together when the row is drawn. A conversation therefore reads in
the interface language in force, including the rows written before that language
was chosen, and so do the dates the conversation is divided by.

## Order and time

A conversation is ordered by an order key, and the time a row shows stays the
`sentAt` inside the sealed envelope (`docs-main/Messages.md`, *Ordering and
timestamps*):

- A message written here sorts at least one millisecond after the newest row of
  the chat, and is sent with that row's id as `after`.
- An arriving message with an `after` the chat holds sorts at least one
  millisecond after that row.
- Any other arriving message sorts at least one millisecond after the newest row
  from the other side as seen from it: after the newest own row for a message
  from the contact or the group, after the newest row from them for a message
  written on another device of this account.

The arrival order the mailbox lists in decides only the order items are fetched
in. A message that arrives long after it was written therefore appears right under
the message it was written after, which can still be above the fold. The unread mark is kept over stored rows in
the order they were received, so such a message is unread whatever its own clock
says.
