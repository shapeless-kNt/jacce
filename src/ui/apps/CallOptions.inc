CallArchive archive;
calls::Policy pref;
void storeCall(calls::Policy next){
 if(!shell::backend().callPolicy(next,true))shell::toast(TR("Call recording"),TR("Set a device PIN first."));
 invalidate();
}
void modeCall(unsigned mode){
 auto next=pref;next.accepted=true;next.mode=mode;
 if(mode==2)w::confirm(TR("Automatic"),TR("Automatic recording can start on eligible calls. Verify permissions for each situation."),TR("Confirm"),[this,next]{storeCall(next);});
 else storeCall(next);
}
void recordOptions(lv_obj_t* pg,const Page& page){
 auto& be=shell::backend();pref={};be.callPolicy(pref,false);
 beginPage(pg,TR("Call recording"));
 if(page.kind==kCallNotice){
  w::label(body_,TR("Call recording\n\nRecording telephone conversations is subject to applicable laws and may require the prior consent of all participants.\n\nUse this feature only for lawful purposes and make sure you have obtained all necessary permissions.\n\nYou are responsible for the use, storage and any sharing of recordings.\n\nRecordings are stored exclusively on the device."),theme::kFontSmall);
  w::label(body_,TR("The modem keeps temporary unencrypted audio. A reset can leave a copy. Both voices must be checked on a test call."),theme::kFontSmall);
  w::button(w::buttonRow(body_),TR("Cancel"),[this]{onBack();});
  if(page.arg){
   auto* b=w::button(w::buttonRow(body_),TR("I understand and accept"),[this,mode=page.arg]{onBack();modeCall(mode);});
   lv_obj_set_width(b,210);lv_obj_set_style_text_font(lv_obj_get_child(b,0),theme::kFontSmall,0);
  }
  return;
 }
 if(page.kind==kCallRules){
  w::label(body_,TR("Prior permission may not suffice for every call. Use the exact number, including the country code."),theme::kFontSmall);
  unsigned count=0;
  if(page.arg)w::valueRow(body_,TR("Previous"),"",[this,i=page.arg]{replace(kCallRules,i-8);});
  for(auto& c:shell::model().contacts){
   auto n=calls::exact(c.phone);auto id=c.id;
   if(!id||n.empty()||count++<page.arg)continue;
   if(count>page.arg+8){w::valueRow(body_,TR("Next"),"",[this,i=page.arg]{replace(kCallRules,i+8);});break;}
   const auto* r=pref.find(id,n);const bool selected=r&&r->selected,granted=r&&r->authorized;
   w::label(body_,c.name+" "+n,theme::kFontSmall);
   auto apply=[this,id,n](bool sel,bool grant){
    auto p=pref;
    auto& v=p.rules;
    v.erase(std::remove_if(v.begin(),v.end(),[id](auto& r){return r.id==id;}),v.end());
    if(sel||grant)v.push_back({id,n,sel,grant});
    storeCall(p);
   };
   option(body_,TR("Selected"),onOff(selected),[=]{apply(!selected,granted);});
   option(body_,TR("Prior permission"),onOff(granted),[=]{
    if(granted)apply(selected,false);
    else w::confirm(TR("Prior permission"),TR("I confirm permission was explicitly granted for this number. I can revoke it here."),TR("Confirm"),[=]{apply(selected,true);});
   });
  }
  if(!pref.rules.empty())w::button(w::buttonRow(body_),TR("Revoke all"),[this]{
   w::confirm(TR("Revoke all"),TR("Remove all selections and prior permissions?"),TR("Confirm"),[this]{auto p=pref;p.rules.clear();storeCall(p);});
  });
  return;
 }
 const char* modes[]={TR("Disabled"),TR("Manual"),TR("Automatic")};
 option(body_,TR("Mode"),modes[pref.mode],[this]{
  w::choose(TR("Mode"),{
   {TR("Disabled"),[this]{if(pref.accepted)modeCall(0);}},
   {TR("Manual"),[this]{if(!pref.accepted)push(kCallNotice,1);else modeCall(1);}},
   {TR("Automatic"),[this]{if(!pref.accepted)push(kCallNotice,2);else modeCall(2);}}
  });
 });
 link(body_,TR("Legal notice"),"",kCallNotice);
 if(be.passcodeState()!=PasscodeState::Enrolled)w::label(body_,TR("Set a device PIN first."),theme::kFontSmall);
 if(!be.callStatus().supported)w::label(body_,TR("Compatible modem unavailable"),theme::kFontSmall);
 if(!shell::model().status.storage_ok)w::label(body_,TR("Insert a microSD card to record voice notes."),theme::kFontSmall);
 if(!pref.accepted)return;
 sectionTitle(TR("Safety"));
 auto choosePolicy=[this](const char* title, unsigned selected, std::vector<std::string> values,
                          void (*set)(decltype(pref)&, unsigned)){
  option(body_,title,values.at(selected),[this,title,selected,values,set]{
   std::vector<std::pair<std::string,w::Fn>> choices;
   for(unsigned i=0;i<values.size();++i){
    choices.emplace_back((selected==i?LV_SYMBOL_OK " ":"")+values[i],[this,selected,i,set]{
     if(selected==i)return;
     auto p=pref;
     set(p,i);
     if(p.retention!=pref.retention && p.days())
      w::confirm(TR("Keep"),std::to_string(p.days())+" "+TR("days")+". "+TR("Older recordings will be deleted permanently."),TR("Confirm"),[this,p]{storeCall(p);});
     else storeCall(p);
    });
   }
   w::choose(title,choices);
  });
 };
 choosePolicy(TR("Automatic"),pref.filter,
    {TR("All authorized calls"),TR("Incoming only"),TR("Outgoing only"),TR("Unknown numbers"),TR("Selected contacts"),TR("Except selected contacts")},
    [](decltype(pref)& p,unsigned v){p.filter=v;});
 link(body_,TR("Permissions"),std::to_string(pref.rules.size()),kCallRules);
 option(body_,TR("Confirm each call"),onOff(pref.confirm),[this]{
  auto p=pref;p.confirm=!p.confirm;
  if(!p.confirm)w::confirm(TR("Confirm each call"),TR("Skip confirmation for explicitly authorized numbers? Prior permission may not suffice in every situation."),TR("Confirm"),[this,p]{storeCall(p);});
  else storeCall(p);
 });
 option(body_,TR("Exclude emergency numbers"),onOff(pref.exclude),[this]{auto p=pref;p.exclude=!p.exclude;storeCall(p);});
 option(body_,TR("Local tone"),onOff(pref.beep),[this]{auto p=pref;p.beep=!p.beep;storeCall(p);});
 w::label(body_,TR("The local tone depends on modem support. It does not establish consent."),theme::kFontSmall);
 sectionTitle(TR("Quality & storage"));
 option(body_,TR("Audio quality"),pref.amr?TR("AMR · Compact"):TR("WAV · PCM"),[this]{
  w::choose(TR("Audio quality"),{
   {TR("AMR · Compact"),[this]{auto p=pref;p.amr=true;storeCall(p);}},
   {TR("WAV · PCM"),[this]{auto p=pref;p.amr=false;storeCall(p);}}
  });
 });
 w::label(body_,TR("Mode 3 requests both voices. AMR saves space. WAV uses uncompressed audio. Pause saves a separate file. R starts or stops, P pauses."),theme::kFontSmall);
 info(body_,TR("Encryption"),"AES-256-GCM");
 std::vector<std::string> quota,keep;
 for(unsigned i=0;i<5;++i){
  auto p=pref;p.quota=i;p.retention=i;
  quota.push_back(std::to_string(p.limit()>>20)+" MiB");
  keep.push_back(p.days()?std::to_string(p.days())+" "+TR("days"):TR("Forever"));
 }
 choosePolicy(TR("Limit"),pref.quota,quota,[](decltype(pref)& p,unsigned v){p.quota=v;});
 choosePolicy(TR("Keep"),pref.retention,keep,[](decltype(pref)& p,unsigned v){p.retention=v;});
}
