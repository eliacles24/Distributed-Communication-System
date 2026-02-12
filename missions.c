/***********************************************************************
 * @File    : missions.c
 * @Purpose : Implements all mission workflows handled by the Maester,
 *            including pledges, product listing, and trade operations,
 *            as well as message routing and validation across missions.
 * @Author  : Èlia Clavaguera and Alex Verdú
 * @Date    : 23/11/2025
 ***********************************************************************/
#include "missions.h"

/***********************************************************************
 * @Name : checkEnvoyAvail
 * @Def  : Searches for an available envoy slot.
 * @Arg  : In  : info = pointer to MaesterInfo structure
 * @Ret  : Returns envoy index if available, -1 otherwise
 ***********************************************************************/
int checkEnvoyAvail(MaesterInfo *info) {

    for (int i = 0; i < info->maester.numEnvoys; i++) {
        if (info->envoyStatus[i] == NULL) {
            return i;
        }
    }
    
    return -1;
}

/***********************************************************************
 * @Name : sendMessageViaHops
 * @Def  : Sends a protocol message to a destination realm using routing
 *         hops when required.
 * @Arg  : In  : message = protocol message to send
 *                recieverName = destination realm name
 *                info = pointer to MaesterInfo structure
 * @Ret  : Returns 1 on success, -1 on failure
 ***********************************************************************/
int sendMessageViaHops(ProtocolMessage message, char* recieverName, MaesterInfo *info) {

    int recieverPos = realmExists(info->maester.otherMaesters, info->maester.nMaesters, recieverName);
    Connection hop = findNextHop(recieverPos, info);
    if (hop.ip != NULL && hop.port != -1) {
        if (sendProtocolMessage(message, hop.ip, hop.port) > 0) {
            return 1;
        }
    }

    return -1;
}

/*************************************************************************************************************************************************************
****************************************************************** Start pledge ******************************************************************************
*************************************************************************************************************************************************************/

/***********************************************************************
 * @Name : startPledge
 * @Def  : Initiates a pledge request with another realm.
 * @Arg  : In  : info = pointer to MaesterInfo structure
 *                sigil = sigil file name
 *                recieverPos = receiver realm index
 *                recieverName = receiver realm name
 *                envoy = pointer to EnvoyInfo structure
 * @Ret  : Returns OK on success, ERROR on failure
 ***********************************************************************/
int startPledge(MaesterInfo *info, char *sigil, int recieverPos, char *recieverName, EnvoyInfo *envoy) {
    char *buffer;
    int status;

    ProtocolMessage msg = get0x01Message((*info), recieverPos, sigil);
    if (sendMessageViaHops(msg, recieverName, info) < 0) {
        asprintf(&buffer, "Couldn't send pledge request message to %s. Pledge request wasn't started\n$ ", envoy->exMaester.name);
        status = ERROR;
    } else {
        asprintf(&buffer, "Pledge sent to %s\n\n$ ", envoy->exMaester.name);
        setNewAllianceNotification(PLEDGE_PENDING, recieverPos, NULL, -1, envoy->msgQueue);
        status = OK;
    }

    printF(buffer, info);
    free(buffer);
    return status;
}

/***********************************************************************
 * @Name : answerPledge
 * @Def  : Processes an incoming pledge request and sends an ACK or NACK.
 * @Arg  : In  : info = pointer to MaesterInfo structure
 *                message = decrypted protocol message
 *                messagesList = active missions list
 ***********************************************************************/
void answerPledge(MaesterInfo *info, DecryptMessage message, LinkedList *messagesList) {
    ProtocolMessage msg;
    int nWords = 0;
    char **dataWords = splitStringFromIndex(message.data, 0, &nWords);
    char *buffer = NULL;

    if (nWords != 4) {
        msg = get0x31Message(NOT_OK, info->maester.myMaester.name);
        asprintf(&buffer, "\nRecieved pledge request with incorrect amount of data. Rejecting request\n\n$ ");
    } else {

        int realmPos = realmExists(info->maester.otherMaesters, info->maester.nMaesters, dataWords[0]);
    
        if (realmPos == 0) {
            //REALM DOESN'T EXIST
            msg = get0x31Message(0, info->maester.myMaester.name);
            asprintf(&buffer, "\nRecieved pledge request from %s. This realm doesn't exist. Rejecting request\n\n$ ", dataWords[0]);
        } else if (info->maester.otherMaesters[realmPos].isAlly != 0) {
            //PROCESS IS ALREADY STARTED / WE ARE ALREADY ALLIES
            msg = get0x31Message(0, info->maester.myMaester.name);
            asprintf(&buffer, "\nRecieved plede request from %s. We are already allies. Rejecting request\n\n$ ", dataWords[0]);
            modifyPledge(info, realmPos, PLEDGE_ABORTED);
        } else {
            msg = get0x31Message(OK, info->maester.myMaester.name);
            modifyPledge(info, realmPos, PLEDGE_WAITING_FOR_RESPONSE);
        }
    }

    //SEND MESSAGE directly
    if (message.ipSender != NULL && message.portSender != -1) {
        char *tmp = NULL;
        int size = addTextToString(&tmp, message.data, 0);
        addTextToString(&tmp, "&0", size);

        prepareDestinationFile(dataWords[1], info);

        Mission thisMission = createMissionElement(dataWords[0], message.ipSender, message.portSender, tmp, PLEDGE_MISSION, ACK_FILE);
        LINKEDLIST_add(messagesList, thisMission);
        if (sendProtocolMessage(msg, message.ipSender, message.portSender) == -1) {
            asprintf(&buffer, "Couldn't send pledge response to %s\n", dataWords[0]);
            printF(buffer, info);
            free(buffer);
            int realmPos = realmExists(info->maester.otherMaesters, info->maester.nMaesters, dataWords[0]);
            modifyPledge(info, realmPos, PLEDGE_ABORTED);
        }
        
        free(tmp);
    }

    if (buffer != NULL) {
        printF(buffer, info);
        free(buffer);
    }

    freeWords(nWords, &dataWords);
}

/***********************************************************************
 * @Name : sendSigil
 * @Def  : Transfers the sigil file as part of an active pledge mission.
 * @Arg  : In  : info = pointer to MaesterInfo structure
 *                msg = decrypted protocol message
 *                envoyInfo = envoy mission context
 *                sigil = sigil file name
 * @Ret  : Returns 1 on success, -1 on failure
 ***********************************************************************/
