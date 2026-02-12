/***********************************************************************
 * @File    : messages.c
 * @Purpose : Implements creation, serialization, checksum handling,
 *            validation, and decryption of protocol messages exchanged
 *            between Maesters and envoys.
 * @Author  : Èlia Clavaguera and Alex Verdú
 * @Date    : 23/11/2025
 ***********************************************************************/
#include "messages.h"

/***********************************************************************
 * @Name : addStringTo8_t
 * @Def  : Appends a string to a uint8_t buffer used for protocol fields.
 * @Arg  : In  : string = destination uint8_t buffer
 *                toAdd = string to append
 *                posString = starting position in buffer
 * @Ret  : Returns the new position after appending
 ***********************************************************************/
int addStringTo8_t(uint8_t *string, char *toAdd, int posString) {
    int lengthString = strlen(toAdd);

    for (int i = 0; i < lengthString; i++) {
        string[posString] = (uint8_t)toAdd[i];
        posString++;
    }

    return posString;
}

/***********************************************************************
 * @Name : addIntegerTo8_t
 * @Def  : Appends a 32-bit integer to a uint8_t buffer in big-endian
 *         byte order.
 * @Arg  : In  : string = destination uint8_t buffer
 *                num = integer value to append
 *                posString = starting position in buffer
 * @Ret  : Returns the new position after appending
 ***********************************************************************/
int addIntegerTo8_t(uint8_t *string, int num, int posString) {

    string[posString++] = (uint8_t)((num >> 24) & 0xFF);
    string[posString++] = (uint8_t)((num >> 16) & 0xFF);
    string[posString++] = (uint8_t)((num >> 8) & 0xFF);
    string[posString++] = (uint8_t)(num & 0xFF);

    return posString;
}

/***********************************************************************
 * @Name : calculateChecksum
 * @Def  : Calculates the checksum of a protocol message excluding the
 *         checksum field itself.
 * @Arg  : In  : message = pointer to ProtocolMessage structure
 * @Ret  : Returns the calculated checksum value
 ***********************************************************************/
uint16_t calculateChecksum(ProtocolMessage *message) {
    unsigned char *bytes = (unsigned char *)message;
    int len = (int)sizeof(ProtocolMessage);
    unsigned long sum = 0;
    int i;

    for (i = 0; i < len - 2; i++) {
        sum = sum + bytes[i];
    }

    return (uint16_t)(sum % 65536);
}

/***********************************************************************
 * @Name : setChecksum
 * @Def  : Computes and sets the checksum field of a protocol message.
 * @Arg  : In  : message = pointer to ProtocolMessage structure
 ***********************************************************************/
void setChecksum(ProtocolMessage *message) {
    message->checksum = 0;
    message->checksum = calculateChecksum(message);
}

/***********************************************************************
 * @Name : startMessage
 * @Def  : Initializes a protocol message structure with all fields
 *         set to zero.
 * @Arg  : In  : None
 * @Ret  : Returns an initialized ProtocolMessage
 ***********************************************************************/
ProtocolMessage startMessage() {
    ProtocolMessage message;
    memset(&message, 0, sizeof(ProtocolMessage));  
    memset(message.origin, 0, 20);
    memset(message.destination, 0, 20);
    memset(message.data, 0, 275);

    return message;
}

/***********************************************************************
 * @Name : fillOriginField
 * @Def  : Fills the origin field of a protocol message with IP and port
 *         information.
 * @Arg  : In  : origin = origin field buffer
 *                ip = IP address string
 *                port = port number
 ***********************************************************************/
void fillOriginField(uint8_t origin[20], const char *ip, int port) {
    char *tmp = NULL;

    if (ip == NULL) {
        memset(origin, 0, 20);
        printR("fillOriginField: NULL IP, leaving origin empty\n");
        return;
    }

    memset(origin, 0, 20);
    if (asprintf(&tmp, "%s:%d", ip, port) == -1) {
        printR("fillOriginField: asprintf failed\n");
        return;
    }

    addStringTo8_t(origin, tmp, 0);
    free(tmp);
}

/***********************************************************************
 * @Name : fillStarterInfo
 * @Def  : Initializes the origin and destination fields of a protocol
 *         message using sender and receiver connection data.
 * @Arg  : In  : message = pointer to ProtocolMessage structure
 *                sender = sender connection information
 *                reciever = receiver connection information
 ***********************************************************************/
