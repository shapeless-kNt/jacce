#![cfg_attr(not(feature = "std"), no_std)]

extern crate alloc;

#[cfg(not(feature = "std"))]
use alloc::boxed::Box;
use core::ffi::c_char;
#[cfg(feature = "std")]
use std::panic::{AssertUnwindSafe, catch_unwind};

use core::mem::MaybeUninit;
use core::ptr::{NonNull, addr_of_mut};

fn box_zeroed<T>() -> Option<Box<T>> {
    let layout = core::alloc::Layout::new::<T>();
    debug_assert!(layout.size() != 0);

    let raw = unsafe { alloc::alloc::alloc_zeroed(layout) } as *mut T;
    NonNull::new(raw).map(|p| unsafe { Box::from_raw(p.as_ptr()) })
}
use lxmf_lite_core::lxmf::{self as lxmf_codec, LxmfError, LxmfView};
use rns_lite_core::constants::{
    DESTINATION_LENGTH, PRIVATE_KEY_LENGTH, PUBLIC_KEY_LENGTH, SIGNATURE_LENGTH,
};
use rns_lite_core::identity::{
    AnnounceError, AnnounceView, LXMF_DELIVERY_NAME, LocalIdentity, MAX_ANNOUNCE_APP_DATA,
    SIGNED_DATA_MAX, compose_random_hash, name_hash,
};
use rns_lite_core::link::{
    self as rns_link, LINK_KEY_LENGTH, LINK_MDU, LINK_PROOF_LEN, LINK_REQUEST_LEN, LinkError,
    LinkKeys, LinkProofView, LinkRequestView, SignallingData,
};
use rns_lite_core::proof::{self as rns_proof, ProofError, SeenMessages100};
use rns_lite_core::ratchet::{
    PEER_RATCHETS_BLOB_MAX, PeerRatchets, RATCHET_RING_BLOB_MAX, RatchetClock, RatchetPreparation,
    RatchetRing,
};
use rns_lite_core::resource::{
    self as rns_resource, InboundResource, OutboundResource, PartRequestView, ResourceAdv,
    ResourceError,
};
use rns_lite_core::stamps::StampPolicy;
use rns_lite_core::transport::PathRequestOutcome;
use rns_lite_core::wire::{
    DestinationType, HeaderType, PacketContext, PacketFlags, PacketHeader, PacketType, PacketView,
    TransportType, build_packet, packet_hash,
};
use rns_lite_core::{
    ANNOUNCE_WIRE_STATE_BLOB_LEN, AnnounceAdmission, AnnounceAdmissionConfig, AnnounceWireState,
    AutoError, IngestAction, InterfaceMode, KnownDestinationError, KnownDestinations, LiteConfig,
    LiteNode, RxMeta, TransportError, TransportStats,
};

#[cfg(test)]
use rns_lite_core::OutboundReason;

pub const RS_HANDHELD_PROFILE_SMALL: i32 = 0;
pub const RS_HANDHELD_PROFILE_MICRO: i32 = 1;

pub const RS_HANDHELD_IFACE_MODE_FULL: i32 = 0x01;
pub const RS_HANDHELD_IFACE_MODE_ACCESS_POINT: i32 = 0x08;
pub const RS_HANDHELD_IFACE_MODE_ROAMING: i32 = 0x10;
pub const RS_HANDHELD_IFACE_MODE_BOUNDARY: i32 = 0x20;
pub const RS_HANDHELD_IFACE_MODE_GATEWAY: i32 = 0x40;

#[cfg(all(feature = "profile-small", feature = "profile-micro"))]
compile_error!("features `profile-small` and `profile-micro` are mutually exclusive");
#[cfg(not(any(feature = "profile-small", feature = "profile-micro")))]
compile_error!("enable exactly one of `profile-small` / `profile-micro`");

#[cfg(feature = "profile-small")]
type ActiveNode = rns_lite_core::SmallNode;
#[cfg(feature = "profile-micro")]
type ActiveNode = rns_lite_core::MicroNode;

