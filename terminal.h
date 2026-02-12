#ifndef TERMINAL_H
#define TERMINAL_H
#define _GNU_SOURCE

#include "helper.h"
#include "definitions.h"
#include "missions.h"
#include "trade.h"
#include "messages.h"
#include "maesterServer.h"
#include "messageQueue.h"
#include "envoy.h"

void* readFromTerminal(void *arg);
void freeTerminalMemory();

#endif // TERMINAL_H