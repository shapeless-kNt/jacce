// Called only by the owner of the AT parser. Do not start a second UART reader.
void Modem::serviceAudio(NativeAudio& a){
 using N=NativeAudio;
 audio_=&a;
 const bool active=state_==ModemState::Active&&call_.phase==CallPhase::Active&&
     !call_.local_hangup&&!mic_maybe_muted_&&!call_.ambiguous&&call_.session;
 const bool ready=a7682e_&&audioRevision_&&!powering_off_&&!supply_alarm_&&
      (state_==ModemState::Idle||active);
 a.supported=ready;
 a.leg=active?call_.session:0;
 if(audioStarted_&&(!ready||(audioToken_?a.leg!=audioToken_:inCall())))a.interrupted=true;
 if(a.status==N::Busy&&!queued(Cmd::Audio)){a.status=N::Failed;return;}
 if(a.status!=N::Request)return;
 const auto op=a.op;
 const bool browse=op>=N::Folder&&op<=N::FileDelete;
 if(browse&&(inCall()||!N::safeFolder(a.folder)||(op>=N::FileSize&&(!N::safeName(a.source)||a.folder.size()+a.source.size()>112)))){a.status=N::Failed;return;}
 const bool post=(op==N::Root||op==N::Size||op==N::Read||op==N::Delete||op==N::Check)&&
     a7682e_&&audioRevision_&&!powering_off_&&(state_==ModemState::Registering||state_==ModemState::Incoming);
 if(op!=N::Stop&&((!ready&&!post)||a.abort||
    ((op==N::Mixed||op==N::Local||op==N::Leg)&&
      (a.interrupted||a.token!=a.leg||(!a.token&&inCall())||(op==N::Mixed&&!a.token)||(op==N::Local&&a.token))))){
  a.status=N::Failed;return;
 }
 if(op==N::Tone&&(!a.token||a.leg!=a.token)){a.status=N::Failed;return;}
 if(op==N::Stop&&(state_==ModemState::Off||state_==ModemState::Error)){a.status=N::Failed;return;}
 if(pending_.active||reading_uart_||draining_power_||waking_||queued(Cmd::Audio))return;
 if(op!=N::Stop&&(!queue_.empty()&&(!inCall()||!std::all_of(queue_.begin(),queue_.end(),deferDuringCall))))return;
 if(dtr_high_){push(make(Cmd::WakeProbe),true);pump();return;}
 Command c;c.kind=Cmd::Audio;c.timeout_ms=2000;
 a.refused=false;a.used=0;a.value=0;audioLeft_=0;audioLF_=audioBad_=false;
 if(op>=N::Local&&op!=N::Stop&&!a.validFile()){a.status=N::Failed;return;}
 // B15 expects a filename relative to the verified C:/ directory for
 // FSATTRI and FSDEL. CREC and CFTRANTX still take the full path.
 const bool relative=op==N::Size||op==N::Delete;
 const std::string file=std::string("\"")+(relative?a.file+3:a.file)+"\"";
 switch(op){
 case N::MixedSupport:c.text="AT+CREC=?";c.prefix="+CREC:";break;
 case N::FileDelete:c.text="AT+FSDEL=\""+a.source+"\"";break;
 case N::Folder:c.text="AT+FSCD=\"C:/"+a.folder+"\"";c.prefix="+FSCD:";break;
 case N::Dirs:a.files.clear();c.text="AT+FSLS=1";c.prefix="+FSLS:";break;
 case N::Files:a.files.clear();c.text="AT+FSLS=2";c.prefix="+FSLS:";break;
 case N::FileSize:c.text="AT+FSATTRI=\""+a.source+"\"";c.prefix="+FSATTRI:";break;
 case N::Tone:c.text="AT+STTONE=1,16,200";break;
 case N::Check:c.text="AT+CREC?";c.prefix="+CREC:";break;
 case N::Space:c.text="AT+FSMEM";c.prefix="+FSMEM:";break;
 case N::Root:c.text="AT+FSCD?";c.prefix="+FSCD:";break;
 case N::Leg:c.text="AT+CLCC";c.prefix="+CLCC:";break;
 case N::Local:case N::Mixed:
  if(!audioChecked_||now_-checkedAt_>1500||checkedToken_!=a.token){a.status=N::Failed;return;}
  audioChecked_=false;audioStarted_=true;audioToken_=a.token;
  c.text=std::string(op==N::Mixed?"AT+CREC=3,":"AT+CREC=1,")+file;c.prefix="+CREC:";break;
 case N::Stop:c.text="AT+CREC=0";c.prefix="+CREC:";break;
 case N::Size:c.text="AT+FSATTRI="+file;c.prefix="+FSATTRI:";break;
 case N::FileRead:case N::Read:
  if(!a.want||a.want>sizeof a.bytes){a.status=N::Failed;return;}
  c.text="AT+CFTRANTX="+(op==N::FileRead?"\"c:/"+a.folder+a.source+"\"":file)+","+std::to_string(a.offset)+","+std::to_string(a.want);c.prefix="+CFTRANTX:";break;
 case N::Delete:c.text="AT+FSDEL="+file;break;
 default:a.status=N::Failed;return;
 }
 a.dispatched=true;a.status=N::Busy;
 send(std::move(c));
}
void Modem::audioResult(bool ok,const Pending& p){
 using N=NativeAudio;
 if(!audio_)return;
 auto& a=*audio_;
 if(a.status!=N::Busy)return;
 bool good=ok&&!audioBad_&&!audioLeft_&&!audioLF_;
 std::string_view v;
 if(p.cmd.prefix&&p.lines.size()==1)at::afterPrefix(p.lines.front(),p.cmd.prefix,v);
 switch(a.op){
 case N::Leg:{
  at::Clcc row;
  good=good&&(a.token?(p.lines.size()==1&&at::parseClcc(p.lines.front(),row)&&
    row.id>0&&row.mode==0&&row.stat==0&&!row.mpty&&row.dir==int(call_.incoming)&&
    (!call_.id||call_.id==row.id)&&call_.session==a.token&&
    (!row.number[0]||call_.number.empty()||callerNumber(row.number,row.type)==call_.number)):
    (p.lines.empty()&&!inCall()));
  audioChecked_=good;checkedAt_=now_;checkedToken_=a.token;break;
 }
 case N::Check:good&=v=="0";if(good)audioStarted_=false;break;
 case N::Root:good&=v=="C:/"||v=="c:/"||v=="C:\\"||v=="c:\\"||v=="C:"||v=="c:";break;
 case N::Mixed:case N::Local:good&=v==(a.op==N::Mixed?"3":"1");break;
 case N::Stop:good&=v=="0";if(good)audioStarted_=false;break;
 case N::Space:{
  uint32_t total=0,used=0;auto comma=v.find(',');
  good=good&&v.substr(0,3)=="C:("&&comma!=v.npos&&comma>3&&v.back()==')'&&
   N::number(v.substr(3,comma-3),total)&&N::number(v.substr(comma+1,v.size()-comma-2),used)&&total>used;
  if(good)a.value=total-used;
  break;
 }
 case N::Folder:{
  good=good&&v.size()>=3&&(v[0]=='C'||v[0]=='c')&&v[1]==':'&&v[2]=='/'&&
   (v.substr(3)==a.folder||(!a.folder.empty()&&v.substr(3)==std::string_view(a.folder).substr(0,a.folder.size()-1)));
  break;
 }
 case N::Dirs:case N::Files:
  good=good&&(p.lines.empty()||p.lines.front()==(a.op==N::Files?"+FSLS: FILES:":"+FSLS: SUBDIRECTORIES:"));
  if(p.lines.empty())break;
  if(good)a.files.assign(p.lines.begin()+1,p.lines.end());
  break;
 case N::FileSize:case N::Size:good=good&&N::number(v,a.value)&&a.value>0&&a.value<=4194304;break;
 case N::FileRead:case N::Read:good=good&&v=="0"&&a.used==a.want;break;
 case N::MixedSupport:good=good&&v.substr(0,5)=="(0-3)";break;
 case N::Tone:case N::FileDelete:case N::Delete:break;
 default:good=false;
 }
 audioLeft_=0;audioLF_=false;
 a.status=good?N::Done:N::Failed;
}