int sendSigil(MaesterInfo *info, DecryptMessage msg, EnvoyInfo envoyInfo, char *sigil) {
    int nData = 0;
    char **dataWords;

    //Not our mission
    if (envoyInfo.mission != PLEDGE_MISSION) {
        return 0;
    }

    dataWords = splitStringFromIndex(msg.data, 0, &nData);

    //Not the maester we are doing this mission with
    if (strcmp(envoyInfo.exMaester.name, dataWords[1]) != 0) {
        freeWords(nData, &dataWords);
        return 0;
    }

    int recieverPos = realmExists(info->maester.otherMaesters, info->maester.nMaesters, dataWords[1]);
    
    //not an expected message
    if (ACK_FILE != msg.type && !isErrorMessage(msg.type)) {
        freeWords(nData, &dataWords);
        return 0;
    } else {

        //We finish the mission, recieved negative response
        if (isErrorMessage(msg.type) || strcmp(dataWords[0], "OK") != 0) {
            freeWords(nData, &dataWords);
            
            if (isErrorMessage(msg.type)) {
                printF("Recieved error message. Pledge request aborted\n$ ", info);
                abortPledge(recieverPos, envoyInfo.msgQueue);
            } else {
                printF("Recieved negative response. Pledge request aborted\n$ ", info);
                abortPledge(recieverPos, envoyInfo.msgQueue);
            }
            
            return -1;
        }
    }
    
    //WE START DATA TRANSFER
    int lastPartRead = 0;
    uint8_t data[275];
    int bytesReadOut = 0;
    int result;
    char *buffer = NULL;

    do {
        result = getFileData(sigil, &lastPartRead, info, data, &bytesReadOut);

        if (result < 0) {
            asprintf(&buffer, "Error reading %s sigil file\n$ ", sigil);
            printF(buffer, info);
            free(buffer);
            freeWords(nData, &dataWords);
            abortPledge(recieverPos, envoyInfo.msgQueue);
            return -1;
        }

        if (bytesReadOut == 0) {
            break;  
        }
        
        ProtocolMessage message = get0x02Message(*info, envoyInfo.exMaester, data, (uint16_t)bytesReadOut);
        
        if (sendMessageViaHops(message, envoyInfo.exMaester.name, info) < 0) {
            printF("Request interrupted while sending sigil information. Aborting pledge\n$ ", info);
            freeWords(nData, &dataWords);
            abortPledge(recieverPos, envoyInfo.msgQueue);
            return -1;
        }

    } while (result == 0);

    freeWords(nData, &dataWords);
    return 1;
}

/***********************************************************************
 * @Name : answerSigil
 * @Def  : Receives sigil data, validates checksum, and finalizes pledge.
 * @Arg  : In  : info = pointer to MaesterInfo structure
 *                message = decrypted protocol message
 *                messagesList = active missions list
 ***********************************************************************/
void answerSigil(MaesterInfo *info, DecryptMessage message, LinkedList *messagesList) {
    //We find our mission
    int posMission, status = 1;
    Mission *mission = findMissionByIp(messagesList, message.ipSender, &posMission, PLEDGE_MISSION);

    if (posMission < 0) {
        printF("Recieved sigil transfer that wasn't expected. Ignoring message\n$ ", info);
        return;
    }

    int nWords = 0;
    char **words = splitStringFromIndex(mission->extraInfo, 0, &nWords);

    if (nWords != 5 || words == NULL) {
        freeWords(nWords, &words);
        return;
    }

    char *path = words[1];
    int fileSize = atoi(words[2]);
    int bytesReceived = atoi(words[4]);

    appendDataToFile(path, (uint8_t *)message.data, message.data_length, info);
    bytesReceived += message.data_length;

    if (bytesReceived < fileSize) {     // Not done, more data to receive.
        char *newExtraInfo = NULL;
        asprintf(&newExtraInfo, "%s&%s&%s&%s&%d", words[0], words[1], words[2], words[3], bytesReceived);
        free(mission->extraInfo);
        mission->extraInfo = NULL;
        addTextToString(&mission->extraInfo, newExtraInfo, 0);
        freeWords(nWords, &words);
        free(newExtraInfo);
        return;
    }

    char *fullPath = NULL;
    asprintf(&fullPath, "data%s/%s", info->maester.path, path);
    char *md5sum = NULL;
    getMD5Sum(fullPath, &md5sum, *info);
    
    ProtocolMessage msg;
    if (strcmp(md5sum, words[3]) == 0) {
        msg = get0x32Message(1, info->maester.myMaester.name);
    } else {
        msg = get0x32Message(0, info->maester.myMaester.name);
        int recieverPos = realmExists(info->maester.otherMaesters, info->maester.nMaesters, mission->fromMaester.name);
        printF("Recieved pledge request with sigil data transfer of incorrect MD5Sum\n$ ", info);
        modifyPledge(info, recieverPos, PLEDGE_ABORTED);
        status = 0;
    }
    mission->lastMessage = ACK_MD5SUM;

    free(md5sum);
    free(fullPath);

    fillOriginField(msg.origin, info->maester.myMaester.ip, info->maester.myMaester.port);
    setChecksum(&msg);
    
    if (message.ipSender != NULL && message.portSender != -1) {
        if (sendProtocolMessage(msg, message.ipSender, message.portSender) == -1) {
            printF("Couldn't send MD5Sum response. Maester is disconnected. Aborting pledge\n$ ", info);
            status = 0;
            int recieverPos = realmExists(info->maester.otherMaesters, info->maester.nMaesters, mission->fromMaester.name);
            modifyPledge(info, recieverPos, PLEDGE_ABORTED);
        }
    } else {
        LINKEDLIST_remove(messagesList, posMission);
    }

    if (!status) {
        LINKEDLIST_remove(messagesList, posMission);
    }
    
    freeWords(nWords, &words);
}

/***********************************************************************
 * @Name : answerSigilCheck
 * @Def  : Handles MD5 checksum verification response for a pledge.
 * @Arg  : In  : info = pointer to MaesterInfo structure
 *                msg = decrypted protocol message
 *                envoy = pointer to EnvoyInfo structure
 * @Ret  : Returns status of pledge continuation
 ***********************************************************************/
int answerSigilCheck(MaesterInfo *info, DecryptMessage msg, EnvoyInfo *envoy) {
    char *buffer = NULL;
    int status;

    //not the message for this envoy
    if (envoy->mission != PLEDGE_MISSION) {
        return 0;
    }

    if (ACK_MD5SUM != msg.type && !isErrorMessage(msg.type)) {
        return 0;
    }

    int nWords;
    char **words = splitStringFromIndex(msg.data, 0, &nWords);
    
    //not the correct sending maester - not for this envoy
    if (strcmp(envoy->exMaester.name, words[1]) != 0) {
        freeWords(nWords, &words);
        return 0;
    }

    int recieverPos = realmExists(info->maester.otherMaesters, info->maester.nMaesters, words[1]);

    if (strcmp(words[0], "CHECK_OK") == 0) {

        ProtocolMessage message = get0x31Message(OK, info->maester.myMaester.name);

        if (sendProtocolMessage(message, msg.ipSender, msg.portSender) > 0) {
            status = 1;
        } else {
            asprintf(&buffer, "\nPledge request with %s was aborted. Couldn't connect with realm\n\n$ ", words[1]);
            abortPledge(recieverPos, envoy->msgQueue);
            status = -1;
        }
    } else {
        asprintf(&buffer, "\nPledge request with %s was aborted due to negative ACK\n\n$ ", words[1]);
        abortPledge(recieverPos, envoy->msgQueue);
        status = -1;
    }

    if (buffer != NULL) {
        printF(buffer, info);
        free(buffer);
    }
    
    freeWords(nWords, &words);
    return status;
}

/***********************************************************************
 * @Name : endPledge
 * @Def  : Finalizes a pledge request after receiving confirmation.
 * @Arg  : In  : info = pointer to MaesterInfo structure
 *                msg = decrypted protocol message
 *                messagesList = active missions list
 * @Ret  : Returns 0 on success, -1 on error
 ***********************************************************************/
