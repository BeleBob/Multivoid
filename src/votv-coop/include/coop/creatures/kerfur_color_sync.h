// coop/creatures/kerfur_color_sync.h -- a custom-colour Kerfus's colour is the host's.
//
// The colour is the actor's `hsv` on the Kerfus (`p_kerfus_col_C`): its colour picker calls intComs_applyColor, which
// stores RGBToHSV of the picked colour and repaints that copy alone, so a colour one player picked was seen by nobody
// else. (The custom-colour Omega box's colour and picker are coop/props/prop_act_kerfur_colour's, state kind 22, and
// the Omega creature's colour crosses as its looks, coop/creatures/npc_mirror_families.) HOST: its own Kerfus pick, a
// client's asked pick and a joiner each get the actor's colour (KerfurColorState). CLIENT: its pick is refused on its
// copy and asked of the host (KerfurColorIntent); it writes the host's colour and repaints with the class's own
// function. Game thread.

#pragma once

namespace coop::net {
class Session;
struct KerfurColorPayload;
struct KerfurColorIntentPayload;
}  // namespace coop::net

namespace coop::kerfur_color_sync {

// Store the session. Idempotent; called at each session start.
void Install(coop::net::Session* session);

// The watches, once; a client's coalesced asks and its parked colours. Game thread, each pump tick.
void Tick();

// HOST: `actor`'s colour to every peer, when it is a coloured kerfur with an element id; nothing otherwise.
void HostAnnounce(void* actor);

// A client's receiver: an actor's colour.
void OnState(const coop::net::KerfurColorPayload& p);

// The host's receiver: a client's pick.
void OnIntent(int senderSlot, const coop::net::KerfurColorIntentPayload& p);

// HOST: every coloured kerfur's colour, to a joiner at its ready edge.
void SendJoin(int slot);

// The session ended: everything is forgotten.
void OnDisconnect();

}  // namespace coop::kerfur_color_sync
