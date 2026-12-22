use super::*;
use rns_lite_core::model::{Endpoint, Model};
use rns_lite_core::transport::OutboundLifetime;

pub const RS_HANDHELD_TX_LIFETIME_BYTES: usize = 104;

#[repr(C)]
pub struct RsHandheldTransportStats {
    pub accepted: u64,
    pub duplicates: u64,
    pub learned_announces: u64,
    pub queued_outbound: u64,
    pub dropped: u64,
    pub validation_failures: u64,
    pub outbound_dropped: u64,
    pub announces_rate_dropped: u64,
    pub outbound_len: u32,
}

#[repr(C)]
#[derive(Clone, Copy, Debug, Eq, PartialEq)]
pub struct RsHandheldRoute {

    pub kind: i32,
    pub interface_id: u8,

    pub header_type: u8,
    pub next_hop: [u8; DESTINATION_LENGTH],
    pub hops: u8,
}

pub(super) const ROUTE_BROADCAST: i32 = 0;
pub(super) const ROUTE_DIRECT: i32 = 1;

pub(super) fn ingest_action_code(action: IngestAction) -> i32 {
    match action {
        IngestAction::Accepted => 0,
        IngestAction::Duplicate => 1,
        IngestAction::LearnedAnnounce => 2,
        IngestAction::ScheduledAnnounce => 3,
        IngestAction::AnsweredPathRequest => 4,
        IngestAction::ForwardedPathRequest => 5,
        IngestAction::ForwardedTransport => 6,
        IngestAction::ForwardedProof => 7,
        IngestAction::Dropped => 8,
        IngestAction::AnnounceIgnored => 12,

        IngestAction::LocalEndpoint | IngestAction::LocalPlain => INGEST_LOCAL_FRAME,

        IngestAction::WatchedAnnounce { scheduled: true } => 3,
        IngestAction::WatchedAnnounce { scheduled: false } => 2,
    }
}

pub(super) const INGEST_LOCAL_FRAME: i32 = 9;

pub(super) const INGEST_PATH_REQUEST_SELF: i32 = 10;

pub(super) const INGEST_ANNOUNCE_OTHER: i32 = 11;

pub(super) const INGEST_ANNOUNCE_PROPAGATION: i32 = 13;

pub(super) const INGEST_ANNOUNCE_RRC: i32 = 14;
pub(super) const INGEST_ANNOUNCE_VOICE: i32 = 15;

pub(super) fn is_lxmf_delivery_announce(payload: &[u8], context_flag: bool) -> bool {
    is_named_announce(payload, context_flag, LXMF_DELIVERY_NAME)
}

fn stamp_cost_fp(node: &ActiveNode, interface_id: u8) -> Option<u16> {
    node.stamp_policy()
        .stamps_enabled
        .then(|| node.interface_destination_cost_fp(interface_id))
}

fn is_named_announce(payload: &[u8], context_flag: bool, name: &str) -> bool {
    matches!(
        AnnounceView::parse(payload, context_flag, RS_HANDHELD_ANNOUNCE_MAX_APP_DATA),
        Ok(v) if v.name_hash == name_hash(name)
    )
}

pub(super) const LOCAL_FRAME_PAYLOAD_MAX: usize = rns_lite_core::constants::MTU;

#[repr(C)]
pub struct RsHandheldLocalFrame {
    pub packet_type: u8,
    pub context: u8,
    pub header_type: u8,
    pub hops: u8,
    pub destination_hash: [u8; DESTINATION_LENGTH],
    pub packet_hash: [u8; 32],
    pub payload_len: u32,
    pub payload: [u8; LOCAL_FRAME_PAYLOAD_MAX],
}

pub(super) fn classify_local_frame(
    ctx: &RsHandheldRns,
    raw: &[u8],
    out: &mut RsHandheldLocalFrame,
) -> bool {
    let Ok(view) = PacketView::parse(raw) else {
        return false;
    };
    let h = view.header;
    let is_local = match h.flags.packet_type {
        PacketType::Proof => true,
        PacketType::Data | PacketType::LinkRequest => {
            let to_our_dest = ctx.identity.as_ref().is_some_and(|id| {
                h.flags.destination_type == DestinationType::Single
                    && (id.lxmf_delivery_hash() == h.destination_hash
                        || (ctx.voice_enabled
                            && h.flags.packet_type == PacketType::LinkRequest
                            && id.destination_hash(VOICE_DESTINATION_NAME) == h.destination_hash))
            });
            let to_our_link = h.flags.destination_type == DestinationType::Link
                && ctx
                    .link_ids
                    .iter()
                    .flatten()
                    .any(|l| *l == h.destination_hash);
            to_our_dest || to_our_link
        }
        PacketType::Announce => false,
    };
    if !is_local || view.payload.len() > LOCAL_FRAME_PAYLOAD_MAX {
        return false;
    }
    out.packet_type = h.flags.packet_type as u8;
    out.context = h.context.to_byte();
    out.header_type = h.flags.header_type as u8;
    out.hops = h.hops;
    out.destination_hash = h.destination_hash;
    out.packet_hash = packet_hash(raw, h.flags.header_type);
    out.payload = [0u8; LOCAL_FRAME_PAYLOAD_MAX];
    out.payload[..view.payload.len()].copy_from_slice(view.payload);
    out.payload_len = view.payload.len() as u32;
    true
}

pub(super) fn classify_own_path_request(ctx: &RsHandheldRns, raw: &[u8]) -> Option<OwnPathRequest> {
    let Ok(view) = PacketView::parse(raw) else {
        return None;
    };
    let h = view.header;
    if h.flags.packet_type != PacketType::Data
        || h.flags.destination_type != DestinationType::Plain
        || h.destination_hash != rns_lite_core::path_request_destination()
    {
        return None;
    }

    let payload = view.payload;
    if payload.len() <= 16 {
        return None;
    }
    let tag = if payload.len() > 32 {
        &payload[32..payload.len().min(48)]
    } else {
        &payload[16..payload.len().min(32)]
    };
    if tag.is_empty() {
        return None;
    }
    let id = ctx.identity.as_ref()?;
    let voice = ctx.voice_enabled && id.destination_hash(VOICE_DESTINATION_NAME) == payload[..16];
    if !voice && id.lxmf_delivery_hash() != payload[..16] {
        return None;
    }
    let mut tag_bytes = [0u8; DESTINATION_LENGTH];
    tag_bytes[..tag.len()].copy_from_slice(tag);
    Some(OwnPathRequest {
        voice,
        tag: tag_bytes,
        tag_len: tag.len(),
    })
}

#[cfg(test)]
pub(super) fn outbound_reason_code(reason: OutboundReason) -> i32 {
    match reason {
        OutboundReason::AnnounceRebroadcast => 0,
        OutboundReason::PathResponse => 1,
        OutboundReason::PathRequestForward => 2,
        OutboundReason::PathRequest => 3,
        OutboundReason::TransportForward => 4,
        OutboundReason::ProofReturn => 5,

        OutboundReason::Local => -1,
    }
}

#[unsafe(no_mangle)]
pub extern "C" fn rs_handheld_rns_transport_size(profile: i32) -> usize {
    if profile == ACTIVE_PROFILE {
        core::mem::size_of::<ActiveNode>()
    } else {
        0
    }
}

#[unsafe(no_mangle)]
pub extern "C" fn rs_handheld_rns_transport_align(profile: i32) -> usize {
    if profile == ACTIVE_PROFILE {
        core::mem::align_of::<ActiveNode>()
    } else {
        0
    }
}

