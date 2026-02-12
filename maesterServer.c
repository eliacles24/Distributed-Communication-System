/***********************************************************************
 * @File    : maesterServer.c
 * @Purpose : Implements server-side networking logic for the Maester,
 *            including socket management, protocol message routing,
 *            forwarding, validation, and dispatch to missions or envoys.
 * @Author  : Èlia Clavaguera and Alex Verdú
 * @Date    : 23/11/2025
 ***********************************************************************/
#include "maesterServer.h"

/***********************************************************************
 * @Name : maesterIsDisconnected
 * @Def  : Checks whether a given maester is currently marked as
 *         disconnected.
 * @Arg  : In  : maesterInfo = pointer to MaesterInfo structure
 *                position = index of the maester to check
 * @Ret  : Returns 1 if disconnected, 0 otherwise
 ***********************************************************************/
int maesterIsDisconnected(MaesterInfo *maesterInfo, int position) {
    if (maesterInfo->maester.otherMaesters[position].isConnected == 0) {
        return 1;
    }
    return 0;
}

/***********************************************************************
 * @Name : setMaesterDisconnected
 * @Def  : Marks a maester as disconnected and notifies the rest of 
                maesters
 * @Arg  : In  : maesterInfo = pointer to MaesterInfo structure
 *                message = decrypted message indicating disconnection
 ***********************************************************************/
void setMaesterDisconnected(MaesterInfo *maesterInfo, DecryptMessage message) {
    char *realmName = getRealmNameByIPPort(message.ipSender, message.portSender, maesterInfo);
    int positionDestRealm = realmExists(maesterInfo->maester.otherMaesters, maesterInfo->maester.nMaesters, realmName);

    if (positionDestRealm != 0) {
        maesterInfo->maester.otherMaesters[positionDestRealm].isConnected = 0;
        asprintf(&realmName, "Realm %s disconnected.\n\n$ ", maesterInfo->maester.otherMaesters[positionDestRealm].connection.name);
        printF(realmName, maesterInfo);
        free(realmName);
    }
}

/***********************************************************************
 * @Name : sendDisconnectionMessage
 * @Def  : Sends a disconnection protocol message to all connected
 *         allied maesters.
 * @Arg  : In  : maesterInfo = pointer to MaesterInfo structure
 ***********************************************************************/
void sendDisconnectionMessage(MaesterInfo *maesterInfo) {

    for (int i = 1; i < maesterInfo->maester.nMaesters; i++) {
        if (maesterInfo->maester.otherMaesters[i].isAlly == 1 && maesterInfo->maester.otherMaesters[i].isConnected == 1) {
            ProtocolMessage message = get0x27Message(*maesterInfo, maesterInfo->maester.otherMaesters[i].connection);
            sendProtocolMessage(message, maesterInfo->maester.otherMaesters[i].connection.ip, maesterInfo->maester.otherMaesters[i].connection.port);
        }
    }
}

/**************************************************************************************************************************************************************************
************************************************************************ Socket logic *************************************************************************************
**************************************************************************************************************************************************************************/
/***********************************************************************
 * @Name : checkSocket
 * @Def  : Validates a socket file descriptor and reports creation errors.
 * @Arg  : In  : fdSocket = socket file descriptor
 * @Ret  : Returns 0 if valid, -1 on error
 ***********************************************************************/
int checkSocket(int fdSocket) {
    if (fdSocket < 0) {
        printR("Error creating the socket!\n");
        return -1;
    } else {
        return 0;
    }
}

/***********************************************************************
 * @Name : openConnection
 * @Def  : Creates, binds, and listens on a TCP server socket for the
 *         Maester process.
 * @Arg  : In  : port = TCP port number to bind
 * @Ret  : Returns the socket file descriptor, or -1 on error
 ***********************************************************************/
int openConnection(int port) {
    int fdSocket;
    struct sockaddr_in serverAddress;

    fdSocket = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (checkSocket(fdSocket) == -1) return -1;

    // Clear structure
    memset(&serverAddress, 0, sizeof(serverAddress));

    // Set structure
    serverAddress.sin_family = AF_INET;
    serverAddress.sin_port = htons(port);
    serverAddress.sin_addr.s_addr = INADDR_ANY;

    if (bind(fdSocket, (void *) &serverAddress, sizeof(serverAddress)) < 0) {
        printR("Binding error");
        close(fdSocket);
        return -1;
    }

    listen(fdSocket, N_CONNECTIONS);

    return fdSocket;
}

