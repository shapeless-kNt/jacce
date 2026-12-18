use super::*;

#[cfg(test)]
#[path = "incoming_view_tests.rs"]
mod incoming_view_tests;

pub const RS_HANDHELD_LXMF_TITLE_MAX: usize = lxmf_lite_core::lxmf::MAX_LXMF_PAYLOAD;
pub const RS_HANDHELD_LXMF_CONTENT_MAX: usize = lxmf_lite_core::lxmf::MAX_LXMF_PAYLOAD;
pub const RS_HANDHELD_LXMF_BASE_KEY_HINT: u8 = 0xff;
const _: () =
    assert!(rns_lite_core::ratchet::RATCHET_RING_MAX < RS_HANDHELD_LXMF_BASE_KEY_HINT as usize);

#[repr(C)]
pub struct RsHandheldLxmfMessage {
    pub message_id: [u8; 32],
    pub source_hash: [u8; DESTINATION_LENGTH],
    pub timestamp: f64,
    pub title_len: u32,
    pub title: [u8; RS_HANDHELD_LXMF_TITLE_MAX],
    pub content_len: u32,
    pub content: [u8; RS_HANDHELD_LXMF_CONTENT_MAX],

    pub is_reaction: u8,
}

pub(super) fn fill_lxmf_message(
    view: LxmfView<'_>,
    message: &mut RsHandheldLxmfMessage,
) -> RsHandheldStatus {
    if view.title.len() > RS_HANDHELD_LXMF_TITLE_MAX
        || view.content.len() > RS_HANDHELD_LXMF_CONTENT_MAX
    {
        return RsHandheldStatus::ErrCapacity;
    }
    message.message_id = view.message_id;
    message.source_hash = view.source_hash;
    message.timestamp = view.timestamp;
    message.title = [0u8; RS_HANDHELD_LXMF_TITLE_MAX];
    message.title[..view.title.len()].copy_from_slice(view.title);
    message.title_len = view.title.len() as u32;
    message.content = [0u8; RS_HANDHELD_LXMF_CONTENT_MAX];
    message.content[..view.content.len()].copy_from_slice(view.content);
    message.content_len = view.content.len() as u32;
    message.is_reaction = lxmf_is_reaction(view.fields) as u8;
    RsHandheldStatus::Ok
}

pub(super) fn lxmf_is_reaction(fields: &[u8]) -> bool {
    use lxmf_lite_core::lxmf::{field_value, map_bytes_value, value_as_bytes};
    const FIELD_REACTION: u8 = 0x40;
    const FIELD_CUSTOM_TYPE: u8 = 0xFB;
    const FIELD_CUSTOM_DATA: u8 = 0xFC;
    if field_value(fields, FIELD_REACTION).is_some() {
        return true;
    }
    let Some(custom_type) = field_value(fields, FIELD_CUSTOM_TYPE).and_then(value_as_bytes) else {
        return false;
    };
    if custom_type == b"ratspeak.reaction" {
        return true;
    }
    if custom_type != b"ratspeak.chat.v1" && custom_type != b"ratspeak.chat.v2" {
        return false;
    }
    field_value(fields, FIELD_CUSTOM_DATA)
        .and_then(value_as_bytes)
        .and_then(|data| map_bytes_value(data, b"kind"))
        .and_then(value_as_bytes)
        .is_some_and(|kind| kind == b"reaction")
}

const _: () = {
    assert!(RS_HANDHELD_LXMF_TITLE_MAX == 303 && RS_HANDHELD_LXMF_CONTENT_MAX == 303);
    assert!(core::mem::offset_of!(RsHandheldLxmfMessage, timestamp) == 48);
};

