#include "../I18n.h"
#include "../ChatDrafts.h"
#include "../Shell.h"
#include "../Theme.h"
#include "../Widgets.h"
#include "Apps.h"
#include <algorithm>
#include <cstdio>

namespace jacce::ui::apps {
namespace {
using NameField = std::string model::Settings::*;

[[gnu::noinline]] lv_obj_t* nameInput(lv_obj_t* body, NameField member) {
 auto* field=w::textarea(body,TR("Name override"),true);
 lv_textarea_set_max_length(field,16);
 lv_textarea_set_text(field,(shell::model().settings.*member).c_str());
 w::label(body,TR("Leave blank to use the device name."));
 return field;
}

[[gnu::noinline]] void saveName(PagedApp* owner, lv_obj_t* field, NameField member) {
 std::string value=lv_textarea_get_text(field);
 if(!usbconfig::name(value)){
  shell::toast(TR("Invalid name"),TR("Use up to 16 characters."));
  return;
 }
 shell::model().settings.*member=value;
 shell::settingsChanged();
 owner->onBack(); // Overriding the discovery radio restarts the scan.
}

// Bind the setting at compile time so the callback still fits two pointers.
template<NameField Member>
void nameEditor(lv_obj_t* body, PagedApp* owner) {
 auto* field=nameInput(body,Member);
 w::button(w::buttonRow(body),TR("Save"),[owner,field]{saveName(owner,field,Member);});
}

class LoraApps final: public PagedApp {
public:
 const char* id() const override{return "lora";}
 const char* name() const override{return "LoRa";}
 const char* icon() const override{return LV_SYMBOL_WIFI;}
 char shortcut() const override{return 'r';}
 uint32_t badge() const override {
  const auto& m = shell::model();
  return m.unread(model::Kind::Lxmf) + m.rrc.unreadTotal();
 }
 void onChange(const Change& c) override {
  if (!isOpen() || top().kind != 0) return;
  if (c.what == Change::Rrc || c.what == Change::RrcLines ||
      c.what == Change::Message || c.what == Change::Conversations) {
   const auto& m = shell::model();
   if (direct_ != m.unread(model::Kind::Lxmf) || rooms_ != m.rrc.unreadTotal()) invalidate();
  }
 }
private:
 uint32_t direct_ = 0, rooms_ = 0;
protected:
 void build(lv_obj_t* root,const Page& page)override{
  auto* pg=w::page(root);w::header(pg,page.kind==1?TR("LXMF name"):"LoRa");body_=w::scrollBody(pg);
  if(page.kind==1){nameEditor<&model::Settings::lxmf_name>(body_,this);return;}

  direct_ = shell::model().unread(model::Kind::Lxmf);
  rooms_ = shell::model().rrc.unreadTotal();
  w::iconRow(body_,0xE118,TR("LXMF Direct"),TR("Private messages"),LV_SYMBOL_RIGHT,[]{shell::openApp("lxmf");}, direct_);
  w::iconRow(body_,0xE119,TR("RRC Chat"),TR("Chat rooms"),LV_SYMBOL_RIGHT,[]{shell::openApp("rrc");}, rooms_);
  w::section(body_,TR("Device & controls"));
  w::iconRow(body_,0xE11A,TR("LXMF node"),TR("Announce and network status"),LV_SYMBOL_RIGHT,[]{shell::openApp("mesh");});
  w::row(body_,TR("LXMF name"),shell::model().settings.nameFor(shell::model().settings.lxmf_name),LV_SYMBOL_RIGHT,[this]{push(1);});
 }
};
// Both local radios keep a bounded, session-local transcript. Track only
// the ids still present in it, without retaining a second copy of the text.
class LiveChat {
    struct Item {
        uint32_t id;
        lv_obj_t* start;
        lv_obj_t* text;
    };
    std::vector<Item> items_;
    std::vector<uint32_t> seen_;
    lv_obj_t* latest_ = nullptr;
    lv_obj_t* next_ = nullptr;
    bool follow_ = true, jump_ = false, painted_ = false;

    bool unread(uint32_t id) const {
        return id && std::find(seen_.begin(), seen_.end(), id) == seen_.end();
    }

    void updateButton() {
        unsigned n = 0;
        for (const auto& item : items_) n += unread(item.id);
        if (!n) {
            lv_obj_add_flag(next_, LV_OBJ_FLAG_HIDDEN);
            return;
        }
        lv_obj_clear_flag(next_, LV_OBJ_FLAG_HIDDEN);
        lv_label_set_text(lv_obj_get_child(next_, 0), (std::string(TR("Unread")) + " " + std::to_string(n)).c_str());
    }

