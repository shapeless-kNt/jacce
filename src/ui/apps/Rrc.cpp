#include "../I18n.h"
#include "../RrcSplit.h"

#include <algorithm>
#include <cstdio>
#include <cctype>
#include <cstring>
#include <map>
#include <memory>

#include "../../core/protocol/RrcSlash.h"
#include "../Shell.h"
#include "../Text.h"
#include "../Theme.h"
#include "../Widgets.h"
#include "Apps.h"
#include "RadioArt.h"
#include "TerminalInput.h"

namespace jacce::ui::apps {

namespace {

using namespace jacce::model;
using handheld::rrc::SlashKind;

enum PageKind { kHome, kRoom, kDirectory, kJoin, kHub, kAddress, kHubs, kCommands, kReplies };

constexpr lv_coord_t kBubbleTextW = 172;

const char* phaseText(RrcPhase p) {
    switch (p) {
        case RrcPhase::Off: return TR("not connected");
        case RrcPhase::Finding: return TR("finding hub");
        case RrcPhase::Connecting: return TR("connecting");
        case RrcPhase::Identifying: return TR("identifying");
        case RrcPhase::Greeting: return TR("waiting for hub");
        case RrcPhase::Online: return TR("connected");
        case RrcPhase::Recovering: return TR("reconnecting");
    }
    return "";
}

const char* roomStateText(RrcRoomState s) {
    switch (s) {
        case RrcRoomState::Saved: return TR("not joined");
        case RrcRoomState::Joining: return TR("joining");
        case RrcRoomState::Joined: return "";
        case RrcRoomState::Leaving: return TR("leaving");
        case RrcRoomState::Recovering: return TR("rejoining");
        case RrcRoomState::NeedsKey: return TR("needs a key");
        case RrcRoomState::Error: return TR("join failed");
        case RrcRoomState::Available: return TR("not joined");
    }
    return "";
}

const char* lineStateText(Delivery d) {
    switch (d) {
        case Delivery::Sending: return TR("sending");
        case Delivery::Sent: return LV_SYMBOL_OK;
        case Delivery::Delivered: return LV_SYMBOL_OK LV_SYMBOL_OK;
        case Delivery::Failed: return TR(LV_SYMBOL_WARNING " not sent");
        default: return "";
    }
}

std::string shortNick(const std::string& nick) {
    const size_t cut = nick.find(" / ");
    return cut == std::string::npos ? nick : nick.substr(0, cut);
}

std::string hubTitle(const Rrc& r) {
    if (!r.hub_name.empty()) return r.hub_name;
    return r.hub.empty() ? std::string(TR("No hub")) : "Hub " + text::shortHash(r.hub);
}

class Rooms final : public PagedApp {
    int renderedDay_ = -1;
    int64_t checkedMinute_ = -1;
    bool terminal_;
    std::string query_, windowOwner_;
    bool awaitFirstRoom_=false;
    void hubSubmit() {
        if(!compose_ || top().kind!=kHome) return;
        std::string line=lv_textarea_get_text(compose_);
        auto end=line.find_last_not_of(" \r\n\t");
        if(end==line.npos) return;
        line.resize(end+1);
        line.erase(0,line.find_first_not_of(" \t\r\n"));
        if(line[0]!='/' && line.find_first_not_of("0123456789")==line.npos)
            line="/window "+line;
        if(line[0]!='/' || line=="/part" || line=="/me") {
            shell::toast("BitchR","/join #room"); return;
        }
        if(line=="/hubs") {clearEditor();push(kHubs);return;}
        if(line=="/replies") {clearEditor();openReplies();return;}
        if(line=="/rooms") {clearEditor();push(kDirectory);return;}
        if(line.compare(0,8,"/server ")==0) line="/connect "+line.substr(8);
        submitCommand(line);
    }
    std::vector<std::string> queries_;
    struct Lookup {
        std::string nick,hub,peer,message,editor;
        uint32_t started;
        bool ready=false;
    };
    std::shared_ptr<Lookup> lookup_;
    void openQuery(std::string name,std::string peer) {
        if(!isAddress(peer)) {
            w::notice(TR("Not sent"),TR("Unknown or ambiguous nickname. Use the full 32-digit identity."));
            return;
        }
        // A nickname can be reused. Keep a draft bound to its original peer.
        for(auto& q:queries_) {
            if(view_["@"+q].peer==peer) {name=q;break;}
            if(canonical(q)==canonical(name)) name=peer;
        }
        if(std::find(queries_.begin(),queries_.end(),name)==queries_.end()) {
            if(queries_.size()>=16) {shell::toast("BitchR","/close");return;}
            queries_.push_back(name);
        }
        view_["@"+name].peer=peer;
        if(top().kind==kHome) push(kRoom); else replace(kRoom);
        privateClear_=0;query_=name;completion_={};
    }
    void startQuery(const std::string& name,const std::string& message={}) {
        if(message.empty()) clearEditor();
        lookup_.reset();
        auto id=canonical(name);
        if(isAddress(id)) {openQuery(name,id);return;}
        lookup_=std::make_shared<Lookup>();
        auto& pending=*lookup_;
        pending.message=message;
        pending.editor=compose_?lv_textarea_get_text(compose_):"";
        pending.hub=shell::model().rrc.hub;pending.nick=name;pending.started=lv_tick_get();
        std::weak_ptr<Lookup> weak=lookup_;
        if(!shell::backend().rrcResolve(pending.hub,name,[weak](std::string value){
            if(auto p=weak.lock()) {p->peer=std::move(value);p->ready=true;}
        })) {lookup_.reset();shell::toast("BitchR",TR("Busy; try again"));}
        else finishQuery();
    }
    void finishQuery() {
        if(!lookup_) return;
        if(!compose_ || lookup_->editor!=lv_textarea_get_text(compose_) || lookup_->hub!=shell::model().rrc.hub || !shell::canReadMessages() ||
            (top().kind!=kHome && top().kind!=kRoom)) {lookup_.reset();return;}
        if(!lookup_->ready && lv_tick_get()-lookup_->started<5000) return;
        auto pending=std::move(lookup_);
        if(pending->message.empty() || !isAddress(pending->peer)) {
            openQuery(pending->nick,pending->peer);
            return;
        }
        if(!queueText(pending->message,shell::model().rrc,"/msg "+pending->peer+" ")) {
            shell::toast(TR("Not sent"),TR("Too long"));return;
        }
        clearEditor();updateRoomStatus();
    }
    struct WindowState {
        uint32_t clear=0,read=0,newest=0;
        std::string peer;
    };
    std::map<std::string,WindowState> view_;
    uint32_t checkedReply_=0;
    static std::string canonical(std::string name) {
        handheld::rrc::slash::lower(name);
        return name;
    }
    static bool isAddress(const std::string& n) {
        return n.size()==32 && n.find_first_not_of("0123456789abcdef")==n.npos;
    }
    static std::string replyName(const RrcLine& line) {
        return line.nick.substr(0,line.nick.find(" · "));
    }
    bool belongs(const RrcLine& l,const std::string& name,WindowState& state) {
        if(l.system) return false;
        auto id=canonical(l.peer);
        auto key=canonical(name);
        if(isAddress(key)) return (id.empty()?canonical(l.nick):id)==key;
        if(!state.peer.empty()) return state.peer==id;
        if(replyName(l)!=name) return false;
        if(isAddress(id)) state.peer=id;
        return true;
    }
    void privateActivity(const Rrc& r) {
        for(const auto& l:r.replies) {
            if(l.id<=checkedReply_) continue;
            checkedReply_=l.id;
            if(l.system) continue;
            bool matched=false;
            for(auto& name:queries_) {
                auto& state=view_["@"+name];
                if(!belongs(l,name,state)) continue;
                matched=true;
                // An outgoing reply often carries a raw address. It must not
                // rename an existing query or mark our own message unread.
                if(l.outgoing) break;
                state.newest=l.id;
                auto next=replyName(l);
                const auto id=canonical(l.peer);
                if(!isAddress(id) || state.peer!=id || next==name || next.empty() || next.size()>32 ||
                   next.find_first_of(" #/\t\r\n")!=next.npos || isAddress(canonical(next))) break;
                // Keep drafts and read markers bound to the peer even if another user reuses a nick.
                if(std::any_of(queries_.begin(),queries_.end(),[&](const auto& other) {
                    return other!=name && canonical(other)==canonical(next);
                })) next=id;
                if(next==name) break;
                auto from="@"+name,to="@"+next;
                if(query_==name) {query_=next;invalidate();}
                view_[to]=std::move(state);view_.erase(from);
                name=next;completion_={};
                break;
            }
            if(matched || queries_.size()>=16) continue;
            auto id=canonical(l.peer);
            if(!isAddress(id)) continue;
            auto name=replyName(l);
            if(name.empty() || name.size()>32 || name.find_first_of(" #/\t\r\n")!=name.npos ||
               isAddress(canonical(name)) || std::any_of(queries_.begin(),queries_.end(),[&](const auto& other){
                   return canonical(other)==canonical(name);
               })) name=id;
            queries_.push_back(name);
            auto& state=view_["@"+name];
            state.peer=id;
            if(!l.outgoing) state.newest=l.id;
        }
    }
    bool activeQuery(const std::string& name) const {
        auto i=view_.find("@"+name);
        return i!=view_.end() && i->second.newest>i->second.read;
    }
    std::string activity(const Rrc& r) const {
        std::string act;
        unsigned active=windowNumber();
        auto add=[&](unsigned index,bool direct) {
            if(index==active) return;
            if(!act.empty()) act+=",";
            if(direct) act+="!";
            act+=std::to_string(index);
        };
        for(unsigned i=0;i<r.rooms.size();++i)
            if(r.rooms[i].unread && !r.rooms[i].muted) add(i+2,false);
        for(unsigned i=0;i<queries_.size();++i)
            if(activeQuery(queries_[i])) add(2+r.rooms.size()+i,true);
        return act.empty()?"":"[Act: "+act+"] ";
    }
    NickCompletion completion_;
    const radioart::Art *logo_=nullptr, *hubLogo_=nullptr;
    bool picked_=false;
    void logoCommand(std::string arg) {
        handheld::rrc::slash::lower(arg);
        bool save=arg=="save" || arg.compare(0,5,"save ")==0;
        if(save) arg.erase(0,std::min<size_t>(5,arg.size()));
        if(arg=="list") {
            std::string names;
            for(const auto& art:radioart::gallery) names+=std::string(art.name)+"\n";
            w::notice("BitchR",names);
            return;
        }
        auto* next=save && arg.empty()?logo_:radioart::find(arg,logo_);
        if(!next && arg!="none" && !arg.empty()) { shell::toast("BitchR","/logo list"); return; }
        if(save) {
            if(!next && arg.empty()) { shell::toast("BitchR","/logo save <name>"); return; }
            if(arg!="random" && arg!="auto") arg=next?next->name:"none";
            if(!shell::backend().saveRadioLogo(arg)) { shell::toast("BitchR",TR("Try again")); return; }
            shell::toast("BitchR","/logo save "+arg);
            return;
        }
        logo_=next;
        if(top().kind==kHome) { hubLogo_=logo_;invalidate(); return; }
        fillLines();
        if(logo_) radioart::show(lines_,*logo_);
        position_=nullptr;
        w::scrollEnd(lines_);
    }
    std::string draftKey() const { return query_.empty()?room_:"@"+query_; }
    // A nickname, UI window index or room name alone can be reused by an
    // unrelated recipient. Scope every restored draft to its original peer.
    std::string draftOwner() const {
        const auto& m = shell::model();
        return m.mesh.identity_hash + '/' + m.rrc.hub + '/' + (terminal_ ? 'T' : 'R') + '/';
    }
    std::string draftAddress() const {
        if (query_.empty()) return draftOwner() + "#" + room_;
        auto it = view_.find(draftKey());
        if (it == view_.end() || it->second.peer.empty()) return {};
        return draftOwner() + "@" + it->second.peer;
    }
    void rememberDraft() {
        if (!compose_ || draftAddress_.empty()) return;
        auto& drafts = shell::model().rrc.drafts;
        auto* text = lv_textarea_get_text(compose_);
        if (*text) drafts[draftAddress_] = text;
        else drafts.erase(draftAddress_);
    }
    void restoreDraft(std::string address) {
        draftAddress_=std::move(address);
        recoveryKey_ = "!" + draftAddress_;
        const auto& drafts=shell::model().rrc.drafts;
        const auto draft=drafts.find(draftAddress_);
        lv_textarea_set_text(compose_,draft==drafts.end()?"":draft->second.c_str());
    }
    // Keep an unsaved post separate from the next edit, which can be a
    // private command. Only its original room may consume it, once.
    void recoverPost() {
        auto& drafts = shell::model().rrc.drafts;
        if (drafts.empty() || !compose_ || top().kind != kRoom || !query_.empty() || draftAddress_.empty()) return;
        const auto pending = drafts.find(recoveryKey_);
        if (pending == drafts.end()) return;
        const char* typed = lv_textarea_get_text(compose_);
        if (*typed && pending->second != typed) return;
        if (!*typed) lv_textarea_set_text(compose_, pending->second.c_str());
        drafts[draftAddress_] = std::move(pending->second);
        drafts.erase(pending);
    }
    unsigned windowNumber() const {
        const auto& rooms=shell::model().rrc.rooms;
        if(top().kind==kHome) return 1;
        if(query_.empty()) {
            for(unsigned i=0;i<rooms.size();++i) if(rooms[i].name==room_) return i+2;
        } else {
            for(unsigned i=0;i<queries_.size();++i) if(queries_[i]==query_) return 2+rooms.size()+i;
        }
        return 1;
    }
    void switchWindow(unsigned n) {
        const auto& rooms=shell::model().rrc.rooms;
        if(!n || n>1+rooms.size()+queries_.size()) { shell::toast("BitchR","/window N"); return; }
        if(n==1) { if(top().kind!=kHome) reset(kHome); return; }
        if(top().kind==kHome) push(kRoom); else replace(kRoom);
        query_.clear(); cleared_=privateClear_=0; jumping_=false;
        if(n<=rooms.size()+1) room_=rooms[n-2].name;
        else {
            if(!shell::model().rrc.room(room_)) room_=rooms.empty()?"":rooms.front().name;
            query_=queries_[n-rooms.size()-2];
        }
    }
    void cycleWindow(bool forward) {
        unsigned count=1+shell::model().rrc.rooms.size()+queries_.size();
        switchWindow(1+(windowNumber()-1+(forward?1:count-1))%count);
    }
    uint32_t cleared_ = 0, privateClear_ = 0, nextSend_ = 0;
    struct Pending {std::string room,prefix,body;bool forced=false,held=false;};
    std::vector<Pending> queue_;
    std::string queuedHub_,draftAddress_,recoveryKey_;
    void clearQueue() {
        queue_.clear();
        shell::model().rrc.queued=false;
    }
    const RrcHub* radioHub(const Rrc& r) const {
        for(const auto& hub:r.hubs)
            if(hub.address==r.hub && hub.route=="LoRa") return &hub;
        return nullptr;
    }
    size_t overhead(const Rrc& r,bool direct) const {
        const auto field=[](size_t n){ return n ? n+2+(n>=24) : 0; };
        return 43+(direct?19:field(room_.size()))+field(r.nickname.size())+3;
    }
    size_t partLimit(const Rrc& r,bool direct=false) const {
        if (!rrcsplit::active(r.split,radioHub(r))) return r.body_limit;
        // Room MSG, CBOR integer keys, timestamp, 8-byte ID and 16-byte source.
        // Leave room for the text length headers in a 175-byte link envelope.
        auto bytes=overhead(r,direct);
        return bytes<175 ? std::min<size_t>(r.body_limit,175-bytes) : 0;
    }
    bool throttled_=false;
    bool held(const Rrc& r) {
        throttled_=rrcsplit::blocking(radioHub(r),r.air_ms,throttled_);
        return throttled_;
    }
    void flushQueue(uint32_t now) {
        if (queue_.empty()) return;
        const auto& r = shell::model().rrc;
        if (!r.online() || r.hub!=queuedHub_ || r.sending || r.command_pending || int32_t(now-nextSend_)<0) return;
        auto it=std::find_if(queue_.begin(),queue_.end(),[&](const Pending& p){
            if(p.room.empty()) return true;
            auto* room=r.room(p.room);
            return room && room->state==RrcRoomState::Joined;
        });
        if(it==queue_.end() || (!it->forced && held(r)) || it->body.size()>r.body_limit) return;
        if (!shell::backend().rrcQueuedText(queuedHub_,it->room,it->prefix+it->body)) {
            nextSend_ = now + 2500;
            return;
        }
        auto gap=rrcsplit::pace(r.link_rtt_ms/1000.0);
        if(it->held && !it->forced) gap=std::max(2000u,gap);
        queue_.erase(it);
        shell::model().rrc.queued=!queue_.empty();
        nextSend_ = now + gap;
        if(isOpen())updateRoomStatus();
    }

