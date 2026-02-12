/***********************************************************************
 * @File    : messageQueue.c
 * @Purpose : Implements System V message queue logic used for
 *            communication between the Maester process and envoys,
 *            including mission coordination, status updates, and
 *            alliance notifications.
 * @Author  : Èlia Clavaguera and Alex Verdú
 * @Date    : 5/01/2026
 ***********************************************************************/
#include "messageQueue.h"

void notifyConnectionUpdate(int posMaester, Connection connection, MaesterInfo info);

/***********************************************************************
 * @Name : keyCreation
 * @Def  : Generates a System V IPC key based on the maester identity
 *         and the requested resource type.
 * @Arg  : In  : info = pointer to MaesterInfo structure
 *                resource = resource identifier
 * @Ret  : Returns a generated IPC key
 ***********************************************************************/
key_t keyCreation(MaesterInfo *info, int resource) {
    int keyNum = 0;

    if (strcmp(info->maester.myMaester.name, "Dragonstone") == 0) {
        keyNum = 10;
    } else if (strcmp(info->maester.myMaester.name, "TheVale") == 0) {
        keyNum = 20;
    } else if (strcmp(info->maester.myMaester.name, "KingsLanding") == 0) {
        keyNum = 30;
    } else if (strcmp(info->maester.myMaester.name, "Stark") == 0) {
        keyNum = 40;
    } else if (strcmp(info->maester.myMaester.name, "Targaryen") == 0) {
        keyNum = 50;
    } else {
        // Generate random number between 55 and 252
        keyNum = (rand() % 198) + 55;
    }

    key_t key = ftok("maester.c", keyNum + resource);

    if (key == (key_t)-1) {
        printR("Error creating key\n\n");
        exit(-1);
    }

    return key;
}

/***********************************************************************
 * @Name : sendQueueMessage
 * @Def  : Sends a text-based message to a System V message queue.
 * @Arg  : In  : msgQueue = message queue identifier
 *                type = message type
 *                text = message payload
 * @Ret  : Returns 1 on success
 ***********************************************************************/
int sendQueueMessage(int msgQueue, long type, char *text) {
    EnvoyMessage msg;
    msg.type = type;
    memset(msg.text, 0, sizeof(msg.text));

    if (text != NULL) {
        strncpy(msg.text, text, sizeof(msg.text) - 1);
    }
    
    if (msgsnd(msgQueue, &msg, sizeof(msg.text), IPC_NOWAIT) == -1) {
        printR("Error sending message");
        _exit(-1);
    }

    return 1;
}

/***********************************************************************
 * @Name : recieveMessage
 * @Def  : Receives a message from a System V message queue.
 * @Arg  : In  : msgQueue = message queue identifier
 *                type = message type filter
 *                block = blocking mode flag
 * @Ret  : Returns the received EnvoyMessage, or a message with type -1
 *         on error
 ***********************************************************************/
EnvoyMessage recieveMessage(int msgQueue, int type, int block) {
    EnvoyMessage msg;
    memset(&msg, 0, sizeof(msg));
    
    if (msgrcv(msgQueue, &msg, sizeof(msg.text), type, block) == -1) {
        msg.type = -1;
    } 

    return msg;
}

/***********************************************************************
 * @Name : recieveMessage
 * @Def  : Receives a message from a System V message queue.
 * @Arg  : In  : msgQueue = message queue identifier
 *                type = message type filter
 *                block = blocking mode flag
 * @Ret  : Returns the received EnvoyMessage, or a message with type -1
 *         on error
 ***********************************************************************/
int createMessageQueue(MaesterInfo *info) {

    key_t key = keyCreation(info, MSG_QUEUE);

    //message queue creation
    int msgQueue = msgget(key, 0600 | IPC_CREAT);
    if (msgQueue < 0) {
        printR("Error creating message queue\n\n");
        _exit(-1);
    }

    return msgQueue;
}

/***********************************************************************
 * @Name : connectToMessageQueue
 * @Def  : Connects to an existing System V message queue.
 * @Arg  : In  : info = pointer to MaesterInfo structure
 * @Ret  : Returns the message queue identifier
 ***********************************************************************/
int connectToMessageQueue(MaesterInfo *info) {
    key_t key = keyCreation(info , MSG_QUEUE);

    int msgQueue = msgget(key, 0600);
    if (msgQueue < 0) {
        printR("Error opening message queue\n\n");
    }

    return msgQueue;
}

/***********************************************************************
 * @Name : printPledgeStatus
 * @Def  : Displays the current pledge status information for all known
 *         realms.
 * @Arg  : In  : maesterInfo = pointer to MaesterInfo structure
 ***********************************************************************/
