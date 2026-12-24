// FilesApp only. The tree is flattened iteratively, so depth never consumes
// call stack. Only expanded folders keep a page of directory entries.
struct Branch {unsigned first=0;std::vector<Entry> children;};
struct Node {std::string full;Entry item;unsigned depth;int turn=0;};
std::map<std::string,Branch> expanded;
std::vector<std::string> marks,clip;
std::vector<Node> nodes;
std::string focus,pending;
bool openAfterCopy=false,selecting=false,moving=false,batch=false,modemUnlocked=false,modemWaiting=false;
unsigned window=0;
static bool remote(const std::string& p){return p.compare(0,5,"mod:/")==0;}
static bool drive(const std::string& p){return volumeRoot(p)||p=="mod:/";}
void collapse(const std::string& p){
 const auto prefix=joinPath(p,"");
 for(auto it=expanded.begin();it!=expanded.end();)
  if(it->first==p||it->first.compare(0,prefix.size(),prefix)==0)it=expanded.erase(it);
  else ++it;
}
void lockDrive(){
 if(modemUnlocked){
  collapse("mod:/");modemUnlocked=modemWaiting=false;nodes.clear();window=0;
  if(remote(focus))focus.clear();
  if(remote(file))file.clear();
  pending.clear();openAfterCopy=false;
 }
}
void modemRequest(const std::string& name,bool erase=false){
 if(!modemUnlocked||!shell::ownerUnlocked()||modemWaiting)return;
 if(!shell::backend().modemFiles(name,erase)){
  shell::toast(TR("Modem"),TR("Modem not ready or busy."));return;
 }
 pending=name;openAfterCopy=false;modemWaiting=true;invalidate();
}
void modemPage(){
 if(shell::backend().passcodeState()!=PasscodeState::Enrolled){w::label(body_,TR("Set a device PIN first."));return;}
 auto* pin=w::textarea(body_,"PIN",true);
 lv_textarea_set_password_mode(pin,true);lv_textarea_set_max_length(pin,32);
 w::button(w::buttonRow(body_),TR("Unlock"),[this,pin]{
  auto& b=shell::backend();
  bool ok=shell::ownerUnlocked()&&!b.passcodeWaitMs()&&b.unlock(lv_textarea_get_text(pin));
  lv_textarea_set_text(pin,"");
  if(!ok){shell::toast("PIN",TR("Access denied"));return;}
  PagedApp::onBack();modemUnlocked=true;focus="mod:/";modemRequest({});
 });
}
void modemDone(){
 using D=calls::ModemDrive;
 auto d=shell::backend().modemDrive();
 modemWaiting=false;
 if(d.state==D::Ready){
  auto& items=expanded[focus].children;items.clear();
  for(auto& n:d.folders)items.push_back({n,0,true});
  for(unsigned i=0;i<d.files.size();++i)
   items.push_back({d.files[i],i<d.sizes.size()?d.sizes[i]:UINT32_MAX,false});
 }else if(d.state==D::Deleted){
  parentFolder();auto& v=expanded[focus].children;
  v.erase(std::remove_if(v.begin(),v.end(),[this](auto& e){return e.name==leaf(pending);}),v.end());
  shell::toast(TR("Modem"),TR("Deleted"));
 }else if(d.state==D::Saved){
  collapse("/");
  if(openAfterCopy){
   file="/Modem/"+leaf(pending);openAfterCopy=false;launchFile();return;
  }
  shell::toast(TR("Saved"),"/Modem/"+leaf(pending));
 }else shell::toast(TR("Modem"),d.state==D::Exists?TR("File already exists"):TR("Failed"));
 invalidate();
}
void expand(std::string p,unsigned first=0){
 focus=p;
 if(remote(p)){
  if(!modemUnlocked){push(12);return;}
  modemRequest(joinPath(p,"").substr(5));return;
 }
 Branch b;b.first=first;
 if(!shell::backend().userList(p,first,b.children)){
  collapse(p);focus.clear();
  shell::toast(TR("Drive"),internalPath(p)?TR("Internal storage is unavailable. Use USB storage once to set it up."):TR("SD card unavailable"));
 }else{
  expanded[p]=std::move(b);
 }
 invalidate();
}
void reload(){
 if(!focus.empty()&&!remote(focus))expand(focus,expanded[focus].first);
}
void clipboard(bool move){
 focus.clear();moving=move;clip.swap(marks);marks.clear();selecting=false;invalidate();
}
void paste(){
 std::string msg=std::string(TR("Destination path"))+"\n"+focus+"\n";
 for(auto& s:clip)msg+="\n"+s;
 w::confirm(moving?TR("Move"):TR("Copy"),msg,TR("Paste"),[this]{
  if(!shell::backend().userPaste(clip,focus,moving)){failed();return;}
  job.claim(4);batch=true;push(9);
 });
}
void finishBatch(){
 unsigned count=std::min<size_t>(clip.size(),std::strtoul(job.result().c_str(),nullptr,10));
 if(moving){
  for(unsigned i=0;i<count;++i){
   const auto& src=clip[i];auto slash=src.rfind('/');
   auto dir=src.substr(0,slash==0||(slash==4&&internalPath(src))?slash+1:slash);
   auto it=expanded.find(dir);
   if(it!=expanded.end()){
    auto& v=it->second.children;
    v.erase(std::remove_if(v.begin(),v.end(),[&](auto& e){return e.name==leaf(src);}),v.end());
   }
  }
 }
 if(job.status()==2)clip.clear();else clip.erase(clip.begin(),clip.begin()+count);
 batch=false;reload();invalidate();
}
void parentFolder(){
 auto slash=file.rfind('/');
 focus=file.substr(0,slash==0||(slash==4&&(internalPath(file)||remote(file)))?slash+1:slash);
}
void exportModem(bool open){
 if(!shell::model().status.storage_ok){shell::toast(TR("Copy"),TR("No microSD card"));return;}
 w::confirm(open?TR("Open"):TR("Copy"),"/Modem/"+leaf(file)+"\n"+TR("Export creates an unencrypted copy on microSD. Anyone with access to the card may read it."),TR("Copy"),[this,open]{
  if(!modemUnlocked||!remote(file))return;
  modemRequest(file.substr(5));openAfterCopy=open&&modemWaiting;
 });
}
void properties(const Entry& e){
 std::string info=file+"\n";
 info+=e.directory?TR("Folder"):extension(file);
 if(!e.directory)info+=e.size==UINT32_MAX?"   -":"   "+std::to_string(e.size)+" B";
 char date[32]="-";std::time_t t=e.modified;std::tm tm{};
 if(t>0&&localtime_r(&t,&tm))std::strftime(date,sizeof date,"%d/%m/%Y %H:%M",&tm);
 info+="\n"+std::string(TR("Modified"))+"  "+date+"\n"+TR("Created")+"  -";
 if(remote(file)){
  w::Fn openModem;
  if(known())openModem=[this]{exportModem(true);};
  w::fileActions(info,{
   {TR("Open"),openModem},
   {TR("Copy to microSD"),[this]{exportModem(false);}},
   {TR("Delete from modem"),[this]{
    w::confirm(TR("Delete from modem"),file+"\n"+TR("This is irreversible. Deleting a system file may disable modem functions."),TR("Delete"),[this]{modemRequest(file.substr(5),true);});
   }}
  });return;
 }
 w::Fn rename=[this]{draft=leaf(file);push(5);};
 w::Fn erase=[this]{w::confirm(TR("Delete"),file+"\n"+TR("This cannot be undone."),TR("Delete"),[this]{
  if(!shell::backend().userDelete(file)){failed();return;}
  parentFolder();collapse(file);reload();
 });};
 if(e.directory){
  w::Fn pasteHere;
  if(!clip.empty()&&!selecting&&!batch)pasteHere=[this]{expand(file);if(focus==file)paste();};
  w::fileActions(info,{
   {TR("Paste"),pasteHere},
   {TR("New folder"),[this]{expand(file);if(focus==file){path=file;draft.clear();push(2);}}},
   {TR("Rename"),rename},{TR("Delete"),erase}
  });return;
 }
 w::Fn launch;
 if(known())launch=[this]{launchFile();};
 w::fileActions(info,{
  {TR("Open"),launch},{TR("Rename"),rename},
  {TR("Copy"),[this]{marks={file};clipboard(false);}},
  {TR("Cut"),[this]{marks={file};clipboard(true);}},
  {TR("Delete"),erase},{TR("Copy as"),[this]{draft=file+".copy";push(6);}}
 });
}
static void glyph(lv_event_t* ev){
 static constexpr uint16_t icons[][16]={
  {0,0x1ff8,0x2004,0x2004,0x4002,0x4002,0x8001,0xffff,0x8001,0x8fe1,0x800d,0x8001,0xffff},
  {0,0x400,0xe00,0x400,0x400,0x40e,0x40e,0x47e,0x47e,0x7fe,0x7fe,0xffff,0x8001,0xb001,0xffff},
  {0x1ffe,0x2556,0x4556,0x8556,0x8006,0x8002,0xbffa,0xa00a,0xa00a,0xafea,0xa00a,0xafea,0xa00a,0xbffa,0xfffe},
  {0,0,0x7c00,0x8200,0x81fe,0x8001,0xffff,0xffff,0xffff,0xffff,0xffff,0xffff,0xffff,0x7ffe},
  {0,0,0x7c00,0x8200,0x81fc,0x8004,0x9fff,0x9001,0xa002,0xa002,0xc004,0xc004,0x8008,0xfff8},
  {0x3fc0,0x2060,0x2050,0x2048,0x207c,0x2004,0x2fe4,0x2004,0x2ff4,0x2004,0x2fc4,0x2004,0x2004,0x3ffc},
  {0,0x000e,0x00fe,0x0ffe,0x0fc6,0x0c06,0x0c06,0x0c06,0x0c3e,0x0c7e,0x3c7c,0x7c38,0x7800,0x3000},
  {0x3ffc,0x2104,0x2084,0x2104,0x2084,0x2104,0x2084,0x23c4,0x2244,0x23c4,0x2004,0x2004,0x2004,0x3ffc},
  {0,0x07e0,0x0c30,0x1818,0x1818,0x1818,0x3ffc,0x3ffc,0x3e7c,0x3e7c,0x3e7c,0x3ffc,0x3ffc,0x3ffc}
 };
 auto bits=uintptr_t(lv_event_get_user_data(ev));
 auto* obj=lv_event_get_target(ev);auto* ctx=lv_event_get_draw_ctx(ev);
 lv_area_t a;lv_obj_get_coords(obj,&a);
 lv_draw_rect_dsc_t d;lv_draw_rect_dsc_init(&d);d.bg_opa=LV_OPA_COVER;d.bg_color=lv_obj_get_style_text_color(obj,0);
 auto line=[&](int x,int y,int w,int h){
  lv_area_t b;lv_area_set(&b,a.x1+x,a.y1+y,a.x1+x+w-1,a.y1+y+h-1);lv_draw_rect(ctx,&d,&b);
 };
 int depth=(bits>>8),x=6+depth*10,h=lv_area_get_height(&a),y=h/2;
 if(depth){line(x-5,0,1,y+1);line(x-5,y,5,1);}
 if(bits&16){
  line(x,y-5,11,1);line(x,y+5,11,1);line(x,y-5,1,11);line(x+10,y-5,1,11);
  if(!(bits&64)||bits&32)line(x+2,y,7,1);
  if(!(bits&32)&&!(bits&64))line(x+5,y-3,1,7);
  if((bits&96)==96){line(x+2,y-2,7,5);}
 }else line(x,y,10,1);
 for(int j=0;j<16;++j){
  auto row=icons[bits&15][j];
  for(int k=0;k<16;){
   int start=k;while(k<16&&(row&(0x8000>>k)))++k;
   if(k>start)line(x+16+start,y-8+j,k-start,1);
   ++k;
  }
 }
}
bool known()const{return viewer(file)!=Kind::Files||extension(file)==".zip";}
void launchFile(){
 auto target=viewer(file);
 if(target==Kind::Files){parentFolder();pages.clear();pos=0;path=focus;push(1);return;}
 requestedFile=file;requestedKind=target;
 shell::openApp(target==Kind::Player?"player":target==Kind::Library?"library":"navigation");
}
void pick(unsigned i,bool held){
 if(i>=nodes.size()||modemWaiting||batch)return;
 auto& n=nodes[i];auto& p=n.full;
 if(n.turn){
  auto page=expanded[p].first+n.turn;
  unsigned parent=i;
  while(parent&&nodes[parent].depth>=n.depth)--parent;
  window=parent/24*24;
  expand(p,page);replace(0);return;
 }
 if(held&&n.depth&&n.item.directory){
  if(remote(p)){w::fileActions(p+"\n"+TR("Folder"),{{TR("Open"),[this,i]{pick(i,false);}}});return;}
  file=p;properties(n.item);return;
 }
 if(n.item.directory){
  if(expanded.count(p)){
   if(focus==p||clip.empty()){
    if(remote(p)&&drive(p))lockDrive();else collapse(p);
    focus.clear();invalidate();
   }else{focus=p;invalidate();}
  }else expand(p);
 }else if(!held&&selecting&&!remote(p)){
  auto it=std::find(marks.begin(),marks.end(),p);
  if(it==marks.end())marks.push_back(p);else marks.erase(it);
  invalidate();
 }else{
  file=p;
  if(!held&&known()){if(remote(p))exportModem(true);else launchFile();}
  else properties(n.item);
 }
}
void tools(unsigned i){
 auto& n=nodes[i];
 auto* bar=w::buttonRow(body_);
 lv_obj_set_style_pad_hor(bar,0,0);
 if(remote(focus)){
  w::compact(bar,TR("Refresh"),[this]{collapse(focus);expand(focus);},102);
  lv_obj_set_width(w::label(bar,byteCount(shell::backend().modemDrive().free),theme::kFontSmall,false),LV_SIZE_CONTENT);return;
 }
 w::Fn pasteFn;
 if(!clip.empty()&&!selecting&&!batch)pasteFn=[this]{paste();};
 w::compact(bar,TR("Paste"),pasteFn,65);
 w::compact(bar,TR("New folder"),[this]{path=focus;draft.clear();push(2);},94);
 w::compact(bar,drive(focus)?TR("Refresh"):TR("Details"),[this,i]{
  if(drive(focus)){reload();return;}
  file=focus;properties(nodes[i].item);
 },64);
 if(n.item.directory&&expanded[focus].children.empty()&&!expanded[focus].first)
  w::label(body_,TR("No files"),theme::kFontSmall);
}
void treeRow(unsigned i){
 auto& n=nodes[i];auto& e=n.item;
 bool root=!n.depth,active=n.full==focus&&!n.turn;
 bool check=selecting&&!remote(n.full)&&!e.directory&&!n.turn;
 bool on=check?std::find(marks.begin(),marks.end(),n.full)!=marks.end():expanded.count(n.full)>0;
 unsigned depth=std::min(n.depth,7u);
 auto* b=w::button(body_,e.name,w::Fn{},active||(check&&on));
 w::on(b,LV_EVENT_SHORT_CLICKED,[this,i]{pick(i,false);});
 w::on(b,LV_EVENT_LONG_PRESSED,[this,i]{pick(i,true);});
 if(active||(check&&on)){
  lv_obj_set_style_bg_color(b,theme::ink(),0);
  lv_obj_set_style_text_color(b,theme::paper(),0);
 }
 lv_obj_set_style_pad_all(b,0,0);
 lv_obj_set_size(b,LV_PCT(100),root?40:32);
 lv_obj_set_style_radius(b,root?5:0,0);lv_obj_set_style_border_width(b,root?1:0,0);
 auto* l=lv_obj_get_child(b,0);
 int left=44+depth*10;
 lv_obj_set_style_text_font(l,root?theme::kFontEmphasis:theme::kFontSmall,0);
 lv_obj_set_style_text_align(l,LV_TEXT_ALIGN_LEFT,0);
 lv_label_set_long_mode(l,LV_LABEL_LONG_DOT);
 int reserve=0;
 if(!e.directory&&!n.turn&&e.size!=UINT32_MAX){
  char buf[18];unsigned val=e.size,unit=0;
  while(val>=1024){val/=1024;++unit;}
  std::snprintf(buf,sizeof buf,"%u %c",val,"BKMG"[unit]);
  auto* size=lv_label_create(b);lv_label_set_text(size,buf);
  auto* font=theme::fontFor(theme::selectedFontPack(),theme::FontRole::Small,0);
  lv_obj_set_style_text_font(size,font,0);
  lv_obj_align(size,LV_ALIGN_RIGHT_MID,-8,0);
  reserve=lv_txt_get_width(buf,std::strlen(buf),font,0,LV_TEXT_FLAG_NONE)+7;
 }
 lv_obj_set_width(l,std::max(28,220-left-reserve));
 lv_obj_align(l,LV_ALIGN_LEFT_MID,left,0);
 unsigned icon=root?(remote(n.full)?(modemUnlocked?1:8):n.full=="/"?2:0):
  e.directory?(on?4:3):viewer(n.full)==Kind::Player?6:extension(n.full)==".zip"?7:5;
 unsigned bits=icon|(check||e.directory?16:0)|(on?32:0)|(check?64:0)|(depth<<8);
 lv_obj_add_event_cb(b,glyph,LV_EVENT_DRAW_MAIN_END,reinterpret_cast<void*>(uintptr_t(bits)));
 if(active&&e.directory&&!modemWaiting&&on&&!selecting)tools(i);
}
void tree(lv_obj_t* pg){
 w::header(pg,name(),selecting?TR("Cancel"):TR("Select"),[this]{marks.clear();selecting=!selecting;invalidate();});
 body_=w::scrollBody(pg);lv_obj_set_style_pad_hor(body_,4,0);lv_obj_set_style_pad_row(body_,2,0);
 nodes={{"int:/",{TR("Internal"),0,true},0},{"mod:/",{TR("Modem"),0,true},0},{"/",{"microSD",0,true},0}};
 for(unsigned i=0;i<nodes.size();++i){
  if(!nodes[i].item.directory)continue;
  auto it=expanded.find(nodes[i].full);if(it==expanded.end())continue;
  auto& dir=it->first;auto& b=it->second;unsigned depth=nodes[i].depth+1;
  std::vector<Node> next;
  if(b.first)next.push_back({dir,{TR("Previous")},depth,-24});
  for(bool dirs:{true,false})for(auto& e:b.children)if(e.directory==dirs)next.push_back({joinPath(dir,e.name),e,depth});
  if(!remote(dir)&&b.children.size()==24)next.push_back({dir,{TR("Next")},depth,24});
  nodes.insert(nodes.begin()+i+1,std::make_move_iterator(next.begin()),std::make_move_iterator(next.end()));
 }
 constexpr unsigned limit=24;
 if(window>=nodes.size())window=(nodes.size()-1)/limit*limit;
 if(window)w::button(body_,TR("Previous"),[this]{window-=24;replace(0);});
 for(unsigned i=window;i<nodes.size()&&i<window+limit;++i)treeRow(i);
 if(nodes.size()>window+limit)w::button(body_,TR("Next"),[this]{window+=24;replace(0);});
 if(nodes.size()==3&&!modemWaiting&&expanded.empty()){
  auto* hint=w::label(body_,TR("Tap to open. Hold for details and actions."),theme::kFontSmall);
  lv_obj_set_style_pad_top(hint,14,0);
 }
 if(modemWaiting)w::label(pg,TR("Please wait..."),theme::kFontSmall);
 else if(selecting){
  auto* bar=w::buttonRow(pg);
  lv_obj_set_width(w::label(bar,std::to_string(marks.size()),theme::kFontSmall,false),LV_SIZE_CONTENT);
  for(bool move:{false,true}){
   w::Fn action;if(!marks.empty())action=[this,move]{clipboard(move);};
   w::compact(bar,move?TR("Cut"):TR("Copy"),action,86);
  }
 }else if(!clip.empty()){
  auto* bar=w::buttonRow(pg);
  lv_obj_set_width(w::label(bar,std::string(moving?TR("Cut"):TR("Copy"))+"  "+std::to_string(clip.size()),theme::kFontSmall,false),LV_SIZE_CONTENT);
  w::compact(bar,TR("Cancel"),[this]{clip.clear();invalidate();},88);
 }
}
