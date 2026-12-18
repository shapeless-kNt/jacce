#include <string>
#include <vector>

#include "ModemCbs.h"
#include "check.h"

using namespace jacce::modem;

namespace {

const char* kCb1 =
    "523503E70F1150F9DB1E0691D3A0309B5D96D3C33A90BC3CA787E5655018340ECFC3AE46A3D168341A8D46A3D168341A8D46A3D16834"
    "1A8D46A3D168341A8D46A3D168341A8D46A3D168341A8D46A3D168341A8D46A3D100";

const char* kCb2 =
    "002103E71011697A835A9ED341496AA3D168341A8D46A3D168341A8D46A3D168341A8D46A3D168341A8D46A3D168341A8D46A3D16834"
    "1A8D46A3D168341A8D46A3D168341A8D46A3D168341A8D46A3D168341A8D46A3D100";

const char* kCb3 =
    "003103E71111693A004300690074007400E0002020AC000D000D000D000D000D000D000D000D000D000D000D000D000D000D000D000D"
    "000D000D000D000D000D000D000D000D000D000D000D000D000D000D000D000D000D";

const char* kCb4a =
    "001004570112C6B47C4E07C1C3E7320BD468341A8D46A3D168341A8D46A3D168341A8D46A3D168341A8D46A3D168341A8D46A3D16834"
    "1A8D46A3D168341A8D46A3D168341A8D46A3D168341A8D46A3D168341A8D46A3D100";
const char* kCb4b =
    "001004570122F3F2F8ED2683E0E173D9D568341A8D46A3D168341A8D46A3D168341A8D46A3D168341A8D46A3D168341A8D46A3D16834"
    "1A8D46A3D168341A8D46A3D168341A8D46A3D168341A8D46A3D168341A8D46A3D100";

const char* kCb6 =
    "004103E70F00D0F0B90CD297E5EF46A3D168341A8D46A3D168341A8D46A3D168341A8D46A3D168341A8D46A3D168341A8D46A3D16834"
    "1A8D46A3D168341A8D46A3D168341A8D46A3D168341A8D46A3D168341A8D46A3D100";

const std::string kCb7 = "005103E748110416" + std::string(160, '0');

const char* kCb8 =
    "006103E7901103700101A81291A0F7BAD168341A8D46A3D168341A8D46A3D168341A8D46A3D168341A8D46A3D168341A8D46A3D16834"
    "1A8D46A3D168341A8D46A3D168341A8D46A3D168341A8D46A3D168341A8D46A3D100";

const std::string kCb9 = "007103E74411DEAD" + std::string(160, '0');

}

TEST(warning_classes_follow_ts23041_table) {
    using W = WarningClass;
    struct Row { uint16_t id; W cls; bool additional; };
    const Row rows[] = {
        {4352, W::EtwsEarthquakeTsunami, false}, {4354, W::EtwsEarthquakeTsunami, false},
        {4355, W::EtwsTest, false}, {4356, W::EtwsEarthquakeTsunami, false},
        {4370, W::Level1, false}, {4383, W::Level1, true},
        {4371, W::Level2, false}, {4372, W::Level2, false}, {4384, W::Level2, true}, {4385, W::Level2, true},
        {4373, W::Level3, false}, {4378, W::Level3, false}, {4386, W::Level3, true}, {4391, W::Level3, true},
        {4379, W::Amber, false}, {4392, W::Amber, true},
        {4380, W::MonthlyTest, false}, {4393, W::MonthlyTest, true},
        {4381, W::Exercise, false}, {4394, W::Exercise, true},
        {4382, W::Operator, false}, {4395, W::Operator, true},
        {4396, W::Level4, false}, {4397, W::Level4, true},
        {4398, W::StateLocalTest, false}, {4399, W::StateLocalTest, true},
        {4400, W::GeoFenceTrigger, false}, {6400, W::Info, false},
        {4357, W::OtherPws, false}, {6399, W::OtherPws, false},
        {4351, W::None, false}, {6401, W::None, false}, {0, W::None, false}, {40960, W::None, false},
    };
    for (const auto& r : rows) {
        const WarningInfo w = classifyMessageId(r.id);
        CHECK(w.cls == r.cls);
        CHECK_EQ(w.additional_language, r.additional);
    }
    CHECK(!isDisplayedWarning(W::GeoFenceTrigger));
    CHECK(!isDisplayedWarning(W::EtwsTest));
    CHECK(!isDisplayedWarning(W::None));
    CHECK(isDisplayedWarning(W::Level1));
}

