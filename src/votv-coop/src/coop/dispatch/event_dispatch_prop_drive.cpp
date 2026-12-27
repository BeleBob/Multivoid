// coop/dispatch/event_dispatch_prop_drive.cpp -- the reliable kinds of world props and world state that no family file
// of its own carries: a driven prop's stream and its syncer, a prop that ends by its own act, a second hold refused,
// containers and pries, hand records, covers, dingus finds, plants, floods, sounds, the ATV, spills, buckets and spawner
// rolls. The machines a player runs are event_dispatch_prop_device.cpp's, a world food's event_dispatch_food.cpp's, the
// ambient creatures' and fixtures' event_dispatch_ambient.cpp's and the developer reports' event_dispatch_dev.cpp's.
// Each case validates at the trust boundary and hands off to its module. The switch below is the family's membership
// declaration; nothing re-lists it.
// Family contract per coop/dispatch/event_dispatch.h: true iff msg.kind is in it.

#include "event_dispatch.h"  // co-located private header (src tree, not include/)

#include "coop/element/registry.h"
#include "coop/creatures/kerfur_color_sync.h"  // a custom-colour kerfur's colour, the host's
#include "coop/photo/album_sync.h"
#include "coop/photo/photography_plus_sync.h"
#include "coop/props/photo_flash_sync.h"  // a camera's shutter and flash, every player's
#include "coop/props/doll_sync.h"  // a bunny doll: the host's, by its save key, on every peer
#include "coop/props/flame_sync.h"        // a flamethrower's flame and a crank flashlight's crank, every player's
#include "coop/props/wire_sync.h"  // a wire, its circuit and its parts, the host's
#include "coop/props/joint_sync.h"  // a weld, a strut and a glue point, the host's
#include "coop/items/item_contents.h"      // the host's count of a held item, set on its holder
#include "coop/interactables/cremator_fuel.h"  // the cremator's fuel, valve and nozzle, the host's
#include "coop/interactables/camera_screen_sync.h"  // a camera's name and a TV's camera, the host's
#include "coop/interactables/camera_aim_sync.h"  // a camera turned by any player, the host's
#include "coop/interactables/camera_watch_sync.h"  // a camera watched by any player, the host's
#include "coop/world/plant_edit_gate.h"
#include "coop/world/plant_sync.h"
#include "coop/player/chair_seat.h"
#include "coop/props/printer_sync.h"
#include "coop/world/flood_sync.h"
#include "coop/world/sound_relay.h"
#include "coop/world/agrav_sync.h"
#include "coop/interactables/atv_host_judge.h"
#include "coop/interactables/atv_host_sync.h"
#include "coop/props/prop_drive_stream.h"  // the driven-prop end edge
#include "coop/props/prop_hold_claim.h"    // the client's receiver of a refused hold
#include "coop/props/self_end.h"           // a prop that ends by its own act: both sides' receivers
#include "coop/props/dingus_sync.h"  // a found dingus: a client's report, the host's word
#include "coop/props/prop_pry_host.h"      // a client's pry ask, judged by the host
#include "coop/props/prop_pry_sync.h"      // the host's pried-prop state, applied by a client
#include "coop/props/velocity_stick.h"     // a blade's stick: the host's state, a client's ask
#include "coop/props/arir_gun_sync.h"      // an arir gun's beam, every player's
#include "coop/props/fishing_sync.h"  // a fishing rod's line, bait and catch, every player's
#include "coop/player/hand_record_sync.h"  // a held item's own record on its hand mirrors
#include "coop/world/cover_sync.h"  // the desk's back plates and the stations' doors
#include "coop/props/prop_syncer.h"        // the client's answer receiver
#include "coop/props/bucket_sync.h"        // a bucket's water and concrete: the host's rows, a client's asks
#include "coop/props/bucket_pour.h"        // a client's tipped bucket's pour, the host's to spawn
#include "coop/props/prop_syncer_host.h"   // the host's claim judge and a client's End
#include "coop/props/rdrone_sync.h"        // a remote drone's flight, switch and energy, the host's

#include "coop/interactables/battery_charger_sync.h"  // the battery charger's four slots, the host's
#include "coop/interactables/garbage_bin_sync.h"
#include "coop/interactables/door_dent_sync.h"  // a hit door's leaves, the host's
#include "coop/props/container_break.h"
#include "coop/world/ground_hose_sync.h"
#include "coop/world/spill_sync.h"
#include "coop/world/anomaly_ask.h"
#include "coop/interactables/car_charger_sync.h"
#include "coop/voice/repeater_voice.h"
#include "coop/props/craft_sync.h"
#include "coop/props/scoop.h"
#include "coop/props/soap_sync.h"  // a soap bar's uses are the host's
#include "coop/world/spawner_roll_intent.h"
#include "ue_wrap/core/log.h"
#include "ue_wrap/devices/atv.h"   // ClampCharge: a host state's battery

#include <cmath>
#include <cstring>