pub(super) fn init_node_in<
    const PATHS: usize,
    const HASHES: usize,
    const ANNOUNCES: usize,
    const REVERSE: usize,
    const LINKS: usize,
    const TAGS: usize,
    const OUTBOUND: usize,
    const KNOWN_DESTINATIONS: usize,
    const SCHEDULED: usize,
    const PR_QUEUE: usize,
    const PR_CACHE: usize,
>(
    slot: &mut MaybeUninit<
        LiteNode<
            PATHS,
            HASHES,
            ANNOUNCES,
            REVERSE,
            LINKS,
            TAGS,
            OUTBOUND,
            KNOWN_DESTINATIONS,
            SCHEDULED,
            Endpoint,
            PR_QUEUE,
            PR_CACHE,
        >,
    >,
    config: LiteConfig,
    transport_id: [u8; DESTINATION_LENGTH],
) -> Result<
    &mut LiteNode<
        PATHS,
        HASHES,
        ANNOUNCES,
        REVERSE,
        LINKS,
        TAGS,
        OUTBOUND,
        KNOWN_DESTINATIONS,
        SCHEDULED,
        Endpoint,
        PR_QUEUE,
        PR_CACHE,
    >,
    TransportError,
> {
    LiteNode::<
        PATHS,
        HASHES,
        ANNOUNCES,
        REVERSE,
        LINKS,
        TAGS,
        OUTBOUND,
        KNOWN_DESTINATIONS,
        SCHEDULED,
        Endpoint,
        PR_QUEUE,
        PR_CACHE,
    >::validate_config(&config)?;

    unsafe fn fill_none<T, const N: usize>(arr: *mut [Option<T>; N]) {
        let first: *mut Option<T> = arr.cast();
        for i in 0..N {

            unsafe { first.add(i).write(None) };
        }
    }

    let p = slot.as_mut_ptr();

    unsafe {
        addr_of_mut!((*p).config).write(config);
        addr_of_mut!((*p).transport_id).write(transport_id);
        addr_of_mut!((*p).local).write(Endpoint::LOCAL_EMPTY);
        addr_of_mut!((*p).announce_admission).write(AnnounceAdmission::new());
        addr_of_mut!((*p).known_destinations).write(KnownDestinations::new());
        fill_none(addr_of_mut!((*p).packet_hashes.entries));
        fill_none(addr_of_mut!((*p).paths.entries));
        addr_of_mut!((*p).paths.gravity).write([0; 7]);
        addr_of_mut!((*p).paths.ip_probe).write(rns_lite_core::tables::IpProbe::EMPTY);

        addr_of_mut!((*p).paths.generations).write_bytes(0, 1);
        addr_of_mut!((*p).paths.last_generation).write(0);
        fill_none(addr_of_mut!((*p).announce_cache.entries));
        fill_none(addr_of_mut!((*p).announce_schedule.entries));
        fill_none(addr_of_mut!((*p).reverse.entries));

        addr_of_mut!((*p).reverse.generations).write_bytes(0, 1);
        addr_of_mut!((*p).reverse.last_generation).write(0);
        fill_none(addr_of_mut!((*p).links.entries));

        addr_of_mut!((*p).links.generations).write_bytes(0, 1);
        addr_of_mut!((*p).links.last_generation).write(0);
        fill_none(addr_of_mut!((*p).request_tags.entries));
        fill_none(addr_of_mut!((*p).outbound.entries));
        addr_of_mut!((*p).outbound.head).write(0);
        addr_of_mut!((*p).outbound.len).write(0);
        addr_of_mut!((*p).last_delivery_identity).write(0);
        addr_of_mut!((*p).retained_owner_mode).write(false);
        addr_of_mut!((*p).discoveries.entries).write_bytes(0, 1);
        addr_of_mut!((*p).discoveries.last_identity).write(0);
        addr_of_mut!((*p).interfaces).write(Endpoint::EMPTY);
        addr_of_mut!((*p).stats).write(TransportStats::default());
        addr_of_mut!((*p).clock_ms).write(0);
        fill_none(addr_of_mut!((*p).path_request_times.entries));
        fill_none(addr_of_mut!((*p).pending_local_path_requests.entries));
        fill_none(addr_of_mut!((*p).inflight_path_requests.entries));
        fill_none(addr_of_mut!((*p).announce_validations.entries));
        addr_of_mut!((*p).announce_validations.next).write(0);
        fill_none(addr_of_mut!((*p).pr_stamper.queue.entries));
        addr_of_mut!((*p).pr_stamper.queue.head).write(0);
        addr_of_mut!((*p).pr_stamper.queue.len).write(0);
        fill_none(addr_of_mut!((*p).pr_stamper.cache.entries));
        addr_of_mut!((*p).pr_stamper.cache.head).write(0);
        addr_of_mut!((*p).pr_stamper.cache.len).write(0);

        Ok(&mut *p)
    }
}

#[unsafe(no_mangle)]
pub unsafe extern "C" fn rs_handheld_rns_open_transport(
    ctx: *mut RsHandheldRns,
    profile: i32,
    transport_id: *const [u8; DESTINATION_LENGTH],
    transport_enabled: i32,
    buf: *mut u8,
    buf_len: usize,
) -> RsHandheldStatus {
    guard(|| {
        if ctx.is_null() || transport_id.is_null() {
            return RsHandheldStatus::ErrInvalidArg;
        }
        if profile != ACTIVE_PROFILE {
            return RsHandheldStatus::ErrUnsupported;
        }
        if buf.is_null()
            || buf_len < core::mem::size_of::<ActiveNode>()
            || !(buf as usize).is_multiple_of(core::mem::align_of::<ActiveNode>())
        {
            return RsHandheldStatus::ErrInvalidArg;
        }
        let mut config = ACTIVE_CONFIG;
        config.transport_enabled = transport_enabled != 0;
        config.announce_admission = AnnounceAdmissionConfig {
            steady_per_sec: 5,
            grace_per_sec: 3,
            grace_secs: 60,
        };

        let ctx = unsafe { &mut *ctx };
        ctx.own_path_request = None;
        let slot = unsafe { &mut *buf.cast::<MaybeUninit<ActiveNode>>() };
        match init_node_in(slot, config, *unsafe { &*transport_id }) {
            Ok(node) => {

                node.set_stamp_policy(ctx.stamp_policy);

                if let Some(id) = &ctx.identity {
                    let _ = node.register_own_destination(id.lxmf_delivery_hash());
                    if ctx.voice_enabled {
                        let _ = node
                            .register_own_destination(id.destination_hash(VOICE_DESTINATION_NAME));
                    }
                }
                ctx.node = Some(NonNull::from(node));
                RsHandheldStatus::Ok
            }
            Err(TransportError::CapacityTooSmall) => RsHandheldStatus::ErrCapacity,
            Err(_) => RsHandheldStatus::ErrInvalidArg,
        }
    })
}

