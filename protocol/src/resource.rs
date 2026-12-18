use super::*;

pub const RS_HANDHELD_LINK_MDU: usize = LINK_MDU;

pub const RS_HANDHELD_RESOURCE_SDU: usize = rns_resource::SDU;

pub const RS_HANDHELD_RESOURCE_MAX_PARTS: usize = rns_resource::MAX_PARTS;

pub const RS_HANDHELD_RESOURCE_TRANSFER_MAX: usize = rns_resource::TRANSFER_MAX;

pub const RS_HANDHELD_RESOURCE_DATA_MAX: usize = rns_resource::DATA_MAX;

pub const RS_HANDHELD_RESOURCE_ADV_MAX: usize = rns_resource::ADV_PACKED_MAX;

pub const RS_HANDHELD_RESOURCE_REQUEST_MAX: usize = rns_resource::REQUEST_MAX;

pub const RS_HANDHELD_RESOURCE_PROOF_LEN: usize = rns_resource::PROOF_LEN;

pub const RS_HANDHELD_RESOURCE_RANDOM_HASH_LEN: usize = rns_resource::RANDOM_HASH_SIZE;

const _: () = {
    assert!(RS_HANDHELD_LINK_MDU == 431);
    assert!(RS_HANDHELD_RESOURCE_SDU == 464);
    assert!(RS_HANDHELD_RESOURCE_MAX_PARTS == 8);
    assert!(RS_HANDHELD_RESOURCE_TRANSFER_MAX == 3712);
    assert!(RS_HANDHELD_RESOURCE_DATA_MAX == 3659);
    assert!(RS_HANDHELD_RESOURCE_ADV_MAX == 192);
    assert!(RS_HANDHELD_RESOURCE_REQUEST_MAX == 65);
    assert!(RS_HANDHELD_RESOURCE_PROOF_LEN == 64);
    assert!(RS_HANDHELD_RESOURCE_RANDOM_HASH_LEN == 4);
};

pub(super) fn resource_status(e: ResourceError) -> RsHandheldStatus {
    match e {
        ResourceError::TooLarge | ResourceError::OutputTooSmall => RsHandheldStatus::ErrCapacity,
        ResourceError::MapHashCollision => RsHandheldStatus::ErrRetry,
        ResourceError::CompressedUnsupported
        | ResourceError::SplitUnsupported
        | ResourceError::MetadataUnsupported
        | ResourceError::RequestResponseUnsupported
        | ResourceError::EncryptionRequired => RsHandheldStatus::ErrUnsupported,
        ResourceError::InvalidAdvertisement | ResourceError::InvalidRequest => {
            RsHandheldStatus::ErrInvalidArg
        }
        ResourceError::Incomplete | ResourceError::InvalidState => RsHandheldStatus::ErrNotReady,
        ResourceError::HashMismatch | ResourceError::Corrupt | ResourceError::Crypto(_) => {
            RsHandheldStatus::ErrCrypto
        }
    }
}