    bool queueText(std::string text, const Rrc& r,const std::string& prefix={}) {
        const size_t limit=partLimit(r,prefix.compare(0,5,"/msg ")==0);
        if (limit < 8 || rrcsplit::tooLong(text.size(),r.body_limit,rrcsplit::active(r.split,radioHub(r))) ||
            (!queue_.empty() && queuedHub_ != r.hub)) return false;
        auto parts=rrcsplit::pieces(text,limit,8-queue_.size());
        for(const auto& part:parts) {
            const auto expected=prefix.empty()?SlashKind::Text:
                prefix=="/me "?SlashKind::Emote:SlashKind::Private;
            if(part.find_first_not_of(" \t\r\n")==part.npos ||
               handheld::rrc::parseSlash(prefix+part,room_).kind!=expected) return false;
        }
        if(parts.empty() || r.hub.empty()) return false;
        bool direct=prefix.compare(0,5,"/msg ")==0;
        if(!direct && room_.empty()) return false;
        queuedHub_=r.hub;
        if (queue_.empty()) nextSend_ = lv_tick_get();
        const bool wait=held(r);
        for (auto& part : parts) queue_.push_back({direct?"":room_,prefix,std::move(part),false,wait});
        shell::model().rrc.queued=true;
        return true;
    }
public:
    explicit Rooms(bool terminal) : terminal_(terminal) {}
    const char* id() const override { return terminal_ ? "bitchr" : "rrc"; }
    const char* name() const override { return terminal_ ? "BitchR" : TR("RRC Chat"); }
    const char* icon() const override { return LV_SYMBOL_COPY; }
    char shortcut() const override { return terminal_ ? 'r' : 'o'; }
    uint32_t badge() const override { return terminal_ ? 0 : shell::model().rrc.unreadTotal(); }
    void openItem(uint32_t index) override {
        const auto& rooms = shell::model().rrc.rooms;
        reset(kHome);
        if (index < rooms.size()) openRoom(rooms[index].name);
    }

    void onStop() override {
        author_.reset();
        lookup_.reset();completion_={};picked_=false;logo_=nullptr;
        // Keep drafts across app switches.
        shell::backend().rrcOpenRoom("");
        PagedApp::onStop();
    }

    void onChange(const Change& c) override {
        if (!isOpen()) return;
        if((c.what==Change::Rrc || c.what==Change::Mesh) && windowOwner_!=draftOwner()) {
            rememberDraft();
            draftAddress_.clear();
            windowOwner_=draftOwner();
            throttled_=false;
            queries_.clear(); view_.clear(); checkedReply_=0; query_.clear();
            if(terminal_) clearQueue();
            if(terminal_ && top().kind==kHome && compose_) restoreDraft(windowOwner_+"!");
            if(top().kind==kRoom) { reset(kHome); return; }
        }
        if(terminal_ && c.what==Change::Rrc) {
            held(shell::model().rrc);
            privateActivity(shell::model().rrc);
        }
        const int page = top().kind;
        if (page == kRoom) {
            if (c.what == Change::RrcLines) fillLines();
            if (c.what == Change::Rrc) {
                if (!query_.empty() && (lastReply(shell::model().rrc) != last_reply_ ||
                    error_ != shell::model().rrc.command_error)) fillLines();
                else updateRoomStatus();
            }
            return;
        }
        if (c.what != Change::Rrc || page == kAddress || page == kCommands) return;
        const auto& r = shell::model().rrc;
        if(terminal_ && page==kHome && lookup_) return;
        if(terminal_ && page==kHome && awaitFirstRoom_ && r.online() &&
           (!compose_ || !*lv_textarea_get_text(compose_))) {
            for(const auto& item:r.rooms) if(item.state==RrcRoomState::Joined) {
                awaitFirstRoom_=false;
                openRoom(item.name); return;
            }
        }
        if (page == kReplies && last_reply_ == lastReply(r) && pending_ == r.command_pending &&
            error_ == r.command_error) return;
        invalidate();
    }