#[unsafe(no_mangle)]
pub unsafe extern "C" fn rs_handheld_rns_packet_ingest_with_mode(
    ctx: *mut RsHandheldRns,
    raw: *const u8,
    raw_len: usize,
    interface_id: u8,
    interface_mode: i32,
    now_ms: u64,
    out_action: *mut i32,
    out_event: *mut RsHandheldAnnounceEvent,
    out_local: *mut RsHandheldLocalFrame,
) -> RsHandheldStatus {
    guard(|| {
        if ctx.is_null() || raw.is_null() || out_action.is_null() {
            return RsHandheldStatus::ErrInvalidArg;
        }
        let Some(mode) = decode_interface_mode(interface_mode) else {
            return RsHandheldStatus::ErrInvalidArg;
        };

        let ctx = unsafe { &mut *ctx };
        ctx.own_path_request = None;
        let node = match ctx.node {
            Some(mut p) => unsafe { p.as_mut() },
            None => return RsHandheldStatus::ErrNotReady,
        };
        let raw = unsafe { core::slice::from_raw_parts(raw, raw_len) };

        let local_link = PacketView::parse(raw).ok().and_then(|view| {
            ctx.link_ids
                .iter()
                .flatten()
                .find(|id| **id == view.header.destination_hash)
        });

        let stamp_drops_before = node.stats.stamp_dropped;
        let action = match node.ingest_with_local_link(
            raw,
            RxMeta::with_mode(interface_id, mode),
            now_ms,
            local_link,
        ) {
            Ok(a) => a,
            Err(_) => return RsHandheldStatus::ErrInvalidArg,
        };
        let mut action_code = ingest_action_code(action);

        let endpoint_admitted = PacketView::parse(raw).is_ok_and(|v| {
            v.header.hops < rns_lite_core::constants::PATHFINDER_M
                && node.accepts_transport_address(&v.header)
        });

        if endpoint_admitted
            && matches!(
                action,
                IngestAction::LearnedAnnounce | IngestAction::ScheduledAnnounce
            )
        {
            if let Ok(view) = PacketView::parse(raw) {
                if view.header.flags.packet_type == PacketType::Announce {
                    let propagation = is_named_announce(
                        view.payload,
                        view.header.flags.context_flag,
                        "lxmf.propagation",
                    );
                    let rrc =
                        is_named_announce(view.payload, view.header.flags.context_flag, "rrc.hub");
                    let voice = is_named_announce(
                        view.payload,
                        view.header.flags.context_flag,
                        VOICE_DESTINATION_NAME,
                    );
                    if propagation
                        || voice
                        || rrc
                        || is_lxmf_delivery_announce(view.payload, view.header.flags.context_flag)
                    {
                        if propagation {
                            action_code = INGEST_ANNOUNCE_PROPAGATION;
                        } else if rrc {
                            action_code = INGEST_ANNOUNCE_RRC;
                        } else if voice {
                            action_code = INGEST_ANNOUNCE_VOICE;
                        }
                        if !out_event.is_null() {
                            let ev = unsafe { &mut *out_event };
                            let status = fill_announce_event(
                                view.payload,
                                &view.header.destination_hash,
                                view.header.flags.context_flag,
                                None,
                                stamp_cost_fp(node, interface_id),
                                ev,
                            );
                            if status != RsHandheldStatus::Ok {
                                return status;
                            }
                        }
                    } else {
                        action_code = INGEST_ANNOUNCE_OTHER;
                    }
                }
            }
        }

        if endpoint_admitted
            && action == IngestAction::Dropped
            && !out_local.is_null()
            && classify_local_frame(ctx, raw, unsafe { &mut *out_local })
        {
            action_code = INGEST_LOCAL_FRAME;
        } else if endpoint_admitted
            && action == IngestAction::Dropped
            && node.stats.stamp_dropped == stamp_drops_before
        {
            if let Some(request) = classify_own_path_request(ctx, raw) {

                ctx.own_path_request = Some(request);
                action_code = INGEST_PATH_REQUEST_SELF;
            }
        }

        unsafe { *out_action = action_code };
        RsHandheldStatus::Ok
    })
}

fn decode_interface_mode(code: i32) -> Option<InterfaceMode> {
    match code {
        RS_HANDHELD_IFACE_MODE_FULL => Some(InterfaceMode::Full),
        RS_HANDHELD_IFACE_MODE_ACCESS_POINT => Some(InterfaceMode::AccessPoint),
        RS_HANDHELD_IFACE_MODE_ROAMING => Some(InterfaceMode::Roaming),
        RS_HANDHELD_IFACE_MODE_BOUNDARY => Some(InterfaceMode::Boundary),
        RS_HANDHELD_IFACE_MODE_GATEWAY => Some(InterfaceMode::Gateway),
        _ => None,
    }
}

#[unsafe(no_mangle)]
pub unsafe extern "C" fn rs_handheld_rns_update_interface(
    ctx: *mut RsHandheldRns,
    interface_id: u8,
    generation: u32,
    interface_mode: i32,
    bitrate_bps: u32,
    outbound: u8,
) -> RsHandheldStatus {
    guard(|| {
        if ctx.is_null() || interface_id >= 7 || outbound > 1 {
            return RsHandheldStatus::ErrInvalidArg;
        }
        let Some(mode) = decode_interface_mode(interface_mode) else {
            return RsHandheldStatus::ErrInvalidArg;
        };

        let ctx = unsafe { &mut *ctx };
        let Some(mut pointer) = ctx.node else {
            return RsHandheldStatus::ErrNotReady;
        };
        let node = unsafe { pointer.as_mut() };
        if node.update_interface(
            interface_id,
            generation,
            mode,
            bitrate_bps,
            outbound != 0,
            false,
        ) {
            RsHandheldStatus::Ok
        } else {
            RsHandheldStatus::ErrCapacity
        }
    })
}

#[unsafe(no_mangle)]
pub unsafe extern "C" fn rs_handheld_rns_update_interface_capacity(
    ctx: *mut RsHandheldRns,
    interface_id: u8,
    generation: u32,
    clear_mtu: u16,
) -> RsHandheldStatus {
    guard(|| {
        if ctx.is_null() || interface_id >= 7 || clear_mtu > 500 {
            return RsHandheldStatus::ErrInvalidArg;
        }

        let ctx = unsafe { &mut *ctx };
        let Some(mut pointer) = ctx.node else {
            return RsHandheldStatus::ErrNotReady;
        };
        let node = unsafe { pointer.as_mut() };
        if node.update_interface_packet_capacity(interface_id, generation, usize::from(clear_mtu)) {
            RsHandheldStatus::Ok
        } else {
            RsHandheldStatus::ErrNotReady
        }
    })
}

#[unsafe(no_mangle)]
pub unsafe extern "C" fn rs_handheld_rns_packet_ingest(
    ctx: *mut RsHandheldRns,
    raw: *const u8,
    raw_len: usize,
    interface_id: u8,
    now_ms: u64,
    out_action: *mut i32,
    out_event: *mut RsHandheldAnnounceEvent,
    out_local: *mut RsHandheldLocalFrame,
) -> RsHandheldStatus {
    let mode = match ACTIVE_CONFIG.mode {
        InterfaceMode::Full => RS_HANDHELD_IFACE_MODE_FULL,
        InterfaceMode::AccessPoint => RS_HANDHELD_IFACE_MODE_ACCESS_POINT,
        InterfaceMode::Gateway => RS_HANDHELD_IFACE_MODE_GATEWAY,
        InterfaceMode::Roaming => RS_HANDHELD_IFACE_MODE_ROAMING,
        InterfaceMode::Boundary => RS_HANDHELD_IFACE_MODE_BOUNDARY,
        InterfaceMode::PointToPoint | InterfaceMode::Internal => {
            return RsHandheldStatus::ErrUnsupported;
        }
    };
    unsafe {
        rs_handheld_rns_packet_ingest_with_mode(
            ctx,
            raw,
            raw_len,
            interface_id,
            mode,
            now_ms,
            out_action,
            out_event,
            out_local,
        )
    }
}