int endPledge(MaesterInfo *info, DecryptMessage msg, LinkedList *messagesList) {
    int nWords;
    char **words = splitStringFromIndex(msg.data, 0, &nWords);
    char *buffer;

    int missionPos;
    Mission *mission = findMissionByName(messagesList, words[1], &missionPos, PLEDGE_MISSION);

    if (msg.type != ACK_FILE || missionPos < 0) {
        return -1;
    }

    asprintf(&buffer, "\nRecieved pledge request from %s. Please provide a response\n$ ", words[1]);
    printF(buffer, info);
    free(buffer);

    mission->lastMessage = ALLIANCE_REQUEST_RESPONSE;

    freeWords(nWords, &words);
    return 0;
}

/*************************************************************************************************************************************************************
****************************************************************** Pledge respond ****************************************************************************
*************************************************************************************************************************************************************/

/***********************************************************************
 * @Name : startPledgeRespond
 * @Def  : Sends a pledge acceptance or rejection to another realm.
 * @Arg  : In  : info = pointer to MaesterInfo structure
 *                response = user response string
 *                recieverPos = receiver realm index
 * @Ret  : Returns OK or NOT_OK
 ***********************************************************************/
int startPledgeRespond(MaesterInfo *info, char *response, int recieverPos) {
    int isAccept = NOT_OK;
    int missionPos;
    Mission *mission = findMissionByName(info->missions, info->maester.otherMaesters[recieverPos].connection.name, &missionPos, PLEDGE_MISSION);

    if (missionPos < 0) {
        printF("No pledge request pending from this maester\n$ ", info);
        return NOT_OK;
    }

    if (mission->extraInfo != NULL) {
        free(mission->extraInfo);
        mission->extraInfo = NULL;
    }
    mission->lastMessage = ALLIANCE_REQUEST_RESPONSE;

    if (strcasecmp(response, "ACCEPT") == 0) {
        isAccept = OK;
    } else {
        manageSetAlliance(PLEDGE_REJECTED, recieverPos, info, NULL, -1);
        addTextToString(&mission->extraInfo, "REJECTED", 0);
    }

    ProtocolMessage msg = get0x03Message(*info, recieverPos, isAccept);

    Connection hop = findNextHop(recieverPos, info);
    if (hop.ip != NULL && hop.port != ERROR) {
        if (sendProtocolMessage(msg, hop.ip, hop.port) == -1) {
            printF("Connection couldn't be established. Message wasn't sent\n$ ", info);
            return ERROR;
        }
    } else {
        printF("Connection couldn't be established. Message wasn't sent\n$ ", info);
        return ERROR;
    }

    return OK;
}

/***********************************************************************
 * @Name : answerPledgeRespond
 * @Def  : Processes the response to a previously sent pledge request.
 * @Arg  : In  : maesterInfo = pointer to MaesterInfo structure
 *                message = decrypted protocol message
 *                envoy = envoy context
 *                timer = request timestamp
 * @Ret  : Returns OK, ERROR, or IGNORED
 ***********************************************************************/
int answerPledgeRespond(MaesterInfo *maesterInfo, DecryptMessage message, EnvoyInfo envoy, int timer) {
    int nWords = 0, realmPosition = -1;
    char **words = NULL, *buffer = NULL;
    ProtocolMessage msg;

    words = splitStringFromIndex(message.data, 0, &nWords);

    //not our type of message
    if (message.type != ALLIANCE_REQUEST_RESPONSE) {
        freeWords(nWords, &words);
        return IGNORED;
    }

    if (nWords < 2) {
        msg = get0x31Message(NOT_OK, maesterInfo->maester.myMaester.name);
        printF("\nRecieved pledge response with wrong format. Rejecting message\n$ ", maesterInfo);
    } else {

        //Not our exchanging maester
        if (strcmp(words[1], envoy.exMaester.name) != 0) {
            freeWords(nWords, &words);
            return IGNORED;
        }

        if (difftime(time(NULL), timer) >= 120) {                     //timeout
            msg = get0x31Message(NOT_OK, maesterInfo->maester.myMaester.name);
            asprintf(&buffer, "\nRecieved pledge response from %s. Rejected due to timeout\n$ ", envoy.exMaester.name);
            setNewAllianceNotification(PLEDGE_TIMEOUT, realmPosition, message.ipSender, message.portSender, envoy.msgQueue);
        } else {
            realmPosition = realmExists(maesterInfo->maester.otherMaesters, maesterInfo->maester.nMaesters, envoy.exMaester.name);

            if (realmPosition == ERROR) {
                freeWords(nWords, &words);
                return ERROR;
            }

            if (strcmp(words[0], "ACCEPT") == 0) {
                msg = get0x31Message(OK, maesterInfo->maester.myMaester.name);
                asprintf(&buffer, "Recieved pledge response from %s. You are now allied with %s\n$ ", envoy.exMaester.name, envoy.exMaester.name);
                setNewAllianceNotification(PLEDGE_ACCEPTED, realmPosition, message.ipSender, message.portSender, envoy.msgQueue);
            } else {
                msg = get0x31Message(NOT_OK, maesterInfo->maester.myMaester.name);
                asprintf(&buffer, "Recieved negative pledge response from %s. You are not allied with %s\n$ ", envoy.exMaester.name, envoy.exMaester.name);
                setNewAllianceNotification(PLEDGE_REJECTED, realmPosition, message.ipSender, message.portSender, envoy.msgQueue);
            }

        }

    }

    if (sendProtocolMessage(msg, message.ipSender, message.portSender) == -1) {
        printF("Couldn't send pledge response acknowledgement. Maester is disconnected.\n$ ", maesterInfo);
        realmPosition = realmExists(maesterInfo->maester.otherMaesters, maesterInfo->maester.nMaesters, envoy.exMaester.name);
        setNewAllianceNotification(PLEDGE_REJECTED, realmPosition, message.ipSender, message.portSender, envoy.msgQueue);
        freeWords(nWords, &words);
        if (buffer != NULL) {
            free(buffer);
        }
        return ERROR;
    }

    if (buffer != NULL) {
        printF(buffer, maesterInfo);
        free(buffer);
    }
    freeWords(nWords, &words);

    return OK;
}

/***********************************************************************
 * @Name : endPledgeRespond
 * @Def  : Completes a pledge response workflow and updates alliance
 *         status.
 * @Arg  : In  : info = pointer to MaesterInfo structure
 *                msg = decrypted protocol message
 * @Ret  : Returns OK, ERROR, or IGNORED
 ***********************************************************************/