    void background(uint32_t,bool visible)override{if(terminal_&&!visible)flushQueue(lv_tick_get());}
    void tick(uint32_t now) override {
        PagedApp::tick(now);
        recoverPost();
        if (author_) pollAuthor();
        if (!terminal_ && lines_ && top().kind == kRoom) {
            const auto time = shell::now();
            if (time / 60 != checkedMinute_ && !lv_obj_is_scrolling(lines_)) {
                checkedMinute_ = time / 60;
                if (renderedDay_ != text::localDay(time)) fillLines();
            }
        }
        if (terminal_) {finishQuery();flushQueue(lv_tick_get());}
        if(terminal_ && lines_ && top().kind==kRoom && !query_.empty() && shell::canReadMessages() &&
           !lv_obj_is_scrolling(lines_) && lv_obj_get_scroll_bottom(lines_)<=2) {
            auto& st=view_[draftKey()];
            st.read=st.newest;
        }
        // The keyboard switch is attached by the shell after page layout.
        // Adjust once more if it reduced the available height.
        if (lines_) w::showLatest(latest_, lines_, query_.empty() && shell::model().rrc.history_newer);
        if (lines_ && position_) {
            lv_obj_update_layout(lines_);
            if (lv_obj_get_height(lines_) != position_height_) positionRows();
            if (!--position_ticks_) position_ = nullptr;
        }
        if(terminal_ && lines_ && top().kind==kRoom) {
            bool reading=lv_obj_get_scroll_bottom(lines_)>2 ||
                (query_.empty() && shell::model().rrc.history_newer);
            if(reading!=reading_) {reading_=reading;updateRoomStatus();}
        }
        // Only the foreground app gets a tick. Require a rendered frame at
        // the same scroll position, with no banner, help or modal in front.
        if (!isOpen() || top().kind != kRoom || !query_.empty() || !lines_ || rows_.empty() ||
            !shell::canReadMessages() || lv_obj_is_scrolling(lines_)) {
            candidate_ = 0;
            return;
        }
        const Rrc& r = shell::model().rrc;
        if (r.open_room != room_ || r.history_loading || r.history_error) return;
        const auto* rm = r.room(room_);
        if (!rm || !rm->unread) return;
        lv_area_t view;
        lv_obj_get_content_coords(lines_, &view);
        uint32_t last = 0;
        for (const auto& row : rows_) {
            if (!row.unread || row.id <= acknowledged_) continue;
            if (!row.complete || !lv_obj_is_visible(row.object)) break;
            lv_area_t box;
            lv_obj_get_coords(row.object, &box);
            if (box.y2 > view.y2 + 1) break;
            if (box.y1 < view.y1 - 1 && lv_area_get_height(&box) <= lv_area_get_height(&view)) break;
            last = row.id;
        }
        const lv_coord_t y = lv_obj_get_scroll_y(lines_);
        if (last != candidate_ || y != candidate_y_) {
            candidate_ = last;
            candidate_y_ = y;
            candidate_since_ = now;
        } else if (last && now - candidate_since_ >= 180) {
            acknowledged_ = last;
            candidate_ = 0;
            shell::backend().rrcRead(room_, last);
        }
    }

    bool onKey(uint32_t k) override {
        if(terminal_ && (top().kind==kHome || top().kind==kRoom)) {
            if(k & shell::kTerminalChord) {
                auto c=k&255;
                if(c=='-' || c=='+') {
                    auto* view=top().kind==kHome?body_:lines_;
                    const auto& r=shell::model().rrc;
                    bool up=c=='-';
                    if(view && top().kind==kRoom && query_.empty() && !r.history_loading &&
                       (up?(r.history_older && lv_obj_get_scroll_top(view)<=2):
                           (r.history_newer && lv_obj_get_scroll_bottom(view)<=2)))
                        shell::backend().rrcPage(up);
                    else if(view) lv_obj_scroll_by(view,0,(up?1:-1)*lv_obj_get_height(view)*4/5,LV_ANIM_OFF);
                } else if(c=='"') invalidate();
                else if(c>='1' && c<='9') switchWindow(c-'0');
                return true;
            }
            if(k==14 || k==16) { cycleWindow(k==14); return true; }
            if(k==3 || k==4) {submitCommand("/quit");return true;}
            if(k==12) {invalidate();shell::requestFullRefresh();return true;}
            if(top().kind==kHome && compose_) {
                if(k==LV_KEY_ENTER && w::focused()==compose_) {hubSubmit();return true;}
                if(k>=32 && k<127 && w::focused()!=compose_) lv_group_focus_obj(compose_);
            }
            if(compose_ && k==LV_KEY_NEXT) {
                std::string full=lv_textarea_get_text(compose_);
                const auto cursor=lv_textarea_get_cursor_pos(compose_);
                size_t split=0;
                for(uint32_t n=0;n<cursor && split<full.size();++n) {
                    ++split;
                    while(split<full.size() && (full[split]&0xc0)==0x80) ++split;
                }
                auto head=full.substr(0,split);
                auto result=completion_.complete(head,[&](auto add){
                    const auto& r=shell::model().rrc;
                    const auto cmd=canonical(head);
                    if(cmd.compare(0,5,"/who ")==0 || cmd.compare(0,7,"/names ")==0 || cmd.compare(0,7,"/leave ")==0 ||
                       cmd.compare(0,6,"/join ")==0 || cmd.compare(0,6,"/part ")==0 ||
                       cmd.compare(0,9,"/history ")==0 || cmd.compare(0,7,"/topic ")==0) {
                        for(const auto& item:r.rooms) add("#"+item.name);
                        for(const auto& item:r.directory) add("#"+item.name);
                        return;
                    }
                    const auto self=canonical(r.nickname);
                    auto candidate=[&](const std::string& n){if(canonical(n)!=self) add(n);};
                    if(!query_.empty()) candidate(query_);
                    for(const auto& q:queries_) candidate(q);
                    for(auto it=r.lines.rbegin();it!=r.lines.rend();++it)
                        if(!it->system && !it->outgoing) candidate(shortNick(it->nick));
                },true);
                auto pos=std::count_if(result.begin(),result.end(),[](unsigned char ch){return (ch&0xc0)!=0x80;});
                result.append(full,split,std::string::npos);
                if(!lv_textarea_get_max_length(compose_) ||
                   std::count_if(result.begin(),result.end(),[](unsigned char ch){return (ch&0xc0)!=0x80;})<=lv_textarea_get_max_length(compose_)) {
                    lv_textarea_set_text(compose_,result.c_str());
                    lv_textarea_set_cursor_pos(compose_,pos);
                }
                lv_group_focus_obj(compose_);
                return true;
            }
        }
        if (top().kind == kAddress && address_ && k == LV_KEY_ENTER) { connectTyped(); return true; }
        if (top().kind == kJoin && join_name_ && k == LV_KEY_ENTER) {
            joinTyped();
            return true;
        }
        if (top().kind == kHub && nick_) {
            if (k == LV_KEY_ENTER && w::focused() == nick_) {
                saveNick();
                return true;
            }

            if (((k >= 0x20 && k < 0x7F) || k == LV_KEY_BACKSPACE) && w::focused() != nick_) lv_group_focus_obj(nick_);
            return false;
        }
        if (top().kind == kJoin && join_name_ && ((k >= 0x20 && k < 0x7F) || k == LV_KEY_BACKSPACE) &&
            w::focused() != join_name_)
            lv_group_focus_obj(join_name_);
        if (top().kind != kRoom || !compose_) return false;
        if (k == LV_KEY_ENTER && w::focused() == compose_) {
            send();
            return true;
        }

        if (k >= 0x20 && k < 0x7F && w::focused() != compose_) lv_group_focus_obj(compose_);
        return false;
    }

    bool onAction() override {
        switch (top().kind) {
            case kRoom: send(); return true;
            case kHome: if(terminal_) {hubSubmit();return true;} push(shell::model().rrc.online() ? kDirectory : kHub); return true;
            case kDirectory: shell::backend().rrcDirectory(); return true;
            case kJoin: joinTyped(); return true;
            default: return false;
        }
    }

protected:
    void build(lv_obj_t* root, const Page& p) override {
        compose_ = nullptr;
        lines_ = position_ = nullptr;
        rows_.clear();
        candidate_ = acknowledged_ = 0;
        status_ = nullptr;
        join_name_ = nullptr;
        nick_ = nullptr;
        address_ = nullptr;

        if (p.kind != kRoom && p.kind != kCommands && p.kind != kReplies)
            shell::backend().rrcOpenRoom("");

        completion_={};
        if (p.kind == kHome) { windowOwner_=draftOwner(); nick_editing_ = false; query_.clear(); }
        if (p.kind != kJoin) join_draft_.clear();
        lv_obj_t* pg = w::page(root);
        switch (p.kind) {
            case kHome:
                buildHome(pg);
                if(terminal_) {
                    auto* bar=w::buttonRow(pg);
                    compose_=w::textarea(bar,"/help",false);
                    lv_obj_set_width(compose_,10);
                    lv_obj_set_flex_grow(compose_,1);
                    lv_obj_set_height(compose_,LV_SIZE_CONTENT);
                    lv_obj_set_style_max_height(compose_,62,0);
                    lv_textarea_set_max_length(compose_,400);
                    restoreDraft(windowOwner_+"!");
                    w::button(bar,LV_SYMBOL_RIGHT,[this]{hubSubmit();},true);
                    lv_group_focus_obj(compose_);
                }
                break;
            case kRoom: buildRoom(pg); break;
            case kDirectory: buildDirectory(pg); break;
            case kJoin: buildJoin(pg); break;
            case kHub: buildHub(pg); break;
            case kCommands: buildCommands(pg); break;
            case kReplies: buildReplies(pg); break;
            case kAddress: buildAddress(pg); break;
            case kHubs:
                w::header(pg, TR("Available hubs"));
                body_ = w::scrollBody(pg);
                buildHubRows(false);
                break;
        }
    }

