/***********************************************************************
 * @File    : memoryHandler.c
 * @Purpose : Implements initialization, cleanup, and memory management
 *            utilities for Maester-related structures and resources.
 * @Author  : Èlia Clavaguera and Alex Verdú
 * @Date    : 5/01/2026
 ***********************************************************************/
#include "memoryHandler.h"

/***********************************************************************
 * @Name : closePID
 * @Def  : Closes a file descriptor if valid and resets its value.
 * @Arg  : In  : PID = pointer to file descriptor
 ***********************************************************************/
void closePID(int *PID) {
    if (*PID > 0) {
        close(*PID);
        *PID = -1;
    }
}

/***********************************************************************
 * @Name : closeEnvoyPipes
 * @Def  : Closes all pipe file descriptors associated with envoys.
 * @Arg  : In  : info = pointer to MaesterInfo structure
 ***********************************************************************/
void closeEnvoyPipes(MaesterInfo *info) {
    for (int i = 0; i < info->maester.numEnvoys; i++) {
        if (info->envoyPipes[i][PIPE_WRITE] >= 0) {
            closePID(&info->envoyPipes[i][PIPE_WRITE]);
        }
        if (info->envoyPipes[i][PIPE_READ] >= 0) {
            closePID(&info->envoyPipes[i][PIPE_READ]);
        }
    }
}

/***********************************************************************
 * @Name : closeResources
 * @Def  : Closes open sockets, pipes, and client descriptors associated
 *         with the Maester process.
 * @Arg  : In  : info = pointer to MaesterInfo structure
 ***********************************************************************/
void closeResources(MaesterInfo *info) {
    if (info == NULL) return;

    closePID(&info->serverSocket);
    if (info->envoyPipes != NULL) {
        closeEnvoyPipes(info);
    }
    if (info->clientFd != NULL) {
        close((*info->clientFd));
        info->clientFd = NULL;
    }
}

/***********************************************************************
 * @Name : statusPledgeTracker
 * @Def  : Displays the current state of the pledge tracker for debugging
 *         and monitoring purposes.
 * @Arg  : In  : tracker = PledgeTracker structure
 ***********************************************************************/
void statusPledgeTracker(PledgeTracker tracker) {
    char *buffer;

    if (tracker.mission != NULL) {
        asprintf(&buffer, "\n\nPLEDGE TRACKER\n\tnPending: %d\n\tType of request: %d\n\tMission: %s\n\n", tracker.nPledgeStatusPending, tracker.typeOfRequest, tracker.mission);
    } else {
        asprintf(&buffer, "\n\nPLEDGE TRACKER\n\tnPending: %d\n\tType of request: %d\n\tMission: (NULL)\n\n", tracker.nPledgeStatusPending, tracker.typeOfRequest);
    }
    printR(buffer);
    free(buffer);
}

/***********************************************************************
 * @Name : initPledgeTracker
 * @Def  : Initializes a PledgeTracker structure to default values.
 * @Arg  : In  : tracker = pointer to PledgeTracker structure
 ***********************************************************************/
void initPledgeTracker(PledgeTracker *tracker) {
    if (tracker == NULL) {
        printR("Connection couldn't be initiated, because struct was null\n\n");
        return;
    }

    memset(tracker, 0, sizeof(PledgeTracker));
    tracker->mission = NULL;
    tracker->typeOfRequest = -1;
}

/***********************************************************************
 * @Name : initConnection
 * @Def  : Initializes a Connection structure with default values.
 * @Arg  : In  : connection = pointer to Connection structure
 ***********************************************************************/
void initConnection(Connection *connection) {
    if (connection == NULL) {
        printR("Connection couldn't be initiated, because struct was null\n\n");
        return;
    }

    connection->ip = NULL;
    connection->name = NULL;
    connection->port = -1;
}

/***********************************************************************
 * @Name : initMaesterRelations
 * @Def  : Initializes a MaesterRelations structure and its connection
 *         fields.
 * @Arg  : In  : relation = pointer to MaesterRelations structure
 ***********************************************************************/
void initMaesterRelations(MaesterRelations *relation) {
    if (relation == NULL) {
        printR("MaesterRelations couldn't be initiated, because struct was null\n\n");
        return;
    }

    memset(relation, 0, sizeof(MaesterRelations));
    initConnection(&relation->connection);
}

/***********************************************************************
 * @Name : initMaester
 * @Def  : Initializes a Maester structure and all its internal fields.
 * @Arg  : In  : maester = pointer to Maester structure
 ***********************************************************************/
void initMaester(Maester *maester) {
    if (maester == NULL) {
        printR("Maester couldn't be initiated, because struct was null\n\n");
        return;
    }

    memset(maester, 0, sizeof(Maester));
    initConnection(&maester->myMaester);
    initPledgeTracker(&maester->pledgeTracker);

    maester->path = NULL;
    maester->otherMaesters = NULL;
    maester->inventoryFilename = NULL;
    maester->pledges = NULL;
}

/***********************************************************************
 * @Name : initMaesterInfo
 * @Def  : Initializes a MaesterInfo structure and all nested components.
 * @Arg  : In  : info = pointer to MaesterInfo structure
 ***********************************************************************/
