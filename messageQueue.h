#ifndef MESSAGE_QUEUE_H
#define MESSAGE_QUEUE_H

#define _GNU_SOURCE
#include <sys/msg.h>

#include "definitions.h"
#include "helper.h"
#include "missions.h"
#include "list.h"

/***********************************************************************
 * @Def  : Maximum size of the text payload exchanged through the
 *         message queue.
 ***********************************************************************/
#define MSG_TEXT_SIZE 50

/***********************************************************************
 * @Def  : Message queue identifier used by the Maester process.
 ***********************************************************************/
#define SERVER_ID 1

/***********************************************************************
 * @Def  : Message type codes sent from the Maester to envoys to control
 *         mission lifecycle, status updates, and connection handling.
 ***********************************************************************/
#define END_ENVOY 0
#define START_MISSION 1
#define NEW_MESSAGE 5
#define UPDATE_CONNECTION 14
#define TIMEOUT_CHECK 15

/***********************************************************************
 * @Def  : Message type codes sent from envoys to the Maester to report
 *         mission completion, status changes, and requests.
 ***********************************************************************/
#define FINISHED_MISSION 2
#define ABORT_PLEDGE 3
#define ENVOY_STATUS 4

/***********************************************************************
 * @Def  : Message type codes sent from envoys to the Maester to report
 *         pledge mission status
 ***********************************************************************/
#define SET_ALLY 13
#define SET_LIST_PRODUCTS 20

/***********************************************************************
 * @Def  : Blocking mode identifier used when receiving messages from
 *         the message queue.
 ***********************************************************************/
#define BLOCK 0

/***********************************************************************
 * @Def  : Identifiers for System V semaphores used to protect shared
 *         resources.
 ***********************************************************************/
#define SEMAPHORE_TERMINAL 1
#define SEMAPHORE_INVENTORY 2
#define MSG_QUEUE 3

/***********************************************************************
 * @Def  : Message categories used internally to classify queue
 *         messages by purpose, when waiting for an envoy response
 ***********************************************************************/
#define TYPE_PLEDGE_STATUS 1
#define TYPE_NEW_MISSION 2
#define TYPE_ENVOY_STATUS 3

/***********************************************************************
 * @Def  : Message structure exchanged through the System V message
 *         queue, containing the message type and text payload.
 ***********************************************************************/
typedef struct {
    long type;
    char text[MSG_TEXT_SIZE];
} EnvoyMessage;

void *envoyComunicationProtocol(void *arg);

key_t keyCreation(MaesterInfo *info, int resource);
int connectToMessageQueue(MaesterInfo *info);
int sendQueueMessage(int msgQueue, long type, char *text);
EnvoyMessage recieveMessage(int msgQueue, int type, int block);
int createMessageQueue(MaesterInfo *info);

void initiateMission(char *mission, MaesterInfo *info);
int sendNewMessageNotification(int envoyPos, MaesterInfo *info);

void manageSetAlliance(int isAlliance, int posMaester, MaesterInfo *info, char *ip, int port);
void askPledgeEnvoysForUpdate(MaesterInfo *info, int type, char *mission);

#endif //MESSAGE_QUEUE_H