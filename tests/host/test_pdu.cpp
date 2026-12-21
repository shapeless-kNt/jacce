#include <string>
#include <vector>

#include "ModemGsm7.h"
#include "ModemPdu.h"
#include "check.h"

using namespace jacce::modem;

namespace {

const char* kOa = "0C91933313325476";
const char* kTs = "62115201000040";
constexpr int64_t kTsUtc = 1795597200;

std::string deliver(const std::string& fo, const std::string& dcs, const std::string& udl_ud) {
    return "00" + fo + kOa + "00" + dcs + kTs + udl_ud;
}
int tpduLen(const std::string& hex) {
    return static_cast<int>(hex.size() / 2) - 1;
}

}

TEST(dreamfabric_deliver_hellohello) {

    const std::string hex = "07917283010010F5040BC87238880900F10000993092516195800AE8329BFD4697D9EC37";
    SmsPdu p;
    CHECK(decodePdu(hex, 28, p) == PduError::None);
    CHECK(p.type == SmsPdu::Type::Deliver);
    CHECK_EQ(p.smsc, std::string("+27381000015"));
    CHECK_EQ(p.address, std::string("27838890001"));
    CHECK(!p.address_alnum);
    CHECK_EQ(p.text, std::string("hellohello"));
    CHECK(p.scts.valid);
    CHECK_EQ(p.scts.year, 1999);
    CHECK_EQ(p.scts.month, 3);
    CHECK_EQ(p.scts.day, 29);
    CHECK_EQ(p.scts.hour, 15);
    CHECK_EQ(p.scts.second, 59);
    CHECK_EQ(p.scts.tz_quarters, 8);
    CHECK_EQ(p.scts.utc, static_cast<int64_t>(922713419));
    CHECK(decodePdu(hex, 29, p) == PduError::LengthMismatch);
}

TEST(dreamfabric_submit_hellohello) {

    SmsPdu p;
    CHECK(decodePdu("0011000B916407281553F80000AA0AE8329BFD4697D9EC37", 23, p) == PduError::None);
    CHECK(p.type == SmsPdu::Type::Submit);
    CHECK_EQ(p.address, std::string("+46708251358"));
    CHECK_EQ(p.text, std::string("hellohello"));
}

TEST(gsm7_pack_known_value) {

    uint8_t s[10] = {0x68, 0x65, 0x6C, 0x6C, 0x6F, 0x68, 0x65, 0x6C, 0x6C, 0x6F};
    uint8_t out[9] = {};
    CHECK(gsm7::pack(s, 10, 0, out, sizeof out));
    const uint8_t want[9] = {0xE8, 0x32, 0x9B, 0xFD, 0x46, 0x97, 0xD9, 0xEC, 0x37};
    for (int i = 0; i < 9; ++i) CHECK_EQ(out[i], want[i]);
    uint8_t back[10];
    CHECK(gsm7::unpack(out, 9, 0, 10, back));
    for (int i = 0; i < 10; ++i) CHECK_EQ(back[i], s[i]);
    CHECK(!gsm7::unpack(out, 8, 0, 10, back));
}

TEST(ucs2_with_surrogate_pair) {

    const std::string hex = deliver("04", "08", "0E004300690061006F0020D83DDE00");
    SmsPdu p;
    CHECK(decodePdu(hex, tpduLen(hex), p) == PduError::None);
    CHECK(p.alphabet == SmsAlphabet::Ucs2);
    CHECK_EQ(p.address, std::string("+393331234567"));
    CHECK_EQ(p.text, std::string("Ciao \xF0\x9F\x98\x80"));
    CHECK_EQ(p.replaced, 0u);
    CHECK(p.scts.valid);
    CHECK_EQ(p.scts.utc, kTsUtc);
    CHECK_EQ(p.scts.tz_quarters, 4);
}

TEST(ucs2_bad_surrogates_and_nul_replaced) {

    const std::string hex = deliver("04", "08", "0AD83D0041DE000000D83D");
    SmsPdu p;
    CHECK(decodePdu(hex, tpduLen(hex), p) == PduError::None);
    CHECK_EQ(p.text, std::string("\xEF\xBF\xBD" "A" "\xEF\xBF\xBD\xEF\xBF\xBD\xEF\xBF\xBD"));
    CHECK_EQ(p.replaced, 4u);

    const std::string odd = deliver("04", "08", "03004100");
    CHECK(decodePdu(odd, tpduLen(odd), p) == PduError::None);
    CHECK_EQ(p.text, std::string("A"));
    CHECK_EQ(p.replaced, 1u);
}