#[unsafe(no_mangle)]
pub unsafe extern "C" fn rs_handheld_rns_take_own_path_request_tag(
    ctx: *mut RsHandheldRns,
    out_tag: *mut [u8; DESTINATION_LENGTH],
    out_tag_len: *mut usize,
) -> RsHandheldStatus {
    guard(|| {
        if ctx.is_null() || out_tag.is_null() || out_tag_len.is_null() {
            return RsHandheldStatus::ErrInvalidArg;
        }
        let ctx = unsafe { &mut *ctx };
        if ctx.own_path_request.is_some_and(|request| request.voice) {
            return RsHandheldStatus::ErrUnsupported;
        }
        let Some(request) = ctx.own_path_request.take() else {
            return RsHandheldStatus::ErrNotReady;
        };
        unsafe {
            *out_tag = request.tag;
            *out_tag_len = request.tag_len;
        }
        RsHandheldStatus::Ok
    })
}

#[unsafe(no_mangle)]
pub unsafe extern "C" fn rs_handheld_rns_link_register(
    ctx: *mut RsHandheldRns,
    link_id: *const [u8; DESTINATION_LENGTH],
) -> RsHandheldStatus {
    guard(|| {
        if ctx.is_null() || link_id.is_null() {
            return RsHandheldStatus::ErrInvalidArg;
        }

        let ctx = unsafe { &mut *ctx };
        let id = *unsafe { &*link_id };
        if ctx.link_ids.iter().flatten().any(|l| *l == id) {
            return RsHandheldStatus::Ok;
        }
        if let Some(index) = ctx
            .link_ids
            .iter()
            .enumerate()
            .position(|(i, slot)| slot.is_none() && ctx.link_generations[i] < u32::MAX)
        {
            ctx.link_generations[index] += 1;
            ctx.link_ids[index] = Some(id);
            return RsHandheldStatus::Ok;
        }
        RsHandheldStatus::ErrCapacity
    })
}

#[unsafe(no_mangle)]
pub unsafe extern "C" fn rs_handheld_rns_link_unregister(
    ctx: *mut RsHandheldRns,
    link_id: *const [u8; DESTINATION_LENGTH],
) -> RsHandheldStatus {
    guard(|| {
        if ctx.is_null() || link_id.is_null() {
            return RsHandheldStatus::ErrInvalidArg;
        }

        let ctx = unsafe { &mut *ctx };
        let id = *unsafe { &*link_id };
        for slot in ctx.link_ids.iter_mut() {
            if *slot == Some(id) {
                *slot = None;
            }
        }
        RsHandheldStatus::Ok
    })
}

#[unsafe(no_mangle)]
#[allow(clippy::too_many_arguments)]
pub unsafe extern "C" fn rs_handheld_rns_packet_build(
    header_type: i32,
    packet_type: i32,
    destination_type: i32,
    context: u8,
    transport_id: *const [u8; DESTINATION_LENGTH],
    destination_hash: *const [u8; DESTINATION_LENGTH],
    payload: *const u8,
    payload_len: usize,
    out: *mut u8,
    out_cap: usize,
    out_len: *mut usize,
) -> RsHandheldStatus {
    unsafe {
        rs_handheld_rns_packet_build_flagged(
            header_type,
            packet_type,
            destination_type,
            context,
            0,
            transport_id,
            destination_hash,
            payload,
            payload_len,
            out,
            out_cap,
            out_len,
        )
    }
}

#[unsafe(no_mangle)]
#[allow(clippy::too_many_arguments)]
pub unsafe extern "C" fn rs_handheld_rns_packet_build_flagged(
    header_type: i32,
    packet_type: i32,
    destination_type: i32,
    context: u8,
    context_flag: i32,
    transport_id: *const [u8; DESTINATION_LENGTH],
    destination_hash: *const [u8; DESTINATION_LENGTH],
    payload: *const u8,
    payload_len: usize,
    out: *mut u8,
    out_cap: usize,
    out_len: *mut usize,
) -> RsHandheldStatus {
    guard(|| {
        if destination_hash.is_null()
            || out.is_null()
            || out_len.is_null()
            || (payload.is_null() && payload_len != 0)
        {
            return RsHandheldStatus::ErrInvalidArg;
        }
        let (header_type, transport_type, transport_id) = match header_type {
            0 if transport_id.is_null() => (HeaderType::Header1, TransportType::Broadcast, None),
            1 if !transport_id.is_null() => (
                HeaderType::Header2,
                TransportType::Transport,
                Some(*unsafe { &*transport_id }),
            ),
            _ => return RsHandheldStatus::ErrInvalidArg,
        };
        let packet_type = match packet_type {
            0 => PacketType::Data,
            1 => PacketType::Announce,
            2 => PacketType::LinkRequest,
            3 => PacketType::Proof,
            _ => return RsHandheldStatus::ErrInvalidArg,
        };
        let destination_type = match destination_type {
            0 => DestinationType::Single,
            1 => DestinationType::Group,
            2 => DestinationType::Plain,
            3 => DestinationType::Link,
            _ => return RsHandheldStatus::ErrInvalidArg,
        };
        let payload = if payload_len == 0 {
            &[][..]
        } else {
            unsafe { core::slice::from_raw_parts(payload, payload_len) }
        };
        let header = PacketHeader {
            flags: PacketFlags {
                header_type,
                context_flag: context_flag != 0,
                transport_type,
                destination_type,
                packet_type,
            },
            hops: 0,
            transport_id,
            destination_hash: *unsafe { &*destination_hash },
            context: PacketContext::from_byte(context),
        };
        let raw = match build_packet(header, payload) {
            Ok(raw) => raw,
            Err(_) => return RsHandheldStatus::ErrCapacity,
        };
        if raw.len() > out_cap {
            return RsHandheldStatus::ErrCapacity;
        }
        unsafe { core::slice::from_raw_parts_mut(out, raw.len()) }.copy_from_slice(raw.as_slice());
        unsafe { *out_len = raw.len() };
        RsHandheldStatus::Ok
    })
}

#[unsafe(no_mangle)]
pub unsafe extern "C" fn rs_handheld_rns_auto_format_ipv6(
    address: *const [u8; 16],
    out: *mut c_char,
    out_cap: usize,
    out_len: *mut usize,
) -> RsHandheldStatus {
    guard(|| {
        if address.is_null() || out.is_null() || out_len.is_null() {
            return RsHandheldStatus::ErrInvalidArg;
        }
        if out_cap == 0 {
            return RsHandheldStatus::ErrCapacity;
        }
        let out = unsafe { core::slice::from_raw_parts_mut(out.cast::<u8>(), out_cap) };
        match rns_lite_core::format_ipv6(unsafe { &*address }, &mut out[..out_cap - 1]) {
            Ok(len) => {
                out[len] = 0;
                unsafe { *out_len = len };
                RsHandheldStatus::Ok
            }
            Err(AutoError::OutputTooSmall) => RsHandheldStatus::ErrCapacity,
        }
    })
}

#[unsafe(no_mangle)]
pub unsafe extern "C" fn rs_handheld_rns_auto_multicast_group(
    group_id: *const u8,
    group_id_len: usize,
    out: *mut [u8; 16],
) -> RsHandheldStatus {
    guard(|| {
        if out.is_null() || (group_id.is_null() && group_id_len != 0) {
            return RsHandheldStatus::ErrInvalidArg;
        }
        let group_id = if group_id_len == 0 {
            &[][..]
        } else {
            unsafe { core::slice::from_raw_parts(group_id, group_id_len) }
        };
        unsafe { *out = rns_lite_core::multicast_group_for(group_id) };
        RsHandheldStatus::Ok
    })
}