#[unsafe(no_mangle)]
#[allow(clippy::too_many_arguments)]
pub unsafe extern "C" fn rs_handheld_rns_resource_advertise_build(
    ctx: *mut RsHandheldRns,
    key: *const [u8; LINK_KEY_LENGTH],
    data: *const u8,
    data_len: usize,
    random_hash: *const [u8; RS_HANDHELD_RESOURCE_RANDOM_HASH_LEN],
    iv: *const [u8; 16],
    out_adv: *mut u8,
    out_adv_cap: usize,
    out_adv_len: *mut usize,
    out_num_parts: *mut u32,
    out_resource_hash: *mut [u8; 32],
) -> RsHandheldStatus {
    guard(|| {
        if ctx.is_null()
            || key.is_null()
            || random_hash.is_null()
            || iv.is_null()
            || out_adv.is_null()
            || out_adv_len.is_null()
            || out_num_parts.is_null()
        {
            return RsHandheldStatus::ErrInvalidArg;
        }
        if data.is_null() && data_len != 0 {
            return RsHandheldStatus::ErrInvalidArg;
        }

        if unsafe { &*ctx }.resource_generations[0] == u32::MAX {
            return RsHandheldStatus::ErrCapacity;
        }

        let data = if data_len == 0 {
            &[][..]
        } else {
            unsafe { core::slice::from_raw_parts(data, data_len) }
        };
        let keys = LinkKeys::from_combined(unsafe { &*key });

        let mut out = match box_zeroed::<OutboundResource>() {
            Some(b) => b,
            None => return RsHandheldStatus::ErrInternal,
        };
        if let Err(e) = out.build_into(data, &keys, unsafe { &*random_hash }, unsafe { &*iv }) {
            return resource_status(e);
        }
        let adv_slice = unsafe { core::slice::from_raw_parts_mut(out_adv, out_adv_cap) };
        let n = match out.advertisement().pack(adv_slice) {
            Ok(n) => n,
            Err(e) => return resource_status(e),
        };

        unsafe {
            *out_adv_len = n;
            *out_num_parts = out.num_parts() as u32;
            if !out_resource_hash.is_null() {
                *out_resource_hash = *out.resource_hash();
            }
        }

        let ctx = unsafe { &mut *ctx };
        ctx.resource_generations[0] += 1;
        ctx.resource_out = Some(out);
        RsHandheldStatus::Ok
    })
}

#[unsafe(no_mangle)]
pub unsafe extern "C" fn rs_handheld_rns_resource_part_emit(
    ctx: *const RsHandheldRns,
    index: u32,
    out: *mut u8,
    out_cap: usize,
    out_len: *mut usize,
) -> RsHandheldStatus {
    guard(|| {
        if ctx.is_null() || out.is_null() || out_len.is_null() {
            return RsHandheldStatus::ErrInvalidArg;
        }

        let res = match &unsafe { &*ctx }.resource_out {
            Some(r) => r,
            None => return RsHandheldStatus::ErrNotReady,
        };
        let part = match res.part(index as usize) {
            Some(p) => p,
            None => return RsHandheldStatus::ErrInvalidArg,
        };
        if part.len() > out_cap {
            return RsHandheldStatus::ErrCapacity;
        }

        let dst = unsafe { core::slice::from_raw_parts_mut(out, part.len()) };
        dst.copy_from_slice(part);
        unsafe { *out_len = part.len() };
        RsHandheldStatus::Ok
    })
}

#[unsafe(no_mangle)]
pub unsafe extern "C" fn rs_handheld_rns_resource_request_serve(
    ctx: *const RsHandheldRns,
    req: *const u8,
    req_len: usize,
    out_indices: *mut u32,
    out_count: *mut u32,
) -> RsHandheldStatus {
    guard(|| {
        if ctx.is_null() || req.is_null() || out_indices.is_null() || out_count.is_null() {
            return RsHandheldStatus::ErrInvalidArg;
        }

        let res = match &unsafe { &*ctx }.resource_out {
            Some(r) => r,
            None => return RsHandheldStatus::ErrNotReady,
        };

        let req = unsafe { core::slice::from_raw_parts(req, req_len) };
        let view = match PartRequestView::parse(req) {
            Ok(v) => v,
            Err(e) => return resource_status(e),
        };
        let (indices, count) = res.requested_parts(&view);
        let dst =
            unsafe { core::slice::from_raw_parts_mut(out_indices, RS_HANDHELD_RESOURCE_MAX_PARTS) };
        for (d, &i) in dst.iter_mut().zip(indices.iter()).take(count) {
            *d = i as u32;
        }
        unsafe { *out_count = count as u32 };
        RsHandheldStatus::Ok
    })
}

