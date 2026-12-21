#include <cstdio>
#include <random>
#include <string>

#include "ModemText.h"
#include "ModemPdu.h"
#include "Text.h"
#include "check.h"

using namespace jacce::modem;

TEST(ui_sms_cost_matches_real_pdu_segmentation) {
    std::mt19937 rng(7682);
    const std::string symbols[] = {"e","è","€","{","~","Ω","å","\r","\n","ʃ","😀"};
    for (unsigned sample = 0; sample < 384; ++sample) {
        std::string message;
        const unsigned characters = 1 + rng() % 1240;
        for (unsigned i = 0; i < characters; ++i) message += symbols[rng() % (sample % 2 ? 9 : 11)];
        const auto estimate = jacce::text::smsLength(message);
        std::vector<SubmitPart> encoded;
        SubmitOptions options;
        const auto error = encodeSubmit("+390000001234",message,options,encoded);
        if (estimate.segments > options.max_parts) {
            CHECK(error == EncodeError::TooLong);
        } else {
            CHECK(error == EncodeError::None);
            CHECK_EQ(estimate.segments, int(encoded.size()));
        }
    }
}

TEST(dial_number_whitelist) {
    std::string n;
    CHECK(validateDialNumber("+39 333 123-4567", n));
    CHECK_EQ(n, std::string("+393331234567"));
    CHECK(validateDialNumber("(06) 1234.567", n));
    CHECK_EQ(n, std::string("061234567"));
    CHECK(validateDialNumber("*#06#", n));
    CHECK(validateDialNumber("112", n));
    CHECK(validateDialNumber(std::string(32, '1'), n));
    CHECK(!validateDialNumber(std::string(33, '1'), n));
    CHECK(!validateDialNumber("", n));
    CHECK(!validateDialNumber("+", n));
    CHECK(!validateDialNumber("   ", n));
    CHECK(!validateDialNumber("39+333", n));
    CHECK(!validateDialNumber("++39", n));
    CHECK(!validateDialNumber("333W1234", n));
    CHECK(!validateDialNumber("333p1", n));
    CHECK(!validateDialNumber("333I", n));
    CHECK(!validateDialNumber("\xEF\xBC\x91", n));
}

TEST(dial_number_cannot_inject_commands) {
    std::string n = "unchanged";

    const char* bad[] = {
        "123;+CMGD=1,4", "123;", ";", "123\r", "123\rAT+CMGD=1,4\r", "123\n", "123\x1A", "123\x1B",
        "123\"", "123,", "123 ;", "123\t", "123'", "123\\r",
    };
    for (const char* b : bad) {
        CHECK(!validateDialNumber(b, n));
        CHECK_EQ(n, std::string("unchanged"));
    }
    CHECK(!validateDialNumber(std::string("12\0" "3", 4), n));
    CHECK_EQ(displayNumber("+39;333"), std::string(""));
    CHECK_EQ(displayNumber("+39333"), std::string("+39333"));
}

TEST(dtmf_digits) {
    for (char c : std::string("0123456789*#ABCD")) CHECK(validDtmf(c));
    for (char c : std::string("aE;\r\n ,\"")) CHECK(!validDtmf(c));
}

TEST(sanitize_for_display) {
    CHECK_EQ(sanitizeForDisplay("a\x01" "b\x7f" "c"), std::string("abc"));
    CHECK_EQ(sanitizeForDisplay("l1\r\nl2\rl3"), std::string("l1\nl2\nl3"));
    CHECK_EQ(sanitizeForDisplay("pay\xe2\x80\xae" "gnp.exe"), std::string("paygnp.exe"));
    CHECK_EQ(sanitizeForDisplay("\xe2\x81\xa6x\xe2\x80\x8by\xef\xbb\xbf"), std::string("xy"));
    CHECK_EQ(sanitizeForDisplay("a\xff" "b"), std::string("a?b"));
    CHECK_EQ(sanitizeForDisplay("\xc2\x85x"), std::string("x"));
    CHECK_EQ(sanitizeForDisplay("citt\xc3\xa0"), std::string("citt\xc3\xa0"));
    CHECK_EQ(sanitizeForDisplay("\xe2\x82\xac\xe2\x82\xac", 4), std::string("\xe2\x82\xac"));
}

TEST(sanitizer_agrees_with_ui_sanitizer) {
    std::mt19937 rng(12345);
    const char alphabet[] = "aZ09 \r\n\t\x01\x1b\x7f\xc2\x85\xe2\x80\xae\x8b\xef\xbb\xbf\xf0\x9f\x98\x80\xed\xa0\x80\xc0\xaf";
    for (int i = 0; i < 20000; ++i) {
        std::string s;
        const int len = static_cast<int>(rng() % 40);
        for (int k = 0; k < len; ++k) s += alphabet[rng() % (sizeof alphabet - 1)];
        const size_t cap = 1 + rng() % 64;
        const std::string a = sanitizeForDisplay(s, cap);
        const std::string b = jacce::text::sanitizeUntrusted(s, cap);
        if (a != b) {
            CHECK_EQ(a, b);
            break;
        }
    }
}

TEST(sha256_fips_vectors) {
    auto hex = [](const uint8_t* d) {
        std::string s;
        char b[3];
        for (int i = 0; i < 32; ++i) {
            std::snprintf(b, sizeof b, "%02x", d[i]);
            s += b;
        }
        return s;
    };
    uint8_t out[32];

    sha256(reinterpret_cast<const uint8_t*>("abc"), 3, out);
    CHECK_EQ(hex(out), std::string("ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad"));
    const char* two = "abcdbcdecdefdefgefghfghighijhijkijkljklmklmnlmnomnopnopq";
    sha256(reinterpret_cast<const uint8_t*>(two), 56, out);
    CHECK_EQ(hex(out), std::string("248d6a61d20638b8e5c026930c3e6039a33ce45964ff2167f6ecedd419db06c1"));
    sha256(nullptr, 0, out);
    CHECK_EQ(hex(out), std::string("e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855"));
    const std::string million(1000000, 'a');
    sha256(reinterpret_cast<const uint8_t*>(million.data()), million.size(), out);
    CHECK_EQ(hex(out), std::string("cdc76e5c9914fb9281a1c7e284d73e67f1809a48a497200e046d39ccc7112cd0"));
}

int main() { return jacce_test::runAll(); }