TEST(gsm7_page_fields) {
    CbPage p;
    CHECK(decodeCbPage(kCb1, 88, p) == CbError::None);
    CHECK_EQ(p.serial, 0x5235);
    CHECK_EQ(p.scope, 1);
    CHECK_EQ(p.message_code, 0x123);
    CHECK_EQ(p.update, 5);
    CHECK_EQ(p.message_id, 999);
    CHECK_EQ(p.dcs, 0x0F);
    CHECK_EQ(p.page, 1);
    CHECK_EQ(p.pages, 1);
    CHECK_EQ(p.text, std::string("Prova di allerta: restare a casa."));
    CHECK(p.language.empty());
    CHECK(!p.binary);
}

TEST(language_in_content) {
    CbPage p;
    CHECK(decodeCbPage(kCb2, 88, p) == CbError::None);
    CHECK_EQ(p.language, std::string("it"));
    CHECK_EQ(p.text, std::string("Test IT"));
    CHECK(decodeCbPage(kCb3, 88, p) == CbError::None);
    CHECK_EQ(p.language, std::string("it"));
    CHECK_EQ(p.text, std::string("Citt\xC3\xA0 \xE2\x82\xAC"));
}

TEST(page_zero_and_other_codings) {
    CbPage p;
    CHECK(decodeCbPage(kCb6, -1, p) == CbError::None);
    CHECK(p.page == 1 && p.pages == 1);
    CHECK_EQ(p.text, std::string("Page zero"));
    CHECK(decodeCbPage(kCb7, 88, p) == CbError::None);
    CHECK_EQ(p.text, std::string("\xD0\x96"));
    CHECK_EQ(p.replaced, 0u);
    CHECK(decodeCbPage(kCb8, 88, p) == CbError::None);
    CHECK_EQ(p.text, std::string("UDH ok"));
    CHECK(decodeCbPage(kCb9, 88, p) == CbError::None);
    CHECK(p.binary);
    CHECK(p.text.empty());
    CHECK_EQ(p.data.size(), 82u);
}

TEST(malformed_pages) {
    CbPage p;
    const std::string good = kCb1;
    CHECK(decodeCbPage(good.substr(0, 174), -1, p) == CbError::BadLength);
    CHECK(decodeCbPage(good + "00", -1, p) == CbError::BadLength);
    CHECK(decodeCbPage(good, 87, p) == CbError::BadLength);
    CHECK(decodeCbPage(good.substr(0, 175), -1, p) == CbError::BadHex);
    std::string bad = good;
    bad[20] = 'G';
    CHECK(decodeCbPage(bad, -1, p) == CbError::BadHex);
    auto withPage = [&](const char* pp) { std::string s = good; s.replace(10, 2, pp); return s; };
    CHECK(decodeCbPage(withPage("31"), -1, p) == CbError::BadPage);
    CHECK(decodeCbPage(withPage("10"), -1, p) == CbError::BadPage);
    CHECK(decodeCbPage(withPage("01"), -1, p) == CbError::BadPage);

    std::string udh = kCb8;
    udh.replace(12, 2, "60");
    CHECK(decodeCbPage(udh, -1, p) == CbError::BadUdh);
    udh = kCb8;
    udh.replace(14, 6, "7009FF");
    CHECK(decodeCbPage(udh, -1, p) == CbError::BadUdh);

    std::string sur = "005103E74811";
    for (int i = 0; i < 41; ++i) sur += (i % 2) ? "DC00" : "D83D";
    CHECK(decodeCbPage(sur, -1, p) == CbError::None);
    CHECK(p.replaced >= 1);
}