#[unsafe(no_mangle)]
#[allow(clippy::too_many_arguments)]
pub unsafe extern "C" fn rs_handheld_rns_lxmf_build(
    ctx: *const RsHandheldRns,
    recipient_public_key: *const [u8; PUBLIC_KEY_LENGTH],
    timestamp: f64,
    wall_secs: u64,
    uptime_ms: u64,
    title: *const u8,
    title_len: usize,
    content: *const u8,
    content_len: usize,
    ephemeral_priv: *const [u8; 32],
    iv: *const [u8; 16],
    out: *mut u8,
    out_cap: usize,
    out_len: *mut usize,
    out_dest_hash: *mut [u8; DESTINATION_LENGTH],
    out_message_id: *mut [u8; 32],
) -> RsHandheldStatus {
    guard(|| {
        if ctx.is_null()
            || recipient_public_key.is_null()
            || ephemeral_priv.is_null()
            || iv.is_null()
            || out.is_null()
            || out_len.is_null()
            || out_dest_hash.is_null()
            || out_message_id.is_null()
        {
            return RsHandheldStatus::ErrInvalidArg;
        }
        if (title.is_null() && title_len != 0) || (content.is_null() && content_len != 0) {
            return RsHandheldStatus::ErrInvalidArg;
        }

        let id = match &unsafe { &*ctx }.identity {
            Some(id) => id,
            None => return RsHandheldStatus::ErrNotReady,
        };

        let title = if title_len == 0 {
            &[][..]
        } else {
            unsafe { core::slice::from_raw_parts(title, title_len) }
        };
        let content = if content_len == 0 {
            &[][..]
        } else {
            unsafe { core::slice::from_raw_parts(content, content_len) }
        };
        let out_slice = unsafe { core::slice::from_raw_parts_mut(out, out_cap) };
        let mut dest = [0u8; DESTINATION_LENGTH];
        let mut mid = [0u8; 32];

        let recipient = unsafe { &*recipient_public_key };
        let recipient_dest = {
            let idh = rns_lite_core::identity::identity_hash(recipient);
            rns_lite_core::identity::destination_hash_from_parts(
                &rns_lite_core::identity::name_hash(rns_lite_core::identity::LXMF_DELIVERY_NAME),
                Some(&idh),
            )
        };
        let peer_ratchet = unsafe { &*ctx }.peer_ratchets.get(
            &recipient_dest,
            RatchetClock::from_host(wall_secs, uptime_ms / 1000),
        );
        match lxmf_codec::build_opportunistic_ratchet(
            id,
            recipient,
            peer_ratchet.as_ref(),
            timestamp,
            title,
            content,
            unsafe { &*ephemeral_priv },
            unsafe { &*iv },
            out_slice,
            &mut dest,
            &mut mid,
        ) {
            Ok(n) => {

                unsafe {
                    *out_len = n;
                    *out_dest_hash = dest;
                    *out_message_id = mid;
                }
                RsHandheldStatus::Ok
            }
            Err(LxmfError::TooLong | LxmfError::OutputTooSmall) => RsHandheldStatus::ErrCapacity,
            Err(LxmfError::Crypto) => RsHandheldStatus::ErrCrypto,
            Err(_) => RsHandheldStatus::ErrInternal,
        }
    })
}

#[unsafe(no_mangle)]
pub unsafe extern "C" fn rs_handheld_rns_lxmf_parse(
    ctx: *const RsHandheldRns,
    data: *const u8,
    data_len: usize,
    source_public_key: *const [u8; PUBLIC_KEY_LENGTH],
    out_message: *mut RsHandheldLxmfMessage,
) -> RsHandheldStatus {
    guard(|| {
        if ctx.is_null() || data.is_null() || source_public_key.is_null() || out_message.is_null() {
            return RsHandheldStatus::ErrInvalidArg;
        }

        let id = match &unsafe { &*ctx }.identity {
            Some(id) => id,
            None => return RsHandheldStatus::ErrNotReady,
        };
        let data = unsafe { core::slice::from_raw_parts(data, data_len) };
        let mut scratch = [0u8; rns_lite_core::crypto::MAX_ECIES_PLAINTEXT];

        let ring = unsafe { &*ctx }.ratchet_ring.private_keys();
        let mut fields = match unsafe { &*ctx }.lxmf_field_scratch.try_borrow_mut() {
            Ok(fields) => fields,
            Err(_) => return RsHandheldStatus::ErrNotReady,
        };
        let view: LxmfView = match lxmf_codec::parse_opportunistic_ratchet(
            id,
            ring,
            data,
            unsafe { &*source_public_key },
            &mut scratch,
            &mut fields,
        ) {
            Ok((_, ring_index)) if ratchet_refused(unsafe { &*ctx }, ring_index) => {
                return RsHandheldStatus::ErrCrypto;
            }
            Ok((v, _ring_index)) => v,
            Err(
                LxmfError::Crypto | LxmfError::SignatureInvalid | LxmfError::SourceHashMismatch,
            ) => return RsHandheldStatus::ErrCrypto,
            Err(
                LxmfError::MalformedPayload | LxmfError::DuplicateField | LxmfError::OutputTooSmall,
            ) => {
                return RsHandheldStatus::ErrInvalidArg;
            }
            Err(LxmfError::TooManyFields) => return RsHandheldStatus::ErrCapacity,
            Err(_) => return RsHandheldStatus::ErrInternal,
        };
        fill_lxmf_message(view, unsafe { &mut *out_message })
    })
}

