#ifndef MISSIONS_H
#define MISSIONS_H
#define _GNU_SOURCE

#include "helper.h"
#include "trade.h"
#include "messages.h"
#include "maesterServer.h"
#include "fileHandler.h"
#include "messageQueue.h"
#include "envoyComunication.h"

/***********************************************************************
 * @Def  : Envoy availability flags used to assign missions.
 ***********************************************************************/
#define AVAIL 0
#define BUSY 1

/***********************************************************************
 * @Def  : Mission type identifiers used across mission workflows.
 ***********************************************************************/
#define PLEDGE_MISSION 0
#define LIST_PRODUCTS_MISSION 2
#define START_TRADE_MISSION 3

/***********************************************************************
 * @Def  : Generic decision and state values used in pledge workflows.
 ***********************************************************************/
#define ACCEPT 1
#define DECLINE 0
#define PENDING -1

int checkEnvoyAvail(MaesterInfo *info);
int sendMessageViaHops(ProtocolMessage message, char* recieverName, MaesterInfo *info);

//PLEDGE
int startPledge(MaesterInfo *info, char *sigil, int recieverPos, char *recieverName, EnvoyInfo *envoy);
void answerPledge(MaesterInfo *info, DecryptMessage message, LinkedList *messagesList);
int sendSigil(MaesterInfo *info, DecryptMessage msg, EnvoyInfo envoyInfo, char *sigil);
void answerSigil(MaesterInfo *info, DecryptMessage message, LinkedList *messagesList);
int answerSigilCheck(MaesterInfo *info, DecryptMessage msg, EnvoyInfo *envoy);
int endPledge(MaesterInfo *info, DecryptMessage msg, LinkedList *messagesList);

//PLEDGE RESPOND
int startPledgeRespond(MaesterInfo *info, char *response, int recieverPos);
int answerPledgeRespond(MaesterInfo *maesterInfo, DecryptMessage message, EnvoyInfo envoy, int timer);
int endPledgeRespond(MaesterInfo *info, DecryptMessage msg);

//PROD LIST
int startListProducts(MaesterInfo *info, int realmPos);
void sendProdListResponse(MaesterInfo *info, DecryptMessage *message, LinkedList *missionList);
int answerListResponse(MaesterInfo *info, DecryptMessage msg, EnvoyInfo *envoyInfo, char **extraInfo);
int sendListTransfer(MaesterInfo *info, DecryptMessage msg, LinkedList *missionList);
int answerListTransfer(MaesterInfo *info, DecryptMessage msg, EnvoyInfo *envoyInfo, char **extraInfo);
int endListProducts(MaesterInfo *info, DecryptMessage msg, LinkedList *missionList);

// TRADE
int startTrade(MaesterInfo *info, int realmPos, char *fileName);
void answerOrderRequest(MaesterInfo *info, DecryptMessage *message, LinkedList *messagesList);
int sendOrderTransfer(MaesterInfo *info, DecryptMessage msg, EnvoyInfo *envoy, char *fileName);
int answerOrderTransfer(MaesterInfo *info, DecryptMessage msg, LinkedList *messagesList);
int endOrderTransfer(DecryptMessage msg, EnvoyInfo *envoy);
int endTrade(MaesterInfo *info, DecryptMessage msg, EnvoyInfo *envoy, char *fileName);
int endTradeReceiver(DecryptMessage msg, LinkedList *messagesList);

#endif // MISSIONS_H