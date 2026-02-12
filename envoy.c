#include "envoy.h"
/***********************************************************************
 * @File    : envoy.c
 * @Purpose : Implements envoy process logic, mission handling, and
 *            communication with the Maester through IPC mechanisms.
 * @Author  : Èlia Clavaguera and Alex Verdú
 * @Date    : <date>
 ***********************************************************************/

EnvoyMessage listenToMsgQueue(int *status, EnvoyInfo *envoyInfo, MaesterInfo *info);

/***********************************************************************
 * @Name : finishMission
 * @Def  : Resets the envoy state after completing a mission and frees
 *         any dynamically allocated connection data.
 * @Arg  : In  : envoyInfo = pointer to the EnvoyInfo structure
 ***********************************************************************/
void finishMission(EnvoyInfo *envoyInfo) {

    envoyAvailabe(envoyInfo->pos, envoyInfo->msgQueue);
    
    envoyInfo->mission = AVAIL;
    envoyInfo->messageState = AVAIL;

    if (envoyInfo->exMaester.ip != NULL) {
        free(envoyInfo->exMaester.ip);
        envoyInfo->exMaester.ip = NULL;
    }

    if (envoyInfo->exMaester.name != NULL) {
        free(envoyInfo->exMaester.name);
        envoyInfo->exMaester.name = NULL;
    }

    envoyInfo->exMaester.port = -1;
    
}

/***********************************************************************
 * @Name : formatEnvoyStatus
 * @Def  : Formats and updates the envoy status string shown to the user.
 * @Arg  : In  : mission = mission description string
 *                exchangingMaester = name of the other maester
 *                envoyInfo = pointer to the EnvoyInfo structure
 ***********************************************************************/
void formatEnvoyStatus(char *mission, char *exchangingMaester, EnvoyInfo *envoyInfo) {
    char *status;
    char *nameInUpper = stringToUpperCopy(exchangingMaester);

    asprintf(&status, "%s with %s", mission, nameInUpper);
    setEnvoyStatus(status, envoyInfo->pos, envoyInfo->msgQueue);
    free(status);
    free(nameInUpper);

}

/***********************************************************************
 * @Name : recieveDecryptMessage
 * @Def  : Reads a protocol message from the envoy pipe and decrypts it.
 * @Arg  : In  : info = pointer to MaesterInfo structure
 *                status = pointer to status variable updated on error
 *                envoyPos = envoy position index
 *         Out : status = updated status value
 * @Ret  : Returns the decrypted message
 ***********************************************************************/
DecryptMessage recieveDecryptMessage(MaesterInfo *info, int *status, int envoyPos) {

    ProtocolMessage recievedMessage = startMessage();
    if (read(info->envoyPipes[envoyPos][PIPE_READ], &recievedMessage, sizeof(ProtocolMessage)) < 0) {
        *status = -1;
    }

    return decryptMessage(recievedMessage);
}

/***********************************************************************
 * @Name : notifyTimeout
 * @Def  : Handles a pledge timeout by notifying the system and freeing
 *         the envoy involved in the mission.
 * @Arg  : In  : posExMaester = index of the external maester
 *                envoy = pointer to EnvoyInfo structure
 *                info = pointer to MaesterInfo structure
 *                message = envoy message that triggered the timeout
 ***********************************************************************/
void notifyTimeout(int posExMaester, EnvoyInfo *envoy, MaesterInfo *info, EnvoyMessage message) {
    setNewAllianceNotification(PLEDGE_TIMEOUT, posExMaester, NULL, -1, envoy->msgQueue);
    ProtocolMessage msg = get0x31Message(NOT_OK, info->maester.myMaester.name);
    sendMessageViaHops(msg, envoy->exMaester.name, info);

    int nWords;
    char **words = splitStringFromIndex(message.text, 0, &nWords);

    if (nWords > 0) {
        if (strcmp(words[1], "mission") == 0) {
            char *buffer;
            asprintf(&buffer, "\nFreeing envoy, since pledge with %s has been pending for more than 2 minutes\n\n$ ", envoy->exMaester.name);
            printF(buffer, info);
            free(buffer);
        }
        freeWords(nWords, &words);
    }

}

