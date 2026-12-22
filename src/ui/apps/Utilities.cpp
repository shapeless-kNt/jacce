#include "Apps.h"
#include "../I18n.h"
#include "../Shell.h"
#include "../Theme.h"
#include "../Widgets.h"
#include "../UtilityCore.h"
#include "../CalendarTasks.h"
#include "../FavoriteRecord.h"
#include "../Text.h"
#include <algorithm>
#include <cstdio>
#include <ctime>
namespace jacce::ui::apps { namespace {
using namespace utility;
void failed(){shell::toast(TR("Unavailable"),TR("Check storage and try again."));}
const char* utilityErrorText(Error e){
 switch(e){
  case Error::MicrophoneOff:return TR("Microphone disabled in Privacy.");
  case Error::NoSd:return TR("Insert a microSD card to record voice notes.");
  case Error::SdFull:return TR("Not enough free space on the microSD card.");
  case Error::SdWrite:return TR("Could not write to the microSD card. Check space and card health.");
  case Error::AudioBusy:return TR("Audio is in use. End the call or other audio activity first.");
  case Error::AudioUnavailable:return TR("Audio unavailable. Check mute and audio hardware.");
  case Error::CaptureFailed:return TR("Microphone capture interrupted. Check audio hardware or microSD speed.");
  case Error::NetworkDisabled:return TR("Enable Wi-Fi or LTE data in Connections.");
  case Error::NetworkTimeout:return TR("No usable IP connection, or connection lost.");
  case Error::Busy:return TR("Device busy. Try again.");
  case Error::Dns:return TR("Cannot resolve host.");
  case Error::ProbeSocket:return TR("ICMP unavailable.");
  case Error::NoMemory:return TR("Not enough memory to start this operation.");
  default:return TR("Connection or format error");
 }
}
void utilityFailure(){w::notice(TR("Unavailable"),utilityErrorText(shell::backend().utilityError()));}
void favoriteFeedback(bool ok){
 switch(shell::backend().utilitySaveLocation()){
  case SaveLocation::Flash:if(ok)shell::toast(TR("Saved"),TR("Internal flash"));else failed();break;
  case SaveLocation::Sd:shell::toast(TR("Saved to microSD"),TR("Internal flash unavailable."));break;
  case SaveLocation::Missing:w::notice(TR("Unavailable"),TR("Insert the microSD containing the latest favorites."));break;
  case SaveLocation::Invalid:w::notice(TR("Unavailable"),TR("Invalid URL or favorites limit reached."));break;
  case SaveLocation::NoSd:w::notice(TR("Unavailable"),TR("Internal flash unavailable. Insert a microSD card."));break;
  case SaveLocation::SdFull:w::notice(TR("Unavailable"),TR("Internal flash unavailable and microSD is full."));break;
  case SaveLocation::Busy:w::notice(TR("Unavailable"),TR("Device busy. Try again."));break;
  default:w::notice(TR("Unavailable"),TR("Could not write to internal flash or microSD. Check storage."));break;
 }
}
std::string extension(const std::string& path) {
 const auto dot = path.rfind('.');
 if(dot == std::string::npos) return {};
 auto ext = path.substr(dot);
 for(auto& c : ext) c = char(std::tolower(static_cast<unsigned char>(c)));
 return ext;
}

void pageButtons(lv_obj_t* body, w::Fn previous, w::Fn next) {
 if(!previous && !next) return;
 auto* controls = w::buttonRow(body);
 auto add = [controls](const std::string& title, w::Fn fn) {
  if(!fn) return;
  auto* button = w::button(controls,title,std::move(fn));
  lv_obj_set_style_pad_hor(button,5,0);
  lv_obj_set_style_text_font(button,theme::kFontStatus,0);
 };
 add(std::string(LV_SYMBOL_LEFT " ") + TR("Previous"),std::move(previous));
 add(std::string(TR("Next")) + " " LV_SYMBOL_RIGHT,std::move(next));
}

// The storage backend enumerates at most 24 entries, before filtering by format.
void directoryPages(lv_obj_t* body, unsigned offset, size_t count, std::function<void(unsigned)> go) {
 w::Fn previous, next;
 if(offset) previous = [offset,go]{go(offset >= 24 ? offset - 24 : 0);};
 if(count == 24) next = [offset,go]{go(offset + 24);};
 pageButtons(body,std::move(previous),std::move(next));
}

class AlarmApp final:public PagedApp{
 alarm::Entry draft;unsigned index=0,offset=0;std::string hour,minute,folder="/";
 const char* toneName(unsigned n)const{return n==1?TR("Daybreak"):n==2?TR("Signal"):TR("Morning");}
 void edit(unsigned n){index=n;draft=shell::backend().alarmBook.entries[n];if(!draft.used){draft={};draft.used=draft.enabled=1;}hour=draft.clock().substr(0,2);minute=draft.clock().substr(3);push(1);}
 void save(){
  auto number=[](const std::string& t,unsigned max){if(t.empty()||t.size()>2)return -1;for(char c:t)if(c<'0'||c>'9')return -1;int n=atoi(t.c_str());return unsigned(n)<=max?n:-1;};
  int h=number(hour,23),m=number(minute,59);if(h<0||m<0){w::notice(TR("Invalid time"),TR("Enter hours 00–23 and minutes 00–59."));return;}
  if(!alarm::validTime(shell::now())){w::notice(TR("Clock not set"),TR("Set or synchronize the clock before arming an alarm."));return;}
  draft.hour=h;draft.minute=m;if(!shell::backend().saveAlarm(index,draft)){failed();return;}PagedApp::onBack();
 }
 public:
 const char* id()const override{return "alarm";}const char* name()const override{return TR("Alarm");}const char* icon()const override{return LV_SYMBOL_BELL;}char shortcut()const override{return 'w';}
 protected:
 void build(lv_obj_t* root,const Page& p)override{
  auto* pg=w::page(root);
  const char* title=p.kind==2?TR("Audio file"):p.kind==3?TR("Ringtone"):name();
  w::header(pg,title,p.kind==1?TR("Save"):p.kind==0?TR("New"):nullptr,[this,p]{
   if(p.kind==1)save();else if(!p.kind){auto& book=shell::backend().alarmBook;for(unsigned i=0;i<alarm::slots;i++)if(!book.entries[i].used){edit(i);return;}w::notice(TR("Unavailable"),TR("Eight alarms maximum."));}
  });body_=w::scrollBody(pg);
  if(p.kind==2){
   w::label(body_,folder,theme::kFontSmall);
   if(folder!="/")w::row(body_,TR("Up one folder"),"",LV_SYMBOL_LEFT,[this]{auto pos=folder.rfind('/');folder=pos?folder.substr(0,pos):"/";offset=0;replace(2);});
   std::vector<utility::Entry> items;if(!shell::backend().userList(folder,offset,items)){w::label(body_,TR("microSD unavailable"));return;}
   bool matched=false;
   for(const auto& e:items){
    auto path=folder=="/"?"/"+e.name:folder+"/"+e.name;
    if(e.directory)w::row(body_,e.name,"",LV_SYMBOL_DIRECTORY,[this,path]{folder=path;offset=0;replace(2);});
    else if(alarm::audioPath(path))w::row(body_,e.name,"",LV_SYMBOL_AUDIO,[this,path]{
     std::memset(draft.path,0,sizeof draft.path);std::memcpy(draft.path,path.data(),path.size());PagedApp::onBack();
    });
    else continue;
    matched=true;
   }
   if(!matched)w::label(body_,TR("No matching files on this page."),theme::kFontSmall);
   directoryPages(body_,offset,items.size(),[this](unsigned start){offset=start;replace(2);});
   return;
  }
  if(p.kind==3){
   w::valueRow(body_,draft.path[0]?TR("Fallback tone"):TR("Internal tone"),toneName(draft.tone),[this]{std::vector<std::pair<std::string,w::Fn>> choices;for(unsigned i=0;i<3;i++)choices.push_back({toneName(i),[this,i]{draft.tone=i;invalidate();}});w::choose(TR("Ringtone"),choices);});
   w::row(body_,TR("Audio file"),draft.path[0]?draft.path:TR("Internal tone"),LV_SYMBOL_AUDIO,[this]{folder="/";offset=0;push(2);});
   if(draft.path[0])w::row(body_,TR("Use internal tone"),"",LV_SYMBOL_AUDIO,[this]{draft.path[0]=0;invalidate();});
   return;
  }
  if(p.kind==1){
   auto* row=w::buttonRow(body_);auto timeField=[&](const char* title,std::string& val){auto* c=lv_obj_create(row);lv_obj_remove_style_all(c);lv_obj_set_size(c,102,64);lv_obj_set_flex_flow(c,LV_FLEX_FLOW_COLUMN);lv_obj_clear_flag(c,LV_OBJ_FLAG_SCROLLABLE);w::label(c,title,theme::kFontSmall);auto* f=w::textarea(c,"",true);lv_obj_set_width(f,96);lv_textarea_set_accepted_chars(f,"0123456789");lv_textarea_set_max_length(f,2);lv_textarea_set_text(f,val.c_str());auto* target=&val;w::on(f,LV_EVENT_VALUE_CHANGED,[f,target]{*target=lv_textarea_get_text(f);});};
   timeField(TR("Hour"),hour);timeField(TR("Minute"),minute);
   w::valueRow(body_,TR("Alarm enabled"),draft.enabled?TR("On"):TR("Off"),[this]{draft.enabled=!draft.enabled;invalidate();});
   w::valueRow(body_,TR("Repeat"),draft.daily?TR("Every day"):TR("Once"),[this]{draft.daily=!draft.daily;invalidate();});
   w::row(body_,TR("Ringtone"),draft.path[0]?draft.path:toneName(draft.tone),LV_SYMBOL_RIGHT,[this]{push(3);});
   w::label(body_,TR("Alarms ring in Lock and Sleep, even when muted."),theme::kFontSmall);
   if(shell::backend().alarmBook.entries[index].used)w::button(w::buttonRow(body_),TR("Delete"),[this]{w::confirm(TR("Delete alarm"),TR("Remove this alarm?"),TR("Delete"),[this]{if(!shell::backend().eraseAlarm(index)){failed();return;}PagedApp::onBack();});});
   return;
  }
  const auto& b=shell::backend().alarmBook;bool any=false;
  for(unsigned i=0;i<alarm::slots;i++){auto& e=b.entries[i];if(!e.used)continue;any=true;w::row(body_,e.clock(),e.snooze?TR("Snoozed"):!e.enabled?TR("Off"):e.daily?TR("Every day"):TR("Once"),LV_SYMBOL_RIGHT,[this,i]{edit(i);});}
  if(!any)w::label(body_,TR("No alarms"));
  if(!alarm::validTime(shell::now()))w::label(body_,TR("Clock not set"),theme::kFontSmall);
 }
};

class Calculator final:public PagedApp{
 Calc calc;bool scientific=false;std::string expression,result;lv_obj_t* input=nullptr;
 void evaluate(){double x;if(!calc.evaluate(expression,x))result=TR("Invalid expression");else{char b[40];std::snprintf(b,sizeof b,"%.12g",x);result=b;}invalidate();}
public:
 const char* id()const override{return "calc";}const char* name()const override{return TR("Calculator");}const char* icon()const override{return LV_SYMBOL_PLUS;}char shortcut()const override{return 'c';}
 bool onKey(uint32_t k)override{if(k==LV_KEY_ENTER&&w::focused()==input){evaluate();return true;}return false;}
protected:
 void build(lv_obj_t* root,const Page&)override{
  auto* pg=w::page(root);w::header(pg,name(),"=",[this]{evaluate();});body_=w::scrollBody(pg);
  input=w::textarea(body_,TR("Expression"),true);lv_textarea_set_max_length(input,128);lv_textarea_set_text(input,expression.c_str());
  w::on(input,LV_EVENT_VALUE_CHANGED,[this]{expression=lv_textarea_get_text(input);});
  w::keyboardDedicated(input);
  lv_group_focus_obj(input);
  w::label(body_,result.empty()?"0":result,theme::kFontTitle);
  auto* row=w::buttonRow(body_);
  lv_obj_set_style_pad_all(row,1,0);
  w::button(row,"AC",[this]{expression.clear();result.clear();invalidate();});
  w::button(row,LV_SYMBOL_BACKSPACE,[this]{lv_textarea_del_char(input);});
  w::button(row,calc.deg?"DEG":"RAD",[this]{calc.deg=!calc.deg;invalidate();});
  w::button(row,scientific?"123":"SCI",[this]{scientific=!scientific;invalidate();});
  for(unsigned i=0;i<4;++i){
   auto* b=lv_obj_get_child(row,i);
   lv_obj_set_size(b,48,32);
   lv_obj_set_style_pad_all(b,0,0);
   lv_obj_set_style_text_font(b,theme::fontFor(theme::selectedFontPack(),theme::FontRole::Emphasis,0),0);
  }
  const char* keys[][4]={{"7","8","9","/"},{"4","5","6","*"},{"1","2","3","-"},{"0",".","^","+"},{"(",")","pi","ans"},{"sin(","cos(","tan(","sqrt("},{"log(","ln(","exp(","abs("}};
  for(unsigned i=scientific?4:0;i<(scientific?7:4);++i){
   auto* r=w::buttonRow(body_);
   lv_obj_set_style_pad_all(r,1,0);
   for(auto key:keys[i]){
    auto* b=w::button(r,key,[this,key]{lv_textarea_add_text(input,key);});
    lv_obj_set_size(b,48,32);
    lv_obj_set_style_pad_all(b,0,0);
    if(scientific)lv_obj_set_style_text_font(b,theme::fontFor(theme::selectedFontPack(),theme::FontRole::Body,0),0);
   }
  }
 }
};
class Calendar final:public PagedApp{
 int year=2026,month=1,selected=1;std::string draft,jumpYear,jumpMonth;lv_obj_t* field=nullptr;
 std::vector<std::string> events;unsigned taskFlag=0;
 std::string dateKey()const{char b[16];snprintf(b,sizeof b,"%04d-%02d-%02d",year,month,selected);return b;}
 void move(int delta){int m=month+delta;if(m<1){if(year<=1)return;--year;m=12;}if(m>12){if(year>=9999)return;++year;m=1;}month=m;selected=std::min(selected,days(year,month));invalidate();}
 bool hasEvent() const {
  const auto date=dateKey();
  return std::any_of(events.begin(),events.end(),[&date](const auto& event){return calendarEvent(event).date==date;});
 }
 void deleteEvent(){
  w::confirm(TR("Delete"),TR("Delete this item?"),TR("Delete"),[this]{
   saveEvent(true);
  });
 }
 void saveEvent(bool remove=false){
  if(!remove&&draft.empty()){
   if(hasEvent())deleteEvent();
   else w::notice(TR("Event"),TR("Enter some text before saving."));
   return;
  }
  auto next=events;
  const auto date=dateKey();
  next.erase(std::remove_if(next.begin(),next.end(),[&](const std::string& e){return calendarEvent(e).date==date;}),next.end());
  if(!remove){
   if(next.size()>=64){failed();return;}
   std::replace(draft.begin(),draft.end(),'\n',' ');
   next.push_back(calendarRecord({date,draft,taskFlag}));
  }
  if(!shell::backend().utilitySave("calendar",join(next))){failed();return;}
  events=std::move(next);
  PagedApp::onBack();
 }

public:
 const char* id()const override{return "calendar";}const char* name()const override{return TR("Calendar");}const char* icon()const override{return LV_SYMBOL_LIST;}char shortcut()const override{return 'a';}
 void onStart(lv_obj_t* r)override{auto t=std::time_t(shell::now());std::tm tm{};if(t>0&&localtime_r(&t,&tm)){year=tm.tm_year+1900;month=tm.tm_mon+1;selected=tm.tm_mday;}events=lines(shell::backend().utilityLoad("calendar"));PagedApp::onStart(r);}
protected:
 void build(lv_obj_t* root,const Page& p)override{
  auto* pg=w::page(root);w::header(pg,p.kind==2?TR("Go to month"):p.kind==1?TR("Event"):name(),p.kind==2?TR("Go"):p.kind==1?TR("Save"):TR("Today"),[this,p]{if(p.kind==1)saveEvent();else if(p.kind==2){int y=std::atoi(jumpYear.c_str()),m=std::atoi(jumpMonth.c_str());if(y<1||y>9999||m<1||m>12){shell::toast(TR("Invalid date"),TR("Enter a valid year and month."));return;}year=y;month=m;selected=std::min(selected,days(year,month));PagedApp::onBack();}else{auto t=std::time_t(shell::now());std::tm tm{};if(t>0&&localtime_r(&t,&tm)){year=tm.tm_year+1900;month=tm.tm_mon+1;selected=tm.tm_mday;invalidate();}}});body_=w::scrollBody(pg);
  if(p.kind==2){
    w::label(body_,TR("Year"));auto* y=w::textarea(body_,"",true);lv_textarea_set_accepted_chars(y,"0123456789");lv_textarea_set_max_length(y,4);lv_textarea_set_text(y,jumpYear.c_str());w::on(y,LV_EVENT_VALUE_CHANGED,[this,y]{jumpYear=lv_textarea_get_text(y);});
    w::label(body_,TR("Month"));auto* m=w::textarea(body_,"",true);lv_textarea_set_accepted_chars(m,"0123456789");lv_textarea_set_max_length(m,2);lv_textarea_set_text(m,jumpMonth.c_str());w::on(m,LV_EVENT_VALUE_CHANGED,[this,m]{jumpMonth=lv_textarea_get_text(m);});return;
  }
  if(p.kind){w::label(body_,dateKey());auto* f=w::textarea(body_,TR("Event"),true);lv_textarea_set_max_length(f,96);lv_textarea_set_text(f,draft.c_str());w::on(f,LV_EVENT_VALUE_CHANGED,[this,f]{draft=lv_textarea_get_text(f);});auto* cb=lv_checkbox_create(body_);lv_checkbox_set_text(cb,TR("Also show in Tasks"));lv_obj_set_style_text_font(cb,theme::kFontBody,0);if(taskFlag)lv_obj_add_state(cb,LV_STATE_CHECKED);w::on(cb,LV_EVENT_VALUE_CHANGED,[this,cb]{taskFlag=lv_obj_has_state(cb,LV_STATE_CHECKED)?(taskFlag?taskFlag:1):0;});
   if(hasEvent())w::button(w::buttonRow(body_),TR("Delete"),[this]{deleteEvent();});
   return;
  }
  auto* row=w::buttonRow(body_);w::button(row,"<",[this]{move(-1);});w::button(row,std::string(i18n::month(month-1))+" "+std::to_string(year),[this]{jumpYear=std::to_string(year);jumpMonth=std::to_string(month);push(2);});w::button(row,">",[this]{move(1);});
  auto* grid=lv_obj_create(body_);lv_obj_remove_style_all(grid);lv_obj_set_size(grid,224,LV_SIZE_CONTENT);lv_obj_set_flex_flow(grid,LV_FLEX_FLOW_ROW_WRAP);lv_obj_set_style_pad_column(grid,0,0);lv_obj_set_style_pad_row(grid,1,0);lv_obj_clear_flag(grid,LV_OBJ_FLAG_SCROLLABLE);
  for(int d=0;d<7;d++){auto* x=w::label(grid,i18n::weekday((d+1)%7,true),theme::kFontSmall,false);lv_obj_set_width(x,32);lv_obj_set_style_text_align(x,LV_TEXT_ALIGN_CENTER,0);}
  bool marked[32]={};
  const auto prefix=dateKey().substr(0,8);
  for(const auto& line:events){
   const auto e=calendarEvent(line);
   if(e.date.size()!=10||e.date.compare(0,8,prefix)!=0)continue;
   const int d=std::atoi(e.date.c_str()+8);
   if(d>=1&&d<=31)marked[d]=true;
  }
  const int start=(weekday(year,month,1)+6)%7, count=days(year,month);
  const int cells=((start+count+6)/7)*7;
  for(int i=0;i<cells;i++){
   const int d=i-start+1;
   if(d<1||d>count){auto* x=w::label(grid," ");lv_obj_set_size(x,32,25);continue;}
   auto* x=w::button(grid,std::to_string(d),[this,d]{
    selected=d;draft.clear();taskFlag=0;
    for(const auto& line:events){auto e=calendarEvent(line);if(e.date==dateKey()){draft=e.title;taskFlag=e.task;break;}}
    push(1);
   },d==selected);
   lv_obj_set_size(x,32,25);
   lv_obj_set_style_pad_all(x,0,0);
   if(marked[d])lv_obj_set_style_text_decor(lv_obj_get_child(x,0),LV_TEXT_DECOR_UNDERLINE,0);
  }
  auto* r=w::buttonRow(body_);w::button(r,TR("-1 year"),[this]{if(year>1){--year;selected=std::min(selected,days(year,month));invalidate();}});w::button(r,TR("+1 year"),[this]{if(year<9999){++year;selected=std::min(selected,days(year,month));invalidate();}});
 }
};
class ListApp final:public PagedApp{
 unsigned voiceOffset=0;
 bool tasks;bool voiceJob=false;std::vector<std::string> data;std::string draft;int edit=-1;int lastStatus=0;
 bool persist(std::vector<std::string> next){if(!shell::backend().utilitySave(id(),join(next))){failed();return false;}data=std::move(next);invalidate();return true;}
 void commit(){if(draft.empty()){w::notice(name(),TR("Enter some text before saving."));return;}auto n=data;std::replace(draft.begin(),draft.end(),'\n',' ');std::string line=(tasks?(edit>=0?data[edit].substr(0,1):"0"):"")+draft;if(edit>=0)n[edit]=line;else if(n.size()<64)n.push_back(line);else{failed();return;}if(persist(std::move(n)))PagedApp::onBack();}
public:
 explicit ListApp(bool t):tasks(t){}
 const char* id()const override{return tasks?"tasks":"notes";}const char* name()const override{return tasks?TR("Tasks"):TR("Notes");}const char* icon()const override{return LV_SYMBOL_EDIT;}char shortcut()const override{return tasks?'t':'n';}
 void onStart(lv_obj_t* root)override{lastStatus=0;voiceJob=false;data=lines(shell::backend().utilityLoad(id()));PagedApp::onStart(root);}
 void onPause()override{if(!tasks)shell::backend().utilityStop();}
 void onStop()override{if(!tasks)shell::backend().utilityStop();PagedApp::onStop();}
 void tick(uint32_t n)override{if(!tasks&&lastStatus!=shell::backend().utilityStatus()){lastStatus=shell::backend().utilityStatus();if(top().kind==2)invalidate();}PagedApp::tick(n);}
 bool onBack()override{if(!tasks&&top().kind==2){shell::backend().utilityStop();voiceJob=false;}return PagedApp::onBack();}

protected:
 void build(lv_obj_t* root,const Page& p)override{
  auto* pg=w::page(root);w::header(pg,p.kind==2?TR("Voice notes"):p.kind==1?(tasks?TR("Task"):TR("Note")):name(),
                           p.kind==1?TR("Save"):p.kind==0?TR("New"):nullptr,[this,p]{if(p.kind==1)commit();else{draft.clear();edit=-1;push(1);}});body_=w::scrollBody(pg);
  if(p.kind==2){
    auto status=voiceJob?shell::backend().utilityStatus():0;
    if(status<0)w::label(body_,utilityErrorText(shell::backend().utilityError()));
    else if(status==1||status==2)w::label(body_,status==1?TR("Recording or playing"):TR("Completed"));
    if(status==1)w::button(w::buttonRow(body_),TR("Stop"),[]{shell::backend().utilityStop();});
    else{
      auto availability=shell::backend().voiceAvailability();
      if(availability==Error::MicrophoneOff){
       w::label(body_,utilityErrorText(availability),theme::kFontSmall);
       w::button(w::buttonRow(body_),TR("Enable microphone"),[this]{
        w::confirm(TR("Enable microphone"),TR("Allow voice-note recordings? The microphone will only start when you press Record."),TR("Enable"),[this]{
         shell::model().settings.mic=true;shell::settingsChanged();invalidate();
        });
       });
      }else if(availability!=Error::None){
       w::label(body_,utilityErrorText(availability),theme::kFontSmall);
       w::button(w::buttonRow(body_),TR("Retry"),[this]{invalidate();});
      }else w::button(w::buttonRow(body_),TR("Record"),[this]{
       std::string path="/Voice/voice-"+std::to_string(shell::now())+"-"+std::to_string(shell::uptimeMs())+".wav";
       voiceJob=shell::backend().utilityJob(2,path);if(!voiceJob)utilityFailure();invalidate();
      });

      std::vector<Entry> entries;
      if(shell::backend().userList("/Voice",voiceOffset,entries)){
       bool matched=false;
       for(const auto& e:entries)if(!e.directory&&extension(e.name)==".wav"){
        matched=true;
        w::row(body_,e.name,std::to_string(e.size)+" B",LV_SYMBOL_PLAY,[this,e]{
         voiceJob=shell::backend().utilityJob(0,"/Voice/"+e.name);
         if(!voiceJob)utilityFailure();
         invalidate();
        });
       }
       if(!matched)w::label(body_,TR("No WAV files"),theme::kFontSmall);
       directoryPages(body_,voiceOffset,entries.size(),[this](unsigned start){voiceOffset=start;replace(2);});
      }else if(availability==Error::None)w::label(body_,TR("No WAV files"),theme::kFontSmall);
    }return;
  }
  if(p.kind==1){
   auto* f=w::textarea(body_,tasks?TR("Task"):TR("Note"),false);
   lv_textarea_set_max_length(f,120);
   lv_textarea_set_text(f,draft.c_str());
   w::on(f,LV_EVENT_VALUE_CHANGED,[this,f]{draft=lv_textarea_get_text(f);});
   if(edit>=0)w::button(w::buttonRow(body_),TR("Delete"),[this]{
    w::confirm(TR("Delete"),TR("Delete this item?"),TR("Delete"),[this]{
     if(edit<0||size_t(edit)>=data.size())return;
     auto next=data;
     next.erase(next.begin()+edit);
     if(persist(std::move(next)))PagedApp::onBack();
    });
   });
   lv_group_focus_obj(f);
   return;
  }
  if(!tasks)w::row(body_,TR("Voice notes"),TR("Record or play local WAV files"),LV_SYMBOL_RIGHT,[this]{voiceOffset=0;push(2);});
  auto linked=tasks?lines(shell::backend().utilityLoad("calendar")):std::vector<std::string>{};
  bool anyLinked=false;for(auto& line:linked)if(calendarEvent(line).task)anyLinked=true;
  if(data.empty()&&!anyLinked)w::label(body_,tasks?TR("No tasks"):TR("No notes"),theme::kFontSmall);
  for(unsigned i=0;i<data.size();++i){
   const auto& line=data[i];
   if(tasks&&line.empty())continue;
   auto editItem=[this,i]{edit=int(i);draft=tasks?data[i].substr(1):data[i];push(1);};
   if(!tasks){w::row(body_,line,"",LV_SYMBOL_RIGHT,editItem);continue;}
   auto* row=w::buttonRow(body_);
   auto* cb=lv_checkbox_create(row);
   lv_checkbox_set_text(cb,"");
   if(line.front()=='1')lv_obj_add_state(cb,LV_STATE_CHECKED);
   lv_obj_set_style_border_width(cb,1,LV_PART_INDICATOR);
   lv_obj_set_style_border_color(cb,theme::ink(),LV_PART_INDICATOR);
   lv_obj_set_style_bg_color(cb,theme::paper(),LV_PART_INDICATOR);
   lv_obj_set_style_bg_color(cb,theme::ink(),LV_PART_INDICATOR|LV_STATE_CHECKED);
   lv_obj_set_style_text_color(cb,theme::paper(),LV_PART_INDICATOR|LV_STATE_CHECKED);
   w::on(cb,LV_EVENT_VALUE_CHANGED,[this,i]{
    auto next=data;
    next[i][0]=next[i][0]=='1'?'0':'1';
    if(!persist(std::move(next)))invalidate();
   });
   auto* item=w::row(row,line.substr(1),"",LV_SYMBOL_RIGHT,editItem);
   lv_obj_set_width(item,1);
   lv_obj_set_flex_grow(item,1);
  }
  if(anyLinked){w::section(body_,TR("Calendar"));for(auto& line:linked){auto e=calendarEvent(line);if(!e.task)continue;
   auto* cb=lv_checkbox_create(body_);lv_checkbox_set_text(cb,e.date.c_str());lv_obj_set_style_text_font(cb,theme::kFontBody,0);if(e.task==2)lv_obj_add_state(cb,LV_STATE_CHECKED);w::label(body_,e.title);
   w::on(cb,LV_EVENT_VALUE_CHANGED,[this,e]{auto n=lines(shell::backend().utilityLoad("calendar"));for(auto& l:n){auto current=calendarEvent(l);if(current.date==e.date&&current.task){current.task=current.task==2?1:2;l=calendarRecord(current);break;}}if(!shell::backend().utilitySave("calendar",join(n)))failed();invalidate();});
  }}

 }
};
class ProbeApp final:public PagedApp{
 const bool trace;
 std::string host,report;
 bool active=false;
 uint32_t last=0;
 lv_obj_t* results=nullptr;
 void stop(){
  if(active)shell::backend().utilityStop();
  active=false;
 }
 void start(){
  if(!validHost(host)){w::notice(name(),TR("Enter a hostname or IPv4 address."));return;}
  if(!shell::backend().utilityJob(trace?7:6,host)){utilityFailure();return;}
  active=true;report=TR("Waiting for network");invalidate();
 }
public:
 explicit ProbeApp(bool route):trace(route){}
 const char* id()const override{return trace?"traceroute":"ping";}
 const char* name()const override{return trace?"TRACEROUTE":"PING";}
 const char* icon()const override{return LV_SYMBOL_WIFI;}
 char shortcut()const override{return trace?'t':'p';}
 void onStop()override{stop();results=nullptr;report.clear();PagedApp::onStop();}
 void onPause()override{stop();report.clear();}
 void tick(uint32_t now)override{
  if(active&&now-last>=250){
   last=now;
   auto& b=shell::backend();
   auto status=b.utilityStatus();
   auto text=b.utilityWaitingNetwork()?std::string(TR("Waiting for network")):b.utilityResult();
   if(status!=1){
    if(status<0)text=utilityErrorText(b.utilityError());
    active=false;invalidate();
   }else if(text.empty())text="DNS...";
   if(text!=report){
    report=text;
    if(results&&lv_obj_is_valid(results)){
     lv_label_set_text(results,report.c_str());
     lv_obj_update_layout(body_);
     lv_obj_scroll_to_y(body_,LV_COORD_MAX,LV_ANIM_OFF);
    }
   }
  }
  PagedApp::tick(now);
 }
protected:
 void build(lv_obj_t* root,const Page&)override{
  auto* pg=w::page(root);
  w::header(pg,name(),active?TR("Stop"):TR("Start"),[this]{
   if(active){stop();invalidate();}else start();
  });
  body_=w::scrollBody(pg);
  if(!active){
   auto* input=w::textarea(body_,TR("Host"),true);
   lv_textarea_set_max_length(input,253);
   lv_textarea_set_text(input,host.c_str());
   w::on(input,LV_EVENT_VALUE_CHANGED,[this,input]{host=lv_textarea_get_text(input);});
   w::on(input,LV_EVENT_READY,[this]{if(!active)start();});
  }else w::label(body_,host,theme::kFontSmall);
  if(!active&&report.empty())
   w::label(body_,TR("Enter a hostname or IPv4 address."),theme::kFontSmall);
  w::label(body_,trace?TR("30 hops max.  * Timeout  ! Unreachable"):TR("5 packets  /  IPv4"),theme::kFontSmall);
  results=w::label(body_,report,theme::kFontSmall);
 }
};
class SshApp final:public PagedApp{
 ssh::Config config;std::string port="22",portDraft,line;ssh::Phase last=ssh::Phase::Idle;std::string lastOutput;uint32_t pollAt=0;lv_obj_t* terminal=nullptr;lv_obj_t* passwordField=nullptr;
 const char* status(ssh::Phase p){switch(p){
 case ssh::Phase::Waiting:return TR("Waiting for network");
 case ssh::Phase::Connecting:return TR("Connecting");
 case ssh::Phase::Authenticating:return TR("Authenticating");
 case ssh::Phase::Connected:return TR("Connected");
 case ssh::Phase::HostKey:return TR("Host key mismatch");
 case ssh::Phase::Auth:return TR("Authentication failed");
 case ssh::Phase::Handshake:return TR("SSH negotiation failed");
 case ssh::Phase::Channel:return TR("SSH shell unavailable");
 case ssh::Phase::Memory:return TR("Not enough memory");
 case ssh::Phase::Network:return TR("Network unavailable");
 default:return TR("Disconnected");}}
 static std::string tail(const std::string& data){
  std::vector<std::string> lines(1);for(char c:data){if(c=='\n'||lines.back().size()>=28){lines.emplace_back();if(c=='\n')continue;}lines.back()+=c;}
  std::string out;for(size_t i=lines.size()>9?lines.size()-9:0;i<lines.size();i++){if(!out.empty())out+='\n';out+=lines[i];}return out;
 }
 void clearPassword(){if(passwordField&&lv_obj_is_valid(passwordField))lv_textarea_set_text(passwordField,"");config.wipe();}
 void disconnect(){shell::backend().sshStop();clearPassword();line.clear();}
 void connect(){
  unsigned value=0;for(char c:port){if(c<'0'||c>'9'){value=0;break;}value=value*10+unsigned(c-'0');if(value>65535){value=0;break;}}
  config.port=uint16_t(value);
  if(!config.valid()){w::notice(TR("Invalid SSH settings"),TR("Enter host, port, user and verified SHA256 fingerprint."));return;}
  if(!shell::backend().sshStart(config)){clearPassword();w::notice(TR("Unavailable"),TR("Enable Wi-Fi or LTE data and check SSH settings."));return;}
  clearPassword();push(1);
 }
 public:
 const char* id()const override{return "ssh";}const char* name()const override{return "SSH";}const char* icon()const override{return LV_SYMBOL_RIGHT;}char shortcut()const override{return 'h';}
 void onStop()override{disconnect();PagedApp::onStop();}
 void onPause()override{disconnect();}
 bool onBack()override{if(top().kind==1)disconnect();return PagedApp::onBack();}
 void tick(uint32_t n)override{
  if(top().kind==1&&n-pollAt>=500){pollAt=n;auto s=shell::backend().sshSnapshot();if(last!=s.phase){last=s.phase;invalidate();}
   else if(terminal&&lv_obj_is_valid(terminal)&&lastOutput!=s.output){lastOutput=s.output;auto txt=tail(s.output);lv_label_set_text(terminal,txt.c_str());}}
  PagedApp::tick(n);
 }
 protected:
 void build(lv_obj_t* root,const Page& p)override{
  terminal=nullptr;
  passwordField=nullptr;
  auto* pg=w::page(root);
  if(p.kind==2){
   w::header(pg,TR("Advanced"),TR("Save"),[this]{
    const int value=std::atoi(portDraft.c_str());
    if(value<1||value>65535){w::notice(TR("Port"),TR("Use a port from 1 to 65535."));return;}
    port=std::to_string(value);
    PagedApp::onBack();
   });
   body_=w::scrollBody(pg);
   w::section(body_,TR("Port"));
   auto* f=w::textarea(body_,"22",true);
   lv_textarea_set_accepted_chars(f,"0123456789");
   lv_textarea_set_max_length(f,5);
   lv_textarea_set_text(f,portDraft.c_str());
   w::on(f,LV_EVENT_VALUE_CHANGED,[this,f]{portDraft=lv_textarea_get_text(f);});
   lv_group_focus_obj(f);
   return;
  }
  w::header(pg,name(),p.kind==1?TR("Close"):TR("Connect"),[this,p]{
   if(p.kind==1)onBack();else connect();
  });
  body_=w::scrollBody(pg);
  if(p.kind){auto s=shell::backend().sshSnapshot();last=s.phase;w::label(body_,status(s.phase),theme::kFontEmphasis);
   if(s.phase==ssh::Phase::HostKey){w::label(body_,TR("Untrusted server. No password sent."));w::label(body_,s.fingerprint,theme::kFontSmall);}
   if(s.phase==ssh::Phase::Connected){auto text=tail(s.output);lastOutput=s.output;terminal=w::label(body_,text,theme::fontFor(theme::selectedFontPack(),theme::FontRole::Small,0));lv_obj_set_height(terminal,126);lv_label_set_long_mode(terminal,LV_LABEL_LONG_CLIP);auto* f=w::textarea(body_,TR("Command"),true);lv_textarea_set_max_length(f,240);lv_textarea_set_text(f,line.c_str());w::on(f,LV_EVENT_VALUE_CHANGED,[this,f]{line=lv_textarea_get_text(f);});auto* row=w::buttonRow(body_);w::button(row,TR("Send"),[this,f]{if(shell::backend().sshSend(line)){line.clear();lv_textarea_set_text(f,"");}});w::button(row,TR("Interrupt"),[]{shell::backend().sshSend(std::string(1,char(3)));});}
   return;
  }
  auto field=[&](const char* title,std::string& val,int max,bool secret=false){w::label(body_,title,theme::kFontSmall);auto* f=w::textarea(body_,"",true);lv_textarea_set_max_length(f,max);lv_textarea_set_password_mode(f,secret);if(secret)passwordField=f;lv_textarea_set_text(f,val.c_str());auto* target=&val;w::on(f,LV_EVENT_VALUE_CHANGED,[target,f]{*target=lv_textarea_get_text(f);});};
  field(TR("Host"),config.host,253);
  field(TR("User"),config.user,64);
  field(TR("Password"),config.password,128,true);
  field(TR("SHA256 host key"),config.fingerprint,50);
  w::label(body_,TR("Verify the host fingerprint independently before connecting."),theme::kFontSmall);
  w::row(body_,TR("Advanced"),std::string(TR("Port"))+" "+port,LV_SYMBOL_RIGHT,[this]{
   portDraft=port;
   push(2);
  });
 }
};
enum class Kind{Library,Files,Player,Navigation,Stream,Rss};
class FilesApp final:public PagedApp{
 Kind kind;std::string path="/",file,draft;uint32_t pos=0;unsigned offset=0;std::vector<Entry> list;int lastStatus=0;bool lastWaiting=false,jobStarted=false;lv_obj_t* streamLabel=nullptr;uint32_t streamTick=0;std::vector<uint32_t> pages;std::vector<std::string> favorites;std::string member,archiveText;utility::FeedItem article;std::vector<uint8_t> map;unsigned mapWidth=0,mapHeight=0;uint32_t navTick=0;bool location=false;jacce::motion::Fix fix;lv_img_dsc_t desc{};
 std::string streamText(){auto q=shell::backend().streamInfo();std::string info;
  auto add=[&](const char* key,const std::string& value){if(!value.empty()){if(!info.empty())info+='\n';info+=std::string(key)+": "+value;}};
  add(TR("Now playing"),q.title);add(TR("Station"),q.station);add(TR("Genre"),q.genre);add(TR("Description"),q.description);add(TR("Bitrate"),q.bitrate.empty()?"":q.bitrate+" kb/s");add(TR("Sample rate"),q.sampleRate.empty()?"":q.sampleRate+" Hz");add(TR("Format"),q.contentType);add(TR("Website"),q.url);add(TR("Session received"),byteCount(q.bytes));return info;
 }
 bool internal()const{return path.compare(0,5,"int:/")==0;}
 bool atRoot()const{return path=="/"||path=="int:/";}
 std::string itemPath(const std::string& n)const{return atRoot()?path+n:path+"/"+n;}
 void open(const Entry& e){if(e.directory){path=itemPath(e.name);offset=0;replace(0);return;}file=itemPath(e.name);pos=0;pages.clear();jobStarted=false;push(1);}
 void browseUp(){
  if(atRoot())return;
  const auto slash=path.rfind('/');
  path.resize(slash==(internal()?4u:0u)?slash+1:slash);
  offset=0;replace(0);
 }
 bool accepts(const Entry& e) const {
  if(e.directory || kind==Kind::Files) return true;
  if(kind==Kind::Player) return alarm::audioPath(itemPath(e.name));
  const auto ext=extension(e.name);
  if(kind==Kind::Navigation) return ext==".pbm";
  return ext==".txt"||ext==".md"||ext==".csv"||ext==".log"||ext==".epub"||ext==".zip";
 }