void fillStarterInfo(ProtocolMessage *message, Connection sender, Connection reciever) {
    //ORIGIN frame
    fillOriginField(message->origin, sender.ip, sender.port);  

    //DESTINATION frame
    memset(message->destination, 0, 20);
    addStringTo8_t(message->destination, reciever.name, 0);
}

/***********************************************************************
 * @Name : isControlType
 * @Def  : Checks whether a protocol message type corresponds to a
 *         control message.
 * @Arg  : In  : type = protocol message type identifier
 * @Ret  : Returns 1 if control type, 0 otherwise
 ***********************************************************************/
int isControlType(uint8_t type) {
    return (type == ACK_FILE || type == ACK_MD5SUM || type == NACK);
}

/***********************************************************************
 * @Name : isErrorMessage
 * @Def  : Checks whether a protocol message type corresponds to an
 *         error message.
 * @Arg  : In  : type = protocol message type identifier
 * @Ret  : Returns 1 if error message, 0 otherwise
 ***********************************************************************/
int isErrorMessage(int type) {
    return (type == MAESTER_DISCONNECT || type == UNKNOWN_REALM_ERROR || type == NACK || type == NO_ALLIANCE_ERROR);
}

/**************************************************************************************************************************************************************************
********************************************************************* Create messages *************************************************************************************
**************************************************************************************************************************************************************************/

/***********************************************************************
 * @Name : get0x01Message
 * @Def  : Creates an alliance request message including sigil metadata
 *         and checksum information.
 * @Arg  : In  : info = MaesterInfo structure
 *                positionReciever = receiver maester index
 *                sigilName = sigil file name
 * @Ret  : Returns a fully constructed ProtocolMessage
 ***********************************************************************/
ProtocolMessage get0x01Message(MaesterInfo info, int positionReciever, char *sigilName) {
    Connection sender = info.maester.myMaester;
    Connection reciever = info.maester.otherMaesters[positionReciever].connection;
    int posData = 0;

    ProtocolMessage message = startMessage();
    fillStarterInfo(&message, sender, reciever);
    //TYPE frame
    message.type = ALLIANCE_REQUEST_HEADER;

    char *fullSigilPath = NULL;
    if (asprintf(&fullSigilPath, "data%s/%s", info.maester.path, sigilName) == -1) {
        fullSigilPath = NULL;
    }

    long sizeFile = 0;
    if (fullSigilPath != NULL) {
        sizeFile = getFileSize(fullSigilPath);
    }

    char *md5sum = NULL;
    getMD5Sum(fullSigilPath, &md5sum, info);

    if (md5sum == NULL) {
        printF("Error caluclating md5sum\n", &info);
    }

    char *sizeStr = NULL;
    asprintf(&sizeStr, "%ld", sizeFile);

    //DATA frame - RealmName
    posData = addStringTo8_t(message.data, sender.name, posData);
    posData = addStringTo8_t(message.data, "&", posData);

    //DATA frame - sigilName
    posData = addStringTo8_t(message.data, (char *)sigilName, posData);
    posData = addStringTo8_t(message.data, "&", posData);

    //DATA frame - fileSize
    posData = addStringTo8_t(message.data, sizeStr, posData);
    posData = addStringTo8_t(message.data, "&", posData);

    posData = addStringTo8_t(message.data, md5sum, posData);

    //DATA length
    message.data_length = (uint16_t)posData;

    //CHECKSUM
    setChecksum(&message);

    free(fullSigilPath);
    free(md5sum);
    free(sizeStr);

    return message;
}

/***********************************************************************
 * @Name : get0x02Message
 * @Def  : Creates a sigil data transfer message.
 * @Arg  : In  : info = MaesterInfo structure
 *                reciever = receiver connection
 *                sigilData = sigil data buffer
 *                dataLength = length of sigil data
 * @Ret  : Returns a fully constructed ProtocolMessage
 ***********************************************************************/
ProtocolMessage get0x02Message(MaesterInfo info, Connection reciever, uint8_t sigilData[], uint16_t dataLength) {
    ProtocolMessage message = startMessage();

    fillStarterInfo(&message, info.maester.myMaester, reciever);

    message.type = SIGIL_DATA_TRANSFER;
    memcpy(message.data, sigilData, dataLength);
    message.data_length = dataLength;

    setChecksum(&message);

    return message;
}

/***********************************************************************
 * @Name : get0x03Message
 * @Def  : Creates an alliance request response message.
 * @Arg  : In  : info = MaesterInfo structure
 *                positionReciever = receiver maester index
 *                isAccept = acceptance flag
 * @Ret  : Returns a fully constructed ProtocolMessage
 ***********************************************************************/