/***********************************************************************
 * @Name : missionPledge
 * @Def  : Executes the pledge mission protocol with another maester.
 * @Arg  : In  : envoyInfo = pointer to EnvoyInfo structure
 *                info = pointer to MaesterInfo structure
 *                words = parsed command arguments
 * @Ret  : Returns mission status code
 ***********************************************************************/
int missionPledge(EnvoyInfo *envoyInfo, MaesterInfo *info, char **words) {
    DecryptMessage message;
    char *sigil = words[4];
    char *nameMaester = words[3];
    int posExMaester = realmExists(info->maester.otherMaesters, info->maester.nMaesters, nameMaester);
    int missionStatus, msgStatus = NEW_MESSAGE;
    int timeout;

    envoyInfo->mission = PLEDGE_MISSION;
    envoyInfo->messageState = START_PLEDGE;
    makeConnectionCopy(&envoyInfo->exMaester, info->maester.otherMaesters[posExMaester].connection);
    formatEnvoyStatus("PLEDGE", nameMaester, envoyInfo);

    do {

        if (msgStatus == NEW_MESSAGE) {

            switch(envoyInfo->messageState) {
                case START_PLEDGE:
                    missionStatus = startPledge(info, sigil, posExMaester, nameMaester, envoyInfo);
                    if (missionStatus == OK) {
                        envoyInfo->messageState = SEND_SIGIL;
                        timeout = time(NULL);
                    }
                    break;
                case SEND_SIGIL:
                    missionStatus = sendSigil(info, message, *envoyInfo, sigil);
                    if (missionStatus == OK) {
                        envoyInfo->messageState = END_PLEDGE_REQUEST;
                    }
                    freeDecryptedMessage(&message);
                    break;
                case END_PLEDGE_REQUEST:
                    missionStatus = answerSigilCheck(info, message, envoyInfo);
                    freeDecryptedMessage(&message);
                    if (missionStatus == OK) {
                        envoyInfo->messageState = PLEDGE_RESPONSE;
                    }
                    break;
                case PLEDGE_RESPONSE:
                    missionStatus = answerPledgeRespond(info, message, *envoyInfo, timeout);
                    freeDecryptedMessage(&message);
                    if (missionStatus == OK) {
                        missionStatus = FINISH;
                    }
                    break;
            }

        }

        if (missionStatus != FINISH) {
            EnvoyMessage maesterMessage = listenToMsgQueue(&msgStatus, envoyInfo, info);
                
            if (msgStatus == NEW_MESSAGE) {
                message = recieveDecryptMessage(info, &missionStatus, envoyInfo->pos);
            } else if (msgStatus == END_ENVOY) {
                return END_ENVOY;
            } else if (msgStatus == TIMEOUT_CHECK) {

                if (difftime(time(NULL), timeout) >= 120) {
                    notifyTimeout(posExMaester, envoyInfo, info, maesterMessage);
                    missionStatus = FINISH;
                } else {
                    setNewAllianceNotification(PLEDGE_PENDING, posExMaester, NULL, -1, envoyInfo->msgQueue);
                }

            } else if (msgStatus == ERROR) {
                return ERROR;
            }
        }

    } while(missionStatus != FINISH);

    return 1;
}

/***********************************************************************
 * @Name : missionListProducts
 * @Def  : Executes a mission to request and receive a product list
 *         from another maester.
 * @Arg  : In  : envoyInfo = pointer to EnvoyInfo structure
 *                info = pointer to MaesterInfo structure
 *                words = parsed command arguments
 * @Ret  : Returns OK, ERROR, or END_ENVOY
 ***********************************************************************/