    void leaving(const Page& p) override {
        lookup_.reset();
        if ((terminal_ && p.kind==kHome) || p.kind==kRoom) rememberDraft();
        if (p.kind == kHub && nick_) nick_draft_ = lv_textarea_get_text(nick_);
        if (p.kind == kJoin && join_name_) join_draft_ = lv_textarea_get_text(join_name_);
    }

private:
    void openRoom(const std::string& name) {
        windowOwner_=draftOwner();
        query_.clear(); cleared_ = 0;
        jumping_ = false;
        room_ = name;
        push(kRoom);
    }

    void buildHome(lv_obj_t* pg) {
        const Rrc& r = shell::model().rrc;
        if (r.online()) w::header(pg, name(), TR("All rooms"), [this] { push(kDirectory); });
        else w::header(pg, name());
        body_ = w::scrollBody(pg);

        if (terminal_) {
            if(!picked_) {
                picked_=true;
                hubLogo_=logo_=radioart::find(shell::backend().radioLogo(),nullptr);
            }
            room_.clear();
            if(hubLogo_) radioart::show(body_,*hubLogo_);
            auto act=activity(r);
            if(!act.empty()) w::label(body_,act,theme::kFontSmall);
            w::label(body_,"[1] /hubs /connect /nick /rooms /join /window /query /help",theme::kFontSmall);
            for(unsigned i=0;i<queries_.size();++i) {
                unsigned n=2+r.rooms.size()+i;
                w::row(body_,"@"+queries_[i],"["+std::to_string(n)+(activeQuery(queries_[i])?" *]":"]"),LV_SYMBOL_RIGHT,[this,n]{switchWindow(n);});
            }
        }
        if (r.phase == RrcPhase::Off && r.rooms.empty()) {
            w::label(body_, TR("Choose a hub or enter its address."), theme::kFontSmall);
            buildHubRows(true);
            return;
        }
        std::string sub = std::string(phaseText(r.phase)) + TR(" · as ") + (r.nickname.empty() ? "?" : r.nickname);
        w::row(body_, hubTitle(r), sub, LV_SYMBOL_SETTINGS, [this] { push(kHub); });
        if (!r.notice.empty() && !r.online()) w::label(body_, TR(r.notice.c_str()), theme::kFontSmall);

        w::section(body_, TR("Your rooms"));
        // Keep the hub's order within each group. A room with an active
        // unread badge should be reachable without scrolling past idle rooms.
        auto showRoom = [this](const RrcRoom& rm) {
            const std::string name = rm.name;
            std::string sub2 = rm.problem.empty() ? std::string(roomStateText(rm.state)) : TR(rm.problem.c_str());
            if (sub2.empty()) sub2 = rm.topic;
            if (rm.muted) sub2 = std::string(TR("Muted")) + (sub2.empty() ? "" : " · " + sub2);
            if (terminal_) sub2 = "[" + std::to_string(&rm - shell::model().rrc.rooms.data() + 2) + "] " + sub2;
            w::iconRow(body_, 0, "#" + name, sub2, LV_SYMBOL_RIGHT,
                       [this, name] { openRoom(name); }, rm.unread);
        };
        for (const auto& rm : r.rooms) if (rm.unread && !rm.muted) showRoom(rm);
        for (const auto& rm : r.rooms) if (!rm.unread || rm.muted) showRoom(rm);
        if (r.online()) w::row(body_, TR("Join a room by name"), "", LV_SYMBOL_PLUS, [this] { push(kJoin); });
        if (!r.replies.empty() || !r.command_error.empty() || r.command_pending)
            w::row(body_, TR("Hub replies"), "", LV_SYMBOL_RIGHT, [this] { openReplies(); });
        if (r.rooms.empty())
            w::label(body_, r.online() ? TR("No rooms yet: open All rooms, or join one by name.")
                                       : TR("Rooms come back when the hub answers."),
                     theme::kFontSmall);
    }

    void buildHubRows(bool connect_first) {
        const Rrc& r = shell::model().rrc;
        w::row(body_, TR("Connect by address"), TR("32 hex characters"), LV_SYMBOL_RIGHT, [this] { push(kAddress); });
        if (connect_first) w::section(body_, TR("Available hubs"));
        const auto& configured = shell::model().settings.rrc_hub;
        auto showHub = [this,connect_first](RrcHub hub) {
            std::string sub = hub.route.empty() ? std::string(TR("no path yet")) : hub.route + " · " +
                                                                                  std::to_string(hub.hops) + TR(" hops");
            if (hub.saved) sub += TR(" · saved");
            const std::string name = hub.name.empty() ? "Hub " + text::shortHash(hub.address) : hub.name;
            w::row(body_, name, sub, hub.active ? LV_SYMBOL_OK : "", [hub, name, connect_first] {
                if (connect_first && !hub.active) {
                    shell::backend().rrcConnect(hub.address);
                    return;
                }
                std::vector<std::pair<std::string, w::Fn>> opts;
                if (!hub.active) opts.push_back({TR("Connect"), [hub] { shell::backend().rrcConnect(hub.address); }});
                opts.push_back({hub.saved ? TR("Forget hub") : TR("Save hub"),
                                [hub] { shell::backend().rrcSaveHub(hub.address, !hub.saved); }});
                w::choose(name, opts);
            });
        };
        if (!configured.empty()) {
            RrcHub pinned;
            for (const auto& h : r.hubs) if (h.address == configured) pinned = h;
            pinned.address = configured;
            pinned.saved = true;
            pinned.active = r.phase != RrcPhase::Off && r.hub == configured;
            if (pinned.name.empty()) pinned.name = "USB · " + text::shortHash(configured);
            showHub(pinned);
        }
        for (const auto& h : r.hubs) if (h.address != configured) showHub(h);
        if (configured.empty() && r.hubs.empty())
            w::label(body_, TR("No hub heard yet. Hubs announce themselves on the mesh; wait a few minutes."),
                     theme::kFontSmall);
    }

    void buildRoom(lv_obj_t* pg) {
        shell::backend().rrcOpenRoom(room_);
        if(terminal_) w::header(pg,query_.empty()?"#"+room_:"@"+query_, "/help",[this]{push(kCommands);});
        else w::header(pg, "#" + room_, TR("More"), [this] {
            const std::string name = room_;
            w::choose("#" + name,
                      {{TR("Commands"), [this] { push(kCommands); }},
                       {TR("Hub replies"), [this] { openReplies(); }},
                       {TR("Clear history"), [this, name] { clearHistory(name); }},
                       {TR("Leave room"), [this, name] {
                            w::confirm(TR("Leave #") + name + "?", TR("You stop receiving its messages. Its history stays here."),
                                       TR("Leave"), [this, name] {
                                           shell::backend().rrcJoin(name, false);
                                           onBack();
                                       });
                        }}});
        });
        status_ = w::label(pg, "", theme::kFontSmall, false);
        lv_obj_add_flag(status_, LV_OBJ_FLAG_CLICKABLE);
        w::onClick(status_, [this] {
            if (hasReply()) openReplies();
            else w::notice("#" + room_, full_status_);
        });
        lv_obj_set_style_border_width(status_, 1, 0);
        lv_obj_set_style_border_side(status_, LV_BORDER_SIDE_BOTTOM, 0);
        lv_obj_set_style_border_color(status_, theme::ink(), 0);

        lines_ = w::scrollBody(pg);
        lv_obj_set_style_pad_all(lines_, 4, 0);
        lv_obj_set_style_pad_row(lines_, 6, 0);

        lv_obj_t* bar = lv_obj_create(pg);
        lv_obj_remove_style_all(bar);
        lv_obj_set_size(bar, LV_PCT(100), LV_SIZE_CONTENT);
        lv_obj_set_style_border_width(bar, 2, 0);
        lv_obj_set_style_border_side(bar, LV_BORDER_SIDE_TOP, 0);
        lv_obj_set_style_border_color(bar, theme::ink(), 0);
        lv_obj_set_style_pad_all(bar, 3, 0);
        lv_obj_set_style_pad_column(bar, 3, 0);
        lv_obj_set_flex_flow(bar, LV_FLEX_FLOW_ROW);
        lv_obj_set_flex_align(bar, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_END, LV_FLEX_ALIGN_END);
        lv_obj_clear_flag(bar, LV_OBJ_FLAG_SCROLLABLE);
        compose_ = w::textarea(bar, TR("Message"), false);
        lv_obj_set_flex_grow(compose_, 1);
        lv_obj_set_width(compose_, 10);
        lv_obj_set_height(compose_, LV_SIZE_CONTENT);
        lv_obj_set_style_max_height(compose_, 52, 0);
        restoreDraft(draftAddress());
        w::on(compose_, LV_EVENT_VALUE_CHANGED, [this] { updateRoomStatus(); });
        latest_ = w::latestButton(bar, [this] {
            position_ = nullptr;
            if (!query_.empty()) { w::scrollEnd(lines_); return; }
            if (!shell::model().rrc.history_newer) w::scrollEnd(lines_);
            jumping_ = true;
            if (!shell::backend().rrcLatest()) {
                jumping_ = false;
                shell::toast(TR("History unavailable"), TR("Try again"));
            }
        });
        w::button(bar, LV_SYMBOL_RIGHT, [this] { send(); }, true);
        // The composer takes space from the scroll area. Position the
        // unread boundary only once the final viewport is known.
        fillLines();
        lv_group_focus_obj(compose_);
    }

