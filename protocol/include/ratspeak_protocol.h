#ifndef RATSPEAK_PROTOCOL_H
#define RATSPEAK_PROTOCOL_H

#include <stdint.h>
#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef enum rs_handheld_status {
    RS_HANDHELD_OK = 0,
    RS_HANDHELD_ERR_INVALID_ARG = 1,
    RS_HANDHELD_ERR_CAPACITY = 2,
    RS_HANDHELD_ERR_CRYPTO = 3,
    RS_HANDHELD_ERR_NOT_READY = 4,
    RS_HANDHELD_ERR_UNSUPPORTED = 5,

    RS_HANDHELD_ERR_RETRY = 6,

    RS_HANDHELD_ERR_SOURCE_UNKNOWN = 7,

    RS_HANDHELD_PENDING = 8,
    RS_HANDHELD_ERR_INTERNAL = 255
} rs_handheld_status_t;

typedef struct rs_handheld_rns rs_handheld_rns_t;

typedef struct RsHandheldStamp rs_handheld_stamp_t;
typedef struct rs_handheld_stamp_progress {
    uint64_t attempts;
    uint8_t stamp[32];
    uint16_t completed_rounds, total_rounds;
    uint16_t value_fp;
    uint8_t state;
} rs_handheld_stamp_progress_t;

#define RS_HANDHELD_STAMP_COST_MAX_FP 5120u
rs_handheld_status_t rs_handheld_stamp_create(const uint8_t material[32], uint8_t kind,
    uint16_t cost_fp, const uint8_t seed[32], uint64_t attempt_limit, rs_handheld_stamp_t **out);

rs_handheld_status_t rs_handheld_stamp_step(rs_handheld_stamp_t *job, uint16_t rounds,
    uint32_t attempts, rs_handheld_stamp_progress_t *out);
rs_handheld_status_t rs_handheld_stamp_cancel(rs_handheld_stamp_t *job);
void rs_handheld_stamp_destroy(rs_handheld_stamp_t *job);

rs_handheld_status_t rs_handheld_lxmf_relay_size(size_t packed_length, uint8_t recipient_stamp,
    size_t *entry_length, size_t *upload_length);
rs_handheld_status_t rs_handheld_lxmf_append_stamp(uint8_t *buffer, size_t length,
    size_t capacity, const uint8_t stamp[32], size_t *out_length);
rs_handheld_status_t rs_handheld_lxmf_relay_encrypt(const rs_handheld_rns_t *ctx,
    const uint8_t recipient[64], uint64_t wall_secs, uint64_t uptime_ms,
    const uint8_t ephemeral[32], const uint8_t iv[16], uint8_t *buffer,
    size_t length, size_t capacity, size_t *out_length, uint8_t transient_id[32]);
rs_handheld_status_t rs_handheld_lxmf_transient_id(const uint8_t *data, size_t length, uint8_t out[32]);
rs_handheld_status_t rs_handheld_lxmf_relay_upload(uint8_t *buffer, size_t encrypted_length,
    size_t capacity, double timestamp, const uint8_t stamp[32], size_t *out_length);

rs_handheld_status_t rs_handheld_lxmf_relay_decrypt(const rs_handheld_rns_t *ctx,
    uint8_t *buffer, size_t length, size_t *out_length, uint8_t transient_id[32]);
rs_handheld_status_t rs_handheld_lxmf_available_first(const uint8_t *data, size_t length,
                                                    uint8_t id[32], uint32_t *count);
rs_handheld_status_t rs_handheld_lxmf_available_at(const uint8_t *data, size_t length, uint32_t index,
                                                 uint8_t id[32], uint32_t *count);
rs_handheld_status_t rs_handheld_lxmf_fetched_view(const uint8_t *data, size_t length,
    size_t *offset, size_t *entry_length);

const char *rs_handheld_rns_version(void);

rs_handheld_status_t rs_handheld_rns_init(rs_handheld_rns_t **out);

rs_handheld_status_t rs_handheld_rns_status(const rs_handheld_rns_t *ctx);

void rs_handheld_rns_shutdown(rs_handheld_rns_t *ctx);

rs_handheld_status_t rs_handheld_rns_validate_identity(const uint8_t private_key[64],
                                             uint8_t out_identity_hash[16],
                                             uint8_t out_public_key[64]);

rs_handheld_status_t rs_handheld_rns_create_identity(const uint8_t entropy[64],
                                           uint8_t out_private_key[64],
                                           uint8_t out_identity_hash[16]);

rs_handheld_status_t rs_handheld_rns_load_identity(rs_handheld_rns_t *ctx, const uint8_t private_key[64]);

rs_handheld_status_t rs_handheld_rns_identity_hash(const rs_handheld_rns_t *ctx, uint8_t out[16]);

rs_handheld_status_t rs_handheld_rns_destination_hash(const rs_handheld_rns_t *ctx, uint8_t out[16]);

rs_handheld_status_t rs_handheld_rns_export_identity(const rs_handheld_rns_t *ctx, uint8_t out[64]);

#define RS_HANDHELD_ANNOUNCE_MAX_APP_DATA 333u

typedef struct rs_handheld_announce_event {
    uint8_t  destination_hash[16];
    uint8_t  identity_hash[16];
    uint8_t  public_key[64];
    int32_t  has_ratchet;
    uint8_t  ratchet[32];
    uint32_t app_data_len;
    uint8_t  app_data[RS_HANDHELD_ANNOUNCE_MAX_APP_DATA];
} rs_handheld_announce_event_t;

typedef struct rs_handheld_propagation_node {
    int64_t timebase;
    uint64_t transfer_limit_kb;
    uint64_t sync_limit_kb;
    uint16_t stamp_cost_fp;
    uint16_t stamp_flex_fp;
    uint16_t peering_cost_fp;
    uint8_t enabled;
    uint8_t name[64];
} rs_handheld_propagation_node_t;

rs_handheld_status_t rs_handheld_lxmf_propagation_node(const uint8_t *data, size_t length,
                                                     rs_handheld_propagation_node_t *out);