#[unsafe(no_mangle)]
pub unsafe extern "C" fn rs_handheld_rns_resource_proof_validate(
    ctx: *const RsHandheldRns,
    proof: *const u8,
    proof_len: usize,
    out_valid: *mut i32,
) -> RsHandheldStatus {
    guard(|| {
        if ctx.is_null() || proof.is_null() || out_valid.is_null() {
            return RsHandheldStatus::ErrInvalidArg;
        }

        let res = match &unsafe { &*ctx }.resource_out {
            Some(r) => r,
            None => return RsHandheldStatus::ErrNotReady,
        };

        let proof = unsafe { core::slice::from_raw_parts(proof, proof_len) };
        unsafe { *out_valid = res.validate_proof(proof) as i32 };
        RsHandheldStatus::Ok
    })
}

#[unsafe(no_mangle)]
pub unsafe extern "C" fn rs_handheld_rns_resource_outbound_close(
    ctx: *mut RsHandheldRns,
) -> RsHandheldStatus {
    guard(|| {
        if ctx.is_null() {
            return RsHandheldStatus::ErrInvalidArg;
        }

        unsafe { &mut *ctx }.resource_out = None;
        RsHandheldStatus::Ok
    })
}

#[unsafe(no_mangle)]
pub unsafe extern "C" fn rs_handheld_rns_resource_advertisement_hash(
    adv: *const u8,
    adv_len: usize,
    out_resource_hash: *mut [u8; 32],
) -> RsHandheldStatus {
    guard(|| {
        if adv.is_null() || out_resource_hash.is_null() {
            return RsHandheldStatus::ErrInvalidArg;
        }

        let bytes = unsafe { core::slice::from_raw_parts(adv, adv_len) };
        match ResourceAdv::rejection_hash(bytes) {
            Ok(hash) => {

                unsafe { *out_resource_hash = hash };
                RsHandheldStatus::Ok
            }
            Err(e) => resource_status(e),
        }
    })
}

#[unsafe(no_mangle)]
pub unsafe extern "C" fn rs_handheld_rns_resource_response_id(
    adv: *const u8,
    length: usize,
    out_id: *mut [u8; 16],
) -> RsHandheldStatus {
    guard(|| {
        if adv.is_null() || out_id.is_null() || length > LINK_MDU {
            return RsHandheldStatus::ErrInvalidArg;
        }

        let data = unsafe { core::slice::from_raw_parts(adv, length) };
        let Ok(id) = ResourceAdv::response_id(data) else {
            return RsHandheldStatus::ErrInvalidArg;
        };

        unsafe {
            *out_id = id;
        }
        RsHandheldStatus::Ok
    })
}

#[unsafe(no_mangle)]
pub unsafe extern "C" fn rs_handheld_rns_resource_advertise_accept(
    ctx: *mut RsHandheldRns,
    adv: *const u8,
    adv_len: usize,
    out_num_parts: *mut u32,
    out_transfer_size: *mut u32,
    out_data_size: *mut u32,
    out_resource_hash: *mut [u8; 32],
) -> RsHandheldStatus {

    unsafe {
        accept_resource(
            ctx,
            adv,
            adv_len,
            out_num_parts,
            out_transfer_size,
            out_data_size,
            out_resource_hash,
            None,
        )
    }
}

#[unsafe(no_mangle)]
#[allow(clippy::too_many_arguments)]
pub unsafe extern "C" fn rs_handheld_rns_resource_response_accept(
    ctx: *mut RsHandheldRns,
    adv: *const u8,
    adv_len: usize,
    out_num_parts: *mut u32,
    out_transfer_size: *mut u32,
    out_data_size: *mut u32,
    out_resource_hash: *mut [u8; 32],
    expected_request_id: *const [u8; 16],
) -> RsHandheldStatus {
    if expected_request_id.is_null() {
        return RsHandheldStatus::ErrInvalidArg;
    }

    unsafe {
        accept_resource(
            ctx,
            adv,
            adv_len,
            out_num_parts,
            out_transfer_size,
            out_data_size,
            out_resource_hash,
            Some(&*expected_request_id),
        )
    }
}

