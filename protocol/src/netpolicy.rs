use super::*;
use rns_lite_core::identity::DestinationStamp;
use rns_lite_core::ifac::{
    IFAC_KEY_LENGTH, IFAC_LORA_DEFAULT_SIZE, IfacError, derive_ifac_key, has_ifac_flag,
    ifac_sign_into, ifac_verify_into,
};
use rns_lite_core::packet_buffer::{PacketBuffer, WireBuffer};
use rns_lite_core::pr_stamper::StamperStep;
use rns_lite_core::stamps::{
    NETWORK_STAMP_SIZE, NetworkStampSearch, Progress, STAMP_COST_CAP_FP, destination_stamp_material,
};
use zeroize::Zeroize;

#[repr(C)]
#[derive(Clone, Copy, Debug, Default, PartialEq, Eq)]
pub struct RsHandheldStampPolicy {

    pub stamps_enabled: u8,

    pub stamps_enforced: u8,

    pub stamp_destinations: u8,

    pub stamp_prs: u8,
    pub destination_cost_fp: u16,
    pub destination_value_fp: u16,
    pub pr_cost_fp: u16,
    pub pr_value_fp: u16,
}
const _: () = assert!(core::mem::size_of::<RsHandheldStampPolicy>() == 12);

pub(super) const fn jacce_default_stamp_policy() -> StampPolicy {
    let mut policy = StampPolicy::DEFAULT;
    policy.stamp_destinations = true;
    policy.stamp_prs = true;
    policy
}

fn policy_to_c(p: &StampPolicy) -> RsHandheldStampPolicy {
    RsHandheldStampPolicy {
        stamps_enabled: p.stamps_enabled as u8,
        stamps_enforced: p.stamps_enforced as u8,
        stamp_destinations: p.stamp_destinations as u8,
        stamp_prs: p.stamp_prs as u8,
        destination_cost_fp: p.destination_cost_fp,
        destination_value_fp: p.destination_value_fp,
        pr_cost_fp: p.pr_cost_fp,
        pr_value_fp: p.pr_value_fp,
    }
}

#[unsafe(no_mangle)]
pub unsafe extern "C" fn rs_handheld_rns_set_stamp_policy(
    ctx: *mut RsHandheldRns,
    policy: *const RsHandheldStampPolicy,
) -> RsHandheldStatus {
    guard(|| {
        let (Some(c), Some(p)) = (unsafe { ctx.as_mut() }, unsafe { policy.as_ref() }) else {
            return RsHandheldStatus::ErrInvalidArg;
        };
        let flags = [
            p.stamps_enabled,
            p.stamps_enforced,
            p.stamp_destinations,
            p.stamp_prs,
        ];
        let costs = [
            p.destination_cost_fp,
            p.destination_value_fp,
            p.pr_cost_fp,
            p.pr_value_fp,
        ];
        if flags.iter().any(|f| *f > 1) || costs.iter().any(|c| *c > STAMP_COST_CAP_FP) {
            return RsHandheldStatus::ErrInvalidArg;
        }
        let or_default = |v: u16, d: u16| if v == 0 { d } else { v };
        let d = StampPolicy::DEFAULT;
        let mut next = c.stamp_policy;
        next.stamps_enabled = p.stamps_enabled == 1;
        next.stamps_enforced = p.stamps_enforced == 1;
        next.stamp_destinations = p.stamp_destinations == 1;
        next.stamp_prs = p.stamp_prs == 1;
        next.destination_cost_fp = or_default(p.destination_cost_fp, d.destination_cost_fp);
        next.destination_value_fp = or_default(p.destination_value_fp, d.destination_value_fp);
        next.pr_cost_fp = or_default(p.pr_cost_fp, d.pr_cost_fp);
        next.pr_value_fp = or_default(p.pr_value_fp, d.pr_value_fp);
        c.stamp_policy = next;
        if let Some(mut node) = c.node {
            unsafe { node.as_mut() }.set_stamp_policy(next);
        }
        RsHandheldStatus::Ok
    })
}

