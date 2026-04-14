// ============================================================
// SimpleAPRS - storage.h
// Persistência de configurações no LittleFS
// ============================================================
#ifndef STORAGE_H
#define STORAGE_H

#include "config.h"

bool storageInit();
bool storageSave(const AppConfig &cfg);
bool storageLoad(AppConfig &cfg);
void storageReset(AppConfig &cfg);

#endif // STORAGE_H