TEST(gsm7_extension_table) {

    const std::string hex = deliver(
        "04", "00", "20507959AF7FEB40B54D19B4E1BDD71B1F68D3DBA0F09BD406B8A16C5E");
    SmsPdu p;
    CHECK(decodePdu(hex, tpduLen(hex), p) == PduError::None);
    CHECK_EQ(p.text, std::string("Prezzo: 5\xE2\x82\xAC [ok] ~{x}|^\\"));
}

TEST(gsm7_undefined_escape_and_trailing_escape) {
    uint8_t s[] = {0x1B, 0x41, 0x1B, 0x1B, 0x61, 0x1B};
    std::string out;
    CHECK_EQ(gsm7::decode(s, sizeof s, out), 2u);
    CHECK_EQ(out, std::string("A a"));
}

TEST(concat_8bit_gsm7_with_fill_bit) {

    const std::string hex = deliver("44", "00", "0D050003CC0201906536FB0D02");
    SmsPdu p;
    CHECK(decodePdu(hex, tpduLen(hex), p) == PduError::None);
    CHECK(p.udhi);
    CHECK(p.concat.present);
    CHECK(!p.concat.ref16);
    CHECK_EQ(p.concat.ref, 0xCC);
    CHECK_EQ(p.concat.total, 2);
    CHECK_EQ(p.concat.seq, 1);
    CHECK_EQ(p.text, std::string("Hello "));
    const std::string hex2 = deliver("44", "00", "0C050003CC0202EE6F399B0C");
    CHECK(decodePdu(hex2, tpduLen(hex2), p) == PduError::None);
    CHECK_EQ(p.concat.seq, 2);
    CHECK_EQ(p.text, std::string("world"));
}

TEST(concat_16bit_ref_ucs2) {

    const std::string hex = deliver("44", "08", "1106080412340201004300690061006F0020");
    SmsPdu p;
    CHECK(decodePdu(hex, tpduLen(hex), p) == PduError::None);
    CHECK(p.concat.present && p.concat.ref16);
    CHECK_EQ(p.concat.ref, 0x1234);
    CHECK_EQ(p.text, std::string("Ciao "));
}

TEST(concat_ie_out_of_range_is_ignored) {

    for (const char* udh : {"050003CC0200", "050003CC0203", "050003CC0000"}) {
        const std::string hex = deliver("44", "08", std::string("08") + udh + "0041");
        SmsPdu p;
        CHECK(decodePdu(hex, tpduLen(hex), p) == PduError::None);
        CHECK(!p.concat.present);
        CHECK_EQ(p.text, std::string("A"));
    }

    const std::string hex = deliver("44", "08", "0906000400010203000041");
    SmsPdu p;
    CHECK(decodePdu(hex, tpduLen(hex), p) == PduError::None);
    CHECK(!p.concat.present);
}

TEST(alphanumeric_sender) {

    SmsPdu p;
    CHECK(decodePdu("000406D0D464130000621152010000400550F9BBFD06", -1, p) == PduError::None);
    CHECK(p.address_alnum);
    CHECK_EQ(p.address, std::string("TIM"));
    CHECK_EQ(p.text, std::string("Promo"));
    CHECK(decodePdu("00040DD049B7F93D6D4E010000621152010000400550F9BBFD06", -1, p) == PduError::None);
    CHECK_EQ(p.address, std::string("InfoSMS"));
}

TEST(data8_and_flash) {
    SmsPdu p;
    CHECK(decodePdu(deliver("04", "04", "04DEADBEEF"), -1, p) == PduError::None);
    CHECK(p.alphabet == SmsAlphabet::Data8);
    CHECK_EQ(p.data, std::string("\xDE\xAD\xBE\xEF"));
    CHECK(p.text.empty());
    CHECK(decodePdu(deliver("04", "10", "054676788E06"), -1, p) == PduError::None);
    CHECK_EQ(p.msg_class, 0);
    CHECK_EQ(p.text, std::string("Flash"));
}

TEST(max_160_septets) {
    std::string ud = "A0";

    for (int i = 0; i < 20; ++i) ud += "E170381C0E87C3";
    SmsPdu p;
    CHECK(decodePdu(deliver("04", "00", ud), -1, p) == PduError::None);
    CHECK_EQ(p.text, std::string(160, 'a'));
}

