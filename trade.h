#ifndef TRADE_H
#define TRADE_H
#define _GNU_SOURCE

#include "definitions.h"
#include "helper.h"
#include "fileHandler.h"
#include "missions.h"

void startTradeMenu(Inventory *inventory, Connection reciever, char *maesterPath, int *exit, MaesterInfo *info, char *originalCommand);
int checkTradePossible(Inventory *tradeInventory, Inventory *inventory);

#endif // TRADE_H