#[unsafe(no_mangle)]
pub unsafe extern "C" fn rs_handheld_rns_lxmf_parse_hint(
    ctx: *const RsHandheldRns,
    data: *const u8,
    data_len: usize,
    key_hint: u8,
    source_public_key: *const [u8; PUBLIC_KEY_LENGTH],
    out_message: *mut RsHandheldLxmfMessage,
) -> RsHandheldStatus {
    guard(|| {
        if ctx.is_null() || data.is_null() || source_public_key.is_null() || out_message.is_null() {
            return RsHandheldStatus::ErrInvalidArg;
        }
        let c = unsafe { &*ctx };
        let id = match &c.identity {
            Some(id) => id,
            None => return RsHandheldStatus::ErrNotReady,
        };
        let hint = if key_hint == RS_HANDHELD_LXMF_BASE_KEY_HINT {
            None
        } else {
            Some(key_hint as usize)
        };
        if ratchet_refused(c, hint) {
            return RsHandheldStatus::ErrCrypto;
        }
        let data = unsafe { core::slice::from_raw_parts(data, data_len) };
        let mut scratch = [0u8; rns_lite_core::crypto::MAX_ECIES_PLAINTEXT];
        let mut fields = match c.lxmf_field_scratch.try_borrow_mut() {
            Ok(fields) => fields,
            Err(_) => return RsHandheldStatus::ErrNotReady,
        };
        let view = match lxmf_codec::parse_opportunistic_ratchet_hint(
            id,
            c.ratchet_ring.private_keys(),
            hint,
            data,
            unsafe { &*source_public_key },
            &mut scratch,
            &mut fields,
        ) {
            Ok(view) => view,
            Err(
                LxmfError::Crypto | LxmfError::SignatureInvalid | LxmfError::SourceHashMismatch,
            ) => return RsHandheldStatus::ErrCrypto,
            Err(
                LxmfError::MalformedPayload | LxmfError::DuplicateField | LxmfError::OutputTooSmall,
            ) => {
                return RsHandheldStatus::ErrInvalidArg;
            }
            Err(LxmfError::TooManyFields) => return RsHandheldStatus::ErrCapacity,
            Err(_) => return RsHandheldStatus::ErrInternal,
        };
        fill_lxmf_message(view, unsafe { &mut *out_message })
    })
}

