use super::*;

pub const RS_HANDHELD_LINK_REQUEST_LEN: usize = LINK_REQUEST_LEN;

pub const RS_HANDHELD_LINK_PROOF_LEN: usize = LINK_PROOF_LEN;

pub const RS_HANDHELD_LINK_KEY_LEN: usize = LINK_KEY_LENGTH;

const _: () = {
    assert!(RS_HANDHELD_LINK_REQUEST_LEN == 67);
    assert!(RS_HANDHELD_LINK_PROOF_LEN == 99);
    assert!(RS_HANDHELD_LINK_KEY_LEN == 64);
};

#[unsafe(no_mangle)]
pub unsafe extern "C" fn rs_handheld_rns_link_identify(
    ctx: *const RsHandheldRns,
    link_id: *const [u8; 16],
    out: *mut [u8; 128],
) -> RsHandheldStatus {
    guard(|| {
        if ctx.is_null() || link_id.is_null() || out.is_null() {
            return RsHandheldStatus::ErrInvalidArg;
        }

        let Some(identity) = &unsafe { &*ctx }.identity else {
            return RsHandheldStatus::ErrNotReady;
        };
        match rns_link::build_identification(identity, unsafe { &*link_id }, unsafe { &mut *out }) {
            Ok(_) => RsHandheldStatus::Ok,
            Err(_) => RsHandheldStatus::ErrInternal,
        }
    })
}

#[unsafe(no_mangle)]
pub unsafe extern "C" fn rs_handheld_rns_link_verify_identification(
    link_id: *const [u8; 16],
    data: *const u8,
    data_len: usize,
    out_public: *mut [u8; 64],
) -> RsHandheldStatus {
    guard(|| {
        if link_id.is_null() || data.is_null() || out_public.is_null() || data_len != 128 {
            return RsHandheldStatus::ErrInvalidArg;
        }

        let plaintext = unsafe { core::slice::from_raw_parts(data, data_len) };
        match rns_link::verify_identification(unsafe { &*link_id }, plaintext) {
            Some(public) => {

                unsafe { *out_public = public };
                RsHandheldStatus::Ok
            }
            None => RsHandheldStatus::ErrCrypto,
        }
    })
}

#[unsafe(no_mangle)]
pub unsafe extern "C" fn rs_handheld_rns_link_request_build(
    x25519_priv: *const [u8; 32],
    ed25519_seed: *const [u8; 32],
    mode: u8,
    mtu: u32,
    out: *mut u8,
    out_cap: usize,
    out_len: *mut usize,
) -> RsHandheldStatus {
    guard(|| {
        if x25519_priv.is_null() || ed25519_seed.is_null() || out.is_null() || out_len.is_null() {
            return RsHandheldStatus::ErrInvalidArg;
        }
        let signalling = match SignallingData::try_new(mode, mtu) {
            Ok(value) => value,
            Err(LinkError::UnsupportedMode) => return RsHandheldStatus::ErrUnsupported,
            Err(_) => return RsHandheldStatus::ErrInvalidArg,
        };

        let out_slice = unsafe { core::slice::from_raw_parts_mut(out, out_cap) };
        match rns_link::build_link_request(
            unsafe { &*x25519_priv },
            unsafe { &*ed25519_seed },
            signalling,
            out_slice,
        ) {
            Ok(n) => {
                unsafe { *out_len = n };
                RsHandheldStatus::Ok
            }
            Err(LinkError::OutputTooSmall) => RsHandheldStatus::ErrCapacity,
            Err(LinkError::UnsupportedMode) => RsHandheldStatus::ErrUnsupported,
            Err(_) => RsHandheldStatus::ErrInvalidArg,
        }
    })
}

#[unsafe(no_mangle)]
pub unsafe extern "C" fn rs_handheld_rns_link_request_parse(
    data: *const u8,
    data_len: usize,
    out_x25519_pub: *mut [u8; 32],
    out_ed25519_pub: *mut [u8; 32],
    out_mode: *mut u8,
    out_mtu: *mut u32,
) -> RsHandheldStatus {
    guard(|| {
        if data.is_null() || out_x25519_pub.is_null() {
            return RsHandheldStatus::ErrInvalidArg;
        }

        let data = unsafe { core::slice::from_raw_parts(data, data_len) };
        let view = match LinkRequestView::parse(data) {
            Ok(v) => v,
            Err(_) => return RsHandheldStatus::ErrInvalidArg,
        };
        if view.signalling.mode != rns_link::MODE_AES256_CBC {
            return RsHandheldStatus::ErrUnsupported;
        }

        unsafe {
            *out_x25519_pub = view.peer_x25519_pub;
            if !out_ed25519_pub.is_null() {
                *out_ed25519_pub = view.peer_ed25519_pub;
            }
            if !out_mode.is_null() {
                *out_mode = view.signalling.mode;
            }
            if !out_mtu.is_null() {
                *out_mtu = rns_lite_core::constants::MTU as u32;
            }
        }
        RsHandheldStatus::Ok
    })
}