#[unsafe(no_mangle)]
pub unsafe extern "C" fn rs_handheld_rns_get_stamp_policy(
    ctx: *const RsHandheldRns,
    out: *mut RsHandheldStampPolicy,
) -> RsHandheldStatus {
    guard(|| {
        let (Some(c), Some(out)) = (unsafe { ctx.as_ref() }, unsafe { out.as_mut() }) else {
            return RsHandheldStatus::ErrInvalidArg;
        };
        *out = policy_to_c(&c.stamp_policy);
        RsHandheldStatus::Ok
    })
}

pub const RS_HANDHELD_DEST_STAMP_JOB_VERSION: u8 = 1;

pub const RS_HANDHELD_STAMP_STEP_MAX_ATTEMPTS: u32 = 1 << 20;

#[repr(C)]
#[derive(Clone, Copy, Debug, Default, PartialEq, Eq)]
pub struct RsHandheldDestStamp {

    pub next_counter: u64,

    pub value_fp: u32,

    pub target_fp: u16,

    pub state: u8,

    pub version: u8,

    pub destination_hash: [u8; DESTINATION_LENGTH],
    pub stamp: [u8; NETWORK_STAMP_SIZE],
    pub reserved: [u8; 2],
}
const _: () = {
    assert!(core::mem::size_of::<RsHandheldDestStamp>() == 48);
    assert!(core::mem::offset_of!(RsHandheldDestStamp, destination_hash) == 16);
    assert!(core::mem::offset_of!(RsHandheldDestStamp, stamp) == 32);
};

fn own_stamp_material(
    id: &LocalIdentity,
) -> [u8; rns_lite_core::stamps::DESTINATION_STAMP_MATERIAL_LENGTH] {
    destination_stamp_material(
        &id.lxmf_delivery_hash(),
        id.public_key(),
        &name_hash(LXMF_DELIVERY_NAME),
    )
}

fn counter_candidate(counter: u64) -> [u8; NETWORK_STAMP_SIZE] {
    let mut c = [0u8; NETWORK_STAMP_SIZE];
    c[NETWORK_STAMP_SIZE - 8..].copy_from_slice(&counter.to_be_bytes());
    c
}

#[unsafe(no_mangle)]
pub unsafe extern "C" fn rs_handheld_rns_dest_stamp_begin(
    ctx: *const RsHandheldRns,
    job: *mut RsHandheldDestStamp,
) -> RsHandheldStatus {
    guard(|| {
        let (Some(c), Some(job)) = (unsafe { ctx.as_ref() }, unsafe { job.as_mut() }) else {
            return RsHandheldStatus::ErrInvalidArg;
        };
        let Some(id) = &c.identity else {
            return RsHandheldStatus::ErrNotReady;
        };
        *job = RsHandheldDestStamp {
            target_fp: c.stamp_policy.destination_target_value_fp(None),
            version: RS_HANDHELD_DEST_STAMP_JOB_VERSION,
            destination_hash: id.lxmf_delivery_hash(),
            ..RsHandheldDestStamp::default()
        };
        RsHandheldStatus::Ok
    })
}

#[unsafe(no_mangle)]
pub unsafe extern "C" fn rs_handheld_rns_dest_stamp_step(
    ctx: *const RsHandheldRns,
    job: *mut RsHandheldDestStamp,
    attempts: u32,
) -> RsHandheldStatus {
    guard(|| {
        let (Some(c), Some(job)) = (unsafe { ctx.as_ref() }, unsafe { job.as_mut() }) else {
            return RsHandheldStatus::ErrInvalidArg;
        };
        let Some(id) = &c.identity else {
            return RsHandheldStatus::ErrNotReady;
        };
        if job.version != RS_HANDHELD_DEST_STAMP_JOB_VERSION
            || job.destination_hash != id.lxmf_delivery_hash()
            || job.state > 1
            || attempts == 0
            || attempts > RS_HANDHELD_STAMP_STEP_MAX_ATTEMPTS
        {
            return RsHandheldStatus::ErrInvalidArg;
        }
        if job.state == 1 {
            return RsHandheldStatus::Ok;
        }
        let material = own_stamp_material(id);
        let Ok(mut search) = NetworkStampSearch::new(&material, job.target_fp, u64::MAX) else {
            return RsHandheldStatus::ErrInvalidArg;
        };
        let mut counter = job.next_counter;
        let progress = search.step(attempts, |candidate| {
            *candidate = counter_candidate(counter);
            counter = counter.wrapping_add(1);
        });
        job.next_counter = counter;
        match progress {
            Progress::Complete { stamp, value_fp } => {
                job.state = 1;
                job.stamp = stamp;
                job.value_fp = value_fp;
                RsHandheldStatus::Ok
            }
            Progress::Searching { .. } => RsHandheldStatus::Pending,
            _ => RsHandheldStatus::ErrInternal,
        }
    })
}

