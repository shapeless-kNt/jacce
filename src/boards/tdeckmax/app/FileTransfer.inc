// Called exclusively by the background copy worker. A cut never unlinks
// its source before a closed destination has been compared byte for byte.
bool copyFile(const std::string& source,const std::string& dest,bool cut){
 const std::string temp=dest+".jaccetmp";
 if(!utility::storagePath(temp))return false;
 File in,out;fs::FS *src,*dst;
 const char *from=drives::localPath(source),*tmp=drives::localPath(temp),*target=drives::localPath(dest);
 size_t size;
 {
  SharedSPILock bus;
  src=drives::filesystem(source);dst=drives::filesystem(dest);
  if(!src||!dst||dst->exists(target))return false;
  if(cut&&src==dst)return src->rename(from,target);
  if(dst->exists(tmp))return false;
  in=src->open(from,FILE_READ);if(!in||in.isDirectory())return false;
  size=in.size();
  out=dst->open(tmp,FILE_WRITE);if(!out)return false;
 }
 std::unique_ptr<uint8_t[]> buffer(new(std::nothrow) uint8_t[2048]);
 auto* block=buffer.get();
 bool ok=block!=nullptr;
 for(int pass=0;ok&&pass<2;++pass){
  if(pass){
   SharedSPILock bus;
   out.flush();out.close();in.close();
   in=src->open(from,FILE_READ);out=dst->open(tmp,FILE_READ);
   ok=in&&out&&in.size()==size&&out.size()==size;
  }
  for(size_t left=size;ok&&left&&running();){
   size_t n=std::min<size_t>(left,1024);
   {SharedSPILock bus(pdMS_TO_TICKS(100));
    if(!bus.locked()){vTaskDelay(1);continue;}
    ok=in.read(block,n)==n&&(pass?(out.read(block+1024,n)==n&&!memcmp(block,block+1024,n)):out.write(block,n)==n);
   }
   left-=n;vTaskDelay(1);
  }
  ok=ok&&running();
 }
 if(block)phonejournal::wipe(block,2048);
 SharedSPILock bus;in.close();out.close();
 if(!ok||!running()||dst->exists(target)||!dst->rename(tmp,target)){dst->remove(tmp);return false;}
 if(!cut)return true;
 auto check=dst->open(target,FILE_READ);
 bool valid=check&&check.size()==size;check.close();
 return valid&&running()&&src->remove(from);
}
__attribute__((noinline)) bool batchCopy(const Job& j){
 if(j.files.empty())return copyFile(j.target,j.dest,false);
 const auto prefix=j.dest.substr(0,j.dest.rfind('/')+1);
 // Reject conflicts before the first move. FAT names are case insensitive.
 std::vector<std::string> targets;
 for(auto& path:j.files){
  auto to=prefix+utility::leaf(path);
  if(!utility::storagePath(path)||utility::volumeRoot(path)||!utility::storagePath(to)||!running())return false;
  for(auto& t:targets)if(!strcasecmp(t.c_str(),to.c_str()))return false;
  {SharedSPILock bus;
   auto* src=drives::filesystem(path);auto* dst=drives::filesystem(to);
   if(!src||!dst||dst->exists(drives::localPath(to)))return false;
   auto check=src->open(drives::localPath(path),FILE_READ);
   if(!check||check.isDirectory())return false;
  }
  targets.push_back(std::move(to));
 }
 for(size_t i=0;i<targets.size();++i){
  if(!running()||!copyFile(j.files[i],targets[i],j.cut))return false;
  std::lock_guard<std::mutex> l(guard);output=std::to_string(i+1);
 }
 return true;
}
