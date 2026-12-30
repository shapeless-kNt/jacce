#include "ModemBackup.h"
#include "ModemProfileStore.h"
#include "entropy/Entropy.h"

namespace jacce::fw::profiles {
namespace {
bool randomBytes(uint8_t* out,size_t size) {
    auto* rng=entropy::global();
    return rng && rng->fill(out,size)==entropy::Entropy::Status::Ok;
}
Store store(randomBytes);
std::atomic<bool> deferGsm{false};
}
void begin(bool restored) { store.begin(restored); }
ProfileState state() { return store.state(); }
bool hasCache() { return store.hasCache(); }
bool capture(const NetworkProfile& p) { return store.capture(p); }
bool canRecord(const modem::SimDigest& owner) { return store.canRecord(owner); }
std::string savedGsm(const modem::SimDigest& owner) { return store.savedGsm(owner); }
void deferGsmForCheck(bool enabled) { deferGsm.store(enabled); }
ProfileState pending(NetworkProfile& p) { return store.pending(p,deferGsm.exchange(false)); }
void progress(ProfileState value) { store.progress(value); }
void observe(const NetworkProfile& p) { store.observe(p); }
void chosen(const NetworkProfile& p) { store.observe(p,true); }
void incomplete(const SimDigest& owner,uint8_t fields) { store.incomplete(owner,fields); }
}