int endPledgeRespond(MaesterInfo *info, DecryptMessage msg) {
    int setAlliance = FALSE, nWords, missionPos;
    char **words = splitStringFromIndex(msg.data, 0, &nWords);

    //Not an expected message
    if (msg.type != ACK_FILE && msg.type != NACK && msg.type != UNKNOWN_REALM_ERROR) {
        freeWords(nWords, &words);
        return IGNORED;
    }

    if (nWords < 2) {
        printF("In end pledge response - erroneous frame\n", info);
        freeWords(nWords, &words);
        return ERROR;
    }

    char *realmName = words[1];
    char *response = words[0];
    Mission *mission = findMissionByName(info->missions, realmName, &missionPos, PLEDGE_MISSION);

    //WE CAN'T FIND ANY PENDING PLEDGE REQUESTS FOR THIS REALM
    if (missionPos < 0) {
        freeWords(nWords, &words);
        return IGNORED;
    }

    //Not our exchanging maester
    if (strcmp(mission->fromMaester.name, realmName) != 0) {
        freeWords(nWords, &words);
        return IGNORED;
    }

    if (msg.type == ACK_FILE) {
        if (strcmp(response, "OK") == 0) {
            setAlliance = TRUE;
        }
    }

    if (msg.type == UNKNOWN_REALM_ERROR) {
        setAlliance = ERROR;
    }

    int realmPos = realmExists(info->maester.otherMaesters, info->maester.nMaesters, realmName);
    if (realmPos == ERROR) {
        printF("Recieved message response. Couln't find realm to ally with. Ending pledge request\n$ ", info);
        freeWords(nWords, &words);
        return ERROR;
    }

    if (setAlliance == TRUE) {
        char *buffer = NULL;
        asprintf(&buffer, "Alliance with %s forged successfully!\n$ ", info->maester.otherMaesters[realmPos].connection.name);
        printF(buffer, info);
        free(buffer);
        manageSetAlliance(PLEDGE_ACCEPTED, realmPos, info, mission->fromMaester.ip, mission->fromMaester.port);
    } else if (setAlliance == ERROR)  {
        printF("Alliance request rejected due to unknown realm error\n", info);
        manageSetAlliance(PLEDGE_REJECTED, realmPos, info, mission->fromMaester.ip, mission->fromMaester.port);
        printF("$ ", info);
    } else {
        char *buffer = NULL;
        asprintf(&buffer, "Alliance with %s was refused!\n$ ", words[1]);
        printF(buffer, info);
        free(buffer);
        if (mission->extraInfo == NULL || strcmp(mission->extraInfo, "REJECTED") != 0) {
            manageSetAlliance(PLEDGE_TIMEOUT, realmPos, info, mission->fromMaester.ip, mission->fromMaester.port);
        }
    }

    LINKEDLIST_remove(info->missions, missionPos);
    freeWords(nWords, &words);
    return OK;
}

/*************************************************************************************************************************************************************
****************************************************************** List products *****************************************************************************
*************************************************************************************************************************************************************/

/***********************************************************************
 * @Name : startListProducts
 * @Def  : Initiates a product list request to an allied realm.
 * @Arg  : In  : info = pointer to MaesterInfo structure
 *                realmPos = target realm index
 * @Ret  : Returns 1 on success, -1 on failure
 ***********************************************************************/
int startListProducts(MaesterInfo *info, int realmPos) {
    ProtocolMessage msg = get0x11Message(*info, realmPos);
    
    Connection hop = findNextHop(realmPos, info);
    if (hop.ip != NULL && hop.port != -1) {
        if (sendProtocolMessage(msg, hop.ip, hop.port) >= 0) {
            return 1;
        }
    }

    printF("Connection couldn't be established. Aborting list products request\n$ ", info);
    return -1;
}

/***********************************************************************
 * @Name : sendProdListResponse
 * @Def  : Sends a product list or error response to a requesting realm.
 * @Arg  : In  : info = pointer to MaesterInfo structure
 *                message = decrypted protocol message
 *                missionList = active missions list
 ***********************************************************************/
void sendProdListResponse(MaesterInfo *info, DecryptMessage *message, LinkedList *missionList) {
    int realmPosition = realmExists(info->maester.otherMaesters, info->maester.nMaesters, message->data);
    char *buffer = NULL;

    if (realmPosition != 0 && info->maester.otherMaesters[realmPosition].isAlly == 1) {

        Mission thisMission = createMissionElement(message->data, message->ipSender, message->portSender, info->maester.inventoryFilename, LIST_PRODUCTS_MISSION, PRODUCT_LIST_RESPONSE);
        LINKEDLIST_add(missionList, thisMission);
        
        asprintf(&buffer, "\n>>>LIST PRODUCTS request from %s.\nUnveiling the vault of goods...\nThe list has been sealed and sent forth.\n$ ", message->data);
        printF(buffer, info);
        free(buffer);

        ProtocolMessage productListMessage = get0x12Message(*info, realmPosition, info->maester.inventoryFilename);

        if (sendProtocolMessage(productListMessage, message->ipSender, message->portSender) == -1) {
            // Find mission position
            int missionPos;
            findMissionByName(info->missions, message->data, &missionPos, LIST_PRODUCTS_MISSION);
            asprintf(&buffer, "\nFailed to send product list response to %s. Maester is disconnected.\n$ ", message->data);
            printF(buffer, info);
            free(buffer);
            LINKEDLIST_remove(missionList, missionPos);
        }

    } else if (realmPosition != 0 && info->maester.otherMaesters[realmPosition].isAlly != 1) {

        asprintf(&buffer, "\nRecieved list products request from %s.\nWe are not allied with this realm. Rejecting request\n$ ", message->data);
        printF(buffer, info);
        free(buffer);

        ProtocolMessage errorMessage = get0x25Message(*info, realmPosition);
        if (sendProtocolMessage(errorMessage, message->ipSender, message->portSender) == -1) {
            asprintf(&buffer, "\nFailed to send not allied error message to %s. Maester is disconnected.\n$ ", message->data);
            printF(buffer, info);
            free(buffer);
        }

    } else {

        asprintf(&buffer, "\nRecieved list products request from %s.\nThis realm doesn't exist\n$ ", message->data);
        printF(buffer, info);
        free(buffer);

        ProtocolMessage unknownRealmMessage = get0x21Message(*info, realmPosition, "BLANK");
        sendProtocolMessage(unknownRealmMessage, message->ipSender, message->portSender);
    }
}

/***********************************************************************
 * @Name : answerListResponse
 * @Def  : Processes metadata of an incoming product list transfer.
 * @Arg  : In  : info = pointer to MaesterInfo structure
 *                msg = decrypted protocol message
 *                envoyInfo = pointer to EnvoyInfo structure
 *                extraInfo = output metadata string
 * @Ret  : Returns mission status
 ***********************************************************************/
int answerListResponse(MaesterInfo *info, DecryptMessage msg, EnvoyInfo *envoyInfo, char **extraInfo) {

    if (envoyInfo->mission != LIST_PRODUCTS_MISSION) {
        return 0;
    }

    if (msg.type != PRODUCT_LIST_RESPONSE && !isErrorMessage(msg.type)) {
        return 0;
    }

    int nWords = 0;
    char **words = splitStringFromIndex(msg.data, 0, &nWords);
    if (words == NULL || nWords < 1) {
        freeWords(nWords, &words);
        printF("Recieved list response with incorrect data. Aborting list products mission\n$ ", info);
        return -1;
    }

    if (isErrorMessage(msg.type)) {

        if (strcasecmp(words[1], envoyInfo->exMaester.name) == 0) {
            printF("You are not allied with this realm!\n$ ", info);
            freeWords(nWords, &words);
            return -1;
        } else {
            freeWords(nWords, &words);
            return 0;
        }
    }

    char *fileName = words[0];
    char *fileSize = words[1];
    char *md5sum = words[2];

    asprintf(extraInfo, "%s&%s&%s&%d", fileName, fileSize, md5sum, 0);
    prepareDestinationFile(fileName, info);

    ProtocolMessage ack = get0x31Message(1, info->maester.myMaester.name);
    if (sendProtocolMessage(ack, msg.ipSender, msg.portSender) == -1) {
        printF("Couldn't send list products response acknowledgement. Maester is disconnected. Aborting request\n$ ", info);
        freeWords(nWords, &words);
        return -1;
    }

    freeWords(nWords, &words);

    return 1;
}

