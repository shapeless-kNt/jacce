use super::*;

pub const RS_HANDHELD_ANNOUNCE_MAX_APP_DATA: usize = MAX_ANNOUNCE_APP_DATA;

pub const RS_HANDHELD_RATCHET_RING_BLOB_MAX: usize = RATCHET_RING_BLOB_MAX + SIGNATURE_LENGTH;

pub const RS_HANDHELD_PEER_RATCHETS_BLOB_MAX: usize = PEER_RATCHETS_BLOB_MAX;

pub const RS_HANDHELD_ANNOUNCE_STATE_BLOB_MAX: usize =
    ANNOUNCE_WIRE_STATE_BLOB_LEN + SIGNATURE_LENGTH;

const _: () = assert!(RS_HANDHELD_RATCHET_RING_BLOB_MAX == 2690);
const _: () = assert!(RS_HANDHELD_PEER_RATCHETS_BLOB_MAX == 1826);
const _: () = assert!(RS_HANDHELD_ANNOUNCE_STATE_BLOB_MAX == 71);

const _: () = assert!(RS_HANDHELD_ANNOUNCE_MAX_APP_DATA == 333);

#[repr(C)]
pub struct RsHandheldAnnounceEvent {
    pub destination_hash: [u8; DESTINATION_LENGTH],
    pub identity_hash: [u8; DESTINATION_LENGTH],
    pub public_key: [u8; PUBLIC_KEY_LENGTH],
    pub has_ratchet: i32,
    pub ratchet: [u8; RATCHET_LEN],
    pub app_data_len: u32,
    pub app_data: [u8; RS_HANDHELD_ANNOUNCE_MAX_APP_DATA],
}

#[unsafe(no_mangle)]
#[allow(clippy::too_many_arguments)]
pub unsafe extern "C" fn rs_handheld_rns_announce(
    ctx: *const RsHandheldRns,
    rng_seed: *const [u8; RANDOM_SEED_LEN],
    announce_order: u64,
    ratchet: *const [u8; RATCHET_LEN],
    app_data: *const u8,
    app_data_len: usize,
    out: *mut u8,
    out_cap: usize,
    out_len: *mut usize,
    out_dest_hash: *mut [u8; DESTINATION_LENGTH],
) -> RsHandheldStatus {
    guard(|| {

        if ctx.is_null()
            || rng_seed.is_null()
            || out.is_null()
            || out_len.is_null()
            || out_dest_hash.is_null()
        {
            return RsHandheldStatus::ErrInvalidArg;
        }
        if app_data.is_null() && app_data_len != 0 {
            return RsHandheldStatus::ErrInvalidArg;
        }
        if app_data_len > RS_HANDHELD_ANNOUNCE_MAX_APP_DATA {
            return RsHandheldStatus::ErrCapacity;
        }

        let id = match &unsafe { &*ctx }.identity {
            Some(id) => id,
            None => return RsHandheldStatus::ErrNotReady,
        };

        let ratchet_ref = if ratchet.is_null() {
            None
        } else {
            Some(unsafe { &*ratchet })
        };

        if let Some(ratchet) = ratchet_ref {
            let c = unsafe { &*ctx };
            if c.announce_wire.last_value() != Some(announce_order)
                || c.ratchet_ring.current_public_key().as_ref() != Some(ratchet)
            {
                return RsHandheldStatus::ErrNotReady;
            }
        }
        let random_hash = compose_random_hash(unsafe { &*rng_seed }, announce_order);
        let app = if app_data_len == 0 {
            &[][..]
        } else {
            unsafe { core::slice::from_raw_parts(app_data, app_data_len) }
        };
        let out_slice = unsafe { core::slice::from_raw_parts_mut(out, out_cap) };

        let c = unsafe { &*ctx };
        let ext = match rns_lite_core::identity::announce_stamping(
            &c.stamp_policy,
            c.dest_stamp.as_ref(),
            None,
            None,
        ) {
            rns_lite_core::identity::AnnounceStamping::Stamped(ext) => Some(ext),
            _ => None,
        };
        match id.create_announce_stamped(
            &name_hash(LXMF_DELIVERY_NAME),
            &random_hash,
            ratchet_ref,
            app,
            ext.as_ref(),
            out_slice,
        ) {
            Ok(n) => {

                unsafe {
                    *out_len = n;
                    *out_dest_hash = id.lxmf_delivery_hash();
                }
                RsHandheldStatus::Ok
            }
            Err(AnnounceError::OutputTooSmall | AnnounceError::AppDataTooLong) => {
                RsHandheldStatus::ErrCapacity
            }
            Err(_) => RsHandheldStatus::ErrInternal,
        }
    })
}