#[cfg(feature = "profile-small")]
const ACTIVE_PROFILE: i32 = RS_HANDHELD_PROFILE_SMALL;
#[cfg(feature = "profile-micro")]
const ACTIVE_PROFILE: i32 = RS_HANDHELD_PROFILE_MICRO;

#[cfg(feature = "profile-small")]
const ACTIVE_CONFIG: LiteConfig = LiteConfig::ESP32_LORA_TRANSPORT_SMALL;
#[cfg(feature = "profile-micro")]
const ACTIVE_CONFIG: LiteConfig = LiteConfig::ESP32_LORA_TRANSPORT_MICRO;

const _: () = {
    assert!(RS_HANDHELD_PROFILE_SMALL == 0);
    assert!(RS_HANDHELD_PROFILE_MICRO == 1);
    assert!(core::mem::size_of::<rns_lite_core::MicroNode>() <= 33 * 1024);
};

const RANDOM_SEED_LEN: usize = 5;
const RATCHET_LEN: usize = 32;

#[repr(i32)]
#[derive(Clone, Copy, PartialEq, Eq, Debug)]
pub enum RsHandheldStatus {
    Ok = 0,
    ErrInvalidArg = 1,
    ErrCapacity = 2,
    ErrCrypto = 3,
    ErrNotReady = 4,
    ErrUnsupported = 5,

    ErrRetry = 6,

    ErrSourceUnknown = 7,

    Pending = 8,
    ErrInternal = 255,
}

const _: () = {
    assert!(RsHandheldStatus::Ok as i32 == 0);
    assert!(RsHandheldStatus::ErrInvalidArg as i32 == 1);
    assert!(RsHandheldStatus::ErrCapacity as i32 == 2);
    assert!(RsHandheldStatus::ErrCrypto as i32 == 3);
    assert!(RsHandheldStatus::ErrNotReady as i32 == 4);
    assert!(RsHandheldStatus::ErrUnsupported as i32 == 5);
    assert!(RsHandheldStatus::ErrRetry as i32 == 6);
    assert!(RsHandheldStatus::ErrSourceUnknown as i32 == 7);
    assert!(RsHandheldStatus::Pending as i32 == 8);
    assert!(RsHandheldStatus::ErrInternal as i32 == 255);
};

pub struct RsHandheldRns {

    identity: Option<LocalIdentity>,

    lxmf_field_scratch: core::cell::RefCell<lxmf_codec::LxmfFieldScratch>,

    node: Option<NonNull<ActiveNode>>,

    seen: SeenMessages100,

    resource_out: Option<Box<OutboundResource>>,

    resource_in: Option<Box<InboundResource>>,

    resource_generations: [u32; 2],

    link_ids: [Option<[u8; DESTINATION_LENGTH]>; LOCAL_LINK_SLOTS],

    link_generations: [u32; LOCAL_LINK_SLOTS],

    ratchet_ring: RatchetRing,

    peer_ratchets: PeerRatchets,

    announce_wire: AnnounceWireState,

    pending_ratchet: Option<[u8; 32]>,
    pending_announce_wire: Option<[u8; 32]>,

    own_path_request: Option<OwnPathRequest>,
    voice_enabled: bool,

    stamp_policy: StampPolicy,

    dest_stamp: Option<rns_lite_core::identity::DestinationStamp>,

    stamp_counter: u64,

    ifac: Option<Box<netpolicy::IfacTable>>,

    enforce_ratchets: bool,
}

const _: () = {
    assert!(core::mem::size_of::<RsHandheldRns>() <= 10 * 1024);
    assert!(
        core::mem::size_of::<RsHandheldRns>() + core::mem::size_of::<rns_lite_core::MicroNode>()
            <= 42 * 1024
    );
};

#[derive(Clone, Copy)]
struct OwnPathRequest {
    voice: bool,
    tag: [u8; DESTINATION_LENGTH],
    tag_len: usize,
}

