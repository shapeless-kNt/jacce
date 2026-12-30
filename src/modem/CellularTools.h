#pragma once

#include "SimServices.h"
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace jacce::modem::tools {

// 3GPP TS 27.007 and AT command manual V2.04 section 4.2.2.
// Keep leading zeroes, in particular on two-digit MNCs. COPS AcT and
// CNSMOD system mode have different numeric codes.
struct Operator {
    std::string name, plmn, act;
    int status=0; // 0 unknown, 1 available, 2 registered, 3 forbidden
};

inline const char* accessLabel(std::string_view act) {
    return act=="7" ? "LTE" : act=="3" ? "EDGE" : act=="0" ? "GSM" : "";
}

inline bool validSelection(std::string_view plmn,std::string_view act) {
    if (plmn.empty()) return act.empty(); // AT+COPS=0
    return simDigits(plmn,5,6) && (act.empty() || *accessLabel(act));
}

namespace detail {
// A response may be wrapped between fields, have multiple +COPS: lines,
// contain parentheses or commas inside quotes, and end with two capability
// lists. Parse the wire grammar directly without tokenizing a second copy.
struct Cursor {
    std::string_view s;
    void space() {
        while (!s.empty() && (s.front()==' ' || s.front()=='\t' ||
               s.front()=='\r' || s.front()=='\n')) s.remove_prefix(1);
    }
    bool take(char c) {
        space();
        if (s.empty() || s.front()!=c) return false;
        s.remove_prefix(1);
        return true;
    }
    bool prefix() {
        space();
        if (s.substr(0,6)!="+COPS:") return false;
        s.remove_prefix(6);
        space();
        return true;
    }
    bool number(int& out,int max) {
        space();
        if (s.empty() || s.front()<'0' || s.front()>'0'+max) return false;
        out=s.front()-'0';
        s.remove_prefix(1);
        return true;
    }
    bool field(std::string_view& out,bool numeric=false) {
        space();
        out={};
        if (s.empty()) return false;
        // The modem can omit a name altogether, leaving consecutive commas.
        if (s.front()==',' || s.front()==')') return true;
        if (take('"')) {
            const auto n=s.find('"');
            if (n==s.npos || n>64) return false;
            out=s.substr(0,n);
            s.remove_prefix(n+1);
            for (unsigned char c:out) if (c<32 || c==127) return false;
        } else {
            if (!numeric) return false;
            const auto n=s.find_first_not_of("0123456789");
            out=s.substr(0,n);
            s.remove_prefix(out.size());
            if (out.empty()) return false;
        }
        return !numeric || out.empty() || simDigits(out,5,6);
    }
    bool access(Operator& op) {
        if (!take(',')) return true;
        int value;
        if (!number(value,8)) return false;
        op.act=char('0'+value);
        return true;
    }
    bool capabilities(int max) {
        if (!take('(')) return false;
        do {
            int lo,hi;
            if (!number(lo,max)) return false;
            if (take('-') && (!number(hi,max) || hi<lo)) return false;
        } while (take(','));
        return take(')');
    }
    bool tuple(Operator& op) {
        std::string_view full,shortName,code;
        if (!take('(') || !number(op.status,3) || !take(',') || !field(full) ||
            !take(',') || !field(shortName) || !take(',') || !field(code,true) ||
            !access(op) || !take(')')) return false;
        op.name=full.empty() ? shortName : full;
        op.plmn=code;
        return true;
    }
};

inline bool append(std::vector<Operator>& rows,Operator& op) {
    // Keep distinct access technologies on the same operator selectable.
    // A name alone is not a network identity. Never synthesize a PLMN.
    if (!op.act.empty() && !*accessLabel(op.act)) return true;
    if (op.plmn.empty() && op.name.empty()) return true;
    if (!op.plmn.empty()) for (auto& old:rows) {
        if (old.plmn!=op.plmn || old.act!=op.act) continue;
        // Preserve the registered entry. In a contradictory scan, prefer
        // an explicit prohibition over a stale "available" observation.
        constexpr unsigned rank[]={0,1,3,2};
        if (rank[op.status]>rank[old.status]) old.status=op.status;
        if (old.name.empty() && !op.name.empty()) old.name=std::move(op.name);
        return true;
    }
    if (rows.size()>=64) return false;
    rows.push_back(std::move(op));
    return true;
}
} // namespace detail

inline bool parseOperator(std::string_view raw,int& mode,Operator& out) {
    detail::Cursor c{raw};
    int selected,format;
    Operator op;
    if (raw.size()>256 || !c.prefix() || !c.number(selected,4)) return false;
    if (c.take(',')) {
        if (!c.number(format,2)) return false;
        if (c.take(',')) {
            std::string_view value;
            if (!c.field(value,format==2) || !c.access(op)) return false;
            if (format==2) op.plmn=value;
            else op.name=value;
            if (!value.empty()) op.status=2;
        }
    }
    c.space();
    if (!c.s.empty()) return false;
    mode=selected;
    out=std::move(op);
    return true;
}

inline bool parseScan(std::string_view raw,std::vector<Operator>& out) {
    detail::Cursor c{raw};
    if (raw.size()>8192 || !c.prefix()) return false;
    std::vector<Operator> rows;
    if (!c.s.empty() && c.s.front()!=',') {
        for (;;) {
            Operator op;
            if (!c.tuple(op) || !detail::append(rows,op)) return false;
            const auto before=c.s;
            c.space();
            if (c.s.empty()) break;
            if (before.substr(0,before.size()-c.s.size()).find_first_of("\r\n")!=before.npos && c.prefix()) continue;
            if (!c.take(',')) return false;
            c.space();
            if (!c.s.empty() && c.s.front()==',') break;
            c.prefix();
        }
    } else if (!c.s.empty()) {
        c.s.remove_prefix(1);
        if (c.s.empty()) return false;
    }
    if (!c.s.empty()) {
        if (!c.take(',') || !c.capabilities(4) || !c.take(',') || !c.capabilities(2)) return false;
        c.space();
        if (!c.s.empty()) return false;
    }
    // Publish only a fully parsed response. A malformed tail must not
    // produce a partially selectable network list.
    out.swap(rows);
    return true;
}

// Six diagnostics per UI category, in order: modem, radio, SIM and
// registration, packet data and SMS, calls and audio. No state changes.
inline constexpr const char* commands[]={
    "AT","ATI","AT+CGMI","AT+CGMM","AT+CGMR","AT+GCAP",
    "AT+CSQ","AT+CPSI?","AT+CNSMOD?","AT+CNMP?","AT+COPS?","AT+CFUN?",
    "AT+CPIN?","AT+SPIC","AT+CSPN?","AT+CREG?","AT+CGREG?","AT+CEREG?",
    "AT+CGATT?","AT+CGACT?","AT+CGDCONT?","AT+CGPADDR","AT+CSCA?","AT+CPMS?",
    "AT+CLCC","AT+CEER","AT+CLIP?","AT+CMUT?","AT+CMICGAIN?","AT+COUTGAIN?"
};

namespace detail {
enum class Kind { Reject, Read, Confirm };
inline bool listed(std::string_view list,std::string_view name) {
    while (!list.empty()) {
        const auto n=list.find(' ');
        if (list.substr(0,n)==name) return true;
        if (n==list.npos) break;
        list.remove_prefix(n+1);
    }
    return false;
}
inline Kind classify(std::string_view line) {
    if (line.empty() || line.size()>160) return Kind::Reject;
    for (unsigned char c:line) if (c<32 || c>126 || c==';' || c=='\\') return Kind::Reject;
    for (auto command:commands) if (line==command) return Kind::Read;
    if (line=="AT&V" || line=="AT*IMSREAD" || line=="AT*IMSRCFG=\"switch\"") return Kind::Read;
    if (line.substr(0,3)!="AT+") return Kind::Reject;
    line.remove_prefix(3);
    auto name=line.substr(0,line.find_first_of("=?"));
    if (name.empty() || name.size()>32 || name.front()<'A' || name.front()>'Z') return Kind::Reject;
    for (char c:name) if ((c<'A'||c>'Z') && (c<'0'||c>'9') && c!='_') return Kind::Reject;
    const auto args=line.substr(name.size());
    // Network scans own the longer registration timeout. Password-bearing
    // reads and prompts belong to the modem's dedicated service flows.
    if (line=="COPS=?" || listed("CGAUTH CWAUTH CPWD CSMTPSAUTH",name)) return Kind::Reject;
    if (args=="?" || args=="=?") return Kind::Read;
    if (args.empty())
        return listed("CGSN CNUM CEID CIMI CICCID CPAS CBC HWVER SIMCOMATI CLAC CGCONTRDP IPADDR "
                      "CGPSINFO CGNSSINFO CEDRXRDP CCERTLIST FSMEM",name) ? Kind::Read : Kind::Reject;
    if (args.size()<2 || args.front()!='=') return Kind::Reject;
    bool quoted=false;
    for (char c:args.substr(1)) {
        if (c=='"') quoted=!quoted;
        else if (!quoted && (c=='?' || c=='=' || c=='&')) return Kind::Reject;
    }
    if (quoted || args.back()==' ' || args.back()==',') return Kind::Reject;
    if (listed("CGPADDR CGCONTRDP CPBR CPBF",name)) return Kind::Read;
    // Admit non-interactive extended commands with arguments only after
    // confirmation. Preserve the active UART, CMUX, PPP, SMS, SIM, RF and
    // call state machines. Reject bulk data prompts and firmware changes.
    if (listed("IPR IPREX ICF IFC CMUX CATR CSCLK CFUN CPOF CRESET CMEE CSCS CURCD CFGRI "
               "CPIN CPIN2 CLCK CSIM CRSM CGLA CCHO CCHC CPBW CPOL SWITCHSIM DUALSIM BINDSIM "
               "COPS CNMP CNBP CREG CEREG CGREG CNSMOD CIREG CIREP CEMODE CAVIMS "
               "CGACT CGATT CGDCONT CGDSCONT CGDATA CGEREP CGSMS CGCLASS CGTFT CSOCKSETPN "
               "CUSD CLIP CLIR CHUP CHLD CCWA CCFC CRC CLDTMF VTS CMUT VMUTE COUTGAIN CLVL "
               "CREC CSDVC CSCA CPMS CNMI CSMS CSCB CNMA CSDH CSMP SIMEI DIALMODE "
               "CLCC CVHU CTZU CTZR CRTSWITCH CVALARM CPSMS CEDRXS CCLK CCODECSWITCH "
               "HTTPDATA CCERTDOWN CCERTDELE CCERTMOVE CCHSEND WSSEND COAPSEND COAPSENDTX LWSEND BTSPPSEND "
               "CGSETV CWIIC CWIICNAU8X STKENVS STKMENU CACM CAMM CPUC MEDCR",name)) return Kind::Reject;
    for (auto prefix:{"CMG","CMSS","FS","LFOTA","CFOTA","CFTR","CFTP","CSMTP","CMQTT","CIP","USB","UIM",
                      "FACTORY","RESET","FOTA","ERASE","FORMAT","CGNSS","CVAUX","CCERTDEL","SIMLOCK"})
        if (name.substr(0,std::char_traits<char>::length(prefix))==prefix) return Kind::Reject;
    return Kind::Confirm;
}
} // namespace detail
inline bool validAt(std::string_view line) { return detail::classify(line)!=detail::Kind::Reject; }
inline bool readOnlyAt(std::string_view line) { return detail::classify(line)==detail::Kind::Read; }

} // namespace jacce::modem::tools