/***********************************************************************
 * @Name : sendListTransfer
 * @Def  : Transfers the product list file to a requesting realm.
 * @Arg  : In  : info = pointer to MaesterInfo structure
 *                msg = decrypted protocol message
 *                missionList = active missions list
 * @Ret  : Returns 0 on completion, -1 on error
 ***********************************************************************/
int sendListTransfer(MaesterInfo *info, DecryptMessage msg, LinkedList *missionList) {

    if (msg.type != ACK_FILE) {
        return -1;
    }
    int nWords = 0;
    char **words = splitStringFromIndex(msg.data, 0, &nWords);
    int pos;
    Mission *thisMission = findMissionByName(missionList, words[1], &pos, LIST_PRODUCTS_MISSION);

    if (pos < 0) {
        freeWords(nWords, &words);
        return -1;
    }

    thisMission->lastMessage = PRODUCT_LIST_TRANSFER;

    if (strcmp(words[0], "OK") != 0) {
        freeWords(nWords, &words);
        printF("Recieved list products request. Ending due to error in data transfer\n$ ", info);
        LINKEDLIST_remove(missionList, pos);
        return -1;
    }

    if (thisMission->extraInfo == NULL) {
        freeWords(nWords, &words);
        LINKEDLIST_remove(missionList, pos);
        return -1;
    }

    freeWords(nWords, &words);
    char *fileName = thisMission->extraInfo;
    
    int lastPartRead = 0;
    uint8_t data[275];
    int bytesReadOut = 0;
    int result;

    do {
        result = getFileData(fileName, &lastPartRead, info, data, &bytesReadOut);
        if (result < 0) {
            printF("Recieved list products request. Error reading products file. Ending request\n$ ", info);
            LINKEDLIST_remove(missionList, pos);
            return -1;
        }

        if (bytesReadOut == 0) break;
        int recieverPos = realmExists(info->maester.otherMaesters, info->maester.nMaesters, thisMission->fromMaester.name);
        ProtocolMessage frame = get0x13Message(*info, recieverPos, data, (uint16_t)bytesReadOut);

        if (sendProtocolMessage(frame, thisMission->fromMaester.ip, thisMission->fromMaester.port) == -1) {
            printF("Maester disconnected while sending product list. Aborting request\n$ ", info);
            LINKEDLIST_remove(missionList, pos);
            return -1;
        }

    } while (result == 0);

    return 0;
}

/***********************************************************************
 * @Name : answerListTransfer
 * @Def  : Receives and validates a product list file transfer.
 * @Arg  : In  : info = pointer to MaesterInfo structure
 *                msg = decrypted protocol message
 *                envoyInfo = pointer to EnvoyInfo structure
 *                extraInfo = metadata tracking string
 * @Ret  : Returns 1 when completed
 ***********************************************************************/
int answerListTransfer(MaesterInfo *info, DecryptMessage msg, EnvoyInfo *envoyInfo, char **extraInfo) {
    int ok = 0;

    if (envoyInfo->mission != LIST_PRODUCTS_MISSION) {
        return 0;
    }

    if (msg.type != PRODUCT_LIST_TRANSFER) {
        return 0;
    }

    int nWords = 0;
    char **words = splitStringFromIndex(*extraInfo, 0, &nWords);
    if (words == NULL || nWords < 4) {
        freeWords(nWords, &words);
        return -1;
    }

    char *path = words[0];
    int fileSize = atoi(words[1]);
    char *expectedMd5 = words[2];
    int bytesReceived = atoi(words[3]);

    appendDataToFile(path, (uint8_t *)msg.data, msg.data_length, info);
    bytesReceived += msg.data_length;

    if (bytesReceived < fileSize) {
        free(*extraInfo);
        asprintf(extraInfo, "%s&%s&%s&%d", words[0], words[1], words[2], bytesReceived);
        freeWords(nWords, &words);
        return 0;
    }

    char *fullPath = NULL;
    asprintf(&fullPath, "data%s/%s", info->maester.path, path);

    char *md5sum = NULL;
    getMD5Sum(fullPath, &md5sum, *info);

    if (md5sum != NULL && strcmp(md5sum, expectedMd5) == 0) {
        ok = 1;

        Inventory inventory = readInventoryFile(fullPath);
        printInventory(&inventory, info, envoyInfo->exMaester.name);
        
        setLastListProducts(envoyInfo->exMaester.name, info->msgQueue);

        if (inventory.products != NULL) {
            free(inventory.products);
        }

    }

    int returnValue = 1;
    ProtocolMessage ack = get0x32Message(ok, info->maester.myMaester.name);
    if (sendProtocolMessage(ack, msg.ipSender, msg.portSender) == -1) {
        printF("Couldn't send list products response acknowledgement. Maester is disconnected. Aborting request\n$ ", info);
        returnValue = -1;
    }

    free(fullPath);
    if (md5sum != NULL) {
        free(md5sum);
    } 

    free(*extraInfo);
    *extraInfo = NULL;
    freeWords(nWords, &words);
    return returnValue;
}

/***********************************************************************
 * @Name : endListProducts
 * @Def  : Finalizes a product list exchange.
 * @Arg  : In  : info = pointer to MaesterInfo structure
 *                msg = decrypted protocol message
 *                missionList = active missions list
 * @Ret  : Returns 0 on success, -1 on error
 ***********************************************************************/
int endListProducts(MaesterInfo *info, DecryptMessage msg, LinkedList *missionList) {
    
    if (msg.type == ACK_MD5SUM) {
        int nWords = 0;
        char **words = splitStringFromIndex(msg.data, 0, &nWords);

        int pos;
        findMissionByName(missionList, words[1], &pos, LIST_PRODUCTS_MISSION);

        if (pos < 0) {      //No current exchange expecting this message
            return -1;
        }
        
        if (strcmp(words[0], "CHECK_OK") == 0) {
            printF("Finished file transfer successfully\n$ ", info);
        } else {
            printF("Data sending failed\n$ ", info);
        }

        freeWords(nWords, &words);
        LINKEDLIST_remove(missionList, pos);
        return 0;

    } else {
        return -1;
    }

}

/*************************************************************************************************************************************************************
****************************************************************** Start trade *******************************************************************************
*************************************************************************************************************************************************************/

/***********************************************************************
 * @Name : parseOrderHeader
 * @Def  : Parses order file metadata from a trade request.
 * @Arg  : In  : data = header string
 *         Out : fileNameOut = parsed file name
 *                fileSizeOut = parsed file size
 *                md5Out = parsed MD5 checksum
 * @Ret  : Returns 0 on success, -1 on error
 ***********************************************************************/
int parseOrderHeader(char *data, char **fileNameOut, int *fileSizeOut, char **md5Out) {
    int nWords = 0;
    char **words = splitStringFromIndex(data, 0, &nWords);

    if (words == NULL) {
        return -1;
    }

    if (nWords < 3) {
        freeWords(nWords, &words);
        return -1;
    }

    addTextToString(fileNameOut, words[0], 0);
    *fileSizeOut = atoi(words[1]);
    addTextToString(md5Out, words[2], 0);

    freeWords(nWords, &words);
    return 0;
}

/***********************************************************************
 * @Name : parseOrderExtraInfo
 * @Def  : Parses internal trade transfer metadata.
 * @Arg  : In  : extraInfo = metadata string
 *         Out : pathOut = file path
 *                fileSizeOut = file size
 *                md5Out = checksum
 *                bytesOut = bytes received
 * @Ret  : Returns 0 on success, -1 on error
 ***********************************************************************/