pub(super) fn fill_announce_event(
    payload: &[u8],
    dest: &[u8; DESTINATION_LENGTH],
    context_flag: bool,
    known: Option<&[u8; PUBLIC_KEY_LENGTH]>,
    stamp_cost_fp: Option<u16>,
    ev: &mut RsHandheldAnnounceEvent,
) -> RsHandheldStatus {
    let view = match AnnounceView::parse(payload, context_flag, RS_HANDHELD_ANNOUNCE_MAX_APP_DATA) {
        Ok(v) => v,
        Err(AnnounceError::AppDataTooLong) => return RsHandheldStatus::ErrCapacity,
        Err(_) => return RsHandheldStatus::ErrInvalidArg,
    };

    let mut scratch = [0u8; SIGNED_DATA_MAX];
    let identity_hash = match view.validate(dest, known, &mut scratch) {
        Ok(h) => h,
        Err(
            AnnounceError::DestinationHashMismatch
            | AnnounceError::SignatureInvalid
            | AnnounceError::InvalidPublicKey
            | AnnounceError::PublicKeyChanged,
        ) => return RsHandheldStatus::ErrCrypto,
        Err(_) => return RsHandheldStatus::ErrInternal,
    };
    ev.destination_hash = *dest;
    ev.identity_hash = identity_hash;
    ev.public_key = view.public_key;
    match view.ratchet {
        Some(r) => {
            ev.has_ratchet = 1;
            ev.ratchet = r;
        }
        None => {
            ev.has_ratchet = 0;
            ev.ratchet = [0u8; RATCHET_LEN];
        }
    }
    let stamp = stamp_cost_fp
        .map(|cost_fp| view.check_stamp(dest, cost_fp))
        .unwrap_or_default();
    let app_data = stamp.app_data(view.signed_app_data);
    ev.app_data = [0u8; RS_HANDHELD_ANNOUNCE_MAX_APP_DATA];
    ev.app_data[..app_data.len()].copy_from_slice(app_data);
    ev.app_data_len = app_data.len() as u32;
    RsHandheldStatus::Ok
}

#[unsafe(no_mangle)]
pub unsafe extern "C" fn rs_handheld_rns_announce_ingest(
    data: *const u8,
    data_len: usize,
    dest_hash: *const [u8; DESTINATION_LENGTH],
    context_flag: i32,
    known_public_key: *const [u8; PUBLIC_KEY_LENGTH],
    out_event: *mut RsHandheldAnnounceEvent,
) -> RsHandheldStatus {
    guard(|| {
        if data.is_null() || dest_hash.is_null() || out_event.is_null() {
            return RsHandheldStatus::ErrInvalidArg;
        }

        let data = unsafe { core::slice::from_raw_parts(data, data_len) };
        let dest = unsafe { &*dest_hash };
        let known = if known_public_key.is_null() {
            None
        } else {
            Some(unsafe { &*known_public_key })
        };
        let ev = unsafe { &mut *out_event };
        let policy = StampPolicy::DEFAULT;
        let stamp_cost_fp = policy
            .stamps_enabled
            .then(|| policy.interface_destination_cost_fp(None));
        fill_announce_event(data, dest, context_flag != 0, known, stamp_cost_fp, ev)
    })
}

pub(super) const RATCHET_PREP_UNCHANGED: i32 = 0;
pub(super) const RATCHET_PREP_PERSIST_METADATA: i32 = 1;
pub(super) const RATCHET_PREP_ROTATED: i32 = 2;
pub(super) const RATCHET_PREP_FULL_RING_PROTECTED: i32 = 3;