#[unsafe(no_mangle)]
pub unsafe extern "C" fn rs_handheld_rns_auto_beacon_token(
    group_id: *const u8,
    group_id_len: usize,
    address: *const [u8; 16],
    out: *mut [u8; 32],
) -> RsHandheldStatus {
    guard(|| {
        if address.is_null() || out.is_null() || (group_id.is_null() && group_id_len != 0) {
            return RsHandheldStatus::ErrInvalidArg;
        }
        let group_id = if group_id_len == 0 {
            &[][..]
        } else {
            unsafe { core::slice::from_raw_parts(group_id, group_id_len) }
        };
        unsafe { *out = rns_lite_core::beacon_token(group_id, &*address) };
        RsHandheldStatus::Ok
    })
}

#[unsafe(no_mangle)]
pub unsafe extern "C" fn rs_handheld_rns_packet_hash(
    raw: *const u8,
    raw_len: usize,
    header_type: i32,
    out: *mut [u8; 32],
) -> RsHandheldStatus {
    guard(|| {
        if raw.is_null() || out.is_null() || raw_len < 2 {
            return RsHandheldStatus::ErrInvalidArg;
        }
        let ht = match header_type {
            0 => HeaderType::Header1,
            1 => HeaderType::Header2,
            _ => return RsHandheldStatus::ErrInvalidArg,
        };

        let raw = unsafe { core::slice::from_raw_parts(raw, raw_len) };
        unsafe { *out = packet_hash(raw, ht) };
        RsHandheldStatus::Ok
    })
}

fn lifetime_token(lifetime: OutboundLifetime) -> [u8; RS_HANDHELD_TX_LIFETIME_BYTES] {
    let mut token = [0; RS_HANDHELD_TX_LIFETIME_BYTES];
    token[..OutboundLifetime::TOKEN_BYTES].copy_from_slice(&lifetime.to_token());
    token[92] = u8::MAX;
    token
}

#[allow(clippy::too_many_arguments)]
#[unsafe(no_mangle)]
pub unsafe extern "C" fn rs_handheld_rns_outbound_select(
    ctx: *mut RsHandheldRns,
    after_identity: u64,
    blocked_targets: u8,
    generations: *const [u32; 7],
    transfer: i32,
    out: *mut u8,
    out_cap: usize,
    out_len: *mut usize,
    out_identity: *mut u64,
    out_targets: *mut u8,
    out_generations: *mut [u32; 7],
    out_lifetime: *mut [u8; RS_HANDHELD_TX_LIFETIME_BYTES],
) -> RsHandheldStatus {
    guard(|| {
        if ctx.is_null()
            || generations.is_null()
            || out.is_null()
            || out_len.is_null()
            || out_identity.is_null()
            || out_targets.is_null()
            || out_generations.is_null()
            || out_lifetime.is_null()
            || blocked_targets & 0x80 != 0
            || !(transfer == 0 || (transfer == 1 && after_identity == 0 && blocked_targets == 0))
        {
            return RsHandheldStatus::ErrInvalidArg;
        }

        let generations = unsafe { *generations };
        let node = match unsafe { &mut *ctx }.node {
            Some(mut p) => unsafe { p.as_mut() },
            None => return RsHandheldStatus::ErrNotReady,
        };
        unsafe {
            *out_len = 0;
            *out_identity = 0;
            *out_targets = 0;
        }
        let Some(queued) =
            node.retained_outbound_select(after_identity, blocked_targets, generations)
        else {
            return RsHandheldStatus::Ok;
        };
        let length = queued.frame.packet.len();
        if length > out_cap {
            return RsHandheldStatus::ErrCapacity;
        }
        let identity = queued.delivery.identity;

        unsafe {
            core::ptr::copy_nonoverlapping(queued.frame.packet.as_slice().as_ptr(), out, length);
            *out_len = length;
            *out_identity = identity;
            *out_targets = queued.delivery.pending_targets;
            *out_generations = queued.delivery.interface_generations;
            *out_lifetime = lifetime_token(queued.frame.lifetime);
        }
        if transfer == 1 {
            node.retained_outbound_take(identity);
        }
        RsHandheldStatus::Ok
    })
}

#[unsafe(no_mangle)]
pub unsafe extern "C" fn rs_handheld_rns_outbound_ack(
    ctx: *mut RsHandheldRns,
    identity: u64,
    completed_targets: u8,
) -> RsHandheldStatus {
    guard(|| {
        if ctx.is_null() || identity == 0 || completed_targets & 0x80 != 0 {
            return RsHandheldStatus::ErrInvalidArg;
        }
        let node = match unsafe { &mut *ctx }.node {
            Some(mut p) => unsafe { p.as_mut() },
            None => return RsHandheldStatus::ErrNotReady,
        };
        if node.retained_outbound_ack(identity, completed_targets) {
            RsHandheldStatus::Ok
        } else {
            RsHandheldStatus::ErrRetry
        }
    })
}

#[unsafe(no_mangle)]
pub unsafe extern "C" fn rs_handheld_rns_outbound_retire_interface(
    ctx: *mut RsHandheldRns,
    interface: u8,
) -> RsHandheldStatus {
    guard(|| {
        if ctx.is_null() || interface >= 7 {
            return RsHandheldStatus::ErrInvalidArg;
        }
        let node = match unsafe { &mut *ctx }.node {
            Some(mut p) => unsafe { p.as_mut() },
            None => return RsHandheldStatus::ErrNotReady,
        };
        node.paths.ip_probe.retire(interface);
        node.retained_outbound_retire_interface(interface);
        RsHandheldStatus::Ok
    })
}

#[unsafe(no_mangle)]
pub unsafe extern "C" fn rs_handheld_rns_interface_replaced(
    ctx: *mut RsHandheldRns,
    interface: u8,
) -> RsHandheldStatus {
    guard(|| {
        if ctx.is_null() || interface >= 7 {
            return RsHandheldStatus::ErrInvalidArg;
        }
        let node = match unsafe { &mut *ctx }.node {
            Some(mut p) => unsafe { p.as_mut() },
            None => return RsHandheldStatus::ErrNotReady,
        };
        node.paths.ip_probe.retire(interface);
        node.retire_replaced_interface(interface);
        RsHandheldStatus::Ok
    })
}

#[unsafe(no_mangle)]
pub unsafe extern "C" fn rs_handheld_rns_capture_outbound_lifetime(
    ctx: *const RsHandheldRns,
    raw: *const u8,
    raw_len: usize,
    now_ms: u64,
    out_lifetime: *mut [u8; RS_HANDHELD_TX_LIFETIME_BYTES],
) -> RsHandheldStatus {

    unsafe { capture_outbound_lifetime(ctx, raw, raw_len, now_ms, None, out_lifetime) }
}

#[unsafe(no_mangle)]
pub unsafe extern "C" fn rs_handheld_rns_capture_outbound_lifetime_at(
    ctx: *const RsHandheldRns,
    raw: *const u8,
    raw_len: usize,
    now_ms: u64,
    born_ms: u64,
    max_wait_ms: u32,
    out_lifetime: *mut [u8; RS_HANDHELD_TX_LIFETIME_BYTES],
) -> RsHandheldStatus {

    unsafe {
        capture_outbound_lifetime(
            ctx,
            raw,
            raw_len,
            now_ms,
            Some((born_ms, max_wait_ms)),
            out_lifetime,
        )
    }
}