/***********************************************************************
 * @Name : findNextHop
 * @Def  : Determines the next routing hop to reach a destination realm
 *         based on configured routes and default gateways.
 * @Arg  : In  : positionReciever = index of the destination realm
 *                maesterInfo = pointer to MaesterInfo structure
 * @Ret  : Returns a Connection describing the next hop, or an invalid
 *         connection if no route exists
 ***********************************************************************/
Connection findNextHop(int positionReciever, MaesterInfo *maesterInfo) {
    Connection nextHop;
    char *buffer;

    if (maesterInfo->maester.otherMaesters[positionReciever].connection.ip[0] != '*') {
        nextHop = maesterInfo->maester.otherMaesters[positionReciever].connection;
        return nextHop;
    }
    
    // Since the route is unkown we find the default gateway
    for (int i = 0; i < maesterInfo->maester.nMaesters; i++) {
        if (strcmp(maesterInfo->maester.otherMaesters[i].connection.name, "DEFAULT") == 0) {
            if (maesterInfo->maester.otherMaesters[i].connection.ip[0] != '*') {
                nextHop = maesterInfo->maester.otherMaesters[i].connection;
                return nextHop;
            }
        }
    }

    asprintf(&buffer, "No route (or DEFAULT) to realm %s. Dropping Message!\n", maesterInfo->maester.otherMaesters[positionReciever].connection.name);
    printF(buffer, maesterInfo);
    free(buffer);

    // Since there is no default return an invalid connection
    nextHop.ip = NULL;
    nextHop.port = -1;
    nextHop.name = NULL;

    return nextHop;
}

/***********************************************************************
 * @Name : sendProtocolMessage
 * @Def  : Sends a protocol message to a destination maester using a
 *         TCP connection.
 * @Arg  : In  : message = protocol message to send
 *                ip = destination IP address
 *                port = destination TCP port
 * @Ret  : Returns 1 on success, -1 on failure
 ***********************************************************************/
int sendProtocolMessage(ProtocolMessage message, char *ip, int port) {
    int fdSocket;
    struct sockaddr_in serverAddress;

    fdSocket = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    
    if (checkSocket(fdSocket) == -1) {
        printR("Error creating socket to send message\n");
        return -1;
    } else {
        memset(&serverAddress, 0, sizeof(serverAddress));
        serverAddress.sin_family = AF_INET;
        serverAddress.sin_port = htons(port);
        serverAddress.sin_addr.s_addr = inet_addr(ip);

        if (connect(fdSocket, (struct sockaddr *) &serverAddress, sizeof(serverAddress)) == -1) {
            printR("Error connecting to destination to send message\n");
            close(fdSocket);
            return -1;
        } else {
            write(fdSocket, &message, sizeof(ProtocolMessage));
            close(fdSocket);
            
        }
    }

    return 1;
}

/***********************************************************************
 * @Name : sendProtocolMessageToEnvoys
 * @Def  : Forwards a protocol message to all busy envoys through their
 *         associated IPC channels.
 * @Arg  : In  : message = protocol message to forward
 *                info = pointer to MaesterInfo structure
 ***********************************************************************/
void sendProtocolMessageToEnvoys(ProtocolMessage message, MaesterInfo *info) {
    for (int i = 0; i < info->maester.numEnvoys; i++) {
        if (info->envoyStatus[i] != NULL) {
            if (sendNewMessageNotification(i, info)) {
                if (info->envoyPipes[i][PIPE_WRITE] != -1) {
                    write(info->envoyPipes[i][PIPE_WRITE], &message, sizeof(ProtocolMessage));
                }
            }
        }
    }
}

/***********************************************************************
 * @Name : getMessageTypeName
 * @Def  : Returns a human-readable string describing a protocol message
 *         type identifier.
 * @Arg  : In  : type = protocol message type code
 * @Ret  : Returns a constant string describing the message type
 ***********************************************************************/
const char *getMessageTypeName(unsigned char type) {
    switch (type) {
        case ALLIANCE_REQUEST_HEADER:
            return "Pledge Request";

        case SIGIL_DATA_TRANSFER:
            return "SIGIL_DATA_TRANSFER";

        case ALLIANCE_REQUEST_RESPONSE:
            return "ALLIANCE_REQUEST_RESPONSE";

        case PRODUCT_LIST_REQUEST:
            return "Product List Request";

        case PRODUCT_LIST_RESPONSE:
            return "Product List Response";

        case PRODUCT_LIST_TRANSFER:
            return "Product List Transfer";

        case ORDER_REQUEST:
            return "Order Request";

        case ORDER_TRANSFER:
            return "Order Transfer";

        case ORDER_RESPONSE:
            return "Order Response";

        case MAESTER_DISCONNECT:
            return "Maester Disconnect";

        case UNKNOWN_REALM_ERROR:
            return "Unknown Realm Error";

        case NO_ALLIANCE_ERROR:
            return "No Alliance Error";

        case ACK_FILE:
            return "ACK File";

        case ACK_MD5SUM:
            return "ACK MD5SUM";

        case NACK:
            return "NACK";

        default:
            return "UNKNOWN_TYPE";
    }
}