    void jump(lv_obj_t* body) {
        lv_obj_update_layout(body);
        const int offset = lv_obj_get_scroll_y(body);
        int target = offset + lv_obj_get_scroll_bottom(body);
        for (const auto& item : items_) {
            if (!unread(item.id)) continue;
            lv_area_t view, start, end;
            lv_obj_get_content_coords(body, &view);
            lv_obj_get_coords(item.start, &start);
            lv_obj_get_coords(item.text, &end);
            const int top = offset + start.y1 - view.y1;
            const int bottom = offset + end.y2 + 1 - view.y1;
            // A long message may need a second tap to reveal its last line.
            target = offset == top ? bottom - lv_obj_get_content_height(body) : top;
            if (top >= offset && bottom <= offset + lv_obj_get_content_height(body)) return;
            break;
        }
        lv_obj_scroll_to_y(body, target > 0 ? target : 0, LV_ANIM_OFF);
    }

public:
    uint32_t badge(const bt::Snapshot& state) const {
        if (state.phase != bt::Phase::Connected) return 0;
        uint32_t n = state.fileReady && unread(state.fileIncoming);
        for (const auto& line : state.lines) n += unread(line.incoming);
        return n;
    }

    void resume() { follow_ = true; }
    void beforeRefresh(lv_obj_t* body) {
        if (next_ && body && lv_obj_get_scroll_bottom(body) <= 4) follow_ = true;
    }
    void begin(bool active) {
        items_.clear();
        next_ = nullptr;
        painted_ = false;
        jump_ = false;
        if (!active) {
            seen_.clear();
            follow_ = true;
        }
    }
    void file(lv_obj_t* row, uint32_t id) {
        if (id) items_.push_back({id, row, row});
    }
    void line(lv_obj_t* body, const std::string& sender, const std::string& text, uint32_t id) {
        auto* name = w::label(body, sender, theme::kFontSmall);
        lv_obj_set_style_pad_top(name, 5, 0);
        auto* content = w::label(body, text, theme::kFontBody);
        lv_obj_set_style_border_side(content, LV_BORDER_SIDE_BOTTOM, 0);
        lv_obj_set_style_border_width(content, 1, 0);
        lv_obj_set_style_border_color(content, theme::ink(), 0);
        lv_obj_set_style_pad_bottom(content, 5, 0);
        if (id) items_.push_back({id, name, content});
    }
    void finish(lv_obj_t* body, lv_obj_t* controls) {
        seen_.erase(std::remove_if(seen_.begin(), seen_.end(), [this](uint32_t id) {
            return std::none_of(items_.begin(), items_.end(), [id](const Item& i) { return i.id == id; });
        }), seen_.end());
        latest_ = w::latestButton(controls, [body] { w::scrollEnd(body); });
        next_ = w::button(controls, "", [this, body] { jump(body); });
        lv_obj_set_style_text_font(next_, theme::kFontSmall, 0);
        updateButton();
        w::on(body, LV_EVENT_DRAW_POST_END, [this] { painted_ = true; });
        jump_ = follow_;
        follow_ = false;
    }
    void tick(lv_obj_t* body) {
        if (!next_ || !body || !shell::canReadMessages()) return;
        w::showLatest(latest_, body);
        if (jump_) {
            jump_ = false;
            painted_ = false;
            jump(body);
            lv_obj_invalidate(body);
        }
        if (!painted_) return;
        painted_ = false;
        lv_area_t view;
        lv_obj_get_coords(body, &view);
        const auto count = seen_.size();
        for (const auto& item : items_) {
            if (!unread(item.id)) continue;
            lv_area_t area;
            lv_obj_get_coords(item.text, &area);
            if (area.y2 <= view.y2 && area.y2 - view.y1 >= lv_font_get_line_height(theme::kFontSmall))
                seen_.push_back(item.id);
        }
        if (seen_.size() != count) updateButton();
    }
};

class Nearby final:public PagedApp {
 LiveChat chat_;
 uint32_t revision_=~0u;std::string draft_,draftKey_;
 chatdraft::Snapshot snapshot_;
 void keepDraft(){snapshot_.keep(shell::model(),draftKey_,draft_);}
 void start(){auto& s=shell::model().settings;if(s.radio_silence||!s.bluetooth_on)return;shell::backend().btSession(true);}
public:
 const char* id()const override{return "btchat";}
 const char* name()const override{return TR("BT Chat");}
 const char* icon()const override{return LV_SYMBOL_BLUETOOTH;}
 char shortcut()const override{return 'b';}
 uint32_t badge()const override{
  return shell::backend().btPhase()==bt::Phase::Connected?chat_.badge(shell::backend().btSnapshot()):0;
 }
 void onStart(lv_obj_t* root)override{PagedApp::onStart(root);shell::defer([this]{if(isOpen())start();});}
 void onPause()override{shell::backend().btBackground();}
 void onResume()override{chat_.resume();if(isOpen())start();PagedApp::onResume();}
 void onStop()override{keepDraft();shell::backend().btBackground();PagedApp::onStop();}
 void tick(uint32_t now)override{auto s=shell::backend().btSnapshot();if(top().kind!=1&&revision_!=s.revision&&!w::modalOpen()){
   if(top().kind==2&&(s.phase==bt::Phase::Pairing||s.phase==bt::Phase::Connecting||s.phase==bt::Phase::Connected))
    PagedApp::onBack();
   chat_.beforeRefresh(body_);
   revision_=s.revision;invalidate();
  }PagedApp::tick(now);chat_.tick(body_);}
 bool onBack()override{if(top().kind==2)return PagedApp::onBack();if(top().kind==1){auto r=PagedApp::onBack();start();return r;}auto s=shell::backend().btSnapshot();if(s.phase==bt::Phase::Connected||s.phase==bt::Phase::Pairing||s.phase==bt::Phase::Connecting){keepDraft();shell::backend().btDisconnect();draft_.clear();return true;}return false;}
protected:
 void build(lv_obj_t* root,const Page& page)override{
  auto s=shell::backend().btSnapshot();auto* pg=w::page(root);
  revision_=s.revision;
  chat_.begin(s.phase==bt::Phase::Connected);
  const auto peer=s.phase==bt::Phase::Connected?chatdraft::key('2',s.peer.empty()?"BT Chat":s.peer):std::string();
  if(peer!=draftKey_){keepDraft();draft_.clear();draftKey_=peer;}
  else snapshot_.resume(shell::model(),draft_);
  const bool canRename=s.phase==bt::Phase::Off||s.phase==bt::Phase::Discovering;
  w::header(pg,page.kind==2?TR("Advanced"):page.kind==1?TR("Name"):TR("BT Chat"),page.kind==0&&canRename?TR("Name"):nullptr,[this]{shell::backend().btBackground();push(1);});body_=w::scrollBody(pg);
  if(page.kind==1){nameEditor<&model::Settings::bt_name>(body_,this);return;}
  if(shell::model().settings.radio_silence){w::label(body_,TR("Radio silence is active."));return;}
  if(page.kind==2){
   w::section(body_,TR("Paired devices"));
   if(s.bonds.empty())w::label(body_,TR("No paired devices"),theme::kFontSmall);
   for(const auto& p:s.bonds)
    w::row(body_,p.name.empty()?p.id:p.name,p.name.empty()?"":p.id,TR("Forget"),[k=p.id]{
     w::confirm(TR("Forget device?"),k,TR("Forget"),[k]{shell::backend().btForget(k);});
    });
   return;
  }
  if(s.phase==bt::Phase::Connected){
   w::row(body_,TR("Connected securely"),s.peer,TR("Disconnect"),[]{shell::backend().btDisconnect();});
   if(s.fileReady){chat_.file(w::row(body_,s.fileName,std::to_string(s.fileSize)+" B","",{}),s.fileIncoming);auto* actions=w::buttonRow(body_);w::button(actions,TR("Discard"),[]{shell::backend().btDiscardFile();});w::button(actions,TR("Save to SD"),[]{if(!shell::backend().btSaveFile())shell::toast(TR("Cannot save file"),TR("Check SD card or existing filename."));else shell::toast(TR("Saved to microSD"),"");});}
   if(s.fileSending)w::label(body_,TR("Sending file…"),theme::kFontSmall);
   else w::button(w::buttonRow(body_),TR("Send file"),[]{auto files=shell::backend().btFiles();if(files.empty()){shell::toast(TR("No files"),TR("Put a file up to 4 KB in /jacce/bt-outbox."));return;}std::vector<std::pair<std::string,w::Fn>> choices;for(auto& file:files)choices.emplace_back(file,[file]{if(!shell::backend().btSendFile(file))shell::toast(TR("Try again"),TR("File or link unavailable."));});w::choose(TR("Send file"),choices);});
   if(s.lines.empty()&&!s.fileReady)w::label(body_,TR("No messages yet."),theme::kFontSmall);
   for(const auto& line:s.lines)chat_.line(body_,line.outgoing?TR("You"):TR("Peer"),line.text,line.incoming);
   auto* entry=w::textarea(pg,TR("Message"),false);lv_obj_set_height(entry,49);lv_textarea_set_max_length(entry,s.maxText);lv_textarea_set_text(entry,draft_.c_str());
   w::on(entry,LV_EVENT_VALUE_CHANGED,[this,entry]{draft_=lv_textarea_get_text(entry);});
   auto* controls=w::buttonRow(pg);
   w::button(controls,TR("Send"),[this,entry]{if(shell::backend().btSend(lv_textarea_get_text(entry))){draft_.clear();lv_textarea_set_text(entry,"");chat_.resume();}else shell::toast(TR("Try again"),TR("Message too long or link busy."));},true);
   chat_.finish(body_,controls);return;
  }
  if(s.phase==bt::Phase::Pairing&&s.compare>=0){
   char code[8];std::snprintf(code,sizeof code,"%06lu",static_cast<unsigned long>(s.compare%1000000));
   w::label(body_,TR("Verify the same code on both devices."));w::label(body_,code,theme::kFontTitle);
   auto* r=w::buttonRow(body_);w::button(r,TR("Reject"),[]{shell::backend().btConfirm(false);});w::button(r,TR("Pair"),[]{shell::backend().btConfirm(true);},true);return;
  }
  if(s.phase==bt::Phase::Connecting||s.phase==bt::Phase::Pairing){w::label(body_,TR("Connecting securely…"));w::button(w::buttonRow(body_),TR("Cancel"),[]{shell::backend().btDisconnect();});return;}
  if(s.phase==bt::Phase::Error){w::label(body_,TR("Bluetooth unavailable"));if(s.failure==1||s.failure==3){shell::memoryPressure();w::button(w::buttonRow(body_),TR("Task manager"),[]{shell::defer(shell::taskManager);});}else if(s.failure==2)w::label(body_,TR("Bluetooth stack initialization failed"));else if(s.failure==4)w::label(body_,TR("Bluetooth address initialization failed"));else if(s.failure==5)w::label(body_,TR("Bluetooth controller reset"));else if(s.failure==6)w::label(body_,TR("Bluetooth recovery marker could not be saved"));else if(s.failure==7)w::label(body_,TR("Memory integrity check failed"));if(s.errorCode)w::label(body_,"BLE "+std::to_string(s.errorCode));if(s.quarantined||s.recoverable){if(s.quarantined)w::label(body_,TR("An earlier Bluetooth session ended unexpectedly."));w::button(w::buttonRow(body_),TR("Restart device"),[]{w::confirm(TR("Restart device"),TR("Prepare Bluetooth before starting other services?"),TR("Restart device"),[]{if(shell::backend().btRetry())shell::backend().restart();else w::notice(TR("Unavailable"),TR("Restart the device before retrying."));});});}else w::label(body_,TR("Restart the device before retrying."));return;}
  if(s.phase==bt::Phase::Off){w::button(w::buttonRow(body_),TR("Start discovery"),[this]{shell::defer([this]{if(!isOpen())return;shell::model().settings.bluetooth_on=true;shell::settingsChanged();start();});});return;}
  if(s.phase==bt::Phase::Starting){w::label(body_,TR("Starting Bluetooth…"));return;}
  w::row(body_,TR("Stop discovery"),"",LV_SYMBOL_STOP,[this]{
   if(shell::backend().btSnapshot().phase==bt::Phase::Discovering)
    shell::backend().btSession(false);
   invalidate();
  });
  if(!s.bonds.empty())
   w::row(body_,TR("Advanced"),TR("Paired devices"),LV_SYMBOL_RIGHT,[this]{push(2);});
  w::section(body_,TR("Nearby jacceOS devices"));
  if(s.nearby.empty())w::label(body_,TR("Searching…"),theme::kFontSmall);if(s.errorCode)w::label(body_,"BLE "+std::to_string(s.errorCode),theme::kFontSmall);
  for(auto& p:s.nearby)w::row(body_,p.name,p.id,std::to_string(p.rssi)+" dBm",[k=p.id]{shell::backend().btConnect(k);});

 }
};
class EspNow final:public PagedApp {
 LiveChat chat_;
 uint32_t rev=~0u;std::string draft;
 chatdraft::Snapshot snapshot_;
 bool hadWifi_=false;
public:
 const char* id()const override{return "espnow";}
 const char* name()const override{return "ESP-NOW";}
 const char* icon()const override{return LV_SYMBOL_WIFI;}
 char shortcut()const override{return 'e';}
 void onStop()override{snapshot_.keep(shell::model(),"3 ESP-NOW",draft);PagedApp::onStop();}