 void pageText(bool archive) {
  // Look ahead one byte. Exact multiples do not get a phantom next page,
  // and a multibyte character straddling a boundary starts the next page.
  constexpr size_t limit=480;
  std::string raw;
  if(archive && pos<=archiveText.size())raw=archiveText.substr(pos,limit+1);
  else if(archive || !shell::backend().userRead(file,pos,limit+1,raw)){
   w::label(body_,TR("Cannot read file."));
   w::button(w::buttonRow(body_),TR("Retry"),[this]{invalidate();});
   return;
  }
  const bool more=raw.size()>limit;
  size_t advance=more?limit:raw.size();
  if(more){
   while(advance>0 && (static_cast<unsigned char>(raw[advance])&0xc0)==0x80)--advance;
   if(!advance)advance=limit;
   raw.resize(advance);
  }
  const auto text=jacce::text::sanitizeUntrusted(raw,limit);
  if(text.empty())w::label(body_,raw.empty()?TR("Empty file."):TR("Cannot read file."));
  else w::label(body_,text);
  w::Fn previous,next;
  if(!pages.empty())previous=[this,archive]{pos=pages.back();pages.pop_back();replace(archive?7:1);};
  if(more)next=[this,archive,advance]{pages.push_back(pos);pos+=advance;replace(archive?7:1);};
  pageButtons(body_,std::move(previous),std::move(next));
 }
public:
 explicit FilesApp(Kind k):kind(k){}
 const char* id()const override{switch(kind){case Kind::Library:return "library";case Kind::Files:return "files";case Kind::Player:return "player";case Kind::Navigation:return "navigation";case Kind::Stream:return "stream";default:return "rss";}}
 const char* name()const override{switch(kind){case Kind::Library:return TR("Library");case Kind::Files:return TR("Files");case Kind::Player:return TR("Player");case Kind::Navigation:return TR("Navigation");case Kind::Stream:return TR("Stream");default:return "RSS";}}
 const char* icon()const override{return LV_SYMBOL_FILE;}char shortcut()const override{return 0;}
 void onStart(lv_obj_t* root)override{jobStarted=false;streamLabel=nullptr;location=false;fix={};favorites=lines(shell::backend().utilityLoad(id()));PagedApp::onStart(root);}
 void onPause()override{if(kind==Kind::Navigation){shell::backend().navigation(false);fix={};}if(kind==Kind::Files||kind==Kind::Player||kind==Kind::Stream||kind==Kind::Rss)shell::backend().utilityStop();}
 void onStop()override{onPause();streamLabel=nullptr;location=false;PagedApp::onStop();}
 void onResume()override{if(kind==Kind::Navigation&&location)shell::backend().navigation(true);PagedApp::onResume();}
 void onChange(const Change& c) override {
  if(kind!=Kind::Navigation || c.what!=Change::Settings) return;
  if(!shell::model().settings.gnss_on){
   shell::backend().navigation(false);
   location=false;
   fix={};
  }
  invalidate();
 }
 void tick(uint32_t n)override{if(kind==Kind::Stream&&isOpen()&&streamLabel&&lv_obj_is_valid(streamLabel)&&n-streamTick>=3000){streamTick=n;auto t=jacce::text::foldForFont(streamText());if(t!=lv_label_get_text(streamLabel))lv_label_set_text(streamLabel,t.c_str());}if(kind==Kind::Navigation&&location&&n-navTick>=3000){navTick=n;auto f=shell::backend().navigationFix();if(f.valid!=fix.valid||std::abs(f.lat-fix.lat)>0.00005||std::abs(f.lon-fix.lon)>0.00005){fix=f;invalidate();}}if(kind==Kind::Files||kind==Kind::Player||kind==Kind::Stream||kind==Kind::Rss){int st=shell::backend().utilityStatus();bool waiting=shell::backend().utilityWaitingNetwork();if(st!=lastStatus||waiting!=lastWaiting){lastStatus=st;lastWaiting=waiting;invalidate();}}PagedApp::tick(n);}
 bool onBack()override{if(kind!=Kind::Navigation)onPause();if(top().kind==0&&!atRoot()){browseUp();return true;}return PagedApp::onBack();}
protected:
 void build(lv_obj_t* root,const Page& p)override{
  streamLabel=nullptr;
  auto* pg=w::page(root);
  const char* title=name();
  switch(p.kind){
   case 2:title=TR("New folder");break;
   case 3:title=TR("Add favorite");break;
   case 5:title=TR("Rename");break;
   case 6:case 9:title=TR("Copy");break;
   case 8:title=TR("Extract");break;
   case 11:title=TR("Advanced");break;
  }
  if(kind==Kind::Files&&p.kind==1)w::header(pg,title,TR("Advanced"),[this]{push(11);});
  else w::header(pg,title);
  body_=w::scrollBody(pg);

  if(kind==Kind::Files&&p.kind==11){
   w::label(body_,file,theme::kFontSmall);
   w::row(body_,TR("Rename"),"",LV_SYMBOL_RIGHT,[this]{draft=file;push(5);});
   w::row(body_,TR("Copy"),"",LV_SYMBOL_RIGHT,[this]{draft=file+".copy";push(6);});
   w::row(body_,TR("Delete"),"",LV_SYMBOL_TRASH,[this]{
    w::confirm(TR("Delete"),file,TR("Delete"),[this]{
     if(!shell::backend().userDelete(file)){failed();return;}
     PagedApp::onBack(); // File actions
     PagedApp::onBack(); // Deleted file preview
    });
   });
   return;
  }

  if(kind==Kind::Stream||kind==Kind::Rss){
   bool rss=kind==Kind::Rss;auto status=jobStarted?shell::backend().utilityStatus():0;
   if(p.kind==3){
    auto* f=w::textarea(body_,TR("URL"),true);lv_textarea_set_max_length(f,512);lv_textarea_set_text(f,draft.c_str());w::on(f,LV_EVENT_VALUE_CHANGED,[this,f]{draft=lv_textarea_get_text(f);});
    w::button(w::buttonRow(body_),TR("Save favorite"),[this]{if(!validFavoriteUrl(draft)||(favorites.size()>=16&&std::find(favorites.begin(),favorites.end(),draft)==favorites.end())){shell::toast(TR("Unavailable"),TR("Invalid URL or favorites limit reached."));return;}auto next=favorites;if(std::find(next.begin(),next.end(),draft)==next.end())next.push_back(draft);if(shell::backend().utilitySave(id(),join(next))){favorites=std::move(next);PagedApp::onBack();if(kind==Kind::Stream)favoriteFeedback(true);}else if(kind==Kind::Stream)favoriteFeedback(false);else failed();});return;
   }
   if(status==1){w::label(body_,shell::backend().utilityWaitingNetwork()?TR("Connecting via Wi-Fi or LTE…"):rss?TR("Fetching feed…"):TR("Playing stream…"));w::button(w::buttonRow(body_),TR("Stop"),[]{shell::backend().utilityStop();});if(!rss)streamLabel=w::label(body_,streamText(),theme::kFontSmall);return;}
   if(!rss&&jobStarted)w::label(body_,std::string(TR("Session received"))+": "+byteCount(shell::backend().streamInfo().bytes),theme::kFontSmall);
   if(status<0)w::label(body_,utilityErrorText(shell::backend().utilityError()),theme::kFontSmall);
   if(p.kind==10&&rss){w::label(body_,jacce::text::sanitizeUntrusted(article.title,240),theme::kFontTitle);w::label(body_,jacce::text::sanitizeUntrusted(article.summary,2048));if(!article.link.empty())w::label(body_,jacce::text::sanitizeUntrusted(article.link,512),theme::kFontSmall);return;}
   if(p.kind==4&&rss&&status==2){
    auto items=utility::feedItems(shell::backend().utilityResult());if(items.empty())w::label(body_,TR("No feed entries"));
    for(auto& item:items)w::row(body_,jacce::text::sanitizeUntrusted(item.title,240),"",LV_SYMBOL_RIGHT,[this,item]{article=item;push(10);});return;
   }
   if(favorites.empty())
    w::label(body_,rss?TR("RSS and Atom over Wi-Fi or LTE"):TR("MP3 radio over Wi-Fi or LTE"),theme::kFontSmall);
   w::row(body_,TR("Add favorite"),"",LV_SYMBOL_PLUS,[this]{draft.clear();push(3);});
   for(unsigned i=0;i<favorites.size();i++){auto url=favorites[i];w::row(body_,url,"",rss?LV_SYMBOL_RIGHT:LV_SYMBOL_PLAY,[this,url,rss]{if(shell::backend().utilityJob(rss?3:1,url)){jobStarted=true;if(rss)push(4);else invalidate();}else utilityFailure();});}
   if(!favorites.empty())w::row(body_,TR("Remove favorite"),"",LV_SYMBOL_TRASH,[this]{std::vector<std::pair<std::string,w::Fn>> choices;for(unsigned i=0;i<favorites.size();i++)choices.push_back({favorites[i],[this,i]{auto next=favorites;if(i>=next.size())return;next.erase(next.begin()+i);if(shell::backend().utilitySave(id(),join(next))){favorites=std::move(next);invalidate();if(kind==Kind::Stream)favoriteFeedback(true);}else if(kind==Kind::Stream)favoriteFeedback(false);else failed();}});w::choose(TR("Remove favorite"),choices);});
   if(!rss&&shell::backend().utilitySaveLocation()==SaveLocation::Missing)w::label(body_,TR("Insert the microSD containing the latest favorites."),theme::kFontSmall);
   else if(!rss&&shell::backend().utilitySaveLocation()==SaveLocation::Sd)w::label(body_,TR("Favorites on microSD"),theme::kFontSmall);
   return;
  }
  if(p.kind==9){auto st=shell::backend().utilityStatus();w::label(body_,st==1?TR("Copying…"):st==2?TR("Completed"):st<0?TR("Failed"):TR("Cancelled"));if(st==1)w::button(w::buttonRow(body_),TR("Cancel"),[]{shell::backend().utilityStop();});return;}
  if(p.kind==7){w::label(body_,member,theme::kFontSmall);
   if(kind==Kind::Files){w::button(w::buttonRow(body_),TR("Extract"),[this]{draft=internal()?"int:/extracted-file":"/extracted-file";push(8);});}
   if(kind==Kind::Library)pageText(true);
   return;
  }
  if(p.kind==8){auto* f=w::textarea(body_,TR("Destination path"),true);lv_textarea_set_max_length(f,240);lv_textarea_set_text(f,draft.c_str());w::on(f,LV_EVENT_VALUE_CHANGED,[this,f]{draft=lv_textarea_get_text(f);});w::button(w::buttonRow(body_),TR("Extract"),[this]{if(!shell::backend().userWrite(draft,archiveText))failed();else PagedApp::onBack();});return;}
  if(p.kind==5||p.kind==6){
   w::section(body_,TR("Destination path"));
   auto* f=w::textarea(body_,TR("Destination path"),true);
   lv_textarea_set_max_length(f,240);
   lv_textarea_set_text(f,draft.c_str());
   w::on(f,LV_EVENT_VALUE_CHANGED,[this,f]{draft=lv_textarea_get_text(f);});
   w::button(w::buttonRow(body_),p.kind==5?TR("Rename"):TR("Copy"),[this,p]{
    if(p.kind==5){
     if(!shell::backend().userMove(file,draft)){failed();return;}
     file=draft;
     PagedApp::onBack();
    }else{
     if(!shell::backend().userCopy(file,draft)){failed();return;}
     jobStarted=true;
     replace(9);
    }
   },true);
   lv_group_focus_obj(f);
   return;
  }
  if(p.kind==2){auto* f=w::textarea(body_,TR("Name"),true);lv_textarea_set_max_length(f,48);lv_textarea_set_text(f,draft.c_str());w::on(f,LV_EVENT_VALUE_CHANGED,[this,f]{draft=lv_textarea_get_text(f);});w::button(w::buttonRow(body_),TR("Create"),[this]{if(draft.empty()||draft.find('/')!=std::string::npos||!shell::backend().userMkdir(itemPath(draft)))failed();else PagedApp::onBack();});return;}
  if(p.kind==1){
   w::label(body_,file,theme::kFontSmall);
   if(kind==Kind::Player){int st=jobStarted?shell::backend().utilityStatus():0;w::label(body_,st==1?TR("Playing"):st==2?TR("Completed"):st<0?TR("Failed"):TR("Ready"));w::button(w::buttonRow(body_),st==1?TR("Stop"):TR("Play"),[this,st]{if(st==1)shell::backend().utilityStop();else if(!shell::backend().utilityJob(0,file))failed();else {jobStarted=true;invalidate();}});return;}
   if(kind==Kind::Navigation||extension(file)==".pbm"){
    std::string raw;if(!shell::backend().userRead(file,0,8192,raw)||!utility::pbm(raw,mapWidth,mapHeight,map)){w::label(body_,TR("Use a monochrome P4 PBM map up to 224 × 240 pixels."));return;}

    std::vector<uint8_t> pixels(8+map.size());pixels[0]=255;pixels[1]=255;pixels[2]=255;pixels[3]=255;pixels[7]=255;std::copy(map.begin(),map.end(),pixels.begin()+8);map.swap(pixels);
    if(kind==Kind::Navigation&&fix.valid){

      std::string bounds;double west,south,east,north;
      if(shell::backend().userRead(file+".bounds",0,160,bounds)&&std::sscanf(bounds.c_str(),"%lf %lf %lf %lf",&west,&south,&east,&north)==4&&west>=-180&&east<=180&&south>=-90&&north<=90&&west<east&&south<north&&fix.lon>=west&&fix.lon<=east&&fix.lat>=south&&fix.lat<=north){
        int x=int((fix.lon-west)/(east-west)*(mapWidth-1)),y=int((north-fix.lat)/(north-south)*(mapHeight-1));
        auto pixel=[&](int a,int b,bool ink){if(a<0||b<0||a>=int(mapWidth)||b>=int(mapHeight))return;auto& byte=map[8+b*((mapWidth+7)/8)+a/8];auto mask=uint8_t(0x80>>(a%8));if(ink)byte|=mask;else byte&=~mask;};
        for(int k=-5;k<=5;k++)for(int j=-1;j<=1;j++){pixel(x+k,y+j,false);pixel(x+j,y+k,false);}
        for(int k=-4;k<=4;k++){pixel(x+k,y,true);pixel(x,y+k,true);}
      }
    }
    desc={};desc.header.cf=LV_IMG_CF_INDEXED_1BIT;desc.header.w=mapWidth;desc.header.h=mapHeight;desc.data=map.data();desc.data_size=map.size();auto* img=lv_img_create(body_);lv_img_set_src(img,&desc);return;
   }
   const auto ext=extension(file);
   if(ext==".zip"||ext==".epub"){
    std::vector<utility::ZipEntry> entries;
    if(!shell::backend().userArchive(file,entries)){
     w::label(body_,TR("Cannot read file."));
     w::button(w::buttonRow(body_),TR("Retry"),[this]{invalidate();});
     return;
    }
    bool matched=false;
    for(const auto& e:entries){
     const auto type=extension(e.name);
     if(kind==Kind::Library&&type!=".html"&&type!=".htm"&&type!=".xhtml"&&type!=".txt")continue;
     matched=true;
     w::row(body_,e.name,std::to_string(e.size)+" B",LV_SYMBOL_RIGHT,[this,e]{
      if(!shell::backend().userArchiveRead(file,e.name,archiveText)){failed();return;}
      if(kind==Kind::Library&&extension(e.name)!=".txt")archiveText=utility::stripMarkup(archiveText);
      member=e.name;pos=0;pages.clear();push(7);
     });
    }
    if(!matched)w::label(body_,TR("No matching files on this page."));
    w::label(body_,TR("ZIP members up to 8 KiB; no encrypted archives."),theme::kFontSmall);return;
   }
   if(ext!=".txt"&&ext!=".md"&&ext!=".csv"&&ext!=".log"){w::label(body_,TR("Unsupported document format"));return;}
   pageText(false);return;
  }
  if(kind==Kind::Navigation){
   const bool enabled=shell::model().settings.gnss_on;
   w::valueRow(body_,TR("GNSS"),enabled?TR("On"):TR("Off"),[]{
    auto& settings=shell::model().settings;
    settings.gnss_on=!settings.gnss_on;
    shell::settingsChanged();
   });
   if(enabled)w::valueRow(body_,TR("Local GPS"),location?TR("On"):TR("Off"),[this]{
    location=!location;shell::backend().navigation(location);fix={};invalidate();
   });
   if(enabled&&location){
    if(fix.valid){
     char b[70];snprintf(b,sizeof b,"%.5f, %.5f",fix.lat,fix.lon);
     w::label(body_,b,theme::kFontSmall);
    }else w::label(body_,TR("Waiting for GPS fix"),theme::kFontSmall);
   }
  }
  if(kind==Kind::Files){
   w::valueRow(body_,TR("Drive"),internal()?TR("Internal"):"microSD",[this]{
    path=internal()?"/":"int:/";offset=0;replace(0);
   });
  }
  w::label(body_,path,theme::kFontSmall);
  const bool available=shell::backend().userList(path,offset,list);
  if(!atRoot()||(kind==Kind::Files&&available)){
   auto* r=w::buttonRow(body_);
   if(!atRoot())w::button(r,TR("Up one folder"),[this]{browseUp();});
   if(kind==Kind::Files&&available)w::button(r,TR("New folder"),[this]{draft.clear();push(2);});
  }
  if(!available){
   w::label(body_,internal()?TR("Internal storage is unavailable. Use USB storage once to set it up."):TR("SD card unavailable"));
   return;
  }
  bool matched=false;
  for(const auto& e:list)if(accepts(e)){
   matched=true;
   w::row(body_,e.name,e.directory?TR("Folder"):std::to_string(e.size)+" B",LV_SYMBOL_RIGHT,[this,e]{open(e);});
  }
  if(!matched)w::label(body_,list.empty()?TR("No files"):TR("No matching files on this page."),theme::kFontSmall);
  directoryPages(body_,offset,list.size(),[this](unsigned start){offset=start;replace(0);});
 }
};
}
std::vector<App*> makeUtilities(){return {new AlarmApp,new Calculator,new Calendar,new ListApp(true),new ListApp(false),new FilesApp(Kind::Library),new FilesApp(Kind::Files),new FilesApp(Kind::Player),new FilesApp(Kind::Navigation),new FilesApp(Kind::Stream),new SshApp,new ProbeApp(false),new ProbeApp(true),new FilesApp(Kind::Rss)};}
}