#[unsafe(no_mangle)]
#[allow(clippy::too_many_arguments)]
pub unsafe extern "C" fn rs_handheld_rns_ratchet_prepare(
    ctx: *mut RsHandheldRns,
    entropy: *const [u8; RATCHET_LEN],
    wall_secs: u64,
    uptime_ms: u64,
    out: *mut u8,
    out_cap: usize,
    out_len: *mut usize,
    out_action: *mut i32,
    out_current_pub: *mut [u8; RATCHET_LEN],
) -> RsHandheldStatus {
    guard(|| {
        if ctx.is_null()
            || entropy.is_null()
            || out.is_null()
            || out_len.is_null()
            || out_action.is_null()
            || out_current_pub.is_null()
        {
            return RsHandheldStatus::ErrInvalidArg;
        }
        let c = unsafe { &mut *ctx };
        let id = match &c.identity {
            Some(id) => id,
            None => return RsHandheldStatus::ErrNotReady,
        };
        c.pending_ratchet = None;
        if out_cap < SIGNATURE_LENGTH {
            return RsHandheldStatus::ErrCapacity;
        }
        let out = unsafe { core::slice::from_raw_parts_mut(out, out_cap) };
        let clock = RatchetClock::from_host(wall_secs, uptime_ms / 1000);
        let prepared = match c.ratchet_ring.prepare_rotation_into(
            unsafe { *entropy },
            clock,
            &mut out[..out_cap - SIGNATURE_LENGTH],
        ) {
            Ok(prepared) => prepared,
            Err(rns_lite_core::ratchet::RatchetError::OutputTooSmall) => {
                return RsHandheldStatus::ErrCapacity;
            }
            Err(_) => return RsHandheldStatus::ErrInternal,
        };

        let (action, blob_len, current) = match prepared {
            RatchetPreparation::Unchanged => (
                RATCHET_PREP_UNCHANGED,
                None,
                c.ratchet_ring.current_public_key(),
            ),
            RatchetPreparation::PersistMetadata { blob_len } => (
                RATCHET_PREP_PERSIST_METADATA,
                Some(blob_len),
                c.ratchet_ring.current_public_key(),
            ),
            RatchetPreparation::Rotated {
                blob_len,
                public_key,
            } => (RATCHET_PREP_ROTATED, Some(blob_len), Some(public_key)),
            RatchetPreparation::FullRingProtected => (
                RATCHET_PREP_FULL_RING_PROTECTED,
                None,
                c.ratchet_ring.current_public_key(),
            ),
        };
        let current = match current {
            Some(current) => current,
            None => return RsHandheldStatus::ErrInternal,
        };

        let total = if let Some(blob_len) = blob_len {
            let signature = id.sign(&out[..blob_len]);
            out[blob_len..blob_len + SIGNATURE_LENGTH].copy_from_slice(&signature);
            c.pending_ratchet = Some(rns_lite_core::wire::sha256(&out[..blob_len]));
            blob_len + SIGNATURE_LENGTH
        } else {
            0
        };
        unsafe {
            *out_len = total;
            *out_action = action;
            *out_current_pub = current;
        }
        RsHandheldStatus::Ok
    })
}

#[unsafe(no_mangle)]
pub unsafe extern "C" fn rs_handheld_rns_ratchet_commit(
    ctx: *mut RsHandheldRns,
    data: *const u8,
    data_len: usize,
    out_current_pub: *mut [u8; RATCHET_LEN],
) -> RsHandheldStatus {
    guard(|| {
        if ctx.is_null()
            || data.is_null()
            || data_len < SIGNATURE_LENGTH
            || out_current_pub.is_null()
        {
            return RsHandheldStatus::ErrInvalidArg;
        }
        let c = unsafe { &mut *ctx };
        let id = match &c.identity {
            Some(id) => id,
            None => return RsHandheldStatus::ErrNotReady,
        };
        let data = unsafe { core::slice::from_raw_parts(data, data_len) };
        let (blob, signature) = data.split_at(data_len - SIGNATURE_LENGTH);
        if id.sign(blob).as_slice() != signature {
            return RsHandheldStatus::ErrCrypto;
        }
        if c.pending_ratchet != Some(rns_lite_core::wire::sha256(blob)) {
            return RsHandheldStatus::ErrInvalidArg;
        }
        if c.ratchet_ring.commit_prepared_blob(blob).is_err() {
            return RsHandheldStatus::ErrInvalidArg;
        }
        c.pending_ratchet = None;
        let current = match c.ratchet_ring.current_public_key() {
            Some(current) => current,
            None => return RsHandheldStatus::ErrInternal,
        };
        unsafe { *out_current_pub = current };
        RsHandheldStatus::Ok
    })
}

