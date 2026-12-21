// Standalone host test: c++ -std=c++17 -Isrc tests/apn/test_context.cpp -o /tmp/test_context
#ifdef NDEBUG
#undef NDEBUG
#endif
#include "modem/PdpContext.h"
#include <cassert>
#include <cstdio>

namespace {
using namespace jacce::modem::apn;
using View = std::string_view;

void syntax() {
    for (auto s : {"a", "internet", "em", "wap.tim.it", "web.omnitel.it", "iBox.Tim.it",
                   "3.dk", "net-4G", "example-apn.foo-bar", "CMNET", "vzwinternet", "timsmart",
                   "services.telenor.se"})
        assert(valid(s) && internet(s));
    assert(valid(std::string(62,'x')) && !valid(std::string(63,'x')));
    assert(valid(std::string(60,'a') + ".b") && !valid(std::string(61,'a') + ".b"));
    for (auto s : {"", " ", " apn", "apn ", ".", ".a", "a..b", "abc.", "a.-b", "a-.b", "-a", "a-",
                   "a;.b", "a\tb", "a b", "a,b", "a=1", "*", "x/y", "apn_01", "rac34", "LACab",
                   "rNc", "SGSN4.x", "x.GpRS", "gprs", "apn\rATD", "a\n", "a\"b", "AT+X", "www.é"})
        assert(!valid(s) && !internet(s));
    for (int c = 0; c <= 255; ++c) {
        const auto text = std::string("ok") + char(c) + "ok";
        const bool letter = (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z');
        assert(valid(text) == (letter || (c >= '0' && c <= '9') || c == '-' || c == '.'));
    }
    for (auto s : {"ims", "iMs.PLMN", "mms.wind", "ims2", "emergency", "SOS", "sos.example",
                   "mms1", "mmsc", "operator.IMS", "test-MmS", "emergency-ims", "xcap", "supl",
                   "vowifi", "volte", "vzwims", "EPDG", "voip", "voice", "sms", "rcs", "vvm",
                   "admin", "fota", "cbs", "dm", "service-only", "M2M", "private", "dun",
                   "providerims", "vzWadmin", "xyzMMS", "services"})
        assert(valid(s) && !internet(s));
}

void configured() {
    Context c;
    assert(c.cid == -1 && !c.simple && !c.mayBeDynamic && c.type.empty() && c.name.empty());
    for (auto s : {"+CGDCONT: 1,\"IP\",\"\"", "+CGDCONT: 1,\"IP\",\"internet\"",
                   "+CGDCONT: 1,\"IP\",\"internet\",\"\",0,0,,,,",
                   "+CGDCONT: 1,\"IP\",\"internet\",\"0.0.0.0\",0,0,,,,",
                   "+CGDCONT:1,\"IPV4V6\",\"internet\",,0,0,0,0,0,0",
                   "+CGDCONT: 1, \"IP\", \"internet\", \"\", 0, 0, 0, 0, 0, 0 "}) {
        assert(parseContext(s,c) && c.simple && !c.mayBeDynamic && c.cid == 1);
        assert(c.type == "IP" || c.type == "IPV4V6");
        assert(c.name == "internet" || c.name.empty());
    }
    for (auto s : {"+CGDCONT: 1,\"IPV6\",\"internet\"", "+CGDCONT: 1,\"IP\",\"Ims\"",
                   "+CGDCONT: 1,\"IP\",\"mms.test\"", "+CGDCONT: 2,\"IP\",\"internet\"",
                   "+CGDCONT: 15,\"IPV4V6\",\"data\"", "+CGDCONT: 1,\"IP\",\"x\",\"10.0.0.1\",0,0,,,,",
                   "+CGDCONT: 1,\"IPV4V6\",\"x\",\"2001:db8::5\",0,0,0,0,0,0",
                   "+CGDCONT: 1,\"IP\",\"x\",,1,0", "+CGDCONT: 1,\"IP\",\"x\",,0,1",
                   "+CGDCONT: 1,\"IP\",\"x\",,0,0,1", "+CGDCONT: 1,\"IP\",\"x\",,0,0,0,1",
                   "+CGDCONT: 1,\"IP\",\"x\",,0,0,0,2", "+CGDCONT: 1,\"IP\",\"x\",,0,0,0,0,1",
                   "+CGDCONT: 1,\"IP\",\"x\",,0,0,0,0,0,1"})
        assert(parseContext(s,c) && !c.simple);
    // Format reported by A7682E. Do not copy assigned addresses into a write.
    assert(parseContext("+CGDCONT: 1,\"IP\",\"vmi.velcom.by.mnc001.mcc257.gprs\",\"10.95.156.130\",0,0,,,,",c));
    assert(c.cid == 1 && c.type == "IP" && c.name == "vmi.velcom.by" && !c.simple && c.mayBeDynamic);
    for (auto s : {"+CGDCONT: 1,\"IP\",\"web.mnc015.mcc222.gprs\"",
                   "+CGDCONT: 1,\"IP\",\"web\",\"192.0.2.1\",0,0,,,,",
                   "+CGDCONT: 1,\"IPV4V6\",\"web\",\"2001:db8::1\",0,0,,,,",
                   "+CGDCONT: 1,\"IPV4V6\",\"web\",\"192.0.2.1 2001:db8::1\",0,0,,,,"})
        assert(parseContext(s,c) && c.name == "web" && c.mayBeDynamic && !c.simple);
    for (auto s : {"+CGDCONT: 1,\"IP\",\"web.mnc015.mcc222.gprs\",\"\",0,0,0,1,0,0",
                   "+CGDCONT: 1,\"IP\",\"\",\"192.0.2.1\",0,0,,,,",
                   "+CGDCONT: 1,\"IP\",\"ims.mnc015.mcc222.gprs\",\"192.0.2.1\",0,0,,,,",
                   "+CGDCONT: 1,\"IPV6\",\"web\",\"2001:db8::1\",0,0,,,,",
                   "+CGDCONT: 2,\"IP\",\"web\",\"192.0.2.1\",0,0,,,,",
                   "+CGDCONT: 1,\"IP\",\"web\",\"192.0.2.1\",1,0,,,,"})
        assert(parseContext(s,c) && !c.simple && !c.mayBeDynamic);
    assert(parseContext("+CGDCONT: 8,\"IPV4V6\",\"IMS\",\"10.71.53.104\",0,0,0,2,1,1",c));
    assert(c.cid == 8 && c.name == "IMS" && !c.simple && !c.mayBeDynamic);
    for (auto s : {"", "+CGDCONT: 1", "CGDCONT:1,\"IP\",\"x\"", "+CGDCONT: (1-15),\"IP\",,,(0-2)",
                   "+CGDCONT: 0,\"IP\",\"x\"", "+CGDCONT: 16,\"IP\",\"x\"", "+CGDCONT: 01,\"IP\",\"x\"",
                   "+CGDCONT: 1,IP,\"x\"", "+CGDCONT: 1,\"IP\",a", "+CGDCONT: 1,\"PPP\",\"x\"",
                   "+CGDCONT: 1,\"IP\",\"foo", "+CGDCONT: 1,\"IP\",\"x\";\"y\"",
                   "+CGDCONT: 1,\"IP\",\"x\",,3", "+CGDCONT: 1,\"IP\",\"x\",,0,2",
                   "+CGDCONT: 1,\"IP\",\"x\",,0,0,0,0,0,0,0", "+CGDCONT: 1,\"IP\",\"x\",,0,0,0,0,0,2",
                   "+CGDCONT: 1,\"IP\",\"x\",bad", "+CGDCONT: 1,\"IP\",\"x\",\"bad\"",
                   "+CGDCONT: 1,\"IP\",\"x\",\"256.0.0.1\"", "+CGDCONT: 1,\"IP\",\"x\",\"0.0.0\"",
                   "+CGDCONT: 1,\"IP\",\"x\",\"0.0.0.0.\"", "+CGDCONT: 1,\"IPV4V6\",\"x\",\"ab::4::3\"",
                   "+CGDCONT: 1,\"IP\",\"foo bar\"", "+CGDCONT: 1,\"IP\",\"x\"\r\nOK"}) {
        c = {1,"IP","stale",true};
        assert(!parseContext(s,c) && c.cid == -1 && !c.simple && !c.mayBeDynamic && c.name.empty() && c.type.empty());
    }
}

void dynamic() {
    int cid = -1;
    std::string name;
    for (auto s : {"+CGCONTRDP: 1,5,\"web\"", "+CGCONTRDP:1,5,web",
                   "+CGCONTRDP: 1, 5, \"web.mNc001.McC222.Gprs\",\"10.0.0.1.255.255.255.0\"",
                   "+CGCONTRDP: 1,5,\"web\",\"2001:db8::1/64\",,\"2001:db8::53\"",
                   "+CGCONTRDP: 1,5,\"web.mnc002.mcc238.gprs\",\"10.1.2.3\",\"\",\"10.4.0.240\",\"10.4.0.230\",\"\",\"\",0,01500"})
        assert(parseDynamic(s,cid,name) && cid == 1 && name == "web");
    assert(parseDynamic("+CGCONTRDP: 10,6,\"IMS.mnc001.mcc257.gprs\",,,,,,,1",cid,name));
    assert(cid == 10 && name == "IMS" && !internet(name));
    for (auto s : {"", "+CGCONTRDP: 1,5", "+CGCONTRDP: 1,5,\"\"", "+CGCONTRDP: 1,,net",
                   "+CGCONTRDP: 0,5,net", "+CGCONTRDP: 16,5,net", "+CGCONTRDP: 1,99,net",
                   "+CGCONTRDP: 1,\"5\",net", "+CGCONTRDP: 1,5,\"x\"extra", "+CGCONTRDP: 1,5,\"a,b\"",
                   "+CGCONTRDP: 1,5,net.mnc001.mcc22.gprs", "+CGCONTRDP: 1,5,net.mnc001.mcc222",
                   "+CGCONTRDP: 1,5,net.mnc001.mcc222.gprs.other", "+CGCONTRDP: 1,5,net.mnc001.mcc222.gprs.",
                   "+CGCONTRDP: 1,5,net.mncA01.mcc123.gprs", "+CGCONTRDP: 1,5,net,,,,,,,1",
                   "+CGCONTRDP: 1,5,net,garbage", "+CGCONTRDP: 1,5,net\nOK"}) {
        cid = 1;
        name = "stale";
        assert(!parseDynamic(s,cid,name) && cid == -1 && name.empty());
    }
    assert(!parseDynamic("+CGCONTRDP:1,5,web" + std::string(30,','),cid,name));
    assert(!parseDynamic("+CGCONTRDP:1,5," + std::string(1024,'x'),cid,name));
}

void efAd() {
    int digits = -1;
    assert(parseMncLength("+CRSM: 144,0,\"00000002\"",digits) && digits == 2);
    assert(parseMncLength("+CRSM:144, 0, 00fFffF3",digits) && digits == 3);
    assert(parseMncLength("+CRSM: 145,31,\"00FFFFF2\"",digits) && digits == 2);
    for (auto s : {"", "+CRSM: 144,0", "+CRSM: 144,0,\"000002\"", "+CRSM: 144,0,00000002AA",
                   "+CRSM: 144,0,00000003,0", "+CRSM: 144,0,00000000", "+CRSM: 144,0,000000ff",
                   "+CRSM: 144,0,00000012xy", "+CRSM: 144,0,000Q0002", "+CRSM: 144,0,00000001",
                   "+CRSM: 144,1,00000002", "+CRSM: 145,256,00000003", "+CRSM: 106,130,00000003",
                   "+CRSM: 144,0,\"00000002", "+CRSM: \"144\",0,00000002", "+CRSM: 144,0,00000003\n"}) {
        digits = 3;
        assert(!parseMncLength(s,digits) && digits == 0);
    }
    for (int b = 0; b < 256; ++b) {
        char line[48];
        std::snprintf(line,sizeof line,"+CRSM: 144,0,\"000000%02X\"",unsigned(b));
        const int low = b & 15;
        assert(parseMncLength(line,digits) == (low == 2 || low == 3));
        assert(digits == ((low == 2 || low == 3) ? low : 0));
    }
}

void malformed() {
    // All inserted control characters must be rejected, including embedded NUL.
    Context context;
    int id, digits;
    std::string name;
    for (std::string input : {"+CGDCONT: 1,\"IP\",\"web\"", "+CGCONTRDP: 1,5,\"web\"",
                              "+CRSM: 144,0,\"00000002\""}) {
        for (size_t i = 0; i <= input.size(); ++i) {
            for (int c : {0,9,10,13,27,127,255}) {
                const auto bad = input.substr(0,i) + char(c) + input.substr(i);
                assert(!parseContext(bad,context) && !parseDynamic(bad,id,name) && !parseMncLength(bad,digits));
            }
        }
    }
}
} // namespace

int main() {
    syntax();
    configured();
    dynamic();
    efAd();
    malformed();
    std::puts("PASS APN: syntax, service exclusion, SIMCom PDP, operator suffix, dynamic parameters and EF_AD");
}
