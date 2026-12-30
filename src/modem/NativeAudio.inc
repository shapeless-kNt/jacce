namespace {
enum CapabilityTest : uint8_t {Radio=1, Directory, Memory, Listing, Attributes, Download, Removal, Recorder, Tone};
struct CapabilityQuery { const char* text; const char* prefix; };
// Test forms have no filename, payload or side effects. In particular,
// FSDEL=? is the documented syntax query, never a request to delete a file.
constexpr CapabilityQuery queries[] = {
 {"AT+CNMP=?", "+CNMP:"}, {"AT+FSCD?", "+FSCD:"}, {"AT+FSMEM", "+FSMEM:"},
 {"AT+FSLS=?", "+FSLS:"}, {"AT+FSATTRI=?", "+FSATTRI:"}, {"AT+CFTRANTX=?", "+CFTRANTX:"},
 {"AT+FSDEL=?", "+FSDEL:"}, {"AT+CREC=?", "+CREC:"}, {"AT+STTONE=?", "+STTONE:"}
};
// CGMR may omit the Vxx field or include a full product suffix. A
// substring in diagnostic text must never select the modem file API.
bool mediaRevision(std::string_view rev){
 if(rev.size()==32||rev.size()==35){
  if(rev.substr(rev.size()-18,9)!="_A7682E_V"||
     rev.find_first_not_of("0123456789",rev.size()-9)!=rev.npos)return false;
  rev.remove_suffix(18);
 }
 if(rev.size()!=14&&rev.size()!=17)return false;
 const auto suffix=rev.substr(rev.size()-7);
 if(rev[0]!='A'||rev[4]!='B'||(suffix!="A7682M7"&&suffix!="A7682M6"))return false;
 for(size_t i=1;i<rev.size()-7;++i){
  if(i==4)continue;
  if(i==7?rev[i]!='V':rev[i]<'0'||rev[i]>'9')return false;
 }
 return true;
}
bool fileSyntax(std::string_view value){
 return value=="[{non-ascii}]\"FILEPATH\""||value=="\"FILEPATH\""||value=="FILEPATH";
}
bool recordingRange(std::string_view value,char mode){
 return value.size()>=5 && value.substr(0,3)=="(0-" && value[3]>=mode && value[3]<='3' &&
        value[4]==')' && (value.size()==5 || (value[5]==','&&fileSyntax(value.substr(6))));
}
}

void Modem::resetCapabilities(){
 capabilities_=probed_=probeStep_=probeFiles_=0;
 qualifiedAudio_=audioChecked_=false;
 if(audio_){
  audio_->idle=false;audio_->supported=false;audio_->leg=0;
  audio_->capabilities=0;audio_->probed=0;
  if(audioStarted_)audio_->interrupted=true;
 }
 audioStarted_=false;
}

void Modem::probeCapabilities(){
 // Run only when the AT channel is already awake and free. Never queue
 // a batch ahead of an incoming call, SMS or pending mode transition.
 if(!probeStep_||pending_.active||!queue_.empty()||reading_uart_||waking_||dtr_high_||
    consecutive_timeouts_||draining_power_||ri_scan_pending_||standby_||snapshot_.active||
    pdp_.busy||scan_.step!=ScanOp::None||muxPending()||audioStarted_||
    (hold_awake_&&!mux_ready_)||now_-last_activity_<80)return;
 const auto& query=queries[probeStep_-1];
 Command c;
 c.kind=Cmd::Capability;c.text=query.text;c.prefix=query.prefix;
 c.client=reader_.droppedLines();c.timeout_ms=1000;
 send(std::move(c));
}

void Modem::capabilityResult(const Pending& p,const Result& r){
 using N=NativeAudio;
 // A silent test must never trigger power cycling or lend its late OK
 // to another probe. Wait for a distinct, read-only response first.
 if(r.final==at::Final::None){
  probeStep_=0;
  if(!inCall()&&!powering_off_&&!supply_alarm_){
   auto sync=make(Cmd::HealthProbe);
   sync.text="AT+CSQ";sync.prefix="+CSQ:";
   send(std::move(sync));
  }
  return;
 }
 if(!probeStep_||state_!=ModemState::Idle)return;
 if(p.cancelled||reader_.droppedLines()!=p.cmd.client){probeStep_=0;return;}
 std::string_view value;
 const bool ok=r.ok()&&p.lines.size()==1&&at::afterPrefix(p.lines.front(),p.cmd.prefix,value);
 const bool plain=r.ok()&&p.lines.empty();
 uint32_t mask=0,yes=0,unused;
 switch(probeStep_){
  case Radio:
   if(ok&&(value=="(2,13,38)"||value=="(2,38)")){
    mask=N::Gsm|N::Lte;yes=value=="(2,38)"?N::Lte:mask;
   }
   break;
  case Directory: if(ok&&N::root(value))probeFiles_|=1;break;
  case Memory: if(ok&&N::space(value,unused))probeFiles_|=2;break;
  case Listing:
   mask=N::Drive;
   if(probeFiles_==3&&ok&&value=="(0-2)")yes=mask;
   break;
  case Attributes: if(plain)probeFiles_|=4;break;
  case Download:
   mask=N::Copy;
   if((capabilities_&N::Drive)&&(probeFiles_&4)&&(plain||(ok&&fileSyntax(value))))yes=mask;
   break;
  case Removal:
   mask=N::Erase;
   if((capabilities_&N::Drive)&&plain)yes=mask;
   break;
  case Recorder:
   mask=N::Note|N::Record;
   if((capabilities_&(N::Copy|N::Erase))==(N::Copy|N::Erase)&&ok&&recordingRange(value,'1')){
    yes=N::Note;
    if(recordingRange(value,'3'))yes|=N::Record;
   }
   break;
  case Tone:
   mask=N::Beep;
   if(ok&&value=="(0-1),(1-8,16-20),(50-15300000)")yes=mask;
   break;
 }
 capabilities_|=yes;
 probed_|=qualifiedAudio_&&probeStep_!=Radio?yes:mask;
 if(++probeStep_>sizeof(queries)/sizeof(queries[0]))probeStep_=0;
}

