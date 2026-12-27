// coop/props/arir_gun_sync.cpp -- see coop/props/arir_gun_sync.h.
//
// 0.9.0n prop_arirGun_C: its action 4 (and RMB) opens or closes it (`opened`) with a montage and sound; LMB, while
// it is open and `reload` is spent, turns it to the camera, spawns an arirGun_shoot_C attached at its `fire` with `gun`
// set, adds a recoil and sets `reload`; fireBeam does the same from a hard hit. The shot's ReceiveBeginPlay sphere-
// traces along its arrow, damages (adddamage), pushes and Ariral-shoots what it hits, sounds and draws its beam.

#include "coop/props/arir_gun_sync.h"

#include "coop/config/config.h"
#include "coop/config/config_registry.h"
#include "coop/net/protocol.h"
#include "coop/net/session.h"
#include "coop/player/hand_item.h"
#include "coop/player/players_registry.h"
#include "ue_wrap/core/call.h"
#include "ue_wrap/core/log.h"
#include "ue_wrap/core/reflection.h"
#include "ue_wrap/core/reflection_props.h"
#include "ue_wrap/core/script_gate.h"
#include "ue_wrap/facts/function_row.h"

#include <cstdint>

namespace coop::arir_gun_sync {
namespace {

namespace N  = coop::net;
namespace R  = ue_wrap::reflection;
namespace sg = ue_wrap::script_gate;

UE_FACT_FN(kRowShot, "arir_gun_sync", L"arirGun_shoot_C", L"ReceiveBeginPlay", Declared);
UE_FACT_FN(kRowBeam, "arir_gun_sync", L"prop_arirGun_C", L"fireBeam", Declared);
UE_FACT_FN(kRowOpen, "arir_gun_sync", L"prop_arirGun_C", L"actionOptionIndex", Declared);
constexpr int kTagShot = 0x41524731, kTagBeam = 0x41524732, kTagOpen = 0x41524733;   // 'ARG1'..
constexpr uint8_t kOpShot = 0, kOpOpen = 1;

N::Session* g_session = nullptr;
bool g_watched = false;
bool g_applying = false;
Counts g_counts{};

bool IsHost() { return g_session && g_session->running() && g_session->role() == N::Role::Host && g_session->connected(); }
bool IsClient() { return g_session && g_session->running() && g_session->role() == N::Role::Client && g_session->connected(); }
bool IsGun(void* o) {
    if (!o || !R::IsLive(o)) return false;
    for (void* c = R::ClassOf(o); c; c = R::SuperStructOf(c))
        if (R::NameEquals(R::NameOf(c), L"prop_arirGun_C")) return true;
    return false;
}
template <class T>
T* Field(void* o, const wchar_t* name) {
    const int32_t off = o ? R::FindPropertyOffset(R::ClassOf(o), name) : -1;
    return off >= 0 ? reinterpret_cast<T*>(static_cast<uint8_t*>(o) + off) : nullptr;
}
int ReadOpened(void* o) {
    int32_t off = -1;
    uint8_t mask = 0;
    if (!o || !R::FindBoolProperty(R::ClassOf(o), L"opened", off, mask) || off < 0) return -1;
    return (static_cast<const uint8_t*>(o)[off] & mask) ? 1 : 0;
}
uint8_t Me() { return static_cast<uint8_t>(coop::players::Registry::Get().LocalPeerId()); }

void Send(uint8_t slot, uint8_t op, uint8_t value, int skip) {
    N::ArirGunPayload p{};
    p.slot = slot;
    p.op = op;
    p.value = value;
    if (g_session->SendReliable(N::ReliableKind::ArirGun, &p, sizeof(p), skip)) {
        ++g_counts.sent;
        if (g_counts.sent <= 6)
            UE_LOGI("arir_gun_sync: %s slot %u's arir gun %s -- sent", IsHost() ? "HOST" : "CLIENT", slot,
                    op == kOpShot ? "shot" : value ? "opened" : "closed");
    }
}

// This peer's copy of `slot`'s arir gun fires its beam, or opens or closes.
void Show(uint8_t slot, uint8_t op, uint8_t value) {
    void* const gun = coop::hand_item::MirrorActorForSlot(slot);
    if (!IsGun(gun)) return;
    g_applying = true;
    if (op == kOpShot) {
        if (float* r = Field<float>(gun, L"reload")) *r = 0.f;
        ue_wrap::ParamFrame f(R::FindDispatchFunctionCached(R::ClassOf(gun), L"fireBeam"));
        if (f.valid() && ue_wrap::Call(gun, f)) ++g_counts.shots;
    } else {
        const int opened = ReadOpened(gun);
        if (opened >= 0 && opened != (value != 0)) {
            ue_wrap::ParamFrame f(R::FindDispatchFunctionCached(R::ClassOf(gun), L"actionOptionIndex"));
            if (f.valid() && f.Set<uint8_t>(L"action", 4)) ue_wrap::Call(gun, f);
        }
    }
    g_applying = false;
    ++g_counts.shown;
    if (g_counts.shown <= 6)
        UE_LOGI("arir_gun_sync: slot %u's arir gun %s here", slot, op == kOpShot ? "fired" : value ? "opened" : "closed");
}

// The holder's own shot goes out as it begins.
sg::Verdict OnShotPre(const sg::Call& c) {
    if (g_applying || !(IsHost() || IsClient())) return sg::Verdict::Run;
    void** gun = Field<void*>(c.object, L"gun");
    if (!gun || !*gun || *gun != coop::hand_item::LocalHandActor()) return sg::Verdict::Run;
    Send(Me(), kOpShot, 0, -1);
    return sg::Verdict::Run;
}
// A copy's beam from a hard hit is the host's (a client's copy of someone else's gun never fires its own).
sg::Verdict OnBeamPre(const sg::Call& c) {
    if (g_applying || !IsClient() || c.object == coop::hand_item::LocalHandActor()) return sg::Verdict::Run;
    ++g_counts.refused;
    return sg::Verdict::Cancel;
}
void OnOpenPost(const sg::Call& c) {
    if (g_applying || !(IsHost() || IsClient()) || c.object != coop::hand_item::LocalHandActor() || !IsGun(c.object)) return;
    const int opened = ReadOpened(c.object);
    if (opened >= 0) Send(Me(), kOpOpen, opened ? 1 : 0, -1);
}

}  // namespace

void Install(N::Session* session) {
    g_session = session;
    if (g_watched) return;
    g_watched = true;
    // A refusal is final for this game build: one attempt, the outcome said once.
    if (!sg::WatchName(kRowShot, kTagShot, &OnShotPre, nullptr) || !sg::WatchName(kRowBeam, kTagBeam, &OnBeamPre, nullptr) ||
        !sg::WatchName(kRowOpen, kTagOpen, nullptr, &OnOpenPost))
        UE_LOGE("arir_gun_sync: a watch on the arir gun was refused");
    else
        UE_LOGI("arir_gun_sync: the arir gun's watches are registered");
}

void OnState(int senderSlot, const N::ArirGunPayload& in) {
    // [dev] arir_gun_off, the drill's red: every message is dropped on receipt, so the gun stays its holder's alone.
    static const bool sOff = coop::config::ResolveFlag(::coop::config_registry::rows::arir_gun_off);
    if (sOff) return;
    N::ArirGunPayload p = in;
    if (IsHost()) {
        if (senderSlot <= 0 || senderSlot >= static_cast<int>(N::kMaxPeers) || p.op > kOpOpen) return;
        p.slot = static_cast<uint8_t>(senderSlot);
        Show(p.slot, p.op, p.value);   // the host's shot from a client's gun is the one whose hits count
        g_session->SendReliable(N::ReliableKind::ArirGun, &p, sizeof(p), senderSlot);
        return;
    }
    if (!IsClient() || senderSlot != 0 || p.slot >= N::kMaxPeers || p.slot == Me()) return;
    Show(p.slot, p.op, p.value);
}

Counts GetCounts() { return g_counts; }

void OnDisconnect() {
    if (g_counts.sent || g_counts.shown || g_counts.refused)
        UE_LOGI("arir_gun_sync: session end -- sent %u, shown %u, shots %u, copies' beams refused %u", g_counts.sent,
                g_counts.shown, g_counts.shots, g_counts.refused);
    g_counts = Counts{};
}

}  // namespace coop::arir_gun_sync