ProtocolMessage get0x03Message(MaesterInfo info, int positionReciever, int isAccept) {
    Connection sender = info.maester.myMaester;
    Connection reciever = info.maester.otherMaesters[positionReciever].connection;
    int dataLength = 0;

    ProtocolMessage message = startMessage();
    fillStarterInfo(&message, sender, reciever);

    message.type = ALLIANCE_REQUEST_RESPONSE;
    if (isAccept) {
        dataLength = addStringTo8_t(message.data, "ACCEPT", dataLength);
    } else {
        dataLength = addStringTo8_t(message.data, "REJECT", dataLength);
    }
    
    dataLength = addStringTo8_t(message.data, "&", dataLength);
    dataLength = addStringTo8_t(message.data, sender.name, dataLength);

    message.data_length = (uint16_t)dataLength;

    setChecksum(&message);
    
    return message;
}

/***********************************************************************
 * @Name : get0x11Message
 * @Def  : Creates a product list request message.
 * @Arg  : In  : info = MaesterInfo structure
 *                positionReciever = receiver maester index
 * @Ret  : Returns a fully constructed ProtocolMessage
 ***********************************************************************/
ProtocolMessage get0x11Message(MaesterInfo info, int positionReciever) {
    Connection sender = info.maester.myMaester;
    Connection reciever = info.maester.otherMaesters[positionReciever].connection;
    int posData = 0;

    ProtocolMessage message = startMessage();
    fillStarterInfo(&message, sender, reciever);

    message.type = PRODUCT_LIST_REQUEST;

    posData = addStringTo8_t(message.data, sender.name, posData);
    message.data_length = (uint16_t)posData;

    setChecksum(&message);
  
    return message;
}

/***********************************************************************
 * @Name : get0x12Message
 * @Def  : Creates a product list response message with file metadata.
 * @Arg  : In  : info = MaesterInfo structure
 *                positionReciever = receiver maester index
 *                fileName = product list file name
 * @Ret  : Returns a fully constructed ProtocolMessage
 ***********************************************************************/
ProtocolMessage get0x12Message(MaesterInfo info, int positionReciever, char *fileName) {
    Connection sender = info.maester.myMaester;
    Connection reciever = info.maester.otherMaesters[positionReciever].connection;
    int posData = 0;

    ProtocolMessage message = startMessage();
    fillStarterInfo(&message, sender, reciever);

    message.type = PRODUCT_LIST_RESPONSE;

    char *fullPath = NULL;
    if (asprintf(&fullPath, "data%s/%s", info.maester.path, fileName) == -1) {
        fullPath = NULL;
    }

    long sizeFile = 0;
    if (fullPath != NULL) {
        sizeFile = getFileSize(fullPath);
    }

    char *md5sum = NULL;
    getMD5Sum(fullPath, &md5sum, info);

    char *sizeStr = NULL;
    asprintf(&sizeStr, "%ld", sizeFile);

    posData = addStringTo8_t(message.data, (char *)fileName, posData);
    posData = addStringTo8_t(message.data, "&", posData);

    posData = addStringTo8_t(message.data, sizeStr, posData);
    posData = addStringTo8_t(message.data, "&", posData);

    posData = addStringTo8_t(message.data, md5sum, posData);

    message.data_length = (uint16_t)posData;

    setChecksum(&message);

    if (fullPath != NULL) {
        free(fullPath);
    }

    free(md5sum);
    free(sizeStr);

    return message;
}

/***********************************************************************
 * @Name : get0x13Message
 * @Def  : Creates a product list data transfer message.
 * @Arg  : In  : info = MaesterInfo structure
 *                posReciever = receiver maester index
 *                data = data buffer
 *                dataLength = length of data
 * @Ret  : Returns a fully constructed ProtocolMessage
 ***********************************************************************/
ProtocolMessage get0x13Message(MaesterInfo info, int posReciever, uint8_t data[], uint16_t dataLength) {

    ProtocolMessage msg = startMessage();
    fillStarterInfo(&msg, info.maester.myMaester, info.maester.otherMaesters[posReciever].connection);
    msg.type = PRODUCT_LIST_TRANSFER;

    memcpy(msg.data, data, dataLength);
    msg.data_length = dataLength;

    setChecksum(&msg);

    return msg;
}

/***********************************************************************
 * @Name : get0x14Message
 * @Def  : Creates an order request message including file metadata.
 * @Arg  : In  : info = MaesterInfo structure
 *                posReciever = receiver maester index
 *                fileName = order file name
 * @Ret  : Returns a fully constructed ProtocolMessage
 ***********************************************************************/