// Called only by the owner of the AT parser. Do not start a second UART reader.
void Modem::serviceAudio(NativeAudio& a){
 using N=NativeAudio;
 audio_=&a;
 const bool active=state_==ModemState::Active&&call_.phase==CallPhase::Active&&
     !call_.local_hangup&&!mic_maybe_muted_&&!call_.ambiguous&&call_.session;
 const bool ready=a7682e_&&!powering_off_&&!supply_alarm_&&
      (state_==ModemState::Idle||active);
 const uint32_t live=capabilities_|(mux_ready_?N::Mux:0u)|(digest_valid_?N::Sim:0u)|
     (clvl_known_?N::Volume:0u);
 const bool online=a7682e_&&state_!=ModemState::Off&&state_!=ModemState::Error&&!powering_off_;
 const uint32_t caps=online?(live|(qualifiedAudio_?N::Media:0u)):0;
 a.capabilities=caps;
 a.probed=online?(probed_|live):0;
 a.idle=ready&&!active;
 a.supported=ready&&(caps&N::Record);
 a.leg=active?call_.session:0;
 if(audioStarted_&&(!ready||(audioToken_?a.leg!=audioToken_:inCall())))a.interrupted=true;
 if(a.status==N::Free&&ready&&!active)probeCapabilities();
 if(a.status==N::Busy&&!queued(Cmd::Audio)){a.status=N::Failed;return;}
 if(a.status!=N::Request)return;
 const auto op=a.op;
 const bool browse=op>=N::Folder&&op<=N::FileDelete;
 const uint32_t need=op==N::FileDelete||op==N::Delete?N::Erase:
    op==N::Read||op==N::FileRead?N::Copy:op==N::Tone?N::Beep:
    op==N::Mixed||op==N::MixedSupport?N::Record:op==N::Local?N::Note:N::Drive;
 if(op!=N::Stop&&!(caps&need)){a.status=N::Failed;return;}
 if(browse&&(inCall()||!N::safeFolder(a.folder)||(op>=N::FileSize&&(!N::safeName(a.source)||a.folder.size()+a.source.size()>112)))){a.status=N::Failed;return;}
 const bool post=(op==N::Root||op==N::Size||op==N::Read||op==N::Delete||op==N::Check)&&
     a7682e_&&!powering_off_&&(state_==ModemState::Registering||state_==ModemState::Incoming);
 if(op!=N::Stop&&((!ready&&!post)||a.abort||
    ((op==N::Mixed||op==N::Local||op==N::Leg)&&
      (a.interrupted||a.token!=a.leg||(!a.token&&inCall())||(op==N::Mixed&&!a.token)||(op==N::Local&&a.token))))){
  a.status=N::Failed;return;
 }
 if(op==N::Tone&&(!a.token||a.leg!=a.token)){a.status=N::Failed;return;}
 if(op==N::Stop&&(!audioStarted_||audioToken_!=a.token||state_==ModemState::Off||state_==ModemState::Error)){
  a.status=N::Failed;return;
 }
 if(pending_.active||reading_uart_||draining_power_||waking_||queued(Cmd::Audio))return;
 if(op!=N::Stop&&(!queue_.empty()&&(!inCall()||!std::all_of(queue_.begin(),queue_.end(),deferDuringCall))))return;
 if(dtr_high_){push(make(Cmd::WakeProbe),true);pump();return;}
 Command c;c.kind=Cmd::Audio;c.timeout_ms=2000;
 a.refused=false;a.used=0;a.value=0;audioLeft_=0;audioLF_=audioBad_=false;
 if(op>=N::Local&&op!=N::Stop&&!a.validFile()){a.status=N::Failed;return;}
 // Use a filename relative to the verified C:/ directory for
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
 case N::Root:good&=N::root(v);break;
 case N::Mixed:case N::Local:
  if(a.refused)audioStarted_=false;
  good&=v==(a.op==N::Mixed?"3":"1");break;
 case N::Stop:good&=v=="0";if(good)audioStarted_=false;break;
 case N::Space:good=good&&N::space(v,a.value);break;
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
 case N::MixedSupport:good=good&&recordingRange(v,'3');break;
 case N::Tone:case N::FileDelete:case N::Delete:break;
 default:good=false;
 }
 audioLeft_=0;audioLF_=false;
 a.status=good?N::Done:N::Failed;
}
