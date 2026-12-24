#pragma once
#include "../I18n.h"
#include "../Shell.h"
#include "../Widgets.h"
#include "../VoiceSpace.h"
namespace jacce::ui::apps::voicechoice {
inline const char* label(unsigned n){
 const char* const text[][3]={{"Auto · INT → microSD","Auto · INT → microSD","Auto · INT → microSD"},
 {"Internal","Interna","Interna"},{"microSD","microSD","microSD"},
 {"Save to","Salva su","Guardar en"},{"Voice notes · default","Note vocali · predefinita","Notas de voz · destino"},
 {"Remaining","Disponibile","Disponible"}};
 return text[n][unsigned(i18n::current())];
}
inline bool modem(){return shell::backend().utilityLoad("note_mic")=="22";}
inline void input(lv_obj_t* parent,std::function<void()> changed){
 w::valueRow(parent,TR("Microphone"),modem()?"U22 · A7682E":"U25 · ES8311",[changed]{
  w::choose(TR("Microphone"),{
   {"U25 · ES8311",[changed]{if(shell::backend().utilitySave("note_mic","25"))changed();}},
   {"U22 · A7682E",[changed]{
    w::confirm("U22 · A7682E",TR("Requires the modem. WAV uses temporary unencrypted modem storage. A reset may leave a copy. Short notes only."),TR("Continue"),[changed]{
     if(shell::backend().utilitySave("note_mic","22"))changed();
    });
   }}
  });
 });
}
inline void select(bool settings,std::function<void(unsigned)> apply){
 auto space=shell::backend().voiceSpace();
 std::vector<std::pair<std::string,w::Fn>> choices;
 for(unsigned i=0;i<3;i++){
  choices.push_back({std::string(label(i))+" · "+utility::VoiceSpace::minutes(space.bytes(i)),[apply,i]{apply(i);}});
 }
 w::choose(label(settings?4:3),choices);
}
}
