# Multi-threaded chatroom: UDP chat server and terminal client in C

A chat system built on UDP sockets and POSIX threads. A **multi-threaded server** handles requests with a fixed thread pool and keeps per-room chat history. A **terminal client** has a split-screen interface: messages scroll above while you type on the bottom line.

Users connect with a name, chat in rooms, send private messages, mute other users, rename themselves and disconnect. An admin client can kick users. New arrivals in a room see its recent history, and idle clients are pinged and removed if they don't answer.

```text
[lobby] Hi Alice, you have successfully connected to the chat
[lobby] Bob joined
[lobby] Bob: anyone up for a game?
<Private> from Bob: meet you in games
[games] Alice joined
[games] Bob joined
[games] Bob: hi!
> say$ hello everyone
```

> Built with Gregory Tan for the second-year Software Systems module (Electronic & Information Engineering). I built the client and its terminal UI, and did the end-to-end testing. Gregory built the server. See [Contributions](#contributions).

## Highlights

- **Thread pool server:** 16 worker threads fed by a bounded producer-consumer queue (semaphores + mutex), so resource use stays fixed under load.
- **Concurrency done carefully:** a reader-writer lock lets many messages be broadcast in parallel. A fixed lock order prevents deadlock, and pointers are never used after their lock is released.
- **Chat rooms**, each with its own 15-message circular history buffer.
- **Inactivity detection** with a min-heap ordered by last activity, giving O(log n) updates.
- **Split-screen terminal UI** using ANSI scroll regions and no external libraries. Incoming messages never break a half-typed line.
- **Clean exit on every path:** `disconn$`, Ctrl+D and Ctrl+C all notify the server and restore the terminal, with a 2-second timeout so the client never hangs.
- **Typed protocol:** every server reply starts with a type prefix, so the client acts on the type instead of matching message text.

## Build and run

Needs Linux (or WSL on Windows) and `gcc`.

**Server**
```bash
gcc -Wall -Wextra -g -pthread chat_server.c client_list.c handlers.c min_heap.c rooms.c -o chat_server
./chat_server
```

**Client** (run in one or more other terminals)
```bash
gcc -Wall -Wextra -g -pthread chat_client.c -o chat_client
./chat_client          # a normal client (any free port)
./chat_client 6666     # the admin client
```

The screen clears and splits in two: messages appear at the top, and you type commands on the bottom line after the `>` prompt. Start with `conn$ <name>`. The first line of the chat area shows the name of this client's log file.

Leave with `disconn$`, Ctrl+D or Ctrl+C.

If a specific port was requested but can't be bound (for example, a second `./chat_client 6666` while an admin is already running), the client prints `Could not use port 6666 (it is likely already in use)` and exits. Without this check it would silently run on a random port without admin rights, because the `udp_socket_open` wrapper doesn't check the result of `bind`.

## File layout

| File | Responsibility |
|---|---|
| `chat_server.c` | `main`, listener thread, thread pool (request queue and workers), sweeper thread, error-message table |
| `handlers.c/.h` | Request parsing and one handler per request type |
| `client_list.c/.h` | Client node struct and the client list (insert, find, remove, mute-list helpers) |
| `rooms.c/.h` | Room table, per-room chat history, and broadcasting notices to a room |
| `min_heap.c/.h` | Min-heap of clients ordered by last activity |
| `udp.h` | UDP socket wrappers (provided as part of the module) |
| `chat_client.c` | The client: sender and listener threads, split-screen UI, chat log, Ctrl+C handling |

Only `handle_request` and `inactive_remove` are exported from `handlers.c`. All other handler functions are `static`.

## Protocol

### Client → server

| Request | Effect |
|---|---|
| `conn$ <name>` | Connect with a name (you start in the `lobby`) |
| `say$ <msg>` | Broadcast to everyone in your current room |
| `sayto$ <name> <msg>` | Private message to one client, in any room |
| `mute$ <name>` / `unmute$ <name>` | Stop / resume receiving messages from a client |
| `rename$ <new_name>` | Change your name |
| `join$ <room>` | Move to a room, creating it if it doesn't exist |
| `leave$` | Return to the lobby |
| `listrooms$` | List every room and how many clients are in it |
| `disconn$` | Disconnect |
| `kick$ <name>` | Remove a client (admin on port 6666 only) |
| `ret-ping$` | Reply to an inactivity ping |

### Server → client

Each reply from the server starts with a type prefix in the same `type$` format as requests, followed by the message text.

| Prefix | Meaning | Example | Client action |
|---|---|---|---|
| `msg$` | Chat, history or info to display | `msg$ Alice: hello`<br>`msg$ Bob joined`<br>`msg$ Rooms: lobby (3), games (2)` | Display the text with the current room, e.g. `[lobby] Alice: hello` |
| `room$` | You are now in this room (after a successful `conn$`, `join$` or `leave$`) | `room$ games` | Save the room name for the prefix; display nothing |
| `sent_dm$` | Your private message was sent (echo to the sender) | `sent_dm$ bob: hi` | Display `<Private> to bob: hi` |
| `received_dm$` | A private message to you | `received_dm$ alice: hi` | Display `<Private> from alice: hi` |
| `muted$` / `unmuted$` | Your `mute$` / `unmute$` succeeded | `muted$ bob` | Display `You muted bob` / `You unmuted bob` |
| `err$` | The request failed | `err$ That name is already taken` | Display `[error] <text>`; if the client is leaving, exit |
| `bye$` | Your `disconn$` succeeded, or you were removed for inactivity | `bye$ Disconnected. Bye!` | Display it, then exit |
| `kicked$` | The admin removed you | `kicked$ You have been removed from the chat` | Display it, then exit |
| `ping$` | Inactivity check | `ping$` | Reply `ret-ping$`; display nothing |

Messages carry no trailing newline. The client adds one when displaying.

## Features

### Chat
- Every request type above, with a confirmation or error reply for each.
- Mutes are filtered on delivery for both `say$` and `sayto$`. `mute$` / `unmute$` are confirmed only to the requester, so the muted user is never told.
- Private messages are echoed back to the sender as `sent_dm$`, so they appear in the sender's own chat log. The echo is sent even if the recipient has muted the sender, so mutes stay private. Messaging yourself is rejected.
- Renames and departures update every other client's mute list, so mutes follow a renamed user and don't outlive a departed one.
- Unknown reply types and lines without `$` are shown as they are, not dropped.

### Rooms
- Every client is in exactly one room. New clients start in the `lobby`, which always exists.
- `join$ <room>` moves a client to a room, creating it on first use. `leave$` returns to the lobby.
- `say$` reaches only the sender's room. `sayto$` works across rooms, since it's private.
- `listrooms$` replies with one line listing every room and its number of clients, e.g. `Rooms: lobby (3), games (2)`.
- Join, leave, disconnect, kick and timeout notices go only to the affected room. The admin also gets a direct confirmation of a kick, since they may be in a different room.
- Errors: room name blank or too long, already in that room, `leave$` from the lobby, and the room table being full.

### History on entering a room
- Each room keeps its last 15 chat messages in a circular buffer. A client receives a room's history, oldest first, when it connects (lobby) or joins a room.
- A message sent while someone is entering a room appears exactly once, either in their history or live, never duplicated or lost.
- Only chat messages are stored. Join, leave, kick and timeout notices are delivered live but not recorded, so they never push conversation out of the 15 slots.

### Inactive client removal
- A sweeper thread checks the least recently active client every second.
- After `INACTIVITY_LIMIT` (300 s) of silence the client is sent `ping$`. If it's still silent `PING_TIMEOUT` (5 s) later, it is removed and its room is notified.
- Any request, including `ret-ping$`, counts as activity. The client answers pings automatically, so an idle but running client is never removed.

### Input validation
- Request content is trimmed of surrounding whitespace.
- Blank, too-long (≥ 32 characters), duplicate and self-targeting names are rejected, as are requests from unconnected clients and non-admin kicks. Room names follow the same blank and length rules.
- Every handler returns a `handler_result_t` code. One table maps codes to messages, and the worker thread sends the error reply, so all error text lives in one place.

## Server design

### Threads

| Thread | Count | Job |
|---|---|---|
| Listener | 1 | Blocks in `udp_socket_read`, copies each packet and its sender address into a `malloc`'d struct, and pushes it onto the request queue |
| Worker | 16 (`NUM_WORKERS`) | Loops forever: pops a request, runs `handle_request`, sends any error reply, frees the struct |
| Sweeper | 1 | Every second, pings or removes the least recently active client |

All threads share one socket, opened once in `main`, and run for the lifetime of the server. Each request is a separate copy of the packet and sender address, because the listener reuses its buffers for the next packet. The listener allocates it and the worker that handles it frees it.

### Thread pool

The listener and workers form a **producer-consumer** pair around a circular queue of `QUEUE_SIZE` (256) `request *` pointers.

| Primitive | Starts at | Meaning | Who waits on it |
|---|---|---|---|
| `empty_slots` (semaphore) | 256 | free slots in the queue | the listener, when the queue is full |
| `full_slots` (semaphore) | 0 | queued requests | workers, when the queue is empty |
| `q_lock` (mutex) | | protects `q_head` / `q_tail` | anyone pushing or popping |

- **Push (listener):** `sem_wait(empty_slots)` → lock → write at `q_tail`, advance it → unlock → `sem_post(full_slots)`.
- **Pop (worker):** `sem_wait(full_slots)` → lock → read at `q_head`, advance it → unlock → `sem_post(empty_slots)`.
- The semaphores do the counting, so the queue needs no `count` variable.
- `sem_wait` is always called before taking `q_lock`. Waiting while holding the lock would block the thread that could free a slot.
- `handle_request` runs after `q_lock` is released, so workers handle requests in parallel.
- When all 256 slots are full, the listener waits and new packets queue in the kernel's socket buffer. The server's memory and thread count stay bounded under overload.

**Why a thread pool instead of one thread per request:** thread creation isn't paid per packet, and a flood of packets can't create an unbounded number of threads, each reserving its own stack.

### Data structures

- **Client list:** a doubly linked list. Insertion at the head is O(1), and with `prev` pointers removing a known node is also O(1). Lookups by name or address are O(n). All access goes through `client_list.c`, so the structure can be replaced without changing the handlers.
- **Client node:** name, address, mute list, current `room`, `last_active`, `heap_idx` and a `pinged` flag. Each client exists once; the list and the heap both point to the same node.
- **Room table:** a fixed array of `MAX_ROOMS` (128) rooms, with slot 0 as the lobby. Each room holds its name, a member count and its own circular history (the oldest message is at `(next - count + 15) % 15`). A client's room is a pointer into this table, so "same room" is a pointer comparison.
- **Inactivity heap:** an array-based min-heap of `client_node *`, keyed on `last_active` and growing with `realloc`. Each node stores its own `heap_idx`, updated on every swap, so updating or removing a specific client is O(log n) instead of a linear search.

### Synchronisation

| Lock | Type | Protects |
|---|---|---|
| `rw` | `pthread_rwlock_t` | The client list, every node's name, mute list and room, and the room table |
| `history_lock` | `pthread_mutex_t` | Every room's history buffer (private to `rooms.c`) |
| `heap_lock` | `pthread_mutex_t` | The heap array and every node's `last_active`, `heap_idx` and `pinged` |
| `q_lock` + `empty_slots` / `full_slots` | mutex + semaphores | The request queue |

| Read lock on `rw` | Write lock on `rw` |
|---|---|
| `say$` broadcast and history recording, `sayto$` lookup, `listrooms$`, the activity update after each request, kick/timeout notice broadcasts | `conn$`, `join$` / `leave$` (including creating a room and sending its history), `disconn$`, `kick$`, `rename$`, `mute$`, `unmute$`, timeout removal |

Several `say$` requests can run at once. Only operations that change the list, a client's room or the room table block others.

Rules that keep this correct:

1. **Fixed lock order:** `rw` first, then `heap_lock` or `history_lock`, which rules out deadlock. `heap_lock` and `history_lock` are never held together.
2. **Helpers don't lock; handlers do.** Each handler holds one lock across its whole check-then-modify sequence, so two simultaneous `conn$ Alice` requests can't both pass the duplicate-name check.
3. **No pointer to a node is used after its lock is released**, because another thread may free it. Data needed afterwards is copied first. Rooms are never freed, so a copied room pointer stays valid.
4. **Every early return releases the lock it holds.**

## Client design

### Threads

| Thread | Job |
|---|---|
| Sender | Reads a line from the keyboard with `fgets`, redraws the input line, and sends the line to the server. Stops after sending `disconn$` |
| Listener | Waits in `udp_socket_read`, splits each reply at the first `$` into a type and text, and acts on the type. Decides when the program ends |

Both threads share one UDP socket and the server's address. Each has its own message buffer, so they never write to the same memory. `main` joins only the listener: when it stops, `main` restores the screen and returns, which also ends a sender still waiting in `fgets`.

**Room prefix:** the listener keeps the current room in a local string, updated by every `room$`, so no lock is needed. Labels stay correct when changing room because of the server's ordering: the `<name> left` notice for the old room arrives before `room$`, and the new room's history and `<name> joined` arrive after it.

**Safe printing:** received text is always passed through a fixed `%s` format and is never used as the format string itself, so a message containing `%` can't crash the client.

### Split-screen UI

Built with ANSI escape codes, no external library.

- **Setup:** reads the terminal height with `ioctl(TIOCGWINSZ)`, clears the screen and sets a scroll region covering every row except the last. Text inside the region scrolls on its own, and the bottom row is the input line.
- **Showing a message (`display()`):** save the cursor, move to the last row of the chat area, print a newline and the message (the region scrolls up one row), then restore the cursor to where the user was typing. A half-typed line is never broken.
- **After each Enter:** the sender clears the bottom row and redraws `>`.
- **On exit:** `restore_screen()` resets the scroll region and clears the input row, so the shell prompt appears normally.

**Screen lock:** showing a message and redrawing the prompt each take several steps. If the two threads interleaved them, the cursor would be restored to an out-of-date position. A `screen_lock` mutex is held around each sequence and nothing else, and never while waiting in `fgets`, so typing never blocks incoming messages.

### Chat log

Every message shown is also appended to `iChat_<port>.txt`, named after the client's own port (found with `getsockname`), so several clients on one machine never share a log. Follow it live with `tail -f iChat_<port>.txt`. Only the listener writes to it, so no lock is needed.

### Leaving

| How | What happens |
|---|---|
| `disconn$` | Sent as typed; the server replies `bye$` and the listener exits |
| Ctrl+D | `fgets` returns `NULL`, and the sender sends `disconn$` itself |
| Ctrl+C | A `SIGINT` handler (registered with `sigaction`) sends `disconn$` instead of letting the signal kill the program. It only sends one packet and sets a flag, since functions like `printf` aren't safe in a signal handler. `SA_RESTART` lets an interrupted `fgets` carry on, and the listener treats `EINTR` from `recvfrom` as "read again" |
| Kicked or timed out | The listener receives `kicked$` / `bye$` and exits, even if the user is halfway through typing |

**Never waiting forever:** every way of leaving sets a `volatile sig_atomic_t` flag. The socket has a 2-second receive timeout (`SO_RCVTIMEO`), so the listener wakes up regularly. If the flag is set and either the reply is an error or nothing arrives for 2 seconds (server down, or a packet lost), the client prints `No reply from server. Exiting.` and exits anyway.

## Testing

- **Client on its own:** `nc -u -l 12000` stood in for the server, to check exactly what the client sends and how it handles each reply type, including malformed replies (no `$`), unknown types, and text containing `%`.
- **Full system:** the server with several clients and an admin client. Every command; duplicate names; mute together with rename; non-admin and admin kicks; history for late joiners; rooms and the room prefix; private messages and confirmations.
- **Inactivity:** with `INACTIVITY_LIMIT` lowered temporarily, an idle client answers pings and stays connected. A client frozen with `kill -STOP` is removed, and when resumed it reads the waiting `bye$` and exits cleanly.
- **Leaving:** `disconn$`, Ctrl+D and Ctrl+C, each while connected, before connecting, and with the server stopped.
- **UI:** bursts of messages arriving while a line is half typed.
- **Port check:** two clients requesting the same port.

## Limitations

**Server**
- **Fixed limits:** names and room names are at most 31 characters, and each client can mute at most 20 others.
- **No ordering guarantee for near-simultaneous messages.** Two broadcasts handled by different workers at the same moment can be delivered in either order (UDP doesn't guarantee ordering either). Each is still delivered and recorded exactly once.
- **Rooms persist once created**, keeping their history for later arrivals. At most 128 rooms can be created per server run, and empty rooms still appear in `listrooms$` with a count of 0.
- **`listrooms$` fits in one 1024-byte message.** With many long room names, the list is cut short rather than overflowing.
- **Names are case-sensitive:** `Bob` and `bob` are different users.

**Client**
- **Terminal resizing isn't handled.** The height is read once at startup, so arrange terminals before starting clients.
- **Terminal support:** tested in Ubuntu, Windows Terminal and tmux. VS Code's integrated terminal restores the cursor to the wrong row after scroll-region output; the client works around this by forcing the cursor back onto the input row after each message.
- **If the client is killed with `kill -9` or crashes,** it can't restore the terminal or tell the server. Run `reset` to fix the terminal; the server removes the client after the inactivity timeout.
- **A stopped server isn't noticed while chatting,** since UDP has no connection. It's detected only when leaving, through the 2-second timeout.
- **Each run creates a new log file.** Remove old ones with `rm iChat_*.txt`.

## Contributions

Built as a pair, with one person owning the client and the other the server.

| Area | Gregory | Ivan |
|---|:---:|:---:|
| Client (`chat_client.c`) | | ✓ |
| Split-screen UI and chat log | | ✓ |
| Server (`chat_server`, `handlers`, `client_list`, `min_heap`, `rooms`) | ✓ | |
| Thread pool | ✓ | |
| Chat rooms: server (room table, `join$`, `leave$`, `listrooms$`) | ✓ | |
| Chat rooms: client (room tracking and prefix) | | ✓ |
| End-to-end testing | | ✓ |
