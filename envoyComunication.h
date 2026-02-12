#ifndef ENVOY_COMMUNICATION_H
#define ENVOY_COMMUNICATION_H

#include "messageQueue.h"

void setEnvoyStatus(char *status, int posEnvoy, int msgQueue);
void envoyAvailabe(int posEnvoy, int msgQueue);

void abortPledge(int realmPos, int msgQueue);

void setNewAllianceNotification(int isAlliance, int posMaester, char *ip, int port, int msgQueue);

void setLastListProducts(char *realmName, int msgQueue);
#endif // ENVOY_COMMUNICATION_H