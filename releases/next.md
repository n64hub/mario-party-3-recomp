**Fixed:**

- **A room made from the Online menu no longer turns every guest away** (online play is shown only with MPNET_ONLINE=1): the room took every guest's ROM for a different one, so its host could never press Start.
- **Online play is in the web build too, for testers only** (hidden, as on the desktop): two pages of the same build can play each other with a room code over WebRTC, when the page's address asks for it and names a mailbox server. No server is set up for it yet, so nothing changes for players.