namespace coop::event_feed {

namespace {


// Every fishing message the dispatcher drops (the wrong way, the wrong length or out of range), one counter.
void DropFish(const net::Session::ReliableMessage& msg) {
    static uint64_t s_dropped = 0;
    const uint64_t n = ++s_dropped;
    if ((n & (n - 1)) == 0)
        UE_LOGW("event_feed: a fishing message dropped (the wrong way, of %zu bytes or out of range), from slot %d: %llu so far",
                static_cast<size_t>(msg.payloadLen), msg.senderPeerSlot, static_cast<unsigned long long>(n));
}


}  // namespace

void PropDrive_CrematorFuel(net::Session& session, const net::Session::ReliableMessage& msg);
void PropDrive_FlameState(net::Session& session, const net::Session::ReliableMessage& msg);
void PropDrive_CrankCue(net::Session& session, const net::Session::ReliableMessage& msg);
void PropDrive_AgravState(net::Session& session, const net::Session::ReliableMessage& msg);
void PropDrive_CameraNameAsk(net::Session& session, const net::Session::ReliableMessage& msg);
void PropDrive_CameraAimAsk(net::Session& session, const net::Session::ReliableMessage& msg);
void PropDrive_CameraWatchAsk(net::Session& session, const net::Session::ReliableMessage& msg);
void PropDrive_WireAsk(net::Session& session, const net::Session::ReliableMessage& msg);
void PropDrive_WireBorn(net::Session& session, const net::Session::ReliableMessage& msg);
void PropDrive_WireCut(net::Session& session, const net::Session::ReliableMessage& msg);
void PropDrive_WirePulse(net::Session& session, const net::Session::ReliableMessage& msg);
void PropDrive_WirePower(net::Session& session, const net::Session::ReliableMessage& msg);
void PropDrive_WireSwitchState(net::Session& session, const net::Session::ReliableMessage& msg);
void PropDrive_WeldAsk(net::Session& session, const net::Session::ReliableMessage& msg);
void PropDrive_WeldBorn(net::Session& session, const net::Session::ReliableMessage& msg);
void PropDrive_GstAsk(net::Session& session, const net::Session::ReliableMessage& msg);
void PropDrive_GstTie(net::Session& session, const net::Session::ReliableMessage& msg);
void PropDrive_GlueAsk(net::Session& session, const net::Session::ReliableMessage& msg);
void PropDrive_GlueBorn(net::Session& session, const net::Session::ReliableMessage& msg);
void PropDrive_SoapUseAsk(net::Session& session, const net::Session::ReliableMessage& msg);
void PropDrive_FloodState(net::Session& session, const net::Session::ReliableMessage& msg);
void PropDrive_ChargerState(net::Session& session, const net::Session::ReliableMessage& msg);
void PropDrive_PrintAsk(net::Session& session, const net::Session::ReliableMessage& msg);
void PropDrive_PrinterJob(net::Session& session, const net::Session::ReliableMessage& msg);
void PropDrive_SoundAt(net::Session& session, const net::Session::ReliableMessage& msg);
void PropDrive_AtvHostState(net::Session& session, const net::Session::ReliableMessage& msg);
void PropDrive_SpillState(net::Session& session, const net::Session::ReliableMessage& msg);
void PropDrive_SpillPour(net::Session& session, const net::Session::ReliableMessage& msg);
void PropDrive_SpawnerRollIntent(net::Session& session, const net::Session::ReliableMessage& msg);
void PropDrive_GarbageBinState(net::Session& session, const net::Session::ReliableMessage& msg);
void PropDrive_ContainerBreakRequest(net::Session& session, const net::Session::ReliableMessage& msg);
void PropDrive_PryAsk(net::Session& session, const net::Session::ReliableMessage& msg);
void PropDrive_AnomalyAsk(net::Session& session, const net::Session::ReliableMessage& msg);
void PropDrive_DoorDentState(net::Session& session, const net::Session::ReliableMessage& msg);

bool HandlePropDriveEvent(net::Session& session,
                          const net::Session::ReliableMessage& msg) {
    switch (msg.kind) {
    case net::ReliableKind::PropDriveEnd: {
        // A driven prop's stream closed: the host's to all, or a syncing client's to the host. Never
        // relayed; validated here and applied by the stream's receiver on the game thread.
        if (msg.payloadLen < sizeof(net::PropDriveEndPayload)) {
            UE_LOGW("event_feed: PropDriveEnd payload too short (%zu < %zu)",
                    static_cast<size_t>(msg.payloadLen), sizeof(net::PropDriveEndPayload));
            break;
        }
        net::PropDriveEndPayload p{};
        std::memcpy(&p, msg.payload, sizeof(p));
        const float vals[12] = { p.x, p.y, p.z, p.pitch, p.yaw, p.roll,
                                 p.linVelX, p.linVelY, p.linVelZ, p.angVelX, p.angVelY, p.angVelZ };
        bool finite = true;
        for (float v : vals) { if (!std::isfinite(v)) { finite = false; break; } }
        if (!finite) { UE_LOGW("event_feed: PropDriveEnd floats non-finite -- dropping"); break; }
        if (std::fabs(p.x) > net::kMaxCoord || std::fabs(p.y) > net::kMaxCoord ||
            std::fabs(p.z) > net::kMaxCoord) {
            UE_LOGW("event_feed: PropDriveEnd location out of bounds (%.1f,%.1f,%.1f) -- dropping",
                    p.x, p.y, p.z);
            break;
        }
        if (p.eid == 0u || p.eid == coop::element::kInvalidId ||
            !coop::element::Registry::IsAllowedHostAllocatedEid(p.eid)) {
            UE_LOGW("event_feed: PropDriveEnd eid=0x%08x not a valid host-allocated id -- dropping", p.eid);
            break;
        }
        if (session.role() == net::Role::Host) {
            // A client's End for a prop it syncs: the host judges it against the row's syncer and
            // generation, and re-publishes it; the stream's receiver is the client side.
            if (msg.senderPeerSlot < 1 || msg.senderPeerSlot >= net::kMaxPeers) {
                UE_LOGW("event_feed: PropDriveEnd from invalid senderPeerSlot=%d -- dropping", msg.senderPeerSlot);
                break;
            }
            ::coop::prop_syncer_host::OnClientEnd(session, p, static_cast<uint8_t>(msg.senderPeerSlot));
            break;
        }
        ::coop::prop_syncer::OnHostEnd(p.eid, p.gen);   // the entry of the generation the host ended goes
        ::coop::prop_drive_stream::OnEnd(p);   // the router is on the game thread; PropRelease's shape
        break;
    }
    case net::ReliableKind::PropSyncClaim: {
        // CLIENT->HOST: this client's interaction moves a prop and it asks to be its syncer. The host
        // judges the claim and answers it (coop::prop_syncer_host::OnClaim). Never relayed.
        if (session.role() != net::Role::Host) {
            UE_LOGW("event_feed: PropSyncClaim received on a client -- dropping");
            break;
        }
        if (msg.senderPeerSlot < 1 || msg.senderPeerSlot >= net::kMaxPeers) {
            UE_LOGW("event_feed: PropSyncClaim from invalid senderPeerSlot=%d -- dropping", msg.senderPeerSlot);
            break;
        }
        if (msg.payloadLen < sizeof(net::PropSyncClaimPayload)) {
            UE_LOGW("event_feed: PropSyncClaim payload too short (%zu < %zu)",
                    static_cast<size_t>(msg.payloadLen), sizeof(net::PropSyncClaimPayload));
            break;
        }
        net::PropSyncClaimPayload p{};
        std::memcpy(&p, msg.payload, sizeof(p));
        if (p.key.len > sizeof(p.key.data) || p.eid == 0u ||
            !coop::element::Registry::IsAllowedHostAllocatedEid(p.eid)) {
            UE_LOGW("event_feed: PropSyncClaim eid=0x%08x key.len=%u malformed -- dropping", p.eid,
                    static_cast<unsigned>(p.key.len));
            break;
        }
        ::coop::prop_syncer_host::OnClaim(session, p, static_cast<uint8_t>(msg.senderPeerSlot));
        break;
    }
    case net::ReliableKind::PropSyncAnswer: {
        // HOST->CLIENT: the host's verdict on a claim, or the end of a row it granted. Host-authored: a
        // client's copy is refused at the host's receive edge (client_authorship.h).
        if (msg.payloadLen < sizeof(net::PropSyncAnswerPayload)) {
            UE_LOGW("event_feed: PropSyncAnswer payload too short (%zu < %zu)",
                    static_cast<size_t>(msg.payloadLen), sizeof(net::PropSyncAnswerPayload));
            break;
        }
        net::PropSyncAnswerPayload p{};
        std::memcpy(&p, msg.payload, sizeof(p));
        if (p.eid == 0u || p.result < static_cast<uint8_t>(net::PropSyncResult::Granted) ||
            p.result > static_cast<uint8_t>(net::PropSyncResult::Refused) ||
            p.refusal >= net::kPropSyncRefusalCount) {
            UE_LOGW("event_feed: PropSyncAnswer eid=0x%08x result=%u refusal=%u malformed -- dropping", p.eid,
                    static_cast<unsigned>(p.result), static_cast<unsigned>(p.refusal));
            break;
        }
        ::coop::prop_syncer::OnAnswer(p);
        break;
    }
    case net::ReliableKind::PropSelfEnd: {
        // A prop that ends by its own act (coop/props/self_end): the host takes a client's contact and answer, a client
        // the host's question. Never relayed. The world-ready and authorship checks are the module's.
        using Refusal = ::coop::self_end::Refusal;
        const bool host = session.role() == net::Role::Host;
        if (msg.payloadLen != sizeof(net::PropSelfEndPayload)) {
            ::coop::self_end::NoteRefused(Refusal::Malformed, msg.senderPeerSlot);
            break;
        }
        net::PropSelfEndPayload p{};
        std::memcpy(&p, msg.payload, sizeof(p));
        const auto word = static_cast<net::PropSelfEndWord>(p.word);
        const bool rightWay =
            host ? (msg.senderPeerSlot >= 1 && msg.senderPeerSlot < net::kMaxPeers &&
                    (word == net::PropSelfEndWord::Contact || word == net::PropSelfEndWord::Seen ||
                     word == net::PropSelfEndWord::Unseen))
                 : (msg.senderPeerSlot == 0 && word == net::PropSelfEndWord::Look);
        if (!rightWay) {
            ::coop::self_end::NoteRefused(Refusal::WrongWay, msg.senderPeerSlot);
            break;
        }
        bool sane = p.eid != 0 && coop::element::Registry::IsAllowedHostAllocatedEid(p.eid) && !p._pad[0] &&
                    !p._pad[1] && !p._pad[2];
        for (const float v : p.place) sane = sane && std::isfinite(v) && std::fabs(v) <= net::kMaxCoord;
        if (!sane) {
            ::coop::self_end::NoteRefused(Refusal::Malformed, msg.senderPeerSlot);
            break;
        }
        if (host) ::coop::self_end::OnHostMessage(session, p, msg.senderPeerSlot);
        else      ::coop::self_end::OnClientMessage(p);
        break;
    }
    case net::ReliableKind::PropHoldRefused: {
        // HOST->CLIENTS: the host kept another hold of a prop and refused this one. Host-authored: a client's copy
        // is refused at the host's receive edge (client_authorship.h).
        if (session.role() == net::Role::Host) {
            UE_LOGW("event_feed: PropHoldRefused received on the host -- dropping");
            break;
        }
        if (msg.payloadLen < sizeof(net::PropHoldRefusedPayload)) {
            UE_LOGW("event_feed: PropHoldRefused payload too short (%zu < %zu)",
                    static_cast<size_t>(msg.payloadLen), sizeof(net::PropHoldRefusedPayload));
            break;
        }
        net::PropHoldRefusedPayload p{};
        std::memcpy(&p, msg.payload, sizeof(p));
        if (p.key.len > sizeof(p.key.data) || p.holdGen == 0 || p.slot < 1 || p.slot >= net::kMaxPeers ||
            (p.holder >= net::kMaxPeers && p.holder != net::kHoldRefusedPinned) || p.holder == p.slot) {
            UE_LOGW("event_feed: PropHoldRefused slot=%u holder=%u hold=%u key.len=%u malformed -- dropping",
                    static_cast<unsigned>(p.slot), static_cast<unsigned>(p.holder),
                    static_cast<unsigned>(p.holdGen), static_cast<unsigned>(p.key.len));
            break;
        }
        ::coop::prop_hold_claim::OnRefused(p);
        break;
    }
    case net::ReliableKind::HandRecord: {
        // Any peer to the host, the host to all (coop/player/hand_record_sync); chunked.
        if (msg.senderPeerSlot < 0 || msg.senderPeerSlot >= net::kMaxPeers) {
            UE_LOGW("event_feed: HandRecord from invalid senderPeerSlot=%d -- dropping", msg.senderPeerSlot);
            break;
        }
        if (msg.payloadLen < sizeof(net::BlobChunkPayload)) break;
        net::BlobChunkPayload c{};
        std::memcpy(&c, msg.payload, sizeof(c));
        ::coop::hand_record_sync::OnChunk(c, static_cast<uint8_t>(msg.senderPeerSlot));
        break;
    }
    case net::ReliableKind::FishAsk:
    case net::ReliableKind::FishState: {
        // FishAsk CLIENT->HOST, FishState HOST->ALL (coop/props/fishing_sync). Exact length, fields checked by the lane.
        const bool ask = msg.kind == net::ReliableKind::FishAsk;
        net::FishPayload p{};
        if (ask != (session.role() == net::Role::Host) || msg.payloadLen != sizeof(net::FishPayload)) {
            DropFish(msg);
            break;
        }
        std::memcpy(&p, msg.payload, sizeof(p));
        if (!::coop::fishing_sync::WellFormed(ask, p)) {
            DropFish(msg);
            break;
        }
        if (ask) ::coop::fishing_sync::OnAsk(msg.senderPeerSlot, p);
        else ::coop::fishing_sync::OnState(p);
        break;
    }
    case net::ReliableKind::CoverState:
    case net::ReliableKind::CoverIntent: {
        // CoverState HOST->ALL (op 5 to one asker), CoverIntent CLIENT->HOST (coop/world/cover_sync). Exact length.
        const bool intent = msg.kind == net::ReliableKind::CoverIntent;
        if (intent != (session.role() == net::Role::Host) || msg.payloadLen != sizeof(net::CoverPayload)) {
            UE_LOGW("event_feed: a cover message the wrong way or of %zu bytes from slot %d -- dropping",
                    static_cast<size_t>(msg.payloadLen), msg.senderPeerSlot);
            break;
        }
        net::CoverPayload p{};
        std::memcpy(&p, msg.payload, sizeof(p));
        if (intent) ::coop::cover_sync::OnIntent(msg.senderPeerSlot, p);
        else ::coop::cover_sync::OnState(p);
        break;
    }
    case net::ReliableKind::DingusFound:
    case net::ReliableKind::DingusReport: {
        // DingusFound HOST->ALL, DingusReport CLIENT->HOST (coop/props/dingus_sync). Exact length, then a well-formed key.
        const bool report = msg.kind == net::ReliableKind::DingusReport;
        static_assert(sizeof(net::DingusFoundPayload) == sizeof(net::DingusReportPayload));
        if (report != (session.role() == net::Role::Host) || msg.payloadLen != sizeof(net::DingusReportPayload)) {
            ::coop::dingus_sync::CountDropped(msg.senderPeerSlot, msg.payloadLen);
            break;
        }
        net::WireKey key{};
        std::memcpy(&key, msg.payload, sizeof(key));
        if (!::coop::dingus_sync::WireKeyWellFormed(key)) {
            ::coop::dingus_sync::CountDropped(msg.senderPeerSlot, msg.payloadLen);
            break;
        }
        if (report) {
            net::DingusReportPayload p{};
            p.key = key;
            ::coop::dingus_sync::OnReport(msg.senderPeerSlot, p);
        } else {
            net::DingusFoundPayload p{};
            p.key = key;
            ::coop::dingus_sync::OnFound(p);
        }
        break;
    }
    case net::ReliableKind::RepeaterCue: {
        // CLIENT->HOST its use of a mic repeater, HOST->ALL a player's (coop/voice/repeater_voice).
        if (msg.payloadLen != sizeof(net::RepeaterCuePayload)) break;
        net::RepeaterCuePayload p{};
        std::memcpy(&p, msg.payload, sizeof(p));
        ::coop::voice::repeater_voice::OnCue(msg.senderPeerSlot, p);
        break;
    }
    case net::ReliableKind::RepeaterFrame: {
        // CLIENT->HOST its recording's frames, HOST->ALL the recorder's (coop/voice/repeater_voice).
        if (msg.payloadLen != sizeof(net::RepeaterFramePayload)) break;
        net::RepeaterFramePayload p{};
        std::memcpy(&p, msg.payload, sizeof(p));
        ::coop::voice::repeater_voice::OnFrame(msg.senderPeerSlot, p);
        break;
    }
    case net::ReliableKind::PlantState:
    case net::ReliableKind::PlantEdit: {
        // PlantState HOST->ALL, PlantEdit CLIENT->HOST.
        const bool edit = msg.kind == net::ReliableKind::PlantEdit;
        if (edit != (session.role() == net::Role::Host)) {
            UE_LOGW("event_feed: a plant message the wrong way from slot %d -- dropping", msg.senderPeerSlot);
            break;
        }
        if (msg.payloadLen < sizeof(net::PlantStatePayload)) {
            UE_LOGW("event_feed: plant payload too short (%zu < %zu)",
                    static_cast<size_t>(msg.payloadLen), sizeof(net::PlantStatePayload));
            break;
        }
        net::PlantStatePayload p{};
        std::memcpy(&p, msg.payload, sizeof(p));
        if (p.alive > 1 || p.hideDirt > 1 || !std::isfinite(p.x) || !std::isfinite(p.y) || !std::isfinite(p.z) || !std::isfinite(p.pitch) ||
            !std::isfinite(p.yaw) || !std::isfinite(p.roll) || !std::isfinite(p.grow) || !std::isfinite(p.fertilizer) ||
            !std::isfinite(p.water) || !std::isfinite(p.fruitGrow) || !std::isfinite(p.dryness)) {
            UE_LOGW("event_feed: plant message malformed -- dropping");
            break;
        }
        if (edit) ::coop::plant_edit_gate::OnEdit(static_cast<uint8_t>(msg.senderPeerSlot), p);
        else ::coop::plant_sync::OnState(p);
        break;
    }
    case net::ReliableKind::PhotoFlashAsk: {
        // CLIENT->HOST a photo its player took (coop/props/photo_flash_sync).
        if (session.role() != net::Role::Host || msg.payloadLen != sizeof(net::PhotoFlashAskPayload)) {
            UE_LOGW("event_feed: a photo flash row the wrong way or of %zu bytes from slot %d -- dropping",
                    static_cast<size_t>(msg.payloadLen), msg.senderPeerSlot);
            break;
        }
        net::PhotoFlashAskPayload p{};
        std::memcpy(&p, msg.payload, sizeof(p));
        ::coop::photo_flash_sync::OnAsk(msg.senderPeerSlot, p);
        break;
    }
    case net::ReliableKind::DollPose: {
        // HOST->ALL a bunny doll's place, CLIENT->HOST a drag (coop/props/doll_sync). Exact length.
        if (msg.payloadLen != sizeof(net::DollPosePayload)) {
            UE_LOGW("event_feed: a doll pose row of %zu bytes from slot %d -- dropping",
                    static_cast<size_t>(msg.payloadLen), msg.senderPeerSlot);
            break;
        }
        net::DollPosePayload p{};
        std::memcpy(&p, msg.payload, sizeof(p));
        ::coop::doll_sync::OnPose(p, msg.senderPeerSlot);
        break;
    }
    case net::ReliableKind::KerfurColorState:
    case net::ReliableKind::KerfurColorIntent: {
        // KerfurColorState HOST->ALL, KerfurColorIntent CLIENT->HOST (coop/creatures/kerfur_color_sync). Exact length,
        // every float finite and in the range the game's colours take.
        const bool intent = msg.kind == net::ReliableKind::KerfurColorIntent;
        const bool fromOk = intent ? (session.role() == net::Role::Host && msg.senderPeerSlot >= 1 &&
                                      msg.senderPeerSlot < net::kMaxPeers)
                                   : (session.role() == net::Role::Client && msg.senderPeerSlot == 0);
        const size_t want = intent ? sizeof(net::KerfurColorIntentPayload) : sizeof(net::KerfurColorPayload);
        if (!fromOk || msg.payloadLen != want) {
            UE_LOGW("event_feed: a kerfur colour message the wrong way, sender slot %d or of %zu bytes -- dropping",
                    msg.senderPeerSlot, static_cast<size_t>(msg.payloadLen));
            break;
        }
        auto inRange = [](float v, float hi) { return std::isfinite(v) && v >= 0.f && v <= hi; };
        if (intent) {
            net::KerfurColorIntentPayload p{};
            std::memcpy(&p, msg.payload, sizeof(p));
            if (!p.eid || !inRange(p.color[0], 64.f) || !inRange(p.color[1], 64.f) || !inRange(p.color[2], 64.f) ||
                !inRange(p.color[3], 64.f))
                break;
            ::coop::kerfur_color_sync::OnIntent(msg.senderPeerSlot, p);
        } else {
            net::KerfurColorPayload p{};
            std::memcpy(&p, msg.payload, sizeof(p));
            if (!p.eid || !inRange(p.hsv[0], 360.f) || !inRange(p.hsv[1], 1.f) || !inRange(p.hsv[2], 64.f)) break;
            ::coop::kerfur_color_sync::OnState(p);
        }
        break;
    }
    case net::ReliableKind::AlbumState:
    case net::ReliableKind::AlbumAsk:
    case net::ReliableKind::PhotoProgressState:
    case net::ReliableKind::PhotoProgressAsk: {
        // The States HOST->ALL, the Asks CLIENT->HOST; all chunked blobs (coop/photo).
        const bool ask = msg.kind == net::ReliableKind::AlbumAsk || msg.kind == net::ReliableKind::PhotoProgressAsk;
        const bool album = msg.kind == net::ReliableKind::AlbumState || msg.kind == net::ReliableKind::AlbumAsk;
        if (ask != (session.role() == net::Role::Host) || msg.payloadLen < sizeof(net::BlobChunkPayload)) {
            UE_LOGW("event_feed: a photo album message the wrong way or of %zu bytes from slot %d -- dropping",
                    static_cast<size_t>(msg.payloadLen), msg.senderPeerSlot);
            break;
        }
        net::BlobChunkPayload c{};
        std::memcpy(&c, msg.payload, sizeof(c));
        if (album) ask ? ::coop::album_sync::OnAsk(c, msg.senderPeerSlot) : ::coop::album_sync::OnState(c, msg.senderPeerSlot);
        else ask ? ::coop::photography_plus_sync::OnAsk(c, msg.senderPeerSlot) : ::coop::photography_plus_sync::OnState(c, msg.senderPeerSlot);
        break;
    }
    case net::ReliableKind::CraftRecipe: {
        // HOST->ALL a recipe the host's save learned (coop/props/craft_sync).
        if (session.role() == net::Role::Host || msg.senderPeerSlot != 0 ||
            msg.payloadLen != sizeof(net::CraftRecipePayload)) {
            UE_LOGW("event_feed: a learned recipe the wrong way or of %zu bytes from slot %d -- dropping",
                    static_cast<size_t>(msg.payloadLen), msg.senderPeerSlot);
            break;
        }
        net::CraftRecipePayload p{};
        std::memcpy(&p, msg.payload, sizeof(p));
        p.name[sizeof(p.name) - 1] = 0;
        ::coop::craft_sync::OnRecipe(p);
        break;
    }
    case net::ReliableKind::CraftAsk: {
        // CLIENT->HOST a craft its player picked at a workbench (coop/props/craft_sync).
        if (session.role() != net::Role::Host || msg.payloadLen != sizeof(net::CraftAskPayload)) {
            UE_LOGW("event_feed: a craft ask the wrong way or of %zu bytes from slot %d -- dropping",
                    static_cast<size_t>(msg.payloadLen), msg.senderPeerSlot);
            break;
        }
        net::CraftAskPayload p{};
        std::memcpy(&p, msg.payload, sizeof(p));
        p.result[sizeof(p.result) - 1] = 0;
        ::coop::craft_sync::OnAsk(msg.senderPeerSlot, p);
        break;
    }
    case net::ReliableKind::RdroneState: {
        // HOST->ALL (coop/props/rdrone_sync). Exact length.
        net::RdroneStatePayload p{};
        if (session.role() == net::Role::Host || msg.payloadLen != sizeof(p)) {
            UE_LOGW("event_feed: a remote drone state the wrong way or of %zu bytes from slot %d -- dropping",
                    static_cast<size_t>(msg.payloadLen), msg.senderPeerSlot);
            break;
        }
        std::memcpy(&p, msg.payload, sizeof(p));
        if (p.eid == 0 || p.active > 1 || !std::isfinite(p.energy)) {
            UE_LOGW("event_feed: a remote drone state malformed -- dropping");
            break;
        }
        ::coop::rdrone_sync::OnState(p);
        break;
    }
    case net::ReliableKind::RdroneAsk: {
        // CLIENT->HOST (coop/props/rdrone_sync). Exact length.
        net::RdroneAskPayload p{};
        if (session.role() != net::Role::Host || msg.payloadLen != sizeof(p)) {
            UE_LOGW("event_feed: a remote drone ask the wrong way or of %zu bytes from slot %d -- dropping",
                    static_cast<size_t>(msg.payloadLen), msg.senderPeerSlot);
            break;
        }
        std::memcpy(&p, msg.payload, sizeof(p));
        if (p.eid == 0 || p.op < 1 || p.op > 2) {
            UE_LOGW("event_feed: a remote drone ask malformed -- dropping");
            break;
        }
        ::coop::rdrone_sync::OnAsk(msg.senderPeerSlot, p);
        break;
    }
    case net::ReliableKind::CrematorFuel:
        PropDrive_CrematorFuel(session, msg);
        break;
    case net::ReliableKind::FlameState:
        PropDrive_FlameState(session, msg);
        break;
    case net::ReliableKind::CrankCue:
        PropDrive_CrankCue(session, msg);
        break;
    case net::ReliableKind::AgravState:
        PropDrive_AgravState(session, msg);
        break;
    case net::ReliableKind::CameraNameAsk:
    case net::ReliableKind::CameraNameState:
    case net::ReliableKind::TvCameraAsk:
    case net::ReliableKind::TvCameraState:
        PropDrive_CameraNameAsk(session, msg);
        break;
    case net::ReliableKind::CameraAimAsk:
    case net::ReliableKind::CameraAimState:
        PropDrive_CameraAimAsk(session, msg);
        break;
    case net::ReliableKind::CameraWatchAsk:
    case net::ReliableKind::CameraWatchState:
        PropDrive_CameraWatchAsk(session, msg);
        break;
    case net::ReliableKind::WireAsk:
        PropDrive_WireAsk(session, msg);
        break;
    case net::ReliableKind::WireBorn:
        PropDrive_WireBorn(session, msg);
        break;
    case net::ReliableKind::WireCut:
        PropDrive_WireCut(session, msg);
        break;
    case net::ReliableKind::WirePulse:
        PropDrive_WirePulse(session, msg);
        break;
    case net::ReliableKind::WirePower:
        PropDrive_WirePower(session, msg);
        break;
    case net::ReliableKind::WireSwitchState:
        PropDrive_WireSwitchState(session, msg);
        break;
    case net::ReliableKind::WeldAsk:
        PropDrive_WeldAsk(session, msg);
        break;
    case net::ReliableKind::WeldBorn:
        PropDrive_WeldBorn(session, msg);
        break;
    case net::ReliableKind::GstAsk:
        PropDrive_GstAsk(session, msg);
        break;
    case net::ReliableKind::GstTie:
        PropDrive_GstTie(session, msg);
        break;
    case net::ReliableKind::GlueAsk:
        PropDrive_GlueAsk(session, msg);
        break;
    case net::ReliableKind::GlueBorn:
        PropDrive_GlueBorn(session, msg);
        break;
    case net::ReliableKind::SoapUseAsk:
    case net::ReliableKind::SoapCount:
        PropDrive_SoapUseAsk(session, msg);
        break;
    case net::ReliableKind::FloodState:
    case net::ReliableKind::FloodIntent:
        PropDrive_FloodState(session, msg);
        break;
    case net::ReliableKind::ChargerState:
    case net::ReliableKind::ChargerIntent:
    case net::ReliableKind::ChargerGive:
        PropDrive_ChargerState(session, msg);
        break;
    case net::ReliableKind::PrintAsk:
    case net::ReliableKind::PrintReply:
    case net::ReliableKind::PrintedState:
    case net::ReliableKind::PrintedIntent:
        PropDrive_PrintAsk(session, msg);
        break;
    case net::ReliableKind::PrinterJob:
    case net::ReliableKind::PrinterJobEnd:
        PropDrive_PrinterJob(session, msg);
        break;
    case net::ReliableKind::SoundAt:
        PropDrive_SoundAt(session, msg);
        break;
    case net::ReliableKind::AtvHostState:
    case net::ReliableKind::AtvRequest:
        PropDrive_AtvHostState(session, msg);
        break;
    case net::ReliableKind::SpillState:
    case net::ReliableKind::SpillIntent:
        PropDrive_SpillState(session, msg);
        break;
    case net::ReliableKind::SpillPour:
    case net::ReliableKind::SpillPourIntent:
        PropDrive_SpillPour(session, msg);
        break;
    case net::ReliableKind::SpawnerRollIntent:
        PropDrive_SpawnerRollIntent(session, msg);
        break;
    }
    case net::ReliableKind::ScoopAsk: {
        // CLIENT->HOST. The pile, the place and the sender's reach are the lane's to judge (coop::scoop).
        if (session.role() != net::Role::Host || msg.senderPeerSlot < 1 || msg.senderPeerSlot >= net::kMaxPeers ||
            msg.payloadLen != sizeof(net::ScoopAskPayload)) {
            UE_LOGW("event_feed: a malformed or misdirected ScoopAsk from slot %d -- dropping", msg.senderPeerSlot);
            break;
        }
        net::ScoopAskPayload p{};
        std::memcpy(&p, msg.payload, sizeof(p));
        if (p.what > net::scoop_what::kGrave) {
            UE_LOGW("event_feed: a ScoopAsk of an unknown kind from slot %d -- dropping", msg.senderPeerSlot);
            break;
        }
        ::coop::scoop::OnAsk(static_cast<uint8_t>(msg.senderPeerSlot), p);
        break;
    case net::ReliableKind::GarbageBinState:
        PropDrive_GarbageBinState(session, msg);
        break;
    case net::ReliableKind::ContainerBreakRequest:
        PropDrive_ContainerBreakRequest(session, msg);
        break;
    case net::ReliableKind::PryAsk:
        PropDrive_PryAsk(session, msg);
        break;
    case net::ReliableKind::AnomalyAsk:
        PropDrive_AnomalyAsk(session, msg);
        break;
    case net::ReliableKind::DoorDentState:
        PropDrive_DoorDentState(session, msg);
        break;
    case net::ReliableKind::PryState: {
        // HOST->CLIENT: a pried prop's state. Never relayed; a host has no one to take it from. The receiver is
        // coop::prop_pry_sync::OnState, which counts a key that resolves to no prop here.
        if (session.role() != net::Role::Client) {
            UE_LOGW("event_feed: PryState received on the host -- dropping");
            break;
        }
        if (msg.payloadLen != sizeof(net::PryStatePayload)) {
            UE_LOGW("event_feed: PryState dropped (length %zu)", static_cast<size_t>(msg.payloadLen));
            break;
        }
        net::PryStatePayload p{};
        std::memcpy(&p, msg.payload, sizeof(p));
        if (p.key.len == 0 || p.key.len > sizeof(p.key.data) || (p.brokenMask & ~0x0Fu) != 0) {
            UE_LOGW("event_feed: PryState dropped (key length %u or a joint mask %02x past four joints)",
                    static_cast<unsigned>(p.key.len), static_cast<unsigned>(p.brokenMask));
            break;
        }
        coop::prop_pry_sync::OnState(p);
        break;
    }
    case net::ReliableKind::VelocityStick:
    case net::ReliableKind::VelocityStickAsk: {
        // VelocityStick HOST->CLIENT, VelocityStickAsk CLIENT->HOST: a thrown blade's stick (coop/props/velocity_stick).
        // Never relayed. The exact size, the direction, both keys, the stuck value and every number are checked here; the
        // host's judge of an ask is the lane's.
        const bool ask = msg.kind == net::ReliableKind::VelocityStickAsk;
        const bool fromOk = ask ? (session.role() == net::Role::Host && msg.senderPeerSlot >= 1 &&
                                   msg.senderPeerSlot < net::kMaxPeers)
                                : (session.role() == net::Role::Client && msg.senderPeerSlot == 0);
        if (!fromOk || msg.payloadLen != sizeof(net::VelocityStickPayload)) {
            UE_LOGW("event_feed: %s dropped (role, sender slot %d or length %zu)", ask ? "VelocityStickAsk" : "VelocityStick",
                    msg.senderPeerSlot, static_cast<size_t>(msg.payloadLen));
            break;
        }
        net::VelocityStickPayload p{};
        std::memcpy(&p, msg.payload, sizeof(p));
        const bool numbers = std::isfinite(p.x) && std::isfinite(p.y) && std::isfinite(p.z) && std::isfinite(p.pitch) &&
                             std::isfinite(p.yaw) && std::isfinite(p.roll);
        if (p.key.len == 0 || p.key.len > sizeof(p.key.data) || p.struckKey.len > sizeof(p.struckKey.data) ||
            p.stuck > net::kVelocityStuckQuiet || !numbers) {
            UE_LOGW("event_feed: %s from slot %d dropped (a key length, the stuck value %u or a pose that is not a number)",
                    ask ? "VelocityStickAsk" : "VelocityStick", msg.senderPeerSlot, static_cast<unsigned>(p.stuck));
            break;
        }
        if (ask) coop::velocity_stick::OnAsk(p, static_cast<uint8_t>(msg.senderPeerSlot));
        else coop::velocity_stick::OnState(p);
        break;
    }
    case net::ReliableKind::ArirGun: {
        // CLIENT->HOST its arir gun, HOST->ALL a player's (coop/props/arir_gun_sync). Never relayed: the host sends it on.
        if (msg.payloadLen != sizeof(net::ArirGunPayload)) {
            UE_LOGW("event_feed: ArirGun dropped (length %zu)", static_cast<size_t>(msg.payloadLen));
            break;
        }
        net::ArirGunPayload p{};
        std::memcpy(&p, msg.payload, sizeof(p));
        ::coop::arir_gun_sync::OnState(msg.senderPeerSlot, p);
        break;
    }
    case net::ReliableKind::BucketState:
        ::coop::bucket_sync::OnStateWire(msg.payload, msg.payloadLen, msg.senderPeerSlot);   // HOST->ALL: checked there
        break;
    case net::ReliableKind::BucketPourAsk: {
        // CLIENT->HOST (coop/props/bucket_pour). Exact length.
        net::BucketPourAskPayload p{};
        if (session.role() != net::Role::Host || msg.payloadLen != sizeof(p)) {
            UE_LOGW("event_feed: a bucket pour the wrong way or of %zu bytes from slot %d -- dropping",
                    static_cast<size_t>(msg.payloadLen), msg.senderPeerSlot);
            break;
        }
        std::memcpy(&p, msg.payload, sizeof(p));
        if (p.eid == 0 || p.count == 0 || p.count > net::kBucketPourMaxBlobs || p.pad[0] || p.pad[1] || p.pad[2]) {
            UE_LOGW("event_feed: a bucket pour malformed -- dropping");
            break;
        }
        ::coop::bucket_pour::OnAsk(msg.senderPeerSlot, p);
        break;
    }
    case net::ReliableKind::BucketFillAsk: {
        // CLIENT->HOST (coop/props/bucket_sync). Exact length.
        net::BucketFillAskPayload p{};
        if (session.role() != net::Role::Host || msg.payloadLen != sizeof(p)) {
            UE_LOGW("event_feed: a bucket fill the wrong way or of %zu bytes from slot %d -- dropping",
                    static_cast<size_t>(msg.payloadLen), msg.senderPeerSlot);
            break;
        }
        std::memcpy(&p, msg.payload, sizeof(p));
        if (p.eid == 0 || !std::isfinite(p.level) || p.level < 0.f || p.level > 1000.f) {
            UE_LOGW("event_feed: a bucket fill malformed -- dropping");
            break;
        }
        ::coop::bucket_sync::OnFillAsk(msg.senderPeerSlot, p.eid, p.level);
        break;
    }
    case net::ReliableKind::GroundHoseState:
    case net::ReliableKind::GroundHoseIntent: {
        // GroundHoseState HOST->ALL, GroundHoseIntent CLIENT->HOST; both chunked blobs.
        const bool intent = msg.kind == net::ReliableKind::GroundHoseIntent;
        if (intent != (session.role() == net::Role::Host)) {
            UE_LOGW("event_feed: a garden hose message the wrong way from slot %d -- dropping", msg.senderPeerSlot);
            break;
        }
        if (msg.payloadLen < sizeof(net::BlobChunkPayload)) break;
        net::BlobChunkPayload c{};
        std::memcpy(&c, msg.payload, sizeof(c));
        if (intent) ::coop::ground_hose_sync::OnIntentChunk(c, msg.senderPeerSlot);
        else ::coop::ground_hose_sync::OnStateChunk(c, msg.senderPeerSlot);
        break;
    }
    case net::ReliableKind::ItemContentState: {
        // HOST->HOLDER (coop/items/item_contents). Exact length.
        net::ItemContentStatePayload p{};
        if (session.role() == net::Role::Host || msg.payloadLen != sizeof(p)) {
            UE_LOGW("event_feed: an item content state the wrong way or of %zu bytes from slot %d -- dropping",
                    static_cast<size_t>(msg.payloadLen), msg.senderPeerSlot);
            break;
        }
        std::memcpy(&p, msg.payload, sizeof(p));
        const bool keyed = p.key.len > 0 && p.key.len <= sizeof(p.key.data);
        if (p.op > net::kItemContentOpRestore || p.pad[0] != 0 || p.pad[1] != 0 || p.pad[2] != 0 || !std::isfinite(p.value) ||
            p.value < 0.f || (p.op == net::kItemContentOpRestore) == keyed) {
            UE_LOGW("event_feed: an item content state malformed -- dropping");
            break;
        }
        ::coop::item_contents::OnState(p);
        break;
    }
    case net::ReliableKind::ChairSeatState:
    case net::ReliableKind::ChairSeatIntent: {
        // ChairSeatState HOST->ALL, ChairSeatIntent CLIENT->HOST (coop/player/chair_seat). Exact length.
        const bool intent = msg.kind == net::ReliableKind::ChairSeatIntent;
        if (intent != (session.role() == net::Role::Host) || msg.payloadLen != sizeof(net::ChairSeatPayload)) {
            UE_LOGW("event_feed: a chair seat message the wrong way or the wrong length from slot %d -- dropping",
                    msg.senderPeerSlot);
            break;
        }
        net::ChairSeatPayload p{};
        std::memcpy(&p, msg.payload, sizeof(p));
        if (p.op > net::kChairSeatGetUp) break;
        if (intent) ::coop::chair_seat::OnIntent(msg.senderPeerSlot, p);
        else ::coop::chair_seat::OnState(p);
        break;
    }
    case net::ReliableKind::CarChargerState:
    case net::ReliableKind::CarChargerIntent: {
        // CarChargerState HOST->ALL, CarChargerIntent CLIENT->HOST (coop/interactables/car_charger_sync). Exact length,
        // counts bounded, every charge finite and within 0..100.
        const bool intent = msg.kind == net::ReliableKind::CarChargerIntent;
        const size_t want = intent ? sizeof(net::CarChargerIntentPayload) : sizeof(net::CarChargerStatePayload);
        if (intent != (session.role() == net::Role::Host) || msg.payloadLen != want) {
            UE_LOGW("event_feed: a car charger message the wrong way or the wrong length from slot %d -- dropping",
                    msg.senderPeerSlot);
            break;
        }
        if (intent) {
            net::CarChargerIntentPayload p{};
            std::memcpy(&p, msg.payload, sizeof(p));
            ::coop::car_charger_sync::OnIntent(msg.senderPeerSlot, p);
            break;
        }
        net::CarChargerStatePayload p{};
        std::memcpy(&p, msg.payload, sizeof(p));
        if (p.chargers > net::kCarChargerRowsMax || p.batteries > net::kCarBatteryRowsMax ||
            (p.chargers == 0 && p.batteries == 0))
            break;
        bool ok = true;
        for (int i = 0; i < p.batteries; ++i)
            ok = ok && std::isfinite(p.battery[i].charge) && p.battery[i].charge >= 0.f && p.battery[i].charge <= 100.f;
        if (!ok) {
            UE_LOGW("event_feed: CarChargerState with a charge non-finite or out of range -- dropping");
            break;
        }
        ::coop::car_charger_sync::OnState(p);
        break;
    }
    default:
        return false;  // not a driven-prop kind -> event_feed tries the next family
    }
    return true;  // a driven-prop kind was matched (processed or validation-dropped)
}

}  // namespace coop::event_feed