#[allow(clippy::too_many_arguments)]
unsafe fn accept_resource(
    ctx: *mut RsHandheldRns,
    adv: *const u8,
    adv_len: usize,
    out_num_parts: *mut u32,
    out_transfer_size: *mut u32,
    out_data_size: *mut u32,
    out_resource_hash: *mut [u8; 32],
    expected_request_id: Option<&[u8; 16]>,
) -> RsHandheldStatus {
    guard(|| {
        if ctx.is_null()
            || adv.is_null()
            || out_num_parts.is_null()
            || out_transfer_size.is_null()
            || out_data_size.is_null()
        {
            return RsHandheldStatus::ErrInvalidArg;
        }

        if unsafe { &*ctx }.resource_generations[1] == u32::MAX {
            return RsHandheldStatus::ErrCapacity;
        }

        let adv = unsafe { core::slice::from_raw_parts(adv, adv_len) };
        let parsed = match ResourceAdv::parse(adv) {
            Ok(a) => a,
            Err(e) => return resource_status(e),
        };

        let mut inbound = match box_zeroed::<InboundResource>() {
            Some(b) => b,
            None => return RsHandheldStatus::ErrInternal,
        };
        let accepted = match expected_request_id {
            Some(id) => inbound.from_response_into(&parsed, id),
            None => inbound.from_advertisement_into(&parsed),
        };
        if let Err(e) = accepted {
            return resource_status(e);
        }

        unsafe {
            *out_num_parts = inbound.num_parts() as u32;
            *out_transfer_size = parsed.transfer_size;
            *out_data_size = parsed.data_size;
            if !out_resource_hash.is_null() {
                *out_resource_hash = *inbound.resource_hash();
            }
        }

        let ctx = unsafe { &mut *ctx };
        ctx.resource_generations[1] += 1;
        ctx.resource_in = Some(inbound);
        RsHandheldStatus::Ok
    })
}

#[unsafe(no_mangle)]
pub unsafe extern "C" fn rs_handheld_rns_resource_part_ingest(
    ctx: *mut RsHandheldRns,
    part: *const u8,
    part_len: usize,
    out_new: *mut i32,
    out_complete: *mut i32,
) -> RsHandheldStatus {
    guard(|| {
        if ctx.is_null() || part.is_null() || out_new.is_null() || out_complete.is_null() {
            return RsHandheldStatus::ErrInvalidArg;
        }

        let res = match &mut unsafe { &mut *ctx }.resource_in {
            Some(r) => r,
            None => return RsHandheldStatus::ErrNotReady,
        };

        let part = unsafe { core::slice::from_raw_parts(part, part_len) };
        if !res.matches_part(part) {
            return RsHandheldStatus::ErrInvalidArg;
        }
        let is_new = res.receive_part(part);
        unsafe {
            *out_new = is_new as i32;
            *out_complete = res.is_complete() as i32;
        }
        RsHandheldStatus::Ok
    })
}

#[unsafe(no_mangle)]
pub unsafe extern "C" fn rs_handheld_rns_resource_request_build(
    ctx: *const RsHandheldRns,
    out: *mut u8,
    out_cap: usize,
    out_len: *mut usize,
) -> RsHandheldStatus {
    guard(|| {
        if ctx.is_null() || out.is_null() || out_len.is_null() {
            return RsHandheldStatus::ErrInvalidArg;
        }

        let res = match &unsafe { &*ctx }.resource_in {
            Some(r) => r,
            None => return RsHandheldStatus::ErrNotReady,
        };

        let out_slice = unsafe { core::slice::from_raw_parts_mut(out, out_cap) };
        match res.build_part_request(out_slice) {
            Ok(n) => {
                unsafe { *out_len = n };
                RsHandheldStatus::Ok
            }
            Err(e) => resource_status(e),
        }
    })
}

