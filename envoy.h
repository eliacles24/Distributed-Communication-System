#ifndef ENVOY_H
#define ENVOY_H
#define _GNU_SOURCE

#include "definitions.h"
#include "helper.h"
#include "missions.h"
#include "messageQueue.h"
#include "semaphore_v2.h"
#include "memoryHandler.h"

/***********************************************************************
 * @Def  : Defines the internal states of the pledge mission state
 *         machine executed by an envoy during a pledge interaction.
 ***********************************************************************/
#define START_PLEDGE 1
#define SEND_SIGIL 2
#define END_PLEDGE_REQUEST 3
#define PLEDGE_RESPONSE 4

/***********************************************************************
 * @Def  : Defines the internal states of the list products mission
 *         state machine executed by an envoy when requesting inventory
 *         information from another maester.
 ***********************************************************************/
#define START_LIST_PRODUCTS 1
#define LIST_RESPONSE 2
#define RECIEVE_LIST_TRANSFER 3

/***********************************************************************
 * @Def  : Defines the internal states of the start trade mission
 *         state machine executed by an envoy during a trade operation.
 ***********************************************************************/
#define START_TRADE 1
#define TRANSFER_ORDER 2
#define RECIEVE_RESPONSE 3
#define END_TRADE 4


void startEnvoys(MaesterInfo *info);
void stopAllEnvoys(MaesterInfo *info);
void waitForEnvoys(MaesterInfo *info);

#endif //ENVOY_H