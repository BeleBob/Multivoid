// coop/dispatch/event_dispatch_prop_drive_extra.cpp -- the receivers of the second half of event_dispatch_prop_drive.cpp's
// switch: cremator fuel through door dents. event_dispatch_prop_drive.cpp keeps the family's case labels and calls these.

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
#include "coop/props/chip_scrap_sync.h"
#include "coop/props/soap_sync.h"  // a soap bar's uses are the host's
#include "coop/world/spawner_roll_intent.h"
#include "ue_wrap/core/log.h"
#include "ue_wrap/devices/atv.h"   // ClampCharge: a host state's battery

#include <cmath>
#include <cstring>

namespace coop::event_feed {

namespace {

// Every basement flood message the dispatcher drops (the wrong way, the wrong length or malformed), one counter; this
// half holds the flood and the rest of the family's upper switch.
void DropFlood(const net::Session::ReliableMessage& msg) {
    static uint64_t s_dropped = 0;
    const uint64_t n = ++s_dropped;
    if ((n & (n - 1)) == 0)
        UE_LOGW("event_feed: a flood message dropped (the wrong way, of %zu bytes or malformed), from slot %d: %llu so far",
                static_cast<size_t>(msg.payloadLen), msg.senderPeerSlot, static_cast<unsigned long long>(n));
}

// A printed model's bounds in whole centimetres, as a stand-in box is built from them: a half extent from 0 to 40 m and a
// centre within 40 m either side of the mesh's origin. A box past that would be a physics body of a size no print has.
bool PrintBoundsSane(const int16_t half[3], const int16_t centre[3]) {
    constexpr int kMaxCm = 4000;
    for (int i = 0; i < 3; ++i)
        if (half[i] < 0 || half[i] > kMaxCm || centre[i] < -kMaxCm || centre[i] > kMaxCm) return false;
    return true;
}

}  // namespace

void PropDrive_CrematorFuel(net::Session& session, const net::Session::ReliableMessage& msg) {
        // HOST->ALL (coop/interactables/cremator_fuel). Exact length.
        net::CrematorFuelPayload p{};
        if (session.role() == net::Role::Host || msg.payloadLen != sizeof(p)) {
            UE_LOGW("event_feed: a cremator fuel row the wrong way or of %zu bytes -- dropping",
                    static_cast<size_t>(msg.payloadLen));
            return;
        }
        std::memcpy(&p, msg.payload, sizeof(p));
        if (p.key.len > sizeof(p.key.data) || p.pouring > 1 || p.nozzleInCan > 1 || !std::isfinite(p.gas)) {
            UE_LOGW("event_feed: a cremator fuel row malformed -- dropping");
            return;
        }
        ::coop::cremator_fuel::OnCrematorFuel(p);
        return;
}

void PropDrive_FlameState(net::Session& session, const net::Session::ReliableMessage& msg) {
        // CLIENT->HOST its flame, HOST->ALL a player's (coop/props/flame_sync).
        if (msg.payloadLen != sizeof(net::FlameStatePayload)) return;
        net::FlameStatePayload p{};
        std::memcpy(&p, msg.payload, sizeof(p));
        ::coop::flame_sync::OnState(msg.senderPeerSlot, p);
        return;
}

void PropDrive_CrankCue(net::Session& session, const net::Session::ReliableMessage& msg) {
        // CLIENT->HOST its crank, HOST->ALL a player's (coop/props/flame_sync).
        if (msg.payloadLen != sizeof(net::CrankCuePayload)) return;
        net::CrankCuePayload p{};
        std::memcpy(&p, msg.payload, sizeof(p));
        ::coop::flame_sync::OnCrank(msg.senderPeerSlot, p);
        return;
}

void PropDrive_AgravState(net::Session& session, const net::Session::ReliableMessage& msg) {
        // HOST->ALL (coop/world/agrav_sync). Exact length, a count within the rows.
        net::AgravStatePayload p{};
        if (session.role() == net::Role::Host || msg.payloadLen != sizeof(p)) {
            UE_LOGW("event_feed: an AgravState the wrong way or the wrong length from slot %d -- dropping",
                    msg.senderPeerSlot);
            return;
        }
        std::memcpy(&p, msg.payload, sizeof(p));
        if (p.count == 0 || p.count > net::kAgravRowsMax || p.lifted > 1) return;
        ::coop::agrav_sync::OnState(p);
        return;
}

void PropDrive_CameraNameAsk(net::Session& session, const net::Session::ReliableMessage& msg) {
        // CLIENT->HOST a rename or a TV's camera; HOST->ALL the same (coop/interactables/camera_screen_sync).
        const bool name = msg.kind == net::ReliableKind::CameraNameAsk || msg.kind == net::ReliableKind::CameraNameState;
        const bool state = msg.kind == net::ReliableKind::CameraNameState || msg.kind == net::ReliableKind::TvCameraState;
        const size_t want = name ? sizeof(net::CameraNamePayload) : sizeof(net::TvCameraPayload);
        if ((session.role() == net::Role::Host) == state || msg.payloadLen != want) {
            UE_LOGW("event_feed: a camera name or TV row the wrong way or of %zu bytes from slot %d -- dropping",
                    static_cast<size_t>(msg.payloadLen), msg.senderPeerSlot);
            return;
        }
        if (name) {
            net::CameraNamePayload p{};
            std::memcpy(&p, msg.payload, sizeof(p));
            if (p.key.len > sizeof(p.key.data) || p.len > net::kCameraNameMax) return;
            if (state) ::coop::camera_screen_sync::OnNameState(p);
            else ::coop::camera_screen_sync::OnNameAsk(msg.senderPeerSlot, p);
        } else {
            net::TvCameraPayload p{};
            std::memcpy(&p, msg.payload, sizeof(p));
            if (p.camKey.len > sizeof(p.camKey.data)) return;
            if (state) ::coop::camera_screen_sync::OnTvState(p);
            else ::coop::camera_screen_sync::OnTvAsk(msg.senderPeerSlot, p);
        }
        return;
}

void PropDrive_CameraAimAsk(net::Session& session, const net::Session::ReliableMessage& msg) {
        // CLIENT->HOST a camera it turned; HOST->ALL a camera's aim (coop/interactables/camera_aim_sync).
        const bool state = msg.kind == net::ReliableKind::CameraAimState;
        if ((session.role() == net::Role::Host) == state || msg.payloadLen != sizeof(net::CameraAimPayload)) {
            UE_LOGW("event_feed: a camera aim row the wrong way or of %zu bytes from slot %d -- dropping",
                    static_cast<size_t>(msg.payloadLen), msg.senderPeerSlot);
            return;
        }
        net::CameraAimPayload p{};
        std::memcpy(&p, msg.payload, sizeof(p));
        if (p.key.len > sizeof(p.key.data)) return;
        if (state) ::coop::camera_aim_sync::OnState(p);
        else ::coop::camera_aim_sync::OnAsk(msg.senderPeerSlot, p);
        return;
}

void PropDrive_CameraWatchAsk(net::Session& session, const net::Session::ReliableMessage& msg) {
        // CLIENT->HOST what its player watches; HOST->ALL a camera's watched bit (coop/interactables/camera_watch_sync).
        const bool state = msg.kind == net::ReliableKind::CameraWatchState;
        const size_t want = state ? sizeof(net::CameraWatchStatePayload) : sizeof(net::CameraWatchAskPayload);
        if ((session.role() == net::Role::Host) == state || msg.payloadLen != want) {
            UE_LOGW("event_feed: a camera watch row the wrong way or of %zu bytes from slot %d -- dropping",
                    static_cast<size_t>(msg.payloadLen), msg.senderPeerSlot);
            return;
        }
        if (state) {
            net::CameraWatchStatePayload p{};
            std::memcpy(&p, msg.payload, sizeof(p));
            if (p.key.len > sizeof(p.key.data) || p.watched > 1) return;
            ::coop::camera_watch_sync::OnState(p);
        } else {
            net::CameraWatchAskPayload p{};
            std::memcpy(&p, msg.payload, sizeof(p));
            if (p.key.len > sizeof(p.key.data)) return;
            ::coop::camera_watch_sync::OnAsk(msg.senderPeerSlot, p);
        }
        return;
}

void PropDrive_WireAsk(net::Session& session, const net::Session::ReliableMessage& msg) {
        // CLIENT->HOST a wire its player drew (coop/props/wire_sync).
        if (session.role() != net::Role::Host || msg.payloadLen != sizeof(net::WireAskPayload)) return;
        net::WireAskPayload p{};
        std::memcpy(&p, msg.payload, sizeof(p));
        ::coop::wire_sync::OnAsk(msg.senderPeerSlot, p);
        return;
}

void PropDrive_WireBorn(net::Session& session, const net::Session::ReliableMessage& msg) {
        // HOST->ALL a wire the host's world has (coop/props/wire_sync).
        if (session.role() != net::Role::Client || msg.payloadLen != sizeof(net::WireBornPayload)) return;
        net::WireBornPayload p{};
        std::memcpy(&p, msg.payload, sizeof(p));
        ::coop::wire_sync::OnBorn(msg.senderPeerSlot, p);
        return;
}

void PropDrive_WireCut(net::Session& session, const net::Session::ReliableMessage& msg) {
        // CLIENT->HOST a cut, HOST->ALL a wire lost (coop/props/wire_sync).
        if (msg.payloadLen != sizeof(net::WireCutPayload)) return;
        net::WireCutPayload p{};
        std::memcpy(&p, msg.payload, sizeof(p));
        ::coop::wire_sync::OnCut(msg.senderPeerSlot, p);
        return;
}

void PropDrive_WirePulse(net::Session& session, const net::Session::ReliableMessage& msg) {
        // CLIENT->HOST a spark, a held spark, a button press or a switch flip (coop/props/wire_sync).
        if (session.role() != net::Role::Host || msg.payloadLen != sizeof(net::WirePulsePayload)) return;
        net::WirePulsePayload p{};
        std::memcpy(&p, msg.payload, sizeof(p));
        ::coop::wire_sync::OnPulse(msg.senderPeerSlot, p);
        return;
}

void PropDrive_WirePower(net::Session& session, const net::Session::ReliableMessage& msg) {
        // HOST->ALL wire parts on or off (coop/props/wire_sync).
        if (session.role() != net::Role::Client || msg.payloadLen != sizeof(net::WirePowerPayload)) return;
        net::WirePowerPayload p{};
        std::memcpy(&p, msg.payload, sizeof(p));
        ::coop::wire_sync::OnPower(msg.senderPeerSlot, p);
        return;
}

void PropDrive_WireSwitchState(net::Session& session, const net::Session::ReliableMessage& msg) {
        // HOST->ALL a wire switch's `active` (coop/props/wire_sync).
        if (session.role() != net::Role::Client || msg.payloadLen != sizeof(net::WireSwitchStatePayload)) return;
        net::WireSwitchStatePayload p{};
        std::memcpy(&p, msg.payload, sizeof(p));
        ::coop::wire_sync::OnSwitchState(msg.senderPeerSlot, p);
        return;
}

void PropDrive_WeldAsk(net::Session& session, const net::Session::ReliableMessage& msg) {
        // CLIENT->HOST a weld its player made (coop/props/joint_sync).
        if (session.role() != net::Role::Host || msg.payloadLen != sizeof(net::WeldAskPayload)) return;
        net::WeldAskPayload p{};
        std::memcpy(&p, msg.payload, sizeof(p));
        ::coop::joint_sync::OnWeldAsk(msg.senderPeerSlot, p);
        return;
}

void PropDrive_WeldBorn(net::Session& session, const net::Session::ReliableMessage& msg) {
        // HOST->ALL a weld the host's world made (coop/props/joint_sync).
        if (session.role() != net::Role::Client || msg.payloadLen != sizeof(net::WeldBornPayload)) return;
        net::WeldBornPayload p{};
        std::memcpy(&p, msg.payload, sizeof(p));
        ::coop::joint_sync::OnWeldBorn(msg.senderPeerSlot, p);
        return;
}

void PropDrive_GstAsk(net::Session& session, const net::Session::ReliableMessage& msg) {
        // CLIENT->HOST a strut its player set (coop/props/joint_sync).
        if (session.role() != net::Role::Host || msg.payloadLen != sizeof(net::GstAskPayload)) return;
        net::GstAskPayload p{};
        std::memcpy(&p, msg.payload, sizeof(p));
        ::coop::joint_sync::OnGstAsk(msg.senderPeerSlot, p);
        return;
}

void PropDrive_GstTie(net::Session& session, const net::Session::ReliableMessage& msg) {
        // HOST->ALL a strut's ends (coop/props/joint_sync).
        if (session.role() != net::Role::Client || msg.payloadLen != sizeof(net::GstTiePayload)) return;
        net::GstTiePayload p{};
        std::memcpy(&p, msg.payload, sizeof(p));
        ::coop::joint_sync::OnGstTie(msg.senderPeerSlot, p);
        return;
}

void PropDrive_GlueAsk(net::Session& session, const net::Session::ReliableMessage& msg) {
        // CLIENT->HOST a glue point its player's bottle left on a prop (coop/props/joint_sync).
        if (session.role() != net::Role::Host || msg.payloadLen != sizeof(net::GlueBornPayload)) return;
        net::GlueBornPayload p{};
        std::memcpy(&p, msg.payload, sizeof(p));
        ::coop::joint_sync::OnGlueAsk(msg.senderPeerSlot, p);
        return;
}

void PropDrive_GlueBorn(net::Session& session, const net::Session::ReliableMessage& msg) {
        // HOST->ALL a glue point on a prop (coop/props/joint_sync).
        if (session.role() != net::Role::Client || msg.payloadLen != sizeof(net::GlueBornPayload)) return;
        net::GlueBornPayload p{};
        std::memcpy(&p, msg.payload, sizeof(p));
        ::coop::joint_sync::OnGlueBorn(msg.senderPeerSlot, p);
        return;
}

void PropDrive_SoapUseAsk(net::Session& session, const net::Session::ReliableMessage& msg) {
        // CLIENT->HOST a use of a soap bar; HOST->ALL its count (coop/props/soap_sync).
        const bool ask = msg.kind == net::ReliableKind::SoapUseAsk;
        if ((session.role() == net::Role::Host) != ask || msg.payloadLen != sizeof(net::SoapCountPayload)) {
            UE_LOGW("event_feed: a soap bar row the wrong way or of %zu bytes from slot %d -- dropping",
                    static_cast<size_t>(msg.payloadLen), msg.senderPeerSlot);
            return;
        }
        net::SoapCountPayload p{};
        std::memcpy(&p, msg.payload, sizeof(p));
        if (ask) ::coop::soap_sync::OnAsk(msg.senderPeerSlot, p);
        else ::coop::soap_sync::OnCount(p);
        return;
}

void PropDrive_FloodState(net::Session& session, const net::Session::ReliableMessage& msg) {
        // FloodState HOST->ALL, FloodIntent CLIENT->HOST.
        const bool intent = msg.kind == net::ReliableKind::FloodIntent;
        if (intent != (session.role() == net::Role::Host) || msg.payloadLen != sizeof(net::FloodPayload)) {
            DropFlood(msg);
            return;
        }
        net::FloodPayload p{};
        std::memcpy(&p, msg.payload, sizeof(p));
        if (p.damaged > 1 || p.op > net::kFloodOpFix || !std::isfinite(p.level)) {
            DropFlood(msg);
            return;
        }
        if (intent) ::coop::flood_sync::OnIntent(msg.senderPeerSlot, p);
        else ::coop::flood_sync::OnState(p);
        return;
}

void PropDrive_ChargerState(net::Session& session, const net::Session::ReliableMessage& msg) {
        // ChargerState HOST->ALL, ChargerIntent CLIENT->HOST, ChargerGive HOST->ONE (coop/interactables/
        // battery_charger_sync). Exact length, counts, ops and slots bounded, every charge finite and within -1..100.
        const net::ReliableKind k = msg.kind;
        const bool intent = k == net::ReliableKind::ChargerIntent;
        const size_t want = intent ? sizeof(net::ChargerIntentPayload)
                          : k == net::ReliableKind::ChargerGive ? sizeof(net::ChargerGivePayload)
                                                                 : sizeof(net::ChargerStatePayload);
        if (intent != (session.role() == net::Role::Host) || msg.payloadLen != want) {
            UE_LOGW("event_feed: a battery charger message the wrong way or the wrong length from slot %d -- dropping",
                    msg.senderPeerSlot);
            return;
        }
        auto chargeOk = [](float v) { return std::isfinite(v) && v >= -1.f && v <= 100.f; };
        if (intent) {
            net::ChargerIntentPayload p{};
            std::memcpy(&p, msg.payload, sizeof(p));
            if (p.op > net::kChargerTake || p.slot >= net::kChargerSlots || !chargeOk(p.charge)) return;
            ::coop::battery_charger_sync::OnIntent(msg.senderPeerSlot, p);
        } else if (k == net::ReliableKind::ChargerGive) {
            net::ChargerGivePayload p{};
            std::memcpy(&p, msg.payload, sizeof(p));
            if (p.slot >= net::kChargerSlots || !chargeOk(p.charge)) return;
            ::coop::battery_charger_sync::OnGive(p);
        } else {
            net::ChargerStatePayload p{};
            std::memcpy(&p, msg.payload, sizeof(p));
            if (p.count == 0 || p.count > net::kChargerRowsMax) return;
            bool ok = true;
            for (int i = 0; i < p.count; ++i)
                for (const float v : p.rows[i].slot) ok = ok && chargeOk(v);
            if (!ok) {
                UE_LOGW("event_feed: ChargerState with a charge non-finite or out of range -- dropping");
                return;
            }
            ::coop::battery_charger_sync::OnState(p);
        }
        return;
}

void PropDrive_PrintAsk(net::Session& session, const net::Session::ReliableMessage& msg) {
        // The 3D printer's lane (coop/props/printer_sync): each kind its exact length, the right way, and its text
        // lengths inside their fields.
        const auto k = msg.kind;
        const bool toHost = k == net::ReliableKind::PrintAsk || k == net::ReliableKind::PrintedIntent;
        const size_t want = k == net::ReliableKind::PrintAsk        ? sizeof(net::PrintAskPayload)
                            : k == net::ReliableKind::PrintReply    ? sizeof(net::PrintReplyPayload)
                            : k == net::ReliableKind::PrintedState ? sizeof(net::PrintedStatePayload)
                                                                   : sizeof(net::PrintedIntentPayload);
        if (toHost != (session.role() == net::Role::Host) || msg.payloadLen != want) {
            UE_LOGW("event_feed: a printer message the wrong way or the wrong length from slot %d -- dropping",
                    msg.senderPeerSlot);
            return;
        }
        if (k == net::ReliableKind::PrintAsk) {
            net::PrintAskPayload p{};
            std::memcpy(&p, msg.payload, sizeof(p));
            if (!p.printerEid || !p.nameLen || p.nameLen > net::kPrintNameMax) return;
            bool tailZero = true;  // the name's bytes past its length are zero, as a sender's own struct leaves them
            for (int i = p.nameLen; i < net::kPrintNameMax; ++i) tailZero = tailZero && p.name[i] == 0;
            if (!tailZero) return;
            ::coop::printer_sync::OnAsk(msg.senderPeerSlot, p);
        } else if (k == net::ReliableKind::PrintReply) {
            net::PrintReplyPayload p{};
            std::memcpy(&p, msg.payload, sizeof(p));
            if (!p.printerEid || p.reason > net::kPrintReplyNoPrinter || p.pad[0] || p.pad[1] || p.pad[2]) return;
            ::coop::printer_sync::OnReply(p);
        } else if (k == net::ReliableKind::PrintedState) {
            net::PrintedStatePayload p{};
            std::memcpy(&p, msg.payload, sizeof(p));
            if (!p.eid || p.op > net::kPrintedGone || p.keyLen > net::kPrintKeyMax || p.nameLen > net::kPrintNameMax ||
                p.pad2)
                return;
            if (p.op == net::kPrintedBorn &&
                (!p.nameLen || !PrintBoundsSane(p.half, p.centre) || !std::isfinite(p.loc[0]) || !std::isfinite(p.loc[1]) || !std::isfinite(p.loc[2]) ||
                 !std::isfinite(p.rot[0]) || !std::isfinite(p.rot[1]) || !std::isfinite(p.rot[2])))
                return;
            ::coop::printer_sync::OnState(p);
        } else {
            net::PrintedIntentPayload p{};
            std::memcpy(&p, msg.payload, sizeof(p));
            if (!p.eid || p.op > net::kPrintedBite || p.value > 1 || p.pad) return;
            ::coop::printer_sync::OnIntent(msg.senderPeerSlot, p);
        }
        return;
}

void PropDrive_PrinterJob(net::Session& session, const net::Session::ReliableMessage& msg) {
        // HOST->ALL (coop/props/printer_sync): the exact length, the right way, every float finite and a model name
        // that fits its field.
        const bool begin = msg.kind == net::ReliableKind::PrinterJob;
        const size_t want = begin ? sizeof(net::PrinterJobPayload) : sizeof(net::PrinterJobEndPayload);
        if (session.role() == net::Role::Host || msg.payloadLen != want) {
            UE_LOGW("event_feed: a printer job message the wrong way or the wrong length from slot %d -- dropping",
                    msg.senderPeerSlot);
            return;
        }
        if (begin) {
            net::PrinterJobPayload p{};
            std::memcpy(&p, msg.payload, sizeof(p));
            const float v[] = {p.meshLoc[0], p.meshLoc[1], p.meshLoc[2], p.offset[0], p.offset[1], p.offset[2],
                               p.s,          p.hz,         p.headX,      p.headY,     p.moverY};
            bool sane = p.printerEid && p.job && p.nameLen && p.nameLen <= net::kPrintNameMax &&
                        p.flags <= net::kPrinterJobResumed;
            for (const uint8_t b : p.pad2) sane = sane && b == 0;
            sane = sane && PrintBoundsSane(p.half, p.centre);
            for (const float f : v) sane = sane && std::isfinite(f) && std::fabs(f) <= 1.0e6f;
            if (!sane) return;
            ::coop::printer_sync::OnJob(p);
        } else {
            net::PrinterJobEndPayload p{};
            std::memcpy(&p, msg.payload, sizeof(p));
            if (!p.printerEid || !p.job || p.reason > net::kPrinterJobGone || p.pad) return;
            ::coop::printer_sync::OnJobEnd(p);
        }
        return;
}

void PropDrive_SoundAt(net::Session& session, const net::Session::ReliableMessage& msg) {
        // Exact length, and the layout's zero pad. The direction is OnSoundAt's: the host hears clients, a client the host.
        if (msg.payloadLen != sizeof(net::SoundAtPayload)) {
            UE_LOGW("event_feed: a SoundAt of %zu bytes from slot %d -- dropping", static_cast<size_t>(msg.payloadLen),
                    msg.senderPeerSlot);
            return;
        }
        net::SoundAtPayload p{};
        std::memcpy(&p, msg.payload, sizeof(p));
        if (p.pad != 0) {
            UE_LOGW("event_feed: a SoundAt with a nonzero pad from slot %d -- dropping", msg.senderPeerSlot);
            return;
        }
        ::coop::sound_relay::OnSoundAt(msg.senderPeerSlot, p);
        return;
}

void PropDrive_AtvHostState(net::Session& session, const net::Session::ReliableMessage& msg) {
        // AtvHostState HOST->ALL, AtvRequest CLIENT->HOST.
        const bool request = msg.kind == net::ReliableKind::AtvRequest;
        if (request != (session.role() == net::Role::Host)) {
            UE_LOGW("event_feed: an ATV host message the wrong way from slot %d -- dropping", msg.senderPeerSlot);
            return;
        }
        if (msg.payloadLen < sizeof(net::AtvHostPayload)) {
            UE_LOGW("event_feed: ATV host payload too short (%zu < %zu)",
                    static_cast<size_t>(msg.payloadLen), sizeof(net::AtvHostPayload));
            return;
        }
        net::AtvHostPayload p{};
        std::memcpy(&p, msg.payload, sizeof(p));
        // A request's body is the judge's to refuse: a malformed one that still names its ATV is answered.
        if (request) {
            ::coop::atv_host_judge::OnRequest(msg.senderPeerSlot, p);
            return;
        }
        if (!std::isfinite(p.fuel) || !std::isfinite(p.health) || p.moduleCount > sizeof(p.modules)) {
            UE_LOGW("event_feed: ATV host state malformed -- dropping");
            return;
        }
        // The battery is -1 (none fitted) or a finite charge of 0 or more, brought into the field's range (the game's solar
        // charge leaves it a fraction past 100); any other value is not read, the state's other fields are.
        if (p.flags & net::kAtvHostBattery) {
            if (std::isfinite(p.battery) && (p.battery == -1.f || p.battery >= 0.f)) {
                if (p.battery >= 0.f) p.battery = ue_wrap::atv::ClampCharge(p.battery);
            } else {
                UE_LOGW("event_feed: ATV host state carries a battery that is neither -1 nor a charge -- its battery is not read");
                p.flags = static_cast<uint8_t>(p.flags & ~net::kAtvHostBattery);
            }
        }
        ::coop::atv_host_sync::OnState(p);
        return;
}

void PropDrive_SpillState(net::Session& session, const net::Session::ReliableMessage& msg) {
        // SpillState HOST->ALL, SpillIntent CLIENT->HOST.
        const bool intent = msg.kind == net::ReliableKind::SpillIntent;
        if (intent != (session.role() == net::Role::Host)) {
            UE_LOGW("event_feed: a spill message the wrong way from slot %d -- dropping", msg.senderPeerSlot);
            return;
        }
        if (msg.payloadLen < sizeof(net::SpillPayload)) {
            UE_LOGW("event_feed: spill payload too short (%zu < %zu)", static_cast<size_t>(msg.payloadLen),
                    sizeof(net::SpillPayload));
            return;
        }
        net::SpillPayload p{};
        std::memcpy(&p, msg.payload, sizeof(p));
        if (intent) ::coop::spill_sync::OnIntent(msg.senderPeerSlot, p);
        else ::coop::spill_sync::OnState(p);
        return;
}

void PropDrive_SpillPour(net::Session& session, const net::Session::ReliableMessage& msg) {
        // SpillPour HOST->ALL, SpillPourIntent CLIENT->HOST.
        const bool intent = msg.kind == net::ReliableKind::SpillPourIntent;
        if (intent != (session.role() == net::Role::Host) || msg.payloadLen < sizeof(net::SpillPourPayload)) {
            UE_LOGW("event_feed: a malformed or misdirected pour from slot %d -- dropping", msg.senderPeerSlot);
            return;
        }
        net::SpillPourPayload p{};
        std::memcpy(&p, msg.payload, sizeof(p));
        if (intent) ::coop::spill_sync::OnPourIntent(msg.senderPeerSlot, p);
        else ::coop::spill_sync::OnPour(p);
        return;
}

void PropDrive_SpawnerRollIntent(net::Session& session, const net::Session::ReliableMessage& msg) {
        // CLIENT->HOST. The payload's length and fields, the place and the slot's range are the lane's to judge, and
        // count.
        if (session.role() != net::Role::Host) {
            UE_LOGW("event_feed: a misdirected SpawnerRollIntent from slot %d -- dropping", msg.senderPeerSlot);
            return;
        }
        ::coop::spawner_roll_intent::OnIntent(session, msg.senderPeerSlot, msg.payload, msg.payloadLen);
        return;
}

void PropDrive_ChipScrapAsk(net::Session& session, const net::Session::ReliableMessage& msg) {
        // CLIENT->HOST. The pile, the place and the sender's reach are the lane's to judge (coop::chip_scrap_sync).
        if (session.role() != net::Role::Host || msg.senderPeerSlot < 1 || msg.senderPeerSlot >= net::kMaxPeers ||
            msg.payloadLen != sizeof(net::ChipScrapAskPayload)) {
            UE_LOGW("event_feed: a malformed or misdirected ChipScrapAsk from slot %d -- dropping", msg.senderPeerSlot);
            return;
        }
        net::ChipScrapAskPayload p{};
        std::memcpy(&p, msg.payload, sizeof(p));
        ::coop::chip_scrap_sync::OnAsk(static_cast<uint8_t>(msg.senderPeerSlot), p);
        return;
}

void PropDrive_GarbageBinState(net::Session& session, const net::Session::ReliableMessage& msg) {
        // HOST->ALL, a chunked blob. The payload's size, the side of the link, the body's every length and its version
        // are the module's to judge, counted there.
        ::coop::garbage_bin_sync::OnChunk(session, msg.payload, msg.payloadLen, msg.senderPeerSlot);
        return;
}

void PropDrive_ContainerBreakRequest(net::Session& session, const net::Session::ReliableMessage& msg) {
        // CLIENT->HOST op 1, HOST->the requester op 2 or 3. The payload's exact size, the direction, the op and every
        // field are the module's to judge, counted there.
        ::coop::props::container_break::OnMessage(session, msg.senderPeerSlot, msg.payload, msg.payloadLen);
        return;
}

void PropDrive_PryAsk(net::Session& session, const net::Session::ReliableMessage& msg) {
        // CLIENT->HOST: a client's crowbar pry of a plank, a radiator or a security TV, asked instead of run. Never
        // relayed. The host's judge (reach, the crowbar last held, class, still stuck) is coop::prop_pry_host.
        if (session.role() != net::Role::Host || msg.senderPeerSlot < 1 || msg.senderPeerSlot >= net::kMaxPeers) {
            UE_LOGW("event_feed: PryAsk dropped (role or sender slot %d)", msg.senderPeerSlot);
            return;
        }
        if (msg.payloadLen != sizeof(net::PryAskPayload)) {
            UE_LOGW("event_feed: PryAsk from slot %d dropped (length %zu)", msg.senderPeerSlot,
                    static_cast<size_t>(msg.payloadLen));
            return;
        }
        net::PryAskPayload p{};
        std::memcpy(&p, msg.payload, sizeof(p));
        if (p.key.len == 0 || p.key.len > sizeof(p.key.data) || !std::isfinite(p.kickX) || !std::isfinite(p.kickY) ||
            !std::isfinite(p.kickZ)) {
            UE_LOGW("event_feed: PryAsk from slot %d dropped (key length %u or a kick that is not a number)",
                    msg.senderPeerSlot, static_cast<unsigned>(p.key.len));
            return;
        }
        coop::prop_pry_host::OnAsk(session, p, static_cast<uint8_t>(msg.senderPeerSlot));
        return;
}

void PropDrive_AnomalyAsk(net::Session& session, const net::Session::ReliableMessage& msg) {
        // CLIENT->HOST. The op, the place and the sender's reach are the lane's to judge (coop::anomaly_ask).
        if (session.role() != net::Role::Host || msg.senderPeerSlot < 1 || msg.senderPeerSlot >= net::kMaxPeers ||
            msg.payloadLen != sizeof(net::AnomalyAskPayload)) {
            UE_LOGW("event_feed: a malformed or misdirected AnomalyAsk from slot %d -- dropping", msg.senderPeerSlot);
            return;
        }
        net::AnomalyAskPayload p{};
        std::memcpy(&p, msg.payload, sizeof(p));
        ::coop::anomaly_ask::OnAsk(session, static_cast<uint8_t>(msg.senderPeerSlot), p);
        return;
}

void PropDrive_DoorDentState(net::Session& session, const net::Session::ReliableMessage& msg) {
        // HOST->ALL a hit door's leaves (coop/interactables/door_dent_sync).
        if (session.role() == net::Role::Host || msg.payloadLen != sizeof(net::DoorDentStatePayload)) {
            UE_LOGW("event_feed: a door dent row the wrong way or of %zu bytes from slot %d -- dropping",
                    static_cast<size_t>(msg.payloadLen), msg.senderPeerSlot);
            return;
        }
        net::DoorDentStatePayload p{};
        std::memcpy(&p, msg.payload, sizeof(p));
        if (p.key.len > sizeof(p.key.data)) return;
        ::coop::door_dent_sync::OnState(p);
        return;
}

}  // namespace coop::event_feed
