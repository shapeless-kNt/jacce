use super::*;

pub const RS_HANDHELD_PROOF_MAX: usize = rns_lite_core::proof::PROOF_EXPLICIT_LEN;

#[unsafe(no_mangle)]
pub unsafe extern "C" fn rs_handheld_rns_link_packet_proof(
    seed: *const [u8; 32],
    packet_hash: *const [u8; 32],
    out: *mut u8,
    out_cap: usize,
    out_len: *mut usize,
) -> RsHandheldStatus {
    guard(|| {
        if seed.is_null() || packet_hash.is_null() || out.is_null() || out_len.is_null() {
            return RsHandheldStatus::ErrInvalidArg;
        }

        let result = unsafe {
            *out_len = 0;
            rns_proof::build_initiator_proof(
                &*seed,
                &*packet_hash,
                core::slice::from_raw_parts_mut(out, out_cap),
            )
        };
        match result {
            Ok(n) => {
                unsafe { *out_len = n };
                RsHandheldStatus::Ok
            }
            Err(ProofError::OutputTooSmall) => RsHandheldStatus::ErrCapacity,
        }
    })
}

#[unsafe(no_mangle)]
pub unsafe extern "C" fn rs_handheld_rns_proof_build(
    ctx: *const RsHandheldRns,
    packet_hash: *const [u8; 32],
    implicit: i32,
    out: *mut u8,
    out_cap: usize,
    out_len: *mut usize,
) -> RsHandheldStatus {
    guard(|| {
        if ctx.is_null() || packet_hash.is_null() || out.is_null() || out_len.is_null() {
            return RsHandheldStatus::ErrInvalidArg;
        }

        let id = match &unsafe { &*ctx }.identity {
            Some(id) => id,
            None => return RsHandheldStatus::ErrNotReady,
        };
        let out_slice = unsafe { core::slice::from_raw_parts_mut(out, out_cap) };
        match rns_proof::build_proof(id, unsafe { &*packet_hash }, implicit != 0, out_slice) {
            Ok(n) => {

                unsafe { *out_len = n };
                RsHandheldStatus::Ok
            }
            Err(ProofError::OutputTooSmall) => RsHandheldStatus::ErrCapacity,
        }
    })
}

#[unsafe(no_mangle)]
pub unsafe extern "C" fn rs_handheld_rns_proof_validate(
    prover_public_key: *const [u8; PUBLIC_KEY_LENGTH],
    packet_hash: *const [u8; 32],
    proof: *const u8,
    proof_len: usize,
    out_valid: *mut i32,
) -> RsHandheldStatus {
    guard(|| {
        if prover_public_key.is_null()
            || packet_hash.is_null()
            || proof.is_null()
            || out_valid.is_null()
        {
            return RsHandheldStatus::ErrInvalidArg;
        }

        let proof = unsafe { core::slice::from_raw_parts(proof, proof_len) };
        let valid = rns_proof::validate_proof(
            unsafe { &*prover_public_key },
            unsafe { &*packet_hash },
            proof,
        );
        unsafe { *out_valid = valid as i32 };
        RsHandheldStatus::Ok
    })
}

#[unsafe(no_mangle)]
pub unsafe extern "C" fn rs_handheld_rns_seen_message(
    ctx: *mut RsHandheldRns,
    message_id: *const [u8; 32],
    out_is_new: *mut i32,
) -> RsHandheldStatus {
    guard(|| {
        if ctx.is_null() || message_id.is_null() || out_is_new.is_null() {
            return RsHandheldStatus::ErrInvalidArg;
        }

        let is_new = unsafe { &mut *ctx }
            .seen
            .insert_if_new(unsafe { &*message_id });
        unsafe { *out_is_new = is_new as i32 };
        RsHandheldStatus::Ok
    })
}

#[unsafe(no_mangle)]
pub unsafe extern "C" fn rs_handheld_rns_has_seen_message(
    ctx: *const RsHandheldRns,
    message_id: *const [u8; 32],
    out_seen: *mut i32,
) -> RsHandheldStatus {
    guard(|| {
        if ctx.is_null() || message_id.is_null() || out_seen.is_null() {
            return RsHandheldStatus::ErrInvalidArg;
        }

        unsafe { *out_seen = (*ctx).seen.contains(&*message_id) as i32 };
        RsHandheldStatus::Ok
    })
}

#[unsafe(no_mangle)]
pub unsafe extern "C" fn rs_handheld_rns_seed_seen_message(
    ctx: *mut RsHandheldRns,
    message_id: *const [u8; 32],
) -> RsHandheldStatus {
    guard(|| {
        if ctx.is_null() || message_id.is_null() {
            return RsHandheldStatus::ErrInvalidArg;
        }

        let _ = unsafe { &mut *ctx }
            .seen
            .insert_if_new(unsafe { &*message_id });
        RsHandheldStatus::Ok
    })
}
