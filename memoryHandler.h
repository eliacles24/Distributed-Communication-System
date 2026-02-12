#ifndef MEMORY_HANDLER_H
#define MEMORY_HANDLER_H

#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <sys/types.h>
#include <ctype.h>

#include "definitions.h"
#include "helper.h"

void closePID(int *pipe);
void closeResources(MaesterInfo *info);

void freeMemory(MaesterInfo maesterInfo);
void freeWords(int nWords, char ***words);
void freePledgeTracker(PledgeTracker *tracker);
void freeTradeList(Inventory *tradeList);
void freeMission(Mission *element);

void initMaesterInfo(MaesterInfo *info);
void initConnection(Connection *connection);

void statusPledgeTracker(PledgeTracker tracker);

#endif // MEMORY_HANDLER_H