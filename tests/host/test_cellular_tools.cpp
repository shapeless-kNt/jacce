#include "CellularTools.h"
#include "check.h"
#include <algorithm>
#include <set>

using namespace jacce::modem::tools;

TEST(scan_real_manual_with_optional_technologies_and_capabilities) {
    std::vector<Operator> rows;
    // The AT manual V2.04 section 4.2.2 includes a 3G entry unsupported by this modem.
    CHECK(parseScan("+COPS: (2,\"CHN-UNICOM\",\"UNICOM\",\"46001\",7),(1,\"CHN-UNICOM\",\"UNICOM\",\r\n"
                    "\"46001\",2),(1,\"CHN-UNICOM\",\"UNICOM\",\"46001\",0),(3,\"CHINA MOBILE\",\"CMCC\","
                    "\"46000\",7),(3,\"CHN-CT\",\"CT\",\"46011\",7),(3,\"CHINA MOBILE\",\"CMCC\",\"46000\","
                    "0),,(0,1,2,3,4),(0,1,2)\r\n",rows));
    CHECK_EQ(rows.size(),5u);
    if (rows.size()!=5) return;
    CHECK_EQ(rows[0].name,"CHN-UNICOM");
    CHECK_EQ(rows[0].status,2);
    CHECK_EQ(rows[0].plmn,"46001");
    CHECK_EQ(std::string(accessLabel(rows[0].act)),"LTE");
    CHECK_EQ(rows[1].plmn,"46001");
    CHECK_EQ(std::string(accessLabel(rows[1].act)),"GSM");
    CHECK_EQ(rows[2].status,3);
    CHECK_EQ(rows[4].status,3);
    CHECK_EQ(rows[4].act,"0");
}

TEST(scan_preserves_plmn_distinguishes_rat_and_merges_duplicates) {
    std::vector<Operator> rows;
    CHECK(parseScan(" +COPS: (1,\"\",\"\",00101,7), (0,\"Name, (A)\",,\"00101\",7),\n"
                    "+COPS: (3,,\"Brand\",\"001001\",3)\r\n+COPS: (1,,,\"001001\",3),"
                    "(2,,,\"00101\",7),(3,,,\"00101\",7),(0,\"Name\",,\"00101\"),"
                    "(1,\"Local\",,\"\",7),,(0-4),(0-2)",rows));
    CHECK_EQ(rows.size(),4u);
    if (rows.size()!=4) return;
    CHECK_EQ(rows[0].name,"Name, (A)");
    CHECK_EQ(rows[0].status,2);
    CHECK_EQ(rows[0].plmn,"00101");
    CHECK_EQ(rows[1].name,"Brand");
    CHECK_EQ(rows[1].status,3);
    CHECK_EQ(rows[1].plmn,"001001");
    CHECK_EQ(std::string(accessLabel(rows[1].act)),"EDGE");
    CHECK(rows[2].act.empty());
    CHECK(rows[3].plmn.empty() && rows[3].name=="Local");
    CHECK(parseScan("+COPS: ,,(0-4),(0,1,2)",rows) && rows.empty());
    CHECK(parseScan("+COPS: ",rows) && rows.empty());
}

TEST(scan_rejects_broken_tuples_instead_of_returning_partial_data) {
    std::vector<Operator> rows={{"Previous","22201","7",2}};
    const std::string first="+COPS: (1,\"One\",\"ON\",\"00001\",7)";
    const std::string tuple="(2,\"Name, (B)\",\"Two\",\"00002\",0)";
    for (size_t n=0;n<tuple.size();++n) CHECK(!parseScan(first+","+tuple.substr(0,n),rows));
    for (auto tail:{"RING"," +COPS: (1,,,\"12345\")","\r\nERROR",",,",",,(0-4)",",,(1-0),(0,2)",
                    ",,(0,1),(3)",",,(0,,1),(0-2)",",,(0-4),(0-2)1",",(4,,,\"12345\",0)",",(1,abc,,12345,0)",
                    ",(1,,,\"1234\",7)",",(1,,,\"1234567\",7)",",(1,,,\"12X45\",7)",",(1,,,\"12345\",)",
                    ",(1,,,\"12345\",00)",",(1,,,\"12345\",9)",",(1,\"line\nbreak\",,\"12345\",0)"})
        CHECK(!parseScan(first+tail,rows));
    CHECK(!parseScan(first+",(1,\""+std::string(65,'A')+"\",,\"12345\",0)",rows));
    CHECK(!parseScan(first+std::string(8192,' '),rows));
    CHECK(!parseScan("+COPS: ,",rows));
    CHECK(!parseScan("AT+COPS=?",rows));
    CHECK_EQ(rows.size(),1u);
    if (rows.size()==1) CHECK_EQ(rows[0].name,"Previous");
    auto many=first;
    for (int i=0;i<64;i++) many+=",(1,,,23"+std::to_string(i+100)+",0)";
    CHECK(!parseScan(many,rows));
}