void printPledgeStatus(MaesterInfo *maesterInfo) {
    char *buffer = NULL;
    char *status;

    if (maesterInfo->maester.pledgeTracker.nPledgeStatusPending != 0 || maesterInfo->maester.pledgeTracker.typeOfRequest != TYPE_PLEDGE_STATUS) {
        return;
    }

    //SEM_wait(&maesterInfo->terminalMutex);

    // Display status of all known realms
    for (int i = 0; i < maesterInfo->maester.nPledges; i++) {
        
        if (maesterInfo->maester.pledges[i].status == PLEDGE_ACCEPTED) {
            status = "ACCEPTED";
        } else if (maesterInfo->maester.pledges[i].status ==  PLEDGE_PENDING) {
            status = "PENDING";
        } else if (maesterInfo->maester.pledges[i].status == PLEDGE_REJECTED) {
            status = "REJECTED";
        } else if (maesterInfo->maester.pledges[i].status == PLEDGE_TIMEOUT) {
            status = "REJECTED DUE TO TIMEOUT";
        } else if (maesterInfo->maester.pledges[i].status == PLEDGE_WAITING_FOR_RESPONSE){
            status = "PENDING OUR ANSWER";
        } else {
            status = "ABORTED";
        }

        asprintf(&buffer, "\t- %-15s : %-10s\n", maesterInfo->maester.pledges[i].realmName, status);
        printF(buffer, maesterInfo);
        free(buffer);
        buffer = NULL;
    }

   //SEM_signal(&maesterInfo->terminalMutex);
    if (maesterInfo->maester.nPledges > 0) {
        printF("\n$ ", maesterInfo);
    }

    freePledgeTracker(&maesterInfo->maester.pledgeTracker);
}

/***********************************************************************
 * @Name : printEnvoyStat
 * @Def  : Displays the current status of all envoys.
 * @Arg  : In  : info = pointer to MaesterInfo structure
 ***********************************************************************/
void printEnvoyStat(MaesterInfo *info) {
    char *buffer;

    for (int i = 0; i < info->maester.numEnvoys; i++) {

        if (info->envoyStatus[i] != NULL) {
            asprintf(&buffer, "\t- Envoy %d: ON MISSION (%s)\n", i+1, info->envoyStatus[i]);
        } else {
            asprintf(&buffer, "\t- Envoy %d: FREE\n", i+1);
        }
        
        printF(buffer, info);
        free(buffer);
    }
    printF("\n$ ", info);

}

/***********************************************************************
 * @Name : checkPledgeExists
 * @Def  : Checks whether a pledge identified by the given string is already
            being conducted
 * @Arg  : In  : string = pledge identifier to search for
 *         In  : info   = pointer to MaesterInfo structure
 * @Ret  : Out : int = 1 if the pledge exists, 0 otherwise
 ***********************************************************************/
int checkPledgeExists(char *string, MaesterInfo *info) {

    int nWords;
    char **words = splitStringFromIndex(string, 0, &nWords);

    if (nWords < 1) return ERROR;

    for (int i = 0; i < info->maester.nPledges; i++) {
        if (info->maester.pledges[i].status ==  PLEDGE_PENDING || info->maester.pledges[i].status == PLEDGE_WAITING_FOR_RESPONSE) {
            if (strcasecmp(words[1], info->maester.pledges[i].realmName) == 0) {
                freeWords(nWords, &words);
                return 1;
            }
        }
    }
    
    freeWords(nWords, &words);
    return 0;
}

/***********************************************************************
 * @Name : sendMissionRequests
 * @Def  : Dispatches pending mission requests to available envoys.
 * @Arg  : In  : info = pointer to MaesterInfo structure
 ***********************************************************************/
void sendMissionRequests(MaesterInfo *info) {
    char *buffer;
    int envoy = checkEnvoyAvail(info);

    if (info->maester.pledgeTracker.nPledgeStatusPending != 0 || info->maester.pledgeTracker.typeOfRequest != TYPE_NEW_MISSION) return;

    if (envoy != -1) {

        if (info->maester.pledgeTracker.mission != NULL) {
            if (!checkPledgeExists(info->maester.pledgeTracker.mission, info)) {
                asprintf(&buffer, "%d&%d&%s", START_MISSION, envoy, info->maester.pledgeTracker.mission);
                sendQueueMessage(info->msgQueue, envoy+2, buffer);
                free(buffer);
            } else {
                printF("You already have a pending pledge with this realm!\n\n$ ", info);
            }
        }
        
    } else {
        printF("All envoys are occupied. Your command must wait.\n\n$ ", info);
    }

    freePledgeTracker(&info->maester.pledgeTracker);
}