/**************************************************************************************************************************************************************************
********************************************************************* Message reception ***********************************************************************************
**************************************************************************************************************************************************************************/
/***********************************************************************
 * @Name : processStatusMessage
 * @Def  : Dispatches a status-type protocol message to the appropriate
 *         mission handler based on the last mission state.
 * @Arg  : In  : Decrypt = decrypted protocol message
 *                maesterInfo = pointer to MaesterInfo structure
 *                lastType = last mission message type processed
 * @Ret  : Returns 1 if the message was not consumed, 0 otherwise
 ***********************************************************************/
int processStatusMessage(DecryptMessage Decrypt, MaesterInfo *maesterInfo, int lastType) {
    int other = 0;

    switch(lastType) {
        case ALLIANCE_REQUEST_RESPONSE: //ultim pledge
            if (endPledgeRespond(maesterInfo, Decrypt) == IGNORED) {
                other = 1;
            }
            break;
        case ACK_MD5SUM:
            if (endPledge(maesterInfo, Decrypt, maesterInfo->missions) < 0 ) {
                other = 1;
            }
            break;
        case PRODUCT_LIST_RESPONSE:
            if (sendListTransfer(maesterInfo, Decrypt, maesterInfo->missions) < 0 ) {
                other = 1;
            }
            break;
        case PRODUCT_LIST_TRANSFER:     //ultim list products
            if (endListProducts(maesterInfo, Decrypt, maesterInfo->missions) < 0 ) {
                other = 1;
            }
            break;
        case ORDER_RESPONSE:            //ultim trade
            if (endTradeReceiver(Decrypt, maesterInfo->missions) < 0 ) {
                other = 1;
            }
            break;
        default:
            other = 1;
            break;
    }

    return other;
}

/***********************************************************************
 * @Name : manageStatusMessage
 * @Def  : Attempts to deliver a status message to active missions and
 *         forwards it to envoys if no mission consumes it.
 * @Arg  : In  : message = original protocol message
 *                Decrypt = decrypted protocol message
 *                maesterInfo = pointer to MaesterInfo structure
 ***********************************************************************/
void manageStatusMessage(ProtocolMessage message, DecryptMessage Decrypt, MaesterInfo *maesterInfo) {
    int other = 1;
    int totalMissions;
    Mission *missions = getAllMissions(maesterInfo->missions, &totalMissions);

    //send message to all missions if they need it
    for (int i = 0; i < totalMissions && other; i++) {
        other = processStatusMessage(Decrypt, maesterInfo, missions[i].lastMessage);
    }
    if (missions != NULL) {
        free(missions);
    }

    //send to envoys if no mission needed the message
    if (other) {
        sendProtocolMessageToEnvoys(message, maesterInfo);
    }

}

/***********************************************************************
 * @Name : processMessage
 * @Def  : Processes a local protocol message by dispatching it to the
 *         corresponding mission or control handler.
 * @Arg  : In  : message = received protocol message
 *                Decrypt = decrypted protocol message
 *                maesterInfo = pointer to MaesterInfo structure
 ***********************************************************************/
void processMessage(ProtocolMessage message, DecryptMessage Decrypt, MaesterInfo *maesterInfo) {

    switch (Decrypt.type) {
        case ALLIANCE_REQUEST_HEADER:
            answerPledge(maesterInfo, Decrypt, maesterInfo->missions);
            break;
        case SIGIL_DATA_TRANSFER:
            answerSigil(maesterInfo, Decrypt, maesterInfo->missions);
            break;
        case PRODUCT_LIST_REQUEST:
            sendProdListResponse(maesterInfo, &Decrypt, maesterInfo->missions);
            break;
        case ORDER_REQUEST:
            answerOrderRequest(maesterInfo, &Decrypt, maesterInfo->missions);
            break;
        case ORDER_TRANSFER:
            answerOrderTransfer(maesterInfo, Decrypt, maesterInfo->missions);
            break;
        case MAESTER_DISCONNECT:
            setMaesterDisconnected(maesterInfo, Decrypt);
            break;
        case ALLIANCE_REQUEST_RESPONSE:
        case PRODUCT_LIST_RESPONSE:
        case PRODUCT_LIST_TRANSFER:
        case ORDER_RESPONSE:
            sendProtocolMessageToEnvoys(message, maesterInfo);
            break; 
        case UNKNOWN_REALM_ERROR:
        case NO_ALLIANCE_ERROR:
        case ACK_FILE:
        case ACK_MD5SUM:
        case NACK:
            manageStatusMessage(message, Decrypt, maesterInfo);
            break;
        default:
            break;
    }

}

