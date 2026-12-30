#pragma once
#include "BasebandUsb.h"
#include "LocalFota.h"

namespace jacce::modem::maintenance {
using package::View;
struct Identity {
    bool verified = false;
    std::string rev;
};

enum class Query { Probe, Quiet, Model, Revision, Short, Calls };

// Only fixed local commands. Never echo the modem transcript to the PC.
template<class Device>
bool query(Device& d, Query q, Identity& id) {
    constexpr View at[] = {"AT\r", "ATE0\r", "AT+CGMM\r", "AT+SIMCOMATI\r", "AT+CGMR\r", "AT+CLCC\r"};
    View cmd = at[unsigned(q)];
    if (!d.write(reinterpret_cast<const uint8_t*>(cmd.data()), cmd.size())) return false;
    uint32_t started = d.now();
    char buf[192];
    size_t len = 0;
    bool model = false;
    fota::detail::Build build;
    std::string rev;
    while (uint32_t(d.now()-started) < (q == Query::Probe ? 600u : 3000u)) {
        int c = d.read();
        if (c < 0) { d.pause(5); continue; }
        if (c != '\r' && c != '\n') {
            if (len == sizeof(buf) || (c < 32 && c != 9) || c > 126) return false;
            buf[len++] = char(c);
            continue;
        }
        View v = fota::detail::trim(View(buf,len));
        len = 0;
        if (v.empty() || v == cmd.substr(0,cmd.size()-1)) continue;
        if (v == "OK") {
            if (q == Query::Model) return model;
            if (q == Query::Revision || q == Query::Short) {
                if (rev.empty()) return false;
                View resolved;
                if (q == Query::Revision && model) {
                    fota::detail::Link<Device> link(d);
                    resolved = link.resolve(rev,build);
                }
                package::Revision revision{};
                id.verified = revision.parse(resolved);
                id.rev = id.verified ? std::string(resolved) : rev;
            }
            return true;
        }
        if (v == "ERROR" || v.substr(0,10) == "+CME ERROR" || v.substr(0,10) == "+CMS ERROR" ||
            v == "RING" || v.substr(0,7) == "+CRING:" || v.substr(0,6) == "+CLCC:" ||
            v.substr(0,5) == "+CMT:" || v.substr(0,5) == "+CBM:" || v.substr(0,5) == "+CDS:" ||
            (q != Query::Probe && fota::detail::boot(v))) return false;
        if (v.substr(0,6) == "Model:" || v.substr(0,6) == "+CGMM:" ||
            (q == Query::Model && v[0] != '+')) {
            if (v.substr(0,6) == "Model:" || v.substr(0,6) == "+CGMM:") v.remove_prefix(6);
            if (model || fota::detail::field(v) != "A7682E") return false;
            model = true;
        }
        if (q != Query::Revision && q != Query::Short) continue;
        if (q == Query::Revision && fota::detail::Build::record(v)) {
            if (!build.add(v)) return false;
            continue;
        }
        if (v.substr(0,9) == "Revision:") v.remove_prefix(9);
        else if (q == Query::Short && v.substr(0,6) == "+CGMR:") v.remove_prefix(6);
        else if (q != Query::Short || v[0] != 'A') continue;
        v = fota::detail::field(v);
        if (!rev.empty() || v.empty() || v.size()>95 || v.front()!='A' ||
            v.find("A7682")==v.npos || v.find_first_not_of(
            "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789_.-")!=v.npos) return false;
        rev.assign(v.data(),v.size());
    }
    return false;
}

template<class Device>
bool identify(Device& d, Identity& id) {
    id = {};
    if (!query(d, Query::Model, id)) return false;
    if (!query(d, Query::Revision, id) && !query(d, Query::Short, id)) id.rev = "?";
    return d.ok();
}

// USB and SD share the same confirmation, revalidation and recovery path.
template<class Device>
const char* applyChecked(Device& d, const Identity& id, const package::Upload& upload, const package::Pages& data) {
    if (!id.verified || upload.source!=id.rev ||
        package::operation(id.rev,upload.target)!=upload.action) return "identity";
    if (upload.used != upload.size || !upload.complete(data,d.hash(data))) return "digest";
    d.reply("CONFIRM");
    if (!d.confirm(upload)) return "cancelled";
    if (!d.power()) return "power";
    Identity fresh;
    if (!d.clean() || !identify(d,fresh) || !fresh.verified || fresh.rev != id.rev ||
        !query(d, Query::Calls, fresh) || !fota::supports(d)) return "recheck";
    if (!upload.complete(data,d.hash(data))) return "digest";
    if (!d.power() || !d.ok() || !d.lock()) return "interlock";
    if (auto error = fota::transfer(d,data,upload.target.c_str())) return error;
    if (!d.unlock()) return "lock";
    d.reply("DONE " + upload.target);
    return nullptr;
}

template<class Device, class Source>
const char* stagedSession(Device& d, Source& source) {
    Identity id;
    if (!query(d, Query::Quiet, id) || !identify(d,id)) return "identity";
    if (!id.verified || !fota::supports(d)) return "unsupported";
    if (!d.power()) return "power";
    package::Upload upload;
    if (!source.prepare(id.rev,upload)) return "manifest";
    auto* data = d.allocate(upload.size);
    if (!data) return "memory";
    if (!source.read(*data)) return "storage";
    upload.used = upload.size;
    return applyChecked(d,id,upload,*data);
}

// Device supplies a reserved UART, a separate USB endpoint and private
// PSRAM pages reserved upfront. An error after lock() is
// terminal: caller must leave the rail and UART undisturbed.
template<class Device>
const char* session(Device& d) {
    Identity id;
    if (!query(d, Query::Quiet, id) || !identify(d,id)) return "identity";
    const bool lfota = fota::supports(d);
    const auto report = std::string("INFO A7682E ") + id.rev + (lfota ? " 1" : " 0");
    package::Line line;
    package::Upload upload;
    package::Pages* data = nullptr;
    bool informed = false;
    const auto start = d.now();
    uint32_t last = start;
    while (uint32_t(d.now()-last)<150000u && uint32_t(d.now()-start)<2700000u) {
        if (!d.ok()) return "link";
        const int c = d.hostRead();
        if (c < 0) { d.pause(2); continue; }
        View frame;
        int result = line.push(c,frame);
        if (result < 0) return "frame";
        if (!result || frame.empty()) continue;
        if (frame == "JACCE7 EXIT") return nullptr;
        if (frame == "JACCE7 INFO" && !data) {
            d.reply(report);
            informed = true;
            continue;
        }
        if (!informed || !lfota || !id.verified) return "unsupported";
        if (!data) {
            if (!upload.begin(frame,id.rev)) return "package";
            if (!d.power()) return "power";
            data = d.allocate(upload.size);
            if (!data) return "memory";
            d.reply("READY");
        } else if (frame == "JACCE7 APPLY") {
            return applyChecked(d,id,upload,*data);
        } else {
            if (!upload.append(frame,*data)) return "block";
            d.reply("ACK " + std::to_string(upload.used));
        }
        last = d.now();
    }
    return "timeout";
}
} // namespace jacce::modem::maintenance