int missionListProducts(EnvoyInfo *envoyInfo, MaesterInfo *info, char **words) {
    DecryptMessage message;
    char *nameMaester = words[4];
    int posExMaester = realmExists(info->maester.otherMaesters, info->maester.nMaesters, nameMaester);
    int missionStatus;
    char *extraInfo = NULL;
    int msgStatus;

    envoyInfo->mission = LIST_PRODUCTS_MISSION;
    envoyInfo->messageState = START_LIST_PRODUCTS;
    makeConnectionCopy(&envoyInfo->exMaester, info->maester.otherMaesters[posExMaester].connection);
    formatEnvoyStatus("LIST PRODUCTS", nameMaester, envoyInfo);

    do {
        switch(envoyInfo->messageState) {
            case START_LIST_PRODUCTS:
                missionStatus = startListProducts(info, posExMaester);
                if (missionStatus == OK) {
                    envoyInfo->messageState = LIST_RESPONSE;
                }
                break;
            case LIST_RESPONSE:
                missionStatus = answerListResponse(info, message, envoyInfo, &extraInfo);
                if (missionStatus == OK) {
                    envoyInfo->messageState = RECIEVE_LIST_TRANSFER;
                }
                freeDecryptedMessage(&message);
                break;
            case RECIEVE_LIST_TRANSFER:
                missionStatus = answerListTransfer(info, message, envoyInfo, &extraInfo);
                freeDecryptedMessage(&message);
                if (missionStatus == OK) {
                    missionStatus = FINISH;
                }
                break;
        }

        if (missionStatus != FINISH) {
            listenToMsgQueue(&msgStatus, envoyInfo, info);
            if (msgStatus == NEW_MESSAGE) {
                message = recieveDecryptMessage(info, &missionStatus, envoyInfo->pos);
            } else if (msgStatus == ERROR) {
                return ERROR;
            } else if (msgStatus == END_ENVOY) {
                return END_ENVOY;
            }
        }

    } while(missionStatus != FINISH);

    if (extraInfo != NULL) {
        free(extraInfo);
    }

    return OK;
}

/***********************************************************************
 * @Name : missionStartTrade
 * @Def  : Executes a trade mission by sending and receiving trade
 *         order information with another maester.
 * @Arg  : In  : envoyInfo = pointer to EnvoyInfo structure
 *                info = pointer to MaesterInfo structure
 *                words = parsed command arguments
 * @Ret  : Returns OK, ERROR, or END_ENVOY
 ***********************************************************************/
int missionStartTrade(EnvoyInfo *envoyInfo, MaesterInfo *info, char **words) {
    DecryptMessage message;
    char *nameMaester = words[4];
    int posExMaester = realmExists(info->maester.otherMaesters, info->maester.nMaesters, nameMaester);
    int missionStatus;
    int msgStatus;
    char *filename = NULL;
    asprintf(&filename, "%s_trade_order.txt", nameMaester);

    envoyInfo->mission = START_TRADE_MISSION;
    envoyInfo->messageState = START_TRADE;
    makeConnectionCopy(&envoyInfo->exMaester, info->maester.otherMaesters[posExMaester].connection);
    formatEnvoyStatus("START TRADE", nameMaester, envoyInfo);

    do {
        switch(envoyInfo->messageState) {
            case START_TRADE:
                missionStatus = startTrade(info, posExMaester, filename);
                if (missionStatus == OK) {
                    envoyInfo->messageState = TRANSFER_ORDER;
                }
                break;
            case TRANSFER_ORDER:
                missionStatus = sendOrderTransfer(info, message, envoyInfo, filename);
                if (missionStatus == OK) {
                    envoyInfo->messageState = RECIEVE_RESPONSE;
                }
                freeDecryptedMessage(&message);
                break;
            case RECIEVE_RESPONSE:
                missionStatus = endOrderTransfer(message, envoyInfo);
                if (missionStatus == OK) {
                    envoyInfo->messageState = END_TRADE;
                }
                freeDecryptedMessage(&message);
                break;
            case END_TRADE:
                missionStatus = endTrade(info, message, envoyInfo, filename);
                freeDecryptedMessage(&message);
                if (missionStatus == OK) {
                    missionStatus = FINISH;
                }
                break;
        }

        if (missionStatus != FINISH) {
            listenToMsgQueue(&msgStatus, envoyInfo, info);
            if (msgStatus == NEW_MESSAGE) {
                message = recieveDecryptMessage(info, &missionStatus, envoyInfo->pos);
            } else if (msgStatus == ERROR) {
                if (filename != NULL) {
                    free(filename);
                }
                return ERROR;
            } else if (msgStatus == END_ENVOY) {
                if (filename != NULL) {
                    free(filename);
                }
                return END_ENVOY;
            }
        }

    } while(missionStatus != FINISH);

    if (filename != NULL) {
        free(filename);
    }

    return OK;
}