TEST(malformed_length_fields) {
    SmsPdu p;

    CHECK(decodePdu("0", -1, p) == PduError::BadHex);
    CHECK(decodePdu("0G", -1, p) == PduError::BadHex);
    CHECK(decodePdu("", -1, p) == PduError::BadHex);
    CHECK(decodePdu(std::string(2 * (kLimitPduBytes + 1), '0'), -1, p) == PduError::TooLong);

    CHECK(decodePdu("0C91" + std::string(22, '1'), -1, p) == PduError::BadSmscLength);

    CHECK(decodePdu("0791728301", -1, p) == PduError::Truncated);

    CHECK(decodePdu("0002", -1, p) == PduError::UnsupportedType);
    CHECK(decodePdu("0003", -1, p) == PduError::UnsupportedType);

    CHECK(decodePdu("000415911111111111111111111", -1, p) == PduError::BadHex);
    CHECK(decodePdu("00041591111111111111111111110000", -1, p) == PduError::BadAddressLength);

    CHECK(decodePdu("00040C9193", -1, p) == PduError::Truncated);

    CHECK(decodePdu("00040C91933313325476000062115201", -1, p) == PduError::Truncated);

    CHECK(decodePdu(deliver("04", "00", "A1" + std::string(282, '0')), -1, p) == PduError::BadUdl);

    CHECK(decodePdu(deliver("04", "08", "8D" + std::string(282, '0')), -1, p) == PduError::BadUdl);

    CHECK(decodePdu(deliver("04", "00", "0AE8329B"), -1, p) == PduError::BadUdl);

    CHECK(decodePdu(deliver("44", "08", "07100003CC020100"), -1, p) == PduError::BadUdh);

    CHECK(decodePdu(deliver("44", "08", "07050009CC020100"), -1, p) == PduError::BadUdh);

    CHECK(decodePdu(deliver("44", "08", "0403000005"), -1, p) == PduError::BadUdh);

    CHECK(decodePdu(deliver("44", "08", "00"), -1, p) == PduError::BadUdh);

    CHECK(decodePdu(deliver("44", "00", "06050003CC0201"), -1, p) == PduError::BadUdh);

    CHECK(decodePdu(deliver("44", "00", "03050003"), -1, p) == PduError::BadUdh);

    CHECK(decodePdu("0019000B916407281553F80000AABB", -1, p) == PduError::Truncated);
}

TEST(timestamp_bcd_garbage_is_invalid_not_fatal) {
    const std::string hex = "00040C91933313325476000062F152010000400141";
    SmsPdu p;
    CHECK(decodePdu(hex, -1, p) == PduError::None);
    CHECK(!p.scts.valid);
    CHECK_EQ(p.text, std::string("A"));

    SmsPdu q;
    CHECK(decodePdu("00040C9193331332547600006211520100008A0141", -1, q) == PduError::None);
    CHECK_EQ(q.scts.tz_quarters, -28);
    CHECK_EQ(q.scts.utc, kTsUtc + 4 * 900 + 28 * 900);
}

TEST(encode_single_gsm7_matches_reference) {
    std::vector<SubmitPart> parts;
    CHECK(encodeSubmit("+46708251358", "hellohello", SubmitOptions{}, parts) == EncodeError::None);
    CHECK_EQ(parts.size(), 1u);

    CHECK_EQ(parts[0].hex, std::string("0011000B916407281553F80000A70AE8329BFD4697D9EC37"));
    CHECK_EQ(parts[0].tpdu_len, 23);
}

TEST(encode_national_number_and_star_hash) {
    std::vector<SubmitPart> parts;
    CHECK(encodeSubmit("*123#", "x", SubmitOptions{}, parts) == EncodeError::None);

    CHECK_EQ(parts[0].hex.substr(0, 18), std::string("00110005811A32FB00"));
}

TEST(encode_rejects) {
    std::vector<SubmitPart> parts;
    CHECK(encodeSubmit("12;3", "x", SubmitOptions{}, parts) == EncodeError::BadNumber);
    CHECK(encodeSubmit("", "x", SubmitOptions{}, parts) == EncodeError::BadNumber);
    CHECK(encodeSubmit("123456789012345678901", "x", SubmitOptions{}, parts) == EncodeError::BadNumber);
    CHECK(encodeSubmit("123", "", SubmitOptions{}, parts) == EncodeError::Empty);
    CHECK(encodeSubmit("123", "a\xFF", SubmitOptions{}, parts) == EncodeError::BadUtf8);
    CHECK(encodeSubmit("123", std::string("a\0b", 3), SubmitOptions{}, parts) == EncodeError::BadUtf8);
    SubmitOptions two;
    two.max_parts = 2;
    CHECK(encodeSubmit("123", std::string(307, 'a'), two, parts) == EncodeError::TooLong);
    CHECK(encodeSubmit("123", std::string(306, 'a'), two, parts) == EncodeError::None);
}