rs_handheld_status_t rs_handheld_lxmf_get_request(double timestamp, uint8_t operation,
    const uint8_t transient_id[32], uint16_t limit_bytes, uint8_t *out, size_t capacity, size_t *length);

rs_handheld_status_t rs_handheld_lxmf_response_view(const uint8_t *data, size_t length,
    const uint8_t request_id[16], size_t *offset, size_t *value_length);

rs_handheld_status_t rs_handheld_lxmf_delivery_cost(const uint8_t *data, size_t length,
                                                uint8_t *known, uint16_t *cost_fp);

rs_handheld_status_t rs_handheld_rns_announce(const rs_handheld_rns_t *ctx,
                                    const uint8_t rng_seed[5], uint64_t announce_order,
                                    const uint8_t ratchet[32],
                                    const uint8_t *app_data, size_t app_data_len,
                                    uint8_t *out, size_t out_cap, size_t *out_len,
                                    uint8_t out_dest_hash[16]);

rs_handheld_status_t rs_handheld_rns_announce_ingest(const uint8_t *data, size_t data_len,
                                           const uint8_t dest_hash[16], int32_t context_flag,
                                           const uint8_t known_public_key[64],
                                           rs_handheld_announce_event_t *out_event);

#define RS_HANDHELD_PROFILE_SMALL 0
#define RS_HANDHELD_PROFILE_MICRO 1

#define RS_HANDHELD_IFACE_MODE_FULL         0x01
#define RS_HANDHELD_IFACE_MODE_ACCESS_POINT 0x08
#define RS_HANDHELD_IFACE_MODE_ROAMING      0x10
#define RS_HANDHELD_IFACE_MODE_BOUNDARY     0x20
#define RS_HANDHELD_IFACE_MODE_GATEWAY      0x40

size_t rs_handheld_rns_transport_size(int32_t profile);

size_t rs_handheld_rns_transport_align(int32_t profile);

#define RS_HANDHELD_INGEST_ACCEPTED               0
#define RS_HANDHELD_INGEST_DUPLICATE              1
#define RS_HANDHELD_INGEST_LEARNED_ANNOUNCE       2
#define RS_HANDHELD_INGEST_SCHEDULED_ANNOUNCE     3
#define RS_HANDHELD_INGEST_ANSWERED_PATH_REQUEST  4
#define RS_HANDHELD_INGEST_FORWARDED_PATH_REQUEST 5
#define RS_HANDHELD_INGEST_FORWARDED_TRANSPORT    6
#define RS_HANDHELD_INGEST_FORWARDED_PROOF        7
#define RS_HANDHELD_INGEST_DROPPED                8

#define RS_HANDHELD_INGEST_LOCAL_FRAME            9

#define RS_HANDHELD_INGEST_PATH_REQUEST_SELF     10

#define RS_HANDHELD_INGEST_ANNOUNCE_OTHER        11

#define RS_HANDHELD_INGEST_ANNOUNCE_IGNORED      12

#define RS_HANDHELD_INGEST_ANNOUNCE_PROPAGATION  13
#define RS_HANDHELD_INGEST_ANNOUNCE_RRC          14

typedef struct rs_handheld_transport_stats {
    uint64_t accepted;
    uint64_t duplicates;
    uint64_t learned_announces;
    uint64_t queued_outbound;
    uint64_t dropped;
    uint64_t validation_failures;
    uint64_t outbound_dropped;
    uint64_t announces_rate_dropped;
    uint32_t outbound_len;
} rs_handheld_transport_stats_t;

#define RS_HANDHELD_ROUTE_BROADCAST 0
#define RS_HANDHELD_ROUTE_DIRECT    1

typedef struct rs_handheld_route {
    int32_t kind;
    uint8_t interface_id;
    uint8_t header_type;
    uint8_t next_hop[16];
    uint8_t hops;
} rs_handheld_route_t;

#define RS_HANDHELD_KNOWN_DESTINATIONS_BLOB_MAX 11527u

rs_handheld_status_t rs_handheld_rns_open_transport(rs_handheld_rns_t *ctx, int32_t profile,
                                          const uint8_t transport_id[16],
                                          int32_t transport_enabled,
                                          uint8_t *buf, size_t buf_len);

#define RS_HANDHELD_LOCAL_FRAME_PAYLOAD_MAX 500u

typedef struct rs_handheld_local_frame {
    uint8_t  packet_type;
    uint8_t  context;
    uint8_t  header_type;
    uint8_t  hops;
    uint8_t  destination_hash[16];
    uint8_t  packet_hash[32];
    uint32_t payload_len;
    uint8_t  payload[RS_HANDHELD_LOCAL_FRAME_PAYLOAD_MAX];
} rs_handheld_local_frame_t;

rs_handheld_status_t rs_handheld_rns_packet_ingest(rs_handheld_rns_t *ctx, const uint8_t *raw, size_t raw_len,
                                         uint8_t interface_id, uint64_t now_ms,
                                         int32_t *out_action, rs_handheld_announce_event_t *out_event,
                                         rs_handheld_local_frame_t *out_local);

rs_handheld_status_t rs_handheld_rns_update_interface(rs_handheld_rns_t *ctx,
    uint8_t interface_id, uint32_t generation, int32_t interface_mode,
    uint32_t bitrate_bps, uint8_t outbound);

rs_handheld_status_t rs_handheld_rns_update_interface_capacity(rs_handheld_rns_t *ctx,
    uint8_t interface_id, uint32_t generation, uint16_t clear_mtu);

rs_handheld_status_t rs_handheld_rns_packet_ingest_with_mode(rs_handheld_rns_t *ctx,
                                         const uint8_t *raw, size_t raw_len,
                                         uint8_t interface_id, int32_t interface_mode,
                                         uint64_t now_ms, int32_t *out_action,
                                         rs_handheld_announce_event_t *out_event,
                                         rs_handheld_local_frame_t *out_local);

rs_handheld_status_t rs_handheld_rns_take_own_path_request_tag(rs_handheld_rns_t *ctx,
                                                    uint8_t out_tag[16], size_t *out_tag_len);

