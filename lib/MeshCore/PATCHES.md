Local bounds fixes (wire format unchanged):

- Utils::MACThenDecrypt rejects non-integral AES blocks and oversized input before decrypting. A valid channel HMAC does not prove ciphertext length is safe.
- Mesh::onRecvPacket checks the decrypted path and extra-type byte fit inside the authenticated plaintext before passing a return path to callbacks.

- CommonCLI::handleCommand copies command arguments into its 132-byte work buffer with StrHelper::strncpy instead of strcpy (tempradio, sensor set, set radio, set radio.extra.sf); an admin CLI line can be 160 bytes.

- Dispatcher::calcRxDelay computes the receive delay with powf instead of the double pow: the same heuristic, and the nRF52 images (1 MB flash) no longer link the double pow (about 3.5 KB). Wire format unchanged.

- Build warnings only, no behaviour change: the member initialiser lists of Dispatcher, Mesh, AdvertDataBuilder, NodePrefs and CommonCLI follow the declaration order (-Wreorder; every initialiser stores an argument or `this`), and BaseChatMesh::resetContacts casts the contact table to `void*` for memset (-Wclass-memaccess).

Backported from upstream MeshCore 1.19.0 (wire format unchanged):

- BaseChatMesh::onAckRecv tests isRouteFlood() before markDoNotRetransmit(), which sets the header to 0xFF and made the reciprocal path retry for a flooded ACK unreachable (meshcore-dev/MeshCore#3903).
- ContactInfo::isEmptySlot; onAdvertRecv, searchPeersByHash, searchContactsByPrefix, lookupContactByPubKey and removeContact skip unused anonymous slots, whose all-zero key would match hash 0x00 and give an all-zero shared secret (#3639).
- Mesh::onRecvPacket forwards a direct ACK (plain or multipart) after the direct retransmit delay instead of at once, and routeDirectRecvAcks spaces the extra ACKs 300 ms apart from that point (meshcore-dev/MeshCore@6df5aaed, MeshCore 1.18.0).
- RegionMap::findMatch returns the wildcard region (when it allows the mask) for a packet whose first transport code is 0: scope 0 is un-scoped (meshcore-dev/MeshCore@01f9293b, MeshCore 1.18.0, and @bd882a2a, 1.19.0). Unlike upstream, src/mesh/MeshServer.cpp keeps a share (codes {0,0}) from matching.
- From the 1.19.0 security patch (meshcore-dev/MeshCore e4f89eb9): helpers/ReplyEchoGuard.h (new, unchanged), mesh::isValidUtf8TextAndPadding in UTF8Helpers.h, ERR_EVENT_DIAG1 in Dispatcher.h, ClientInfo::last_req_timestamp (requests keep their own replay timestamp, not stored), and BaseChatMesh::onPeerDataRecv drops text that is not valid UTF-8 with zero padding.
- ClientACL::putClient returns NULL instead of evicting an admin when every entry is an admin; applyPermissions treats that as a failure (#3950).
- ClientACL::putClient evicts unsaved entries (permissions 0, which save() skips) before saved ones, and with `guest` set never evicts a saved entry (meshcore-dev/MeshCore@0b1713f8, 1.19.0; without upstream's RAM-only shared_login flag: our guest and read-only logins already have permissions 0).
- CommonCLI `set af` accepts only 0-9 (#3389) and `set agc.reset.interval` is limited to 0-1020 s, which fit its byte (#3469), both MeshCore 1.18.0.
- StaticPoolPacketManager ignores NULL packets in free/queueOutbound/queueInbound, reports a free into a full pool (a double free), and PacketQueue::get/itemAt reject a negative or past-the-end index (#3393, MeshCore 1.18.0).
- BaseChatMesh::sendMessage/sendCommandData drop only our previous text from the send queue (by packet hash); the meshcomod snapshot dropped every queued TXT_MSG, including direct messages relayed for other nodes.
- MAX_SEARCH_RESULTS is 24 instead of 8, as in MeshCore 1.19.0: more contacts sharing a 1-byte hash are tried.

All other selected upstream sources retain their original implementation.
