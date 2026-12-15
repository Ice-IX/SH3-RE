# The message system (MessageNet.dll)

Silent Hunter III's engine passes events between objects as **messages**. The message layer is
the DLL **MessageNet.dll** (sources `src/silenthunter_root/silenthunter3/src/MessageNet/`). sh3.exe,
SimData.dll and plug-ins such as Multiplayer.act and EnvSim.act import it.
The same machinery is used in single player and in a network game; in a network game, messages
whose destination includes "remote" are also serialised into packets that the game's transport
sends to the other machines.

Everything below is read from the reconstructed source. Names that MessageNet does not export are
reconstructions; *(uncertain)* marks inferences. Reverse-engineering notes (link order, matching
state) are in `re/archive/docs/messagenet.md`.

## Source files

| File | Contents |
|------|----------|
| `IMessageNet.h` | the public interface (original file name): `SIDNet`, `IBaseObject`, `IMessage`, `CMessage`, `IObjectCreator`, `TObjectCreator<T, ID>`, `IMessenger`, `IIDManager` |
| `IMessengerDll.h` | the DLL's own view of `IMessenger` (real slot names and argument types) |
| `Message.cpp`, `Messenger.h`, `NetStream.inl` | `CMessage`, the messenger `CMessenger`, the packet stream `CNetStream`, the creator registry |
| `IDManager.cpp`, `IDManager.h` | the network ID manager `CIDManager` / `TIDManager<T>` |
| `DefaultIDManager.cpp`, `MessageNet.cpp` | the default ID manager and messenger, DllMain, globals |

## Objects and IDs

* Anything that can receive messages derives from `IBaseObject` (`GetInterface`, `GetObjectType`
  = a 16-bit class/type id, `GetID`, `HandleMessage`).
* Objects that must be addressed across machines get a network ID `SIDNet {id, machine}` from the
  **ID manager**. A "world" is the ID namespace of one machine: world *n* = machine *n*; single
  player has one world. Objects are registered in the *current* world (`SetCrtWorld`); the game
  switches the current world around registrations (e.g. units commanded by player slot *n* are
  registered in world *n*, mission objects in the server slot's world). Nil = `{0xFFFF, 0xFF}`.
* Each world has a table of slots with a free list. It starts at the table size given at creation
  (0x1000 for the default manager) and grows by a factor 1.4 when full, up to 0xFFFF slots.
  Freed IDs go to the end of the free list. `SetNumWorlds` sizes the manager for the number of
  machines in a session.
* Every replicated class has one global `TObjectCreator<T, ID>`; it registers the type id with the
  creator registry at start-up, so a receiving machine can create a fresh object of the type
  (`IObjectCreator::Create(type)`). sh3.exe's own messages use ids 0x6f-0x7d (mission replication,
  see `mission-logic.md`), 0xc317 (contacts) and others.

## Messages

`CMessage` (0x24 bytes) is the base of all messages: target `m_To` and sender `m_From` (SIDNet),
destination machine `m_ToMacID`, dispatch rate, time posted, time to dispatch, flags and the flags
at posting time. A message is static (`bStatic`: owned and reused by its owner) or heap-allocated
(deleted after delivery by `DeleteMe`).

### Flag bits

| Bits | Meaning (from the messenger code) |
|------|-----------------------------------|
| 0x0003 | destination class: 0 remote only, 1 remote and local, 2 local only, 3 remote to `m_ToMacID` only |
| 0x000C | addressing on the wire: 0 by object type (receiver creates a new object), 4/8 by object ID of the sender's world, 0xC by object ID with world |
| 0x0010 | hold: when due, time-stamp and wait until bit 0x40 is set |
| 0x0080 | the message is in a queue (cannot be deleted, cannot be posted again) |
| 0x0100 | reliable stream (else unreliable) |
| 0x0200 | send ahead: serialise to the network as soon as possible, deliver locally when due |
| 0x0400 | repeat: re-queued after each dispatch at the next period of its dispatch rate |
| 0x0800 | flush the stream right after writing this message |

### Posting and delivery (CMessenger)

* `Post(msg, delay)`: the message's dispatch time is `now + max(delay, time to the next multiple
  of 1/rate)` when it has a dispatch rate, else `now + delay`. Time is the transport's clock
  (`INetTransport::GetTime`; its unit is defined by the game). The queue holds at most 10000
  messages; when full, `Post` first runs `Update`.
* `Update()` runs once per frame:
  1. read every incoming packet; for each message in it: create the object by type or find it by
     ID, deserialise the body, then deliver it at once if due, otherwise queue it;
  2. walk the queue: due messages are sent to the network and/or delivered locally according to
     their destination class; "send ahead" messages are sent before they are due; repeating
     messages are rescheduled, the others released;
  3. flush the write streams to the transport.
* Local delivery: `OnReceive` may consume the message; a message without a target ID goes to
  every handler registered with `AddHandler(type, object)` for the message's object type, a
  message with a target ID to that object's `HandleMessage` (the argument is the message).
* `CancelMessage` removes a queued message; the game's message destructors use it.
* Statistics: `GetSendStats` / `GetRecvStats` (messages and bytes since the last reset) and
  `GetStat(0..2)` (queue length now, before and after the last dispatch pass); the Network.Monitor
  overlay of Multiplayer.act shows them.

### Packets

Two write streams per machine (reliable and unreliable), 0x3FF bytes each. A packet starts with
one machine-number byte, followed by messages. Each message is a 16-bit big-endian header
(bits 0-9 length in bytes including the header, bits 10-13 the physical destination
`GetPhysicalDest()`, bits 14-15 the addressing kind), then the object type (kind 0) or the object
ID (+ world byte for kind 0xC), then the body written by the message's `Serialize`. All values are
big-endian. A message that does not fit causes the stream to be sent and restarted; a stream that
overflows in the middle of a message is rolled back to the message start.

*(uncertain)* The leading byte is written as the destination stream's machine index and read by
the receiver as the sender's machine number; the transport presumably routes accordingly.

## Configuration

None: MessageNet reads no files. Tracing (`SetTraceFile`) is compiled out of the release DLL.