TEST(read_operator_and_validate_manual_choices) {
    Operator op;
    int mode=-1;
    CHECK(parseOperator("+COPS: 1,2,\"00101\",7",mode,op));
    CHECK_EQ(mode,1);
    CHECK_EQ(op.plmn,"00101");
    CHECK_EQ(op.act,"7");
    CHECK(parseOperator("+COPS: 0,2,001001,3",mode,op));
    CHECK_EQ(op.plmn,"001001");
    CHECK_EQ(op.act,"3");
    CHECK(parseOperator("+COPS: 4,0,\"ABC, IT\",0",mode,op));
    CHECK_EQ(mode,4);
    CHECK_EQ(op.name,"ABC, IT");
    CHECK(op.plmn.empty());
    CHECK(parseOperator("+COPS: 0",mode,op));
    CHECK_EQ(mode,0);
    CHECK(op.plmn.empty() && op.act.empty() && op.name.empty());
    CHECK(parseOperator("+COPS: 0,2",mode,op));
    CHECK(parseOperator("+COPS: 2",mode,op));
    for (auto bad:{"1,2,\"12345\"", "+COPS: 5","+COPS: 1,3","+COPS: 1,2,\"1234\"",
                   "+COPS: 1,2,\"12345\",7\n+COPS: 0", "+COPS: 1,2,\"1234\",0,2", "+COPS: 0,0,x"})
        CHECK(!parseOperator(bad,mode,op));
    CHECK_EQ(mode,2);
    CHECK(validSelection("",""));
    CHECK(!validSelection("","7"));
    for (auto plmn:{"12345","000001"}) {
        for (auto act:{"","0","3","7"}) CHECK(validSelection(plmn,act));
        for (auto act:{"2","70","7\r","7;AT"," 7"}) CHECK(!validSelection(plmn,act));
    }
    for (auto bad:{"1234","1234567","1234#","12345\n","1,abc","123;AT"}) CHECK(!validSelection(bad,""));
}

TEST(catalog_is_read_only_and_extended_commands_require_confirmation) {
    std::set<std::string> seen;
    for (auto cmd:commands) {
        CHECK(seen.insert(cmd).second);
        CHECK(validAt(cmd) && readOnlyAt(cmd));
    }
    CHECK_EQ(seen.size(),30u);
    for (auto line:{"AT+CLAC","AT+CNMP=?","AT+CGPADDR=1","AT+CGCONTRDP=1","AT+CGDCONT=?",
                    "AT+CPBR=1,2","AT+CIREG?","AT*IMSRCFG=\"switch\"","AT+CICCID","AT&V","AT+CIMI"})
        CHECK(validAt(line) && readOnlyAt(line));
    for (auto line:{"AT+CPING=\"example.com\",1","AT+CDNSGIP=\"example.org\"","AT+CMICGAIN=3",
                    "AT+CNTP=\"pool.ntp.org\",0"})
        CHECK(validAt(line) && !readOnlyAt(line));
    std::string boundary="AT+CDNSGIP=\"";
    boundary+=std::string(159-boundary.size(),'a')+"\"";
    CHECK_EQ(boundary.size(),160u);
    CHECK(validAt(boundary));
    boundary.insert(boundary.begin()+16,'b');
    CHECK(!validAt(boundary));
}

TEST(no_transport_desync_pin_dialing_or_multiple_commands) {
    for (auto line:{"","AT+","ATR","AT &V","AT+CSQ\rATD123","AT+CSQ;ATD123","AT+CSQ?ATD123",
                    "at+CFUN=0","AT+cfun=0","ATZ","AT&F","AT+CRESET","AT+CPOF","AT+CMUX=0",
                    "AT+CMGS=6","AT+CMGD=1,4","AT+CMGF=1","AT+CMGRD=7","AT+CUSD=1","ATA",
                    "ATH","ATD112;","AT+CLCC=0","AT+CNMP=13","AT+COPS=?","AT+COPS=0","AT+CNMI=0",
                    "AT+CPIN=1234","AT+CPIN2=\"1234\"","AT+CSIM=4,\"1234\"","AT+CPBW=1",
                    "AT+CLCK=\"SC\",0,\"1234\"","AT+CPWD=?","AT+CGAUTH?","AT+CFUN=1,1","AT+CFGRI=0",
                    "AT+CSCLK=1","AT+IPR=115200","AT+CGDATA=\"PPP\"","AT+CGACT=0,1",
                    "AT+CGDCONT=1,\"IP\",\"foo\"","AT+CGATT=0","AT+LFOTA=0,10","AT+CIPSEND=1,10",
                    "AT+FSDEL=\"x\"","AT+HTTPDATA=20","AT+CPING=","AT+CPING=\"x","AT+CPING=1,",
                    "AT+CSQ\t","AT+CLCC \n","AT+_TEST","AT+CPING=\"x;ATD112\"","AT+TEST=\x1a"})
        CHECK(!validAt(line) && !readOnlyAt(line));
    CHECK(!validAt(std::string("AT+CSQ")+char(0)+"AT+CFUN=0"));
}

int main() { return jacce_test::runAll(); }