#[unsafe(no_mangle)]
pub unsafe extern "C" fn rs_handheld_rns_ratchet_current(
    ctx: *const RsHandheldRns,
    out_pub: *mut [u8; RATCHET_LEN],
) -> RsHandheldStatus {
    guard(|| {
        if ctx.is_null() || out_pub.is_null() {
            return RsHandheldStatus::ErrInvalidArg;
        }

        match unsafe { &*ctx }.ratchet_ring.current_public_key() {
            Some(p) => {
                unsafe { *out_pub = p };
                RsHandheldStatus::Ok
            }
            None => RsHandheldStatus::ErrNotReady,
        }
    })
}

#[unsafe(no_mangle)]
pub unsafe extern "C" fn rs_handheld_rns_ratchet_export(
    ctx: *const RsHandheldRns,
    out: *mut u8,
    out_cap: usize,
    out_len: *mut usize,
) -> RsHandheldStatus {
    guard(|| {
        if ctx.is_null() || out.is_null() || out_len.is_null() {
            return RsHandheldStatus::ErrInvalidArg;
        }

        let c = unsafe { &*ctx };
        let id = match &c.identity {
            Some(id) => id,
            None => return RsHandheldStatus::ErrNotReady,
        };
        if out_cap < SIGNATURE_LENGTH {
            return RsHandheldStatus::ErrCapacity;
        }
        let out_slice = unsafe { core::slice::from_raw_parts_mut(out, out_cap) };
        let n = match c
            .ratchet_ring
            .serialize_into(&mut out_slice[..out_cap - SIGNATURE_LENGTH])
        {
            Ok(n) => n,
            Err(rns_lite_core::ratchet::RatchetError::OutputTooSmall) => {
                return RsHandheldStatus::ErrCapacity;
            }
            Err(_) => return RsHandheldStatus::ErrInternal,
        };
        let total = n + SIGNATURE_LENGTH;
        let sig = id.sign(&out_slice[..n]);
        out_slice[n..total].copy_from_slice(&sig);
        unsafe { *out_len = total };
        RsHandheldStatus::Ok
    })
}

#[unsafe(no_mangle)]
pub unsafe extern "C" fn rs_handheld_rns_ratchet_seed(
    ctx: *mut RsHandheldRns,
    data: *const u8,
    data_len: usize,
) -> RsHandheldStatus {
    guard(|| {
        if ctx.is_null() || data.is_null() || data_len < SIGNATURE_LENGTH {
            return RsHandheldStatus::ErrInvalidArg;
        }

        let c = unsafe { &mut *ctx };
        let id = match &c.identity {
            Some(id) => id,
            None => return RsHandheldStatus::ErrNotReady,
        };
        let data = unsafe { core::slice::from_raw_parts(data, data_len) };
        let (blob, sig) = data.split_at(data_len - SIGNATURE_LENGTH);
        if id.sign(blob) != sig {
            return RsHandheldStatus::ErrCrypto;
        }
        if c.ratchet_ring.load_persisted(blob).is_err() {
            return RsHandheldStatus::ErrInvalidArg;
        }
        c.pending_ratchet = None;
        RsHandheldStatus::Ok
    })
}

#[unsafe(no_mangle)]
pub unsafe extern "C" fn rs_handheld_rns_announce_state_export(
    ctx: *const RsHandheldRns,
    out: *mut u8,
    out_cap: usize,
    out_len: *mut usize,
) -> RsHandheldStatus {
    guard(|| {
        if ctx.is_null() || out.is_null() || out_len.is_null() {
            return RsHandheldStatus::ErrInvalidArg;
        }
        if out_cap < RS_HANDHELD_ANNOUNCE_STATE_BLOB_MAX {
            return RsHandheldStatus::ErrCapacity;
        }
        let c = unsafe { &*ctx };
        let id = match &c.identity {
            Some(id) => id,
            None => return RsHandheldStatus::ErrNotReady,
        };
        let out = unsafe { core::slice::from_raw_parts_mut(out, out_cap) };
        let n = match c.announce_wire.serialize_into(out) {
            Ok(n) => n,
            Err(_) => return RsHandheldStatus::ErrInternal,
        };
        let signature = id.sign(&out[..n]);
        out[n..n + SIGNATURE_LENGTH].copy_from_slice(&signature);
        unsafe { *out_len = n + SIGNATURE_LENGTH };
        RsHandheldStatus::Ok
    })
}

