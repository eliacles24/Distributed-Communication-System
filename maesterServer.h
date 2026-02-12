#ifndef MAESTERSERVER_H
#define MAESTERSERVER_H

#define _GNU_SOURCE
#include <arpa/inet.h>

#include "definitions.h"
#include "messages.h"
#include "missions.h"
#include "list.h"
#include "helper.h"

#define N_CONNECTIONS 10

int openConnection(int port);
int checkSocket(int fdSocket);

Connection findNextHop(int positionReciever, MaesterInfo *maesterInfo);
int sendProtocolMessage(ProtocolMessage message, char *ip, int port);

void manageMessage(ProtocolMessage message, MaesterInfo *maesterInfo);
void sendDisconnectionMessage(MaesterInfo *maesterInfo);

#endif // MAESTERSERVER_H