    bool reading_=false;
    void updateRoomStatus() {
        if (!status_) return;
        const Rrc& r = shell::model().rrc;
        const RrcRoom* rm = r.room(room_);
        const size_t used = compose_ ? std::strlen(lv_textarea_get_text(compose_)) : 0;
        std::string s;
        if (hasReply()) s = std::string(TR("Hub replies")) + " " LV_SYMBOL_RIGHT;
        else if (!r.online()) s = std::string("Hub ") + phaseText(r.phase) + TR(": sending waits");
        else if (!rm || rm->state != RrcRoomState::Joined)
            s = rm && !rm->problem.empty() ? TR(rm->problem.c_str())
                : rm ? std::string(TR("Room ")) + roomStateText(rm->state) : std::string(TR("Not joined"));
        else if (r.sending) s = TR("Sending...");
        else if (used * 5 >= size_t(r.body_limit) * 4)
            s = std::to_string(used) + "/" + std::to_string(r.body_limit) + TR(" bytes");
        else s = rm->topic.empty() ? hubTitle(r) : rm->topic;
        if (terminal_ && r.online() && !r.sending && !hasReply()) {
            if (const auto* hub=radioHub(r)) {
                const auto percent=r.air_ms/360;
                s="LoRa "+std::to_string(hub->hops)+"h "+std::to_string(percent/100)+"."+
                  (percent%100<10?"0":"")+std::to_string(percent%100)+"% "+std::to_string(used)+"/"+std::to_string(partLimit(r));
            } else if(used) s=std::to_string(used)+"/"+std::to_string(r.body_limit)+TR(" bytes");
        }
        if (!query_.empty()) {
            auto& peer=view_[draftKey()].peer;
            s="[ /msg "+query_+" ] "+(peer.empty()?"":peer.substr(0,8)+" ")+std::to_string(used)+"/"+std::to_string(partLimit(r,true));
        }
        if(terminal_) {
            if(used && radioHub(r) && r.online()) {
                const bool direct=!query_.empty();
                const auto header=overhead(r,direct);
                const auto limit=partLimit(r,direct);
                uint32_t cost=0;
                if(used<=limit) cost=shell::backend().rrcCostMs(header+used);
                else if(rrcsplit::active(r.split,true) && !rrcsplit::tooLong(used,r.body_limit,true)) {
                    for(const auto& part:rrcsplit::pieces(lv_textarea_get_text(compose_),limit,8))
                        cost+=shell::backend().rrcCostMs(header+part.size());
                }
                if(cost) s="~"+std::to_string(cost)+"ms "+s;
            }
            if (!queue_.empty()) s = "[/coda " + std::to_string(queue_.size()) + "] " + s;
            auto act=activity(r);
            s="["+std::to_string(windowNumber())+"] "+(reading_?"[-- MORE --] ":"")+act+s;
        }
        full_status_ = s;
        lv_label_set_text(status_, s.c_str());
    }

    void fillLines() {
        if (!lines_) return;
        const Rrc& r = shell::model().rrc;
        const auto* rm = r.room(room_);
        const bool same = r.open_room == room_;
        // Preserve the reader's place on asynchronous refresh. If a
        // different page replaces this one, start at its unread boundary.
        lv_obj_update_layout(lines_);
        const bool atEnd = lv_obj_get_scroll_bottom(lines_) <= 2;
        uint32_t anchor = 0;
        lv_coord_t offset = 0;
        lv_area_t view;
        lv_obj_get_content_coords(lines_, &view);
        if (!position_ && !atEnd) for (const auto& row : rows_) {
            lv_area_t box;
            lv_obj_get_coords(row.object, &box);
            if (box.y2 < view.y1) continue;
            anchor = row.id;
            offset = box.y1 - view.y1;
            break;
        }
        rows_.clear();
        candidate_ = acknowledged_ = 0;
        lv_obj_clean(lines_);
        if(terminal_) {
            if(query_.empty()) cleared_=view_[draftKey()].clear;
            else privateClear_=view_[draftKey()].clear;
        }
        if (!query_.empty()) {
            last_reply_ = lastReply(r);
            error_ = r.command_error;
            if(!terminal_) w::section(lines_, "@"+query_);
            auto& state=view_[draftKey()];
            lv_obj_t* keep=nullptr;
            for (const auto& reply : r.replies) {
                if (reply.id<=privateClear_ || !belongs(reply,query_,state)) continue;
                auto* row=terminalLine(reply,shell::now());
                if(anchor && reply.id==anchor) keep=row;
                rows_.push_back({row,reply.id,false,true});
            }
            if (!error_.empty()) w::label(lines_,TR(error_.c_str()));
            updateRoomStatus();
            position_ = keep;
            if(keep) {
                position_ticks_=2;bottom_=false;position_offset_=offset;
                lv_obj_update_layout(lines_);
                position_height_=lv_obj_get_height(lines_);
                positionRows();
            } else w::scrollEnd(lines_);
            return;
        }
        auto retry = [this] {
            w::button(w::buttonRow(lines_), TR("Try again"), [this] {
                shell::backend().rrcOpenRoom(room_);
            });
        };
        auto page = [this](bool older) {
            w::row(lines_, older ? TR("Older messages") : TR("Newer messages"), "",
                   older ? LV_SYMBOL_UP : LV_SYMBOL_DOWN, [older] { shell::backend().rrcPage(older); });
        };
        lv_obj_t* keep = nullptr;
        lv_obj_t* firstUnread = nullptr;
        const int64_t now = shell::now();
        if (!terminal_) renderedDay_ = text::localDay(now);
        if (same && r.history_older) page(true);
        if (same) for (const auto& line : r.lines) {
            if (terminal_ && line.id <= cleared_ && cleared_) continue;
            if (line.unread && !line.system && !firstUnread)
                firstUnread = w::tag(lines_, TR("Unread"));
            auto* row = terminal_ ? terminalLine(line, now) : bubble(lines_, line, now);
            if (anchor && line.id == anchor) keep = row;
            rows_.push_back({row, line.id, line.unread && !line.outgoing && !line.system,
                             !line.truncated && !line.unavailable && !line.text.empty()});
        }
        if (same && r.history_newer) page(false);
        if (!same || r.history_loading) {
            w::label(lines_, same&&!r.lines.empty()?TR("Reading logs…"):TR("Loading messages..."), theme::kFontSmall);
        } else if (r.history_error || (r.lines.empty() && rm && rm->unread)) {
            w::label(lines_, TR("History unavailable"), theme::kFontSmall);
            retry();
        } else if (r.lines.empty()) {
            w::label(lines_, TR("No messages here yet."), theme::kFontSmall);
        } else if (std::any_of(r.lines.begin(), r.lines.end(), [](const RrcLine& line) {
                       return line.unavailable || line.truncated;
                   })) {
            retry();
        }
        updateRoomStatus();
        lv_obj_update_layout(lines_);
        position_ = jumping_ ? nullptr : keep ? keep : firstUnread;
        if (!r.history_loading && (!r.history_newer || r.history_error)) jumping_ = false;
        position_offset_ = keep ? offset : 0;
        position_height_ = lv_obj_get_height(lines_);
        position_ticks_ = 2;
        bottom_ = !position_ && !rows_.empty();
        if (bottom_) position_ = rows_.back().object;
        positionRows();
    }

    void positionRows() {
        if (!position_) lv_obj_scroll_to_y(lines_, 0, LV_ANIM_OFF);
        else if (bottom_) w::scrollEnd(lines_);
        else {
            lv_area_t view, box;
            lv_obj_get_content_coords(lines_, &view);
            lv_obj_get_coords(position_, &box);
            lv_obj_scroll_to_y(lines_, lv_obj_get_scroll_y(lines_) + box.y1 - view.y1 - position_offset_,
                               LV_ANIM_OFF);
        }
    }

    lv_obj_t* terminalLine(const RrcLine& l, int64_t now) {
        const auto& nick = l.outgoing ? shell::model().rrc.nickname : l.nick;
        std::string prefix = l.system ? "*** " : "<" + text::foldForFont(shortNick(nick)) + "> ";
        if (!l.system && !l.outgoing) {
            const auto nickKey=canonical(shell::model().rrc.nickname);
            const auto body=canonical(l.text);
            if(!nickKey.empty()) {
                auto isNick=[](unsigned char c){return std::isalnum(c) || c=='_' || c=='-';};
                size_t at=0;
                while((at=body.find(nickKey,at))!=body.npos) {
                    if((!at || !isNick(body[at-1])) && !isNick(body[at+nickKey.size()])) {prefix="! "+prefix;break;}
                    at+=nickKey.size();
                }
            }
        }
        if (l.time) prefix = text::shortTime(l.time, now) + " " + prefix;
        if (l.outgoing) prefix += std::string(lineStateText(l.state)) + " ";
        return w::label(lines_, prefix + (l.unavailable ? TR("Message unavailable") :
            l.truncated ? TR("Loading messages...") : text::foldForFont(l.text)), theme::fontFor(2,theme::FontRole::Body,theme::selectedFontSize()));
    }

    struct Author {
        std::string nick, room, hub, identity, destination;
        uint32_t id=0, started=0, attempt=0;
        int64_t time=0;
        bool requested=false, ready=false;
    };
    std::shared_ptr<Author> author_;

    void pollAuthor() {
        auto p=author_;
        const auto& m=shell::model();
        if(top().kind!=kRoom || p->room!=room_ || p->hub!=m.rrc.hub ||
           !shell::canReadMessages() || w::modalOpen()) {author_.reset();return;}
        const uint32_t elapsed=lv_tick_get()-p->started;
        if(!p->requested && elapsed>=p->attempt && elapsed<2500){
            p->attempt=elapsed+150;
            std::weak_ptr<Author> weak=p;
            p->requested=shell::backend().rrcAuthor(p->id,[weak](std::string id,std::string dest){
                if(auto card=weak.lock()){
                    card->identity=std::move(id);
                    card->destination=std::move(dest);
                    card->ready=true;
                }
            });
        }
        if(!p->ready && elapsed<2500)return;
        author_.reset();
        const auto name=shortNick(p->nick);
        std::string info="#"+p->room+" · "+text::roomTime(p->time,shell::now());
        if(!m.rrc.hub_name.empty())info+="\n"+m.rrc.hub_name;
        if(!p->hub.empty())info+="\nHub "+p->hub;
        for(const auto& hub:m.rrc.hubs)if(hub.address==p->hub && !hub.route.empty()){
            info+="\nHub · "+hub.route+" · "+std::to_string(hub.hops)+" hops";break;
        }
        if(isAddress(p->identity))info+="\nRRC "+p->identity;
        else if(p->nick!=name)info+="\nRRC "+p->nick.substr(name.size()+3);
        // A derived hash alone does not establish that the sender uses LXMF.
        const auto& dest=p->destination;
        bool known=false;
        uint32_t contact=0;
        if(isAddress(dest) && isAddress(p->identity)){
            for(const auto& c:m.contacts)if(canonical(c.lxmf)==dest){
                known=true;contact=c.id;info+="\n"+c.name;break;
            }
            for(const auto& c:m.conversations)
                if(c.kind==Kind::Lxmf && canonical(c.address)==dest)known=true;
            for(const auto& node:m.mesh.announces)if(!node.propagation_node && canonical(node.hash)==dest){
                known=true;
                if(!node.name.empty())info+="\n"+node.name;
                char details[128]{};
                std::snprintf(details,sizeof details,TR("%u hops · %d dBm · SNR %.1f dB · heard %s ago"),
                    unsigned(node.hops),int(node.rssi),double(node.snr),text::ago(node.heard,shell::now()).c_str());
                info+="\n";info+=details;break;
            }
        }
        if(!known){
            info+="\nLXMF · ";info+=TR("Unavailable");
            w::notice(name,info);
        }else{
            info+="\nLXMF "+dest;
            w::confirm(name,info,contact?TR("Contacts"):TR("+ Add"),[contact,name,dest]{
                if(contact)shell::openContact(contact);
                else shell::newContact({0,name,"",dest});
            });
        }
    }