unsafe fn capture_outbound_lifetime(
    ctx: *const RsHandheldRns,
    raw: *const u8,
    raw_len: usize,
    now_ms: u64,
    retained_age: Option<(u64, u32)>,
    out_lifetime: *mut [u8; RS_HANDHELD_TX_LIFETIME_BYTES],
) -> RsHandheldStatus {
    guard(|| {
        if ctx.is_null()
            || raw.is_null()
            || out_lifetime.is_null()
            || raw_len > rns_lite_core::constants::MTU
        {
            return RsHandheldStatus::ErrInvalidArg;
        }

        let ctx = unsafe { &*ctx };
        let raw = unsafe { core::slice::from_raw_parts(raw, raw_len) };
        let node = match ctx.node {
            Some(p) => unsafe { p.as_ref() },
            None => return RsHandheldStatus::ErrNotReady,
        };
        let mut lifetime = match node.local_outbound_lifetime(raw, now_ms) {
            Ok(value) => value,
            Err(_) => return RsHandheldStatus::ErrInvalidArg,
        };
        if let Some((born_ms, max_wait_ms)) = retained_age {
            if max_wait_ms == 0
                || u64::from(max_wait_ms) > rns_lite_core::transport::OUTBOUND_MAX_AGE_MS
                || now_ms < born_ms
            {
                return RsHandheldStatus::ErrInvalidArg;
            }
            let Some(deadline) = born_ms.checked_add(u64::from(max_wait_ms)) else {
                return RsHandheldStatus::ErrInvalidArg;
            };
            lifetime.enqueued_ms = born_ms;
            lifetime.expires_ms = lifetime.expires_ms.min(deadline);
            if now_ms >= lifetime.expires_ms {
                return RsHandheldStatus::ErrNotReady;
            }
        }
        let view = match PacketView::parse(raw) {
            Ok(value) => value,
            Err(_) => return RsHandheldStatus::ErrInvalidArg,
        };
        let mut token = lifetime_token(lifetime);
        let link_id = if view.header.flags.destination_type == DestinationType::Link {
            Some(view.header.destination_hash)
        } else if view.header.flags.packet_type == PacketType::LinkRequest {
            Some(rns_link::compute_link_id(
                &view.header.destination_hash,
                view.payload,
            ))
        } else {
            None
        };
        if let Some(id) = link_id {
            let Some(index) = ctx.link_ids.iter().position(|slot| *slot == Some(id)) else {
                return RsHandheldStatus::ErrNotReady;
            };
            token[88..92].copy_from_slice(&ctx.link_generations[index].to_le_bytes());
            token[92] = index as u8;

            token[93] = u8::from(view.header.context == PacketContext::LinkClose);
            let resource_direction = match view.header.context {
                PacketContext::Resource
                | PacketContext::ResourceAdv
                | PacketContext::ResourceHmu => Some(0),
                PacketContext::ResourceReq => Some(1),
                _ => None,
            };
            if let Some(direction) = resource_direction {
                let active = if direction == 0 {
                    ctx.resource_out.is_some()
                } else {
                    ctx.resource_in.is_some()
                };
                if !active {
                    return RsHandheldStatus::ErrNotReady;
                }
                token[96..100].copy_from_slice(&ctx.resource_generations[direction].to_le_bytes());
                token[100] = direction as u8 + 1;
            }

        }

        unsafe { *out_lifetime = token };
        RsHandheldStatus::Ok
    })
}

#[unsafe(no_mangle)]
pub unsafe extern "C" fn rs_handheld_rns_outbound_lifetime_is_live(
    ctx: *const RsHandheldRns,
    lifetime: *const [u8; RS_HANDHELD_TX_LIFETIME_BYTES],
    interface_id: u8,
    now_ms: u64,
    out_live: *mut i32,
) -> RsHandheldStatus {
    guard(|| {
        if ctx.is_null() || lifetime.is_null() || out_live.is_null() {
            return RsHandheldStatus::ErrInvalidArg;
        }

        let ctx = unsafe { &*ctx };
        let token = unsafe { &*lifetime };
        let Some(lifetime) = OutboundLifetime::from_token(token[..88].try_into().unwrap()) else {
            return RsHandheldStatus::ErrInvalidArg;
        };
        if token[94..96] != [0; 2] || token[93] > 1 || token[101..104] != [0; 3] {
            return RsHandheldStatus::ErrInvalidArg;
        }
        let generation = u32::from_le_bytes(token[88..92].try_into().unwrap());
        let link_live = if token[92] == u8::MAX {
            if generation != 0 || token[93] != 0 {
                return RsHandheldStatus::ErrInvalidArg;
            }
            true
        } else {
            let index = usize::from(token[92]);
            if index >= LOCAL_LINK_SLOTS || generation == 0 {
                return RsHandheldStatus::ErrInvalidArg;
            }
            ctx.link_generations[index] == generation
                && (ctx.link_ids[index].is_some() || token[93] == 1)
        };
        let resource_generation = u32::from_le_bytes(token[96..100].try_into().unwrap());
        let resource_live = match token[100] {
            0 if resource_generation == 0 => true,
            1 | 2 if resource_generation != 0 && token[92] != u8::MAX && token[93] == 0 => {
                let index = usize::from(token[100] - 1);
                ctx.resource_generations[index] == resource_generation
                    && if index == 0 {
                        ctx.resource_out.is_some()
                    } else {
                        ctx.resource_in.is_some()
                    }
            }
            _ => return RsHandheldStatus::ErrInvalidArg,
        };
        let node = match ctx.node {
            Some(p) => unsafe { p.as_ref() },
            None => return RsHandheldStatus::ErrNotReady,
        };

        unsafe {
            *out_live = i32::from(
                link_live
                    && resource_live
                    && node.outbound_lifetime_is_live(interface_id, lifetime, now_ms),
            )
        };
        RsHandheldStatus::Ok
    })
}

#[unsafe(no_mangle)]
pub unsafe extern "C" fn rs_handheld_rns_tick(
    ctx: *mut RsHandheldRns,
    now_ms: u64,
) -> RsHandheldStatus {
    guard(|| {
        if ctx.is_null() {
            return RsHandheldStatus::ErrInvalidArg;
        }

        match unsafe { &mut *ctx }.node {
            Some(mut p) => {
                unsafe { p.as_mut() }.tick(now_ms);
                RsHandheldStatus::Ok
            }
            None => RsHandheldStatus::ErrNotReady,
        }
    })
}

#[unsafe(no_mangle)]
pub unsafe extern "C" fn rs_handheld_rns_has_path(
    ctx: *const RsHandheldRns,
    destination_hash: *const [u8; DESTINATION_LENGTH],
    now_ms: u64,
    out_has_path: *mut i32,
) -> RsHandheldStatus {
    guard(|| {
        if ctx.is_null() || destination_hash.is_null() || out_has_path.is_null() {
            return RsHandheldStatus::ErrInvalidArg;
        }

        match unsafe { &*ctx }.node {
            Some(p) => {
                let node = unsafe { p.as_ref() };
                let has = node.has_path(unsafe { &*destination_hash }, now_ms);
                unsafe { *out_has_path = has as i32 };
                RsHandheldStatus::Ok
            }
            None => RsHandheldStatus::ErrNotReady,
        }
    })
}

#[unsafe(no_mangle)]
pub unsafe extern "C" fn rs_handheld_rns_path_count(
    ctx: *const RsHandheldRns,
    now_ms: u64,
    out_count: *mut u32,
) -> RsHandheldStatus {
    guard(|| {
        if ctx.is_null() || out_count.is_null() {
            return RsHandheldStatus::ErrInvalidArg;
        }

        match unsafe { &*ctx }.node {
            Some(p) => {
                let node = unsafe { p.as_ref() };
                unsafe { *out_count = node.path_count(now_ms) as u32 };
                RsHandheldStatus::Ok
            }
            None => RsHandheldStatus::ErrNotReady,
        }
    })
}

