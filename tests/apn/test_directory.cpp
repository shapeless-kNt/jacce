#ifdef NDEBUG
#undef NDEBUG
#endif
#include "../../src/modem/ApnDirectory.h"
#include "../../src/modem/PdpContext.h"
#include <cassert>
#include <cstdio>

int main() {
    using namespace jacce::modem::apn;
    // Host != MVNO. An unknown nonempty SPN never selects a generic profile.
    assert(lookup("22201", "Tim") == "wap.tim.it");
    assert(lookup("22201", "Kena Mobile R") == "web.kenamobile.it");
    assert(lookup("22207", "Kena Mobile") == "web.kenamobile.it");
    assert(lookup("22208", "") == "apn.fastweb.it");
    assert(lookup("22210", " VODAFONE IT  ") == "mobile.vodafone.it");
    assert(lookup("22210", "Ho.") == "web.ho-mobile.it");
    assert(lookup("22210", "PosteMobile") == "wap.postemobile.it");
    assert(lookup("22233", "postemobile") == "wap.postemobile.it");
    assert(lookup("22236", "DIGI") == "digi.mobile");
    assert(lookup("22250", "") == "iliad");
    assert(lookup("22250", "ILIAD") == "iliad");
    assert(lookup("22253", "CoopVoce") == "internet.coopvoce.it");
    assert(lookup("22288", "WINDTRE") == "internet.it");
    assert(lookup("22299", "Very Mobile") == "internet.it");
    assert(lookup("22299", "FASTWEB") == "apn.fastweb.it");
    for (auto h : {"22201", "22210", "22233", "22288", "22299"}) {
        assert(lookup(h, "").empty());
        assert(lookup(h, "unknown").empty());
    }
    for (auto h : {"", "0", "2221", "222010", "022201", " 22201", "22201 ", "222O1", "00101", "999999"})
        assert(lookup(h, "TIM").empty());
    assert(lookup("22250", "other").empty());
    assert(lookup("22250", " ").empty());
    assert(lookup("22250", std::string_view("iliad\0", 6)).empty());
    assert(lookup("22210", "ho").empty());
    assert(lookup("22210", "Vodafone IT extra").empty());
    assert(lookup("22235", "Lycamobile").empty()); // credentials required
    assert(lookup("22254", "Plintron").empty());
    assert(lookup("22254", "Italia Power").empty()); // PAP
    assert(lookup("20815", "Free") == "free");
    assert(lookup("302320", "") == "chatrweb.apn");
    assert(lookup("405861", "") == "jionet");
    assert(lookup("46001", "China Unicom") == "3gnet");
    assert(lookup("50502", "Optus") == "yesinternet");
    assert(lookup("65510", "") == "mymtn");
    assert(lookup("72421", "") == "internet.ligue.vc");

    unsigned previous = 0;
    std::string_view last;
    unsigned count = 0, homes = 0, plain = 0;
    for (const auto& r : detail::directory) {
        const auto h = std::to_string(r.key).substr(1);
        assert(r.spnOffset < sizeof detail::strings && r.internetOffset < sizeof detail::strings);
        const char* spn = detail::strings + r.spnOffset;
        assert(r.key > previous || (r.key == previous && last < spn));
        if (previous != r.key) ++homes;
        if (!*spn) ++plain;
        auto found = lookup(h, spn);
        assert(!found.empty() && found == detail::strings + r.internetOffset && found.size() <= 62 && internet(found));
        assert(found.find_first_not_of("abcdefghijklmnopqrstuvwxyz0123456789.-") == std::string::npos);
        assert(found != "default" && found != "ims" && found != "mms" && found != "sos");
        assert(lookup(h, "unknown#operator").empty());
        previous = r.key;
        last = spn;
        ++count;
    }
    std::printf("PASS: %u records, %u home PLMNs, %u without SPN\n", count, homes, plain);
}