#[unsafe(no_mangle)]
pub unsafe extern "C" fn rs_handheld_rns_lxmf_parse_auto(
    ctx: *mut RsHandheldRns,
    data: *const u8,
    data_len: usize,
    out_message: *mut RsHandheldLxmfMessage,
    out_resolved_public_key: *mut [u8; PUBLIC_KEY_LENGTH],
) -> RsHandheldStatus {
    guard(|| {
        if ctx.is_null()
            || data.is_null()
            || out_message.is_null()
            || out_resolved_public_key.is_null()
        {
            return RsHandheldStatus::ErrInvalidArg;
        }
        let c = unsafe { &mut *ctx };
        let data = unsafe { core::slice::from_raw_parts(data, data_len) };

        let (source, key_hint) = {
            let id = match &c.identity {
                Some(id) => id,
                None => return RsHandheldStatus::ErrNotReady,
            };
            let mut scratch = [0u8; rns_lite_core::crypto::MAX_ECIES_PLAINTEXT];
            match lxmf_codec::peek_source_opportunistic_ratchet(
                id,
                c.ratchet_ring.private_keys(),
                data,
                &mut scratch,
            ) {
                Ok((_, ring_index)) if ratchet_refused(c, ring_index) => {
                    return RsHandheldStatus::ErrCrypto;
                }
                Ok(pair) => pair,
                Err(LxmfError::Crypto) => return RsHandheldStatus::ErrCrypto,
                Err(
                    LxmfError::MalformedPayload
                    | LxmfError::DuplicateField
                    | LxmfError::OutputTooSmall,
                ) => {
                    return RsHandheldStatus::ErrInvalidArg;
                }
                Err(LxmfError::TooManyFields) => return RsHandheldStatus::ErrCapacity,
                Err(_) => return RsHandheldStatus::ErrInternal,
            }
        };

        let source_public_key = {
            let node = match c.node {
                Some(mut p) => unsafe { p.as_mut() },
                None => return RsHandheldStatus::ErrNotReady,
            };
            match node.known_destination_recall(&source) {
                Some(public_key) => public_key,
                None => match node.paths.known_public_key(&source) {
                    Some(public_key) => *public_key,
                    None => return RsHandheldStatus::ErrSourceUnknown,
                },
            }
        };

        let id = match &c.identity {
            Some(id) => id,
            None => return RsHandheldStatus::ErrNotReady,
        };
        let mut scratch = [0u8; rns_lite_core::crypto::MAX_ECIES_PLAINTEXT];
        let mut fields = match c.lxmf_field_scratch.try_borrow_mut() {
            Ok(fields) => fields,
            Err(_) => return RsHandheldStatus::ErrNotReady,
        };
        let view = match lxmf_codec::parse_opportunistic_ratchet_hint(
            id,
            c.ratchet_ring.private_keys(),
            key_hint,
            data,
            &source_public_key,
            &mut scratch,
            &mut fields,
        ) {
            Ok(view) => view,
            Err(
                LxmfError::Crypto | LxmfError::SignatureInvalid | LxmfError::SourceHashMismatch,
            ) => return RsHandheldStatus::ErrCrypto,
            Err(
                LxmfError::MalformedPayload | LxmfError::DuplicateField | LxmfError::OutputTooSmall,
            ) => {
                return RsHandheldStatus::ErrInvalidArg;
            }
            Err(LxmfError::TooManyFields) => return RsHandheldStatus::ErrCapacity,
            Err(_) => return RsHandheldStatus::ErrInternal,
        };
        let status = fill_lxmf_message(view, unsafe { &mut *out_message });
        if status == RsHandheldStatus::Ok {
            unsafe { *out_resolved_public_key = source_public_key };
        }
        status
    })
}

#[unsafe(no_mangle)]
pub unsafe extern "C" fn rs_handheld_rns_lxmf_peek_source(
    ctx: *const RsHandheldRns,
    data: *const u8,
    data_len: usize,
    out_source_hash: *mut [u8; DESTINATION_LENGTH],
) -> RsHandheldStatus {
    guard(|| {
        if ctx.is_null() || data.is_null() || out_source_hash.is_null() {
            return RsHandheldStatus::ErrInvalidArg;
        }

        let id = match &unsafe { &*ctx }.identity {
            Some(id) => id,
            None => return RsHandheldStatus::ErrNotReady,
        };
        let data = unsafe { core::slice::from_raw_parts(data, data_len) };
        let mut scratch = [0u8; rns_lite_core::crypto::MAX_ECIES_PLAINTEXT];
        let ring = unsafe { &*ctx }.ratchet_ring.private_keys();
        match lxmf_codec::peek_source_opportunistic_ratchet(id, ring, data, &mut scratch) {
            Ok((_, ring_index)) if ratchet_refused(unsafe { &*ctx }, ring_index) => {
                RsHandheldStatus::ErrCrypto
            }
            Ok((src, _ring_index)) => {
                unsafe { *out_source_hash = src };
                RsHandheldStatus::Ok
            }
            Err(LxmfError::Crypto) => RsHandheldStatus::ErrCrypto,
            Err(
                LxmfError::MalformedPayload | LxmfError::DuplicateField | LxmfError::OutputTooSmall,
            ) => RsHandheldStatus::ErrInvalidArg,
            Err(_) => RsHandheldStatus::ErrInternal,
        }
    })
}