/***********************************************************************
 * @Name : handleForwardMessage
 * @Def  : Forwards a protocol message to another realm when the
 *         destination does not match the local maester.
 * @Arg  : In  : message = protocol message to forward
 *                maesterInfo = pointer to MaesterInfo structure
 *                originIp = IP address of the original sender
 *                originPort = port of the original sender
 *                destRealm = destination realm name
 ***********************************************************************/
void handleForwardMessage(ProtocolMessage *message, MaesterInfo *maesterInfo, char *originIp, int originPort, char *destRealm) {
    int positionDestRealm = realmExists(maesterInfo->maester.otherMaesters, maesterInfo->maester.nMaesters, destRealm);
    Connection nextHop = findNextHop(positionDestRealm, maesterInfo);
    if (nextHop.ip == NULL || nextHop.port == -1) {
        printF("Realm wasn't found. Sending unknown realm error\n", maesterInfo);

        char *originRealm = getRealmNameByIPPort(originIp, originPort, maesterInfo);
        int originRealmPos = realmExists(maesterInfo->maester.otherMaesters, maesterInfo->maester.nMaesters, originRealm);
        ProtocolMessage errorMessage = get0x21Message(*maesterInfo, originRealmPos, destRealm);
        sendProtocolMessage(errorMessage, originIp, originPort);
        return;
    }

    char *relativeDestination = getRealmNameByIPPort(nextHop.ip, nextHop.port, maesterInfo);

    if (strcmp(relativeDestination, "UNKNOWN") == 0) {
        relativeDestination = nextHop.name;
    }
    
    if (maesterIsDisconnected(maesterInfo, positionDestRealm)) {
        printR("The next hop is disconnected. Dropping message!\n");
        ProtocolMessage nack = get0x69Message();
        sendProtocolMessage(nack, (char *)originIp, originPort);
        return;
    }

    char *originDestination = getRealmNameByIPPort(originIp, originPort, maesterInfo);

    char *buffer = NULL;
    asprintf(&buffer, "Received hop: %s -> %s\nFound route: %s -> %s:%d\nForwarding...\n\n$ ", originDestination, relativeDestination, originDestination, nextHop.ip, nextHop.port);
    printF(buffer, maesterInfo);
    free(buffer);

    if (sendProtocolMessage(*message, nextHop.ip, nextHop.port) == -1) {    // Send back a unknown realm error if the hop cannot be reached
        printF("Following hop cannot be reached. Sending error back to origin\n$ ", maesterInfo);
        char *originRealm = getRealmNameByIPPort(originIp, originPort, maesterInfo);
        int originRealmPos = realmExists(maesterInfo->maester.otherMaesters, maesterInfo->maester.nMaesters, originRealm);
        ProtocolMessage errorMessage = get0x21Message(*maesterInfo, originRealmPos, destRealm);
        sendProtocolMessage(errorMessage, originIp, originPort);
    }
}

/***********************************************************************
 * @Name : manageMessage
 * @Def  : Validates a received protocol message, checks integrity, and
 *         decides whether to process it locally or forward it.
 * @Arg  : In  : message = received protocol message
 *                maesterInfo = pointer to MaesterInfo structure
 ***********************************************************************/
void manageMessage(ProtocolMessage message, MaesterInfo *maesterInfo) {
    uint16_t calculatedChecksum = calculateChecksum(&message);
    char *myName = maesterInfo->maester.myMaester.name;
    DecryptMessage decryptedMsg = decryptMessage(message);

    //1. CHECK CHECKSUM
    if (calculatedChecksum != message.checksum) {
        printF("Recieved message with wrong checksum! Sending NACK\n", maesterInfo);
        ProtocolMessage nack = get0x69Message();
        sendProtocolMessage(nack, decryptedMsg.ipSender, decryptedMsg.portSender);
        return;
    }

    //2. SEE IF IT'S LOCAL OR FORWARD
    if (isControlType(message.type) || strcmp(decryptedMsg.destRealm, myName) == 0) {
        processMessage(message, decryptedMsg, maesterInfo);
    } else {
        handleForwardMessage(&message, maesterInfo, decryptedMsg.ipSender, decryptedMsg.portSender, decryptedMsg.destRealm);
    }

    freeDecryptedMessage(&decryptedMsg);
}