int parseOrderExtraInfo(char *extraInfo, char **pathOut, int *fileSizeOut, char **md5Out, int *bytesOut) {
    int nWords = 0;
    char **words = splitStringFromIndex(extraInfo, 0, &nWords);

    if (words == NULL) {
        return -1;
    }

    if (nWords < 4) {
        freeWords(nWords, &words);
        return -1;
    }

    addTextToString(pathOut, words[0], 0);
    *fileSizeOut = atoi(words[1]);
    addTextToString(md5Out, words[2], 0);
    *bytesOut = atoi(words[3]);

    freeWords(nWords, &words);
    return 0;
}

/***********************************************************************
 * @Name : setOrderExtraInfo
 * @Def  : Updates mission metadata for an ongoing trade transfer.
 * @Arg  : In  : mission = pointer to Mission structure
 *                path = file path
 *                fileSize = total file size
 *                md5sum = checksum
 *                bytesReceived = bytes received so far
 ***********************************************************************/
void setOrderExtraInfo(Mission *mission, char *path, int fileSize, char *md5sum, int bytesReceived) {
    char *newExtraInfo = NULL;

    if (newExtraInfo != NULL) {
        free(newExtraInfo);
        newExtraInfo = NULL;
    }

    asprintf(&newExtraInfo, "%s&%d&%s&%d", path, fileSize, md5sum, bytesReceived);

    if (mission->extraInfo != NULL) {
        free(mission->extraInfo);
        mission->extraInfo = NULL;
    }

    mission->extraInfo = newExtraInfo;
}

/***********************************************************************
 * @Name : verifyFileMD5
 * @Def  : Validates the MD5 checksum of a received file.
 * @Arg  : In  : info = pointer to MaesterInfo structure
 *                relativePath = file path
 *                expectedMd5 = expected checksum
 * @Ret  : Returns 1 if valid, 0 otherwise
 ***********************************************************************/
int verifyFileMD5(MaesterInfo *info, char *relativePath, char *expectedMd5) {
    char *fullPath = NULL;
    char *md5sum = NULL;
    int ok = 0;

    asprintf(&fullPath, "data%s/%s", info->maester.path, relativePath);

    getMD5Sum(fullPath, &md5sum, *info);

    if (md5sum != NULL) {
        if (strcmp(md5sum, expectedMd5) == 0) {
            ok = 1;
        }
    }

    if (fullPath != NULL) {
        free(fullPath);
        fullPath = NULL;
    }

    if (md5sum != NULL) {
        free(md5sum);
        md5sum = NULL;
    }

    return ok;
}

/***********************************************************************
 * @Name : evaluateTradeList
 * @Def  : Checks whether a trade order can be fulfilled.
 * @Arg  : In  : tradeList = requested trade inventory
 *                inventory = local inventory
 *         Out : reasonOut = rejection reason
 * @Ret  : Returns 1 if accepted, 0 otherwise
 ***********************************************************************/
int evaluateTradeList(Inventory *tradeList, Inventory *inventory, char **reasonOut) {

    *reasonOut = NULL;

    for (int i = 0; i < tradeList->numProducts; i++) {

        int result = productisAvailable(inventory->products, inventory->numProducts, tradeList->products[i].name, tradeList->products[i].amount);

        if (result == 0) {
            *reasonOut = "OUT_OF_STOCK";
            return 0;
        }

        if (result < 0) {
            *reasonOut = "UNKNOWN_PRODUCT";
            return 0;
        }
    }

    return 1;
}

/***********************************************************************
 * @Name : applyTradeToInventory
 * @Def  : Applies a trade operation to the local inventory.
 * @Arg  : In  : tradeList = trade inventory
 *                inventory = local inventory
 *                isPurchase = purchase or sale flag
 ***********************************************************************/
void applyTradeToInventory(Inventory *tradeList, Inventory *inventory, int isPurchase) {

    for (int i = 0; i < tradeList->numProducts; i++) {
        for (int j = 0; j < inventory->numProducts; j++) {

            if (strcasecmp(tradeList->products[i].name, inventory->products[j].name) == 0) {
                if (isPurchase == 1) {
                    inventory->products[j].amount += tradeList->products[i].amount;
                } else {
                    inventory->products[j].amount -= tradeList->products[i].amount;
                }
            }
        }
    }

    if (isPurchase) {   // Add new products if they don't exist
        for (int i = 0; i < tradeList->numProducts; i++) {
            int found = 0;
            for (int j = 0; j < inventory->numProducts; j++) {
                if (strcasecmp(tradeList->products[i].name, inventory->products[j].name) == 0) {
                    found = 1;
                    break;
                }
            }
            if (!found) {
                BinaryProduct *tmp = realloc(inventory->products, sizeof(BinaryProduct) * (inventory->numProducts + 1));
                if (!tmp) {
                    return;
                }
                inventory->products = tmp;

                memset(&inventory->products[inventory->numProducts], 0, sizeof(BinaryProduct));
                strcpy(inventory->products[inventory->numProducts].name, tradeList->products[i].name);
                inventory->products[inventory->numProducts].amount = tradeList->products[i].amount;
                inventory->products[inventory->numProducts].weight = tradeList->products[i].weight;
                inventory->numProducts += 1;
            }
        }
    }
}

/***********************************************************************
 * @Name : startTrade
 * @Def  : Initiates a trade request with another realm.
 * @Arg  : In  : info = pointer to MaesterInfo structure
 *                realmPos = receiver realm index
 *                fileName = trade file name
 * @Ret  : Returns 1 on success, -1 on failure
 ***********************************************************************/
int startTrade(MaesterInfo *info, int realmPos, char *fileName) {
    
    ProtocolMessage msg = get0x14Message(*info, realmPos, fileName);

    Connection hop = findNextHop(realmPos, info);
    if (hop.ip != NULL && hop.port != -1) {
        if (sendProtocolMessage(msg, hop.ip, hop.port) == -1) {
            printF("Connection couldn't be established. Aborting trade request\n$ ", info);
            return -1;
        }
    } else {
        printF("Connection couldn't be established. Aborting trade request\n$ ", info);
        return -1;
    }
    
    return 1;
}

/***********************************************************************
 * @Name : answerOrderRequest
 * @Def  : Handles an incoming trade request.
 * @Arg  : In  : info = pointer to MaesterInfo structure
 *                message = decrypted protocol message
 *                messagesList = active missions list
 ***********************************************************************/
