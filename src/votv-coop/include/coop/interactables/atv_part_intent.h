// coop/interactables/atv_part_intent.h -- a client's work on an ATV's wheels and spare
// (AtvPartIntent), run by the host.
//
// Which tyres are on and whether the spare is are presence, taken from the host's own copy only
// (atv_condition_sync), and a client's births do not cross. So the bodies that change them are
// cancelled on a client at the script gate and asked of the host: unscrewPanel (a wheel unbolted),
// putTire (the held wheel fitted), playerUsedOn's spare-stow branch, and actionOptionIndex's spare
// take. A fit or stow destroys the held wheel on the client as the body would and carries its
// scalars. The host judges the sender and the ATV, runs the game's own unscrew or writes the fields
// the body writes, and the part's birth and the presence in AtvState cross as the host's; a refused
// fit or stow is refunded as a prop beside the sender, and a taken spare is born there too.
// A wheel knocked off by damage on a client syncer's own copy is asked the same way (the eject op):
// the syncer's game runs its own eject, the client asks the host to run the same eject on its copy
// and destroys the local wheel prop its own eject spawned, which cannot travel.
// The battery is atv_gate's (AtvRequest). docs/vehicles.md carries the lane.

#pragma once

#include <cstdint>
#include <string>

namespace coop::net {
class Session;
struct AtvPartIntentPayload;
}  // namespace coop::net

namespace coop::atv_part_intent {

// Idempotent: caches `session` and registers the four script-gate watches on ATV_C, once.
void Install(coop::net::Session* session);

// HOST: a client's AtvPartIntent (router: event_dispatch_atv_part.cpp). Game thread.
void OnIntent(coop::net::Session& session, const coop::net::AtvPartIntentPayload& payload, uint8_t senderSlot);

// CLIENT: a syncer's stream block shows `fell` wheel bits the host's presence had on and this copy's
// mask no longer has (the game knocked those wheels off by damage on this syncer's copy). For each
// bit the host is asked to run the same eject on its copy (AtvPartIntent, the eject op), and once an
// ask is on the wire the local wheel props the eject spawned -- untracked births that cannot travel
// -- are destroyed with no destroy sent. Returns the bits whose ask the session accepted (0 under
// the red atv_eject_ask_off, on a refused send, or for a null actor). Game thread.
uint8_t OnSyncerWheelsLost(coop::net::Session& session, const std::wstring& key, void* atv, uint8_t fell);

// Counters for the session-end line and the drill.
struct Stats {
    uint64_t asked;     // CLIENT: bodies cancelled here and asked of the host, and lost wheels asked (the eject op)
    uint64_t ran;       // HOST: asked changes it ran
    uint64_t refused;   // HOST: asked changes it refused
    uint64_t refunded;  // HOST: refused fits and stows it gave back as a prop
};
Stats GetStats();

// Session end: the counters are said and cleared, the senders' budgets filled.
void OnDisconnect();

}  // namespace coop::atv_part_intent
