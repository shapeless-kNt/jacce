#include "check.h"
#include "protocol/PropagationNodes.h"

using handheld::propagation::Nodes;

namespace {
constexpr uint64_t Minute = 60000;

void learnOn(Nodes& nodes, uint8_t tag, uint8_t interface, uint64_t now, int64_t timebase = 100) {
    uint8_t address[16]{}, key[64]{};
    address[0] = tag; key[0] = tag;
    rs_handheld_propagation_node_t meta{};
    meta.timebase = timebase; meta.transfer_limit_kb = 256; meta.enabled = 1;
    meta.stamp_cost_fp = 8 * 256; std::memcpy(meta.name, "relay", 5);
    rs_handheld_route_t route{};
    route.kind = RS_HANDHELD_ROUTE_DIRECT; route.interface_id = interface; route.hops = 2;
    nodes.learn(address, key, meta, route, 1, now);
}

void loseRoute(Nodes& nodes, uint8_t tag, uint64_t now) {
    uint8_t address[16]{}; address[0] = tag;
    nodes.routeChanged(address, rs_handheld_route_t{}, 0, now);
}

std::vector<uint8_t> saved(const Nodes& nodes) {
    std::vector<uint8_t> blob(Nodes::BlobLimit);
    blob.resize(nodes.encode(blob.data(), blob.size()));
    return blob;
}
}

TEST(offline_refresh_skips_lookups_and_matches_route_loss) {
    for (bool manual : {false,true}) {
        Nodes nodes;
        unsigned probes = 0, queries = 0;
        bool online = false;
        auto connected = [&] { ++probes; return online; };
        auto refresh = [&](const uint8_t* addr) {
            ++queries;
            uint8_t key[16]; std::memcpy(key, addr, sizeof key);
            rs_handheld_route_t route{};
            route.kind = RS_HANDHELD_ROUTE_DIRECT;
            route.interface_id = key[0] > 5 ? 1 : 0;
            route.hops = 2;
            nodes.routeChanged(key, route, 17, Minute);
        };
        nodes.refreshRoutes(Minute, connected, refresh);
        CHECK_EQ(probes, 0u);
        for (uint8_t i=1; i<=10; ++i) learnOn(nodes, i, i>5, Minute);
        handheld::propagation::Settings cfg;
        cfg.enabled = true;
        cfg.hasManual = manual;
        cfg.manual[0] = 7;
        if (manual) cfg.selection = handheld::propagation::Selection::Manual;
        nodes.configure(cfg);
        CHECK(nodes.select(Minute) != nullptr);
        uint8_t failed[16]{3};
        nodes.outcome(failed, false, Minute);
        auto reference = nodes;
        const auto blob = saved(nodes);
        for (unsigned step=0; step<60; ++step) {
            const auto now = Minute + step*1000;
            for (uint8_t i=1; i<=10; ++i) loseRoute(reference,i,now);
            if (manual) loseRoute(reference,7,now);
            nodes.refreshRoutes(now, connected, refresh);
            CHECK(nodes.select(now) == nullptr);
            CHECK(reference.select(now) == nullptr);
            CHECK_EQ(nodes.revision(), reference.revision());
            CHECK(saved(nodes) == blob);
            for (size_t i=0; i<Nodes::Capacity; ++i) {
                const auto* node = nodes.at(i);
                CHECK(node && !node->routed && !node->interfaceGeneration);
                CHECK_EQ(node->retryAt,reference.at(i)->retryAt);
            }
        }
        CHECK_EQ(probes,60u);
        CHECK_EQ(queries,0u);
        online = true;
        nodes.refreshRoutes(2*Minute,connected,refresh);
        CHECK_EQ(probes,61u);
        CHECK_EQ(queries,manual ? 11u : 10u);
        const auto* active = nodes.select(2*Minute);
        CHECK(active && active->interfaceGeneration == 17);
        if (manual) CHECK_EQ(active->address[0],7);
    }
}

