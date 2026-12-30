// Temporary, private UI state for a maintenance reboot. Reuse the local
// journal key and authenticated record format. Each record authenticates
// the checkpoint ID, total plaintext size and exact offset within this file.
namespace {
constexpr char checkpointFile[] = "/.jacce-backup.state";
constexpr char checkpointPart[] = "/.jacce-backup.new";
constexpr size_t checkpointHeader = kNonce + 4;

std::string checkpointAad(const uint8_t* header, size_t offset) {
    std::string aad("jacce.ui.checkpoint.v1");
    aad.append(reinterpret_cast<const char*>(header), checkpointHeader);
    for (unsigned i=0; i<4; ++i) aad += char(offset >> (8*i));
    return aad;
}

bool readState(const Key& k, std::string& data,const char* path=checkpointFile) {
    File f=LittleFS.open(path,FILE_READ);
    uint8_t header[checkpointHeader];
    if (!f || f.read(header,sizeof header)!=sizeof header) return false;
    uint32_t size=0;
    for (unsigned i=0; i<4; ++i) size |= uint32_t(header[kNonce+i]) << (8*i);
    if (!size || size>checkpointLimit) return false;
    constexpr size_t overhead=3+2*(kNonce+kTag);
    const size_t records=(size+kLimitPlain-1)/kLimitPlain;
    if (f.size()!=sizeof header+2*size+records*overhead) return false;
    data.reserve(size);
    while (data.size()<size) {
        const auto n=std::min<size_t>(kLimitPlain,size_t(size)-data.size());
        std::string plain, line(overhead+2*n,'\0');
        if (f.read(reinterpret_cast<uint8_t*>(line.data()),line.size())!=line.size() ||
            !open(k.value,checkpointAad(header,data.size()),line,plain)) {
            wipe(data);
            return false;
        }
        data+=plain;
        wipe(plain);
    }
    return true;
}

bool writeState(const Key& k, const std::string& data) {
    auto* rng=entropy::global();
    uint8_t header[checkpointHeader];
    if (!rng || rng->fill(header,kNonce)!=entropy::Entropy::Status::Ok) return false;
    for (unsigned i=0; i<4; ++i) header[kNonce+i]=uint8_t(data.size() >> (8*i));
    File f=LittleFS.open(checkpointPart,FILE_WRITE);
    if (!f || f.write(header,sizeof header)!=sizeof header) return false;
    for (size_t offset=0; offset<data.size(); offset+=kLimitPlain) {
        uint8_t nonce[kNonce];
        std::string line;
        if (rng->fill(nonce,sizeof nonce)!=entropy::Entropy::Status::Ok ||
            !seal(k.value,nonce,checkpointAad(header,offset),
                  std::string_view(data).substr(offset,kLimitPlain),line) ||
            f.write(reinterpret_cast<const uint8_t*>(line.data()),line.size())!=line.size())
            return false;
    }
    f.flush();
    f.close();
    std::string check;
    const bool ok=readState(k,check,checkpointPart) && check==data;
    wipe(check);
    return ok;
}
}

bool storeCheckpoint(const std::string& data) {
    if (data.empty() || data.size()>checkpointLimit || !flash::mountedLabel()) return false;
    std::lock_guard<std::mutex> journal(journalMutex);
    if (LittleFS.exists(checkpointPart) && !LittleFS.remove(checkpointPart)) return false;
    Key k;
    if (!flash::aboveReserve(16384+2*data.size()) || !key(k,true,true)) return false;
    // A final refresh can still fail after the radios have stopped. Keep
    // the first verified checkpoint until its replacement is complete.
    if (writeState(k,data) && LittleFS.rename(checkpointPart,checkpointFile)) return true;
    LittleFS.remove(checkpointPart);
    return false;
}

bool readCheckpoint(std::string& data) {
    wipe(data);
    std::lock_guard<std::mutex> journal(journalMutex);
    Key k;
    return flash::mountedLabel() && key(k,false,true) && readState(k,data);
}

void clearCheckpoint() {
    if (!flash::mountedLabel()) return;
    std::lock_guard<std::mutex> journal(journalMutex);
    if (LittleFS.exists(checkpointFile)) LittleFS.remove(checkpointFile);
    if (LittleFS.exists(checkpointPart)) LittleFS.remove(checkpointPart);
}