ProtocolMessage get0x14Message(MaesterInfo info, int posReciever, char *fileName) {
    
    ProtocolMessage msg = startMessage();
    fillStarterInfo(&msg, info.maester.myMaester, info.maester.otherMaesters[posReciever].connection);
    msg.type = ORDER_REQUEST;

    char *fullPath = NULL;
    if (asprintf(&fullPath, "data%s/%s", info.maester.path, fileName) == -1) {
        fullPath = NULL;
    }

    long sizeFile = 0;
    if (fullPath != NULL) {
        sizeFile = getFileSize(fullPath);
    }

    char *md5sum = NULL;
    getMD5Sum(fullPath, &md5sum, info);

    char *sizeStr = NULL;
    asprintf(&sizeStr, "%ld", sizeFile);

    int len = addStringTo8_t(msg.data, (char *)fileName, 0);
    len = addStringTo8_t(msg.data, "&", len);

    len = addStringTo8_t(msg.data, sizeStr, len);
    len = addStringTo8_t(msg.data, "&", len);

    len = addStringTo8_t(msg.data, md5sum, len);

    msg.data_length = (uint16_t)len; 

    setChecksum(&msg);

    free(fullPath);
    free(md5sum);
    free(sizeStr);

    return msg;
}

/***********************************************************************
 * @Name : get0x15Message
 * @Def  : Creates an order data transfer message.
 * @Arg  : In  : info = MaesterInfo structure
 *                reciever = receiver connection
 *                data = data buffer
 *                dataLength = length of data
 * @Ret  : Returns a fully constructed ProtocolMessage
 ***********************************************************************/
ProtocolMessage get0x15Message(MaesterInfo info, Connection reciever, uint8_t data[], uint16_t dataLength) {
    
    ProtocolMessage msg = startMessage();
    fillStarterInfo(&msg, info.maester.myMaester, reciever);
    msg.type = ORDER_TRANSFER;

    memcpy(msg.data, data, dataLength);
    msg.data_length = dataLength;

    setChecksum(&msg);
    return msg;
}

/***********************************************************************
 * @Name : get0x16Message
 * @Def  : Creates an order response message.
 * @Arg  : In  : info = MaesterInfo structure
 *                reciever = receiver maester index
 *                isOkay = acceptance flag
 *                reason = response reason string
 * @Ret  : Returns a fully constructed ProtocolMessage
 ***********************************************************************/
ProtocolMessage get0x16Message(MaesterInfo info, int reciever, int isOkay, char *reason) {
    int len;
    ProtocolMessage msg = startMessage();
    fillStarterInfo(&msg, info.maester.myMaester, info.maester.otherMaesters[reciever].connection);
    msg.type = ORDER_RESPONSE;
    
    if (isOkay) {
        len = addStringTo8_t(msg.data, "OK", 0);
    } else {
        len = addStringTo8_t(msg.data, "REJECT", 0);
    }

    len = addStringTo8_t(msg.data, "&", len);
    len = addStringTo8_t(msg.data, reason, len);
    msg.data_length = (uint16_t)len;

    setChecksum(&msg);
    return msg;
}

/***********************************************************************
 * @Name : get0x21Message
 * @Def  : Creates an unknown realm error message.
 * @Arg  : In  : info = MaesterInfo structure
 *                positionReciever = receiver maester index
 *                unknownRealm = unknown realm name
 * @Ret  : Returns a fully constructed ProtocolMessage
 ***********************************************************************/
ProtocolMessage get0x21Message(MaesterInfo info, int positionReciever, char *unknownRealm) {
    Connection sender = info.maester.myMaester;
    Connection reciever = info.maester.otherMaesters[positionReciever].connection;

    ProtocolMessage msg = startMessage();
    
    msg.type = UNKNOWN_REALM_ERROR;
    fillStarterInfo(&msg, sender, reciever);
    int pos = 0;
    pos = addStringTo8_t(msg.data, "UNKNOWN_REALM&", pos);
    pos = addStringTo8_t(msg.data, unknownRealm, pos);
    msg.data_length = (uint16_t)pos;

    setChecksum(&msg);

    return msg;
}

/***********************************************************************
 * @Name : get0x25Message
 * @Def  : Creates a no-alliance error message.
 * @Arg  : In  : info = MaesterInfo structure
 *                positionReciever = receiver maester index
 * @Ret  : Returns a fully constructed ProtocolMessage
 ***********************************************************************/