#[unsafe(no_mangle)]
pub unsafe extern "C" fn rs_handheld_rns_lxmf_peek_source_hint(
    ctx: *const RsHandheldRns,
    data: *const u8,
    data_len: usize,
    out_source_hash: *mut [u8; DESTINATION_LENGTH],
    out_key_hint: *mut u8,
) -> RsHandheldStatus {
    guard(|| {
        if ctx.is_null() || data.is_null() || out_source_hash.is_null() || out_key_hint.is_null() {
            return RsHandheldStatus::ErrInvalidArg;
        }
        let c = unsafe { &*ctx };
        let id = match &c.identity {
            Some(id) => id,
            None => return RsHandheldStatus::ErrNotReady,
        };
        let data = unsafe { core::slice::from_raw_parts(data, data_len) };
        let mut scratch = [0u8; rns_lite_core::crypto::MAX_ECIES_PLAINTEXT];
        match lxmf_codec::peek_source_opportunistic_ratchet(
            id,
            c.ratchet_ring.private_keys(),
            data,
            &mut scratch,
        ) {
            Ok((_, ring_index)) if ratchet_refused(c, ring_index) => RsHandheldStatus::ErrCrypto,
            Ok((source, ring_index)) => {
                let hint = match ring_index {
                    Some(index) => match u8::try_from(index) {
                        Ok(index) if index < RS_HANDHELD_LXMF_BASE_KEY_HINT => index,
                        _ => return RsHandheldStatus::ErrInternal,
                    },
                    None => RS_HANDHELD_LXMF_BASE_KEY_HINT,
                };
                unsafe {
                    *out_source_hash = source;
                    *out_key_hint = hint;
                }
                RsHandheldStatus::Ok
            }
            Err(LxmfError::Crypto) => RsHandheldStatus::ErrCrypto,
            Err(
                LxmfError::MalformedPayload | LxmfError::DuplicateField | LxmfError::OutputTooSmall,
            ) => RsHandheldStatus::ErrInvalidArg,
            Err(_) => RsHandheldStatus::ErrInternal,
        }
    })
}

pub(super) const LXMF_PACKED_MAX: usize = rns_resource::DATA_MAX;

#[unsafe(no_mangle)]
pub unsafe extern "C" fn rs_handheld_lxmf_packed_size(
    title_len: usize,
    content_len: usize,
    out_size: *mut usize,
) -> RsHandheldStatus {
    if out_size.is_null() {
        return RsHandheldStatus::ErrInvalidArg;
    }
    match lxmf_codec::packed_len(title_len, content_len) {
        Ok(size) => {
            unsafe { *out_size = size };
            RsHandheldStatus::Ok
        }
        Err(_) => RsHandheldStatus::ErrCapacity,
    }
}

#[cfg(test)]
mod packed_size_tests {
    use super::*;
    #[test]
    fn exact_size_ffi_validates_output_and_checked_lengths() {
        let mut size = 7;
        unsafe {
            assert_eq!(
                rs_handheld_lxmf_packed_size(0, 3547, &mut size),
                RsHandheldStatus::Ok
            );
            assert_eq!(size, LXMF_PACKED_MAX);
            assert_eq!(
                rs_handheld_lxmf_packed_size(256, 3290, &mut size),
                RsHandheldStatus::Ok
            );
            assert_eq!(size, LXMF_PACKED_MAX);
            assert_eq!(
                rs_handheld_lxmf_packed_size(0, usize::MAX, &mut size),
                RsHandheldStatus::ErrCapacity
            );
            assert_eq!(size, LXMF_PACKED_MAX);
            assert_eq!(
                rs_handheld_lxmf_packed_size(0, 0, core::ptr::null_mut()),
                RsHandheldStatus::ErrInvalidArg
            );
        }
    }
}