#[unsafe(no_mangle)]
pub unsafe extern "C" fn rs_handheld_rns_dest_stamp_load(
    ctx: *mut RsHandheldRns,
    stamp: *const [u8; NETWORK_STAMP_SIZE],
    out_value_fp: *mut u32,
) -> RsHandheldStatus {
    guard(|| {
        let (Some(c), Some(stamp)) = (unsafe { ctx.as_mut() }, unsafe { stamp.as_ref() }) else {
            return RsHandheldStatus::ErrInvalidArg;
        };
        let Some(id) = &c.identity else {
            return RsHandheldStatus::ErrNotReady;
        };
        let target = c.stamp_policy.destination_target_value_fp(None);
        match DestinationStamp::verify(&own_stamp_material(id), stamp, target) {
            Some(held) => {
                if let Some(out) = unsafe { out_value_fp.as_mut() } {
                    *out = held.value_fp;
                }
                c.dest_stamp = Some(held);
                RsHandheldStatus::Ok
            }
            None => RsHandheldStatus::ErrCrypto,
        }
    })
}

#[unsafe(no_mangle)]
pub unsafe extern "C" fn rs_handheld_rns_dest_stamp_current(
    ctx: *const RsHandheldRns,
    out_stamp: *mut [u8; NETWORK_STAMP_SIZE],
    out_value_fp: *mut u32,
) -> RsHandheldStatus {
    guard(|| {
        let (Some(c), Some(out)) = (unsafe { ctx.as_ref() }, unsafe { out_stamp.as_mut() }) else {
            return RsHandheldStatus::ErrInvalidArg;
        };
        match &c.dest_stamp {
            Some(held) => {
                *out = held.stamp;
                if let Some(v) = unsafe { out_value_fp.as_mut() } {
                    *v = held.value_fp;
                }
                RsHandheldStatus::Ok
            }
            None => RsHandheldStatus::ErrNotReady,
        }
    })
}

pub const RS_HANDHELD_PR_STAMP_IDLE: i32 = 0;
pub const RS_HANDHELD_PR_STAMP_SEARCHING: i32 = 1;
pub const RS_HANDHELD_PR_STAMP_SENT: i32 = 2;
pub const RS_HANDHELD_PR_STAMP_TIMED_OUT: i32 = 3;

#[unsafe(no_mangle)]
pub unsafe extern "C" fn rs_handheld_rns_path_request_stamp_step(
    ctx: *mut RsHandheldRns,
    now_ms: u64,
    attempts: u32,
    out_state: *mut i32,
) -> RsHandheldStatus {
    guard(|| {
        let (Some(c), Some(out_state)) = (unsafe { ctx.as_mut() }, unsafe { out_state.as_mut() })
        else {
            return RsHandheldStatus::ErrInvalidArg;
        };
        if attempts == 0 || attempts > RS_HANDHELD_STAMP_STEP_MAX_ATTEMPTS {
            return RsHandheldStatus::ErrInvalidArg;
        }
        let Some(mut node) = c.node else {
            return RsHandheldStatus::ErrNotReady;
        };
        let node = unsafe { node.as_mut() };

        let mut counter = c.stamp_counter;
        let step = node.step_path_request_stamp(now_ms, attempts, |candidate| {
            *candidate = counter_candidate(counter);
            counter = counter.wrapping_add(1);
        });
        c.stamp_counter = counter;
        match step {
            Ok(StamperStep::Idle) => *out_state = RS_HANDHELD_PR_STAMP_IDLE,
            Ok(StamperStep::Searching { .. }) => *out_state = RS_HANDHELD_PR_STAMP_SEARCHING,
            Ok(StamperStep::Ready { .. }) => *out_state = RS_HANDHELD_PR_STAMP_SENT,
            Ok(StamperStep::TimedOut { .. }) => *out_state = RS_HANDHELD_PR_STAMP_TIMED_OUT,
            Err(_) => return RsHandheldStatus::ErrCapacity,
        }
        RsHandheldStatus::Ok
    })
}

