#pragma once
#include "../I18n.h"
#include "../Shell.h"
#include "../Widgets.h"
#include "../Theme.h"
#include "../Text.h"
namespace jacce::ui::apps {
struct CallArchive {
 using Act=calls::Action;
 std::vector<std::string> marks;
 std::string exporting,detail;
 bool recover=false,authenticated=false,working=false,playing=false,failed=false,select=false;
 unsigned offset=0;
 w::Fn redraw;
 void close(){
  if(shell::backend().callStatus().playing)shell::backend().utilityStop(0);
  authenticated=working=playing=select=failed=false;offset=0;
  exporting.clear();detail.clear();marks.clear();redraw={};
 }
 void dispatch(Act a,const std::vector<std::string>& ids={}){
  if(!authenticated||!shell::ownerUnlocked())return;
  failed=!shell::backend().callArchive(a,ids);
  working=!failed;redraw();
 }
 void tick(){
  if(!redraw)return;
  auto s=shell::backend().callStatus();
  if(!shell::ownerUnlocked()){close();return;}
  if((working&&!s.busy)||s.playing!=playing){
   working=s.busy;playing=s.playing;failed=s.failed;redraw();
  }
 }
 void erase(std::vector<std::string> ids){
  w::confirm(TR("Delete"),TR("Deleting this recording is irreversible."),TR("Delete"),[this,ids]{
   marks.clear();select=false;offset=0;detail.clear();dispatch(Act::Remove,ids);
  });
 }
 void show(lv_obj_t* pg,w::Fn change){
  redraw=change;
  auto& be=shell::backend();auto s=be.callStatus();
  w::header(pg,TR("Recordings"),authenticated&&exporting.empty()?TR("Refresh"):nullptr,[this]{
   marks.clear();detail.clear();offset=0;dispatch(Act::List);
  });
  auto* body=w::scrollBody(pg);
  auto label=[body](const std::string& str){w::label(body,str,theme::kFontSmall);};
  if(!shell::ownerUnlocked()||be.passcodeState()!=PasscodeState::Enrolled){label(TR("Set a device PIN first."));return;}
  if(!shell::model().status.storage_ok){label(TR("Insert a microSD card to record voice notes."));return;}
  if(!authenticated||!exporting.empty()){
   if(!exporting.empty())label(TR("Export creates an unencrypted copy on microSD. Anyone with access to the card may read it."));
   auto* pin=w::textarea(body,"PIN",true);
   lv_textarea_set_password_mode(pin,true);
   lv_textarea_set_max_length(pin,32);
   w::button(w::buttonRow(body),TR("Unlock"),[this,pin]{
    auto& b=shell::backend();
    bool ok=shell::ownerUnlocked()&&!b.passcodeWaitMs()&&b.unlock(lv_textarea_get_text(pin));
    lv_textarea_set_text(pin,"");
    if(!ok){shell::toast("PIN",TR("Access denied"));return;}
    authenticated=true;
    if(exporting.empty())dispatch(Act::List);
    else{
     auto id=exporting;exporting.clear();redraw();
     w::confirm(TR("Export"),TR("Export creates an unencrypted copy on microSD. Anyone with access to the card may read it."),TR("Export"),[this,id]{dispatch(recover?Act::Recover:Act::Export,{id});});
    }
   });
   return;
  }
  if(s.busy||working){label(TR("Please wait..."));return;}
  if(failed)label(TR("Check storage and try again."));
  if(s.playing){
   w::button(w::buttonRow(body),s.paused?TR("Resume"):TR("Pause"),[this]{shell::backend().noteControl(0);redraw();});
   w::button(w::buttonRow(body),TR("Stop"),[]{shell::backend().utilityStop(0);});return;
  }
  auto rows=be.callItems();
  label(std::to_string(s.available>>20)+" MiB · "+TR("Available"));
  if(rows.empty()){label(TR("No recordings"));return;}
  if(!detail.empty()){
   for(auto& i:rows)if(i.id==detail){
    auto id=i.id;
    w::valueRow(body,TR("Recordings"),LV_SYMBOL_LEFT,[this]{detail.clear();redraw();});
    label(i.time>=1700000000?text::shortTime(i.time,shell::now()):TR("Unknown"));
    label(std::string(i.recovered?TR("Unknown"):i.incoming?TR("Incoming"):TR("Outgoing"))+" · "+std::to_string(i.seconds)+" s");
    label(std::to_string(i.bytes)+" B · "+(i.amr?"AMR":"WAV"));
    label(i.damaged?TR("Damaged"):!i.complete?TR("Incomplete"):i.verified?TR("Verified"):TR("Not verified"));
    if(i.complete&&!i.damaged){
     w::button(w::buttonRow(body),TR("Verify"),[this,id]{dispatch(Act::Verify,{id});});
     w::button(w::buttonRow(body),TR("Play"),[this,id]{dispatch(Act::Play,{id});});
     w::button(w::buttonRow(body),TR("Export"),[this,id]{recover=false;exporting=id;redraw();});
    }
    if(!i.complete&&!i.damaged)w::button(w::buttonRow(body),TR("Recover"),[this,id]{recover=true;exporting=id;redraw();});
    w::button(w::buttonRow(body),TR("Delete"),[this,id]{erase({id});});return;
   }
   detail.clear();
  }
  w::valueRow(body,TR("Select"),select?TR("On"):TR("Off"),[this]{select=!select;marks.clear();redraw();});
  if(select){
   if(!marks.empty())w::button(w::buttonRow(body),TR("Delete"),[this]{erase(marks);});
   w::button(w::buttonRow(body),TR("Delete all"),[this]{
    w::confirm(TR("Delete all"),TR("Delete all recordings?"),TR("Continue"),[this]{
     std::vector<std::string> ids;for(auto& i:shell::backend().callItems())ids.push_back(i.id);erase(ids);
    });
   });
  }
  if(offset>=rows.size())offset=0;
  if(offset)w::valueRow(body,TR("Previous"),"",[this]{offset-=10;redraw();});
  for(unsigned n=offset;n<rows.size()&&n<offset+10;n++){
   auto& i=rows[n];auto id=i.id;
   std::string title=i.time>=1700000000?text::shortTime(i.time,shell::now()):TR("Unknown");
   std::string sub=i.damaged?TR("Damaged"):!i.complete?TR("Incomplete"):std::to_string(i.seconds)+" s";
   for(auto& c:shell::model().contacts)if(!i.number.empty()&&calls::exact(c.phone)==i.number){
    calls::Policy p;shell::backend().callPolicy(p,false);auto* r=p.find(c.id,i.number);
    if(r&&r->authorized)sub+=" "+c.name;break;
   }
   w::row(body,title,sub,select?(std::find(marks.begin(),marks.end(),id)!=marks.end()?LV_SYMBOL_OK:"-"):LV_SYMBOL_RIGHT,[this,id]{
    if(select){auto it=std::find(marks.begin(),marks.end(),id);if(it==marks.end())marks.push_back(id);else marks.erase(it);}
    else detail=id;redraw();
   });
  }
  if(offset+10<rows.size())w::valueRow(body,TR("Next"),"",[this]{offset+=10;redraw();});
 }
};
}