const LOCAL_LINK_SLOTS: usize = 8;

const VERSION: &str = concat!(
    "ratspeak-handheld-protocol ",
    env!("CARGO_PKG_VERSION"),
    " (link+resource+local)\0"
);

#[cfg(feature = "std")]
fn guard<F: FnOnce() -> RsHandheldStatus>(f: F) -> RsHandheldStatus {
    catch_unwind(AssertUnwindSafe(f)).unwrap_or(RsHandheldStatus::ErrInternal)
}

#[cfg(not(feature = "std"))]
fn guard<F: FnOnce() -> RsHandheldStatus>(f: F) -> RsHandheldStatus {
    f()
}

#[cfg(all(not(feature = "std"), target_os = "none"))]
mod ffi_rt {
    use core::alloc::{GlobalAlloc, Layout};

    unsafe extern "C" {
        fn malloc(size: usize) -> *mut u8;
        fn free(ptr: *mut u8);
    }

    const MALLOC_ALIGN: usize = 4;

    struct CMalloc;

    unsafe impl GlobalAlloc for CMalloc {
        unsafe fn alloc(&self, layout: Layout) -> *mut u8 {
            if layout.align() <= MALLOC_ALIGN {
                return unsafe { malloc(layout.size().max(1)) };
            }
            let ptr_size = core::mem::size_of::<usize>();
            let Some(total) = layout
                .size()
                .checked_add(layout.align())
                .and_then(|n| n.checked_add(ptr_size))
            else {
                return core::ptr::null_mut();
            };
            let raw = unsafe { malloc(total) };
            if raw.is_null() {
                return core::ptr::null_mut();
            }
            let aligned = (raw as usize + ptr_size).next_multiple_of(layout.align());

            unsafe { ((aligned - ptr_size) as *mut usize).write_unaligned(raw as usize) };
            aligned as *mut u8
        }

        unsafe fn dealloc(&self, ptr: *mut u8, layout: Layout) {
            if layout.align() <= MALLOC_ALIGN {
                return unsafe { free(ptr) };
            }
            let ptr_size = core::mem::size_of::<usize>();

            let raw = unsafe { ((ptr as usize - ptr_size) as *const usize).read_unaligned() };
            unsafe { free(raw as *mut u8) };
        }
    }

    #[global_allocator]
    static ALLOC: CMalloc = CMalloc;

    #[panic_handler]
    fn panic(_info: &core::panic::PanicInfo) -> ! {
        loop {}
    }
}

#[unsafe(no_mangle)]
pub extern "C" fn rs_handheld_rns_version() -> *const c_char {
    VERSION.as_ptr() as *const c_char
}

#[unsafe(no_mangle)]
pub unsafe extern "C" fn rs_handheld_rns_init(out: *mut *mut RsHandheldRns) -> RsHandheldStatus {
    guard(|| {
        if out.is_null() {
            return RsHandheldStatus::ErrInvalidArg;
        }
        let ctx = Box::new(RsHandheldRns {
            identity: None,
            lxmf_field_scratch: core::cell::RefCell::new(lxmf_codec::LxmfFieldScratch::new()),
            node: None,
            seen: SeenMessages100::new(),
            resource_out: None,
            resource_in: None,
            link_ids: [None; LOCAL_LINK_SLOTS],
            link_generations: [0; LOCAL_LINK_SLOTS],
            resource_generations: [0; 2],
            ratchet_ring: RatchetRing::new(),
            peer_ratchets: PeerRatchets::new(),
            announce_wire: AnnounceWireState::new(),
            pending_ratchet: None,
            pending_announce_wire: None,
            own_path_request: None,
            voice_enabled: false,
            stamp_policy: netpolicy::jacce_default_stamp_policy(),
            dest_stamp: None,
            stamp_counter: 0,
            ifac: None,
            enforce_ratchets: false,
        });

        unsafe { *out = Box::into_raw(ctx) };
        RsHandheldStatus::Ok
    })
}