 void onResume()override{invalidate();}
 void onChange(const Change& c) override {
  if(c.what==Change::Settings&&isOpen()&&top().kind==0&&hadWifi_!=shell::model().settings.wifiOn())
   invalidate();
 }
 void tick(uint32_t now)override{
  auto s=shell::backend().espNowSnapshot();
  if(top().kind==0&&s.revision!=rev&&!w::modalOpen()){
   chat_.beforeRefresh(body_);rev=s.revision;invalidate();
  }
  PagedApp::tick(now);chat_.tick(body_);
 }
protected:
 void build(lv_obj_t* root,const Page& p)override{
  auto* pg=w::page(root);auto state=shell::backend().espNowSnapshot();
  rev=state.revision;chat_.begin(state.active);
  if(!state.active){snapshot_.keep(shell::model(),"3 ESP-NOW",draft);draft.clear();}
  else snapshot_.resume(shell::model(),draft);
  w::header(pg,p.kind==1?TR("Name"):"ESP-NOW",p.kind==0&&!state.active?TR("Name"):nullptr,[this]{push(1);});body_=w::scrollBody(pg);
  auto& cfg=shell::model().settings;
  hadWifi_=cfg.wifiOn();
  if(p.kind==1){nameEditor<&model::Settings::espnow_name>(body_,this);return;}
  if(cfg.radio_silence){w::label(body_,TR("Radio silence is active."));return;}
  if(!cfg.wifiOn()){w::label(body_,TR("Enable Wi-Fi to use ESP-NOW."));w::button(w::buttonRow(body_),TR("Enable Wi-Fi"),[this]{shell::model().settings.wifi_on=true;shell::settingsChanged();invalidate();});return;}
  if(!state.active){
   w::label(body_,TR("Enter the same random room key on both devices. No Internet required."));
   auto* f=w::textarea(body_,TR("32 hex digits"),true);lv_textarea_set_max_length(f,32);lv_textarea_set_accepted_chars(f,"0123456789abcdefABCDEF");lv_textarea_set_password_mode(f,true);lv_textarea_set_password_show_time(f,0);
   w::button(w::buttonRow(body_),TR("Join"),[this,f]{auto key=std::string(lv_textarea_get_text(f));bool ok=shell::backend().espNowStart(key);std::fill(key.begin(),key.end(),0);lv_textarea_set_text(f,"");if(!ok)shell::toast(TR("Cannot join room"),TR("Check the key and Wi-Fi radio."));invalidate();},true);return;
  }
  w::row(body_,TR("Encrypted room"),TR("Channel ")+std::to_string(state.channel),TR("Leave"),[this]{snapshot_.keep(shell::model(),"3 ESP-NOW",draft);shell::backend().espNowStop();draft.clear();invalidate();});
  if(state.lines.empty())w::label(body_,TR("No messages yet."),theme::kFontSmall);
  for(const auto& line:state.lines)chat_.line(body_,line.outgoing?TR("You"):line.name,line.text,line.incoming);
  auto* f=w::textarea(pg,TR("Message"),false);lv_obj_set_height(f,49);lv_textarea_set_max_length(f,espchat::LimitText);lv_textarea_set_text(f,draft.c_str());w::on(f,LV_EVENT_VALUE_CHANGED,[this,f]{draft=lv_textarea_get_text(f);});
  auto* controls=w::buttonRow(pg);
  w::button(controls,TR("Send"),[this,f]{if(shell::backend().espNowSend(lv_textarea_get_text(f))){draft.clear();chat_.resume();invalidate();}else shell::toast(TR("Try again"),TR("Message not sent."));},true);
  chat_.finish(body_,controls);
 }
};
}
App* makeEspNow(){return new EspNow();}
App* makeLoraApps(){return new LoraApps();}
App* makeNearby(){return new Nearby();}
}