void answerOrderRequest(MaesterInfo *info, DecryptMessage *message, LinkedList *messagesList) {
    int realmPos = realmPosByRoute(message->ipSender, message->portSender, info);
    char *buffer;

    if (realmPos < 0) {
        ProtocolMessage unknown = get0x21Message(*info, realmPos, "BLANK");
        sendProtocolMessage(unknown, message->ipSender, message->portSender);
        printF("Recieved trade request message from unknown realm. Rejecting message\n$ ", info);
        return;
    }

    if (info->maester.otherMaesters[realmPos].isAlly != 1) {
        ProtocolMessage auth = get0x25Message(*info, realmPos);
        if (sendProtocolMessage(auth, message->ipSender, message->portSender) == -1) {
            asprintf(&buffer, "Failed to send not allied error message to %s. Maester is disconnected.\n$ ", info->maester.otherMaesters[realmPos].connection.name);
            printF(buffer, info);
            free(buffer);
        }
        asprintf(&buffer, "Recieved trade request from %s. Rejecting because we are not allied with this realm\n$ ", info->maester.otherMaesters[realmPos].connection.name);
        printF(buffer, info);
        free(buffer);
        return;
    }

    char *fileName = NULL;
    char *md5sum = NULL;
    int fileSize = 0;

    if (parseOrderHeader(message->data, &fileName, &fileSize, &md5sum) < 0) {
        ProtocolMessage nack = get0x31Message(NOT_OK, info->maester.myMaester.name);
        if (sendProtocolMessage(nack, message->ipSender, message->portSender) == -1) {
            asprintf(&buffer, "Failed to send trade request rejection to %s. Maester is disconnected.\n$ ", info->maester.otherMaesters[realmPos].connection.name);
            printF(buffer, info);
            free(buffer);
        }
        asprintf(&buffer, "Recieved trade request from %s. Rejecting due to wrong message format\n$ ", info->maester.otherMaesters[realmPos].connection.name);
        printF(buffer, info);
        free(buffer);
        return;
    }

    int pos = realmPosByRoute(message->ipSender, message->portSender, info);
    Mission thisMission = createMissionElement(info->maester.otherMaesters[pos].connection.name, message->ipSender, message->portSender, "", START_TRADE_MISSION, ACK_FILE);

    prepareDestinationFile(fileName, info);
    setOrderExtraInfo(&thisMission, fileName, fileSize, md5sum, 0);
    
    ProtocolMessage ack = get0x31Message(OK, info->maester.myMaester.name);
    if (sendProtocolMessage(ack, message->ipSender, message->portSender) == -1) {
        asprintf(&buffer, "Failed to send trade request acceptance to %s. Maester is disconnected.\n$ ", info->maester.otherMaesters[realmPos].connection.name);
        printF(buffer, info);
        free(buffer);
    } else {
        LINKEDLIST_add(messagesList, thisMission);
    }


    free(fileName);
    free(md5sum);
}

/***********************************************************************
 * @Name : sendOrderTransfer
 * @Def  : Transfers trade order data to the receiver.
 * @Arg  : In  : info = pointer to MaesterInfo structure
 *                msg = decrypted protocol message
 *                envoy = pointer to EnvoyInfo structure
 *                fileName = trade file name
 * @Ret  : Returns mission status
 ***********************************************************************/
int sendOrderTransfer(MaesterInfo *info, DecryptMessage msg, EnvoyInfo *envoy, char *fileName) {

    if (envoy->mission != START_TRADE_MISSION) {
        return 0;
    }

    if (msg.type != ACK_FILE) {
        return 0;
    }

    int nWords = 0;
    char **words = splitStringFromIndex(msg.data, 0, &nWords);

    if (words == NULL || nWords < 2) {
        freeWords(nWords, &words);
        printF("Recieved ACK message with incorrect format. Ending start trade mission\n$ ", info);
        return -1;
    }

    if (strcmp(words[1], envoy->exMaester.name) != 0) {
        freeWords(nWords, &words);
        return 0;
    }

    if (strcmp(words[0], "OK") != 0) {
        freeWords(nWords, &words);
        printF("Recieved negative ACK message. Ending start trade mission\n$ ", info);
        return -1;
    }

    freeWords(nWords, &words);

    int lastPartRead = 0;
    uint8_t data[275];
    int bytesReadOut = 0;
    int result = 0;

    do {
        result = getFileData(fileName, &lastPartRead, info, data, &bytesReadOut);
        if (result < 0) {
            printF("Error reading file data. Ending trade mission\n", info);
            return -1;
        }

        if (bytesReadOut == 0) {
            break;
        }

        ProtocolMessage frame = get0x15Message(*info, envoy->exMaester, data, (uint16_t)bytesReadOut);
        if (sendProtocolMessage(frame, envoy->exMaester.ip, envoy->exMaester.port) == -1) {
            printF("Maester disconnected while sending trade data. Aborting trade mission\n$ ", info);
            return -1;
        }

    } while (result == 0);

    return 1;
}

/***********************************************************************
 * @Name : answerOrderTransfer
 * @Def  : Receives and processes trade order data.
 * @Arg  : In  : info = pointer to MaesterInfo structure
 *                msg = decrypted protocol message
 *                messagesList = active missions list
 * @Ret  : Returns 0 on success, -1 on error
 ***********************************************************************/
int answerOrderTransfer(MaesterInfo *info, DecryptMessage msg, LinkedList *messagesList) {

    int pos = 0;
    Mission *thisMission = findMissionByIp(messagesList, msg.ipSender, &pos, START_TRADE_MISSION);

    if (pos < 0) {
        return -1;
    }

    if (thisMission->extraInfo == NULL) {
        LINKEDLIST_remove(messagesList, pos);
        return -1;
    }

    char *path = NULL;
    char *expectedMd5 = NULL;
    int fileSize = 0;
    int bytesReceived = 0;

    if (parseOrderExtraInfo(thisMission->extraInfo, &path, &fileSize, &expectedMd5, &bytesReceived) < 0) {
        LINKEDLIST_remove(messagesList, pos);
        return -1;
    }

    if (appendDataToFile(path, (uint8_t *)msg.data, msg.data_length, info) < 0) {
        free(path);
        free(expectedMd5);
        LINKEDLIST_remove(messagesList, pos);
        return -1;
    }

    bytesReceived += msg.data_length;

    if (bytesReceived < fileSize) {
        setOrderExtraInfo(thisMission, path, fileSize, expectedMd5, bytesReceived);
        free(path);
        free(expectedMd5);
        return 0;
    }

    int md5Ok = verifyFileMD5(info, path, expectedMd5);

    ProtocolMessage ackMd5 = get0x32Message(md5Ok, info->maester.myMaester.name);
    thisMission->lastMessage = ACK_MD5SUM;
    if (sendProtocolMessage(ackMd5, msg.ipSender, msg.portSender) == -1) {
        printF("Couldn't send trade order MD5 acknowledgement. Maester is disconnected. Aborting request\n$ ", info);
        free(path);
        free(expectedMd5);
        LINKEDLIST_remove(messagesList, pos);
        return -1;
    }

    if (md5Ok == 0) {
        LINKEDLIST_remove(messagesList, pos);
        free(path);
        free(expectedMd5);
        return 0;
    }

    // Convert path to lowercase
    char *lowerPath = NULL;
    asprintf(&lowerPath, "%s", path);
    int len = strlen(lowerPath);
    for (int i = 0; i < len; i++) {
        lowerPath[i] = tolower(lowerPath[i]);
    }

    char *fullTradePath = NULL;
    asprintf(&fullTradePath, "data%s/%s", info->maester.path, lowerPath);

    free(lowerPath);

    Inventory tradeList = readTradeListFile(fullTradePath, info);

    if (fullTradePath != NULL) {
        free(fullTradePath);
        fullTradePath = NULL;
    }

    char *inventoryPath = NULL;
    asprintf(&inventoryPath, "data%s/%s", info->maester.path, info->maester.inventoryFilename);
    SEM_wait(&info->inventoryMutex);
    Inventory inventory = readInventoryFile(inventoryPath);
    free (inventoryPath);

    char *reason = NULL;
    int accept = evaluateTradeList(&tradeList, &inventory, &reason);

    if (accept) {
        applyTradeToInventory(&tradeList, &inventory, 0);
        char *buffer = NULL;
        asprintf(&buffer, "data%s/%s", info->maester.path, info->maester.inventoryFilename);
        writeInventoryFile(&inventory, buffer);
        free(buffer);
    }
    SEM_signal(&info->inventoryMutex);

    if (inventory.products != NULL) {
        free(inventory.products);
        inventory.products = NULL;
    }

    char *originRealm = getRealmNameByIPPort(msg.ipSender, msg.portSender, info);

    int realmPos = realmExists(info->maester.otherMaesters, info->maester.nMaesters, originRealm);

    if (accept) {
        char *buffer = NULL;
        asprintf(&buffer, "\n>>>Trade request received from %s.\nOrder processed successfully. Stock updated.\n$ ", originRealm);
        printF(buffer, info);
        free(buffer);

        ProtocolMessage resp = get0x16Message(*info, realmPos, 1, "OK");
        if (sendProtocolMessage(resp, msg.ipSender, msg.portSender) == -1) {
            asprintf(&buffer, "Failed to send trade order acceptance to %s. Maester is disconnected.\n$ ", originRealm);
            printF(buffer, info);
            free(buffer);
            LINKEDLIST_remove(messagesList, pos);
            return -1;
        }
    } else {
        char *buffer = NULL;
        asprintf(&buffer, "\n>>>Trade request received from %s.\nThe vaults stand empty; the order cannot be fulfilled.\n$ ", originRealm);
        printF(buffer, info);
        free(buffer);

        ProtocolMessage resp = get0x16Message(*info, realmPos, 0, reason);
        if (sendProtocolMessage(resp, msg.ipSender, msg.portSender) == -1) {
            asprintf(&buffer, "Failed to send trade order rejection to %s. Maester is disconnected.\n$ ", originRealm);
            printF(buffer, info);
            free(buffer);
            LINKEDLIST_remove(messagesList, pos);
            return -1;
        }
    }
    thisMission->lastMessage = ORDER_RESPONSE;

    freeTradeList(&tradeList);
    free(path);
    free(expectedMd5);

    return 0;
}