TEST(two_pages_in_any_order) {
    CbAssembler a;
    std::vector<CbMessage> out;
    CbPage p1, p2;
    CHECK(decodeCbPage(kCb4a, 88, p1) == CbError::None);
    CHECK(decodeCbPage(kCb4b, 88, p2) == CbError::None);
    CHECK(a.add(p2, 0, out));
    CHECK(out.empty());
    CHECK(a.add(p1, 100, out));
    CHECK_EQ(out.size(), 1u);
    if (!out.empty()) {
        CHECK_EQ(out[0].text, std::string("First page, second page."));
        CHECK_EQ(out[0].message_id, 1111);
        CHECK_EQ(out[0].pages_total, 2);
        CHECK(!out[0].incomplete);
    }
}

TEST(repeats_are_suppressed_until_the_window_ends) {
    CbConfig cfg;
    cfg.dedup_ms = 10000;
    CbAssembler a(cfg);
    std::vector<CbMessage> out;
    CbPage p;
    CHECK(decodeCbPage(kCb1, 88, p) == CbError::None);
    CHECK(a.add(p, 0, out));
    CHECK(!a.add(p, 5000, out));
    CHECK_EQ(out.size(), 1u);
    p.serial = static_cast<uint16_t>(p.serial + 1);
    CHECK(a.add(p, 6000, out));
    CHECK_EQ(out.size(), 2u);
    p.serial = static_cast<uint16_t>(p.serial - 1);
    CHECK(a.add(p, 10001, out));
    CHECK_EQ(out.size(), 3u);
}

TEST(missing_page_delivered_after_timeout) {
    CbConfig cfg;
    cfg.timeout_ms = 1000;
    CbAssembler a(cfg);
    std::vector<CbMessage> out;
    CbPage p1;
    CHECK(decodeCbPage(kCb4a, 88, p1) == CbError::None);
    a.add(p1, 0, out);
    uint32_t dl = 0;
    CHECK(a.nextDeadline(dl) && dl == 1000);
    a.expire(999, out);
    CHECK(out.empty());
    a.expire(1000, out);
    CHECK_EQ(out.size(), 1u);
    if (!out.empty()) {
        CHECK(out[0].incomplete);
        CHECK_EQ(out[0].text, std::string("First page, [...]"));
    }

    CbPage p2;
    CHECK(decodeCbPage(kCb4b, 88, p2) == CbError::None);
    CHECK(!a.add(p2, 1500, out));
}

TEST(slots_are_bounded) {
    CbConfig cfg;
    cfg.slots = 2;
    CbAssembler a(cfg);
    std::vector<CbMessage> out;
    CbPage p;
    CHECK(decodeCbPage(kCb4a, 88, p) == CbError::None);
    for (uint16_t id = 0; id < 3; ++id) {
        p.message_id = id;
        a.add(p, id * 10u, out);
    }
    CHECK_EQ(a.pending(), 2u);
    CHECK_EQ(out.size(), 1u);
    if (!out.empty()) CHECK_EQ(out[0].message_id, 0);
}

TEST(dedup_table_is_bounded) {
    CbConfig cfg;
    cfg.dedup_entries = 4;
    CbAssembler a(cfg);
    std::vector<CbMessage> out;
    CbPage p;
    CHECK(decodeCbPage(kCb1, 88, p) == CbError::None);
    for (uint16_t id = 0; id < 10; ++id) {
        p.message_id = id;
        a.add(p, 0, out);
    }
    p.message_id = 0;
    CHECK(a.add(p, 0, out));
    p.message_id = 9;
    CHECK(!a.add(p, 0, out));
}

int main() { return jacce_test::runAll(); }