#[unsafe(no_mangle)]
pub unsafe extern "C" fn rs_handheld_rns_status(ctx: *const RsHandheldRns) -> RsHandheldStatus {
    guard(|| {

        match unsafe { ctx.as_ref() } {
            None => RsHandheldStatus::ErrInvalidArg,
            Some(ctx) if ctx.identity.is_some() && ctx.node.is_some() => RsHandheldStatus::Ok,
            Some(_) => RsHandheldStatus::ErrNotReady,
        }
    })
}

#[unsafe(no_mangle)]
pub unsafe extern "C" fn rs_handheld_rns_shutdown(ctx: *mut RsHandheldRns) {
    let _ = guard(|| {
        if !ctx.is_null() {

            drop(unsafe { Box::from_raw(ctx) });
        }
        RsHandheldStatus::Ok
    });
}

mod identity;
pub use identity::*;
mod announce;
pub use announce::*;
mod transport;
pub use transport::*;
mod lxmf;
pub use lxmf::*;
mod propagation;
pub use propagation::*;
mod relay;
pub use relay::*;
mod stamps;
pub use stamps::*;
mod proof;
mod rrc;
mod rrc_secret;
pub use proof::*;
pub use rrc::*;
pub use rrc_secret::*;

#[cfg(feature = "lxst")]
mod voice;
#[cfg(feature = "lxst")]
pub use voice::*;

mod memo;
pub use memo::*;
mod voice_endpoint;
use voice_endpoint::VOICE_DESTINATION_NAME;
pub use voice_endpoint::*;
mod link;
pub use link::*;
mod netpolicy;
pub use netpolicy::*;
mod resource;
pub use resource::*;

#[cfg(test)]
fn test_persist_commit_ratchet(
    ctx: *mut RsHandheldRns,
    entropy: &[u8; RATCHET_LEN],
    wall_secs: u64,
    uptime_ms: u64,
) -> ([u8; RATCHET_LEN], i32) {
    let mut blob = [0u8; RS_HANDHELD_RATCHET_RING_BLOB_MAX];
    let mut blob_len = 0usize;
    let mut action = -1;
    let mut public = [0u8; RATCHET_LEN];
    assert_eq!(
        unsafe {
            rs_handheld_rns_ratchet_prepare(
                ctx,
                entropy,
                wall_secs,
                uptime_ms,
                blob.as_mut_ptr(),
                blob.len(),
                &mut blob_len,
                &mut action,
                &mut public,
            )
        },
        RsHandheldStatus::Ok
    );
    if matches!(action, RATCHET_PREP_PERSIST_METADATA | RATCHET_PREP_ROTATED) {
        assert_eq!(
            unsafe { rs_handheld_rns_ratchet_commit(ctx, blob.as_ptr(), blob_len, &mut public) },
            RsHandheldStatus::Ok
        );
    }
    blob.fill(0);
    (public, action)
}

#[cfg(test)]
fn test_persist_commit_announce_wire(ctx: *mut RsHandheldRns, wall_secs: u64) -> u64 {
    let mut blob = [0u8; RS_HANDHELD_ANNOUNCE_STATE_BLOB_MAX];
    let mut blob_len = 0usize;
    let mut value = 0u64;
    let mut ready = 0;
    assert_eq!(
        unsafe {
            rs_handheld_rns_announce_state_prepare(
                ctx,
                wall_secs,
                blob.as_mut_ptr(),
                blob.len(),
                &mut blob_len,
                &mut value,
                &mut ready,
            )
        },
        RsHandheldStatus::Ok
    );
    if ready == 1 {
        assert_eq!(
            unsafe {
                rs_handheld_rns_announce_state_commit(ctx, blob.as_ptr(), blob_len, &mut value)
            },
            RsHandheldStatus::Ok
        );
    }
    value
}

#[cfg(test)]
mod tests;

#[cfg(test)]
mod ratchet_tests;
