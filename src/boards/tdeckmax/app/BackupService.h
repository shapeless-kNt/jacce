#pragma once
#include "ui/Backup.h"
#include <string>

namespace jacce::fw::backup {
// The scheduler and its completion run on the UI thread. Only the KDF runs
// asynchronously. The one-use ticket is armed immediately before esp_restart.
ui::BackupResult prepare(bool restore,const std::string& code);
ui::BackupResult lastResult();
bool pending();
bool prepared();
bool restoring();
void cancel(ui::BackupResult error);
void arm(bool modemOff);
bool consume();
void setCheckpointReady(bool ready);
bool checkpointExpected();
bool checkpointLoaded();
void run(void (*pump)(),bool displayReady);
}