/***********************************************************************
 * @Name : endOrderTransfer
 * @Def  : Finalizes MD5 verification for an outgoing trade.
 * @Arg  : In  : msg = decrypted protocol message
 *                envoy = pointer to EnvoyInfo structure
 * @Ret  : Returns 1 on success, -1 on error
 ***********************************************************************/
int endOrderTransfer(DecryptMessage msg, EnvoyInfo *envoy) {

    if (envoy->mission != START_TRADE_MISSION) {
        return 0;
    }

    if (msg.type != ACK_MD5SUM) {
        return 0;
    }

    int nWords = 0;
    char **words = splitStringFromIndex(msg.data, 0, &nWords);

    if (words == NULL || nWords < 2) {
        freeWords(nWords, &words);
        return -1;
    }

    if (strcmp(words[1], envoy->exMaester.name) != 0) {
        freeWords(nWords, &words);
        return 0;
    }

    if (strcmp(words[0], "CHECK_KO") == 0) {
        freeWords(nWords, &words);
        return -1;
    }

    if (strcmp(words[0], "CHECK_OK") != 0) {
        freeWords(nWords, &words);
        return -1;
    }

    freeWords(nWords, &words);

    return 1;
}

/***********************************************************************
 * @Name : endTrade
 * @Def  : Finalizes a trade mission and updates inventory if accepted.
 * @Arg  : In  : info = pointer to MaesterInfo structure
 *                msg = decrypted protocol message
 *                envoy = pointer to EnvoyInfo structure
 *                fileName = trade file name
 * @Ret  : Returns 1 on success, -1 on error
 ***********************************************************************/
int endTrade(MaesterInfo *info, DecryptMessage msg, EnvoyInfo *envoy, char *fileName) {

    if (envoy->mission != START_TRADE_MISSION) {
        return 0;
    }

    if (msg.type != ORDER_RESPONSE) {
        return 0;
    }

    if (strcmp(envoy->exMaester.ip, msg.ipSender) != 0 || envoy->exMaester.port != msg.portSender) {
        return -1;
    }

    int nWords = 0;
    char **words = splitStringFromIndex(msg.data, 0, &nWords);

    if (words == NULL || nWords < 1) {
        freeWords(nWords, &words);
        return -1;
    }

    int accepted = 0;

    if (strcmp(words[0], "OK") == 0) {
        accepted = 1;
        printF("Ending trade mission. Order accepted\n$ ", info);
    } else {
        accepted = 0;
        printF("Ending trade mission. Order rejected\n$ ", info);
        if (nWords >= 2) {
            printF(words[1], info);
            printF("\n", info);
        }
    }

    if (accepted) {
        if (fileName != NULL) {

            // Convert fileName to lowercase
            char *lowerFileName = NULL;
            asprintf(&lowerFileName, "%s", fileName);
            int len = strlen(lowerFileName);
            for (int i = 0; i < len; i++) {
                lowerFileName[i] = tolower(lowerFileName[i]);
            }

            char *fullTradePath = NULL;
            asprintf(&fullTradePath, "data%s/%s", info->maester.path, lowerFileName);

            free(lowerFileName);

            if (fullTradePath != NULL) {
                Inventory tradeList = readTradeListFile(fullTradePath, info);
                char *buffer = NULL;
                asprintf(&buffer, "data%s/%s", info->maester.path, info->maester.inventoryFilename);
                SEM_wait(&info->inventoryMutex);
                Inventory inventory = readInventoryFile(buffer);

                applyTradeToInventory(&tradeList, &inventory, 1);
                
                writeInventoryFile(&inventory, buffer);
                free(buffer);
                SEM_signal(&info->inventoryMutex);

                freeTradeList(&tradeList);
                if (inventory.products != NULL) free(inventory.products);
                free(fullTradePath);
                fullTradePath = NULL;
            }
        }
    }

    ProtocolMessage finalAck = get0x31Message(1, info->maester.myMaester.name);
    if (sendProtocolMessage(finalAck, msg.ipSender, msg.portSender) == -1) {
        printF("Couldn't send final trade confirmation. Maester is disconnected. Aborting request\n$ ", info);
        freeWords(nWords, &words);
        return -1;
    }

    freeWords(nWords, &words);

    return 1;
}

/***********************************************************************
 * @Name : endTradeReceiver
 * @Def  : Cleans up state after receiving final trade confirmation.
 * @Arg  : In  : msg = decrypted protocol message
 *                messagesList = active missions list
 * @Ret  : Returns 0 on success, -1 on error
 ***********************************************************************/
int endTradeReceiver(DecryptMessage msg, LinkedList *messagesList) {

    int nWords = 0;
    char **words = splitStringFromIndex(msg.data, 0, &nWords);

    if (words == NULL || nWords < 2) {
        freeWords(nWords, &words);
        printR("Wrong words\n");
        return -1;
    }

    int pos;
    findMissionByName(messagesList, words[1], &pos, START_TRADE_MISSION);

    if (pos < 0) {
        freeWords(nWords, &words);
        printR("No mission found\n");
        return -1;
    }

    if (strcmp(words[0], "OK") != 0) {
        freeWords(nWords, &words);
        LINKEDLIST_remove(messagesList, pos);
        printR("Recieved KO\n");
        return -1;
    }

    freeWords(nWords, &words);
    LINKEDLIST_remove(messagesList, pos);

    return 0;
}