#[unsafe(no_mangle)]
pub unsafe extern "C" fn rs_handheld_rns_path_info(
    ctx: *const RsHandheldRns,
    destination_hash: *const [u8; DESTINATION_LENGTH],
    now_ms: u64,
    out_has_path: *mut i32,
    out_hops: *mut u8,
    out_next_hop: *mut [u8; DESTINATION_LENGTH],
    out_has_next_hop: *mut i32,
    out_public_key: *mut [u8; PUBLIC_KEY_LENGTH],
) -> RsHandheldStatus {
    guard(|| {
        if ctx.is_null()
            || destination_hash.is_null()
            || out_has_path.is_null()
            || out_hops.is_null()
            || out_next_hop.is_null()
            || out_has_next_hop.is_null()
        {
            return RsHandheldStatus::ErrInvalidArg;
        }

        let node = match unsafe { &*ctx }.node {
            Some(p) => unsafe { p.as_ref() },
            None => return RsHandheldStatus::ErrNotReady,
        };
        match node.path(unsafe { &*destination_hash }, now_ms) {
            Some(entry) => unsafe {
                *out_has_path = 1;
                *out_hops = entry.hops;
                match entry.next_hop {
                    Some(nh) => {
                        *out_next_hop = nh;
                        *out_has_next_hop = 1;
                    }
                    None => {
                        *out_next_hop = [0u8; DESTINATION_LENGTH];
                        *out_has_next_hop = 0;
                    }
                }
                if !out_public_key.is_null() {
                    *out_public_key = entry.public_key;
                }
            },
            None => unsafe {
                *out_has_path = 0;
                *out_hops = 0;
                *out_next_hop = [0u8; DESTINATION_LENGTH];
                *out_has_next_hop = 0;
            },
        }
        RsHandheldStatus::Ok
    })
}

#[unsafe(no_mangle)]
pub unsafe extern "C" fn rs_handheld_rns_route(
    ctx: *const RsHandheldRns,
    destination_hash: *const [u8; DESTINATION_LENGTH],
    now_ms: u64,
    out_route: *mut RsHandheldRoute,
) -> RsHandheldStatus {
    unsafe { route_inner(ctx, destination_hash, now_ms, out_route, false) }
}

#[unsafe(no_mangle)]
pub unsafe extern "C" fn rs_handheld_rns_rrc_route(
    ctx: *const RsHandheldRns,
    destination_hash: *const [u8; DESTINATION_LENGTH],
    now_ms: u64,
    out_route: *mut RsHandheldRoute,
) -> RsHandheldStatus {
    unsafe { route_inner(ctx, destination_hash, now_ms, out_route, true) }
}

unsafe fn route_inner(
    ctx: *const RsHandheldRns,
    destination_hash: *const [u8; DESTINATION_LENGTH],
    now_ms: u64,
    out_route: *mut RsHandheldRoute,
    rrc: bool,
) -> RsHandheldStatus {
    guard(|| {
        if ctx.is_null() || destination_hash.is_null() || out_route.is_null() {
            return RsHandheldStatus::ErrInvalidArg;
        }
        let node = match unsafe { &*ctx }.node {
            Some(p) => unsafe { p.as_ref() },
            None => return RsHandheldStatus::ErrNotReady,
        };
        let broadcast = RsHandheldRoute {
            kind: ROUTE_BROADCAST,
            interface_id: 0,
            header_type: 0,
            next_hop: [0; DESTINATION_LENGTH],
            hops: 0,
        };
        let dest = unsafe { &*destination_hash };
        let path = node.path(dest, now_ms);
        if rrc && path.is_some_and(|p| p.interface_id == 0) {
            if let Some((id, next_hop, hops)) = node.paths.ip_candidate(dest, now_ms) {
                unsafe {
                    *out_route = RsHandheldRoute {
                        kind: ROUTE_DIRECT,
                        interface_id: id,
                        header_type: u8::from(hops > 1),
                        next_hop: if hops > 1 { next_hop } else { [0; DESTINATION_LENGTH] },
                        hops,
                    };
                }
                return RsHandheldStatus::Ok;
            }
        }
        let route = match path {
            Some(entry) if entry.hops <= 1 => RsHandheldRoute {
                kind: ROUTE_DIRECT,
                interface_id: entry.interface_id,
                header_type: 0,
                next_hop: [0; DESTINATION_LENGTH],
                hops: entry.hops,
            },
            Some(entry) => match entry.next_hop {
                Some(next_hop) => RsHandheldRoute {
                    kind: ROUTE_DIRECT,
                    interface_id: entry.interface_id,
                    header_type: 1,
                    next_hop,
                    hops: entry.hops,
                },
                None => broadcast,
            },
            None => broadcast,
        };
        unsafe { *out_route = route };
        RsHandheldStatus::Ok
    })
}

#[unsafe(no_mangle)]
pub unsafe extern "C" fn rs_handheld_rns_drop_path(
    ctx: *mut RsHandheldRns,
    destination_hash: *const [u8; DESTINATION_LENGTH],
) -> RsHandheldStatus {
    guard(|| {
        if ctx.is_null() || destination_hash.is_null() {
            return RsHandheldStatus::ErrInvalidArg;
        }
        let node = match unsafe { &mut *ctx }.node {
            Some(mut p) => unsafe { p.as_mut() },
            None => return RsHandheldStatus::ErrNotReady,
        };
        node.drop_path(unsafe { &*destination_hash });
        RsHandheldStatus::Ok
    })
}

#[unsafe(no_mangle)]
pub unsafe extern "C" fn rs_handheld_rns_set_interface_gravity(
    ctx: *mut RsHandheldRns,
    interface_id: u8,
    gravity: i32,
) -> RsHandheldStatus {
    guard(|| {
        if ctx.is_null() || interface_id >= 7 {
            return RsHandheldStatus::ErrInvalidArg;
        }
        let Some(mut ptr) = (unsafe { (*ctx).node }) else {
            return RsHandheldStatus::ErrNotReady;
        };
        unsafe { ptr.as_mut() }.paths.gravity[interface_id as usize] = gravity;
        RsHandheldStatus::Ok
    })
}

#[unsafe(no_mangle)]
pub unsafe extern "C" fn rs_handheld_rns_request_path(
    ctx: *mut RsHandheldRns,
    destination_hash: *const [u8; DESTINATION_LENGTH],
    tag: *const [u8; DESTINATION_LENGTH],
    interface_id: u8,
    now_ms: u64,
) -> RsHandheldStatus {
    unsafe { request_path_inner(ctx, destination_hash, tag, interface_id, false, now_ms) }
}

#[unsafe(no_mangle)]
pub unsafe extern "C" fn rs_handheld_rns_request_path_on(
    ctx: *mut RsHandheldRns,
    destination_hash: *const [u8; DESTINATION_LENGTH],
    tag: *const [u8; DESTINATION_LENGTH],
    interface_id: u8,
    now_ms: u64,
) -> RsHandheldStatus {
    if interface_id >= 7 {
        return RsHandheldStatus::ErrInvalidArg;
    }
    unsafe { request_path_inner(ctx, destination_hash, tag, interface_id, true, now_ms) }
}

unsafe fn request_path_inner(
    ctx: *mut RsHandheldRns,
    destination_hash: *const [u8; DESTINATION_LENGTH],
    tag: *const [u8; DESTINATION_LENGTH],
    interface_id: u8,
    directed: bool,
    now_ms: u64,
) -> RsHandheldStatus {
    guard(|| {
        if ctx.is_null() || destination_hash.is_null() || tag.is_null() {
            return RsHandheldStatus::ErrInvalidArg;
        }

        let node = match unsafe { &mut *ctx }.node {
            Some(mut p) => unsafe { p.as_mut() },
            None => return RsHandheldStatus::ErrNotReady,
        };
        match node.request_path_scoped(
            unsafe { &*destination_hash },
            unsafe { &*tag },
            interface_id,
            directed,
            now_ms,
        ) {
            Ok(PathRequestOutcome::Queued) => RsHandheldStatus::Ok,
            Ok(PathRequestOutcome::AwaitingStamp) => RsHandheldStatus::Pending,
            Err(TransportError::StampQueueFull | TransportError::Backpressure) => {
                RsHandheldStatus::ErrCapacity
            }
            Err(_) => RsHandheldStatus::ErrInternal,
        }
    })
}