rs_handheld_status_t rs_handheld_rns_link_register(rs_handheld_rns_t *ctx, const uint8_t link_id[16]);
rs_handheld_status_t rs_handheld_rns_link_unregister(rs_handheld_rns_t *ctx, const uint8_t link_id[16]);

rs_handheld_status_t rs_handheld_rns_packet_build(int32_t header_type, int32_t packet_type,
                                      int32_t destination_type, uint8_t context,
                                      const uint8_t transport_id[16],
                                      const uint8_t destination_hash[16],
                                      const uint8_t *payload, size_t payload_len,
                                      uint8_t *out, size_t out_cap, size_t *out_len);

rs_handheld_status_t rs_handheld_rns_packet_build_flagged(int32_t header_type, int32_t packet_type,
                                      int32_t destination_type, uint8_t context, int32_t context_flag,
                                      const uint8_t transport_id[16],
                                      const uint8_t destination_hash[16],
                                      const uint8_t *payload, size_t payload_len,
                                      uint8_t *out, size_t out_cap, size_t *out_len);

rs_handheld_status_t rs_handheld_rns_auto_format_ipv6(const uint8_t address[16], char *out,
                                          size_t out_cap, size_t *out_len);
rs_handheld_status_t rs_handheld_rns_auto_multicast_group(const uint8_t *group_id,
                                              size_t group_id_len, uint8_t out[16]);
rs_handheld_status_t rs_handheld_rns_auto_beacon_token(const uint8_t *group_id,
                                           size_t group_id_len, const uint8_t address[16],
                                           uint8_t out[32]);

rs_handheld_status_t rs_handheld_rns_packet_hash(const uint8_t *raw, size_t raw_len,
                                       int32_t header_type, uint8_t out[32]);

#define RS_HANDHELD_TX_LIFETIME_BYTES 104

rs_handheld_status_t rs_handheld_rns_outbound_select(rs_handheld_rns_t *ctx,
    uint64_t after_identity, uint8_t blocked_targets, const uint32_t generations[7],
    int32_t transfer, uint8_t *out, size_t out_cap, size_t *out_len,
    uint64_t *out_identity, uint8_t *out_targets, uint32_t out_generations[7],
    uint8_t out_lifetime[RS_HANDHELD_TX_LIFETIME_BYTES]);

rs_handheld_status_t rs_handheld_rns_outbound_ack(rs_handheld_rns_t *ctx,
    uint64_t identity, uint8_t completed_targets);

rs_handheld_status_t rs_handheld_rns_outbound_retire_interface(rs_handheld_rns_t *ctx,
    uint8_t interface_id);

rs_handheld_status_t rs_handheld_rns_interface_replaced(rs_handheld_rns_t *ctx,
    uint8_t interface_id);
rs_handheld_status_t rs_handheld_rns_capture_outbound_lifetime(const rs_handheld_rns_t *ctx,
    const uint8_t *raw, size_t raw_len, uint64_t now_ms,
    uint8_t out_lifetime[RS_HANDHELD_TX_LIFETIME_BYTES]);

rs_handheld_status_t rs_handheld_rns_capture_outbound_lifetime_at(const rs_handheld_rns_t *ctx,
    const uint8_t *raw, size_t raw_len, uint64_t now_ms, uint64_t born_ms, uint32_t max_wait_ms,
    uint8_t out_lifetime[RS_HANDHELD_TX_LIFETIME_BYTES]);
rs_handheld_status_t rs_handheld_rns_outbound_lifetime_is_live(const rs_handheld_rns_t *ctx,
    const uint8_t lifetime[RS_HANDHELD_TX_LIFETIME_BYTES], uint8_t interface_id,
    uint64_t now_ms, int32_t *out_live);

rs_handheld_status_t rs_handheld_rns_tick(rs_handheld_rns_t *ctx, uint64_t now_ms);

rs_handheld_status_t rs_handheld_rns_has_path(const rs_handheld_rns_t *ctx, const uint8_t destination_hash[16],
                                    uint64_t now_ms, int32_t *out_has_path);

rs_handheld_status_t rs_handheld_rns_path_count(const rs_handheld_rns_t *ctx, uint64_t now_ms,
                                      uint32_t *out_count);

rs_handheld_status_t rs_handheld_rns_path_info(const rs_handheld_rns_t *ctx,
                                     const uint8_t destination_hash[16], uint64_t now_ms,
                                     int32_t *out_has_path, uint8_t *out_hops,
                                     uint8_t out_next_hop[16], int32_t *out_has_next_hop,
                                     uint8_t out_public_key[64]);

rs_handheld_status_t rs_handheld_rns_route(const rs_handheld_rns_t *ctx,
                                 const uint8_t destination_hash[16], uint64_t now_ms,
                                 rs_handheld_route_t *out_route);

/* A temporary, identity-bound IP candidate for RRC only. Does not publish a path. */
rs_handheld_status_t rs_handheld_rns_rrc_route(const rs_handheld_rns_t *ctx,
                                 const uint8_t destination_hash[16], uint64_t now_ms,
                                 rs_handheld_route_t *out_route);

rs_handheld_status_t rs_handheld_rns_drop_path(rs_handheld_rns_t *ctx,
                                            const uint8_t destination_hash[16]);

rs_handheld_status_t rs_handheld_rns_request_path(rs_handheld_rns_t *ctx, const uint8_t destination_hash[16],
                                        const uint8_t tag[16], uint8_t interface_id,
                                        uint64_t now_ms);

/* Directed discovery remains on one interface even after asynchronous stamping. */
rs_handheld_status_t rs_handheld_rns_request_path_on(rs_handheld_rns_t *ctx, const uint8_t destination_hash[16],
                                        const uint8_t tag[16], uint8_t interface_id,
                                        uint64_t now_ms);

rs_handheld_status_t rs_handheld_rns_set_interface_gravity(rs_handheld_rns_t *ctx,
                                                          uint8_t interface_id, int32_t gravity);

rs_handheld_status_t rs_handheld_rns_transport_stats(const rs_handheld_rns_t *ctx,
                                           rs_handheld_transport_stats_t *out_stats);

rs_handheld_status_t rs_handheld_rns_set_announce_budget(rs_handheld_rns_t *ctx,
                                               uint16_t steady_per_sec,
                                               uint16_t grace_per_sec);

