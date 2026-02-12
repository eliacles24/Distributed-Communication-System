#include "envoyComunication.h"
/***********************************************************************
 * @File    : envoyComunication.c
 * @Purpose : Implements communication helpers used by envoys to notify
 *            the server of mission state changes, alliance updates,
 *            and mission requests through message queues.
 * @Author  : Èlia Clavaguera and Alex Verdú
 * @Date    : 5/01/2026
 ***********************************************************************/

/***********************************************************************
 * @Name : envoyAvailabe
 * @Def  : Notifies the server that an envoy has finished its mission
 *         and is available again.
 * @Arg  : In  : posEnvoy = position index of the envoy
 *                msgQueue = message queue identifier
 ***********************************************************************/
void envoyAvailabe(int posEnvoy, int msgQueue) {
    char *buffer;
    asprintf(&buffer, "%d&%d", FINISHED_MISSION, posEnvoy);
    sendQueueMessage(msgQueue, SERVER_ID, buffer);
    free(buffer);
}

/***********************************************************************
 * @Name : abortPledge
 * @Def  : Sends a request to abort an ongoing pledge with a given realm.
 * @Arg  : In  : realmPos = position index of the realm
 *                msgQueue = message queue identifier
 ***********************************************************************/
void abortPledge(int realmPos, int msgQueue) {
    char *buffer;

    asprintf(&buffer, "%d&%d", ABORT_PLEDGE, realmPos);
    int status = sendQueueMessage(msgQueue, SERVER_ID, buffer);
    free(buffer);

    if (status < 0) {
        printR("Failed to abort pledge\n");
    }

}

/***********************************************************************
 * @Name : setEnvoyStatus
 * @Def  : Updates the status string associated with an envoy.
 * @Arg  : In  : status = status description string
 *                posEnvoy = position index of the envoy
 *                msgQueue = message queue identifier
 ***********************************************************************/
void setEnvoyStatus(char *status, int posEnvoy, int msgQueue) {
    char *buffer;

    asprintf(&buffer, "%d&%d&%s", ENVOY_STATUS, posEnvoy, status);
    int iStatus = sendQueueMessage(msgQueue, SERVER_ID, buffer);
    free(buffer);

    if (iStatus < 0) {
        printR("Failed to set envoy status\n");
    }

}

/***********************************************************************
 * @Name : setNewAllianceNotification
 * @Def  : Sends a notification to update alliance status information
 *         for a given maester.
 * @Arg  : In  : isAlliance = alliance status value
 *                posMaester = position index of the maester
 *                ip = IP address string (may be NULL)
 *                port = port number
 *                msgQueue = message queue identifier
 ***********************************************************************/
void setNewAllianceNotification(int isAlliance, int posMaester, char *ip, int port, int msgQueue) {
    char *buffer;

    asprintf(&buffer, "%d&%d&%d&%s&%d", SET_ALLY, posMaester, isAlliance, ip, port);
    int status = sendQueueMessage(msgQueue, SERVER_ID, buffer);
    free(buffer);
    
    if (status < 0) {
        printR("Failed to request for alliance setting\n");
    }

}

/***********************************************************************
 * @Name : setLastListProducts
 * @Def  : Updates the record of the last realm from which product
 *         information was requested.
 * @Arg  : In  : realmName = name of the realm
 *                msgQueue = message queue identifier
 ***********************************************************************/
void setLastListProducts(char *realmName, int msgQueue) {
    char *buffer;

    asprintf(&buffer, "%d&%s", SET_LIST_PRODUCTS, realmName);
    int status = sendQueueMessage(msgQueue, SERVER_ID, buffer);
    free(buffer);

    if (status < 0) {
        printR("Failed to set last list products realm\n");
    }
}   