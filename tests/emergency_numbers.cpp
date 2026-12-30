// Standalone policy check. No modem driver is linked.
#include "../src/modem/EmergencyNumbers.h"
#include <cassert>
#include <cstdio>
#include <string>

int main() {
    using namespace jacce::modem;
    unsigned tested=0;
    for(unsigned length=1,limit=10;length<=5;++length,limit*=10){
        for(unsigned n=0;n<limit;n++){
            char buffer[16]{};
            std::snprintf(buffer,sizeof buffer,"%0*u",int(length),n);
            const std::string_view number=buffer;
            const bool global=length==3 && (n==112 || n==911);
            const bool regional=length==3 && (n==113 || n==115 || n==118);
            const bool simless=(length==2 && n==8) ||
                (length==3 && (n==0 || n==110 || n==999 || n==118 || n==119));
            assert(emergency::allowed(number,false,{})==global);
            assert(emergency::allowed(number,false,"22201")==(global||regional));
            assert(emergency::allowed(number,false,"26202")==global);
            assert(emergency::allowed(number,true,{})==(global||simless));
            ++tested;
        }
    }
    std::printf("PASS %u numeric inputs in four network states\n",tested);
    for(const char* number:{"112","911","000","08","110","999","118","119","113","115"}){
        for(size_t pos=0;pos<=std::string(number).size();++pos){
            for(unsigned byte=0;byte<=255;++byte){
                std::string edited=number;
                edited.insert(pos,1,static_cast<char>(byte));
                assert(!emergency::known(edited));
                assert(!emergency::allowed(edited,false,"22201"));
                assert(!emergency::allowed(edited,true,{}));
            }
        }
    }
    std::puts("PASS single-byte insertion at all positions, including NUL and non-ASCII bytes");
}
