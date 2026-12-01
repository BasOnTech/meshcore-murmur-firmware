# Blocking nodes

A blocked node's packets are dropped on this device before anything sees them: the screen, the history,
notifications and a connected companion app. Up to 16 entries, saved in LittleFS (`/meshmesh/blocked.0|1`,
`src/mesh/Blocklist.cpp`).

- **A node** (by its public key): its direct messages, room posts (matched by the 4 key bytes a post carries) and
  adverts (the node's card stops updating). M9: MNU in a direct chat → Block / Unblock. Web page: Block on the node's
  card.
- **A channel sender** (by name): channel posts carry only the sender's name, unverified, so blocking a name drops
  every post under that name on this device. Web page: "Block sender" on a channel message's detail page.
- The list: web page Settings → Blocked (Unblock), USB/BLE `block`, `block add {"key":"64 hex","name":"..."}`,
  `block remove N`. `block` also counts the packets dropped since boot.

MeshCore still sends the ACK of a direct message on receipt, so the blocked node is not told it is blocked. Blocking
changes nothing for repeating: as a repeater or a relaying node the board still passes the node's packets on.
