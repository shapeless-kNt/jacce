#pragma once
#include "ui/Irc.h"
#include "hal/SharedSPIBus.h"
#include <SD.h>
#include <LittleFS.h>
#include "storage/FlashVolume.h"
#include <string>

namespace jacce::fw::ircworker {
struct ClientPem {
    std::string cert,key;
    ~ClientPem() {irc::wipe(key);}
    static bool read(const char* path,std::string& data) {
        File f=SD.open(path,FILE_READ);
        if(!f || f.isDirectory() || !f.size() || f.size()>8192) return false;
        data.resize(f.size());
        return f.read(reinterpret_cast<uint8_t*>(data.data()),data.size())==data.size() &&
               data.find('\0')==data.npos && data.find("-----BEGIN ")!=data.npos;
    }
    bool load() {
        SharedSPILock bus(pdMS_TO_TICKS(100));
        return bus.locked() && SD.cardType()!=CARD_NONE && read("/jacce/irc/client.crt",cert) &&
            read("/jacce/irc/client.key",key);
    }
};
class IrcFiles {
    File file;
    std::string temp, finalPath;
    // Accessed only under SharedSPILock. FAT paths are case insensitive.
    // Two network workers must never append to the same partial file.
    inline static std::string writers[irc::networks];
    int writer=-1;
    int slotFor(const std::string& path) const {
        auto key=irc::lower(path);
        int slot=-1;
        for(unsigned i=0;i<irc::networks;++i) {
            if(writers[i]==key) return -1;
            if(writers[i].empty()) slot=int(i);
        }
        return slot;
    }
    void release() {
        if(writer>=0) writers[writer].clear();
        writer=-1;temp.clear();
    }
public:
    static bool catalog(unsigned slot,std::string& data,bool save) {
        if(slot>1) return false;
        const char* path=slot?"/cdcc2.cfg":"/cdcc1.cfg";
        if(!save) {
            auto f=LittleFS.open(path,FILE_READ);
            if(!f || f.isDirectory() || !f.size() || f.size()>8192) return false;
            data.resize(f.size());
            return f.read(reinterpret_cast<uint8_t*>(data.data()),data.size())==data.size();
        }
        if(data.empty() || data.size()>8192 || !handheld::storage::flash::aboveReserve(65536)) return false;
        const char* temp=slot?"/cdcc2.new":"/cdcc1.new";
        auto f=LittleFS.open(temp,FILE_WRITE);
        if(!f) return false;
        auto n=f.write(reinterpret_cast<const uint8_t*>(data.data()),data.size());
        f.flush();
        bool valid=n==data.size() && !f.getWriteError();
        f.close();
        if(valid && LittleFS.rename(temp,path)) return true;
        LittleFS.remove(temp);return false;
    }
    bool open(const std::string& name,uint32_t& size) {
        SharedSPILock bus(pdMS_TO_TICKS(100));
        if(!bus.locked() || SD.cardType()==CARD_NONE) return false;
        file=SD.open(("/jacce/dcc-outbox/"+name).c_str(),FILE_READ);
        if(!file || file.isDirectory()) return false;
        size=file.size();
        return size!=0;
    }
    bool create(const std::string& name,uint32_t size) {
        SharedSPILock bus(pdMS_TO_TICKS(100));
        if(!bus.locked() || SD.cardType()==CARD_NONE ||
           SD.totalBytes()<=SD.usedBytes()+size+16384) return false;
        if(!SD.exists("/jacce") && !SD.mkdir("/jacce")) return false;
        if(!SD.exists("/jacce/dcc-inbox") && !SD.mkdir("/jacce/dcc-inbox")) return false;
        finalPath="/jacce/dcc-inbox/"+name;
        auto path=finalPath+".part";
        int vacant=slotFor(path);
        if(vacant<0) return false;
        if(SD.exists(finalPath.c_str()) || SD.exists(path.c_str())) return false;
        file=SD.open(path.c_str(),FILE_WRITE);
        if(!file) return false;
        writer=vacant;writers[writer]=irc::lower(path);
        temp=path;
        return true;
    }
    bool seek(uint32_t offset) {
        SharedSPILock bus(pdMS_TO_TICKS(100));
        return bus.locked() && file && file.seek(offset);
    }
    bool resume(const std::string& name,uint32_t size,uint32_t& offset) {
        SharedSPILock bus(pdMS_TO_TICKS(100));
        if(!bus.locked() || SD.cardType()==CARD_NONE) return false;
        finalPath="/jacce/dcc-inbox/"+name;
        auto path=finalPath+".part";
        int vacant=slotFor(path);
        if(vacant<0) return false;
        if(SD.exists(finalPath.c_str()) || !SD.exists(path.c_str())) return false;
        file=SD.open(path.c_str(),FILE_APPEND);
        if(!file || file.isDirectory() || !file.size() || file.size()>=size ||
           SD.totalBytes()<=SD.usedBytes()+size-file.size()+16384) {
            if(file) file.close();
            return false;
        }
        writer=vacant;writers[writer]=irc::lower(path);
        temp=path;offset=file.size();return true;
    }
    bool write(const char* data,size_t n) {
        SharedSPILock bus(pdMS_TO_TICKS(100));
        return bus.locked() && file && file.write(reinterpret_cast<const uint8_t*>(data),n)==n;
    }
    bool read(char* data,size_t n) {
        SharedSPILock bus(pdMS_TO_TICKS(100));
        return bus.locked() && file && file.read(reinterpret_cast<uint8_t*>(data),n)==n;
    }
    bool commit() {
        SharedSPILock bus(pdMS_TO_TICKS(100));
        if(!bus.locked() || !file || temp.empty()) return false;
        file.flush();
        bool ok=!file.getWriteError();
        file.close();
        if(!ok || SD.exists(finalPath.c_str()) || !SD.rename(temp.c_str(),finalPath.c_str())) return false;
        release();
        return true;
    }
    void cancel() {
        if(!file && temp.empty()) return;
        SharedSPILock bus;
        if(!bus.locked()) return;
        if(file) file.close();
        // Preserve partial data only for an explicit /dcc resume.
        if(!temp.empty()) {
            auto part=SD.open(temp.c_str(),FILE_READ);
            bool empty=part && !part.size();
            if(part) part.close();
            if(empty) SD.remove(temp.c_str());
        }
        release();
    }
};
}