/***********************************************************************
 * @Name : startMission
 * @Def  : Dispatches and executes the appropriate mission type based
 *         on the received command.
 * @Arg  : In  : envoyInfo = pointer to EnvoyInfo structure
 *                info = pointer to MaesterInfo structure
 *                words = parsed command arguments
 * @Ret  : Returns the final mission status
 ***********************************************************************/
int startMission(EnvoyInfo *envoyInfo, MaesterInfo *info, char **words) {
    int status = 1;

    if (strcasecmp(words[2], "Pledge") == 0) {
        status = missionPledge(envoyInfo, info, words);

    } else if (strcasecmp(words[2], "Start") == 0) {
        status = missionStartTrade(envoyInfo, info, words);
    } else if (strcasecmp(words[2], "list") == 0) {
        status = missionListProducts(envoyInfo, info, words);
    }

    finishMission(envoyInfo);
    return status;
}

/***********************************************************************
 * @Name : updateConnection
 * @Def  : Updates connection information for a maester after a
 *         successful alliance.
 * @Arg  : In  : info = pointer to MaesterInfo structure
 *                words = parsed command arguments
 ***********************************************************************/
void updateConnection(MaesterInfo *info, char **words) {
    int pos = atoi(words[1]);

    info->maester.otherMaesters[pos].isAlly = 1;
    free(info->maester.otherMaesters[pos].connection.ip);
    info->maester.otherMaesters[pos].connection.ip = NULL;

    addTextToString(&info->maester.otherMaesters[pos].connection.ip, words[2], 0);
    info->maester.otherMaesters[pos].connection.port = atoi(words[3]);
}

/***********************************************************************
 * @Name : listenToMsgQueue
 * @Def  : Listens for messages from the message queue and dispatches
 *         actions based on the received command.
 * @Arg  : In  : status = pointer to status variable
 *                envoyInfo = pointer to EnvoyInfo structure
 *                info = pointer to MaesterInfo structure
 *         Out : status = updated status value
 * @Ret  : Returns the received EnvoyMessage
 ***********************************************************************/
EnvoyMessage listenToMsgQueue(int *status, EnvoyInfo *envoyInfo, MaesterInfo *info) {
    EnvoyMessage message = recieveMessage(envoyInfo->msgQueue, envoyInfo->pos+2, 0);
    
    if (message.type < 0) {
        *status = -1;
        return message;
    }

    int nWords;
    char **words = splitStringFromIndex(message.text, 0, &nWords);
    
    if (nWords > 0) {
        *status = atoi(words[0]);

        switch(*status) {
            case END_ENVOY:
                *status = END_ENVOY;
                break;
            case START_MISSION:
                *status = startMission(envoyInfo, info, words);
                break;
            case UPDATE_CONNECTION:
                updateConnection(info, words);
                break;
        }

        freeWords(nWords, &words);
    }

    nWords = 0;
    return message;
}