rs_handheld_status_t rs_handheld_rns_known_dest_recall(rs_handheld_rns_t *ctx,
                                             const uint8_t destination_hash[16],
                                             uint8_t out_public_key[64], int32_t *out_found);
rs_handheld_status_t rs_handheld_rns_known_dest_learn(rs_handheld_rns_t *ctx,
                                            const uint8_t destination_hash[16],
                                            const uint8_t public_key[64], uint64_t now_ms,
                                            int32_t *out_changed);
rs_handheld_status_t rs_handheld_rns_known_dest_count(const rs_handheld_rns_t *ctx,
                                            uint32_t *out_count);
rs_handheld_status_t rs_handheld_rns_known_dest_export(const rs_handheld_rns_t *ctx,
                                             uint8_t *out, size_t out_cap, size_t *out_len);
rs_handheld_status_t rs_handheld_rns_known_dest_import(rs_handheld_rns_t *ctx,
                                             const uint8_t *blob, size_t blob_len,
                                             uint64_t now_ms);

#define RS_HANDHELD_LXMF_TITLE_MAX   303u
#define RS_HANDHELD_LXMF_CONTENT_MAX 303u

#define RS_HANDHELD_LXMF_BASE_KEY_HINT 255u

typedef struct rs_handheld_lxmf_message {
    uint8_t  message_id[32];
    uint8_t  source_hash[16];
    double   timestamp;
    uint32_t title_len;
    uint8_t  title[RS_HANDHELD_LXMF_TITLE_MAX];
    uint32_t content_len;
    uint8_t  content[RS_HANDHELD_LXMF_CONTENT_MAX];

    uint8_t  is_reaction;
} rs_handheld_lxmf_message_t;

rs_handheld_status_t rs_handheld_rns_lxmf_build(const rs_handheld_rns_t *ctx,
                                      const uint8_t recipient_public_key[64], double timestamp,
                                      uint64_t wall_secs, uint64_t uptime_ms,
                                      const uint8_t *title, size_t title_len,
                                      const uint8_t *content, size_t content_len,
                                      const uint8_t ephemeral_priv[32], const uint8_t iv[16],
                                      uint8_t *out, size_t out_cap, size_t *out_len,
                                      uint8_t out_dest_hash[16], uint8_t out_message_id[32]);

rs_handheld_status_t rs_handheld_rns_lxmf_parse(const rs_handheld_rns_t *ctx, const uint8_t *data, size_t data_len,
                                      const uint8_t source_public_key[64],
                                      rs_handheld_lxmf_message_t *out_message);

rs_handheld_status_t rs_handheld_rns_lxmf_peek_source(const rs_handheld_rns_t *ctx,
                                            const uint8_t *data, size_t data_len,
                                            uint8_t out_source_hash[16]);

rs_handheld_status_t rs_handheld_rns_lxmf_peek_source_hint(const rs_handheld_rns_t *ctx,
                                                 const uint8_t *data, size_t data_len,
                                                 uint8_t out_source_hash[16],
                                                 uint8_t *out_key_hint);
rs_handheld_status_t rs_handheld_rns_lxmf_parse_hint(const rs_handheld_rns_t *ctx,
                                            const uint8_t *data, size_t data_len,
                                            uint8_t key_hint,
                                            const uint8_t source_public_key[64],
                                            rs_handheld_lxmf_message_t *out_message);

rs_handheld_status_t rs_handheld_rns_lxmf_parse_auto(rs_handheld_rns_t *ctx,
                                           const uint8_t *data, size_t data_len,
                                           rs_handheld_lxmf_message_t *out_message,
                                           uint8_t out_resolved_public_key[64]);

rs_handheld_status_t rs_handheld_lxmf_packed_size(size_t title_len, size_t content_len,
                                               size_t *out_size);

rs_handheld_status_t rs_handheld_rns_lxmf_build_link(const rs_handheld_rns_t *ctx,
                                           const uint8_t recipient_public_key[64], double timestamp,
                                           const uint8_t *title, size_t title_len,
                                           const uint8_t *content, size_t content_len,
                                           uint8_t *out, size_t out_cap, size_t *out_len,
                                           uint8_t out_dest_hash[16], uint8_t out_message_id[32]);

#define RS_HANDHELD_MEMO_MODE 0x03u
#define RS_HANDHELD_MEMO_RECORD_BYTES 1500u
#define RS_HANDHELD_MEMO_PLAY_BYTES 3000u
#define RS_HANDHELD_MEDIA_PLAINTEXT_MAX 383u

typedef struct rs_handheld_memo_info {
    uint32_t frames, duration_ms, sample_rate, frame_samples, frame_bytes, codec_profile;
} rs_handheld_memo_info_t;

rs_handheld_status_t rs_handheld_memo_inspect(uint8_t mode, size_t byte_length,
                                            rs_handheld_memo_info_t *out);

rs_handheld_status_t rs_handheld_lxmf_audio_packed_size(size_t title_len, size_t content_len,
                                            uint8_t mode, size_t audio_len, size_t *out_size);

rs_handheld_status_t rs_handheld_rns_lxmf_build_audio(const rs_handheld_rns_t *ctx,
                                            const uint8_t recipient_public_key[64], double timestamp,
                                            const uint8_t *title, size_t title_len,
                                            const uint8_t *content, size_t content_len,
                                            uint8_t mode, const uint8_t *audio, size_t audio_len,
                                            uint8_t *out, size_t out_cap, size_t *out_len,
                                            uint8_t out_dest_hash[16], uint8_t out_message_id[32]);

rs_handheld_status_t rs_handheld_rns_lxmf_parse_link(const rs_handheld_rns_t *ctx,
                                           const uint8_t *data, size_t data_len,
                                           const uint8_t source_public_key[64],
                                           uint8_t out_message_id[32], uint8_t out_source_hash[16],
                                           double *out_timestamp,
                                           uint8_t *title, size_t title_cap, size_t *out_title_len,
                                           uint8_t *content, size_t content_cap,
                                           size_t *out_content_len, int32_t *out_is_reaction);