TEST(stored_node_comes_back_without_a_route) {
    Nodes before; learnOn(before, 7, 1, Minute);
    CHECK(Nodes::usable(*before.at(Nodes::PerFamily), Minute));
    const auto blob = saved(before);
    CHECK(!blob.empty());

    Nodes after;
    CHECK(after.decode(blob.data(), blob.size()));
    const auto* node = after.at(Nodes::PerFamily);
    CHECK(node != nullptr);
    CHECK_EQ(node->address[0], 7);
    CHECK_EQ(node->publicKey[0], 7);
    CHECK_EQ(std::string(node->name), std::string("relay"));
    CHECK_EQ(node->transferBytes, uint64_t(256000));
    CHECK(!node->routed);
    CHECK(!Nodes::usable(*node, Minute));
    CHECK(saved(after) == blob);
}

TEST(restored_node_is_usable_again_after_a_fresh_announce) {
    Nodes before; learnOn(before, 7, 1, Minute, 500);
    const auto blob = saved(before);
    Nodes after;
    handheld::propagation::Settings settings; settings.enabled = true;
    after.configure(settings);
    CHECK(after.decode(blob.data(), blob.size()));
    CHECK(after.select(Minute) == nullptr);

    learnOn(after, 7, 0, 2 * Minute, 400);
    const auto* chosen = after.select(2 * Minute);
    CHECK(chosen != nullptr);
    CHECK_EQ(chosen->address[0], 7);
    CHECK_EQ(chosen->interface, 0);
}

TEST(auto_selection_probes_only_unrouted_candidates_round_robin) {
    Nodes nodes;
    learnOn(nodes, 1, 0, Minute); learnOn(nodes, 2, 1, Minute); learnOn(nodes, 3, 1, Minute);
    uint8_t cursor = 0;
    CHECK(nodes.nextUnrouted(Minute, cursor) == nullptr);
    loseRoute(nodes, 2, Minute); loseRoute(nodes, 3, Minute);
    const auto* first = nodes.nextUnrouted(Minute, cursor);
    const auto* second = nodes.nextUnrouted(Minute, cursor);
    const auto* third = nodes.nextUnrouted(Minute, cursor);
    CHECK(first && second && third);
    CHECK(first->address[0] != second->address[0]);
    CHECK_EQ(third->address[0], first->address[0]);
    CHECK(first->address[0] != 1);
    CHECK(second->address[0] != 1);
}

TEST(backoff_holds_the_probe) {
    Nodes nodes; learnOn(nodes, 4, 1, Minute);
    loseRoute(nodes, 4, Minute);
    uint8_t address[16]{}; address[0] = 4;
    nodes.outcome(address, false, Minute);
    uint8_t cursor = 0;
    CHECK(nodes.nextUnrouted(Minute + 1000, cursor) == nullptr);
    CHECK(nodes.nextUnrouted(3 * Minute, cursor) != nullptr);
}

TEST(revision_moves_on_new_facts_not_on_repeated_announces) {
    Nodes nodes; learnOn(nodes, 5, 1, Minute);
    const auto r1 = nodes.revision();
    learnOn(nodes, 5, 1, 2 * Minute, 200);
    CHECK_EQ(nodes.revision(), r1);
    learnOn(nodes, 5, 0, 3 * Minute, 300);
    CHECK(nodes.revision() != r1);
}

TEST(damaged_blob_is_refused) {
    Nodes before; learnOn(before, 9, 0, Minute);
    auto blob = saved(before);
    blob[20] ^= 1;
    Nodes after;
    CHECK(!after.decode(blob.data(), blob.size()));
    CHECK(after.at(0) == nullptr);
    blob[20] ^= 1;
    blob.pop_back();
    CHECK(!after.decode(blob.data(), blob.size()));
}

int main() { return jacce_test::runAll(); }
