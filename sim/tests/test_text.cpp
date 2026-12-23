#include <cstdio>
#include <cstdlib>
#include <string>

#include "Text.h"

using namespace jacce::text;

#define CHECK(cond)                                                                       \
    do {                                                                                  \
        if (!(cond)) {                                                                    \
            std::fprintf(stderr, "%s:%d: CHECK failed: %s\n", __FILE__, __LINE__, #cond); \
            std::exit(1);                                                                 \
        }                                                                                 \
    } while (0)

static void sanitizeStripsControls() {
    CHECK(sanitizeUntrusted("a\x01" "b\x7f" "c") == "abc");
    CHECK(sanitizeUntrusted("line1\r\nline2\rline3") == "line1\nline2\nline3");
    CHECK(sanitizeUntrusted("tab\there") == "tab here");
    CHECK(sanitizeUntrusted("\xc2\x85x") == "x");
    CHECK(sanitizeUntrusted("\x1b[31mred") == "[31mred");
}

static void sanitizeStripsBidiAndInvisible() {

    CHECK(sanitizeUntrusted("pay\xe2\x80\xae" "gnp.exe") == "paygnp.exe");
    CHECK(sanitizeUntrusted("\xe2\x81\xa6x\xe2\x80\x8by\xef\xbb\xbf") == "xy");
}

static void sanitizeHandlesBadUtf8() {
    CHECK(sanitizeUntrusted("a\xff" "b") == "a?b");
    CHECK(sanitizeUntrusted("\xc0\xaf") == "??");
    CHECK(sanitizeUntrusted("\xed\xa0\x80") == "???");
    CHECK(sanitizeUntrusted("\xe2\x82") == "??");
    CHECK(sanitizeUntrusted("citt\xc3\xa0") == "citt\xc3\xa0");
}

static void sanitizeLimitsLength() {
    CHECK(sanitizeUntrusted(std::string(10000, 'x'), 100).size() == 100);

    CHECK(sanitizeUntrusted("ab\xc3\xa0", 3) == "ab");
}

static void foldKeepsTextReadable() {
    const char slice[]={'!', 'A', '\0', 'B', char(0xc3), 'X'};
    CHECK(foldForFont(std::string_view(slice+1, 4)) == "A?B?");
    CHECK(foldForFont(std::string_view{}) == "");
    CHECK(foldForFont("citt\xc3\xa0 perch\xc3\xa9") == "citt\xc3\xa0 perch\xc3\xa9");
    CHECK(foldForFont("\xe2\x80\x9cquote\xe2\x80\x9d \xe2\x80\x94 wait\xe2\x80\xa6") == "\xe2\x80\x9cquote\xe2\x80\x9d \xe2\x80\x94 wait\xe2\x80\xa6");
    CHECK(foldForFont("5\xe2\x82\xac") == "5\xe2\x82\xac");
    CHECK(foldForFont("\xf0\x9f\x98\x80!") == "?!");
    CHECK(foldForFont("\xef\x80\x8c") == "\xef\x80\x8c");
}

static void smsLengthGsm7() {
    auto l = smsLength("");
    CHECK(l.segments == 0 && l.left == 160);
    l = smsLength(std::string(160, 'a'));
    CHECK(l.gsm7 && l.segments == 1 && l.left == 0);
    l = smsLength(std::string(161, 'a'));
    CHECK(l.segments == 2 && l.per_segment == 153 && l.left == 2 * 153 - 161);
    l = smsLength("{}");
    CHECK(l.gsm7 && l.units == 4);
    l = smsLength("perch\xc3\xa9 citt\xc3\xa0 \xe2\x82\xac");
    CHECK(l.gsm7 && l.units == 6 + 1 + 5 + 1 + 2);
}

static void smsLengthUcs2() {
    auto l = smsLength("\xc3\xa2");
    CHECK(!l.gsm7 && l.units == 1 && l.per_segment == 70);
    l = smsLength("`");
    CHECK(!l.gsm7);
    l = smsLength("\xf0\x9f\x98\x80");
    CHECK(!l.gsm7 && l.units == 2);
    std::string s;
    for (int i = 0; i < 71; ++i) s += "\xc3\xa2";
    l = smsLength(s);
    CHECK(l.segments == 2 && l.per_segment == 67);
}

static void mobileBoundaryCases() {
    CHECK(mobileNumber("+39 333-1234", true)=="+393331234");
    CHECK(mobileNumber(u8"+39\u00a0333\u2011123\u202f4567",true)=="+393331234567");
    CHECK(mobileNumber(u8"+39\u200b333",true).empty());
    CHECK(mobileNumber("12\n34",true).empty());
    CHECK(mobileNumber("12;34",false).empty());
    CHECK(mobileNumber(" 1 1 2 ",false)=="112");
    CHECK(mobileNumber("++39",true).empty());
    CHECK(mobileNumber("*123#",false).empty());
    CHECK(mobileNumber("Service",true).empty());
    CHECK(mobileNumber("+"+std::string(20,'1'),true).size()==21);
    CHECK(mobileNumber("+"+std::string(21,'1'),true).empty());
    const auto gsm=smsLength(std::string(153,'^'));
    CHECK(gsm.gsm7 && gsm.segments==3 && gsm.left==151);
    std::string emoji;
    for (int i=0;i<67;++i) emoji+="\xf0\x9f\x98\x80";
    const auto unicode=smsLength(emoji);
    CHECK(!unicode.gsm7 && unicode.segments==3 && unicode.left==65);
    CHECK(smsLength(std::string(608,'^')).segments==8);
    CHECK(smsLength(std::string(609,'^')).segments==9);
}

static void modemSummaries() {
    CHECK(modemDetail("LTE / AUTO / 3.749V") == "LTE / AUTO / 3.749V");
    CHECK(modemDetail("CMGS: CMS 330 after data") == "CMGS: CMS 330 after data");
    CHECK(modemDetail("FDN=0 MO=1 SMS=3") == "FDN=0 MO=1 SMS=3");
    CHECK(modemDetail("ATD +39 (333) 123-4567: CEER 21") == "ATD ***: CEER 21");
    CHECK(modemDetail(u8"CEER: 39\u00a0333\u2011123\u202f4567") == "CEER: ***");
    CHECK(modemDetail("sub 01234567890123") == "sub ***");
    CHECK(modemDetail("+CMS ERROR: 304\r\n") == "+CMS ERROR: 304 ");
    CHECK(modemDetail(std::string(500,'x')).size()==80);
}

static void formatting() {
    CHECK(duration(0) == "0:00");
    CHECK(duration(252) == "4:12");
    CHECK(duration(3723) == "1:02:03");
    CHECK(ago(1000, 1030) == "now");
    CHECK(ago(1000, 1000 + 300) == "5 min");
    CHECK(ago(1000, 1000 + 7200) == "2 h");
    CHECK(ago(0, 1000) == "--");
    CHECK(shortHash("0123456789abcdef0123456789abcdef") == "0123..cdef");
    CHECK(shortHash("abcd") == "abcd");
}

int main() {
    sanitizeStripsControls();
    sanitizeStripsBidiAndInvisible();
    sanitizeHandlesBadUtf8();
    sanitizeLimitsLength();
    foldKeepsTextReadable();
    smsLengthGsm7();
    smsLengthUcs2();
    mobileBoundaryCases();
    modemSummaries();
    formatting();
    std::printf("text: all tests passed\n");
    return 0;
}