/***********************************************************************
 * @Name : checkPledgeTracker
 * @Def  : Evaluates the pledge tracker state and triggers the
 *         appropriate follow-up actions.
 * @Arg  : In  : info = pointer to MaesterInfo structure
 ***********************************************************************/
void checkPledgeTracker(MaesterInfo *info) {

    pthread_mutex_lock(&info->envoyMutex);
    
    if (info->maester.pledgeTracker.nPledgeStatusPending == 0) {
        if (info->maester.pledgeTracker.typeOfRequest == TYPE_PLEDGE_STATUS) {
            printPledgeStatus(info);
        } else if (info->maester.pledgeTracker.typeOfRequest == TYPE_NEW_MISSION){
            sendMissionRequests(info);
        } else if (info->maester.pledgeTracker.typeOfRequest == TYPE_ENVOY_STATUS) {
            printEnvoyStat(info);
        }
    }
    pthread_mutex_unlock(&info->envoyMutex);
}

/***********************************************************************
 * @Name : manageSetAlliance
 * @Def  : Handles alliance updates and propagates connection changes.
 * @Arg  : In  : isAlliance = alliance status value
 *                posMaester = position index of the maester
 *                info = pointer to MaesterInfo structure
 *                ip = IP address string
 *                port = port number
 ***********************************************************************/
void manageSetAlliance(int isAlliance, int posMaester, MaesterInfo *info, char *ip, int port) {

    if (isAlliance == TRUE) {
        setNewAlliance(&info->maester.otherMaesters[posMaester], ip, port);
        notifyConnectionUpdate(posMaester, info->maester.otherMaesters[posMaester].connection, *info);
        modifyPledge(info, posMaester, PLEDGE_ACCEPTED);

    } else {
        modifyPledge(info, posMaester, isAlliance); 
    }

    if (isAlliance != PLEDGE_TIMEOUT) info->maester.pledgeTracker.nPledgeStatusPending--;
    checkPledgeTracker(info);
}

/***********************************************************************
 * @Name : setNewEnvoyStatus
 * @Def  : Updates the stored status string of an envoy.
 * @Arg  : In  : nWords = number of words in the status message
 *                words = parsed status tokens
 *                info = pointer to MaesterInfo structure
 ***********************************************************************/
void setNewEnvoyStatus(int nWords, char **words, MaesterInfo *info) {
    char *buffer = NULL;
    char *tmp = NULL;

    for (int i = 2; i < nWords; i++) {
        if (buffer == NULL) {
            asprintf(&buffer, "%s", words[i]);
        } else {
            asprintf(&tmp, "%s %s", buffer, words[i]);
            free(buffer);
            buffer = tmp;
            tmp = NULL;
        }
    }

    int posEnvoy = atoi(words[1]);
    if (posEnvoy >= 0 && posEnvoy < info->maester.numEnvoys && buffer != NULL) {
        addTextToString(&info->envoyStatus[posEnvoy], buffer, 0);
    }

    if (buffer != NULL) {
        free(buffer);
    }
}

/***********************************************************************
 * @Name : sortEnvoyMessage
 * @Def  : Routes and processes a message received from an envoy.
 * @Arg  : In  : type = message type identifier
 *                nWords = number of parsed words
 *                words = parsed message content
 *                info = pointer to MaesterInfo structure
 ***********************************************************************/
void sortEnvoyMessage(int type, int nWords, char **words, MaesterInfo *info) {

    switch(type) {
        case FINISHED_MISSION:
            if (info->envoyStatus[atoi(words[1])] != NULL) {
                free(info->envoyStatus[atoi(words[1])]);
                info->envoyStatus[atoi(words[1])] = NULL;
                info->maester.pledgeTracker.nPledgeStatusPending--;
            }
            checkPledgeTracker(info);
            break;
        case ENVOY_STATUS:
            setNewEnvoyStatus(nWords, words, info);
            break;
        case ABORT_PLEDGE:
            modifyPledge(info, atoi(words[1]), 2);
            break;
        case SET_ALLY:
            manageSetAlliance(atoi(words[2]), atoi(words[1]), info, words[3], atoi(words[4]));
            break;
        case SET_LIST_PRODUCTS:
            if (info->lastInventoryRealm != NULL) {
                free(info->lastInventoryRealm);
            }
            info->lastInventoryRealm = strdup(words[1]);
            break;
    }

}

/***********************************************************************
 * @Name : envoyComunicationProtocol
 * @Def  : Thread routine that listens for envoy messages and processes
 *         them until termination is requested.
 * @Arg  : In  : arg = pointer to MaesterInfo structure
 * @Ret  : Returns NULL when the thread terminates
 ***********************************************************************/