pub const RS_HANDHELD_IFAC_SLOTS: usize = 8;

pub(super) struct IfacSlot {
    key: [u8; IFAC_KEY_LENGTH],
    size: u8,
}

pub(super) type IfacTable = [Option<IfacSlot>; RS_HANDHELD_IFAC_SLOTS];

fn ifac_slot(c: &RsHandheldRns, interface_id: u8) -> Result<Option<&IfacSlot>, RsHandheldStatus> {
    if interface_id as usize >= RS_HANDHELD_IFAC_SLOTS {
        return Err(RsHandheldStatus::ErrInvalidArg);
    }
    Ok(c.ifac
        .as_ref()
        .and_then(|t| t[interface_id as usize].as_ref()))
}

impl Drop for IfacSlot {
    fn drop(&mut self) {
        self.key.zeroize();
    }
}

fn optional_str<'a>(ptr: *const u8, len: usize) -> Result<Option<&'a str>, RsHandheldStatus> {
    if len == 0 {

        return Ok(None);
    }
    if ptr.is_null() {
        return Err(RsHandheldStatus::ErrInvalidArg);
    }
    let bytes = unsafe { core::slice::from_raw_parts(ptr, len) };
    core::str::from_utf8(bytes)
        .map(Some)
        .map_err(|_| RsHandheldStatus::ErrInvalidArg)
}

#[unsafe(no_mangle)]
pub unsafe extern "C" fn rs_handheld_rns_ifac_configure(
    ctx: *mut RsHandheldRns,
    interface_id: u8,
    network_name: *const u8,
    network_name_len: usize,
    passphrase: *const u8,
    passphrase_len: usize,
    ifac_size: u8,
) -> RsHandheldStatus {
    guard(|| {
        let Some(c) = (unsafe { ctx.as_mut() }) else {
            return RsHandheldStatus::ErrInvalidArg;
        };
        let slot = interface_id as usize;
        if slot >= RS_HANDHELD_IFAC_SLOTS || ifac_size as usize > SIGNATURE_LENGTH {
            return RsHandheldStatus::ErrInvalidArg;
        }
        let name = match optional_str(network_name, network_name_len) {
            Ok(v) => v,
            Err(e) => return e,
        };
        let pass = match optional_str(passphrase, passphrase_len) {
            Ok(v) => v,
            Err(e) => return e,
        };
        if name.is_none() && pass.is_none() {
            if let Some(table) = c.ifac.as_mut() {
                table[slot] = None;
            }
            return RsHandheldStatus::Ok;
        }
        let Ok(key) = derive_ifac_key(name, pass) else {
            return RsHandheldStatus::ErrInternal;
        };
        let size = if ifac_size == 0 {
            IFAC_LORA_DEFAULT_SIZE
        } else {
            ifac_size
        };
        let table = c
            .ifac
            .get_or_insert_with(|| Box::new([const { None }; RS_HANDHELD_IFAC_SLOTS]));
        table[slot] = Some(IfacSlot { key, size });
        RsHandheldStatus::Ok
    })
}

#[unsafe(no_mangle)]
pub unsafe extern "C" fn rs_handheld_rns_ifac_size(
    ctx: *const RsHandheldRns,
    interface_id: u8,
    out_size: *mut u8,
) -> RsHandheldStatus {
    guard(|| {
        let (Some(c), Some(out)) = (unsafe { ctx.as_ref() }, unsafe { out_size.as_mut() }) else {
            return RsHandheldStatus::ErrInvalidArg;
        };
        match ifac_slot(c, interface_id) {
            Ok(slot) => *out = slot.map_or(0, |s| s.size),
            Err(e) => return e,
        }
        RsHandheldStatus::Ok
    })
}

fn ifac_failure(e: IfacError) -> RsHandheldStatus {
    match e {
        IfacError::ExceedsMtu | IfacError::Buffer(_) => RsHandheldStatus::ErrCapacity,
        IfacError::InvalidSize => RsHandheldStatus::ErrInvalidArg,
        IfacError::Hkdf => RsHandheldStatus::ErrInternal,

        _ => RsHandheldStatus::ErrCrypto,
    }
}