typedef struct rs_handheld_lxmf_view {
    uint8_t message_id[32];
    uint8_t source_hash[16];
    double timestamp;
    uint32_t title_offset, title_len;
    uint32_t content_offset, content_len;
    int32_t is_reaction;
} rs_handheld_lxmf_view_t;
rs_handheld_status_t rs_handheld_rns_lxmf_parse_link_view(const rs_handheld_rns_t *ctx,
                                           const uint8_t *data, size_t data_len,
                                           const uint8_t source_public_key[64],
                                           rs_handheld_lxmf_view_t *out_view);

typedef struct rs_handheld_audio_view {
    uint32_t state, mode, offset, length;
} rs_handheld_audio_view_t;
typedef struct rs_handheld_media_view {
    rs_handheld_lxmf_view_t message;
    rs_handheld_audio_view_t audio;
} rs_handheld_media_view_t;

rs_handheld_status_t rs_handheld_rns_lxmf_parse_media_view(const rs_handheld_rns_t *ctx,
                                            const uint8_t *data, size_t data_len,
                                            const uint8_t source_public_key[64],
                                            rs_handheld_media_view_t *out_view);

rs_handheld_status_t rs_handheld_rns_lxmf_parse_hint_media(const rs_handheld_rns_t *ctx,
                                            const uint8_t *data, size_t data_len,
                                            uint8_t key_hint, const uint8_t source_public_key[64],
                                            uint8_t *plain, size_t plain_cap,
                                            rs_handheld_media_view_t *out_view);

#define RS_HANDHELD_PROOF_MAX 96u

rs_handheld_status_t rs_handheld_rns_link_packet_proof(const uint8_t seed[32],
    const uint8_t packet_hash[32], uint8_t *out, size_t out_cap, size_t *out_len);

typedef struct { uint16_t offset, length; } rs_handheld_rrc_span_t;
typedef struct {
    uint64_t kind, timestamp_ms;
    uint8_t id[8], source[16], destination[16], has_destination;
} rs_handheld_rrc_meta_t;
typedef struct {
    rs_handheld_rrc_meta_t meta;
    rs_handheld_rrc_span_t room, nickname, body, text;
    uint8_t body_kind;
} rs_handheld_rrc_view_t;
typedef struct {
    rs_handheld_rrc_span_t name, version;
    uint32_t limits[5];
    uint8_t limits_present, capabilities;
} rs_handheld_rrc_welcome_t;
rs_handheld_status_t rs_handheld_rrc_decode(const uint8_t *data, size_t length,
    rs_handheld_rrc_view_t *out);

rs_handheld_status_t rs_handheld_rrc_encode(const rs_handheld_rrc_meta_t *meta,
    const uint8_t *room, size_t room_length, const uint8_t *nickname, size_t nickname_length,
    const uint8_t *body, size_t body_length, uint8_t body_kind,
    uint8_t *out, size_t capacity, size_t *out_length);
rs_handheld_status_t rs_handheld_rrc_welcome(const uint8_t *data, size_t length,
    rs_handheld_rrc_welcome_t *out);

rs_handheld_status_t rs_handheld_rrc_member(const uint8_t *data, size_t length,
    size_t index, uint8_t out_member[16], size_t *out_count);
rs_handheld_status_t rs_handheld_rrc_announce_name(const uint8_t *data, size_t length,
    rs_handheld_rrc_span_t *out);

rs_handheld_status_t rs_handheld_rrc_normalize(const uint8_t *data, size_t length,
    uint8_t nickname, uint8_t *out, size_t capacity, size_t *out_length);

rs_handheld_status_t rs_handheld_rrc_mentions(const uint8_t *data, size_t length,
    const uint8_t *nickname, size_t nickname_length, const uint8_t identity[16], uint8_t *out);

rs_handheld_status_t rs_handheld_lxmf_destination_for_identity(const uint8_t identity[16], uint8_t out[16]);

rs_handheld_status_t rs_handheld_rrc_destination_for_identity(const uint8_t identity[16], uint8_t out[16]);

rs_handheld_status_t rs_handheld_rrc_storage_key(uint8_t kind, const uint8_t *data,
    size_t length, uint8_t out[16]);

rs_handheld_status_t rs_handheld_rrc_hub_identity(const uint8_t destination[16],
    const uint8_t public_key[64], uint8_t out_identity[16]);

rs_handheld_status_t rs_handheld_rrc_seal_key(const rs_handheld_rns_t *ctx,
    const uint8_t hub[16], const uint8_t *room, size_t room_length,
    const uint8_t *key, size_t key_length, const uint8_t entropy[48],
    uint8_t *out, size_t capacity, size_t *out_length);
rs_handheld_status_t rs_handheld_rrc_unseal_key(const rs_handheld_rns_t *ctx,
    const uint8_t hub[16], const uint8_t *room, size_t room_length,
    const uint8_t *sealed, size_t sealed_length,
    uint8_t *out, size_t capacity, size_t *out_length);

rs_handheld_status_t rs_handheld_rns_proof_build(const rs_handheld_rns_t *ctx, const uint8_t packet_hash[32],
                                       int32_t implicit, uint8_t *out, size_t out_cap,
                                       size_t *out_len);

rs_handheld_status_t rs_handheld_rns_proof_validate(const uint8_t prover_public_key[64],
                                          const uint8_t packet_hash[32], const uint8_t *proof,
                                          size_t proof_len, int32_t *out_valid);

rs_handheld_status_t rs_handheld_rns_seen_message(rs_handheld_rns_t *ctx, const uint8_t message_id[32],
                                        int32_t *out_is_new);

rs_handheld_status_t rs_handheld_rns_has_seen_message(const rs_handheld_rns_t *ctx,
                                        const uint8_t message_id[32], int32_t *out_seen);

rs_handheld_status_t rs_handheld_rns_seed_seen_message(rs_handheld_rns_t *ctx, const uint8_t message_id[32]);

#define RS_HANDHELD_LINK_REQUEST_LEN 67u
#define RS_HANDHELD_LINK_PROOF_LEN   99u
#define RS_HANDHELD_LINK_KEY_LEN     64u