#[unsafe(no_mangle)]
#[allow(clippy::too_many_arguments)]
pub unsafe extern "C" fn rs_handheld_rns_lxmf_build_link(
    ctx: *const RsHandheldRns,
    recipient_public_key: *const [u8; PUBLIC_KEY_LENGTH],
    timestamp: f64,
    title: *const u8,
    title_len: usize,
    content: *const u8,
    content_len: usize,
    out: *mut u8,
    out_cap: usize,
    out_len: *mut usize,
    out_dest_hash: *mut [u8; DESTINATION_LENGTH],
    out_message_id: *mut [u8; 32],
) -> RsHandheldStatus {
    guard(|| {
        if ctx.is_null()
            || recipient_public_key.is_null()
            || out.is_null()
            || out_len.is_null()
            || out_dest_hash.is_null()
            || out_message_id.is_null()
        {
            return RsHandheldStatus::ErrInvalidArg;
        }
        if (title.is_null() && title_len != 0) || (content.is_null() && content_len != 0) {
            return RsHandheldStatus::ErrInvalidArg;
        }

        let id = match &unsafe { &*ctx }.identity {
            Some(id) => id,
            None => return RsHandheldStatus::ErrNotReady,
        };

        let title = if title_len == 0 {
            &[][..]
        } else {
            unsafe { core::slice::from_raw_parts(title, title_len) }
        };
        let content = if content_len == 0 {
            &[][..]
        } else {
            unsafe { core::slice::from_raw_parts(content, content_len) }
        };
        let out_slice = unsafe { core::slice::from_raw_parts_mut(out, out_cap) };

        let mut scratch: Box<[u8; LXMF_PACKED_MAX]> = match box_zeroed() {
            Some(b) => b,
            None => return RsHandheldStatus::ErrInternal,
        };
        let mut dest = [0u8; DESTINATION_LENGTH];
        let mut mid = [0u8; 32];
        match lxmf_codec::build_link(
            id,
            unsafe { &*recipient_public_key },
            timestamp,
            title,
            content,
            out_slice,
            scratch.as_mut_slice(),
            &mut dest,
            &mut mid,
        ) {
            Ok(n) => {
                unsafe {
                    *out_len = n;
                    *out_dest_hash = dest;
                    *out_message_id = mid;
                }
                RsHandheldStatus::Ok
            }
            Err(LxmfError::TooLong | LxmfError::OutputTooSmall) => RsHandheldStatus::ErrCapacity,
            Err(_) => RsHandheldStatus::ErrInternal,
        }
    })
}

#[unsafe(no_mangle)]
#[allow(clippy::too_many_arguments)]
pub unsafe extern "C" fn rs_handheld_rns_lxmf_parse_link(
    ctx: *const RsHandheldRns,
    data: *const u8,
    data_len: usize,
    source_public_key: *const [u8; PUBLIC_KEY_LENGTH],
    out_message_id: *mut [u8; 32],
    out_source_hash: *mut [u8; DESTINATION_LENGTH],
    out_timestamp: *mut f64,
    title: *mut u8,
    title_cap: usize,
    out_title_len: *mut usize,
    content: *mut u8,
    content_cap: usize,
    out_content_len: *mut usize,
    out_is_reaction: *mut i32,
) -> RsHandheldStatus {
    guard(|| {
        if ctx.is_null()
            || data.is_null()
            || source_public_key.is_null()
            || out_message_id.is_null()
            || out_source_hash.is_null()
            || out_timestamp.is_null()
            || out_title_len.is_null()
            || out_content_len.is_null()
            || out_is_reaction.is_null()
            || (title.is_null() && title_cap != 0)
            || (content.is_null() && content_cap != 0)
        {
            return RsHandheldStatus::ErrInvalidArg;
        }
        let data = unsafe { core::slice::from_raw_parts(data, data_len) };
        let mut scratch: Box<[u8; LXMF_PACKED_MAX]> = match box_zeroed() {
            Some(b) => b,
            None => return RsHandheldStatus::ErrInternal,
        };
        let view = match validated_direct_view(
            unsafe { &*ctx },
            data,
            unsafe { &*source_public_key },
            scratch.as_mut_slice(),
        ) {
            Ok(view) => view,
            Err(error) => return error,
        };
        let tn = view.title.len().min(title_cap);
        let cn = view.content.len().min(content_cap);

        unsafe {
            *out_message_id = view.message_id;
            *out_source_hash = view.source_hash;
            *out_timestamp = view.timestamp;
            if tn != 0 {
                core::slice::from_raw_parts_mut(title, tn).copy_from_slice(&view.title[..tn]);
            }
            if cn != 0 {
                core::slice::from_raw_parts_mut(content, cn).copy_from_slice(&view.content[..cn]);
            }
            *out_title_len = view.title.len();
            *out_content_len = view.content.len();
            *out_is_reaction = lxmf_is_reaction(view.fields) as i32;
        }
        RsHandheldStatus::Ok
    })
}

