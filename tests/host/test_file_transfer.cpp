// Exercise the firmware's actual transfer loops with two host volumes.
#include "ui/UtilityCore.h"
#include <cassert>
#include <filesystem>
#include <fstream>
#include <mutex>
#include <strings.h>
#include <unistd.h>
namespace utility=jacce::utility;
namespace disk=std::filesystem;
static bool cancelled,corrupt;
static int ticks;
static bool running(){return !cancelled;}
static void vTaskDelay(int){if(ticks&&!--ticks)cancelled=true;}
static int pdMS_TO_TICKS(int n){return n;}
struct SharedSPILock {explicit SharedSPILock(int=0){} bool locked(){return true;}};
namespace phonejournal {void wipe(void* p,size_t n){std::memset(p,0,n);}}
enum Access {FILE_READ,FILE_WRITE};
struct File {
 disk::path path;
 std::fstream f;
 explicit operator bool()const{return f.is_open()&&bool(f);}
 bool isDirectory(){return disk::is_directory(path);}
 size_t size(){return disk::file_size(path);}
 void flush(){f.flush();}
 void close(){f.close();}
 size_t read(uint8_t* b,size_t n){f.read((char*)b,n);return f.gcount();}
 size_t write(uint8_t* b,size_t n){
  if(corrupt&&n)b[0]^=1;
  f.write((char*)b,n);return f?n:0;
 }
};
namespace fs {
 struct FS{
  disk::path root;
  File open(const char* s,Access a=FILE_READ){
   auto p=root/(s+1);
   return {p,std::fstream(p,std::ios::binary|(a==FILE_READ?std::ios::in:std::ios::out))};
  }
  bool exists(const char* s){return disk::exists(root/(s+1));}
  bool rename(const char* a,const char* b){
   std::error_code ec;disk::rename(root/(a+1),root/(b+1),ec);return !ec;
  }
  bool remove(const char* s){return disk::remove(root/(s+1));}
 };
}
namespace drives {
 fs::FS sd,internal;
 const char* localPath(const std::string& p){return p.c_str()+(utility::internalPath(p)?4:0);}
 fs::FS* filesystem(const std::string& p){return utility::internalPath(p)?&internal:&sd;}
}
struct Job {std::string target,dest;std::vector<std::string> files;bool cut;};
static std::mutex guard;
static std::string output;
#include "boards/tdeckmax/app/FileTransfer.inc"
int main(){
 char base[]="/tmp/jacce-files-XXXXXX";
 assert(mkdtemp(base));
 auto sd=drives::sd.root=disk::path(base)/"sd";
 auto in=drives::internal.root=disk::path(base)/"int";
 disk::create_directories(sd/"out");disk::create_directories(in/"sub");
 std::string data(4097,'a');data[80]=0;data[4096]='z';
 std::ofstream(in/"a")<<data;std::ofstream(in/"b")<<"B";
 Job j{"int:/a","/out/a",{"int:/a","int:/b"},true};
 std::ofstream(sd/"out/b")<<"existing";
 assert(!batchCopy(j)&&disk::exists(in/"a")&&!disk::exists(sd/"out/a"));
 disk::remove(sd/"out/b");
 ticks=1;assert(!batchCopy(j)&&disk::exists(in/"a")&&disk::is_empty(sd/"out"));
 cancelled=false;corrupt=true;
 assert(!batchCopy(j)&&disk::exists(in/"a")&&disk::is_empty(sd/"out"));
 corrupt=false;j.cut=false;
 assert(batchCopy(j)&&output=="2"&&disk::exists(in/"a"));
 std::ifstream f(sd/"out/a");
 assert(std::string(std::istreambuf_iterator<char>(f),{})==data);f.close();
 assert(!batchCopy(j));
 j.cut=true;j.dest="/a";
 assert(batchCopy(j)&&!disk::exists(in/"a")&&!disk::exists(in/"b"));
 assert(batchCopy({"/a","/renamed",{"/a"},false})==false); // same directory
 assert(batchCopy({"/a","int:/sub/a",{"/a"},true}));
 assert(batchCopy({"int:/sub/a","int:/a",{"int:/sub/a"},true}));
 assert(!disk::exists(in/"sub/a")&&disk::file_size(in/"a")==data.size());
 std::ofstream(in/"sub/A")<<"duplicate";
 assert(!batchCopy({"int:/a","/a",{"int:/a","int:/sub/A"},true}));
 assert(disk::exists(in/"a")&&disk::exists(in/"sub/A"));
 std::ofstream(in/"empty");
 assert(batchCopy({"int:/empty","/empty",{"int:/empty"},false}));
 assert(disk::file_size(sd/"empty")==0);
 std::ofstream(in/"second")<<data;
 ticks=12;output.clear();
 assert(!batchCopy({"int:/a","/a",{"int:/a","int:/second"},true}));
 assert(output=="1"&&disk::exists(sd/"a")&&!disk::exists(in/"a"));
 assert(disk::exists(in/"second")&&!disk::exists(sd/"second")&&!disk::exists(sd/"second.jaccetmp"));
 cancelled=false;
 assert(!batchCopy({"int:/second","/jacce/second",{"int:/second"},true}));
 disk::remove_all(base);
}