    lv_obj_t* bubble(lv_obj_t* parent, const RrcLine& l, int64_t now) {
        lv_obj_t* line = lv_obj_create(parent);
        lv_obj_remove_style_all(line);
        lv_obj_set_size(line, LV_PCT(100), LV_SIZE_CONTENT);
        lv_obj_set_flex_flow(line, LV_FLEX_FLOW_ROW);
        lv_obj_set_flex_align(line, l.outgoing ? LV_FLEX_ALIGN_END : LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_START,
                              LV_FLEX_ALIGN_START);
        lv_obj_clear_flag(line, LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE);

        lv_obj_t* b = lv_obj_create(line);
        lv_obj_remove_style_all(b);
        lv_obj_set_style_border_color(b, theme::ink(), 0);
        lv_obj_set_style_border_width(b, l.outgoing ? 2 : 1, 0);
        lv_obj_set_style_radius(b, 6, 0);
        lv_obj_set_style_pad_all(b, 4, 0);
        lv_obj_set_style_pad_row(b, 1, 0);
        lv_obj_set_flex_flow(b, LV_FLEX_FLOW_COLUMN);
        lv_obj_set_size(b, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
        lv_obj_clear_flag(b, LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE);

        const std::string nick = l.outgoing ? std::string() : text::foldForFont(shortNick(l.nick));
        const std::string body = l.unavailable || l.text.empty() ? TR("Message unavailable") :
                                 l.truncated ? TR("Loading messages...") : text::foldForFont(l.text);
        const auto* stampFont = theme::fontFor(theme::selectedFontPack(), theme::FontRole::Small, 0);
        std::string meta = text::roomTime(l.time, now);
        if (l.outgoing) meta += std::string(" ") + lineStateText(l.state);

        lv_point_t sz, nsz{0, 0}, msz;
        lv_txt_get_size(&sz, body.c_str(), theme::kFontBody, 0, 0, kBubbleTextW, LV_TEXT_FLAG_NONE);
        if (!nick.empty()) lv_txt_get_size(&nsz, nick.c_str(), theme::kFontBody, 0, 0, kBubbleTextW, LV_TEXT_FLAG_NONE);
        lv_txt_get_size(&msz, meta.c_str(), stampFont, 0, 0, kBubbleTextW, LV_TEXT_FLAG_NONE);
        const lv_coord_t width = std::max({sz.x, nsz.x, msz.x}) + 2;

        if (!nick.empty()) {
            lv_obj_t* n = lv_label_create(b);
            lv_obj_remove_style_all(n);
            lv_obj_set_style_text_font(n, theme::kFontBody, 0);
            lv_obj_set_style_text_decor(n, LV_TEXT_DECOR_UNDERLINE, 0);
            lv_obj_set_width(n, width);
            lv_label_set_long_mode(n, LV_LABEL_LONG_DOT);
            lv_label_set_text(n, nick.c_str());
            if (!l.system) {
                lv_obj_add_flag(n,LV_OBJ_FLAG_CLICKABLE);
                w::onClick(n,[this,id=l.id,raw=l.nick,time=l.time]{
                    auto p=std::make_shared<Author>();
                    p->id=id;p->nick=raw;p->time=time;p->started=lv_tick_get();
                    p->hub=shell::model().rrc.hub;p->room=room_;
                    author_=std::move(p);
                });
            }
        }
        lv_obj_t* t = lv_label_create(b);
        lv_obj_remove_style_all(t);
        lv_obj_set_style_text_font(t, theme::kFontBody, 0);
        lv_label_set_long_mode(t, LV_LABEL_LONG_WRAP);
        lv_obj_set_width(t, width);
        lv_label_set_text(t, body.c_str());

        lv_obj_t* mt = lv_label_create(b);
        lv_obj_remove_style_all(mt);
        lv_obj_set_style_text_font(mt, stampFont, 0);
        lv_obj_set_width(mt, width);
        lv_obj_set_style_text_align(mt, l.outgoing ? LV_TEXT_ALIGN_RIGHT : LV_TEXT_ALIGN_LEFT, 0);
        lv_label_set_text(mt, meta.c_str());
        return line;
    }

    static uint32_t lastReply(const Rrc& r) {
        return r.replies.empty() ? 0 : r.replies.back().id;
    }

    bool hasReply() const {
        const auto& r = shell::model().rrc;
        return (lastReply(r) && lastReply(r) != last_reply_) ||
               (!r.command_error.empty() && r.command_error != error_);
    }

    void openReplies() {
        request_name_.clear();
        after_reply_ = 0;
        push(kReplies);
    }

    void buildReplies(lv_obj_t* pg) {
        const Rrc& r = shell::model().rrc;
        w::header(pg, TR("Hub replies"));
        body_ = w::scrollBody(pg);
        lv_obj_set_style_pad_row(body_, 5, 0);
        last_reply_ = lastReply(r);
        pending_ = r.command_pending;
        error_ = r.command_error;
        if (!request_name_.empty()) w::section(body_, request_name_);
        if (!error_.empty()) w::label(body_, TR(error_.c_str()), theme::kFontEmphasis);
        if (pending_) w::label(body_, TR("Waiting for a reply..."), theme::kFontSmall);
        if (!pending_ && error_.empty() && r.replies.empty())
            w::label(body_, TR("No replies yet."), theme::kFontSmall);

        auto show = [this](const RrcLine& line) {
            std::string sender = line.nick;
            if (line.system) sender = sender.empty() ? "Hub" : TR(sender.c_str());
            else if (line.outgoing) sender = std::string(TR("To")) + " " + sender;
            if (line.time) sender += " · " + text::shortTime(line.time, shell::now());
            auto* caption = w::label(body_, sender, theme::kFontSmall);
            lv_obj_set_style_text_decor(caption, LV_TEXT_DECOR_UNDERLINE, 0);
            w::label(body_, line.text, theme::kFontBody);
            if (line.state == Delivery::Failed) w::label(body_, TR("Not sent"), theme::kFontEmphasis);
        };
        // Keep multipart replies in their original order. Old results must
        // never appear to be a reply to the current command.
        auto first = r.replies.begin();
        if (!request_name_.empty()) {
            while (first != r.replies.end() && first->id <= after_reply_) ++first;
        } else if (r.replies.size() > 1) first = r.replies.end() - 1;
        for (auto it = first; it != r.replies.end(); ++it) show(*it);
        if (first != r.replies.begin()) {
            w::section(body_, TR("Previous replies"));
            for (auto it = first; it != r.replies.begin();) show(*--it);
        }
    }

    void buildCommands(lv_obj_t* pg) {
        w::header(pg, TR("Commands"));
        body_ = w::scrollBody(pg);
        if (terminal_) {
            w::label(body_,TR("Independent port of the original BitchR by NeURo. Choose an RRC hub and room. /window N changes rooms, /query nick starts private replies, /close closes the query or leaves the room. /queue shows pending messages. /help lists commands. /window 1 = hub. /logo list, /logo save, /split auto|always|off. Alt+Sym+N/P/I/O/L/1-9, Alt+Sym+Space (Tab)."));
            w::label(body_,"/hubs /connect /nick /rooms /join /part /next /prev /close\n/msg /notice /query /me /clear /list /who /names /topic /history /whois /ping\n/help hub /mode /op /deop /voice /devoice /kick /ban /invite\n/coda /coda forza /coda svuota /logo /quit /exit /bye /disconnect");
            return;
        }
        w::section(body_, TR("Ask the hub"));
        auto query = [this](const char* command, const char* description) {
            w::row(body_, command, description, LV_SYMBOL_RIGHT, [this, command] {
                submitCommand(command, true);
            });
        };
        query("/who", TR("Members of this room"));
        query("/topic", TR("Room topic"));
        query("/list", TR("Public rooms"));
        query("/ping", TR("Check the hub connection"));
        query("/help", TR("Ask the hub for help"));
        w::section(body_, TR("Type in the message field"));
        w::label(body_, TR("/me action\n/msg identity text\n/join room\n/part room\n/nick name"), theme::kFontSmall);
        w::label(body_, TR("Use /who for this room or /who followed by another room name. The hub decides which commands you can use."), theme::kFontSmall);
    }

    void clearHistory(const std::string& name) {
        w::confirm(TR("Clear #") + name + "?",
                   TR("Its messages are removed from this device. The hub and the others keep theirs."),
                   TR("Clear"), [name] { shell::backend().rrcClearHistory(name); });
    }

    void clearEditor() {
        completion_={};
        shell::model().rrc.drafts.erase(draftAddress_);
        if (compose_) lv_textarea_set_text(compose_, "");
    }

    void localCommand(const std::string& verb, std::string argument) {
        if (verb == "nick") {
            argument=usbconfig::rrcNick(argument,shell::model().rrc.nickname_limit);
            if (argument.empty()) {
                w::notice(TR("Nickname"), TR("Check the entered value"));
                return;
            }
            shell::backend().rrcNickname(argument);
            clearEditor();
            shell::toast(TR("Nickname"), argument);
        } else if (verb == "connect") {
            if (argument.empty()) { clearEditor(); push(kAddress); return; }
            if (argument.size() != 32 || argument.find_first_not_of('0') == std::string::npos ||
                argument.find_first_not_of("0123456789abcdefABCDEF") != std::string::npos) {
                w::notice(TR("Invalid address"), TR("Enter exactly 32 hexadecimal characters."));
                return;
            }
            for (char& c : argument) if (c >= 'A' && c <= 'F') c = char(c - 'A' + 'a');
            if(terminal_) {
                clearEditor(); awaitFirstRoom_=true;
                shell::backend().rrcConnect(argument);
                reset(kHome); return;
            }
            w::confirm(TR("Connect"), argument, TR("Connect"), [this, argument] {
                clearEditor();
                shell::backend().rrcConnect(argument);
                reset(kHome);
            });
        } else if (!argument.empty()) {
            w::notice(TR("Not sent"), TR("Invalid command. Try /help."));
        } else if (verb == "clear") {
            clearEditor();
            clearHistory(room_);
        } else if (verb == "disconnect" || verb == "quit") {
            w::confirm(TR("Disconnect?"), TR("Disconnect and stop restoring this hub and its rooms on restart?"),
                       TR("Disconnect"), [this] {
                           clearEditor();
                           shell::backend().rrcConnect("");
                           reset(kHome);
                       });
        } else w::notice(TR("Not sent"), TR("Invalid command. Try /help."));
    }

    void submitCommand(std::string txt, bool menu = false) {
        if (terminal_ && !menu) {
            lookup_.reset();
            std::string_view args(txt);
            args.remove_prefix(1);
            auto verb = handheld::rrc::slash::word(args);
            handheld::rrc::slash::lower(verb);
            if(!query_.empty() || top().kind==kHome) {
                bool roomCommand=verb=="topic" || verb=="who" || verb=="names" || verb=="history" ||
                    verb=="part" || verb=="leave" || handheld::rrc::slash::takesRoom(verb);
                bool named=verb=="part" || verb=="leave" || verb=="who" || verb=="names";
                auto rest=args;
                auto first=handheld::rrc::slash::word(rest);
                const auto* rm=shell::model().rrc.room(handheld::rrc::slash::room(first));
                const bool explicitRoom=(!first.empty() && first.front()=='#') ||
                    (verb=="history"?first.find_first_not_of("0123456789")!=first.npos:
                     (rm && rm->state==RrcRoomState::Joined));
                if(verb=="me" || (roomCommand && (args.empty() || (!named && !explicitRoom)))) {
                    shell::toast("BitchR","/join #room");return;
                }
            }
            if (verb == "exit" || verb == "bye" || verb=="quit") {
                auto leave=[this]{clearQueue();clearEditor();reset(kHome);shell::back();};
                if(queue_.empty()) leave();
                else w::confirm(TR("Exit"),"/coda svuota ("+std::to_string(queue_.size())+")",TR("Discard"),leave);
                return;
            }
            if(verb=="next" || verb=="prev") { clearEditor(); cycleWindow(verb=="next"); return; }
            if (verb == "window" || verb == "win" || verb == "w") {
                const auto& rooms = shell::model().rrc.rooms;
                unsigned n = 0;
                for (char c : args) {
                    if (c < '0' || c > '9' || n > rooms.size()+queries_.size()+1) { n = 0; break; }
                    n = 10*n + c-'0';
                }
                clearEditor();
                if(n && n<=rooms.size()+queries_.size()+1) switchWindow(n);
                return;
            }
            if (verb == "close" || verb == "wc") {
                clearEditor();
                if(top().kind==kHome) return;
                if (query_.empty()) submitCommand("/part");
                else {
                    const unsigned previous=windowNumber()-1;
                    view_.erase(draftKey());
                    queries_.erase(std::remove(queries_.begin(),queries_.end(),query_),queries_.end());
                    switchWindow(previous);
                }
                return;
            }
            if(verb=="query" && !args.empty() && args.front()=='@') args.remove_prefix(1);
            if (verb == "query" && !args.empty() && args.size() <= 32 &&
                args.find_first_of(" #/\t\r\n") == args.npos) {
                startQuery(std::string(args));
                return;
            }
            if (verb == "query") {
                w::notice("BitchR","/query nick");
                return;
            }
            if (verb == "clear" && args.empty()) {
                clearEditor();
                if(top().kind==kHome) {hubLogo_=nullptr;invalidate();return;}
                const auto& lines = shell::model().rrc.lines;
                if (!query_.empty()) privateClear_ = lastReply(shell::model().rrc);
                else if (!lines.empty()) cleared_ = lines.back().id;
                view_[draftKey()].clear=query_.empty()?cleared_:privateClear_;
                fillLines();
                return;
            }
            if (verb == "split") {
                auto& split=shell::model().rrc.split;
                if(args=="off" || args=="always" || args=="auto") split=std::string(args);
                clearEditor();
                shell::toast("BitchR","/split "+split);updateRoomStatus();return;
            }
            if (verb == "coda" || verb == "queue") {
                clearEditor();
                if (args == "svuota" || args == "clear") { clearQueue(); }
                else if (args == "forza" || args == "force") { for(auto& part:queue_) part.forced=true; nextSend_ = lv_tick_get(); }
                else {
                    std::string list;
                    for (const auto& part : queue_) list += (part.room.empty()?"":"#"+part.room+" ")+part.prefix+part.body+"\n";
                    w::notice("/coda " + std::to_string(queue_.size()), list + "/coda forza  /coda svuota");
                }
                updateRoomStatus();
                return;
            }
            if (verb == "logo") {
                clearEditor();
                logoCommand(std::string(args));
                return;
            }
            if (verb == "join") {
                auto room = handheld::rrc::slash::room(handheld::rrc::slash::word(args));
                const auto* rm = shell::model().rrc.room(room);
                if (rm && rm->state == RrcRoomState::Joined && args.empty()) {
                    clearEditor();
                    if(top().kind==kHome) push(kRoom); else replace(kRoom);
                    query_.clear(); cleared_ = 0; jumping_ = false;
                    room_ = room;
                    return;
                }
            }
            if (verb == "help" && (args == "hub" || args == "mod" || args == "server")) {
                clearEditor();
                w::notice("BitchR", "/list  /who  /names  /whois  /history  /ping  /stats\n/op  /deop  /voice  /devoice  /mode  /kick  /ban  /invite  /topic\n/register  /unregister  /kline");
                return;
            }
            if (verb == "history") {
                auto rest=args;
                auto first=handheld::rrc::slash::word(rest);
                bool countOnly=rest.empty() && first.find_first_not_of("0123456789")==first.npos;
                auto target=countOnly?room_:handheld::rrc::slash::room(first);
                auto count=countOnly?first:std::string(rest);
                if(!handheld::rrc::slash::validRoom(target) || count.find_first_not_of("0123456789")!=count.npos) {
                    shell::toast("BitchR","/history [#room] [N]");return;
                }
                txt = "/history " + target + (count.empty()?"":" "+count);
            } else if (verb == "topic" || handheld::rrc::slash::takesRoom(verb)) {
                auto rest = args;
                auto first = handheld::rrc::slash::word(rest);
                auto target=handheld::rrc::slash::room(first);
                const auto* rm = shell::model().rrc.room(target);
                const bool explicitRoom = (!first.empty() && first.front() == '#') ||
                    (rm && rm->state == RrcRoomState::Joined);
                if(explicitRoom) {
                    if(!handheld::rrc::slash::validRoom(target)) {shell::toast("BitchR","/join #room");return;}
                    txt="/"+verb+" #"+target+(rest.empty()?"":" "+std::string(rest));
                } else if (!room_.empty())
                    txt = "/" + verb + " #" + room_ + (args.empty() ? "" : " " + std::string(args));
            }
        }
        const auto cmd = handheld::rrc::parseSlash(txt, room_);
        if (!menu && (txt == "/" || (cmd.verb == "help" && cmd.body == "/help"))) {
            clearEditor();
            push(kCommands);
            return;
        }
        if ((top().kind==kHome && cmd.kind==SlashKind::Emote) || cmd.kind == SlashKind::Invalid || cmd.kind == SlashKind::Text) {
            w::notice(TR("Not sent"), TR("Invalid command. Try /help."));
            return;
        }
        if (cmd.kind == SlashKind::Local) {
            localCommand(cmd.verb, cmd.body);
            return;
        }
        const Rrc& r = shell::model().rrc;
        bool direct=cmd.kind==SlashKind::Private;
        bool action=cmd.kind==SlashKind::Emote;
        if(terminal_ && !menu && (direct || (action && top().kind==kRoom)) &&
           (!queue_.empty() || held(r) || r.sending || !r.online() || cmd.body.size()>partLimit(r,direct))) {
            if(direct && !isAddress(canonical(cmd.target))) {
                startQuery(cmd.target,cmd.body);return;
            }
            if(!queueText(cmd.body,r,direct?"/msg "+cmd.target+" ":"/me ")) {
                shell::toast(TR("Not sent"),TR("Too long"));return;
            }
            clearEditor();updateRoomStatus();return;
        }
        if (!readyToSend(r, (direct || action)?cmd.body:txt)) return;
        if (r.command_pending) {
            w::notice(TR("Wait a moment"), TR("Waiting for a reply..."));
            return;
        }
        after_reply_ = lastReply(r);
        // Keep only the verb. Arguments can contain keys or private text.
        request_name_ = "/" + cmd.verb;
        if (cmd.kind == SlashKind::Who || cmd.kind == SlashKind::Topic)
            request_name_ += " #" + (cmd.room.empty() ? room_ : cmd.room);
        shell::backend().rrcSend(txt);
        if (!menu) clearEditor();
        if (terminal_ && !menu && cmd.kind == SlashKind::Join) {
            if(top().kind==kHome) push(kRoom); else replace(kRoom);
            query_.clear(); cleared_=0; jumping_=false;
            room_=cmd.room;
            return;
        }
        if (terminal_ && !menu && cmd.kind == SlashKind::Leave && cmd.room == room_) {
            onBack();
            return;
        }
        if (cmd.kind == SlashKind::Private && !query_.empty() && (cmd.target == query_ || cmd.target==view_[draftKey()].peer)) return;
        if (cmd.kind != SlashKind::Emote) {
            if (menu) replace(kReplies);
            else push(kReplies);
        }
    }

    bool readyToSend(const Rrc& r, const std::string& txt) const {
        if (!r.online()) {
            w::notice(TR("Not sent"), std::string("Hub ") + phaseText(r.phase));
            return false;
        }
        if (r.sending) {
            w::notice(TR("Wait a moment"), TR("The previous message is still on its way"));
            return false;
        }
        if (txt.size() > r.body_limit) {
            w::notice(TR("Too long"), TR("This hub takes ") + std::to_string(r.body_limit) + TR(" bytes per message"));
            return false;
        }
        return true;
    }

    void send() {
        if (top().kind != kRoom || !compose_) return;
        std::string txt = lv_textarea_get_text(compose_);
        const auto end = txt.find_last_not_of(" \r\n\t");
        if (end == std::string::npos) return;
        txt.resize(end + 1);
        const auto start = txt.find_first_not_of(" \r\n\t");
        if (txt[start] == '/') {
            submitCommand(txt.substr(start));
            return;
        }
        const auto& r = shell::model().rrc;
        if(terminal_) txt.erase(0,start);
        if (!query_.empty()) {
            auto& state=view_[draftKey()];
            submitCommand("/msg " + (state.peer.empty()?query_:state.peer) + " " + txt);
            return;
        }
        const RrcRoom* rm = r.room(room_);
        if (terminal_ && rm && rm->state == RrcRoomState::Joined &&
            (!queue_.empty() || r.sending || held(r) || txt.size() > partLimit(r) || !r.online())) {
            if (!queueText(txt,r)) { shell::toast(TR("Not sent"),TR("Too long")); return; }
            clearEditor();
            updateRoomStatus();
            return;
        }
        if (!readyToSend(r, txt)) return;
        if (!rm || rm->state != RrcRoomState::Joined) {
            const std::string name = room_;
            w::confirm(TR("Join #") + name + "?", TR("You need to be in the room to write in it."), TR("Join"),
                       [name] { shell::backend().rrcJoin(name, true); });
            return;
        }
        // The completion belongs to this post even after navigating away.
        // It must never touch a widget or send the text automatically.
        if (draftAddress_.empty() || draftAddress_ != draftAddress() ||
            !shell::backend().rrcQueuedText(r.hub, room_, txt, [key = recoveryKey_, txt] {
                auto& saved = shell::model().rrc.drafts[key];
                if (saved.empty()) saved = txt;
                else if (saved != txt) saved += "\n" + txt;
            })) {
            w::notice(TR("Not sent"), TR("Busy; try again"));
            return;
        }
        clearEditor();
        updateRoomStatus();
    }

    void buildDirectory(lv_obj_t* pg) {
        const Rrc& r = shell::model().rrc;
        w::header(pg, TR("All rooms"), TR("Refresh"), [] { shell::backend().rrcDirectory(); });
        body_ = w::scrollBody(pg);
        if (!r.online()) {
            w::label(body_, std::string("Hub ") + phaseText(r.phase) + ".", theme::kFontSmall);
            return;
        }
        w::row(body_, TR("Join a room by name"), "", LV_SYMBOL_PLUS, [this] { push(kJoin); });
        if (r.directory_pending) w::label(body_, TR("Asking the hub..."), theme::kFontSmall);
        for (const auto& t : r.directory) {
            const std::string name = t.name;
            const RrcRoom* mine = r.room(name);
            const bool joined = mine && mine->state == RrcRoomState::Joined;
            w::iconRow(body_, 0, "#" + name, t.topic, joined ? LV_SYMBOL_OK : LV_SYMBOL_PLUS, [this, name, joined] {
                if (!joined) shell::backend().rrcJoin(name, true);
                openRoom(name);
            }, mine ? mine->unread : 0);
        }
        if (r.directory.empty() && !r.directory_pending)
            w::label(body_, TR("The hub has not listed its rooms. Tap Refresh, or join one by name."), theme::kFontSmall);
    }

    void buildJoin(lv_obj_t* pg) {
        w::header(pg, TR("Join a room"), TR("Join"), [this] { joinTyped(); });
        body_ = w::scrollBody(pg);
        lv_obj_set_style_pad_hor(body_, 4, 0);
        w::section(body_, TR("Room name"));
        join_name_ = w::textarea(body_, TR("e.g. hut"), true);
        lv_textarea_set_max_length(join_name_, 64);
        lv_textarea_set_text(join_name_, join_draft_.c_str());
        w::label(body_, TR("Rooms are created by the hub. A room the hub does not know may be created when you join."),
                 theme::kFontSmall);
        lv_group_focus_obj(join_name_);
    }

    void joinTyped() {
        if (top().kind != kJoin || !join_name_) return;
        std::string name = lv_textarea_get_text(join_name_);
        while (!name.empty() && name.back() == ' ') name.pop_back();
        size_t start = 0;
        while (start < name.size() && (name[start] == ' ' || name[start] == '#')) ++start;
        name = name.substr(start);
        if (name.empty()) { shell::toast(TR("Room name"), TR("Enter a room name.")); return; }
        shell::backend().rrcJoin(name, true);
        room_ = name;
        replace(kRoom);
    }

    void buildHub(lv_obj_t* pg) {
        const Rrc& r = shell::model().rrc;
        w::header(pg, "Hub", r.phase != RrcPhase::Off ? TR("Disconnect") : nullptr, [] {
            w::confirm(TR("Disconnect?"), TR("Disconnect and stop restoring this hub and its rooms on restart?"),
                       TR("Disconnect"), [] { shell::backend().rrcConnect(""); });
        });
        body_ = w::scrollBody(pg);
        if (r.phase != RrcPhase::Off) {
            std::string state = std::string(phaseText(r.phase));
            if (!r.notice.empty()) state += std::string(" · ") + TR(r.notice.c_str());
            w::row(body_, hubTitle(r), state, "", {});
        }
        lv_obj_set_style_pad_hor(body_, 2, 0);
        w::section(body_, TR("Nickname"));
        lv_obj_t* row = lv_obj_create(body_);
        lv_obj_remove_style_all(row);
        lv_obj_set_size(row, LV_PCT(100), LV_SIZE_CONTENT);
        lv_obj_set_flex_flow(row, LV_FLEX_FLOW_ROW);
        lv_obj_set_style_pad_hor(row, 2, 0);
        lv_obj_set_style_pad_column(row, 4, 0);
        lv_obj_clear_flag(row, LV_OBJ_FLAG_SCROLLABLE);
        nick_ = w::textarea(row, TR("Nickname"), true);
        lv_textarea_set_max_length(nick_, 32);

        if (!nick_editing_) nick_draft_ = shell::model().settings.rrc_name;
        nick_editing_ = true;
        lv_textarea_set_text(nick_, nick_draft_.c_str());
        lv_obj_set_flex_grow(nick_, 1);
        lv_obj_set_width(nick_, 10);
        w::button(row, TR("Set"), [this] { saveNick(); });
        w::row(body_, TR("Available hubs"), TR("Connect, save or forget a hub"), LV_SYMBOL_RIGHT,
               [this] { push(kHubs); });
        lv_group_focus_obj(nick_);
    }

    void buildAddress(lv_obj_t* pg) {
        w::header(pg, TR("RRC hub address"), TR("Connect"), [this] { connectTyped(); });
        body_ = w::scrollBody(pg);
        lv_obj_set_style_pad_all(body_, 6, 0);
        address_ = w::textarea(body_, TR("32 hex digits"), true);
        lv_textarea_set_max_length(address_, 32);
        const auto& m = shell::model();
        std::string destination = m.settings.rrc_hub;
        // A single-hub profile may omit the USB setting.
        if (destination.empty()) {
            for (const auto& hub : m.rrc.hubs) if (hub.saved) {
                if (!destination.empty()) { destination.clear(); break; }
                destination = hub.address;
            }
        }
        lv_textarea_set_text(address_, destination.c_str());
        lv_textarea_set_accepted_chars(address_, "0123456789abcdefABCDEF");
        w::label(body_, TR("Use the RRC service destination from Cairn or the hub operator, not the TCP transport address."), theme::kFontSmall);
        lv_group_focus_obj(address_);
    }

    void connectTyped() {
        if (!address_) return;
        std::string hex = lv_textarea_get_text(address_);
        if (hex.size() != 32 || hex.find_first_not_of('0') == std::string::npos || hex.find_first_not_of("0123456789abcdefABCDEF") != std::string::npos) {
            shell::toast(TR("Invalid address"), TR("Enter exactly 32 hexadecimal characters."));
            return;
        }
        for (char& c : hex) if (c >= 'A' && c <= 'F') c = char(c - 'A' + 'a');
        shell::backend().rrcConnect(hex);
        reset(kHome);
    }

    void saveNick() {
        if (!nick_) return;
        const std::string raw=lv_textarea_get_text(nick_);
        auto n=usbconfig::rrcNick(raw,shell::model().rrc.nickname_limit);
        if (!raw.empty() && n.empty()) {
            shell::toast(TR("Nickname"), TR("Check the entered value"));
            return;
        }
        shell::backend().rrcNickname(n);
        shell::toast(TR("Nickname"), shell::model().settings.nameFor(n));
    }

    struct RenderedRow {
        lv_obj_t* object;
        uint32_t id;
        bool unread, complete;
    };
    std::vector<RenderedRow> rows_;
    uint32_t candidate_ = 0, candidate_since_ = 0, acknowledged_ = 0;
    lv_coord_t candidate_y_ = 0;
    std::string room_, full_status_, request_name_, error_;
    uint32_t last_reply_ = 0, after_reply_ = 0;
    bool pending_ = false;
    std::string nick_draft_, join_draft_;
    bool nick_editing_ = false;
    lv_obj_t* compose_ = nullptr;
    bool jumping_ = false;
    lv_obj_t* latest_ = nullptr;
    lv_obj_t* lines_ = nullptr;
    lv_obj_t* position_ = nullptr;
    lv_coord_t position_height_ = 0, position_offset_ = 0;
    bool bottom_ = false;
    unsigned position_ticks_ = 0;
    lv_obj_t* status_ = nullptr;
    lv_obj_t* join_name_ = nullptr;
    lv_obj_t* nick_ = nullptr;
    lv_obj_t* address_ = nullptr;
};

}

App* makeRooms(bool terminal) { return new Rooms(terminal); }

}