namespace {

void roundTrip(const std::string& text, size_t want_parts, bool want_gsm, uint8_t ref = 7) {
    std::vector<SubmitPart> parts;
    SubmitOptions opt;
    opt.concat_ref = ref;
    opt.max_parts = 20;
    CHECK(encodeSubmit("+393331234567", text, opt, parts) == EncodeError::None);
    CHECK_EQ(parts.size(), want_parts);
    std::string joined;
    for (size_t i = 0; i < parts.size(); ++i) {
        SmsPdu p;
        CHECK(decodePdu(parts[i].hex, parts[i].tpdu_len, p) == PduError::None);
        CHECK(p.type == SmsPdu::Type::Submit);
        CHECK_EQ(p.address, std::string("+393331234567"));
        CHECK(p.alphabet == (want_gsm ? SmsAlphabet::Gsm7 : SmsAlphabet::Ucs2));
        CHECK_EQ(p.replaced, 0u);
        if (want_parts > 1) {
            CHECK(p.concat.present);
            CHECK_EQ(p.concat.ref, ref);
            CHECK_EQ(p.concat.total, want_parts);
            CHECK_EQ(p.concat.seq, i + 1);
        } else {
            CHECK(!p.concat.present);
        }
        joined += p.text;
    }
    CHECK_EQ(joined, text);
}

}

TEST(round_trips) {
    roundTrip("Ci vediamo alle 8 in piazza", 1, true);
    roundTrip(std::string(160, 'x'), 1, true);
    roundTrip(std::string(161, 'x'), 2, true);
    roundTrip(std::string(153 * 3, 'y'), 3, true);
    roundTrip("Perch\xC3\xA9 no? \xC3\xA8 gi\xC3\xA0 l\xC3\xAC", 1, true);
    roundTrip("Costa 5\xE2\x82\xAC {ok}", 1, true);
    roundTrip("Citt\xC3\xA0 \xC3\xB2 \xC3\xA7", 1, false);
    roundTrip(std::string(70, 'z') + "\xD0\x96", 2, false);
    roundTrip("\xF0\x9F\x98\x80 emoji", 1, false);
}

TEST(split_never_breaks_escape_or_surrogate_pairs) {

    std::string t(152, 'a');
    t += "\xE2\x82\xAC";
    t += std::string(10, 'b');
    roundTrip(t, 2, true);
    std::vector<SubmitPart> parts;
    CHECK(encodeSubmit("123", t, SubmitOptions{}, parts) == EncodeError::None);
    SmsPdu p1;
    CHECK(decodePdu(parts[0].hex, parts[0].tpdu_len, p1) == PduError::None);
    CHECK_EQ(p1.text, std::string(152, 'a'));

    std::string u(66, 'a');
    u += "\xF0\x9F\x98\x80";
    u += "\xD0\x96\xD0\x96\xD0\x96\xD0\x96";
    roundTrip(u, 2, false);
    CHECK(encodeSubmit("123", u, SubmitOptions{}, parts) == EncodeError::None);
    CHECK(decodePdu(parts[0].hex, parts[0].tpdu_len, p1) == PduError::None);
    CHECK_EQ(p1.text, std::string(66, 'a'));
}

TEST(b15_gsm7_single_and_multipart_with_accented_letters) {
    for (size_t length : {127u, 181u}) {
        const auto text = std::string(length - 1, 'a') + "\xC3\xBC";
        roundTrip(text, length == 127 ? 1 : 2, true);
        std::vector<SubmitPart> parts;
        CHECK(encodeSubmit("+490000000000", text, SubmitOptions{}, parts) == EncodeError::None);
        for (const auto& part : parts) {
            CHECK_EQ(part.hex.substr(0, 6), length == 127 ? "001100" : "005100");
            CHECK_EQ(part.hex.substr(22, 6), "0000A7");
            CHECK_EQ(part.tpdu_len, tpduLen(part.hex));
        }
    }
}

TEST(civil_time) {
    CHECK_EQ(unixFromCivil(1970, 1, 1, 0, 0, 0), static_cast<int64_t>(0));
    CHECK_EQ(unixFromCivil(2000, 3, 1, 0, 0, 0), static_cast<int64_t>(951868800));
    CHECK_EQ(unixFromCivil(2026, 11, 25, 9, 0, 0), kTsUtc);
}

int main() { return jacce_test::runAll(); }
