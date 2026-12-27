// coop/dev/car_charger_drill.cpp -- see coop/dev/car_charger_drill.h.

#include "coop/dev/car_charger_drill.h"

#include "coop/config/config.h"
#include "coop/config/config_registry.h"
#include "coop/dev/drill_chat.h"
#include "coop/element/registry.h"
#include "coop/net/session.h"
#include "coop/player/players_registry.h"
#include "coop/player/remote_player.h"
#include "coop/session/host_world_settle.h"
#include "coop/session/net_pump.h"
#include "coop/session/rig_verdict.h"

#include "ue_wrap/actors/item_spawn.h"
#include "ue_wrap/core/log.h"
#include "ue_wrap/core/object_index.h"
#include "ue_wrap/core/reflection.h"
#include "ue_wrap/core/reflection_props.h"
#include "ue_wrap/core/types.h"
#include "ue_wrap/devices/atv.h"

#include <windows.h>

#include <cmath>
#include <cstdint>
#include <cstdio>
#include <string>

namespace coop::dev::car_charger_drill {
namespace {

namespace R  = ue_wrap::reflection;
namespace DC = coop::dev::drill_chat;
namespace RV = coop::rig_verdict;
namespace EL = coop::element;

constexpr const char* kVerdict = "car_charger";
constexpr const char* kHead    = "[CARCHG] ";
constexpr const wchar_t* kChargerClass = L"prop_carBatteryCharger_C";
constexpr const wchar_t* kBatteryClass = L"prop_atvcarbattery_C";
constexpr float kStartCharge = 100.f;
constexpr float kHostCharge  = 20.f;
constexpr float kChargeTol   = 0.75f;
constexpr uint64_t kEidMs    = 10000;
constexpr uint64_t kChargeMs = 8000;
constexpr uint64_t kPinMs    = 8000;
constexpr uint64_t kReportMs = 45000;
constexpr uint64_t kBoundMs  = 120000;

enum class Step : uint8_t { Arm, WaitEid, WaitReport, WaitSetup, Move, WaitPin, Done };
Step g_step = Step::Arm;
uint64_t g_stepMs = 0;
uint64_t g_fromMs = 0;
void* g_hostProps[2] = {};
uint32_t g_chargerEid = 0, g_batteryEid = 0;
float g_reportCharge = -1.f;
bool g_reportPin = false;
uint32_t g_reportRed = 0;
bool g_reportR2R = false;

struct Bool { int32_t off = -1; uint8_t mask = 0; };
struct Layout {
    bool chargerReady = false, batteryReady = false;
    int32_t red = -1, blue = -1, charge = -1;
    Bool r2r, b2r, done, plugged, pinRed, pinBlue;
};
Layout g_l;

bool On() {
    static const bool on = coop::config::ResolveEnum(::coop::config_registry::rows::car_charger_drill) == "run";
    return on;
}
void Next(Step s) { g_step = s; g_stepMs = ::GetTickCount64(); g_fromMs = 0; }
uint64_t InStep() { return ::GetTickCount64() - g_stepMs; }
std::string W(const char* s) { return std::string(kHead) + s; }

Bool BoolOf(void* cls, const wchar_t* name) {
    Bool b;
    if (!R::FindBoolProperty(cls, name, b.off, b.mask)) b.off = -1;
    return b;
}
bool GetB(void* o, const Bool& b) {
    return o && b.off >= 0 && ((static_cast<const uint8_t*>(o)[b.off] & b.mask) != 0);
}
void SetB(void* o, const Bool& b, bool v) {
    if (!o || b.off < 0) return;
    uint8_t& x = static_cast<uint8_t*>(o)[b.off];
    x = v ? static_cast<uint8_t>(x | b.mask) : static_cast<uint8_t>(x & ~b.mask);
}
void*& Ref(void* o, int32_t off) { return *reinterpret_cast<void**>(static_cast<uint8_t*>(o) + off); }
float& Charge(void* b) { return *reinterpret_cast<float*>(static_cast<uint8_t*>(b) + g_l.charge); }

void ResolveLayout() {
    if (!g_l.chargerReady) {
        void* const cls = ue_wrap::object_index::ClassByName(kChargerClass);
        if (cls) {
            g_l.red = R::FindPropertyOffset(cls, L"carBatteryRed");
            g_l.blue = R::FindPropertyOffset(cls, L"carBatteryBlue");
            g_l.r2r = BoolOf(cls, L"pluggedRedToRed");
            g_l.b2r = BoolOf(cls, L"pluggedBlueToRed");
            g_l.done = BoolOf(cls, L"doneCharging");
            g_l.plugged = BoolOf(cls, L"plugged");
            g_l.chargerReady = g_l.red >= 0 && g_l.blue >= 0 && g_l.r2r.off >= 0 && g_l.b2r.off >= 0 &&
                               g_l.done.off >= 0 && g_l.plugged.off >= 0;
        }
    }
    if (!g_l.batteryReady) {
        void* const cls = ue_wrap::object_index::ClassByName(kBatteryClass);
        if (cls) {
            g_l.charge = R::FindPropertyOffset(cls, L"battery");
            g_l.pinRed = BoolOf(cls, L"plugged_red");
            g_l.pinBlue = BoolOf(cls, L"plugged_blue");
            g_l.batteryReady = g_l.charge >= 0 && g_l.pinRed.off >= 0 && g_l.pinBlue.off >= 0;
        }
    }
}

void* ActorByEid(uint32_t eid) {
    return eid ? EL::LivePropActor(static_cast<EL::ElementId>(eid)) : nullptr;
}
uint32_t EidOf(void* actor) {
    if (!actor || !R::IsLive(actor)) return 0;
    const EL::ElementId e = EL::Registry::Get().EidForActor(actor);
    return e == EL::kInvalidId ? 0u : static_cast<uint32_t>(e);
}

void HostEnds(RV::Outcome o, const std::string& why) {
    UE_LOGI("%shost: %s", kHead, why.c_str());
    RV::Say(kVerdict, o, "%s", why.c_str());
    Next(Step::Done);
}

void HostTick(coop::net::Session* s) {
    if (InStep() > kBoundMs) return HostEnds(RV::Outcome::Invalid, "the drill's wait ran out");
    switch (g_step) {
    case Step::Arm: {
        if (!coop::host_world_settle::Settled() || !s->IsSlotWorldReady(1) || !DC::SeenHas(W("c1 ready"))) return;
        coop::RemotePlayer* const rp = coop::players::Registry::Get().Puppet(static_cast<uint8_t>(1));
        ue_wrap::FVector p{};
        if (!rp || !rp->valid() || !rp->HasPose() || !rp->TryGetLocation(p)) return;
        void* const charger = ue_wrap::item_spawn::Spawn(kChargerClass, ue_wrap::FVector{p.X + 150.f, p.Y, p.Z + 20.f});
        if (!charger) return HostEnds(RV::Outcome::Invalid, "prop_carBatteryCharger_C could not be spawned");
        void* const battery = ue_wrap::atv::SpawnBattery(ue_wrap::FVector{p.X + 150.f, p.Y + 80.f, p.Z + 20.f},
                                                        ue_wrap::FRotator{}, ue_wrap::FVector{1.f, 1.f, 1.f}, 1, kStartCharge);
        if (!battery) return HostEnds(RV::Outcome::Invalid, "prop_atvcarbattery_C could not be spawned");
        g_hostProps[0] = charger;
        g_hostProps[1] = battery;
        Next(Step::WaitEid);
        return;
    }
    case Step::WaitEid: {
        if (R::IsLive(g_hostProps[0]) && (g_chargerEid = EidOf(g_hostProps[0])) &&
            R::IsLive(g_hostProps[1]) && (g_batteryEid = EidOf(g_hostProps[1]))) {
            ResolveLayout();
            if (!g_l.chargerReady || !g_l.batteryReady)
                return HostEnds(RV::Outcome::Invalid, "the charger's or battery's fields did not resolve");
            Charge(g_hostProps[1]) = kHostCharge;
            char buf[96];
            std::snprintf(buf, sizeof buf, "setup %u %u", g_chargerEid, g_batteryEid);
            DC::Say(W(buf));
            UE_LOGI("%shost: charger eid=%u, battery eid=%u, charge %.1f", kHead, g_chargerEid, g_batteryEid,
                    static_cast<double>(kHostCharge));
            Next(Step::WaitReport);
            return;
        }
        if (InStep() > kEidMs)
            return HostEnds(RV::Outcome::Invalid, "the spawned charger or battery got no element id");
        return;
    }
    case Step::WaitReport: {
        std::string rest;
        if (!DC::SeenRestOf(W("c1 done "), &rest)) {
            if (InStep() > kReportMs) return HostEnds(RV::Outcome::Invalid, "slot 1 never reported");
            return;
        }
        float charge = -1.f;
        int pin = 0, r2r = 0;
        unsigned red = 0;
        if (std::sscanf(rest.c_str(), "charge=%f pin=%d red=%u r2r=%d", &charge, &pin, &red, &r2r) != 4)
            return HostEnds(RV::Outcome::Invalid, "slot 1 said '" + rest + "'");
        void* const ch = ActorByEid(g_chargerEid);
        void* const bat = ActorByEid(g_batteryEid);
        const bool hostKnown = ch && bat && g_l.chargerReady && g_l.batteryReady;
        const uint32_t hostRed = hostKnown ? EidOf(Ref(ch, g_l.red)) : 0;
        const bool hostR2R = hostKnown && GetB(ch, g_l.r2r);
        const bool hostPin = hostKnown && GetB(bat, g_l.pinRed);
        const float hostCharge = hostKnown ? Charge(bat) : -1.f;
        const bool clientOk =
            std::fabs(charge - kHostCharge) <= kChargeTol && pin == 1 && red == g_batteryEid && r2r == 1;
        const bool hostOk = hostKnown && hostRed == g_batteryEid && hostR2R && hostPin &&
                            std::fabs(hostCharge - kHostCharge) <= kChargeTol;
        char msg[240];
        std::snprintf(msg, sizeof msg,
                      "slot 1 charge=%.2f pin=%d red=%u r2r=%d; host charge=%.2f pin=%d red=%u r2r=%d",
                      static_cast<double>(charge), pin, red, r2r, static_cast<double>(hostCharge),
                      hostPin ? 1 : 0, hostRed, hostR2R ? 1 : 0);
        if (!clientOk || !hostOk) return HostEnds(RV::Outcome::Fail, msg);
        return HostEnds(RV::Outcome::Pass, msg);
    }
    default:
        return;
    }
}

void ClientReport() {
    char buf[160];
    std::snprintf(buf, sizeof buf, "charge=%.2f pin=%d red=%u r2r=%d",
                  static_cast<double>(g_reportCharge), g_reportPin ? 1 : 0, g_reportRed, g_reportR2R ? 1 : 0);
    DC::Say(W("c1 done ") + buf);
    UE_LOGI("%sclient: %s", kHead, buf);
    Next(Step::Done);
}

void ClientTick() {
    if (InStep() > kBoundMs) return Next(Step::Done);
    switch (g_step) {
    case Step::Arm:
        if (!coop::net_pump::HasAnnouncedWorldReady()) return;
        if (coop::players::Registry::Get().LocalPeerId() != 1) return Next(Step::Done);
        DC::Say(W("c1 ready"));
        Next(Step::WaitSetup);
        return;
    case Step::WaitSetup: {
        std::string rest;
        if (!DC::SeenRestOf(W("setup "), &rest)) return;
        unsigned ce = 0, be = 0;
        if (std::sscanf(rest.c_str(), "%u %u", &ce, &be) != 2) return Next(Step::Done);
        g_chargerEid = ce;
        g_batteryEid = be;
        Next(Step::Move);
        return;
    }
    case Step::Move: {
        void* const ch = ActorByEid(g_chargerEid);
        void* const bat = ActorByEid(g_batteryEid);
        ResolveLayout();
        if (!ch || !bat || !g_l.chargerReady || !g_l.batteryReady) {
            if (InStep() > kChargeMs) {
                g_reportCharge = -1.f;
                g_reportPin = false;
                g_reportRed = 0;
                g_reportR2R = false;
                ClientReport();
            }
            return;
        }
        if (!g_fromMs) g_fromMs = ::GetTickCount64();
        if (std::fabs(Charge(bat) - kHostCharge) > kChargeTol && ::GetTickCount64() - g_fromMs < kChargeMs) return;
        Ref(ch, g_l.red) = bat;
        SetB(ch, g_l.r2r, true);
        UE_LOGI("%sclient: red clip set on battery eid=%u (charge %.2f)", kHead, g_batteryEid,
                static_cast<double>(Charge(bat)));
        Next(Step::WaitPin);
        return;
    }
    case Step::WaitPin: {
        void* const ch = ActorByEid(g_chargerEid);
        void* const bat = ActorByEid(g_batteryEid);
        const bool pin = ch && bat && g_l.batteryReady && GetB(bat, g_l.pinRed);
        if (!pin && InStep() < kPinMs) return;
        g_reportCharge = (bat && g_l.batteryReady) ? Charge(bat) : -1.f;
        g_reportPin = pin;
        g_reportRed = (ch && g_l.chargerReady) ? EidOf(Ref(ch, g_l.red)) : 0;
        g_reportR2R = ch && g_l.chargerReady && GetB(ch, g_l.r2r);
        ClientReport();
        return;
    }
    default:
        return;
    }
}

}  // namespace

void Tick(coop::net::Session* s) {
    if (!On() || !s || !s->running() || !s->connected() || g_step == Step::Done) return;
    if (!g_stepMs) g_stepMs = ::GetTickCount64();
    if (s->role() == coop::net::Role::Host) HostTick(s);
    else ClientTick();
}

void OnDisconnect() {
    if (!On()) return;
    Next(Step::Arm);
    g_stepMs = 0;
    g_hostProps[0] = g_hostProps[1] = nullptr;
    g_chargerEid = g_batteryEid = 0;
    g_reportCharge = -1.f;
    g_reportPin = false;
    g_reportRed = 0;
    g_reportR2R = false;
    g_l = Layout{};
}

}  // namespace coop::dev::car_charger_drill