rs_handheld_status_t rs_handheld_rns_link_identify(const rs_handheld_rns_t *ctx,
                                                const uint8_t link_id[16], uint8_t out[128]);

rs_handheld_status_t rs_handheld_rns_link_verify_identification(const uint8_t link_id[16],
                                                const uint8_t *data, size_t data_len,
                                                uint8_t out_public[64]);
rs_handheld_status_t rs_handheld_rns_link_request_build(const uint8_t x25519_priv[32],
                                              const uint8_t ed25519_seed[32], uint8_t mode,
                                              uint32_t mtu, uint8_t *out, size_t out_cap,
                                              size_t *out_len);

rs_handheld_status_t rs_handheld_rns_link_request_parse(const uint8_t *data, size_t data_len,
                                              uint8_t out_x25519_pub[32], uint8_t out_ed25519_pub[32],
                                              uint8_t *out_mode, uint32_t *out_mtu);

rs_handheld_status_t rs_handheld_rns_link_id(const uint8_t dest_hash[16], const uint8_t *request,
                                   size_t request_len, uint8_t out_link_id[16]);

rs_handheld_status_t rs_handheld_rns_link_proof_build(const rs_handheld_rns_t *ctx,
                                            const uint8_t responder_x25519_priv[32],
                                            const uint8_t link_id[16], uint8_t mode, uint32_t mtu,
                                            uint8_t *out, size_t out_cap, size_t *out_len);

rs_handheld_status_t rs_handheld_rns_link_proof_validate(const uint8_t identity_public_key[64],
                                               const uint8_t link_id[16], const uint8_t *proof,
                                               size_t proof_len,
                                               uint8_t out_responder_x25519_pub[32],
                                               int32_t *out_valid);

rs_handheld_status_t rs_handheld_rns_link_derive(const uint8_t my_x25519_priv[32],
                                       const uint8_t peer_x25519_pub[32], const uint8_t link_id[16],
                                       uint8_t out_key[64]);

rs_handheld_status_t rs_handheld_rns_link_encrypt(const uint8_t key[64], const uint8_t *pt, size_t pt_len,
                                        const uint8_t iv[16], uint8_t *out, size_t out_cap,
                                        size_t *out_len);

rs_handheld_status_t rs_handheld_rns_link_decrypt(const uint8_t key[64], const uint8_t *data, size_t data_len,
                                        uint8_t *out, size_t out_cap, size_t *out_len);

#define RS_HANDHELD_LINK_MDU                 431u
#define RS_HANDHELD_RESOURCE_SDU             464u
#define RS_HANDHELD_RESOURCE_MAX_PARTS         8u
#define RS_HANDHELD_RESOURCE_TRANSFER_MAX   3712u
#define RS_HANDHELD_RESOURCE_DATA_MAX       3659u
#define RS_HANDHELD_RESOURCE_ADV_MAX         192u
#define RS_HANDHELD_RESOURCE_REQUEST_MAX      65u
#define RS_HANDHELD_RESOURCE_PROOF_LEN        64u
#define RS_HANDHELD_RESOURCE_RANDOM_HASH_LEN   4u

rs_handheld_status_t rs_handheld_rns_resource_advertise_build(rs_handheld_rns_t *ctx,
                                                              const uint8_t key[64],
                                                              const uint8_t *data, size_t data_len,
                                                              const uint8_t random_hash[4],
                                                              const uint8_t iv[16],
                                                              uint8_t *out_adv, size_t out_adv_cap,
                                                              size_t *out_adv_len,
                                                              uint32_t *out_num_parts,
                                                              uint8_t out_resource_hash[32]);

rs_handheld_status_t rs_handheld_rns_resource_part_emit(const rs_handheld_rns_t *ctx, uint32_t index,
                                                        uint8_t *out, size_t out_cap,
                                                        size_t *out_len);

rs_handheld_status_t rs_handheld_rns_resource_request_serve(const rs_handheld_rns_t *ctx,
                                                            const uint8_t *req, size_t req_len,
                                                            uint32_t *out_indices,
                                                            uint32_t *out_count);

rs_handheld_status_t rs_handheld_rns_resource_proof_validate(const rs_handheld_rns_t *ctx,
                                                             const uint8_t *proof, size_t proof_len,
                                                             int32_t *out_valid);

rs_handheld_status_t rs_handheld_rns_resource_outbound_close(rs_handheld_rns_t *ctx);

rs_handheld_status_t rs_handheld_rns_resource_advertisement_hash(const uint8_t *adv,
    size_t adv_len, uint8_t out_resource_hash[32]);

rs_handheld_status_t rs_handheld_rns_resource_response_accept(rs_handheld_rns_t *ctx,
    const uint8_t *adv, size_t adv_len, uint32_t *out_num_parts,
    uint32_t *out_transfer_size, uint32_t *out_data_size, uint8_t out_resource_hash[32],
    const uint8_t expected_request_id[16]);

rs_handheld_status_t rs_handheld_rns_resource_response_id(const uint8_t *adv, size_t length,
                                                        uint8_t out_id[16]);
rs_handheld_status_t rs_handheld_rns_resource_advertise_accept(rs_handheld_rns_t *ctx,
                                                               const uint8_t *adv, size_t adv_len,
                                                               uint32_t *out_num_parts,
                                                               uint32_t *out_transfer_size,
                                                               uint32_t *out_data_size,
                                                               uint8_t out_resource_hash[32]);

rs_handheld_status_t rs_handheld_rns_resource_part_ingest(rs_handheld_rns_t *ctx,
                                                          const uint8_t *part, size_t part_len,
                                                          int32_t *out_new, int32_t *out_complete);

rs_handheld_status_t rs_handheld_rns_resource_request_build(const rs_handheld_rns_t *ctx,
                                                            uint8_t *out, size_t out_cap,
                                                            size_t *out_len);

rs_handheld_status_t rs_handheld_rns_resource_window_grow(rs_handheld_rns_t *ctx, uint32_t bytes,
                                                          uint32_t elapsed_ms);
rs_handheld_status_t rs_handheld_rns_resource_window_shrink(rs_handheld_rns_t *ctx);