void initMaesterInfo(MaesterInfo *info) {
    if (info == NULL) {
        printR("Maester info couldn't be initiated, because struct was null\n\n");
        return;
    }

    memset(info, 0, sizeof(MaesterInfo));
    initMaester(&info->maester);

    info->exit = NULL;
    info->envoyStatus = NULL;
    info->missions = NULL;
    info->envoyPid = NULL;
    info->envoyPipes = NULL;
    info->lastInventoryRealm = NULL;
    info->clientFd = NULL;

    info->serverSocket = -1;
    info->msgQueue = -1;
}

/***********************************************************************
 * @Name : freeTradeList
 * @Def  : Frees memory associated with a trade inventory.
 * @Arg  : In  : tradeList = pointer to Inventory structure
 ***********************************************************************/
void freeTradeList(Inventory *tradeList) {
    if (tradeList->products == NULL) {
        tradeList->numProducts = 0;
        return;
    }

    free(tradeList->products);
    tradeList->products = NULL;
    tradeList->numProducts = 0;
}

/***********************************************************************
 * @Name : freeString
 * @Def  : Frees a dynamically allocated string if not NULL.
 * @Arg  : In  : string = pointer to string to free
 ***********************************************************************/
void freeString(char *string) {
    if (string != NULL) {
        free(string);
        string = NULL;
    }
}

/***********************************************************************
 * @Name : freePledgeTracker
 * @Def  : Frees dynamically allocated fields inside a PledgeTracker
 *         structure and resets its state.
 * @Arg  : In  : tracker = pointer to PledgeTracker structure
 ***********************************************************************/
void freePledgeTracker(PledgeTracker *tracker) {
    if (tracker->mission != NULL) {
        free(tracker->mission);
        tracker->mission = NULL;
    }
    memset(tracker, 0, sizeof(PledgeTracker));
}

/***********************************************************************
 * @Name : freeConnection
 * @Def  : Frees all dynamically allocated fields inside a Connection
 *         structure.
 * @Arg  : In  : connection = pointer to Connection structure
 ***********************************************************************/
void freeConnection(Connection *connection) {
    if (connection == NULL) return;

    freeString(connection->ip);
    freeString(connection->name);
}

/***********************************************************************
 * @Name : freeMission
 * @Def  : Releases all dynamically allocated memory associated with a
 *         Mission element.
 * @Arg  : In  : element = pointer to Mission structure
 ***********************************************************************/
void freeMission(Mission *element) {
    freeConnection(&element->fromMaester);
    if (element->extraInfo != NULL) {
        free(element->extraInfo);
    }
}

/***********************************************************************
 * @Name : freeMaesterRelations
 * @Def  : Frees resources associated with a MaesterRelations structure.
 * @Arg  : In  : relation = pointer to MaesterRelations structure
 ***********************************************************************/
void freeMaesterRelations(MaesterRelations *relation) {
    if (relation == NULL) return;

    freeConnection(&relation->connection);
    initMaesterRelations(relation);
}

/***********************************************************************
 * @Name : freePledge
 * @Def  : Frees dynamically allocated memory associated with a pledge.
 * @Arg  : In  : pledge = pointer to Pledge structure
 ***********************************************************************/
void freePledge(Pledge *pledge) {
    if (pledge == NULL) return;
    freeString(pledge->realmName);
}

/***********************************************************************
 * @Name : freeMaester
 * @Def  : Frees all dynamically allocated memory associated with a
 *         Maester structure and resets it.
 * @Arg  : In  : maester = pointer to Maester structure
 ***********************************************************************/
void freeMaester(Maester *maester) {
    if (maester == NULL) return;

    freeString(maester->path);
    freeConnection(&maester->myMaester);

    if (maester->otherMaesters != NULL) {
        for (int i = 0; i < maester->nMaesters; i++) {
            freeMaesterRelations(&maester->otherMaesters[i]);
        }
        free(maester->otherMaesters);
    }

    if (maester->pledges != NULL) {
        for (int i = 0; i < maester->nPledges; i++) {
            freePledge(&maester->pledges[i]);
        }
        free(maester->pledges);
    }
    
    freePledgeTracker(&maester->pledgeTracker);
    initMaester(maester);
}

/***********************************************************************
*
* @Name: freeMemory
* @Def : Releases all dynamically allocated memory used by the Maester
*        including configuration data, realm routes, and inventory
* @Arg : In  : maesterInfo = MaesterInfo structure with all allocated data
*        Out : None
* @Ret : None (void function)
*
***********************************************************************/
void freeMemory(MaesterInfo maesterInfo) {
    int i;

    closeEnvoyPipes(&maesterInfo);
    pthread_mutex_destroy(&maesterInfo.envoyMutex);

    if (maesterInfo.envoyStatus != NULL) {
        for (i = 0; i < maesterInfo.maester.numEnvoys; i++) {
            freeString(maesterInfo.envoyStatus[i]);
        }
        free(maesterInfo.envoyStatus);
    }

    freeMaester(&maesterInfo.maester);

    if (maesterInfo.envoyPipes != NULL) {
        free(maesterInfo.envoyPipes);
    }

    if (maesterInfo.envoyPid != NULL) {
        free(maesterInfo.envoyPid);
    }

    freeString(maesterInfo.lastInventoryRealm);
}

/***********************************************************************
 * @Name : freeWords
 * @Def  : Frees a dynamically allocated array of words.
 * @Arg  : In  : nWords = number of words
 *                words = pointer to array of strings
 ***********************************************************************/
void freeWords(int nWords, char ***words) {
    if (words == NULL || *words == NULL) {
        return;
    }

    for (int i = 0; i < nWords; i++) {
        free((*words)[i]);
    }

    free(*words);
    *words = NULL;
}