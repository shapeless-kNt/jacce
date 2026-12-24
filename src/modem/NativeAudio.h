#pragma once
#include <atomic>
#include <vector>
#include <cstdint>
#include <string>
#include <string_view>
#include <cstring>
namespace jacce::modem {
// Single producer (storage task), single consumer (modem task).
struct NativeAudio {
 enum Op:uint8_t {Idle,Check,Space,Tone,Leg,Root,MixedSupport,Folder,Dirs,Files,FileSize,FileRead,FileDelete,Local,Mixed,Stop,Size,Read,Delete};
 enum Status:uint8_t {Free,Request,Busy,Done,Failed};
 std::atomic<Status> status{Free};
 std::atomic<uint32_t> leg{0};
 std::atomic<bool> dispatched{false},refused{false},supported{false},interrupted{false},abort{false};
 Op op=Idle;
 uint32_t token=0,offset=0,value=0;
 uint16_t want=0,used=0;
 std::vector<std::string> files;
 std::string source,folder;
 static bool safeFolder(std::string_view path){
  if(path.size()>112)return false;
  while(!path.empty()){
   auto pos=path.find('/');
   if(pos==path.npos||!safeName(path.substr(0,pos)))return false;
   path.remove_prefix(pos+1);
  }
  return true;
 }
 static bool safeName(std::string_view s){
  return !s.empty()&&s.size()<=100&&s.front()!='.'&&s.front()!=' '&&s.back()!=' '&&s.back()!='.'&&
    s.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789-_. ()")==s.npos;
 }
 char file[40]{};
 uint8_t bytes[1024]{};
 bool validFile()const{
  const std::string_view f(file);
  return f.size()==27&&f.substr(0,7)=="c:/jcr_"&&f.substr(7,16).find_first_not_of("0123456789abcdef")==f.npos&&
    (f.substr(23)==".wav"||f.substr(23)==".amr");
 }
 static bool number(std::string_view s,uint32_t& n){
  if(s.empty())return false;
  n=0;
  for(char c:s){
   if(c<'0'||c>'9'||n>(UINT32_MAX-unsigned(c-'0'))/10)return false;
   n=n*10+c-'0';
  }
  return true;
 }
};
}