rs_handheld_status_t rs_handheld_rns_resource_assemble(rs_handheld_rns_t *ctx,
                                                       const uint8_t key[64], uint8_t *out,
                                                       size_t out_cap, size_t *out_len);

rs_handheld_status_t rs_handheld_rns_resource_proof_build(const rs_handheld_rns_t *ctx,
                                                          uint8_t *out, size_t out_cap,
                                                          size_t *out_len);

rs_handheld_status_t rs_handheld_rns_resource_inbound_close(rs_handheld_rns_t *ctx);

#define RS_HANDHELD_RATCHET_RING_BLOB_MAX 2690u
#define RS_HANDHELD_PEER_RATCHETS_BLOB_MAX 1826u
#define RS_HANDHELD_ANNOUNCE_STATE_BLOB_MAX 71u

#define RS_HANDHELD_RATCHET_PREP_UNCHANGED          0
#define RS_HANDHELD_RATCHET_PREP_PERSIST_METADATA   1
#define RS_HANDHELD_RATCHET_PREP_ROTATED            2
#define RS_HANDHELD_RATCHET_PREP_FULL_RING_PROTECTED 3

rs_handheld_status_t rs_handheld_rns_ratchet_prepare(rs_handheld_rns_t *ctx,
                                                     const uint8_t entropy[32],
                                                     uint64_t wall_secs, uint64_t uptime_ms,
                                                     uint8_t *out, size_t out_cap,
                                                     size_t *out_len, int32_t *out_action,
                                                     uint8_t out_current_pub[32]);

rs_handheld_status_t rs_handheld_rns_ratchet_commit(rs_handheld_rns_t *ctx,
                                                    const uint8_t *data, size_t data_len,
                                                    uint8_t out_current_pub[32]);

rs_handheld_status_t rs_handheld_rns_ratchet_current(const rs_handheld_rns_t *ctx,
                                                     uint8_t out_pub[32]);

rs_handheld_status_t rs_handheld_rns_ratchet_export(const rs_handheld_rns_t *ctx, uint8_t *out,
                                                    size_t out_cap, size_t *out_len);

rs_handheld_status_t rs_handheld_rns_ratchet_seed(rs_handheld_rns_t *ctx, const uint8_t *data,
                                                  size_t data_len);

rs_handheld_status_t rs_handheld_rns_announce_state_export(const rs_handheld_rns_t *ctx,
                                                           uint8_t *out, size_t out_cap,
                                                           size_t *out_len);
rs_handheld_status_t rs_handheld_rns_announce_state_seed(rs_handheld_rns_t *ctx,
                                                         const uint8_t *data, size_t data_len);
rs_handheld_status_t rs_handheld_rns_announce_state_prepare(rs_handheld_rns_t *ctx,
                                                            uint64_t wall_secs,
                                                            uint8_t *out, size_t out_cap,
                                                            size_t *out_len,
                                                            uint64_t *out_wire_value,
                                                            int32_t *out_ready);
rs_handheld_status_t rs_handheld_rns_announce_state_commit(rs_handheld_rns_t *ctx,
                                                           const uint8_t *data, size_t data_len,
                                                           uint64_t *out_wire_value);

rs_handheld_status_t rs_handheld_rns_peer_ratchets_export(const rs_handheld_rns_t *ctx,
                                                          uint8_t *out, size_t out_cap,
                                                          size_t *out_len);

rs_handheld_status_t rs_handheld_rns_peer_ratchets_seed(rs_handheld_rns_t *ctx,
                                                        const uint8_t *data, size_t data_len);

rs_handheld_status_t rs_handheld_rns_peer_ratchets_seed_at(rs_handheld_rns_t *ctx,
                                                           const uint8_t *data, size_t data_len,
                                                           uint64_t wall_secs, uint64_t uptime_ms,
                                                           int32_t *out_changed);

rs_handheld_status_t rs_handheld_rns_peer_ratchet_remember(rs_handheld_rns_t *ctx,
                                                           const uint8_t destination_hash[16],
                                                           const uint8_t ratchet[32],
                                                           uint64_t wall_secs, uint64_t uptime_ms,
                                                           int32_t *out_changed);

typedef struct {
    uint32_t native_samples, native_bytes, packet_frames, packet_bytes;
    uint32_t interval_ms, raw_bytes, mode;
} rs_handheld_voice_profile_t;

rs_handheld_status_t rs_handheld_voice_profile(uint32_t profile, rs_handheld_voice_profile_t *out);
typedef struct { uint32_t kind, value; } rs_handheld_voice_event_t;
typedef struct {
    uint32_t audio_generation, status, profile, ended, flags, event_count;
    rs_handheld_voice_event_t events[8];
} rs_handheld_voice_result_t;
typedef struct { uint16_t offset, length; uint8_t codec, reserved[3]; } rs_handheld_voice_frame_t;
typedef struct {
    uint32_t signal_count, frame_count;
    uint32_t signals[8];
    rs_handheld_voice_frame_t frames[4];
} rs_handheld_voice_packet_t;

rs_handheld_status_t rs_handheld_voice_destination(const uint8_t public_key[64], uint8_t out[16]);
rs_handheld_status_t rs_handheld_voice_peer_destination(const uint8_t public_key[64], uint8_t out_delivery[16]);
rs_handheld_status_t rs_handheld_voice_enable(rs_handheld_rns_t *ctx, uint32_t enabled);
rs_handheld_status_t rs_handheld_voice_announce(const rs_handheld_rns_t *ctx, const uint8_t seed[5],
    uint64_t order, uint32_t response, uint8_t *out, size_t capacity, size_t *out_len);

rs_handheld_status_t rs_handheld_rns_take_own_path_request(rs_handheld_rns_t *ctx,
    uint8_t out_tag[16], size_t *out_length, uint32_t *out_endpoint);
#define RS_HANDHELD_INGEST_ANNOUNCE_VOICE 15