/***********************************************************************
 * @Name : envoyLogic
 * @Def  : Main execution loop for an envoy process, handling missions
 *         until termination is requested.
 * @Arg  : In  : info = pointer to MaesterInfo structure
 *                pos = envoy position index
 ***********************************************************************/
void envoyLogic(MaesterInfo *info, int pos) {
    EnvoyInfo envoyInfo;
    int status;

    //make envoyInfo empty
    memset(&envoyInfo, 0, sizeof(envoyInfo));
    envoyInfo.exMaester.ip = NULL;
    envoyInfo.exMaester.name = NULL;

    envoyInfo.pos = pos;
    envoyInfo.msgQueue = connectToMessageQueue(info);

    do {
        listenToMsgQueue(&status, &envoyInfo, info);
    } while (status != END_ENVOY && status != ERROR);

    freeMemory(*info);
    _exit(0);
}

/***********************************************************************
 * @Name : startEnvoys
 * @Def  : Creates envoy processes, initializes IPC mechanisms, and
 *         launches envoy execution logic.
 * @Arg  : In  : info = pointer to MaesterInfo structure
 ***********************************************************************/
void startEnvoys(MaesterInfo *info) {
    //create forks and pipes, and split paths (parent returns to main, children go to function)
    info->envoyPipes = malloc(sizeof(int[2]) * info->maester.numEnvoys);
    info->envoyPid = malloc(sizeof(pid_t) * info->maester.numEnvoys);
    info->envoyStatus = (char**) malloc (sizeof(char*) * info->maester.numEnvoys);

    for (int i = 0; i < info->maester.numEnvoys; i++) {
        info->envoyStatus[i] = NULL;
        info->envoyPid[i] = -1;
        info->envoyPipes[i][PIPE_READ] = -1;
        info->envoyPipes[i][PIPE_WRITE] = -1;
    }

    for (int i = 0; i < info->maester.numEnvoys; i++) {

        if (pipe(info->envoyPipes[i]) == -1) {
            printR("Error creating envoy pipe\n");
            return;
        }

        pid_t pid = fork();

        if (pid > 0) {                                  //parent
            info->envoyPid[i] = pid;
            closePID(&info->envoyPipes[i][PIPE_READ]);

        } else if (pid == 0) {                          //children
            signal(SIGINT, SIG_IGN);                                        // Children ignore SIGINT
            closePID(&info->envoyPipes[i][PIPE_WRITE]);
            closePID(&info->serverSocket);
            key_t terminalKey = keyCreation(info, SEMAPHORE_TERMINAL);
            key_t inventoryKey = keyCreation(info, SEMAPHORE_INVENTORY);
            constructSemaphores(info, terminalKey, inventoryKey);
            envoyLogic(info, i);
            _exit(0);
        } else {
            printR("Error creating fork\n");
            closePID(&info->envoyPipes[i][PIPE_READ]);
            closePID(&info->envoyPipes[i][PIPE_WRITE]);
            return;
        }

    }
}

/***********************************************************************
 * @Name : stopAllEnvoys
 * @Def  : Sends a termination command to all active envoys.
 * @Arg  : In  : info = pointer to MaesterInfo structure
 ***********************************************************************/
void stopAllEnvoys(MaesterInfo *info) {
    char *msg = NULL;
    asprintf(&msg, "%d", END_ENVOY);
    
    for (int i = 0; i < info->maester.numEnvoys; i++) {
        sendQueueMessage(info->msgQueue, i + 2, msg);
    }
    
    free(msg);
}

/***********************************************************************
 * @Name : waitForEnvoys
 * @Def  : Waits for all envoy processes to terminate.
 * @Arg  : In  : info = pointer to MaesterInfo structure
 ***********************************************************************/
void waitForEnvoys(MaesterInfo *info) {
    for (int i = 0; i < info->maester.numEnvoys; i++) {
        waitpid(info->envoyPid[i], NULL, 0);
    }
}