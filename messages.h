#ifndef MESSAGES_H
#define MESSAGES_H

#define _GNU_SOURCE
#include <sys/types.h>

#include "definitions.h"
#include "helper.h"
#include "list.h"
#include "fileHandler.h"

/***********************************************************************
 * @Def  : Decrypted representation of a received protocol message,
 *         containing parsed header fields and dynamically allocated
 *         payload data for further processing.
 ***********************************************************************/
typedef struct {
    int  type;
    char *ipSender;
    int portSender;
    char *destRealm;
    int data_length;
    char *data;
} DecryptMessage;

/***********************************************************************
 * @Def  : Enumeration of protocol message type identifiers used to
 *         distinguish control, data transfer, and error messages
 *         exchanged between maesters.
 ***********************************************************************/
typedef enum {
    ALLIANCE_REQUEST_HEADER = 0x01,
    SIGIL_DATA_TRANSFER = 0x02,
    ALLIANCE_REQUEST_RESPONSE = 0x03,
    PRODUCT_LIST_REQUEST = 0x11,
    PRODUCT_LIST_RESPONSE = 0x12,
    PRODUCT_LIST_TRANSFER = 0x13,
    ORDER_REQUEST = 0x14,
    ORDER_TRANSFER = 0x15,
    ORDER_RESPONSE = 0x16,
    MAESTER_DISCONNECT = 0x27,
    UNKNOWN_REALM_ERROR = 0x21,
    NO_ALLIANCE_ERROR = 0x25,
    ACK_FILE = 0x31,
    ACK_MD5SUM = 0x32,
    NACK = 0x69
} MessageType;

ProtocolMessage get0x01Message(MaesterInfo info, int positionReciever, char *sigilName);
ProtocolMessage get0x02Message(MaesterInfo info, Connection reciever, uint8_t sigilData[], uint16_t dataLength);
ProtocolMessage get0x03Message(MaesterInfo info, int positionReciever, int isAccept);

ProtocolMessage get0x11Message(MaesterInfo info, int positionReciever);
ProtocolMessage get0x12Message(MaesterInfo info, int positionReciever, char *fileName);
ProtocolMessage get0x13Message(MaesterInfo info, int posReciever, uint8_t data[], uint16_t dataLength);
ProtocolMessage get0x14Message(MaesterInfo info, int posReciever, char *fileName);
ProtocolMessage get0x15Message(MaesterInfo info, Connection reciever, uint8_t data[], uint16_t dataLength);
ProtocolMessage get0x16Message(MaesterInfo info, int reciever, int isOkay, char *reason);

ProtocolMessage get0x21Message(MaesterInfo info, int positionReciever, char *unknownRealm);
ProtocolMessage get0x25Message(MaesterInfo info, int positionReciever);
ProtocolMessage get0x27Message(MaesterInfo info, Connection reciever);

ProtocolMessage get0x31Message(int isOK, char *myRealmName);
ProtocolMessage get0x32Message(int isOK, char *myRealmName);
ProtocolMessage get0x69Message();

uint16_t calculateChecksum(ProtocolMessage *message);
void setChecksum(ProtocolMessage *message);
DecryptMessage decryptMessage(ProtocolMessage message);
void printDecryptMessage(DecryptMessage *msg, MaesterInfo *info);
void freeDecryptedMessage(DecryptMessage *decryptedMsg);

int isControlType(uint8_t type);
int isErrorMessage(int type);

//PROV
ProtocolMessage startMessage();
void fillOriginField(uint8_t origin[20], const char *ip, int port);
void printMessage(ProtocolMessage *msg, char *ip, int port);

#endif // MESSAGES_H