#[unsafe(no_mangle)]
pub unsafe extern "C" fn rs_handheld_rns_transport_stats(
    ctx: *const RsHandheldRns,
    out_stats: *mut RsHandheldTransportStats,
) -> RsHandheldStatus {
    guard(|| {
        if ctx.is_null() || out_stats.is_null() {
            return RsHandheldStatus::ErrInvalidArg;
        }

        match unsafe { &*ctx }.node {
            Some(p) => {
                let node = unsafe { p.as_ref() };
                let s: TransportStats = node.stats();
                let out = unsafe { &mut *out_stats };
                out.accepted = s.accepted;
                out.duplicates = s.duplicates;
                out.learned_announces = s.learned_announces;
                out.queued_outbound = s.queued_outbound;
                out.dropped = s.dropped;
                out.validation_failures = s.validation_failures;
                out.outbound_dropped = s.outbound_dropped;
                out.announces_rate_dropped = s.announces_rate_dropped;
                out.outbound_len = node.outbound_len() as u32;
                RsHandheldStatus::Ok
            }
            None => RsHandheldStatus::ErrNotReady,
        }
    })
}

#[unsafe(no_mangle)]
pub unsafe extern "C" fn rs_handheld_rns_set_announce_budget(
    ctx: *mut RsHandheldRns,
    steady_per_sec: u16,
    grace_per_sec: u16,
) -> RsHandheldStatus {
    guard(|| {
        if ctx.is_null() {
            return RsHandheldStatus::ErrInvalidArg;
        }
        let node = match unsafe { &mut *ctx }.node {
            Some(mut p) => unsafe { p.as_mut() },
            None => return RsHandheldStatus::ErrNotReady,
        };
        node.set_announce_budget(steady_per_sec, grace_per_sec);
        RsHandheldStatus::Ok
    })
}

pub(super) fn known_destination_status(error: KnownDestinationError) -> RsHandheldStatus {
    match error {
        KnownDestinationError::EmptyCapacity
        | KnownDestinationError::OutputTooSmall
        | KnownDestinationError::CountTooLarge => RsHandheldStatus::ErrCapacity,
        KnownDestinationError::KeyConflict
        | KnownDestinationError::DestinationHashMismatch
        | KnownDestinationError::DuplicateDestination => RsHandheldStatus::ErrCrypto,
        KnownDestinationError::InvalidHeader
        | KnownDestinationError::UnsupportedVersion
        | KnownDestinationError::InvalidLength
        | KnownDestinationError::InvalidLinkCost => RsHandheldStatus::ErrInvalidArg,
    }
}

#[unsafe(no_mangle)]
pub unsafe extern "C" fn rs_handheld_rns_known_dest_recall(
    ctx: *mut RsHandheldRns,
    destination_hash: *const [u8; DESTINATION_LENGTH],
    out_public_key: *mut [u8; PUBLIC_KEY_LENGTH],
    out_found: *mut i32,
) -> RsHandheldStatus {
    guard(|| {
        if ctx.is_null()
            || destination_hash.is_null()
            || out_public_key.is_null()
            || out_found.is_null()
        {
            return RsHandheldStatus::ErrInvalidArg;
        }
        let node = match unsafe { &mut *ctx }.node {
            Some(mut p) => unsafe { p.as_mut() },
            None => return RsHandheldStatus::ErrNotReady,
        };
        match node.known_destination_recall(unsafe { &*destination_hash }) {
            Some(public_key) => unsafe {
                *out_public_key = public_key;
                *out_found = 1;
            },
            None => unsafe {
                *out_public_key = [0; PUBLIC_KEY_LENGTH];
                *out_found = 0;
            },
        }
        RsHandheldStatus::Ok
    })
}

#[unsafe(no_mangle)]
pub unsafe extern "C" fn rs_handheld_rns_known_dest_learn(
    ctx: *mut RsHandheldRns,
    destination_hash: *const [u8; DESTINATION_LENGTH],
    public_key: *const [u8; PUBLIC_KEY_LENGTH],
    now_ms: u64,
    out_changed: *mut i32,
) -> RsHandheldStatus {
    guard(|| {
        if ctx.is_null()
            || destination_hash.is_null()
            || public_key.is_null()
            || out_changed.is_null()
        {
            return RsHandheldStatus::ErrInvalidArg;
        }
        let node = match unsafe { &mut *ctx }.node {
            Some(mut p) => unsafe { p.as_mut() },
            None => return RsHandheldStatus::ErrNotReady,
        };
        match node.known_destination_learn(
            unsafe { *destination_hash },
            unsafe { *public_key },
            now_ms,
        ) {
            Ok(changed) => {
                unsafe { *out_changed = i32::from(changed) };
                RsHandheldStatus::Ok
            }
            Err(error) => known_destination_status(error),
        }
    })
}

#[unsafe(no_mangle)]
pub unsafe extern "C" fn rs_handheld_rns_known_dest_count(
    ctx: *const RsHandheldRns,
    out_count: *mut u32,
) -> RsHandheldStatus {
    guard(|| {
        if ctx.is_null() || out_count.is_null() {
            return RsHandheldStatus::ErrInvalidArg;
        }
        let node = match unsafe { &*ctx }.node {
            Some(p) => unsafe { p.as_ref() },
            None => return RsHandheldStatus::ErrNotReady,
        };
        unsafe { *out_count = node.known_destination_count() as u32 };
        RsHandheldStatus::Ok
    })
}

#[unsafe(no_mangle)]
pub unsafe extern "C" fn rs_handheld_rns_known_dest_export(
    ctx: *const RsHandheldRns,
    out: *mut u8,
    out_cap: usize,
    out_len: *mut usize,
) -> RsHandheldStatus {
    guard(|| {
        if ctx.is_null() || out.is_null() || out_len.is_null() {
            return RsHandheldStatus::ErrInvalidArg;
        }
        let node = match unsafe { &*ctx }.node {
            Some(p) => unsafe { p.as_ref() },
            None => return RsHandheldStatus::ErrNotReady,
        };
        let out = unsafe { core::slice::from_raw_parts_mut(out, out_cap) };
        match node.known_destinations_export_into(out) {
            Ok(len) => {
                unsafe { *out_len = len };
                RsHandheldStatus::Ok
            }
            Err(error) => known_destination_status(error),
        }
    })
}

#[unsafe(no_mangle)]
pub unsafe extern "C" fn rs_handheld_rns_known_dest_import(
    ctx: *mut RsHandheldRns,
    blob: *const u8,
    blob_len: usize,
    now_ms: u64,
) -> RsHandheldStatus {
    guard(|| {
        if ctx.is_null() || blob.is_null() {
            return RsHandheldStatus::ErrInvalidArg;
        }
        let node = match unsafe { &mut *ctx }.node {
            Some(mut p) => unsafe { p.as_mut() },
            None => return RsHandheldStatus::ErrNotReady,
        };
        let blob = unsafe { core::slice::from_raw_parts(blob, blob_len) };
        match node.known_destinations_import(blob, now_ms) {
            Ok(()) => RsHandheldStatus::Ok,
            Err(error) => known_destination_status(error),
        }
    })
}