#define RS_HANDHELD_VOICE_LINK_READY 1u
#define RS_HANDHELD_VOICE_PEER_VERIFIED 2u
#define RS_HANDHELD_VOICE_ANSWER 3u
#define RS_HANDHELD_VOICE_SIGNAL 4u
#define RS_HANDHELD_VOICE_AUDIO_READY 5u
#define RS_HANDHELD_VOICE_PTT 6u
#define RS_HANDHELD_VOICE_TICK 7u
#define RS_HANDHELD_VOICE_END 8u
#define RS_HANDHELD_VOICE_PROFILE_MEDIA 9u

size_t rs_handheld_voice_codec_size(void);
size_t rs_handheld_voice_codec_align(void);
size_t rs_handheld_voice_session_size(void);
size_t rs_handheld_voice_session_align(void);
rs_handheld_status_t rs_handheld_voice_codec_init(uint8_t *storage, size_t capacity, uint32_t profile);
rs_handheld_status_t rs_handheld_voice_codec_encode(uint8_t *storage, const int16_t *pcm, size_t samples,
                                                 uint8_t *out, size_t capacity, size_t *out_len);
rs_handheld_status_t rs_handheld_voice_codec_decode(uint8_t *storage, const uint8_t *payload, size_t length,
                                                 int16_t *pcm, size_t capacity, size_t *out_samples);

rs_handheld_status_t rs_handheld_voice_codec_encode_frame(uint8_t *storage, const int16_t *pcm, size_t samples,
                                                       uint8_t *out, size_t capacity);
rs_handheld_status_t rs_handheld_voice_codec_decode_frame(uint8_t *storage, const uint8_t *payload, size_t length,
                                                       int16_t *pcm, size_t capacity);
void rs_handheld_voice_codec_clear(uint8_t *storage);

rs_handheld_status_t rs_handheld_voice_session_init(uint8_t *storage, size_t capacity, uint32_t incoming,
                                                 uint32_t preferred, uint32_t allowed, uint32_t capture,
                                                 uint32_t playback, uint64_t now_ms);

rs_handheld_status_t rs_handheld_voice_session_apply(uint8_t *storage, uint32_t operation,
                                                  uint32_t argument, uint32_t extra, uint64_t now_ms,
                                                  rs_handheld_voice_result_t *out);
rs_handheld_status_t rs_handheld_voice_packet_view(const uint8_t *data, size_t length,
                                                rs_handheld_voice_packet_t *out);
rs_handheld_status_t rs_handheld_voice_packet_encode(const uint32_t *signals, size_t count,
                                                  uint32_t codec, const uint8_t *payload, size_t length,
                                                  uint8_t *out, size_t capacity, size_t *out_len);

typedef struct rs_handheld_stamp_policy {
    uint8_t stamps_enabled;
    uint8_t stamps_enforced;
    uint8_t stamp_destinations;
    uint8_t stamp_prs;
    uint16_t destination_cost_fp, destination_value_fp, pr_cost_fp, pr_value_fp;
} rs_handheld_stamp_policy_t;
rs_handheld_status_t rs_handheld_rns_set_stamp_policy(rs_handheld_rns_t *ctx, const rs_handheld_stamp_policy_t *policy);
rs_handheld_status_t rs_handheld_rns_get_stamp_policy(const rs_handheld_rns_t *ctx, rs_handheld_stamp_policy_t *out);

#define RS_HANDHELD_DEST_STAMP_JOB_VERSION 1
#define RS_HANDHELD_STAMP_STEP_MAX_ATTEMPTS 1048576u
typedef struct rs_handheld_dest_stamp_job {
    uint64_t next_counter;
    uint32_t value_fp;
    uint16_t target_fp;
    uint8_t state;
    uint8_t version;
    uint8_t destination_hash[16];
    uint8_t stamp[14];
    uint8_t reserved[2];
} rs_handheld_dest_stamp_job_t;

rs_handheld_status_t rs_handheld_rns_dest_stamp_begin(const rs_handheld_rns_t *ctx, rs_handheld_dest_stamp_job_t *job);

rs_handheld_status_t rs_handheld_rns_dest_stamp_step(const rs_handheld_rns_t *ctx, rs_handheld_dest_stamp_job_t *job,
                                                   uint32_t attempts);

rs_handheld_status_t rs_handheld_rns_dest_stamp_load(rs_handheld_rns_t *ctx, const uint8_t stamp[14],
                                                   uint32_t *out_value_fp);

rs_handheld_status_t rs_handheld_rns_dest_stamp_current(const rs_handheld_rns_t *ctx, uint8_t out_stamp[14],
                                                      uint32_t *out_value_fp);

#define RS_HANDHELD_PR_STAMP_IDLE 0
#define RS_HANDHELD_PR_STAMP_SEARCHING 1
#define RS_HANDHELD_PR_STAMP_SENT 2
#define RS_HANDHELD_PR_STAMP_TIMED_OUT 3
rs_handheld_status_t rs_handheld_rns_path_request_stamp_step(rs_handheld_rns_t *ctx, uint64_t now_ms,
                                                           uint32_t attempts, int32_t *out_state);

#define RS_HANDHELD_IFAC_SLOTS 8
rs_handheld_status_t rs_handheld_rns_ifac_configure(rs_handheld_rns_t *ctx, uint8_t interface_id,
                                                  const uint8_t *network_name, size_t network_name_len,
                                                  const uint8_t *passphrase, size_t passphrase_len,
                                                  uint8_t ifac_size);

rs_handheld_status_t rs_handheld_rns_ifac_size(const rs_handheld_rns_t *ctx, uint8_t interface_id, uint8_t *out_size);

rs_handheld_status_t rs_handheld_rns_ifac_mask(const rs_handheld_rns_t *ctx, uint8_t interface_id,
                                             const uint8_t *raw, size_t raw_len, uint8_t *out, size_t out_cap,
                                             size_t *out_len);

rs_handheld_status_t rs_handheld_rns_ifac_unmask(const rs_handheld_rns_t *ctx, uint8_t interface_id,
                                               const uint8_t *raw, size_t raw_len, uint8_t *out, size_t out_cap,
                                               size_t *out_len);

rs_handheld_status_t rs_handheld_rns_set_enforce_ratchets(rs_handheld_rns_t *ctx, int32_t enabled);

#ifdef __cplusplus
}
#endif

#endif