#[unsafe(no_mangle)]
pub unsafe extern "C" fn rs_handheld_rns_link_id(
    dest_hash: *const [u8; DESTINATION_LENGTH],
    request: *const u8,
    request_len: usize,
    out_link_id: *mut [u8; DESTINATION_LENGTH],
) -> RsHandheldStatus {
    guard(|| {
        if dest_hash.is_null() || request.is_null() || out_link_id.is_null() {
            return RsHandheldStatus::ErrInvalidArg;
        }

        let request = unsafe { core::slice::from_raw_parts(request, request_len) };
        let id = rns_link::compute_link_id(unsafe { &*dest_hash }, request);
        unsafe { *out_link_id = id };
        RsHandheldStatus::Ok
    })
}

#[unsafe(no_mangle)]
#[allow(clippy::too_many_arguments)]
pub unsafe extern "C" fn rs_handheld_rns_link_proof_build(
    ctx: *const RsHandheldRns,
    responder_x25519_priv: *const [u8; 32],
    link_id: *const [u8; DESTINATION_LENGTH],
    mode: u8,
    mtu: u32,
    out: *mut u8,
    out_cap: usize,
    out_len: *mut usize,
) -> RsHandheldStatus {
    guard(|| {
        if ctx.is_null()
            || responder_x25519_priv.is_null()
            || link_id.is_null()
            || out.is_null()
            || out_len.is_null()
        {
            return RsHandheldStatus::ErrInvalidArg;
        }

        let id = match &unsafe { &*ctx }.identity {
            Some(id) => id,
            None => return RsHandheldStatus::ErrNotReady,
        };
        let signalling = match SignallingData::try_new(mode, mtu) {
            Ok(value) => value,
            Err(LinkError::UnsupportedMode) => return RsHandheldStatus::ErrUnsupported,
            Err(_) => return RsHandheldStatus::ErrInvalidArg,
        };

        let out_slice = unsafe { core::slice::from_raw_parts_mut(out, out_cap) };
        match rns_link::build_link_proof(
            id,
            unsafe { &*responder_x25519_priv },
            unsafe { &*link_id },
            signalling,
            out_slice,
        ) {
            Ok(n) => {
                unsafe { *out_len = n };
                RsHandheldStatus::Ok
            }
            Err(LinkError::OutputTooSmall) => RsHandheldStatus::ErrCapacity,
            Err(LinkError::UnsupportedMode) => RsHandheldStatus::ErrUnsupported,
            Err(_) => RsHandheldStatus::ErrInvalidArg,
        }
    })
}

#[unsafe(no_mangle)]
pub unsafe extern "C" fn rs_handheld_rns_link_proof_validate(
    identity_public_key: *const [u8; PUBLIC_KEY_LENGTH],
    link_id: *const [u8; DESTINATION_LENGTH],
    proof: *const u8,
    proof_len: usize,
    out_responder_x25519_pub: *mut [u8; 32],
    out_valid: *mut i32,
) -> RsHandheldStatus {
    guard(|| {
        if identity_public_key.is_null()
            || link_id.is_null()
            || proof.is_null()
            || out_valid.is_null()
        {
            return RsHandheldStatus::ErrInvalidArg;
        }

        let proof = unsafe { core::slice::from_raw_parts(proof, proof_len) };
        let view = match LinkProofView::parse(proof) {
            Ok(v) => v,
            Err(_) => {

                unsafe { *out_valid = 0 };
                return RsHandheldStatus::Ok;
            }
        };
        let valid = view.signalling.mode == rns_link::MODE_AES256_CBC
            && view.signalling.effective_mtu() == Ok(rns_lite_core::constants::MTU as u32)
            && view.validate(unsafe { &*identity_public_key }, unsafe { &*link_id });
        unsafe {
            *out_valid = valid as i32;
            if valid && !out_responder_x25519_pub.is_null() {
                *out_responder_x25519_pub = view.responder_x25519_pub;
            }
        }
        RsHandheldStatus::Ok
    })
}

#[unsafe(no_mangle)]
pub unsafe extern "C" fn rs_handheld_rns_link_derive(
    my_x25519_priv: *const [u8; 32],
    peer_x25519_pub: *const [u8; 32],
    link_id: *const [u8; DESTINATION_LENGTH],
    out_key: *mut [u8; LINK_KEY_LENGTH],
) -> RsHandheldStatus {
    guard(|| {
        if my_x25519_priv.is_null()
            || peer_x25519_pub.is_null()
            || link_id.is_null()
            || out_key.is_null()
        {
            return RsHandheldStatus::ErrInvalidArg;
        }

        let Ok(keys) = LinkKeys::derive(
            unsafe { &*my_x25519_priv },
            unsafe { &*peer_x25519_pub },
            unsafe { &*link_id },
        ) else {
            return RsHandheldStatus::ErrCrypto;
        };
        unsafe { *out_key = *keys.combined() };
        RsHandheldStatus::Ok
    })
}

