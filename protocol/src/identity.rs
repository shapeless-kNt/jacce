use super::*;

#[unsafe(no_mangle)]
pub unsafe extern "C" fn rs_handheld_rns_validate_identity(
    private_key: *const [u8; PRIVATE_KEY_LENGTH],
    out_identity_hash: *mut [u8; DESTINATION_LENGTH],
    out_public_key: *mut [u8; PUBLIC_KEY_LENGTH],
) -> RsHandheldStatus {
    guard(|| {
        if private_key.is_null() || out_identity_hash.is_null() {
            return RsHandheldStatus::ErrInvalidArg;
        }

        let id = LocalIdentity::from_private_key(unsafe { &*private_key });
        unsafe { *out_identity_hash = *id.identity_hash() };
        if !out_public_key.is_null() {
            unsafe { *out_public_key = *id.public_key() };
        }
        RsHandheldStatus::Ok
    })
}

#[unsafe(no_mangle)]
pub unsafe extern "C" fn rs_handheld_rns_create_identity(
    entropy: *const [u8; PRIVATE_KEY_LENGTH],
    out_private_key: *mut [u8; PRIVATE_KEY_LENGTH],
    out_identity_hash: *mut [u8; DESTINATION_LENGTH],
) -> RsHandheldStatus {
    guard(|| {
        if entropy.is_null() || out_private_key.is_null() || out_identity_hash.is_null() {
            return RsHandheldStatus::ErrInvalidArg;
        }

        let id = LocalIdentity::from_private_key(unsafe { &*entropy });
        unsafe {
            *out_private_key = *id.private_key();
            *out_identity_hash = *id.identity_hash();
        }
        RsHandheldStatus::Ok
    })
}

#[unsafe(no_mangle)]
pub unsafe extern "C" fn rs_handheld_rns_load_identity(
    ctx: *mut RsHandheldRns,
    private_key: *const [u8; PRIVATE_KEY_LENGTH],
) -> RsHandheldStatus {
    guard(|| {

        match (unsafe { ctx.as_mut() }, unsafe { private_key.as_ref() }) {
            (Some(ctx), Some(prv)) => {
                let id = LocalIdentity::from_private_key(prv);

                if let Some(mut node) = ctx.node {

                    let node = unsafe { node.as_mut() };
                    node.clear_own_destinations();
                    let _ = node.register_own_destination(id.lxmf_delivery_hash());
                }

                ctx.ratchet_ring = RatchetRing::new();
                ctx.peer_ratchets = PeerRatchets::new();
                ctx.announce_wire = AnnounceWireState::new();
                ctx.pending_ratchet = None;
                ctx.pending_announce_wire = None;
                ctx.own_path_request = None;
                ctx.voice_enabled = false;
                ctx.dest_stamp = None;
                ctx.identity = Some(id);
                RsHandheldStatus::Ok
            }
            _ => RsHandheldStatus::ErrInvalidArg,
        }
    })
}

#[unsafe(no_mangle)]
pub unsafe extern "C" fn rs_handheld_rns_identity_hash(
    ctx: *const RsHandheldRns,
    out: *mut [u8; DESTINATION_LENGTH],
) -> RsHandheldStatus {
    guard(|| {

        match (unsafe { ctx.as_ref() }, unsafe { out.as_mut() }) {
            (Some(ctx), Some(out)) => match &ctx.identity {
                Some(id) => {
                    *out = *id.identity_hash();
                    RsHandheldStatus::Ok
                }
                None => RsHandheldStatus::ErrNotReady,
            },
            _ => RsHandheldStatus::ErrInvalidArg,
        }
    })
}

#[unsafe(no_mangle)]
pub unsafe extern "C" fn rs_handheld_rns_destination_hash(
    ctx: *const RsHandheldRns,
    out: *mut [u8; DESTINATION_LENGTH],
) -> RsHandheldStatus {
    guard(|| {

        match (unsafe { ctx.as_ref() }, unsafe { out.as_mut() }) {
            (Some(ctx), Some(out)) => match &ctx.identity {
                Some(id) => {
                    *out = id.lxmf_delivery_hash();
                    RsHandheldStatus::Ok
                }
                None => RsHandheldStatus::ErrNotReady,
            },
            _ => RsHandheldStatus::ErrInvalidArg,
        }
    })
}

#[unsafe(no_mangle)]
pub unsafe extern "C" fn rs_handheld_rns_export_identity(
    ctx: *const RsHandheldRns,
    out: *mut [u8; PRIVATE_KEY_LENGTH],
) -> RsHandheldStatus {
    guard(|| {

        match (unsafe { ctx.as_ref() }, unsafe { out.as_mut() }) {
            (Some(ctx), Some(out)) => match &ctx.identity {
                Some(id) => {
                    *out = *id.private_key();
                    RsHandheldStatus::Ok
                }
                None => RsHandheldStatus::ErrNotReady,
            },
            _ => RsHandheldStatus::ErrInvalidArg,
        }
    })
}
