#ifndef FILEHANDLER_H
#define FILEHANDLER_H

#define _GNU_SOURCE

#include "definitions.h"
#include "helper.h"
#include "memoryHandler.h"

Inventory readInventoryFile(char *filename);
void writeInventoryFile(Inventory *inventory, char *filename);

void readConfigFile(char *filename, Maester *config);
void addRealmRoute(Maester *config, char *provName);
int writeTradingListFile(Inventory *tradeInventory, char *filename);
Inventory readTradeListFile(char *filename, MaesterInfo *info);

int getFileData(char *filename, int *lastPartRead, MaesterInfo *info, uint8_t data[275], int *bytesReadOut);
int appendDataToFile(char *path, uint8_t *data, int dataLength, MaesterInfo *info);
int prepareDestinationFile(char *path, MaesterInfo *info);
int fileExists(char *fileName, MaesterInfo *info);

void getMD5Sum(char *path, char **md5Out, MaesterInfo info);

#endif // FILEHANDLER_H