#[unsafe(no_mangle)]
#[allow(clippy::too_many_arguments)]
pub unsafe extern "C" fn rs_handheld_rns_link_encrypt(
    key: *const [u8; LINK_KEY_LENGTH],
    pt: *const u8,
    pt_len: usize,
    iv: *const [u8; 16],
    out: *mut u8,
    out_cap: usize,
    out_len: *mut usize,
) -> RsHandheldStatus {
    guard(|| {
        if key.is_null() || iv.is_null() || out.is_null() || out_len.is_null() {
            return RsHandheldStatus::ErrInvalidArg;
        }
        if pt.is_null() && pt_len != 0 {
            return RsHandheldStatus::ErrInvalidArg;
        }

        let plaintext = if pt_len == 0 {
            &[][..]
        } else {
            unsafe { core::slice::from_raw_parts(pt, pt_len) }
        };
        let out_slice = unsafe { core::slice::from_raw_parts_mut(out, out_cap) };
        let keys = LinkKeys::from_combined(unsafe { &*key });
        match rns_link::link_encrypt(&keys, plaintext, unsafe { &*iv }, out_slice) {
            Ok(n) => {
                unsafe { *out_len = n };
                RsHandheldStatus::Ok
            }
            Err(rns_lite_core::crypto::CryptoError::PlaintextTooLong)
            | Err(rns_lite_core::crypto::CryptoError::OutputTooSmall) => {
                RsHandheldStatus::ErrCapacity
            }
            Err(_) => RsHandheldStatus::ErrCrypto,
        }
    })
}

#[unsafe(no_mangle)]
pub unsafe extern "C" fn rs_handheld_rns_link_decrypt(
    key: *const [u8; LINK_KEY_LENGTH],
    data: *const u8,
    data_len: usize,
    out: *mut u8,
    out_cap: usize,
    out_len: *mut usize,
) -> RsHandheldStatus {
    guard(|| {
        if key.is_null() || data.is_null() || out.is_null() || out_len.is_null() {
            return RsHandheldStatus::ErrInvalidArg;
        }

        let data = unsafe { core::slice::from_raw_parts(data, data_len) };
        let out_slice = unsafe { core::slice::from_raw_parts_mut(out, out_cap) };
        let keys = LinkKeys::from_combined(unsafe { &*key });
        match rns_link::link_decrypt(&keys, data, out_slice) {
            Ok(n) => {
                unsafe { *out_len = n };
                RsHandheldStatus::Ok
            }
            Err(rns_lite_core::crypto::CryptoError::OutputTooSmall) => {
                RsHandheldStatus::ErrCapacity
            }
            Err(_) => RsHandheldStatus::ErrCrypto,
        }
    })
}

#[cfg(test)]
mod identification_tests {
    use super::*;
    #[test]
    fn identification_ffi_commits_only_a_verified_peer() {
        let identity = LocalIdentity::from_private_key(&[0x53; 64]);
        let mut data = [0; 128];
        rns_link::build_identification(&identity, &[0x41; 16], &mut data).unwrap();
        let mut public = [0xa5; 64];

        unsafe {
            assert_eq!(
                rs_handheld_rns_link_verify_identification(
                    core::ptr::null(),
                    data.as_ptr(),
                    128,
                    &mut public
                ),
                RsHandheldStatus::ErrInvalidArg
            );
            assert_eq!(
                rs_handheld_rns_link_verify_identification(
                    &[0x41; 16],
                    data.as_ptr(),
                    127,
                    &mut public
                ),
                RsHandheldStatus::ErrInvalidArg
            );
            assert_eq!(
                rs_handheld_rns_link_verify_identification(
                    &[0x42; 16],
                    data.as_ptr(),
                    128,
                    &mut public
                ),
                RsHandheldStatus::ErrCrypto
            );
            assert_eq!(public, [0xa5; 64]);
            assert_eq!(
                rs_handheld_rns_link_verify_identification(
                    &[0x41; 16],
                    data.as_ptr(),
                    128,
                    &mut public
                ),
                RsHandheldStatus::Ok
            );
            assert_eq!(&public, identity.public_key());
            data[127] ^= 1;
            public.fill(0xa5);
            assert_eq!(
                rs_handheld_rns_link_verify_identification(
                    &[0x41; 16],
                    data.as_ptr(),
                    128,
                    &mut public
                ),
                RsHandheldStatus::ErrCrypto
            );
            assert_eq!(public, [0xa5; 64]);
        }
    }
}