void *envoyComunicationProtocol(void *arg) {
    MaesterInfo *info = (MaesterInfo *)arg;

    do {
        EnvoyMessage msg = recieveMessage(info->msgQueue, SERVER_ID, BLOCK);

        if (msg.type < 0 || *(info->exit)) {
            break;
        }

        int nWords;
        char **words = splitStringFromIndex(msg.text, 0, &nWords);

        if (nWords > 0) {
            sortEnvoyMessage(atoi(words[0]), nWords, words, info);
            freeWords(nWords, &words);
        }
        
    } while (!*(info->exit));

    return NULL;
}

/***********************************************************************
 * @Name : sendNewMessageNotification
 * @Def  : Notifies an envoy that a new protocol message is available.
 * @Arg  : In  : envoyPos = position index of the envoy
 *                info = pointer to MaesterInfo structure
 * @Ret  : Returns 1 on success, -1 on failure
 ***********************************************************************/
int sendNewMessageNotification(int envoyPos, MaesterInfo *info) {
    char *buffer;

    asprintf(&buffer, "%d", NEW_MESSAGE);
    int status = sendQueueMessage(info->msgQueue, envoyPos+2, buffer);
    free(buffer);

    if (status < 0 ) {
        printR("Error sending new message notification to envoy\n");
        return -1;
    }

    return 1;
}

/***********************************************************************
 * @Name : notifyConnectionUpdate
 * @Def  : Broadcasts updated connection information to all envoys.
 * @Arg  : In  : posMaester = position index of the maester
 *                connection = updated connection data
 *                info = MaesterInfo structure
 ***********************************************************************/
void notifyConnectionUpdate(int posMaester, Connection connection, MaesterInfo info) {
    char *buffer;
    
    asprintf(&buffer, "%d&%d&%s&%d", UPDATE_CONNECTION, posMaester, connection.ip, connection.port);

    for (int i = 0; i < info.maester.nMaesters; i++) {
        sendQueueMessage(info.msgQueue, i+2, buffer);
    }

    free(buffer);

}

/***********************************************************************
 * @Name : sendTimeoutCheck
 * @Def  : Sends a timeout check request to an envoy.
 * @Arg  : In  : envoyPos = position index of the envoy
 *                info = pointer to MaesterInfo structure
 *                type = timeout request type
 * @Ret  : Returns 1 on success, -1 on failure
 ***********************************************************************/
int sendTimeoutCheck(int envoyPos, MaesterInfo *info, int type) {
    char *buffer;

    if (type == TYPE_PLEDGE_STATUS) {
        asprintf(&buffer, "%d&pledge", TIMEOUT_CHECK);
    } else {
        asprintf(&buffer, "%d&mission", TIMEOUT_CHECK);
    }
    
    int status = sendQueueMessage(info->msgQueue, envoyPos+2, buffer);
    free(buffer);

    if (status < 0 ) {
        printR("Error sending timeout check notification to envoy\n");
        return -1;
    }

    return 1;
}

/***********************************************************************
 * @Name : askPledgeEnvoysForUpdate
 * @Def  : Requests status updates from envoys involved in a pledge or
 *         mission.
 * @Arg  : In  : info = pointer to MaesterInfo structure
 *                type = type of request
 *                mission = mission identifier string
 ***********************************************************************/
void askPledgeEnvoysForUpdate(MaesterInfo *info, int type, char *mission) {

    pthread_mutex_lock(&info->envoyMutex);
        freePledgeTracker(&info->maester.pledgeTracker);
        info->maester.pledgeTracker.typeOfRequest = type;
        addTextToString(&info->maester.pledgeTracker.mission, mission, 0);
    pthread_mutex_unlock(&info->envoyMutex);

    for (int i = 0; i < info->maester.numEnvoys; i++) {
        if (info->envoyStatus[i] != NULL) {
            int nWords;
            char **words = splitStringFromIndex(info->envoyStatus[i], 0, &nWords);

            if (nWords > 0) {
                if (strcasecmp(words[0], "PLEDGE") == 0) {
                    info->maester.pledgeTracker.nPledgeStatusPending++;
                    sendTimeoutCheck(i, info, type);
                }
                freeWords(nWords, &words);
            }
        }
    }

    checkPledgeTracker(info);
}

/***********************************************************************
 * @Name : initiateMission
 * @Def  : Initiates a new mission request by querying available envoys.
 * @Arg  : In  : mission = mission identifier string
 *                info = pointer to MaesterInfo structure
 ***********************************************************************/
void initiateMission(char *mission, MaesterInfo *info) {
    askPledgeEnvoysForUpdate(info, TYPE_NEW_MISSION, mission);
}