#[unsafe(no_mangle)]
pub unsafe extern "C" fn rs_handheld_rns_ifac_mask(
    ctx: *const RsHandheldRns,
    interface_id: u8,
    raw: *const u8,
    raw_len: usize,
    out: *mut u8,
    out_cap: usize,
    out_len: *mut usize,
) -> RsHandheldStatus {
    guard(|| {
        let Some(c) = (unsafe { ctx.as_ref() }) else {
            return RsHandheldStatus::ErrInvalidArg;
        };
        if raw.is_null() || out.is_null() || out_len.is_null() {
            return RsHandheldStatus::ErrInvalidArg;
        }
        let slot = match ifac_slot(c, interface_id) {
            Ok(slot) => slot,
            Err(e) => return e,
        };
        let raw = unsafe { core::slice::from_raw_parts(raw, raw_len) };
        let out = unsafe { core::slice::from_raw_parts_mut(out, out_cap) };
        let Some(slot) = slot else {
            if raw.len() > out.len() {
                return RsHandheldStatus::ErrCapacity;
            }
            out[..raw.len()].copy_from_slice(raw);
            unsafe { *out_len = raw.len() };
            return RsHandheldStatus::Ok;
        };
        let mut wire = WireBuffer::default();
        if let Err(e) = ifac_sign_into(raw, &slot.key, slot.size, &mut wire) {
            return ifac_failure(e);
        }
        if wire.len() > out.len() {
            return RsHandheldStatus::ErrCapacity;
        }
        out[..wire.len()].copy_from_slice(wire.as_slice());
        unsafe { *out_len = wire.len() };
        RsHandheldStatus::Ok
    })
}

#[unsafe(no_mangle)]
pub unsafe extern "C" fn rs_handheld_rns_ifac_unmask(
    ctx: *const RsHandheldRns,
    interface_id: u8,
    raw: *const u8,
    raw_len: usize,
    out: *mut u8,
    out_cap: usize,
    out_len: *mut usize,
) -> RsHandheldStatus {
    guard(|| {
        let Some(c) = (unsafe { ctx.as_ref() }) else {
            return RsHandheldStatus::ErrInvalidArg;
        };
        if raw.is_null() || out.is_null() || out_len.is_null() {
            return RsHandheldStatus::ErrInvalidArg;
        }
        let slot = match ifac_slot(c, interface_id) {
            Ok(slot) => slot,
            Err(e) => return e,
        };
        let raw = unsafe { core::slice::from_raw_parts(raw, raw_len) };
        let out = unsafe { core::slice::from_raw_parts_mut(out, out_cap) };
        let Some(slot) = slot else {
            if has_ifac_flag(raw) {
                return RsHandheldStatus::ErrCrypto;
            }
            if raw.len() > out.len() {
                return RsHandheldStatus::ErrCapacity;
            }
            out[..raw.len()].copy_from_slice(raw);
            unsafe { *out_len = raw.len() };
            return RsHandheldStatus::Ok;
        };
        let mut plain = PacketBuffer::default();
        if let Err(e) = ifac_verify_into(raw, &slot.key, slot.size, &mut plain) {
            return ifac_failure(e);
        }
        if plain.len() > out.len() {
            return RsHandheldStatus::ErrCapacity;
        }
        out[..plain.len()].copy_from_slice(plain.as_slice());
        unsafe { *out_len = plain.len() };
        RsHandheldStatus::Ok
    })
}

#[unsafe(no_mangle)]
pub unsafe extern "C" fn rs_handheld_rns_set_enforce_ratchets(
    ctx: *mut RsHandheldRns,
    enabled: i32,
) -> RsHandheldStatus {
    guard(|| {
        let Some(c) = (unsafe { ctx.as_mut() }) else {
            return RsHandheldStatus::ErrInvalidArg;
        };
        if enabled != 0 && enabled != 1 {
            return RsHandheldStatus::ErrInvalidArg;
        }
        c.enforce_ratchets = enabled == 1;
        RsHandheldStatus::Ok
    })
}

pub(super) fn ratchet_refused(c: &RsHandheldRns, ring_index: Option<usize>) -> bool {
    c.enforce_ratchets && ring_index.is_none()
}

#[cfg(test)]
#[path = "netpolicy_tests.rs"]
mod netpolicy_tests;