#[unsafe(no_mangle)]
pub unsafe extern "C" fn rs_handheld_rns_announce_state_seed(
    ctx: *mut RsHandheldRns,
    data: *const u8,
    data_len: usize,
) -> RsHandheldStatus {
    guard(|| {
        if ctx.is_null() || data.is_null() || data_len != RS_HANDHELD_ANNOUNCE_STATE_BLOB_MAX {
            return RsHandheldStatus::ErrInvalidArg;
        }
        let c = unsafe { &mut *ctx };
        let id = match &c.identity {
            Some(id) => id,
            None => return RsHandheldStatus::ErrNotReady,
        };
        let data = unsafe { core::slice::from_raw_parts(data, data_len) };
        let (blob, signature) = data.split_at(ANNOUNCE_WIRE_STATE_BLOB_LEN);
        if id.sign(blob).as_slice() != signature {
            return RsHandheldStatus::ErrCrypto;
        }
        let state = match AnnounceWireState::deserialize(blob) {
            Ok(state) => state,
            Err(_) => return RsHandheldStatus::ErrInvalidArg,
        };
        c.announce_wire = state;
        c.pending_announce_wire = None;
        RsHandheldStatus::Ok
    })
}

#[unsafe(no_mangle)]
#[allow(clippy::too_many_arguments)]
pub unsafe extern "C" fn rs_handheld_rns_announce_state_prepare(
    ctx: *mut RsHandheldRns,
    wall_secs: u64,
    out: *mut u8,
    out_cap: usize,
    out_len: *mut usize,
    out_wire_value: *mut u64,
    out_ready: *mut i32,
) -> RsHandheldStatus {
    guard(|| {
        if ctx.is_null()
            || out.is_null()
            || out_len.is_null()
            || out_wire_value.is_null()
            || out_ready.is_null()
        {
            return RsHandheldStatus::ErrInvalidArg;
        }
        if out_cap < RS_HANDHELD_ANNOUNCE_STATE_BLOB_MAX {
            return RsHandheldStatus::ErrCapacity;
        }
        let c = unsafe { &mut *ctx };
        let id = match &c.identity {
            Some(id) => id,
            None => return RsHandheldStatus::ErrNotReady,
        };
        c.pending_announce_wire = None;
        let candidate = match c.announce_wire.prepare_next(if wall_secs == 0 {
            None
        } else {
            Some(wall_secs)
        }) {
            Ok(Some(candidate)) => candidate,
            Ok(None) => {
                unsafe {
                    *out_len = 0;
                    *out_wire_value = c.announce_wire.last_value().unwrap_or(0);
                    *out_ready = 0;
                }
                return RsHandheldStatus::Ok;
            }
            Err(_) => return RsHandheldStatus::ErrCapacity,
        };
        let out = unsafe { core::slice::from_raw_parts_mut(out, out_cap) };
        let n = match candidate.serialize_into(out) {
            Ok(n) => n,
            Err(_) => return RsHandheldStatus::ErrInternal,
        };
        let signature = id.sign(&out[..n]);
        out[n..n + SIGNATURE_LENGTH].copy_from_slice(&signature);
        c.pending_announce_wire = Some(rns_lite_core::wire::sha256(&out[..n]));
        unsafe {
            *out_len = n + SIGNATURE_LENGTH;
            *out_wire_value = candidate.last_value().unwrap_or(0);
            *out_ready = 1;
        }
        RsHandheldStatus::Ok
    })
}

#[unsafe(no_mangle)]
pub unsafe extern "C" fn rs_handheld_rns_announce_state_commit(
    ctx: *mut RsHandheldRns,
    data: *const u8,
    data_len: usize,
    out_wire_value: *mut u64,
) -> RsHandheldStatus {
    guard(|| {
        if ctx.is_null()
            || data.is_null()
            || data_len != RS_HANDHELD_ANNOUNCE_STATE_BLOB_MAX
            || out_wire_value.is_null()
        {
            return RsHandheldStatus::ErrInvalidArg;
        }
        let c = unsafe { &mut *ctx };
        let id = match &c.identity {
            Some(id) => id,
            None => return RsHandheldStatus::ErrNotReady,
        };
        let data = unsafe { core::slice::from_raw_parts(data, data_len) };
        let (blob, signature) = data.split_at(ANNOUNCE_WIRE_STATE_BLOB_LEN);
        if id.sign(blob).as_slice() != signature {
            return RsHandheldStatus::ErrCrypto;
        }
        if c.pending_announce_wire != Some(rns_lite_core::wire::sha256(blob)) {
            return RsHandheldStatus::ErrInvalidArg;
        }
        let candidate = match AnnounceWireState::deserialize(blob) {
            Ok(candidate) => candidate,
            Err(_) => return RsHandheldStatus::ErrInvalidArg,
        };
        let value = match c.announce_wire.commit_prepared(candidate) {
            Ok(value) => value,
            Err(_) => return RsHandheldStatus::ErrInvalidArg,
        };
        c.pending_announce_wire = None;
        unsafe { *out_wire_value = value };
        RsHandheldStatus::Ok
    })
}