ProtocolMessage get0x25Message(MaesterInfo info, int positionReciever) {
    Connection sender = info.maester.myMaester;
    Connection reciever = info.maester.otherMaesters[positionReciever].connection;

    ProtocolMessage msg = startMessage();
    
    msg.type = NO_ALLIANCE_ERROR;
    fillStarterInfo(&msg, sender, reciever);
    int pos = 0;
    pos = addStringTo8_t(msg.data, "AUTH", pos);
    pos = addStringTo8_t(msg.data, "&", pos);
    pos = addStringTo8_t(msg.data, sender.name, pos);

    msg.data_length = (uint16_t)pos;

    setChecksum(&msg);

    return msg;
}

/***********************************************************************
 * @Name : get0x27Message
 * @Def  : Creates a maester disconnection notification message.
 * @Arg  : In  : info = MaesterInfo structure
 *                reciever = receiver connection
 * @Ret  : Returns a fully constructed ProtocolMessage
 ***********************************************************************/
ProtocolMessage get0x27Message(MaesterInfo info, Connection reciever) {                 
    ProtocolMessage msg = startMessage();                          
    Connection sender = info.maester.myMaester;

    fillStarterInfo(&msg, sender, reciever);
    //origin
    fillOriginField(msg.origin, sender.ip, sender.port);      
    

    msg.type = MAESTER_DISCONNECT;                                
    int pos = 0;
    pos = addStringTo8_t(msg.data, "DISCONNECT", pos);            
    msg.data_length = (uint16_t)pos;                             

    setChecksum(&msg);                                            

    return msg;          
}

/***********************************************************************
 * @Name : get0x31Message
 * @Def  : Creates a file transfer acknowledgement message.
 * @Arg  : In  : isOK = file validation flag
 *                myRealmName = sender realm name
 * @Ret  : Returns a fully constructed ProtocolMessage
 ***********************************************************************/
ProtocolMessage get0x31Message(int isOK, char *myRealmName) {
    int len;
    ProtocolMessage msg = startMessage();
    msg.type = ACK_FILE;

    if (isOK) {
        len = addStringTo8_t(msg.data, "OK", 0);
    } else {
        len = addStringTo8_t(msg.data, "KO", 0);
    }

    len = addStringTo8_t(msg.data, "&", len);
    len = addStringTo8_t(msg.data, myRealmName, len);
    
    msg.data_length = (uint16_t) len;

    setChecksum(&msg);

    return msg;
}

/***********************************************************************
 * @Name : get0x32Message
 * @Def  : Creates an MD5 checksum acknowledgement message.
 * @Arg  : In  : isOK = checksum validation flag
 *                myRealmName = sender realm name
 * @Ret  : Returns a fully constructed ProtocolMessage
 ***********************************************************************/
ProtocolMessage get0x32Message(int isOK, char *myRealmName) {
    ProtocolMessage msg = startMessage();
    msg.type = ACK_MD5SUM;
    int len;

    if (isOK) {
        len = addStringTo8_t(msg.data, "CHECK_OK", 0);
    } else {
        len = addStringTo8_t(msg.data, "CHECK_KO", 0);
    }

    len = addStringTo8_t(msg.data, "&", len);
    len = addStringTo8_t(msg.data, myRealmName, len);

    msg.data_length = (uint16_t)len;

    setChecksum(&msg);

    return msg;
}

/***********************************************************************
 * @Name : get0x69Message
 * @Def  : Creates a negative acknowledgement message.
 * @Arg  : In  : None
 * @Ret  : Returns a fully constructed ProtocolMessage
 ***********************************************************************/
ProtocolMessage get0x69Message() {
    ProtocolMessage msg = startMessage();
    msg.type = NACK;
    msg.data_length = (uint16_t)0;
  
    setChecksum(&msg);

    return msg;
}

/**************************************************************************************************************************************************************************
*********************************************************************** Decript messages **********************************************************************************
**************************************************************************************************************************************************************************/

/***********************************************************************
 * @Name : decryptOriginField
 * @Def  : Extracts IP address and port information from the origin field
 *         of a protocol message.
 * @Arg  : In  : origin = origin field buffer
 *         Out : ipOut = extracted IP address
 *                portOut = extracted port
 * @Ret  : Returns 1 on success, -1 on failure
 ***********************************************************************/