#[unsafe(no_mangle)]
pub unsafe extern "C" fn rs_handheld_rns_resource_window_grow(
    ctx: *mut RsHandheldRns,
    bytes: u32,
    elapsed_ms: u32,
) -> RsHandheldStatus {
    guard(|| {
        if ctx.is_null() {
            return RsHandheldStatus::ErrInvalidArg;
        }

        match &mut unsafe { &mut *ctx }.resource_in {
            Some(r) => {
                r.window.grow();
                r.window
                    .on_window_drained(bytes as usize, u64::from(elapsed_ms));
                RsHandheldStatus::Ok
            }
            None => RsHandheldStatus::ErrNotReady,
        }
    })
}

#[unsafe(no_mangle)]
pub unsafe extern "C" fn rs_handheld_rns_resource_window_shrink(
    ctx: *mut RsHandheldRns,
) -> RsHandheldStatus {
    guard(|| {
        if ctx.is_null() {
            return RsHandheldStatus::ErrInvalidArg;
        }

        match &mut unsafe { &mut *ctx }.resource_in {
            Some(r) => {
                r.window.shrink();
                RsHandheldStatus::Ok
            }
            None => RsHandheldStatus::ErrNotReady,
        }
    })
}

#[unsafe(no_mangle)]
pub unsafe extern "C" fn rs_handheld_rns_resource_assemble(
    ctx: *mut RsHandheldRns,
    key: *const [u8; LINK_KEY_LENGTH],
    out: *mut u8,
    out_cap: usize,
    out_len: *mut usize,
) -> RsHandheldStatus {
    guard(|| {
        if ctx.is_null() || key.is_null() || out.is_null() || out_len.is_null() {
            return RsHandheldStatus::ErrInvalidArg;
        }

        let res = match &mut unsafe { &mut *ctx }.resource_in {
            Some(r) => r,
            None => return RsHandheldStatus::ErrNotReady,
        };

        let padded = (res.data_size() + rns_resource::RANDOM_HASH_SIZE) / 16 * 16 + 16;
        let max_data = padded - 1 - rns_resource::RANDOM_HASH_SIZE;
        if out_cap < max_data {
            return RsHandheldStatus::ErrCapacity;
        }
        let n = match res.data() {
            Some(data) => data.len(),
            None => {
                let keys = LinkKeys::from_combined(unsafe { &*key });
                match res.assemble(&keys) {
                    Ok(n) => n,
                    Err(e) => return resource_status(e),
                }
            }
        };
        let data = res.data().expect("assembled resource has data");

        let dst = unsafe { core::slice::from_raw_parts_mut(out, n) };
        dst.copy_from_slice(data);
        unsafe { *out_len = n };
        RsHandheldStatus::Ok
    })
}

#[unsafe(no_mangle)]
pub unsafe extern "C" fn rs_handheld_rns_resource_proof_build(
    ctx: *const RsHandheldRns,
    out: *mut u8,
    out_cap: usize,
    out_len: *mut usize,
) -> RsHandheldStatus {
    guard(|| {
        if ctx.is_null() || out.is_null() || out_len.is_null() {
            return RsHandheldStatus::ErrInvalidArg;
        }

        let res = match &unsafe { &*ctx }.resource_in {
            Some(r) => r,
            None => return RsHandheldStatus::ErrNotReady,
        };

        let out_slice = unsafe { core::slice::from_raw_parts_mut(out, out_cap) };
        match res.build_proof(out_slice) {
            Ok(n) => {
                unsafe { *out_len = n };
                RsHandheldStatus::Ok
            }
            Err(e) => resource_status(e),
        }
    })
}

#[unsafe(no_mangle)]
pub unsafe extern "C" fn rs_handheld_rns_resource_inbound_close(
    ctx: *mut RsHandheldRns,
) -> RsHandheldStatus {
    guard(|| {
        if ctx.is_null() {
            return RsHandheldStatus::ErrInvalidArg;
        }

        unsafe { &mut *ctx }.resource_in = None;
        RsHandheldStatus::Ok
    })
}