#[unsafe(no_mangle)]
pub unsafe extern "C" fn rs_handheld_rns_peer_ratchets_export(
    ctx: *const RsHandheldRns,
    out: *mut u8,
    out_cap: usize,
    out_len: *mut usize,
) -> RsHandheldStatus {
    guard(|| {
        if ctx.is_null() || out.is_null() || out_len.is_null() {
            return RsHandheldStatus::ErrInvalidArg;
        }
        let out = unsafe { core::slice::from_raw_parts_mut(out, out_cap) };
        let n = match unsafe { &*ctx }.peer_ratchets.serialize_into(out) {
            Ok(n) => n,
            Err(rns_lite_core::ratchet::RatchetError::OutputTooSmall) => {
                return RsHandheldStatus::ErrCapacity;
            }
            Err(_) => return RsHandheldStatus::ErrInternal,
        };
        unsafe { *out_len = n };
        RsHandheldStatus::Ok
    })
}

#[unsafe(no_mangle)]
pub unsafe extern "C" fn rs_handheld_rns_peer_ratchets_seed(
    ctx: *mut RsHandheldRns,
    data: *const u8,
    data_len: usize,
) -> RsHandheldStatus {
    guard(|| {
        if ctx.is_null() || data.is_null() {
            return RsHandheldStatus::ErrInvalidArg;
        }

        let data = unsafe { core::slice::from_raw_parts(data, data_len) };
        if unsafe { &mut *ctx }
            .peer_ratchets
            .load_persisted(data)
            .is_err()
        {
            return RsHandheldStatus::ErrInvalidArg;
        }
        RsHandheldStatus::Ok
    })
}

#[unsafe(no_mangle)]
pub unsafe extern "C" fn rs_handheld_rns_peer_ratchets_seed_at(
    ctx: *mut RsHandheldRns,
    data: *const u8,
    data_len: usize,
    wall_secs: u64,
    uptime_ms: u64,
    out_changed: *mut i32,
) -> RsHandheldStatus {
    guard(|| {
        if ctx.is_null() || data.is_null() || out_changed.is_null() {
            return RsHandheldStatus::ErrInvalidArg;
        }
        let data = unsafe { core::slice::from_raw_parts(data, data_len) };
        let table = &mut unsafe { &mut *ctx }.peer_ratchets;
        if table.load_persisted(data).is_err() {
            return RsHandheldStatus::ErrInvalidArg;
        }
        let changed =
            table.anchor_unknown_ages(RatchetClock::from_host(wall_secs, uptime_ms / 1000));
        unsafe { *out_changed = i32::from(changed) };
        RsHandheldStatus::Ok
    })
}

#[unsafe(no_mangle)]
pub unsafe extern "C" fn rs_handheld_rns_peer_ratchet_remember(
    ctx: *mut RsHandheldRns,
    destination_hash: *const [u8; DESTINATION_LENGTH],
    ratchet: *const [u8; RATCHET_LEN],
    wall_secs: u64,
    uptime_ms: u64,
    out_changed: *mut i32,
) -> RsHandheldStatus {
    guard(|| {
        if ctx.is_null() || destination_hash.is_null() || ratchet.is_null() || out_changed.is_null()
        {
            return RsHandheldStatus::ErrInvalidArg;
        }
        let changed = unsafe { &mut *ctx }.peer_ratchets.remember(
            unsafe { *destination_hash },
            unsafe { *ratchet },
            RatchetClock::from_host(wall_secs, uptime_ms / 1000),
        );
        unsafe { *out_changed = i32::from(changed) };
        RsHandheldStatus::Ok
    })
}