pub(super) fn validated_direct_view<'a>(
    ctx: &RsHandheldRns,
    data: &'a [u8],
    source_public_key: &[u8; PUBLIC_KEY_LENGTH],
    scratch: &mut [u8],
) -> Result<LxmfView<'a>, RsHandheldStatus> {
    let id = ctx.identity.as_ref().ok_or(RsHandheldStatus::ErrNotReady)?;
    let mut fields = ctx
        .lxmf_field_scratch
        .try_borrow_mut()
        .map_err(|_| RsHandheldStatus::ErrNotReady)?;
    lxmf_codec::parse_link(id, data, source_public_key, scratch, &mut fields).map_err(|error| {
        match error {
            LxmfError::Crypto
            | LxmfError::SignatureInvalid
            | LxmfError::SourceHashMismatch
            | LxmfError::DestinationMismatch => RsHandheldStatus::ErrCrypto,
            LxmfError::MalformedPayload | LxmfError::DuplicateField | LxmfError::OutputTooSmall => {
                RsHandheldStatus::ErrInvalidArg
            }
            LxmfError::TooManyFields => RsHandheldStatus::ErrCapacity,
            _ => RsHandheldStatus::ErrInternal,
        }
    })
}

#[repr(C)]
#[derive(Clone, Copy, Default)]
pub struct RsHandheldLxmfView {
    pub message_id: [u8; 32],
    pub source_hash: [u8; DESTINATION_LENGTH],
    pub timestamp: f64,
    pub title_offset: u32,
    pub title_len: u32,
    pub content_offset: u32,
    pub content_len: u32,
    pub is_reaction: i32,
}

#[unsafe(no_mangle)]
pub unsafe extern "C" fn rs_handheld_rns_lxmf_parse_link_view(
    ctx: *const RsHandheldRns,
    data: *const u8,
    data_len: usize,
    source_public_key: *const [u8; PUBLIC_KEY_LENGTH],
    out: *mut RsHandheldLxmfView,
) -> RsHandheldStatus {
    guard(|| {
        if ctx.is_null()
            || data.is_null()
            || source_public_key.is_null()
            || out.is_null()
            || data_len > u32::MAX as usize
        {
            return RsHandheldStatus::ErrInvalidArg;
        }
        let data = unsafe { core::slice::from_raw_parts(data, data_len) };
        let mut scratch: Box<[u8; LXMF_PACKED_MAX]> = match box_zeroed() {
            Some(b) => b,
            None => return RsHandheldStatus::ErrInternal,
        };
        let view = match validated_direct_view(
            unsafe { &*ctx },
            data,
            unsafe { &*source_public_key },
            scratch.as_mut_slice(),
        ) {
            Ok(view) => view,
            Err(error) => return error,
        };
        let offset = |bytes: &[u8]| -> Option<u32> {
            let at = (bytes.as_ptr() as usize).checked_sub(data.as_ptr() as usize)?;
            if at > data.len() || bytes.len() > data.len() - at {
                return None;
            }
            u32::try_from(at).ok()
        };
        let (Some(title_offset), Some(content_offset)) = (offset(view.title), offset(view.content))
        else {
            return RsHandheldStatus::ErrInternal;
        };
        unsafe {
            *out = RsHandheldLxmfView {
                message_id: view.message_id,
                source_hash: view.source_hash,
                timestamp: view.timestamp,
                title_offset,
                title_len: view.title.len() as u32,
                content_offset,
                content_len: view.content.len() as u32,
                is_reaction: lxmf_is_reaction(view.fields) as i32,
            };
        }
        RsHandheldStatus::Ok
    })
}