int decryptOriginField(uint8_t *origin, char **ipOut, int *portOut) {
    char tmp[21];
    char *sep;

    memcpy(tmp, origin, 20);
    tmp[20] = '\0';

    if (tmp[0] == '\0') {
        *ipOut = NULL;
        *portOut = 0;
        return -1;
    }

    sep = strchr(tmp, ':');
    if (sep == NULL) {
        *ipOut = NULL;
        *portOut = 0;
        return -1;
    }

    *sep = '\0';           
    char *ipPart = tmp;
    char *portPart = sep + 1;

    *ipOut = malloc(strlen(ipPart) + 1);
    if (*ipOut == NULL) {
        *portOut = 0;
        return -1;
    }

    strcpy(*ipOut, ipPart);
    addTextToString(ipOut, ipPart, 0);
    *portOut = atoi(portPart);

    return 1;
}

/***********************************************************************
 * @Name : decryptMessage
 * @Def  : Decrypts a protocol message into a higher-level structure, to
            facilitate the management of the message.
 * @Arg  : In  : message = received ProtocolMessage
 * @Ret  : Returns a DecryptMessage structure
 ***********************************************************************/
DecryptMessage decryptMessage(ProtocolMessage message) {
    DecryptMessage msg;
    msg.ipSender = NULL;
    msg.portSender = 0;
    msg.destRealm = NULL;
    int size = 0;

    //TYPE
    msg.type = (int)message.type;

    //ORIGIN
    if (message.origin[0] != 0) {
        decryptOriginField(message.origin, &msg.ipSender, &msg.portSender);
    }

    //DEST
    if (message.destination[0] != 0) {

        for (int i = 0; i < 20 && message.destination[i] != '\0'; i++) {
            addCharToString(&msg.destRealm, &size, (char) message.destination[i]);
        }

        addCharToString(&msg.destRealm, &size, '\0');
    }
    
    //DATA_LEN
    msg.data_length = (int)message.data_length;

    //DATA
    msg.data = malloc(msg.data_length + 1);
    if (msg.data != NULL) {
        memcpy(msg.data, message.data, msg.data_length);
        msg.data[msg.data_length] = '\0';
    }

    return msg;
}

/***********************************************************************
 * @Name : printDecryptMessage
 * @Def  : Prints a decrypted message for debugging purposes. NOT USED
 * @Arg  : In  : msg = pointer to DecryptMessage
 *                info = pointer to MaesterInfo structure
 ***********************************************************************/
void printDecryptMessage(DecryptMessage *msg, MaesterInfo *info) {
    char *buf = NULL;
    
    if (msg == NULL) {
        printF("DecryptMessage: (NULL)\n", info);
        return;
    }

    printF("\n\n---- Decrypted Message ----\n", info);

    // TYPE
    asprintf(&buf, "Type: 0x%X\n", msg->type);
    printF(buf, info);
    free(buf);

    // ORIGIN (IP + PORT)
    if (msg->ipSender && msg->ipSender[0] != '\0') {
        asprintf(&buf, "Sender IP: %s\n", msg->ipSender);
        printF(buf, info);
        free(buf);

        asprintf(&buf, "Sender Port: %d\n", msg->portSender);
        printF(buf, info);
        free(buf);
    } else {
        printF("Sender IP: (empty)\n", info);
        printF("Sender Port: (empty)\n", info);
    }

    // DEST REALM
    if (msg->destRealm && msg->destRealm[0] != '\0') {
        asprintf(&buf, "Destination Realm: %s\n", msg->destRealm);
        printF(buf, info);
        free(buf);
    } else {
        printF("Destination Realm: (empty)\n", info);
    }

    // DATA LENGTH
    asprintf(&buf, "Data Length: %d\n", msg->data_length);
    printF(buf, info);
    free(buf);

    // DATA
    if (msg->data && msg->data[0] != '\0') {
        asprintf(&buf, "Data: %s\n", msg->data);
        printF(buf, info);
        free(buf);
    } else {
        printF("Data: (empty)\n", info);
    }

    printF("----------------------------\n\n", info);
}

/***********************************************************************
 * @Name : freeDecryptedMessage
 * @Def  : Frees dynamically allocated fields inside a decrypted message.
 * @Arg  : In  : decryptedMsg = pointer to DecryptMessage structure
 ***********************************************************************/
void freeDecryptedMessage(DecryptMessage *decryptedMsg) {

    if (decryptedMsg->ipSender != NULL) {
        free(decryptedMsg->ipSender);
    }
    if (decryptedMsg->data != NULL) {
        free(decryptedMsg->data);
    }
    if (decryptedMsg->destRealm != NULL) {
        free(decryptedMsg->destRealm);
    }

}